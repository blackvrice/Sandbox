#pragma once
// Worker 스레드 풀. docs/01-ARCHITECTURE.md 5장 (T2·T3), docs/04-DETERMINISM.md D5.
//
//   JobSystem jobs(4);           // 0 이면 Worker 없음 — submit 이 그 자리에서 실행한다
//   JobGroup group;
//   jobs.submit(group, [slot] { slot->result = compute(slot->input); });
//   group.wait();                // 그룹의 모든 Job 이 끝날 때까지
//
// 계약 (결정론은 호출자가 지킨다 — 이 클래스는 순서를 보장하지 않는다)
//   - Job 은 값으로 캡처한 입력과 불변 스냅샷만 읽고, 자기 결과 칸에만 쓴다 (공유 가변 상태 없음).
//   - 결과는 제출한 스레드가 wait() 뒤에 **제출 순서대로** 읽는다. 완료 순서는 의미가 없다.
//   - 그래서 Worker 수(0, 1, N)가 결과를 바꾸지 않는다 (D5).
//   - Job 안에서 예외를 던지지 않는다 (던지면 std::terminate).
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/task/JobSystem.hpp>
#include "foundation/types/Types.hpp"
namespace sbx {
using axiontela::JobGroup;
using axiontela::JobSystem;
using axiontela::parallelFor;
} // namespace sbx
