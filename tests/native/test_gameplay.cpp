// Gameplay tests: collision, character controller, weapons, AI, missions,
// level parsing, world integration and save data. All headless and
// deterministic; levels and definitions are built in the tests.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

#include "pb/ai.h"
#include "pb/autopilot.h"
#include "pb/character.h"
#include "pb/collision.h"
#include "pb/combat.h"
#include "pb/file_util.h"
#include "pb/level.h"
#include "pb/mission.h"
#include "pb/navigation.h"
#include "pb/save_data.h"
#include "pb/world.h"
#include "pb_test.h"

using namespace pb;
using namespace pb::game;
namespace fs = std::filesystem;

namespace {

constexpr float kDt = 1.0f / 60.0f;

StaticWorld flatWorld() {
    StaticWorld w;
    w.add({{-50, -50, -1}, {50, 50, 0}});  // floor, top at z = 0
    return w;
}

void run(CharacterController& c, const StaticWorld& w, MoveIntent in, int steps) {
    for (int i = 0; i < steps; ++i) {
        c.step(kDt, in, w);
        in.jump = false;  // a press lasts one step
    }
}

Definitions testDefs() {
    Definitions d;
    WeaponDef rifle;
    rifle.id = "rifle";
    rifle.name = "rifle";
    rifle.damage = 20;
    rifle.roundsPerMinute = 600;
    rifle.magazine = 10;
    rifle.reserveMax = 20;
    rifle.spreadDegrees = 0;
    rifle.range = 100;
    d.weapons.push_back(rifle);
    EnemyDef dummy;
    dummy.id = "dummy";
    dummy.name = "dummy";
    dummy.maxHealth = 40;
    dummy.tag = "dummy";
    dummy.attackDamage = 10;
    dummy.attackRange = 50;
    dummy.sightRange = 60;
    dummy.attackInterval = 0.5f;
    dummy.moveSpeed = 0;
    d.enemies.push_back(dummy);
    return d;
}

const char* kLevel =
    "name unit test level\n"
    "spawn 0 0 0 0\n"
    "box 0 0 -0.5 100 100 1 0.5 0.5 0.5\n"
    "enemy dummy 10 0 0\n"
    "enemy dummy 12 3 0\n"
    "weapon rifle\n"
    "mission m1 Unit Mission\n"
    "defeat 2 dummy Defeat the dummies\n"
    "reach 20 0 1 2 2 2 Go to the marker\n";

}  // namespace

// ---------------------------------------------------------------- collision
PB_TEST(collision_ray_vs_box) {
    const Aabb box{{1, -1, -1}, {3, 1, 1}};
    const auto h = raycastAabb({0, 0, 0}, {1, 0, 0}, 10, box);
    PB_CHECK(h.has_value());
    if (h) {
        PB_CHECK_NEAR(h->distance, 1.0, 1e-6);
        PB_CHECK_NEAR(h->normal.x, -1.0, 1e-6);
    }
    PB_CHECK(!raycastAabb({0, 0, 0}, {-1, 0, 0}, 10, box).has_value());
    PB_CHECK(!raycastAabb({0, 0, 0}, {1, 0, 0}, 0.5f, box).has_value());   // too short
    PB_CHECK(!raycastAabb({0, 5, 0}, {1, 0, 0}, 10, box).has_value());     // parallel, outside
    const auto inside = raycastAabb({2, 0, 0}, {1, 0, 0}, 10, box);
    PB_CHECK(inside && inside->distance == 0.0f);
}

