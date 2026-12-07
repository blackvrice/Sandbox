#pragma once

#include <graphics-ui/core/controls.hpp>
#include <graphics-ui/core/state_store.hpp>

namespace graphics_ui::core {

enum class DocumentKind {
    window, panel, stack_panel, grid, flex_panel, text_block, text_box, button,
    menu_bar, menu_item, toolbar, status_bar, ribbon, dialog, splitter,
    tab_control, tab_item, property_grid, node_graph, virtual_canvas, code_editor,
};
enum class DocumentRelation { none, child, descendant };
enum class DocumentState { none, disabled, focus, hover, pressed };

struct DocumentSelectorPart {
    std::optional<DocumentKind> type;
    std::string id;
    std::vector<std::string> classes;
    DocumentState state = DocumentState::none;
    bool root{};
    DocumentRelation relation = DocumentRelation::none; // Relation to the preceding part.
};

/// 부모 콘텐츠 영역을 기준으로 한 앵커 오프셋(선택적 엣지 고정 및 스트레치).
struct DocumentAnchor {
    std::optional<double> left;
    std::optional<double> top;
    std::optional<double> right;
    std::optional<double> bottom;

    bool operator==(const DocumentAnchor&) const = default;
};

struct DocumentStyle {
    std::optional<double> width, height, gap, font_size;
    std::optional<LayoutInsets> padding;
    std::optional<RenderColor> color, background;
    std::optional<FontId> font;
    /// 반응형 브레이크포인트에서 StackPanel/FlexPanel/Splitter 방향을 전환할 때 사용한다.
    std::optional<bool> horizontal;
    /// 반응형 브레이크포인트에서 Grid 열 수를 전환할 때 사용한다(1 이상).
    std::optional<std::uint32_t> grid_columns;
    /// 부모 콘텐츠 영역 기준 앵커 배치.
    std::optional<DocumentAnchor> anchor;
};

struct DocumentRule {
    std::vector<DocumentSelectorPart> selector;
    DocumentStyle style;
    /// 선택적 반응형 뷰포트 너비 조건(inclusive). 미지정 시 모든 너비에 적용된다.
    std::optional<double> min_width;
    std::optional<double> max_width;
};

/// 이름으로 지정하는 타입 안전 바인딩 쓰기 항목.
struct DocumentBindingWrite {
    std::string field_name;
    StateValue value;
};

/// 버전형 트랜잭션 Hot Reload 성공 결과 요약.
struct DocumentReloadResult {
    std::uint64_t applied_version{};
    std::size_t preserved_node_count{};
    bool focus_preserved{};
    bool composition_preserved{};

    bool operator==(const DocumentReloadResult&) const = default;
};

struct DocumentNode {
    std::string id;
    std::optional<std::size_t> parent;
    DocumentKind type = DocumentKind::panel;
    std::vector<std::string> classes;
    // Instance roots can also match IDs from the component template.
    std::vector<std::string> template_ids;
    bool horizontal{};
    std::uint32_t columns = 1;
    DocumentStyle style;
    std::string text, text_field, enabled_field, command;
    bool enabled = true;
};

struct Document {
    std::vector<DocumentNode> nodes;
    std::vector<DocumentRule> rules;
};

struct DocumentField {
    std::string name;
    StateField field;
};

struct DocumentCommand {
    using Invoke = std::function<Result<void>()>;
    using Edit = std::function<Result<void>(std::string_view)>;
    std::string name;
    std::variant<Invoke, Edit> handler;
    // Edit handlers publish the proposed text to this registered field on success.
    std::string writes;
};

struct DocumentHost {
    std::vector<DocumentField> fields;
    std::vector<DocumentCommand> commands;
    /// 선택적 호스트 클립보드 콜백. 설정 시 Copy/Cut/Paste 편집 동작이 실제 호스트 클립보드와 연동된다.
    std::function<Result<std::string>()> read_clipboard;
    std::function<Result<void>(std::string_view)> write_clipboard;
};

/// 문서 노드의 2D 스크롤 오프셋(논리 좌표).
struct DocumentScrollOffset {
    double x{};
    double y{};

    bool operator==(const DocumentScrollOffset&) const = default;
};

/// 진행 중인 IME 조합(preedit) 스냅샷. 모델 및 Undo 히스토리와 격리된다.
struct DocumentCompositionState {
    std::string target_id;
    std::uint64_t token{};
    std::string utf8;
    TextSelection selection;

    bool operator==(const DocumentCompositionState&) const = default;
};

/// 외부 호스트(ComponentTree/InputDispatcher/StateStore)에 DocumentSession을 마운트하기 위한 대상 정보.
/// 지정된 호스트 객체들은 세션이 언마운트/소멸될 때까지 유효해야 하며 동일 UI 스레드에서 소유되어야 한다.
struct DocumentMountTarget {
    ComponentTree* tree{};
    InputDispatcher* input{};
    StateStore* store{};
    /// 선택적 호스트 부모 핸들. 지정 시 해당 노드 아래 서브트리로 혼합 마운트하고, 비어 있으면 루트로 마운트한다.
    std::optional<ComponentHandle> parent;
    /// 혼합/중첩 마운트 시 ComponentKey 충돌을 방지하기 위한 네임스페이스 키(0이면 자동 할당).
    std::uint64_t mount_key{};
};

class DocumentSession {
public:
    using Setup = std::function<Result<DocumentHost>(StateStore&)>;

