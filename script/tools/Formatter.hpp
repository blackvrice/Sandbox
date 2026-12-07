#pragma once
// GenesyraScript 서식 맞추기 (IDE-P7-03, ADR-0234) — 배치를 지키는 포매터. Foundation 만 (언어 서비스 · IDE · Studio 가 쓴다).
//
//   지키는 것  낱말 · 줄바꿈 자리 · 주석 글. 낱말을 더하거나 빼지 않는다 (세미콜론 · 쉼표 · 괄호를 넣지 않는다) — 그래서 ASI · 진단 줄이
//             바뀌지 않는다. 템플릿 문자열 · 블록 주석 안은 손대지 않는다
//   맞추는 것  줄 처음 들여쓰기 (괄호 깊이 — 한 줄에서 연 괄호들은 한 칸, switch 의 case 아래 한 칸, 이어지는 줄 (. ?. 연산자로 시작하거나
//             앞 줄이 연산자로 끝남) 한 칸), 줄 안 빈칸 (낱말 짝 규칙 — 쉼표 뒤 · 이항 연산자 둘레 · 괄호 안쪽 · 키워드 뒤. 모르는 짝
//             (< > 제네릭 · 비교, 함수 키워드 뒤 ( …) 은 원래 빈칸이 있었는지만 지킨다), 줄 끝 빈칸, 이어진 빈 줄 (하나까지), 파일 처음 빈 줄,
//             끝 줄바꿈 하나. CRLF 파일은 CRLF 로
//   거절      낱말 · 문법 오류가 있으면 (고친 뒤에), 맞춘 글을 다시 자른 낱말열이 처음과 다르면 (이 포매터의 잘못 — 글을 바꾸지 않는다)

#include <string>
#include <string_view>

#include "foundation/types/Error.hpp"
#include "foundation/types/Types.hpp"

namespace sbx::script {

struct FormatOptions {
    u32 indent = 2; // 들여쓰기 한 칸의 빈칸 수 (샘플 · TS 관례)
};

// 맞춘 글 (바뀐 것이 없으면 source 와 같다)
[[nodiscard]] Expected<std::string> formatSource(std::string_view source, std::string_view file, const FormatOptions& options = {});

// 두 글의 낱말열이 같다 (종류 · 값 · 앞 줄바꿈 — 첫 낱말의 앞 줄바꿈은 빼고). 어느 쪽이든 낱말 오류면 false
[[nodiscard]] bool sameTokens(std::string_view a, std::string_view b);

} // namespace sbx::script
