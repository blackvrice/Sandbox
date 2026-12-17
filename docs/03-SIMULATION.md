# 03. 시뮬레이션

> **규범 문서.** 틱 파이프라인, 명령, Behavior, Rule, Pathfinding, Random을 정합니다.
> 결정론 규칙은 [04-DETERMINISM](04-DETERMINISM.md)이 이 문서보다 우선합니다.
> 상태: **1~7장, 9~10장이 Phase 3~5B에서 구현됨** (2026-10-05). v0.2 단계 17b GameRules · 17c Triggers · PlayerAction, v0.3
> 단계 16b Scripts · 17d Script callbacks (2장). 0장이 구현 범위와 문서와의 차이입니다 (2026-10-26).
> Stage 12~14(Combat·Resource·Production)와 경로 캐시·HPA* 는 `[계획]`.

---

## 0. 구현 상태 (Phase 3 · 4 · 5A · 5B · v0.2 · v0.3)

| 절                | 구현                                                                                                                                                                 | 파일                                                                     |
|-------------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------|--------------------------------------------------------------------------|
| 1 SimulationWorld | ✅ Registry · WorldGrid(Phase 4) · ContentDatabase 최소판(머티리얼) · SimulationClock · SystemScheduler · CommandQueue · SpatialIndex · RandomService · EventStream  | `core/simulation/SimulationWorld.{hpp,cpp}`                              |
| 2 파이프라인      | ✅ Stage 0, 2~11, 15~17 (Phase 5B), 17b · 17c (v0.2), 16b · 17d (v0.3 — 스크립트가 있을 때만). 12~14 는 enum 자리만                                                           | 같은 곳, `core/simulation/System.hpp`, `core/systems/DefaultSystems.cpp` |
| 2.2 System        | ✅ `ISystem{name, run}` + `SystemContext`(grid · catalog · saves · intents · paths 추가). `access()` (시스템 간 병렬) 는 `[계획]`                                          | `core/simulation/System.hpp`, `SystemScheduler.{hpp,cpp}`                |
| 3 Clock           | ✅ tick · paused · speed(0.25~8) · Step · editSequence. 페이싱은 호출자(서버 `--realtime`)                                                                           | `core/simulation/SimulationClock.hpp`                                    |
| 4 SimCommand      | ✅ Create/Delete/Move/Add/Remove/ChangeComponent, PaintTerrain(Phase 4), Pause/Resume/Step/SetSpeed. ChangeRule 등은 EditContent(12C), PlayerAction (v0.2 M3-T1 4장) | `core/command/*`                                                         |
| 4.1 검증          | ✅ 형식 · 대상 · 카탈로그 · 값(FieldMeta) · 보호 컴포넌트 · 월드 경계 (SimulationWorld), 순번 · 속도 제한 · 역할 권한 (network CommandValidator — Phase 9 · 12C). 명령 대상의 Interest 검사는 `[계획]` | `SimulationWorld::applyPayload`                                          |
| 9 Random          | ✅ `CounterRng`, `RandomService.stream(Purpose, saveId)`                                                                                                             | `core/random/*`                                                          |
| 10 Lifecycle      | ✅ Phase 5A — `core.lifetime`, `life.age`·`energy`·`health`·`growth`·`reproduce`, Died 이벤트, SpawnQueue                                                            | `core/systems/LifecycleSystem.*`                                         |
| 5·6 Behavior·Rule | ✅ Phase 5B — Sensor(6) · Behavior FSM(7) · Interaction(10) · ResolveIntents(11), Effect op 전부                                                                     | `core/systems/{Sensor,Behavior,Interaction}*`, `core/content/*`          |
| 7 Pathfinding     | ✅ Phase 5B — A*(8방향·코너 컷 금지·옥타일 — 탐색 루프는 Navoryta, ADR-0300) · PathGridSnapshot · Job 계약 T→T+1 · JobSystem(D5). 캐시·HPA* 는 `[계획]`                                               | `core/path/*`, `core/systems/PathSystems.cpp`, `foundation/job/*`        |
| (이동·충돌)       | ✅ Phase 5B — Movement 조향(core.movement · ai.path), Collision(16) 원-원 분리 + 통행 불가 타일                                                                      | `core/systems/{Movement,Collision}System.*`                              |
| (진단)            | `debug.random_walk` + RandomWalkSystem — Behavior 가 들어오기 전 파이프라인 전체를 움직이는 진단용                                                                   | `core/systems/RandomWalkSystem.*`                                        |
| (시나리오)        | `random_walk_1k`, `random_walk_10k`, `world_save_load`(Phase 4), `eco_lifecycle`(Phase 5A, eco 팩), `ScenarioRunner`(로드한 월드로 이어 돌리기 포함)                 | `core/scenarios/*`                                                       |
| (게임 진행)       | ✅ v0.2 M2-T2 — `game.session` 전이 GameRules(17b): 카운트다운 → Running → 끝 조건 → Finished, Lobby · Finished 는 편집 단계 (ADR-0045)                              | `core/game/GameRules.*`                                                  |

**문서 초안과 달라진 점 · 구현에서 정한 것**

