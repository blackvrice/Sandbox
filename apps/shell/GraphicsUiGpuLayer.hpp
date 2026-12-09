#pragma once
// 창 렌더러 하나의 GraphicsUI GPU 층 (UI-R1-10, ADR-0282) — GraphicsUI 화면을 GraphicsUI 의 GPU 렌더러 (SdkRenderer — Genesyra 의
// GraphicsSDK 장치 · 큐를 빌린다) 로 창 크기 RGBA8 텍스처에 그린다. 창에 놓기는 그 창의 렌더러가 (UiRenderer::render · 게임 렌더러 —
// render::TextureOverlayPass, ADR-0285 · 0288).
//
// 투명: 텍스처는 투명으로 지운다. SdkRenderer 의 결과는 곱하지 않은 RGBA (resolve 셰이더) 라 알파 혼합으로 그대로 합성된다 —
// 작업 공간의 통과 영역 (월드가 비치는 곳) 이 그대로 비친다.
// 순서: SdkRenderer 는 render 안에서 같은 그래픽 큐에 제출한다 → 그 뒤 창 렌더러의 프레임 (이 텍스처를 읽는 패스) 이 같은 큐에 —
// 큐 순서 · 렌더러의 배리어가 쓰기 → 읽기를 잇는다. 다음 frame 의 쓰기도 앞 프레임의 읽기 뒤 (같은 큐).
// 글꼴: FontId 1 = 이 OS 의 UI 글꼴 후보 가운데 처음 등록되는 것 (systemUiFonts). 창 호스트가 재기 사슬의 바탕 (--font · client.json
// fonts 의 첫째) 을 useFont 로 알리면 그 파일의 가족 이름으로 등록해 (2 부터) 그것으로 그린다 — SdkRenderer 는 설치된 가족 이름만
// 받으므로, 등록하지 못하면 (설치 안 된 파일 · 이름 표 없음) FontId 1 로 그리고 호스트가 그 파일로 다시 잰다 (재기 = 그리기 — PR #6 리뷰).
// 크기 기준이 달라 (Genesyra 의 글자 크기 = 줄 높이 — FontTextMeasure, SdkRenderer = em) 그 글꼴의 textEmScale 을 합성기에 건다.
//
// 어디서 되나: SdkRenderer 가 장치의 백엔드를 받는 곳 (D3D12 · Vulkan · Metal — ADR-0286) + 글리프 공급자가 있는 OS (Windows —
// DirectWrite, macOS — CoreText). 그 밖 (Linux 글자) 은 create 가 Unsupported → 그 창은 UI 없이 (ADR-0289 — 대체 길 없음). D3D12 밖은
// 미검증 (사용자 결정 — 업스트림이 Vulkan · macOS 를 검증한 뒤 확인한다).
// 스레드: UI 스레드 (만든 스레드 — SdkRenderer 계약).

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include <graphics-ui/core/render.hpp>

#include "foundation/types/Error.hpp"
#include "foundation/types/Types.hpp"
#include "render/rhi/RhiTypes.hpp"

namespace sbx::rhi {
class IRenderDevice;
}
namespace sbx::uihost {
class GuiImageStore;
}

namespace sbx::appshell {

struct GpuLayerFrame {
    rhi::RhiTexture target; // 그린 텍스처 (ShaderRead) — 창 렌더러가 덮는다 (ADR-0285 · 0288)
    u32 width = 0;
    u32 height = 0;
    u32 drawCalls = 0;
};

// 층이 그리는 글꼴 (useFont 의 결과)
struct GpuLayerFont {
    graphics_ui::core::FontId id = 1;
    std::string family;
    std::filesystem::path file; // 재기에 쓸 파일 — 비면 모른다 (그 OS 의 기본 파일이 없다)
    double emScale = 1.0;
    bool requested = false; // 요청한 파일로 그린다 (false = 기본 글꼴로 — 호스트가 file 로 다시 잰다)
};

class GraphicsUiGpuLayer {
public:
    // device = 그 창 렌더러의 것 (층보다 오래 산다 — 렌더러가 파괴 때 층을 먼저 지운다)
    [[nodiscard]] static Expected<std::unique_ptr<GraphicsUiGpuLayer>> create(rhi::IRenderDevice& device);
    ~GraphicsUiGpuLayer();
    GraphicsUiGpuLayer(const GraphicsUiGpuLayer&) = delete;
    GraphicsUiGpuLayer& operator=(const GraphicsUiGpuLayer&) = delete;

    // list (UI 단위) 를 width × height 픽셀 텍스처에 그린다 (투명으로 지우고). scale = 픽셀 / UI 단위. 크기가 바뀌면 텍스처를 다시
    // 만든다 (앞 것은 GPU 가 끝난 뒤 해제)
    [[nodiscard]] Expected<GpuLayerFrame> render(const graphics_ui::core::DisplayList& list, u32 width, u32 height, f32 scale);

    // 그림 (ADR-0283) — 저장소의 그림을 이 층의 렌더러에 맞춘다: 새 것은 올려 걸고 없어진 것은 내린다 (저장소 · revision 이 같으면 아무 일도
    // 하지 않는다). 못 올린 그림은 경고 한 번 뒤 그리지 않는다
    void syncImages(const uihost::GuiImageStore& store);
    // 저장소의 논리 핸들 → 이 층 렌더러의 핸들 (DisplayListComposer::setImageMap). 올리지 않은 그림은 nullopt
    [[nodiscard]] std::optional<graphics_ui::core::ImageHandle> mapImage(const graphics_ui::core::ImageHandle& logical) const;
    [[nodiscard]] usize images() const noexcept;

    // 글자를 이 파일 (재기 사슬의 바탕) 의 가족으로 그린다 — 등록하지 못하면 기본 글꼴 (FontId 1). 빈 경로 = 기본. 같은 가족은 한 번만
    // 등록한다 (FontId 는 등록 뒤 바꿀 수 없다 — 업스트림 계약). 다음 render 부터
    GpuLayerFont useFont(const std::filesystem::path& primary);
    [[nodiscard]] const GpuLayerFont& font() const noexcept;
    // DrawText em_size 에 곱할 값 (줄 높이 크기 → em) — DisplayListComposer::setTextEmScale
    [[nodiscard]] double textEmScale() const noexcept;
    [[nodiscard]] std::string status() const; // "GraphicsUI SdkRenderer · D3D12 · <어댑터> · Malgun Gothic"

private:
    struct Impl;
    explicit GraphicsUiGpuLayer(std::unique_ptr<Impl> impl) noexcept;
    void release();
    std::unique_ptr<Impl> m_impl;
};

} // namespace sbx::appshell
