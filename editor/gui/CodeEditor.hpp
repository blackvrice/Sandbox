#pragma once
// 여러 줄 코드 편집 컨트롤 (UI-R5-01, ADR-0202) — GraphicsUI 에 아직 없다 (GUI-UP-04). Genesyra Custom Control: 글은 CodeBuffer
// (줄 버퍼 · 그래핌 경계 — TextInput 과 같은 분절), 이 클래스는 컴포넌트 하나에 거는 입력 · 그리기. TextField 처럼 화면이 소유한다.
//
//   그리기   보이는 줄만 (가상 — 10 만 줄도 frame 마다 화면 높이만큼): 줄 번호 칸 (중단점 · 지금 줄 표시), 캐럿 줄 바탕, 선택, 글
//            (구문 색 — ICodeHighlighter 가 준 구간, 없으면 한 색), 진단 밑줄 (CodeMark), 캐럿. 글자 자리는 호스트의 글자 측정
//            (비례 글꼴도 — 위아래 옮기기는 x 를 기억해 그 줄의 가까운 경계로)
//   입력     확정 글자 · IME 결과 = 호스트의 글자 대상 (UiHost::setTextTarget — 한 묶음 = 한 단계), 키: ← → (Ctrl = 낱말) ↑ ↓ PgUp
//            PgDn Home (빈칸 뒤 ↔ 처음) End, Ctrl+Home/End, Shift = 선택, Backspace · Delete (Ctrl = 낱말), Enter (들여쓰기 잇기),
//            Tab · Shift+Tab, Ctrl+A · C · X · V · Z · Y · Shift+Z (macOS 는 Cmd 도). 누르기 = 캐럿, Shift+누르기 · 끌기 = 선택, 휠 = 스크롤.
//            Esc · F 키 · 처리하지 않은 Ctrl 조합은 화면의 KeyHook 으로 (패널 단축키)
//   떠 있는 목록 (ADR-0205) CodePopup — 소비자 (완성) 가 채우는 목록을 글자 자리 아래 (칸 끝이면 위) 에 편집기 안에서 그린다 (GraphicsUI
//            팝업 없이 — GUI-UP-03). 열린 동안 키는 PopupKeys 가 먼저, 줄을 누르면 PopupPick
//   떠 있는 설명 (ADR-0206) CodeTip — 글 줄 (색 갈래 · 폭에 맞춰 낱말 단위로 감음) 을 글자 자리 아래 · 위에. hover · 서명 안내.
//            마우스가 멈춘 글자 자리는 hoverPos (글 위일 때만 — 줄 끝 너머 · 줄 번호 칸 · 칸 밖이면 nullopt)
//   떠 있는 입력 칸 (ADR-0208) 한 줄 글 칸 (이름 바꾸기의 새 이름) — 열린 동안 키 · 확정 글자는 이 칸으로 (문서는 고치지 않는다).
//            처음 글은 모두 골라져 있어 치면 바뀐다, Backspace · Enter (done(글)) · Esc (done(nullopt)), 칸 밖을 누르면 취소
//   찾기 · 바꾸기 (UI-R5-04, ADR-0209) Ctrl+F = 찾기 줄 (고른 한 줄 글이 있으면 그것), Ctrl+H = 바꾸기 칸까지. 열린 동안 키 · 글자는 줄로
//            (치는 대로 연 자리부터 가까운 일치를 고른다), Enter · ↓ · F3 = 다음, Shift+Enter · ↑ · Shift+F3 = 이전, 바꾸기 칸의 Enter =
//            하나 바꾸고 다음, Ctrl+Enter = 모두 바꾸기 (한 되돌리기 단계), Tab = 칸 바꾸기, Alt+C = 대소문자, Esc · 줄 밖 누르기 = 닫기
//            (고른 일치는 남는다). 닫힌 뒤에도 F3 · Shift+F3. 보이는 줄의 일치를 칠하고 "3 / 12"
//   접기 (UI-R5-01, ADR-0210) 들여쓰기 기준 — 아래 첫 글 줄이 더 들여 쓰였으면 그 줄은 접을 수 있고, 더 들여 쓴 줄이 이어지는 데까지
//            접힌다 (언어를 모른다 — 스크립트 · JSON 모두). 줄 번호 칸의 ▾ / ▸ 를 누르거나 Ctrl+Shift+[ · ] (캐럿을 품은 가장 안쪽).
//            화면은 "보이는 줄" 차례 (행) 로 — 스크롤 · 캐럿 · 위아래 · 누르기 · 떠 있는 칸 자리가 모두 행. 캐럿이 접힌 안으로 가면 편다.
//            편집 뒤 접은 줄은 버퍼의 변경 기록으로 옮기고 (줄 수 차), 더는 접을 수 없으면 편다
//   줄 · 짝 (IDE-P5-04, ADR-0233) Alt+↑↓ = 고른 줄 옮기기, Shift+Alt+↑↓ = 한 벌 더, Ctrl+/ = 줄 주석 (CodeEditing::lineComment — 없으면
//            화면의 것), 짝 (CodeEditing::pairs) — 여는 글자는 뒤가 비었거나 닫는 쪽 글자면 닫는 글자까지 넣고 (선택이 있으면 감싼다),
//            자동으로 닫은 글자 앞에서 그 글자를 치면 넘어가고, 그 사이 Backspace 는 둘 다 지운다. 괄호 사이 Enter 는 블록으로 벌린다
//   여러 커서 (IDE-P5-04, ADR-0238) Alt+누르기 = 커서 더하기, Ctrl+Alt+↑↓ = 위 · 아래 줄에 더하기, Ctrl+D = 다음 같은 글 (빈 선택이면 낱말),
//            Ctrl+Shift+L = 모든 같은 글, Esc = 하나로. 치기 · 지우기 · Enter · Tab · 옮기기는 커서마다, 복사는 선택들을 줄로 잇고 붙여넣기는
//            줄 수가 커서 수와 같으면 하나씩 나눈다. 짝 자동 닫기 · 줄 단위 일은 주 커서만 (더한 것을 버린다)
//   못 하는 것 [계획] 분할 편집, 접은 줄째 옮기기 (지금은 펴고 옮긴다), 탭 글자는 넓히지 않는다 (Tab 키는 빈칸을 넣는다)

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <graphics-ui/core/controls.hpp>

