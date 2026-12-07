# 04. 결정론 규약

> **이 문서는 시뮬레이션 코드를 건드리는 모든 작업의 전제입니다.**
> 다른 문서와 충돌하면 이 문서가 이깁니다. 결정 근거: [ADR-0004](adr/0004-determinism-scope.md), [ADR-0012](adr/0012-golden-hash-per-toolchain.md).
> 구현 상태 (Phase 5C, 2026-10-06): WorldHash(5장, 지형 포함), simVersion(6장, 현재 4), `sbx_sim_check` 의
> D1(`--repeat`)·D2(`--save-at`)·D3(`--replay-roundtrip`, 5C)·D4(`--golden`)·D5(`--threads`, 5B) 와 5.3 진단이 구현됨. D6 (접속 수 ·
> Interest 가 결과를 바꾸지 않는다) 은 `[계획]` — 지금의 복제 수렴 시험 (net_convergence) 은 서버 상태 = 클라이언트 복제본만 본다.
> 뒤 버전 (2026-10-26): v0.2 의 17b · 17c, v0.3 의 스크립트 VM (16b · 17d — 연료로 끊는 예산, 19) 도 이 문서를 따른다 — 모두
> 해당 기능이 없는 월드에서 아무것도 하지 않아 simVersion 4 · 골든 그대로 (6장 이력).

---

## 1. 왜, 그리고 어디까지

이 프로젝트는 서버 권한 구조입니다. 클라이언트는 결과를 받을 뿐 계산하지 않으므로
**멀티플레이를 위해 결정론이 필요하지는 않습니다.** 결정론은 다음 네 가지를 위해 유지합니다.

```text
Replay          세이브 + 기록한 명령 → 같은 경기
Save/Load 검증   복원 후 이어서 돌리면 저장 안 한 것과 같아야 한다
버그 재현        "이 리플레이 3만 틱에서 늑대가 멈춘다"가 재현 가능해야 한다
회귀 테스트      리팩터링이 동작을 바꾸지 않았다는 증명 (골든 해시)
```

### 범위

```text
보장    같은 바이너리 + 같은 콘텐츠 + 같은 시작 세이브 + 같은 명령 로그 → 같은 WorldHash
        (스레드 수, 실행 속도, 렌더 여부, 접속 클라이언트 수와 무관)
비보장  다른 컴파일러 / OS / CPU / 빌드 설정 사이의 bit 동일성
```

결정론이 깨지면 크래시가 아니라 "가끔 리플레이가 이상하다"로 **조용히** 나타납니다.
그래서 규약 위반은 컴파일 에러처럼 취급합니다.

---

## 2. 불변식

| #  | 불변식                                                       | 자동 검사                |
|----|--------------------------------------------------------------|--------------------------|
| D1 | 같은 시작 + 같은 명령 → 같은 최종 WorldHash (실행 간 재현성) | `sbx_sim_check --repeat` |
| D2 | Save → Load → N틱 = 저장 안 했을 때 N틱과 같은 해시          | `--save-at`              |
| D3 | 리플레이 재생 중 해시 divergence 0                           | `--replay-roundtrip`     |
| D4 | 리팩터링 커밋은 골든 해시와 같은 해시                        | `--golden`               |
| D5 | Worker 스레드 수(0, 1, N)가 결과를 바꾸지 않는다             | `--threads 0,1,8` 비교   |
| D6 | 서버에 붙은 클라이언트 수·Interest가 결과를 바꾸지 않는다    | 네트워크 통합 테스트     |

---

## 3. 고정 틱

```text
dt 는 항상 sim::kFixedDt (1/30). 측정된 벽시계 델타를 시뮬레이션에 넣지 않는다.
게임 속도는 틱 간격만 바꾼다.
렌더 보간 결과는 시뮬레이션으로 되돌아가지 않는다 (클라이언트에만 존재).
```

---

## 4. 금지 목록

### 4.1 난수

```text
금지  rand(), std::random_device, 시간 기반 시드, <random> 의 분포 객체(구현마다 다름)
허용  RandomService (03-SIMULATION 9장) — counter-based, (worldSeed, tick, purpose, saveId) 키
```

### 4.2 해시 컨테이너 순회