```text
- 엔티티 정체성: persist.persistence{saveId} 와 net.identity{netId} 를 SimulationWorld 가 생성 직후에 붙인다.
    saveId·netId 는 1 부터 단조 증가, 재사용 없음. 명령 생성분은 그 명령 직후(결과에 netId 를 담아야 하므로),
    System ECB 생성분은 Stage 17 의 ECB 하나를 적용할 때마다. 사용자 명령으로는 둘을 붙이거나 바꿀 수 없다(PermissionDenied).
    netId → EntityId 는 unordered_map 조회 전용(순회 금지, 04 4.2). 파괴된 엔티티의 saveId 는 슬롯 장부로 찾는다.
- 명령 적용은 명령마다 원자적이다: 전부 검증한 뒤 적용한다. 대상 하나라도 없으면 아무것도 바뀌지 않는다.
  ChangeComponent 는 patch 의 키만 바꾸며(나머지 유지), 실패 시 changed 틱도 오르지 않는다.
- 컴포넌트 값은 JSON 으로 싣는다 (stableId + JSON). 와이어 포맷(비트스트림)은 Phase 9.
- CreateEntity = {position, components[], prefab(id, 선택)}. (Phase 5A) prefab 이 있으면 Prefab 컴포넌트에 명령의 값을
  **키 단위로** 덮어쓰고, core.tags(Prefab 태그)·core.prefab(id)·Opaque(render.* 등, version 1)를 붙인다.
  위치 우선순위: 명령의 core.transform.position > position > Prefab 값 (11 P4). core.transform 은 항상 붙는다.
- (Phase 5A) System 이 Prefab 으로 엔티티를 낳는 길은 ECB 가 아니라 SpawnQueue(SystemContext.spawns)다 — ECB 는 타입을
  알아야 하지만 Prefab 은 데이터라서. Stage 17 에서 ECB 다음에 (부모 saveId, 넣은 순서) 로 정렬해 적용하므로 dense 순회
  순서와 무관하게 새 saveId 가 정해진다 (D2). uniqueTile 요청은 같은 틱·같은 타일·같은 Prefab 의 두 번째를 버린다.
  (6.3 의 spawn op 도 5B 에서 이 길을 쓴다. 결정: [ADR-0014](adr/0014-content-model-spawnqueue-name-tables.md).)
- (Phase 5A) LifecycleSystem 은 죽음을 saveId 순으로 ECB 에 기록하고 Died{cause} 이벤트도 그 순서로 낸다. 같은 엔티티가
  여러 이유로 죽으면 굶주림 > 피해 > 노화 > 수명 순으로 하나. 이번 틱에 죽는 개체는 번식하지 않는다.
  번식 난수 = stream(Spawn, saveId). AdjacentEmptyTile 은 8 이웃 중 하나를 뽑아, 경계 안·moveCost > 0·0.45 안에 같은
  Prefab 이 없을 때만 낳는다 (Stage 4 색인 기준).
- (Phase 5A) life.* 를 추가했지만 기존 상태의 전이는 바뀌지 않았다 (기존 골든 불변 확인) → kSimVersion 은 2 그대로.
  죽음 기록 순서가 dense 순서에서 saveId 순서로 바뀐 것은 해시에 들어가지 않는 EntityId 슬롯 재사용에만 영향이 있다.
- 일시정지 중 tick() = 편집 단계: 틱 번호를 올리지 않고 "현재 틱 + 1" 몫의 명령만 적용한 뒤 공간 색인을 다시 만든다.
  편집 단계에서 적용된 명령마다 editSequence++.
- Pause/Resume/Step/Speed 는 다음 tick() 호출부터 효과가 있다 (이번 호출의 모드는 시작할 때 정한다).
  StepSimulation 은 일시정지 상태에서만 허용, 누적 상한 3600 틱.
- System 시간 측정은 ISystemProfiler 훅으로 주입한다 — Core 는 벽시계를 쓰지 않는다 (04 4.5).
- Stage 19(WorldHash)는 SimulationWorld::worldHash() 로 노출하고, 언제 부를지는 호출자(도구·서버·테스트)가 정한다.
- (Phase 4) 월드 경계: 엔티티는 항상 WorldGrid 경계 [min, max) 안에 있다. Create/Move/AddComponent·ChangeComponent(core.transform)
  의 결과가 밖이면 OutOfRange 로 거절하고, MovementSystem 은 적분 결과를 경계로 자른다 (지형 충돌은 Phase 5 Collision).
- (Phase 4) PaintTerrain{materialId, cells[] | center·shape(Square/Circle)·radius ≤ 31}: 머티리얼은 id 로 지정한다.
  cells 는 전부 경계 안이어야 하고(아니면 거절), 브러시는 경계로 잘린다. 타일 수 상한 4096. System 은 지형을 바꾸지 않는다.
- (Phase 4) 세이브 로더 전용 API: beginRestore · restoreEntity(saveId) · restoreOpaque · finishRestore (09 3.4).
  로드한 월드의 netId 는 saveId 순으로 1 부터 다시 매긴다 (세션 값). Opaque 컴포넌트는 엔티티가 파괴되면 함께 지워진다.
- (Phase 5B) Behavior (5장): 대상 참조 ai.behavior.target 은 saveId 다 (EntityId 가 아니라 — 세이브 왕복 뒤에도 같은 개체).
  SimulationWorld 가 saveId → EntityId 조회표(SaveIndex)를 정체성 장부와 함께 맞추고 SystemContext.saves 로 준다.
  "*" 에서 지금 상태 자신으로 가는 전이는 건너뛴다 (매 틱 다시 들어가 stateTime 이 0 이 되지 않게).
  seek 는 감지 질의의 가장 가까운 개체를 target 으로 정하고 그 위치를 이동 목표로 한다 — 보이지 않으면 target 을 놓고 멈춘다.
  flee 는 가장 가까운 위협의 반대 방향 distance 지점, wander 는 상태 진입 틱부터 interval 마다 반경 안의 통행 가능한 점.
  interact 는 이번 틱 action 번호를 남기고 멈춘다 (Stage 10 이 읽는다). 난수는 엔티티당 틱마다 Behavior 스트림 하나.
- (Phase 5B) 감지 (Stage 6): ai.sensor 에 태그 마스크가 없다. 로더가 그래프의 sensed · seek · flee 가 쓰는 TagExpr 를
  모아 질의 번호를 매기고(그래프당 최대 8), SensorSystem 이 질의마다 반경 안 일치 개수와 가장 가까운 개체(거리², 동점
  saveId)를 계산한다. 결과는 매 틱 다시 계산하는 틱 캐시라 저장·해시하지 않는다.
- (Phase 5B) Rule (6장): Stage 10 은 interact 한 엔티티마다 rulesForAction 순서(priority 내림, 정의 순)로 첫 번째로 맞는
  Rule 하나만 Intent 로 만든다. 조건은 Stage 10 에서 한 번만 본다. Stage 11 은 (target saveId, priority 내림, Rule 정의 순,
  source saveId) 로 정렬해 적용하고, 이미 destroy 된 source·target 의 Intent 는 건너뛴다. destroy 는 Died{Killed} 도 낸다.
  spawn 의 위치는 who 주변 ±0.5 (Interaction 스트림). tag.add/remove 는 core.tags 가 없으면 효과 없음.
  score.add (v0.2 M3-T2) 는 정렬된 순서로 세션의 game.score 에 — 세션이 Running 이 아니면 효과 없음 (ADR-0048).
- (Phase 5B) 경로 (7장): 문서의 ai.path_request + ai.path_follow 를 ai.path 하나로 합쳤다 (상태 None·Pending·Submitted·
  Following·Failed — 구조 변경 없이 상태만 바꾼다). 이동 목표가 1 이상 바뀌고 직선이 막혔을 때만 요청한다.
  제출 때 시작 위치를 ai.path.start 에 남기고, 세이브 시점에 Submitted 였던 요청은 로드가 끝날 때 같은 입력으로 다시
  제출한다 (다음 틱 명령 전 지형 → 같은 결과, D2). 경유점은 A* 타일 경로를 직선 검사로 줄인 최대 16 개.
  PathGridSnapshot 은 청크 블록 copy-on-write 대신 전체 배열 복사 (지형이 바뀐 틱에만, 512² 에서 256 KB).
- (Phase 5B) Movement (Stage 9): core.movement 가 있으면 목표(경유점 또는 goal)로 조향 — 목표 속도 min(maxSpeed, 남은 거리/dt),
  속도 변화 ≤ accel·dt. 없으면 Phase 3 그대로 core.velocity 적분 (debug.random_walk 의 결과는 바뀌지 않았다).
- (Phase 5B) Collision (Stage 16): 읽기 패스(겹침 깊이의 반씩, 같은 위치면 saveId 작은 쪽이 −x) → 쓰기 패스(합산 →
  통행 불가 타일 밖으로 → 경계). Jacobi 방식이라 순회 순서와 무관. 후보 반경에 "이번 틱 최대 속도 × dt × 2" 를 더한다.
- (Phase 5B) kSimVersion 2 → 3 (System 추가). 골든 3개 재기록, Clang 19 · GCC 13 같은 해시.
- (Phase 5C) life.reproduce 밀도 제한: crowdRadius 안에 같은 종(offspring Prefab)이 crowdMax 이상이면 낳지 않고 쿨다운을
  다시 건다 (Stage 4 색인 기준, 자신 제외). flee 는 목표가 통행 불가면 거리를 1·0.75·0.5·0.25 배로 줄여 고른다 (물 위 목표가
  A* 를 확장 상한까지 헤매게 했다 — ecosystem_10k 에서 경로 비용 4.5 → 0.08 ms/틱).
- (Phase 5C) 감지·충돌 읽기 패스는 Worker 와 나눈다 (SystemContext.jobs, parallelFor). 결과가 조각 수와 무관 (D5).
- (Phase 5C) 리플레이 기록: SimulationWorld::setCommandObserver — 수락된 명령의 페이로드를 엔티티 참조를 saveId 로 바꿔 넘긴다 (09 4장).
- (Phase 5C) kSimVersion 3 → 4. 골든 4개 (ecosystem_small 신규) 재기록.
- [Phase 10 주의] 편집 단계의 변경은 같은 틱 번호로 changed 틱이 찍힌다. 복제 baseline 은 tick 만으로는 이를
  구분하지 못한다 → (Phase 10A) SimulationWorld::changeStamp — tick() 마다 max(이전 + 1, 틱) 로 오르는 변경 순번을
  레지스트리 currentTick 으로 쓴다 (02 8장, ADR-0025). (tick, editSequence) 를 기준으로 쓰는 방법은 같은 틱에 움직인
  엔티티를 편집마다 다시 보내서 버렸다. 세이브 복원 시 순번 = 복원 틱.
```