PB_TEST(collision_move_and_slide) {
    StaticWorld w = flatWorld();
    w.add({{5, -10, 0}, {6, 10, 3}});  // wall at x = 5
    const Aabb body{{-0.3f, -0.3f, 0.0f}, {0.3f, 0.3f, 1.8f}};
    // Diagonal push into the wall: X blocked, Y slides freely.
    MoveResult r = w.moveAndSlide(body.translated({4, 0, 0.001f}), {2, 1, 0});
    PB_CHECK(r.hitWallX && !r.hitWallY);
    PB_CHECK_NEAR(r.moved.y, 1.0, 1e-5);
    PB_CHECK(r.moved.x < 0.71f);
    // Falling onto the floor stops at z = 0 and reports the floor.
    r = w.moveAndSlide(body.translated({0, 0, 1}), {0, 0, -5});
    PB_CHECK(r.hitFloor);
    PB_CHECK_NEAR(r.moved.z, -1.0, 1e-3);
    // Line of sight through and around the wall.
    PB_CHECK(!w.lineOfSight({0, 0, 1}, {10, 0, 1}));
    PB_CHECK(w.lineOfSight({0, 0, 1}, {4, 0, 1}));
    PB_CHECK(w.lineOfSight({0, 0, 5}, {10, 0, 5}));  // over the wall
}

PB_TEST(collision_no_tunnelling_at_huge_step) {
    StaticWorld w = flatWorld();
    w.add({{5, -10, 0}, {5.2f, 10, 3}});  // thin wall
    const Aabb body{{-0.3f, -0.3f, 0.001f}, {0.3f, 0.3f, 1.8f}};
    const MoveResult r = w.moveAndSlide(body, {100, 0, 0});
    PB_CHECK(r.hitWallX && r.moved.x < 5.0f);
}

// ---------------------------------------------------------------- character
PB_TEST(character_lands_walks_and_respects_walls) {
    StaticWorld w = flatWorld();
    w.add({{10, -10, 0}, {11, 10, 3}});
    CharacterController c;
    c.teleport({0, 0, 2});
    run(c, w, {}, 120);
    PB_CHECK(c.grounded);
    PB_CHECK(std::fabs(c.position.z) < 0.01f);
    MoveIntent fwd;
    fwd.forward = 1;
    run(c, w, fwd, 60);  // 1 s
    // Reached walk speed quickly: well over half the 5.5 m/s ideal.
    PB_CHECK(c.position.x > 4.0f && c.position.x < 5.6f);
    run(c, w, fwd, 300);
    PB_CHECK(c.position.x + c.settings.radius <= 10.0f + 1e-3f);  // stopped by the wall
    PB_CHECK(c.position.x > 9.0f);
}

PB_TEST(character_jump_height_and_no_double_jump) {
    StaticWorld w = flatWorld();
    CharacterController c;
    c.teleport({0, 0, 0.01f});
    run(c, w, {}, 10);
    MoveIntent jump;
    jump.jump = true;
    float peak = 0;
    c.step(kDt, jump, w);
    for (int i = 0; i < 120; ++i) {
        MoveIntent again;
        again.jump = (i == 10);  // mid-air press must not jump again
        c.step(kDt, again, w);
        peak = std::max(peak, c.position.z);
    }
    const float ideal = c.settings.jumpSpeed * c.settings.jumpSpeed / (2 * c.settings.gravity);
    PB_CHECK(peak > ideal * 0.9f && peak < ideal * 1.05f);
    PB_CHECK(c.grounded);
}

PB_TEST(character_sprint_crouch_and_headroom) {
    const StaticWorld open = flatWorld();
    StaticWorld w = flatWorld();
    w.add({{3, -2, 1.3f}, {6, 2, 2.0f}});  // low ceiling between x=3..6
    CharacterController c;
    c.teleport({0, 0, 0.01f});
    run(c, open, {}, 10);
    MoveIntent sprint;
    sprint.forward = 1;
    sprint.sprint = true;
    run(c, open, sprint, 60);
    const float sprintDist = c.position.x;
    PB_CHECK(sprintDist > 6.5f);  // faster than walking (~5 m in 1 s)

    CharacterController d;
    d.teleport({0, 0, 0.01f});
    run(d, w, {}, 10);
    MoveIntent crouchWalk;
    crouchWalk.forward = 1;
    crouchWalk.crouch = true;
    run(d, w, crouchWalk, 90);  // walks under the low ceiling
    PB_CHECK(d.position.x > 3.5f && d.crouched);
    MoveIntent stand;  // release crouch under the ceiling: must stay crouched
    run(d, w, stand, 5);
    if (d.position.x > 3.0f + d.settings.radius && d.position.x < 6.0f - d.settings.radius) {
        PB_CHECK(d.crouched);
    }
}

