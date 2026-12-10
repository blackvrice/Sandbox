# ADR-0295. ECS 의 구현을 Cytoryta 바이너리 패키지로 — 유일한 길, 옛 구현 삭제

- 상태: **Accepted** · 날짜: 2026-12-10
- 관련: [ADR-0292](0292-axiontela-foundation-package.md) (Axiontela — 같은 방식: 고정 판 · SHA-256 · 바이너리 · 전달),
  [ADR-0293](0293-nexoryta-network-package.md), [ADR-0294](0294-serivexa-binary-codec-package.md), [ADR-0011](0011-explicit-component-registration.md) (카탈로그),
  [ADR-0139](0139-script-world-state-define-state.md) (WorldState → Singleton), [ADR-0161](0161-system-access-set-debug-check-engine-profile.md) (AccessSet),
  문서 [02-ECS](../02-ECS.md), [15-BUILD](../15-BUILD.md) 5.5

## 맥락

`core/ecs/` 의 엔티티 · 컴포넌트 풀 · Registry · View · EntityCommandBuffer 는 게임과 무관한 범용 코드라 독립 SDK
[Cytoryta](https://github.com/blackvrice/Cytoryta) 로 옮겼다. Cytoryta v0.1.0 은 이 저장소의 ECS 소스를 그대로 빌드해
견주는 오라클 시험을 갖는다: 엔티티 id 열 (LIFO 재사용 · generation · 퇴역), Registry ↔ World 의 순회 순서 · 값, ECB 결과 · 통계, HashVisitor 바이트,
WorldHash 루프 (옵션으로 Genesyra 배치), RandomService, stableId — 7 경우 · 단언 194,619 개.

## 결정

1. **Cytoryta 가 유일한 구현이다.** `EntityManager.cpp` · `Component.cpp` · `ComponentPool.cpp` · `Registry.cpp` · `EntityCommandBuffer.cpp` 를
   지우고, 헤더는 `sbx::ecs` 이름만 잇는 전달 층이다 (호출하는 코드 — 100 개 남짓 — 는 그대로):
   `EntityId` · `EntityManager` · `Component` 와 그 형 · `AccessSet` · `ComponentPool` · `Read/Write/Exclude` 는 `using cytoryta::…`,
   `SBX_COMPONENT` 는 `CYTORYTA_COMPONENT`, `Registry` 는 `cytoryta::World` 를 물려받아 `tryRead` · `read` · `adoptPool` · `accessGuard` 만 더한다,
   `EntityCommandBuffer` 는 `cytoryta::CommandBuffer` 를 감싸 `EcbApplyStats` (emplaced = added) 로 돌려준다.
2. **Genesyra 에 남는 것**: `Hint` (게임 전용 PrefabRef · BehaviorRef — Cytoryta 방문자는 1 바이트 열거형이면 받는다), `ComponentCatalog`,
   `DynamicComponent` (풀은 `cytoryta::ComponentPoolBase` 위로 옮김), `SystemScheduler` (Stage · prePhysics), WorldHash · 직렬화 방문자.
3. 이름 하나가 바뀐다: `ComponentFlags::WorldState` → `ComponentFlags::Singleton` (같은 비트 1<<7 — 세이브 · 콘텐츠의 값이 같다).
4. **기본 PACKAGE** — `cytoryta.lock.json` 의 판 (EXACT) · 플랫폼 URL · SHA-256 (`cmake/CytorytaDependency.cmake` — 패키지의
   `lib/cmake/Cytoryta/consumer/` 사본). SYSTEM · SOURCE 는 `SBX_CYTORYTA_MODE`. 잠금 파일의 `sdks.Axiontela` 는 `axiontela.lock.json` 과 같아야 한다.
   GenesyraCore 의 PUBLIC 의존 (`Cytoryta::World` · `Cytoryta::Command` — 헤더 템플릿). RelWithDebInfo · MinSizeRel 은 Release lib 로.

## 결과

- 순회 순서 · 엔티티 id · 컴포넌트 해시 · WorldHash 는 바뀌지 않는다 (2026-12-10, Windows MSVC Debug: 표본 · 리플레이 9 실행의 tick · hash 가
  origin/master 빌드와 같다 — 15-BUILD 5.5).
- **동작 차이 하나**: `view.each(...)` 는 도는 동안 구조를 잠근다 (옛 View::each 는 잠그지 않았다). 그 안에서 create · destroy · emplace · remove 를
  하면 Debug 에서 단언한다 — EntityCommandBuffer 로. range-for 는 잠그지 않는다 (옛 것과 같다). 현재 시험에서 걸린 곳은 없다.
- **Cytoryta v0.1.0 릴리스가 아직 게시되지 않았다** — 잠금 파일의 URL 은 게시될 자리다. 그때까지 PACKAGE 구성은 캐시
  (`CYTORYTA_CACHE_DIR/Cytoryta/0.1.0/windows-x64-msvc/`) 에 같은 SHA-256 의 아카이브를 두거나 SOURCE · SYSTEM 으로.
- Linux · macOS 패키지는 없다 — `-D SBX_CYTORYTA_MODE=SOURCE`. 이 저장소의 CI 는 Windows 만 (ADR-0279).
- 대안: (가) 옛 구현을 선택 옵션으로 남김 — 두 구현을 같이 고쳐야 해 하지 않았다. (나) Cytoryta 형을 직접 노출하고 호출하는 코드를 모두 바꿈 —
  변경이 커서 하지 않았다 (전달 층은 이후 지워도 된다).