---

## 1. SimulationWorld

```text
SimulationWorld
 ├─ Registry                (02-ECS)
 ├─ WorldGrid               Chunk + Terrain (05-WORLD)
 ├─ ContentDatabase&        Prefab / Rule / Behavior / TerrainMaterial — 불변, 여러 월드가 공유 가능
 ├─ SystemScheduler         고정 순서 Stage 목록
 ├─ CommandQueue            executeTick 정렬
 ├─ SimulationClock         tick, tickRate, speed, paused
 └─ Resources               SpatialIndex · IntentBuffer · EventStream · RandomService · PathfindingService
```

`SimulationWorld`는 스레드를 모릅니다. `tick()`을 부르는 쪽(ServerHost의 Simulation 스레드, 테스트, `sbx_sim_check`)이
페이싱을 책임집니다. 그래서 테스트는 벽시계 없이 원하는 만큼 빠르게 틱을 돌립니다.

```cpp
class SimulationWorld {
public:
    SimulationWorld(const ContentDatabase&, const WorldDesc&);
    void enqueue(SimCommand);            // 이미 검증·스탬프된 명령
    void tick();                         // 정확히 1틱
    Tick currentTick() const;
    std::uint64_t worldHash() const;     // 04-DETERMINISM 5장
    Registry& registry();                // 테스트·도구용. 틱 밖에서만
};
```

---

## 2. Tick Pipeline

| #  | Stage                    | 내용                                                                     | 쓰기 대상                           |
|----|--------------------------|--------------------------------------------------------------------------|-------------------------------------|
| 0  | BeginTick                | tick++, EventStream·IntentBuffer 초기화                                  | Clock                               |
| 1  | DrainNetworkCommands     | (ServerHost) inbox → CommandQueue. SimulationWorld 밖에서 수행           | CommandQueue                        |
| 2  | ApplyCommands            | `executeTick == tick` 명령을 (executeTick, issuer, sequence) 순으로 적용 | Registry, WorldGrid, ECB            |
| 3  | ApplyStructuralChanges①  | 명령이 만든 생성/파괴 반영                                               | Registry                            |
| 4  | UpdateSpatialIndex       | Transform 변경 엔티티 재색인, 생성/파괴 반영                             | SpatialIndex                        |
| 5  | CollectPathResults       | 직전 틱 요청 결과를 **요청 순서**로 적용                                 | PathFollow                          |
| 6  | SensorSystem             | 반경 질의 → `Sensor.detected` (saveId 오름차순, 최대 N)                  | Sensor                              |
| 7  | BehaviorSystem           | FSM 평가 → 상태 전이 (Cognoryta StateMachine — ADR-0299), 행동 결정(목표 위치/대상/상호작용) | Behavior, PathRequest, IntentBuffer |
| 8  | PathfindingRequestSystem | 새 요청 Job 제출 (틱당 예산)                                             | PathfindingService                  |
| 9  | MovementSystem           | 경로 추종 / 조향 / 적분                                                  | Transform, Velocity                 |
| 10 | InteractionSystem        | 사거리 안의 대상에 Rule 매칭 → Intent                                    | IntentBuffer                        |
| 11 | ResolveIntents           | 경쟁 해소 → Effect op 적용                                               | Health, Energy, … , ECB             |
| 12 | CombatSystem             | 쿨다운 진행                                                              | Combat                              |
| 13 | ResourceSystem           | 자원 재생                                                                | Resource, Inventory                 |
| 14 | ProductionSystem         | 생산 진행 → ECB.create                                                   | Production, ECB                     |
| 15 | LifecycleSystem          | Age·Energy·Growth·Reproduce·Lifetime → 사망/번식                         | ECB                                 |
| 16 | CollisionSystem          | 분리(separation), 지형 충돌 보정                                         | Transform                           |
| 16b | Scripts (v0.3 M4-T1)    | 스크립트 시스템 onTick — (팩 순서, 시스템 id), intervalTicks, 시스템이 있을 때만. 앞에서 월드 상태 개체를 챙긴다 (defineState 가 있을 때 — v0.10) | 스크립트 컴포넌트 (호출마다 바로 적용) |
| 17 | ApplyStructuralChanges②  | ECB 일괄 적용                                                            | Registry                            |
| 17b | GameRules (v0.2)        | game.session 전이 — 카운트다운 · 끝 조건 (세션이 있을 때만)              | game.session                        |
| 17c | Triggers (v0.2 M4-T2)   | 콘텐츠 Trigger — 세션이 Running 일 때만, 같은 틱 이어짐 · 예산           | 효과 (바로 적용)                    |
| 17d | Script callbacks (v0.3 M4-T2) | 스크립트 onStart · onEvent (구독 — 죽음 · 생성 · 영역 · 점수, 타이머 만기 — v0.10) · onStop — 그 틱의 일만 | 스크립트 컴포넌트 (호출마다 바로 적용) |
| 18 | ReplicationSystem        | (ServerHost) 클라이언트별 Delta 작성 — 읽기 전용                         | —                                   |
| 19 | WorldHash                | N틱마다(기본 30)                                                         | —                                   |
| 20 | EndTick                  | 메트릭, 리플레이 체크포인트, 오토세이브 스냅샷, 로그 정리                | —                                   |

