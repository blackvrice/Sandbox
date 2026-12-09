#pragma once
// 콘텐츠 패널 (FEATURE_MATRIX 11, ADR-0182) — ImGui "콘텐츠" 창 (drawContentPanel) 의 첫 조각: 종류 (규칙 · 행동 · Prefab · 트리거 ·
// 스크립트) · 목록 (팩별 묶음 · 거르기 · "●" = 오버레이) · 고른 항목의 요약과 내용 · 검사 · 적용 · 고친 것 버리기 · 팩 값으로 · 새 항목.
//
//   Prefab   폼 (DataForm prefabForm — 인스펙터와 같은 "이름 | 값" 줄 + 편집 줄) 으로 고친다: 값 칸 → parseFieldText → setFormField
//            (범위 · 반올림 · 검증), 기본값으로 (resetFormField), 컴포넌트 빼기 · 더하기 (removePrefabComponent · addPrefabComponent)
//   그 밖    내용 (JSON · 스크립트 소스) 을 코드 편집 컨트롤 (CodeEditor — ADR-0202 · 0203) 로 고친다: 구문 색 (스크립트 = GenesyraScript
//            렉서, 그 밖 = JSON), 고친 글이 곧 m_text (검사 · 적용 · 버리기 단추가 그대로), 보기만 역할은 readOnly. 바깥에서 m_text 가
//            바뀌면 (불러오기 · 받아들여짐 · 버리기) 편집기 글도 바꾼다 (되돌리기 기록은 비운다)
//   실시간 진단 (스크립트 — ADR-0204) ImGui 편집기와 같은 ScriptAssist: 입력이 300 ms 멈추면 (처음 · 다른 글이면 곧) 앱이 묻는다
//            (scriptAnalysisDue → scriptWorkspace · analyzeScript → setScriptMarks — 콘텐츠 DB 는 앱의 것). 결과는 편집기 밑줄
//            (CodeMark) 과 문제 칸의 "실시간 진단" 줄 — 누르면 그 자리로 캐럿 · 포커스
//   완성 (스크립트 — ADR-0205) ImGui 편집기와 같은 ScriptAssist 세션: '.' 를 치거나 Ctrl+Space 면 앱에 묻고 (scriptCompletionDue →
//            scriptWorkspace → openScriptCompletion), 편집기의 떠 있는 목록 (CodePopup) 에 보인다. 글 · 커서가 바뀌면 다시 거르고
//            (접두가 짧아지면 다시 묻는다), ↑↓ = 고르기, Enter · Tab · 누르기 = 넣기 (스니펫 들여쓰기는 서비스), Esc = 닫기
//   hover · 서명 (스크립트 — ADR-0206) 마우스가 글 위에 0.35 초 멈추면 그 자리의 진단 + hover (ImGui 편집기와 같은 script::hover —
//            ScriptAssist 의 기억), '(' 를 치면 앞 이름의 hover 를 그 줄 위에 (서명 — ')' · Esc · 다른 줄 · '(' 앞으로 가면 닫는다).
//            물음은 scriptHoverDue → 앱 → setScriptHover. 편집기의 떠 있는 설명 (CodeTip) 으로 보인다
//   색인 (스크립트 — ADR-0207) ImGui 창과 같은 언어 색인: F12 = 정의로 (이 항목이면 캐럿, 다른 스크립트면 그 항목을 그 자리로 연다 —
//            고친 것이 있으면 열지 않고 알린다), Shift+F12 = 참조 (문제 칸에 "path:줄 미리보기" — 누르면 그 자리), Ctrl+. = 빠른 수정
//            (편집기의 떠 있는 목록 — 이 파일만 고치는 것). 물음은 scriptNavDue → 앱 (findDefinition · findReferences · quickFixes) →
//            navigateTo · setReferences · setQuickFixes · setNavMessage
//   고친 글 보관 (drafts — ADR-0208) ImGui 창과 같다: 다른 스크립트로 옮기면 지금 고친 글을 남기고 (팩 값과 같으면 지운다), 다시 열면 그
//            글로 (목록에 ✎). 진단 · 완성 · 색인의 작업 공간에도 들어간다 (scriptDrafts — 앱이 scriptWorkspace 에 준다)
//   F2 이름 바꾸기 (ADR-0208) 편집기의 떠 있는 입력 칸에 새 이름 → 앱의 renameSymbol → 이 파일은 한 되돌리기 단계, 다른 파일은 drafts
//   여러 파일 찾기 (ADR-0213) Ctrl+Shift+F — 떠 있는 입력 칸 (고른 글 · 캐럿의 이름) → 앱이 작업 공간 (그 팩 + 의존 팩의 스크립트 ·
//            drafts) 에서 줄마다 → 문제 칸에 "찾기 'x' — n 곳 · 파일 m 개" · "path:줄 미리보기" (참조와 같은 줄 — 누르면 그 자리)
//   디버거 (ADR-0211) 앱이 빌려 준 ScriptDebugService (ImGui 와 같은 것) — 스크립트 편집기의 줄 번호 칸 왼쪽 끝을 누르면 그 줄의 중단점,
//            중단점 · 멈춘 줄을 칠한다. 디버거 패널의 [편집기에서 보기] 는 showScriptLine (그 스크립트를 열고 그 줄로 — drafts 를 따른다)
//   트리거   JSON 편집기 위에 노드 · 키 · 연결 줄 (ADR-0274 · 0277): 노드 머리 (접기) 아래 그 종류의 키 줄 (쓴 값 · "(쓰지 않음)"),
//            키 줄을 고르면 편집 줄로 값 (parseTriggerParam — ImGui 폼과 같은 규칙) · [키 빼기] (선택 키), Bool 은 Space. 노드 · 연결
//            더하기 / 지우기는 아래 메뉴 (연결 = 시작 노드 → 끝 노드 · then / else). 고친 것은 JSON 글 (검사 · 적용은 단추)
//   보기     ContentView — 앱이 frame 마다 패널이 고른 종류 · id 로 (contentItems · groupByPack · currentContentText · 요약 · 역할)
//   일       의도 — ContentCheck · ContentApply · ContentRevert · ContentNew. 앱은 checkContentEdit · Editor::editContent ·
//            contentTemplate 를 부르고 결과를 setResult · openItem 으로 돌려준다 (ImGui 창과 같은 함수)
//   다시 불러오기  ImGui 창과 같은 규칙 — 보낸 것이 받아들여지면 (지금 값이 보낼 때와 달라짐) 새 값, 고치지 않은 채 남이 바꾸면 새 값,
//            항목이 없어지면 놓는다

