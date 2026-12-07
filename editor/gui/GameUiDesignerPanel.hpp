#pragma once
// "UI 디자이너" 패널 (UI-R6-03, ADR-0196) — ImGui "UI 디자이너" 창 (editor/ui/UiDesignerPanel — v0.10 ST-06-4) 과 같은 일을 작업 공간의
// 패널로. 편집하는 것은 팩의 게임 UI 문서 JSON (presentation/ui/<이름>.json — 형식은 ADR-0196 대로 그대로) 이고, 일은 모두 UiDesignService
// (DocumentService — 되돌리기 한 줄 · 저장 전 검사 · 원자적 쓰기) 로 한다 — 이 패널은 파일을 쓰지 않는다.
//
//   위      문서 ‹ › (uiDocumentFiles) · 해상도 ‹ › (kUiPreviewSizes) · 모두 (화면 비율 한꺼번에 — UI-R6-04) · 배율 − + (0.75 ~ 2) ·
//           저장, 결과 한 줄
//   왼쪽    계층 (앞 순서 · 깊이 들여쓰기 — 누르면 고르기, ↑↓) · 위로 · 아래로 · 지우기 (뿌리는 못 옮기고 못 지운다) · 요소 ‹ 종류 › 더하기
//           (panel · scroll 을 골랐을 때 그 안에 — ImGui 창과 같은 규칙)
//   가운데  미리보기 — 게임과 같은 배치 · 그리기 (UiDesignService::drawPreview → UiPaintRenderer) 위에 노드 테두리 · 고른 노드 강조.
//           누르면 그 자리의 가장 깊은 노드를 고르고, 끌면 오프셋 (setPlacement — 쌓기 안의 노드는 쌓기를 따른다). "모두" 면 해상도
//           전부를 칸마다 (고른 노드 강조 — 칸을 누르면 그 해상도 하나로)
//   오른쪽  [속성 · 이벤트 · 바인딩 · 스타일] (UI-R6-04)
//           속성     고른 노드의 키 (children · item 은 계층에서) "키 — 값 (JSON)". 줄을 누르면 키 · 값 칸에, 적용 (Enter) =
//                    setProperty (값은 JSON — 아니면 거절), 키 지우기 = removeProperty. 새 키는 키 칸에 적고 적용
//           이벤트   button 의 on.click · 입력 컨트롤의 on.change — ‹ 종류 › (없음 · signal · action · ui · game) · ‹ op › (ui ·
//                    game) · 대상 칸 · 값 칸 (signal) · 후보 › (ui 대상 = 이 문서의 노드, theme = styles.json 의 테마) · 적용 = setEvent
//           바인딩   값 칸 목록 (uiBindingSlots — 지금 값) · ‹ 출처 › (고정 · var · session · component) · 식 칸 · 적용 = setBinding
//                    (식은 checkBinding) · 빼기 = removeBinding
//           스타일   문서 옆 styles.json 의 스타일 목록 (● = 고른 노드의 것) · 노드에 쓰기 · 노드에서 빼기 (style 키) · ‹ 칸 › (color ·
//                    border · fontSize · padding) · 값 칸 (JSON) · 적용 = setStyleField · 칸 빼기 · 새 이름 + 더하기 = addStyle (표가
//                    없으면 만든다). 미리보기는 스타일 문서의 지금 글로 그린다
//   아래    검사 (U1 ~ U8 — 콘텐츠 표 없이, 오류면 저장 거절)
//
// GraphicsUI 글 칸은 한 줄 (GUI-UP-04) — ImGui 창의 여러 줄 노드 JSON 칸 대신 키 하나씩 고친다. 에셋 끌어 놓기 (image 의 material) 는
// 탐색기에서 끌어 놓는다 (dropAsset — UI-R3-10). 오른쪽의 보이지 않는 모드는 크기 0 상자 (그리지 않고 · 누를 수 없고 · 포커스에서 빠진다).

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
    enum class Edit : u8 { Props, Event, Binding, Style };

    explicit GameUiDesignerPanel(PanelContext& ctx)
        : m_ctx(ctx), m_key("키", 13.0), m_value("값 (JSON)", 13.0, 4096), m_evTarget("대상", 13.0),
          m_evValue("값 (signal — 정수 · 비우면 없음)", 13.0), m_bindText("식 · 수", 13.0), m_styleValue("값 (JSON)", 13.0, 1024),
          m_styleName("새 스타일 이름", 13.0) {}

    // 앱이 — 서비스 (빌림 · 앱의 수명), 프로젝트의 문서 목록 (uiDocumentFiles). 목록이 바뀌어도 연 문서는 그대로
    void setService(services::UiDesignService* design) noexcept { m_design = design; }
    void setFiles(std::vector<std::filesystem::path> files);
    // 에셋 끌어 놓기 (UI-R3-10, ADR-0272) — 고른 image 노드의 material 로 (services::dropAssetOnUiImage — ImGui 창과 같다). 결과는 상태 줄
    void dropAsset(std::string_view assetId);
    [[nodiscard]] const std::vector<std::filesystem::path>& files() const noexcept { return m_files; }

    // 시험 · 접근성
    [[nodiscard]] const std::filesystem::path& file() const noexcept { return m_file; }
    [[nodiscard]] const services::UiNodePath& selected() const noexcept { return m_selected; }
    [[nodiscard]] const std::string& status() const noexcept { return m_status; }
    [[nodiscard]] usize sizeIndex() const noexcept { return m_size; }
    [[nodiscard]] bool allSizes() const noexcept { return m_allSizes; }
    [[nodiscard]] f32 scale() const noexcept { return m_scale; }
    [[nodiscard]] std::string_view kind() const noexcept { return services::kUiLibrary[m_kind]; }
    [[nodiscard]] Edit edit() const noexcept { return m_edit; }
    [[nodiscard]] const std::vector<std::pair<std::string, std::string>>& properties() const noexcept { return m_props; }
    [[nodiscard]] const std::string& propertyKey() const noexcept { return m_key.value(); }
    [[nodiscard]] const std::string& propertyValue() const noexcept { return m_value.value(); }
    // 이벤트 모드 — 고른 노드의 이벤트 이름 ("click" · "change" · 빈 글자), 칸의 종류 · op · 대상 · 값
    [[nodiscard]] std::string_view eventName() const noexcept { return m_eventName; }
    [[nodiscard]] std::string_view eventKind() const noexcept { return services::kUiEventKinds[m_evKind]; }
    [[nodiscard]] std::string_view eventOp() const noexcept;
    [[nodiscard]] const std::string& eventTarget() const noexcept { return m_evTarget.value(); }
    [[nodiscard]] const std::string& eventValue() const noexcept { return m_evValue.value(); }
    // 바인딩 모드 — 값 칸 목록 · 고른 칸 · 출처 · 식
    [[nodiscard]] const std::vector<services::UiBindingSlot>& bindingSlots() const noexcept { return m_slots; }
    [[nodiscard]] std::optional<usize> bindingSlot() const noexcept { return m_slot; }
    [[nodiscard]] std::string_view bindingSource() const noexcept { return services::kUiBindSources[m_bindSource]; }
    [[nodiscard]] const std::string& bindingText() const noexcept { return m_bindText.value(); }
    // 스타일 모드 — 스타일 이름 (파일 차례) · 고른 줄 · 칸 · 값
    [[nodiscard]] const std::vector<std::string>& styleNames() const noexcept { return m_styleNames; }
    [[nodiscard]] std::optional<usize> styleRow() const noexcept { return m_styleRow; }
    [[nodiscard]] std::string_view styleField() const noexcept { return services::kUiStyleFields[m_styleField]; }
    [[nodiscard]] const std::string& styleValue() const noexcept { return m_styleValue.value(); }
    [[nodiscard]] std::vector<std::string> issueLines() const;
    // 미리보기 그리기 명령 수 (마지막 paint — 게임 UI 를 그렸나)
    [[nodiscard]] usize previewCommands() const noexcept { return m_previewCommands; }
    // 문서를 연다 (‹ › 와 같다) — files 안의 것
    void openFile(const std::filesystem::path& file);

    enum class Part : u8 {
        DocPrev, DocNext, SizePrev, SizeNext, AllSizes, ScaleDown, ScaleUp, Save,
        Tree, Up, Down, Remove, KindPrev, KindNext, Add,
        Canvas, TabProps, TabEvent, TabBinding, TabStyle,
        Props, Key, Value, Apply, RemoveKey,
        EventKindPrev, EventKindNext, EventOpPrev, EventOpNext, EventTarget, EventValue, EventPick, EventApply,
        Slots, SourcePrev, SourceNext, BindText, BindApply, BindRemove,
        Styles, UseStyle, ClearStyle, FieldPrev, FieldNext, StyleValue, StyleApply, StyleRemoveField, StyleName, StyleAdd,
    };
    [[nodiscard]] gui::ComponentHandle handleOf(Part part) const noexcept;
    // 계층 · 속성 · 값 칸 줄의 상자 (그 목록 안 좌표 — 보일 때만)
    [[nodiscard]] std::optional<gui::LayoutRect> treeRowBounds(usize row) const;
    [[nodiscard]] std::optional<gui::LayoutRect> propRowBounds(usize row) const;
    [[nodiscard]] std::optional<gui::LayoutRect> slotRowBounds(usize row) const;
    [[nodiscard]] std::optional<gui::LayoutRect> styleRowBounds(usize row) const;
    // 미리보기 상자 안 좌표 ↔ 해상도 좌표 (마지막 paint 의 맞춤 — 하나 보기)
    [[nodiscard]] std::array<f32, 2> canvasPoint(f32 x, f32 y) const noexcept;
    // "모두" 보기의 해상도 칸 (미리보기 상자 안 좌표 — 마지막 paint)
    [[nodiscard]] const std::vector<gui::LayoutRect>& sizeCells() const noexcept { return m_cells; }

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