`16b Scripts` (v0.3 M4-T1, [ADR-0062](adr/0062-script-systems-define-system-stage-16b-pack-id-order.md), `core/script/ScriptSystemAdapter`):
System 이 아니라 SimulationWorld 의 단계 — Native System (5 ~ 16) 이 끝난 뒤, 그 ECB 를 적용하기 (17) 전. 콘텐츠의 스크립트
시스템 (`export default defineSystem` — 19 17장) 을 (팩 로드 순서, 시스템 id) 차례로, 틱 번호 % intervalTicks == 0 인 틱에
onTick 한 번씩 부른다. 호출의 쓰기 (ctx.write) 는 그 호출이 끝나면 바로 적용되어 뒤 시스템 · 17b · 17c 가 같은 틱에 본다. 트랩이면
그 호출의 쓰기만 버리고 다음 시스템으로. System 이 도는 틱에만 (일시정지 · 세션 Lobby · Finished 의 편집 단계에는 없다). 시스템이
없는 콘텐츠에서는 아무것도 하지 않는다 → 골든 · kSimVersion 그대로. 저장할 스크립트 상태가 없다 (주기는 틱 번호로만).
구조 변경 (v0.5 M2-T3 — ctx.spawn · destroy · add · remove, 19 16.2) 은 호출마다 모아 월드 큐로 → 17 의 Native ECB · Prefab 생성
다음에 넣은 차례 (시스템 차례 · 호출 순) 로 적용 — 새 개체의 saveId · netId 가 그 차례. 17d 의 것은 17d 끝에 (그 생성 · 파괴
이벤트는 다음 틱의 콜백이 보지 않는다 — 이벤트는 틱 안에서만).

`17d Script callbacks` (v0.3 M4-T2, [ADR-0063](adr/0063-script-callbacks-start-stop-event-stage-17d-same-tick.md), `SimulationScripts.cpp`):
17c 다음 — 그 틱의 명령 · System · ECB · Prefab 생성 · 게임 규칙 · 트리거가 다 끝난 자리. System 이 도는 틱에만. 차례: ① onStart
(세션이 있으면 그 틱에 Running 이 됐을 때 — stateTick == 틱, 없으면 틱 1) ② onEvent (시스템 순서 → 구독 종류 death · spawn ·
areaEnter · score → 일어난 차례) ③ onStop (세션이 그 틱에 Finished 가 됐을 때). 이벤트는 그 틱 안에서만 알아낸다 — 앞 상태는
17c 와 같은 단계 0 스냅숏 (스크립트가 death · areaEnter · score 를 구독하면 세션 없는 월드에서도 뜬다): death = 그 틱의 Died
(위치 · 태그는 스냅숏), spawn = 그 틱의 EntitySpawned 중 살아 있는 것, areaEnter = 스냅숏에서 사각형 밖 → 지금 안 (saveId 순),
score = 칸마다 스냅숏 ≠ 지금. 예산 — 시스템마다 eventsPerTick, 틱 전체 4096 (넘으면 건너뜀). 콜백은 이벤트를 내지 않아 이어짐이
없다. 콜백이 없는 콘텐츠는 단계 · 스냅숏이 없다 → 골든 그대로.

타이머 (v0.10 RT-06-10, [ADR-0138](adr/0138-script-timers-entity-key-onevent.md)): 17d 는 script.timer 가 하나라도 있으면 콜백 없는
콘텐츠에서도 돈다. ① 다음에 만기 (dueTick ≤ 틱) 인 타이머를 (dueTick, saveId) 순으로 모으고, 콜백을 부르기 전에 엔진이 먼저 진행한다 —
한 번짜리는 개체를 지우고 (syncIdentityLogs), every 는 dueTick 이 틱을 넘을 때까지 period 를 더한다 (한 틱에 한 번만 알린다). ② 에서
시스템마다 그 시스템의 구독 이벤트 다음에 자기 타이머를 onEvent (kind Timer · key) 로 — 다른 시스템의 타이머는 오지 않는다. 그 콜백이
만든 · 지운 타이머는 17d 끝의 구조 변경 적용에서 (같은 틱의 만기는 없다 — ticks ≥ 1).

월드 상태 (v0.10 RT-06-10, [ADR-0139](adr/0139-script-world-state-define-state.md), `SimulationWorld::ensureScriptState`): 16b 의 스크립트
실행 바로 앞 — 카탈로그에 상태 컴포넌트 (defineState — ComponentFlags::WorldState) 가 있으면 상태 개체 (script.state — 월드에 하나) 를
찾거나 만들고, 빠진 상태 컴포넌트를 기본값으로 붙인다 (카탈로그 차례, 바뀌었으면 syncIdentityLogs). 그래서 그 틱의 onTick · onStart ·
onEvent 가 모두 값을 본다. 쓰기는 컴포넌트 쓰기와 같이 호출 끝에. defineState 가 없는 콘텐츠는 아무것도 하지 않는다 → 골든 그대로.

`17b GameRules` (v0.2 M2-T2, [ADR-0045](adr/0045-game-mode-content-session-in-simulation-player-actions.md)): System 이 아니라
SimulationWorld 의 단계 — 17 (ECB · Prefab 생성) 다음이라 이번 틱의 생성 · 파괴가 반영된 수로 끝 조건을 본다. 월드에 하나인
`game.session` (둘 이상이면 saveId 가 가장 작은 것)을 GameMode(콘텐츠 `modes/`)에 따라 바꾼다: Starting 경과 ≥ 카운트다운 →
Running, Running 에서 `end` 를 위에서부터 처음 맞는 규칙 → Finished (result · team · rule). 세션이 Lobby · Finished 이면 그
tick() 은 일시정지와 같은 **편집 단계**다 (틱 그대로, 명령만 — `clock.paused` 와 별개, 남은 Step 도 쓰지 않는다).
세션이 없는 월드에서는 아무것도 하지 않는다 → 기존 월드의 결과 · 골든 해시가 그대로 (kSimVersion 그대로 — 04 6장).
`game.session` 은 엔진이 관리한다: 사용자 명령 · Prefab 으로 붙이거나 바꿀 수 없다. 바꾸는 길은 게임 프로젝트를 열 때 ·
재시작 (Lobby 로 — `game::resetSession`)과 명령 GameControl (start = Lobby → Starting, abort = → Finished) 뿐이다 (M2-T3,
[ADR-0046](adr/0046-game-control-command-restart-reopens-entry-world.md)).

