# Portable launcher core (unit tested): JSON, hosts checks, session profiles.
add_library(pb_launcher_core STATIC json.cpp session.cpp)
target_include_directories(pb_launcher_core PUBLIC include)
target_link_libraries(pb_launcher_core PRIVATE pb_options)
