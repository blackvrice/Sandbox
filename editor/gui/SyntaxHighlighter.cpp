#include "editor/gui/SyntaxHighlighter.hpp"

#include <algorithm>

namespace sbx::editor::gui {

namespace {

CodeTokenKind kindOf(SyntaxClass c) noexcept {
    switch (c) {
    case SyntaxClass::Keyword:
        return CodeTokenKind::Keyword;
    case SyntaxClass::Type:
        return CodeTokenKind::Type;
    case SyntaxClass::Name:
        return CodeTokenKind::Name;
    case SyntaxClass::Number:
        return CodeTokenKind::Number;
    case SyntaxClass::String:
        return CodeTokenKind::String;
    case SyntaxClass::Comment:
        return CodeTokenKind::Comment;
    case SyntaxClass::Punct:
        break;
    }
    return CodeTokenKind::Punct;
}

} // namespace

CodeEditing codeEditingFor(SyntaxLanguage language) {
    switch (language) {
    case SyntaxLanguage::GenesyraScript:
        return {"//", "()[]{}\"\"''``"};
    case SyntaxLanguage::Json:
        return {"", "[]{}\"\""}; // JSON 은 주석이 없다
    }
    return {};
}

void SyntaxHighlighter::setLanguage(SyntaxLanguage language) noexcept {
    if (language != m_language) {
        m_language = language;
        m_valid = 0;
    }
}

void SyntaxHighlighter::invalidate(const CodeBuffer& buffer) {
    if (m_buffer != &buffer) {
        m_buffer = &buffer;
        m_valid = 0;
    } else if (m_revision != buffer.revision()) {
        // 첫 바뀐 줄 c 의 처음 상태는 c 앞 줄들로 정해진다 — [0, c] 는 그대로
        const std::optional<usize> first = buffer.firstChangedSince(m_revision);
        m_valid = first ? std::min(m_valid, *first + 1) : 0;
    }
    m_revision = buffer.revision();
    m_states.resize(buffer.lineCount());
    m_valid = std::min(m_valid, m_states.size());
}

void SyntaxHighlighter::spans(const CodeBuffer& buffer, usize line, std::vector<CodeSpan>& out) {
    if (m_buffer != &buffer || m_revision != buffer.revision() || m_states.size() != buffer.lineCount()) {
        invalidate(buffer);
    }
    if (line >= m_states.size()) {
        return;
    }
    if (m_valid == 0) {
        m_states[0] = {};
        m_valid = 1;
    }
    while (m_valid <= line) { // 처음 상태를 그 줄까지 잇는다
        SyntaxState st = m_states[m_valid - 1];
        syntaxLine(m_language, buffer.line(m_valid - 1), st, nullptr);
        m_states[m_valid] = std::move(st);
        ++m_valid;
        ++m_scanned;
    }
    SyntaxState st = m_states[line];
    m_tokens.clear();
    syntaxLine(m_language, buffer.line(line), st, &m_tokens);
    for (const SyntaxToken& t : m_tokens) {
        out.push_back({t.begin, t.end, kindOf(t.cls)});
    }
}

} // namespace sbx::editor::gui
