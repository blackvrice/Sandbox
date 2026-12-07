#include "apps/shell/GraphicsUiSdkRenderer.hpp"

#include <format>
#include <utility>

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
    rhi::IRenderDevice& device;
    std::unique_ptr<sdk::Renderer> renderer;
    std::string adapter;
};

Expected<std::unique_ptr<GraphicsUiSdkRenderer>> GraphicsUiSdkRenderer::create(rhi::IRenderDevice& device) {
    std::shared_ptr<gfx::Device> shared = rhi::graphics_sdk::shareGraphicsSdkDevice(device);
    if (!shared) {
        return makeError(ErrorCode::Unsupported, "GraphicsUI SdkRenderer: GraphicsSDK 장치가 아니다 (또는 장치 손실)");
    }
    if (shared->caps().backend != gfx::Backend::D3D12) {
        // 업스트림 1.0.0 의 제품 경로는 D3D12 만 (Vulkan P11-05 · Metal P11-06) — 그 밖은 과도기 ImGui 브리지
        return makeError(ErrorCode::Unsupported, "GraphicsUI SdkRenderer: D3D12 장치에서만 (업스트림 1.0.0)");
    }
    std::string adapter = shared->caps().adapterName;
    // 외부 장치의 어댑터 종류를 그대로 요청한다 (WARP 같은 소프트웨어 어댑터 — 렌더러가 장치와 다르면 wrong_device 로 거절)
    const bool software = shared->caps().softwareAdapter;
    sdk::ExternalDeviceContext context;
    context.queue = &shared->queue(); // 계약: 정확히 그 장치의 그래픽 큐 — Genesyra 의 그래픽 큐와 같은 큐라 제출 순서가 이어진다
    context.device = std::move(shared);
    context.submission_owner = sdk::SubmissionOwner::renderer; // 렌더러가 스스로 제출한다 (호스트 콜백 없음)
    sdk::Options options;
    options.backend = sdk::Backend::d3d12;
    options.adapter_class = software ? sdk::AdapterClass::software : sdk::AdapterClass::hardware;
    options.surface = sdk::SurfaceKind::offscreen; // 외부 모드는 오프스크린 타깃만 (스왑체인은 호스트 것)
    auto made = sdk::Renderer::createExternal(std::move(context), options);
    if (!made) {
        return std::unexpected(toError(made.error(), "Renderer::createExternal"));
    }
    auto impl = std::make_unique<Impl>(Impl{device, std::move(*made), std::move(adapter)});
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

std::string GraphicsUiSdkRenderer::status() const {
    return std::format("GraphicsUI SdkRenderer · D3D12 · {}", m_impl->adapter);
}

#else // SDK 렌더러가 없는 빌드 (Windows 밖 · 설치본 SDK — cmake/SbxGraphicsUiSdk.cmake)

struct GraphicsUiSdkRenderer::Impl {};

Expected<std::unique_ptr<GraphicsUiSdkRenderer>> GraphicsUiSdkRenderer::create(rhi::IRenderDevice&) {
    return makeError(ErrorCode::Unsupported, "GraphicsUI SdkRenderer 가 이 빌드에 없다 (Windows · 함께 빌드한 GraphicsSDK 만 — ADR-0256)");
}

Expected<void> GraphicsUiSdkRenderer::registerFont(gui::FontId, std::string_view) {
    return makeError(ErrorCode::Unsupported, "GraphicsUI SdkRenderer 가 이 빌드에 없다");
}

Expected<SdkUiFrame> GraphicsUiSdkRenderer::render(const gui::DisplayList&, rhi::RhiTexture, gui::RenderColor, f32) {
    return makeError(ErrorCode::Unsupported, "GraphicsUI SdkRenderer 가 이 빌드에 없다");
}

std::string GraphicsUiSdkRenderer::status() const {
    return "GraphicsUI SdkRenderer 없음";
}

#endif

GraphicsUiSdkRenderer::GraphicsUiSdkRenderer(std::unique_ptr<Impl> impl) noexcept : m_impl(std::move(impl)) {}
GraphicsUiSdkRenderer::~GraphicsUiSdkRenderer() = default;

} // namespace sbx::appshell
