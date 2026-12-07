#pragma once
// 코드 편집기의 글 (UI-R5-01, ADR-0202) — 줄 버퍼 · 선택 · 편집 · 되돌리기. 그리기 · 입력을 모른다 (CodeEditor 가 쓴다).
//
//   줄      std::vector<std::string> — 줄 끝 글자는 빼고 둔다. 읽을 때 "\r\n" 이 하나라도 있으면 CRLF 문서로 기억해 text() 가
//           그대로 돌려준다 (편집기 안은 "\n" 하나). 10 만 줄에서 줄 넣기 · 빼기 = 벡터 가운데 옮기기 (짧은 문자열 이동)
//   자리    CodePos {줄, 바이트} — 바이트는 늘 그 줄의 확장 그래핌 경계 (GraphicsUI textBoundaries — TextInput 과 같은 분절)
//   편집    한 번의 편집 = [시작, 끝) 을 글로 바꾸기 하나 (replace). 되돌리기는 그 반대 바꾸기 — 문서 사본을 두지 않는다 (큰 문서).
//           이어 치기 · 이어 지우기는 한 단계로 합친다 (자리를 옮기거나 다른 편집이면 끊긴다). 단계 상한 kUndoLimit
//   줄 단위  Tab = 다음 탭 칸까지 빈칸 (여러 줄을 고르면 그 줄들 들여쓰기), Shift+Tab = 내어쓰기, Enter = 앞 줄의 들여쓰기를 잇는다,
//            줄 옮기기 · 한 벌 더 · 줄 주석 · 짝 넣기 · 짝 지우기 (ADR-0233) — 모두 한 되돌리기 단계
//   여러 커서 (IDE-P5-04, ADR-0238) 주 선택 (selection — 마지막에 더한 것) + 더한 선택 (extraSelections). 치기 · 붙여넣기 · Enter · Tab ·
//            지우기는 선택마다 — 걸친 줄 구역 하나를 바꾼 글로 한 되돌리기 단계 (되돌리면 모든 선택이 돌아온다). 옮기기는 선택마다
//            (forEachSelection), 겹치면 합친다. 줄 단위 일 (줄 옮기기 · 주석 · 내어쓰기 · 짝) · 찾아 바꾸기 · 자리 정하기 (setSelection ·
//            moveTo) 는 더한 선택을 버리고 주 선택으로

#include <compare>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "foundation/types/Types.hpp"

namespace sbx::editor::gui {

struct CodePos {
    usize line = 0;
    usize byte = 0;
    auto operator<=>(const CodePos&) const = default;
};

struct CodeRange { // 한 줄 안 [begin, end) 바이트 (찾기의 일치)
    usize line = 0;
    usize begin = 0;
    usize end = 0;
    bool operator==(const CodeRange&) const = default;
};

struct CodeSelection {
    CodePos anchor;
    CodePos caret;
    [[nodiscard]] bool empty() const noexcept { return anchor == caret; }
    [[nodiscard]] CodePos begin() const noexcept { return anchor < caret ? anchor : caret; }
    [[nodiscard]] CodePos end() const noexcept { return anchor < caret ? caret : anchor; }
    bool operator==(const CodeSelection&) const = default;
};

class CodeBuffer {
public:
    static constexpr usize kUndoLimit = 1000;
    static constexpr usize kTabWidth = 4;
    static constexpr usize kChangeLog = 64;

    explicit CodeBuffer(std::string_view text = {}) { setText(text); }

    // 문서 바꾸기 — 되돌리기 기록을 비우고 캐럿은 처음
    void setText(std::string_view text);
    // 바깥에서 바뀐 글로 (IDE-P5-03, ADR-0231 — 프로젝트 바꾸기 · 다른 파일의 이름 바꾸기 · 복구) — 다른 줄 구역만 한 되돌리기 단계로
    // 바꾼다 (기록 · 캐럿은 그대로 — 바뀐 구역 뒤의 캐럿은 줄 수 차만큼 옮기고, 안이면 구역 처음). 같으면 아무것도 하지 않는다 (false)
    bool assign(std::string_view text);
    // 편집 번호를 after 보다 크게 하고 '전부 바뀜' 을 적는다 — 다른 문서의 버퍼를 같은 편집기에 다시 실을 때 (구문 색 · 접기 · 찾기
    // 캐시가 앞 문서의 번호로 맞다고 보지 않게). 되돌리기 기록 · 선택은 그대로
    void renumber(u64 after);
    [[nodiscard]] std::string text() const;
    [[nodiscard]] bool crlf() const noexcept { return m_crlf; }
    [[nodiscard]] usize lineCount() const noexcept { return m_lines.size(); }
    [[nodiscard]] std::string_view line(usize i) const noexcept { return i < m_lines.size() ? std::string_view(m_lines[i]) : std::string_view(); }
    // 편집마다 오른다 (되돌리기 포함) — 구문 색 · 진단의 캐시 열쇠
    [[nodiscard]] u64 revision() const noexcept { return m_revision; }
    // 그 편집 번호 뒤에 바뀐 첫 줄 — 구문 색 같은 줄 캐시가 그 줄부터 다시 (앞 줄은 그대로). 기록 (최근 kChangeLog 편집) 밖이면
    // nullopt = 전부. 바뀐 것이 없으면 lineCount()
    [[nodiscard]] std::optional<usize> firstChangedSince(u64 revision) const;

