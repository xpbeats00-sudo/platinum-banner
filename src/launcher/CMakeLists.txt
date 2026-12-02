# Portable launcher core (unit tested): JSON, hosts checks, session profiles.
add_library(pb_launcher_core STATIC json.cpp session.cpp bindings.cpp)
target_include_directories(pb_launcher_core PUBLIC include)
target_link_libraries(pb_launcher_core PRIVATE pb_options)

# Destiny.exe: the one program to double-click (docs/DEDICATED_RUNTIME_PLAN.md, stage R1).
add_executable(destiny_launcher WIN32 destiny_main.cpp destiny_settings.cpp)
set_target_properties(destiny_launcher PROPERTIES OUTPUT_NAME Destiny)
target_compile_definitions(destiny_launcher PRIVATE UNICODE _UNICODE)
target_link_libraries(destiny_launcher PRIVATE pb_launcher_core pb_options user32 gdi32 shell32 advapi32)
