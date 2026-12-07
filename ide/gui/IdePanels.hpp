#pragma once
// GenesyraIDE 의 패널 (IDE-P3, ADR-0217) — 공용 GraphicsUI 컨트롤 (GenesyraGuiKit) 위. 패널마다 IUiScreen 하나 (DockWorkspace 의 탭).
//
//   IdeListPanel    한 줄 머리글 + 줄 목록 (들여쓰기 · 보조 글 · 색). 누르기 · Enter = 그 줄 (activate), ↑ ↓ = 고르기, 휠 = 스크롤.
//                   오른쪽 누르기 · Shift+F10 = 맥락 (setContext — 그 줄을 고르고, 빈 곳이면 nullopt). 패널 키 (setKeys — F2 · Delete 같은 것).
//                   이름 묻기 (prompt — 머리글 아래 한 줄 글 칸: Enter = 그 글 · Esc = 그만, ADR-0220).
//                   끌어다 놓기 (setDragDrop — GraphicsUI DragDropManager, ADR-0224): 줄을 누른 채 4 px 넘게 움직이면 끌기, 놓은 자리의
//                   줄 (없으면 빈 곳) 로 drop, Esc = 그만. 누르기의 일 (activate) 은 끌지 않고 뗀 때
//                   프로젝트 탐색기 · 출력 · 문제 · 찾기 결과가 같이 쓴다
//   IdeEditorPanel  열린 문서 탭 줄 + 코드 편집 컨트롤 (CodeEditor — 구문 색 · 접기 · 찾기 · 바꾸기 · 되돌리기 · IME). 편집기 하나에 문서를
//                   바꿔 싣는다 — 문서를 바꾸면 그 문서의 되돌리기 기록은 남지 않는다 (DocumentService 의 글은 남는다, [계획] 문서마다 편집기).
//                   스크립트 편집 도움 (ScriptCodeAssist — 완성 · hover · 서명 · F12 · Shift+F12 · F2 · Ctrl+. · 진단, ADR-0219) 이 편집기 키를
//                   먼저 받는다 (작업 공간이 켜고 작업 공간을 준다)
//   IdeStatusBar    아래 띠 한 줄 (상태 · 인코딩 · 줄 · 칸 · 형식)
//
// 처리하지 않은 키 (Ctrl+S 같은 IDE 단축키) 는 IdeContext::globalKey 로 — 작업 공간이 받는다.

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <graphics-ui/core/drag_drop.hpp>
#include <graphics-ui/core/scroll.hpp>

#include "editor/gui/CodeEditor.hpp"
#include "editor/gui/GuiSyntaxHighlighter.hpp"
#include "editor/gui/ScriptCodeAssist.hpp"
#include "editor/gui/SyntaxHighlighter.hpp"
#include "editor/gui/TextField.hpp"
#include "editor/services/StudioTokens.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::ide::gui {

namespace gui = graphics_ui::core;

struct IdeContext {
    editor::services::StudioTheme theme = editor::services::StudioTheme::Dark;
    std::function<bool(const gui::KeyEvent&)> globalKey; // 패널이 처리하지 않은 키 (true = 썼다)
};

enum class IdeTone : u8 { Text, Muted, Accent, Warning, Error };

struct IdeRow {
    std::string text;
    std::string detail; // 오른쪽 보조 글 (없어도 된다)
    u32 indent = 0;     // 들여쓰기 단계
    IdeTone tone = IdeTone::Text;
    bool operator==(const IdeRow&) const = default;
};

class IdeListPanel final : public uihost::IUiScreen {
public:
    static constexpr double kRowHeight = 22.0;
    static constexpr double kPromptHeight = 24.0;
    using Activate = std::function<void(usize row)>;
    using Context = std::function<void(std::optional<usize> row)>;      // 맥락 메뉴를 열 곳 (줄 · 빈 곳)
    using Keys = std::function<bool(const gui::KeyEvent& k)>;           // 목록이 처리하지 않은 키 (globalKey 보다 먼저)
    using PromptDone = std::function<void(std::optional<std::string>)>; // nullopt = 그만
    struct DragDrop {
        std::function<std::optional<std::string>(usize row)> label;              // 끌 수 있으면 미리 보기 글 (nullopt = 끌 수 없다)
        std::function<bool(usize from, std::optional<usize> to)> canDrop;      // 놓을 수 있는 자리 (칠하기)
        std::function<void(usize from, std::optional<usize> to)> drop;         // 놓았다 (to = 줄 · 빈 곳이면 nullopt)
    };
    static constexpr double kDragThreshold = 4.0; // px — 이보다 적게 움직이면 누르기