```text
금지  unordered_map/set 을 순회하며 시뮬레이션 상태를 바꾸거나 순서 의존 결과를 만드는 것
허용  조회 전용. 순회가 필요하면 키를 vector 로 뽑아 정렬 후 순회
```

### 4.3 정렬

```text
금지  동점이 생기는 비교자로 std::sort
허용  std::stable_sort, 또는 비교자 마지막에 saveId 를 넣어 전순서
```

### 4.4 포인터·주소

```text
금지  포인터 값으로 정렬·비교·해싱·캐시 키 (RTS PathManager 의 gridId 포인터 키 같은 것)
```

### 4.5 시간·환경·스레드

```text
금지  시뮬레이션 안에서 std::chrono, time(), 프레임 카운터
금지  스레드 완료 순서에 따라 결과를 적용 (Job 결과는 제출 순서로)
금지  환경 변수, 로케일(std::locale 에 따른 파싱), 디렉터리 나열 순서
      → 콘텐츠 파일은 항상 경로 문자열 정렬 후 로드
금지  병렬 부동소수 리덕션(합계·평균)을 스레드별 부분합으로 — 결합 순서가 바뀐다
```

### 4.6 부동소수

이 프로젝트는 시뮬레이션에 `float`을 씁니다 (RTS의 Fixed 16.16을 쓰지 않음, ADR-0004).
같은 바이너리 안에서 재현되도록 다음을 지킵니다.

```text
빌드 플래그   MSVC  /fp:precise   (/fp:fast 금지)
              Clang/GCC  -ffp-contract=off  -fno-fast-math
              → CMake 의 sbx_simulation_flags() 인터페이스 타깃이 Core 에 강제한다 (GenesyraScript 에도 — v0.3, 19 7장)
코드          시뮬레이션에서 수동 SIMD intrinsic 금지 (Phase 15 에서 결정론 테스트와 함께만)
              std::sin/cos/sqrt/pow 사용 허용 (같은 바이너리 = 같은 libm)
              double 과 float 혼합 연산은 명시적 캐스트로 (암묵 승격 순서 차이 방지)
해시          float 은 정수화해서 먹인다 (5장 H1)
```

---

## 5. WorldHash

### 5.1 정의

```text
알고리즘   FNV-1a 64 (RTS 계승). 교체 시 kSimVersion++.
입력 순서  1. 머리: 태그 "SBXWH", kSimVersion, tick, worldSeed, paused
           2. 엔티티 수 (persist.persistence 를 가진 엔티티)
           3. 엔티티 (saveId 오름차순):
                saveId
                Hashed 플래그 컴포넌트를 stableId 오름차순으로: stableId, version, reflect(HashVisitor)
                엔티티 끝 표식
           4. 지형 (Phase 4): 태그 "TERRAIN", 경계, 청크 (좌표 오름차순)마다 Chunk::terrainHash =
                좌표, terrainRevision, 머티리얼 **id 의 stableId**(인덱스가 아니다 — 콘텐츠 순서와 무관), flags, moveCost, height
              청크 해시는 terrainRevision 으로 캐시된다 (지형은 revision 을 올리지 않고 바뀌지 않는다)
           5. 월드 오버레이 (Phase 12C): 비어 있지 않을 때만 태그 "OVERLAY" + ContentOverlay::hash() = 종류 · id 순으로
              compact JSON (키 정렬) — 오버레이가 없는 월드의 해시 · 골든은 그대로 (kSimVersion 그대로)
           6. RandomService 는 시드뿐이라 1 에 포함된다 (별도 리소스 상태가 생기면 여기)
오류       카탈로그에 없는 Hashed 풀, 정체성(saveId) 없는 엔티티, saveId 중복 → 해시 대신 Error (조용히 빼지 않는다 — H3)
구현       core/replay/WorldHash.{hpp,cpp}. 진단용 computeEntityHashes / describeEntity 도 같은 곳.
제외       ClientOnly·ServerOnly 중 파생 상태, Opaque 컴포넌트(세이브에서 읽었지만 이 프로세스가 모르는 것),
           네트워크 상태(net.identity), 메트릭, EventStream,
           SimulationClock 의 speed·editSequence (페이싱·리플레이 순서일 뿐 결과가 아니다)
주기       기본 30틱마다 + 저장 시 + 테스트 요청 시. 디버그 옵션으로 매 틱.
```

