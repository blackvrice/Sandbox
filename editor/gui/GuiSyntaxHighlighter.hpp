#pragma once
// GraphicsUI 구문 강조 어댑터 (IDE-P6-01, ADR-0236) — GraphicsUI 의 TextDocument + SyntaxHighlighter (GXML · GCSS · C++) 를 Genesyra 코드
// 편집 컨트롤의 ICodeHighlighter 로. Genesyra 의 SyntaxHighlighter (GenesyraScript · JSON — editor/services/SyntaxTokens) 와 같은 자리에 꽂힌다.
//
//   맞추기  버퍼의 편집 번호가 바뀌면 처음 칠하는 줄에서 한 번: 바뀐 첫 줄 (CodeBuffer::firstChangedSince) 부터 문서 끝까지를 TextDocument 에
//           한 편집으로 바꾸고 SyntaxHighlighter::applyEdit (GraphicsUI 가 영향 줄만 다시 훑는다). 기록 밖이면 처음부터 (sync)
//   줄 글   CodeBuffer 의 줄은 "\n" 하나로 잇는다 (CRLF 문서도 — 줄 기준 바이트가 같게)
//   색      SyntaxTokenKind → CodeTokenKind (태그 · 키워드 · 전처리 = Keyword, 타입 = Type, 속성 · 특성 이름 = Name, 수 · 글 · 주석 그대로,
//           연산자 · 구두점 = Punct, 그 밖 = Text)
//   못 하면 (GraphicsUI 가 문서 · 강조기를 만들지 못함) 한 색 (구간 없음)

#include <memory>
#include <vector>

#include <graphics-ui/core/syntax.hpp>
#include <graphics-ui/core/text_document.hpp>

#include "editor/gui/CodeEditor.hpp"

namespace sbx::editor::gui {

class GuiSyntaxHighlighter final : public ICodeHighlighter {
public:
    explicit GuiSyntaxHighlighter(graphics_ui::core::SyntaxLanguage language = graphics_ui::core::SyntaxLanguage::gxml);

    void setLanguage(graphics_ui::core::SyntaxLanguage language);
    [[nodiscard]] graphics_ui::core::SyntaxLanguage language() const noexcept { return m_language; }
    void spans(const CodeBuffer& buffer, usize line, std::vector<CodeSpan>& out) override;

    // 시험 · 벤치: 맞춘 횟수 (전부 · 일부) · TextDocument 의 글 (맞춘 것)
    [[nodiscard]] u64 fullSyncs() const noexcept { return m_fullSyncs; }
    [[nodiscard]] u64 partialSyncs() const noexcept { return m_partialSyncs; }
    [[nodiscard]] std::string documentText() const;

    [[nodiscard]] static CodeTokenKind tokenKind(graphics_ui::core::SyntaxTokenKind kind) noexcept;

private:
    bool sync(const CodeBuffer& buffer);
    bool rebuild(const CodeBuffer& buffer);

    graphics_ui::core::SyntaxLanguage m_language;
    std::unique_ptr<graphics_ui::core::TextDocument> m_doc;
    std::unique_ptr<graphics_ui::core::SyntaxHighlighter> m_syntax;
    const CodeBuffer* m_buffer = nullptr;
    u64 m_revision = 0;
    bool m_ok = false;
    u64 m_fullSyncs = 0;
    u64 m_partialSyncs = 0;
};

} // namespace sbx::editor::gui