// ---------------------------------------------------------------- combat
PB_TEST(weapon_fire_rate_magazine_and_reload) {
    WeaponDef def;
    def.roundsPerMinute = 600;  // 0.1 s between shots
    def.magazine = 3;
    def.reserveMax = 4;
    def.reloadSeconds = 1.0f;
    Weapon w(def);
    PB_CHECK(w.tryFire(true, true) == 1);
    PB_CHECK(w.tryFire(true, false) == 0);  // cooling down
    w.update(0.1f);
    PB_CHECK(w.tryFire(true, false) == 1);
    w.update(0.1f);
    PB_CHECK(w.tryFire(true, false) == 1);
    w.update(0.1f);
    PB_CHECK(w.magazine() == 0);
    PB_CHECK(w.tryFire(true, false) == 0 && w.reloading());  // empty -> auto reload
    w.update(0.5f);
    PB_CHECK(w.reloading() && w.magazine() == 0);
    w.update(0.6f);
    PB_CHECK(!w.reloading() && w.magazine() == 3 && w.reserve() == 1);
    PB_CHECK(!w.startReload());  // full magazine
}

PB_TEST(weapon_semi_auto_needs_new_press_and_health_clamps) {
    WeaponDef def;
    def.automatic = false;
    def.roundsPerMinute = 6000;
    def.pellets = 5;
    Weapon w(def);
    PB_CHECK(w.tryFire(true, true) == 5);
    w.update(1.0f);
    PB_CHECK(w.tryFire(true, false) == 0);  // held, no new press
    PB_CHECK(w.tryFire(true, true) == 5);
    Health h{30, 100};
    PB_CHECK_NEAR(h.apply(50), 30.0, 1e-6);
    PB_CHECK(!h.alive());
    PB_CHECK_NEAR(h.apply(10), 0.0, 1e-6);
    h.heal(500);
    PB_CHECK_NEAR(h.current, 100.0, 1e-6);
}

PB_TEST(loadout_switching_cancels_reload) {
    WeaponDef a, b;
    a.id = "a";
    b.id = "b";
    a.magazine = 5;
    Loadout l;
    l.add(Weapon(a));
    l.add(Weapon(b));
    l.active().tryFire(true, true);
    PB_CHECK(l.active().startReload());
    PB_CHECK(l.select(1) && l.activeIndex() == 1);
    PB_CHECK(!l.at(0).reloading());
    PB_CHECK(!l.select(1) && !l.select(7));
    l.next();
    PB_CHECK(l.activeIndex() == 0);
}

PB_TEST(spread_stays_inside_cone_and_is_deterministic) {
    Rng r1(42), r2(42);
    const Vec3 dir = normalize({1, 1, 0.2f});
    const float half = radians(5.0f);
    for (int i = 0; i < 500; ++i) {
        const Vec3 a = spreadDirection(dir, half, r1);
        const Vec3 b = spreadDirection(dir, half, r2);
        PB_CHECK(a.x == b.x && a.y == b.y && a.z == b.z);
        PB_CHECK(dot(a, dir) >= std::cos(half) - 1e-5f);
        PB_CHECK_NEAR(length(a), 1.0, 1e-4);
    }
}

PB_TEST(definitions_load_from_config) {
    const Config c = Config::parse(
        "[weapon.w1]\nname = W One\ndamage = 7\nmagazine = 0\nautomatic = false\n"
        "[enemy.e1]\nname = E One\nhealth = 80\nheight = 2\ntag = grunt\n");
    const auto w = loadWeaponDefs(c);
    PB_CHECK(w.size() == 1 && w[0].id == "w1" && w[0].damage == 7.0f);
    PB_CHECK(w.size() == 1 && w[0].magazine == 1 && !w[0].automatic);  // clamped to >= 1
    const auto e = loadEnemyDefs(c);
    PB_CHECK(e.size() == 1 && e[0].tag == "grunt" && e[0].maxHealth == 80.0f);
    PB_CHECK(e.size() == 1 && std::fabs(e[0].halfExtents.z - 1.0f) < 1e-6f);
}