    // The session, its controls, and callbacks belong to the creating UI thread.
    [[nodiscard]] static Result<std::unique_ptr<DocumentSession>> create(Document document, Setup setup = {});
    /// 외부 호스트 트리·입력 디스패처·상태 저장소에 문서를 마운트한다. 실패 시 호스트 트리와 핸들러를 이전 상태로 롤백한다.
    [[nodiscard]] static Result<std::unique_ptr<DocumentSession>> mount(
        Document document, DocumentMountTarget target, Setup setup = {});
    DocumentSession(const DocumentSession&) = delete;
    DocumentSession& operator=(const DocumentSession&) = delete;
    ~DocumentSession() noexcept;

    /// 마운트된 세션을 언마운트하고 호스트 트리·입력 핸들러에서 세션 노드를 제거한다.
    [[nodiscard]] Result<void> unmount() noexcept;
    [[nodiscard]] bool isMounted() const noexcept;
    [[nodiscard]] bool isExternalHost() const noexcept;
    [[nodiscard]] std::optional<ComponentHandle> hostParent() const noexcept;

    // A failed render keeps the previous layout and display list available.
    [[nodiscard]] Result<void> render(LayoutConstraints offer = {});
    [[nodiscard]] Result<DispatchResult> pointer(PointerEvent event);
    [[nodiscard]] Result<DispatchResult> key(KeyEvent event);
    [[nodiscard]] Result<bool> editText(std::string_view id, TextEdit edit);
    [[nodiscard]] Result<std::optional<ComponentHandle>> find(std::string_view id) const noexcept;

    /// 현재 포커스된 컴포넌트 핸들·문서 ID 조회 및 포커스 설정/순환 이동.
    [[nodiscard]] Result<std::optional<ComponentHandle>> focus() const noexcept;
    [[nodiscard]] Result<std::optional<std::string>> focusedId() const;
    [[nodiscard]] Result<void> setFocus(std::optional<std::string_view> id);
    [[nodiscard]] Result<std::optional<ComponentHandle>> moveFocus(FocusDirection direction);

    /// 편집 가능 컨트롤의 캐럿/선택 범위 조회 및 설정(UTF-8 확장 그래핌 경계 검증).
    [[nodiscard]] Result<TextSelection> selection(std::string_view id) const;
    [[nodiscard]] Result<bool> setSelection(std::string_view id, TextSelection selection);

    /// 포커스 연동 IME 조합(preedit) 세션. 포커스 변경·언마운트 시 토큰이 자동 무효화된다.
    [[nodiscard]] Result<std::uint64_t> beginComposition(std::string_view id);
    [[nodiscard]] Result<void> updateComposition(std::uint64_t token, std::string_view utf8, TextSelection selection);
    [[nodiscard]] Result<bool> commitComposition(std::uint64_t token, std::string_view utf8);
    [[nodiscard]] Result<void> cancelComposition(std::uint64_t token);
    [[nodiscard]] Result<std::optional<DocumentCompositionState>> composition() const;

    /// 포인터 위치 기준 휠 스크롤 및 노드별 스크롤 오프셋 조회/설정(콘텐츠 범위 클램프).
    /// 오프셋은 다음 render() 에서 컨테이너의 자손 상자를 -오프셋만큼 옮겨 layout()·display()·hit-test 에 함께 반영된다.
    /// (그리기는 컨테이너 경계로 잘림). render() 는 바뀐 콘텐츠 범위로 오프셋을 다시 클램프한다.
    [[nodiscard]] Result<DocumentScrollOffset> scroll(LayoutPoint point, double delta_x, double delta_y);
    [[nodiscard]] Result<DocumentScrollOffset> scrollOffset(std::string_view id) const;
    [[nodiscard]] Result<DocumentScrollOffset> setScrollOffset(std::string_view id, DocumentScrollOffset offset);

    /// 타입 바인딩 배치 원자적 적용(유효하지 않은 필드/타입/읽기전용/검증 실패 시 전체 롤백).
    [[nodiscard]] Result<std::uint64_t> applyBindings(std::span<const DocumentBindingWrite> writes);
    /// 등록된 커맨드를 이름으로 직접 실행한다(미존재 또는 시그니처 불일치 시 invalid_argument).
    [[nodiscard]] Result<void> invokeCommand(std::string_view command_name);
    [[nodiscard]] Result<void> invokeEditCommand(std::string_view command_name, std::string_view proposal);
    /// 마지막 render()에 적용된 반응형 브레이크포인트 너비 및 Anchor 반영 최종 노드 영역을 조회한다.
    [[nodiscard]] double activeBreakpointWidth() const noexcept;
    [[nodiscard]] Result<LayoutRect> resolvedBounds(std::string_view id) const;

    /// 버전형 트랜잭션 Hot Reload: 오래된 후보(stale)나 유효하지 않은 후보는 직전 정상 프레임·상태·포커스·IME를 보존하고 거부한다.
    [[nodiscard]] std::uint64_t reloadVersion() const noexcept;
    [[nodiscard]] Result<DocumentReloadResult> reload(
        std::uint64_t candidate_version, Document candidate, LayoutConstraints offer = {});

    [[nodiscard]] const LayoutFrame& layout() const & noexcept;
    [[nodiscard]] const DisplayList& display() const & noexcept;

private:
    struct Impl;
    explicit DocumentSession(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