#include "editor/gui/CodeBuffer.hpp"
#include "editor/services/StudioTokens.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::editor::gui {

namespace gui = graphics_ui::core;

enum class CodeTokenKind : u8 { Text, Keyword, Type, Name, Number, String, Comment, Punct };

struct CodeSpan { // 그 줄 안 [begin, end) 바이트
    usize begin = 0;
    usize end = 0;
    CodeTokenKind kind = CodeTokenKind::Text;
};

// 구문 색 — 보이는 줄마다 부른다 (여러 줄 주석 같은 상태는 구현이 buffer.revision() 으로 캐시한다)
class ICodeHighlighter {
public:
    virtual ~ICodeHighlighter() = default;
    virtual void spans(const CodeBuffer& buffer, usize line, std::vector<CodeSpan>& out) = 0;
};

struct CodePopup { // 떠 있는 목록 (완성 후보)
    CodePos anchor;   // 붙는 글자 자리 — 그 줄 아래
    std::vector<std::string> labels;
    std::vector<std::string> details; // labels 와 같은 수 (비어도 된다)
    usize selected = 0;
};

struct CodeTip { // 떠 있는 설명 (hover · 서명)
    struct Line {
        enum class Tone : u8 { Text, Muted, Error, Warning };
        std::string text;
        Tone tone = Tone::Text;
    };
    CodePos anchor;     // 붙는 글자 자리
    bool above = false; // true = 그 줄 위 (서명 — 치는 줄을 가리지 않게), false = 아래 (hover)
    std::vector<Line> lines;
};

