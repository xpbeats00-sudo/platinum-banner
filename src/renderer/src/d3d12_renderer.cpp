#include "pb/renderer.h"

#include <windows.h>

#include <d3d12.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <array>
#include <cstring>
#include <format>
#include <stdexcept>
#include <vector>

#include "pb/log.h"

using Microsoft::WRL::ComPtr;

namespace pb::render {
namespace {

constexpr UINT kFrameCount = 2;
constexpr UINT kMaxDrawsPerFrame = 4096;
constexpr UINT kMaxTextures = 1024;
constexpr DXGI_FORMAT kBackBufferFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr DXGI_FORMAT kDepthFormat = DXGI_FORMAT_D32_FLOAT;

void check(HRESULT hr, const char* what) {
    if (FAILED(hr)) {
        throw std::runtime_error(std::format("{} failed (HRESULT 0x{:08X})", what,
                                             static_cast<unsigned>(hr)));
    }
}

std::string narrow(const wchar_t* w) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return {};
    std::string s(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    return s;
}

// Must match the cbuffer in kShaderSource. 256-byte aligned slots.
struct PerDrawConstants {
    float mvp[16];
    float model[16];
    float color[4];
    float lightDir[4];
    float uvScale[4];
};
constexpr UINT kConstantSlotSize = (sizeof(PerDrawConstants) + 255u) & ~255u;

const char kShaderSource[] = R"hlsl(
cbuffer PerDraw : register(b0) {
    float4x4 mvp;
    float4x4 model;
    float4 color;
    float4 lightDir;
    float4 uvScale;
};
Texture2D albedo : register(t0);
SamplerState samp : register(s0);

struct VSIn  { float3 pos : POSITION; float3 nrm : NORMAL; float2 uv : TEXCOORD; };
struct VSOut { float4 pos : SV_Position; float3 nrm : NORMAL; float2 uv : TEXCOORD0; float3 wpos : TEXCOORD1; };

VSOut VSMain(VSIn i) {
    VSOut o;
    o.pos = mul(mvp, float4(i.pos, 1.0));
    o.nrm = mul((float3x3)model, i.nrm);
    o.uv = i.uv * uvScale.xy;
    o.wpos = mul(model, float4(i.pos, 1.0)).xyz;
    return o;
}

float4 PSMain(VSOut i) : SV_Target {
    float3 n = normalize(i.nrm);
    float ndl = saturate(dot(n, -normalize(lightDir.xyz)));
    float hemi = 0.5 + 0.5 * n.z;                    // sky/ground ambient
    float2 uv = i.uv;
    if (uvScale.z > 0.0) {
        float3 a = abs(n);
        uv = (a.x >= a.y && a.x >= a.z) ? i.wpos.yz : ((a.y >= a.z) ? i.wpos.xz : i.wpos.xy);
        uv *= uvScale.z;
    }
    float3 base = color.rgb * albedo.Sample(samp, uv).rgb;
    float3 lit = base * (0.18 + 0.14 * hemi + 0.68 * ndl);
    return float4(lit, 1.0);
}
)hlsl";

ComPtr<ID3DBlob> compile(const char* entry, const char* target) {
    ComPtr<ID3DBlob> code, errors;
    const HRESULT hr = D3DCompile(kShaderSource, sizeof(kShaderSource) - 1, "pb_basic.hlsl",
                                  nullptr, nullptr, entry, target,
                                  D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3,
                                  0, &code, &errors);
    if (FAILED(hr)) {
        std::string msg = errors ? std::string(static_cast<const char*>(errors->GetBufferPointer()),
                                               errors->GetBufferSize())
                                 : "no compiler output";
        throw std::runtime_error(std::format("shader compile {} failed: {}", entry, msg));
    }
    return code;
}

D3D12_HEAP_PROPERTIES heapProps(D3D12_HEAP_TYPE type) {
    D3D12_HEAP_PROPERTIES p{};
    p.Type = type;
    return p;
}

D3D12_RESOURCE_DESC bufferDesc(UINT64 bytes) {
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    d.Width = bytes;
    d.Height = 1;
    d.DepthOrArraySize = 1;
    d.MipLevels = 1;
    d.SampleDesc.Count = 1;
    d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    return d;
}

D3D12_RESOURCE_BARRIER transition(ID3D12Resource* res, D3D12_RESOURCE_STATES before,
                                  D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = res;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = before;
    b.Transition.StateAfter = after;
    return b;
}

struct Mesh {
    ComPtr<ID3D12Resource> vertexBuffer;
    ComPtr<ID3D12Resource> indexBuffer;
    D3D12_VERTEX_BUFFER_VIEW vbv{};
    D3D12_INDEX_BUFFER_VIEW ibv{};
    UINT indexCount = 0;
};

class D3D12Renderer final : public Renderer {
public:
    explicit D3D12Renderer(const RendererDesc& desc)
        : width_(desc.width), height_(desc.height), vsync_(desc.vsync) {
        createDevice(desc);
        createSwapChain(static_cast<HWND>(desc.windowHandle));
        createFrameResources();
        createPipeline();
        createSizeDependentResources();
        createUploadContext();
        {
            Image white;
            white.width = white.height = 1;
            white.rgba = {255, 255, 255, 255};
            whiteTexture_ = createTexture(white);
        }
        log::info("D3D12 renderer ready: adapter='{}', {}x{}, tearing={}, vsync={}",
                  adapterName_, width_, height_, tearing_, vsync_);
    }