`17c Triggers` (v0.2 M4-T2, [ADR-0051](adr/0051-trigger-execution-stage-17c-same-tick-cascade-budget.md), `SimulationTriggers.cpp`):
세션이 Running 일 때만. 앞 상태는 단계 0 (명령 전) 의 스냅숏 — 점수 칸, area_enter · death 트리거가 있으면 개체 saveId · 위치 ·
태그. 처음 목록 (트리거 정의 순서: game_start · tick · timer · score 가장자리 · area_enter 밖→안 (saveId 순) · 이번 틱 Died) 을
FIFO 로 실행하고, 효과가 낸 이벤트 (destroy → death · spawn → area_enter · score.add → score) 는 같은 틱에 목록 끝으로. 예산:
트리거마다 perTick, 틱 전체 1024 실행 · 65536 줄 — 넘으면 건너뛴다 (`lastTriggerStats().cut`). game.end 면 남은 실행은 없다.
효과는 PlayerAction 과 같은 `applyEffectNow` (바로 적용). 난수 Purpose::Trigger. 세션 없는 월드 · 골든은 그대로.
점수 `game.score` (v0.2 M3-T2, [ADR-0048](adr/0048-game-score-team-tags-spawn-points.md)) 는 같은 엔티티에 붙고 같은 규칙으로
엔진이 관리한다 — 시작 · resetSession 이 0 으로, 효과 score.add (Stage 11 · PlayerAction) 가 Running 동안 더한다. 끝 조건
`score` 는 17b 가 같은 틱의 효과 뒤에 본다.

### 2.1 순서 결정의 이유

```text
- 구조 변경 지점이 둘(3, 17): 명령으로 만든 엔티티가 **같은 틱**의 Sensor/Behavior 에 보이게.
  에디터에서 놓은 토끼가 한 틱 늦게 반응하면 사용자에게 버그로 보인다.
- CollectPathResults(5)가 Movement(9) 앞: 결과가 이번 틱 이동에 바로 쓰인다.
- Interaction(10) 과 Resolve(11) 분리: 순회 순서 편향 제거 (02-ECS E1).
- Collision(16)이 Lifecycle(15) 뒤: 죽을 엔티티를 밀어내는 계산을 아끼려는 것이 아니라
  (어차피 ECB 라 아직 살아 있다) Movement 결과를 한 번에 보정하기 위해서다.
```

**이 순서 자체가 규약입니다.** System을 추가·이동·삭제하면 `kSimVersion`을 올리고 골든 해시를 갱신합니다.

### 2.2 System 인터페이스

```cpp
struct SystemContext {   // 구현 (Phase 5B): core/simulation/System.hpp
    Registry& reg; EntityCommandBuffer& ecb; const SpatialIndex& spatial; const WorldGrid& grid;
    const RandomService& random; EventStream& events; SpawnQueue& spawns; const ContentDatabase& content;
    const ComponentCatalog& catalog; const SaveIndex& saves; IntentBuffer& intents; PathfindingService& paths;
    Tick tick; float dt;                                      // dt == kFixedDt 항상
};
class ISystem {
public:
    virtual ~ISystem() = default;
    virtual std::string_view name() const = 0;               // 메트릭·로그
    virtual AccessSet access() const = 0;                     // Read/Write 컴포넌트·리소스 (Phase 15 병렬화용)
    virtual void run(SystemContext&) = 0;
};
```

System은 다른 System을 직접 호출하지 않습니다. 소통은 컴포넌트, IntentBuffer, EventStream으로만 합니다.

v0.12 RT-06-11 구현 ([ADR-0161](adr/0161-system-access-set-debug-check-engine-profile.md)): `ISystem::access()` →
`ecs::AccessSet` (기본 = 선언 없음). 기본 파이프라인의 여덟이 읽기 · 쓰기 컴포넌트를 선언하고 (Interaction · ResolveIntents 는 Rule
리플렉션이라 선언 없음), SystemScheduler 가 실행 동안 Registry 에 걸어 Debug 에서 선언 밖 접근을 단언한다 (Release 검사 없음).

---

### 2.x Runtime v2 의 단계 추가 [계획]

- 8b server onPrePhysics (Path 제출 8 뒤 · Movement 9 앞) — ✅ v0.11 RT-06-2 (ADR-0148): SystemScheduler::run 의 훅 (Movement 이상의
  첫 System 앞), onPrePhysics 가 있는 시스템이 없으면 단계가 없다 (골든 그대로). 읽기 · 난수 · 로그 · 물리 명령 (✅ RT-06-3 —
  8b 끝 · Movement 앞에 (saveId, 넣은 차례) 로 적용, 틱 안에서 비운다 — ADR-0149).
- 16a 물리 이벤트 (Collision 16 뒤 — 겹침 쌍 Enter · Exit → GameEvent) — ✅ v0.11 RT-06-5 (ADR-0151): Collision 이 밀기 전 겹침 쌍을
  모으고 (SystemContext::contacts), 16a 가 지난 쌍 (양쪽 개체의 core.contacts — 세이브 · 해시) 과 비교해 바뀐 쌍을 17d 로. 구독이 없으면
  쌍도 단계도 상태도 없다 (골든 그대로).
- 16b onTick 은 옮기지 않는다 (이미 물리 뒤 — 별도 onPostPhysics 없음). 17d 의 onEvent 종류에 action (v0.5 M2-T5 (2) ✅) · signal (M2-T5 (3) ✅),
  timer · collision · trigger (v0.6), response · socket (v0.8) 이 더해진다.
- 상세: [22-RUNTIME-V2](22-RUNTIME-V2.md) 3 · 5장, [ADR-0086](adr/0086-runtime-architecture-v2.md).

## 3. SimulationClock

```cpp
namespace sbx::sim {
inline constexpr std::uint32_t kTickRate = 30;
inline constexpr float         kFixedDt  = 1.0f / kTickRate;   // 영원히 상수
using Tick = std::uint64_t;
}
```

