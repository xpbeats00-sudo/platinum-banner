# pb_gameplay: platform- and renderer-independent game simulation (original
# implementation). Deterministic for a given input sequence, so it is tested
# headless.
add_library(pb_gameplay STATIC
    src/collision.cpp
    src/character.cpp
    src/combat.cpp
    src/ai.cpp
    src/mission.cpp
    src/level.cpp
    src/world.cpp
    src/autopilot.cpp
    src/navigation.cpp)
target_include_directories(pb_gameplay PUBLIC include)
target_link_libraries(pb_gameplay PUBLIC pb_engine pb_persistence PRIVATE pb_options)