    ~D3D12Renderer() override {
        try {
            waitForGpu();
        } catch (...) {
        }
        for (auto& f : frames_) {
            if (f.constants) f.constants->Unmap(0, nullptr);
        }
        if (fenceEvent_) CloseHandle(fenceEvent_);
    }

    MeshHandle createMesh(std::span<const Vertex> vertices,
                          std::span<const std::uint32_t> indices) override {
        if (vertices.empty() || indices.empty()) {
            throw std::runtime_error("createMesh: empty vertex or index data");
        }
        Mesh mesh;
        const UINT64 vbBytes = vertices.size_bytes();
        const UINT64 ibBytes = indices.size_bytes();
        // Upload heaps are adequate for the current small static meshes; the
        // asset pipeline will move large geometry to default heaps.
        mesh.vertexBuffer = createUploadBuffer(vbBytes, vertices.data());
        mesh.indexBuffer = createUploadBuffer(ibBytes, indices.data());
        mesh.vbv.BufferLocation = mesh.vertexBuffer->GetGPUVirtualAddress();
        mesh.vbv.SizeInBytes = static_cast<UINT>(vbBytes);
        mesh.vbv.StrideInBytes = sizeof(Vertex);
        mesh.ibv.BufferLocation = mesh.indexBuffer->GetGPUVirtualAddress();
        mesh.ibv.SizeInBytes = static_cast<UINT>(ibBytes);
        mesh.ibv.Format = DXGI_FORMAT_R32_UINT;
        mesh.indexCount = static_cast<UINT>(indices.size());
        meshes_.push_back(std::move(mesh));
        return static_cast<MeshHandle>(meshes_.size() - 1);
    }

    MeshHandle unitCube() override {
        if (cube_ != kInvalidMesh) return cube_;
        const MeshData m = makeUnitCube();
        cube_ = createMesh(m.vertices, m.indices);
        return cube_;
    }

    TextureHandle createTexture(const Image& image) override {
        const auto isPow2 = [](int v) { return v > 0 && (v & (v - 1)) == 0; };
        if (!isPow2(image.width) || !isPow2(image.height) ||
            image.rgba.size() != static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4) {
            throw std::runtime_error("createTexture: power-of-two RGBA8 image required");
        }
        if (textures_.size() >= kMaxTextures) throw std::runtime_error("createTexture: texture limit reached");
        const std::vector<Image> mips = buildMipChain(image);

        D3D12_RESOURCE_DESC d{};
        d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        d.Width = static_cast<UINT64>(image.width);
        d.Height = static_cast<UINT>(image.height);
        d.DepthOrArraySize = 1;
        d.MipLevels = static_cast<UINT16>(mips.size());
        d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        d.SampleDesc.Count = 1;
        ComPtr<ID3D12Resource> tex;
        const auto hp = heapProps(D3D12_HEAP_TYPE_DEFAULT);
        check(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_COPY_DEST,
                                               nullptr, IID_PPV_ARGS(&tex)),
              "CreateCommittedResource(texture)");

