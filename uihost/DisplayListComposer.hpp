#pragma once
// 한 frame 의 GraphicsUI 그리기 여러 묶음 → DisplayList 하나 (UI-R1-10, ADR-0282).
//
// 왜: GraphicsUI 의 GPU 렌더러 (SdkRenderer) 는 한 번에 DisplayList 하나를 대상 전체에 그린다 (지우고). Genesyra 의 화면은 한 frame 에
// 여러 묶음을 낸다 — Dock 작업 공간의 chrome (탭 · 분할선) · 패널마다의 DisplayList (패널 원점) · overlay (끌기 미리보기 · 메뉴), 홈 · 설정
// 화면의 DisplayList 하나. 과도기 ImGui 브리지는 묶음마다 ImDrawList 에 이어 그렸다 — 같은 순서 · 같은 자르기를 DisplayList 하나로 만든다.
//
// 어떻게: DisplayList 를 만드는 공개 경로는 GraphicsUI Core 의 buildDisplayList (LayoutFrame + RenderNode) 뿐이라 (업스트림에 명령 → 목록
// API 가 없다), 명령 흐름을 합성 트리로 옮긴다 — 뿌리 (뷰포트) 아래 한 층의 조각 노드들. 조각 = 같은 자르기 아래 이어진 그리기들,
// 그 자르기 사각형 = 열린 PushClip 들과 뷰포트의 교집합 (렌더러가 중첩 PushClip 을 교집합으로 쓰는 것과 같은 결과). 조각마다
// clip_to_bounds 이고, 크기는 늘 뷰포트 안이라 배치가 줄이지 않는다. 노드의 그림 원점은 배치 결과에 맞춘 VisualState 이동으로 정확히
// 그 사각형의 왼쪽 위 — buildDisplayList 가 PushClip(뷰포트) · [PushClip(조각) · 그리기 · PopClip]… · PopClip 을 낸다. 좌표는 UI 단위
// 그대로 (배율은 렌더러 — DisplayListOptions::dpi_scale). 빈 교집합 아래의 그리기는 버린다 (보이지 않는다).
//
// 스레드: UI 스레드 하나 (트리를 frame 마다 다시 커밋한다). GPU · ImGui 를 모른다.

#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <graphics-ui/core/render.hpp>

#include "foundation/types/Error.hpp"
#include "foundation/types/Types.hpp"

namespace sbx::uihost {

namespace gui = graphics_ui::core;

struct ComposeStats {
    usize layers = 0;
    usize segments = 0;
    usize draws = 0;
    usize unbalancedClips = 0; // 묶음 끝까지 닫히지 않은 PushClip (닫아 준다) · 짝 없는 PopClip (버린다)
    usize droppedImages = 0;   // 이미지 지도가 모르는 핸들의 DrawImage (버린다 — 아직 올리지 못했거나 없어진 그림)
};

// 패널의 논리 이미지 핸들 (GuiImageStore) → 그리는 렌더러의 핸들. nullopt = 그리지 않는다
using ImageMap = std::function<std::optional<gui::ImageHandle>(const gui::ImageHandle&)>;

class DisplayListComposer {
public:
    DisplayListComposer();
    ~DisplayListComposer();
    DisplayListComposer(const DisplayListComposer&) = delete;
    DisplayListComposer& operator=(const DisplayListComposer&) = delete;

    // 새 frame — viewport = 뷰포트 크기 (UI 단위). 뿌리가 이 사각형으로 자른다
    void begin(gui::LayoutSize viewport);
    // DrawText 의 em_size 에 곱할 값 (기본 1, frame 을 넘어 유지). 글자를 잰 쪽 (ImGui — 줄 높이 = 크기) 과 그리는 쪽 (SdkRenderer —
    // em = 크기) 의 크기 기준이 다를 때 그리는 쪽에 맞춘다 (appshell::pixelHeightToEm). 0 이하 · 무한이면 1
    void setTextEmScale(double scale) noexcept;
    [[nodiscard]] double textEmScale() const noexcept { return m_textEmScale; }
    // DrawText 의 글꼴 1 (화면들의 글꼴) 을 이것으로 (기본 1, frame 을 넘어 유지) — 그리는 쪽이 설정 폰트를 다른 FontId 로 등록했을 때
    // (appshell::GraphicsUiGpuLayer::useFont)
    void setTextFont(gui::FontId font) noexcept { m_textFont = font; }
    // DrawImage 의 핸들을 바꾼다 (ADR-0283 — GPU 층의 SdkRenderer 등록 핸들). 비우면 그대로 둔다 (브리지가 논리 핸들로 그린다)
    void setImageMap(ImageMap map) { m_imageMap = std::move(map); }
    // 묶음 하나를 origin (UI 단위) 만큼 옮겨 뒤에 잇는다. 명령은 finish 까지 복사해 둔다 (원본 수명과 무관)
    void add(std::span<const gui::RenderCommand> commands, gui::LayoutPoint origin = {});
    void add(const gui::DisplayList& list, gui::LayoutPoint origin = {}) { add(list.commands(), origin); }
    // 합친 DisplayList. 실패하면 이 frame 을 버린다 (다음 begin 에서 다시)
    [[nodiscard]] Expected<gui::DisplayList> finish();

    [[nodiscard]] const ComposeStats& stats() const noexcept { return m_stats; }

private:
    struct Segment {
        gui::LayoutRect clip{};               // 뷰포트 좌표 — 그림 원점 = 왼쪽 위
        std::vector<gui::DrawCommand> draws;  // clip 원점 기준
    };

    [[nodiscard]] gui::LayoutRect currentClip() const;

    std::vector<Segment> m_segments;
    std::vector<gui::LayoutRect> m_clips; // 지금 묶음에서 열린 PushClip 의 교집합 사슬 (맨 아래 = 뷰포트)
    bool m_open = false;                  // 마지막 조각에 아직 이을 수 있나 (자르기가 바뀌면 새 조각)
    gui::LayoutSize m_viewport{};
    double m_textEmScale = 1.0;
    gui::FontId m_textFont = 1;
    ImageMap m_imageMap;
    ComposeStats m_stats;
    struct Tree;
    std::unique_ptr<Tree> m_tree; // ComponentTree — frame 마다 다시 커밋
};

} // namespace sbx::uihost