#include <array>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/content/ContentDatabase.hpp"
#include "core/content/ContentOverlay.hpp"
#include "core/trigger/TriggerSchema.hpp"
#include "editor/gui/CodeEditor.hpp"
#include "editor/gui/StudioPanels.hpp"
#include "editor/gui/SyntaxHighlighter.hpp"
#include "editor/services/DataForm.hpp"
#include "editor/services/ScriptAssist.hpp"
#include "editor/services/ScriptDebugService.hpp"

namespace sbx::editor::gui {

struct ContentListItem {
    std::string id;
    bool overlay = false; // 이 월드의 오버레이가 바꾸거나 더한 것 ("●")
};

struct ContentListGroup {
    std::string label; // groupByPack 의 label
    std::vector<ContentListItem> items;
};

struct ContentView {
    bool available = false; // 콘텐츠가 있다 (프로젝트 안 · 편집 호스트)
    bool editable = false;  // 역할이 콘텐츠를 바꿀 수 있다 (permissions().content)
    content::ContentKind kind = content::ContentKind::Rule; // 이 보기가 만든 종류 (패널의 종류와 다르면 목록을 쓰지 않는다)
    usize overlayCount = 0;
    std::vector<ContentListGroup> groups; // 그 종류의 항목 전부, 팩별 (groupByPack 차례)
    std::string selected;                 // 아래 값이 가리키는 id
    std::optional<std::string> current;   // 그 항목의 지금 값 (dump(2) · 스크립트 소스), 콘텐츠에 없으면 nullopt
    bool inOverlay = false;
    std::vector<std::string> summary;               // 요약 줄 (ImGui 창의 요약과 같은 내용)
    const ecs::ComponentCatalog* catalog = nullptr; // Prefab 폼 (빌림 — 이 frame 동안)
    const content::ContentDatabase* content = nullptr; // 트리거 노드의 기본값 (Prefab · 태그 — 빌림, ADR-0274)
    std::vector<std::string> prefabs;               // PrefabRef 검사
    std::vector<std::string> addable;               // Prefab 에 더할 수 있는 컴포넌트 (EditorVisible · 엔진 관리 아님)
    std::string message;                            // Editor::lastMessage 중 콘텐츠 거절
};

struct ContentIssueLine {
    bool error = true;
    std::string text;
    bool operator==(const ContentIssueLine&) const = default;
};

struct ScriptCompletionRequest { // 앱이 완성 후보를 물을 작업 공간 (ADR-0205)
    std::string id;   // 스크립트 id
    std::string text; // 지금 글 (커서는 패널이 안다)
};

struct ScriptHoverRequest { // 앱이 script::hover 를 물을 자리 (ADR-0206)
    std::string id;
    std::string text;
    usize offset = 0; // 글 바이트
};

struct ScriptNavRequest { // 색인 물음 (ADR-0207)
    enum class Kind : u8 { Definition, References, QuickFix, Rename, Search };
    Kind kind = Kind::Definition;
    std::string id;
    std::string text;
    usize offset = 0;
    std::string newName; // Rename 의 새 이름 · Search 의 찾을 말
};

struct ScriptReference { // 참조 한 곳 (ImGui 창의 참조 목록과 같은 내용)
    std::string id;      // 그 파일의 스크립트 id
    std::string path;    // 작업 공간 경로 ("scripts/a.ts" · "@inv/scripts/b.ts")
    usize offset = 0;    // 그 파일 글의 바이트
    u32 line = 0;        // 1 부터
    std::string preview; // 그 줄 (앞 빈칸 없이)
};

struct ScriptAnalysisRequest { // 앱이 검사기를 돌릴 것 (ADR-0204)
    u64 version = 0;  // ScriptAssist 편집 번호 — 결과와 함께 돌려준다 (그사이 고쳤으면 버린다)
    std::string id;   // 스크립트 id (scriptWorkspace 의 overlayId)
    std::string text; // 지금 글
};

class ContentPanel final : public uihost::IUiScreen {
public:
    static constexpr usize kKinds = 5;
    static constexpr std::array<content::ContentKind, kKinds> kKindOrder{
        content::ContentKind::Rule, content::ContentKind::Behavior, content::ContentKind::Prefab,
        content::ContentKind::Trigger, content::ContentKind::Script};

