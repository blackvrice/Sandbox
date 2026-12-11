# ADR-0296. 원 충돌 · 지형 밀어내기 · 원 스윕 · 속도 명령 계산을 Dynamoryta 바이너리 패키지로 — 옛 계산 삭제

- 상태: **Accepted** · 날짜: 2026-12-10
- 관련: [ADR-0294](0294-serivexa-binary-codec-package.md) (Serivexa — 같은 방식: 고정 판 · SHA-256 · 바이너리 · Axiontela 판 맞춤),
  [ADR-0292](0292-axiontela-foundation-package.md) (Axiontela), [ADR-0149](0149-physics-commands-prephysics-only-same-tick.md) (물리 명령),
  [ADR-0150](0150-trigger-marker-component-collider-layer-mask.md) (layer · mask · 트리거), [ADR-0151](0151-contact-events-stage-16a-pair-state.md) (접촉 이벤트),
  [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md) (Windows 만 CI), 문서 [05-WORLD](../05-WORLD.md) 4.3, [15-BUILD](../15-BUILD.md) 5.6

## 맥락

물리 계산 (원-원 겹침 밀어내기, 원-통행 불가 타일 밀어내기, 스크립트 raycast · shapeCast 의 원 스윕, overlap 의 원 겹침, 물리 명령의 속도
갱신) 은 게임과 무관한 기하 · 동역학 식이라 독립 물리 SDK [Dynamoryta](https://github.com/blackvrice/Dynamoryta) 로 옮겼다. Dynamoryta
v0.1.0 (Axiontela 0.1.0 위 — EXACT) 의 `dynamoryta/collision/Circle2D.hpp` · `dynamoryta/dynamics/VelocityCommand2D.hpp` 는 이 엔진의 식과
연산 순서를 그대로 옮긴 커널이고, Dynamoryta 저장소의 호환 시험 (`tests/compatibility/test_sandbox_circle.cpp`) 이 옛 Genesyra 코드를
오라클로 두고 무작위 입력 수십만 개의 결과를 **비트 단위로** 견준다.

Dynamoryta 의 3D 강체 · 솔버 · 관절은 아직 없다 (v0.1 은 이 커널 · 3D 모양 · GJK/EPA · 접촉 생성까지). 이 ADR 은 지금 엔진이 쓰는
계산만 옮긴다.

## 결정

1. **Dynamoryta 가 유일한 구현이다.** 옛 계산을 지운다:
   - `CollisionSystem.cpp` 의 원-원 밀어내기 식 → `dynamoryta::circleOverlapPush` (같은 위치면 saveId 가 작은 쪽이 −x).
   - `CollisionSystem.cpp` 의 `resolveTerrain` 본문 (타일 순회 · 가장 가까운 점 · 가장 가까운 변) → `dynamoryta::resolveCircleTiles`.
     "통행 불가" 판단 (격자 안 · moveCost 0) 은 콜백으로 엔진에 남는다.
   - `ScriptHost::sweep` 의 이차방정식 → `dynamoryta::sweepCircle`, `ScriptHost::overlap` 의 겹침 판정 → `dynamoryta::circlesTouch`.
   - `SimulationWorld::applyPhysicsCommands` 의 Force · Impulse · SetVelocity 식 → `dynamoryta::applyVelocityCommand`.
2. **결과를 바꾸지 않는다.** 엔진에 남는 것: 공간 색인 (SpatialIndex — ECS 에 묶임) · 이웃 순회 순서 · layer/mask · 트리거 · 접촉 쌍 · Jacobi
   두 패스 · clampPoint · Teleport. 골든 WorldHash · 리플레이 · 세이브 판은 그대로다 (CTest 전체가 같은 커밋의 master 빌드와 같은 결과 — 결과 참고).
3. **기본 PACKAGE** — `dynamoryta.lock.json` 의 판 (EXACT) · 플랫폼 URL · SHA-256 으로 받아 `DYNAMORYTA_CACHE_DIR` (기본
   `%LOCALAPPDATA%/dynamoryta/cache`) 에 두고 `find_package` (`cmake/DynamorytaDependency.cmake` — 패키지 `lib/cmake/Dynamoryta/consumer/`
   의 사본). SYSTEM · SOURCE 는 `SBX_DYNAMORYTA_MODE` 로. 잠금 파일의 `sdks.Axiontela` 는 `axiontela.lock.json` 과 같아야 한다 — 다르면
   구성이 멈춘다. 잠금 파일에는 Windows x64 패키지만 둔다.
4. `Dynamoryta::Physics` 는 GenesyraCore 의 **PRIVATE** 의존이다 (헤더에 노출하지 않는다). `<dynamoryta/…>` 는 세 .cpp
   (`core/systems/CollisionSystem.cpp` · `core/script/ScriptHost.cpp` · `core/simulation/SimulationWorld.cpp`) 에서만 include 한다
   (tools/check_includes.py). 패키지는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release lib 로 (`MAP_IMPORTED_CONFIG_*`).

## 결과

- 시뮬레이션 결과 · 골든 WorldHash · 리플레이는 바뀌지 않는다 — Dynamoryta 의 비트 단위 호환 시험과 이 저장소의 CTest 전체 (`det_*_golden` ·
  `det_replay_*` 포함) 로 확인한다.
- **배포 상태**: 잠금 파일의 URL 은 `github.com/blackvrice/Dynamoryta/releases/download/v0.1.0/…` 이다. 그 릴리스가 올라오기 전에는
  새 PC · CI 에서 PACKAGE 구성이 내려받기에서 멈춘다 — 캐시 (`%LOCALAPPDATA%/dynamoryta/cache/Dynamoryta/0.1.0/windows-x64-msvc/`) 에
  같은 아카이브 (SHA-256 이 맞아야) 를 두거나 `-D SBX_DYNAMORYTA_MODE=SOURCE`.
- 계산의 버그 · 기능은 Dynamoryta 저장소에서 고치고 새 판을 낸 뒤 잠금 파일을 올린다 (단독 커밋, 골든 같음 — 바뀌면 그 사유의 ADR).
- 서버 (GenesyraServer) 도 Core 를 통해 Dynamoryta 를 링크한다 — 그래픽 · 창 헤더가 없어 경계 규칙에 걸리지 않는다.
- **Linux · macOS**: Dynamoryta 릴리스 · 이 저장소의 그 플랫폼 빌드가 없어 잠금 파일에 두지 않는다 — `-D SBX_DYNAMORYTA_MODE=SOURCE`.
- 대안: (가) 선택 옵션으로 옛 코드를 `#else` 에 두기 — 두 구현을 같이 고쳐야 해 하지 않았다 (ADR-0292 · 0293 · 0294 와 같은 판단).
  (나) Dynamoryta 의 강체 월드로 바로 바꾸기 — 아직 없고, 생겨도 결과 (골든) 가 바뀌어 별도 ADR 이 필요하다.
- 재검토: Dynamoryta 2D 강체 월드 (질량 · 반발 · 마찰) 로 CollisionSystem 을 바꿀 때 새 ADR (골든 재생성).
