#pragma once
// 스크립트 코드 편집 도움 (IDE-P7-02, ADR-0219) — 코드 편집 컨트롤 (CodeEditor) 하나에 붙는 GenesyraScript 언어 기능. Studio 콘텐츠 패널
// (ContentPanel — ADR-0204..0208) 과 같은 키 · 같은 ScriptAssist (지연 · 완성 세션 · hover 기억) · 같은 언어 서비스 (script::complete ·
// hover · findDefinition · findReferences · renameSymbol · quickFixes). 작업 공간 (검사기 입력) 은 소비자가 준다 — GenesyraIDE 는 프로젝트
// 파일에서 (IdeScriptIndex — ADR-0218). [계획] 콘텐츠 패널도 이것으로 (콘텐츠 DB 의 작업 공간 — 같은 키 · 같은 동작을 한 곳에)
//
//   진단        입력이 300 ms 멈추면 (처음 · 다른 문서면 곧) analyzeScript → 편집기 밑줄
//   완성        '.' 를 치거나 Ctrl+Space → 편집기의 떠 있는 목록. 치는 대로 다시 거르고 (접두가 처음보다 짧아지면 다시 묻는다),
//               ↑↓ 고르기 · Enter · Tab · 누르기 = 넣기 · Esc = 닫기. 편집기가 포커스를 잃으면 닫는다
//   hover       마우스가 글 위에 0.35 초 멈추면 그 자리의 진단 + script::hover (편집 번호 · 자리가 같으면 다시 묻지 않는다)
//   서명        '(' 를 치고 앞이 이름이면 그 이름의 hover 를 그 줄 위에 (치는 중인 호출은 ')' 를 넣은 글로 묻는다). ')' · Esc · 다른 줄 ·
//               '(' 앞으로 가면 닫는다
//   정의로      F12 — 이 파일이면 캐럿, 다른 파일이면 Hooks::navigate (소비자가 그 파일을 연다)
//   참조        Shift+F12 → Hooks::references ("작업 공간 경로:줄 미리보기" — 소비자가 목록에)
//   빠른 수정   Ctrl+. → 떠 있는 목록 (이 파일만 고치는 것 — 콘텐츠 패널과 같다)
//   이름 바꾸기 F2 → 떠 있는 입력 칸 → renameSymbol. 다른 파일의 편집을 먼저 Hooks::renameOthers 에 (거절하면 이 파일도 바꾸지 않는다),
//               이 파일은 한 되돌리기 단계 (캐럿은 바꾼 이름 안의 같은 자리)
//
// 읽기 전용 문서는 보기만 (진단 · hover · 정의로 · 참조) — 완성 · 빠른 수정 · 이름 바꾸기는 하지 않는다.
// 소비자는 편집기의 Changed · KeyHook 에서 changed() · key() 를, frame 마다 frame(now, focused) 를 부른다. 위치는 모두 편집기 글
// (CodeEditor::text — 줄 끝은 버퍼의 것) 의 UTF-8 바이트.

#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "editor/gui/CodeEditor.hpp"
#include "editor/services/ScriptAssist.hpp"

namespace sbx::editor::gui {

struct ScriptRefLine { // 참조 한 곳
    usize file = 0;      // 작업 공간 파일 차례
    std::string path;    // 작업 공간 경로 ("scripts/a.ts" · "@inv/scripts/b.ts")
    usize offset = 0;    // 그 파일 글의 바이트
    u32 line = 0;        // 1 부터
    std::string preview; // 그 줄 (앞 빈칸 없이)
};

class ScriptCodeAssist {
public:
    static constexpr f64 kHoverDelay = 0.35; // 초 — 콘텐츠 패널 · ImGui 편집기와 같다

    struct Hooks {
        // 지금 글 (편집 중인 파일) 의 작업 공간. 없으면 (팩을 모른다) nullopt — 그 기능은 안내만
        std::function<std::optional<ScriptWorkspace>(std::string_view text)> workspace;
        // 정의가 다른 파일에 있다 — 그 파일을 열고 그 자리로
        std::function<void(const ScriptWorkspace& ws, usize file, usize offset)> navigate;
        // 참조 (Shift+F12) — symbol = 찾은 이름
        std::function<void(std::string symbol, std::vector<ScriptRefLine> refs)> references;
        // 이름 바꾸기의 다른 파일 (작업 공간 파일 차례 → 바꾼 글). false = 거절 (이유는 소비자가 message 로) — 이 파일도 바꾸지 않는다
        std::function<bool(const ScriptWorkspace& ws, const std::map<usize, std::string>& edited)> renameOthers;
        std::function<void(std::string)> message; // 안내 한 줄 ("F12 — 정의를 찾지 못했다")
    };