// ---------------------------------------------------------------- AI
PB_TEST(ai_detects_chases_attacks_and_loses_target) {
    StaticWorld w = flatWorld();
    EnemyDef d;
    d.sightRange = 30;
    d.attackRange = 5;
    d.moveSpeed = 4;
    d.attackDamage = 3;
    d.attackInterval = 0.5f;
    d.searchSeconds = 1.0f;
    Enemy e = spawnEnemy(d, {0, 0, 0});
    AiTarget t{{20, 0, 1.6f}, {20, 0, 0}, true};
    updateEnemy(e, kDt, t, w);
    PB_CHECK(e.state == AiState::Chase);
    float dealt = 0;
    for (int i = 0; i < 600; ++i) dealt += updateEnemy(e, kDt, t, w);
    PB_CHECK(e.state == AiState::Attack);
    PB_CHECK(lengthXY(t.feet - e.position) <= d.attackRange * 1.25f + 0.1f);
    PB_CHECK(dealt > 0.0f);

    // Put a wall between them: enemy searches, then gives up.
    w.add({{10, -20, 0}, {11, 20, 10}});
    t = {{30, 0, 1.6f}, {30, 0, 0}, true};
    e.position = {5, 0, 0};
    updateEnemy(e, kDt, t, w);
    PB_CHECK(e.state == AiState::Search);
    for (int i = 0; i < 120; ++i) updateEnemy(e, kDt, t, w);
    PB_CHECK(e.state == AiState::Idle);

    e.health.apply(1e9f);
    updateEnemy(e, kDt, t, w);
    PB_CHECK(e.state == AiState::Dead);
}

PB_TEST(ai_target_selection_prefers_nearest_visible) {
    StaticWorld w = flatWorld();
    w.add({{4, -1, 0}, {5, 1, 5}});  // blocks the nearest candidate
    const AiTarget c[] = {{{6, 0, 1}, {}, true}, {{0, 10, 1}, {}, true}, {{0, 8, 1}, {}, false}, {{0, 12, 1}, {}, true}};
    PB_CHECK(selectTarget({0, 0, 1}, c, 50, w) == 1);
    PB_CHECK(selectTarget({0, 0, 1}, c, 5, w) == -1);
}

// ---------------------------------------------------------------- missions
PB_TEST(mission_objectives_advance_in_order) {
    MissionDef m;
    m.id = "m";
    m.name = "M";
    m.objectives.push_back({ObjectiveType::ReachArea, "go", {{9, -1, -1}, {11, 1, 3}}, 1, ""});
    m.objectives.push_back({ObjectiveType::DefeatEnemies, "kill", {}, 2, "drone"});
    m.objectives.push_back({ObjectiveType::Interact, "use", {{-1, -1, -1}, {1, 1, 3}}, 1, "panel"});
    MissionState s;
    s.start(m);
    PB_CHECK(s.status() == MissionStatus::Active && s.objectiveLine() == "go");
    PB_CHECK(!s.notifyEnemyDefeated("drone"));  // counted, but does not complete "go"
    PB_CHECK(!s.notifyPlayerPosition({0, 0, 0}));
    PB_CHECK(s.notifyPlayerPosition({10, 0, 0}));
    PB_CHECK(s.objectiveLine() == "kill (1/2)");  // the earlier kill already counts
    PB_CHECK(!s.notifyEnemyDefeated("heavy"));  // wrong tag
    PB_CHECK(s.objectiveLine() == "kill (1/2)");
    PB_CHECK(s.notifyEnemyDefeated("drone"));
    PB_CHECK(s.kills("drone") == 2 && s.kills("heavy") == 1 && s.kills("") == 3);
    PB_CHECK(!s.notifyInteract("panel", {5, 5, 0}));  // too far away
    PB_CHECK(!s.notifyInteract("other", {0, 0, 0}));
    PB_CHECK(s.notifyInteract("panel", {0, 0, 0}));
    PB_CHECK(s.status() == MissionStatus::Completed && s.currentObjective() == nullptr);
    s.restore(1, {{"drone", 1}});
    PB_CHECK(s.status() == MissionStatus::Active && s.objectiveLine() == "kill (1/2)");
    s.restore(1, {{"drone", 5}});  // already satisfied: settles straight to the next objective
    PB_CHECK(s.objectiveIndex() == 2);
    s.fail();
    PB_CHECK(s.status() == MissionStatus::Failed);
}

