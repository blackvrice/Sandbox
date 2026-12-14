# ADR-0299. ai.behavior FSM 의 상태 수명 (시작 · 전이 고르기 · onExit → onEnter) 을 Cognoryta 바이너리 패키지로 — 옛 전이 루프 삭제

- 상태: **Accepted** · 날짜: 2026-12-14
- 관련: [ADR-0296](0296-dynamoryta-physics-package.md) (같은 방식: 고정 판 · SHA-256 · 바이너리 · Axiontela 판 맞춤 · .cpp 하나에서만),
  [ADR-0298](0298-kinetoryta-sprite-animation-package.md), [ADR-0292](0292-axiontela-foundation-package.md) (Axiontela),
  [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md) (Windows 만 CI), 문서 [03-SIMULATION](../03-SIMULATION.md) 5장,
  [11-CONTENT-SCHEMA](../11-CONTENT-SCHEMA.md) 4장, [15-BUILD](../15-BUILD.md) 5.9

## 맥락

Stage 7 `BehaviorSystem` 의 유한 상태 기계 — 시작하면 initial 로 들어가고, (priority 내림, 정의 순) 으로 정렬된 전이 중 from 이 지금 상태거나
"*" 이고 to 가 지금 상태가 아닌 첫 참인 것 하나를 골라 onExit → 상태 바꿈 → onEnter — 는 게임과 무관한 상태 기계 의미라 독립 의사결정 SDK
[Cognoryta](https://github.com/blackvrice/Cognoryta) 로 옮긴다. Cognoryta v0.1.0 (Axiontela 0.1.0 위 — EXACT) 의 `StateMachine` 은 기본으로
"지금 상태의 전이를 먼저, 어느 상태 전이는 우선순위가 더 높을 때만" 고른다. 이 엔진의 규칙 (한 목록, 동점은 정의 순, guard 를 그 순서로
평가 — 난수 소비 순서가 걸려 있다) 과 다르므로 Cognoryta 에 `TransitionOrder::Unified` 를 더했다 (Cognoryta 커밋 8e8fcf9 · 단위 시험이
동점 · guard 평가 순서를 확인).

## 결정

1. **Cognoryta 가 상태 수명의 유일한 구현이다.** `BehaviorSystem.cpp` 의 시작 · 전이 루프 · enter 를 지운다. 그래프 구조 (상태 수 · initial ·
   전이 from · to · priority · order) 를 `StateMachineDefinition` 으로 바꿔 (`TransitionOrder::Unified`, `maxTransitionsPerTick(1)`) 쓴다.
   guard · onEnter · onExit 는 엔진의 콜백이다 — 조건 (`eval`) · 행동 노드 · 난수 스트림 · 이동 목표 · 경로는 엔진에 남는다.
   to 가 지금 상태인 전이는 guard 가 조건을 평가하지 않고 거짓 (옛 규칙 — 난수를 꺼내지 않는다).
2. **상태는 ai.behavior 에 남는다.** `state` · `enteredTick` 은 여전히 컴포넌트의 값 (세이브 · 해시 · 복제) 이고, 매 틱 그 값으로 Cognoryta
   실행기를 `restore` 한 뒤 `tick` 한다. 실행기 · 정의는 System 의 캐시 (상태가 아니다): 정의는 그래프 인덱스마다 구조 지문이 같으면 다시 쓰고,
   실행기는 이번 틱 작업 번호마다 하나 (Worker 끼리 겹치지 않는다 — 병렬 평가 · D5 그대로).
3. **결과를 바꾸지 않는다.** 골든 WorldHash · 리플레이 · 세이브 판 · kSimVersion 그대로 (CTest 전체가 master 빌드와 같은 결과 — 결과 참고).
4. **기본 PACKAGE** — `cognoryta.lock.json` 의 판 (EXACT) · 플랫폼 URL · SHA-256 으로 받아 `COGNORYTA_CACHE_DIR` (기본
   `%LOCALAPPDATA%/cognoryta/cache`) 에 두고 `find_package` (`cmake/CognorytaDependency.cmake` — 패키지 `lib/cmake/Cognoryta/consumer/` 의
   사본). SYSTEM · SOURCE 는 `SBX_COGNORYTA_MODE` 로. `sdks.Axiontela` 는 `axiontela.lock.json` 과 같아야 한다 — 다르면 구성이 멈춘다.
5. `Cognoryta::StateMachine` 은 GenesyraCore 의 **PRIVATE** 의존이다. `<cognoryta/…>` 는 `core/systems/BehaviorSystem.cpp` 에서만
   include 한다 (tools/check_includes.py — AiSystems.hpp 의 캐시는 PIMPL).

## 결과

- 시뮬레이션 결과 · 골든 · 리플레이는 바뀌지 않는다 — Cognoryta 의 전이 순서 시험과 이 저장소의 CTest 전체 (`det_*_golden` · `det_replay_*`
  · test_ai_systems) 로 확인한다.
- **배포 상태**: 잠금 파일의 URL 은 `github.com/blackvrice/Cognoryta/releases/download/v0.1.0/…` 인데 **아직 저장소 · 릴리스가 없다**.
  그 전에는 새 PC · CI 에서 PACKAGE 구성이 내려받기에서 멈춘다 — 캐시 (`%LOCALAPPDATA%/cognoryta/cache/Cognoryta/0.1.0/windows-x64-msvc/`)
  에 같은 아카이브 (SHA-256 이 맞아야) 를 두거나 `-D SBX_COGNORYTA_MODE=SOURCE`. 릴리스를 올린 뒤 빈 캐시 구성을 확인하는 커밋을 따로 한다.
- 비용 (측정값 — DEVELOPMENT_LOG 2026-12-14, sbx_bench sim.ecosystem, 8 스레드): Behavior 단계 10k 0.25 → 0.60 ms · 50k 2.1 → 4.4 ms
  (restore · tick · 조건 프로그램 · 콜백 층), 틱 평균은 잡음 범위 (3.09 → 3.14 ms · 19.9 → 20.6 ms). 예산 안이다.
- Cognoryta 의 Behavior Tree · Agent World · Scheduler · Blackboard 는 쓰지 않는다 — ECS · 결정론 파이프라인 · 저장 형식이 엔진 쪽에 있다.
- 서버 (GenesyraServer) 도 Core 를 통해 Cognoryta 를 링크한다 — 그래픽 · 창 헤더가 없어 경계 규칙에 걸리지 않는다.
- **Linux · macOS**: Cognoryta 릴리스가 없어 잠금 파일에 두지 않는다 — `-D SBX_COGNORYTA_MODE=SOURCE`.
- 대안: (가) Cognoryta 기본 순서 (StateFirst) 를 그대로 — 동점 · 난수 순서가 달라 골든이 바뀐다. (나) 옛 루프를 `#else` 에 남기기 — 두 구현을
  같이 고쳐야 해 하지 않았다 (ADR-0292 ~ 0298 과 같은 판단). (다) Cognoryta Agent World 로 개체를 옮기기 — 상태가 ECS 밖으로 나가 세이브 ·
  해시 · 복제를 다시 설계해야 한다.
- 재검토: 행동 트리 · 효용 판단을 콘텐츠에 더할 때 (새 ADR — 그때 Cognoryta 의 그 모듈을 쓴다).
