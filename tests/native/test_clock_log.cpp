#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <vector>

#include "pb/clock.h"
#include "pb/image.h"
#include "pb/log.h"
#include "pb_test.h"

using namespace pb;

PB_TEST(clock_emits_fixed_steps_and_keeps_remainder) {
    FixedStepClock c(0.1);
    PB_CHECK(c.advance(0.05) == 0);
    PB_CHECK_NEAR(c.alpha(), 0.5, 1e-9);
    PB_CHECK(c.advance(0.05) == 1);
    PB_CHECK(c.advance(0.35) == 3);
    PB_CHECK_NEAR(c.alpha(), 0.5, 1e-6);
    PB_CHECK(c.totalSteps() == 4);
}

PB_TEST(clock_drops_backlog_after_long_hitch) {
    FixedStepClock c(0.01, 5);
    PB_CHECK(c.advance(10.0) == 5);
    PB_CHECK_NEAR(c.alpha(), 0.0, 1e-9);
    PB_CHECK(c.advance(0.0) == 0);
}

PB_TEST(clock_ignores_negative_time) {
    FixedStepClock c(0.1);
    PB_CHECK(c.advance(-5.0) == 0);
    PB_CHECK_NEAR(c.alpha(), 0.0, 1e-9);
}

PB_TEST(image_bmp_layout_and_blank_detection) {
    // 3x2 image: row padding to 4 bytes is exercised (3*3 = 9 -> 12).
    std::vector<std::uint8_t> px(3 * 2 * 4, 0);
    px[0] = 255;                       // (0,0) red
    px[(1 * 3 + 2) * 4 + 2] = 255;     // (2,1) blue
    PB_CHECK_NEAR(fractionDifferingFrom(px, 0, 0, 0, 2), 2.0 / 6.0, 1e-9);
    PB_CHECK_NEAR(fractionDifferingFrom(px, 0, 0, 0, 255), 0.0, 1e-9);

    const auto path = std::filesystem::temp_directory_path() / "pb_image_test.bmp";
    PB_CHECK(writeBmp(path, px, 3, 2));
    PB_CHECK(!writeBmp(path, px, 4, 2));  // size mismatch
    std::ifstream in(path, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    PB_CHECK(bytes.size() == 54 + 12 * 2);
    PB_CHECK(bytes[0] == 'B' && bytes[1] == 'M');
    // First pixel is stored B,G,R: red -> 00 00 FF.
    PB_CHECK(static_cast<unsigned char>(bytes[54 + 2]) == 255 && bytes[54] == 0);
    std::error_code ec;
    std::filesystem::remove(path, ec);
}

PB_TEST(log_writes_file_filters_levels_and_counts) {
    const auto path = std::filesystem::temp_directory_path() / "pb_log_test.log";
    log::init(path, log::Level::Warn);
    log::info("hidden {}", 1);
    log::warn("visible {}", 2);
    log::error("bad {}", 3);
    PB_CHECK(log::warningCount() == 1);
    PB_CHECK(log::errorCount() == 1);
    log::shutdown();

    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    const std::string text = ss.str();
    PB_CHECK(text.find("hidden") == std::string::npos);
    PB_CHECK(text.find("[WARN ] visible 2") != std::string::npos);
    PB_CHECK(text.find("[ERROR] bad 3") != std::string::npos);
    in.close();
    std::error_code ec;
    std::filesystem::remove(path, ec);
    log::init({}, log::Level::Error);  // restore quiet default for other tests
}
