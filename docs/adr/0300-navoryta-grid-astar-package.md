# ADR-0300. 격자 A* 탐색 (열린 집합 · 확장 · 부분 경로 후보) 을 Navoryta 바이너리 패키지로 — 옛 탐색 루프 삭제

- 상태: **Accepted** · 날짜: 2026-12-16
- 관련: [ADR-0296](0296-dynamoryta-physics-package.md) (같은 방식: 고정 판 · SHA-256 · 바이너리 · Axiontela 판 맞춤 · .cpp 하나에서만),
  [ADR-0298](0298-kinetoryta-sprite-animation-package.md), [ADR-0292](0292-axiontela-foundation-package.md) (Axiontela),
  [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md) (Windows 만 CI), 문서 [03-SIMULATION](../03-SIMULATION.md) 7장,
  [15-BUILD](../15-BUILD.md) 5.10

## 맥락

Stage 8 경로 Job 이 부르는 `core/path/Pathfinder.cpp` 의 격자 A* — 이진 힙 열린 집합, 세대 번호 작업 버퍼, (f, h, 넣은 순번) 전순서,
닫힌 노드 재개방 없음, 확장 한도, 최소 h (→ 최소 g) 부분 경로 — 는 게임과 무관한 탐색 알고리즘이라 독립 내비게이션 SDK
[Navoryta](https://github.com/blackvrice/Navoryta) 로 옮긴다. Navoryta v0.1.0 (Axiontela 0.1.0 위 — EXACT) 의 `searchPath<Domain>()` 은
사용자 도메인 위에서 A* · Weighted A* · Dijkstra 를 돌리는 공통 탐색기다. 그 기본 동점 순서 (노드 번호) 는 이 엔진 (넣은 순번 · 부분 후보는
먼저 확장한 쪽) 과 달라 경로 모양 · 골든이 바뀌므로, Navoryta 에 `TieBreak::InsertionOrder` 를 더했다 (Navoryta 커밋 ddb75c8 — 두 모드가
다른 경로 · 부분 후보를 고르는 단위 시험, 기본 모드 속도 그대로).

## 결정

1. **Navoryta 가 격자 A* 탐색의 유일한 구현이다.** `Pathfinder.cpp` 의 `Node` · `Worse` · `Scratch` · 탐색 루프를 지운다. 엔진은
   `PathGridSnapshot` 위의 탐색 도메인 (`SnapshotDomain`) 만 준다: 이웃 순서 (직교 4 → 대각 4), 간선 비용 (도착 타일 moveCost × 10 · × 14),
   코너 컷 금지, 옥타일 × 최소 비용 휴리스틱. 정수 비용을 `f32` 로 넘긴다 — g · f 가 2^24 미만이면 정수 계산과 같다.
2. **나머지는 엔진에 남는다.** `PathGridSnapshot` (청크 revision · 불변 공유), `tileLineClear` 와 경유점 줄이기 (최대 16), 시작 · 목표 타일
   고정, `PathfindingService` 의 Job 계약 (T 제출 → T+1 제출 순서 수거), `PathSystems`, `ai.path` 컴포넌트 · 세이브 형식.
3. **결과를 바꾸지 않는다.** 확장 한도 0 은 옛 규칙 (첫 확장 뒤 멈춤) 대로 Navoryta 에 1 로 주고, 진단 값 `expanded` 는 목표를 꺼낸 것도 센다.
   골든 WorldHash · 리플레이 · 세이브 판 · kSimVersion 그대로.
4. **기본 PACKAGE** — `navoryta.lock.json` 의 판 (EXACT) · 플랫폼 URL · SHA-256 으로 받아 `NAVORYTA_CACHE_DIR` (기본
   `%LOCALAPPDATA%/navoryta/cache`) 에 두고 `find_package` (`cmake/NavorytaDependency.cmake` — 패키지 `lib/cmake/Navoryta/consumer/` 의 사본).
   SYSTEM · SOURCE 는 `SBX_NAVORYTA_MODE` 로. `sdks.Axiontela` 는 `axiontela.lock.json` 과 같아야 한다 — 다르면 구성이 멈춘다.
5. `Navoryta::Pathfinding` 은 GenesyraCore 의 **PRIVATE** 의존이다. `<navoryta/…>` 는 `core/path/Pathfinder.cpp` 에서만 include 한다
   (tools/check_includes.py).

## 결과

- 결과 동일성: 옛 `findPath` 와 새 `findPath` 를 같은 프로세스에서 무작위 지도 15만 2천 질의 (크기 1 ‥ 200, 비용 1 ‥ 255, 벽 0 ‥ 45 %,
  확장 한도 0 · 1 · 7 · 20 · 100 · 4096 · 10^6, 경계 밖 시작 · 목표 포함) 로 비교 — found · partial · expanded · 경유점 비트가 모두 같다
  (DEVELOPMENT_LOG 2026-12-16). 이 저장소의 CTest (`det_*_golden` · `det_replay_*` · test_pathfinding) 로도 확인한다.
- **배포 상태**: 잠금 파일의 URL 은 `github.com/blackvrice/Navoryta/releases/download/v0.1.0/…` 인데 **아직 릴리스가 없다**. 그 전에는
  새 PC · CI 에서 PACKAGE 구성이 내려받기에서 멈춘다 — 캐시 (`<NAVORYTA_CACHE_DIR>/Navoryta/0.1.0/windows-x64-msvc/`) 에 같은 아카이브
  (SHA-256 이 맞아야) 를 두거나 `-D SBX_NAVORYTA_MODE=SOURCE`. 릴리스를 올린 뒤 잠금 파일 · 빈 캐시 구성을 확인하는 커밋을 따로 한다.
- 서버 (GenesyraServer) 도 Core 를 통해 Navoryta 를 링크한다 — 그래픽 · 창 헤더가 없어 경계 규칙에 걸리지 않는다.
- **Linux · macOS**: 잠금 파일에는 Windows x64 만 (ADR-0279) — `-D SBX_NAVORYTA_MODE=SOURCE`.
- 대안: (가) Navoryta `NavWorld` · `NavQuery` 를 그대로 — 비용 단위 (1 · √2) · 동점 · 스냅샷 수명이 달라 골든이 바뀌고 세이브 · Job 계약을
  다시 맞춰야 한다. (나) 옛 루프를 `#else` 에 남기기 — 두 구현을 같이 고쳐야 해 하지 않았다 (ADR-0292 ~ 0299 와 같은 판단).
- 다음 단계 (측정 뒤, 새 ADR): `PathGridSnapshot` → Navoryta Grid 레이어 (청크 Copy-on-Write — 큰 월드의 전체 배열 복사 제거), 경로 Job →
  `PathScheduler` (결과 적용 틱 계약을 맞춘 뒤), 군중 · 흐름장은 Navoryta 0.6.
