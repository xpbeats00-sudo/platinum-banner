# pb_renderer: Direct3D 12 backend behind an API-neutral interface.
add_library(pb_renderer STATIC
    src/d3d12_renderer.cpp)
target_include_directories(pb_renderer PUBLIC include)
target_link_libraries(pb_renderer PUBLIC pb_engine PRIVATE pb_options d3d12 dxgi dxguid d3dcompiler)
