#pragma once
// UTF-8 인코딩·디코딩. 엔진의 문자열은 UTF-8 이다 (docs/12-CODING-STANDARDS.md).
// 잘못된 코드 포인트(서로게이트 영역, 0x10FFFF 초과)는 U+FFFD 로 바꾼다.
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/text/Utf8.hpp>
#include "foundation/types/Types.hpp"
namespace sbx::utf8 {
using namespace axiontela::utf8; // utf8 하위 이름공간 전체 (Sandbox 쪽에 같은 이름의 선언이 없다)
} // namespace sbx::utf8
