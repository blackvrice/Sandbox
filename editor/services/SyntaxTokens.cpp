#include "editor/services/SyntaxTokens.hpp"

#include <algorithm>
#include <array>

namespace sbx::editor {

namespace {

// 컴파일러 렉서의 예약어 (script/lang/Token.hpp 의 Kw* — 같은 수 · 같은 낱말을 시험이 본다)
constexpr std::array<std::string_view, 46> kKeywords = {
    "break",  "case",    "catch",      "class",     "const",   "continue", "debugger",   "default", "delete", "do",
    "else",   "enum",    "export",     "extends",   "false",   "finally",  "for",        "function", "if",    "import",
    "in",     "instanceof", "new",     "null",      "return",  "super",    "switch",     "this",    "throw",  "true",
    "try",    "typeof",  "var",        "void",      "while",   "with",     "yield",      "let",     "static", "implements",
    "interface", "package", "private", "protected", "public",  "await"};

// 내장 타입 이름 (19-SANDBOXSCRIPT 의 타입 표기) — 렉서에게는 이름이다
constexpr std::array<std::string_view, 12> kTypeNames = {"number", "string", "boolean", "void", "any",    "unknown",
                                                         "never",  "object", "Array",   "Map",  "Record", "Set"};

bool identStart(char c) noexcept {
    const auto u = static_cast<unsigned char>(c);
    return u >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$';
}

bool identChar(char c) noexcept {
    return identStart(c) || (c >= '0' && c <= '9');
}

bool digit(char c) noexcept {
    return c >= '0' && c <= '9';
}

bool isKeywordWord(std::string_view w) noexcept {
    return std::ranges::find(kKeywords, w) != kKeywords.end();
}

// 문자열 ' " — 닫는 따옴표 다음 자리 (없으면 줄 끝 — 줄을 넘지 않는다)
usize skipQuoted(std::string_view s, usize i) {
    const char q = s[i];
    ++i;
    while (i < s.size() && s[i] != q) {
        i += s[i] == '\\' ? 2 : 1;
    }
    return std::min(i + 1, s.size());
}

// 템플릿 안에서 — 닫는 ` 또는 ${ 까지. 반환: 멈춘 자리 (` · ${ 를 지난 곳), 닫혔나 · 끼움이 열렸나
struct TemplateStop {
    usize at = 0;
    bool closed = false;
    bool substitution = false;
};

TemplateStop scanTemplate(std::string_view s, usize i) {
    while (i < s.size()) {
        if (s[i] == '\\') {
            i += 2;
        } else if (s[i] == '`') {
            return {i + 1, true, false};
        } else if (s[i] == '$' && i + 1 < s.size() && s[i + 1] == '{') {
            return {i + 2, false, true};
        } else {
            ++i;
        }
    }
    return {s.size(), false, false};
}

void scriptLine(std::string_view s, SyntaxState& st, std::vector<SyntaxToken>* out) {
    const auto emit = [out](usize b, usize e, SyntaxClass c) {
        if (out != nullptr && e > b) {
            out->push_back({b, e, c});
        }
    };
    usize i = 0;
    while (i < s.size()) {
        if (st.mode == SyntaxState::Mode::BlockComment) {
            const usize close = s.find("*/", i);
            const usize e = close == std::string_view::npos ? s.size() : close + 2;
            emit(i, e, SyntaxClass::Comment);
            if (close != std::string_view::npos) {
                st.mode = SyntaxState::Mode::Code;
            }
            i = e;
            continue;
        }
        if (st.mode == SyntaxState::Mode::Template) {
            const TemplateStop t = scanTemplate(s, i);
            emit(i, t.at, SyntaxClass::String);
            if (t.closed) {
                st.mode = SyntaxState::Mode::Code;
            } else if (t.substitution) {
                st.mode = SyntaxState::Mode::Code;
                st.braces.push_back(0);
            }
            i = t.at;
            continue;
        }
        const char c = s[i];
        if (c == ' ' || c == '\t' || c == '\r') {
            ++i;
        } else if (c == '/' && i + 1 < s.size() && s[i + 1] == '/') {
            emit(i, s.size(), SyntaxClass::Comment);
            i = s.size();
        } else if (c == '/' && i + 1 < s.size() && s[i + 1] == '*') {
            const usize close = s.find("*/", i + 2);
            const usize e = close == std::string_view::npos ? s.size() : close + 2;
            emit(i, e, SyntaxClass::Comment);
            if (close == std::string_view::npos) {
                st.mode = SyntaxState::Mode::BlockComment;
            }
            i = e;
        } else if (c == '"' || c == '\'') {
            const usize e = skipQuoted(s, i);
            emit(i, e, SyntaxClass::String);
            i = e;
        } else if (c == '`') {
            const TemplateStop t = scanTemplate(s, i + 1);
            emit(i, t.at, SyntaxClass::String);
            if (t.substitution) {
                st.braces.push_back(0);
            } else if (!t.closed) {
                st.mode = SyntaxState::Mode::Template;
            }
            i = t.at;
        } else if (c == '}' && !st.braces.empty() && st.braces.back() == 0) {
            // 템플릿 끼움을 닫는다 — 템플릿 글로 돌아간다
            st.braces.pop_back();
            const TemplateStop t = scanTemplate(s, i + 1);
            emit(i, t.at, SyntaxClass::String);
            if (t.substitution) {
                st.braces.push_back(0);
            } else if (!t.closed) {
                st.mode = SyntaxState::Mode::Template;
            }
            i = t.at;
        } else if (digit(c) || (c == '.' && i + 1 < s.size() && digit(s[i + 1]))) {
            usize e = i + 1;
            while (e < s.size() && (identChar(s[e]) || s[e] == '.' ||
                                    ((s[e] == '+' || s[e] == '-') && (s[e - 1] == 'e' || s[e - 1] == 'E')))) {
                ++e;
            }
            emit(i, e, SyntaxClass::Number);
            i = e;
        } else if (identStart(c)) {
            usize e = i + 1;
            while (e < s.size() && identChar(s[e])) {
                ++e;
            }
            const std::string_view w = s.substr(i, e - i);
            SyntaxClass cls = SyntaxClass::Name;
            if (isKeywordWord(w)) {
                cls = SyntaxClass::Keyword;
            } else if (std::ranges::find(kTypeNames, w) != kTypeNames.end() || (w[0] >= 'A' && w[0] <= 'Z')) {
                cls = SyntaxClass::Type;
            }
            emit(i, e, cls);
            i = e;
        } else {
            if (!st.braces.empty()) { // 끼움 안의 { } 깊이
                if (c == '{') {
                    ++st.braces.back();
                } else if (c == '}') {
                    --st.braces.back();
                }
            }
            emit(i, i + 1, SyntaxClass::Punct);
            ++i;
        }
    }
}

void jsonLine(std::string_view s, std::vector<SyntaxToken>* out) {
    if (out == nullptr) {
        return; // 줄을 넘는 상태가 없다
    }
    usize i = 0;
    while (i < s.size()) {
        const char c = s[i];
        if (c == '"') {
            const usize e = skipQuoted(s, i);
            usize k = e; // 키 = 뒤의 첫 빈칸 아닌 글자가 ':'
            while (k < s.size() && (s[k] == ' ' || s[k] == '\t')) {
                ++k;
            }
            out->push_back({i, e, k < s.size() && s[k] == ':' ? SyntaxClass::Name : SyntaxClass::String});
            i = e;
        } else if (digit(c) || c == '-') {
            usize e = i + 1;
            while (e < s.size() && (digit(s[e]) || s[e] == '.' || s[e] == 'e' || s[e] == 'E' || s[e] == '+' || s[e] == '-')) {
                ++e;
            }
            out->push_back({i, e, SyntaxClass::Number});
            i = e;
        } else if (c >= 'a' && c <= 'z') {
            usize e = i;
            while (e < s.size() && s[e] >= 'a' && s[e] <= 'z') {
                ++e;
            }
            const std::string_view w = s.substr(i, e - i);
            if (w == "true" || w == "false" || w == "null") {
                out->push_back({i, e, SyntaxClass::Keyword});
            }
            i = e;
        } else if (c == '{' || c == '}' || c == '[' || c == ']' || c == ',' || c == ':') {
            out->push_back({i, i + 1, SyntaxClass::Punct});
            ++i;
        } else {
            ++i;
        }
    }
}

} // namespace

void syntaxLine(SyntaxLanguage language, std::string_view line, SyntaxState& state, std::vector<SyntaxToken>* out) {
    if (language == SyntaxLanguage::Json) {
        jsonLine(line, out);
    } else {
        scriptLine(line, state, out);
    }
}

std::vector<SyntaxToken> syntaxTokens(SyntaxLanguage language, std::string_view text) {
    std::vector<SyntaxToken> out;
    std::vector<SyntaxToken> line;
    SyntaxState st;
    usize start = 0;
    for (;;) {
        const usize nl = text.find('\n', start);
        std::string_view l = text.substr(start, nl == std::string_view::npos ? std::string_view::npos : nl - start);
        if (!l.empty() && l.back() == '\r') {
            l.remove_suffix(1);
        }
        line.clear();
        syntaxLine(language, l, st, &line);
        for (const SyntaxToken& t : line) {
            out.push_back({start + t.begin, start + t.end, t.cls});
        }
        if (nl == std::string_view::npos) {
            break;
        }
        start = nl + 1;
    }
    return out;
}

std::vector<std::string_view> syntaxKeywords() {
    return {kKeywords.begin(), kKeywords.end()};
}

} // namespace sbx::editor
