#pragma once
// 구문 색의 낱말 갈래 (UI-R5-01, ADR-0203) — 코드 편집 컨트롤 (editor/gui/CodeEditor) 이 칠할 구간. UI 를 모른다.
//
// 줄 단위 훑기 — 줄 하나와 그 줄 처음의 상태 (블록 주석 안 · 템플릿 문자열 안 · 템플릿 끼움의 괄호 깊이) 를 받아 구간을 내고 상태를
// 줄 끝의 것으로 바꾼다. 편집기는 줄마다 처음 상태를 기억해 바뀐 줄부터만 다시 훑는다 (문서 전체 렉서는 편집마다 1 만 줄에 50 ms —
// 측정, ADR-0203). 컴파일러 렉서 (script/lang/Lexer) 를 부르지 않는다 — 색만 정한다:
//
//   GenesyraScript  예약어 (컴파일러 렉서의 Kw* 와 같은 낱말 — 시험이 맞춘다) · 이름 (내장 타입 이름 · 대문자로 시작하는 이름 = 타입) ·
//                  숫자 · 문자열 ' " (줄을 넘지 않는다) · 템플릿 ` (줄을 넘고 ${ … } 를 따라간다) · 주석 // · /* */ · 기호
//   JSON           키 (":" 앞 문자열) · 문자열 · 숫자 · true / false / null · 기호 (줄을 넘는 상태 없음)
//
// 자리는 UTF-8 바이트 [begin, end) — 차례대로 · 겹치지 않는다. 바이트 ≥ 0x80 은 이름 글자 (한글 이름).

#include <string_view>
#include <vector>

#include "foundation/types/Types.hpp"

namespace sbx::editor {

enum class SyntaxLanguage : u8 { GenesyraScript, Json };
enum class SyntaxClass : u8 { Keyword, Type, Name, Number, String, Comment, Punct };

struct SyntaxToken {
    usize begin = 0;
    usize end = 0;
    SyntaxClass cls = SyntaxClass::Name;
    bool operator==(const SyntaxToken&) const = default;
};

// 줄 처음의 상태 — 기본값 = 문서 처음
struct SyntaxState {
    enum class Mode : u8 { Code, BlockComment, Template };
    Mode mode = Mode::Code;
    std::vector<u16> braces; // 열린 템플릿 끼움마다 그 안의 { 깊이 (안쪽이 뒤)
    bool operator==(const SyntaxState&) const = default;
};

// 한 줄 — state 를 줄 끝의 것으로 바꾼다. out 이 있으면 그 줄의 구간 (줄 안 자리) 을 더한다
void syntaxLine(SyntaxLanguage language, std::string_view line, SyntaxState& state, std::vector<SyntaxToken>* out);
// 글 전체 (줄은 "\n" — "\r\n" 의 CR 은 줄 끝에서 뺀다) — 자리는 글 기준. 시험 · 도구용
[[nodiscard]] std::vector<SyntaxToken> syntaxTokens(SyntaxLanguage language, std::string_view text);
// 이 훑기가 예약어로 보는 낱말 (시험이 컴파일러 렉서와 맞춘다)
[[nodiscard]] std::vector<std::string_view> syntaxKeywords();

} // namespace sbx::editor