        std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fp(mips.size());
        std::vector<UINT> rows(mips.size());
        std::vector<UINT64> rowBytes(mips.size());
        UINT64 total = 0;
        device_->GetCopyableFootprints(&d, 0, static_cast<UINT>(mips.size()), 0, fp.data(), rows.data(),
                                       rowBytes.data(), &total);
        ComPtr<ID3D12Resource> upload = createUploadBuffer(total, nullptr);
        void* mapped = nullptr;
        const D3D12_RANGE noRead{0, 0};
        check(upload->Map(0, &noRead, &mapped), "texture upload Map");
        for (size_t m = 0; m < mips.size(); ++m) {
            const size_t srcPitch = static_cast<size_t>(mips[m].width) * 4;
            for (UINT y = 0; y < rows[m]; ++y) {
                std::memcpy(static_cast<std::uint8_t*>(mapped) + fp[m].Offset + static_cast<size_t>(y) * fp[m].Footprint.RowPitch,
                            mips[m].rgba.data() + static_cast<size_t>(y) * srcPitch, srcPitch);
            }
        }
        upload->Unmap(0, nullptr);

        check(uploadAllocator_->Reset(), "upload allocator Reset");
        check(uploadList_->Reset(uploadAllocator_.Get(), nullptr), "upload list Reset");
        for (size_t m = 0; m < mips.size(); ++m) {
            D3D12_TEXTURE_COPY_LOCATION dst{};
            dst.pResource = tex.Get();
            dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            dst.SubresourceIndex = static_cast<UINT>(m);
            D3D12_TEXTURE_COPY_LOCATION src{};
            src.pResource = upload.Get();
            src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            src.PlacedFootprint = fp[m];
            uploadList_->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        }
        auto toSrv = transition(tex.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        uploadList_->ResourceBarrier(1, &toSrv);
        check(uploadList_->Close(), "upload list Close");
        ID3D12CommandList* lists[] = {uploadList_.Get()};
        queue_->ExecuteCommandLists(1, lists);
        waitForGpu();  // simple and safe: textures are created at load time

        const auto index = static_cast<UINT>(textures_.size());
        D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.Format = d.Format;
        srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srv.Texture2D.MipLevels = d.MipLevels;
        D3D12_CPU_DESCRIPTOR_HANDLE cpu = srvHeap_->GetCPUDescriptorHandleForHeapStart();
        cpu.ptr += static_cast<SIZE_T>(index) * srvStride_;
        device_->CreateShaderResourceView(tex.Get(), &srv, cpu);
        textures_.push_back(std::move(tex));
        return static_cast<TextureHandle>(index);
    }

    void resize(int width, int height) override {
        if (width <= 0 || height <= 0) return;
        if (width == width_ && height == height_) return;
        waitForGpu();
        for (auto& bb : backBuffers_) bb.Reset();
        depth_.Reset();
        width_ = width;
        height_ = height;
        check(swapChain_->ResizeBuffers(kFrameCount, static_cast<UINT>(width),
                                        static_cast<UINT>(height), kBackBufferFormat,
                                        swapChainFlags_),
              "IDXGISwapChain::ResizeBuffers");
        frameIndex_ = swapChain_->GetCurrentBackBufferIndex();
        createSizeDependentResources();
    }

