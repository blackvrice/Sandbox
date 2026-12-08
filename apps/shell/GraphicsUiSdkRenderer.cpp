#include "apps/shell/GraphicsUiSdkRenderer.hpp"

#include <cstring>
#include <format>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(SBX_HAS_GRAPHICS_UI_SDK) && SBX_HAS_GRAPHICS_UI_SDK
#include <graphics-ui/sdk/external_context.hpp>
#include <graphics-ui/sdk/renderer.hpp>

#include "render/graphics_sdk/GraphicsSdkUiBridge.hpp"
#endif

namespace sbx::appshell {

namespace gui = graphics_ui::core;

#if defined(SBX_HAS_GRAPHICS_UI_SDK) && SBX_HAS_GRAPHICS_UI_SDK

namespace sdk = graphics_ui::sdk;

namespace {

Error toError(const sdk::Error& e, std::string_view what) {
    const ErrorCode code = e.code == sdk::ErrorCode::unsupported_backend || e.code == sdk::ErrorCode::unsupported_target ||
                                   e.code == sdk::ErrorCode::unsupported_capability || e.code == sdk::ErrorCode::unsupported_command
                               ? ErrorCode::Unsupported
                           : e.code == sdk::ErrorCode::invalid_argument ? ErrorCode::InvalidArgument
                                                                        : ErrorCode::Unknown;
    return Error{code, std::format("{}: GraphicsUI SdkRenderer 오류 {} — {}", what, static_cast<int>(e.code), e.message)};
}

} // namespace

struct GraphicsUiSdkRenderer::Impl {
    // 올리는 중인 그림 — 그 펜스가 끝날 때까지 기록 · 스테이징 버퍼를 쥔다
    struct Upload {
        std::unique_ptr<gfx::CommandList> list;
        gfx::BufferPtr staging;
        gfx::Fence fence;
    };

    rhi::IRenderDevice& device;
    std::unique_ptr<sdk::Renderer> renderer;
    std::string adapter;
    std::string_view backend;
    std::shared_ptr<gfx::Device> gfxDevice;
    std::unordered_map<u64, gfx::TexturePtr> images; // ImageHandle::value → 텍스처
    std::vector<Upload> uploads;

    void collectUploads() {
        if (uploads.empty()) {
            return;
        }
        const auto done = gfxDevice->queue().completedValue();
        if (!done) {
            return;
        }
        std::erase_if(uploads, [&](const Upload& u) { return u.fence.value <= *done; });
    }