| 항목     | 규칙                                                                                                                     |
|----------|--------------------------------------------------------------------------------------------------------------------------|
| dt       | 모든 System에 `kFixedDt`. 측정된 시간을 시뮬레이션에 넣지 않는다                                                         |
| 페이싱   | ServerHost가 `steady_clock` + `sleep_until`로 드리프트 보정                                                              |
| 속도     | 0.25x~8x. **틱 간격만** 바꾼다. dt 불변                                                                                  |
| 밀림     | 최대 3틱 catch-up 연속 실행. 그 이상이면 기준점 재설정 + `overrun` 메트릭 + 로그. 조용히 틱을 버리지 않는다              |
| 일시정지 | `PauseSimulation` 명령. 일시정지 중에도 명령 적용(Stage 2~3)과 복제는 계속 — 편집이 보여야 하므로. System(4~16)만 멈춘다 |
| Step     | `StepSimulation{n}` 명령: 일시정지 상태에서 n틱 진행                                                                     |

일시정지 중 명령 적용이 틱 카운터를 올리는가? → **올리지 않습니다.** "편집 틱"은 별도 카운터 `editSequence`로
리플레이 순서를 보존합니다 ([09](09-SERIALIZATION.md) 4장).

---

## 4. SimCommand

```cpp
struct CommandHeader {
    Tick          executeTick;   // 서버가 스탬프 = 수신 후 다음 틱
    ClientId      issuer;        // 0 = server/system
    std::uint32_t sequence;      // issuer 별 단조 증가
};

using CommandPayload = std::variant<
    // 편집
    CreateEntity,      // {prefabId, position, overrides(json bytes)}
    DeleteEntity,      // {netIds[]}
    MoveEntity,        // {netIds[], delta | absolute}
    AddComponent,      // {netId, stableId, bytes}
    RemoveComponent,   // {netId, stableId}
    ChangeComponent,   // {netId, stableId, fieldPath, bytes}
    PaintTerrain,      // {materialId, brush, cells[] | rect}
    ChangeRule,        // {ruleId, ruleJson}   (월드 오버레이)
    ChangeBehavior,    // {behaviorId, graphJson}
    CreatePrefab,      // {prefabId, prefabJson | fromEntity netId}
    // 실행 제어
    SetSimulationSpeed, PauseSimulation, ResumeSimulation, StepSimulation,
    // 게임 진행 (v0.2 M2-T3 — 구현: GameControl{start | abort} → game.session, ADR-0046)
    GameControl,
    // 플레이어 행동 (콘텐츠 정의)
    PlayerAction,      // 구현 (v0.2 M3-T1): {action, position} — 대상은 시뮬레이션이 고른다, args 는 [계획]
    PlayerSignal,      // 구현 (v0.5 M2-T5 (3)): {name, value} — 선언 · 범위 · perTick 확인, 월드는 바뀌지 않고 17d 의 onEvent "signal"
    PlayerJoin,        // 구현 (v0.5 M2-T5 (4a)): 서버만 — 플레이어 표 (SimulationWorld::players — ECS 밖) 에 넣거나 바꾼다 (ADR-0093)
    PlayerLeave        // 구현 (v0.5 M2-T5 (4a)): 서버만 — 표에서 뺀다. 둘 다 와이어 형식 없음, 리플레이 op player.join · player.leave
>;
struct SimCommand { CommandHeader header; CommandPayload payload; };
```

| 규칙 | 내용                                                                                          |
|------|-----------------------------------------------------------------------------------------------|
| M1   | 값 타입 variant. 할당·가상 함수 없음                                                          |
| M2   | 엔티티 참조는 `NetEntityId` (클라는 서버 EntityId를 모름)                                     |
| M3   | 선택·카메라·UI 상태는 명령이 아니다 (클라 로컬)                                               |
| M4   | 클라가 보낸 `executeTick`은 무시. 서버가 정한다                                               |
| M5   | 적용 순서 = (executeTick, issuer, sequence). 도착 순서 아님                                   |
| M6   | 적용 실패(대상 소멸 등)는 조용히 무시하지 않고 `CommandResult{Rejected, reason}`을 issuer에게 |
| M7   | 서버가 **실제로 적용한** 명령만 리플레이에 기록                                               |

Phase 12C 구현 (ADR-0030): `ChangeRule` · `ChangeBehavior` · `CreatePrefab` 대신 `EditContent{kind: prefab | rule | behavior, id,
value: 팩 파일과 같은 JSON | null}` 하나 — 월드 오버레이 항목을 바꾸거나 더하거나 (null) 뺀다. 적용 = 콘텐츠를 팩 원본 + 오버레이로
다시 만들어 (검증 실패면 거절) 바꿔 끼운다 — Stage 2 에서만, 그 틱의 System 은 새 콘텐츠를 본다. BehaviorGraph 를 바꾸면 그
그래프를 쓰는 개체의 ai.behavior.state 를 상태 id 로 옮긴다 (없어진 상태 = 처음부터).
v0.12 ST-06-5 (ADR-0158): `EditContent.propagate` (기본 false — 지금 명령 · 골든 그대로, kSimVersion 그대로) 면 Prefab 을 바꾼 같은
명령 안에서 정의가 바뀐 Prefab (변형 포함) 의 개체에 saveId 차례로 전한다 — 개체 값 = 옛 Prefab 값인 필드만 (core/content/PrefabDiff
followPatch, patchJson 원자적 — 틀리면 그 컴포넌트만 그대로).
v0.2 M3-T1 구현 (ADR-0047): `PlayerAction{action, position}` — 콘텐츠 PlayerAction(11 6장)의 대상을 위치에서 고르고 (range ·
태그 · 조건 · 가까운 순 maxTargets) 효과를 Stage 2 에서 바로 적용한다 (destroy 는 바로 구조 변경, spawn 난수 =
Purpose::PlayerAction). 대상이 없거나 게임 세션이 Running 이 아니면 거절. 역할 player 부터 (4.1).
v0.5 M2-T5 (4b): spawn 효과에 "owner": true 면 만든 개체에 game.owner = 명령 issuer (서버 issuer 는 주인 없음 — ADR-0094).
v0.5 M2-T5 (3): `PlayerSignal{name, value}` — 콘텐츠 signals.json (11 6.1장) 에 선언된 이름 · 값 범위 · 그 틱의 (issuer, 이름) 마다
perTick 개까지 (셈은 단계 0 에서 비운다 — 틱을 넘는 상태 없음). 게임 세션이 Running 이 아니면 거절. 받아들이면 월드는 그대로,
스크립트 구독이 있으면 같은 틱 17d 에 onEvent "signal".
v0.2 M3-T2 (ADR-0048): `GameControl{start}` 를 적용하면 (Lobby → Starting, 점수 0) 이어서 `game.spawn_point` 를 saveId 순으로,
지점마다 prefab 을 count 개 위치 ±radius 안에 만든다 (난수 Purpose::GameStart · 키 = 지점 saveId, 없는 prefab 은 건너뜀,
한 번에 4096 개까지). 만든 개체는 명령 결과의 created.

### 4.1 검증 (CommandValidator, Stage 1 이전)

