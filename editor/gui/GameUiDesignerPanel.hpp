#pragma once
// "UI 디자이너" 패널 (UI-R6-03, ADR-0196) — ImGui "UI 디자이너" 창 (editor/ui/UiDesignerPanel — v0.10 ST-06-4) 과 같은 일을 작업 공간의
// 패널로. 편집하는 것은 팩의 게임 UI 문서 JSON (presentation/ui/<이름>.json — 형식은 ADR-0196 대로 그대로) 이고, 일은 모두 UiDesignService
// (DocumentService — 되돌리기 한 줄 · 저장 전 검사 · 원자적 쓰기) 로 한다 — 이 패널은 파일을 쓰지 않는다.
//
//   위      문서 ‹ › (uiDocumentFiles) · 해상도 ‹ › (kUiPreviewSizes) · 배율 − + (0.75 ~ 2) · 저장, 결과 한 줄
//   왼쪽    계층 (앞 순서 · 깊이 들여쓰기 — 누르면 고르기, ↑↓) · 위로 · 아래로 · 지우기 (뿌리는 못 옮기고 못 지운다) · 요소 ‹ 종류 › 더하기
//           (panel · scroll 을 골랐을 때 그 안에 — ImGui 창과 같은 규칙)
//   가운데  미리보기 — 게임과 같은 배치 · 그리기 (UiDesignService::drawPreview → UiPaintRenderer) 위에 노드 테두리 · 고른 노드 강조.
//           누르면 그 자리의 가장 깊은 노드를 고르고, 끌면 오프셋 (setPlacement — 쌓기 안의 노드는 쌓기를 따른다)
//   오른쪽  속성 — 고른 노드의 키 (children · item 은 계층에서) "키 — 값 (JSON)". 줄을 누르면 키 · 값 칸에, 적용 (Enter) = setProperty
//           (값은 JSON — 아니면 거절), 키 지우기 = removeProperty. 새 키는 키 칸에 적고 적용
//   아래    검사 (U1 ~ U8 — 콘텐츠 표 없이, 오류면 저장 거절)
//
// GraphicsUI 글 칸은 한 줄 (GUI-UP-04) — ImGui 창의 여러 줄 노드 JSON 칸 대신 키 하나씩 고친다. 에셋 끌어 놓기 (image 의 material) 는
// 끌어다 놓기 (GUI-UP-05 · UI-R3-10) 뒤.

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "editor/gui/StudioPanels.hpp"
#include "editor/gui/TextField.hpp"
#include "editor/services/UiDesignService.hpp"

namespace sbx::editor::gui {

class GameUiDesignerPanel final : public uihost::IUiScreen {
public:
    explicit GameUiDesignerPanel(PanelContext& ctx) : m_ctx(ctx), m_key("키", 13.0), m_value("값 (JSON)", 13.0, 4096) {}

    // 앱이 — 서비스 (빌림 · 앱의 수명), 프로젝트의 문서 목록 (uiDocumentFiles). 목록이 바뀌어도 연 문서는 그대로
    void setService(services::UiDesignService* design) noexcept { m_design = design; }
    void setFiles(std::vector<std::filesystem::path> files);
    [[nodiscard]] const std::vector<std::filesystem::path>& files() const noexcept { return m_files; }

    // 시험 · 접근성
    [[nodiscard]] const std::filesystem::path& file() const noexcept { return m_file; }
    [[nodiscard]] const services::UiNodePath& selected() const noexcept { return m_selected; }
    [[nodiscard]] const std::string& status() const noexcept { return m_status; }
    [[nodiscard]] usize sizeIndex() const noexcept { return m_size; }
    [[nodiscard]] f32 scale() const noexcept { return m_scale; }
    [[nodiscard]] std::string_view kind() const noexcept { return services::kUiLibrary[m_kind]; }
    [[nodiscard]] const std::vector<std::pair<std::string, std::string>>& properties() const noexcept { return m_props; }
    [[nodiscard]] const std::string& propertyKey() const noexcept { return m_key.value(); }
    [[nodiscard]] const std::string& propertyValue() const noexcept { return m_value.value(); }
    [[nodiscard]] std::vector<std::string> issueLines() const;
    // 미리보기 그리기 명령 수 (마지막 paint — 게임 UI 를 그렸나)
    [[nodiscard]] usize previewCommands() const noexcept { return m_previewCommands; }
    // 문서를 연다 (‹ › 와 같다) — files 안의 것
    void openFile(const std::filesystem::path& file);

