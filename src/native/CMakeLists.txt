add_executable(platinum_banner
    main.cpp
    options.cpp
    app_paths.cpp
    package_commands.cpp
    world_view.cpp
    destiny_textures.cpp
    game_app.cpp)
target_link_libraries(platinum_banner PRIVATE
    pb_options pb_engine pb_assets pb_persistence pb_gameplay pb_platform pb_renderer pb_audio)

# Ship the data folder next to the executable (placeholder content only).
add_custom_command(TARGET platinum_banner POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE_DIR:platinum_banner>/data
    COMMENT "Copying data/ next to platinum_banner")