    [[nodiscard]] const CodeSelection& selection() const noexcept { return m_sel; }
    // 줄 · 그래핌 경계로 맞춘다. 이어 치기를 끊는다. 더한 선택은 버린다
    void setSelection(CodeSelection sel);
    // ---- 여러 커서 (ADR-0238) ----
    [[nodiscard]] const std::vector<CodeSelection>& extraSelections() const noexcept { return m_extra; }
    [[nodiscard]] bool multi() const noexcept { return !m_extra.empty(); }
    [[nodiscard]] std::vector<CodeSelection> selections() const; // 주 선택 + 더한 것 (문서 차례)
    // 선택을 더한다 — 새 것이 주 선택 (앞 주 선택은 더한 것으로). 겹치면 합친다
    void addSelection(CodeSelection sel);
    void clearExtraSelections() noexcept { m_extra.clear(); }
    // Ctrl+D — 선택이 비면 캐럿의 낱말을 고르고, 한 줄 선택이면 그 글의 다음 곳 (끝이면 처음부터, 이미 고른 곳은 건너뛴다) 을 더한다.
    // 더할 것이 없으면 false
    bool addNextOccurrence();
    // Ctrl+Shift+L — 주 선택의 글 (비면 캐럿의 낱말) 이 나오는 모든 곳 (대소문자 구분). 고른 수
    usize selectAllOccurrences();
    // 옮기기를 선택마다 — op 는 selection() 을 옮기는 함수 (moveLeft 등). 뒤에 겹친 것을 합친다
    void forEachSelection(const std::function<void()>& op);
    void moveTo(CodePos pos, bool extend);
    void selectAll();
    [[nodiscard]] std::string selectedText() const;
    [[nodiscard]] std::string textIn(CodePos begin, CodePos end) const;
    // 자리를 그 줄의 가까운 그래핌 경계 (앞쪽) 로
    [[nodiscard]] CodePos clamp(CodePos pos) const;

    // ---- 편집 (선택을 바꾼다) ----
    // 확정 글자 · 붙여넣기 (여러 줄 가능, "\r\n" · "\r" 은 "\n"). typed = 이어 치기로 합칠 수 있다 (붙여넣기는 false)
    void insert(std::string_view utf8, bool typed = true);
    // 붙여넣기 (ADR-0238) — 여러 커서이고 글의 줄 수가 커서 수와 같으면 커서마다 한 줄씩 (문서 차례), 아니면 insert
    void insertEach(std::string_view utf8);
    // 앞 줄의 들여쓰기를 잇는다. blockPairs (두 글자씩 "()[]{}") 의 여는 · 닫는 글자 사이면 (IDE-P5-04, ADR-0233) 가운데 줄을 한 칸
    // 더 들이고 닫는 글자는 그 아래 줄로 — 한 되돌리기 단계
    void newline(std::string_view blockPairs = {});
    void eraseBack(bool word = false);  // 선택이 있으면 그것, 없으면 앞 그래핌 (줄 처음이면 줄 잇기)
    void eraseForward(bool word = false);
    void indent();                      // Tab
    void unindent();                    // Shift+Tab
    // ---- 줄 단위 · 짝 (IDE-P5-04, ADR-0233) — 모두 한 되돌리기 단계. 고른 줄 = indent 와 같다 (여러 줄의 끝이 줄 처음이면 그 줄은 빼고)
    // 고른 줄을 위 · 아래 줄과 바꾼다 (선택도 같이). 끝이라 못 옮기면 false
    bool moveLines(bool down);
    // 고른 줄을 그 아래에 한 벌 더 — down 이면 선택이 새 줄로, 아니면 그대로 (위 벌)
    void duplicateLines(bool down);
    // 줄 주석 켜기 · 끄기 — 고른 줄 가운데 글이 있는 줄이 모두 token 으로 (들여쓰기 뒤) 시작하면 token (과 뒤 빈칸 하나) 을 빼고, 아니면
    // 가장 얕은 들여쓰기 자리에 "token " 을 넣는다 (빈 줄은 건너뛴다 — 모두 비면 넣는다). token 이 비면 false
    bool toggleLineComment(std::string_view token);
    // 짝 넣기 — 선택이 없으면 open close 를 넣고 캐럿은 그 사이, 있으면 선택을 감싼다 (선택은 안의 글 그대로)
    void insertPair(std::string_view open, std::string_view close);
    // 캐럿 앞 · 뒤 글자 하나씩 (자동으로 닫은 짝 지우기) — 선택이 있거나 줄 처음 · 끝이면 false
    bool erasePair();
    // 찾기 (UI-R5-04, ADR-0209) — 줄마다 겹치지 않게 앞에서부터. needle 은 한 줄 (줄바꿈이 있으면 없음), 대소문자 무시는 ASCII 만
    // (비 ASCII 바이트는 그대로 견준다). limit 개에서 멈춘다
    [[nodiscard]] std::vector<CodeRange> findAll(std::string_view needle, bool caseSensitive, usize limit = 100000) const;
    // 여러 곳을 text 로 — 한 되돌리기 단계 (걸친 줄 구역 하나를 바꾼 글로). ranges 는 findAll 차례 (줄 · 자리 오름, 겹치지 않음).
    // 캐럿은 마지막 바꾼 곳 끝. 바꾼 수
    usize replaceRanges(const std::vector<CodeRange>& ranges, std::string_view text);
    bool undo();
    bool redo();
    [[nodiscard]] bool canUndo() const noexcept { return !m_undo.empty(); }
    [[nodiscard]] bool canRedo() const noexcept { return !m_redo.empty(); }
    [[nodiscard]] usize undoDepth() const noexcept { return m_undo.size(); }