    IdeListPanel(IdeContext& ctx, std::string header) : m_ctx(ctx), m_header(std::move(header)) {}

    void setHeader(std::string header) { m_header = std::move(header); }
    [[nodiscard]] const std::string& header() const noexcept { return m_header; }
    void setRows(std::vector<IdeRow> rows); // 고른 줄은 차례로 남는다 (줄 수보다 크면 없앤다)
    [[nodiscard]] const std::vector<IdeRow>& rows() const noexcept { return m_rows; }
    void setActivate(Activate activate) { m_activate = std::move(activate); }
    // 그 줄을 누른 것과 같다 (시험 · 키)
    void activateRow(usize row) {
        if (m_activate && row < m_rows.size()) {
            m_activate(row);
        }
    }
    void setContext(Context context) { m_context = std::move(context); }
    void setKeys(Keys keys) { m_panelKeys = std::move(keys); }
    // 한 줄 글 칸을 연다 (label = 머리글 자리, initial = 고른 채). done 은 한 번 — Enter · Esc · 다시 열기 (그만)
    void prompt(std::string label, std::string initial, PromptDone done);
    void cancelPrompt();
    [[nodiscard]] bool prompting() const noexcept { return m_promptDone != nullptr; }
    [[nodiscard]] const std::string& promptLabel() const noexcept { return m_promptLabel; }
    [[nodiscard]] const std::string& promptText() const noexcept { return m_field.value(); }
    void focusList();
    void setDragDrop(DragDrop hooks) { m_dragHooks = std::move(hooks); }
    [[nodiscard]] bool dragging() const noexcept { return m_drag.has_value(); }
    [[nodiscard]] std::optional<usize> dropRow() const noexcept { return m_dropRow; } // 끄는 동안 놓을 줄
    [[nodiscard]] std::optional<usize> selected() const noexcept { return m_selected; }
    void select(std::optional<usize> row);
    void reveal(usize row);
    // 패널 기준 줄 자리 (마지막 그리기 — 보이는 줄만, 시험)
    [[nodiscard]] std::optional<gui::LayoutRect> rowBounds(usize row) const;

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

private:
    gui::EventReply listEvent(const gui::RoutedEvent& ev);
    bool promptKey(const gui::KeyEvent& k);
    void finishPrompt(std::optional<std::string> text);
    [[nodiscard]] std::optional<usize> rowAt(double x, double y) const; // 호스트 좌표
    void endDrag(bool commit);

    IdeContext& m_ctx;
    std::string m_header;
    std::vector<IdeRow> m_rows;
    std::optional<usize> m_selected;
    Activate m_activate;
    Context m_context;
    Keys m_panelKeys;
    editor::gui::TextField m_field{"", 13.0};
    std::string m_promptLabel;
    PromptDone m_promptDone;
    std::vector<gui::ListItemKey> m_keys;
    // 끌어다 놓기 — 누른 줄 · 자리, 끄는 세션 (GraphicsUI DragDropManager — 목록 하나가 놓을 곳, 줄은 놓을 때 이 패널이 고른다)
    DragDrop m_dragHooks;
    std::unique_ptr<gui::DragDropManager> m_dnd;
    std::optional<usize> m_press;
    gui::LayoutPoint m_pressAt;
    std::optional<gui::DragSessionId> m_drag;
    usize m_dragFrom = 0;
    std::string m_dragLabel;
    gui::LayoutPoint m_dragAt;
    std::optional<usize> m_dropRow;
    bool m_dropOk = false;
    gui::LayoutRect m_targetBounds; // 등록한 놓을 곳 (바뀌면 다시)
    uihost::UiHost* m_host = nullptr;
    gui::ComponentHandle m_root, m_headerNode, m_promptNode, m_listNode;
    gui::ListView m_list;
    gui::LayoutRect m_listBounds;
};

class IdeEditorPanel final : public uihost::IUiScreen {
public:
    static constexpr double kTabsHeight = 28.0;

    struct Tab {
        std::string title;
        bool dirty = false;
        bool operator==(const Tab&) const = default;
    };

    explicit IdeEditorPanel(IdeContext& ctx);

