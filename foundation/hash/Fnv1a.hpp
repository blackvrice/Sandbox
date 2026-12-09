#pragma once
// FNV-1a 64비트.
//
// ★ 동결: 이 함수의 결과는 stableId(컴포넌트·콘텐츠 id), 세이브, 리플레이, WorldHash 에 영구히 남는다.
//   구현을 바꾸면 기존 데이터가 전부 무효가 된다. tests/unit/foundation/test_hash.cpp 의 상수 단언이
//   먼저 깨지도록 되어 있다. (RTS TypeId::stableHash() 동결 규칙 계승, docs/02-ECS.md 9.2)
//
// 바이트 단위 표준 FNV-1a 다. 정수를 먹일 때는 리틀 엔디안 바이트 순서로 먹인다 (플랫폼 독립).
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/utility/Fnv1a.hpp>
#include "foundation/types/Types.hpp"
namespace sbx {
using axiontela::fnv1a64;
using axiontela::Fnv1a64;
using axiontela::kFnv1a64Offset;
using axiontela::kFnv1a64Prime;
} // namespace sbx