    explicit ContentPanel(PanelContext& ctx)
        : m_ctx(ctx), m_filter("거르기", 13.0), m_newId("새 id (팩.이름)", 13.0), m_value("값", 13.0),
          m_addName("컴포넌트 더하기 (이름)", 13.0) {}

    // 앱이 보기를 만들 때 — 패널이 고른 종류 · 항목
    [[nodiscard]] content::ContentKind kind() const noexcept { return m_kind; }
    [[nodiscard]] const std::string& selected() const noexcept { return m_selected; }
    // 캐럿의 줄 · 칸 (1 부터 — 칸은 글자 차례) — Studio 의 "IDE 에서 열기" (ADR-0235)
    [[nodiscard]] u32 caretLine() const noexcept { return static_cast<u32>(m_code.buffer().selection().caret.line + 1); }
    [[nodiscard]] u32 caretColumn() const;
    void setView(ContentView view);
    [[nodiscard]] const ContentView& view() const noexcept { return m_view; }
    // 검사 · 적용 · 팩 값으로의 결과 (앱) — sent = 명령을 보냈다 (그때의 지금 값과 달라지면 다시 불러온다)
    void setResult(std::vector<ContentIssueLine> issues, bool sent);
    // 새 항목 (앱 — contentTemplate · 이미 있는 id 면 그 값)
    void openItem(std::string id, std::string text, bool isNew);
    // 실시간 진단 (ADR-0204) — 앱이 frame 마다 (보일 때) 묻는다. now = 초 (앱의 벽시계 — 시뮬레이션과 무관)
    [[nodiscard]] std::optional<ScriptAnalysisRequest> scriptAnalysisDue(f64 now);
    void setScriptMarks(u64 version, std::vector<ScriptMark> marks);
    [[nodiscard]] const std::vector<ScriptMark>& scriptMarks() const noexcept { return m_assist.marks(); }
    [[nodiscard]] bool scriptMarksStale() const noexcept { return m_assist.marksStale(); }
    // 완성 (ADR-0205) — 묻는 것이 있으면 한 번 돌려준다 (앱이 같은 frame 에 openScriptCompletion 으로 답한다)
    [[nodiscard]] std::optional<ScriptCompletionRequest> scriptCompletionDue();
    void openScriptCompletion(const ScriptWorkspace& ws);
    [[nodiscard]] bool completionOpen() const noexcept { return m_assist.completionOpen(); }
    [[nodiscard]] std::span<const script::CompletionItem> completionItems() const noexcept { return m_assist.completionItems(); }
    // hover · 서명 (ADR-0206) — 물을 자리가 있으면 한 번 돌려준다, 앱은 답을 setScriptHover 로 (없으면 nullopt — 같은 자리를 다시 묻지
    // 않게 반드시 답한다)
    static constexpr f64 kHoverDelay = 0.35; // 초 — ImGui 편집기와 같다
    [[nodiscard]] std::optional<ScriptHoverRequest> scriptHoverDue();
    void setScriptHover(usize offset, std::optional<script::HoverInfo> info);
    [[nodiscard]] bool signatureOpen() const noexcept { return m_signatureParen.has_value(); }
    // 색인 (ADR-0207)
    [[nodiscard]] std::optional<ScriptNavRequest> scriptNavDue();
    // 정의 · 참조의 자리로 — 이 항목이면 캐럿 · 포커스, 다른 스크립트면 (고친 것이 없을 때) 그 항목을 열고 그 자리로
    void navigateTo(const std::string& id, usize offset);
    void setReferences(std::string of, std::vector<ScriptReference> refs);
    // 여러 파일 찾기의 결과 (ADR-0213) — 참조 목록과 같은 자리 · 같은 누르기. capped = 상한에서 멈췄다
    void setSearchResults(std::string query, std::vector<ScriptReference> hits, bool capped);
    void setQuickFixes(std::vector<script::QuickFix> fixes);
    void setNavMessage(std::string message); // "정의를 찾지 못했다" 같은 것 (안내 줄 — 고치면 지운다)
    // F2 의 결과 (ADR-0208) — here = 이 파일의 편집 (글 바이트), others = 다른 스크립트 id → 고친 글 (drafts 에)
    void applyRename(const std::string& newName, std::vector<script::FileEdit> here, std::map<std::string, std::string, std::less<>> others);
    [[nodiscard]] const ScriptDrafts& scriptDrafts() const noexcept { return m_drafts; }
    void setDebugger(services::ScriptDebugService* debugger); // 없으면 줄 번호 칸 왼쪽 끝도 줄 고르기
    // 그 스크립트를 그 줄 (1 부터) 로 — 이 항목이면 캐럿, 아니면 (종류도) 바꿔 연다 (고친 글은 drafts 에)
    void showScriptLine(const std::string& id, u32 line);
    // 팩이 아직 모르는 스크립트 파일 (프로젝트 탐색기 — ADR-0271) — 스크립트 종류로 바꾸고 새 항목 (글 = 파일) 으로 연다. 고친 지금
    // 스크립트는 drafts 에 (ImGui openScriptFile 의 디스크 갈래와 같다)
    void openScriptText(std::string id, std::string text);
    [[nodiscard]] const std::vector<ScriptReference>& references() const noexcept { return m_references; }
    [[nodiscard]] bool quickFixOpen() const noexcept { return m_popupMode == PopupMode::QuickFix; }

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