    enum class Part : u8 {
        DocPrev, DocNext, SizePrev, SizeNext, ScaleDown, ScaleUp, Save,
        Tree, Up, Down, Remove, KindPrev, KindNext, Add,
        Canvas, Props, Key, Value, Apply, RemoveKey,
    };
    [[nodiscard]] gui::ComponentHandle handleOf(Part part) const noexcept;
    // 계층 · 속성 줄의 상자 (그 목록 안 좌표 — 보일 때만)
    [[nodiscard]] std::optional<gui::LayoutRect> treeRowBounds(usize row) const;
    [[nodiscard]] std::optional<gui::LayoutRect> propRowBounds(usize row) const;
    // 미리보기 상자 안 좌표 ↔ 해상도 좌표 (마지막 paint 의 맞춤)
    [[nodiscard]] std::array<f32, 2> canvasPoint(f32 x, f32 y) const noexcept;

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

private:
    void refresh();      // 서비스의 지금 글 → 계층 · 속성 줄 · 고른 것 확인 · 단추 켜기
    void applyEnabled(); // 단추 · 칸 켜고 끄기
    void select(services::UiNodePath path);
    void selectProp(usize row);
    void applyProperty();
    void removeProperty();
    void report(const Expected<void>& r, std::string_view ok);
    [[nodiscard]] bool container() const; // 고른 노드가 panel · scroll
    gui::EventReply treeEvent(const gui::RoutedEvent& ev);
    gui::EventReply propsEvent(const gui::RoutedEvent& ev);
    gui::EventReply canvasEvent(const gui::RoutedEvent& ev);

    PanelContext& m_ctx;
    uihost::UiHost* m_host = nullptr;
    services::UiDesignService* m_design = nullptr;
    std::vector<std::filesystem::path> m_files;
    std::filesystem::path m_file;
    usize m_size = 0;
    f32 m_scale = 1.f;
    usize m_kind = 0;
    services::UiNodePath m_selected; // 비면 뿌리 (ImGui 창과 같다)
    std::string m_status;
    // 계층 · 속성 (서비스의 nodes · node(고른 것))
    std::vector<services::UiDesignNode> m_nodes;
    std::vector<std::pair<std::string, std::string>> m_props;
    std::string m_propsFor; // m_props 를 만든 경로 · 노드 JSON
    std::vector<gui::ListItemKey> m_treeKeys, m_propKeys;
    gui::ListView m_tree, m_propsList;
    gui::LayoutRect m_treeBounds{}, m_propsBounds{}, m_canvasBounds{};
    // 미리보기 맞춤 (마지막 paint) · 끌기
    services::UiPreviewFit m_fit;
    std::vector<services::UiDesignRect> m_rects;
    bool m_dragging = false;
    std::array<f32, 2> m_dragFrom{}, m_dragNow{};
    std::array<f32, 4> m_dragStart{};
    usize m_previewCommands = 0;

    TextField m_key, m_value;
    gui::ComponentHandle m_root, m_bar, m_docPrevNode, m_docLabel, m_docNextNode, m_sizePrevNode, m_sizeLabel, m_sizeNextNode,
        m_scaleDownNode, m_scaleLabel, m_scaleUpNode, m_saveNode, m_statusNode, m_body, m_left, m_treeNode, m_treeBar, m_upNode,
        m_downNode, m_removeNode, m_addBar, m_kindPrevNode, m_kindLabel, m_kindNextNode, m_addNode, m_canvasNode, m_right, m_propsNode,
        m_propBar, m_applyNode, m_removeKeyNode, m_issuesNode;
    std::unique_ptr<gui::Button> m_docPrev, m_docNext, m_sizePrev, m_sizeNext, m_scaleDown, m_scaleUp, m_save, m_up, m_down, m_remove,
        m_kindPrev, m_kindNext, m_add, m_apply, m_removeKey;
};

} // namespace sbx::editor::gui