구현 (Phase 9, ADR-0024): 1 · 2 · 6 은 서버 Net IO 의 `network/server/CommandValidator` (순번 · 속도 제한 · 권한 — 월드를 보지 않는다),
3 · 4 · 5 는 SimulationWorld 가 적용하면서 (거절도 `CommandResult`). 대상의 Interest 검사는 `[계획]` (Phase 11 은 복제 쪽만).

```text
1. 형식: 크기·필드 범위·문자열 길이·배열 길이 상한 (DeleteEntity 최대 4096 등)
2. 권한: 10-EDITOR 7장 표
3. 대상: NetEntityId 가 존재·관련(Interest) 하는가
4. 콘텐츠: prefabId/stableId/ruleId 가 ContentDatabase 에 있는가, fieldPath 가 리플렉션에 있는가
5. 값: FieldMeta 범위 안인가
6. 속도 제한: 클라이언트당 초당 명령 수 상한 (기본 120), 초과 시 거절
```

---

## 5. Behavior

### 5.1 BehaviorGraph (FSM)

```text
BehaviorGraph = { id, initial, states[], transitions[] }
state       = { id, onEnter[], onTick[], onExit[] }        ← 행동 노드 목록
transition  = { from("*" 허용), to, condition, priority }  ← 같은 틱에 하나만 (priority 높은 것, 동점은 정의 순서)
```

평가 (Stage 7, 엔티티마다):

```text
1. 현재 상태의 transitions + from="*" transitions 를 priority 내림차순으로 검사 → 첫 참이면 전이
2. 전이 시 onExit → onEnter, Behavior.enteredTick = tick
3. onTick 행동 실행 → 결과는 컴포넌트(PathRequest, Behavior.target) 또는 Intent 로만
(15A) 엔티티마다 독립이라 Worker 와 나눠 평가한다 — 자기 Behavior · Movement · Path 만 쓰고 남의 Transform 만 읽는다
      (04 7장의 Worker 쓰기 조건, ADR-0038). Intent · 이벤트를 쓰는 행동이 생기면 이 병렬을 다시 나눠야 한다
```

### 5.2 노드 어휘 (초기)

| 종류      | 노드                                                 | 의미                                             |
|-----------|------------------------------------------------------|--------------------------------------------------|
| Condition | `energyBelow(x)`, `energyAbove(x)`, `healthBelow(x)` | 컴포넌트 필드 비교                               |
|           | `sensed(tagExpr)`                                    | Sensor.detected에 태그 일치 엔티티 존재          |
|           | `targetValid`, `targetInRange(r)`                    | Behavior.target 상태                             |
|           | `stateTime(>=, ticks)`                               | 상태 진입 후 경과                                |
|           | `random(p)`                                          | RandomService 스트림 `behavior`                  |
|           | `and/or/not`                                         | 조합                                             |
| Action    | `seek(tagExpr, strategy=nearest)`                    | 대상 선택 → target 설정 → PathRequest            |
|           | `flee(tagExpr, distance)`                            | 반대 방향 목표                                   |
|           | `wander(radius, interval)`                           | 무작위 목표                                      |
|           | `interact(action)`                                   | target에 대한 Intent 생성 (Rule 매칭은 Stage 10) |
|           | `idle`                                               | 정지                                             |
|           | `setBlackboard(slot, value)`                         | 소수 슬롯 기록                                   |

노드는 C++에 등록된 유한 집합이고, 그래프는 데이터입니다. JSON 스키마: [11-CONTENT-SCHEMA](11-CONTENT-SCHEMA.md) 4장.

후속: Behavior Tree(같은 어휘 재사용) → Visual Behavior Editor(그래프 JSON 직접 편집).

---

## 6. Rule System

### 6.1 모델

```text
Rule = { id, action, source(TagMatch), target(TagMatch), range, conditions[], effects[], priority }
```

### 6.2 실행

```text
Stage 10 InteractionSystem:
  for e with Behavior.pendingAction (interact(action)) and valid target t:
      candidates = RuleIndex[(action, e.tags)]          ← (action, sourceTag) 로 미리 색인
      rule = 첫 번째로 (target tags 일치 ∧ distance ≤ range ∧ conditions 참) 인 것 (priority 내림, 정의 순)
      if rule: IntentBuffer.push({rule, source=e, target=t})

Stage 11 ResolveIntents:
  Intent 를 (target saveId, rule.priority 내림, source saveId) 로 정렬
  배타 Rule(effect 에 destroy(target) 또는 exclusive=true)은 target 당 첫 번째만 승리
  승리한 Intent 의 effects 를 순서대로 적용 → EventStream.InteractionApplied
```

### 6.3 Effect op (초기)

| op                       | 인자                          | 효과                                                     |
|--------------------------|-------------------------------|----------------------------------------------------------|
| `field.add`              | who, component.field, value   | 리플렉션 경로로 숫자 필드 가산 (FieldMeta 범위로 클램프) |
| `field.set`              | who, component.field, value   | 대입                                                     |
| `destroy`                | who                           | ECB.destroy                                              |
| `spawn`                  | prefab, at(who/offset), count | ECB.create                                               |
| `tag.add` / `tag.remove` | who, tag                      | TagSet 수정                                              |
| `event`                  | name, payload                 | EventStream.Custom (오디오·이펙트용)                     |
| `score.add`              | value, team?, who             | game.score 칸에 더함 (Running 만 — v0.2 M3-T2)           |

### 6.4 표현력 확장 기준

Rule op + FSM으로 표현할 수 없는 콘텐츠 요구는 op · Native Feature 를 추가하는 것으로 대응합니다 (v0.2 Game Creator 까지).
스크립트 언어는 v0.3 GenesyraScript — TypeScript 문법 부분집합 → 자체 바이트코드 VM 으로 정했습니다 ([ADR-0039](adr/0039-platform-scope-version-line-after-phase-15.md),
Lua · WASM 은 후보에서 뺌). 그 전까지 이 장의 원칙(새 표현력은 데이터 + Native op)은 그대로입니다.
v0.3 진입 결정: 언어 부분집합 · 숫자 · 메모리 · 트랩은 [ADR-0056](adr/0056-sandboxscript-language-subset-own-compiler-no-gc.md),
Host API (단일 정의 표 · 호출 단위 버퍼 · saveId 순 질의) 는 [ADR-0057](adr/0057-host-api-single-definition-cpp-table-sdk-generated.md).
스크립트 시스템은 단계 16b (onTick) · 17d (onStart · onEvent · onStop) 에서 돈다 (2장, ADR-0062 · 0063) — 스크립트 없는 월드는
그대로 (골든 · kSimVersion).

