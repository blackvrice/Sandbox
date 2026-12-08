#pragma once
// GraphicsUI 프로그램의 창 frame (ADR-0285 · 0288) — 창 · 렌더러 · 글자 재기 · 그리기를 한곳에. 앱이 ImGui 를 모르게 한다.
//
//   창 프로그램 (GenesyraIDE · GenesyraHub — UiRenderer)
//     ImGui 없이 (기본)  글자 재기 = 글꼴 파일 (uihost::FontTextMeasure, loadUiTextFonts), 크기 = 창의 논리 크기, 배율 = 창의 DPI 배율 ×
//                        사용자 배율 (frame 마다 — 모니터를 옮기면 따라간다). 그리기 = 묶음 → 합성기 → GPU 층 (SdkRenderer) → 창 렌더러가
//                        바탕 위에 직접 덮는다 (UiRenderer::render 의 layer). 커서 = 앱이 준 모양 그대로.
//     ImGui 로 (대체)    GPU 층을 만들 수 없는 곳 (글리프 공급자가 없는 OS · GENESYRA_GUI_BRIDGE=1) 또는 GPU 층이 그리다 실패하면 — 예전 길:
//                        ImGuiLayer + GraphicsUiPresenter (과도기 브리지). 글자 재기는 그대로 글꼴 파일.
//   게임 창 (GenesyraClient · GenesyraStudio — GameLayer, ADR-0288)
//     같은 글자 재기 · 합성기 · GPU 층. 층에 그리기까지만 — 창에 놓기는 게임 렌더러 (IFrameRenderer::render 의 ui — 월드 위) 가
//     layerFrame() 으로 한다. 대체 길이 없다 (층이 없으면 UI 를 그리지 않는다 — 로그).
//   헤드리스 (렌더러 · 층 없음)  합치기까지만 (그리지 않는다 — 시험은 배치 · 묶음 수를 본다).
//
// 한 frame: beginFrame (events · dt → 논리 크기 · 배율) → 화면의 frame (그 크기 · 배율로) → add (묶음들 — 먼저 넣은 것이 아래) →
// endFrame (커서 → 그리기 → present / 층). 스레드: UI 스레드 하나.

#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <graphics-ui/core/render.hpp>

#include "foundation/types/Types.hpp"
#include "platform/common/PlatformEvent.hpp"
#include "platform/common/Window.hpp"
#include "uihost/FontTextMeasure.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::uihost {
class GuiImageStore;
}

namespace sbx::appshell {

class UiRenderer;
class GraphicsUiGpuLayer;
struct GpuLayerFrame;

// 게임 창의 층 (ADR-0288) — 게임 렌더러의 GPU 층 (IFrameRenderer::graphicsUi). nullptr = 헤드리스
struct GameLayer {
    GraphicsUiGpuLayer* gpu = nullptr;
};

struct GuiWindowHostDesc {
    std::filesystem::path font;                       // --font (비면 OS 기본 묶음)
    std::vector<std::filesystem::path> fallbackFonts; // 설정의 대체 글꼴
    std::string logTag = "ui";
    f32 uiScale = 1.f; // 사용자 UI 배율 (client.json uiScale) — 창의 DPI 배율에 곱한다
};

struct GuiWindowFrame {
    graphics_ui::core::LayoutSize logical; // 창의 논리 크기 (화면 frame 에 준다)
    f32 scale = 1.f;                       // 논리 / UI 단위 (UiHost::setScale)
};

struct GuiWindowStats {
    bool drawn = false;  // 이번 frame 을 창에 그렸다
    bool imgui = false;  // ImGui 길로 (대체)
    usize segments = 0;  // 합친 묶음 수
    usize draws = 0;     // 그리기 명령 수
    u32 drawCalls = 0;   // GPU 층의 그리기 호출
    usize droppedImages = 0;
};

class GuiWindowHost {
public:
    // renderer 가 없으면 헤드리스 (그리지 않는다). renderer · window 는 host 보다 오래 산다
    GuiWindowHost(platform::IWindow& window, UiRenderer* renderer, GuiWindowHostDesc desc = {});
    // 게임 창 — 층에 그리기까지 (창에 놓기는 부르는 쪽 — layerFrame). layer · window 는 host 보다 오래 산다
    GuiWindowHost(platform::IWindow& window, GameLayer layer, GuiWindowHostDesc desc = {});
    ~GuiWindowHost();
    GuiWindowHost(const GuiWindowHost&) = delete;
    GuiWindowHost& operator=(const GuiWindowHost&) = delete;

    [[nodiscard]] const uihost::FontTextMeasure& textMeasure() const noexcept;
    [[nodiscard]] const std::string& fontName() const noexcept;
    // 이번 frame 의 논리 크기 · 배율 (beginFrame 이 정한다)
    [[nodiscard]] const GuiWindowFrame& frame() const noexcept;
    [[nodiscard]] bool imgui() const noexcept; // 지금 ImGui 길인가
    // 마지막으로 그린 길 ("GraphicsUI SdkRenderer · D3D12 · … (ImGui 없이)" · "ImGui 브리지 …" · "헤드리스 — 그리지 않는다")
    [[nodiscard]] const std::string& path() const noexcept;
    void setImages(const uihost::GuiImageStore* images) noexcept;

    GuiWindowFrame beginFrame(std::span<const platform::PlatformEvent> events, f64 dtSeconds);
    void add(std::span<const graphics_ui::core::RenderCommand> commands, graphics_ui::core::LayoutPoint origin = {});
    void add(const graphics_ui::core::DisplayList& list, graphics_ui::core::LayoutPoint origin = {});
    GuiWindowStats endFrame(platform::CursorShape cursor);
    // 게임 창: 마지막 endFrame 이 그린 층 (창에 놓을 것 — 다음 beginFrame 까지). 그리지 않았으면 nullptr
    [[nodiscard]] const GpuLayerFrame* layerFrame() const noexcept;

    // 이 실행이 그린 화면 이름 (처음 그린 차례, 한 번씩 — 끝 보고의 "UI 화면:" · 시험이 개발 창이 없는지 본다)
    void markShown(std::string_view name);
    [[nodiscard]] const std::vector<std::string>& shown() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace sbx::appshell