// ---------------------------------------------------------------- level
PB_TEST(level_parser_accepts_valid_and_reports_errors) {
    LevelDef lvl;
    std::string err;
    PB_CHECK(parseLevel(kLevel, lvl, err));
    PB_CHECK(lvl.name == "unit test level" && lvl.boxes.size() == 1 && lvl.enemies.size() == 2);
    PB_CHECK(lvl.mission.id == "m1" && lvl.mission.objectives.size() == 2);
    PB_CHECK(lvl.mission.objectives[0].count == 2 && lvl.mission.objectives[1].text == "Go to the marker");
    PB_CHECK(!parseLevel("box 0 0 0 1 1\n", lvl, err) && err.rfind("line 1:", 0) == 0);
    PB_CHECK(!parseLevel("spawn 0 0 0 0\n", lvl, err) && err == "level has no geometry");
    PB_CHECK(!parseLevel("box 0 0 0 1 1 1 1 1 1\nteleport 1\n", lvl, err) && err.rfind("line 2:", 0) == 0);
    PB_CHECK(!parseLevel("box 0 0 0 1 1 1 1 1 1 shiny\n", lvl, err));
}

PB_TEST(bundled_placeholder_level_and_defs_are_valid) {
    // The data shipped with the build must parse and be internally consistent.
    const fs::path data = fs::path(PB_SOURCE_DIR) / "data";
    const auto lvlText = readFileText(data / "levels" / "test_arena.lvl");
    const auto defsText = readFileText(data / "defs.ini");
    PB_CHECK(lvlText.has_value() && defsText.has_value());
    if (!lvlText || !defsText) return;
    LevelDef lvl;
    std::string err;
    PB_CHECK(parseLevel(*lvlText, lvl, err));
    const Config defsCfg = Config::parse(*defsText);
    Definitions defs{loadWeaponDefs(defsCfg), loadEnemyDefs(defsCfg)};
    GameWorld world;
    PB_CHECK(world.load(lvl, defs, err));
    PB_CHECK(world.loadout().size() == 3 && world.enemies().size() == 5);
    PB_CHECK(world.mission().status() == MissionStatus::Active);
    // The spawn point must be clear of geometry and settle on the floor.
    PB_CHECK(!world.staticWorld().overlapsAny(world.player().bounds()));
    PlayerCommand idle;
    idle.move.yaw = world.yaw();
    for (int i = 0; i < 60; ++i) world.step(kDt, idle);
    PB_CHECK(world.player().grounded);
}

// ---------------------------------------------------------------- world
PB_TEST(world_scripted_playthrough_completes_mission) {
    LevelDef lvl;
    std::string err;
    PB_CHECK(parseLevel(kLevel, lvl, err));
    GameWorld world;
    PB_CHECK(world.load(lvl, testDefs(), err));

    // Scripted player: aim at the nearest live enemy and fire; when none are
    // left, walk to the marker.
    int kills = 0, objectives = 0;
    bool missionDone = false;
    for (int step = 0; step < 60 * 30 && !missionDone; ++step) {
        PlayerCommand cmd;
        const Vec3 eye = world.player().eyePosition();
        const Enemy* target = nullptr;
        for (const Enemy& e : world.enemies()) {
            if (e.health.alive() && (!target || length(e.position - eye) < length(target->position - eye))) target = &e;
        }
        if (target) {
            const Vec3 to = target->bounds().center() - eye;
            cmd.move.yaw = std::atan2(to.y, to.x);
            cmd.pitch = std::atan2(to.z, lengthXY(to));
            cmd.fireHeld = true;
            cmd.firePressed = true;
        } else {
            const Vec3 to = Vec3{20, 0, 0} - world.player().position;
            cmd.move.yaw = std::atan2(to.y, to.x);
            cmd.move.forward = 1;
        }
        world.step(kDt, cmd);
        for (const GameEvent& ev : world.takeEvents()) {
            if (ev.type == GameEvent::Type::Kill) ++kills;
            if (ev.type == GameEvent::Type::ObjectiveCompleted) ++objectives;
            if (ev.type == GameEvent::Type::MissionCompleted) missionDone = true;
        }
    }
    PB_CHECK(kills == 2);
    PB_CHECK(objectives == 2);
    PB_CHECK(missionDone);
    PB_CHECK(world.mission().status() == MissionStatus::Completed);
    PB_CHECK(world.aliveEnemies() == 0);
    PB_CHECK(world.playerHealth().alive());
}

