add_executable(pb_tests
    test_main.cpp
    test_math.cpp
    test_camera_input.cpp
    test_clock_log.cpp
    test_package.cpp
    test_assets.cpp
    test_engine_systems.cpp
    test_gameplay.cpp
    test_audio.cpp
    test_launcher.cpp
    test_string_table.cpp
    test_texture.cpp)
target_link_libraries(pb_tests PRIVATE pb_options pb_engine pb_assets pb_persistence pb_gameplay pb_audio_synth
    pb_launcher_core)
target_compile_definitions(pb_tests PRIVATE PB_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

add_test(NAME unit COMMAND pb_tests)

# Launches the real executable on the software adapter (deterministic, works
# without a GPU) and on the default hardware adapter. Settings and saves go to
# a folder inside the build tree, never to the user's real profile.
set(PB_TEST_USER_DIR ${CMAKE_BINARY_DIR}/test-user)
add_test(NAME smoke_warp
    COMMAND platinum_banner --warp --hidden --smoke-frames 120 --user-dir ${PB_TEST_USER_DIR}
            --screenshot ${CMAKE_BINARY_DIR}/smoke_warp.bmp
            --log ${CMAKE_BINARY_DIR}/smoke_warp.log)
add_test(NAME smoke_hardware
    COMMAND platinum_banner --smoke-frames 240 --user-dir ${PB_TEST_USER_DIR}
            --screenshot ${CMAKE_BINARY_DIR}/smoke_hardware.bmp
            --log ${CMAKE_BINARY_DIR}/smoke_hardware.log)
add_test(NAME cli_rejects_unknown_argument
    COMMAND platinum_banner --no-such-flag)
set_tests_properties(cli_rejects_unknown_argument PROPERTIES WILL_FAIL TRUE)
# Native gameplay regression: the real executable plays the bundled
# placeholder level with the scripted driver and must complete its mission.
add_test(NAME autoplay_mission_hardware
    COMMAND platinum_banner --hidden --autoplay --sim-steps-per-frame 4 --smoke-frames 4000
            --expect-mission-complete --user-dir ${PB_TEST_USER_DIR}
            --screenshot ${CMAKE_BINARY_DIR}/autoplay.bmp
            --log ${CMAKE_BINARY_DIR}/autoplay.log)
set_tests_properties(smoke_warp smoke_hardware autoplay_mission_hardware PROPERTIES TIMEOUT 180)

# Real audio output path at volume 0; skipped when the machine has no device.
add_test(NAME audio_device COMMAND platinum_banner --audio-test --log ${CMAKE_BINARY_DIR}/audio_test.log)
set_tests_properties(audio_device PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)

# Python tooling tests (synthetic inputs only).
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME validate_executable_tool
        COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tests/tools/test_validate_executable.py)
endif()

# Optional: runs against real, locally supplied game data. Skipped (not
# failed) when the data directory is absent, so the suite stays green on
# machines without game files.
set(PB_GAMEDATA_DIR "${CMAKE_SOURCE_DIR}/gamedata/packages" CACHE PATH
    "Directory containing locally supplied Tiger .pkg files")
add_test(NAME gamedata_catalog COMMAND pb_tests --gamedata "${PB_GAMEDATA_DIR}")
set_tests_properties(gamedata_catalog PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
