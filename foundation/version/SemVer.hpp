#pragma once
// Semantic Versioning 2.0.0 버전과 버전 범위. docs/18-PLATFORM.md 4장, ADR-0040.
//
//   auto v = parseSemVer("1.4.0-beta.2+build.7");          // 엄격: 세 숫자 필수, 앞자리 0 금지
//   auto r = parseVersionRange(">=0.1 <1.0.0");            // 공백 = AND
//   r->contains(*v)                                        // 우선순위(precedence) 비교
//
// 범위 문법 (v0.2, v0.4 M1-T1 에 "~" · "*" — D-05, ADR-0071):
//   비교자 = [연산자]버전 | "*"   연산자: >= > <= < = ^ ~ (없으면 =)   비교자 사이는 공백 = 모두 만족
//   버전은 부분(1 · 1.2)도 된다 — npm 과 같은 뜻: ">1.2" = ">=1.3.0", "<=1" = "<2.0.0", "1.2" = ">=1.2.0 <1.3.0",
//   "^0.2" = ">=0.2.0 <0.3.0", "~1.2.3" = ">=1.2.3 <1.3.0", "~1" = ">=1.0.0 <2.0.0", "*" = 모든 버전. 부분 버전에는
//   프리릴리스 · 빌드를 붙일 수 없다. 지원하지 않음 (Unsupported): "||", 자리 와일드카드 "1.x" · "1.*", 하이픈 범위
//   "1.0 - 2.0", 연산자와 버전 사이 공백. 프리릴리스는 우선순위 그대로 비교한다 ("<1.0.0" 은 1.0.0-rc.1 을 포함). npm
//   의 프리릴리스 제외 규칙은 따르지 않는다.
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/utility/SemVer.hpp>
#include "foundation/types/Error.hpp"
namespace sbx {
using axiontela::compareSemVer;
using axiontela::parseSemVer;
using axiontela::parseVersionRange;
using axiontela::SemVer;
using axiontela::VersionComparator;
using axiontela::VersionRange;
} // namespace sbx