    void render(const FrameView& view, std::span<const DrawItem> items) override {
        Frame& frame = frames_[frameIndex_];
        check(frame.allocator->Reset(), "ID3D12CommandAllocator::Reset");
        check(cmd_->Reset(frame.allocator.Get(), pso_.Get()), "ID3D12GraphicsCommandList::Reset");

        ID3D12Resource* target = backBuffers_[frameIndex_].Get();
        auto toRt = transition(target, D3D12_RESOURCE_STATE_PRESENT,
                               D3D12_RESOURCE_STATE_RENDER_TARGET);
        cmd_->ResourceBarrier(1, &toRt);

        D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvHeap_->GetCPUDescriptorHandleForHeapStart();
        rtv.ptr += static_cast<SIZE_T>(frameIndex_) * rtvStride_;
        const D3D12_CPU_DESCRIPTOR_HANDLE dsv = dsvHeap_->GetCPUDescriptorHandleForHeapStart();
        const float clear[4] = {view.clearColor.x, view.clearColor.y, view.clearColor.z, 1.0f};
        cmd_->OMSetRenderTargets(1, &rtv, FALSE, &dsv);
        cmd_->ClearRenderTargetView(rtv, clear, 0, nullptr);
        cmd_->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

        const D3D12_VIEWPORT vp{0, 0, static_cast<float>(width_), static_cast<float>(height_),
                                0.0f, 1.0f};
        const D3D12_RECT scissor{0, 0, width_, height_};
        cmd_->RSSetViewports(1, &vp);
        cmd_->RSSetScissorRects(1, &scissor);
        cmd_->SetGraphicsRootSignature(rootSignature_.Get());
        ID3D12DescriptorHeap* heaps[] = {srvHeap_.Get()};
        cmd_->SetDescriptorHeaps(1, heaps);
        cmd_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        UINT draws = 0;
        MeshHandle bound = kInvalidMesh;
        for (const DrawItem& item : items) {
            if (item.mesh >= meshes_.size()) continue;
            if (draws >= kMaxDrawsPerFrame) {
                if (!warnedDrawLimit_) {
                    log::warn("draw limit of {} per frame exceeded; extra items dropped",
                              kMaxDrawsPerFrame);
                    warnedDrawLimit_ = true;
                }
                break;
            }
            PerDrawConstants c{};
            const Mat4 mvp = view.viewProjection * item.model;
            std::memcpy(c.mvp, mvp.m, sizeof(c.mvp));
            std::memcpy(c.model, item.model.m, sizeof(c.model));
            c.color[0] = item.color.x; c.color[1] = item.color.y; c.color[2] = item.color.z; c.color[3] = 1;
            c.lightDir[0] = view.lightDirection.x;
            c.lightDir[1] = view.lightDirection.y;
            c.lightDir[2] = view.lightDirection.z;
            c.uvScale[0] = item.uvScale.x;
            c.uvScale[1] = item.uvScale.y;
            c.uvScale[2] = item.worldUvScale;
            std::memcpy(frame.constantsMapped + static_cast<size_t>(draws) * kConstantSlotSize, &c,
                        sizeof(c));

            const Mesh& mesh = meshes_[item.mesh];
            if (item.mesh != bound) {
                cmd_->IASetVertexBuffers(0, 1, &mesh.vbv);
                cmd_->IASetIndexBuffer(&mesh.ibv);
                bound = item.mesh;
            }
            cmd_->SetGraphicsRootConstantBufferView(
                0, frame.constants->GetGPUVirtualAddress() +
                       static_cast<UINT64>(draws) * kConstantSlotSize);
            const TextureHandle t = item.texture < textures_.size() ? item.texture : whiteTexture_;
            D3D12_GPU_DESCRIPTOR_HANDLE srvGpu = srvHeap_->GetGPUDescriptorHandleForHeapStart();
            srvGpu.ptr += static_cast<UINT64>(t) * srvStride_;
            cmd_->SetGraphicsRootDescriptorTable(1, srvGpu);
            cmd_->DrawIndexedInstanced(mesh.indexCount, 1, 0, 0, 0);
            ++draws;
        }

        const bool capturing = captureRequested_;
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT captureFootprint{};
        if (capturing) {
            const D3D12_RESOURCE_DESC targetDesc = target->GetDesc();
            UINT64 totalBytes = 0;
            device_->GetCopyableFootprints(&targetDesc, 0, 1, 0, &captureFootprint, nullptr,
                                           nullptr, &totalBytes);
            const auto hp = heapProps(D3D12_HEAP_TYPE_READBACK);
            const auto bd = bufferDesc(totalBytes);
            check(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd,
                                                   D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                                   IID_PPV_ARGS(&captureBuffer_)),
                  "CreateCommittedResource(readback)");
            auto toCopy = transition(target, D3D12_RESOURCE_STATE_RENDER_TARGET,
                                     D3D12_RESOURCE_STATE_COPY_SOURCE);
            cmd_->ResourceBarrier(1, &toCopy);
            D3D12_TEXTURE_COPY_LOCATION dst{};
            dst.pResource = captureBuffer_.Get();
            dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            dst.PlacedFootprint = captureFootprint;
            D3D12_TEXTURE_COPY_LOCATION src{};
            src.pResource = target;
            src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            cmd_->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        }