    explicit Impl(rhi::IRenderDevice& d) noexcept : device(d) {}
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;
    ~Impl() {
        // 올리는 중인 기록은 GPU 가 끝낸 뒤 놓는다 (렌더러 · 장치보다 먼저 — 멤버는 거꾸로 지워진다)
        for (const Upload& u : uploads) {
            (void)gfxDevice->queue().wait(u.fence);
        }
    }
};

Expected<std::unique_ptr<GraphicsUiSdkRenderer>> GraphicsUiSdkRenderer::create(rhi::IRenderDevice& device) {
    std::shared_ptr<gfx::Device> shared = rhi::graphics_sdk::shareGraphicsSdkDevice(device);
    if (!shared) {
        return makeError(ErrorCode::Unsupported, "GraphicsUI SdkRenderer: GraphicsSDK 장치가 아니다 (또는 장치 손실)");
    }
    // 장치의 백엔드를 그대로 요청한다 (ADR-0282). 업스트림 4906ae6 의 외부 장치 경로 = D3D12 · Vulkan — Metal 은 createExternal 이
    // unsupported_backend 로 거절해 (업스트림 P11-06 전) 부른 쪽이 과도기 ImGui 브리지로 간다. D3D12 밖은 아직 미검증 (사용자 결정 —
    // 업스트림이 Vulkan · macOS 를 검증한 뒤 확인한다)
    sdk::Backend backend = sdk::Backend::d3d12;
    switch (shared->caps().backend) {
    case gfx::Backend::D3D12: backend = sdk::Backend::d3d12; break;
    case gfx::Backend::Vulkan: backend = sdk::Backend::vulkan; break;
    case gfx::Backend::Metal: backend = sdk::Backend::metal; break;
    default: return makeError(ErrorCode::Unsupported, "GraphicsUI SdkRenderer: 이 GraphicsSDK 백엔드를 모른다");
    }
    std::string adapter = shared->caps().adapterName;
    // 외부 장치의 어댑터 종류를 그대로 요청한다 (WARP 같은 소프트웨어 어댑터 — 렌더러가 장치와 다르면 wrong_device 로 거절)
    const bool software = shared->caps().softwareAdapter;
    sdk::ExternalDeviceContext context;
    context.queue = &shared->queue(); // 계약: 정확히 그 장치의 그래픽 큐 — Genesyra 의 그래픽 큐와 같은 큐라 제출 순서가 이어진다
    std::shared_ptr<gfx::Device> keep = shared; // 그림 업로드 (uploadImage) 가 같은 장치 · 큐를 쓴다
    context.device = std::move(shared);
    context.submission_owner = sdk::SubmissionOwner::renderer; // 렌더러가 스스로 제출한다 (호스트 콜백 없음)
    sdk::Options options;
    options.backend = backend;
    options.adapter_class = software ? sdk::AdapterClass::software : sdk::AdapterClass::hardware;
    options.surface = sdk::SurfaceKind::offscreen; // 외부 모드는 오프스크린 타깃만 (스왑체인은 호스트 것)
    auto made = sdk::Renderer::createExternal(std::move(context), options);
    if (!made) {
        return std::unexpected(toError(made.error(), "Renderer::createExternal"));
    }
    const std::string_view name = backend == sdk::Backend::vulkan ? "Vulkan" : backend == sdk::Backend::metal ? "Metal" : "D3D12";
    auto impl = std::make_unique<Impl>(device);
    impl->renderer = std::move(*made);
    impl->adapter = std::move(adapter);
    impl->backend = name;
    impl->gfxDevice = std::move(keep);
    return std::unique_ptr<GraphicsUiSdkRenderer>(new GraphicsUiSdkRenderer(std::move(impl)));
}

Expected<void> GraphicsUiSdkRenderer::registerFont(gui::FontId id, std::string_view family) {
    if (auto r = m_impl->renderer->registerFont(id, family); !r) {
        return std::unexpected(toError(r.error(), "Renderer::registerFont"));
    }
    return {};
}

Expected<SdkUiFrame> GraphicsUiSdkRenderer::render(const gui::DisplayList& list, rhi::RhiTexture target, gui::RenderColor clear,
                                                   f32 scale) {
    const auto resolved = rhi::graphics_sdk::resolveGraphicsSdkTarget(m_impl->device, target);
    if (!resolved) {
        return makeError(ErrorCode::InvalidArgument, "GraphicsUI SdkRenderer: 대상이 이 장치의 텍스처가 아니다");
    }
    if (resolved->format != gfx::Format::RGBA8UNorm) {
        return makeError(ErrorCode::Unsupported, "GraphicsUI SdkRenderer: 대상은 RGBA8 이어야 한다 (업스트림 외부 타깃 계약)");
    }
    sdk::ExternalRenderTarget out;
    out.texture = resolved->texture;
    out.final_state = gfx::ResourceState::ShaderRead;
    sdk::DisplayListOptions options;
    options.dpi_scale = scale > 0.f ? static_cast<double>(scale) : 1.0;
    auto receipt = m_impl->renderer->submitExternalFrame(list, out, clear, options);
    if (!receipt) {
        return std::unexpected(toError(receipt.error(), "Renderer::submitExternalFrame"));
    }
    // 렌더러가 GraphicsSDK 로 직접 전이했다 — Genesyra RHI 의 상태 추적 (다음 배리어의 before) 을 맞춘다
    (void)rhi::graphics_sdk::noteExternalTextureState(m_impl->device, target, rhi::ResourceState::ShaderRead);
    SdkUiFrame frame;
    frame.width = receipt->width;
    frame.height = receipt->height;
    frame.treeRevision = receipt->tree_revision;
    frame.drawCalls = receipt->statistics.draw_calls;
    frame.submissions = receipt->statistics.submissions;
    return frame;
}

Expected<gui::ImageHandle> GraphicsUiSdkRenderer::uploadImage(u32 width, u32 height, std::span<const u8> rgba) {
    Impl& m = *m_impl;
    m.collectUploads();
    if (width == 0 || height == 0 || rgba.size() != static_cast<usize>(width) * height * 4) {
        return makeError(ErrorCode::InvalidArgument, "GraphicsUI SdkRenderer: 그림 크기와 바이트 수가 맞지 않다");
    }
    const auto sdkError = [](const gfx::Error& e, std::string_view what) {
        return Error{ErrorCode::Unknown, std::format("GraphicsUI 그림 올리기 — {}: {}", what, e.message)};
    };
    gfx::TextureDesc td;
    td.width = width;
    td.height = height;
    td.format = gfx::Format::RGBA8UNorm; // 업스트림 외부 그림 계약 — 단일 샘플 RGBA8 2D
    auto texture = m.gfxDevice->createTexture(td);
    if (!texture) {
        return std::unexpected(sdkError(texture.error(), "createTexture"));
    }
    // 스테이징 — 줄 간격은 GraphicsSDK 의 이식 가능한 영역 복사 계약 (256 바이트 배수, TextureCopyRegion)
    const usize rowBytes = static_cast<usize>(width) * 4;
    const u32 pitch = static_cast<u32>((rowBytes + 255) / 256 * 256);
    const u64 size = static_cast<u64>(pitch) * height;
    auto staging = m.gfxDevice->createBuffer(gfx::BufferDesc{size, gfx::Memory::Upload, false, false});
    if (!staging) {
        return std::unexpected(sdkError(staging.error(), "createBuffer"));
    }
    std::vector<std::byte> bytes(static_cast<usize>(size));
    for (u32 y = 0; y < height; ++y) {
        std::memcpy(bytes.data() + static_cast<usize>(y) * pitch, rgba.data() + y * rowBytes, rowBytes);
    }
    gfx::TextureCopyRegion region;
    region.bufferRowPitch = pitch;
    region.width = width;
    region.height = height;
    if (auto w = (*staging)->write(0, bytes); !w) {
        return std::unexpected(sdkError(w.error(), "Buffer::write"));
    }
    auto list = m.gfxDevice->createCommandList(gfx::QueueType::Graphics);
    if (!list) {
        return std::unexpected(sdkError(list.error(), "createCommandList"));
    }
    gfx::CommandList& cl = **list;
    gfx::Result<void> step = cl.begin();
    if (step) {
        step = cl.transition(*texture, gfx::ResourceState::CopyDestination);
    }
    if (step) {
        step = cl.copyBufferToTextureRegion(*staging, *texture, region);
    }
    if (step) {
        step = cl.transition(*texture, gfx::ResourceState::ShaderRead);
    }
    if (step) {
        step = cl.end();
    }
    if (!step) {
        return std::unexpected(sdkError(step.error(), "업로드 기록"));
    }
    auto fence = m.gfxDevice->queue().submit(cl);
    if (!fence) {
        return std::unexpected(sdkError(fence.error(), "CommandQueue::submit"));
    }
    m.uploads.push_back({std::move(*list), std::move(*staging), *fence});
    auto handle = m.renderer->registerExternalImage(*texture);
    if (!handle) {
        return std::unexpected(toError(handle.error(), "Renderer::registerExternalImage"));
    }
    m.images.emplace(handle->value, std::move(*texture));
    return *handle;
}

void GraphicsUiSdkRenderer::releaseImage(const gui::ImageHandle& image) {
    if (m_impl->images.erase(image.value) != 0) {
        (void)m_impl->renderer->unregisterExternalImage(image); // 이미 낡은 핸들 (장치 교체) 이면 할 일이 없다
    }
}

usize GraphicsUiSdkRenderer::images() const noexcept {
    return m_impl->images.size();
}

std::string GraphicsUiSdkRenderer::status() const {
    return std::format("GraphicsUI SdkRenderer · {} · {}", m_impl->backend, m_impl->adapter);
}

#else // SDK 렌더러가 없는 빌드 (설치본 SDK — cmake/SbxGraphicsUiSdk.cmake)

struct GraphicsUiSdkRenderer::Impl {};

Expected<std::unique_ptr<GraphicsUiSdkRenderer>> GraphicsUiSdkRenderer::create(rhi::IRenderDevice&) {
    return makeError(ErrorCode::Unsupported, "GraphicsUI SdkRenderer 가 이 빌드에 없다 (함께 빌드한 GraphicsSDK 만 — ADR-0256 · ADR-0282)");
}

Expected<void> GraphicsUiSdkRenderer::registerFont(gui::FontId, std::string_view) {
    return makeError(ErrorCode::Unsupported, "GraphicsUI SdkRenderer 가 이 빌드에 없다");
}

Expected<SdkUiFrame> GraphicsUiSdkRenderer::render(const gui::DisplayList&, rhi::RhiTexture, gui::RenderColor, f32) {
    return makeError(ErrorCode::Unsupported, "GraphicsUI SdkRenderer 가 이 빌드에 없다");
}

Expected<gui::ImageHandle> GraphicsUiSdkRenderer::uploadImage(u32, u32, std::span<const u8>) {
    return makeError(ErrorCode::Unsupported, "GraphicsUI SdkRenderer 가 이 빌드에 없다");
}

void GraphicsUiSdkRenderer::releaseImage(const gui::ImageHandle&) {}

usize GraphicsUiSdkRenderer::images() const noexcept {
    return 0;
}

std::string GraphicsUiSdkRenderer::status() const {
    return "GraphicsUI SdkRenderer 없음";
}

#endif

GraphicsUiSdkRenderer::GraphicsUiSdkRenderer(std::unique_ptr<Impl> impl) noexcept : m_impl(std::move(impl)) {}
GraphicsUiSdkRenderer::~GraphicsUiSdkRenderer() = default;

} // namespace sbx::appshell