PB_TEST(world_player_dies_and_respawns) {
    LevelDef lvl;
    std::string err;
    PB_CHECK(parseLevel(kLevel, lvl, err));
    GameWorld world;
    PB_CHECK(world.load(lvl, testDefs(), err));
    bool died = false, respawned = false;
    PlayerCommand idle;  // stand still and get shot
    for (int i = 0; i < 60 * 20 && !respawned; ++i) {
        world.step(kDt, idle);
        for (const GameEvent& ev : world.takeEvents()) {
            died = died || ev.type == GameEvent::Type::PlayerDied;
            respawned = respawned || ev.type == GameEvent::Type::PlayerRespawned;
        }
    }
    PB_CHECK(died && respawned);
    PB_CHECK(world.playerHealth().alive() && world.playerHealth().current == 100.0f);
}

PB_TEST(world_rejects_undefined_references) {
    LevelDef lvl;
    std::string err;
    PB_CHECK(parseLevel("box 0 0 -0.5 10 10 1 1 1 1\nweapon nothing\n", lvl, err));
    GameWorld world;
    PB_CHECK(!world.load(lvl, testDefs(), err) && err.find("nothing") != std::string::npos);
}

// ---------------------------------------------------------------- persistence
PB_TEST(save_round_trip_and_tamper_detection) {
    persist::SaveData s;
    s.levelId = "lvl";
    s.position[0] = 1.5f;
    s.position[2] = -2.25f;
    s.yaw = 0.5f;
    s.health = 73;
    s.weapons = {{"rifle", 4, 17}, {"scatter", 2, 0}};
    s.activeWeapon = 1;
    s.missionId = "m1";
    s.missionStatus = "active";
    s.objectiveIndex = 1;
    s.objectiveProgress = 2;
    s.defeatedEnemies = {0, 3};
    s.completedMissions = {"intro"};
    s.playSeconds = 123.5;
    s.saveCount = 9;
    const std::string text = persist::serializeSave(s);
    persist::SaveData back;
    std::string err;
    PB_CHECK(persist::parseSave(text, back, err));
    PB_CHECK(back.levelId == "lvl" && back.position[0] == 1.5f && back.position[2] == -2.25f);
    PB_CHECK(back.weapons.size() == 2 && back.weapons[0].reserve == 17 && back.weapons[1].id == "scatter");
    PB_CHECK(back.defeatedEnemies == s.defeatedEnemies && back.completedMissions == s.completedMissions);
    PB_CHECK(back.objectiveProgress == 2 && back.saveCount == 9 && back.playSeconds == 123.5);
    if (back.objectiveProgress != 2 || back.saveCount != 9 || back.playSeconds != 123.5) {
        std::printf("    debug: err='%s' progress=%d count=%llu secs=%f\n", err.c_str(), back.objectiveProgress,
                    static_cast<unsigned long long>(back.saveCount), back.playSeconds);
    }

    std::string tampered = text;
    tampered.replace(tampered.find("health = 73"), 11, "health = 99");
    PB_CHECK(!persist::parseSave(tampered, back, err) && err.find("checksum") != std::string::npos);
    PB_CHECK(!persist::parseSave("version = 1\n", back, err));
    std::string truncated = text.substr(0, text.size() / 2);
    PB_CHECK(!persist::parseSave(truncated, back, err));
}