        auto toPresent = transition(target,
                                    capturing ? D3D12_RESOURCE_STATE_COPY_SOURCE
                                              : D3D12_RESOURCE_STATE_RENDER_TARGET,
                                    D3D12_RESOURCE_STATE_PRESENT);
        cmd_->ResourceBarrier(1, &toPresent);
        check(cmd_->Close(), "ID3D12GraphicsCommandList::Close");

        ID3D12CommandList* lists[] = {cmd_.Get()};
        queue_->ExecuteCommandLists(1, lists);

        if (capturing) {
            waitForGpu();
            const UINT rowPitch = captureFootprint.Footprint.RowPitch;
            const D3D12_RANGE readRange{0, static_cast<SIZE_T>(rowPitch) * static_cast<SIZE_T>(height_)};
            void* p = nullptr;
            check(captureBuffer_->Map(0, &readRange, &p), "readback Map");
            captureWidth_ = width_;
            captureHeight_ = height_;
            capturePixels_.resize(static_cast<size_t>(width_) * static_cast<size_t>(height_) * 4);
            for (int y = 0; y < height_; ++y) {
                std::memcpy(capturePixels_.data() + static_cast<size_t>(y) * static_cast<size_t>(width_) * 4,
                            static_cast<const std::uint8_t*>(p) + static_cast<size_t>(y) * rowPitch,
                            static_cast<size_t>(width_) * 4);
            }
            const D3D12_RANGE noWrite{0, 0};
            captureBuffer_->Unmap(0, &noWrite);
            captureBuffer_.Reset();
            captureRequested_ = false;
            captureReady_ = true;
        }

        const UINT interval = vsync_ ? 1u : 0u;
        const UINT flags = (!vsync_ && tearing_) ? DXGI_PRESENT_ALLOW_TEARING : 0u;
        const HRESULT hr = swapChain_->Present(interval, flags);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
            throw std::runtime_error(std::format(
                "device removed (reason 0x{:08X})",
                static_cast<unsigned>(device_->GetDeviceRemovedReason())));
        }
        check(hr, "IDXGISwapChain::Present");

        stats_.drawCallsLastFrame = draws;
        ++stats_.framesPresented;
        moveToNextFrame();
    }

    void requestCapture() override { captureRequested_ = true; }

    bool takeCapture(std::vector<std::uint8_t>& rgba, int& width, int& height) override {
        if (!captureReady_) return false;
        rgba = std::move(capturePixels_);
        capturePixels_.clear();
        width = captureWidth_;
        height = captureHeight_;
        captureReady_ = false;
        return true;
    }

    std::string adapterName() const override { return adapterName_; }
    bool tearingSupported() const override { return tearing_; }
    RendererStats stats() const override {
        RendererStats s = stats_;
        s.textures = static_cast<std::uint32_t>(textures_.size());
        s.meshes = static_cast<std::uint32_t>(meshes_.size());
        return s;
    }