    struct Item { // 왼쪽 목록 한 줄 — 글은 보기 (ContentView::groups) 를 빌린다 (10 만 항목의 id 를 frame 마다 복사하지 않는다 —
                  // ADR-0192). setView 가 새 보기로 다시 만든다
        bool header = false;
        std::string_view text; // 머리 글 · id
        bool overlay = false;
        bool draft = false;    // 고친 글이 보관돼 있다 (✎ — ADR-0208)
    };
    struct Row { // 오른쪽 내용 한 줄
        enum class Kind : u8 { Summary, Header, Field, Text };
        Kind kind = Kind::Text;
        usize section = 0;
        usize field = 0;
        std::string component; // Header · Field
        std::string name;      // 필드 이름 · 머리 글 · 글 줄
        std::string value;
        bool set = false; // 원본에 쓴 필드 (아니면 기본값)
        bool editable = false;
    };
    [[nodiscard]] const std::vector<Item>& items() const noexcept { return m_items; }
    [[nodiscard]] const std::vector<Row>& rows() const noexcept { return m_rows; }
    [[nodiscard]] const std::vector<ContentIssueLine>& issues() const noexcept { return m_issues; }
    [[nodiscard]] const std::vector<ContentIssueLine>& issueLines() const noexcept { return m_issueLines; }
    [[nodiscard]] const std::string& text() const noexcept { return m_text; }
    [[nodiscard]] bool isNew() const noexcept { return m_isNew; }
    [[nodiscard]] bool dirty() const noexcept { return m_isNew || m_text != m_loaded; }
    [[nodiscard]] std::optional<usize> selectedRow() const noexcept { return m_selRow; }
    [[nodiscard]] std::string title() const;
    [[nodiscard]] std::string message() const; // 편집 줄 안내 (필드 종류 · 범위 / 오류)
    [[nodiscard]] bool formMode() const;        // Prefab 폼으로 고친다
    [[nodiscard]] bool codeMode() const;        // 코드 편집 컨트롤로 고친다 (Prefab 폼이 아닌 고른 항목)
    [[nodiscard]] bool triggerMode() const;     // 트리거를 편집기로 — 노드 · 키 · 연결 줄과 메뉴 (ADR-0274 · 0277)
    static constexpr std::string_view kLinksRow = "#links"; // 트리거 연결 머리 · 줄의 component (노드 id 와 겹치지 않는다)
    [[nodiscard]] const CodeEditor& code() const noexcept { return m_code; }
    [[nodiscard]] const SyntaxHighlighter& syntax() const noexcept { return m_syntax; }
    [[nodiscard]] gui::ComponentHandle codeHandle() const noexcept { return m_codeNode; }

