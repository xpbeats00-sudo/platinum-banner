#include "game_app.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "app_paths.h"
#include "pb/actions.h"
#include "pb/audio.h"
#include "pb/autopilot.h"
#include "pb/clock.h"
#include "pb/config.h"
#include "pb/file_util.h"
#include "pb/image.h"
#include "pb/log.h"
#include "pb/renderer.h"
#include "pb/save_data.h"
#include "pb/window.h"
#include "pb/world.h"
#include "world_view.h"
#include "destiny_textures.h"

namespace pb::app {
namespace {

struct Settings {
    int width = 1600;
    int height = 900;
    bool fullscreen = false;
    bool vsync = false;
    float fovDegrees = 75.0f;
    LookSettings look;
    Bindings bindings = Bindings::defaults();

    void load(const Config& c) {
        width = std::clamp(c.getInt("display.width", width), 64, 16384);
        height = std::clamp(c.getInt("display.height", height), 64, 16384);
        fullscreen = c.getBool("display.fullscreen", fullscreen);
        vsync = c.getBool("display.vsync", vsync);
        fovDegrees = std::clamp(c.getFloat("display.fov_degrees", fovDegrees), 50.0f, 110.0f);
        look.mouseSensitivity = c.getFloat("input.mouse_sensitivity", look.mouseSensitivity);
        look.padLookSpeed = c.getFloat("input.pad_look_speed", look.padLookSpeed);
        look.invertY = c.getBool("input.invert_y", look.invertY);
        std::vector<std::string> warnings;
        bindings.load(c, &warnings);
        for (const auto& w : warnings) log::warn("settings: {}", w);
    }
    void store(Config& c) const {
        c.setInt("display.width", width);
        c.setInt("display.height", height);
        c.setBool("display.fullscreen", fullscreen);
        c.setBool("display.vsync", vsync);
        c.setFloat("display.fov_degrees", fovDegrees);
        c.setFloat("input.mouse_sensitivity", look.mouseSensitivity);
        c.setFloat("input.pad_look_speed", look.padLookSpeed);
        c.setBool("input.invert_y", look.invertY);
        bindings.store(c);
    }
};

bool loadWorld(const std::filesystem::path& dataDir, const std::string& levelName, game::GameWorld& world) {
    const auto defsText = readFileText(dataDir / "defs.ini");
    const auto levelText = readFileText(dataDir / "levels" / (levelName + ".lvl"));
    if (!defsText || !levelText) {
        log::error("data not found under {} (defs.ini and levels/{}.lvl)", dataDir.string(), levelName);
        return false;
    }
    const Config defsCfg = Config::parse(*defsText);
    for (const auto& w : defsCfg.warnings()) log::warn("defs.ini: {}", w);
    game::LevelDef level;
    std::string err;
    if (!game::parseLevel(*levelText, level, err)) {
        log::error("level {}: {}", levelName, err);
        return false;
    }
    if (!world.load(level, {game::loadWeaponDefs(defsCfg), game::loadEnemyDefs(defsCfg)}, err)) {
        log::error("level {}: {}", levelName, err);
        return false;
    }
    log::info("level '{}' loaded: {} boxes, {} enemies, {} weapons, mission '{}' with {} objectives, {} walkable nav cells",
              level.name, level.boxes.size(), level.enemies.size(), level.weapons.size(), level.mission.name,
              level.mission.objectives.size(), world.navGrid().walkableCells());
    return true;
}

const char* eventName(game::GameEvent::Type t) {
    using T = game::GameEvent::Type;
    switch (t) {
        case T::Shot: return "shot";
        case T::Hit: return "hit";
        case T::Kill: return "kill";
        case T::PlayerDamaged: return "damaged";
        case T::PlayerDied: return "died";
        case T::PlayerRespawned: return "respawned";
        case T::ObjectiveCompleted: return "objective";
        case T::MissionCompleted: return "mission complete";
        case T::Reload: return "reload";
        case T::WeaponSwitched: return "weapon";
    }
    return "?";
}

// Button presses can happen on frames where no fixed simulation step runs, so
// they are latched until the next step consumes them.
struct LatchedPresses {
    bool jump = false, fire = false, reload = false, next = false, interact = false;
    int select = -1;
    void collect(const ActionState& a) {
        jump = jump || a.wasPressed(Action::Jump);
        fire = fire || a.wasPressed(Action::Fire);
        reload = reload || a.wasPressed(Action::Reload);
        next = next || a.wasPressed(Action::NextWeapon) || a.weaponScroll != 0.0f;
        interact = interact || a.wasPressed(Action::Interact);
        if (a.wasPressed(Action::Weapon1)) select = 0;
        if (a.wasPressed(Action::Weapon2)) select = 1;
        if (a.wasPressed(Action::Weapon3)) select = 2;
    }
};

struct SoundBank {
    std::map<audio::Effect, std::shared_ptr<const audio::SoundBuffer>> sounds;
    void build() {
        using E = audio::Effect;
        std::uint32_t seed = 11;
        for (E e : {E::ShotLight, E::ShotHeavy, E::ShotScatter, E::Hit, E::Kill, E::PlayerHurt, E::Objective,
                    E::MissionComplete, E::Reload}) {
            sounds[e] = std::make_shared<audio::SoundBuffer>(audio::synthesize(e, seed++));
        }
    }
};

}  // namespace

int runAudioTest() {
    auto dev = audio::AudioDevice::create();
    if (!dev->available()) {
        log::info("audio test skipped: {}", dev->description());
        return 77;
    }
    SoundBank bank;
    bank.build();
    int queued = 0;
    for (const auto& [effect, sound] : bank.sounds) {
        // Volume 0: exercises the whole output path without making noise.
        if (dev->play(sound, 0.0f, 0.0f)) ++queued;
    }
    const auto start = std::chrono::steady_clock::now();
    while (dev->activeVoices() > 0 && std::chrono::steady_clock::now() - start < std::chrono::seconds(5)) {
        dev->update();
        Sleep(10);
    }
    log::info("audio test: {} of {} effects queued, {} still playing after wait", queued, bank.sounds.size(),
              dev->activeVoices());
    return (queued == static_cast<int>(bank.sounds.size()) && dev->activeVoices() == 0) ? 0 : 1;
}

int runGame(const Options& opt) {
    namespace chr = std::chrono;
    const auto dataDir = resolveDataDir(opt.dataDir);
    const auto userDir = resolveUserDir(opt.userDir);
    const auto settingsFile = userDir / "settings.ini";
    log::info("data: {}  user: {}", dataDir.string(), userDir.string());

    Config cfg;
    const bool hadSettings = Config::load(settingsFile, cfg);
    for (const auto& w : cfg.warnings()) log::warn("settings.ini: {}", w);
    Settings settings;
    settings.load(cfg);
    if (!hadSettings) {
        settings.store(cfg);
        if (cfg.save(settingsFile)) log::info("wrote default settings to {}", settingsFile.string());
    }

    game::GameWorld world;
    if (!loadWorld(dataDir, opt.level, world)) return 2;

    platform::WindowDesc wd;
    wd.title = "Platinum Banner";
    wd.width = opt.width ? opt.width : settings.width;
    wd.height = opt.height ? opt.height : settings.height;
    wd.visible = !opt.hidden;
    auto window = platform::Window::create(wd);
    if (!opt.hidden && (opt.fullscreen || settings.fullscreen)) window->setFullscreen(true);

    render::RendererDesc rd;
    rd.windowHandle = window->nativeHandle();
    rd.width = window->width();
    rd.height = window->height();
    rd.useSoftwareAdapter = opt.warp;
    rd.vsync = opt.vsync || settings.vsync;
    rd.debugLayer = opt.debugLayer;
    auto renderer = render::Renderer::create(rd);
    const ViewResources res = createViewResources(*renderer, loadDestinyTextures(opt));
    std::unique_ptr<audio::AudioDevice> sound;
    SoundBank bank;
    if (!opt.mute && opt.smokeFrames < 0) {
        sound = audio::AudioDevice::create();
        bank.build();
    }

    const bool automated = opt.smokeFrames >= 0;
    FixedStepClock clock(1.0 / 60.0);
    const float stepDt = static_cast<float>(clock.step());
    game::Autopilot autopilot;
    ViewState view;
    LatchedPresses latched;
    std::vector<render::DrawItem> drawList;
    float yaw = world.yaw(), pitch = world.pitch();
    Vec3 eyePrev = world.player().eyePosition(), eyeCurr = eyePrev;
    Vec3 listener = eyeCurr, listenerRight{0, -1, 0};
    const auto playAt = [&](audio::Effect e, Vec3 pos, float volume) {
        if (!sound || !sound->available()) return;
        const Vec3 d = pos - listener;
        const float dist = length(d);
        const float pan = dist > 0.5f ? dot(d * (1.0f / dist), listenerRight) : 0.0f;
        sound->play(bank.sounds[e], volume / (1.0f + dist * 0.04f), pan);
    };
    const auto savePath = userDir / "saves" / (world.mission().def().id.empty() ? "default.sav" : world.mission().def().id + ".sav");
    std::uint64_t saveCount = 0;
    int kills = 0, deaths = 0;
    bool missionCompleted = false;
    long long framesAfterComplete = 0;

    auto last = chr::steady_clock::now();
    auto titleTime = last;
    long long fpsFrames = 0;
    double fps = 0;
    long long totalFrames = 0;

    while (window->pump()) {
        const auto now = chr::steady_clock::now();
        const float dt = static_cast<float>(std::min(0.25, chr::duration<double>(now - last).count()));
        last = now;
        const InputState& in = window->input();
        const ActionState act = evaluateActions(in, settings.bindings, dt, settings.look);

        // Menu-level actions.
        if (act.wasPressed(Action::Pause)) {
            if (in.mouseCaptured) window->setMouseCaptured(false);
            else if (in.wasPressed(Key::Escape)) window->requestClose();
        }
        if (!in.mouseCaptured && in.wasPressed(MouseButton::Left) && !opt.hidden) window->setMouseCaptured(true);
        if (act.wasPressed(Action::ToggleFullscreen) || (in.isDown(Key::LeftAlt) && in.wasPressed(Key::Enter))) {
            window->setFullscreen(!window->fullscreen());
            settings.fullscreen = window->fullscreen();
            settings.store(cfg);
            cfg.save(settingsFile);
        }
        if (act.wasPressed(Action::ToggleCamera)) view.thirdPerson = !view.thirdPerson;
        if (act.wasPressed(Action::QuickSave)) {
            persist::SaveData s = world.captureSave();
            s.saveCount = ++saveCount;
            std::string err;
            if (persist::writeSave(savePath, s, err)) log::info("saved to {}", savePath.string());
            else log::error("save failed: {}", err);
        }
        if (act.wasPressed(Action::QuickLoad)) {
            persist::SaveData s;
            std::string err;
            if (persist::readSave(savePath, s, err) && world.applySave(s, err)) {
                yaw = world.yaw();
                pitch = world.pitch();
                eyePrev = eyeCurr = world.player().eyePosition();
                saveCount = s.saveCount;
                log::info("loaded {}", savePath.string());
            } else {
                log::warn("load failed: {}", err);
            }
        }
        if (window->consumeResized()) renderer->resize(window->width(), window->height());

        // Gameplay input only applies while the mouse is captured (or a pad
        // is in use), so clicking back into the window never fires a shot.
        const bool playerControls = !opt.autoplay && (in.mouseCaptured || in.pad.connected);
        if (playerControls) {
            yaw -= act.lookX;
            pitch = std::clamp(pitch + act.lookY, radians(-89.0f), radians(89.0f));
            if (yaw > kPi) yaw -= 2 * kPi;
            if (yaw < -kPi) yaw += 2 * kPi;
            latched.collect(act);
        }

        // Fixed-step simulation. The world pauses while the window is not
        // being played (mouse released, no pad) unless automation drives it.
        const bool simulate = automated || opt.autoplay || playerControls;
        const int steps = automated ? opt.simStepsPerFrame : (simulate ? clock.advance(dt) : 0);
        if (!simulate) clock.advance(0);
        for (int s = 0; s < steps; ++s) {
            game::PlayerCommand cmd;
            if (opt.autoplay) {
                cmd = autopilot.think(world, stepDt);
            } else if (playerControls) {
                cmd.move.yaw = yaw;
                cmd.pitch = pitch;
                cmd.move.forward = act.moveY;
                cmd.move.right = act.moveX;
                cmd.move.sprint = act.isDown(Action::Sprint);
                cmd.move.crouch = act.isDown(Action::Crouch);
                cmd.move.jump = latched.jump;
                cmd.fireHeld = act.isDown(Action::Fire);
                cmd.firePressed = latched.fire;
                cmd.reload = latched.reload;
                cmd.nextWeapon = latched.next;
                cmd.selectWeapon = latched.select;
                cmd.interact = latched.interact || act.isDown(Action::Interact);
                latched = {};
            } else {
                cmd.move.yaw = world.yaw();
                cmd.pitch = world.pitch();
            }
            const Vec3 before = world.player().eyePosition();
            world.step(stepDt, cmd);
            eyePrev = before;
            eyeCurr = world.player().eyePosition();
            if (length(eyeCurr - eyePrev) > 2.0f) eyePrev = eyeCurr;  // teleport: do not smear
            for (const game::GameEvent& ev : world.takeEvents()) {
                using T = game::GameEvent::Type;
                if (ev.type == T::Shot) {
                    view.recoil = 1.0f;
                    const auto& w = world.loadout().active().def();
                    playAt(w.pellets > 1 ? audio::Effect::ShotScatter
                                         : (w.damage >= 40 ? audio::Effect::ShotHeavy : audio::Effect::ShotLight),
                           ev.position, 0.55f);
                }
                if (ev.type == T::PlayerDamaged) {
                    view.damageFlash = 1.0f;
                    playAt(audio::Effect::PlayerHurt, listener, 0.6f);
                }
                if (ev.type == T::Hit) playAt(audio::Effect::Hit, listener, 0.35f);
                if (ev.type == T::Kill) playAt(audio::Effect::Kill, listener, 0.5f);
                if (ev.type == T::Reload) playAt(audio::Effect::Reload, listener, 0.5f);
                if (ev.type == T::ObjectiveCompleted) playAt(audio::Effect::Objective, listener, 0.55f);
                if (ev.type == T::MissionCompleted) playAt(audio::Effect::MissionComplete, listener, 0.6f);
                if (ev.type == T::Kill) ++kills;
                if (ev.type == T::PlayerDied) ++deaths;
                if (ev.type == T::MissionCompleted) missionCompleted = true;
                if (ev.type == T::PlayerRespawned) {
                    yaw = world.yaw();
                    pitch = world.pitch();
                    eyePrev = eyeCurr = world.player().eyePosition();
                }
                if (ev.type != T::Shot && ev.type != T::Hit && ev.type != T::PlayerDamaged) {
                    log::info("[t={:.1f}s] {}: {}", world.time(), eventName(ev.type), ev.text);
                }
            }
        }
        if (opt.autoplay) {
            yaw = world.yaw();
            pitch = world.pitch();
        }
        view.recoil = std::max(0.0f, view.recoil - dt * 8.0f);
        view.damageFlash = std::max(0.0f, view.damageFlash - dt * 3.0f);

        if (!window->minimized()) {
            // Interpolate the eye between the last two simulation steps; look
            // direction comes straight from input at frame rate.
            const float alpha = automated ? 1.0f : static_cast<float>(clock.alpha());
            const Vec3 eye = lerp(eyePrev, eyeCurr, alpha);
            view.alpha = alpha;
            view.playerShift = eye - world.player().eyePosition();
            const Camera cam = makeCamera(world, view, radians(settings.fovDegrees), eye,
                                          playerControls ? yaw : world.yaw(), playerControls ? pitch : world.pitch());
            listener = cam.position;
            listenerRight = cam.right();
            if (sound) sound->update();
            buildDrawList(world, res, view, cam, drawList);
            render::FrameView fv;
            fv.viewProjection = cam.viewProjection(static_cast<float>(window->width()) / static_cast<float>(window->height()));
            fv.clearColor = lerp(Vec3{0.42f, 0.55f, 0.70f}, Vec3{0.75f, 0.15f, 0.12f}, view.damageFlash * 0.6f);
            const bool finalFrame = automated && (totalFrames + 1 >= opt.smokeFrames ||
                                                  (opt.expectMissionComplete && missionCompleted && framesAfterComplete >= 30));
            if (finalFrame && !opt.screenshot.empty()) renderer->requestCapture();
            renderer->render(fv, drawList);
            if (finalFrame && !opt.screenshot.empty()) {
                std::vector<std::uint8_t> pixels;
                int w = 0, h = 0;
                if (!renderer->takeCapture(pixels, w, h) || !writeBmp(opt.screenshot, pixels, w, h)) {
                    log::error("failed to capture screenshot to {}", opt.screenshot.string());
                } else {
                    const auto c8 = [](float v) { return static_cast<std::uint8_t>(v * 255.0f + 0.5f); };
                    const double covered = fractionDifferingFrom(pixels, c8(fv.clearColor.x), c8(fv.clearColor.y),
                                                                 c8(fv.clearColor.z), 2);
                    log::info("screenshot {}x{} saved to {}; {:.1f}% of pixels covered by geometry", w, h,
                              opt.screenshot.string(), covered * 100.0);
                    if (covered < 0.10) log::error("frame is (nearly) blank");
                }
            }
            ++totalFrames;
            ++fpsFrames;
            if (missionCompleted) ++framesAfterComplete;
            if (finalFrame) break;
        } else {
            Sleep(16);
        }

        const double since = chr::duration<double>(now - titleTime).count();
        if (since >= 0.25) {
            fps = static_cast<double>(fpsFrames) / since;
            fpsFrames = 0;
            titleTime = now;
            std::string weapon = "-";
            if (!world.loadout().empty()) {
                const auto& w = world.loadout().active();
                weapon = std::format("{} {}/{}{}", w.def().name, w.magazine(), w.reserve(), w.reloading() ? " (reloading)" : "");
            }
            std::string objective = world.mission().objectiveLine();
            if (world.mission().status() == game::MissionStatus::Completed) objective = "MISSION COMPLETE";
            const std::string hp = world.playerHealth().alive() ? std::format("HP {:.0f}", world.playerHealth().current)
                                                                : std::format("DOWN - respawn in {:.1f}s", world.respawnRemaining());
            std::string hint = in.mouseCaptured || opt.autoplay || in.pad.connected ? "" : "  [click to play]";
            window->setTitle(std::format("Platinum Banner | {} | {} | {} | {:.0f} fps{}{}", hp, weapon, objective, fps,
                                         opt.autoplay ? " | AUTOPLAY" : "", hint));
        }
    }

    log::info("session end: mission '{}' {}, objective {}/{}, kills {}, deaths {}, sim time {:.1f}s, {} frames",
              world.mission().def().name, game::toString(world.mission().status()), world.mission().objectiveIndex(),
              world.mission().def().objectives.size(), kills, deaths, world.time(), totalFrames);
    if (automated) {
        const auto stats = renderer->stats();
        if (stats.framesPresented == 0 || stats.drawCallsLastFrame == 0) {
            log::error("automation run failed: {} frames presented, {} draw calls in last frame", stats.framesPresented,
                       stats.drawCallsLastFrame);
            return 1;
        }
        log::info("automation run: {} frames presented, {} draw calls in last frame, {} textures, {} meshes",
                  stats.framesPresented, stats.drawCallsLastFrame, stats.textures, stats.meshes);
    }
    if (opt.expectMissionComplete && !missionCompleted) {
        log::error("mission did not complete");
        return 1;
    }
    return log::errorCount() > 0 && automated ? 1 : 0;
}

}  // namespace pb::app