private:
    struct Frame {
        ComPtr<ID3D12CommandAllocator> allocator;
        ComPtr<ID3D12Resource> constants;
        std::uint8_t* constantsMapped = nullptr;
        UINT64 fenceValue = 0;
    };

    void createDevice(const RendererDesc& desc) {
        UINT factoryFlags = 0;
        if (desc.debugLayer) {
            ComPtr<ID3D12Debug> debug;
            if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug)))) {
                debug->EnableDebugLayer();
                factoryFlags |= DXGI_CREATE_FACTORY_DEBUG;
                log::info("D3D12 debug layer enabled");
            } else {
                log::warn("D3D12 debug layer requested but not installed "
                          "(Windows optional feature 'Graphics Tools')");
            }
        }
        check(CreateDXGIFactory2(factoryFlags, IID_PPV_ARGS(&factory_)), "CreateDXGIFactory2");

        ComPtr<IDXGIAdapter1> adapter;
        if (!desc.useSoftwareAdapter) {
            ComPtr<IDXGIFactory6> factory6;
            if (SUCCEEDED(factory_.As(&factory6))) {
                for (UINT i = 0;; ++i) {
                    ComPtr<IDXGIAdapter1> candidate;
                    if (factory6->EnumAdapterByGpuPreference(
                            i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                            IID_PPV_ARGS(&candidate)) == DXGI_ERROR_NOT_FOUND) {
                        break;
                    }
                    DXGI_ADAPTER_DESC1 d{};
                    candidate->GetDesc1(&d);
                    if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
                    if (SUCCEEDED(D3D12CreateDevice(candidate.Get(), D3D_FEATURE_LEVEL_11_0,
                                                    __uuidof(ID3D12Device), nullptr))) {
                        adapter = candidate;
                        break;
                    }
                }
            }
            if (!adapter) log::warn("no hardware D3D12 adapter found; falling back to WARP");
        }
        if (!adapter) {
            check(factory_->EnumWarpAdapter(IID_PPV_ARGS(&adapter)), "IDXGIFactory4::EnumWarpAdapter");
        }
        DXGI_ADAPTER_DESC1 d{};
        adapter->GetDesc1(&d);
        adapterName_ = narrow(d.Description);
        check(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device_)),
              "D3D12CreateDevice");

        D3D12_COMMAND_QUEUE_DESC q{};
        q.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        check(device_->CreateCommandQueue(&q, IID_PPV_ARGS(&queue_)), "CreateCommandQueue");

        check(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_)), "CreateFence");
        fenceEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!fenceEvent_) throw std::runtime_error("CreateEventW failed");
    }

    void createSwapChain(HWND hwnd) {
        if (!hwnd) throw std::runtime_error("renderer requires a window handle");

        BOOL allowTearing = FALSE;
        ComPtr<IDXGIFactory5> factory5;
        if (SUCCEEDED(factory_.As(&factory5)) &&
            SUCCEEDED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING,
                                                    &allowTearing, sizeof(allowTearing)))) {
            tearing_ = allowTearing == TRUE;
        }
        swapChainFlags_ = tearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u;

        DXGI_SWAP_CHAIN_DESC1 sc{};
        sc.Width = static_cast<UINT>(width_);
        sc.Height = static_cast<UINT>(height_);
        sc.Format = kBackBufferFormat;
        sc.SampleDesc.Count = 1;
        sc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sc.BufferCount = kFrameCount;
        sc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        sc.Flags = swapChainFlags_;

        ComPtr<IDXGISwapChain1> sc1;
        check(factory_->CreateSwapChainForHwnd(queue_.Get(), hwnd, &sc, nullptr, nullptr, &sc1),
              "CreateSwapChainForHwnd");
        factory_->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
        check(sc1.As(&swapChain_), "IDXGISwapChain3 query");
        frameIndex_ = swapChain_->GetCurrentBackBufferIndex();

        D3D12_DESCRIPTOR_HEAP_DESC rtv{};
        rtv.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        rtv.NumDescriptors = kFrameCount;
        check(device_->CreateDescriptorHeap(&rtv, IID_PPV_ARGS(&rtvHeap_)), "CreateDescriptorHeap(RTV)");
        rtvStride_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

        D3D12_DESCRIPTOR_HEAP_DESC dsv{};
        dsv.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
        dsv.NumDescriptors = 1;
        check(device_->CreateDescriptorHeap(&dsv, IID_PPV_ARGS(&dsvHeap_)), "CreateDescriptorHeap(DSV)");
    }

    void createFrameResources() {
        for (Frame& f : frames_) {
            check(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                  IID_PPV_ARGS(&f.allocator)),
                  "CreateCommandAllocator");
            f.constants = createUploadBuffer(static_cast<UINT64>(kConstantSlotSize) * kMaxDrawsPerFrame,
                                             nullptr);
            void* p = nullptr;
            const D3D12_RANGE noRead{0, 0};
            check(f.constants->Map(0, &noRead, &p), "constant buffer Map");
            f.constantsMapped = static_cast<std::uint8_t*>(p);
        }
        check(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                         frames_[frameIndex_].allocator.Get(), nullptr,
                                         IID_PPV_ARGS(&cmd_)),
              "CreateCommandList");
        check(cmd_->Close(), "initial command list Close");
    }

    void createPipeline() {
        D3D12_ROOT_PARAMETER params[2]{};
        params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        params[0].Descriptor.ShaderRegister = 0;
        params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
        D3D12_DESCRIPTOR_RANGE range{};
        range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        range.NumDescriptors = 1;
        range.BaseShaderRegister = 0;
        params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        params[1].DescriptorTable.NumDescriptorRanges = 1;
        params[1].DescriptorTable.pDescriptorRanges = &range;
        params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_STATIC_SAMPLER_DESC sampler{};
        sampler.Filter = D3D12_FILTER_ANISOTROPIC;
        sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        sampler.MaxAnisotropy = 8;
        sampler.MaxLOD = D3D12_FLOAT32_MAX;
        sampler.ShaderRegister = 0;
        sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_ROOT_SIGNATURE_DESC rs{};
        rs.NumParameters = 2;
        rs.pParameters = params;
        rs.NumStaticSamplers = 1;
        rs.pStaticSamplers = &sampler;
        rs.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

        ComPtr<ID3DBlob> blob, err;
        if (FAILED(D3D12SerializeRootSignature(&rs, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err))) {
            throw std::runtime_error("D3D12SerializeRootSignature failed");
        }
        check(device_->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(),
                                           IID_PPV_ARGS(&rootSignature_)),
              "CreateRootSignature");

        const ComPtr<ID3DBlob> vs = compile("VSMain", "vs_5_0");
        const ComPtr<ID3DBlob> ps = compile("PSMain", "ps_5_0");

        const D3D12_INPUT_ELEMENT_DESC layout[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,
             D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12,
             D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24,
             D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        };

        D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
        pso.pRootSignature = rootSignature_.Get();
        pso.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
        pso.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
        pso.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        pso.SampleMask = 0xFFFFFFFFu;
        pso.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        pso.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
        pso.RasterizerState.FrontCounterClockwise = TRUE;  // right-handed content
        pso.RasterizerState.DepthClipEnable = TRUE;
        pso.DepthStencilState.DepthEnable = TRUE;
        pso.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
        pso.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
        pso.InputLayout = {layout, static_cast<UINT>(std::size(layout))};
        pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        pso.NumRenderTargets = 1;
        pso.RTVFormats[0] = kBackBufferFormat;
        pso.DSVFormat = kDepthFormat;
        pso.SampleDesc.Count = 1;
        check(device_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&pso_)),
              "CreateGraphicsPipelineState");
    }

    void createSizeDependentResources() {
        D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvHeap_->GetCPUDescriptorHandleForHeapStart();
        for (UINT i = 0; i < kFrameCount; ++i) {
            check(swapChain_->GetBuffer(i, IID_PPV_ARGS(&backBuffers_[i])), "IDXGISwapChain::GetBuffer");
            device_->CreateRenderTargetView(backBuffers_[i].Get(), nullptr, rtv);
            rtv.ptr += rtvStride_;
        }

        D3D12_RESOURCE_DESC d{};
        d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        d.Width = static_cast<UINT64>(width_);
        d.Height = static_cast<UINT>(height_);
        d.DepthOrArraySize = 1;
        d.MipLevels = 1;
        d.Format = kDepthFormat;
        d.SampleDesc.Count = 1;
        d.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
        D3D12_CLEAR_VALUE cv{};
        cv.Format = kDepthFormat;
        cv.DepthStencil.Depth = 1.0f;
        const auto hp = heapProps(D3D12_HEAP_TYPE_DEFAULT);
        check(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d,
                                               D3D12_RESOURCE_STATE_DEPTH_WRITE, &cv,
                                               IID_PPV_ARGS(&depth_)),
              "CreateCommittedResource(depth)");
        device_->CreateDepthStencilView(depth_.Get(), nullptr,
                                        dsvHeap_->GetCPUDescriptorHandleForHeapStart());
    }

    void createUploadContext() {
        check(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&uploadAllocator_)),
              "CreateCommandAllocator(upload)");
        check(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, uploadAllocator_.Get(), nullptr,
                                         IID_PPV_ARGS(&uploadList_)),
              "CreateCommandList(upload)");
        check(uploadList_->Close(), "upload list initial Close");
        D3D12_DESCRIPTOR_HEAP_DESC h{};
        h.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        h.NumDescriptors = kMaxTextures;
        h.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        check(device_->CreateDescriptorHeap(&h, IID_PPV_ARGS(&srvHeap_)), "CreateDescriptorHeap(SRV)");
        srvStride_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    }

    ComPtr<ID3D12Resource> createUploadBuffer(UINT64 bytes, const void* initialData) {
        ComPtr<ID3D12Resource> res;
        const auto hp = heapProps(D3D12_HEAP_TYPE_UPLOAD);
        const auto bd = bufferDesc(bytes);
        check(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd,
                                               D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                               IID_PPV_ARGS(&res)),
              "CreateCommittedResource(upload buffer)");
        if (initialData) {
            void* p = nullptr;
            const D3D12_RANGE noRead{0, 0};
            check(res->Map(0, &noRead, &p), "upload buffer Map");
            std::memcpy(p, initialData, static_cast<size_t>(bytes));
            res->Unmap(0, nullptr);
        }
        return res;
    }

    void waitForFence(UINT64 value) {
        if (fence_->GetCompletedValue() >= value) return;
        check(fence_->SetEventOnCompletion(value, fenceEvent_), "SetEventOnCompletion");
        WaitForSingleObject(fenceEvent_, INFINITE);
    }

    void waitForGpu() {
        if (!queue_ || !fence_) return;
        const UINT64 value = ++fenceCounter_;
        check(queue_->Signal(fence_.Get(), value), "ID3D12CommandQueue::Signal");
        waitForFence(value);
    }

    void moveToNextFrame() {
        const UINT64 value = ++fenceCounter_;
        check(queue_->Signal(fence_.Get(), value), "ID3D12CommandQueue::Signal");
        frames_[frameIndex_].fenceValue = value;
        frameIndex_ = swapChain_->GetCurrentBackBufferIndex();
        // The allocator and constants for the next frame must be idle.
        waitForFence(frames_[frameIndex_].fenceValue);
    }

    int width_, height_;
    bool vsync_;
    bool tearing_ = false;
    bool warnedDrawLimit_ = false;
    UINT swapChainFlags_ = 0;
    std::string adapterName_;

    ComPtr<IDXGIFactory4> factory_;
    ComPtr<ID3D12Device> device_;
    ComPtr<ID3D12CommandQueue> queue_;
    ComPtr<IDXGISwapChain3> swapChain_;
    ComPtr<ID3D12DescriptorHeap> rtvHeap_, dsvHeap_;
    UINT rtvStride_ = 0;
    std::array<ComPtr<ID3D12Resource>, kFrameCount> backBuffers_;
    ComPtr<ID3D12Resource> depth_;
    std::array<Frame, kFrameCount> frames_;
    ComPtr<ID3D12GraphicsCommandList> cmd_;
    ComPtr<ID3D12RootSignature> rootSignature_;
    ComPtr<ID3D12PipelineState> pso_;
    ComPtr<ID3D12Fence> fence_;
    HANDLE fenceEvent_ = nullptr;
    UINT64 fenceCounter_ = 0;
    UINT frameIndex_ = 0;

    std::vector<Mesh> meshes_;
    MeshHandle cube_ = kInvalidMesh;
    std::vector<ComPtr<ID3D12Resource>> textures_;
    TextureHandle whiteTexture_ = kInvalidTexture;
    ComPtr<ID3D12DescriptorHeap> srvHeap_;
    UINT srvStride_ = 0;
    ComPtr<ID3D12CommandAllocator> uploadAllocator_;
    ComPtr<ID3D12GraphicsCommandList> uploadList_;
    RendererStats stats_;

    bool captureRequested_ = false;
    bool captureReady_ = false;
    int captureWidth_ = 0, captureHeight_ = 0;
    ComPtr<ID3D12Resource> captureBuffer_;
    std::vector<std::uint8_t> capturePixels_;
};

}  // namespace

std::unique_ptr<Renderer> Renderer::create(const RendererDesc& desc) {
    return std::make_unique<D3D12Renderer>(desc);
}

}  // namespace pb::render