private:
    void refresh();      // 서비스의 지금 글 → 계층 · 속성 줄 · 이벤트 · 값 칸 · 고른 것 확인 · 단추 켜기
    void applyEnabled(); // 단추 · 칸 켜고 끄기 (보이지 않는 모드의 것은 끈다)
    void select(services::UiNodePath path);
    void selectProp(usize row);
    void selectSlot(usize row);
    void setEdit(Edit edit);
    void loadEvent(const nlohmann::ordered_json& node); // 노드의 이벤트 → 칸 (쓰던 칸이 포커스면 그대로)
    void loadBinding(const nlohmann::ordered_json& node);
    void refreshStyles(const nlohmann::ordered_json& node, bool nodeChanged); // 스타일 이름 · 고른 줄 · 값 칸
    void selectStyle(usize row);
    void applyStyleField();
    void applyProperty();
    void removeProperty();
    void applyEvent();
    void pickTarget();
    void applyBinding();
    void report(const Expected<void>& r, std::string_view ok);
    [[nodiscard]] bool container() const; // 고른 노드가 panel · scroll
    [[nodiscard]] bool editing(const TextField& field) const;
    [[nodiscard]] std::vector<std::string> eventHints() const; // 이벤트 모드 안내 줄
    gui::EventReply treeEvent(const gui::RoutedEvent& ev);
    gui::EventReply propsEvent(const gui::RoutedEvent& ev);
    gui::EventReply slotsEvent(const gui::RoutedEvent& ev);
    gui::EventReply stylesEvent(const gui::RoutedEvent& ev);
    gui::EventReply canvasEvent(const gui::RoutedEvent& ev);

    PanelContext& m_ctx;
    uihost::UiHost* m_host = nullptr;
    services::UiDesignService* m_design = nullptr;
    std::vector<std::filesystem::path> m_files;
    std::filesystem::path m_file;
    usize m_size = 0;
    bool m_allSizes = false;
    f32 m_scale = 1.f;
    usize m_kind = 0;
    Edit m_edit = Edit::Props;
    services::UiNodePath m_selected; // 비면 뿌리 (ImGui 창과 같다)
    std::string m_status;
    // 계층 · 속성 (서비스의 nodes · node(고른 것))
    std::vector<services::UiDesignNode> m_nodes;
    std::vector<std::pair<std::string, std::string>> m_props;
    std::string m_propsFor; // m_props 를 만든 경로 · 노드 JSON
    std::vector<gui::ListItemKey> m_treeKeys, m_propKeys, m_slotKeys, m_styleKeys;
    gui::ListView m_tree, m_propsList, m_slotsList, m_stylesList;
    gui::LayoutRect m_treeBounds{}, m_propsBounds{}, m_slotsBounds{}, m_stylesBounds{}, m_canvasBounds{};
    // 이벤트 (고른 노드의 것 — 노드가 바뀔 때 다시 읽는다)
    std::string m_eventName;
    usize m_evKind = 0; // kUiEventKinds
    usize m_evOp = 0;   // ui = kUiEventOps · game = kUiGameOps
    usize m_pick = 0;   // 후보 › 의 다음 번호
    // 바인딩
    std::vector<services::UiBindingSlot> m_slots;
    std::optional<usize> m_slot;
    usize m_bindSource = 0; // kUiBindSources
    // 스타일 (styles.json)
    std::vector<std::string> m_styleNames;
    std::optional<usize> m_styleRow;
    usize m_styleField = 0;  // kUiStyleFields
    std::string m_nodeStyle; // 고른 노드의 style
    std::string m_styleFor;  // 값 칸을 채운 이름 · 칸 · 스타일 JSON
    std::string m_styleJson; // 고른 스타일의 JSON (한 줄 — 안내 줄)
    bool m_styleHasField = false;
    // 미리보기 맞춤 (마지막 paint) · 끌기 · "모두" 칸
    services::UiPreviewFit m_fit;
    std::vector<services::UiDesignRect> m_rects;
    std::vector<gui::LayoutRect> m_cells;
    bool m_dragging = false;
    std::array<f32, 2> m_dragFrom{}, m_dragNow{};
    std::array<f32, 4> m_dragStart{};
    usize m_previewCommands = 0;

    TextField m_key, m_value, m_evTarget, m_evValue, m_bindText, m_styleValue, m_styleName;
    gui::ComponentHandle m_root, m_bar, m_docPrevNode, m_docLabel, m_docNextNode, m_sizePrevNode, m_sizeLabel, m_sizeNextNode, m_allNode,
        m_scaleDownNode, m_scaleLabel, m_scaleUpNode, m_saveNode, m_statusNode, m_body, m_left, m_treeNode, m_treeBar, m_upNode,
        m_downNode, m_removeNode, m_addBar, m_kindPrevNode, m_kindLabel, m_kindNextNode, m_addNode, m_canvasNode, m_right, m_tabBar,
        m_tabPropsNode, m_tabEventNode, m_tabBindingNode, m_propsGroup, m_propsNode, m_propBar, m_applyNode, m_removeKeyNode,
        m_eventGroup, m_eventInfo, m_evKindBar, m_evKindPrevNode, m_evKindLabel, m_evKindNextNode, m_evOpBar, m_evOpPrevNode,
        m_evOpLabel, m_evOpNextNode, m_evBar, m_evPickNode, m_evApplyNode, m_bindGroup, m_slotsNode, m_srcBar, m_srcPrevNode,
        m_srcLabel, m_srcNextNode, m_bindHint, m_bindBar, m_bindApplyNode, m_bindRemoveNode, m_tabStyleNode, m_styleGroup, m_stylesNode,
        m_useBar, m_useNode, m_clearNode, m_fieldBar, m_fieldPrevNode, m_fieldLabel, m_fieldNextNode, m_styleHint, m_styleEditBar,
        m_styleApplyNode, m_styleRemoveNode, m_newBar, m_styleAddNode, m_issuesNode;
    std::unique_ptr<gui::Button> m_docPrev, m_docNext, m_sizePrev, m_sizeNext, m_all, m_scaleDown, m_scaleUp, m_save, m_up, m_down,
        m_remove, m_kindPrev, m_kindNext, m_add, m_tabProps, m_tabEvent, m_tabBinding, m_apply, m_removeKey, m_evKindPrev,
        m_evKindNext, m_evOpPrev, m_evOpNext, m_evPick, m_evApply, m_srcPrev, m_srcNext, m_bindApply, m_bindRemove, m_tabStyle, m_use,
        m_clear, m_fieldPrev, m_fieldNext, m_styleApply, m_styleRemove, m_styleAdd;
};

} // namespace sbx::editor::gui