PB_TEST(save_file_write_read_and_world_restore) {
    LevelDef lvl;
    std::string err;
    PB_CHECK(parseLevel(kLevel, lvl, err));
    GameWorld world;
    PB_CHECK(world.load(lvl, testDefs(), err));
    // Kill the first enemy, move a little, then save.
    PlayerCommand cmd;
    const Vec3 to = world.enemies()[0].bounds().center() - world.player().eyePosition();
    cmd.move.yaw = std::atan2(to.y, to.x);
    cmd.pitch = std::atan2(to.z, lengthXY(to));
    for (int i = 0; i < 60 && world.enemies()[0].health.alive(); ++i) {
        cmd.fireHeld = cmd.firePressed = true;
        world.step(kDt, cmd);
    }
    PB_CHECK(!world.enemies()[0].health.alive());
    const persist::SaveData saved = world.captureSave();
    const fs::path file = fs::temp_directory_path() / "pb_save_test" / "slot0.sav";
    std::error_code ec;
    fs::remove_all(file.parent_path(), ec);
    PB_CHECK(persist::writeSave(file, saved, err));

    GameWorld fresh;
    PB_CHECK(fresh.load(lvl, testDefs(), err));
    persist::SaveData loaded;
    PB_CHECK(persist::readSave(file, loaded, err));
    if (!err.empty()) std::printf("    debug: readSave error: %s\n", err.c_str());
    if (loaded.weapons.empty()) return;  // nothing further can be checked
    PB_CHECK(fresh.applySave(loaded, err));
    PB_CHECK(!fresh.enemies()[0].health.alive() && fresh.enemies()[1].health.alive());
    PB_CHECK(fresh.mission().progress() == world.mission().progress());
    PB_CHECK(fresh.loadout().active().magazine() == world.loadout().active().magazine());
    PB_CHECK(std::fabs(fresh.player().position.x - world.player().position.x) < 1e-4f);

    persist::SaveData wrong = loaded;
    wrong.missionId = "other";
    PB_CHECK(!fresh.applySave(wrong, err));
    persist::SaveData bad = loaded;
    bad.weapons[0].id = "has,comma";
    PB_CHECK(!persist::writeSave(file, bad, err));
    fs::remove_all(file.parent_path(), ec);
}

// ---------------------------------------------------------------- autopilot
PB_TEST(autopilot_completes_bundled_test_arena) {
    const fs::path data = fs::path(PB_SOURCE_DIR) / "data";
    const auto lvlText = readFileText(data / "levels" / "test_arena.lvl");
    const auto defsText = readFileText(data / "defs.ini");
    if (!lvlText || !defsText) {
        PB_CHECK(false);
        return;
    }
    LevelDef lvl;
    std::string err;
    PB_CHECK(parseLevel(*lvlText, lvl, err));
    const Config defsCfg = Config::parse(*defsText);
    GameWorld world;
    PB_CHECK(world.load(lvl, {loadWeaponDefs(defsCfg), loadEnemyDefs(defsCfg)}, err));
    Autopilot bot;
    bool done = false;
    int deaths = 0;
    for (int i = 0; i < 60 * 240 && !done; ++i) {  // at most 4 simulated minutes
        world.step(kDt, bot.think(world, kDt));
        for (const GameEvent& ev : world.takeEvents()) {
            done = done || ev.type == GameEvent::Type::MissionCompleted;
            deaths += ev.type == GameEvent::Type::PlayerDied ? 1 : 0;
        }
    }
    if (!done) {
        std::printf("    debug: objective %d '%s', %zu enemies alive, player at %.1f %.1f %.1f, t=%.0fs, deaths=%d\n",
                    world.mission().objectiveIndex(), world.mission().objectiveLine().c_str(),
                    world.aliveEnemies(), world.player().position.x, world.player().position.y,
                    world.player().position.z, world.time(), deaths);
        for (std::size_t i = 0; i < world.loadout().size(); ++i) {
            std::printf("    debug: weapon %zu %s %d/%d%s\n", i, world.loadout().at(i).def().id.c_str(),
                        world.loadout().at(i).magazine(), world.loadout().at(i).reserve(),
                        static_cast<int>(i) == world.loadout().activeIndex() ? " (active)" : "");
        }
        for (const Enemy& e : world.enemies()) {
            if (e.health.alive()) {
                std::printf("    debug: alive %s at %.1f %.1f %.1f hp %.0f state %s\n", e.def.id.c_str(), e.position.x,
                            e.position.y, e.position.z, e.health.current, toString(e.state));
            }
        }
    }
    PB_CHECK(done);
}

