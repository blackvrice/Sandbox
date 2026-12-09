#pragma once
// N 개까지는 객체 안에 저장하고, 넘치면 힙으로 옮기는 벡터.
// 컴포넌트 안의 짧은 가변 목록(센서 감지 목록, 경로 웨이포인트)과 핫 루프의 임시 버퍼에 쓴다.
//
// 규칙
// - 힙으로 한 번 넘어가면 clear() 해도 인라인으로 돌아가지 않는다 (용량 유지). shrinkToFit() 으로만 돌아간다.
// - 원소 순서·연산 의미는 std::vector 와 같다. 결정론에 영향을 주는 동작은 없다.
// - 반복자는 원시 포인터다. 재할당이 일어나는 연산 후에는 무효가 된다 (std::vector 와 동일).
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/collections/SmallVector.hpp>
#include "foundation/types/Types.hpp"
namespace sbx {
using axiontela::SmallVector;
} // namespace sbx
