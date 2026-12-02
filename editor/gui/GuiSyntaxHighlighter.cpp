#include "editor/gui/GuiSyntaxHighlighter.hpp"

#include <algorithm>
#include <optional>
#include <string>

namespace sbx::editor::gui {

namespace gcore = graphics_ui::core;

namespace {

// 버퍼의 from 줄부터 끝까지 ("\n" 으로 잇는다 — CRLF 문서도 줄 기준 바이트가 같게)
std::string joinFrom(const CodeBuffer& buffer, usize from) {
    std::string out;
    for (usize l = from; l < buffer.lineCount(); ++l) {
        if (l > from) {
            out += '\n';
        }
        out += buffer.line(l);
    }
    return out;
}

gcore::TextDocumentOptions documentOptions() {
    gcore::TextDocumentOptions o;
    o.max_undo_groups = 1; // 되돌리기는 편집기 (CodeBuffer) 의 것 — 이 문서는 색만
    o.max_history_bytes = 64 * 1024;
    return o;
}

} // namespace

GuiSyntaxHighlighter::GuiSyntaxHighlighter(gcore::SyntaxLanguage language) : m_language(language) {}

void GuiSyntaxHighlighter::setLanguage(gcore::SyntaxLanguage language) {
    if (language != m_language) {
        m_language = language;
        m_syntax.reset(); // 다음 칠하기에 처음부터
        m_buffer = nullptr;
    }
}

CodeTokenKind GuiSyntaxHighlighter::tokenKind(gcore::SyntaxTokenKind kind) noexcept {
    switch (kind) {
    case gcore::SyntaxTokenKind::comment:
        return CodeTokenKind::Comment;
    case gcore::SyntaxTokenKind::string_literal:
        return CodeTokenKind::String;
    case gcore::SyntaxTokenKind::number_literal:
        return CodeTokenKind::Number;
    case gcore::SyntaxTokenKind::keyword:
    case gcore::SyntaxTokenKind::tag_name:
    case gcore::SyntaxTokenKind::preprocessor:
        return CodeTokenKind::Keyword;
    case gcore::SyntaxTokenKind::type_name:
        return CodeTokenKind::Type;
    case gcore::SyntaxTokenKind::property_name:
    case gcore::SyntaxTokenKind::attribute_name:
        return CodeTokenKind::Name;
    case gcore::SyntaxTokenKind::operator_token:
    case gcore::SyntaxTokenKind::punctuation:
        return CodeTokenKind::Punct;
    case gcore::SyntaxTokenKind::plain:
    case gcore::SyntaxTokenKind::identifier:
    case gcore::SyntaxTokenKind::error:
        return CodeTokenKind::Text;
    }
    return CodeTokenKind::Text;
}

bool GuiSyntaxHighlighter::rebuild(const CodeBuffer& buffer) {
    m_ok = false;
    m_doc.reset();
    m_syntax.reset();
    auto doc = gcore::TextDocument::create(joinFrom(buffer, 0), documentOptions());
    if (!doc) {
        return false;
    }
    auto syntax = gcore::SyntaxHighlighter::create(m_language);
    if (!syntax || !(*syntax)->sync(**doc)) {
        return false;
    }
    m_doc = std::move(*doc);
    m_syntax = std::move(*syntax);
    ++m_fullSyncs;
    m_ok = true;
    return true;
}

bool GuiSyntaxHighlighter::sync(const CodeBuffer& buffer) {
    if (&buffer == m_buffer && buffer.revision() == m_revision && m_syntax) {
        return m_ok;
    }
    const std::optional<usize> first = &buffer == m_buffer && m_doc && m_syntax && m_ok ? buffer.firstChangedSince(m_revision) : std::nullopt;
    bool ok = false;
    if (first) {
        // 바뀐 첫 줄 앞은 그대로 — 그 줄 처음부터 문서 끝을 지금 글로 (한 편집 · 강조기는 영향 줄만)
        const usize line = std::min({*first, buffer.lineCount() - 1, m_doc->lineCount() - 1});
        const auto range = m_doc->lineRange(line);
        if (range) {
            const std::string tail = joinFrom(buffer, line);
            const gcore::TextDocumentEdit edit{range->start, m_doc->byteLength(), tail};
            if (auto r = m_doc->applyEdit(m_doc->revision(), edit); r && m_syntax->applyEdit(*m_doc, *r)) {
                m_doc->clearHistory();
                ++m_partialSyncs;
                ok = true;
            }
        }
    }
    if (!ok) {
        ok = rebuild(buffer);
    }
    m_ok = ok;
    m_buffer = &buffer;
    m_revision = buffer.revision();
    return m_ok;
}

void GuiSyntaxHighlighter::spans(const CodeBuffer& buffer, usize line, std::vector<CodeSpan>& out) {
    if (!sync(buffer) || line >= m_doc->lineCount()) {
        return;
    }
    const auto ls = m_syntax->lineSpans(m_doc->revision(), line);
    if (!ls) {
        return;
    }
    for (const gcore::SyntaxSpan& s : ls->spans) {
        if (const CodeTokenKind k = tokenKind(s.kind); k != CodeTokenKind::Text && s.end > s.begin) {
            out.push_back({s.begin, s.end, k});
        }
    }
}

std::string GuiSyntaxHighlighter::documentText() const {
    if (!m_doc) {
        return {};
    }
    auto t = m_doc->fullText();
    return t ? *t : std::string();
}

} // namespace sbx::editor::gui
