// Platinum Banner - rendering backend interface.
// Deliberately free of graphics-API types so a Vulkan backend can be added
// behind the same interface later.
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "pb/math.h"
#include "pb/procedural.h"

namespace pb::render {

struct RendererDesc {
    void* windowHandle = nullptr;  // HWND
    int width = 1280;
    int height = 720;
    bool useSoftwareAdapter = false;  // WARP; used by automated tests
    bool vsync = false;               // false = unlocked frame rate
    bool debugLayer = false;
};

// Same layout as pb::MeshVertex so procedural/imported meshes upload as-is.
using Vertex = MeshVertex;

using MeshHandle = std::uint32_t;
inline constexpr MeshHandle kInvalidMesh = 0xFFFFFFFFu;
using TextureHandle = std::uint32_t;
inline constexpr TextureHandle kInvalidTexture = 0xFFFFFFFFu;  // = built-in white

struct DrawItem {
    MeshHandle mesh = kInvalidMesh;
    Mat4 model;
    Vec3 color{1, 1, 1};
    TextureHandle texture = kInvalidTexture;
    Vec2 uvScale{1, 1};  // texture repeats across the mesh's 0..1 UVs
    // > 0: ignore mesh UVs and map the texture in world space (repeats per
    // metre), projected along the surface's dominant axis. Keeps texel
    // density constant on scaled boxes.
    float worldUvScale = 0;
};

struct FrameView {
    Mat4 viewProjection;
    Vec3 lightDirection{0.45f, 0.30f, -0.84f};  // direction light travels, world space
    Vec3 clearColor{0.05f, 0.07f, 0.10f};
};

struct RendererStats {
    std::uint64_t framesPresented = 0;
    std::uint32_t drawCallsLastFrame = 0;
    std::uint32_t textures = 0;
    std::uint32_t meshes = 0;
};

class Renderer {
public:
    // Throws std::runtime_error on failure.
    static std::unique_ptr<Renderer> create(const RendererDesc& desc);
    virtual ~Renderer() = default;

    // Triangle list, counter-clockwise front faces (right-handed).
    virtual MeshHandle createMesh(std::span<const Vertex> vertices,
                                  std::span<const std::uint32_t> indices) = 0;
    // Unit cube centred on the origin, created on first use.
    virtual MeshHandle unitCube() = 0;

    // RGBA8 texture with a generated box-filtered mip chain. Width and height
    // must be powers of two. Throws on failure.
    virtual TextureHandle createTexture(const Image& image) = 0;

    virtual void resize(int width, int height) = 0;
    virtual void render(const FrameView& view, std::span<const DrawItem> items) = 0;

    // Diagnostics: the next render() also copies the finished back buffer to
    // CPU memory; takeCapture() then returns it as tightly packed RGBA8, top
    // row first. Returns false if no capture is pending.
    virtual void requestCapture() = 0;
    virtual bool takeCapture(std::vector<std::uint8_t>& rgba, int& width, int& height) = 0;

    virtual std::string adapterName() const = 0;
    virtual bool tearingSupported() const = 0;
    virtual RendererStats stats() const = 0;
};

}  // namespace pb::render