엔티티 순서를 초안의 `EntityId.index` 에서 **saveId** 로 바꿨습니다 (Phase 3). index 는 로드·슬롯 재사용에 따라
달라지므로, index 순서로는 Save→Load(D2) 후 같은 상태가 다른 해시가 될 수 있습니다.

### 5.2 규칙

```text
H1. float 은 round(x × 1024) 를 int64 로 먹인다. raw 비트를 넣지 않는다.
H2. 타입 식별자는 stableId (등록 순서 인덱스 금지).
H3. 새 시뮬레이션 상태 = 컴포넌트 + Hashed. Resource 에 상태를 두면 해시 포함 여부를 문서에 명시.
    해시에 없는 상태는 divergence 검출에서 빠진다 = 버그가 숨는다.
H4. 해시 대상·순서를 바꾸면 kSimVersion++ 과 골든 갱신.
```

H3을 구조로 막기 위해 `Persistent` 컴포넌트는 기본으로 `Hashed`입니다. 끄려면 등록 매크로 옆에 사유 주석이 필수입니다.

### 5.3 해시 진단

불일치 시 `sbx_sim_check`가 **틱 → 엔티티(saveId) → 컴포넌트(stableId) → 필드**까지 좁혀 출력합니다.
엔티티별 해시를 따로 계산해 두 실행을 이분 탐색하고, 리플렉션 `DiffVisitor`로 필드 차이를 보입니다.

Phase 3 구현: `--repeat` 의 실행들이 체크포인트에서 갈라지면 엔티티 해시를 saveId 순으로 병합 비교해 첫 차이 엔티티를
찾고, 컴포넌트를 JSON(리플렉션 JsonWriter)으로 펼쳐 필드 단위로 출력합니다. 이분 탐색(어느 틱에서 갈라졌는가)은
체크포인트 간격(`--hash-every 1`)으로 대신합니다. DiffVisitor 는 `[계획]` — JSON 비교로 충분한 동안은 만들지 않습니다.
하네스 자체는 `--inject-divergence <tick>` 으로 시험합니다 (CTest `det_harness_selftest`).

---

## 6. simVersion

```cpp
namespace sbx::sim { inline constexpr std::uint32_t kSimVersion = 1; }
```

| 올린다                                                    | 올리지 않는다                                 |
|-----------------------------------------------------------|-----------------------------------------------|
| 틱 파이프라인 순서, System 추가·삭제                      | 렌더링, 에디터 UI, 오디오, 에셋               |
| 공식·밸런스 상수(엔진 내장분), Rule op·Behavior 노드 의미 | 로그·진단·도구                                |
| WorldHash 대상·순서·알고리즘                              | 동작이 같은 리팩터링 (골든이 그대로여야 함)   |
| 명령 해석 방식                                            | 콘텐츠 데이터 변경 (그건 contentHash 가 구분) |
| RandomService 시드 유도·생성기                            |                                               |

**규칙 변경으로 골든 해시를 갱신하는 커밋은 kSimVersion도 올립니다.** 둘은 한 쌍입니다.
리플레이·골든 파일에 simVersion을 기록하고, 다르면 divergence를 "규칙 차이"로 분류합니다.

예외 (simVersion 을 올리지 않는 골든 변경, [ADR-0012](adr/0012-golden-hash-per-toolchain.md)):
- 새 툴체인 항목 추가 — 골든은 툴체인별로 기록한다 (결정론 범위가 같은 바이너리이므로).
- 시나리오(입력 명령) 변경 — 규칙이 아니라 입력이 바뀐 것이다. 커밋 메시지에 명시하고 모든 툴체인 항목을 함께 갱신한다.

### 이력

