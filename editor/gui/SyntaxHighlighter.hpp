#pragma once
// 코드 편집 컨트롤의 구문 색 (UI-R5-01, ADR-0203) — Editor Services 의 줄 훑기 (syntaxLine — GenesyraScript · JSON) 를 줄 구간으로.
//
//   줄 처음 상태  m_states[i] = i 줄 처음의 상태 (블록 주석 · 템플릿 안). 앞쪽 m_valid 개만 맞다 — 편집하면 버퍼가 알려 준 첫 바뀐 줄
//                 (CodeBuffer::firstChangedSince) 뒤의 것만 버린다. 보이는 줄을 그릴 때 그 줄까지 이어 훑는다 (아래쪽 편집은 위 화면에
//                 비용이 없다)
//   구간          보이는 줄마다 그 줄의 처음 상태로 다시 훑는다 (줄 하나 — 캐시하지 않는다)

#include <vector>

#include "editor/gui/CodeEditor.hpp"
#include "editor/services/SyntaxTokens.hpp"

namespace sbx::editor::gui {

// 그 언어의 편집 도움 (IDE-P5-04, ADR-0233) — GenesyraScript = "//" 줄 주석 · 괄호 · 따옴표 세 갈래, JSON = 괄호 · "" (주석 없음)
[[nodiscard]] CodeEditing codeEditingFor(SyntaxLanguage language);

class SyntaxHighlighter final : public ICodeHighlighter {
public:
    explicit SyntaxHighlighter(SyntaxLanguage language = SyntaxLanguage::GenesyraScript) : m_language(language) {}

    void setLanguage(SyntaxLanguage language) noexcept;
    [[nodiscard]] SyntaxLanguage language() const noexcept { return m_language; }
    void spans(const CodeBuffer& buffer, usize line, std::vector<CodeSpan>& out) override;
    // 시험 · 벤치: 상태를 이으려고 훑은 줄 수 (누적) · 맞는 처음 상태 수
    [[nodiscard]] u64 scannedLines() const noexcept { return m_scanned; }
    [[nodiscard]] usize validStates() const noexcept { return m_valid; }

private:
    void invalidate(const CodeBuffer& buffer);

    SyntaxLanguage m_language;
    const CodeBuffer* m_buffer = nullptr;
    u64 m_revision = 0;
    std::vector<SyntaxState> m_states;
    usize m_valid = 0;
    u64 m_scanned = 0;
    std::vector<SyntaxToken> m_tokens; // 임시
};

} // namespace sbx::editor::gui
