#pragma once
// 고정 용량 문자열 (힙 할당 없음). 컴포넌트 필드에 콘텐츠 id ("eco.rabbit") 같은 짧은 이름을 담는다.
//
// - 용량 N-1 바이트 + 길이. 넘치는 대입은 실패를 돌려준다 (잘라내지 않는다 — id 가 조용히 바뀌면 안 된다).
// - 비교·해시는 바이트 기준. UTF-8 을 그대로 담지만 콘텐츠 id 는 ASCII 만 쓴다 (11-CONTENT-SCHEMA 1.1).
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/collections/FixedString.hpp>
#include "foundation/types/Types.hpp"
namespace sbx {
using axiontela::FixedString;
using ContentId = FixedString<48>; // Sandbox 전용 별칭 — Axiontela 에는 없다
} // namespace sbx