// 문서마다 둘 편집 상태 (IDE-P5-03, ADR-0231) — 버퍼 통째 (글 · 선택 · 되돌리기 기록) · 스크롤 · 접은 줄. 탭을 바꿔도 되돌리기 · 캐럿 ·
// 스크롤 · 접기가 그 문서에 남는다 (편집기 하나에 바꿔 싣는다)
struct CodeEditorView {
    CodeBuffer buffer;
    double scrollX = 0.0;
    double scrollY = 0.0;
    std::vector<usize> folded;
};

// 언어마다 편집 도움 (IDE-P5-04, ADR-0233) — 비면 끈다. 짝은 ASCII 두 글자씩 (여는 · 닫는 — 따옴표는 같은 글자)
struct CodeEditing {
    std::string lineComment; // Ctrl+/ 줄 주석 ("//"). 비면 Ctrl+/ 는 화면의 것
    std::string pairs;       // 자동으로 닫는 짝 "()[]{}\"\"" — 비면 끔
    bool operator==(const CodeEditing&) const = default;
};

struct CodeMark { // 진단 밑줄
    enum class Kind : u8 { Error, Warning, Info };
    Kind kind = Kind::Error;
    CodePos begin;
    CodePos end;
};

class CodeEditor {
public:
    using Changed = std::function<void()>; // 글이 바뀐 뒤 (치기 · 지우기 · 붙여넣기 · 되돌리기)
    using KeyHook = std::function<bool(const gui::KeyEvent&)>;
    using PopupPick = std::function<void(usize index)>;
    using InputDone = std::function<void(std::optional<std::string> text)>; // nullopt = 취소
    static constexpr usize kPopupRows = 8; // 한 번에 보이는 후보 줄

    explicit CodeEditor(double emSize = 13.0) : m_em(emSize) {}

    Expected<void> mount(uihost::UiHost& host, gui::ComponentHandle handle, Changed changed = {}, KeyHook keys = {});

