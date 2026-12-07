#include <graphics-ui/core/syntax.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <new>
#include <stdexcept>
#include <string_view>

namespace graphics_ui::core {
namespace {

enum class LexMode : std::uint8_t {
    normal = 0,
    cpp_block_comment,
    cpp_raw_string,
    cpp_preproc_continuation,
    gxml_comment,
    gxml_cdata,
    gxml_tag,
    gcss_block_comment,
    gcss_declaration_block,
};

struct LexerState {
    LexMode mode{LexMode::normal};
    std::uint8_t delim_len{};
    char delim[16]{};

    bool operator==(const LexerState& other) const noexcept {
        return mode == other.mode && delim_len == other.delim_len &&
               (delim_len == 0 || std::memcmp(delim, other.delim, delim_len) == 0);
    }
};

struct LineEntry {
    LexerState end_state{};
    std::pmr::vector<SyntaxSpan> spans;

    explicit LineEntry(std::pmr::memory_resource* mem) : spans(mem) {}
};

bool isAsciiAlpha(unsigned char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool isAsciiDigit(unsigned char c) noexcept {
    return c >= '0' && c <= '9';
}

bool isHexDigit(unsigned char c) noexcept {
    return isAsciiDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool isIdentStart(unsigned char c) noexcept {
    return isAsciiAlpha(c) || c == '_' || c >= 0x80;
}

bool isIdentCont(unsigned char c) noexcept {
    return isIdentStart(c) || isAsciiDigit(c);
}

bool isXmlNameStart(unsigned char c) noexcept {
    return isAsciiAlpha(c) || c == '_' || c == ':' || c >= 0x80;
}

bool isXmlNameCont(unsigned char c) noexcept {
    return isXmlNameStart(c) || isAsciiDigit(c) || c == '-' || c == '.';
}

bool isCssIdentChar(unsigned char c) noexcept {
    return isAsciiAlpha(c) || isAsciiDigit(c) || c == '-' || c == '_' || c >= 0x80;
}

bool isWhitespace(unsigned char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';
}

void pushSpan(std::pmr::vector<SyntaxSpan>& out, std::size_t begin, std::size_t end, SyntaxTokenKind kind) {
    if (begin >= end) return;
    if (!out.empty() && out.back().end == begin && out.back().kind == kind) {
        out.back().end = end;
        return;
    }
    out.push_back(SyntaxSpan{begin, end, kind});
}

bool isCppKeyword(std::string_view word) noexcept {
    static constexpr auto kKeywords = std::to_array<std::string_view>({
        "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor",
        "break", "case", "catch", "class", "co_await", "co_return", "co_yield",
        "compl", "concept", "const", "const_cast", "consteval", "constexpr",
        "constinit", "continue", "decltype", "default", "delete", "do",
        "dynamic_cast", "else", "enum", "explicit", "export", "extern", "false",
        "final", "for", "friend", "goto", "if", "inline", "mutable", "namespace",
        "new", "noexcept", "not", "not_eq", "nullptr", "operator", "or", "or_eq",
        "override", "private", "protected", "public", "register", "reinterpret_cast",
        "requires", "return", "sizeof", "static", "static_assert", "static_cast",
        "struct", "switch", "template", "this", "thread_local", "throw", "true",
        "try", "typedef", "typeid", "typename", "union", "using", "virtual",
        "volatile", "while", "xor", "xor_eq",
    });
    return std::binary_search(kKeywords.begin(), kKeywords.end(), word);
}

bool isCppBuiltinType(std::string_view word) noexcept {
    static constexpr auto kTypes = std::to_array<std::string_view>({
        "bool", "char", "char16_t", "char32_t", "char8_t", "double", "float",
        "int", "int16_t", "int32_t", "int64_t", "int8_t", "long", "ptrdiff_t",
        "short", "signed", "size_t", "string", "string_view", "uint16_t",
        "uint32_t", "uint64_t", "uint8_t", "unsigned", "vector", "void", "wchar_t",
        "expected",
    });
    for (const auto t : kTypes) {
        if (t == word) return true;
    }
    return false;
}

bool lineEndsWithBackslash(std::string_view line) noexcept {
    std::size_t end = line.size();
    while (end > 0 && (line[end - 1] == ' ' || line[end - 1] == '\t')) --end;
    std::size_t slashes = 0;
    while (end > 0 && line[end - 1] == '\\') {
        ++slashes;
        --end;
    }
    return (slashes & 1u) != 0;
}

// ---------- C++ 증분 행 렉서 ----------
LexerState lexCppLine(std::string_view line, LexerState state, std::pmr::vector<SyntaxSpan>& out) {
    out.clear();
    const std::size_t n = line.size();
    std::size_t i = 0;

    if (state.mode == LexMode::cpp_preproc_continuation) {
        pushSpan(out, 0, n, SyntaxTokenKind::preprocessor);
        if (!lineEndsWithBackslash(line)) state.mode = LexMode::normal;
        return state;
    }

    while (i < n) {
        if (state.mode == LexMode::cpp_block_comment) {
            const std::size_t start = i;
            const std::size_t close = line.find("*/", i);
            if (close == std::string_view::npos) {
                pushSpan(out, start, n, SyntaxTokenKind::comment);
                return state;
            }
            i = close + 2;
            pushSpan(out, start, i, SyntaxTokenKind::comment);
            state.mode = LexMode::normal;
            continue;
        }

        if (state.mode == LexMode::cpp_raw_string) {
            const std::size_t start = i;
            const std::string_view delim(state.delim, state.delim_len);
            bool found = false;
            while (i < n) {
                if (line[i] == ')' && i + 1 + delim.size() < n &&
                    line.substr(i + 1, delim.size()) == delim &&
                    line[i + 1 + delim.size()] == '"') {
                    i = i + 2 + delim.size();
                    found = true;
                    break;
                }
                ++i;
            }
            pushSpan(out, start, i, SyntaxTokenKind::string_literal);
            if (found) {
                state.mode = LexMode::normal;
                state.delim_len = 0;
            }
            continue;
        }

        // 선행 공백 건너뛰기
        const auto ch = static_cast<unsigned char>(line[i]);
        if (isWhitespace(ch)) {
            ++i;
            continue;
        }

        // 전처리기 지시문 (행 첫 비공백 문자가 '#')
        if (ch == '#' && out.empty()) {
            pushSpan(out, i, n, SyntaxTokenKind::preprocessor);
            if (lineEndsWithBackslash(line)) state.mode = LexMode::cpp_preproc_continuation;
            return state;
        }

        // 한 줄 주석 //
        if (ch == '/' && i + 1 < n && line[i + 1] == '/') {
            pushSpan(out, i, n, SyntaxTokenKind::comment);
            return state;
        }

        // 블록 주석 /* ... */
        if (ch == '/' && i + 1 < n && line[i + 1] == '*') {
            const std::size_t start = i;
            i += 2;
            const std::size_t close = line.find("*/", i);
            if (close == std::string_view::npos) {
                pushSpan(out, start, n, SyntaxTokenKind::comment);
                state.mode = LexMode::cpp_block_comment;
                return state;
            }
            i = close + 2;
            pushSpan(out, start, i, SyntaxTokenKind::comment);
            continue;
        }

        // 잘못된 단독 블록 주석 닫기 */
        if (ch == '*' && i + 1 < n && line[i + 1] == '/') {
            pushSpan(out, i, i + 2, SyntaxTokenKind::error);
            i += 2;
            continue;
        }

        // Raw 문자열 리터럴 R"delim(...)delim"
        if (ch == 'R' && i + 1 < n && line[i + 1] == '"') {
            const std::size_t start = i;
            std::size_t p = i + 2;
            while (p < n && line[p] != '(' && !isWhitespace(static_cast<unsigned char>(line[p])) &&
                   line[p] != '\\' && line[p] != ')' && (p - (i + 2)) <= sizeof(state.delim)) {
                ++p;
            }
            if (p < n && line[p] == '(' && (p - (i + 2)) <= sizeof(state.delim)) {
                const std::size_t dlen = p - (i + 2);
                state.mode = LexMode::cpp_raw_string;
                state.delim_len = static_cast<std::uint8_t>(dlen);
                if (dlen > 0) std::memcpy(state.delim, line.data() + i + 2, dlen);
                i = p + 1;
                pushSpan(out, start, i, SyntaxTokenKind::string_literal);
                continue;
            }
        }

        // 일반 문자열 / 문자 리터럴
        if (ch == '"' || ch == '\'') {
            const char quote = line[i];
            const std::size_t start = i++;
            bool closed = false;
            while (i < n) {
                if (line[i] == '\\' && i + 1 < n) {
                    i += 2;
                    continue;
                }
                if (line[i] == quote) {
                    ++i;
                    closed = true;
                    break;
                }
                ++i;
            }
            pushSpan(out, start, i, closed ? SyntaxTokenKind::string_literal : SyntaxTokenKind::error);
            continue;
        }

        // 숫자 리터럴
        if (isAsciiDigit(ch) || (ch == '.' && i + 1 < n && isAsciiDigit(static_cast<unsigned char>(line[i + 1])))) {
            const std::size_t start = i;
            if (ch == '0' && i + 1 < n && (line[i + 1] == 'x' || line[i + 1] == 'X')) {
                i += 2;
                while (i < n && (isHexDigit(static_cast<unsigned char>(line[i])) || line[i] == '\'')) ++i;
            } else if (ch == '0' && i + 1 < n && (line[i + 1] == 'b' || line[i + 1] == 'B')) {
                i += 2;
                while (i < n && (line[i] == '0' || line[i] == '1' || line[i] == '\'')) ++i;
            } else {
                while (i < n && (isAsciiDigit(static_cast<unsigned char>(line[i])) || line[i] == '\'' || line[i] == '.')) {
                    ++i;
                }
                if (i < n && (line[i] == 'e' || line[i] == 'E')) {
                    ++i;
                    if (i < n && (line[i] == '+' || line[i] == '-')) ++i;
                    while (i < n && (isAsciiDigit(static_cast<unsigned char>(line[i])) || line[i] == '\'')) ++i;
                }
            }
            while (i < n && isAsciiAlpha(static_cast<unsigned char>(line[i]))) ++i;
            pushSpan(out, start, i, SyntaxTokenKind::number_literal);
            continue;
        }

        // 식별자 / 키워드 / 내장 타입
        if (isIdentStart(ch)) {
            const std::size_t start = i++;
            while (i < n && isIdentCont(static_cast<unsigned char>(line[i]))) ++i;
            const std::string_view word = line.substr(start, i - start);
            SyntaxTokenKind kind = SyntaxTokenKind::identifier;
            if (isCppKeyword(word)) kind = SyntaxTokenKind::keyword;
            else if (isCppBuiltinType(word)) kind = SyntaxTokenKind::type_name;
            pushSpan(out, start, i, kind);
            continue;
        }

        // 구두점 / 연산자
        if (ch == '(' || ch == ')' || ch == '{' || ch == '}' || ch == '[' || ch == ']' || ch == ';' || ch == ',') {
            pushSpan(out, i, i + 1, SyntaxTokenKind::punctuation);
            ++i;
            continue;
        }
        pushSpan(out, i, i + 1, SyntaxTokenKind::operator_token);
        ++i;
    }

    return state;
}

// ---------- GXML 증분 행 렉서 ----------
LexerState lexGxmlLine(std::string_view line, LexerState state, std::pmr::vector<SyntaxSpan>& out) {
    out.clear();
    const std::size_t n = line.size();
    std::size_t i = 0;

    while (i < n) {
        if (state.mode == LexMode::gxml_comment) {
            const std::size_t start = i;
            const std::size_t close = line.find("-->", i);
            if (close == std::string_view::npos) {
                pushSpan(out, start, n, SyntaxTokenKind::comment);
                return state;
            }
            i = close + 3;
            pushSpan(out, start, i, SyntaxTokenKind::comment);
            state.mode = LexMode::normal;
            continue;
        }

        if (state.mode == LexMode::gxml_cdata) {
            const std::size_t start = i;
            const std::size_t close = line.find("]]>", i);
            if (close == std::string_view::npos) {
                pushSpan(out, start, n, SyntaxTokenKind::string_literal);
                return state;
            }
            i = close + 3;
            pushSpan(out, start, i, SyntaxTokenKind::string_literal);
            state.mode = LexMode::normal;
            continue;
        }

        if (state.mode == LexMode::gxml_tag) {
            const auto ch = static_cast<unsigned char>(line[i]);
            if (isWhitespace(ch)) {
                ++i;
                continue;
            }
            if (ch == '/' && i + 1 < n && line[i + 1] == '>') {
                pushSpan(out, i, i + 2, SyntaxTokenKind::punctuation);
                i += 2;
                state.mode = LexMode::normal;
                continue;
            }
            if (ch == '>') {
                pushSpan(out, i, i + 1, SyntaxTokenKind::punctuation);
                ++i;
                state.mode = LexMode::normal;
                continue;
            }
            if (ch == '<') {
                // 닫히지 않은 태그 안에서 새 '<' 발견 -> 오류 복구
                pushSpan(out, i, i + 1, SyntaxTokenKind::error);
                ++i;
                state.mode = LexMode::normal;
                continue;
            }
            if (ch == '=') {
                pushSpan(out, i, i + 1, SyntaxTokenKind::operator_token);
                ++i;
                continue;
            }
            if (ch == '"' || ch == '\'') {
                const char quote = line[i];
                const std::size_t start = i++;
                bool closed = false;
                while (i < n) {
                    if (line[i] == quote) {
                        ++i;
                        closed = true;
                        break;
                    }
                    ++i;
                }
                pushSpan(out, start, i, closed ? SyntaxTokenKind::string_literal : SyntaxTokenKind::error);
                continue;
            }
            if (isXmlNameStart(ch)) {
                const std::size_t start = i++;
                while (i < n && isXmlNameCont(static_cast<unsigned char>(line[i]))) ++i;
                pushSpan(out, start, i, SyntaxTokenKind::attribute_name);
                continue;
            }
            pushSpan(out, i, i + 1, SyntaxTokenKind::error);
            ++i;
            continue;
        }

        // normal 텍스트 영역
        const auto ch = static_cast<unsigned char>(line[i]);
        if (isWhitespace(ch)) {
            ++i;
            continue;
        }
        if (line.substr(i).starts_with("<!--")) {
            const std::size_t start = i;
            i += 4;
            const std::size_t close = line.find("-->", i);
            if (close == std::string_view::npos) {
                pushSpan(out, start, n, SyntaxTokenKind::comment);
                state.mode = LexMode::gxml_comment;
                return state;
            }
            i = close + 3;
            pushSpan(out, start, i, SyntaxTokenKind::comment);
            continue;
        }
        if (line.substr(i).starts_with("<![CDATA[")) {
            const std::size_t start = i;
            i += 9;
            const std::size_t close = line.find("]]>", i);
            if (close == std::string_view::npos) {
                pushSpan(out, start, n, SyntaxTokenKind::string_literal);
                state.mode = LexMode::gxml_cdata;
                return state;
            }
            i = close + 3;
            pushSpan(out, start, i, SyntaxTokenKind::string_literal);
            continue;
        }
        if (ch == '<') {
            const std::size_t open_start = i++;
            if (i < n && (line[i] == '/' || line[i] == '?')) ++i;
            if (i < n && isXmlNameStart(static_cast<unsigned char>(line[i]))) {
                pushSpan(out, open_start, i, SyntaxTokenKind::punctuation);
                const std::size_t name_start = i++;
                while (i < n && isXmlNameCont(static_cast<unsigned char>(line[i]))) ++i;
                pushSpan(out, name_start, i, SyntaxTokenKind::tag_name);
                state.mode = LexMode::gxml_tag;
            } else {
                pushSpan(out, open_start, i, SyntaxTokenKind::error);
            }
            continue;
        }
        // GXML 바인딩 표현식 {state.field}
        if (ch == '{') {
            const std::size_t start = i++;
            bool closed = false;
            while (i < n) {
                if (line[i] == '}') {
                    ++i;
                    closed = true;
                    break;
                }
                ++i;
            }
            pushSpan(out, start, i, closed ? SyntaxTokenKind::preprocessor : SyntaxTokenKind::error);
            continue;
        }
        // 일반 텍스트 노드
        const std::size_t start = i++;
        while (i < n && line[i] != '<' && line[i] != '{') ++i;
        pushSpan(out, start, i, SyntaxTokenKind::plain);
    }

    return state;
}

// ---------- GCSS 증분 행 렉서 ----------
LexerState lexGcssLine(std::string_view line, LexerState state, std::pmr::vector<SyntaxSpan>& out) {
    out.clear();
    const std::size_t n = line.size();
    std::size_t i = 0;

    while (i < n) {
        if (state.mode == LexMode::gcss_block_comment) {
            const std::size_t start = i;
            const std::size_t close = line.find("*/", i);
            if (close == std::string_view::npos) {
                pushSpan(out, start, n, SyntaxTokenKind::comment);
                return state;
            }
            i = close + 2;
            pushSpan(out, start, i, SyntaxTokenKind::comment);
            // 이전 블록 상태 복원 (delim_len == 1이면 declaration block)
            state.mode = state.delim_len == 1 ? LexMode::gcss_declaration_block : LexMode::normal;
            state.delim_len = 0;
            continue;
        }

        const auto ch = static_cast<unsigned char>(line[i]);
        if (isWhitespace(ch)) {
            ++i;
            continue;
        }

        if (ch == '/' && i + 1 < n && line[i + 1] == '*') {
            const std::size_t start = i;
            i += 2;
            const std::size_t close = line.find("*/", i);
            if (close == std::string_view::npos) {
                pushSpan(out, start, n, SyntaxTokenKind::comment);
                state.delim_len = state.mode == LexMode::gcss_declaration_block ? 1 : 0;
                state.mode = LexMode::gcss_block_comment;
                return state;
            }
            i = close + 2;
            pushSpan(out, start, i, SyntaxTokenKind::comment);
            continue;
        }

        if (ch == '*' && i + 1 < n && line[i + 1] == '/') {
            pushSpan(out, i, i + 2, SyntaxTokenKind::error);
            i += 2;
            continue;
        }

        if (ch == '{') {
            pushSpan(out, i, i + 1, SyntaxTokenKind::punctuation);
            ++i;
            state.mode = LexMode::gcss_declaration_block;
            continue;
        }
        if (ch == '}') {
            pushSpan(out, i, i + 1, SyntaxTokenKind::punctuation);
            ++i;
            state.mode = LexMode::normal;
            continue;
        }

        if (ch == '"' || ch == '\'') {
            const char quote = line[i];
            const std::size_t start = i++;
            bool closed = false;
            while (i < n) {
                if (line[i] == '\\' && i + 1 < n) {
                    i += 2;
                    continue;
                }
                if (line[i] == quote) {
                    ++i;
                    closed = true;
                    break;
                }
                ++i;
            }
            pushSpan(out, start, i, closed ? SyntaxTokenKind::string_literal : SyntaxTokenKind::error);
            continue;
        }

        // @media, @theme 등 at-rule
        if (ch == '@') {
            const std::size_t start = i++;
            while (i < n && isCssIdentChar(static_cast<unsigned char>(line[i]))) ++i;
            pushSpan(out, start, i, SyntaxTokenKind::preprocessor);
            continue;
        }

        // 16진수 색상(#ff00aa) 또는 ID 선택자(#root)
        if (ch == '#') {
            const std::size_t start = i++;
            while (i < n && isCssIdentChar(static_cast<unsigned char>(line[i]))) ++i;
            const SyntaxTokenKind kind = state.mode == LexMode::gcss_declaration_block
                ? SyntaxTokenKind::number_literal
                : SyntaxTokenKind::tag_name;
            pushSpan(out, start, i, kind);
            continue;
        }

        // 클래스 선택자(.button)
        if (ch == '.' && state.mode == LexMode::normal) {
            const std::size_t start = i++;
            while (i < n && isCssIdentChar(static_cast<unsigned char>(line[i]))) ++i;
            pushSpan(out, start, i, SyntaxTokenKind::type_name);
            continue;
        }

        // 숫자 및 단위 (12px, 1.5rem, 100%)
        if (isAsciiDigit(ch) || (ch == '.' && i + 1 < n && isAsciiDigit(static_cast<unsigned char>(line[i + 1])))) {
            const std::size_t start = i++;
            while (i < n && (isAsciiDigit(static_cast<unsigned char>(line[i])) || line[i] == '.')) ++i;
            while (i < n && (isAsciiAlpha(static_cast<unsigned char>(line[i])) || line[i] == '%')) ++i;
            pushSpan(out, start, i, SyntaxTokenKind::number_literal);
            continue;
        }

        // 식별자: 선언 블록 내 ':' 앞이면 property_name, 선택자 영역이면 tag_name
        if (isCssIdentChar(ch)) {
            const std::size_t start = i++;
            while (i < n && isCssIdentChar(static_cast<unsigned char>(line[i]))) ++i;
            if (state.mode == LexMode::gcss_declaration_block) {
                std::size_t look = i;
                while (look < n && isWhitespace(static_cast<unsigned char>(line[look]))) ++look;
                const SyntaxTokenKind kind = (look < n && line[look] == ':')
                    ? SyntaxTokenKind::property_name
                    : SyntaxTokenKind::identifier;
                pushSpan(out, start, i, kind);
            } else {
                pushSpan(out, start, i, SyntaxTokenKind::tag_name);
            }
            continue;
        }

        if (ch == ':' || ch == ';' || ch == ',' || ch == '(' || ch == ')') {
            pushSpan(out, i, i + 1, SyntaxTokenKind::punctuation);
            ++i;
            continue;
        }
        pushSpan(out, i, i + 1, SyntaxTokenKind::operator_token);
        ++i;
    }

    return state;
}

LexerState lexLine(
    SyntaxLanguage language,
    std::string_view line_content,
    LexerState start_state,
    std::pmr::vector<SyntaxSpan>& out) {
    switch (language) {
    case SyntaxLanguage::plain_text:
        out.clear();
        if (!line_content.empty()) pushSpan(out, 0, line_content.size(), SyntaxTokenKind::plain);
        return {};
    case SyntaxLanguage::cpp:
        return lexCppLine(line_content, start_state, out);
    case SyntaxLanguage::gxml:
        return lexGxmlLine(line_content, start_state, out);
    case SyntaxLanguage::gcss:
        return lexGcssLine(line_content, start_state, out);
    }
    return {};
}

template <class DocLike>
Result<void> validateSpansImpl(const DocLike& doc, const SyntaxLineSpans& line_spans) noexcept {
    if (line_spans.revision != doc.revision()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    const auto range = doc.lineRange(line_spans.line);
    if (!range) return std::unexpected(range.error());
    const std::size_t line_bytes = range->end - range->start;
    std::size_t prev_end = 0;
    for (const auto& span : line_spans.spans) {
        if (span.begin < prev_end || span.begin >= span.end || span.end > line_bytes) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        prev_end = span.end;
    }
    return {};
}

} // namespace

Result<void> validateSyntaxLineSpans(
    const TextDocument& document,
    const SyntaxLineSpans& line_spans) noexcept {
    return validateSpansImpl(document, line_spans);
}

Result<void> validateSyntaxLineSpans(
    const TextDocumentSnapshot& snapshot,
    const SyntaxLineSpans& line_spans) noexcept {
    if (!snapshot.valid()) return std::unexpected(ErrorCode::invalid_argument);
    return validateSpansImpl(snapshot, line_spans);
}

struct SyntaxHighlighter::Impl {
    SyntaxLanguage language;
    std::pmr::memory_resource* memory;
    std::pmr::vector<LineEntry> lines;
    bool synced{};
    std::uint64_t synced_revision{};
    std::size_t total_spans{};

    Impl(SyntaxLanguage lang, std::pmr::memory_resource* mem)
        : language(lang), memory(mem), lines(mem) {}

    template <class DocLike>
    Result<SyntaxSyncResult> syncFull(const DocLike& doc) {
        try {
            const std::size_t count = doc.lineCount();
            std::pmr::vector<LineEntry> next_lines(memory);
            next_lines.reserve(count);
            std::size_t next_total_spans = 0;
            LexerState state{};
            std::string scratch;

            for (std::size_t line = 0; line < count; ++line) {
                const auto range = doc.lineRange(line);
                if (!range) return std::unexpected(range.error());
                const std::size_t len = range->content_end - range->start;
                scratch.resize(len);
                if (len > 0) {
                    const auto copied = doc.copyRange(range->start, std::span<char>(scratch.data(), len));
                    if (!copied) return std::unexpected(copied.error());
                }
                LineEntry entry(memory);
                state = lexLine(language, scratch, state, entry.spans);
                entry.end_state = state;
                next_total_spans += entry.spans.size();
                next_lines.push_back(std::move(entry));
            }

            lines = std::move(next_lines);
            synced = true;
            synced_revision = doc.revision();
            total_spans = next_total_spans;
            return SyntaxSyncResult{synced_revision, 0, count, count};
        } catch (const std::bad_alloc&) {
            return std::unexpected(ErrorCode::out_of_memory);
        } catch (const std::length_error&) {
            return std::unexpected(ErrorCode::limit_exceeded);
        }
    }
};

SyntaxHighlighter::SyntaxHighlighter(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
SyntaxHighlighter::~SyntaxHighlighter() noexcept = default;

Result<std::unique_ptr<SyntaxHighlighter>> SyntaxHighlighter::create(
    SyntaxLanguage language,
    SyntaxHighlighterOptions options) {
    if (!options.memory) return std::unexpected(ErrorCode::invalid_argument);
    try {
        auto impl = std::make_unique<Impl>(language, options.memory);
        return std::unique_ptr<SyntaxHighlighter>(new SyntaxHighlighter(std::move(impl)));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

SyntaxLanguage SyntaxHighlighter::language() const noexcept { return impl_->language; }
bool SyntaxHighlighter::isSynced() const noexcept { return impl_->synced; }
std::uint64_t SyntaxHighlighter::syncedRevision() const noexcept { return impl_->synced_revision; }
std::size_t SyntaxHighlighter::lineCount() const noexcept { return impl_->lines.size(); }

SyntaxMemoryUsage SyntaxHighlighter::memoryUsage() const noexcept {
    std::size_t span_cap_bytes = 0;
    for (const auto& entry : impl_->lines) {
        span_cap_bytes += entry.spans.capacity() * sizeof(SyntaxSpan);
    }
    return SyntaxMemoryUsage{
        impl_->synced_revision,
        impl_->lines.size(),
        impl_->total_spans,
        impl_->lines.capacity() * sizeof(LineEntry),
        span_cap_bytes,
    };
}

Result<SyntaxSyncResult> SyntaxHighlighter::sync(const TextDocument& document) {
    return impl_->syncFull(document);
}

Result<SyntaxSyncResult> SyntaxHighlighter::sync(const TextDocumentSnapshot& snapshot) {
    if (!snapshot.valid()) return std::unexpected(ErrorCode::invalid_argument);
    return impl_->syncFull(snapshot);
}

Result<SyntaxSyncResult> SyntaxHighlighter::applyEdit(
    const TextDocument& document,
    const TextDocumentEditResult& edit) {
    if (!impl_->synced || edit.revision != document.revision() || edit.revision <= impl_->synced_revision) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (edit.line_count != document.lineCount() ||
        edit.first_changed_line >= edit.new_end_line ||
        edit.first_changed_line >= edit.old_end_line ||
        edit.old_end_line > impl_->lines.size() ||
        edit.new_end_line > edit.line_count) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    try {
        const LexerState old_boundary_state = impl_->lines[edit.old_end_line - 1].end_state;
        const std::size_t old_span = edit.old_end_line - edit.first_changed_line;
        const std::size_t new_span = edit.new_end_line - edit.first_changed_line;

        // 1) 행 수 변화 반영 (삭제/추가된 행 슬롯만 조정)
        if (new_span > old_span) {
            const std::size_t added = new_span - old_span;
            impl_->lines.reserve(impl_->lines.size() + added);
            for (std::size_t k = 0; k < added; ++k) {
                impl_->lines.emplace(
                    impl_->lines.begin() + static_cast<std::ptrdiff_t>(edit.old_end_line + k),
                    impl_->memory);
            }
        } else if (new_span < old_span) {
            const std::size_t remove_begin = edit.first_changed_line + new_span;
            for (std::size_t i = remove_begin; i < edit.old_end_line; ++i) {
                impl_->total_spans -= impl_->lines[i].spans.size();
            }
            impl_->lines.erase(
                impl_->lines.begin() + static_cast<std::ptrdiff_t>(remove_begin),
                impl_->lines.begin() + static_cast<std::ptrdiff_t>(edit.old_end_line));
        }

        // 2) 변경 행 및 상태 전파 행만 증분 재렉싱
        LexerState state = edit.first_changed_line > 0
            ? impl_->lines[edit.first_changed_line - 1].end_state
            : LexerState{};

        std::string scratch;
        std::size_t dirty_count = 0;
        const std::size_t total = impl_->lines.size();
        for (std::size_t line = edit.first_changed_line; line < total; ++line) {
            const auto range = document.lineRange(line);
            if (!range) return std::unexpected(range.error());
            const std::size_t len = range->content_end - range->start;
            scratch.resize(len);
            if (len > 0) {
                const auto copied = document.copyRange(range->start, std::span<char>(scratch.data(), len));
                if (!copied) return std::unexpected(copied.error());
            }

            const LexerState prev_end_state = impl_->lines[line].end_state;
            impl_->total_spans -= impl_->lines[line].spans.size();
            state = lexLine(impl_->language, scratch, state, impl_->lines[line].spans);
            impl_->lines[line].end_state = state;
            impl_->total_spans += impl_->lines[line].spans.size();
            ++dirty_count;

            // 변경 영역 직후 경계(new_end_line - 1)는 기존 경계 상태(old_boundary_state)와 비교,
            // 그 이후 전파 행은 해당 행의 기존 종료 상태(prev_end_state)와 비교해 수렴 시 즉시 종료.
            if (line + 1 == edit.new_end_line) {
                if (state == old_boundary_state) break;
            } else if (line >= edit.new_end_line) {
                if (state == prev_end_state) break;
            }
        }

        impl_->synced_revision = edit.revision;
        return SyntaxSyncResult{impl_->synced_revision, edit.first_changed_line, dirty_count, total};
    } catch (const std::bad_alloc&) {
        impl_->synced = false;
        return std::unexpected(ErrorCode::out_of_memory);
    } catch (const std::length_error&) {
        impl_->synced = false;
        return std::unexpected(ErrorCode::limit_exceeded);
    }
}

Result<SyntaxLineSpans> SyntaxHighlighter::lineSpans(
    std::uint64_t expected_revision,
    std::size_t line) const {
    if (!impl_->synced || expected_revision != impl_->synced_revision) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (line >= impl_->lines.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    try {
        const auto& src = impl_->lines[line].spans;
        return SyntaxLineSpans{
            impl_->synced_revision,
            line,
            std::vector<SyntaxSpan>(src.begin(), src.end()),
        };
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<std::vector<SyntaxLineSpans>> SyntaxHighlighter::rangeSpans(
    std::uint64_t expected_revision,
    std::size_t first_line,
    std::size_t count) const {
    if (!impl_->synced || expected_revision != impl_->synced_revision) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (first_line > impl_->lines.size() || count > impl_->lines.size() - first_line) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    try {
        std::vector<SyntaxLineSpans> out;
        out.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            const std::size_t line = first_line + i;
            const auto& src = impl_->lines[line].spans;
            out.push_back(SyntaxLineSpans{
                impl_->synced_revision,
                line,
                std::vector<SyntaxSpan>(src.begin(), src.end()),
            });
        }
        return out;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

} // namespace graphics_ui::core
