#pragma once
// GraphicsUI 화면 한 frame 의 그리기 묶음 → 창 (UI-R1-10, ADR-0282). 화면 (Studio 홈 · 설정 · 작업 공간, IDE, Hub) 은 묶음을 add 하고
// present 한 번 — GPU 층 (GraphicsUiGpuLayer — SdkRenderer) 이 있으면 묶음을 DisplayList 하나로 합쳐 (uihost::DisplayListComposer)
// 텍스처에 그리고 ImGui 배경 그리기 목록에 이미지 하나로 놓는다. 층이 없거나 (Metal · 글리프 공급자 없음 · GENESYRA_GUI_BRIDGE) 그리기에
// 실패하면 같은 합친 목록을 과도기 브리지 (GraphicsUiImGuiBridge) 로 — 한 번 실패하면 그 presenter 는 브리지로 남는다 (경고 한 번).
//
// 좌표: begin 의 logical = ImGui 논리 크기 (DisplaySize), scale = 논리 / UI 단위 (UiHost::setScale). 묶음의 origin 은 UI 단위.
// 텍스처 픽셀 = logical × ImGui 프레임버퍼 배율. 스레드: UI 스레드, ImGui 프레임 안 (NewFrame ~ Render).

#include <span>
#include <string>

#include <graphics-ui/core/render.hpp>

#include "apps/shell/GraphicsUiImGuiBridge.hpp"
#include "foundation/types/Types.hpp"
#include "uihost/DisplayListComposer.hpp"

namespace sbx::uihost {
class GuiImageStore;
}

struct ImDrawList;

namespace sbx::appshell {

class GraphicsUiGpuLayer;

struct GuiPresentStats {
    bool gpu = false; // GPU 층으로 그렸다 (아니면 브리지)
    usize segments = 0;
    usize draws = 0;
    u32 drawCalls = 0;     // GPU 층 — SdkRenderer 의 그리기 호출
    usize droppedImages = 0; // 이번 frame — 아직 올리지 못한 그림의 DrawImage (GPU 층)
    GuiBridgeStats bridge; // 브리지 — 명령 수
};

class GraphicsUiPresenter {
public:
    // 창 렌더러의 GPU 층 (없으면 nullptr — 브리지). 렌더러가 층을 지우기 전에 nullptr 로 (또는 presenter 를 먼저 지운다)
    void setGpu(GraphicsUiGpuLayer* gpu) noexcept;
    [[nodiscard]] bool gpu() const noexcept { return m_gpu != nullptr && !m_gpuFailed; }

    // 화면의 그림 저장소 (ADR-0283 — 패널의 DrawImage 핸들). 없으면 DrawImage 를 그리지 않는다. 저장소는 presenter 보다 오래 산다
    void setImages(const uihost::GuiImageStore* images) noexcept { m_images = images; }

    void begin(graphics_ui::core::LayoutSize logical, f32 scale);
    void add(std::span<const graphics_ui::core::RenderCommand> commands, graphics_ui::core::LayoutPoint origin = {});
    void add(const graphics_ui::core::DisplayList& list, graphics_ui::core::LayoutPoint origin = {});
    // 합쳐 그린다 — bg = ImGui 배경 그리기 목록 (ImGui::GetBackgroundDrawList)
    GuiPresentStats present(ImDrawList& bg);

    // 마지막 present 가 어느 길로 그렸나 ("GraphicsUI SdkRenderer · D3D12 · …" · "ImGui 브리지 (…)")
    [[nodiscard]] const std::string& path() const noexcept { return m_path; }

private:
    uihost::DisplayListComposer m_composer;
    GuiBridgeImages m_bridgeImages;
    const uihost::GuiImageStore* m_images = nullptr;
    GraphicsUiGpuLayer* m_gpu = nullptr;
    bool m_gpuFailed = false;
    graphics_ui::core::LayoutSize m_logical{};
    f32 m_scale = 1.f;
    std::string m_path;
};

} // namespace sbx::appshell