    // 편집기에 건다 — 떠 있는 목록의 키 · 누르기를 받는다 (편집기는 이것보다 오래 산다)
    void attach(CodeEditor& editor, Hooks hooks);
    // 이 문서에서 켠다 (팩 스크립트) / 끈다 (그 밖 — 밑줄 · 목록 · 설명을 지운다)
    void setEnabled(bool enabled);
    [[nodiscard]] bool enabled() const noexcept { return m_enabled; }
    // 다른 글을 실었다 — 진단 · 목록 · 설명을 지우고 곧 분석
    void reset();
    // 시각 (초 — 앱의 벽시계, 시뮬레이션과 무관). 편집 (changed) 의 지연은 이 시각부터 — 입력을 넣기 전에 준다 (frame 도 준다)
    void setTime(f64 now) noexcept { m_now = now; }

    void changed();                       // 편집기의 Changed 에서
    [[nodiscard]] bool key(const gui::KeyEvent& k); // 편집기의 KeyHook 에서 — 쓴 키면 true
    // 메뉴 · 명령 팔레트의 같은 일 (키와 같다 — 캐럿 자리에서, 답은 다음 frame)
    enum class Action : u8 { Complete, Definition, References, QuickFix, Rename };
    void request(Action action);
    // frame 마다 — 물음에 답하고 (완성 · hover · 색인), 입력이 멈췄으면 분석. 새 진단이면 true
    bool frame(f64 now, bool focused);

    [[nodiscard]] const std::vector<ScriptMark>& marks() const noexcept { return m_assist.marks(); }
    [[nodiscard]] bool marksStale() const noexcept { return m_assist.marksStale(); }
    [[nodiscard]] u64 analyses() const noexcept { return m_analyses; }
    [[nodiscard]] bool completionOpen() const noexcept { return m_assist.completionOpen(); }
    [[nodiscard]] std::span<const script::CompletionItem> completionItems() const noexcept { return m_assist.completionItems(); }
    [[nodiscard]] bool quickFixOpen() const noexcept { return m_popupMode == PopupMode::QuickFix; }
    [[nodiscard]] const std::vector<script::QuickFix>& quickFixList() const noexcept { return m_fixes; }
    [[nodiscard]] bool signatureOpen() const noexcept { return m_signatureParen.has_value(); }

    // 편집기 글의 바이트 ↔ 편집기 자리 (줄 끝 CR 은 편집기 줄에 없다)
    [[nodiscard]] CodePos posOf(usize offset);
    [[nodiscard]] usize offsetOf(CodePos pos);
    [[nodiscard]] usize caretOffset() { return offsetOf(m_editor->buffer().selection().caret); }
    // 이 파일의 그 자리로 — 캐럿 · 스크롤 (포커스는 소비자)
    void moveTo(usize offset);

private:
    enum class Nav : u8 { None, Definition, References, QuickFix };
    enum class PopupMode : u8 { None, Completion, QuickFix };

    [[nodiscard]] const std::string& text(); // 편집기 글 (버퍼 개정이 같으면 그대로)
    [[nodiscard]] bool writable() const noexcept { return m_enabled && !m_editor->readOnly(); }
    void runNav(Nav nav);
    void answerHover();
    void updatePopup();
    void updateTip(bool focused);
    void showMarks();
    bool popupKeys(const gui::KeyEvent& k);
    void acceptCompletion();
    void applyQuickFix(usize index);
    void startRename();
    void rename(usize offset, const std::string& newName);
    void closeSignature();
    void say(std::string message) const;

    CodeEditor* m_editor = nullptr;
    Hooks m_hooks;
    bool m_enabled = false;
    ScriptAssist m_assist;
    f64 m_now = 0.0;
    u64 m_analyses = 0;
    std::string m_text;
    std::optional<u64> m_textRevision; // m_text 를 만든 버퍼 개정 (reset 이면 버린다)
    bool m_completionWanted = false;
    Nav m_navWanted = Nav::None;
    std::optional<usize> m_navAt;
    // hover · 서명
    std::optional<CodePos> m_hoverAt;
    f64 m_hoverSince = 0.0;
    std::optional<usize> m_hoverWanted;
    bool m_hoverForSignature = false;
    std::optional<usize> m_signatureParen;
    usize m_signatureLine = 0;
    std::optional<script::HoverInfo> m_signatureInfo;
    // 이름 바꾸기 — 입력 칸의 결과는 다음 frame 에 (입력 칸이 닫히는 중에 편집하지 않는다)
    usize m_renameOffset = 0;
    std::optional<std::string> m_renameWanted;
    // 떠 있는 목록
    PopupMode m_popupMode = PopupMode::None;
    std::vector<script::QuickFix> m_fixes;
    usize m_fixSelected = 0;
};

} // namespace sbx::editor::gui