Visual Trigger (v0.2 M4, [ADR-0050](adr/0050-visual-trigger-schema-tree-graph-flat-program.md)) 와 Rule 의 관계: Rule 은 개체 둘
(source · target) 의 interact 에 묶인 규칙이고, Trigger 는 월드 수준 이벤트 (시작 · 틱 · 타이머 · 영역 진입 · 점수 · 죽음) 에서
시작하는 규칙이다. 효과는 같은 op (6.3 + game.end) 를 같은 실행기로 쓴다. M4-T1 은 스키마 · 검사 · 실행 표현 (11 10장),
M4-T2 는 실행 — 단계 17c (2장, ADR-0051).

---

## 7. Pathfinding

### 7.1 Job 계약 (결정론의 핵심)

```text
tick T   Stage 8: PathRequest 를 가진 엔티티를 saveId 오름차순으로 최대 B 개(기본 64) 제출.
                  각 Job 은 (start, goal, 옵션, PathGridSnapshot 참조) 를 값으로 캡처한다.
tick T+1 Stage 5: T 에 제출한 Job 전부의 완료를 **기다린 뒤** 제출 순서로 결과 적용.
                  결과 적용 틱이 Job 완료 타이밍과 무관 → 결정론.
                  예산 초과 요청은 다음 틱으로 (순서 유지).
```

### 7.2 PathGridSnapshot

```text
- 지형 이동 비용 + 정적 장애물. 청크 terrainRevision 이 바뀐 청크만 복사 갱신 (copy-on-write 청크 블록).
- 동적 장애물(다른 엔티티)은 A* 에 넣지 않는다. 지역 회피(Movement/Collision)가 처리한다.
  (RTS 에서 동적 점유 질의가 A* 비용을 지배했던 교훈)
- Worker 는 이 스냅샷만 읽는다. SimulationWorld 를 보지 않는다 (01 T3).
```

### 7.3 알고리즘

```text
초기   격자 A*, 8방향, 코너 컷 방지, 옥타일 휴리스틱, 이동 비용 = TerrainMaterial.moveCost
       open set 은 (f, h, 삽입 순번) 으로 전순서 → 동점 처리 결정적
       탐색 루프는 Navoryta searchPath (TieBreak::InsertionOrder — ADR-0300). 도메인 (이웃 순서 · 비용 · 휴리스틱) 은 Pathfinder.cpp
캐시   (start, goal, 옵션, 관련 청크 revision 해시) 키, LRU. 키에 포인터 주소를 쓰지 않는다
후속   HPA*: 청크 = 클러스터, 경계 portal 그래프 (10k 이상에서 장거리 요청 비용이 문제일 때)
       그룹 경로 공유: 같은 틱·같은 목적지 요청 묶기
```

---

## 8. 데이터 흐름

```text
SimCommand ─▶ [2 Apply] ─ECB─▶ [3 Structural①] ─▶ Registry
                                                  │
[4 Spatial] ── SpatialIndex ──▶ [6 Sensor] ──▶ [7 Behavior] ─┬─▶ PathRequest ─▶ [8 Submit] ─▶ Worker
                                                             │                                  │
[5 CollectPath] ◀────────────── PathResult (T-1 제출분) ◀───────────────────────────────────────┘
     │                                                       │
     ▼                                                       ▼
[9 Movement] ──▶ Transform ──▶ [10 Interaction] ── IntentBuffer ──▶ [11 Resolve] ──▶ 필드 변경 / ECB
                                                                                         │
     [12 Combat] [13 Resource] [14 Production] [15 Lifecycle] [16 Collision] ◀───────────┘
                                         │
                              [16b Scripts]   ─▶ 스크립트 컴포넌트 (시스템이 있을 때만, 팩 순서 · id)
                                         │
                              [17 Structural②] ─▶ Registry, destroyedLog, EventStream
                                         │
                              [17b GameRules] ─▶ game.session (있을 때만)
                              [17c Triggers]  ─▶ 효과 (Running 일 때만, 같은 틱 이어짐 · 예산)
                              [17d Script callbacks] ─▶ 스크립트 컴포넌트 (onStart · onEvent · onStop — 그 틱의 일)
                                         │
                 [18 Replication]   [19 WorldHash]   [20 EndTick: Replay·Autosave·Metrics]
```

---

## 9. Random

```text
RandomService::stream(Purpose, saveId) → CounterRng
  seed = hash64(worldSeed, tick, purpose, saveId)
  CounterRng = SplitMix64 기반 counter 생성기 (상태 = seed + 호출 카운터)
```

| 규칙                                                           | 이유                                            |
|----------------------------------------------------------------|-------------------------------------------------|
| 전역 RNG 상태 없음                                             | 세이브·리플레이가 RNG 상태를 저장할 필요가 없다 |
| 키에 EntityId 대신 saveId                                      | 로드 후 EntityId가 달라져도 같은 수열           |
| Purpose는 enum 상수 (`Wander`, `Spread`, `Behavior`, `Spawn`…) | 같은 엔티티의 다른 용도가 수열을 공유하지 않게  |
| Purpose::Script (10, v0.5 M2-T4) 의 키 = fnv1a64(시스템 id) | 스크립트 ctx.random — 시스템마다 흐름, 한 틱의 호출들이 이어 쓴다 (ScriptHost) |
| `std::rand`, `std::random_device`, `<random>` 분포 금지        | 분포 구현이 표준 라이브러리마다 다름            |
| 정수→실수 변환은 엔진 함수 `toUnitFloat(u64)` 하나만           |                                                 |

---

## 10. Lifecycle (Ecosystem 기준 동작)

| 컴포넌트         | 매 틱                        | 결과                                                                         |
|------------------|------------------------------|------------------------------------------------------------------------------|
| `life.energy`    | value −= drainPerSecond × dt | 0 이하 → destroy (`Died{cause=starvation}`)                                  |
| `life.age`       | ageTicks++                   | ≥ maxAgeTicks → destroy (`old_age`)                                          |
| `life.health`    | —                            | 0 이하 → destroy (`killed`)                                                  |
| `life.growth`    | progress += rate × dt        | 1.0 도달 → stage++                                                           |
| `life.reproduce` | cooldownLeft 감소            | 조건(energy ≥ minEnergy, cooldown 0) 충족 시 energy −= cost, offspring spawn |
| `core.lifetime`  | —                            | tick ≥ expireTick → destroy                                                  |

Grass의 Spread는 Reproduce + `spawn.at = randomAdjacentEmptyCell` 옵션으로 표현합니다 (새 System 없음).

---

## 11. System 추가 절차

```text
1. core/systems/<Name>System.{hpp,cpp}, ISystem 구현, access() 선언
2. 파이프라인 표(2장)에 Stage 와 이유를 추가 — 문서 먼저
3. 새 상태는 컴포넌트로, Flags(Persistent/Hashed) 지정 → 해시·세이브 자동 포함
4. kSimVersion++ , 골든 해시 갱신, 커밋 메시지에 명시
5. 단위 테스트 + 헤드리스 시나리오 테스트
```
