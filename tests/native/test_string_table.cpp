// Language string table decoder, on a synthetic table (no game data in the repository).
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "pb/string_table.h"
#include "pb_test.h"

using namespace pb::assets;

namespace {

struct Builder {
    std::vector<std::uint8_t> d = std::vector<std::uint8_t>(0x58, 0);

    template <class T>
    void put(std::size_t off, T v) { std::memcpy(d.data() + off, &v, sizeof(T)); }

    // Appends an array {marker, count, class} and points the field at `field` to it.
    std::size_t array(std::size_t field, std::uint64_t count, std::size_t stride) {
        while (d.size() % 8 != 4) d.push_back(0);
        const std::uint32_t marker = 0x80800184;
        d.insert(d.end(), reinterpret_cast<const std::uint8_t*>(&marker), reinterpret_cast<const std::uint8_t*>(&marker) + 4);
        const std::size_t head = d.size();
        d.resize(d.size() + 16 + count * stride, 0);
        put<std::uint64_t>(head, count);
        put<std::uint64_t>(field, count);
        put<std::int64_t>(field + 8, static_cast<std::int64_t>(head) - static_cast<std::int64_t>(field + 8));
        return head + 16;
    }

    std::vector<std::byte> finish() {
        put<std::uint64_t>(0, d.size());
        std::vector<std::byte> out(d.size());
        std::memcpy(out.data(), d.data(), d.size());
        return out;
    }
};

// Two strings: "Hello" (one part, shift 3) and "Go \xEE\x80\x81 now" in two parts (shift 0 and 250).
std::vector<std::byte> makeTable() {
    Builder b;
    const std::string texts[3] = {"Hello", "Go ", "\xEE\x80\x81 now"};
    const std::uint16_t shifts[3] = {3, 0, 250};
    const std::size_t parts = b.array(0x08, 3, 0x20);
    const std::size_t strings = b.array(0x48, 2, 0x10);
    for (int i = 0; i < 3; ++i) {
        const std::size_t at = b.d.size();
        for (const char c : texts[i]) b.d.push_back(static_cast<std::uint8_t>((static_cast<unsigned char>(c) - shifts[i]) & 0xFF));
        const std::size_t p = parts + static_cast<std::size_t>(i) * 0x20;
        b.put<std::int64_t>(p + 8, static_cast<std::int64_t>(at) - static_cast<std::int64_t>(p + 8));
        b.put<std::uint16_t>(p + 0x14, static_cast<std::uint16_t>(texts[i].size()));
        b.put<std::uint16_t>(p + 0x16, static_cast<std::uint16_t>(texts[i].size()));
        b.put<std::uint16_t>(p + 0x18, shifts[i]);
    }
    b.put<std::int64_t>(parts + 2 * 0x20, 0x40);  // third part carries a formatting descriptor
    b.put<std::int64_t>(strings, static_cast<std::int64_t>(parts) - static_cast<std::int64_t>(strings));
    b.put<std::uint64_t>(strings + 8, 1);
    b.put<std::int64_t>(strings + 0x10, static_cast<std::int64_t>(parts + 0x20) - static_cast<std::int64_t>(strings + 0x10));
    b.put<std::uint64_t>(strings + 0x18, 2);
    return b.finish();
}

}  // namespace

PB_TEST(string_table_decodes_shifted_parts) {
    const auto data = makeTable();
    const auto t = parseStringTable(data);
    PB_CHECK(t.has_value());
    if (!t) return;
    PB_CHECK(t->parts.size() == 3 && t->strings.size() == 2);
    PB_CHECK(t->text(0) == "Hello");
    PB_CHECK(t->text(1) == "Go \xEE\x80\x81 now");
    PB_CHECK(t->parts[0].shift == 3 && t->parts[2].shift == 250);
    PB_CHECK(t->parts[2].formatRel != 0 && t->parts[0].formatRel == 0);
    PB_CHECK(t->strings[1].firstPart == 1 && t->strings[1].partCount == 2);
    PB_CHECK(t->text(99).empty());
}

PB_TEST(string_table_rejects_other_data) {
    auto data = makeTable();
    PB_CHECK(!parseStringTable(std::span(data).first(0x40)).has_value());   // too short
    auto wrongSize = data;
    wrongSize[0] = std::byte{1};                                            // self size disagrees
    PB_CHECK(!parseStringTable(wrongSize).has_value());
    auto truncated = data;
    truncated.resize(truncated.size() - 4);                                 // also breaks the self size
    PB_CHECK(!parseStringTable(truncated).has_value());
    auto badMarker = data;
    for (std::size_t i = 0x58; i + 4 <= badMarker.size(); ++i) {
        std::uint32_t v;
        std::memcpy(&v, badMarker.data() + i, 4);
        if (v == 0x80800184) {
            badMarker[i] = std::byte{0};
            break;
        }
    }
    PB_CHECK(!parseStringTable(badMarker).has_value());
    std::vector<std::byte> zeros(0x200, std::byte{0});
    PB_CHECK(!parseStringTable(zeros).has_value());
}