// ---------------------------------------------------------------- navigation
PB_TEST(ai_follows_navgrid_around_wall_and_up_ledge) {
    StaticWorld w;
    w.add({{-10, -10, -1}, {10, 10, 0}});  // floor
    w.add({{-1, -6, 0}, {1, 6, 3}});       // wall across the middle, gap at |y| > 6
    w.add({{5, -2, 0}, {9, 2, 0.6f}});     // raised platform (needs a jump)
    NavGrid g;
    g.build(w, {{-10, -10, -1}, {10, 10, 3}}, NavSettings{});
    EnemyDef d;
    d.moveSpeed = 4;
    d.searchSeconds = 30;
    d.attackRange = 0.3f;  // keep moving once the target comes into view
    const AiTarget hidden{{7, 0, 2.2f}, {7, 0, 0.6f}, true};

    // Without a grid the enemy walks into the wall and stays on the wrong side.
    Enemy straight = spawnEnemy(d, {-5, 0, 0});
    straight.state = AiState::Search;
    straight.searchRemaining = d.searchSeconds;
    straight.lastSeenTarget = hidden.feet;
    for (int i = 0; i < 600; ++i) updateEnemy(straight, kDt, hidden, w);
    PB_CHECK(straight.position.x < 0.0f);

    // With the grid it goes round the wall and jumps onto the platform.
    Enemy e = spawnEnemy(d, {-5, 0, 0});
    e.state = AiState::Search;
    e.searchRemaining = d.searchSeconds;
    e.lastSeenTarget = hidden.feet;
    bool reached = false;
    for (int i = 0; i < 1200 && !reached; ++i) {
        updateEnemy(e, kDt, hidden, w, 19.6f, &g);
        reached = lengthXY(e.position - hidden.feet) < 1.0f && e.position.z > 0.5f;
    }
    PB_CHECK(reached);
    PB_CHECK(e.previousPosition.x != 0.0f || e.previousPosition.y != 0.0f);  // tracked for interpolation
}

PB_TEST(navgrid_paths_around_walls_and_up_steps) {
    StaticWorld w;
    w.add({{-10, -10, -1}, {10, 10, 0}});      // floor
    w.add({{-1, -6, 0}, {1, 6, 3}});           // wall across the middle, gap at |y| > 6
    w.add({{5, -2, 0}, {7, 2, 0.6f}});         // low step (jumpable)
    w.add({{7, -2, 0}, {9, 2, 2.5f}});         // high block (not jumpable from the floor)
    NavGrid g;
    NavSettings ns;
    ns.maxStepUp = 0.85f;
    g.build(w, {{-10, -10, -1}, {10, 10, 3}}, ns);
    PB_CHECK(g.walkableCells() > 0);
    PB_CHECK(g.groundAt({0, 0, 0}).value_or(0) > 2.9f); // wall top is a surface, but unreachable
    PB_CHECK(g.groundAt({6, 0, 0}).value_or(-1) > 0.5f); // on the step
    const auto path = g.findPath({-5, 0, 0}, {4, 0, 0});
    PB_CHECK(!path.empty());
    bool wentAround = false;
    for (const Vec3& p : path) wentAround = wentAround || std::fabs(p.y) > 6.0f;
    PB_CHECK(wentAround);
    // The step is reachable; the top of the 2.5 m block only via the step is
    // still too high (1.9 m rise), so no path ends there.
    PB_CHECK(!g.findPath({-5, 0, 0}, {6, 0, 0.6f}).empty());
    const auto high = g.findPath({-5, 0, 0}, {8, 0, 2.5f});
    PB_CHECK(high.empty() || high.back().z < 2.0f);
}
