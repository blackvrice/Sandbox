#pragma once
// 창 UI 앱의 렌더러 (IDE-P2-04, ADR-0217 — APP-E-01 에 apps/ide 에서 앱 셸로 옮겼다: GenesyraIDE · GenesyraHub 가 같이, ADR-0246) — 바탕 지우기 + UI 한 패스. 월드 렌더러 (스프라이트 · 지형 · 에셋 아틀라스) 를 만들지 않는다.
// UI: GraphicsUI 화면은 GPU 층 (graphicsUi — SdkRenderer 가 그린 텍스처). ImGui 를 붙이지 않은 창 (ADR-0285 — GuiWindowHost 의 기본) 은
// render 의 layer 를 바탕 위에 직접 덮고 (render::TextureOverlayPass), ImGui 를 붙인 창은 그 텍스처를 ImGui 이미지로 놓는다 (UI-R1-10 ·
// ADR-0282). 층이 없으면 과도기 경로 (GraphicsUI 그리기 → ImDrawList → render::ImGuiRenderer).

#include <memory>
#include <string>

#include "foundation/types/Error.hpp"
#include "platform/common/Window.hpp"

struct ImDrawData;
struct ImGuiIO;
struct ImGuiPlatformIO;

namespace sbx::appshell {

class GraphicsUiGpuLayer;
struct GpuLayerFrame;

class UiRenderer {
public:
    virtual ~UiRenderer() = default;
    virtual void resize(u32 width, u32 height) = 0;
    // 바탕을 지우고 → layer (있으면 — ImGui 없이 그린 GPU 층 텍스처, 곱하지 않은 알파로 덮는다) → ui (ImGui, 있으면) → present
    virtual void render(ImDrawData* ui, const GpuLayerFrame* layer) = 0;
    void render(ImDrawData* ui) { render(ui, nullptr); }
    virtual bool attachImGui(ImGuiIO& io, ImGuiPlatformIO& platformIo) = 0;
    virtual void detachImGui(ImGuiPlatformIO& platformIo) = 0;
    [[nodiscard]] virtual std::string status() const = 0; // "D3D12 · NVIDIA …"
    // GraphicsUI 화면을 그릴 GPU 층 (UI-R1-10, ADR-0282), 없으면 nullptr (과도기 브리지). 처음 부를 때 만든다 — ImGui 를 붙였으면 그 렌더러에
    // 텍스처를 걸고, 아니면 ImGui 없이 (ADR-0285 — render 의 layer 로 놓는다). attachImGui · detachImGui 가 지운다 (다음에 다시 만든다)
    [[nodiscard]] virtual GraphicsUiGpuLayer* graphicsUi() { return nullptr; }
};

// 이 빌드의 기본 렌더 백엔드로. 백엔드가 없으면 Unsupported
[[nodiscard]] Expected<std::unique_ptr<UiRenderer>> createUiRenderer(platform::IWindow& window, bool vsync);

} // namespace sbx::appshell
