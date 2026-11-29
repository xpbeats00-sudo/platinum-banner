# pb_engine: platform-independent core (logging, math, camera, input model, timing).
# Must not include any OS or graphics API headers so it stays unit-testable.
add_library(pb_engine STATIC
    src/log.cpp
    src/math.cpp
    src/camera.cpp
    src/input.cpp
    src/clock.cpp
    src/image.cpp
    src/sha1.cpp
    src/config.cpp
    src/file_util.cpp
    src/actions.cpp
    src/procedural.cpp)
target_include_directories(pb_engine PUBLIC include)
target_link_libraries(pb_engine PUBLIC pb_options)
