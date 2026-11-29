// Tests for configuration, file helpers, input actions/bindings and
// procedural resources.
#include <filesystem>

#include "pb/actions.h"
#include "pb/config.h"
#include "pb/file_util.h"
#include "pb/procedural.h"
#include "pb_test.h"

using namespace pb;
namespace fs = std::filesystem;

PB_TEST(config_parse_get_and_warnings) {
    const Config c = Config::parse(
        "# comment\n top = 1 \n[display]\nwidth = 1920\nfullscreen = yes\nscale = 1.5\n"
        "bad line\n[ broken\nname = hello world  \n[input]\ninvert_y=false\n");
    PB_CHECK(c.getInt("top", 0) == 1);
    PB_CHECK(c.getInt("display.width", 0) == 1920);
    PB_CHECK(c.getBool("display.fullscreen", false));
    PB_CHECK_NEAR(c.getFloat("display.scale", 0), 1.5, 1e-6);
    PB_CHECK(c.getString("display.name", "") == "hello world");  // "[ broken" kept section display
    PB_CHECK(!c.getBool("input.invert_y", true));
    PB_CHECK(c.getInt("display.missing", 7) == 7);
    PB_CHECK(c.getInt("display.fullscreen", 3) == 3);  // not a number -> fallback
    PB_CHECK(c.warnings().size() == 2);
}

PB_TEST(config_save_load_round_trip_atomic) {
    const fs::path file = fs::temp_directory_path() / "pb_cfg_test" / "settings.ini";
    std::error_code ec;
    fs::remove_all(file.parent_path(), ec);
    Config c;
    c.setInt("display.width", 2560);
    c.setBool("display.vsync", true);
    c.setFloat("input.sensitivity", 0.003f);
    c.set("plain", "x");
    PB_CHECK(c.save(file));
    PB_CHECK(!fs::exists(fs::path(file).concat(".tmp")));
    Config d;
    PB_CHECK(Config::load(file, d));
    PB_CHECK(d.getInt("display.width", 0) == 2560);
    PB_CHECK(d.getBool("display.vsync", false));
    PB_CHECK_NEAR(d.getFloat("input.sensitivity", 0), 0.003, 1e-7);
    PB_CHECK(d.getString("plain", "") == "x");
    Config missing;
    PB_CHECK(!Config::load(file.parent_path() / "nope.ini", missing));
    PB_CHECK(missing.values().empty());
    fs::remove_all(file.parent_path(), ec);
}

PB_TEST(key_and_binding_names_round_trip) {
    for (std::size_t i = 0; i < static_cast<std::size_t>(Key::Count); ++i) {
        const Key k = static_cast<Key>(i);
        const auto back = keyFromName(keyName(k));
        PB_CHECK(back.has_value() && *back == k);
    }
    InputBinding b;
    PB_CHECK(InputBinding::fromName("PadRT", b) && b.device == InputBinding::Device::PadRightTrigger);
    PB_CHECK(InputBinding::fromName("MouseLeft", b) && b.name() == "MouseLeft");
    PB_CHECK(InputBinding::fromName("PadDLeft", b) && b.name() == "PadDLeft");
    PB_CHECK(!InputBinding::fromName("NoSuchKey", b));
}

PB_TEST(bindings_load_store_and_override) {
    Bindings b = Bindings::defaults();
    PB_CHECK(!b.get(Action::Jump).empty());
    Config c = Config::parse("[bindings]\njump = F, PadB\nfire = \nbogus_action = W\nreload = R, Nope\n");
    std::vector<std::string> warnings;
    b.load(c, &warnings);
    PB_CHECK(b.get(Action::Jump).size() == 2 && b.get(Action::Jump)[0] == InputBinding::key(Key::F));
    PB_CHECK(b.get(Action::Fire).empty());  // explicitly unbound
    PB_CHECK(b.get(Action::Reload).size() == 1);
    PB_CHECK(warnings.size() == 2);
    Config out;
    b.store(out);
    Bindings again = Bindings::defaults();
    again.load(out);
    PB_CHECK(again.get(Action::Jump) == b.get(Action::Jump));
    PB_CHECK(again.get(Action::Fire).empty());
}