| 버전 | 날짜                  | 변경                                                                                                                                                                              |
|------|-----------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| 1    | 2026-10-05 (Phase 3)  | 최초: 파이프라인 Stage 0·2·3·4·7·9·15·17, RandomWalk·Movement·Lifecycle, WorldHash saveId 순서                                                                                    |
| 2    | 2026-10-05 (Phase 4)  | WorldHash 에 지형 추가, Movement 가 월드 경계로 자름, 공간 색인이 월드 경계 안 격자(카운팅 정렬)                                                                                  |
| (2)  | 2026-10-05 (Phase 5A) | 올리지 않음 — 새 컴포넌트(life.*, core.tags, core.prefab)와 그 규칙만 추가. 기존 컴포넌트의 동작·해시 대상은 그대로이고 기존 골든 2개가 변하지 않았다 (골든 eco_lifecycle 신규)   |
| 3    | 2026-10-05 (Phase 5B) | Stage 5·6·8·10·11·16 System 과 Behavior(Stage 7) 추가, Movement 가 core.movement 로 조향. core.movement 가 없는 엔티티의 동작은 그대로 (random_walk_1k 는 머리의 버전만 달라졌다) |
| 4    | 2026-10-06 (Phase 5C) | life.reproduce 밀도 제한(crowdRadius·crowdMax), flee 가 통행 가능한 목표를 고름, 감지가 색인의 태그 사본을 쓰고 태그 없는 엔티티를 건너뜀                                         |
| (4)  | 2026-10-20 (v0.2 M2)  | 올리지 않음 — 새 컴포넌트 game.session 과 그 단계 17b GameRules 만 추가. 세션이 없는 월드는 아무것도 하지 않아 기존 골든 전부가 그대로 (5A 와 같은 근거, M2-T2)                   |
| (4)  | 2026-10-20 (v0.2 M3)  | 올리지 않음 — game.score · game.spawn_point · 효과 score.add · 난수 Purpose::GameStart 추가. score.add 는 세션이 없으면, 스폰 지점은 GameControl Start 밖에서 아무것도 하지 않아 골든 그대로 (M3-T2) |
| (4)  | 2026-10-20 (v0.2 M4)  | 올리지 않음 — 단계 17c Triggers · Purpose::Trigger · PlayerAction 효과를 공용 실행기로 (같은 동작 · 난수 키). 트리거는 세션이 Running 인 월드에서만 — 골든 그대로 (M4-T2, ADR-0051) |
| (4)  | 2026-10-26 (v0.3 M4)  | 올리지 않음 — 단계 16b Scripts (스크립트 시스템 onTick, ADR-0062) 추가. 시스템이 없는 콘텐츠 (골든 전부) 에서는 아무것도 하지 않는다. 주기는 틱 번호로만 — 세이브에 스크립트 상태 없음 (M4-T1) |
| (4)  | 2026-10-26 (v0.3 M4)  | 올리지 않음 — 단계 17d Script callbacks (onStart · onEvent · onStop, ADR-0063). 콜백이 없는 콘텐츠는 단계 · 스냅숏이 없다 (골든 전부 그대로). 이벤트는 그 틱 안에서만 — 시작 · 끝은 틱 번호 · 세션 stateTick 으로 알아내 세이브에 스크립트 상태 없음 (M4-T2) |
| (4)  | 2026-11-02 (v0.5 M2)  | 올리지 않음 — 스크립트가 엔진 컴포넌트를 읽고 (M2-T1) 쓴다 (M2-T2, ADR-0080 1 — Transform · Velocity · Movement · Health · Energy). 쓰기는 호출 단위 버퍼 → 호출 끝에 쓴 차례로 적용 (스크립트 컴포넌트와 같은 길 — 시스템 차례 · 호출 순으로 결정적), 위치는 WorldGrid::clampPoint, 범위는 FieldMeta. 스크립트가 없는 콘텐츠 (골든 전부) 는 그대로 |
| (4)  | 2026-11-03 (v0.5 M2)  | 올리지 않음 — 플레이어 표 (PlayerJoin · PlayerLeave, M2-T5 (4a), ADR-0093) 는 ECS 밖 · 해시 밖. 처음 구현 (플레이어 = ECS 개체) 은 saveId 를 밀어 sample_playthrough 의 결과가 호스트마다 달랐다 (헤드리스 −60 · 클라이언트 −74) — 버리고 표로 바꿨다. det_* 골든 · 리플레이 해시 그대로 |
| (4)  | 2026-11-03 (v0.5 M2)  | 올리지 않음 — 주인 적기는 콘텐츠 · 스크립트가 켠다 (actions.json spawn "owner": true · ctx.setOwner, M2-T5 (4b), ADR-0094). 엔진이 늘 적는 안은 기존 리플레이 결과를 바꿔 5 로 올려야 했다 — 고르지 않았다. 기존 콘텐츠에는 키 · 호출이 없어 det_* 골든 · 샘플 해시 그대로 |
| (4)  | 2026-11-02 (v0.5 M2)  | 올리지 않음 — 스크립트의 구조 변경 (ctx.spawn · destroy · add · remove, M2-T3). 호출마다 모아 월드 큐 → 16b 는 17 의 ECB · Prefab 생성 다음, 17d 는 그 끝에 넣은 차례로 — 새 개체의 정체성은 그 차례 (syncIdentityLogs). 스크립트 없는 콘텐츠 (골든 전부) 는 그대로 |
| (4)  | 2026-11-02 (v0.5 M2)  | 올리지 않음 — 스크립트 ctx.random · randomInt (Purpose::Script = 10 추가 — 키 = 시스템 id 해시, 흐름은 틱 안에서만 — 세이브할 상태 없음) · ctx.near (단계 4 색인 · saveId 순) · ctx.time (M2-T4). 스크립트 없는 콘텐츠 (골든 전부) 는 그대로 |
| (4)  | 2026-11-02 (v0.5 M2)  | 올리지 않음 — 새 엔진 컴포넌트 game.owner (M2-T5). 쟀다: det_* 골든 · 리플레이 해시 그대로 (WorldHash 는 풀이 있는 Hashed 컴포넌트만 — 붙은 개체가 없다), 세이브의 components 버전 표에 한 줄 (읽기는 그대로) |
| (4)  | 2026-11-16 (v0.10)    | 올리지 않음 — 스크립트 타이머 (RT-06-10 조각 1, ADR-0138): 새 엔진 컴포넌트 script.timer (타이머마다 개체 하나 — 세이브 · WorldHash), 17d 가 만기를 (dueTick, saveId) 순으로 모아 엔진이 먼저 진행 (지우기 · dueTick += period) 한 뒤 시스템 순서로 onEvent. 벽시계 없음 — 틱만. 타이머가 없는 월드는 풀이 없어 det_* 골든 · 샘플 · 리플레이 해시 그대로 (전체 ctest 로 쟀다) |
| (4)  | 2026-11-16 (v0.10)    | 올리지 않음 — 월드 상태 (RT-06-10 조각 2, ADR-0139): defineState 가 있는 콘텐츠만 16b 앞에서 상태 개체 (script.state) 하나를 만들고 상태 컴포넌트를 카탈로그 차례로 붙인다 (세이브 · WorldHash). 쓰기는 컴포넌트 쓰기와 같은 버퍼 (호출 끝 · 시스템 차례). defineState 가 없는 콘텐츠 (골든 · 샘플 전부) 는 개체가 없어 해시 그대로 (전체 ctest 로 쟀다) |
| (4)  | 2026-11-02 (v0.5 M8)  | 올리지 않음 — 스크립트 표준 라이브러리 (M8-T2 ~ T7 — VM 안의 계산, 반복 · 동점 · 해시 · 정렬 고정) · 엔진 질의 nearest · kNearest · inBox (단계 4 색인 · (거리², saveId)) · 스크립트 경로 요청 (M8-T8 — ai.path 를 호출 끝에 Pending 으로, 제출 · 결과는 엔진 경로 흐름 그대로) · 충돌 질의 raycast · overlap ((t, saveId) · saveId 순). 스크립트 없는 콘텐츠 (골든 전부) 는 그대로 |