    // 문서 바꾸기 (되돌리기 기록 · 스크롤을 비운다)
    void setText(std::string_view text);
    // 지금 문서의 상태를 꺼낸다 (ADR-0231) — 편집기는 빈 문서가 된다 (곧 다른 문서를 싣는다)
    [[nodiscard]] CodeEditorView takeView();
    // 꺼내 둔 상태로 — 되돌리기 기록 · 캐럿 · 스크롤 · 접기가 그대로. 편집 번호는 앞 문서보다 크게 (캐시를 다시)
    void restoreView(CodeEditorView view);
    [[nodiscard]] std::string text() const { return m_buffer.text(); }
    [[nodiscard]] CodeBuffer& buffer() noexcept { return m_buffer; }
    [[nodiscard]] const CodeBuffer& buffer() const noexcept { return m_buffer; }
    void setHighlighter(ICodeHighlighter* highlighter) noexcept { m_highlighter = highlighter; }
    [[nodiscard]] ICodeHighlighter* highlighter() const noexcept { return m_highlighter; }
    void setMarks(std::vector<CodeMark> marks) { m_marks = std::move(marks); }
    [[nodiscard]] const std::vector<CodeMark>& marks() const noexcept { return m_marks; }
    void setBreakpoints(std::vector<usize> lines) { m_breakpoints = std::move(lines); }
    [[nodiscard]] const std::vector<usize>& breakpoints() const noexcept { return m_breakpoints; }
    [[nodiscard]] std::optional<usize> currentLine() const noexcept { return m_currentLine; }
    void setCurrentLine(std::optional<usize> line) noexcept { m_currentLine = line; } // 디버거가 멈춘 줄
    // 줄 번호 칸 왼쪽 끝 (중단점 칸) 을 눌렀다 — 소비자가 중단점을 바꾼다 (ADR-0211). 없으면 그 칸도 줄 고르기
    void setBreakpointToggle(std::function<void(usize line)> toggle) { m_breakpointToggle = std::move(toggle); }
    void setReadOnly(bool readOnly) noexcept { m_readOnly = readOnly; }
    // 줄 주석 · 짝 (ADR-0233). 바꾸면 자동으로 닫은 짝의 기억은 버린다
    void setEditing(CodeEditing editing);
    [[nodiscard]] const CodeEditing& editing() const noexcept { return m_editing; }
    // 시험: 자동으로 닫은 (덮어 칠 · 같이 지울) 닫는 글자 자리 — 버퍼가 다른 길로 바뀌었으면 빈 목록
    [[nodiscard]] std::vector<CodePos> autoClosed() const;
    // 떠 있는 목록 (nullopt = 닫기). keys = 열린 동안 먼저 받을 키 (처리하면 true), pick = 줄을 눌렀다
    void setPopup(std::optional<CodePopup> popup) { m_popup = std::move(popup); }
    [[nodiscard]] const std::optional<CodePopup>& popup() const noexcept { return m_popup; }
    void setPopupHandlers(KeyHook keys, PopupPick pick) {
        m_popupKeys = std::move(keys);
        m_popupPick = std::move(pick);
    }
    [[nodiscard]] std::optional<gui::LayoutRect> popupRect() const; // 컴포넌트 기준 (마지막 그리기 크기로)
    void setTip(std::optional<CodeTip> tip) { m_tip = std::move(tip); }
    [[nodiscard]] const std::optional<CodeTip>& tip() const noexcept { return m_tip; }
    [[nodiscard]] std::optional<gui::LayoutRect> tipRect() const noexcept { return m_tipRect; } // 마지막 그리기 (컴포넌트 기준)
    [[nodiscard]] std::optional<CodePos> hoverPos() const noexcept { return m_hoverPos; }
    // 떠 있는 입력 칸 — 그 글자 줄 아래에. done 은 한 번 (Enter · Esc · 바깥 누르기 · 다시 열기)
    void openInput(CodePos anchor, std::string initial, std::string label, InputDone done);
    void cancelInput();
    [[nodiscard]] bool inputOpen() const noexcept { return m_inputDone != nullptr; }
    [[nodiscard]] const std::string& inputText() const noexcept { return m_inputText; }
    [[nodiscard]] std::optional<gui::LayoutRect> inputRect() const noexcept { return m_inputRect; }
    // 접기 (ADR-0210)
    [[nodiscard]] bool foldable(usize line) const;
    [[nodiscard]] std::optional<usize> foldEnd(usize line) const; // 접으면 숨는 마지막 줄 (접을 수 없으면 nullopt)
    [[nodiscard]] bool folded(usize line) const;
    [[nodiscard]] std::vector<usize> foldedLines() const;
    bool foldAt(usize line);   // 그 줄 (접을 수 있으면) 또는 그 줄을 품은 가장 안쪽 구역
    bool unfoldAt(usize line); // 그 줄을 품거나 그 줄에서 시작하는 접힘 전부
    void unfoldAll();
    [[nodiscard]] usize rowCount() const;          // 보이는 줄 수
    [[nodiscard]] usize rowOf(usize line) const;    // 그 줄의 화면 차례 (접힌 안이면 접은 줄의 차례)
    [[nodiscard]] usize lineAtRow(usize row) const; // 화면 차례의 줄
    // 찾기 · 바꾸기 (ADR-0209)
    void openFind(bool replace);
    void closeFind() noexcept { m_find.open = false; }
    [[nodiscard]] bool findOpen() const noexcept { return m_find.open; }
    [[nodiscard]] bool replaceOpen() const noexcept { return m_find.open && m_find.replace; }
    [[nodiscard]] const std::string& findQuery() const noexcept { return m_find.query; }
    [[nodiscard]] const std::string& replaceText() const noexcept { return m_find.replacement; }
    [[nodiscard]] bool findCaseSensitive() const noexcept { return m_find.caseSensitive; }
    [[nodiscard]] const std::vector<CodeRange>& findMatches() const; // 지금 찾을 말 · 문서의 일치 (캐시)
    [[nodiscard]] std::optional<usize> currentMatch() const;         // 고른 것이 일치면 그 차례
    [[nodiscard]] const std::string& findNote() const noexcept { return m_find.note; } // "12 곳을 바꿨다"
    bool findNext(bool backwards); // 일치가 없으면 false
    [[nodiscard]] std::optional<gui::LayoutRect> findRect() const noexcept { return m_findRect; }
    // 바깥이 하는 편집 (완성 넣기 등) — 한 되돌리기 단계, Changed 를 부른다. readOnly 면 하지 않는다
    void replace(CodePos begin, CodePos end, std::string_view text);
    // 바깥이 고친 글 전체로 (서식 맞추기 — ADR-0234) — 다른 줄 구역만 한 되돌리기 단계 (CodeBuffer::assign), Changed 를 부른다.
    // readOnly 거나 같으면 하지 않는다 (false)
    bool assignText(std::string_view text);
    // 마지막 확정 글자 묶음 (글자 대상으로 온 것 — 다른 편집이면 비운다). '.' 완성 같은 것
    [[nodiscard]] const std::string& lastTyped() const noexcept { return m_lastTyped; }
    [[nodiscard]] bool readOnly() const noexcept { return m_readOnly; }
    [[nodiscard]] gui::ComponentHandle handle() const noexcept { return m_handle; }

