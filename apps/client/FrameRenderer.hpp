#pragma once
// Application ↔ 렌더러 경계. Application 은 RHI 를 모른다 — 단위 테스트가 가짜 렌더러를 끼운다.
// ClientRenderer — RenderWorld 가 오면 render::Renderer(아틀라스 스프라이트)로 그리고, 없으면(홈 · 메뉴) 고정 바탕색으로
// 지운다 (Phase 7B 의 데모 삼각형은 ADR-0216 에서 지웠다).
// UI (ADR-0288 — ImGui 대신): GraphicsUI GPU 층 (graphicsUi — SdkRenderer 가 그린 창 크기 텍스처) 을 월드 위에 덮는다
// (render::TextureOverlayPass — 곱하지 않은 알파, 작업 공간의 통과 영역은 월드가 비친다), 패널용 info().

#include <filesystem>
#include <memory>
#include <string>

#include "foundation/job/JobSystem.hpp"
#include "foundation/types/Error.hpp"
#include "platform/common/Window.hpp"
#include "render/renderer/RenderWorld.hpp"
#include "render/renderer/Renderer.hpp"
#include "render/rhi/RenderDevice.hpp"

namespace sbx::render {
class AssetManager;
}
namespace sbx::appshell {
class GraphicsUiGpuLayer;
struct GpuLayerFrame;
}

namespace sbx::client {

// 마지막 프레임에 덮은 GraphicsUI 층
struct FrameUiStats {
    bool layer = false; // 층을 덮었다
    u32 width = 0;
    u32 height = 0;
    u32 drawCalls = 0; // 층을 그린 GPU 호출 (SdkRenderer)
};

// 패널(통계)이 보는 렌더러 상태 — 마지막 프레임 기준
struct FrameRendererInfo {
    std::string backend; // "D3D12"
    std::string adapter;
    bool software = false;
    bool vsync = false;
    f64 fps = 0;
    bool drewWorld = false;
    render::RendererStats world; // drewWorld 일 때
    FrameUiStats ui;
    rhi::DeviceStats device;
};

class IFrameRenderer {
public:
    virtual ~IFrameRenderer() = default;
    // 창의 픽셀 크기가 바뀌었다 (Resized 이벤트)
    virtual void resize(u32 width, u32 height) = 0;
    // 한 프레임을 그리고 표시한다. timeSeconds 는 앱 시간 (애니메이션용). world 가 없으면 메뉴 화면.
    // ui 가 있으면 맨 위에 덮는다 (graphicsUi 층이 그린 텍스처 — GuiWindowHost::layerFrame)
    virtual void render(f64 timeSeconds, const render::RenderWorld* world, const appshell::GpuLayerFrame* ui = nullptr) = 0;
    // 제목 줄에 붙일 한 줄 ("D3D12 · 60 fps")
    [[nodiscard]] virtual std::string status() const = 0;
    // 스프라이트 에셋 (머티리얼이 요청한다). 그릴 수 없는 렌더러면 nullptr
    [[nodiscard]] virtual render::AssetManager* assets() noexcept { return nullptr; }
    [[nodiscard]] virtual FrameRendererInfo info() const { return {}; }
    // GraphicsUI 화면을 그릴 GPU 층 (UI-R1-10 · ADR-0282, ImGui 없이 — ADR-0288). 처음 부를 때 만든다. 만들 수 없으면 nullptr —
    // 그때 UI 를 그리지 않는다 (글리프 공급자가 없는 OS · 로그)
    [[nodiscard]] virtual appshell::GraphicsUiGpuLayer* graphicsUi() { return nullptr; }
};

struct RendererOptions {
    rhi::BackendType backend = rhi::BackendType::Auto; // --rhi
    bool debugLayer = false;                           // --rhi-debug
    bool gpuValidation = false;
    bool warp = false;
    bool allowFeatureLevel11 = false;
    bool vsync = true;
    u32 framesInFlight = 2;
    std::filesystem::path assetRoot; // 스프라이트 PNG 의 루트 (assets/)
    JobSystem* jobs = nullptr;       // 디코드 Worker (없으면 그 자리에서)
};

// 이 빌드의 렌더 백엔드로 ClientRenderer 를 만든다. 백엔드가 없는 OS 는 Unsupported.
// 셰이더가 없는 빌드면 스프라이트 없이 지우기만 하는 렌더러가 된다 (로그 경고).
[[nodiscard]] Expected<std::unique_ptr<IFrameRenderer>> createClientRenderer(platform::IWindow& window,
                                                                             const RendererOptions& options);

} // namespace sbx::client