    // 탭 줄 — active = 편집기에 실린 문서의 탭 (없으면 시작 글)
    void setTabs(std::vector<Tab> tabs, std::optional<usize> active);
    [[nodiscard]] const std::vector<Tab>& tabs() const noexcept { return m_tabs; }
    [[nodiscard]] std::optional<usize> activeTab() const noexcept { return m_active; }
    void setOnTab(std::function<void(usize)> onTab) { m_onTab = std::move(onTab); }
    void setOnChanged(std::function<void()> onChanged) { m_onChanged = std::move(onChanged); }
    [[nodiscard]] std::optional<gui::LayoutRect> tabBounds(usize tab) const; // 패널 기준 (마지막 그리기)

    // 문서를 싣는다 (캐럿 · 스크롤은 처음으로). syntax 가 있으면 그 구문 색, 없으면 한 색
    // gui = GraphicsUI 강조기의 언어 (GXML · GCSS — ADR-0236). syntax 가 있으면 그것이 먼저
    void load(std::string_view text, std::optional<editor::SyntaxLanguage> syntax, bool readOnly,
              std::optional<graphics_ui::core::SyntaxLanguage> gui = std::nullopt);
    // 꺼내 둔 상태로 싣는다 (IDE-P5-03, ADR-0231) — 되돌리기 · 캐럿 · 스크롤 · 접기 그대로. 그사이 글이 바깥에서 바뀌었으면 (프로젝트
    // 바꾸기 · 다른 파일의 이름 바꾸기 · 복구) 다른 줄만 한 되돌리기 단계로 싣는다 (Ctrl+Z 로 그 문서의 바뀜을 되돌린다)
    void restore(editor::gui::CodeEditorView view, std::string_view text, std::optional<editor::SyntaxLanguage> syntax, bool readOnly,
                 std::optional<graphics_ui::core::SyntaxLanguage> gui = std::nullopt);
    [[nodiscard]] editor::gui::CodeEditor& editor() noexcept { return m_editor; }
    [[nodiscard]] const editor::gui::CodeEditor& editor() const noexcept { return m_editor; }
    // 괄호 · 따옴표 자동 닫기 (IDE-P5-04, ADR-0233 — 설정 autoClose). 줄 주석 · 줄 옮기기는 늘 켜짐
    void setAutoClose(bool on);
    [[nodiscard]] editor::gui::ScriptCodeAssist& assist() noexcept { return m_assist; }
    [[nodiscard]] const editor::gui::ScriptCodeAssist& assist() const noexcept { return m_assist; }
    void focusEditor();
    [[nodiscard]] bool editorFocused() const; // 이 패널 호스트의 포커스가 편집기에

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

private:
    gui::EventReply tabsEvent(const gui::RoutedEvent& ev);
    void configure(std::optional<editor::SyntaxLanguage> syntax, bool readOnly, std::optional<graphics_ui::core::SyntaxLanguage> gui);
    void applyEditing(); // 구문 · 설정으로 편집 도움 (ADR-0233)

    IdeContext& m_ctx;
    editor::gui::CodeEditor m_editor{13.0};
    editor::gui::SyntaxHighlighter m_highlighter;
    editor::gui::GuiSyntaxHighlighter m_guiHighlighter; // GXML · GCSS (GraphicsUI 강조기 — ADR-0236)
    editor::gui::ScriptCodeAssist m_assist;
    std::optional<editor::SyntaxLanguage> m_syntax; // 실린 문서의 구문 (편집 도움을 다시 고를 때)
    bool m_autoClose = true;
    std::vector<Tab> m_tabs;
    std::optional<usize> m_active;
    std::vector<gui::LayoutRect> m_tabRects; // 탭 줄 기준
    gui::LayoutRect m_tabsBounds;
    std::function<void(usize)> m_onTab;
    std::function<void()> m_onChanged;
    uihost::UiHost* m_host = nullptr;
    gui::ComponentHandle m_root, m_tabsNode, m_editorNode;
};

class IdeStatusBar final : public uihost::IUiScreen {
public:
    static constexpr double kHeight = 24.0;

    explicit IdeStatusBar(IdeContext& ctx) : m_ctx(ctx) {}
    void setText(std::string left, std::string right) {
        m_left = std::move(left);
        m_right = std::move(right);
    }
    [[nodiscard]] const std::string& left() const noexcept { return m_left; }
    [[nodiscard]] const std::string& right() const noexcept { return m_right; }

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

private:
    IdeContext& m_ctx;
    std::string m_left, m_right;
    gui::ComponentHandle m_root;
};

} // namespace sbx::ide::gui
