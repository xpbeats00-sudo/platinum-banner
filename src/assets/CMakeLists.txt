# pb_assets: read-only inspection of Tiger package files. Never writes to or
# modifies package data. Decompression is injected (pb/oodle_runtime.h loads an
# optional user-supplied runtime); no codec is implemented or bundled here.
add_library(pb_assets STATIC
    src/package_header.cpp
    src/package.cpp
    src/package_catalog.cpp
    src/riff.cpp
    src/string_table.cpp
    src/texture.cpp
    src/texture_resolver.cpp
    src/asset_reports.cpp
    src/oodle_runtime.cpp)
target_include_directories(pb_assets PUBLIC include)
target_link_libraries(pb_assets PUBLIC pb_engine PRIVATE pb_options)