    [[nodiscard]] gui::ComponentHandle kindHandle(usize i) const noexcept { return m_kindNodes[i]; }
    [[nodiscard]] gui::ComponentHandle filterHandle() const noexcept { return m_filter.handle(); }
    [[nodiscard]] gui::ComponentHandle itemListHandle() const noexcept { return m_itemsNode; }
    [[nodiscard]] gui::ComponentHandle newIdHandle() const noexcept { return m_newId.handle(); }
    [[nodiscard]] gui::ComponentHandle newHandle() const noexcept { return m_newNode; }
    [[nodiscard]] gui::ComponentHandle rowListHandle() const noexcept { return m_rowsNode; }
    [[nodiscard]] gui::ComponentHandle valueHandle() const noexcept { return m_value.handle(); }
    [[nodiscard]] gui::ComponentHandle setHandle() const noexcept { return m_setNode; }
    [[nodiscard]] gui::ComponentHandle resetHandle() const noexcept { return m_resetNode; }
    [[nodiscard]] gui::ComponentHandle removeHandle() const noexcept { return m_removeNode; }
    [[nodiscard]] gui::ComponentHandle addNameHandle() const noexcept { return m_addName.handle(); }
    [[nodiscard]] gui::ComponentHandle addHandle() const noexcept { return m_addNode; }
    [[nodiscard]] gui::ComponentHandle checkHandle() const noexcept { return m_checkNode; }
    [[nodiscard]] gui::ComponentHandle applyHandle() const noexcept { return m_applyNode; }
    [[nodiscard]] gui::ComponentHandle discardHandle() const noexcept { return m_discardNode; }
    [[nodiscard]] gui::ComponentHandle revertHandle() const noexcept { return m_revertNode; }
    [[nodiscard]] gui::ComponentHandle issuesHandle() const noexcept { return m_issuesNode; }
    // 시험: 왼쪽 목록 · 오른쪽 줄 · 문제 줄의 목록 안 자리 (보이지 않으면 nullopt)
    [[nodiscard]] std::optional<gui::LayoutRect> itemBounds(usize item) const;
    [[nodiscard]] std::optional<gui::LayoutRect> issueBounds(usize line) const;
    [[nodiscard]] std::optional<gui::LayoutRect> rowBounds(usize row) const;

private:
    void selectKind(content::ContentKind k);
    void selectItem(usize item);
    void syncFromView();
    void rebuildItems();
    void rebuildRows();
    void applyEnabled();
    void selectRow(std::optional<usize> row);
    void loadValue();
    [[nodiscard]] const FormField* selectedField() const;
    [[nodiscard]] const FormSection* selectedSection() const;
    [[nodiscard]] std::vector<std::string> addMatches() const;
    // Prefab 폼의 일 — 고친 JSON 을 m_text 에 (검사 · 적용은 단추로)
    bool editPrefab(const std::function<Expected<void>(ecs::Json& prefab)>& f);
    void setField();
    void resetField();
    void toggleBool();
    void removeComponent();
    void addComponent();
    void pickTriggerNodeToRemove(); // 노드 목록 메뉴 → removeTriggerNode (그 노드의 연결도)
    void pickTriggerNodeType();     // 범주 ▸ (이벤트 · 조건 · 효과) · 연결 더하기 ▸
    void pickTriggerNodeTypeIn(trigger::NodeCategory category); // 그 범주의 종류 → addTriggerNode
    void pickTriggerLinkFrom();     // 연결 더하기 1 — 시작 노드 (ADR-0277)
    void pickTriggerLinkTo(const std::string& from); // 연결 더하기 2 — 끝 노드 (조건이면 else 갈래도)
    struct TriggerParamSel {        // 고른 트리거 키 줄
        std::string node;
        const trigger::ParamSpec* param = nullptr; // 정적 표
        const ecs::Json* value = nullptr;          // 쓴 값 (m_trigger 안 — 없으면 nullptr)
    };
    [[nodiscard]] std::optional<TriggerParamSel> selectedTriggerParam() const;
    [[nodiscard]] const ecs::Json& triggerJson() const; // m_text 의 파싱 (바뀔 때만 다시)
    [[nodiscard]] std::string selectedValueText() const; // 값 칸이 따라갈 지금 값 (폼 필드 · 트리거 키)
    [[nodiscard]] bool selectedBool() const;
    void setTriggerValue();
    void unsetTriggerValue();
    void emitContent(WorkspaceIntent::Kind kind);
    void syncCode();
    gui::EventReply itemEvent(const gui::RoutedEvent& ev);
    gui::EventReply rowEvent(const gui::RoutedEvent& ev);
    gui::EventReply issueEvent(const gui::RoutedEvent& ev);
    [[nodiscard]] bool scriptEditing() const; // 스크립트 항목을 편집기로 — 실시간 진단을 한다
    void showMarks();                         // ScriptMark (글 바이트) → 편집기 밑줄 (줄 · 바이트)
    [[nodiscard]] CodePos markPos(usize offset) const; // m_text 의 바이트 → 편집기 자리
    [[nodiscard]] usize offsetOf(CodePos pos) const;    // 편집기 자리 → m_text 의 바이트
    [[nodiscard]] usize caretOffset() const { return offsetOf(m_code.buffer().selection().caret); }
    void updatePopup();                                 // ScriptAssist 의 완성 세션 → 편집기의 떠 있는 목록
    void acceptCompletion();
    bool completionKeys(const gui::KeyEvent& k);
    void updateTip();      // 서명 · hover → 편집기의 떠 있는 설명 (layout 마다)
    void applyQuickFix(usize index);
    void stashDraft();     // 지금 스크립트의 고친 글을 drafts 에 (같으면 지운다)
    void formatScript();   // Shift+Alt+F — 서식 맞추기 (script::formatSource, UI-R5-02)
    void startRename();    // F2
    void startSearch();    // Ctrl+Shift+F
    void closeSignature();

