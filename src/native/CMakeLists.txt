add_executable(platinum_banner
    main.cpp
    scene.cpp)
target_link_libraries(platinum_banner PRIVATE
    pb_options pb_engine pb_assets pb_platform pb_renderer)
