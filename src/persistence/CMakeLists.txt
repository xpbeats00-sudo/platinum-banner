# pb_persistence: local save files (checksummed text, atomic writes).
add_library(pb_persistence STATIC
    src/save_data.cpp)
target_include_directories(pb_persistence PUBLIC include)
target_link_libraries(pb_persistence PUBLIC pb_engine PRIVATE pb_options)