    PanelContext& m_ctx;
    TextField m_filter, m_newId, m_value, m_addName;
    CodeEditor m_code{13.0};
    SyntaxHighlighter m_syntax;
    std::string m_codeSynced;   // 편집기에 마지막으로 넣은 · 받은 글 (m_text 와 다르면 바깥에서 바뀌었다)
    bool m_codeShown = false;   // 편집기 칸이 보인다 (아니면 0 크기 · 포커스 못 받음)
    ScriptAssist m_assist;      // 실시간 진단의 때 · 편집 번호 (ImGui 편집기와 같다)
    std::string m_assistFor;    // 그 진단의 항목 (종류 + id — 바뀌면 reset)
    f64 m_now = 0.0;            // 마지막으로 앱이 알려 준 때
    bool m_completionWanted = false; // '.' · Ctrl+Space — 앱에 물을 것
    // hover · 서명 (ADR-0206)
    std::optional<CodePos> m_hoverAt; // 마우스가 멈춘 글자 자리 (바뀌면 다시 센다)
    f64 m_hoverSince = 0.0;
    std::optional<usize> m_hoverWanted;   // 앱에 물을 자리 (글 바이트)
    bool m_hoverForSignature = false;     // 그 물음이 서명의 것
    std::optional<usize> m_signatureParen; // 연 '(' 의 글 바이트 — 열린 동안
    usize m_signatureLine = 0;
    std::optional<script::HoverInfo> m_signatureInfo;
    // 색인 (ADR-0207)
    std::optional<ScriptNavRequest> m_navWanted;
    std::optional<usize> m_pendingCaret; // 다른 항목을 연 뒤 글이 오면 그 바이트로
    std::string m_referencesOf;
    std::vector<ScriptReference> m_references;
    bool m_revealRefs = false; // 새 참조 — 문제 칸을 그쪽으로 스크롤
    std::string m_refsHeader;  // 참조 · 찾기 목록의 머리 줄
    enum class PopupMode : u8 { None, Completion, QuickFix };
    PopupMode m_popupMode = PopupMode::None;
    std::vector<script::QuickFix> m_fixes;
    usize m_fixSelected = 0;
    ScriptDrafts m_drafts;       // 다른 스크립트의 고친 글 (ADR-0208)
    usize m_renameOffset = 0;    // F2 를 누른 캐럿 (글 바이트)
    services::ScriptDebugService* m_debugger = nullptr; // 빌림 (ADR-0211)
    std::optional<usize> m_pendingLine; // 다른 스크립트를 연 뒤 글이 오면 그 줄 (0 부터)
    struct IssueRef {           // 문제 줄의 갈래 — 실시간 진단의 머리 · 그 진단 · 참조
        bool live = false;
        std::optional<usize> mark;
        std::optional<usize> reference;
    };
    std::vector<IssueRef> m_issueRefs; // m_issueLines 와 같은 수
    ContentView m_view;
    // 편집 상태 (ImGui ContentPanelState 와 같은 뜻)
    content::ContentKind m_kind = content::ContentKind::Prefab;
    std::string m_selected;
    std::string m_text;   // 고치는 글
    std::string m_loaded; // 마지막으로 불러온 글
    bool m_isNew = false;
    bool m_needLoad = false;                  // 고른 뒤 아직 지금 값을 받지 못했다 (다음 보기에서)
    std::optional<std::string> m_pendingFrom; // 적용 · 팩 값으로를 보낸 때의 지금 값
    std::optional<std::string> m_sendFrom;    // 의도를 낸 때의 지금 값 (setResult 의 sent 면 m_pendingFrom 으로)
    std::vector<ContentIssueLine> m_issues;
    std::vector<ContentIssueLine> m_issueLines; // 보이는 줄 (문제의 줄바꿈마다 · Editor 거절)
    std::string m_formError;
    // 폼 (m_text 가 바뀔 때만 다시)
    std::string m_formText;
    std::vector<FormSection> m_sections;
    std::vector<std::string> m_formWarnings;
    std::vector<std::string> m_collapsed;
    mutable std::string m_triggerText; // m_trigger 를 만든 글
    mutable ecs::Json m_trigger;
    mutable bool m_triggerParsed = false;
    std::vector<Item> m_items;
    std::string m_itemsFilter;                        // m_items 를 만든 거르기 · 종류 (바뀌면 배치가 다시)
    std::optional<content::ContentKind> m_itemsKind;
    std::vector<Row> m_rows;
    std::vector<gui::ListItemKey> m_itemKeys, m_rowKeys, m_issueKeys;
    std::optional<usize> m_selRow;
    Row::Kind m_selKind = Row::Kind::Text;
    std::string m_selComponent, m_selField;
    std::string m_appliedFilter;
    uihost::UiHost* m_host = nullptr;
    gui::ComponentHandle m_root, m_kindBar, m_overlayNode, m_body, m_left, m_itemsNode, m_newRow, m_newNode, m_right,
        m_titleNode, m_rowsNode, m_codeNode, m_label, m_editRow, m_setNode, m_resetNode, m_compRow, m_removeNode, m_addNode, m_actionRow,
        m_checkNode, m_applyNode, m_discardNode, m_revertNode, m_issuesNode;
    std::array<gui::ComponentHandle, kKinds> m_kindNodes{};
    std::array<std::unique_ptr<gui::Button>, kKinds> m_kindButtons;
    std::unique_ptr<gui::Button> m_new, m_set, m_reset, m_remove, m_add, m_check, m_apply, m_discard, m_revert;
    gui::ListView m_itemList, m_rowList, m_issueList;
    gui::LayoutRect m_itemBounds, m_rowBounds, m_issueBounds;
};

} // namespace sbx::editor::gui