    // 보기 — 컴포넌트 기준 논리 좌표 (UI 단위)
    [[nodiscard]] double lineHeight() const noexcept { return m_em * 1.4; }
    [[nodiscard]] double gutterWidth() const;
    [[nodiscard]] double scrollY() const noexcept { return m_scrollY; }
    [[nodiscard]] usize firstVisibleLine() const noexcept;
    [[nodiscard]] usize visibleLineCount() const noexcept;
    void scrollToLine(usize line);
    // 캐럿이 보이게 스크롤 (편집 · 옮기기 뒤 자동)
    void revealCaret();
    [[nodiscard]] CodePos posAt(double x, double y) const;
    [[nodiscard]] gui::LayoutRect caretRect() const;
    [[nodiscard]] gui::LayoutRect caretRectAt(CodePos p) const;
    // 여러 커서 (ADR-0238) — 주 커서 위 · 아래 줄 (dir = -1 · +1) 의 같은 x 에 커서를 더한다 (맨 위 · 맨 아래 커서 기준)
    bool addCaretVertical(int dir);
    // 시험 · 벤치: 마지막 그리기의 줄 수 (가상 — 보이는 줄만)
    [[nodiscard]] usize linesPainted() const noexcept { return m_linesPainted; }

    void paint(const uihost::UiHost& host, const gui::LayoutBox& box, bool focused, const services::StudioColors& colors,
               uihost::PaintList& out);

private:
    gui::EventReply onEvent(const gui::RoutedEvent& ev);
    bool onKey(const gui::KeyEvent& k);
    void moveVertical(long lines, bool extend);
    void edited();
    void moved();
    [[nodiscard]] double xOf(CodePos p) const; // 글 칸 기준 (스크롤 전)
    [[nodiscard]] double textLeft() const { return gutterWidth() + 6.0; }
    void clampScroll();
    bool inputKey(const gui::KeyEvent& k);
    bool findKey(const gui::KeyEvent& k);
    void syncRows() const;          // 접힘 · 보이는 줄 캐시를 버퍼의 지금 글에 맞춘다
    void unfoldAround(usize line);  // 그 줄을 숨긴 접힘을 편다 (캐럿이 들어갔다)
    [[nodiscard]] double topOf(usize line) const { return static_cast<double>(rowOf(line)) * lineHeight() - m_scrollY; }
    void findFrom(CodePos start); // start 이후 첫 일치 (끝이면 처음으로)
    void replaceCurrent();
    void replaceAll();
    void finishInput(std::optional<std::string> text);
    // 확정 글자 하나 (ASCII) 를 짝 규칙으로 — 처리했으면 true (아니면 보통 넣기)
    bool typePair(char c);
    void typeText(std::string_view utf8); // 확정 글자 묶음 — 짝이 켜졌고 ASCII 묶음이면 글자마다 짝 규칙
    [[nodiscard]] bool autoClosedAtCaret() const; // 캐럿 자리에 자동으로 닫은 글자가 있다
    [[nodiscard]] bool erasesPair() const;        // 캐럿 앞 · 뒤가 한 짝
    [[nodiscard]] std::string blockPairs() const; // Enter 가 블록으로 벌리는 짝 (괄호 — 따옴표 빼고)
    void lineOp(bool down, bool duplicate);       // Alt+↑↓ · Shift+Alt+↑↓
    [[nodiscard]] usize popupFirst() const; // 보이는 첫 후보 (고른 것이 보이게)

