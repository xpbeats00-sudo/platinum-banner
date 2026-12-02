# pb_platform: Win32 window, message pump, keyboard/mouse (raw input), XInput.
add_library(pb_platform STATIC
    src/win32_window.cpp)
target_include_directories(pb_platform PUBLIC include)
target_link_libraries(pb_platform PUBLIC pb_engine PRIVATE pb_options user32 xinput)