PB_TEST(actions_from_keyboard_mouse_and_pad) {
    const Bindings b = Bindings::defaults();
    InputState in;
    in.setKey(Key::W, true);
    in.setKey(Key::D, true);
    in.setMouseButton(MouseButton::Left, true);
    in.mouseCaptured = true;
    in.mouseDeltaX = 100;
    ActionState s = evaluateActions(in, b, 0.016f);
    PB_CHECK(s.isDown(Action::MoveForward) && s.isDown(Action::Fire) && s.wasPressed(Action::Fire));
    PB_CHECK_NEAR(std::sqrt(s.moveX * s.moveX + s.moveY * s.moveY), 1.0, 1e-5);  // diagonal normalised
    PB_CHECK(s.lookX > 0);

    in.beginFrame();
    in.clearAll();
    in.pad.connected = true;
    in.pad.rightTrigger = 0.9f;
    in.setPadButtons(PadA);
    in.pad.leftY = 0.5f;
    s = evaluateActions(in, b, 0.016f);
    PB_CHECK(s.isDown(Action::Fire));            // trigger past threshold
    PB_CHECK(s.wasPressed(Action::Jump));        // PadA edge
    PB_CHECK_NEAR(s.moveY, 0.5, 1e-6);
    in.beginFrame();
    in.setPadButtons(PadA);                       // still held: no new edge
    s = evaluateActions(in, b, 0.016f);
    PB_CHECK(s.isDown(Action::Jump) && !s.wasPressed(Action::Jump));
    in.pad.connected = false;
    s = evaluateActions(in, b, 0.016f);
    PB_CHECK(!s.isDown(Action::Jump));            // disconnected pad ignored
}

PB_TEST(procedural_textures_mips_and_cube) {
    const Image chk = makeChecker(64, 8, 0xFFFFFF, 0x000000);
    PB_CHECK(chk.width == 64 && chk.rgba.size() == 64u * 64u * 4u);
    PB_CHECK(chk.rgba[0] == 255 && chk.rgba[8 * 4] == 0);  // second cell is dark
    const auto mips = buildMipChain(chk);
    PB_CHECK(mips.size() == 7);  // 64..1
    PB_CHECK(mips.back().width == 1 && mips.back().height == 1);
    // 50/50 checker averages to mid grey at the 1x1 level.
    PB_CHECK(mips.back().rgba[0] >= 126 && mips.back().rgba[0] <= 129);
    const MeshData cube = makeUnitCube();
    PB_CHECK(cube.vertices.size() == 24 && cube.indices.size() == 36);
    for (std::size_t t = 0; t < cube.indices.size(); t += 3) {
        // Counter-clockwise front faces: triangle normal agrees with vertex normal.
        const auto& a = cube.vertices[cube.indices[t]];
        const auto& b = cube.vertices[cube.indices[t + 1]];
        const auto& c = cube.vertices[cube.indices[t + 2]];
        PB_CHECK(dot(cross(b.position - a.position, c.position - a.position), a.normal) > 0);
    }
}

PB_TEST(file_util_atomic_write_and_read) {
    const fs::path f = fs::temp_directory_path() / "pb_fileutil" / "a.txt";
    std::error_code ec;
    fs::remove_all(f.parent_path(), ec);
    PB_CHECK(writeFileAtomic(f, "one"));
    PB_CHECK(writeFileAtomic(f, "two"));  // replaces existing
    PB_CHECK(readFileText(f).value_or("") == "two");
    PB_CHECK(!readFileText(f.parent_path() / "missing").has_value());
    fs::remove_all(f.parent_path(), ec);
}