    double m_em;
    CodeBuffer m_buffer;
    uihost::UiHost* m_host = nullptr;
    gui::ComponentHandle m_handle;
    Changed m_changed;
    KeyHook m_keys;
    ICodeHighlighter* m_highlighter = nullptr;
    std::vector<CodeMark> m_marks;
    std::vector<usize> m_breakpoints;
    std::optional<usize> m_currentLine;
    std::function<void(usize)> m_breakpointToggle;
    bool m_readOnly = false;
    CodeEditing m_editing;
    // 자동으로 닫은 글자 자리 (캐럿 줄 — 안쪽부터) 와 그때의 편집 번호 (다른 편집 · 옮기기면 버린다)
    std::vector<CodePos> m_autoClosed;
    u64 m_autoRevision = 0;
    gui::LayoutRect m_bounds;  // 마지막 배치 (호스트 좌표 — 포인터를 컴포넌트 기준으로)
    double m_scrollY = 0.0;
    double m_scrollX = 0.0;
    std::optional<double> m_wantX; // 위아래 옮기기의 x (다른 옮기기 · 편집이면 잊는다)
    bool m_dragging = false;
    usize m_linesPainted = 0;
    std::optional<CodePopup> m_popup;
    KeyHook m_popupKeys;
    PopupPick m_popupPick;
    std::string m_lastTyped;
    std::optional<CodeTip> m_tip;
    std::optional<gui::LayoutRect> m_tipRect;
    std::optional<CodePos> m_hoverPos;
    InputDone m_inputDone;
    CodePos m_inputAnchor;
    std::string m_inputText;
    std::string m_inputLabel;
    bool m_inputAll = false; // 글 전부가 골라져 있다 (치면 바뀐다)
    std::optional<gui::LayoutRect> m_inputRect;
    struct Find {
        bool open = false;
        bool replace = false;
        std::string query;
        std::string replacement;
        usize field = 0; // 0 = 찾기, 1 = 바꾸기
        std::array<bool, 2> all{}; // 칸 글 전부가 골라져 있다
        bool caseSensitive = false;
        CodePos start;             // 연 자리 (치는 대로 여기부터)
        std::string note;
    } m_find;
    mutable std::vector<CodeRange> m_matches; // 캐시 — (찾을 말 · 대소문자 · 편집 번호) 가 같으면 그대로
    mutable std::string m_matchesQuery;
    mutable bool m_matchesCase = false;
    mutable u64 m_matchesRevision = static_cast<u64>(-1);
    std::optional<gui::LayoutRect> m_findRect;
    // 접기 — 접은 줄 (오름) 과 보이는 줄 캐시 (const 함수가 맞춘다)
    mutable std::vector<usize> m_folded;
    mutable u64 m_foldRevision = 0;
    mutable usize m_foldLineCount = 1;
    mutable std::vector<usize> m_rows; // 보이는 줄 (비면 = 접힘 없음 · 줄 = 행)
    mutable bool m_rowsValid = false;
    std::vector<CodeSpan> m_spans; // 그리기 임시
};

} // namespace sbx::editor::gui
