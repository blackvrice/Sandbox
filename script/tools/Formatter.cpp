#include "script/tools/Formatter.hpp"

#include <algorithm>
#include <bit>
#include <optional>
#include <vector>

#include <semantoryta/sbs/lang/Lexer.hpp>
#include <semantoryta/sbs/lang/Parser.hpp>
#include "script/GenesyraScript.hpp"

namespace sbx::script {

namespace {

// 소스의 한 조각 — 낱말 또는 주석. 앞 사이 (빈칸 · 줄바꿈) 를 함께 둔다
struct Piece {
    std::optional<usize> token; // tokens 의 차례 (없으면 주석)
    std::string text;           // 내보낼 글 (낱말 · 주석 — 줄 끝은 "\n" 으로)
    usize newlines = 0;         // 앞 사이의 줄바꿈 수
    bool space = false;         // 앞 사이에 빈칸이나 줄바꿈이 있었다
    bool lineComment = false;
};

std::string normalizeEol(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (usize i = 0; i < s.size(); ++i) {
        if (s[i] == '\r') {
            if (i + 1 < s.size() && s[i + 1] == '\n') {
                continue; // "\r\n" → "\n"
            }
            out.push_back('\n');
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

bool isOpener(Tok t) noexcept {
    return t == Tok::LBrace || t == Tok::LParen || t == Tok::LBracket || t == Tok::TemplateHead;
}

bool isCloser(Tok t) noexcept {
    return t == Tok::RBrace || t == Tok::RParen || t == Tok::RBracket || t == Tok::TemplateTail;
}

// 값으로 끝나는 낱말 — 그 뒤의 ( [ 는 부르기 · 고르기, - + 는 이항, ++ -- ! 는 뒤붙이
bool endsValue(Tok t) noexcept {
    switch (t) {
    case Tok::Identifier:
    case Tok::Number:
    case Tok::String:
    case Tok::Template:
    case Tok::TemplateTail:
    case Tok::RParen:
    case Tok::RBracket:
    case Tok::KwThis:
    case Tok::KwSuper:
    case Tok::KwTrue:
    case Tok::KwFalse:
    case Tok::KwNull:
        return true;
    default:
        return false;
    }
}

// 둘레에 빈칸을 두는 이항 연산자 (< > >> 는 제네릭과 겹쳐 빼고 — 원래 빈칸을 지킨다)
bool spacedBinary(Tok t) noexcept {
    switch (t) {
    case Tok::LessEq:
    case Tok::GreaterEq:
    case Tok::EqEq:
    case Tok::NotEq:
    case Tok::EqEqEq:
    case Tok::NotEqEq:
    case Tok::Plus:
    case Tok::Minus:
    case Tok::Star:
    case Tok::Slash:
    case Tok::Percent:
    case Tok::StarStar:
    case Tok::Shl:
    case Tok::Amp:
    case Tok::Pipe:
    case Tok::Caret:
    case Tok::AmpAmp:
    case Tok::PipePipe:
    case Tok::QuestionQuestion:
    case Tok::Arrow:
        return true;
    default:
        return isAssignOp(t);
    }
}

// 줄 끝에 오면 다음 줄이 이어진다 (이어지는 줄 한 칸)
// (< > >> 는 빼고 — 줄 끝의 제네릭 타입 Map<K, V> 뒤 새 문장을 잇는 줄로 보지 않게)
bool continuesLine(Tok t) noexcept {
    return spacedBinary(t) || t == Tok::Question;
}

// 이어지는 줄의 첫 낱말 (앞 줄의 식을 잇는다) — . ?. 는 늘, 이항 연산자 · ? 는 앞 줄이 값으로 끝났을 때만 (배열 안의 -1 은 앞붙이)
bool startsContinuation(Tok t, std::optional<Tok> last) noexcept {
    if (t == Tok::Dot || t == Tok::QuestionDot) {
        return true;
    }
    return last && endsValue(*last) && ((spacedBinary(t) && !isAssignOp(t) && t != Tok::Arrow) || t == Tok::Question);
}

class Formatter {
public:
    Formatter(std::string_view source, const std::vector<Token>& tokens, const FormatOptions& options)
        : m_src(source), m_tokens(tokens), m_options(options) {}

    Expected<std::string> run() {
        if (auto r = split(); !r) {
            return std::unexpected(r.error());
        }
        emit();
        return std::move(m_out);
    }

private:
    struct Open {
        Tok kind = Tok::LBrace;
        usize line = 0;          // 연 줄 (출력) — 한 줄에서 연 괄호들은 한 칸
        bool isSwitch = false;   // switch 의 { — case 아래는 한 칸 더
        bool caseSeen = false;
        bool caseBlock = false;  // case 줄에서 연 { — 그 안은 case 아래 칸을 더하지 않는다 (case 1: { … })
        u32 ternary = 0;         // 이 깊이에서 열린 삼항 '?' 수 (':' 를 가른다)
    };

    Expected<void> split() {
        usize prevEnd = 0;
        for (usize i = 0; i < m_tokens.size(); ++i) {
            const Token& t = m_tokens[i];
            const usize start = t.kind == Tok::EndOfFile ? m_src.size() : std::min<usize>(t.pos.offset, m_src.size());
            usize newlines = 0;
            bool space = false;
            usize p = prevEnd;
            while (p < start) {
                const char c = m_src[p];
                if (c == '\n') {
                    ++newlines;
                    space = true;
                    ++p;
                } else if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v') {
                    space = true;
                    ++p;
                } else if (m_src.substr(p, 2) == "//") {
                    usize e = m_src.find('\n', p);
                    e = e == std::string_view::npos || e > start ? start : e;
                    std::string_view text = m_src.substr(p, e - p);
                    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
                        text.remove_suffix(1);
                    }
                    m_pieces.push_back({std::nullopt, std::string(text), newlines, space, true});
                    newlines = 0;
                    space = false;
                    p = e;
                } else if (m_src.substr(p, 2) == "/*") {
                    const usize close = m_src.find("*/", p + 2);
                    const usize e = close == std::string_view::npos || close + 2 > start ? start : close + 2;
                    m_pieces.push_back({std::nullopt, normalizeEol(m_src.substr(p, e - p)), newlines, space, false});
                    newlines = 0;
                    space = false;
                    p = e;
                } else {
                    return makeError(ErrorCode::ParseError, "낱말 사이에 모르는 글자가 있다 — 맞추지 않는다");
                }
            }
            if (t.kind == Tok::EndOfFile) {
                break;
            }
            m_pieces.push_back({i, normalizeEol(m_src.substr(t.pos.offset, t.length)), newlines, space, false});
            prevEnd = std::min<usize>(static_cast<usize>(t.pos.offset) + t.length, m_src.size());
        }
        return {};
    }

    [[nodiscard]] Tok kindOf(usize piece) const { return m_tokens[*m_pieces[piece].token].kind; }
    [[nodiscard]] bool isToken(usize piece) const { return m_pieces[piece].token.has_value(); }

    // 열린 괄호 수 (한 줄에서 연 것들은 한 칸)
    static usize groups(const std::vector<Open>& stack) {
        usize n = 0;
        for (usize i = 0; i < stack.size(); ++i) {
            if (i == 0 || stack[i].line != stack[i - 1].line) {
                ++n;
            }
        }
        return n;
    }

    // 줄 처음 조각의 들여쓰기 칸 수
    [[nodiscard]] usize levelFor(usize piece) const {
        std::vector<Open> stack = m_stack;
        std::optional<Tok> first;
        if (isToken(piece)) {
            first = kindOf(piece);
            // 줄 처음의 닫는 괄호들은 연 줄의 칸으로
            for (usize j = piece; j < m_pieces.size() && isToken(j) && (j == piece || m_pieces[j].newlines == 0) && !stack.empty(); ++j) {
                const Tok k = kindOf(j);
                if (!isCloser(k)) {
                    break;
                }
                stack.pop_back();
            }
        }
        usize level = groups(stack);
        // switch — case 아래는 한 칸 더 (case · default 줄 자신은 빼고)
        for (usize i = 0; i < stack.size(); ++i) {
            if (stack[i].isSwitch && stack[i].caseSeen) {
                const bool label = i + 1 == stack.size() && first && (*first == Tok::KwCase || *first == Tok::KwDefault);
                const bool block = i + 1 < m_stack.size() && m_stack[i + 1].caseBlock; // case 1: { … } 의 안 · 닫는 줄
                if (!label && !block) {
                    ++level;
                }
            }
        }
        // 이어지는 줄 — 앞 줄 끝이 연산자이거나 이 줄이 . ?. 연산자로 시작
        if (first && !isCloser(*first)) {
            const bool ternaryColon = *first == Tok::Colon && ternaryHere() > 0;
            if (startsContinuation(*first, m_lastToken) || ternaryColon || (m_lastToken && continuesLine(*m_lastToken))) {
                ++level;
            }
        }
        return level;
    }

    // 같은 줄의 두 조각 사이 빈칸
    [[nodiscard]] bool spaceBetween(usize a, usize b) const {
        const Piece& pa = m_pieces[a];
        const Piece& pb = m_pieces[b];
        if (pb.lineComment) {
            return true;
        }
        if (!isToken(a) || !isToken(b)) {
            return pb.space; // 블록 주석 둘레는 원래대로
        }
        const Tok A = kindOf(a);
        const Tok B = kindOf(b);
        // 템플릿 끼움 안쪽은 붙인다
        if (A == Tok::TemplateHead || A == Tok::TemplateMiddle || B == Tok::TemplateMiddle || B == Tok::TemplateTail) {
            return false;
        }
        if (B == Tok::RParen || B == Tok::RBracket || B == Tok::Comma || B == Tok::Semicolon || B == Tok::QuestionDot) {
            return false;
        }
        if (B == Tok::Dot) {
            return A == Tok::Number ? pb.space : false; // 1 .toString() 은 원래대로
        }
        if (A == Tok::LParen || A == Tok::LBracket || A == Tok::Dot || A == Tok::QuestionDot || A == Tok::Ellipsis || A == Tok::At ||
            A == Tok::Hash) {
            return false;
        }
        if (A == Tok::Comma || A == Tok::Semicolon) {
            return true;
        }
        // { } — 안쪽 한 칸, 빈 {} 는 붙인다
        if (A == Tok::LBrace) {
            return B != Tok::RBrace;
        }
        if (B == Tok::RBrace) {
            return true;
        }
        if (B == Tok::LBrace) {
            return true;
        }
        // 뒤붙이 · 앞붙이 연산자
        const std::optional<Tok> beforeA = tokenBefore(a);
        const bool afterValue = beforeA && endsValue(*beforeA);
        if ((B == Tok::PlusPlus || B == Tok::MinusMinus || B == Tok::Bang) && endsValue(A)) {
            return false; // x++ · x! (non-null)
        }
        if (A == Tok::PlusPlus || A == Tok::MinusMinus) {
            return afterValue ? (spacedBinary(B) || isKeyword(B) || pb.space) : false; // 뒤붙이면 다음 연산자 둘레, 앞붙이면 붙인다
        }
        if (A == Tok::Bang || A == Tok::Tilde) {
            return afterValue ? pb.space : false;
        }
        if ((A == Tok::Minus || A == Tok::Plus) && !afterValue && beforeA != Tok::PlusPlus && beforeA != Tok::MinusMinus) {
            return false; // 앞붙이 -x
        }
        // ? — 선택 표시 (x?: T · (a?) ) 는 붙이고, 삼항은 둘레 한 칸
        if (B == Tok::Question) {
            return !optionalMark(*pb.token);
        }
        if (A == Tok::Question) {
            return !optionalMark(*pa.token);
        }
        // : — 삼항은 둘레 한 칸, 타입 · 키 · case 는 앞 붙이고 뒤 한 칸
        if (B == Tok::Colon) {
            return ternaryHere() > 0; // 아직 따라가지 않은 ':' — 이 깊이에 열린 '?' 가 있으면 삼항
        }
        if (A == Tok::Colon) {
            return true;
        }
        // ( — 부르기는 붙이고, 키워드 뒤는 한 칸
        if (B == Tok::LParen) {
            if (A == Tok::Identifier || A == Tok::RParen || A == Tok::RBracket || A == Tok::KwSuper || A == Tok::KwImport ||
                A == Tok::Template || A == Tok::TemplateTail || A == Tok::String) {
                return false;
            }
            if (A == Tok::KwFunction || A == Tok::Greater || A == Tok::Less || A == Tok::Shr || A == Tok::UShr) {
                return pb.space;
            }
            return true;
        }
        if (B == Tok::LBracket) {
            if (endsValue(A)) {
                return false; // 고르기 · 타입 i32[]
            }
            return true;
        }
        if (A == Tok::Less || A == Tok::Greater || A == Tok::Shr || A == Tok::UShr || B == Tok::Less || B == Tok::Greater ||
            B == Tok::Shr || B == Tok::UShr) {
            return pb.space; // 제네릭 · 비교 — 원래대로
        }
        if (spacedBinary(A) || spacedBinary(B)) {
            return true;
        }
        if (isKeyword(A) || isKeyword(B)) {
            return true;
        }
        if ((A == Tok::Identifier || A == Tok::Number || A == Tok::String) && (B == Tok::Identifier || B == Tok::Number || B == Tok::String)) {
            return true;
        }
        return pb.space;
    }

    // 조각 a 앞의 마지막 낱말 (주석은 건너뛴다)
    [[nodiscard]] std::optional<Tok> tokenBefore(usize a) const {
        for (usize j = a; j > 0; --j) {
            if (isToken(j - 1)) {
                return kindOf(j - 1);
            }
        }
        return std::nullopt;
    }

    // 지금 깊이에서 열린 삼항 '?' 수
    [[nodiscard]] u32 ternaryHere() const noexcept { return m_stack.empty() ? m_topTernary : m_stack.back().ternary; }

    // 낱말 i 의 '?' 가 선택 표시인가 (뒤가 : ) , = )
    [[nodiscard]] bool optionalMark(usize i) const {
        if (i + 1 >= m_tokens.size()) {
            return false;
        }
        const Tok n = m_tokens[i + 1].kind;
        return n == Tok::Colon || n == Tok::RParen || n == Tok::Comma || n == Tok::Assign;
    }

    // 낱말 하나를 내보낸 뒤 — 괄호 · 삼항 · switch 를 따라간다
    void track(usize piece) {
        const usize ti = *m_pieces[piece].token;
        const Tok k = m_tokens[ti].kind;
        u32& ternary = m_stack.empty() ? m_topTernary : m_stack.back().ternary;
        if (k == Tok::Question && !optionalMark(ti)) {
            ++ternary;
        } else if (k == Tok::Colon && ternary > 0) {
            --ternary;
        } else if (k == Tok::KwSwitch) {
            m_switchDepth = m_stack.size();
        } else if ((k == Tok::KwCase || k == Tok::KwDefault) && !m_stack.empty() && m_stack.back().isSwitch) {
            m_stack.back().caseSeen = true;
        }
        if ((isCloser(k) || k == Tok::TemplateMiddle) && !m_stack.empty()) {
            m_stack.pop_back();
        }
        if (isOpener(k) || k == Tok::TemplateMiddle) {
            Open o;
            o.kind = k;
            o.line = m_line;
            if (k == Tok::LBrace && m_switchDepth && *m_switchDepth == m_stack.size()) {
                o.isSwitch = true;
                m_switchDepth.reset();
            } else if (k == Tok::LBrace && !m_stack.empty() && m_stack.back().isSwitch &&
                       (m_lineFirst == Tok::KwCase || m_lineFirst == Tok::KwDefault)) {
                o.caseBlock = true;
            }
            m_stack.push_back(o);
        }
        m_lastToken = k;
    }

    void trimTrailing() {
        while (!m_out.empty() && (m_out.back() == ' ' || m_out.back() == '\t')) {
            m_out.pop_back();
        }
    }

    void emit() {
        for (usize i = 0; i < m_pieces.size(); ++i) {
            const Piece& p = m_pieces[i];
            if (i == 0 || p.newlines > 0) {
                if (i > 0) {
                    trimTrailing();
                    m_out += p.newlines >= 2 ? "\n\n" : "\n";
                    m_line += 1;
                }
                m_out.append(levelFor(i) * m_options.indent, ' ');
                m_lineFirst = p.token ? std::optional<Tok>(kindOf(i)) : std::nullopt;
            } else if (spaceBetween(i - 1, i)) {
                m_out += ' ';
            }
            if (p.token) {
                // 앞 줄 끝 낱말 (이어지는 줄) 은 줄이 바뀌기 전의 것 — 그래서 들여쓰기를 고른 뒤에 따라간다
                track(i);
            }
            m_out += p.text;
            m_line += static_cast<usize>(std::ranges::count(p.text, '\n')); // 여러 줄 템플릿 · 블록 주석
            if (p.lineComment) {
                m_lastToken.reset(); // 주석으로 끝난 줄은 이어지는 줄을 만들지 않는다
            }
        }
        trimTrailing();
        while (!m_out.empty() && m_out.back() == '\n') {
            m_out.pop_back();
            trimTrailing();
        }
        if (!m_out.empty()) {
            m_out += '\n';
        }
    }

    std::string_view m_src;
    const std::vector<Token>& m_tokens;
    FormatOptions m_options;
    std::vector<Piece> m_pieces;
    std::vector<Open> m_stack;
    u32 m_topTernary = 0;
    std::optional<usize> m_switchDepth;
    std::optional<Tok> m_lastToken; // 지금까지 내보낸 마지막 낱말 (줄 처음에서는 앞 줄의 끝)
    std::optional<Tok> m_lineFirst; // 지금 줄의 첫 낱말
    usize m_line = 0;
    std::string m_out;
};

} // namespace

bool sameTokens(std::string_view a, std::string_view b) {
    DiagnosticList da;
    DiagnosticList db;
    const std::vector<Token> ta = tokenize(a, "a", da);
    const std::vector<Token> tb = tokenize(b, "b", db);
    if (!da.ok() || !db.ok() || ta.size() != tb.size()) {
        return false;
    }
    for (usize i = 0; i < ta.size(); ++i) {
        const Token& x = ta[i];
        const Token& y = tb[i];
        // 수는 같은 글자에서 왔으면 같은 값 — 글자 (value 가 비면 자리의 글) 로 견주지 않고 비트로 (NaN 없음)
        if (x.kind != y.kind || x.value != y.value || x.integer != y.integer || std::bit_cast<u64>(x.number) != std::bit_cast<u64>(y.number) ||
            (i > 0 && x.newlineBefore != y.newlineBefore)) {
            return false;
        }
    }
    return true;
}

Expected<std::string> formatSource(std::string_view source, std::string_view file, const FormatOptions& options) {
    DiagnosticList diags;
    const std::vector<Token> tokens = tokenize(source, file, diags);
    if (diags.ok()) {
        (void)parseModule(source, file, diags);
    }
    // 낱말 (S1xx) · 문법 (S2xx) 오류만 — 부분집합 밖 (S3xx) 은 글 모양이 멀쩡하다 (맞춘 뒤 검사기가 그대로 알린다)
    for (const Diagnostic& d : diags.items()) {
        if (d.severity == Diagnostic::Severity::Error && (d.code.starts_with("S1") || d.code.starts_with("S2"))) {
            return makeError(ErrorCode::ParseError, "문법 오류가 있어 맞추지 않는다 (고친 뒤에): " + d.describe());
        }
    }
    auto out = Formatter(source, tokens, options).run();
    if (!out) {
        return out;
    }
    if (source.find("\r\n") != std::string_view::npos) {
        std::string crlf;
        crlf.reserve(out->size() + out->size() / 16);
        for (const char c : *out) {
            if (c == '\n') {
                crlf += '\r';
            }
            crlf += c;
        }
        *out = std::move(crlf);
    }
    // 안전 — 낱말이 바뀌면 (붙인 연산자가 다른 낱말이 되는 등) 맞추지 않는다
    if (!sameTokens(source, *out)) {
        return makeError(ErrorCode::ValidationFailed, "서식 맞추기가 낱말을 바꿨다 — 글을 그대로 둔다 (포매터의 잘못)");
    }
    return out;
}

} // namespace sbx::script