---

## 7. 병렬화와 결정론 (Phase 15)

```text
- System 간 병렬: AccessSet 이 겹치지 않는 System 만 같은 웨이브. 웨이브 경계에서 ECB 를 System 순서로 병합.
- System 내 병렬: dense 범위 분할. Job 별 ECB 와 Intent 버퍼 → 범위 순서로 병합.
- 공유 쓰기 금지. 리덕션은 범위별 결과를 범위 순서로 합친다.
- D5(--threads 0,1,8 동일 해시)를 병렬화 커밋마다 CI 에서 검사.
```

Phase 5C 추가: 엔티티마다 독립적인 **읽기 전용** 패스(감지 Stage 6, 충돌의 읽기 패스 Stage 16)를 parallelFor 로 Worker 와 나눈다.
결과는 엔티티마다 자기 칸에 쓰고 컴포넌트 쓰기는 호출 스레드가 순서대로 한다 ([ADR-0016](adr/0016-replay-call-index-json-lines.md)).

Phase 15A 추가 ([ADR-0038](adr/0038-sim-50k-tag-class-index-own-entity-parallel-writes.md)) — Worker 가 레지스트리에 **직접** 써도
되는 조건 (System 내 병렬, "dense 범위 분할"의 구체화):

```text
(a) 자기 엔티티의 컴포넌트에만 쓴다 (풀의 원소 칸 — 값 · changed 틱. 다른 엔티티의 칸과 겹치지 않는다)
(b) 그 System 이 쓰는 컴포넌트를 다른 엔티티에서 읽지 않는다 (읽기 집합 ∩ 다른 엔티티의 쓰기 집합 = ∅)
(c) 구조 변경 · 이벤트 · ECB · 의도(Intent) · 공유 컨테이너를 쓰지 않는다
(d) 난수는 (틱, 목적, saveId) 스트림 — 엔티티마다 따로
(e) 공유 캐시 칸(BehaviorGraph 찾기의 cacheIndex 같은 것)은 호출 스레드가 먼저 채운다
적용: 행동 평가 (Stage 7 — Behavior · Movement · Path 를 자기 것만 쓴다). 충돌 쓰기 패스는 계산만 나누고 쓰기는 순서대로.
검증: D5 (--threads 0,1,4 같은 해시) · TSan. 조건을 어기는 기능(행동이 이벤트를 내는 등)을 넣으면 그 System 의 병렬을 다시 나눈다
```