    // ---- 옮기기 (extend = Shift) ----
    void moveLeft(bool extend, bool word = false);
    void moveRight(bool extend, bool word = false);
    void moveHome(bool extend); // 처음 빈칸이 아닌 글자 ↔ 줄 처음 (번갈아)
    void moveEnd(bool extend);
    void moveDocStart(bool extend) { moveTo({0, 0}, extend); }
    void moveDocEnd(bool extend) { moveTo({m_lines.size() - 1, m_lines.back().size()}, extend); }

    // 그 줄의 앞 · 뒤 그래핌 경계 (없으면 그대로)
    [[nodiscard]] usize prevBoundary(usize line, usize byte) const;
    [[nodiscard]] usize nextBoundary(usize line, usize byte) const;

private:
    enum class Merge : u8 { None, Typing, EraseBack, EraseForward };
    struct Edit {
        CodePos at;            // 바꾼 곳의 시작
        std::string removed;   // 지운 글 ("\n" 으로 줄을 잇는다)
        std::string inserted;  // 넣은 글
        CodeSelection before;  // 되돌리면 이 선택
        CodeSelection after;   // 다시 하면 이 선택
        std::vector<CodeSelection> beforeExtra{}; // 더한 선택 (ADR-0238)
        std::vector<CodeSelection> afterExtra{};
    };
    struct SelEdit { // 선택 하나의 편집 (여러 커서) — [begin, end) 를 text 로, 캐럿은 text 끝
        CodePos begin;
        CodePos end;
        std::string text;
    };
    // 선택마다 gen 의 편집을 한 되돌리기 단계로 (편집은 겹치지 않게 앞 것 끝으로 자른다)
    void applyMulti(const std::function<SelEdit(const CodeSelection&)>& gen);
    void normalizeSelections(); // 합치기 · 차례 (주 선택은 그대로 주)
    [[nodiscard]] CodeSelection wordAt(CodePos p) const;

    // [begin, end) 를 text 로 — 끝 자리를 돌려준다. 기록하지 않는다
    CodePos replaceRaw(CodePos begin, CodePos end, std::string_view text);
    // 기록하는 바꾸기 — merge 가 같고 이어지면 앞 단계에 합친다
    void replace(CodePos begin, CodePos end, std::string_view text, CodeSelection after, Merge merge);
    [[nodiscard]] CodePos wordLeft(CodePos p) const;
    [[nodiscard]] CodePos wordRight(CodePos p) const;
    [[nodiscard]] CodePos leftOf(CodePos p) const;
    [[nodiscard]] CodePos rightOf(CodePos p) const;
    void breakMerge() noexcept { m_merge = Merge::None; }
    void logChange(usize line);
    // 고른 줄 [first, last] (여러 줄의 끝이 줄 처음이면 그 줄은 빼고)
    [[nodiscard]] std::pair<usize, usize> selectedLines() const noexcept;
    [[nodiscard]] std::string joinLines(usize first, usize last) const;

    struct Change {
        u64 revision = 0;
        usize line = 0;
    };

    std::vector<std::string> m_lines{std::string()};
    CodeSelection m_sel;
    std::vector<CodeSelection> m_extra; // 더한 선택 (ADR-0238)
    std::vector<CodeSelection> m_nextExtra; // replace 가 편집 뒤 m_extra 로 (applyMulti 만 채운다)
    bool m_crlf = false;
    u64 m_revision = 0;
    std::vector<Edit> m_undo;
    std::vector<Edit> m_redo;
    Merge m_merge = Merge::None;
    std::vector<Change> m_changes; // 최근 편집의 (번호, 첫 줄) — 오래된 것부터
};

} // namespace sbx::editor::gui