Phase 5B 구현 (병렬화는 경로 Job 만): Worker 는 PathfindingService 의 Job 만 돌린다. Job 은 (시작, 목표, 확장 상한)과
불변 PathGridSnapshot 을 값으로 붙잡고 자기 결과 칸에만 쓴다. 결과는 다음 틱 Stage 5 에서 **모든 Job 을 기다린 뒤 제출
순서로** 적용한다 → 완료 순서·Worker 수와 무관. A* 의 open set 은 (f, h, 삽입 순번) 전순서. CTest `det_eco_lifecycle` 이
`--threads 0,1,8` 을 함께 돈다.

---

### 7.x Runtime v2 의 결정론 규칙 [계획]

- 비결정적 출처 (외부 응답 · Worker 결과 · 네트워크) 는 executeTick 이 찍힌 명령으로만 시뮬레이션에 들어간다 — 리플레이에 바이트가 남고
  재생은 네트워크를 쓰지 않는다 ([22](22-RUNTIME-V2.md) R2 · 7장).
- 클라이언트 예측 (ADR-0087) 은 권위가 아니다 — WorldHash · 골든에 닿지 않는다. 예측끼리의 재현 ("같은 입력 = 같은 예측") 만 시험한다.
- 단계 안 병렬 (v0.9 검토) 은 이 장의 규칙 (제출 차례 · saveId 합치기) 그대로, Worker 0 · 1 · N 해시 시험 없이는 켜지 않는다.
- 단계 8b · 16a · 물리 명령 · layer/mask 는 "쓰지 않으면 골든 그대로" 가 완료 조건. 기본값이 결과를 바꾸면 simVersion 을 올린다 (6장).

## 8. 리뷰 체크리스트 (시뮬레이션 변경)

```text
[ ] dt 대신 측정 시간을 쓰지 않았다
[ ] unordered 컨테이너를 순회하며 상태를 바꾸지 않았다
[ ] 정렬 비교자가 전순서다 (마지막에 saveId)
[ ] 새 상태는 Hashed 컴포넌트에 있다
[ ] 난수는 RandomService 스트림으로만
[ ] Worker 결과는 제출 순서로 적용한다
[ ] 콘텐츠·파일 로드 순서가 정렬되어 있다
[ ] 동작을 바꿨다면 kSimVersion++ 과 골든 갱신을 같은 커밋에 했다
[ ] sbx_sim_check --repeat / --save-at / --replay-roundtrip / --golden 통과
```
