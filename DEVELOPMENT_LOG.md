# DEVELOPMENT_LOG

작업 단위의 **이력**입니다: 무엇을, 왜 바꿨고, 어떻게 검증했고, 무엇이 남았나.
"지금 어떤 상태이고 무엇을 지켜야 하나"는 `docs/`에 있습니다. 둘을 섞지 않습니다.

새 항목은 위에 추가합니다.

---

## 2026-12-22 — script · docs: Semantoryta v0.1.0 릴리스 URL 로 · master (Cognoryta · Navoryta) 병합 · ADR 번호 0300 → 0301

**무엇을**
- `semantoryta.lock.json` 의 URL 을 개발 PC 의 `file://` 에서 [Semantoryta v0.1.0](https://github.com/blackvrice/Semantoryta/releases/tag/v0.1.0)
  릴리스 자산으로 (SHA-256 da7db2a2… 그대로 — 이 브랜치를 시험한 바로 그 zip, Semantoryta 커밋 10511ae).
- origin/master (PR #18 Cognoryta · #19 Navoryta) 병합. 충돌 2 개 — DEVELOPMENT_LOG (두 항목 다 남김) · 15-BUILD 5장 (Cognoryta 5.9 · Navoryta 5.10
  뒤에 Semantoryta 5.11).
- Navoryta ADR 이 먼저 0300 으로 master 에 들어가 Semantoryta ADR 을 0301 로 (파일 이름 · 제목 · README 표 · 코드 주석 · 문서 참조).
  ADR 상태 Proposed → Accepted, "릴리스 전" 문구를 릴리스 사실로.

**왜** — 사용자 요청: GitHub 에 있는 SDK 로 바꿀 수 있는 것을 바꾼다. Semantoryta 저장소 · 릴리스가 없어 CI 가 패키지를 받지 못했다 (PR #17 실패 원인).

**검증** (Windows MSVC 19.44, windows-msvc + SBX_WARNINGS_AS_ERRORS=ON, 새 빌드 폴더)
- 구성: 빈 `SEMANTORYTA_CACHE_DIR` 로 `Semantoryta: downloading https://github.com/blackvrice/Semantoryta/releases/download/v0.1.0/…` → SHA-256 확인 →
  `PACKAGE mode, version 0.1.0 (Axiontela 0.1.0)`. Cognoryta · Navoryta 도 PACKAGE.
- Debug 빌드 성공. ctest (render_tests_warp 제외, 콘솔 UTF-8) 142 중 141 통과 — 실패 1 = `project_doctor` (master 에서도 같은 실패, 무관).
- check_docs 491 파일 0 문제 · check_includes 867 파일 0 위반.
- 런타임: `GenesyraServer --world samples/mana_regen --ticks 300 --exit` (Debug) — 300 틱, 스크립트 eco.mana.regen 호출 20 · 트랩 0, overruns 0.

**남은 일** — Linux · macOS 는 Semantoryta 패키지가 없어 SOURCE 모드 (검증 안 함).

---

## 2026-12-15 — script · cmake · tests · docs: 스크립트 언어를 Semantoryta 패키지로 — script/{lang,vm,api,sdk} 삭제, 게임 API 표만 남김 (ADR-0301)

**무엇을**
- `script/lang` · `script/vm` · `script/api` · `script/sdk` (컴파일러 · 검증기 · VM · 디버그 · d.ts 생성기 · Host 표) 를 지웠다. 언어는
  Semantoryta 0.1.0 의 `Semantoryta::SandboxScriptLanguage` (`<semantoryta/sbs/…>`) — 이 저장소 90ca8a15 의 코드와 같다.
- 게임 API 표 (옛 `kHostFunctions` · `kOpaqueTypes` · `kCallbacks` · `kEngineComponents` 의 데이터) 는 `script/profile/GenesyraApiProfile.cpp` 로
  남기고 정적 초기화로 `semantoryta::sbs::api::setApiProfile` 에 등록한다 (`GenesyraScriptProfile` 을 WHOLE_ARCHIVE 로 링크).
- `script/GenesyraScript.hpp`: `namespace sbx::script { using namespace ::semantoryta::sbs; }` — `sbx::script::vm::…` 같은 옛 이름은 그대로.
  include 만 바꿨다 (`"script/vm/…"` → `<semantoryta/sbs/vm/…>` + 이 헤더, 61 개 파일 — core/script · script/tools · 시험 · bench · 도구 · 네트워크).
- `GenesyraScript` 는 INTERFACE (Foundation + Semantoryta 언어 + 프로필 + sbx_simulation_flags) — 링크하는 쪽 · 경계 규칙 그대로.
- `semantoryta.lock.json` (Semantoryta 0.1.0 Windows x64 · SHA-256, sdks.Axiontela = axiontela.lock.json 아니면 구성 실패),
  `cmake/SemantorytaDependency.cmake` (패키지 consumer/ 사본), `SBX_SEMANTORYTA_MODE` (PACKAGE · SYSTEM · SOURCE).
- test_diagnostic_help: 컴파일러 소스의 `"Sxxx"` = 표 검사를 지웠다 (소스가 있는 Semantoryta 시험으로 옮김). `SBX_SCRIPT_SOURCE_DIR` 제거.
- 문서: ADR-0301 (+ README 표), 15-BUILD 5.11, 01-ARCHITECTURE 표, 17-SOURCE-MAP (옮긴 파일 27 줄 + profile).

**왜** — 사용자 요청: Sandbox 의 스크립트 소스를 Semantoryta 바이너리 패키지로 바꾼다. 언어는 게임을 모르므로 SDK 로, 어떤 함수 · 콜백 ·
컴포넌트가 있는지는 게임의 것이므로 여기에.

**검증** (Windows MSVC 19.44, windows-msvc, 같은 PC 에서 수정 전 origin/master 90ca8a15 와 같은 조건으로)
- 구성: `Semantoryta: PACKAGE mode, version 0.1.0 (Axiontela 0.1.0)` — 잠금 파일의 zip (SHA-256 일치) 을 캐시에 풀어 씀.
- Debug 빌드 성공. 전체 ctest (render_tests_warp 제외, -j 8) 142 중 99 통과 — **실패 43 개는 master 의 실패 43 개와 이름까지 같다**
  (이 PC 에서 genesyra_cli · project_* · studio_* · sample_* 등 한글 인자 · 콘솔 출력이 깨지는 실행 시험 — 스크립트와 무관해 보이나 원인은 조사하지
  않았다). unit_script · unit_core · unit_project · arch_include_lint · docs_consistency 는 통과.
- ScriptBench (Release, `sbx_bench --only script`, 각 3 회 · 중앙값): 모든 시나리오의 **연료 (실행한 명령 수) · 트랩 수가 같다**. 시간은
  script.regen 10,000 개체 16.77 → 12.71 ms/틱, stdlib 대부분 빨라졌고 Map set+has 10,000 · 100,000 은 +19 % 느려졌다 — 언어 라이브러리가
  다른 컴파일 단위 · 옵션으로 빌드된 탓으로 보이나 원인은 재지 않았다.

**남은 일** — ~~Semantoryta 0.1.0 릴리스 전이라 잠금 파일 URL 이 이 PC 의 `file://` 이다~~ — 2026-12-22 릴리스 (아래 항목). Linux · macOS 는 Semantoryta 패키지가 없어 SOURCE 모드 (검증 안 함). (라이선스 — 2026-12-22 저장소 주인 요청으로 Semantoryta (MIT) 공개.)

---

## 2026-12-16 — core · cmake · tests · docs: 격자 A* 탐색을 Navoryta 패키지로 — 옛 탐색 루프 삭제 (ADR-0300)

**무엇을**
- `core/path/Pathfinder.cpp` 의 열린 집합 · 작업 버퍼 · 탐색 루프 (`Node` · `Worse` · `Scratch`) 를 지우고 Navoryta v0.1.0 `searchPath` 로.
  엔진은 `PathGridSnapshot` 위의 탐색 도메인 (`SnapshotDomain` — 이웃 순서 직교 4 → 대각 4, 간선 비용 moveCost × 10 · × 14, 코너 컷 금지,
  옥타일 × 최소 비용) 만 주고 `TieBreak::InsertionOrder` 로 (f, h, 넣은 순번) 동점 · 부분 후보 "먼저 확장한 쪽" 을 맞춘다.
  확장 한도 0 은 1 로 (옛 규칙: 첫 확장 뒤 멈춤), `expanded` 는 목표를 꺼낸 것도 센다. 시작 · 목표 고정, 직선 검사 · 경유점 (16) 은 그대로.
- `navoryta.lock.json` (Navoryta 0.1.0 Windows x64 · 릴리스 자산 SHA-256 75df9981…, sdks.Axiontela = axiontela.lock.json 아니면 구성 실패),
  `cmake/NavorytaDependency.cmake` (패키지 consumer/ 사본), core/CMakeLists 가 PACKAGE 로 연결 · Navoryta::Pathfinding PRIVATE ·
  RelWithDebInfo/MinSizeRel → Release.
- check_includes: `<navoryta/…>` 는 core/path/Pathfinder.cpp 만 (픽스처 2 개), 자체 시험 기대값 43 → 44.
- 문서: ADR-0300 (+ README 표), 15-BUILD (옵션 · 4장 링크 · 5장 표 · 5.10), 01-ARCHITECTURE, 03-SIMULATION (단계 표 · 7.3), 17-SOURCE-MAP, CI 주석.

**왜** — 사용자 요청: Navoryta 바이너리 패키지로 바꾸고 옛 소스를 지운다. Navoryta 의 기본 동점 (노드 번호) 은 이 엔진과 달라 경로 모양 ·
골든이 바뀐다 → Navoryta 에 `TieBreak::InsertionOrder` 를 더했다 (Navoryta ddb75c8 — 단위 시험, 기본 모드 속도 그대로). 연결 중 Navoryta
consumer 도구가 `-static` 이 붙은 패키지 폴더를 못 찾는 결함을 찾아 Navoryta 쪽에서 고쳤다 (4f6f1d5 — 잠금 파일 소비자 회귀 시험).

**검증** (Windows MSVC 19.44, windows-msvc, SBX_WARNINGS_AS_ERRORS=ON)
- 결과 동일성 (같은 프로세스, 옛 `findPath` ↔ 새 `findPath`, 무작위 지도): 12만 질의 (크기 1 ‥ 64, 비용 1 ‥ 9) + 3만 2천 질의 (크기 1 ‥ 200,
  비용 1 ‥ 255), 벽 0 ‥ 45 %, 확장 한도 0 · 1 · 7 · 20 · 100 · 4096 · 10^6, 경계 밖 시작 · 목표 포함 — found · partial · expanded · 경유점 비트
  불일치 0 (찾음 3만 8천 · 부분 6만 6천 · 실패 4만 7천).
- 구성: `Navoryta: PACKAGE mode, version 0.1.0 (Axiontela 0.1.0)` — NAVORYTA_CACHE_DIR 에 둔 패키지 zip (SHA-256 일치).
- Debug 빌드 성공. 전체 ctest 143 중 139 통과 (콘솔 UTF-8 — `chcp 65001`. 기본 코드 페이지로 돌리면 한국어 출력 정규식 46 개가 실패한다,
  이 변경과 무관) — det_*_golden 4 · det_replay_* 5 · det_* 전부 · unit_core (test_pathfinding) · arch_include_lint · 자체 시험 (44) 포함.
  실패 4 = `project_doctor` (데스크톱 앱이 옮겨 둔 %LOCALAPPDATA% 팩 캐시 경로 — master 에서도 같은 실패, 무관) +
  `arch_link_boundary_selftest` · `arch_headless_configure` · `arch_game_only_configure` (새로 구성하며 Navoryta v0.1.0 릴리스를 내려받다
  HTTP 404 — NAVORYTA_CACHE_DIR 를 주면 3/3 통과).
- 릴리스 뒤 ([Navoryta v0.1.0](https://github.com/blackvrice/Navoryta/releases/tag/v0.1.0) — CI run 49799077425 의 패키지): 잠금 파일
  SHA-256 을 릴리스 자산으로 바꾸고 빈 캐시 (NAVORYTA_CACHE_DIR) 로 새 구성 — URL 에서 받아 SHA-256 일치. 그 라이브러리로 Debug 다시 빌드 ·
  ctest 144 중 143 통과 (위 configure 시험 3 개도 통과 — 기본 캐시에서 내려받음. bench_quick 은 SBX_BUILD_BENCH=ON 이라 늘었다). 실패 1 =
  project_doctor (master 와 같음).
- 런타임: `GenesyraServer --world ecosystem_small --ticks 600 --exit` (Debug) — 600 틱, overruns 0, hash 0x739207d9320cc0f9.
- 벤치 (측정값 — `sbx_bench --only sim.ecosystem --threads 8`, RelWithDebInfo, 같은 빌드 폴더, Pathfinder.cpp 만 바꿔 2 회씩): 끝 엔티티 수
  같음 (14,710 · 70,078). PathRequest 단계 (경로 Job 제출 — Worker 0 이면 그 자리 계산) 10k 0.044 ‥ 0.049 → 0.039 ‥ 0.048 ms, 50k 0.327 ‥ 0.340 →
  0.244 ‥ 0.282 ms. 틱 평균 10k 2.81 ‥ 2.88 → 3.01 ‥ 3.45 ms · 50k 18.6 ‥ 19.0 → 20.2 ‥ 21.4 ms 는 경로와 무관한 단계 (Sensor · Lifecycle ·
  Collision) 까지 같이 늘어 PC 부하 · 순서 (새 쪽을 먼저 쟀다) 로 본다 — 경로 비용이 늘었다는 근거는 없다.

**남은 일**
- 다음 단계 (측정 뒤, 새 ADR): PathGridSnapshot → Navoryta Grid 레이어, 경로 Job → PathScheduler.

---

## 2026-12-14 — core · cmake · tests · docs: ai.behavior FSM 상태 수명을 Cognoryta 패키지로 — 옛 전이 루프 삭제 (ADR-0299)

**무엇을**
- `core/systems/BehaviorSystem.cpp` 의 시작 (initial · onEnter) · 전이 고르기 · onExit → onEnter 를 Cognoryta v0.1.0 `StateMachine` 으로.
  그래프 구조 → `StateMachineDefinition` (`TransitionOrder::Unified` · `maxTransitionsPerTick(1)`), guard · onEnter · onExit 는 엔진 콜백
  (`Evaluator::guard` · `enterHook` · `exitHook`). to 가 지금 상태인 전이는 조건을 평가하지 않고 거짓 (옛 규칙 — 난수 순서 그대로).
  state · enteredTick 은 ai.behavior 그대로 — 매 틱 restore → tick. 조건 · 행동 노드 · 난수 · 이동 목표 · 경로는 그대로 엔진에.
- 캐시 (상태 아님): 정의는 그래프 인덱스마다 구조 지문 (상태 수 · initial · 전이 from/to/priority/order) 이 같으면 재사용, 실행기는 작업 번호마다
  하나 (병렬 평가 그대로). `AiSystems.hpp` 는 PIMPL (`FsmCache`) 만 — `<cognoryta/…>` 는 BehaviorSystem.cpp 만.
- `cognoryta.lock.json` (Cognoryta 0.1.0 Windows x64 · SHA-256 7ed80fb7…, sdks.Axiontela = axiontela.lock.json 아니면 구성 실패),
  `cmake/CognorytaDependency.cmake` (패키지 consumer/ 사본), core/CMakeLists 가 PACKAGE 로 연결 · Cognoryta::StateMachine PRIVATE ·
  RelWithDebInfo/MinSizeRel → Release.
- check_includes: `<cognoryta/…>` 는 BehaviorSystem.cpp 만 (픽스처 2 개), 자체 시험 기대값 43 → 44.
- 문서: ADR-0299 (+ README 표), 15-BUILD (옵션 · 4장 링크 · 5장 표 · 5.9), 01-ARCHITECTURE, 03-SIMULATION 2장 표, 17-SOURCE-MAP, CI 주석.

**왜** — 사용자 요청: Cognoryta 바이너리 패키지로 Sandbox 에 접합. Cognoryta 의 기본 전이 순서 (지금 상태 먼저, 어느 상태 전이는 더 높은
우선순위일 때만) 는 이 엔진 (한 목록 · 동점은 정의 순 · guard 를 그 순서로 — 난수 소비) 과 달라 Cognoryta 에 `TransitionOrder::Unified` 를
더하고 (Cognoryta 8e8fcf9 — 동점 · guard 평가 순서 단위 시험) 패키지를 다시 만들었다.

**검증** (Windows MSVC 19.44, windows-msvc, SBX_WARNINGS_AS_ERRORS=ON)
- 구성: `Cognoryta: PACKAGE mode, version 0.1.0 (Axiontela 0.1.0)` — 캐시 (`%LOCALAPPDATA%/cognoryta/cache`) 에 둔 패키지 zip (SHA-256 일치).
- Debug 빌드 성공. 전체 ctest 143 중 142 통과 — det_*_golden 4 · det_replay_* 5 · unit_core (test_ai_systems) · arch_include_lint_selftest
  (기대값 44 — 재구성 뒤) 포함. 실패 1 = `project_doctor` (데스크톱 앱이 옮겨 둔 %LOCALAPPDATA% 팩 캐시 경로 — master 에서도 같은 실패, 무관).
- RelWithDebInfo (패키지 Release lib 로 매핑): 빌드 성공, `det_|unit_core|unit_content|arch_` 24/24 통과.
- 벤치 (측정값 — `sbx_bench --only sim.ecosystem --threads 8`, RelWithDebInfo, 같은 PC · 같은 빌드 폴더, BehaviorSystem 두 파일만 바꿔 비교):
  끝 엔티티 수 같음 (14,710 · 70,078). ecosystem_10k 틱 평균 master 3.088 ms → 3.139 ms (p99 6.19 → 4.41 — 잡음 범위), Behavior 단계
  0.250 → 0.598 ms. ecosystem_50k 19.95 → 20.57 ms, Behavior 2.14 → 4.39 ms. 첫 측정 (4.62 · 25.7 ms) 은 PC 부하로 모든 단계가 느려 버렸다.
  → Behavior 단계가 약 2.4 배 (restore · tick · 조건 프로그램 · 콜백 층). Phase 5 예산 (10k 평균 < 10 ms, p99 < 25 ms) 안.

**남은 일**
- ~~Cognoryta 저장소 · 릴리스 v0.1.0 이 아직 없다~~ — 2026-12-15 게시 (https://github.com/blackvrice/Cognoryta/releases/tag/v0.1.0, 공개).
  빈 캐시 (`COGNORYTA_CACHE_DIR` = 새 폴더) 로 구성: `Cognoryta: downloading …` → SHA-256 확인 → `PACKAGE mode, version 0.1.0` (19,848,069 바이트).
- Behavior 단계 비용 (위) — Cognoryta 쪽에서 상태 없는 전이 고르기 경로 (restore 없이 상태 번호 → 전이) 를 더하면 줄일 수 있다 (측정 뒤).

---

## 2026-12-12 — client · cmake · tests · docs: 2D 스프라이트 애니메이션 계산을 Kinetoryta 패키지로 — 옛 프레임 · 전이 계산 삭제 (ADR-0298)

**무엇을**
- `apps/client/presentation/Animation.{hpp,cpp}` 의 계산을 Kinetoryta v0.1.0 (`kinetoryta/sprite/Sprite.hpp`) 으로: 프레임 · 끝 (`clipFrameAt` ·
  `clipEnded` → `SpriteClip::sampleAtTick(경과 렌더 틱, 30)`), 전이 고르기 (`AnimCondition` · `AnimTransition` → `selectSpriteTransition` ·
  `SpriteCondition` · `SpriteTransition`, "*" = `kInvalidIndex`), 격자 칸 → sub (→ `SpriteSheet` 영역 UV). 옛 코드는 지웠다. 남은 것:
  animations.json 해석 · 거절 글 · 뒤 팩 우선 · 클립 이름 풀기 · 개체 상태 · 속도로 좌우 뒤집기. `AnimationClip` 은 material · grid · sheet ·
  `shared_ptr<const SpriteClip>`. 파일 길이 108 + 308 → 106 + 289 줄 (JSON 해석이 대부분이라 많이 줄지 않는다).
- `kinetoryta.lock.json` (Kinetoryta 0.1.0 Windows x64 · SHA-256, sdks.Axiontela = axiontela.lock.json 아니면 구성 실패),
  `cmake/KinetorytaDependency.cmake` (패키지 consumer/ 사본), apps/client/CMakeLists 가 PACKAGE 로 연결 · Kinetoryta::Sprite PUBLIC ·
  RelWithDebInfo/MinSizeRel → Release.
- test_animation: 클립 계산 부분을 Kinetoryta API 로 (기대값 그대로) + 팩 클립의 프레임 수 · fps · 반복 · 칸 UV 확인.
- check_includes: `<kinetoryta/…>` 는 presentation/Animation 만 (픽스처 2 개). 자체 시험 기대값 42 → 43 (Afferoryta 머지 뒤).
  BadPlayer.cpp 줄의 imgui 2 건을 README 에 적고 없는 `theme/imgui/ThemeOk.cpp` 줄을 지웠다 (README 합계 = 실제 43).
- 문서: ADR-0298 (+ README 표 — ADR-0297 은 Afferoryta), 15-BUILD (옵션 · 5장 표 · 5.8), 01-ARCHITECTURE 금지 헤더,
  17-SOURCE-MAP, CI 주석.

**왜** — 사용자 요청: Kinetoryta 바이너리 패키지로 바꾸고 옛 소스를 지운다. Kinetoryta 쪽에 상태 없는 평가 경로 (`fromRegions` · `sampleAtTick` ·
`selectSpriteTransition`) 를 더해 렌더 틱 절대 시간 모델 (ADR-0157) 을 그대로 지켰다 — 그쪽 시험이 floor(틱 × fps ÷ 30) 와 정확히 같음을 본다.

**검증** (Windows MSVC 19.44, windows-msvc, SBX_WARNINGS_AS_ERRORS=ON)
- 구성: `Kinetoryta: PACKAGE mode, version 0.1.0 (Axiontela 0.1.0)` — 캐시 (`KINETORYTA_CACHE_DIR`) 에 둔 패키지 zip (SHA-256 일치).
- Debug 빌드 성공 (경고 없음). 전체 ctest (render_tests_warp 제외) 142 중 141 통과 — unit_client · arch_include_lint · arch_include_lint_selftest
  포함. 실패 1 = `project_doctor` (이 PC 의 데스크톱 앱이 %LOCALAPPDATA% 를 옮겨 둔 팩 캐시 경로 — master 에서도 같은 실패, 애니메이션과 무관).
- RelWithDebInfo (패키지 Release lib 로 매핑): GenesyraTests 빌드 성공 · client 스위트 177 케이스 · 단언 4,560 개 모두 통과.

**남은 일** — Kinetoryta 저장소 · 릴리스 v0.1.0 이 아직 없어 새 PC · CI 의 PACKAGE 구성은 내려받기에서 멈춘다 (ADR-0298 결과).

---

## 2026-12-11 — platform · cmake · tests · docs: 입력을 Afferoryta 패키지로 — 옛 키 표 · XInput · 입력 상태 코드 삭제 (ADR-0297)

**무엇을**
- 지움: `platform/common/Key.cpp`, `platform/windows/{Win32KeyMap,XInputMap}.{hpp,cpp}` · `Win32Gamepad.cpp`, `platform/linux/X11KeyMap.{hpp,cpp}`.
- `Key.hpp` · `Gamepad.hpp` 는 Afferoryta 열거의 별칭 (값 · 키 이름 같음 — 마우스 버튼 이름 "MouseLeft" … 은 `mouseButtonBindingName` 으로 Sandbox 표 유지).
  `InputSystem` 은 Afferoryta `SnapshotBuilder` 어댑터 (공개 API 그대로 — 포커스 전 반복 · 버튼 클릭 수 · 포커스 잃은 뒤 누름은 옛 뜻 유지).
  `GamepadSource` = 창 없는 Afferoryta `InputSystem` + `Win32Backend` (XInput 만), 죽은 영역은 순수 함수 `gamepadFromAfferoryta`.
  Win32Window · X11Window · WaylandInput · MacKeyMap 은 Afferoryta 키 표를 부른다. ActionMap 다시 묶기는 이름 있는 패드 버튼만 본다.
- `afferoryta.lock.json` (0.1.0 Windows x64 · SHA-256, sdks.Axiontela = axiontela.lock.json), `cmake/AfferorytaDependency.cmake` (패키지 consumer/ 사본),
  platform/CMakeLists 가 PACKAGE 로 연결 — Keyboard · Mouse · Gamepad · Event PUBLIC, Input · Platform PRIVATE.
- check_includes: `<afferoryta/…>` 는 platform/common 만 (픽스처 2 개). 자체 시험 기대값 39 → 42 — master 에서 이미 41 (README 에 빠진
  `apps/shell/BadImGui.cpp` 2 건) 이라 표에 그 줄을 더하고 새 픽스처 1 건.
- 시험: test_input (Win32 · evdev 표는 afferoryta:: 로, "모든 키" 검사는 옛 표 범위), test_gamepad (XInput 표 시험 → gamepadFromAfferoryta),
  test_ui_host (GraphicsUI 키 매핑은 옛 표 범위).
- 문서: ADR-0297 (+ README 표), 07-PLATFORM, 15-BUILD (Platform 줄 · 5장 표 · 5.7), 17-SOURCE-MAP, CI 주석.

**왜** — 사용자 요청: Afferoryta 바이너리 패키지로 바꾸고 기존 소스를 삭제한다. ActionMap (settings/input.json) · 창 · PlatformEvent 는 Sandbox 에 남는다.

**검증** (Windows MSVC 19.44, windows-msvc Debug)
- 빌드 성공 (새 경고 없음). unit_platform · unit_uihost 통과 (doctest 56 케이스 · 3129 단언).
- 전체 ctest (render_tests_warp 제외): 142 중 141 통과, studio_gui_smoke 건너뜀 (전과 같음). 실패 1 = `project_doctor` — 위 기록과 같은 이 PC 의 경로 문제 (입력과 무관).
- 실행 확인: `GenesyraServer --scenario ecosystem_small --ticks 60` (tick 60 · 개체 263), `GenesyraClient --headless --frames 30` (Shutdown 정상).
- 확인 못 함: Linux · macOS 소스 (X11Window · WaylandInput · CocoaWindow 쪽) 는 이 기계에서 컴파일하지 않았다. 실제 게임패드 · 한국어 배열 키 수동 확인 안 함.

- Afferoryta v0.1.0 릴리스 (https://github.com/blackvrice/Afferoryta/releases/tag/v0.1.0, 공개 저장소) 게시 뒤, 빈 캐시 (AFFERORYTA_CACHE_DIR) 의 새 구성이
  잠금 파일 URL 에서 받아 SHA-256 을 맞추고 구성 성공.

**남은 일** — Linux · macOS 백엔드 · 패키지 (Afferoryta 0.7.0), 게임 키를 Afferoryta Action · Context 로 옮기기 (새 ADR).


---

## 2026-12-10 — core · cmake · tests · docs: 에셋 DB 훑기 엔진을 Thesoryta 패키지로 — 옛 걷기 · 해시 · 짝짓기 코드 삭제 (ADR-0296)

**무엇을**
- `core/asset/AssetDatabase.cpp` 의 훑기 (`scanImpl`) 를 Thesoryta v0.1.0 `thesoryta::scanDirectory` 로: 옛 폴더 걷기 · 링크/크기 검사 ·
  SHA-256 · .meta 짝짓기 · 같은 id 사본/충돌 판정 · 짝 없는 .meta 코드를 지웠다. 남은 것 (Genesyra 규칙): .meta JSON 을 읽는 외부 사이드카 훅,
  S1 ~ S6 → A1 ~ A5 · 사본 옮기기 (글은 예전 그대로, A5 는 Thesoryta 의 이유를 덧붙임), 프로젝트 경로 규칙 · 대소문자 겹침, 사본 라벨 합치기,
  groups.json 제외, 새 id 겹침 검사 · .meta 쓰기. `randomAssetId` = `thesoryta::AssetId::generate`. 공개 헤더 · .meta 형식은 그대로.
  파일 길이는 351 → 411 줄 — 엔진은 빠졌지만 S → A 변환 · 프로젝트 규칙을 맞추는 코드가 그만큼 든다.
- `thesoryta.lock.json` (Thesoryta 0.1.0 Windows x64 · SHA-256 = 릴리스 .sha256, sdks.Axiontela = axiontela.lock.json 아니면 구성 실패),
  `cmake/ThesorytaDependency.cmake` (패키지 consumer/ 사본), core/CMakeLists 가 PACKAGE 로 연결 · Thesoryta::Registry PRIVATE.
- check_includes: `<thesoryta/…>` 는 core/asset 만 (자체 시험 38 → 39 — 픽스처 2 개, README 합계).
- 문서: ADR-0296 (+ README 표), 15-BUILD (Core 줄 · 5장 표 · 5.5), 17-SOURCE-MAP (AssetDatabase · 연결 도구 줄), 26 A2, CI 주석.

**왜** — 사용자 요청: Thesoryta 바이너리 패키지로 바꾸고 옛 소스를 지운다. render/asset (아틀라스 · PNG 디코드 · GPU 업로드) 과 .sbpkg 는 범위
밖 — Thesoryta v0.1 에 디코더 · GPU 업로드가 없고 .sbpkg → .tpack 은 패키지 형식 변경이라 따로 (ADR-0296 결과) [계획].

**검증** (Windows MSVC 19.44, windows-msvc Debug)
- 빌드 성공. unit · arch 26/26 (첫 실행에서 unit_core 가 한 번 실패, 단독 · 재실행 모두 통과 — 재현 안 됨).
- 전체 ctest (render_tests_warp 제외): 두 번 모두 142 중 141 통과. 실패 1 = `project_doctor` — 이 PC 의 데스크톱 앱이 %LOCALAPPDATA% 를 옮겨 둔 팩 캐시 경로를 프로젝트 밖으로 거절 (master 에서도 같은 실패 — 54 행 기록, 에셋과 무관).
- 실행 확인: samples/dungeon 사본에 `sbx asset scan` (id 3 · 문제 없음) · 새 PNG 를 넣고 `sbx asset import` — 정규형 .meta (id 128 비트) 를
  쓰고 다시 훑으면 id 4 · id 없음 0.

- PR #13 리뷰 반영: 모두 0 인 id (`isAssetId` 가 받는 값) 의 .meta 를 id 없는 에셋으로 보던 것 — Thesoryta 는 nil 을 "id 없음" 으로 보므로
  그 id 에서 만든 대리 id 로 넘긴다 (결과 id 는 .meta 글자 그대로). 시험 `asset: 모두 0 인 id 도 유효한 id 다` (훑기 · 가져오기가 .meta 를
  바꾸지 않음) — 고친 뒤 unit · arch 26/26, 전체 142 중 140 (project_doctor — 위와 같음, unit_editor 의 계층 검색 시간 측정 63.8 ms > 50 ms 가 전체 실행의 부하에서 한 번 — 단독 3 회 반복 통과, 에셋과 무관). Thesoryta 저장소를 공개해 릴리스 패키지를 인증 없이 받는다 (받은 zip 의 SHA-256 = 잠금 파일 확인).

**남은 일** — render/asset · .sbpkg 이전은 새 ADR 로.

---
## 2026-12-10 — core · cmake · tests · docs: 원 충돌 · 스윕 · 속도 명령 계산을 Dynamoryta 패키지로 — 옛 식 삭제 (ADR-0296)

**무엇을**
- 계산을 Dynamoryta v0.1.0 (`dynamoryta/collision/Circle2D.hpp` · `dynamoryta/dynamics/VelocityCommand2D.hpp`) 으로:
  CollisionSystem 의 원-원 밀어내기 식 (`circleOverlapPush`) · `resolveTerrain` 본문 (`resolveCircleTiles` — 통행 불가 판단만 콜백으로 남김),
  ScriptHost `sweep` 의 이차방정식 (`sweepCircle`) · `overlap` 판정 (`circlesTouch`), SimulationWorld `applyPhysicsCommands` 의 Force ·
  Impulse · SetVelocity 식 (`applyVelocityCommand`). 옛 식은 지웠다 — 비교 오라클은 Dynamoryta 저장소의 호환 시험에 있다.
- `dynamoryta.lock.json` (Dynamoryta 0.1.0 Windows x64 · SHA-256, sdks.Axiontela = axiontela.lock.json 아니면 구성 실패),
  `cmake/DynamorytaDependency.cmake` (패키지 consumer/ 사본), core/CMakeLists 가 PACKAGE 로 연결 · Dynamoryta::Physics PRIVATE ·
  RelWithDebInfo/MinSizeRel → Release.
- check_includes: `<dynamoryta/…>` 는 세 .cpp 만 (자체 시험 38 → 39 — 픽스처 2 개, README 합계도 맞춤).
- 문서: ADR-0296 (+ README 표), 15-BUILD (Core 줄 · 옵션 · 5장 표 · 5.6), 01-ARCHITECTURE, 05-WORLD 4.3, 17-SOURCE-MAP, CI 주석.

**왜** — 사용자 요청: 물리를 Dynamoryta 바이너리 패키지로 바꾸고 기존 소스 삭제. Dynamoryta 의 강체 월드는 아직 없어, 지금 엔진이 쓰는 계산을
결과가 같게 옮기는 것부터 (골든을 바꾸지 않는다).

**검증** (Windows MSVC 19.44, SBX_WARNINGS_AS_ERRORS=ON)
- Dynamoryta: 호환 시험 753,114 단언 — 옛 식과 비트 단위 같음 (Debug · Release). 패키지 소비자 시험 (FIND_PACKAGE · LOCKFILE) 통과.
- 이 저장소 Debug CTest 141/143, RelWithDebInfo 145/146 (studio_gui_smoke 는 건너뜀 — 전과 같음). `det_*_golden` · `det_replay_*` ·
  replay_record · client_replay · arch_* 통과 — WorldHash 같음.
- 실패: `project_doctor` — 같은 커밋 master (7c81b5e) 빌드에서도 실패한다 (이 변경과 무관). `sample_playthrough` (Debug) 는 한 번
  클라이언트 실행 시간 초과로 실패했고 (게임 결과 · hash 는 같았다), 단독으로 다시 돌리면 통과 (126 s — master 117 s).

**남은 것**
- Dynamoryta GitHub 저장소 · v0.1.0 릴리스가 아직 없다 — 잠금 파일의 URL 에서 받을 수 없어, 새 PC · CI 는 PACKAGE 구성에서 멈춘다
  (지금은 로컬 캐시에 같은 아카이브를 둬서 빌드). 릴리스를 올린 뒤 CI 로 확인.
- Linux · macOS 는 SOURCE 모드만 (확인하지 않음).

---

## 2026-12-10 — platform · cmake · tests · docs: 오디오를 Sonoryta 패키지로 — 옛 믹서 · WAV 디코더 · 장치 삭제 (ADR-0295)

**무엇을**
- 지움: `foundation/audio/WavDecoder` · `platform/audio/MixerAudioBackend` (IAudioDevice · createSystemAudioDevice) ·
  `WaveOutDevice` · `AudioQueueDevice` · `AlsaDevice` · `NoAudioDevice` (980 줄).
- 더함: `platform/audio/SonorytaAudioBackend` (IAudioBackend — pimpl, 버스 4 개 · 2D 패닝 · 거리 감쇠 · 목소리 상한 · 수명 규칙,
  stop · unload 는 Source::stop 의 4 ms 감쇠 뒤 엔진 자리를 놓는다 — 엔진 목소리 자리 maxVoices × 2) · `decodeSoundAsset`
  (Sonoryta 디코더 + Genesyra 규칙 1 · 2 채널 · 8 ~ 192 kHz · 10 분). GameLaunch 는 장치 백엔드 → 실패하면 Null (그대로),
  시작 로그의 "오디오 null" 고정 글을 실제 백엔드로. PackSounds 는 decodeSoundAsset.
- `sonoryta.lock.json` (Sonoryta 0.1.0 Windows x64 · SHA-256 = 릴리스 .sha256, sdks.Axiontela = axiontela.lock.json 아니면 구성 실패),
  `cmake/SonorytaDependency.cmake` (Sonoryta 저장소 사본), platform/CMakeLists 가 PACKAGE 로 연결 · Sonoryta::Audio PRIVATE ·
  RelWithDebInfo/MinSizeRel → Release. winmm · AudioToolbox · dl 링크는 빠졌다.
- check_includes: `<sonoryta/…>` 는 platform/audio 만 (자체 시험 38 → 39 — 픽스처 2 개, README 합계).
- 시험 test_audio_output: 옛 믹서 자리를 `SonorytaAudioBackend(Output::Offline)` 로. 바뀐 기대 (의도한 동작 차이):
  마스터 리미터 (1 × 4 목소리 → −0.3 dBFS 를 넘지 않는다 — 옛 1.0 자르기), 볼륨 · 버스 볼륨 바꿈은 한 블록에 걸쳐 이어진다
  (다음 블록에서 0.0625 · 0.25), 리샘플 시험은 리미터 아래 크기 (0 · 0.25 · 0.5), stop 은 감쇠 (첫 프레임 > 0, 192 프레임 뒤 0 — 새 확인).
- 문서: ADR-0295 (+ README 표), 07-PLATFORM 7장, 15-BUILD (5장 표 · 5.5 · Foundation 줄), 17-SOURCE-MAP, 26-ASSET-PIPELINE, CI 주석.

**왜** — 사용자 요청: 바이너리 패키징해서 Sandbox 를 Sonoryta 로 바꾸고 기존 소스는 삭제. Sonoryta 저장소를 공개로 돌리고 v0.1.0
릴리스 (패키지 · 심볼 · .sha256) 를 낸 뒤 그 URL · SHA-256 을 잠갔다 (Axiontela · Nexoryta · Serivexa 와 같은 방식).

**검증** (Windows MSVC 19.44, i7-14700K)
- 구성: Sonoryta 패키지를 GitHub Release 에서 받아 SHA-256 확인 (익명 다운로드 해시 = be607a9d…173e).
- Debug 빌드 경고 0 (StbImpl.cpp C4819 는 전부터). check_includes 실제 트리 920 파일 위반 0 · 픽스처 39.
- Debug CTest 143 개: 141 통과. unit_editor 는 전체 실행 중 62 초에 실패 → 혼자 다시 돌리면 통과 (12 초, 98/98 — 부하).
  project_doctor 실패는 오디오와 무관 — 이 세션의 %LOCALAPPDATA% 가 앱 가상화 폴더라 `sbx install` 이 '..' 경로를 거절 (전에도 제외).
  studio_gui_smoke 는 건너뜀 (전과 같음). 콘솔 코드 페이지 949 에서는 한국어 출력 정규식 시험 다수가 실패한다 — chcp 65001 로 돌렸다.
- unit_platform 27/27 · 1432 단언 (오디오 7 경우 포함).
- CI 와 같은 SBX_WARNINGS_AS_ERRORS=ON (/WX) RelWithDebInfo 전체 빌드 (607) 통과, GenesyraTests 1270/1270 경우 · 2,056,766 단언.
- 실제 장치: GenesyraClient --frames 120 → Sonoryta WASAPI 장치 열림 (48000 Hz · 2 채널 · 주기 480 프레임), 종료 0. --no-audio 면 "오디오 null".

**남은 것**
- Linux · macOS: Sonoryta 0.1 에 출력 장치 · 패키지가 없다 — SOURCE 모드로 빌드하고 앱은 Null (소리 없음). 옛 ALSA · AudioQueue 출력은 되돌림.
- 귀로 듣는 확인 (팩 소리 · 패닝 · stop 감쇠) 은 수동 QA. Sonoryta CI 는 결제 문제로 아직 한 번도 돌지 않았다.

---
## 2026-12-10 — core · cmake · docs: ECS 구현을 Cytoryta 패키지로 — 옛 구현 삭제 (ADR-0295)

**무엇을**
- `core/ecs/` 의 EntityManager · Component · ComponentPool · Registry · EntityCommandBuffer 의 .cpp 를 지우고, 헤더를 `sbx::ecs` 이름만
  잇는 전달 층으로: `using cytoryta::…` · `SBX_COMPONENT` → `CYTORYTA_COMPONENT` · `Registry` = `cytoryta::World` + `tryRead` · `read` ·
  `adoptPool` · `accessGuard` · `EntityCommandBuffer` = `cytoryta::CommandBuffer` 감싸기 (`EcbApplyStats` 그대로). 남은 구현: `Hint` (게임 값),
  ComponentCatalog, DynamicComponent (풀을 `cytoryta::ComponentPoolBase` 위로 — clone · copyValue · reserve · memoryBytes 더함).
- `ComponentFlags::WorldState` → `Singleton` (같은 비트) — 5 곳.
- `cytoryta.lock.json` (Cytoryta 0.1.0 Windows x64 · SHA-256, sdks.Axiontela = axiontela.lock.json 아니면 구성 실패),
  `cmake/CytorytaDependency.cmake` (패키지 consumer/ 사본 — 바이트 같음), core/CMakeLists 가 PACKAGE 로 연결 · Cytoryta::World · Command PUBLIC ·
  RelWithDebInfo/MinSizeRel → Release.
- 문서: ADR-0295 (+ README 표), 15-BUILD (옵션 · Core 줄 · 5장 표 · 5.5), 01-ARCHITECTURE (Core 줄), 17-SOURCE-MAP (core/ecs · 연결 도구 줄).

**왜** — 사용자 요청: Cytoryta 를 바이너리 패키지로 만들어 Sandbox 가 쓰게 하고, 기존 소스는 지운다 (ADR-0292 · 0293 · 0294 와 같은 방식).

**검증** (Windows MSVC 19.44, windows-msvc 프리셋)
- Debug 전체 빌드 통과. CTest 143 개 중 100 통과 — 같은 기계에서 origin/master (7c81b5e) 빌드는 99 통과. 실패 43 개는 둘이 같은 이름이다
  (표본 · 프로젝트 · 스튜디오 e2e — 이 기계의 콘솔 코드 페이지로 서버 출력이 깨져 CMake 정규식이 맞지 않는 것 등, ECS 와 무관).
  unit_ecs · property_ecs · unit_core · unit_persist · unit_network · unit_script 통과.
- WorldHash: 표본 · 리플레이 9 실행 (campfire t2701 · dungeon t134 · mana_regen t1801 · omok t53 · orbs t118 · tictactoe t39 ·
  playthrough · replay_record t3691 · client_replay t120) 의 tick · hash 가 origin/master 빌드와 같다.
- RelWithDebInfo (패키지의 Release lib) 전체 빌드 통과 · unit_ecs · property_ecs · unit_core · unit_persist · unit_network · unit_script · unit_content 7/7.
- Cytoryta v0.1.0 릴리스 (https://github.com/blackvrice/Cytoryta/releases/tag/v0.1.0) 게시 뒤, 빈 캐시 (CYTORYTA_CACHE_DIR) 의 새 구성이 잠금 파일 URL 에서 받아 SHA-256 을 확인하고 find_package 한다.

**남은 것**
- Linux · macOS Cytoryta 패키지.
- `view.each` 가 구조를 잠그는 차이 — 지금 시험에서 걸린 곳은 없지만 새 코드는 each 안 구조 변경을 ECB 로.

## 2026-12-10 — core · cmake · tests · docs: 컴포넌트 바이너리 와이어를 Serivexa 패키지로 — 옛 코덱 삭제 (ADR-0294)

**무엇을**
- `core/serialization/BinaryCodec.hpp` 의 구현을 Serivexa v0.1.0 (`serivexa::binary::legacy`) 로: 옛 ByteWriter · ByteReader ·
  BinaryWrite/ReadVisitor 를 지우고 `binaryWrite` · `binaryRead` (내장 · 동적 컴포넌트 공통 — ComponentCatalog 도) 가 Serivexa Archive 를
  쓴다. 남은 것: EntityRefCodec · 다리 (FieldBridge — EntityId 변환) · Vec2/Vec2i TypeAdapter. 284 → 143 줄.
- `serivexa.lock.json` (Serivexa 0.1.0 Windows x64 · SHA-256 = 릴리스 .sha256 과 확인, sdks.Axiontela = axiontela.lock.json 아니면 구성 실패),
  `cmake/SerivexaDependency.cmake` (패키지 consumer/ 사본 — 바이트 같음), core/CMakeLists 가 PACKAGE 로 연결 · Serivexa::Binary PUBLIC ·
  RelWithDebInfo/MinSizeRel → Release.
- check_includes: `<serivexa/…>` 는 core/serialization 만 (자체 시험 37 → 38 — 픽스처 2 개, README 합계도 맞춤).
- 시험 `tests/unit/network/test_serivexa_binary.cpp`: 옛 코덱을 기준 (reference) 으로 안에 두고 엔진 컴포넌트 27 종 × 무작위 값 ×
  EntityRefCodec 있음/없음 — 쓰기 바이트 · 변형 입력의 수용/거절 · 받은 값. 동적 컴포넌트 (필드 종류 전부) 도.
- 문서: ADR-0294 (+ README 표), 15-BUILD (Core 줄 · 5장 표 · 5.4), 01-ARCHITECTURE (Core 줄 · 금지 헤더), 09 5장, 08 (폴더 표), 17-SOURCE-MAP
  (BinaryCodec · 연결 도구 줄), CI 주석.

**왜** — 사용자 요청: Serivexa 로 바이너리 완전히 전환. 첫 단계 PR #8 (`SBX_USE_SERIVEXA`, 기본 OFF) 은 master 가 아닌
feature/axiontela-integration 에 병합돼 master 에 없었다 — 그 다리 · 시험을 master 위로 옮겨 유일한 구현으로 (ADR-0292 · 0293 과 같은 방식).

**검증** (Windows MSVC 19.44)
- ci-werror (/WX) Debug CTest 142/142 (다리 고친 뒤 다시) · RelWithDebInfo 145/145 (첫 다리 — project_doctor 제외, 전과 같음).
  골든 · 리플레이 (`det_*_golden` · `det_replay_*` · replay_record · client_replay) 통과 — WorldHash 같음.
- 동등성 시험: 2160 개 쓰기 바이트 같음, 변형 54000 개 중 둘 다 받음 22448 · 둘 다 거절 31552 (어긋남 0). 동적 컴포넌트도 같음.
- 서버 전용 구성 (새 폴더, RelWithDebInfo /WX) 빌드 · `--version` · random_walk_1k 60 틱 · `sbx check` 통과. check_includes 0 · check_docs 0.
- sbx_bench net.* (Release, 같은 PC, master 93462a8 워크트리 ↔ 이 변경, 번갈아 3 회 — 측정값): 첫 다리 (Archive::field — 필드마다 오류 경로를
  std::string 으로 쌓는다) 는 스냅숏 만들기가 느렸다 (1 명 · 전체 중앙값 18.9 → 33.6 ms, 4 명 · 화면 8.1 → 14.1 ms). 다리를 write · read 로
  바꾼 뒤 17.3 → 15.6 ms · 7.4 → 5.8 ms · 16 명 전체 198.9 → 160.9 ms (편차 안 — 같거나 빠름). 클라이언트당 바이트 · late_join 은 모든 경우 같다.

**남은 일** — Linux · macOS 는 잠금 파일에 없다 (SOURCE 모드 — ADR-0279). JSON 직렬화 (JsonVisitor) 를 Serivexa 로 옮길지는 새 ADR.

## 2026-12-09 — network · external · tools · docs: 전송 구현을 Nexoryta 패키지로 — 옛 구현 · external/enet 삭제 (ADR-0293)

**무엇을** — `network/transport/` 의 LoopbackTransport · SimulatedTransport · EnetTransport 를 Nexoryta v0.1.0 바이너리 패키지
(`nexoryta.lock.json` — GitHub Release 의 Windows x64 ZIP · SHA-256) 를 감싼 pimpl 어댑터로 바꾸고 옛 구현 · `external/enet` · `sbx_enet` 을
지웠다. 공개 헤더 (`sbx::net`) 는 그대로라 ServerHost · ClientSession · 앱 · 시험은 바뀌지 않는다. 변환은 `NexorytaInterop` 한 곳
(DisconnectReason · 채널 값 static_assert, 오류 → kLastErrorCode 밖은 IoError). `--net-sim` 은 Genesyra 의 해석 · 글을 그대로 두고 흉내만
Nexoryta (`LegacyTransportBridge` 로 아무 Genesyra 전송이나 감싼다). `cmake/NexorytaDependency.cmake` 는 Nexoryta 패키지의 사본, 잠금 파일의
Axiontela 판이 `axiontela.lock.json` 과 다르면 구성이 멈춘다. check_includes: `<nexoryta/…>` 는 network/transport 만, `<enet/…>` 는 어디서도
(패턴 앞에 `^` — `<nexoryta/enet/…>` 가 enet 패턴에 걸리던 것), 자체 시험 35 → 37 (NexorytaOk · BadEnet(transport) · BadNexoryta).

**고친 것 (시험이 잡음)** — 포트를 이미 쓰면 ENet 어댑터가 Nexoryta 의 영어 글만 내 `tests/net/net_smoke.cmake` 의 다른 포트 재시도
("UDP 포트를 열지 못했습니다") 가 걸리지 않았다 — 옛 글 · 코드 (IoError) 로 되돌리고, `--net-sim` 으로 감싸도 안쪽 오류를 그대로 돌려준다
(서버를 같은 포트로 두 번 띄워 두 경로 모두 같은 줄인 것을 봤다).

**검증** (Windows 11 · MSVC 19.44 · windows-msvc Debug, 새 빌드 폴더 — 패키지를 GitHub Release 에서 받음)
- 전체 ctest 단독 실행: 143 중 142 통과. 실패 1 = `project_doctor` — master (90043c9) 의 같은 실행에서도 실패 (이 기계의 Claude 데스크톱
  앱이 MSIX 가상화한 %LOCALAPPDATA% 경로가 팩 경로 검사에 걸린다 — 이 변경과 무관). 고친 뒤 `-L "net|arch"` 16 개 통과.
- unit_network · net_convergence · net_server_probe_smoke · _project · studio_test_session · platform_e2e · replay_record · server_* 통과.
- 확인하지 않음: Linux · macOS (Nexoryta 패키지가 아직 없다 — SBX_NEXORYTA_MODE=SOURCE 로 가능해야 하나 빌드하지 않았다), RelWithDebInfo ·
  Release 구성, CI (이 PR 의 실행이 본다).

## 2026-12-09 — tests · docs: studio_gui_smoke 가 ImGui 배치 파일 대신 GraphicsUI 작업 공간을 본다 (CI 빨강)

**무엇을** — `tests/project/studio_gui_smoke.cmake` 의 마지막 검사가 ImGui 셸의 `studio/layouts/*.ini` 와 그 안의 `[Window][목록]` 같은
줄을 찾았다. ImGui 는 지웠고 (ADR-0289) 배치는 `.guidock` 이며 사용자가 배치를 바꿨을 때만 쓴다 (열기만 해서는 만들지 않는다 —
`StudioApplication::saveGuiWorkspaceLayout`, ADR-0290). 그래서 CI (CI=true 라 창을 띄운다) 에서만 "끝날 때 배치를 저장하지 않았다" 로
실패했다 — d0de84d 부터 PR #5 · #6 · master 24e755f. 이제 워크스페이스 실행 로그의 "GraphicsUI 작업 공간 (… 그룹 N · 패널 M)" 에서 N · M ≥ 1
을 본다. 저장 · 복원은 test_layout_service · CTest studio_layout 이 맡는다. 13-TESTING · 28-CREATOR-UX-GATES 의 설명도 고쳤다.

**검증** — 정규식을 `cmake -P` 로: CI 로그의 실제 줄 (그룹 4 · 패널 22) 은 맞고, Dock 줄 · 그룹 0 · 패널 0 은 아니다. 로컬 ctest 는 CI 가 아니라
건너뜀 (창을 띄우지 않는다 — 스크립트 구문은 통과). 실제 창 실행은 이 PR 의 CI 가 본다.

## 2026-12-09 — apps · uihost · tests · docs: GPU 층이 설정 폰트로 그린다 · 가득 찬 그림 저장소는 썸네일을 읽지 않는다 (PR #6 리뷰)

**무엇을**
- 글꼴 (리뷰 P2): `--font` · client.json fonts 로 다른 글꼴을 주면 글자는 그 사슬로 재고 GPU 층은 OS 기본 가족 (FontId 1) 으로 그려 캐럿 ·
  선택 · 누르기 위치가 어긋났다. `readFontFamilyName` ('name' 표 — nameID 16 > 1, Windows UTF-16BE 영어 > 다른 언어 > Mac Roman, ttcf 는
  첫 글꼴) 으로 사슬 첫 파일의 가족을 읽어 `GraphicsUiGpuLayer::useFont` 가 새 FontId 로 등록하고 (같은 가족은 다시 쓴다 — FontId 는 한 번
  등록하면 바뀌지 않는다), `DisplayListComposer::setTextFont` 가 DrawText 의 글꼴 1 을 그 id 로 바꾼다. 가족을 못 읽거나 설치되지 않아
  등록이 실패하면 기본 글꼴로 그리고 GuiWindowHost 가 잼도 기본 글꼴 파일로 다시 맞춘다 (경고 로그) — 재는 글꼴과 그리는 글꼴이 늘 같다.
- 썸네일 (리뷰 P2): 그림이 `kMaxImages` (1024) 개 차면 `thumbnail()` 이 새 키를 매 frame 읽고 줄인 뒤 버렸다. 이제 가득 찼고 없는 키면
  읽지 않고 빈 핸들 (실패로 기억하지 않는다 — 자리가 나면 다시 읽는다). 있는 키 · 새 판은 그대로.

**왜** — PR #6 Codex 리뷰 두 건 (apps/shell/GraphicsUiGpuLayer.cpp · uihost/GuiImageStore.cpp).

**검증** (Windows MSVC 19.44, ci-werror /WX Debug)
- 새 시험: 'name' 표 합성 (16 우선 · 언어 · 플랫폼 · 서로게이트 · 잘린 표 · 없는 파일) · 시스템 글꼴 가족 = systemUiFonts 가족,
  합성기 setTextFont (글꼴 1 만 · frame 을 넘어 유지), 저장소 가득 참 (새 키 3 frame 읽기 0 · 있는 키 · 새 판 · remove 뒤 다시 읽음),
  render.gpu useFont (기본 id 1 · 빈 경로 · 없는 파일 · 설치 안 된 가족 → 기본 · 다른 설치 가족 (Segoe UI) → 새 id, 다시 같은 id, 그리기 성공).
- CTest 142/142 (project_doctor 제외 — 이 PC 환경 문제, 전과 같음) · sbx_render_tests 699 단언 · Debug Layer 경고 0.
  check_includes 0 · check_docs 0. 시뮬레이션은 건드리지 않았다 (골든 그대로).

**남은 일** — 설치되지 않은 글꼴 파일 (사슬 첫 파일이 앱 동봉 글꼴) 은 SdkRenderer 가 파일 등록을 지원할 때까지 기본 글꼴로 그리고 잰다.

## 2026-12-09 — foundation · cmake · docs: Axiontela 를 유일한 구현으로 — 옛 foundation 구현 삭제 (ADR-0292)

**무엇을**
- `SBX_USE_AXIONTELA` 옵션 · 헤더 17 개의 `#else` 옛 구현 · 그 .cpp 10 개 (types/Error · assert/Assert · log/Log · hash/Sha256 · version/SemVer ·
  text/TextPosition · io/FileIo · io/Console · io/AppPaths · job/JobSystem) 를 지웠다. 헤더는 `sbx::` 이름으로 전달만 (머리 설명은 남김).
  `core/simulation/System.hpp` 는 JobSystem 을 늘 include (using 선언은 전방 선언할 수 없다).
- 언제나 `axiontela_dependency` (기본 PACKAGE — `axiontela.lock.json` v0.1.0 · SHA-256, SYSTEM · SOURCE 는 `SBX_AXIONTELA_MODE`).
  패키지에 Debug · Release 만 있어 RelWithDebInfo · MinSizeRel → Release (`MAP_IMPORTED_CONFIG_*` — 없으면 Debug /MDd 가 골라진다).
- GenesyraFoundation 에 남은 구현: audio/WavDecoder · diag/Scrub · diag/Report. Threads · shell32 는 Axiontela 타깃이 가져온다.
- 문서: ADR-0292 (+ README 표), 15-BUILD 3장 옵션 · 5장 표 · 5.2 (갱신 절차), 01-ARCHITECTURE 2장 표, 17-SOURCE-MAP (전달 헤더 · 연결 도구 줄),
  09-SERIALIZATION (FileIo 경로), CI 주석.

**왜** — PR #4 가 master 에 들어왔고 (c888949 — 기본 OFF, ON · OFF 결과 같음) Axiontela v0.1.0 릴리스가 공개됐다. 두 구현을 같이 두면 고칠
곳이 둘이고 구성마다 도는 쪽이 다르다. 사용자 요청: 기본으로 Axiontela 바이너리 패키지 · 기존 구현 제거.

**검증** (Windows MSVC 19.44)
- 빈 캐시에서 구성 — https 로 Axiontela-0.1.0-windows-x64-msvc.zip 을 받아 SHA-256 확인 · `find_package(Axiontela 0.1.0 EXACT)`.
- ci-werror (/WX) Debug CTest 142/142 · RelWithDebInfo 145/145 (project_doctor 제외 — 이 PC 환경 문제, 전과 같음). 결정론 골든 · 리플레이
  (`det_*_golden` · `det_replay_*` · replay_record · client_replay) 통과 — 골든 WorldHash 같음.
- 서버 전용 구성 (새 폴더) 빌드 · `--version` · random_walk_1k 60 틱 · `sbx check` 통과. check_includes 0 · check_docs 0.
- sbx_bench (Release, 같은 PC, 옛 구현 d0de84d ↔ 이 변경, 번갈아 2 회씩 — 측정값): 지표 189 개의 변화 중앙값 -0.9 %, 실행 간 편차 안.
  sim.ecosystem ecosystem_50k avg 20.94 · 20.80 ms → 20.80 · 20.80 ms, ecosystem_10k 3.31 · 3.29 → 3.30 (옛 첫 실행 3.87 은 예열 편차),
  ecs.iterate 50k×1 2.49 · 2.24 → 2.23 · 3.98 ns (둘째 실행만 튐 — ECS 는 foundation 을 거치지 않는다).

**남은 일**
- core/random/CounterRng · ByteWriter/Reader · platform/process 의 전달 [계획].
- Linux · macOS 패키지 검증 (ADR-0279 — 장치가 생기면).

---

## 2026-12-09 — uihost · apps · tests · docs: Player 홈 · 오류 화면 스크롤 (PR #5 리뷰, ADR-0288 의 빠진 점)

**무엇을**
- `uihost::IUiScreen::scrolls()` (기본 없음) — UiHost 가 배치 때 `gui::arrangeLayout(…, scrolls)` 로 스크롤 영역의 내용을 옮긴다 (GraphicsUI
  LayoutScroll — 맞힘 상자는 조상에 잘린다).
- `PlayerScreen` (홈 · 오류): 본문 열 (Column) 이 스크롤 영역 — 범위 = 열 안 내용의 아래 끝 - 열 상자의 아래 끝, 휠 (뿌리 — 한 칸 48),
  포커스가 열 안의 다른 부분으로 옮겨 가면 그 상자가 보이게 (바뀐 때만 — 휠로 옮긴 자리를 되돌리지 않는다), 스크롤 중 열에 잘라
  그리기 (알림 카드 위로 비치지 않게). 화면 모드가 바뀌면 맨 위부터.
- 시험 `test_player_mode` "PR #5 리뷰" — 900×480 창 · 최근 게임 10 줄: 마지막 [빼기] 가 창 밖 → 휠로 끝까지 → 창 안 · 그 자리를 맞히면
  그 줄, 맨 위로 되돌린 뒤 포커스를 옮기면 따라간다.

**왜** — 리뷰 (PR #5): 예전 ImGui PlayerScreens 는 BeginChild 로 스크롤했는데 GraphicsUI 화면 (ADR-0288) 은 아니었다 — 작은 창 · 큰 UI 배율 ·
긴 오류 자세히에서 줄 · 단추가 창 밖에 남아 누를 수 없었다. 첫 시도 (뿌리를 스크롤) 는 뿌리 열이 본문 열 상자를 창 높이로 줄여 옮긴 줄의
맞힘 상자가 0 이 됐다 — 본문 열을 스크롤 영역으로.

**검증** — ci-werror Debug 빌드, 스위트 client 176/176, Debug CTest 142/142 (project_doctor 제외).

**남은 일** — 스크롤 막대 (보이는 표시) 없음 · PageUp/PageDown 없음. 실제 창 QA.

---

## 2026-12-09 — cmake: Graphics 패키지를 푼 시각으로 (CI "still dirty after 100 tries")

**무엇을** — `cmake/SbxGraphicsPackage.cmake` 가 ZIP 을 `file(ARCHIVE_EXTRACT … TOUCH)` 로 푼다.

**왜** — PR #5 의 windows-msvc 잡이 `ninja: error: manifest 'build-Debug.ninja' still dirty after 100 tries` 로 멈췄다. ZIP 의 시각은 시간대 없는
지역 시각이라 KST 에서 만든 패키지를 UTC 러너에서 풀면 설정 파일 (GraphicsUIConfig.cmake 등 — 구성 의존 파일) 이 9 시간 미래가 되어,
ninja 가 build.ninja 를 다시 만들어도 늘 더 오래돼 보인다. 로컬 (같은 시간대) 에서는 드러나지 않았다.

**검증** — 빈 캐시 구성으로 푼 파일 시각 = 푼 시각, CI 재실행.

**남은 일** — 없음 (업스트림 패키지 도구는 그대로 — 소비자가 시각을 믿지 않는다).

---

## 2026-12-09 — cmake · external · tools · tests · docs: GraphicsSDK · GraphicsUI 를 바이너리 패키지로 (ADR-0291)

**무엇을**
- 새 `cmake/SbxGraphicsPackage.cmake` (루트에서, GUI 구성만): 고정 ZIP `GraphicsUI-1.0.0-windows-x64-60f65b7e7d06-sdk-0.0.1-9df433f55b25`
  (이 저장소의 GitHub Release, SHA-256 `eeae523c…3601f`) 을 받아 `.cache/graphics/` 에 푼다 (임시 이름 → 이름 바꾸기 — 동시 구성에 안전).
  `find_package(GraphicsSDK 0.0.1 EXACT)` · `find_package(GraphicsUI 1.0.0 EXACT COMPONENTS SdkRenderer)` (그 prefix 만), RelWithDebInfo ·
  MinSizeRel → Release, 렌더러에 `SBX_HAS_GRAPHICS_UI_SDK=1`. 선택 `SBX_GRAPHICS_PACKAGE_ZIP` · `SBX_GRAPHICS_PACKAGE_DIR` · `SBX_GRAPHICS_CACHE`.
  Windows x64 MSVC 밖의 GUI 구성은 prefix 를 주지 않으면 멈춘다.
- `SbxGxml` 은 패키지의 `share/GraphicsUI/compilers` 를 쓴다. 경계 규칙 · 서버 전용 검사 · 앱 셸 · render 시험은 가져온 타깃 이름
  (`GraphicsUI::Core` · `GraphicsSDK::Core` · `GraphicsUI::SdkRenderer`). 중첩 구성 시험 (arch_*) 은 바깥 prefix 를 `SBX_GRAPHICS_PACKAGE_DIR` 로.
- 지움: `external/graphics-sdk` · `external/graphics-ui` · `external/vulkan-headers` (241 파일), `tools/vendor_graphics_{sdk,ui}.py`,
  `cmake/SbxGraphics{Sdk,Ui,UiSdk}.cmake`, 옵션 `SBX_SYSTEM_GRAPHICS_SDK`.
- 업스트림 (사용자 결정 — 패키지는 업스트림에서): GraphicsSDK `9df433f5` (`tools/windows_combined_package.py` — D3D12 + Vulkan · Debug `d` +
  Release 한 prefix), GraphicsUI `60f65b7e` · `d7ba56b9` (`tools/package_windows_sdk_renderer.py` — 그 SDK ZIP 위에 EXTERNAL 로 Core · SdkRenderer ·
  컴파일러, `GraphicsUI::SdkRenderer` export). GraphicsUI 소스는 `6a74c49` → `31d5e932`+ (공개 헤더는 더하기뿐 — Genesyra 코드 그대로).
- 문서: ADR-0291 (새) · ADR-0169 Superseded · ADR-0174 · 0256 공급 부분 대체 · adr/README · 15-BUILD (옵션 · 타깃 · 5 장 · 5.1 갱신 절차) ·
  17-SOURCE-MAP · 01-ARCHITECTURE · 06-RENDERING · AGENTS.md (타깃 이름) · graphics-ui-refactor/DEPENDENCY_CONTRACT · external/README · CI 주석.

**왜** — 사용자 결정 (2026-12-09): "바이너리로 바꾸도록 Graphics UI 와 SDK 같이 … 일단 Window 만". 업스트림의 빌드 정의를 따라 하는 소스 목록
(CORE_SOURCES · SDK_RENDERER_SOURCES) 과 수백 파일의 사본 갱신을 없애고, 새 빌드 폴더가 두 라이브러리를 다시 컴파일하지 않게.

**검증** — 업스트림: SDK 패키지 · UI 패키지 모두 공백 경로로 옮긴 소비자 Debug · Release PASS (UI 1.0.0 · SDK 0.0.1 · d3d12+vulkan, 설치된 gxmlc 로
만든 헤더 컴파일). Genesyra: 빈 빌드 폴더 `build/ci-werror` (windows-msvc · /WX, `SBX_GRAPHICS_PACKAGE_ZIP` — Release 가 올라가기 전) 구성 ·
Debug 빌드 · CTest 142/142 · RelWithDebInfo 빌드 · CTest 145/145 (project_doctor 제외 · studio_gui_smoke 는 창이 있어야 — Skipped), 서버 전용 구성 · 빌드 · 실행 (패키지를 받지 않는다 — headless 검사 통과), 빈 캐시 구성이 Release URL 에서 받아 해시 확인 · 풀기, check_includes ·
check_docs.

**남은 일** — Vulkan · Linux · macOS 패키지 없음 (Windows 의 Vulkan 경로는 패키지에 있으나 미검증, ADR-0279). 실제 창 QA. 업스트림 패키지 갱신은
15-BUILD 5.1.

---

## 2026-12-09 — editor · apps · tests · docs: 예전 ImGui 설정 옮기기 (UI-R10-04, ADR-0290)

**무엇을**
- Studio 가 시작할 때 (안전 모드 · 더 새 studio.json 이 아니면) 한 번: `LayoutService::retireLegacyLayouts()` — studio/layouts/*.ini (ImGui 창
  배치) → *.ini.old (지우지 않는다 · 그 이름은 프리셋에서 시작), `removeStudioSetting(studio.json, "windows")` — ImGui 셸의 켜진 창 키만
  지운다 (다른 키 그대로 · 없으면 쓰지 않음 · 더 새 판이면 Unsupported). 둘 다 로그 한 줄.
- LayoutService 는 .guidock 만 — ImGui 텍스트 API (`isLayoutText` · `fileFor` · `loadActive` · `save` · `saveAs` · `kMaxBytes`) 삭제,
  `select` → `Expected<void>`, `names()` 는 .guidock 이 있는 이름만. 레이아웃을 열 때의 "예전 .ini 는 쓰지 않는다" 알림 삭제.
- StudioSettings: `windows` 대신 `legacyWindows` (있다는 것만 — 값 검사 · 경고 없음). StudioShell: `openWindowNames` · `applyWindowNames` ·
  `presetSetsView` 삭제 (쓰는 곳 없음). `--layout` 도움말은 .guidock.
- 시험: test_layout_service (이름 · 고르기 · 기억 · 목록 · 안전 모드, .ini → .ini.old 한 번 · .old 바꾸기 · .guidock 그대로, removeStudioSetting),
  test_studio_shell 의 "windows" 왕복 삭제, CTest studio_layout 5 단계 (헤드리스 Studio — .ini.old · "windows" 지움 · 다른 키 그대로 · 다음
  실행은 옮기지 않음).
- 문서: ADR-0290 (새) · ADR-0114 일부 Superseded · adr/README · 25-STUDIO-ARCHITECTURE 4장 · 15-BUILD · 13-TESTING · 17-SOURCE-MAP · 29-STUDIO-UI ·
  overview/FEATURE_MATRIX F-133 · MANUAL-QA · graphics-ui-refactor (TASK_REGISTRY R10-04 Done — 54 / 81 · CURRENT_STATUS · FEATURE_MATRIX ·
  MIGRATION_GUIDE · phases/UI-R10).

**왜** — ImGui 를 지운 뒤 (ADR-0289) 읽는 코드가 없는 ImGui 설정이 사용자 폴더에 조용히 남고, LayoutService · StudioSettings 에 그 형식의 API ·
검사가 남아 있었다. GUIDOCK 으로 바꾸기는 하지 않는다 (창 이름 · 픽셀 → 패널 ID · 비율 — 프리셋보다 낫다는 보장 없음).

**검증** — Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외 — unit_editor · unit_client · studio_layout), 서버 전용 빌드,
check_includes · check_docs.

**남은 일** — 전체 회귀 · 사용자 시나리오 · 배포 빌드 (UI-R10-05). 실제 창은 QA Q-08 · Q-09, Vulkan · Metal 미검증.

---

## 2026-12-08 — apps · render · theme · external · tools · tests · docs: ImGui 라이브러리 삭제 (UI-R10-02 · 03, ADR-0289)

**무엇을**
- 지움: `apps/shell/ImGuiLayer` · `GraphicsUiImGuiBridge` · `GraphicsUiPresenter`, `render/imgui/ImGuiRenderer` · `shaders/imgui.hlsl` (내장
  셰이더 표 · Vulkan 생성 SPIR-V · 원본 SHA-256 · 생성기 항목), `theme/imgui` (GenesyraImGuiTheme), `external/imgui` (sbx_imgui), 시험
  `test_imgui_layer` · `tests/render/test_imgui` · 브리지 케이스 둘 · "ImGui 와 같은 값" 케이스.
- `GuiWindowHost` 는 GPU 층 하나 — 대체 길 · `imgui()` · `GENESYRA_GUI_BRIDGE` 없음 (층이 없거나 실패하면 바탕만 · UI 없이).
  `UiRenderer::render(layer)`, `GraphicsUiGpuLayer::create(device)`, `GpuLayerFrame` 에 ImTextureID 없음.
- GPU 층 시험 (`test_graphics_ui_layer`) 을 TextureOverlayPass 하나로 — 곱하지 않은 알파 · 글자 (DirectWrite) · 그림 · 크기 바꾸기.
- CMake: 링크 규칙 · 헤드리스 GUI 타깃 목록에서 imgui · sbx_imgui · GenesyraImGuiTheme 을 뺐다. GenesyraIDE · GenesyraHub · Render · 시험의
  sbx_imgui 링크 제거. check_includes: ImGui 헤더는 어디서도 (위반 `imgui`), 픽스처 `apps/shell/BadImGui.cpp` 추가 · `theme/imgui/ThemeOk.cpp`
  제거 (자체 검사 35).
- 문서: ADR-0289 (새) · ADR-0008 · 0023 Superseded · 0249 · 0285 일부 Superseded · adr/README · AGENTS.md 경계 · 17-SOURCE-MAP · 06-RENDERING 10장
  (이력 표시) · 15-BUILD · ide/DEPENDENCY_CONTRACT · external/README · graphics-ui-refactor (TASK_REGISTRY R10-02 · 03 Done · CURRENT_STATUS ·
  FEATURE_MATRIX 4장 · ARCHITECTURE · QA_CHECKLIST Q-08 · phases/UI-R10). 코드 주석의 "ImGui 와 같은 …" 같은 이력 문장은 그대로 두었다.

**왜** — 사용자 결정 (2026-12-08): ImGui 대체의 남은 단계를 끝까지. ADR-0288 뒤 ImGui 는 IDE · Hub 의 대체 길과 그 시험만 썼다.

**검증** — Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), 서버 전용 구성 · 빌드, check_includes (0) · check_docs.

**남은 일** — 설정 옮기기 (UI-R10-04 — 예전 `.ini` 레이아웃 · studio.json "windows"), 전체 회귀 (UI-R10-05). 실제 창은 QA Q-08 · Q-09,
Vulkan · Metal 미검증.

---

## 2026-12-08 — apps · tests · tools · docs: 게임 런타임 UI · 게임 창을 GraphicsUI 로 (UI-R7-01, ADR-0288)

**무엇을**
- 게임 창의 UI frame = `appshell::GuiWindowHost` (게임 창 모드 `GameLayer` — 렌더러의 GPU 층, 글꼴 파일 재기, 배율 = DPI × client.json
  uiScale). `GameConfig::ui` 가 `GuiWindowHost*` 가 되고 GameApp 의 프레임에서 ImGuiLayer 가 빠졌다: 호스트 캡처 → 게임 UI 길 → 게임 UI ·
  스크립트 글자 → 호스트 화면 (Studio · Player) → endFrame → `IFrameRenderer::render(time, world, GpuLayerFrame*)`.
- `ClientRenderer`: ImGui 렌더러 없음 — GPU 층을 ImGui 없이 만들고 월드 패스 뒤 `TextureOverlayPass` 로 덮는다. `attachImGui` · `detachImGui`
  삭제, 통계 줄 "UI: GraphicsUI 층 W×H · Draw N".
- 게임 UI 그리기 `GameUiCommandRenderer` (IUiRenderer → PushClip · FillRect · DrawText) · 스크립트 글자 `scriptOverlayCommands`
  (`apps/client/ui/GameUiGraphics`), 대체 글자는 글꼴 파일 cmap (`FontTextMeasure::hasGlyph` — 새).
- Player 화면 · 알림 카드 = GraphicsUI 화면 `PlayerScreen` (`PlayerApplication::apply(PlayerAction)` — 같은 행동).
- 지움: `GameUiImGui` · `ScriptOverlay` · `NoticesPanel` · `PlayerScreens.cpp` (ImGui 그리기) · `drawKeysPanel` · `drawActionPanel` ·
  옮긴 이름 헤더 `apps/client/ui/ImGuiLayer.hpp` · `GraphicsUiImGuiBridge.hpp`. GenesyraClientGame · GenesyraStudioApp 은 sbx_imgui ·
  GenesyraImGuiTheme 을 링크하지 않는다. check_includes: 게임 앱 층 ImGui 헤더 금지 · uihost/ 허용.
- 끝 보고 "ImGui 창:" → "UI 화면:" (`GuiWindowHost::markShown`).
- 시험: 새 `test_game_app_ui` (작업 공간 위 클릭 · F1 · 프레임 고리 · 화면 이름 · 게임 UI 명령), `test_player_mode` 를 GraphicsUI 단추로,
  `test_font_fallback` (글꼴 파일 사슬 · 게임 창 배율), `test_client_script_session` (스크립트 글자 명령), 앱 시험들은 헤드리스 창 frame
  (`GuiWindowHost(window, GameLayer{})`), 프로젝트 `player_mode` 는 "UI 화면:".
- 문서: ADR-0288 (새) · ADR-0287 결정 7 Superseded · adr/README · 17-SOURCE-MAP · MODULES · graphics-ui-refactor (TASK_REGISTRY UI-R7-01 Done ·
  FEATURE_MATRIX 3장 · CURRENT_STATUS · QA_CHECKLIST Q-09 · phases/UI-R7).

**왜** — 사용자 결정 (2026-12-08): ImGui 대체의 남은 단계를 끝까지. 게임 앱이 ImGui 를 프레임 운반으로 쓰는 한 ImGui 라이브러리를
지울 수 없다 (UI-R10-02 · 03 의 앞 단계). Vulkan · macOS 도 같은 길로 잇되 검증은 하지 않는다 (사용자 결정 — 업스트림 검증 뒤).

**검증** — Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), 서버 전용 구성 · 빌드, check_includes (0) · check_docs,
헤드리스 실행: `GenesyraClient --headless --frames 30` → "UI 화면: Genesyra Player", `--world ecosystem_small` → "UI 화면: 없음",
`GenesyraStudio --headless` → GraphicsUI 홈 로그 · "UI 화면: Studio 홈".

**남은 일** — 실제 창 (D3D12) 의 GPU 층 덮기 · Player 화면 · IME 는 사람 QA (Q-09, 사용자 화면에 창을 띄우지 않았다). Vulkan · Metal 미검증.
다음: ImGui 라이브러리 삭제 (UI-R10-02 · 03 — ImGuiLayer · presenter · 브리지 · render/imgui · theme/imgui · external/imgui), 설정 옮기기
(UI-R10-04).

---

## 2026-12-08 — editor · apps · tests · docs: 예전 ImGui Studio UI 삭제 (UI-R10-01, ADR-0287)

**무엇을**
- 지움: `editor/ui/` 전부 (콘텐츠 · 인스펙터 · 편집 · 레이아웃 · 명령 팔레트 · 콘솔 · 빌드 · 테스트 · 에셋 · 프로젝트 · UI 디자이너 · 스크립트
  편집기 · 디버거 · 트리거 폼 · 캔버스 · 테마 별칭), `apps/client/ui/` 의 DebugPanels · PlayersPanel · WorldPanel · GamePanel · ScriptPanel,
  StudioShell 의 ImGui 메뉴 · 툴바 · 도크, StudioHome 의 ImGui 홈 · 복구 창, 홈의 "기존 UI 로", 명령 `view.graphicsui-workspace`, `--ui imgui`
  (인자 오류). GenesyraEditor 는 ImGui · ImGui 테마를 링크하지 않는다.
- 옮김 (UI 없는 규칙): `editor/ContentEdit` (검사 · 틀 · 오버레이 값 · 스크립트 저장 · 파일 ↔ id · 새 스크립트 · 줄 발췌),
  `apps/client/ui/StudioPanelState` (패널 상태 · 입력 · 역할 · 월드 줄), StudioShell 의 BuildPanelState · TestPanelState,
  `theme/DesignTokens` 의 Density · Theme · themeName.
- Studio 앱: 단축키를 플랫폼 키 이벤트로 (`CommandService::shortcutFromKey` — 새, 시험 포함), 레이아웃은 작업 공간 `.guidock` 만 (고르기 ·
  기본 배치로 · 저장 — 저장 로그에 파일 경로), "보기" 명령은 작업 공간 패널 탭으로.
- 시험: ImGui 창 그리기 케이스는 지우고 (같은 화면의 GraphicsUI 시험이 있다) 규칙 케이스는 옮긴 함수로 — 12 개 editor 시험 · client 3 개.
  `test_command_palette` → `test_design_tokens` (대비), `test_console_panel` 지움. CTest `studio_imgui_*_headless` → `studio_rejects_imgui`,
  `studio_layout` 을 `.guidock` 으로 다시 씀 (저장 · 기억 · 되살리기 · 기본 배치로 · 깨진 배치 · 예전 .ini 무시 · 안전 모드). arch 픽스처
  BadPlayer 의 editor/ui → editor/gui.
- 문서: ADR-0287 (새) · ADR-0284 상태 (결정 2 Superseded) · adr/README · 17-SOURCE-MAP · 29-STUDIO-UI · graphics-ui-refactor TASK_REGISTRY
  (UI-R10-01 Done) · CURRENT_STATUS · FEATURE_MATRIX (잃은 것).

**왜** — 사용자 결정 (2026-12-08): ImGui 를 GraphicsUI 로 대체하는 남은 단계를 끝까지. 기본 UI 가 GraphicsUI 가 된 뒤 (ADR-0284) ImGui
화면은 같은 일을 두 번 고치게 하는 짐이었다.

**검증** — Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), 서버 전용 구성 · 빌드, check_includes · check_docs.

**남은 일** — 잃은 것: 트리거 그래프 캔버스 (GUI-UP-06) · 레이아웃 "다른 이름으로 저장" · studio.json "windows". 다음: 게임 런타임 UI ·
Studio frame 을 GuiWindowHost 로 (UI-R7-01), ImGui 라이브러리 삭제 (UI-R10-02 · 03), 설정 옮기기 (UI-R10-04).

---

## 2026-12-08 — external · tools · cmake · docs: GraphicsUI 6a74c49 — SDK 렌더러 Metal · macOS 글리프 (ADR-0286)

**무엇을** — `external/graphics-ui` 를 4906ae6 → `6a74c49170d3a85244ee0d03801a95fecbeceeed` 로 다시 가져왔다 (`tools/vendor_graphics_ui.py`). 도구가 `src/sdk/metal_shaders.hpp` ·
`glyph_atlas_macos.mm` 도 가져오고 macOS 글리프 목록을 `SDK_RENDERER_APPLE_SOURCES.txt` 에 적는다, `cmake/SbxGraphicsUiSdk.cmake` 는 Apple 이면 그 목록
(Objective-C++ · ARC · CoreText). GPU 층 · GuiWindowHost 주석, ADR-0286 · 0174 상태 줄 · external/README · graphics-ui-refactor DEPENDENCY_CONTRACT · README ·
ARCHITECTURE · CURRENT_STATUS · UPSTREAM_REQUIREMENTS (GUI-UP-01).

**왜** — ImGui 삭제 (UI-R10) 의 걸림돌이던 Metal: 업스트림 SdkRenderer 가 Metal 외부 장치를 받게 되었다 (사용자가 GraphicsUI 쪽에서 고친 커밋들).

**검증** — /WX · Debug 빌드, 서버 전용 구성 · 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs. macOS 는 빌드하지 않았다 (ADR-0279 · 사용자 결정).

**남은 일** — 게임 런타임 UI (UI-R7-01) · Studio ImGui UI 삭제 (UI-R10).

---

## 2026-12-08 — uihost · render · apps · tools · docs: ImGui 없는 GraphicsUI 창 — GenesyraIDE · GenesyraHub (ADR-0285)

**무엇을**
- `uihost/FontTextMeasure` (새) — 글꼴 파일 (TrueType · OpenType · .ttc) 의 cmap (형식 4 · 12) · hmtx · hhea · maxp 로 글자 재기. ImGui
  CalcTextSizeA 와 같은 값 (크기 = 줄 높이, 사슬의 처음 글꼴 · 제 세로 단위, '\n' · '\r' · 탭 = 공백 × 4 · 대체 글자 U+FFFD → '?' → ' ' · 끝 줄).
  `appshell::loadUiTextFonts` — ImGuiLayer 와 같은 사슬 (--font → 설정 → OS 묶음).
- `render/renderer/TextureOverlayPass` (새) — 텍스처 하나를 타깃 전체에 곱하지 않은 알파로 (basic_texture 셰이더 — 새 셰이더 없음).
  `GraphicsUiGpuLayer::create(device, imgui*)` — ImGui 가 없으면 텍스처를 걸지 않고 `GpuLayerFrame::target` 만. `UiRenderer::render(ui, layer)` —
  바탕을 지우는 패스 안에서 층을 덮는다.
- `apps/shell/GuiWindowHost` (새) — GraphicsUI 프로그램의 창 frame: ImGui 없이 (창의 논리 크기 · DPI 배율 · 글꼴 재기 · 합성기 → GPU 층 → 창),
  층을 만들 수 없거나 실패하면 예전 ImGui 길 (ImGuiLayer · presenter), 헤드리스는 합치기만.
- GenesyraIDE · GenesyraHub 의 main 이 `GuiWindowHost` 만 쓴다 (imgui.h · ImGuiLayer · presenter 를 모른다). `tools/check_includes.py` 에
  `apps/ide/` · `apps/hub/` 규칙 (ImGui · 창 · 그래픽 API 헤더 금지) + 자체 검사 픽스처 (30 → 31).
- 시험: `unit_uihost` 글꼴 재기 2 케이스 (만든 글꼴), `unit_client` 2 케이스 (이 기계의 사슬로 잰 값 = ImGui · GuiWindowHost 헤드리스),
  `render_tests_warp` "graphics-ui layer without ImGui".
- 문서: ADR-0285 (새) · adr/README · graphics-ui-refactor ARCHITECTURE 3장 · TASK_REGISTRY (UI-R1-10 · R10-02) · CURRENT_STATUS · ide ARCHITECTURE · ide DEPENDENCY_CONTRACT
  3장 · ide CURRENT_STATUS · 17-SOURCE-MAP · tests/arch/fixtures/README.

**왜** — ImGui 대체 5 단계 (IDE · Hub · 셸). 두 프로그램의 화면은 이미 GraphicsUI 인데 frame (글자 재기 · 크기 · 창에 놓기) 이 ImGui 를 지났다.
GraphicsUI SDK 에는 글자 재기 API 가 없어 글꼴 표를 우리가 읽는다 — ImGui 와 같은 규칙이라 배치 · GPU 층의 em 배율이 그대로다.

**검증** — Debug · /WX (ci-werror) 빌드, 서버 전용 구성 · 빌드, 전체 CTest (project_doctor 제외), `sbx_render_tests --rhi dx12 --warp --debug -tc="*without
ImGui*"` (26 단언 · Debug Layer 경고 0 · 남은 자원 0), 이 기계의 사슬 (malgun + segoeui + seguisym) 로 잰 값 = ImGui (크기 13 · 16 · 23.5, 상대 오차
1e-4 — 86 단언), check_includes · check_docs. 실제 창은 띄우지 않았다 (Q-08), Vulkan · macOS 는 검증하지 않았다 (사용자 결정).

**남은 일** — Studio 의 frame 을 ImGui 없이 (남은 ImGui 창 — 메뉴 · 툴바 · 여러 줄 콘텐츠 편집 — 이 GraphicsUI 로 간 뒤), Metal (업스트림) 뒤 대체 길 ·
sbx_imgui 링크 끊기 (UI-R10), 게임 런타임 UI (6 단계 — 같은 글꼴 재기를 쓸 수 있다), 사람 QA Q-08.

---

## 2026-12-08 — apps · tests · docs: Studio 의 기본 UI 를 GraphicsUI 로 (ADR-0284)

**무엇을**
- `ClientOptions::graphicsUi` 기본 `true` — 옵션 없이 띄운 GenesyraStudio 는 GraphicsUI 홈 · 프로젝트 안 작업 공간. `--ui imgui` 는 기존 ImGui 홈 ·
  셸 (UI-R10 까지), 도움말 `--ui graphicsui|imgui`. `--no-ui` 면 GraphicsUI 를 묻지 않는다 (`graphicsUiHome = graphicsUi && !noUi` — "UI 레이어가
  없다" 경고가 매번 나오지 않게).
- 시험: `unit_client` 옵션 케이스, CTest `studio_headless_smoke` 가 GraphicsUI 홈을 요구, 새 `studio_imgui_home_headless` ·
  `studio_imgui_world_headless` (GraphicsUI 화면이 생기면 FAIL) · `studio_no_ui_headless`, `studio_layout` 은 ImGui `.ini` 시험이라 `--ui imgui`.
- 문서: ADR-0284 (새 — 제품 태스크 등록은 리팩터 가지를 master 에 합칠 때로) · adr/README · graphics-ui-refactor ROADMAP · TASK_REGISTRY ·
  ARCHITECTURE 5장 · CURRENT_STATUS · MIGRATION_GUIDE · 29-STUDIO-UI.

**왜** — ImGui 대체 4 단계 (사용자 결정 2026-12-08): 기본이 ImGui 면 실제 사용 · QA 가 GraphicsUI 를 거치지 않는다. 작업 공간이 장면 · 목록 ·
인스펙터 · 편집 · 콘텐츠 · 탐색기 · 에셋 · 콘솔 · 빌드 · 테스트 · UI 디자이너를 갖췄고 GPU 층 · 그림이 들어왔다 (ADR-0282 · 0283).

**검증** — Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외 — 처음 돌렸을 때 `studio_layout` 만 실패: ImGui `.ini` 를 보는 시험이
기본 작업 공간으로 떠서, `--ui imgui` 로 고침), 서버 전용 구성 · 빌드, check_includes · check_docs. 실제 창은 띄우지 않았다 (Q-08).

**남은 일** — master 에 합칠 때 제품 태스크 등록 (목표 버전은 사람이), ImGui 셸에만 남은 것 (메뉴 · 툴바 · 여러 줄 콘텐츠 편집 — FEATURE_MATRIX),
UI 디자이너 미리보기 image 텍스처 (R6-03), 장면 · 게임 뷰포트 합성 (R4-01 · 02), IDE · Hub · 셸 (5 단계), 게임 런타임 UI (6 단계), UI-R10.

---

## 2026-12-08 — uihost · editor · apps · docs: GraphicsUI 그림 (DrawImage) · 에셋 패널 썸네일 (UI-R3-04, ADR-0283)

**무엇을**
- `uihost/GuiImageStore` (새) — GraphicsUI 화면의 그림 저장소: CPU RGBA8 + 논리 `ImageHandle` (판이 바뀌면 새 핸들), 앱이 건 loader 로 썸네일
  (긴 변 줄이기 · 실패 기억), revision. 패널은 `PanelContext::images` 로 논리 핸들만 낸다.
- 그리는 쪽: `GraphicsUiSdkRenderer::uploadImage` · `releaseImage` (GraphicsSDK 로 직접 — 텍스처 · 스테이징 · 영역 복사 (행 256 정렬) · ShaderRead →
  같은 큐 제출 → `registerExternalImage`, 기록 · 스테이징은 펜스까지 쥔다 — RHI 큐로 내면 업로드 링의 프레임 구간이 일찍 닫힌다),
  `GraphicsUiGpuLayer::syncImages` · `mapImage`, `DisplayListComposer::setImageMap` (모르는 그림 버림 — `droppedImages`), 브리지
  `GuiBridgeImages` (ImGui 사용자 텍스처) + `drawDisplayList` 의 그림 resolver (`AddImage`). `GraphicsUiPresenter::setImages` 가 고른다.
- `editor/gui/AssetBrowserPanel` (새, 작업 공간 "에셋" — 패널 id 22): 썸네일 48 · 경로 · 크기 · 참조 수, 거르기 · 가져오기 (n) · 다시 훑기 · 고른
  에셋 (id · 쓰는 곳) · 옮기기 · 다시 읽기 · 지우기 (쓰는 곳이 있으면 묻는 메뉴) · ↑↓ · Delete · 줄 끌기 → 장면 · UI 디자이너. 거르기 · 참조 수는
  Editor Services `AssetBrowse` 로 옮겨 ImGui 창과 같이 쓴다. Studio 가 저장소 하나 (loader = `render::loadPng`) 를 작업 공간 · presenter 에 건다.
- 시험: `unit_uihost` 저장소 · 합성기 그림 지도, `unit_client` 브리지 DrawImage, `render_tests_warp` 층 그림 (2 × 1 초록 | 자홍 → 읽기 · 내리기),
  `unit_client_dock` 에셋 패널 (가짜 loader 로 전 흐름) + app (실제 PNG 썸네일 · 깨진 PNG 는 없음), 탭 수 22.
- 문서: ADR-0283 (새) · adr/README · graphics-ui-refactor ARCHITECTURE 3장 · CURRENT_STATUS · TASK_REGISTRY (UI-R3-04 Done) · FEATURE_MATRIX ·
  phases/UI-R3 · 17-SOURCE-MAP.

**왜** — ImGui 대체 4 단계 (Studio 남은 화면): UI-R3-04 가 "텍스처 핸들 → UI 이미지" 로 막혀 있었다. GPU 층 (ADR-0282) 이 생겨 그림을 그릴 길이
열렸다. 같은 저장소를 UI 디자이너 미리보기 (R6-03) · 게임 UI (R7) 가 쓴다.

**검증** — Debug · /WX (ci-werror) 빌드, 서버 전용 구성 · 빌드, 전체 CTest (project_doctor 제외), `sbx_render_tests --rhi dx12 --warp --debug` (층 그림
픽셀 · Debug Layer), check_includes · check_docs. 실제 창은 띄우지 않았다 (Q-08).

**남은 일** — 기본 UI 를 GraphicsUI 로 (4 단계 나머지), UI 디자이너 미리보기 image 텍스처 (R6-03), 장면 · 게임 뷰포트 합성 (R4-01 · 02), 사람 QA Q-08.

---

## 2026-12-08 — uihost · apps · render · docs: GraphicsUI 화면을 GraphicsUI 의 GPU 렌더러로 창에 (UI-R1-10, ADR-0282)

**무엇을**
- `uihost/DisplayListComposer` (새) — 한 frame 의 그리기 묶음 (명령 · DisplayList, UI 단위 원점) → DisplayList 하나. 공개 경로가
  `buildDisplayList` 뿐이라 명령 흐름을 합성 트리 (뷰포트 아래 자르기 조각 — clip_to_bounds · VisualState 이동) 로 옮긴다. 묶음 사이 자르기 격리,
  빈 자르기 아래 그리기 버림, DrawText em 배율 (`setTextEmScale`).
- `render::ImGuiRenderer::registerExternal` · `unregisterExternal` — 바깥 텍스처를 ImGui 이미지로 (칸 표의 `external` — 파괴하지 않고 ImGui 의 텍스처
  요청이 건드리지 않는다).
- `apps/shell/GraphicsUiGpuLayer` (새) — SdkRenderer 로 창 크기 RGBA8 텍스처 (투명으로 지우고) → 그 창 ImGui 렌더러의 외부 텍스처. 창 렌더러
  (`ClientRenderer` · `RhiUiRenderer`) 의 `graphicsUi()` 가 처음 부를 때 만들고 `detachImGui` · 파괴 때 ImGui 렌더러보다 먼저 지운다.
  `GENESYRA_GUI_BRIDGE=1` 이면 늘 브리지.
- `apps/shell/GraphicsUiPresenter` (새) — 화면의 한 곳: 묶음 → 합성기 → GPU 층 이미지 (ImGui 배경 그리기 목록 — 남은 ImGui 창이 그 위), 층이 없거나
  실패하면 같은 목록을 과도기 브리지로. 바꾼 곳: Studio 홈 · 설정 · 작업 공간 (`StudioApplication::guiPresent`), GenesyraIDE 작업 공간, GenesyraHub.
- 글꼴: `appshell::systemUiFonts` (FontId 1 후보 — 맑은 고딕 → Segoe UI, macOS · Linux 이름도), `readFontVerticalMetrics` (head · hhea) ·
  `pixelHeightToEm` — 측정은 ImGui (줄 높이 = 크기) 그대로, 그릴 때 em = 크기 × unitsPerEm / (asc − desc).
- 백엔드: `GraphicsUiSdkRenderer::create` 가 장치의 백엔드 (D3D12 · Vulkan · Metal) 를 요청한다, `cmake/SbxGraphicsUiSdk.cmake` 의 Windows 한정을
  걷었다 (dwrite 링크만 Windows). Metal 은 업스트림이 거절 → 브리지, Windows 밖은 글리프 공급자 없음 → 브리지.
- 시험: `unit_uihost` 합성기 4 케이스 (MockRenderer 로 차례 그리기와 같다 · 자르기 격리 · 트리 재사용 · em 배율), `unit_client` 글꼴 표 1 (만든 TTF ·
  TTC · 잘린 파일 · 이 기계의 글꼴), GPU `render_tests_warp` 의 `graphics-ui layer` (층 → ImGui UI 패스 합성 → 읽기), `graphics-ui sdk` 시험은 Vulkan
  에서 결과만 남긴다.
- 문서: ADR-0282 (새) · adr/README · graphics-ui-refactor ARCHITECTURE 3장 · README · CURRENT_STATUS · TASK_REGISTRY (UI-R1-10 Partial) ·
  QA_CHECKLIST Q-08 · UPSTREAM_REQUIREMENTS (GUI-UP-01) · 17-SOURCE-MAP.

**왜** — ImGui 를 GraphicsUI 로 대체하는 3 단계 (렌더러 교체). 사용자 결정 (2026-12-08): Vulkan · macOS 도 GraphicsUI 로 그리는 방식으로 바꾸되
검증은 하지 않는다 — GraphicsUI 가 Vulkan · macOS 를 검증한 뒤 확인한다. 게임 런타임 UI 의 업스트림 작업 (P17) 은 다른 곳에서.

**검증** — Debug · /WX (ci-werror) 빌드, 서버 전용 구성 · 빌드, 전체 CTest (project_doctor 제외 — 헤드리스 실행은 브리지 길), `sbx_render_tests --rhi
dx12 --warp --debug` (층: 불투명 · 투명 (아래 파랑) · 반투명 (128, 128, 255) · DirectWrite 글자 · 크기 바꾸기, Debug Layer 경고 0 · 남은 자원 0),
check_includes · check_docs. 맑은 고딕 em / 크기 = 0.752 (측정). 실제 창은 띄우지 않았다 (Q-08), Vulkan · macOS 는 검증하지 않았다 (사용자 결정 ·
ADR-0279).

**남은 일** — 사람 QA Q-08 (Windows 창 · D3D12 · Vulkan · 브리지 비교). 남은 ImGui 창 (알림 · 팔레트 · ImGui 셸 화면) 을 GraphicsUI 로 옮긴 뒤 GPU 층
텍스처를 ImGui 없이 창 패스에 놓기 (UI-R10), 장치 손실 (UI-R1-11). Studio 나머지 화면 · 기본 UI 전환 (4 단계), IDE · Hub · 셸 (5 단계), 게임 런타임
UI (6 단계 — Genesyra 쪽).

---

## 2026-12-08 — external · cmake · docs: GraphicsUI 4906ae6 — GXML 스크롤 그리기 · 부동소수 from_chars (ADR-0281)

**무엇을**
- `external/graphics-ui` 를 `4906ae6d` 로 다시 가져왔다 (`tools/vendor_graphics_ui.py --commit 4906ae6d…`). Core 소스 42 → 69, SDK 렌더러 2 · SDK 요구 버전
  0.0.1 그대로. `tools/vendor_graphics_ui.py` 가 C ABI 헤더 `include/graphics-ui/c_api` 도 가져온다 (새 Core 소스 c_api.cpp — 첫 빌드가 그 헤더가 없어 실패했다). 업스트림의 GUI-UP-15 (DocumentSession 스크롤을 배치 · 그리기 · hit-test 에) · GUI-UP-16 (부동소수 from_chars 없이) 은 사용자 요청으로
  GraphicsUI 저장소에서 직접 고쳐 push 한 커밋이다.
- `cmake/SbxGraphicsUi.cmake`: `SBX_HAS_FLOAT_FROM_CHARS` 검사와 `language_service.cpp` 빼기를 지웠다.
- `tests/unit/uihost/test_document_view.cpp` "wheel": 휠 뒤 다음 frame 에 `ok` 가 한 칸 (kWheelStep) 위로, `main` 은 그대로. `uihost/DocumentView.hpp` 주석 ·
  MIGRATION_GUIDE 의 "스크롤은 C++" 제한을 고쳤다.
- 문서: ADR-0281 (새) · ADR-0174 상태 줄 · external/README · DEPENDENCY_CONTRACT · ARCHITECTURE · graphics-ui-refactor README · CURRENT_STATUS · UPSTREAM_REQUIREMENTS
  (15 · 16 충족).

**왜** — ImGui 를 GraphicsUI 로 대체하는 다음 단계 (SDK 렌더러로 창 그리기) 가 이 커밋의 렌더러를 쓰고, GXML 화면의 스크롤 · macOS 빌드 걸림돌이 풀렸다.

**검증** — Debug · /WX (ci-werror) 빌드, 서버 전용 구성 · 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs. macOS 의 strtod_l 경로는
빌드하지 않았다 (ADR-0279).

**남은 일** — SDK 렌더러로 창 그리기 (UI-R1-10 — D3D12 · Vulkan · Metal, 뒤 둘은 미검증으로).

---

## 2026-12-07 — samples · tests: 노코드 HUD 데모 samples/hud_guard (v0.13 M7-T2)

**무엇을**
- `samples/hud_guard` — rabbit_guard 의 규칙 · 월드를 그대로 (contentHash 0xee7c3de10a235898 · 자동 플레이 해시 0x02d03b52e9655a3f 같음),
  스크립트 0. HUD 는 데이터만: 문서 `eco.hud` (게임 상태 · 점수 · 먹이 · 덫 버튼 · 밤 / 낮 테마 · 도움말 접기), `eco.status` (고른 개체의
  기운 막대 · 글 · 마지막 행동 결과), 문자열 ko · en. README 의 "HUD 문서" 가 노코드에서 쓰는 바인딩 (`session:*` · `component:…@selected`)
  과 버튼 이벤트를 정리.
- CTest `sample_hud_guard` — `sample_playthrough.cmake` 에 `NO_SCRIPTS` (sbx check 오류 0 · 경고 0 · "스크립트:" 줄 없음) 를 더했다.
  서버 = 로컬 플레이 = 패키지.
- `unit_client` "samples/hud_guard (v0.13 M7-T2)" — 로컬 서버로 시작 → Running, 개체를 고르고 행동 하나 → 문서 둘의 글에 "-" 가 없다.
- MANUAL-QA 에 창 확인 한 줄 (v0.13 M7-T2).

**왜**
- 20 10장 Phase 7 M7-T2 — C3 의 노코드 쪽 (스크립트 없는 미니게임 + HUD E2E).
- rabbit_guard 의 HUD 는 `var:eco.rabbits` 를 쓰는데 노코드 게임에는 그 값을 채울 client 스크립트가 없어 늘 "토끼 -" 다. 노코드 데모는
  채울 쪽이 있는 바인딩만 쓴다 — README 에 적었다.

**어떻게 검증했나**
- `sbx check samples/hud_guard`: 오류 0, 경고 0, 문서 2 · 노드 15, 로케일 2 · 키 10.
- 헤드리스 서버 자동 플레이: `게임 Finished · win · team 0 · rule 3 · 점수 -60 · tick 3691 · hash 0x02d03b52e9655a3f` (rabbit_guard 와 같다).
- ci-werror · Debug 전체 빌드, CTest 전체 (`project_doctor` 제외 — 로컬 AppData 가상화), 서버 전용 빌드, check_docs · check_includes.

**남은 일**
- 창 확인 (MANUAL-QA v0.13 M7-T2) — 사람.
- rabbit_guard (= 템플릿 minigame) 의 HUD `var:eco.rabbits` 는 노코드에서 비어 있다 — 템플릿을 hud_guard 의 HUD 로 맞출지, 노코드
  개수 바인딩 (예: 태그 수) 을 둘지는 따로 정한다 (v0.13 은 새 핵심 기능을 만들지 않는다).

---

## 2026-12-07 — tools · tests · docs: 명령줄 sandbox → genesyra · 배포 묶음 genesyra-*.zip (ADR-0280 결정 3)

**무엇을**
- 명령줄 실행 파일 `sandbox` → `genesyra`: 폴더 `tools/sandbox` → `tools/genesyra`, CMake 타깃 · 설치 · 묶음 목록, 도움말 · 오류 문구.
- 시험 이름: `sandbox_cli` → `genesyra_cli` (`tests/project/genesyra_cli.cmake`), `test_sandbox_cli.cpp` → `test_genesyra_cli.cpp`.
- 배포 묶음 이름: `sandbox-<종류>-<판>-<플랫폼>.zip` → `genesyra-…` (`tools/release` · 시험 스크립트 · CI · 문서).
- Hub 의 프로그램 목록 · Hub 시험의 명령줄 이름.
- 그대로 둔 것: 소문자 `sandbox` 데이터 형식 (`sandbox.project.json` · `.sandbox/` · `sandbox.lock` · `sandbox.d.ts` · 형식 id `sandbox.*`),
  `"sandbox"` 스크립트 SDK 모듈, 사용자 폴더 (`%APPDATA%\sandbox` · `~/.config/sandbox` …).
- 방법: 문맥 규칙 정규식 (CLI 파일 안의 홀로 쓴 `sandbox`, CMake 의 타깃 이름, `sandbox <동사>`, `sandbox-` 묶음 이름) + 경로 뒤 `sandbox${ext}` 손질.
- CI server-only 잡의 `bin/sandbox server start · stop` → `bin/genesyra` (PR 리뷰 — 처음엔 빠뜨려 CI 가 깨졌다).

**왜**
- ADR-0280 결정 3 — 제품 이름을 바꾼 다음 단계. 명령줄 이름과 묶음 이름이 제품 이름과 맞아야 한다.

**어떻게 검증했나**
- Windows MSVC 다시 구성 → ci-werror (/WX) · Debug 전체 빌드, CTest 전체 (`project_doctor` 제외 — 로컬 AppData 가상화, CI 가 본다), 서버 전용 구성 · 빌드.
- `genesyra_cli` · `release_bundle` · `release_components` · `version_compat` · `platform_e2e` · `unit_hub` 가 새 이름으로 통과.
- check_includes · check_docs.

**남은 일**
- 데이터 형식 · 사용자 폴더 이름 바꾸기는 마이그레이션 계획부터 [계획].

---

## 2026-12-07 — 전체: 제품 이름 Sandbox → Genesyra (ADR-0280)

**무엇을**
- 실행 파일 · CMake 타깃 · 별칭: `Sandbox<이름>` → `Genesyra<이름>` (GenesyraClient · GenesyraServer · GenesyraStudio · GenesyraIDE ·
  GenesyraHub · GenesyraTests · 라이브러리 29 개, `Genesyra::<이름>`), `project(Genesyra …)`.
- 이름에 Sandbox 가 든 파일: `apps/*/Genesyra*.manifest`, `tools/sandbox/GenesyraCliOptions.*` (+ `parseGenesyraCli`).
- 화면 · 로그의 제품 이름: "Genesyra Studio" · "Genesyra Player" · "Genesyra Hub" · "Genesyra 0.7.0" …
- 스크립트 언어 SandboxScript → GenesyraScript. 문서 파일 `19-SANDBOXSCRIPT.md` 는 이름 그대로 두었다.
- 살아 있는 문서 (README · AGENTS · docs/ — ADR · 릴리스 노트 제외) 와 시험 기대값 · CI · 도구 스크립트.
- 방법: `git ls-files` 의 글 파일에 정규식 두 번. 대문자로 이어지는 `Sandbox<X>` 와 홀로 쓴 `Sandbox` 를 바꿨다.
  - 앞뒤가 `/` · `\` 인 경로 (`D:/Game/Sandbox` · `blackvrice/Sandbox`) 는 건너뛰었다.
  - 2 차로 경로 뒤의 실행 파일 이름 (`bin/SandboxServer` …) 을 바꿨다.
  - 제외: external/ · docs/adr/ · docs/releases/ · 동결 문서 docs/design/ · docs/platform/ (docs/README 3장 6 — PR 리뷰로 되돌림) · 이 로그의 옛 항목.

**왜**
- 사용자 결정 (2026-12-07): 제품 이름을 Genesyra 로. 범위는 "제품 이름까지" — 접두사 · 데이터 형식은 그대로, 스크립트 언어는 GenesyraScript.

**어떻게 검증했나**
- Windows MSVC 다시 구성 → ci-werror (/WX) · Debug 전체 빌드, CTest 전체, 서버 전용 구성 · 빌드.
- check_includes · check_docs, gen_roadmap.
- 시뮬레이션 · 직렬화는 바뀌지 않았다 (골든 WorldHash 시험 통과).

**남은 일**
- 명령줄 `sandbox` → `genesyra`, 배포 묶음 이름 `sandbox-*.zip` → `genesyra-*.zip` (ADR-0280 결정 3).
- 데이터 형식 · 사용자 폴더 (`sandbox.*` · `.sandbox/` · `%APPDATA%\sandbox`) 이름 바꾸기는 마이그레이션 계획부터 [계획].
- 내부 함수 이름의 sandbox (`generateSandboxDts` · `createSandboxProject` — `sandbox.d.ts` · `sandbox.project.json` 형식을 만든다) 는 형식과 함께 둔다.
- GitHub 저장소 · 로컬 폴더 이름은 사용자가 바꾼다.

---

## 2026-12-09 — Axiontela 를 바이너리 패키지로 (v0.1.0, PACKAGE 모드 기본)

**무엇을**
- `axiontela.lock.json`: Axiontela v0.1.0 GitHub Release 의 플랫폼별 패키지 URL · SHA-256 (windows-x64-msvc · linux-x64-gnu · macos-arm64-appleclang).
- `SBX_AXIONTELA_MODE` 기본값 SOURCE → PACKAGE. `SBX_USE_AXIONTELA` 는 여전히 기본 OFF.

**왜**: Axiontela 를 소스로 함께 빌드하지 않고 고정한 버전의 바이너리를 쓴다 (최신을 자동으로 받지 않는다 — 잠금 파일의 버전 · 체크섬만).

**어떻게 검증했나** (Windows MSVC 19.44, Debug, `E:\axiontela-verify\sandbox-pkg`, `SBX_USE_AXIONTELA=ON`)
- 릴리스 아카이브 4 개를 `gh release download` 로 받아 `.sha256` 과 일치 확인.
- 아직 draft 라 https 로 받을 수 없어서, 같은 아카이브를 `AXIONTELA_CACHE_DIR` 캐시 자리에 두고 구성 → 체크섬 확인 · 압축 풀기 · `find_package(Axiontela 0.1.0 EXACT)` 통과,
  패키지의 `lib/Axiontela*d.lib` 를 링크 (소스 빌드 `_deps` 없음).
- CTest 139/140 — OFF 기준선과 테스트별 결과 동일 (결정론 골든 · 리플레이 포함), 경고 수 같음. 실패 1 은 기존의 환경 문제 `project_doctor`.

**남은 일**
- 릴리스를 공개 (publish) 한 뒤 깨끗한 캐시에서 https 다운로드 검증.
- ON 을 기본으로 바꾸는 것은 별도 결정 (그 전에 Sandbox CI 에 ON 잡).

---


## 2026-12-09 — foundation: Axiontela 전달 헤더 (SBX_USE_AXIONTELA, 기본 OFF)

**무엇을**
- foundation 범용 헤더 17 개 (types · assert · log · hash · handle · version · container · math · text · io · job) 를
  `#if SBX_USE_AXIONTELA` 로 감싸 Axiontela (https://github.com/blackvrice/Axiontela) 로 전달한다. 원래 구현은 `#else` 에 그대로.
- ON 일 때 해당 .cpp 10 개를 `HEADER_FILE_ONLY` 로 빌드에서 뺀다 (파일은 남는다). Axiontela 는 `cmake/AxiontelaDependency.cmake` (SOURCE 모드 기본).
- Sandbox 고유 값 유지: `sbx::kLastErrorCode = RateLimited` (Axiontela 가 끝에 추가한 ErrorCode 를 와이어 검사가 받지 않게), `sbx::io::userConfigDir()`, `sbx::ContentId`.
- `core/simulation/System.hpp`: ON 일 때 JobSystem 전방 선언 대신 include.

**왜**: 범용 기반 코드를 독립 SDK 로 옮기는 단계 5 (Axiontela docs/MIGRATION.md). 기본 OFF 라 이 브랜치를 그냥 빌드하면 master 와 같은 코드다.

**어떻게 검증했나** (Windows MSVC 19.44, Debug, 빌드 폴더 E:)
- OFF: 빌드 통과, CTest 139/140.
- ON: 빌드 통과 (Axiontela 정적 라이브러리 링크), CTest 139/140 — 테스트별 결과가 OFF 와 완전히 같다. 결정론 골든 · 리플레이 (`det_*`) 전부 통과. 컴파일 경고 수 같음 (3).
- 두 구성 모두 실패한 `project_doctor` 는 이 PC 환경 문제: 패키지 캐시가 `C:\…\Packages\Claude_…\LocalCache` 로 리디렉션되어
  `sbx install` 이 상대 경로 '..' 검사에 걸린다. 변경과 무관 (OFF 에서도 같다).

**남은 일**
- core/random/CounterRng · ByteWriter/Reader · platform/process 전달.
- CI 에서 ON 구성 잡 추가, Release 구성 · 성능 비교 (sbx_bench).
- ON 을 기본으로 바꾸고 옛 구현을 지우는 것은 위가 끝난 뒤, 별도 결정으로.

---


## 2026-12-07 — tests: CI 에서만 깨지던 IDE 시험 둘 — 8.3 짧은 TEMP 경로 · 저장소에 설치해 둔 패키지

**무엇을**
- `tests/unit/ide/test_ide.cpp` TempProject: 만든 폴더를 `fs::canonical` 로.
- `ide_headless_installed_package`: `tests/project/ide_installed_package.cmake` 로 바꿨다. samples/stash 를 `.sandbox` 없이 복사하고
  빈 캐시로 `sbx install` 한 뒤 IDE 헤드리스로 연다 (sample_stash 와 같은 방식).

**왜**
- PR #1 CI windows-msvc 의 Test (Debug) 에서 두 시험이 실패했다. 로컬에서는 둘 다 통과했다.
  - CI 러너의 TEMP 는 8.3 짧은 이름 (`C:/Users/RUNNER~1/…`) 이다. IDE 가 연 프로젝트의 정규 경로 (`runneradmin`) 와 글이 달랐다.
  - 깨끗한 checkout 에는 `samples/stash/.sandbox/packages/inventory` 가 없다 (개발 PC 에만 설치돼 있었다). 그래서 진단 오류가 1 이었다.

**어떻게 검증했나**
- Windows: `unit_ide` · `ide_headless_installed_package` 통과. ci-werror · Debug · CTest 전체 · 서버 전용.

**남은 일**
- 없음.

---

## 2026-12-07 — ci · docs: CI 는 Windows 만 — Linux · macOS 잡을 끈다 (ADR-0279)

**무엇을**
- `.github/workflows/ci.yml`:
  - `linux` (gcc · clang · clang-asan) · `macos` 잡에 `if: false`. 정의는 남기고, 다시 켤 때 그 줄만 지운다.
  - `server-only` 는 windows-2022 러너 (msvc-dev-cmd · bash) 로 옮겼다.
- ADR-0279 (ADR-0278 결정 3 의 CI 유지를 대체).
- 13-TESTING 8장, 18-PLATFORM 0장, CURRENT_STATUS, graphics-ui TASK_REGISTRY UI-R1-12 에 반영.

**왜**
- 사용자 결정 (2026-12-07): Linux 쪽 개발은 장비가 생기면 한다 — Linux · macOS 빌드는 아예 하지 않는다 (CI 포함).
- PR #1 에서 Linux · macOS 잡 오류를 쫓다 로컬 Docker 재현에 많은 시간 · 비용을 썼다.

**어떻게 검증했나**
- check_docs. ci.yml 의 결과는 PR #1 CI: windows-msvc · server-only 가 돌고, linux · macos 는 건너뜀.

**남은 일**
- 장비가 생겨 다시 켤 때는 첫 실행의 GCC · Clang · Apple 전용 오류부터 고친다.

---

## 2026-12-07 — ide · platform: PR #1 리뷰 — 설정 키 타입 · IDE 창마다 터미널 로그 · 멈출 때 자손까지

**무엇을**
- `ide/services/IdeSettings`: `textOf` · `flagOf` · `integerOf` — 타입이 틀린 키는 없는 것으로 (기본값). `format` 이 문자열이 아니면 깨진 파일 경로.
- `ide/gui/IdeWorkspace::runTerminal`: 로그 폴더를 작업 공간 (IDE 창) 마다 `sandbox-ide/term-<무작위>` 로 (`create_directory` 가 새로 만든 때만 — 다른
  프로세스와도 겹치지 않는다).
- `platform/process` `ChildProcess::terminate`: Windows = `TerminateJobObject` (Job 전체 — 없거나 실패하면 그 프로세스만), POSIX = 자식을
  새 프로세스 그룹 우두머리로 띄우고 (`POSIX_SPAWN_SETPGROUP`) `kill(-pid, SIGTERM)` (소멸은 SIGKILL).

**왜**
- PR #1 의 자동 리뷰 (P2 셋):
  - `ide.json` 이 `{"format":1}` 이면 nlohmann `value()` 가 type_error 를 던진다. IDE 와 (읽기만 하는) Hub 둘 다 뜨지 못한다.
  - 두 IDE 창이 같은 `terminal-1.log` 를 비우고 섞어 쓴다.
  - 터미널 [중지] 가 셸만 끝낸다. Windows 는 IDE 가 닫혀 Job 이 닫힐 때까지, POSIX 는 계속 자손이 돈다.

**어떻게 검증했나**
- `unit_ide` "ide settings (ADR-0221)": `{"format":1}` → 던지지 않고 `.broken`. 타입이 틀린 키 열 개 → 기본값 (`loadReadOnly` 도).
- `unit_ide` "ide terminal (ADR-0239)": 한 창은 한 폴더, 다른 작업 공간은 다른 폴더 (둘 다 `terminal-1.log`).
- `unit_editor` 의 진짜 프로세스 시험: 서버를 띄우고 `terminate` (Job · 그룹 경로) → 끝남 · 종료 코드.
- Windows MSVC ci-werror · Debug, CTest 139/139, 서버 전용. Linux · macOS 는 PR #1 CI.

**남은 일**
- 손자 프로세스가 실제로 끝나는지의 자동 시험은 없다 (손자 pid 를 알 길이 없다). 실기에서 IDE 터미널로 `ping -t` 같은 것을 멈춰 본다.

---

## 2026-12-07 — build · editor · ide · apps: GCC · Clang · Apple libc++ 빌드 고침 (PR #1 CI)

**무엇을**
- `editor/gui/CommandPalette`: `Options` 를 클래스 밖 `CommandPaletteOptions` 로 (`using Options = …`).
  중첩 클래스의 기본 멤버 초기화를 바깥 클래스 안 기본 인자 `= {}` 에서 쓰면 GCC · Clang 이 받지 않는다.
- `editor/services/TestService` `NetSimSettings::operator==` (= default) — `IdeRunConfig ==` 가 Clang 에서 지워졌다.
- `ide/gui/IdeWorkspace`:
  - `Problem` 의 `lineCol` 초기화를 적었다 (-Wmissing-field-initializers).
  - 쓰이지 않는 `note` 람다를 지웠다.
  - 섀도잉 (-Wshadow): `text` · `ws` → `source` · `sw`, 설정의 `theme` → `chosen`.
- `apps/hub` · `apps/ide` main: 람다 인자 `argv` → `command` (main 의 argv 를 가렸다).
- `editor/services/TriggerNodes` · `editor/gui/InspectorPanel`: 부동소수 `from_chars` 가 없으면 C 로케일 `strtod_l` (Lexer · NetProbe 와 같은 길).
- `cmake/SbxGraphicsUi.cmake`: 부동소수 `from_chars` 가 없는 표준 라이브러리 (`SBX_HAS_FLOAT_FROM_CHARS` 검사) 에서는 vendored
  `src/core/language_service.cpp` 를 GraphicsUICore 에서 뺀다. Sandbox 는 그 기호를 쓰지 않는다. 상류 요구 GUI-UP-16 (UPSTREAM_REQUIREMENTS).

**왜**
- PR #1 (refactor/graphics-ui-integration → master) 의 CI 가 linux-gcc · linux-clang · linux-clang-asan · macos 의 Build (Debug) 에서 멈췄다.
  이 브랜치의 128 커밋은 Windows 에서만 빌드했다. ADR-0278 3: CI 의 Linux · macOS 잡이 공용 코드에서 깨지면 고친다.

**어떻게 검증했나**
- Windows MSVC ci-werror (/WX) · Debug · 서버 전용, CTest 139/139.
- Linux · macOS 는 PR #1 CI 로 본다. 로컬 Docker 는 끝내지 못했다: Docker Desktop 엔진이 빌드 중 응답을 멈췄고 (API 500),
  가진 이미지의 libstdc++ 14 는 Clang 19 와 맞지 않아 (sstream.tcc `!=` 모호) CI 와 다르다.

**남은 일**
- GraphicsUI 상류에서 GUI-UP-16 (부동소수 `from_chars` 없이 빌드) 을 고치면 CMake 의 빼기를 지운다.

---

## 2026-12-07 — docs: 개발 순서 — Windows 먼저, Linux · macOS 는 나중 (ADR-0278)

**무엇을**
- ADR-0278: Windows 를 먼저 끝낸다. Linux · macOS 개발 · 실기 QA 는 Windows 개발 완료 뒤 장비를 갖추고 플랫폼 하나씩 차근차근.
  그동안 CI 의 Linux · macOS 헤드리스 잡은 유지하고, 새 플랫폼 기능은 다른 OS 에서 "켜도 아무 일 없음" 으로 안전하게 둔다.
- 반영: 16-ROADMAP 원칙 4, 18-PLATFORM 0장 남은 일, CURRENT_STATUS 차단 요인 ② · B2 · 검증하지 못한 것,
  graphics-ui-refactor TASK_REGISTRY UI-R1-12 · UI-R3-10 · UI-R8-02 · UI-R8-03.

**왜**
- 사용자 결정 (2026-12-07): Linux · macOS 는 Windows 쪽 개발 완료 후 장비가 생기면 차근차근 한다. 장비 없이 따라가면 확인할 수 없는
  코드만 쌓인다.

**어떻게 검증했나**
- check_docs 0 문제.

**남은 일**
- Windows 개발 완료 · 장비 확보 뒤: 18-PLATFORM 1.1 · MANUAL-QA Phase 13 · 14 → UI-R8-02 · 03 → [계획] 플랫폼 구현 (XDND · Wayland · Cocoa 파일 놓기 …).

---

## 2026-12-07 — tests: SandboxTests 에 MSVC /bigobj (RelWithDebInfo C1128)

**무엇을**
- `tests/CMakeLists.txt`: MSVC (cl · clang-cl) 이면 `SandboxTests` 에 `/bigobj`.

**왜**
- master 병합 전 회귀 시험 (PR #1) 에서 RelWithDebInfo 빌드가 `test_gui_dock_workspace.cpp` (6,500 줄 — doctest SUBCASE · 람다) 에서
  C1128 (COFF 섹션 수 한도 초과) 로 멈췄다. Debug 는 통과해 그동안 드러나지 않았다. CI windows-msvc 는 RelWithDebInfo 도 빌드한다.
- /bigobj 는 개체 파일 형식만 넓힌다 — 코드 · 동작 · WorldHash 는 같다.

**어떻게 검증했나**
- Windows MSVC: ci-werror (/WX) · Debug · RelWithDebInfo 빌드, CTest Debug · RelWithDebInfo (`-E project_doctor` — 이 PC 의 패키지
  캐시 경로 가상화로 실패하는 알려진 환경 문제, CI 가 본다), 서버 전용 구성 · 빌드, check_includes · check_docs.

**남은 일**
- 없음.

---

## 2026-12-07 — UI-R3-05: GraphicsUI 콘텐츠 패널의 트리거 키 · 연결 양식 (ADR-0277)

**무엇을**
- `editor/services/TriggerNodes` 에 다음을 더했다 (ImGui 폼과 같은 규칙).
  - 키 글 ↔ 값: `triggerParamText` · `triggerParamHint` · `parseTriggerParam` — 범위 자르기 · 정수 반올림 · Tags 식 · Prefab / 태그 db 검사.
  - 키 쓰기 / 빼기: `setTriggerParam` · `unsetTriggerParam` (선택 키만 뺀다).
  - 연결: `describeTriggerLink` · `addTriggerLink` (else 는 조건만, 같은 연결 · 자기 자신 · 없는 노드는 오류) · `removeTriggerLink`.
- `ContentPanel` 트리거 모드:
  - 편집기 위 55 % 에 노드 머리 (접기) · 키 줄 · 연결 머리 · 연결 줄을 둔다.
  - 키 줄을 고르면 편집 줄로 값을 바꾼다 ([바꾸기] · Enter · Bool Space). [키 빼기] 는 선택 키일 때만 켜진다.
  - 메뉴는 두 단이다: 범주 ▸ · 연결 더하기 ▸ (시작 → 끝 · 조건이면 else). 지우기 메뉴에 연결 줄을 더했다.

**왜**
- UI-R3-05 의 남은 칸이었다. 노드 키 · 연결은 편집기 JSON 으로만 고칠 수 있었다 (ImGui 트리거 폼은 양식).
- 종류 전부와 연결 항목을 한 메뉴에 두면 720 창보다 길어져 메뉴가 잘린다 (시험에서 드러남). 그래서 두 단으로 나눴다.

**어떻게 검증했나**
- `unit_editor` "trigger params (ADR-0277)": 수 · 정수 · Bool · Vec2 · Tags · Op · Result · 이름 · Prefab / 태그 db, 키 쓰기 / 빼기, 연결 더하기 / 오류 / 지우기.
- `unit_client_dock` "content panel (UI-R3-05, ADR-0274 · 0277)":
  - 줄 다섯 · 값 바꾸기, 빈 이벤트 이름은 오류이고 필수 키의 [키 빼기] 는 꺼짐, 머리 접기 · 펴기.
  - 지우기 메뉴 (노드 + 연결), 두 단 더하기 메뉴 · 연결 더하기 · 같은 연결 오류 · 연결 지우기.
- 전체 CTest · ci-werror · 서버 전용 구성.

**남은 일**
- 트리거 그래프 캔버스 (FEATURE_MATRIX 13) — GUI-UP-06 노드 그래프 컨트롤 뒤의 후속.

---

## 2026-12-07 — UI-R4-06: GraphicsUI 월드 패널의 재생 타임라인 막대 (ADR-0276)

**무엇을**
- `WorldPanel` 상태 줄 아래 타임라인 막대 — 재생 중이면 지나온 부분 · 손잡이, 누르고 끌면 `scrub` 미리 보기 (탐색 줄 글), 놓을 때 한 번 WorldOp Seek,
  Esc · 취소 = 그만, 포커스면 ← → Home End = 곧 탐색. 재생이 끝나면 끌던 것은 버린다.

**왜**
- UI-R4-06 의 남은 칸 "탐색 슬라이더" — ImGui 월드 창의 타임라인 슬라이더와 맞춘다 (call 칸만 있었다).

**어떻게 검증했나**
- `unit_client_dock` "world panel (ADR-0185)" 에 타임라인 — 0.25 · 0.5 자리 (152 · 304), 막대 밖은 끝 (608), 끄는 동안 의도 없음 · 놓을 때 한 번,
  Esc 뒤 놓기는 아무 일 없음, ← → Home End (101 · 99 · 0 · 608), 재생 아님 = 아무 일 없음. 전체 CTest · ci-werror · 서버 전용 구성.

**남은 일**
- 게임 칸 플레이는 장면 / 게임 Viewport 분리 (R4-02) 뒤.

## 2026-12-07 — UI-R3-10: 바깥 (OS) 파일 끌어 놓기 (ADR-0275)

**무엇을**
- 플랫폼: `PlatformEvent::FilesDropped{position, paths}` · `IWindow::setFileDropEnabled` (기본 끔). Win32 `DragAcceptFiles` · `WM_DROPFILES`
  (shell32), HeadlessWindow 는 켬 상태. X11 · Wayland · Cocoa 는 [계획].
- 서비스: `services::importExternalFiles` — 일반 파일만 복사 (폴더 · 링크 · .meta · 없는 것 · 이름 규칙은 그 파일만 건너뜀), 같은 이름은 `_2` …,
  assets/ 아래면 `importAssets` (새 id).
- Studio: 작업 공간을 그린 frame 에만 켬. `StudioWorkspace::dropExternalFiles` — 탐색기 = 그 자리의 폴더 (`dropFolderAt`), 장면 = assets/ +
  첫 그림의 개체 (dropSpriteOnWorld), 그 밖 · 프로젝트 밖 = 상태 줄. 앱 `importGuiExternalFiles` 가 서비스 · FilesChanged · 상태 줄.

**왜**
- UI-R3-10 의 남은 반쪽 — 파일 관리자에서 끌어 넣기. 플랫폼 이벤트도 바깥 파일 복사 서비스도 없었다.

**어떻게 검증했나**
- `unit_editor` "project files (UI-R3-10, ADR-0275)" (복사 · `_2` · 서로 다른 id · 건너뜀 넷 · assets 밖은 .meta 없음 · 틀린 폴더 셋),
  `unit_client_dock` "workspace (UI-R3-10, ADR-0275)" (폴더 줄 · 파일 줄 · 빈 곳 · 장면 · 콘솔 · 프로젝트 밖 · 빈 목록), app 시험 (헤드리스 창에
  FilesDropped — 창이 켜짐, 장면 = assets/pic.png + .meta · 이유 줄, 탐색기 = content/mine · 다시 훑음). 전체 CTest · ci-werror · 서버 전용 구성.

**남은 일**
- Linux · macOS 의 파일 놓기 이벤트, 실제 파일 관리자에서 끄는 실기 (R8-01 DnD).

## 2026-12-07 — UI-R3-05: 트리거 노드 일을 Editor Services 로 · 콘텐츠 패널의 노드 메뉴 (ADR-0274)

**무엇을**
- `editor/ui/TriggerForm` 의 UI 없는 노드 일을 `editor/services/TriggerNodes` 로 옮기고 (이름 그대로) 새 `addTriggerNode` (id · 팩 · 상한).
- GraphicsUI `ContentPanel::triggerMode` — 트리거 항목이면 아래 줄이 [노드 지우기 ▾] · [노드 더하기 ▾] 패널 메뉴 (범주 머리 · 구분선).
  고친 JSON 은 편집기 글로, 검사 · 적용은 기존 단추. `ContentView::content` (Prefab · 태그 기본값 — 앱이 빌려 줌).

**왜**
- UI-R3-05 — GraphicsUI 에서 트리거는 JSON 만이라 노드를 더하려면 필수 키를 손으로 써야 했다. 노드 일이 ImGui 파일에 있어 `editor/gui` 가 못 썼다.

**어떻게 검증했나**
- `unit_editor` "trigger nodes (ADR-0274)" (id · 팩 이벤트 이름 · 상한 · 깨진 nodes · nodes 없음), 기존 트리거 폼 시험 그대로 통과.
- `unit_client_dock` "content panel (UI-R3-05, ADR-0274)" — 지우기 메뉴 (연결도) · 편집기 글 따라감 · 더하기 메뉴 (항목 수 · 머리 줄은 아무 일 없음 · 첫 종류) ·
  깨진 JSON = 오류 줄 · 보기만 = 꺼짐. 전체 CTest · ci-werror · 서버 전용 구성.

**남은 일**
- 노드별 키 · 연결 양식 (지금은 편집기 JSON), 트리거 그래프 (GUI-UP-06).

## 2026-12-07 — UI-R3-03: GraphicsUI 인스펙터의 값 칸 끌기 · Prefab 고르기 (ADR-0273)

**무엇을**
- `InspectorPanel` — Int · Number 값 칸을 누르고 끌면 `dragValue` (범위 폭 1000 이하 · Percent = 슬라이더, 아니면 정수 1 · 실수 0.05 · 각도 1° /
  단위), 끄는 동안 미리 보기, 놓을 때 한 번 `submit` (setFormField 검사 → SetField). Esc · 취소 = 그만. PrefabRef 는 두 번 누르기 · Enter =
  패널 메뉴로 Prefab id 고르기 (지금 값 꺼짐, 40 개까지).

**왜**
- UI-R3-03 의 남은 칸 — ImGui 인스펙터의 DragScalar · SliderScalar · 콤보에 맞춘다. 패널 메뉴 (ADR-0271) · 포인터 쥐기 (ADR-0272) 가 생겨 가능해졌다.

**어떻게 검증했나**
- `unit_client_dock` "inspector panel (UI-R3-03, ADR-0273)" — dragValue (슬라이더 · 끌기 · 각도 · 정수 · 수 아님), maxSpeed 끌기 → 놓을 때 SetField 한 번,
  Esc 그만, 움직이지 않은 누르기, spawn_point prefab 메뉴 (3 항목 · 지금 값 꺼짐 · eco.wolf 고르기). 전체 CTest · ci-werror · 서버 전용 구성.

**남은 일**
- 개체 참조 고르기는 ImGui 도 없다 (읽기만). 키보드 ←→ 로 조금씩 바꾸기는 하지 않았다.

## 2026-12-07 — UI-R3-10: Studio 작업 공간의 패널 사이 끌어다 놓기 (ADR-0272)

**무엇을**
- 탐색기 줄을 목록 밖에 놓으면 `DropProjectFile` → `StudioWorkspace::dropProjectFile` 이 놓은 패널로: UI 디자이너 = 고른 image 의 material
  (`GameUiDesignerPanel::dropAsset` → 새 `services::dropAssetOnUiImage` — ImGui 창도 이것을 부른다), 장면 = `DropAssetOnScene` → 앱
  `dropSpriteOnWorld` (ImGui 셸의 월드에 끌어 놓기와 같다). 탐색기는 줄을 누르면 포인터를 쥔다.

**왜**
- UI-R3-10 — GraphicsUI 작업 공간에 패널 사이 끌기가 없었다 (ImGui 셸에는 두 가지).

**어떻게 검증했나**
- `unit_client_dock` "project explorer (UI-R3-10)" — UI 디자이너 (material · materials.json) · 에셋 아님 · 장면 의도 (id · 좌표) · 콘솔 (거절) ·
  Esc, app 시험 (장면에 놓기 → 앱이 dropSpriteOnWorld 의 이유를 상태 줄에). 전체 CTest · ci-werror · 서버 전용 구성.

**남은 일**
- 바깥 파일 (OS 파일 놓기) — 플랫폼 이벤트가 없다.

## 2026-12-07 — UI-R3-01: Studio GraphicsUI 프로젝트 탐색기 (ADR-0271)

**무엇을**
- `editor/gui/ProjectExplorerPanel` (탭 "프로젝트") — services::ProjectFiles 위 트리 · 접기 · 거르기 · 맥락 메뉴 (새 폴더 · 새 스크립트 · 이름
  바꾸기 · 복제 · 휴지통 · 경로 복사) · F2 · Delete · 끌어 놓아 옮기기. 패널 메뉴 `PanelContext::menu` (작업 공간이 연다).
- 앱: 의도 OpenProjectFile · NewScriptFile · ProjectFilesChanged → `applyGuiProjectFile` (콘텐츠 패널 `openScriptText` · `showScriptLine`).

**왜**
- UI-R3-01 — GraphicsUI 작업 공간에 프로젝트 파일 트리가 없었다 (ImGui 창만).

**어떻게 검증했나**
- `unit_client_dock` "project explorer (UI-R3-01)" (228 단언), app 시험 (46 단언 — 앱이 폴더를 주고 열기 의도를 상태 줄로 · 파일 바뀜),
  탭 수 21. 전체 CTest · ci-werror · 서버 전용 구성.

**남은 일**
- R3-10 패널 사이 끌어다 놓기, R3-04 썸네일. 팩 안 스크립트를 실제로 여는 앱 경로는 시험 월드가 프로젝트 팩을 읽지 않아 단위 시험 밖 (QA).

## 2026-12-07 — tests: 빌드 스냅숏 시험의 잠깐 폴더 셈을 그 시험만의 임시 폴더로

**무엇을**
- `unit_project` "package: 빌드 스냅숏 (v0.6 NG-01)" 이 `.sbx-build-*` 를 시스템 임시 폴더에서 세던 것을, 범위 동안 프로세스의 임시 폴더
  (`fs::temp_directory_path` — Windows TMP · TEMP, POSIX TMPDIR) 를 그 시험의 폴더로 바꿔서 센다 (`ScopedTempEnv`).

**왜**
- 전체 CTest (-j 6) 에서 `CHECK( 0 == 1 )` 로 한 번 떨어졌다 — 셈을 시작할 때 다른 ctest 프로세스 (패키지를 빌드하는 project_package ·
  platform_e2e · Studio 빌드 시험 등) 의 잠깐 폴더가 있었고 끝에는 지워졌다. RESOURCE_LOCK 은 unit_ide 하나만 막아, 빌드하는 시험이 늘 때마다
  목록을 고쳐야 한다 — 시험이 자기 폴더만 보게 하는 쪽이 맞다. 엔진 코드는 그대로.

**어떻게 검증했나**
- `unit_project` 단독 통과 (바꾸기 전 단독도 통과 — 겹칠 때만 떨어진다), ci-werror 빌드.

**남은 일**
- 없음.

## 2026-12-07 — UI-R3-02 · UI-R3-11: Studio 목록 패널의 맥락 메뉴 · 작업 공간의 툴팁 (ADR-0270)

**무엇을**
- 목록 패널 오른쪽 누르기 → 맥락 (`HierarchyPanel::takeContext` — 고르지 않은 개체 줄이면 그것만 고른다) → 작업 공간이 `openContextMenu`:
  개체 = 이것만 선택 · 카메라 맞추기 · 지우기, 그룹 = 접기 / 펴기 · 그룹 지우기 (새 의도 RemoveGroup → `EditorGroups::remove`).
- DockWorkspace 툴팁 — 머문 지 30 frame 뒤 포인터 아래 상자 (`setTooltip` · 툴바 안내), 메뉴 · 떠 있는 창 · 끌기 중에는 없고 누르기 · 키 · 휠 뒤
  숨김. frame 차례로 센다.
- TASK_REGISTRY: R3-02 · R3-11 Done, R3-07 · R3-08 은 실제 창만 남아 QA 로.

**왜**
- R3-02 의 마지막 칸 (ImGui "목록" 창의 맥락 메뉴) 과 R3-11 — OverlayManager 가 들어온 뒤에도 Studio 패널에는 맥락 메뉴 · 툴팁이 없었다.

**어떻게 검증했나**
- `unit_client_dock` hierarchy panel (UI-R3-11) — 고른 줄 · 고르지 않은 줄 · 지우기 (구분선 뒤 · 권한 없으면 꺼짐) · 그룹 (접기 · 지우기) · 빈 곳 ·
  Esc, workspace toolbar — 툴팁 30 frame · 누르면 숨김 · setTooltip 이 먼저 · 창 오른쪽 끝. 전체 CTest · ci-werror · 서버 전용 구성.

**남은 일**
- 콘텐츠 목록 · 인스펙터 섹션의 맥락 메뉴 (같은 길), R3-01 Project Explorer · R3-10 끌어다 놓기.

## 2026-12-07 — UI-R2-04 · UI-R2-08: Studio 작업 공간의 명령 팔레트 · 명령의 켜진 상태 (ADR-0269)

**무엇을**
- `CommandService::setChecked` · `checked` · `checkable` — 명령에 켜진 상태를 따로 단다 (CommandSpec 칸은 그대로). Studio 가 tool.* · world.pause ·
  studio.build · view.grid · view.* 켜고 끄기 · 테마에 단다 (ImGui 툴바와 같은 원천).
- 작업 공간 툴바 단추의 눌린 모양 · 메뉴 명령 항목의 체크 칸. 모드 배지는 상태 표시줄 (ADR-0189) 에 둔다.
- `StudioWorkspace::openPalette` — 떠 있는 CommandPalette (IDE 와 같은 것), 고르면 RunCommand. `studio.palette` 가 작업 공간이 열려 있으면 이것을.

**왜**
- UI-R2-04 · R2-08 의 남은 칸 — GraphicsUI 작업 공간에서 팔레트가 ImGui 로 열렸고, 툴바에 지금 툴 · 일시정지 · 빌드 중이 보이지 않았다.

**어떻게 검증했나**
- `unit_editor` command service 켜진 상태, `unit_client_dock` workspace command palette · toolbar (눌린 모양 · 그 자리 · 메뉴 체크) · app (홈 →
  작업 공간 → studio.palette → 찾기 → Enter 로 테마 · Esc). 전체 CTest · ci-werror · 서버 전용 구성, check_includes · check_docs.

**남은 일**
- 툴바 글이 상태로 바뀌는 것 ("재개" · "빌드 중…") 은 ImGui 만. 실제 창 QA (Q-02).

## 2026-12-07 — UI-R5-02: GraphicsUI 콘텐츠 패널의 스크립트 포맷 (Shift+Alt+F)

**무엇을**
- ContentPanel 의 스크립트 편집기에서 Shift+Alt+F = `script::formatSource` (IDE 와 같은 서식기 — ADR-0234, script/tools — ADR-0268). 바뀐 줄 구역만
  한 되돌리기 단계 (`CodeEditor::assignText`), 이미 맞음 · 문법 오류 · 보기만은 알림 줄.

**왜**
- R5-02 의 마지막 칸 "포맷" — 언어 서비스에 포맷터가 없던 때의 남은 일. IDE-P7-03 의 서식기가 생겨 같은 것을 쓴다.

**어떻게 검증했나**
- `unit_client_dock` content panel (UI-R5-02) — 맞춤 · Ctrl+Z / Y · 다시 맞춤 = 이미 맞음 · 문법 오류는 글 그대로 · 보기만. 전체 CTest.

**남은 일**
- UI-R5-05 (한국어 IME · 대용량 실기 — QA).

## 2026-12-07 — APP-B-03: 스크립트 언어 도구를 SandboxScriptTools 로 — 런타임 링크 · include 금지 (ADR-0268)

**무엇을**
- `script/lang/` 의 LanguageService · LanguageIndex · MemberCatalog · ProgramCache · Formatter 를 `script/tools/` 로 (git mv) — 새 정적 라이브러리
  SandboxScriptTools (PUBLIC SandboxScript). SandboxEditorServices 가 PUBLIC 으로 링크 (ScriptAssist).
- 링크 금지: Core · Network · Server · ClientRuntime · ClientGame · SandboxClient · sbx_sim_check · sbx_net_probe (sbx_forbid_link).
- check_includes `script-tools` 규칙 + 픽스처 둘 (script/vm/BadTools · core/BadScriptTools) — selftest 기대 28 → 30.
- include 경로 13 파일, 문서 (19 · 17 · 15 · 25 · 27 · 13 · MODULE_DEPENDENCIES D4 · PLATFORM_ROADMAP B-03 Done · MIGRATION_PLAN · AGENTS.md 경계).

**왜**
- 게임 런타임은 패키지의 .ts 를 열 때 컴파일러 · VM 만 쓴다. 언어 도구는 제작 프로그램만 쓰는데 경계가 강제되지 않았다 (D4).

**어떻게 검증했나**
- 측정 (game-only Release, 전 = 뒤): Server 3,656,192 · Client 5,772,288 · sandbox 3,881,472 · sbx 3,800,576 바이트 — 정적 링크가 이미 쓰지 않는
  오브젝트를 빼고 있었다. 링크 줄: Server · Client 에 ScriptTools 없음. Debug lib: SandboxScript 22,271,808 · SandboxScriptTools 4,596,074.
- check_includes 실제 트리 0 · 픽스처 30. 전체 CTest · ci-werror · 서버 전용 구성 · check_docs.

**남은 일**
- Client / Server 패키지 분리 (APP-C-04).

## 2026-12-07 — APP-C-05: 일반 Client 실행에 개발 화면이 없다 — 끝 보고 "ImGui 창:" 과 시험

**무엇을**
- AppShell `ImGuiLayer::shownWindows` — 처음부터 Begin 한 최상위 창 이름 (기본 창 · 자식 · 툴팁 · 팝업 · "##" 뒤 빼고).
- 게임 층 GameLaunch 의 끝 보고에 "ImGui 창: <이름 · 이름 | 없음>" (SandboxClient · SandboxStudio 둘 다 — Studio 는 셸 · 도킹 창).
- 시험: test_imgui_layer (센다 · 빼는 것), player_mode 가 Player 홈 · --world · --play 에서 개발 · 진단 창 (시뮬레이션 · 통계 · 네트워크 ·
  스크립트 프로파일 · 접속자 · 콘텐츠 · 인스펙터 · 테스트 · ImGui 데모) 이 없는지 — 홈은 "Sandbox Player" 하나.
- 문서: PLATFORM_ROADMAP C-05 Done, APPLICATION_BOUNDARIES ✅, MANUAL-QA 에 창 확인 칸.

**왜**
- C-05 의 남은 칸은 "진단 창 없음 (시험)" 과 창 QA. 진단 창 코드는 C-02 뒤 Studio 앱에만 있어 링크로는 막혀 있었지만, 실행 중에 무엇이 그려지는지
  본 시험은 없었다. 메뉴 배경은 고정 색 (kMenuClear) — 지우기 색 데모는 남아 있지 않다.

**어떻게 검증했나**
- 손으로: SandboxClient 홈 "ImGui 창: Sandbox Player", --play · --world "없음", Studio --world "WindowOverViewport_…" (도킹 바탕).
- CTest player_mode · unit_client · client_* · platform_e2e 통과. 전체 CTest · ci-werror · 서버 전용 구성, check_includes · check_docs.

**남은 일**
- 실제 창 QA (MANUAL-QA — 창을 띄우지 않는 작업 환경).

## 2026-12-07 — APP-G-01 조각 2: 플랫폼 통합 시나리오 platform_e2e · 테스트 세션 고침 · Hub `--launch-append` (ADR-0267, G-01 완료)

**무엇을**
- CTest `platform_e2e` (tests/project/platform_e2e.cmake): 묶음 여섯을 합친 새 설치 · 빈 사용자 폴더에서 sandbox version → create (board) ·
  validate · test → Studio 열기 · 테스트 세션 → IDE → package → 분리 서버 · Client 접속 → --play → Hub 읽기 · 띄우고 먼저 끝남. 프로젝트 ·
  설치 폴더 바이트 그대로.
- editor/services/TestService: 클라이언트에 프로젝트 `--content <프로젝트>/content` (있으면), 자동 시험의 서버는 `--stop-file` — 클라이언트가
  모두 끝나면 poll 이 쓴다 (전에는 `--ticks F/2+300 --exit`).
- Hub `--launch-append "<인자 …>"` (헤드리스 시험 — 행동이 실제로 따로 띄운다, 명령 끝에 그 인자들).
- PLATFORM_TEST_MATRIX: 모든 줄이 ✅ 또는 사유. "통합 시나리오" 줄을 더했다.

**왜**
- G-01 완료 조건. 손으로 흐름을 돌리다 찾은 결함 둘: (1) 테스트 세션 클라이언트가 프로젝트 팩 게임에 접속하지 못했다 ("팩 'ttt' 을 찾을 수
  없다" — studio_test_session 은 엔진 팩 프로젝트라 몰랐다), (2) 차례 게임은 틱이 가지 않아 자동 테스트 세션의 서버가 끝나지 않았다 (Studio 가
  영원히 기다림).

**어떻게 검증했나**
- 손으로 (build/windows-msvc 실행 파일 · 빈 사용자 폴더): 고치기 전 테스트 세션 player-1 로그 "팩 'ttt' 을 찾을 수 없다" · 서버 "tick 0 · 접속 0"
  반복 → 고친 뒤 player-1 · 2 InWorld · "클라이언트가 모두 끝났다 — 서버를 멈춘다" · 모두 종료 0. Hub 가 띄운 Client 의 보고 묶음이 Hub 가 끝난
  뒤 2 초 안에 생김.
- CTest platform_e2e 39 초 (Debug), studio_test_session · unit_editor (멈춤 파일 · content 단위 시험) · unit_hub (`--launch-append`).
  전체 CTest · ci-werror · 서버 전용 구성, check_includes · check_docs.

**남은 일**
- 패키지만 가진 플레이어의 접속에는 아직 `--content <프로젝트>/content` 가 필요하다 (APP-C-04). 실제 창 · Linux · macOS (G-03).

## 2026-12-07 — APP-G-01 조각 1: 게임만 구성 — `SBX_BUILD_STUDIO` · 제작 화면 라이브러리의 조건 (ADR-0266)

**무엇을**
- `SBX_BUILD_STUDIO` (기본 ON — SandboxStudio · SandboxStudioApp, Client 가 켜졌을 때만). Studio OFF + 시험 ON 은 구성이 멈춘다 (시험이 Studio 를 쓴다).
- 내부 값 `SBX_BUILD_AUTHORING_GUI` — OFF 면 editor/ (Editor · GuiKit · StudioGui) · ide/gui · hub/gui 를 만들지 않는다. 서비스 라이브러리는 그대로.
- 루트 CMakeLists 의 검사 `SBX game-only build` (제작 타깃이 생기면 멈춤), CTest `arch_game_only_configure` · `arch_studio_off_needs_tests_off`.
- apps/client: Studio 앱 · 실행 파일을 `if(SBX_BUILD_STUDIO)` 로, 실행 파일 공통 설정 foreach 는 없는 타깃을 건너뛴다.

**왜**
- 요청 15 장 "한 프로그램만 빌드할 때 관계없는 것을 빌드하지 않는다" — Client 가 제작 코드를 링크하지 않게 된 뒤 (ADR-0263) 에도 빌드는 제작
  라이브러리를 늘 컴파일했다. PLATFORM_TEST_MATRIX "프로그램별 독립 빌드" ◐ 의 남은 칸.

**어떻게 검증했나**
- `build/game-only` (Ninja Multi-Config, MSVC /WX Debug): 383 단계, 실행 파일 SandboxClient · SandboxServer · sbx · sandbox · sbx_sim_check ·
  sbx_net_probe, .lib 에 Editor · GuiKit · StudioGui · StudioApp · IdeGui · HubGui 없음. `SandboxClient --headless --frames 5`,
  `SandboxServer --world random_walk_1k --port 7791 --ticks 600 --exit` 에 `SandboxClient --headless --connect 127.0.0.1:7791 --frames 120` (복제 tick 115),
  `sandbox version` 호환 (Studio · IDE 없음), `sbx_release_components` → client · server · sdk 묶음만.
- 기본 구성 · ci-werror 빌드, 전체 CTest, 서버 전용 구성, check_includes · check_docs.

**남은 일**
- APP-G-01 조각 2: 합친 새 설치 · 빈 사용자 설정에서 플랫폼 e2e 시나리오 (create → validate → Studio · IDE 헤드리스 → package → 서버 → Client 접속 →
  .sbpkg 재생), 표의 남은 ◐ 정리. CI 에 게임만 빌드 잡은 없다 (구성 검사만).

## 2026-12-07 — APP-F-02: 기계가 읽는 프로그램 판 `--version-json` · 섞인 설치의 형식 판 검사 · 묶음의 구성 목록 (ADR-0265)

**무엇을**
- `core/version/ProgramVersion` — `programVersionJson` 한 곳에서 JSON 한 줄 (판 · 커밋 · 툴체인 · 형식 판 sim · bytecode · hostApi · package · manifest ·
  world · worldSchema · replay · lock). 일곱 실행 파일에 `--version-json` (Client · Studio · Server 는 protocol 을 더한다). 사람이 읽는 `--version` 그대로.
- appservices/ProgramCatalog: `parseProgramVersion` · `versionLineOf` · `probeProgramVersion` · `checkCompatibility` (같은 키의 값이 다르면 오류, 판 ·
  커밋만 다르면 참고, JSON 없는 옛 빌드는 참고). `probeVersions` 는 `--version-json` 먼저, 안 되면 `--version` 첫 줄.
- `sandbox version` 에 호환 줄 · 종료 1, `version --json`, `--version-json`. Hub 는 다시 읽을 때 경고 "프로그램 호환 안 됨".
- make_release: 묶음마다 `components/<종류>.json` (묶음 · 데이터 · 실행 파일마다 sha256 · 크기 · 그 파일의 --version-json — 돌려서 받는다).
- 시험: unit_tools (test_program_version), CTest `version_json_<프로그램>` 일곱 · `version_compat` (가짜 프로그램 `sbx_version_stub` — 시험만),
  release_components · release_bundle 에 구성 목록.

**왜**
- APP-F-01 의 묶음을 같은 곳에 풀면 판이 다른 프로그램이 섞일 수 있다 — 지금은 접속 · 패키지 열기에서야 거절된다. 미리 알리고, 설치 · 업데이트
  (F-03) 가 읽을 목록을 묶음에 둔다.

**동작 변경**
- `sandbox version` 은 형식 판이 다르면 종료 1 (전에는 늘 0). 판 줄이 `--version-json` 에서 만든 모양 (sbx 줄에 commit · 시스템 · 컴파일러).

**어떻게 검증했나**
- 일곱 실행 파일 `--version-json` 을 직접 돌림 (같은 빌드 — formats 같음). version_compat 의 첫 판은 가짜 서버 JSON 을 CMake `string(JSON)` 이
  여러 줄로 써서 "판을 알 수 없다" 로 떨어졌다 — 한 줄로 고쳐 통과 (프로그램이 내는 줄은 한 줄 — probe 는 `{` 로 시작하는 줄 하나를 읽는다).
  구성 · 빌드 Debug · ci-werror, 서버 전용 구성, 전체 CTest, check_includes · check_docs.

**남은 일**
- 구성 목록을 읽는 쪽 (설치 · 업데이트 — APP-F-03). IPC 판 · Host API 지문은 넣지 않았다 (각자 거절). 통합 시나리오 (APP-G-01).

---

## 2026-12-04 — APP-F-01: 프로그램별 배포 묶음 — make_release 의 COMPONENT, 같은 곳에 풀면 합쳐진다 (ADR-0264)

**무엇을**
- `tools/release/make_release.cmake` 에 `COMPONENT` (기본 full — 옛 묶음): hub · client · server · studio · ide · sdk. 실행 파일 · 데이터는 그 프로그램이
  `io::dataDir` 로 읽는 것만 (Hub 없음, Client content · assets, Server content, Studio · IDE · SDK 는 + samples · sdk · docs, Studio 는 테스트
  세션의 Client · Server 같이). zip 이름 sandbox-<종류>-<버전>-<플랫폼>.zip, 안의 폴더는 모두 sandbox-<버전>-<플랫폼>/ (합쳐진다), 안내
  BUILD-<종류>.txt (프로그램 목록 · 그 묶음의 실행 안내). SHA256SUMS.txt 는 다른 묶음 줄을 남기고 합친다. `SYMBOLS=OFF` 로 기호 zip 끄기.
  모으는 폴더는 OUT/.stage-<종류> (만든 뒤 지운다).
- `tools/release/CMakeLists.txt`: `sbx_release_<종류>` (실행 파일 타깃이 있을 때만) · `sbx_release_components` (한 타깃의 명령으로 차례대로).
  CI windows 잡의 패키지 단계에 sbx_release_components.
- CTest `release_components` (tests/project/release_components.cmake).

**왜**
- APP-F-01: Hub · Client · Studio · IDE · Server · SDK + CLI 를 따로 받게. C-02 (ADR-0263) 로 Client 가 제작 코드 없이 서게 되어 가능해졌다.

**어떻게 검증했나**
- CTest release_components (62 초 — 기호 없이; 처음 기호를 넣은 판은 Debug PDB (SandboxClient.pdb 1.2 GB — 측정) 때문에 490 초여서 SYMBOLS=OFF)
  · release_bundle (전체 묶음 — 기호 포함) 통과. 빌드 폴더에서 `sbx_release_hub` 타깃을 실제로 돌려 zip · 기호 zip · SHA256SUMS 합치기 (옛 0.4.0 줄을
  남김) 를 확인. 구성 · 빌드 Debug · ci-werror, 서버 전용 구성 (컴포넌트 타깃은 server · sdk 만 생긴다), 전체 CTest, check_includes · check_docs.

**남은 일**
- 설치 · 업데이트 · 롤백 (APP-F-03), 기계가 읽는 구성 목록 · 판 (components.json — APP-F-02, 다른 판의 묶음을 합쳤을 때 검사), 서버 Dockerfile [계획].

---

## 2026-12-04 — APP-C-02 조각 2: 실행 파일마다 main — 공용 준비 · 끝 보고는 게임 층 GameLaunch, SandboxClient 는 제작 코드를 링크하지 않는다 (ADR-0263, C-02 완료)

**무엇을**
- `apps/client/GameLaunch.{hpp,cpp}` (SandboxClientGame) — 옛 main 의 공용 부분: 옵션 거절 (앱마다 — Client 는 제작 옵션, Studio 는 게임 열기) ·
  도움말 · 판 · 충돌 보고 · 사용자 설정 · 안전 모드 · 새 버전 피드 · 키 바인딩 · 창 · 렌더러 · 오디오 · 시작 세션 · ImGui · 게임패드 · 페이싱 →
  `fill(GameConfig&)` → `run(app, 앱의 끝 보고)` (월드 · 프레임 · 스크립트 · 자동 플레이 · 로컬 서버 · --report-on-exit · 에셋 → 닫기 → 끝 줄).
- `apps/client/main.cpp` = SandboxClient (GameLaunch + player.json 라이브러리 + PlayerApplication). 새 `apps/client/studio/main.cpp` =
  SandboxStudio (GameLaunch + studio.json · 프로젝트 · 자동 저장 · 레이아웃 · 테스트 세션 · 빌드 + StudioApplication + GraphicsUI 평균 줄).
- CMake: 정적 라이브러리 SandboxClientApp 과 `SBX_APP_STUDIO` 를 없앰. ClientOptions · GameLaunch 는 SandboxClientGame (SandboxCrash 를 PUBLIC
  으로 — 충돌 보고 · 시험 훅), SandboxClient → SandboxClientGame, SandboxStudio → SandboxStudioApp. 새 규칙
  `sbx_forbid_link(SandboxClient SandboxStudioApp SandboxEditor SandboxEditorServices SandboxStudioGui SandboxGuiKit SandboxIdeGui SandboxIdeServices)`,
  Hub 금지 목록에 SandboxClientGame. check_includes: main · GameLaunch · ClientOptions 는 `CLIENT_GAME`.

**왜**
- C-02 의 마지막 막힘: 앱 클래스는 조각 1 로 나뉘었지만 main · 링크가 하나라 SandboxClient 실행 파일이 Editor · StudioGui · EditorServices 를
  계속 링크했다. 준비 · 끝 보고를 두 main 에 복사하지 않으려 게임 층으로 올렸다.

**어떻게 검증했나**
- configure 의 링크 목록 (impl-Debug.ninja): SandboxClient 에 Editor · EditorServices · StudioGui · GuiKit · StudioApp 없음 (sbx_forbid_link 통과),
  SandboxStudio 는 그 다섯을 링크. 구성 · 빌드 Debug · ci-werror (/WX), 서버 전용 구성, 전체 CTest (project_doctor 제외 — client_* · studio_* ·
  player_mode · release_bundle 포함), check_includes · check_docs.

**남은 일**
- 창 QA (Player 화면 · 알림 · 테마) 는 APP-C-05 와 같이. Linux · macOS 확인은 리팩터링 뒤.

---

## 2026-12-04 — APP-C-02 조각 1: Player 앱 PlayerApplication (게임 층) · 리플레이 뷰어 ReplayViewer (런타임) (ADR-0262)

**무엇을**
- `apps/client/player/PlayerApplication.{hpp,cpp}` (SandboxClientGame) — `PlayerConfig : GameConfig`, GameApp 위의 IGameAppHost: "알림" 창 ·
  최근 게임 · 오류 화면 · 게임 열기 · 보고 묶음 · 늦은 피드 · 제목 ("Sandbox Player" · "<게임> — Sandbox Player"). 편집 통로 · Studio 키 · 명령 없음.
- `apps/client/ReplayViewer.{hpp,cpp}` (SandboxClientRuntime) — Studio 의 replayFrame 을 꺼냄. GameApp 이 렌더 · 호스트 afterRender 뒤에 WorldOp
  결과를 꺼내 새 훅 `worldOpOutcomes` (Studio 의 편집기 그룹) → 뷰어. `replayName · replayQuitAtEnd · replaySeek` 는 GameConfig 로.
- 공용: GameConfig 에 `appName · engineVersion · notices · lateFeed`, GameApp.hpp 에 `OpenedWorld · OpenWorldFn`, ReleaseFeed 에 `takeLateFeed`,
  게임 층 `ui/NoticesPanel` (drawNotices — DebugPanels 에서).
- StudioApplication 에서 Player 모드 (playerMode · library · playError · playerFrame · playerOpen · playerReport) 를 지움.
- main: SandboxClient 면 PlayerApplication, SandboxStudio 면 StudioApplication (같은 준비 · 끝 보고 — `fillGame` · `finish`).
- 시험: `test_replay_viewer` (뷰어 단위 2 · GameApp 통합 1), `test_player_mode` 의 앱 시험을 PlayerApplication 으로 + 게임 열기 (성공 · 실패) ·
  제목 · 최근 게임 · 늦은 피드 시험.

**왜**
- C-02 의 막힘: SandboxClient 는 Studio 클래스를 playerMode 로 돌렸다 — 앱 클래스가 제작 코드에 묶여 링크를 뺄 수 없었다. 그 모드에서도 편집
  통로가 붙어 에디터 키가 살아 있었다 (ADR-0242 "편집 없음" 과 어긋남).

**동작 변경 (의도)**
- SandboxClient 에서 에디터 키 (월드 클릭의 에디터 선택 · 1~5 · Delete · Ctrl+Z/Y · F · Ctrl+S) 가 듣지 않는다 — 클릭은 게임의 박스 선택.
  Player 테마는 어두움 고정 (studio.json 을 따르지 않는다). SandboxStudio 는 player.json 경고를 알림에 넣지 않는다.

**어떻게 검증했나**
- 구성 · 빌드 Debug · ci-werror (/WX), 서버 전용 구성, 전체 CTest (project_doctor 제외 — player_mode · client_replay · client_* · studio_* 포함),
  check_includes (ReplayViewer 는 CLIENT_RUNTIME, NoticesPanel 은 CLIENT_GAME) · check_docs.

**남은 일**
- C-02 조각 2: main 나누기 (공용 준비 · 끝 보고를 게임 층으로, SandboxClient main = PlayerApplication 만) · SandboxClient 링크 목록에서
  SandboxStudioApp · Editor · StudioGui · EditorServices 빼기 (sbx_forbid_link). 창 QA (Player 화면 · 알림 · 테마) 는 C-05 와 같이.

---

## 2026-12-04 — network: 서버보다 먼저 뜬 ENet 클라이언트가 접속하지 못하던 Windows 경합 (ADR-0261 — 옆 가지 05f831f 를 가져옴)

**무엇을**

- 2026-12-02 에 옆 가지에서 고친 것 (05f831f) 을 이 가지로 가져왔다 (사용자 결정, 2026-12-04). APP-C-02 조각 1 로 SandboxClient 가
  Studio 서비스를 만들지 않아 빨리 뜨면서 Studio 테스트 세션의 클라이언트가 서버보다 먼저 보내는 일이 늘 일어났다 (studio_test_session 이
  매번 떨어짐). 이 가지의 ADR-0174 는 GraphicsUI 통합이라 번호를 0261 로.

- Windows MSVC Debug 에서 `net_server_probe_smoke` (47791) · `studio_test_session` (47913) 이 "접속 실패 … (응답 없음)" 으로 떨어졌다.
  서버와 클라이언트를 동시에 띄우는 시험이고, Debug 서버의 시작이 느려져 클라이언트의 첫 CONNECT 가 bind 전에 가는 일이 잦아졌다.
- 원인: 빈 포트로 보낸 UDP 의 ICMP port-unreachable 이 Windows 소켓에 "연결 재설정" 상태를 남겨, 그 뒤 서버가 떠서 답해도 그
  소켓은 받지 못한다 (ENet 이 `WSAECONNRESET` 을 무시하는 것으로는 회복하지 않는다). .NET UdpClient 로 따로 재현 — 40 초 동안 회복하지
  않고, `SIO_UDP_CONNRESET = FALSE` 를 건 소켓은 첫 답을 받는다.
- `EnetTransport` 가 클라이언트 · 서버 소켓을 만든 뒤 Windows 에서 `WSAIoctl(SIO_UDP_CONNRESET, FALSE)` (ADR-0261). 08-NETWORK 2장 표 ·
  net_smoke.cmake 머리 주석.
- 회귀 시험 `test_enet` "a client that starts before the server binds still connects" (빈 포트로 0.7 초 보낸 뒤 서버를 띄움).

**검증**

- 이 가지 (2026-12-04): 빌드 Debug · ci-werror (/WX), 서버 전용 구성, 전체 CTest 127/127 (project_doctor 빼고 — test_enet 회귀 시험 · studio_test_session · net_server_probe_* 포함), check_includes · check_docs.

옆 가지에서 (Windows MSVC Debug, 2026-12-02):

- 고치기 전 바이너리: probe 를 서버보다 2 초 먼저 · 동시에 띄우면 접속 못 함, 서버 먼저 1.5 초면 접속 (재현).
- 새 시험: ioctl 을 막은 빌드에서 실패 (`REQUIRE(!ce.empty())`), 켠 빌드에서 3 번 통과.
- `ctest -R "net_server_probe|studio_test_session"` 4 번 연속 3/3 통과.
- 전체 ctest (project_doctor 빼고, -j 4) 96/96 통과 (건너뜀 2 — studio_gui_smoke · arch_link_boundary_selftest, 원래 건너뜀).
- /WX 빌드 (SandboxNetwork · SandboxTests), check_includes 0 건, check_docs 0 건.

**남은 일**

- Git Bash 에서 ctest 를 돌리면 probe 출력의 한글이 깨져 net_smoke 의 정규식이 맞지 않는다 (PowerShell · cmd 에서는 통과) —
  이 변경과 무관한 실행 환경 문제, 그대로 둔다.

---

## 2026-12-03 — APP-B-02 조각 8: Studio 앱 라이브러리 SandboxStudioApp — StudioApplication (ADR-0260, B-02 완료)

**무엇을**
- `apps/client/Application.{hpp,cpp}` → `apps/client/studio/StudioApplication.{hpp,cpp}` (git mv, 클래스 `StudioApplication`). 옛 이름 헤더
  `apps/client/Application.hpp` = `using Application = StudioApplication` (main · 시험 그대로).
- 정적 라이브러리 `SandboxStudioApp` — StudioApplication 과 Studio 쪽 창 · 모델 (StudioHome · StudioShell · EditChannel · ProcessLauncher ·
  DebugPanels · PlayersPanel · WorldPanel · GamePanel · Gui*Model · ScriptPanel). `SandboxClientApp` 은 명령줄 (ClientOptions) + 별칭만.
- 링크 금지 — 게임 층 · 런타임 · 테마 · 공통 서비스 · Hub · CLI ↛ SandboxStudioApp, 서버 · 도구 전용 구성의 GUI 타깃 목록에 더함.
- 시험 실행 파일의 앱 소스 목록: StudioApplication 새 경로, ActionPanel 은 게임 층 라이브러리에서 (두 번 넣지 않는다).

**왜**
- APP-B-02 받아들이기 조건 (게임 앱 클래스 · StudioApplication 라이브러리 · 시험 통과) — Studio 를 빼고 링크할 단위가 생겨 C-02 는 Client main 을
  GameApp + Player 호스트로 세우는 일이 된다.

**어떻게 검증했나**
- 구성 (링크 경계 검사 통과) · 빌드 Debug · ci-werror (/WX), 서버 전용 구성, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일**
- C-02: Player 화면 호스트 (Player 홈 · 알림 · "게임" · "행동" 창 · 키 창) 를 게임 층에, SandboxClient main 을 GameApp 위로 — 링크 목록에
  Editor · StudioGui · EditorServices 없음.

---

## 2026-12-03 — APP-B-02 조각 7: 게임 앱 GameApp — 프레임 루프는 게임 층, Studio 는 IGameAppHost (ADR-0259)

**무엇을**
- `apps/client/GameApp` (SandboxClientGame) — `GameConfig` (게임 프레임 설정 칸) · `IGameAppHost` (Studio 훅 — 기본은 아무것도 안 함) ·
  `GameApp` (창 · 입력 · 엔진 키 · 상태 기계 · 프레임 수 · 종료 코드 · 제목 · GameWorldFrame · GameUiFrame · KeyRebinder · "행동" 상태,
  `frame(host)` · `run` · `statusLine` · `applyKeysRequest`). 차례는 Application::frame 그대로.
- `Application` — `AppConfig : GameConfig`, `private IGameAppHost` 로 훅만 구현 (레이아웃 · GraphicsUI 작업 공간 캡처 · Studio 키 ·
  늦은 소식 · 에디터 클릭 훅 · 빠른 저장 · 에디터 오버레이 · drawUi (셸 · 패널 · 홈 · Player 화면) · 홈 · 빌드 · 자동 저장 · 레이아웃 ·
  리플레이 · 끝낼 때 저장 · 제목 · 에디터 상태). `frame()` · `run()` 은 GameApp 에. 창 이벤트 · 입력 · 상태 기계 · 진단 줄 코드가 빠졌다.
- `apps/client/ui/ActionPanel` 을 게임 층으로 (쥔 행동 = 게임 입력). 행동 목록이 없어지면 놓기는 GameApp.
- include 규칙 CLIENT_GAME, 시험 `tests/unit/client/test_game_app.cpp` (3 케이스 — Studio 없이 상태 흐름 · 진행 · 렌더 · 제목 · 닫기 ·
  종료 키 · maxFrames · quitWhen · 실패 종료 코드 1 · 호스트 훅 차례 · 제목 · 에디터 오버레이).

**왜**
- C-02 (Client 가 제작 코드를 링크하지 않음) 의 전제 — 게임만 도는 프레임 루프가 Studio 밖에 있어야 한다.

**어떻게 검증했나**
- client 167 · graphics ui dock workspace 44 · editor 104 케이스 (나누기 전과 같은 시험) + 새 game app 3, 빌드 Debug · ci-werror (/WX),
  서버 전용 구성, 전체 CTest (project_doctor 제외), check_includes · check_docs. `studio_test_session` 은 이 변경 전부터의 UDP 문제 (05f831f).

**남은 일**
- B-02: StudioApplication — Application (Studio 훅 · 셸 · 패널) 을 Studio 라이브러리로, 그 뒤 C-02 (Client 실행 파일이 GameApp 위에서 —
  Player · --world 게임, 제작 코드 링크 없음).

---

## 2026-12-03 — APP-B-02 조각 6: 게임의 월드 프레임을 한 곳에 — GameWorldFrame (ADR-0258)

**무엇을**
- `apps/client/GameWorldFrame` (SandboxClientRuntime) — `GameKeys` (종료 · Esc · 카메라 · 선택 · 시뮬레이션 · 격자 · 자세히 — 엔진 키 찾기) ·
  `GameWorldFrame` (syncViewport · input — 카메라 → 쥔 행동 → 게임 키 → 클릭 (에디터 훅 · 없으면 박스 선택) → 격자 · 자세히 → 휠 →
  시뮬레이션 키, step = stepWorld + 끄는 박스, addTimings, setDetailOverlay). RenderWorld · CameraControl · BoxSelect · PlayInput · 자세히 보기 ·
  FrameTimingStats · 스크립트 소리 수를 갖는다.
- `Application` — 위 멤버 일곱과 게임 키 열여섯을 `m_game` 하나로. `handleWorldInput` 은 입력 값을 담고 편집 통로가 있으면 에디터 훅
  (툴 · F 초점) 을 넘긴 뒤 빠른 저장만 (Studio 키). Studio 키 (`m_ids`) 는 패널 · 에디터 툴 · 되돌리기 · 초점 · 저장만 남음.
- include 규칙 CLIENT_RUNTIME, 시험 `tests/unit/client/test_game_world_frame.cpp` (3 케이스 — 가짜 세션).

**왜**
- 게임 앱 클래스 (B-02 다음) 가 Studio 없이 월드 프레임을 멤버 하나로 돌리게 — 조각 4 · 5 의 부품에 그 상태 · 키 · 차례를 붙였다.

**어떻게 검증했나**
- 새 시험 3 케이스 + world* 시험, 빌드 Debug · ci-werror (/WX), 서버 전용 구성, 전체 CTest (project_doctor 제외), check_includes · check_docs.
- `studio_test_session` 은 이 변경 전 커밋 (6575773) 에서도 "서버에 player-1 가 들어오지 않았다" 로 실패한다 — Windows UDP ICMP
  connreset (Debug 서버가 늦게 뜰 때) 로, 곁가지 커밋 05f831f 가 고치는 문제 (머지는 사용자 결정 대기).

**남은 일**
- B-02: 게임 앱 클래스 (창 이벤트 · 입력 · 게임 UI · 오디오 · 렌더 · 제목을 GameWorldFrame 위에) · StudioApplication, 그 뒤 C-02.

---

## 2026-12-03 — CTest 밖이던 시험 묶음 등록 (unit_client_dock · unit_game), 콘텐츠 패널 서명 안내 고침

**무엇을**
- `tests/CMakeLists.txt` — `_sbx_suites` 에 `game` (samples/omok 자동 플레이 — ADR-0166), 클라이언트 빌드에 `unit_client_dock`
  (`--test-suite=graphics ui dock workspace` — 이름에 빈칸이 있어 따로). 둘 다 같은 "케이스 0 개면 실패" 검사.
- `editor/gui/ContentPanel.cpp` `scriptHoverDue` — 서명 안내 (`ctx.read(` 를 치면 read 의 설명) 의 물음 글에 `)` 를 넣을 때, 편집기가 자동으로 닫은
  `)` (ADR-0233) 가 캐럿 뒤에 이미 있으면 넣지 않는다. 그동안은 `ctx.read())` 로 물어 분석이 실패해 서명이 뜨지 않았다. IDE 의
  `ScriptCodeAssist` 는 ADR-0233 때 고쳤고 Studio 콘텐츠 패널만 빠졌다.

**왜**
- 조각 5 검증 중 발견: 두 스위트가 CTest 에 등록되지 않아 (unit_client 는 "client" 스위트만 고른다) 콘텐츠 패널 시험 실패가 드러나지 않았다.

**어떻게 검증했나**
- "graphics ui dock workspace" 44/44 (5735 단언 — 고치기 전 43/44, `REQUIRE(ed.tip())` 서명 단계), "game" 2/2. 진단: hover 의 요청 · 답 ·
  팁은 정상, 서명 물음 글에서 `script::hover` 가 nullopt. 전체 CTest (project_doctor 제외 — 새 두 줄 포함), Debug · ci-werror.

**남은 일**
- 없음 (APP-B-02 는 계속).

---

## 2026-12-03 — APP-B-02 조각 5: 월드 진행 · 세션 흐름을 게임 런타임으로, 스크립트 오버레이를 게임 층으로 (ADR-0257)

**무엇을**
- `apps/client/WorldStep` (SandboxClientRuntime) — `stepWorld` (관심 영역 = 카메라가 보는 곳 → update → client 스크립트 소리 이벤트 세기 ·
  기록 → RenderWorld 비우고 다시 채우기, 월드 · 추출 시간을 돌려줌) · `advanceSession` (세션 실패 → Shutdown + 실패 글자, MainMenu →
  Connecting, Connecting · 준비됨 → InWorld, 요청이 이미 있으면 그대로). `Application::frame` 은 두 함수를 같은 차례로 부른다 (오디오 듣는
  자리는 그 앞, 오버레이 시간은 추출에 더함 — FrameTimingStats 의 뜻 그대로).
- `apps/client/ui/ScriptOverlay` (SandboxClientGame) — `drawScriptOverlay` 를 ScriptPanel 에서 꺼냄. ScriptPanel 은 "스크립트 프로파일"
  패널만 (SandboxClientApp).
- check_includes 의 CLIENT_RUNTIME · CLIENT_GAME 에 새 파일. 시험 `tests/unit/client/test_world_step.cpp` (가짜 세션 — setView · update ·
  extract 차례, 소리 수, 상태 흐름 · 실패 → Shutdown).

**왜**
- 게임 앱 클래스 (B-02 다음 조각) 가 Studio 없이 게임 프레임을 돌리려면 월드 진행 · 세션 흐름 · 개체 위 글자가 런타임 · 게임 층에 있어야
  한다 (조각 3 · 4 에 이어).

**어떻게 검증했나**
- 빌드 Debug · ci-werror (/WX), 서버 · 도구 전용 구성, 전체 CTest (project_doctor 제외), check_includes (위반 0) · check_docs.
- 덤으로 찾음: `tests/unit/client/test_gui_dock_workspace.cpp` ("graphics ui dock workspace") · `tests/unit/game/` ("game") 시험 묶음은
  `_sbx_suites` 에 없어 CTest 가 돌리지 않는다. 그 안의 "content panel (ADR-0206): hover — 0.35 초 …" 가 이번 변경 전부터 실패한다
  (REQUIRE(ed.tip()) — 이 조각과 무관: DockWorkspace · ContentPanel 만 씀). 따로 고친다.

**남은 일**
- B-02: 게임 앱 클래스 (런타임 · 게임 층 부품으로 게임 프레임) · StudioApplication, 그 뒤 C-02 (Client 가 제작 코드를 링크하지 않음).
- 위 CTest 밖 시험 묶음 등록 · hover 시험 고치기.

---

## 2026-12-03 — GUI-UP-01 1 단계: GraphicsUI SDK 렌더러를 Sandbox 의 GraphicsSDK 장치 위에서 (ADR-0256)

**무엇을**
- `tools/vendor_graphics_ui.py` — 같은 커밋 (4d54489) 에서 SDK 렌더러의 공개 헤더 (include/graphics-ui/sdk) · Windows 구현 4 파일 (src/sdk —
  renderer · glyph_atlas (DirectWrite) · vulkan_shaders) 도 풀고 `SDK_RENDERER_SOURCES.txt` (그 커밋의 add_library + Windows 글리프) ·
  `SDK_REQUIRED_VERSION` (gui_sdk_required_version = 0.0.1) 을 적는다. Core 파일은 그대로 (다시 풀어도 diff 없음).
- `cmake/SbxGraphicsUiSdk.cmake` — Windows · 함께 빌드한 SDK 일 때 `GraphicsUISdkRenderer` (`GraphicsUI::SdkRenderer`, PRIVATE GraphicsSDK::Core ·
  dwrite). external/graphics-sdk 의 project VERSION ≠ SDK_REQUIRED_VERSION 이면 구성을 멈춘다 (업스트림 EXTERNAL 검사와 같은 판정).
  서버 · 도구 전용 구성의 GUI 타깃 목록에 더함.
- render/ — `GraphicsSdkDevice` 의 gfx::Device 를 shared_ptr 로, `GraphicsSdkUiBridge` 에 `shareGraphicsSdkDevice` (강한 참조) ·
  `noteExternalTextureState` (외부 렌더러가 둔 상태를 Sandbox 추적에). render/ 는 graphics-ui 를 여전히 모른다.
- `apps/shell/GraphicsUiSdkRenderer` — `Renderer::createExternal` (Sandbox 의 장치 · 그래픽 큐, 렌더러가 제출, 어댑터 종류를 장치에 맞춤 — WARP
  는 software) · `registerFont` · `render(DisplayList, RGBA8 RhiTexture, clear, scale)` → `submitExternalFrame` (ShaderRead 로). D3D12 밖 ·
  SDK 렌더러 없는 빌드는 Unsupported.
- `tests/render/test_graphics_ui_sdk.cpp` (sbx_render_tests — render_tests_warp): UiHost 로 만든 DisplayList (빨간 패널 · 초록 사각형 · "UI"
  글자) 를 그려 읽기 — 픽셀 색, 글자 칸의 밝은 픽셀, 배율 2, 지우기 색, BGRA 대상 거절.

**왜**
- 사용자 요청 (GUI-UP-01 · 14). SDK 고정이 같아져 (ADR-0254) 업스트림 EXTERNAL 모드로 한 프로세스 한 SDK 가 된다 — ImGui 제거 (UI-R10) 의
  선행 조건. 창에 붙이기 전에 장치 공유 · 상태 · 큐 순서를 GPU 시험으로 먼저 증명한다 (창은 사람 QA 가 필요하다).

**어떻게 검증했나**
- sbx_render_tests --rhi dx12 --warp --debug (새 시험 34 단언 · D3D12 Debug Layer 경고 0 · 오류 0 · 누수 0), 빌드 Debug · ci-werror (/WX),
  서버 · 도구 전용 구성, 전체 CTest 125/125 (render_tests_warp 39 건), check_includes · check_docs. ci-werror 의 경고 2 는 벤더링 소스
  (renderer.cpp C4244 — 우리 경고 정책 밖). 첫 시도는 WARP 장치를 하드웨어 어댑터로 요청해 업스트림이 wrong_device 로
  거절 — 어댑터 종류를 장치 caps 에서 고른다.

**남은 일 (UI-R1-10 · 11)**
- 창 합성: 그 텍스처를 프레임에 (ImGui 이미지 또는 합성 패스) · Sandbox 글꼴 사슬 ↔ FontId 등록 · `--ui-render sdk` 선택 실행 · 장치 손실
  (replaceExternalContext) · 사람 QA (Windows 창). Vulkan · Metal 은 업스트림 다음 판 (P11-05 · 06) 까지 ImGui 브리지.

## 2026-12-03 — GUI-UP-14 적용: GXML 화면 호스트를 DocumentSession 1.0.0 API 로 (ADR-0255)

**무엇을**
- `uihost::DocumentView` — 포커스는 `focusedId()` (누르기 · 키 · Tab · frame 뒤, TextBox 일 때만 글자 대상), 처리되지 않은 Tab · Shift+Tab →
  `moveFocus`, IME 자리 = `selection(id).caret` 까지의 글자 너비 (그 TextBox 의 DrawText — 패딩 · 글꼴 크기는 Core 가 적용한 값, 측정기는
  `create(…, const ITextMeasure*)` — 없으면 어림), 클립보드 = Setup 이 주지 않으면 `DocumentHost::read/write_clipboard` 를 뷰가 채워
  `setClipboard` (창) 로, 휠 = `scroll(포인터 자리, …)` (한 칸 48 UI 단위).
- Studio 설정 화면 (Application::guiSettingsFrame) 에 창의 클립보드를 준다.
- 시험 test_document_view 4 건 추가: Tab 순회 (글자 칸 → 단추 → 글자 칸), 캐럿 자리 (글자 뒤 · ← 뒤 · 배율 2), 복사 · 붙여넣기 · 잘라내기
  (Ctrl+A · C · V · X), 휠 (넘치지 않으면 0, 낮은 창에서 main 이 한 칸, 위로 굴리면 0 에 클램프).
- 업스트림 GUI-UP-14 를 "Sandbox 적용" 으로, 새 요구 **GUI-UP-15** (스크롤 오프셋이 render 에 반영되지 않는다 — 시험에서 오프셋 48 인데
  자식 상자 y 그대로) 를 UPSTREAM_REQUIREMENTS 에. ADR-0175 상태 줄 · MIGRATION_GUIDE · UI-R2 · CURRENT_STATUS · DEPENDENCY_CONTRACT.

**왜**
- 사용자 요청 (GUI-UP-01 · 14 진행). 1.0.0 이 DocumentSession 의 호스트 API 를 열어 ADR-0175 의 어림 (포커스 · IME 자리) 과 빠진 기능
  (Tab · 클립보드 · 휠) 을 지울 수 있다.

**어떻게 검증했나**
- 빌드 Debug · ci-werror (/WX), 서버 · 도구 전용 구성, 전체 CTest 124/125 (-j6 — unit_project 의 "잠깐 만든 폴더" 검사가 병렬 시험의
  임시 폴더와 겹쳤다, 단독 재실행 통과 — 이 변경과 무관), test_document_view 7 건, check_includes · check_docs.

**남은 일**
- 호스트 트리 마운트 (`DocumentSession::mount` — C++ 화면과 한 트리) 는 업스트림 혼합 호스트 (P14-03 · 04) 뒤. IME 조합 미리보기는 S-04 뒤.
- 캐럿 너비를 렌더러 글꼴로 재기 (지금 Studio 는 측정기를 넘기지 않아 어림) — SdkRenderer 전환 (GUI-UP-01) 때.

## 2026-12-03 — GraphicsSDK 0.5.0 (681f0b33) 다시 가져오기 (ADR-0254)

**무엇을**
- `python tools/vendor_graphics_sdk.py --sdk D:/source/GraphicsSDK --commit 681f0b33a5c4ae866ccc5bf7a89e77639ddccb5d` — 95967d2e → 0.5.0, 코어만 · 수정 없음
  (36 파일). 공개 헤더는 더하기 (LoadOp::DontCare · StoreOp · 스텐실 · 형식 10 개 · push constant · 동적 버퍼 오프셋 · copyTextureToTexture ·
  GFX_VERSION_* 0.5.0), 구조체 필드는 끝에 기본값과 함께 — Sandbox render/graphics_sdk 는 그대로.
- 고정 커밋 문서: external/README · ADR-0169 · DEPENDENCY_CONTRACT · graphics-ui-refactor ARCHITECTURE · CURRENT_STATUS · README · FEATURE_MATRIX ·
  ide/CURRENT_STATUS, 과도기 브리지 (apps/shell/GraphicsUiImGuiBridge.hpp) 의 주석 — "SDK 고정 충돌" 이 풀렸다.

**왜**
- GraphicsUI 1.0.0 (ADR-0253) 이 0.5.0 에 맞춰져 있다. 사용자가 SDK 도 Windows 에 맞춰 0.5.0 으로 올렸다며 요청. 같은 SDK 라야 SdkRenderer 를 한
  프로세스에 (EXTERNAL 모드) 둘 수 있다.

**어떻게 검증했나**
- 빌드 Debug · ci-werror (/WX), 서버 · 도구 전용 구성, 전체 CTest (125/125 — project_doctor 제외, studio_gui_smoke 는 실기 전용이라 건너뜀), check_includes · check_docs. SDK 체크아웃의 커밋하지 않은
  tests/VulkanAllocationBenchmarkTests.cpp 는 건드리지 않았다 (git archive).

**남은 일**
- 물리 GPU 창 실행 · sbx_bench render 비교 (이 커밋은 헤드리스 · WARP 시험만). SdkRenderer 가져오기 (UI-R1-10 · GUI-UP-01).

## 2026-12-03 — GraphicsUI Core 1.0.0 (4d54489) 다시 가져오기 (ADR-0253)

**무엇을**
- `python tools/vendor_graphics_ui.py --ui D:/source/GraphicsUI --commit 4d54489f28248f5452f0ab1b13b5cbd25fe3cc78` — GraphicsUI 1.0.0 (Windows GA) 의
  Core 와 GXML 컴파일러 Core 모드만, 수정 없음. Core 소스 29 → 42, 파일 102. 새 모듈 13 개 (command_bars · dialog_tooltip · semantic_tree ·
  resources · ide_workspace · workspace_index · build_pipeline · terminal_git · debugger_dap · profiler · package_catalog · designer_engine ·
  game_runtime) — 아직 쓰지 않는다.
- 가져오기 도구: 업스트림 gxmlc.py 의 컴파일러 입력 목록 이름이 `compiler_inputs` → `_COMPILER_INPUT_NAMES` (같은 6 파일) — 검사가 둘 다 읽는다.
- 업스트림 요구 (UPSTREAM_REQUIREMENTS) 를 1.0.0 으로 다시 확인 — 업스트림의 GUI-UP ↔ 작업 표 (DEVELOPMENT_TASKS.json) 와 코드로. 충족: GUI-UP-10 · 13,
  Windows 충족: 01 · 02 (SdkRenderer EXTERNAL 모드 · DrawImage resolver — D3D12), Core 충족: 14 (DocumentSession mount · 포커스 · 클립보드 · 스크롤).
  일부: 08 · 11 · 12. 열림: 07 (portable 글자 — v1.1.0 · 1.2.0). 03 · 04 · 05 · 06 · 09 는 전과 같이 Core 에 있음.
- 고정 커밋 문서: external/README · ADR-0174 · DEPENDENCY_CONTRACT · CURRENT_STATUS · graphics-ui-refactor README · ARCHITECTURE · UPSTREAM_REQUIREMENTS.

**왜**
- 사용자가 GraphicsUI 를 1.0.0 (Windows) 으로 올렸다 — Core 만 다시 가져오기를 골랐다 (SdkRenderer 전환은 나중, GraphicsSDK 0.5.0 은 다음 커밋).

**어떻게 검증했나**
- 바뀐 공개 헤더 diff (더하기 · 주석뿐), Sandbox 코드 변경 없이 빌드 Debug · ci-werror (/WX), 서버 · 도구 전용 구성, 전체 CTest 125 / 125,
  check_includes · check_docs. 업스트림 작업 트리 (커밋하지 않은 docs/ROADMAP.md) 는 건드리지 않았다.

**남은 일**
- GraphicsSDK 를 0.5.0 (`681f0b33`) 으로. SdkRenderer (GUI-UP-01) 전환은 그 뒤.

## 2026-12-03 — APP-B-02 조각 4: 월드 입력 부품을 게임 런타임으로 (ADR-0252)

**무엇을**
- 런타임 `apps/client/WorldControls.{hpp,cpp}` (SandboxClientRuntime): `CameraControl` (처음 자리 · Home · 키 이동 · 끌기 · 휠) · `BoxSelect` (점 · 박스 ·
  더하기 · Esc · 끄는 박스 그리기) · `PlayInput` (팩 게임 키 · 입력 Context · 트리거 시계 · client 스크립트 입력 · play.action → PlayerAction, 행동 키
  이름표가 바뀌면 새 표). Application 의 handleWorldInput · handleSelection · handlePlayKeys 에서 그대로 옮김.
- 부품은 엔진 키를 모른다 — Application 이 그 프레임의 눌림을 값으로 (CameraInput · 불 값). 에디터 · 쥔 행동 · 시뮬레이션 단축키 · 빠른 저장은
  Application 에 남김. 차례 (처음 자리 → 이동 → 끌기 → 행동 · 게임 키 → 에디터 · 선택 → 휠) 그대로. Application.cpp 2,811 → 2,689 줄.
- 단위 시험 `tests/unit/client/test_world_controls.cpp` (Application 없이). check_includes CLIENT_RUNTIME 에 새 파일.

**왜**
- 게임 앱 클래스가 Studio 없이 월드를 움직이려면 UI · 에디터를 모르는 월드 입력이 런타임에 있어야 한다.

**어떻게 검증했나**
- 빌드 Debug · ci-werror (/WX), 서버 · 도구 전용 구성, 전체 CTest (125 중 124 — studio_test_session 은 이 기계의 UDP 문제로 전과 같이 실패, 고침은 다른 가지 05f831f), check_includes (트리 0) · check_docs.

**남은 일**
- B-02 다음 조각: 게임 앱 클래스 (상태 · 월드 진행 · 렌더 추출 · 카메라 · 게임 키 · 게임 UI · 오디오 · Player 프레임) 와 StudioApplication (셸 · 패널 ·
  에디터 · 명령 · 빌드 · 테스트 세션). ScriptPanel 의 개체 위 글자를 프로파일 패널과 나눈다.

## 2026-12-03 — APP-B-02 조각 3: Application 의 게임 프레임 부품을 층으로 (ADR-0251)

**무엇을**
- 런타임 `apps/client/AppStates.{hpp,cpp}` (SandboxClientRuntime): `AppState` · `WorldMode` · 전이 표 · `AppStateMachine` (요청 → 프레임 경계
  `applyPending`) · `FrameTimings` · `FrameTimingStats` (0.5 초 평균 · 전체 · 상위 %) · `describeEvent`. Application.cpp 에서 그대로 옮김.
- 게임 층 (SandboxClientGame): `KeyRebinder` (ui/KeysPanel — 잡기 · Esc 취소 · 패널 요청 · input.json 저장, "포인터가 UI 위" 는 앱이 넘김) ·
  `GameUiFrame` (ui/GameUiFrame — 게임 UI 층 · 글자 덮기 · 패드 스틱, route · draw · localize).
- Application 은 부품을 멤버로 같은 차례로 부른다 (3,172 → 2,811 줄). 시험 접근자는 그대로. check_includes 의 CLIENT_RUNTIME · CLIENT_GAME 에 새 파일.
- 단위 시험 `tests/unit/client/test_app_states.cpp` — 상태 기계 · 구간 시간 · KeyRebinder 를 Application 없이.

**왜**
- 게임 앱 클래스를 Studio 없이 세우려면 Studio 를 모르는 부품이 먼저 층에 있어야 한다. 한 번에 쪼개면 검증할 수 없어 부품부터.

**어떻게 검증했나**
- 빌드 Debug · ci-werror (/WX), 서버 · 도구 전용 구성, 전체 CTest (125 중 124 — studio_test_session 은 이 기계의 UDP 문제로 전과 같이 실패, 고침은 다른 가지 05f831f), check_includes (트리 0) · check_docs.

**남은 일**
- B-02 다음 조각: 프레임 함수를 게임 앱 클래스 (월드 진행 · 카메라 · 입력 · 오디오 · Player 프레임) 와 StudioApplication (셸 · 패널 · 에디터 ·
  명령 · 빌드 · 테스트 세션) 으로. ScriptPanel 의 개체 위 글자를 프로파일 패널과 나눈다.

## 2026-12-03 — APP-B-02 조각 2: 게임 앱 층 SandboxClientGame (ADR-0250)

**무엇을**
- 정적 라이브러리 `SandboxClientGame` (apps/client/CMakeLists): FrameRenderer · ClientRenderer · player/PlayerScreens · ui/GameUiImGui ·
  ui/FontFallback (앱 셸 이름) · ui/KeysPanel. 링크 ClientRuntime · AppShell · ImGuiTheme · AppServices · Render · Platform · ImGui.
  SandboxClientApp 이 PUBLIC 으로, SandboxTests 도 같은 라이브러리를 링크 (Player · 게임 UI · 키 창 소스를 다시 컴파일하지 않는다).
- 경계: `sbx_forbid_link(SandboxClientGame …)` — Editor · EditorServices · StudioGui · GuiKit · IdeGui · IdeServices · ClientApp. check_includes 의
  `CLIENT_GAME` — 런타임 · 게임 층 파일 · theme · apps/shell · appservices, ImGui 허용 (픽스처 apps/client/player/BadPlayer, 기대 26 → 28).
  헤드리스 GUI 타깃 검사에 더함.
- "월드" · "접속자" · "게임" · "행동" · 디버그 · 스크립트 프로파일 패널은 Studio 디버그 UI 라 ClientApp 에 남김 (APPLICATION_BOUNDARIES 1 장).

**왜**
- Application 의 게임 프레임을 옮기려면 받을 층이 먼저 있어야 하고, 그 층이 제작 코드를 모른다는 것이 증명되어야 한다. ImGui 가 없는
  런타임 (ADR-0248) 과 Studio 사이에 게임 화면 층을 둔다.

**어떻게 검증했나**
- 빌드 Debug · ci-werror (/WX), 서버 · 도구 전용 구성, 전체 CTest (125 중 123 — studio_test_session 은 이 기계의 UDP 문제로 전과 같이 실패 (고침은 다른 가지 05f831f), unit_project 는
  병렬 실행에서 한 번 실패 (임시 폴더의 패키지 staging 수 1 → 0 — 다른 시험 프로세스와 같은 임시 폴더) — 혼자 다시 돌리면 통과, 패키지 코드는 이 변경에 없음), check_includes (트리 0 · 픽스처 28) · check_docs.

**남은 일**
- B-02 다음 조각: Application 의 게임 프레임 (상태 기계 · 월드 진행 · 카메라 · 입력 · 게임 UI · 오디오 · Player 프레임) 을 게임 층 클래스로,
  Studio (셸 · 패널 · 에디터 · 명령 · 빌드 · 테스트 세션) 는 그 위 StudioApplication. ScriptPanel 의 개체 위 글자 (게임 화면) 를 프로파일 패널과 나눈다.

## 2026-12-03 — APP-B-02 조각 1: 디자인 토큰 · ImGui 테마 · 공통 위젯을 theme/ 로 (ADR-0249)

**무엇을**
- 새 최상위 모듈 `theme/`: `SandboxDesignTokens` (DesignTokens · design_tokens.json — editor/services/StudioTokens · studio_tokens.json 에서, Foundation 만,
  서버 · 도구 전용 구성에도) · `SandboxImGuiTheme` (imgui/ImGuiTheme · ImGuiWidgets — editor/ui/StudioTheme · StudioWidgets 에서, GUI 때만).
  이름공간 `sbx::theme` · `sbx::theme::widgets`. git mv 로 옮김 (값 · 함수 그대로).
- 옛 이름은 별칭 헤더: editor/services/StudioTokens.hpp (using), editor/ui/StudioTheme.hpp · StudioWidgets.hpp (이름공간 별칭 editor::theme · editor::ui)
  — Studio · IDE · Hub 코드는 그대로. EditorServices → DesignTokens, Editor · ClientApp → ImGuiTheme 링크.
- Player 화면 (apps/client/player) 은 theme/imgui 를 바로 — editor/ include 없음.
- 생성기 · GXML 변수 · CTest studio_tokens_sync 의 경로 (tools/gen_studio_tokens.py · cmake/SbxGxml.cmake), 주석의 옛 경로.
- 경계: check_includes 의 theme 모듈 (Foundation · theme 만, 토큰은 ImGui · theme/imgui 금지), editor · ide · hub 는 theme 허용 (서비스 · 화면은
  토큰만). sbx_forbid_link DesignTokens · ImGuiTheme, 헤드리스 GUI 타깃 검사에 ImGuiTheme, 린터 픽스처 theme/ (기대 23 → 26).

**왜**
- Player 화면이 Studio 의 ImGui 테마 · 위젯 때문에 Editor 를 알아야 했다 (ADR-0248 이 Player 를 게임 런타임에 넣지 못한 까닭). Hub · IDE 도 색
  때문에 Studio 서비스 헤더를 봤다. 모양은 프로그램들의 공용 — Studio 의 것이 아니다.

**어떻게 검증했나**
- gen_studio_tokens.py 로 DesignTokens.cpp 를 다시 만듦 (값 같음 — studio_tokens_sync 통과). 빌드 Debug · ci-werror (/WX), 서버 · 도구 전용 구성,
  전체 CTest (125 중 124 통과 — studio_test_session 은 이 기계의 UDP 문제로 전과 같이 실패, 고침은 다른 가지 05f831f), check_includes (트리 0 · 픽스처 26) · check_docs.

**남은 일**
- B-02 계속: 게임 프레임 · Player 화면 · 게임 UI 의 ImGui 그리기를 게임 쪽 앱 층으로, StudioApplication 을 그 위에.
- 별칭 헤더 셋은 쓰는 곳을 고칠 때 지운다.

## 2026-12-03 — APP-B-01 조각 2: 게임 런타임 라이브러리 SandboxClientRuntime (ADR-0248)

**무엇을**
- 정적 라이브러리 `SandboxClientRuntime` (apps/client/CMakeLists): WorldSession · NetworkSession · SessionFormat · presentation/ · DefaultInput ·
  PlayKeys · UserSettings · ReleaseFeed. 링크 Network · Render · Platform · Core · GameUI · Process. SandboxClientApp 이 PUBLIC 으로 링크,
  SandboxTests 도 같은 라이브러리를 링크 (런타임 소스를 다시 컴파일하지 않는다). 파일 경로는 그대로.
- 경계: `sbx_forbid_link(SandboxClientRuntime …)` — Editor · EditorServices · StudioGui · GuiKit · IdeGui · IdeServices · AppShell · ClientApp.
  check_includes 의 `CLIENT_RUNTIME` — 엔진 모듈 · 런타임 파일만, ImGui · 창 · 그래픽 API 헤더 금지 (자체 시험 픽스처 BadRuntime · RuntimeOk,
  기대 20 → 23). 서버 · 도구 전용 구성의 GUI 타깃 검사에 SandboxClientRuntime.
- `apps/client/SessionFormat` — gameStateLine · scoreRows · scoreLine · gameClock (GamePanel 의 clockOf) · scriptProfileRow 를 ImGui 패널 파일에서
  옮김. 패널 헤더가 이것을 include (부르는 쪽 그대로). NetworkSession 은 패널 헤더를 include 하지 않는다.
- APP-B-01 Done — Player 화면 (Studio ImGui 테마 · 위젯 · 토큰을 씀) 은 B-02 로 넘김.

**왜**
- Client 가 제작 코드 없이 링크되려면 (C-02) 게임 쪽 코드가 경계가 증명된 라이브러리여야 한다. ImGui 패널 파일의 순수 함수가 세션을 UI 에
  묶고 있었다.

**어떻게 검증했나**
- 처음 구성에서 ImGui 금지가 configure 에 걸렸다 (Render 가 과도기 ImGui 렌더 백엔드를 PRIVATE 링크 — 정적이라 전이) → 링크 규칙에서 빼고
  include 규칙으로만 막음 (경계 검사가 실제로 동작함을 확인한 셈).
- 빌드 Debug · ci-werror (/WX), 서버 · 도구 전용 구성, 전체 CTest (125 중 124 통과 — studio_test_session 은 이 기계의 UDP 문제로 전과 같이 실패, 고침은 다른 가지 05f831f), check_includes (트리 0 · 픽스처 23) · check_docs.

**남은 일**
- B-02: Application 의 게임 프레임 · Player 화면을 런타임 쪽으로 — 그 전에 ImGui 테마 · 위젯 (editor/ui/StudioTheme · StudioWidgets) 과 디자인
  토큰 (editor/services/StudioTokens) 을 앱 공용 자리로. 게임 UI 의 ImGui 그리기 (ui/GameUiImGui) 도.
- C-02 Client 가 제작 코드를 링크하지 않음.

## 2026-12-03 — APP-B-01 조각 1: 편집 통로를 게임 세션 밖으로 (ADR-0247)

**무엇을**
- 편집 통로의 값 (`CommandOutcome` · `PreviewOffset` · `ComponentState` · `EditPermissions` · `EntityRow`) 을 `core/command/EditChannel.hpp`
  (`sbx::edit`) 로 — editor/EditorHost.hpp 는 같은 이름의 별칭 (에디터 코드는 그대로).
- `NetworkSession` 은 `IWorldSession` 만 — `editor::IEditorHost` 상속과 `IWorldSession::editorHost()` 를 지웠다. 편집에 쓰는 기능은 Core 값으로 된
  공개 함수 그대로 (편집 상태 — 보낸 명령 · 결과 · EditPreview 는 스냅숏 적용 · 그리기와 같은 자리라 세션에 남는다).
- Studio 의 편집 통로 `apps/client/studio/EditChannel` — `attachEditChannel(IWorldSession&)` 가 NetworkSession 을 감싼 IEditorHost (상태 없는 전달,
  가짜 세션이면 null). Application 은 `editorHost()` 로 세션마다 붙이고, 세션을 바꾸는 자리 (Studio 홈 · Player 게임 열기) 에서 먼저 뗀다.
- 시험: 세션을 에디터에 바로 넘기던 곳은 통로를 넘긴다 (editor_session · roles_content · world_panel · client_script_session ·
  client_event_session · prefab_from_entity · gui_dock_workspace).

**왜**
- 게임 런타임 라이브러리 (SandboxClientRuntime) 는 Editor 를 링크하지 않아야 하는데, 게임 세션이 에디터 인터페이스를 구현해 에디터 헤더를
  알았다 (MODULE_DEPENDENCIES D2). 값을 Core 로 옮기면 세션 · 에디터 둘 다 Core 만 알고, 잇는 것은 Studio 의 몫이 된다.

**어떻게 검증했나**
- 빌드 Debug · ci-werror (/WX), 서버 · 도구 전용 구성, 전체 CTest (125 중 124 통과 — studio_test_session 은 이 기계의 UDP 문제로 전과 같이 실패, 고침은 다른 가지 05f831f), check_includes · check_docs.
- NetworkSession.{hpp,cpp} · WorldSession.hpp 에 editor/ include 없음 (grep).
- 동작 · 형식 · 시뮬레이션은 같다 — 편집 시험 (배치 · 이동 · 지형 · 되돌리기 · Prefab · 역할 · 월드 바뀜) 이 통로를 거쳐 그대로 통과.

**남은 일**
- B-01 조각 2: 런타임 파일을 `SandboxClientRuntime` 정적 라이브러리로 + 링크 금지 (Editor · StudioGui · EditorServices · IdeGui). 그 전에
  NetworkSession 이 쓰는 패널 헤더 (ui/GamePanel · ScriptPanel — ImGui) 의 순수 함수 (scoreRows · scriptProfileRow) 를 런타임 쪽으로,
  player/PlayerScreens 의 editor/ui/StudioWidgets 의존을 없앤다.
- B-02 Application 나누기, C-02 Client 가 제작 코드를 링크하지 않음.

## 2026-12-03 — APP-E-01: SandboxHub — 런처 · 공통 서비스 SandboxAppServices (ADR-0246)

**무엇을**
- 새 실행 파일 `SandboxHub` (apps/hub): 갈래 탭 — 프로그램 (옆의 실행 파일 · `--version` 판 · 실행) · 프로젝트 (Studio · IDE 최근 목록을 폴더로 합침 ·
  Studio 로 · IDE 로 열기 · 새 프로젝트 = Studio 홈) · 게임 (player.json · `SandboxClient --play`) · 서버 (sandbox 의 기록 · 살아 있음 · 멈춤 요청) ·
  계정 · 스토어 (영역마다 "플랫폼 서비스 없음"). 화면 hub/gui (HubScreen — GraphicsUI, SandboxHubGui), 데이터 · 행동 hub/services (HubService — UI 없음).
  띄우기는 `proc::spawnDetached` (Hub 를 닫아도 돈다) — 헤드리스는 명령만 로그에. 옵션 `SBX_BUILD_HUB` (기본 ON), 배포 묶음에 넣음.
- 공통 서비스 `SandboxAppServices` (appservices/): PlayerLibrary (apps/client/player 에서) · ServerRegistry (tools/sandbox 에서) 를 옮기고 ProgramCatalog
  (프로그램 찾기 · 판 · 띄우기 인자 `openInStudio` · `openInIde` · `runGame` · `playPackage`) 를 새로. sandbox 의 open · run · version · server stop 도 이것.
- 읽기 전용 읽기: `editor::services::readRecentProjects` (ProjectService 도 이것), `IdeSettings::loadReadOnly`, `apps::readRecentGames` (PlayerLibrary 도
  이것) — 깨진 파일을 옮기지 않고 경고만. `apps::requestServerStop` (sandbox · Hub 같은 멈춤 파일).
- IDE 렌더러를 `apps/shell/UiRenderer` 로 (IDE · Hub 가 같이). 링크 금지 (SandboxHub · HubServices · HubGui · AppServices) · check_includes 방향
  (appservices/ · hub/services/ · hub/gui/) · 서버 · 도구 전용 구성의 GUI 타깃 검사에 Hub. AGENTS.md 경계 규칙.

**왜**
- 플랫폼 분리 요청의 SandboxHub — 프로그램 · 프로젝트 · 게임 라이브러리의 진입점이면서 런타임 · 다른 프로그램을 품지 않아야 한다. 데이터는 이미 다른
  프로그램에 있으니 같은 파일을 같은 코드로 읽는다 (중복 구현 · 해석 차이 금지). Hub 가 남의 설정을 고치면 (깨진 파일 옮기기 포함) 주인 프로그램의
  복구 흐름과 겹친다 — 읽기만.

**어떻게 검증했나**
- 스위트 hub (unit_hub): 목록 합치기 · 설정 셋 · 서버 기록 읽기 (파일 바이트 그대로) · 깨진 설정은 경고만 (주인 프로그램은 옮긴다) · 띄우기 인자 =
  sandbox 와 같음 · 거절 (그냥 폴더를 Studio 로 · 없는 폴더 · 없는 파일 · 창 없는 프로그램 · 실행 파일 없음 · 끝난 서버) · 멈춤 파일 · 화면 (↑↓ · → 갈래 ·
  Enter · End · 탭 클릭 · F5) · 명령줄.
- CTest hub_version · hub_rejects_unknown_option · hub_headless · hub_headless_actions (실제 실행 파일 — sbx new 프로젝트, 읽은 수 · 판, Studio · IDE ·
  Client · 새 프로젝트 명령, 거절 종료 코드 1, 설정 파일 SHA-256 그대로), release_bundle (푼 Hub 가 옆 프로그램의 판을 찾는다), sandbox_cli (같은 인자).
- 빌드 Debug · ci-werror (/WX), 서버 · 도구 전용 구성 (Hub 끔 — GUI 타깃 없음), 전체 CTest, check_includes · check_docs.
- studio_test_session 은 이 기계에서 계속 실패 — 서버보다 먼저 뜬 클라이언트의 UDP (ICMP port-unreachable) 문제로, 고침은 다른 가지 05f831f
  (병합 결정 대기). 서버를 먼저 띄운 뒤 클라이언트를 띄우면 접속한다 (손으로 확인) — 이 변경과 무관.

**남은 일**
- 실제 창 QA — Hub 에서 띄운 프로그램이 Hub 를 닫은 뒤에도 도는지 (자동 시험은 헤드리스 — 명령만). Hub 자신의 설정 저장 (테마 · 창 크기).
- 하나의 프로젝트 목록 서비스 · 가져오기 (APP-B-04). 계정 · 스토어 인터페이스 (APP-F-04) · 서비스 (APP-E-02 — Blocked). Linux · macOS 실행 (IDE-P12-01).

## 2026-12-02 — APP-E-03: 플랫폼 명령줄 `sandbox` (ADR-0245)

**무엇을**
- `tools/sbx/main.cpp` 의 명령 구현을 `SbxCli.cpp` (`runSbxCli`) 로 옮기고 정적 라이브러리 SandboxCliCore 로 — sbx 실행 파일은 인자만.
- 새 실행 파일 `sandbox` (tools/sandbox): create · validate · package (= new · check · build), 그 밖의 sbx 명령 그대로, open (Studio · `--ide` 면 IDE) ·
  run (Client) — `proc::spawnDetached`, `--dry-run`, server start · stop · list, version (옆 프로그램마다 `--version` 첫 줄), publish (서비스 없음 — 종료 3).
- SandboxServer `--ready-file` (듣기 시작 — 실제 포트 · 월드, 원자적) · `--stop-file` (생기면 깨끗이 멈추고 지운다). 기록 `<사용자 설정>/servers/<이름>.json`.
- SandboxProcess: `processAlive(pid)` · `currentProcessId()`, `spawnDetached` 에 CREATE_NO_WINDOW (콘솔 프로그램이 부모 터미널에 붙지 않게).
- 배포 묶음에 sandbox (make_release `-DCLI`), 링크 금지 규칙 (SandboxCliCore · sandbox — Network · Platform · Render · Editor · GUI).

**왜**
- 플랫폼 분리 요청의 SandboxCLI — 명령 이름 · 서버 시작 / 중지 · 프로그램 실행. sbx 를 복제하지 않고 같은 구현을 공유해야 한다 (중복 금지).
  창 없는 서버 프로세스에는 Windows 에서 Ctrl+C 를 보낼 수 없어 멈춤 파일로 정리 경로 (접속자 알림 · 기록 마무리) 를 탄다.

**어떻게 검증했나**
- CTest sandbox_cli (version → create · validate · package → 모르는 명령 → publish 3 → run · open --dry-run → server start (포트 0 — 준비 파일의 실제 포트) ·
  list · 두 번째 start 거절 · stop · 빈 목록 → 프로젝트 아닌 폴더 start 실패), unit_tools (옵션 · 기록 · processAlive), unit_server (--ready-file · --stop-file),
  release_bundle (푼 sandbox version 이 옆의 서버 · sbx 를 찾는다). 손으로: 실제 사용자 흐름 (SBX_CONFIG_DIR 임시) 같은 결과.
- 빌드 Debug · ci-werror, 전체 CTest, check_includes · check_docs.

**남은 일**
- open · run 의 실제 창 QA (자동 시험은 --dry-run). 기계가 읽는 판 매니페스트 (APP-F-02). Hub 가 같은 서버 기록을 읽기 (APP-E-01).
- POSIX 의 분리된 자식은 sandbox 가 끝나면 init 이 거둔다 — Linux · macOS 실행 확인은 리팩토링 뒤 (IDE-P12-01).

## 2026-12-02 — APP-C-03: 서버 · 도구 전용 구성 — GUI 스택 없이 구성 · 빌드 (ADR-0244)

**무엇을**
- 내부 값 `SBX_BUILD_GUI` (cmake/SbxOptions.cmake — Client · IDE · 시험 · 벤치 중 하나라도 켜면 ON). OFF 면 루트 · external · editor · ide 가
  Platform 창 · uihost · GraphicsUI · Render · GraphicsSDK · ImGui · GuiKit · StudioGui · Editor · IdeGui 를 만들지 않고, Platform 은 crash · process 만.
  셰이더 기본값도 OFF (DXC 내려받기 없음).
- 루트 CMakeLists 끝: 그 구성에 GUI 타깃이 생기면 `SBX headless build violation` 으로 구성 실패.
- CTest `arch_headless_configure` (중첩 구성만), CI 잡 `server-only` (ubuntu, ninja 만 설치 — 구성 · 빌드 · 서버 · sbx 실행).

**왜**
- 플랫폼 분리 요청 — 서버와 CLI 는 GUI 의존이 없어야 하고, 서버 전용 빌드가 GPU · 창 SDK 없이 되어야 한다. 링크 금지 규칙은 실행 파일만 막았고,
  구성은 늘 GUI 스택 전체 (GraphicsSDK · GraphicsUI · DXC) 를 만들었다.

**어떻게 검증했나**
- `build/server-only` (MSVC /WX Debug, CLIENT · IDE · TESTS OFF): 구성 9 초 · 빌드 191 단계 통과, 실행 파일 SandboxServer · sbx · sbx_sim_check ·
  sbx_net_probe, .lib 은 Foundation · Script · GameUI · Core · Network · Crash · Process · EditorServices · IdeServices · enet 뿐.
  `SandboxServer --world random_walk_1k --port 0 --ticks 60 --exit` (tick 60 hash 0x0028fa3b59616a46) · `--world tests/data/projects/minimal` · `sbx check` 통과.
- 기본 구성 (windows-msvc Debug · ci-werror) 빌드 · 전체 CTest · check_includes · check_docs.

**남은 일**
- CI server-only 잡의 Linux 실행 확인 (리팩토링 뒤 — IDE-P12-01). Client · Studio · IDE 하나만 켠 구성의 GUI 일부 끄기는 APP-C-02 뒤.

## 2026-12-02 — APP-A: 플랫폼 프로그램 분리 — 저장소 분석 · 경계 · 계획 (ADR-0243)

**무엇을**
- docs/platform-apps (13 문서): 지금 타깃 · 진입점 · 링크 그래프 · 프로그램별 요구 항목 상태 · 위반 (D1 ~ D7 — Application 에 게임 · Studio 섞임, NetworkSession 이
  편집 통로도, Client 실행 파일이 제작 코드를 링크 …) · 통신 · 형식 · 버전 · 서비스 (없음) · 보안 상태 · 시험 표 · 마이그레이션 · 태스크 APP-A ~ G.

**왜**
- 사용자 요청 — 여섯 독립 프로그램의 플랫폼. 기존 로드맵 · 형식 · 기능을 보존하며 실제 경계를 나누려면 지금 구현을 기준으로 계획이 먼저다.

**어떻게 검증했나**
- 분석은 CMake (target_link_libraries · sbx_forbid_link) · 소스 (include · 클래스) · CTest 목록에서. check_docs.

**남은 일**
- APP-C-03 서버 전용 빌드 검증부터 (PLATFORM_ROADMAP 의 순서).

## 2026-12-02 — IDE-P14-01: SandboxClient 는 게임 — 늘 Player 모드, 제작 옵션은 SandboxStudio 로 (ADR-0242)

**무엇을**
- main (SandboxClient): 늘 Player 모드 (인자 없으면 Player 홈, 최근 게임은 --play 만), ClientOptions::studioOnly (제작 옵션 15 가지) 가 있으면 거절 —
  "SandboxClient 는 게임이다 — 제작 옵션 (…) 은 SandboxStudio 로".
- CTest: Studio 시험 (studio_* 7 · client_graphicsui_home · world · x11 graphicsui 홈) 은 SandboxStudio 로, flow_e2e 의 플레이는 SandboxClient (-DPLAYER),
  새 client_rejects_studio_options · _message. README · 15-BUILD · MIGRATION_GUIDE.

**왜**
- IDE-P14-01 (Todo). 사용자 선택 (2026-12-02): "Client 를 게임 전용으로" — Studio 안 스크립트 편집은 둔다. 동등은 같은 코드 (ADR-0241).

**어떻게 검증했나** (Windows MSVC)
- CTest client_* · studio_* · player_mode · client_replay · release_bundle · ide_* 36 개 통과. 전체 빌드 (Debug · ci-werror /WX) · CTest — 결과는 커밋 보고에.

**남은 일**
- [계획] 제작 코드를 링크하지 않는 작은 SandboxClient (앱 코드를 게임 · 제작으로 나누기).

## 2026-12-02 — IDE-P13-01: SandboxStudio 독립 실행 파일 (ADR-0241)

**무엇을**
- apps/client — main.cpp 밖 전부를 정적 라이브러리 SandboxClientApp 로, 실행 파일 SandboxClient · SandboxStudio (같은 main.cpp — SBX_APP_STUDIO).
  Studio: 이름 (판 · 사용법 · 끝 줄 · 충돌 보고 · 보고 묶음 · 창 제목), 게임 열기 (--play · --player · .sbpkg) 거절, 테스트 세션의 클라이언트는 옆의
  SandboxClient. `AppConfig::appName`, `clientUsage(app)`.
- 배포 묶음 · CTest (studio_version · studio_rejects_player · studio_headless_smoke · release_bundle).

**왜**
- IDE-P13-01 (Todo). 같은 코드로 실행 파일을 나눠 기능 동등을 지키고, IDE-P14 (SandboxClient 에서 제작 빼기) 로 가는 길.

**어떻게 검증했나** (Windows MSVC)
- CTest client_* · studio_* · release_bundle 15 개 통과 (묶음 161 초). 전체 빌드 (Debug · ci-werror /WX) · CTest — 결과는 커밋 보고에.

**남은 일**
- IDE-P14 (SandboxClient 에서 제작 빼기), Studio 아이콘 · 파일 연결 · 바로 가기.

## 2026-12-02 — IDE-P15-01 (일부): 배포 묶음에 SandboxIDE (ADR-0240)

**무엇을**
- `tools/release/make_release.cmake` -DIDE, `sbx_release` 가 SandboxIDE 를 넘기고 의존, BUILD.txt 안내. CTest `release_bundle` 이 푼 묶음의 SandboxIDE 를
  헤드리스로 (샘플 스크립트 · 진단 오류 0).
- 앞 커밋의 QA_CHECKLIST · TEST_PLAN 에 두 번 들어간 줄 (Git 쓰기 · 터미널) 을 하나로.

**왜**
- 묶음을 받은 사람이 스크립트 · 데이터 편집기를 쓰게.

**어떻게 검증했나** (Windows MSVC)
- CTest `release_bundle` (89 초 — zip · 풀기 · 서버 · sbx · 클라이언트 · SandboxIDE) · `ide_*` 11 개 통과.

**남은 일**
- 실제 창 통합 QA (QA_CHECKLIST), 설치 프로그램, Linux · macOS 묶음 (IDE-P12).

## 2026-12-02 — IDE-P11-01: SandboxIDE Git 쓰기 · 터미널 (ADR-0239)

**무엇을**
- `ide/services/IdeGit` — add · restore --staged · commit 인자. `ide/services/IdeRun` — ideShellArgs (Windows PowerShell -Command + UTF-8 출력, 그 밖 sh -c).
  `TestLaunch::cwd` (런처 둘이 SpawnOptions 로).
- IdeWorkspace — gitStage · gitUnstage · gitCommit (다른 스레드 하나씩 · 출력 · 다시 읽기), 변경 패널 맥락 메뉴, Git 메뉴. 터미널 패널 (Ctrl+` · Enter = 명령 칸,
  두 번째 IdeRunner — 로그 꼬리 · 끝 · 중지, 2,000 줄), 배치 판 4.

**왜**
- IDE-P11-01 의 남은 것. 진짜 터미널 (PTY) 은 OS 마다 큰 일 — 한 줄 명령으로 먼저. cmd.exe 는 띄우는 쪽의 인자 따옴표 규칙을 몰라 PowerShell.

**어떻게 검증했나** (Windows MSVC)
- `unit_ide` "ide git write" · "ide terminal" (가짜 런처) · "ide terminal: 진짜 셸" (PowerShell — 프로젝트 폴더 한글 파일 이름 · 한글 출력 · 종료 코드).
  메뉴 수 시험 고침 (Git 메뉴). IDE · 편집기 · 클라이언트 시험 297 케이스 통과.
- 전체 빌드 (Debug · ci-werror /WX) · CTest · check_includes · check_docs — 결과는 커밋 보고에.

**남은 일**
- [계획] PTY 터미널, 되돌리기 · diff · 가지 · push (확인 화면).

## 2026-12-02 — 버그: 한글 이름 파일이 있는 프로젝트에서 IDE 그리기 실패 (ProjectFiles 의 경로 글자)

**무엇을**
- `editor/services/ProjectFiles` — 이름 · 경로를 `path::string()` / `generic_string()` (Windows ANSI 코드 페이지) 대신 UTF-8 (`generic_u8string` ·
  `u8string` 으로 path) 로. DocumentService 의 되돌리기 이름도.

**왜**
- 터미널 시험에서 찾았다: 프로젝트에 "메모-한글.md" 가 있으면 탐색기 줄 이름이 CP949 바이트라 GraphicsUI buildDisplayList 가 거절 → IDE frame 실패.

**어떻게 검증했나** (Windows MSVC)
- `unit_editor` "project files: 바깥에서 만든 한글 이름은 UTF-8" (목록 이름 · 경로 · 한글 이름에서 바꾸기 · 휴지통). 새 이름은 프로젝트 경로 규칙
  ([A-Za-z0-9_.-]) 그대로. 전체 빌드 (Debug · ci-werror /WX) · CTest 는 다음 커밋 (IDE-P11-01) 과 함께 돌렸다.

**남은 일**
- 다른 모듈의 `path::string()` 도 같은 문제가 있는지 훑기 [계획].

## 2026-12-02 — IDE-P5-04 (더): 코드 편집기 여러 커서 (ADR-0238)

**무엇을**
- CodeBuffer: 더한 선택 (addSelection · normalizeSelections · selections · forEachSelection · addNextOccurrence · selectAllOccurrences ·
  insertEach), 커서마다 편집 applyMulti (걸친 줄 구역 하나 — 한 되돌리기 단계, Edit 에 더한 선택), insert · newline · eraseBack · eraseForward ·
  indent 가 여러 커서를 따른다. 줄 단위 일 · 자리 정하기는 하나로.
- CodeEditor: Alt+누르기 · Ctrl+Alt+↑↓ (addCaretVertical) · Ctrl+D · Ctrl+Shift+L · Esc, 옮기기는 커서마다, 복사 · 붙여넣기, 선택 · 캐럿 모두 그리기,
  짝 자동 닫기는 하나일 때만.

**왜**
- IDE-P5-04 의 다중 커서 (GraphicsUI 에도 없다 — ADR-0236). 분할 편집은 글 · 보기 나누기가 필요해 [계획].

**어떻게 검증했나** (Windows MSVC)
- `unit_client` "code buffer multi-cursor" · "code editor multi-cursor" (새 2 케이스). IDE · 편집기 · 클라이언트 시험 통과.
- 전체 빌드 (Debug · ci-werror /WX) · CTest · check_includes · check_docs — 결과는 커밋 보고에.
- 실제 키보드 · IME QA 는 하지 않았다 (QA_CHECKLIST).

**남은 일**
- [계획] 분할 편집, 커서마다 이어 치기 합치기, 여러 커서의 짝 자동 닫기.

## 2026-12-02 — IDE-P11-01 (일부): SandboxIDE Git 상태 — 변경 패널 · 탐색기 글자 · 상태 표시줄 (ADR-0237)

**무엇을**
- `ide/services/IdeGit` — rev-parse --show-prefix · status --porcelain=v2 --branch -z 인자, porcelain 읽기 (가지 · upstream · 앞뒤 · 일곱 갈래 ·
  stage, 저장소 기준 → 프로젝트 기준, 경고 줄 건너뛰기), readIdeGitStatus (앱이 넘긴 IdeGitRun).
- IdeWorkspace — setGitRunner · refreshGit (std::async — 다른 스레드, 읽는 중이면 끝난 뒤 한 번 더) · pumpGit · waitGit, 변경 패널 (아래 탭,
  누르면 그 파일), 탐색기 글자, 상태 표시줄, 보기 › 변경 (Git) · Git 상태 새로 고침. 열 때 · 저장 · 파일 조작 · 새로 고침 · 창 포커스. 배치 판 3.
- apps/ide — 창 모드에서 proc::runProcess 로 git.

**왜**
- IDE-P11-01 (Todo). 무엇을 고쳤는지 · 어느 가지인지를 IDE 안에서. 쓰는 명령 · 터미널은 크고 확인 화면이 필요해 뒤로.

**어떻게 검증했나** (Windows MSVC)
- `unit_ide` "ide git" 3 케이스 (porcelain 읽기 · 변경 패널 (가짜 실행 함수 · 다른 스레드) · 진짜 git 임시 저장소 — 고침 · 추적 안 함 · 하위 폴더
  · 저장소 밖). IDE · 편집기 · 클라이언트 시험 291 케이스 · 8741 단언 통과.
- 전체 빌드 (Debug · ci-werror /WX) · CTest · check_includes · check_docs — 결과는 커밋 보고에.
- 실제 창 QA 는 하지 않았다 (QA_CHECKLIST).

**남은 일**
- [계획] 터미널, stage · commit · 되돌리기 · diff · 가지 바꾸기 (확인 화면), 파일 감시.

## 2026-12-02 — IDE-P6-01: CodeEditorModel 비교 · GraphicsUI 구문 강조 어댑터 (ADR-0236)

**무엇을**
- [CODE_EDITOR_COMPARISON](docs/ide/CODE_EDITOR_COMPARISON.md) — Sandbox CodeEditor · CodeBuffer 와 GraphicsUI CodeEditorModel · TextDocument ·
  SyntaxHighlighter · LspClientSession 의 기능 표, 판단 (Sandbox 컨트롤을 둔다), UPSTREAM IDE-UP-01 을 구체적으로.
- `editor/gui/GuiSyntaxHighlighter` — GraphicsUI TextDocument + SyntaxHighlighter 를 ICodeHighlighter 로 (바뀐 첫 줄부터 한 편집 · 증분).
  IDE 가 .gxml · .gcss 를 칠한다. CodeEditor::highlighter().

**왜**
- IDE-P6-01 (Todo). CodeEditorModel 에 장식 · 떠 있는 것 · 접기가 없고 다중 커서는 둘 다 없어 지금 바꾸면 잃는 것이 크다 — 쓸 수 있는 조각
  (강조기) 부터 어댑터로.

**어떻게 검증했나** (Windows MSVC)
- `unit_client` "gui syntax adapter" 2 케이스 (40 번 편집 · 되돌리기 뒤 문서 = 버퍼, 5,000 줄 GXML: 처음 65.9 ms · 편집 뒤 13.8 ms — Debug),
  `unit_ide` "ide gxml · gcss" · "ide file types".
- 전체 빌드 (Debug · ci-werror /WX) · CTest · check_includes · check_docs — 결과는 커밋 보고에.
- 실제 창 QA 는 하지 않았다 (QA_CHECKLIST).

**남은 일**
- [계획] CodeBuffer 저장소를 TextDocument 로 (측정 뒤), IME 조합 미리보기, 좁은 맞추기, Studio 의 GXML 편집.

## 2026-12-02 — IDE-P10-01 (일부): Studio → SandboxIDE 파일 · 줄 열기 — 사용자 설정 폴더의 우편함 (ADR-0235)

**무엇을**
- `editor/services/IdeLink` — IDE 기록 (`ide-<id>.json` · heartbeat 2 초 · 6 초면 죽은 것 · 1 분이면 치우기) · 받은 편지함 (`ide-<id>/`, 요청 파일
  하나씩 · 원자적), 요청 "파일 열기" 글 · 판, 살아 있는 IDE 찾기 · 보내기 · openInIde (보내기 · 없으면 띄우기 · 이미 열림), 띄울 인자.
- IDE: `useIdeLink` (창 모드 — 헤드리스 · `--no-link` 는 끔), 0.25 초마다 기록 · 받기 → 지금 프로젝트 안 파일의 줄 · 칸. `--line` · `--column`.
- Studio: 명령 "IDE 에서 열기" — 콘텐츠 패널 (GraphicsUI → ImGui) 의 스크립트 · 캐럿 → `ideRequestForScript` → openInIde. 새 IDE 는
  `proc::spawnDetached` (Windows Job 밖 · POSIX 새 세션).

**왜**
- IDE-P10-01 (Todo). 쓰임이 한 방향 알림 하나라 파이프 · 소켓 (OS 마다 구현 둘 · 듣는 스레드) 대신 IDE 가 이미 하는 디스크 살피기와 같은 길을 골랐다.

**어떻게 검증했나** (Windows MSVC)
- `unit_editor` "ide link" 4 케이스 · "script file" (ideRequestForScript) · "프로세스: 띄우고 놓기", `unit_ide` "ide link", CTest
  `ide_headless_open_line` · `ide_rejects_line_without_open`. editor · ide · client · script 시험 521 케이스 · 31182 단언 통과.
- 전체 빌드 (Debug · ci-werror /WX) · CTest · check_includes · check_docs — 결과는 커밋 보고에.
- Studio 와 IDE 를 실제 창으로 함께 띄운 확인은 하지 않았다 (QA_CHECKLIST). Linux · macOS 의 spawnDetached 는 컴파일하지 않았다 (리팩토링 뒤).

**남은 일**
- [계획] IDE 창 앞으로, IDE → Studio 알림, 응답, 위험 명령 · 토큰, POSIX 끝난 자식 거두기.

## 2026-12-02 — IDE-P7-03: SandboxScript 서식 맞추기 (ADR-0234)

**무엇을**
- `script/lang/Formatter` — formatSource: 낱말 · 주석 조각으로 나눠 줄바꿈 · 낱말 · 주석은 그대로, 줄 처음 들여쓰기 (괄호 깊이 — 한 줄에서 연
  괄호들은 한 칸 · switch case · 이어지는 줄) 와 줄 안 빈칸 (낱말 짝 규칙, 모르는 짝은 원래대로) · 빈 줄 · 끝 줄바꿈 · CRLF. 낱말 · 문법 오류나
  다시 자른 낱말열이 다르면 거절 (sameTokens).
- CodeEditor::assignText (바뀐 줄만 한 되돌리기 단계 + Changed). IDE 편집 › 서식 맞추기 (Shift+Alt+F · 팔레트), formatActive.

**왜**
- IDE-P7-03 (Todo — 어디에도 포매터가 없었다). AST 다시 쓰기는 주석 · 빈 줄을 잃고 줄 번호 (진단 · 중단점) 를 옮긴다 — 낱말 자리가 남아 있어
  배치를 지키는 쪽을 골랐다.

**어떻게 검증했나** (Windows MSVC)
- `unit_script` "formatter" 4 케이스: 규칙 · 거절 · 샘플 27 파일 (그대로 · 망가뜨린 글 → 처음 글 · 9 팩 바이트코드가 소스 자리 빼고 같음) ·
  5,610 줄 Debug 1.33 s. `unit_ide` "ide format".
- 전체 빌드 (Debug · ci-werror /WX) · CTest · check_includes · check_docs — 결과는 커밋 보고에.
- 실제 창 QA 는 하지 않았다 (QA_CHECKLIST 에 항목). Release 시간은 재지 않았다.

**남은 일**
- [계획] 줄 나누기 · 합치기, 저장할 때 맞추기, 고른 곳만, Studio 콘텐츠 패널 · `sbx fmt`, 여러 줄 이어지는 식의 칸.

## 2026-12-01 — IDE-P5-04 (일부): 코드 편집기 줄 옮기기 · 한 벌 더 · 줄 주석 · 괄호 · 따옴표 자동 닫기 (ADR-0233)

**무엇을**
- CodeBuffer: `moveLines` · `duplicateLines` · `toggleLineComment` · `insertPair` (감싸기) · `erasePair` · `newline(blockPairs)` — 모두 한 되돌리기 단계.
- CodeEditor: `CodeEditing` (lineComment · pairs) · Alt+↑↓ · Shift+Alt+↑↓ · Ctrl+/ · 짝 규칙 (뒤가 비었을 때만 닫기, 따옴표는 낱말 뒤 아님,
  자동으로 닫은 글자만 덮어 치기 · 짝 지우기 — 기억은 자리 목록 + 편집 번호). 접힌 이웃은 펴고 옮긴다.
- `codeEditingFor(SyntaxLanguage)` — SandboxScript · JSON. IDE 편집기 패널 · Studio 콘텐츠 패널이 쓴다. IDE 설정 autoClose (ide.json · 설정 화면 "편집기").
- ScriptCodeAssist: 서명 안내가 ')' 를 넣어 묻을 때 캐럿 뒤에 ')' 가 이미 있으면 넣지 않는다 (자동으로 닫은 ')').

**왜**
- IDE-P5-04 (Todo). 다중 커서 · 분할 편집은 GraphicsUI CodeEditorModel (IDE-P6) 를 기다리지만, 줄 이동 · 주석 토글 · 괄호 자동 완성은 지금 컨트롤로 된다.

**어떻게 검증했나** (Windows MSVC)
- `unit_client` "code buffer lines · pairs" · "code editor lines · pairs", `unit_ide` "ide editing help" (새 3 케이스), 고친 시험 ("ide language" —
  '(' 뒤 ')' 자동 · 덮어 치기, 설정 화면 — 새 칸). IDE · 편집기 · Studio · client 시험 279 케이스 · 8296 단언 통과.
- 전체 빌드 (Debug · ci-werror /WX) · CTest · check_includes · check_docs — 결과는 커밋 보고에.
- 실제 창 QA 는 하지 않았다 (QA_CHECKLIST 에 항목 — 실제 키보드 · IME).

**남은 일**
- [계획] 다중 커서 · 분할 편집 (IDE-P6), 블록 주석 토글, 접은 줄째 옮기기, 문자열 · 주석 안에서는 닫지 않기, Studio 설정 칸.

## 2026-12-01 — IDE-P4-04: SandboxIDE 바깥 변경 — 살피기 · 곧 다시 읽기 · 고친 문서는 고르기 (ADR-0232)

**무엇을**
- DocumentService: `pollDisk(id, full)` — 열기 · 저장 · 다시 읽기 · 지난 살피기 때의 (수정 시각, 크기) 가 같으면 디스크를 읽지 않는다. 다르면
  (또는 full) SHA-256 비교. 디스크가 지금 글과 같으면 저장한 글로 삼는다. IdeDocuments 에 pollDisk · reload.
- IdeWorkspace: 1 초마다 · 창 포커스 (FocusGained — 바이트까지) 에 열린 탭을 살핀다. 고치지 않은 문서는 곧 다시 읽기 (편집기에서는
  CodeBuffer::assign — 한 되돌리기 단계, 실리지 않은 탭은 돌아갈 때), 고친 문서는 고르기 (다시 읽기 · 덮어쓰기 · 유지 — 맥락 메뉴), 지워짐은
  탭 "(지워짐)". 저장 거절 (Ctrl+S · 모두 저장) 도 같은 고르기. 파일 › 디스크에서 다시 읽기. 탭 "(바깥 변경)" · 상태 표시줄.
- 설정 autoReload (ide.json · 설정 화면 "시작 · 복구").

**왜**
- IDE-P4-04 (Partial — 파일 감시 · 다시 읽기 제안이 Todo). 다른 도구가 바꾼 파일을 저장 거절 때에야 알았고, 거절 뒤 할 일이 없었다.

**어떻게 검증했나** (Windows MSVC)
- `unit_editor` "document service: 바깥 변경 살피기", `unit_ide` "ide disk changes" (새 2 케이스), 설정 화면 시험 (새 칸), IDE · 편집기 ·
  Studio · 문서 시험 82 케이스 · 6075 단언 통과.
- 전체 빌드 (Debug · ci-werror /WX) · CTest · check_includes · check_docs — 결과는 커밋 보고에.
- 실제 창 QA 는 하지 않았다 (QA_CHECKLIST 에 항목 — 메모장 · git checkout).

**남은 일**
- [계획] 바뀐 곳 견주기 (diff 보기), 탐색기 트리의 바깥 변경, Studio 콘텐츠 패널에도 pollDisk. 1 초 폴링 비용은 측정하지 않았다.

## 2026-12-01 — IDE-P5-03: SandboxIDE 문서마다 편집 상태 — 되돌리기 · 캐럿 · 스크롤 · 접기 (ADR-0231)

**무엇을**
- CodeBuffer: `assign(text)` — 바깥에서 바뀐 글을 같은 머리 · 꼬리를 뺀 줄 구역 하나로 바꾸는 한 되돌리기 단계 (캐럿은 앞 그대로 · 뒤는
  줄 수 차 · 안이면 같은 줄 칸, 그래핌 경계로 맞춤), `renumber(after)` — 편집 번호를 앞으로만 (캐시를 다시).
- CodeEditor: `CodeEditorView` (버퍼 통째 · 스크롤 · 접은 줄) 와 `takeView` / `restoreView`. IdeEditorPanel `restore` (다시 싣고 assign).
- IdeWorkspace: `m_loaded` · `m_views` — loadActive 가 앞 문서의 상태를 두고 지금 문서의 것을 싣는다. 탭에 없는 문서의 상태는 버린다.
  이름 바꾸기 · 옮기기는 옛 경로로 두었다 새 DocId 에 붙인다. 프로젝트 바꾸기의 "되돌리기 기록은 비워진다" 가 없어졌다.

**왜**
- IDE-P5-03 (Todo). 편집기 하나에 바꿔 싣느라 탭을 바꾸면 Ctrl+Z · 캐럿 · 스크롤 · 접기를 잃었다 (ADR-0230 의 [계획] 캐럿).

**어떻게 검증했나** (Windows MSVC)
- `unit_client` "code buffer assign" · "code editor view", `unit_ide` "ide editor state" (새 3 케이스 · 121 단언), 편집기 · IDE · Studio
  시험 55 케이스 · 2188 단언 통과.
- 전체 빌드 (Debug · ci-werror /WX) · CTest · check_includes · check_docs — 결과는 커밋 보고에.
- 실제 창 QA 는 하지 않았다 (QA_CHECKLIST 에 항목).

**남은 일**
- [계획] 다시 실행했을 때의 캐럿 · 스크롤 (ide.json 의 마지막 탭에 자리). 찾기 줄은 편집기 하나의 것. Studio 콘텐츠 패널도 같은 상태를 쓸 수 있다.

## 2026-12-01 — IDE-P4-09: SandboxIDE 최근 파일 · 파일로 가기 (Ctrl+P) · 다시 열면 그 탭 (ADR-0230)

**무엇을**
- IdeSettings: 최근 프로젝트 항목에 `files` (최근 파일 15) · `open` (마지막 탭 32) · `active`, 설정 `reopenFiles` (기본 true — 판은 그대로 1).
  rememberFile · forgetFile (그 아래 모두) · moveFile (폴더면 그 아래, 같은 이름은 하나) · clearRecentFiles · setOpenFiles · project(dir).
  나쁜 경로 (절대 · `..` · `\` · `:` · 빈 마디) 는 읽지도 쓰지도 않는다. remember 는 그 프로젝트의 최근 파일 · 탭을 그대로 둔다.
- IdeWorkspace:
  - openFile → 최근 맨 앞, 탭이 바뀌면 (열기 · 닫기 · 프로젝트 닫기 · 다른 프로젝트 · saveSettings) 탭 목록을 적는다.
  - 프로젝트를 열면 마지막 탭 · 지금 문서를 다시 연다 (없어진 파일은 빼고 알린다). 설정 화면 "프로젝트를 열 때 열려 있던 파일 다시 열기".
  - 파일 › 최근 파일 (+ 목록 비우기 — 없어진 파일은 열려다 뺀다) · 이동 › 파일로 가기 Ctrl+P (파일 메뉴에도).
  - 이름 바꾸기 · 옮기기는 목록을 따라 옮기고, 휴지통은 뺀다.
- 파일로 가기 = CommandPalette 화면 그대로: 열린 파일 ("열림") → 최근 ("최근") → 나머지 프로젝트 파일 (이진 빼고). 경로로 거르기.
  CommandPalette 에 `Options` (안내 글 · 아래 줄 글 · searchIds), CommandService::search 에 `matchIds` (기본 true — 명령 팔레트는 그대로).
- 시험 고침: "ide workspace" 의 이동 메뉴 "모두 꺼짐" 은 구분선을 뺀다 (이동 메뉴에 파일로 가기 · 구분선). "ide settings screen" 은 칸 하나 더 (↓ 한 번 더).
- ADR-0230, docs/ide (P4-09 Done — 35/52), 17-SOURCE-MAP, adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고: 최근 파일부터, Partial 이라 끝내기 쉽다).

**검증** (Windows MSVC, 2026-12-01)
- `unit_ide` "ide recent files service" · "ide recent files" (위 ADR-0230 시험 목록). 처음 돌렸을 때 remember 가 옛 항목을 옮긴 뒤 지우려다
  (옮겨진 경로는 비었다) 같은 폴더가 둘이 되는 잘못을 기존 "ide settings" · "ide start" 시험이 잡았다 — 찾은 자리를 지우게 고치고,
  새 시험에도 "같은 폴더는 하나" 를 더했다.
- 빌드 · Debug · ci-werror (/WX) 통과. CTest 111 중 109 통과 · 1 건너뜀 (studio_gui_smoke) · 2 실패 — net_server_probe_smoke · studio_test_session
  ("접속 실패: 127.0.0.1 … 응답 없음" — 지난 커밋과 같은 localhost UDP 환경 문제, 서버 · probe 코드는 건드리지 않았다). check_includes 892 파일 0 · check_docs 403 파일 0.

**남은 일**
- 캐럿 · 스크롤 자리 기억 (IDE-P5-03 과 같이). 실제 창 QA (docs/ide/QA_CHECKLIST — 최근 파일).
- 다음 후보: IDE-P10 IPC, P7-03 Formatter, P5-03 문서마다 되돌리기 · 캐럿.

## 2026-12-01 — IDE-P3-06 · UI-R2-04: 작업 공간 툴바 — DockWorkspace 띠 + Toolbar (GraphicsUI Button), SandboxIDE · Studio (ADR-0229)

**무엇을**
- Toolbar (editor/gui, SandboxGuiKit): GraphicsUI Button 단추 · 구분선 · 오른쪽 끝 hover 안내. 평평한 글자 단추, 꺼진 단추는 흐리게.
- DockWorkspace: `setToolbar` — 메뉴 바 아래 34 단위 띠 (kToolbarPane), 도킹은 그 아래.
  - 포인터만 (키 포커스 없음). 누른 단추 = takeMenuCommand (메뉴 바와 같은 길).
  - 같은 목록이면 그대로, 모양이 바뀔 때만 다시 mount (켜짐 · 글만 바뀌면 hover 를 잃지 않는다), 빈 목록 = 띠 없음.
- SandboxIDE: 열기 · 저장 · 모두 저장 | 검사 · 빌드 · 실행 · 테스트 세션 · 중지 | 찾기 · 명령 · 설정 — 메뉴와 같은 Command · 켜짐.
  보기 › 툴바 · 설정 "모양 › 툴바" (ide.json `toolbar`).
- Studio GraphicsUI 작업 공간: ImGui 툴바와 같은 갈래 (툴 · 되돌리기 · 플레이 · 일시정지 · 한 틱 · 저장 · 빌드 · 테스트) — 등록된 명령만, RunCommand.
- `unit_client` "app (local server, --ui graphicsui)" 의 창 720 → 800 — 툴바 띠만큼 인스펙터가 낮아져 첫 필드 줄이 보이지 않았다.
- ADR-0229, docs/ide (P3-06 Done — 34/52), graphics-ui-refactor R2-04 비고, 17-SOURCE-MAP, adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고: 툴바부터).

**검증** (Windows MSVC, 2026-12-01)
- `unit_client` "workspace toolbar": 등록된 명령만 · 구분선 · 띠 자리 · 도킹 아래 · hover 안내 · 꺼진 단추 · RunCommand · 포커스 그대로 ·
  켜짐만 바뀌면 같은 화면 (hover 남음) · 빈 목록.
- `unit_ide` "ide toolbar": 단추 차례 · 메뉴와 같은 켜짐 · 안내 · 저장 단추 (디스크 · 편집기 포커스) · 설정 · 팔레트 단추 · 보기 › 툴바 끄기 · 설정 왕복.
- Debug · /WX 빌드 통과. CTest 111 개 중 실패 2 개 (`net_server_probe_smoke` · `studio_test_session` — localhost UDP "응답 없음", 따로 돌려도 같다 · 앞 커밋들에서도 오간 환경 문제), 건너뜀 1. `unit_client` · `unit_ide` 통과.
- check_includes 892 파일 0 위반 · check_docs 402 파일 0 문제.

**남은 일**
- Studio 툴바의 지금 툴 눌린 모양 · 모드 배지 · 플레이/멈춤 한 칸 (CommandSpec 에 상태가 없다 — ADR-0229 결정 4). 아이콘 단추 [계획].
- 실제 창 QA (docs/ide/QA_CHECKLIST — 툴바).
- 다음 후보: IDE-P10 IPC, P7-03 Formatter, P4-09 최근 파일.

## 2026-12-01 — IDE-P3-10: SandboxIDE 설정 화면 — SettingsForm (GraphicsUI PropertyGridModel) · 떠 있는 창 (ADR-0228)

**무엇을**
- SettingsForm (editor/gui, SandboxGuiKit): PropertyGridModel 위의 떠 있는 설정 폼.
  - 찾기 칸 (rows 거르기) · 묶음 머리 · 줄 (이름 · 도움말 | 컨트롤).
  - 컨트롤: 켜짐 (GraphicsUI Toggle) · 고르기 띠 (text 고르기 · 좁은 integer — 누르기 · ←→ · Home · End) · 글 칸 (TextField — 치는 대로 검사, 줄마다 이유).
  - Tab · ↑↓ · Enter 확인 (틀린 칸이 있으면 거절 · 그 칸으로) · Esc 취소 · 일 단추.
  - 확인할 때만 쓰는 곳에 값 (취소 · 밖 누르기 = 버리기).
- SandboxIDE: 파일 › 설정… · Ctrl+, · 팔레트.
  - 칸: 테마 · 시작할 때 마지막 프로젝트 열기 · 작업 복구 · 테스트 세션 (클라이언트 1~4 · 지연 · 흔들림 · 손실).
  - 일 단추: 최근 목록 비우기.
  - 확인 = 적용 + ide.json 저장. 빌드 › 실행 구성… = 설정 화면 (찾기 "테스트 세션") — 탐색기 글 칸은 그만.
- IdeSettings: `reopenLast` · `recovery` (판 1 그대로 — 더한 열쇠), `clearRecent`. main 은 --project 가 없으면 reopenLastProject.
- 작업 복구를 끄면 복구본에 글을 쓰지 않고, 끝낼 때 이 실행의 복구본 폴더를 지운다 (앞 실행의 제안은 그대로).
- PanelKit.hpp 가 ListView 헤더 (scroll.hpp) 를 스스로 include — 새 파일이 PanelKit 만 include 하자 컴파일이 깨졌다.
- ADR-0228, docs/ide (P3-10 Done — 33/52), 17-SOURCE-MAP, adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고: 설정 화면부터).

**검증** (Windows MSVC, 2026-12-01)
- `unit_ide` 23 케이스 · 1064 단언. 새 케이스 "ide settings screen":
  - Ctrl+, → 칸 7 개 · "손실" 거르기 · 테마 띠 누르기 (확인 전 적용 없음).
  - ↓ · Space · → · End · 글 칸 "8o" 거절 → "80" · "2500" 범위 밖.
  - 확인 단추 → 적용 · 저장. Esc 취소. 팔레트 → 실행 구성… = 테스트 세션 묶음.
  - 다음 실행: 값 왕복 · 마지막 프로젝트 다시 열기 · 최근 비우기. 작업 복구 끔 → 복구본 글 없음 · 끝낼 때 폴더 지움.
- Debug · /WX 빌드 통과. CTest 111 개 모두 통과 (건너뜀 1 — studio_gui_smoke). check_includes 890 파일 0 위반 · check_docs 401 파일 0 문제.

**남은 일**
- Studio GraphicsUI 작업 공간의 설정 화면 (ADR-0228 결정 5). 폼 스크롤 ([계획] — 지금 IDE 설정은 한 화면).
- 실제 창 QA (docs/ide/QA_CHECKLIST — Ctrl+, · 한글 찾기 · Tab 순서).
- 다음 후보: IDE-P3-06 툴바, P10 IPC, P7-03 Formatter, P4-09 최근 파일.

## 2026-12-01 — IDE-P3-09: 떠 있는 명령 팔레트 — DockWorkspace 떠 있는 창 + CommandPalette, SandboxIDE (ADR-0227)

**무엇을**
- DockWorkspace (SandboxGuiKit): 떠 있는 창 `openModal` · `closeModal` · `modalOpen` (kModalPane).
  - 가운데 · 위 15 %. 열린 동안 입력은 모두 그 창 (메뉴가 먼저), 밖 누르기 = 닫기.
  - IME 자리 · 글자 칸 · wantsKeyboard · wantsPointer 도 그 창. 닫기는 다음 feed · frame.
  - 그리는 차례: 패널 → 아래 띠 → 창 → 메뉴.
- CommandPalette (editor/gui, SandboxGuiKit): CommandService 위.
  - 찾기 칸 · 결과 (제목 · 단축키/keyHint · 꺼짐 흐리게) · 안내 줄.
  - ↑↓ 돌아감 · PgUp · PgDn · Enter (켜진 것만) · Esc · 줄 누르기.
- SandboxIDE: Ctrl+Shift+P · F1 · 보기 › 명령 팔레트.
  - 명령 표 = 열 때 지금 메뉴를 펼친 것 (경로 · keyHint · 켜짐 · 하위 메뉴 · 확인 칸).
  - 고른 명령은 다음 frame 에 메뉴와 같은 dispatch.
- Studio GraphicsUI 작업 공간 연결은 [계획] (UI-R2-08 남음 — ADR-0227 결정 4).
- ADR-0227, docs/ide (P3-09 Done — 32/52), graphics-ui-refactor TASK_REGISTRY (R2-08 비고), 17-SOURCE-MAP, adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고: 명령 팔레트부터).

**검증** (Windows MSVC, 2026-12-01)
- `unit_ide` 22 케이스 · 947 단언. 새 케이스 "ide palette":
  - Ctrl+Shift+P → 창 크기 · "파일 › 저장" (keyHint Ctrl+S) · 최근 하위 메뉴.
  - 글자는 팔레트로 (편집기 그대로) · "밝게" → 1 개 → Enter → 닫힘 · 테마 light.
  - 꺼진 "실행 중지" Enter → 그대로 · Esc 닫기 · F1 · ↓↑ 돌아감.
  - 밖 누르기 닫기 (아래 탐색기를 누르지 않음) · 줄 누르기 → 찾기 결과 패널.
- Debug · /WX 빌드 통과. CTest 111 개 중 실패 2 개 (`net_server_probe_smoke` · `studio_test_session` — localhost UDP, 앞 커밋들과 같다), 건너뜀 1. `unit_client` · `unit_editor` (DockWorkspace 를 바꿨다) 통과.
- 처음 실행에서 unit_project 가 실패 — unit_ide 의 패키지 빌드와의 경쟁, 앞 커밋 (tests: RESOURCE_LOCK) 으로 고쳤다.
- check_includes 888 파일 0 위반 · check_docs 400 파일 0 문제.

**남은 일**
- Studio GraphicsUI 작업 공간에 같은 팔레트 (UI-R2-08 — ADR-0227 결정 4).
- 다음 후보: IDE-P3-10 설정 화면 (같은 떠 있는 창), P3-06 툴바, P10 IPC, P7-03 Formatter.

## 2026-12-01 — tests: unit_project · unit_ide 를 같이 돌리지 않는다 (패키지 빌드 임시 폴더 셈)

**무엇을** — CTest `RESOURCE_LOCK sbx_package_staging` 을 unit_project · unit_ide 에.

**왜**
- `-j 6` 전체 CTest 에서 unit_project "package: 빌드 스냅숏" 이 실패했다 (`stagingDirs() == stagingBefore`).
- 그 시험은 임시 폴더의 `.sbx-build-*` 수를 센다. unit_ide "ide build" (ADR-0222 — d130b98) 가 같은 때 패키지를 빌드하면 셈이 어긋난다.
- 혼자 돌리면 통과 (95 케이스) — 시험끼리의 경쟁이다.

**검증** (Windows MSVC, 2026-12-01)
- 전체 CTest (-j 6) 에서 unit_project · unit_ide 통과.
- 남은 실패 2 개는 앞 커밋들과 같은 localhost UDP (`net_server_probe_smoke` · `studio_test_session`).

**남은 일** — 다른 스위트 (unit_editor · unit_client 의 빌드 시험) 와의 같은 경쟁은 보지 못했다. 생기면 같은 잠금에 넣는다.

## 2026-12-01 — IDE-P4-07: SandboxIDE 프로젝트 안 검색 · 바꾸기 (ADR-0226)

**무엇을**
- IdeSearch (ide/services)
  - 범위: 탐색기 트리의 글 파일 (이진 · 16 MB 넘는 것 빼기). 글은 저장 안 한 글 → 디스크.
  - 맞춤: 대소문자 (ASCII) · 낱말 단위 · 줄 넘는 말 없음 · 상한 2,000.
  - 바꾸기 계획: 파일 → 새 글. 쓰지 않는다.
- IdeWorkspace
  - Ctrl+Shift+F: 찾기 결과 칸에 묻는다 (고른 한 줄 · 캐럿 이름 · 지난 말). 결과 "경로:줄  미리 보기" — 누르면 그 자리.
  - Ctrl+Shift+H: 찾을 말 → 바꿀 말 → 바뀔 곳을 보이고 확인 메뉴 → 고친 채 연다 (지금 문서는 편집기에 다시 싣는다).
  - 편집 메뉴: 프로젝트에서 찾기 · 바꾸기, 확인 칸 대소문자 구분 · 낱말 단위.
- ADR-0226, docs/ide (P4-07 Done — 31/52), 17-SOURCE-MAP, adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고의 다음 후보).

**검증** (Windows MSVC, 2026-12-01)
- `unit_ide` 21 케이스 · 895 단언. 새 케이스 둘:
  - "ide search service": 대소문자 · 낱말 · 줄 넘는 말 · 저장 안 한 글 먼저 · 이진 빼기 · 상한 · 바꾸기 계획 3 곳 (디스크 그대로).
  - "ide search":
    - Ctrl+Shift+F 캐럿 이름 onTick → 2 곳 · 파일 2 개 · 누르기 → docs.md 그 자리 · 낱말 단위 거름.
    - Ctrl+Shift+H → 확인 메뉴 (항목 4) → 지금 문서 다시 싣기 · docs.md 고친 탭 · 디스크 그대로 · 다시 찾기는 저장 안 한 글로.
- Debug · /WX 빌드 통과. CTest 111 개 중 실패 1 개 (`studio_test_session` — localhost UDP, 앞 커밋들과 같다 — 이번 변경은 네트워크를 건드리지 않는다), 건너뜀 1.
- check_includes 886 파일 0 위반 · check_docs 399 파일 0 문제.

**남은 일**
- 정규식 · 파일 거르기 · 결과에서 일부만 바꾸기 · 일꾼 스레드 ([계획]).
- 다음 후보: IDE-P10 IPC, P3-06 · 09 · 10 (툴바 · 명령 팔레트 · 설정 화면), P7-03 Formatter.

## 2026-12-01 — IDE-P4-08: SandboxIDE 끝내기 전 확인 · 작업 복구 (ADR-0225)

**무엇을**
- 끝내기: `requestQuit`. 고친 문서가 없으면 곧, 있으면 고르기 메뉴 (맥락 메뉴 — 모두 저장하고 끝내기 · 저장하지 않고 끝내기 · 취소).
  - Ctrl+Q · 파일 › 끝내기 · 창 닫기가 같은 길이다. 앱은 CloseRequested 이벤트에서 부르고, quitRequested 일 때만 끝낸다 (shouldClose 는 보지 않는다).
- 작업 복구: Studio AutosaveService 의 문서 부분.
  - 뿌리는 설정 옆 ide-recovery/ (설정이 없으면 꺼짐).
  - 3 초마다 저장 안 한 글의 지문 (FNV-1a) 이 바뀌었을 때만 쓴다.
  - 프로젝트를 열면 깨끗하지 않은 복구본을 제안한다 (고르기 메뉴 · 출력 · 파일 메뉴). 복구 = 고친 채 연다, 버리기 = 지운다.
  - `finish`: 버리기를 골랐으면 지운다 · 고친 것이 남았으면 남긴다 · 아니면 깨끗이. 프로젝트를 닫거나 바꿀 때도 깨끗이.
- 끝 로그: 버리기 · 복구본에 남김 · 복구 꺼짐을 구분한다.
- ADR-0225, docs/ide (P4-08 Done — 30/52), 17-SOURCE-MAP, adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고: 고친 글을 잃을 수 있어 먼저 막는다).

**검증** (Windows MSVC, 2026-12-01)
- `unit_ide` 19 케이스 · 841 단언. 새 케이스 둘:
  - "ide quit": 고친 것 없음 → 곧. 고친 채 Ctrl+Q → 고르기 (항목 5) → 취소. requestQuit (창 닫기 길) → 모두 저장 → 디스크. 버리기 → 디스크 그대로.
  - "ide recovery":
    - 고치고 3 초 → recovery.json · documents/0.txt · 디스크 그대로 → finish 없이 없어짐 (충돌).
    - 다시 열면 제안 (맥락 메뉴 · 파일 메뉴 "복구 — 저장하지 않은 문서 1 개") → 복구 = 고친 채 · 디스크 그대로.
    - 저장 · finish → 제안 없음. 버리기로 끝내면 지움 → 제안 없음.
    - 남긴 채 finish → 제안 → 버리기 → 제안 없음.
- Debug · /WX 빌드 통과. CTest 111 개 중 실패 2 개 (`net_server_probe_smoke` · `studio_test_session` — localhost UDP, 앞 커밋들과 같다 — 이번 변경은 네트워크를 건드리지 않는다), 건너뜀 1.
- check_includes 884 파일 0 위반 · check_docs 398 파일 0 문제.

**남은 일**
- 실제 창에서 X 버튼 고르기 · 강제 종료 뒤 복구 (QA_CHECKLIST 4).
- 다음: IDE-P4-07 프로젝트 안 검색 · 바꾸기.

## 2026-12-01 — IDE-P4-06 · P8-02: SandboxIDE 탐색기 끌어다 놓기 · 테스트 세션 구성 (ADR-0224)

**무엇을**
- IdeListPanel
  - 끌어다 놓기 (setDragDrop): GraphicsUI DragDropManager. 목록 하나가 놓을 곳이고, 줄은 놓을 때 패널이 고른다.
  - 4 px 넘게 움직이면 끌기. 놓을 줄 테두리 (받아들이면 강조 · 아니면 오류) · 포인터 옆 이름. Esc 그만.
  - 누르기의 일 (activate) 은 끌지 않고 같은 줄에서 뗀 때로 — 전에는 누를 때.
- IdeWorkspace 탐색기
  - 폴더 줄 = 그 폴더 · 파일 줄 = 그 폴더 · 빈 곳 = 맨 위. 같은 폴더 · 자기 안은 놓지 않는다. 지킴 항목은 끌 수 없다.
  - 옮기기는 moveEntry (ADR-0220 규칙 그대로).
- IdeRunConfig (ide/services/IdeRun)
  - 글 "<클라이언트 1~4> [latency=…,jitter=…,loss=…]" — planTestSession 범위. 부동소수는 strtod (macOS libc++).
  - ide.json 의 runConfig.
  - 빌드 › 실행 구성… (탐색기 칸). 메뉴 이름에 구성. 테스트 세션 계획에 들어간다.
- ADR-0224, docs/ide (P4-06 Done · P8-02 Partial — 진짜 프로세스 QA 만 — 29/52), 17-SOURCE-MAP, adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고에서 Partial 정리를 먼저 하겠다고 했다).

**검증** (Windows MSVC, 2026-12-01)
- `unit_ide` 17 케이스 · 744 단언. 새 케이스 둘:
  - "ide explorer drag":
    - notes.md → docs (폴더 줄 · 열지 않음 · 고른 줄) · → 빈 곳 (맨 위).
    - 끄는 동안 dragging · dropRow · 같은 폴더 놓지 않음 · Esc 그만.
    - 폴더 자기 안 거절 · content (지킴) 끌 수 없음 · 끌지 않고 떼면 열기.
  - "ide run config": 글 · 범위 거절 6 · 세션 계획 (4 프로세스 · 흉내 인자) · 저장 → 다음 실행 · 메뉴 이름 · 틀린 구성 거절.
  - 바꾼 기대: "프로젝트 없이" 의 빌드 메뉴 꺼짐 검사는 "실행 구성…" (사용자 설정 — 늘 켜짐) 을 뺀다.
- 그 밖의 IDE 목록 시험 (탐색기 · 문제 · 찾기 결과 · 시작 화면 누르기) 은 떼기로 바꾼 뒤 그대로 통과.
- Debug · /WX 빌드 통과. CTest 111 개 중 실패 2 개 (`net_server_probe_smoke` · `studio_test_session` — localhost UDP, 앞 커밋들과 같다 — 이번 변경은 네트워크를 건드리지 않는다), 건너뜀 1.
- check_includes 884 파일 0 위반 · check_docs 397 파일 0 문제.

**남은 일**
- IDE 에서 진짜 게임 · 서버 프로세스 실행 확인 (QA — P8-02 의 남은 것).
- 다음 후보: IDE-P4-07 프로젝트 안 검색 · 바꾸기, P4-08 끝내기 전 확인 · 작업 복구, P10 IPC.

## 2026-12-01 — IDE-P9-01: SandboxIDE 스크립트 디버거 — Studio 디버거 패널을 SandboxGuiKit 으로 (ADR-0223)

**무엇을**
- DebuggerPanel (editor/gui): SandboxStudioGui → SandboxGuiKit (CMake 목록만). 생성자가 PanelContext 대신 테마 참조를 받는다.
  Studio 작업 공간 · test_gui_debugger 는 생성만 바꿨다 (동작 그대로).
- IdeWorkspace
  - ScriptDebugService 하나 + "디버거" 패널 (kDebugger). 배치 판 2.
  - Sandbox 프로젝트를 열면 기록 = worlds/ · 팩 = content/. 닫거나 바꾸면 세션을 닫는다.
  - 중단점: F9 · 줄 번호 칸 왼쪽 끝 (팩 스크립트 → 팩 id · scripts/…).
  - 편집기: 중단점 · 멈춘 줄을 frame 마다 · 문서를 바꿀 때 칠한다.
  - [편집기에서 보기] → 그 팩 폴더의 파일 · 줄. 서비스 update 는 frame 마다.
  - 메뉴: 빌드 › 중단점 · 디버거, 보기 › 디버거.
- ADR-0223, docs/ide (P9-01 Done — 28/52), 17-SOURCE-MAP, adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고의 다음 순서).

**검증** (Windows MSVC, 2026-12-01)
- `unit_ide` 15 케이스 · 629 단언. 새 케이스 "ide debugger" — test_gui_debugger 와 같은 팩 · 기록을 임시 프로젝트의 worlds/rec1 에:
  - F9 → (t · scripts/regen.ts · 5) · 줄 번호 칸 {4}. JSON 문서는 거절 · 칠하지 않는다.
  - 기록 1 · 열기 (sites 1) · 시작 → Paused · 편집기 멈춘 줄 4.
  - mana.ts 로 가면 칠하지 않는다 · [편집기에서 보기] → regen.ts 줄 4.
  - 프로젝트 닫기 → 세션 닫힘 · "디버거 없음".
- 고친 것: 문서를 바꿔도 다음 frame 까지 앞 문서의 중단점 점이 남았다 → loadActive 가 칠한다.
- `unit_client` debugger panel · dock workspace (옮긴 뒤) 통과.
- Debug · /WX 빌드 통과. CTest 111 개 중 실패 2 개 (`net_server_probe_smoke` · `studio_test_session` — localhost UDP, 앞 커밋에서는 통과 · 그 앞에서는 실패하던 같은 시험 — 이번 변경은 네트워크를 건드리지 않는다), 건너뜀 1.
- check_includes 884 파일 0 위반 · check_docs 396 파일 0 문제.

**남은 일**
- 설치 패키지의 팩을 쓰는 기록 (콘텐츠 폴더가 하나).
- IDE 에서 기록 만들기 · 라이브 프로세스 디버그 (IDE-P10 IPC).
- 실제 창에서 디버거 (QA_CHECKLIST).

## 2026-11-30 — IDE-P8: SandboxIDE 검사 · 빌드 · 실행 (ADR-0222)

**무엇을**
- BuildService: 자리가 있는 문제 `BuildIssue` (파일 · pointer · 규칙 · 글 · 고치는 법) 를 BuildReport 에 더했다. 글 목록은 그대로 (Studio 무변).
- ide/services/IdeRun
  - IdeBuild: BuildService + 엔진 카탈로그. 검사는 그 자리, 빌드는 일꾼 스레드.
  - planIdeRun: 게임 실행 = SandboxClient --world, 테스트 세션 = Studio 의 planTestSession. 로그는 .sandbox/run.
  - IdeRunner: 상태 · 끝 · 중지 · 로그 꼬리 (끝난 줄만).
- IdeWorkspace
  - 빌드 메뉴: 검사 F7 · 빌드 Ctrl+Shift+B · 게임 실행 F5 · 테스트 세션 Ctrl+F5 · 중지 Shift+F5. Sandbox 프로젝트만 켜진다.
  - 문제 패널의 검사 줄 → 파일 (스크립트 "줄:칸" 이면 그 자리 — 글자 칸 → 바이트).
  - 출력에 "[게임] …" 로그 · 끝남. 상태 표시줄 "빌드 중" · "실행 중 n". 저장 안 한 문서가 있으면 알린다.
- SandboxIDE: IdeProcessLauncher (spawnProcess), 실행 파일은 IDE 옆, 엔진 에셋은 sbx check 와 같은 곳, 끝날 때 중지 · 런처를 먼저 뗀다.
- ADR-0222, docs/ide (P8-01 Done · P8-02 Partial — 27/52), 15-BUILD, 17-SOURCE-MAP, adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고의 다음 순서). 검사 · 빌드 · 실행은 sbx · Studio 로 가야 했다.

**검증** (Windows MSVC, 2026-11-30)
- `unit_ide` 14 케이스 · 569 단언. 새 케이스 둘:
  - "ide run plan": 인자 · 로그 자리 · 실행 파일이 없으면 거절.
  - "ide build" — samples/mana_regen 의 임시 사본 (샘플은 그대로):
    - F7 통과. 모르는 이름 → 검사 실패 · 그 줄의 문제 행 누르기 → mana.ts 그 줄.
    - 고쳐서 빌드 (한 번에 하나) → 패키지 파일.
    - 가짜 런처: F5 인자 · 실행 중 1 · 로그 꼬리 (CRLF · 쓰는 중인 줄은 다음에) · 끝남 (0) · Ctrl+F5 = 3 · Shift+F5 중지 3.
  - 바꾼 기대: "프로젝트 없이" 의 빌드 메뉴 꺼짐 검사는 가름줄을 뺀다.
- 수동: IDE 가 띄울 인자로 `SandboxClient --world samples/mana_regen --headless --frames 60` → 끝 0, samples 그대로.
- 진짜 창 실행 (IDE → 게임 창) 은 하지 않았다 (사용자 화면) — QA_CHECKLIST.
- Debug · /WX 빌드 통과. CTest 111 개 모두 통과 (건너뜀 1 — `studio_gui_smoke`; 앞 커밋들에서 실패하던 localhost UDP 시험 2 개도 이번엔 통과).
- check_includes 884 파일 0 위반 · check_docs 395 파일 0 문제.

**남은 일**
- 실행 구성 편집 (클라이언트 수 · 네트워크 흉내 · 헤드리스 프레임).
- Studio · IDE 의 ProcessLauncher 를 한 곳으로.
- IDE 에서 진짜 창으로 실행 (QA_CHECKLIST).
- 다음: IDE-P9-01 디버거.

## 2026-11-30 — IDE-P3-07 · P3-08: SandboxIDE 시작 화면 · 사용자 설정 (최근 프로젝트 · 테마 · 배치) (ADR-0221)

**무엇을**
- `io::userConfigDir` (foundation/io/AppPaths): 클라이언트의 `defaultConfigRoot` 규칙을 옮겼다. 클라이언트는 이것을 부른다 — 동작 그대로.
- `IdeSettings` (ide/services): 사용자 설정 폴더의 ide.json.
  - 내용: 최근 프로젝트 (맨 앞 · 같은 폴더 하나 · 10 개 · missing) · 테마 · 배치 (16 진수) · 배치 판.
  - 깨진 파일 → ide.json.broken + 경고. 더 새 판 → 읽기만.
  - `createSandboxProject`: core::createProject — sbx new 와 같은 빈 월드.
- IdeWorkspace
  - 시작 화면 (프로젝트가 없을 때 탐색기): 폴더 열기 · 새 프로젝트 · 최근 (누르기 = 열기, 맥락 = 열기 · 목록에서 빼기).
  - 파일 메뉴: 폴더 열기 Ctrl+O · 새 프로젝트 · 최근 프로젝트 하위 메뉴 · 프로젝트 닫기.
  - 경로 · 게임 id 는 탐색기 이름 칸 (OS 대화 상자는 IDE-UP-02).
  - `useSettings` (테마 · 배치 복구 — 다른 판이면 기본), `saveSettings`, 열면 최근 목록 저장.
- SandboxIDE
  - `--settings <파일>` · `--no-settings`. `--theme` 이 없으면 설정의 테마.
  - 창은 <설정 폴더>/ide.json, 헤드리스는 --settings 때만. 끝날 때 저장.
- ADR-0221, docs/ide (P3-07 Partial · P3-08 Done — 26/52), 07-PLATFORM, 17-SOURCE-MAP, adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고의 다음 순서).
- 프로젝트 없이 시작하면 다시 시작해야 프로젝트를 열 수 있었다.
- 끝내면 배치 · 테마를 잊었다.

**검증** (Windows MSVC, 2026-11-30)
- `unit_ide` 12 케이스 · 503 단언. 새 케이스 둘:
  - "ide settings": 왕복 · 같은 폴더 하나 · missing · forget · 10 개 · 깨진 파일 · 더 새 판 덮어쓰지 않음 · 파일 없음.
  - "ide start":
    - 시작 줄 · 최근 누르기 · 고친 문서면 닫기 거절 · 최근 하위 메뉴.
    - Ctrl+O 경로 → 배치 (문제 탭) · 테마 밝게 저장 → 다음 Rig 에서 복구.
    - 목록에서 빼기 (맥락 메뉴) · 다른 판의 배치는 기본 + 알림.
    - 새 프로젝트 (폴더 · 제안 id me.made · sandbox.project.json) · 비지 않은 폴더 거절.
  - 바꾼 기대: "프로젝트 없이 시작" 의 탐색기는 이제 시작 줄 3 개 (빈 목록이 아니다).
- CTest `ide_headless_settings` (빌드 폴더의 파일 — 최근 mana_regen · 판 · 테마 dark 를 적는다) · `ide_headless_no_settings` · `ide_settings_conflict`.
- 고친 것: 기본 테마일 때 테마가 빈 글로 저장됐다 → saveSettings 가 지금 테마를 적는다.
- Debug · /WX 빌드 통과. CTest 111 개 중 실패 2 개 (`net_server_probe_smoke` · `studio_test_session` — localhost UDP, 앞 커밋들과 같다), 건너뜀 1. `client_safe_mode` · `unit_client` (설정 폴더 규칙을 옮김) 통과.
- check_includes 880 파일 0 위반 · check_docs 394 파일 0 문제.

**남은 일**
- OS 폴더 고르기 대화 상자 (IDE-UP-02).
- 끝내기 전 확인 · 작업 복구 (IDE-P4-08).
- 실제 창에서 시작 화면 · 설정 복구 (QA_CHECKLIST 1).

## 2026-11-30 — IDE-P4-05 · P4-06: SandboxIDE 탐색기 파일 조작 · 맥락 메뉴 (ADR-0220)

**무엇을**
- `createProjectFile` (editor/services/ProjectFiles): 새 빈 파일. 새 폴더와 같은 이름 · 경로 규칙이고, 이미 있으면 거절, 원자적 쓰기.
- `DockWorkspace::openContextMenu` · `pointer` · `paneContent`: 메뉴 바와 같은 GraphicsUI OverlayManager 의 context_menu. 고른 항목은 같은
  takeMenuCommand. 메뉴 바가 없어도 연다 (menuEvent 의 조건을 "관리자가 있다" 로).
- IdeListPanel
  - 오른쪽 누르기 · Shift+F10 = 맥락 (setContext — 그 줄을 고르고 열지 않는다).
  - 패널 키 (setKeys).
  - 이름 칸 (prompt — 머리글 아래 TextField, 처음 글은 골라짐, Enter · Esc · 목록 누르기 = 그만).
- IdeWorkspace
  - 탐색기 맥락 메뉴: 파일 / 폴더 / 빈 곳. 지킴 항목은 꺼짐.
  - F2 · Delete, 파일 메뉴의 새 파일 · 새 폴더.
  - 조작 함수 createFile · createFolder · renameEntry · moveEntry · duplicateEntry · trashEntry.
  - 열린 문서: 고친 것이 걸리면 거절. 아니면 닫고 새 경로로 다시 연다 (휴지통은 닫은 채).
  - 조작 뒤 트리 · 팩 색인 다시, 그 줄 고르기. 새 파일은 연다.
- ADR-0220, docs/ide (P4-05 Done · P4-06 Partial — 25/52), 17-SOURCE-MAP, adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고의 다음 순서). IDE 에서 파일을 만들거나 이름을 바꿀 수 없었다.

**검증** (Windows MSVC, 2026-11-30)
- `unit_ide` 10 케이스 · 398 단언. 새 케이스 "ide explorer (ADR-0220)":
  - 오른쪽 누르기 → context_menu 층 · 항목 10 · 줄 고름 · 열지 않음.
  - 메뉴 누르기 → 이름 칸 "notes.md" → "guide.md" Enter. F2 → Esc 그만.
  - 새 파일 (열림 · 팩 스크립트면 언어 기능 켜짐) · 이미 있음 · '..' 거절 · 새 폴더. 빈 곳 메뉴 (항목 4) → 맨 위 새 파일.
  - 열린 regen.ts → tick.ts 따라감. 고친 채 휴지통 · 폴더 옮기기 거절 ("고친 문서"). 저장 뒤 파일 옮기기 → 열린 문서 새 경로. 복제 guide_copy.md.
  - 지킴 (sandbox.project.json · content) 거절 · 폴더 메뉴 항목 8 · Esc 닫기. Delete → .sandbox/trash · 문서 닫힘.
- `unit_editor` project files: createProjectFile (내용 · 이미 있음 그대로 · 마디 · 빈 이름 · 탈출 · 숨김 · 없는 폴더).
- Debug · /WX 빌드 통과. CTest 108 개 중 실패 2 개 (`net_server_probe_smoke` · `studio_test_session` — localhost UDP, 앞 커밋들과 같다), 건너뜀 1 (`studio_gui_smoke`). `unit_client` (Studio 작업 공간 — menuEvent 조건 바꿈) 통과.
- check_includes 878 파일 0 위반 · check_docs 393 파일 0 문제.

**남은 일**
- 탐색기 끌어다 놓기 (DragDropManager — P4-06 의 남은 것).
- 휴지통에서 되살리기 UI, 경로 복사.
- 실제 창에서 맥락 메뉴 자리 · 이름 칸 IME (QA_CHECKLIST 2).

## 2026-11-30 — IDE-P7-02: SandboxIDE 스크립트 언어 기능 — 공용 ScriptCodeAssist (ADR-0219)

**무엇을**
- `ScriptCodeAssist` (editor/gui, SandboxGuiKit): CodeEditor 하나에 붙는 SandboxScript 언어 기능. Studio 콘텐츠 패널과 같은 키 · 같은
  ScriptAssist · 같은 언어 서비스.
  - 진단 (ADR-0218 의 지연 · 밑줄 — IdeWorkspace 에서 옮김), Ctrl+Space · '.' 완성, hover 0.35 초, '(' 서명.
  - F12 정의로, Shift+F12 참조, Ctrl+. 빠른 수정 (이 파일만), F2 이름 바꾸기 (다른 파일 먼저 — 거절이면 이 파일도 그대로, 이 파일은 한 되돌리기 단계).
  - 작업 공간 · 다른 파일의 일은 소비자의 Hooks. 읽기 전용 문서는 보기만.
- IDE 연결
  - IdeEditorPanel 이 키를 먼저 ScriptCodeAssist 로.
  - IdeWorkspace:
    - 작업 공간 = IdeScriptIndex (저장 안 한 다른 문서도). 새 `relOf` 가 작업 공간 경로를 프로젝트 경로로.
    - F12 가 다른 파일이면 연다 (설치 패키지 = 읽기 전용 · 상태 표시줄 "읽기 전용").
    - 새 패널 "찾기 결과" (참조 — 누르면 그 자리).
    - F2 의 다른 파일 = 고친 채 연 문서 (탭 ● — 저장은 사용자가). 프로젝트 밖 팩 · 설치 패키지면 아무것도 고치지 않는다.
    - 메뉴: 편집 (완성 · 빠른 수정 · 이름 바꾸기), 새 "이동" 메뉴 (정의로 · 참조), 보기 (찾기 결과). 시작 글에 키 안내.
  - 시각: `IdeWorkspace::setTime` 이 ScriptCodeAssist 에도 준다 (입력 전에 — 앞 frame 시각으로 지연을 세지 않게).
- 콘텐츠 패널은 바꾸지 않았다 — [계획] ScriptCodeAssist 로 옮기기 (ADR-0219 결정 3).
- ADR-0219, docs/ide (P7-02 Done — 24/52), 17-SOURCE-MAP, adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고의 다음 순서). 패널 코드를 베끼면 같은 키 · 같은 동작이 두 벌이 된다.

**검증** (Windows MSVC, 2026-11-30)
- `unit_ide` 9 케이스 · 306 단언. 새 케이스 둘:
  - "ide language (ADR-0219)":
    - F12 → 의존 팩 lib 의 util.ts · 선언 줄.
    - Shift+F12 → 찾기 결과 (util.ts:3 · main.ts:6), 줄 누르기 → 그 자리.
    - hover (0.35 초 전 없음 → 뒤 "twice", 옮기면 닫힘).
    - Ctrl+Space 완성 (twice) · Esc · Enter 넣기. '(' 서명 (줄 위) · ')' 닫기.
    - F2 의존 팩 이름 거절 ("그 팩에서 바꾼다", 글 그대로).
    - F2 같은 팩 helper.ts 의 bump → step: 이 파일 2 곳 · 캐럿 같은 자리 · helper.ts 고친 문서 · 디스크 그대로 · 진단 오류 0 · Ctrl+Z 한 단계.
    - notes.md 에서 꺼짐 (메뉴도).
  - "설치 패키지는 읽기 전용": F2 거절, F12 로 연 bag.ts 읽기 전용 (치기 무시 · 고친 표시 없음), Ctrl+. "'twice' 로 바꾸기" 넣기.
- 고친 것: 처음에 진단 시험의 300 ms 가 깨졌다 (ScriptCodeAssist 의 시각이 앞 frame 것) → `setTime` 을 둘 다에.
- Debug · /WX 빌드 통과. CTest 108 개 중 실패 2 개 (`net_server_probe_smoke` · `studio_test_session`) 는 localhost UDP (앞 커밋들과 같다), 건너뜀 1 (`studio_gui_smoke`). `ide_*` CTest 6 개 통과.
- check_includes 878 파일 0 위반 · check_docs 392 파일 0 문제.

**남은 일**
- Studio 콘텐츠 패널을 ScriptCodeAssist 로 (같은 동작을 한 벌로).
- IDE-P4-07 프로젝트 안 검색 (Ctrl+Shift+F).
- 실제 창에서 목록 · 설명 자리 (QA_CHECKLIST 2).

## 2026-11-30 — IDE-P1-05 · P7-01: SandboxIDE 실시간 진단 — 월드 없이 프로젝트 파일에서 (ADR-0218)

**무엇을**
- `IdeScriptIndex` (ide/services): 검사기 입력 (`editor::ScriptWorkspace`) 을 프로젝트 파일에서 직접 만든다. 이름 · imports 모양은 콘텐츠
  로더 · Studio 와 같다.
  - 팩: 프로젝트의 pack.json (id · requires), 그리고 설치 패키지 `.sandbox/packages/<팩>` (탐색기에는 숨김 — 디스크에서 읽기만).
  - 파일: 팩의 scripts/**.ts 는 "scripts/…", 의존 팩 (이어지는 의존까지) 은 "@팩/…".
  - 글: 편집기 글, 열린 다른 문서의 저장 안 한 글, 그 밖은 디스크.
- IdeWorkspace 연결
  - 같은 `analyzeScript` 와 같은 ScriptAssist 지연 (입력 멈춤 300 ms · 늦은 결과 버림). 시각은 `setTime` (앱은 frame 마다).
  - 보이는 곳: 편집기 밑줄, 문제 패널 (진단 줄 "<경로>:<줄>:<칸>: …" + 코드 → 누르면 그 자리, 그 뒤에 저장 실패 줄), 상태 표시줄
    "오류 n · 경고 m" · "검사 중".
  - 실행 파일 끝 로그에 분석 · 진단 수.
- `ideSupport`: SandboxScript 만 semantic (진단). 완성 · 정의로는 IDE-P7-02.
- CTest `ide_headless_installed_package` (samples/stash — 설치 패키지 inventory 를 import). `ide_headless_project` 는 진단 오류 0 도 본다.
- ADR-0218, docs/ide (태스크 P1-05 · P7-01 Done — 23/52), 17-SOURCE-MAP.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고의 다음 순서 1).
- Studio 의 진단은 월드의 ContentDatabase 가 필요하다.
- 콘텐츠 로더는 다른 파일에 오류가 하나라도 있으면 DB 를 만들지 못한다 — 고치는 중인 프로젝트에서 진단이 사라진다.

**검증** (Windows MSVC, 2026-11-30)
- `unit_ide` 7 케이스 · 175 단언. 새 케이스 "ide diagnostics":
  - 팩 3 · scriptOf.
  - 의존 팩 import 오류 0.
  - 300 ms 전에는 분석하지 않는다 ("검사 중").
  - 모르는 이름 = 오류 · 밑줄 자리 · 문제 줄 "…main.ts:5:".
  - 문제 줄 누르기 = 캐럿 줄 4.
  - Ctrl+Z 뒤 오류 0.
  - 저장 안 한 의존 파일의 이름을 바꾸면 import 오류 (디스크는 그대로).
  - 팩 밖 파일은 진단 없음.
- 헤드리스 실행 — 진단 오류 0:
  - samples/mana_regen: mana.ts · hud.ts · newborn.ts.
  - samples/stash: bonus.ts. 처음에는 오류 1 (설치 패키지를 몰랐다) → 설치 패키지를 읽게 고친 뒤 0.
- Debug · /WX 빌드.
- CTest 106/108. 실패 2 개 (`net_server_probe_smoke` · `studio_test_session`) 는 localhost UDP — 앞 커밋들과 같다.
- check_includes 0 · check_docs 0.

**남은 일**
- IDE-P7-02: 완성 · hover · 서명 · 정의로 · 참조 · 이름 바꾸기 — 같은 작업 공간 위에서.
- 엔진 content/ 팩을 requires 로 부르는 프로젝트.
- 분석을 작업자 스레드로.

## 2026-11-30 — IDE-P0 · P2 · P3: SandboxIDE 독립 실행 파일 · IDE 서비스 · 기본 셸 (ADR-0217)

**무엇을**
- `SandboxIDE` (apps/ide): 명령줄 · 앱 루프 · 렌더러.
  - 명령줄: `--project` · `--open` · `--theme` · `--font` · `--size` · `--headless` · `--frames` · `--console` · `--log-level` · `--version` · `--help`.
    모르는 옵션은 종료 코드 2.
  - 앱 루프: 창 → 앱 셸 ImGui 입력 → IdeWorkspace → 과도기 렌더 → IME · 제목. 최소화 중에는 그리지 않는다.
  - 렌더러: 바탕 + UI 패스 — 월드 렌더러 없음.
  - 월드 · 서버 · 네트워크를 만들지 않는다.
- `SandboxIdeServices` (ide/services): 파일 형식 · 지원 수준 (의미 분석이 없는 형식을 지원이라 하지 않는다), 프로젝트 (폴더 트리 · '..' ·
  절대 경로 · 심볼릭 링크 거절), 문서 (DocumentService — 원자적 저장 · JSON 검사 · 바깥 변경 거절 · 이진 · 16 MB 넘는 파일 거절).
- `SandboxIdeGui` (ide/gui)
  - 패널: 목록 패널 (탐색기 · 출력 · 문제), 편집기 패널 (탭 + 공용 CodeEditor — 구문 색 · 접기 · 찾기 · IME), 상태 표시줄.
  - 작업 공간: 공용 DockWorkspace — 메뉴 바 5 개 (빌드는 [계획] 항목이 꺼진 채), 기본 배치, 테마 3 종.
  - 단축키: Ctrl+S · Ctrl+Shift+S · Ctrl+W · Ctrl+Tab · Ctrl+Q.
  - 저장 실패는 문제 패널에 그 파일 줄로 보이고, 누르면 그 파일을 연다.
- 공용 DockWorkspace 에 `focusPane` 을 더했다 (파일을 열면 키 · 글자가 편집기 패널로).
- 경계
  - check_includes 의 ide 모듈: services 는 Editor Services 까지, gui 는 + 공용 컨트롤 · uihost · GraphicsUI.
  - sbx_forbid_link: SandboxIDE 는 Network · Editor · StudioGui 를 링크하지 않는다. 서버는 IDE 라이브러리를 링크하지 않는다.
- 문서
  - docs/ide 13 문서: 현황 · 로드맵 · 태스크 등록부 (52 — Done 21 · Partial 4 · Blocked 1 · Todo 26) · 구조 (조사 결과) · 의존 계약 ·
    기능 표 · 업스트림 · IPC 초안 · 이전 안내 · 시험 계획 · QA · 성능 · 단계.
  - 함께 고친 문서: AGENTS 4장 · 15-BUILD · 17-SOURCE-MAP · docs/README · graphics-ui-refactor/ROADMAP.

**왜** — 사용자 요청 ("Sandbox 독립 IDE 개발 및 애플리케이션 아키텍처 분리" — IDE-P0 분석, P1 · P2 구현, 가능하면 P3 기본 셸).

**검증** (Windows MSVC, 2026-11-30)
- `unit_ide` 6 케이스 · 129 단언.
  - 서비스: 형식 · 프로젝트 · 경로 · 저장 · 바깥 변경 · JSON 검사.
  - 헤드리스 작업 공간: 프로젝트 없이 시작 · 메뉴 · 도킹 자리 · 탐색기 누르기로 열기 · 한글 치기 · 고친 표시 · Ctrl+S · 모두 저장 ·
    고친 채 닫기 거절 · Ctrl+Q · 문제 패널 · 고친 문서가 있으면 다른 프로젝트를 열지 않는다.
- CTest `ide_version` · `ide_rejects_unknown_option` · `ide_headless_no_project` · `ide_headless_project` (samples/mana_regen + mana.ts —
  제목 "SandboxIDE — mana_regen — mana.ts") · `ide_headless_missing_project` (종료 코드 1).
- Debug · /WX 빌드. 전체 CTest 106/107 — 실패 `studio_test_session` 은 localhost UDP (앞 커밋들과 같다, IDE 와 무관).
- check_includes 0 · check_docs 0.
- 실제 OS 창 · GPU 실행은 하지 않았다 (사용자 화면) — docs/ide/QA_CHECKLIST.

**남은 일** — IDE-P7 (진단 · 완성 — 프로젝트 파일에서 작업 공간), P4 파일 조작 · 맥락 메뉴, P3 시작 화면 · 레이아웃 저장 · 툴바, P8 빌드 · 실행,
실제 창 확인, ImGui 제거 (GUI-UP-01).

## 2026-11-30 — IDE-P1: 공용 앱 셸 · 공용 GraphicsUI 컨트롤 라이브러리 분리 (ADR-0217)

**무엇을**
- `SandboxAppShell` (새 폴더 apps/shell): 클라이언트의 ImGuiLayer · FontFallback · GraphicsUiImGuiBridge 를 git mv 로 옮겼다
  (namespace sbx::appshell). apps/client/ui 의 옛 헤더 3 개는 이름만 넘긴다 (`using namespace appshell`) — 클라이언트 · 시험 코드는 그대로.
- `SandboxGuiKit` (CMake 만 — 파일은 editor/gui 그대로): DockWorkspace · CodeEditor · CodeBuffer · SyntaxHighlighter · TextField · PanelKit.
  SandboxStudioGui 가 PUBLIC 으로 잇는다.
- 옵션 `SBX_BUILD_IDE` (실행 파일은 다음 커밋). 경계 (sbx_forbid_link): GuiKit 은 Network · Render · Editor · Studio 화면 · ImGui 를 모른다.
  AppShell 은 Core · Network · Editor · Editor Services · Studio 화면 · GuiKit 을 모른다. 서버는 둘 다 링크하지 않는다.
- ADR-0217 (SandboxIDE 독립 실행 파일 — ADR-0089 결정 1 을 IDE 에 대해서만 바꾼다), docs/ide/README (입구), 17-SOURCE-MAP.

**왜** — 사용자 요청 ("Sandbox 독립 IDE 개발" — IDE-P1 공통 서비스 분리). IDE 가 apps/client 소스를 컴파일하지 않게.

**검증** (Windows MSVC)
- Debug · /WX 빌드.
- CTest 99/101. 실패 2 개는 앞 커밋들과 같은 localhost UDP 접속 실패다 (`net_server_probe_smoke` · `studio_test_session`).
- 기존 1100여 케이스는 그대로 통과 (클라이언트 · 시험은 옛 이름으로).
- check_includes 0 위반.

**남은 일** — IDE-P2 · P3 (SandboxIDE 실행 파일 · IDE 서비스 · IDE 셸), docs/ide 문서 묶음.

## 2026-11-30 — 레거시 정리 LC-04: 통계 패널의 ImGui 데모 창 제거 (ADR-0216)

**무엇을** — 통계 패널 (개발자 창) 의 "ImGui 데모" 체크 · `ImGui::ShowDemoWindow` · `PanelState::demo` 를 지웠다.

**왜** — 사용자 요청 (레거시 정리). 제품 · 시험 어디에서도 쓰지 않는 위젯 둘러보기 창이다.

**검증** (Windows MSVC) — Debug · /WX 빌드. CTest 99/101 — 실패 2 개 (`net_server_probe_smoke` · `studio_test_session`) 는 LC-02 · 03 과 같은
localhost UDP 접속 실패다 (이 변경은 네트워크 · 서버를 건드리지 않는다).

**남은 일** — 레거시 정리 이번 묶음 (LC-01 ~ 04) 끝. LC-05 · 06 · 07 · 09 [계획], LC-08 BLOCKED.

## 2026-11-30 — 레거시 정리 LC-03: 시험 훅 옵션 SBX_ENABLE_TEST_HOOKS (ADR-0216)

**무엇을**
- CMake 옵션 `SBX_ENABLE_TEST_HOOKS` (기본 = `SBX_BUILD_TESTS`) 과 INTERFACE 타깃 `sbx_test_hooks` (`SBX_TEST_HOOKS=1|0`) 을 더했다.
  링크하는 곳: SandboxCrash (PUBLIC) · SandboxClient · SandboxServer · SandboxTests.
- `#if SBX_TEST_HOOKS` 로 감싼 것: 클라이언트 `--crash-test` · `--abort-after-autosaves` (해석 · 도움말 · `std::_Exit(3)`), 서버 `--crash-test`,
  `crash::crashForTest` (선언 · Win · POSIX).
- CTest: `crash_report_*` · `studio_recovery` 는 켜진 구성에만 등록한다. 꺼진 구성은 `server_rejects_crash_test` ·
  `client_rejects_crash_test` (WILL_FAIL) 로 옵션이 없는지 본다.
- 배포 묶음: `BUILD.txt` 에 `test hooks on|off` 를 적고, 켜진 구성이면 경고를 낸다.
- 시험: 옵션 해석 (클라이언트 · 서버 — 구성마다 다른 기대).
- 문서: 15-BUILD (옵션 표 · 옵션 설명), 13-TESTING, 조사 보고서 (LC-03 ✅).

**왜** — 사용자 요청 ("제품 배포 빌드에는 강제 충돌 · 자동 저장 후 강제 종료 옵션이 포함되지 않아야").

**검증** (Windows MSVC, 2026-11-30)
- 켜진 구성 (기본): Debug · /WX 빌드. 새 시험 4 케이스 · 36 단언. CTest: `crash_report_server` · `crash_report_client` · `studio_recovery`
  통과.
  - 전체 실행은 99/101: `unit_project` 는 병렬에서만 실패하고 혼자 다시 돌리면 통과했다. `studio_test_session` 은 LC-02 와 같은
    localhost 접속 실패다.
- 꺼진 구성 (`build/hooks-off`, `-D SBX_ENABLE_TEST_HOOKS=OFF`, Debug): 서버 `--crash-test` · 클라이언트 `--crash-test` ·
  `--abort-after-autosaves` 모두 종료 코드 2 (모르는 옵션) · 도움말에 없음. CTest `*_rejects_crash_test` · `unit_server` · `unit_client` 통과.
- Linux · macOS 는 보류 (사용자 지시).

**남은 일** — LC-04 (ImGui 데모 창), LC-09 (CI 의 배포 묶음을 꺼진 구성에서 — [계획]).

## 2026-11-30 — 레거시 정리 LC-02: Phase 6 디버그 입력 액션 제거 · 옛 바인딩 이전 (ADR-0216)

**무엇을**
- 지운 것: 기본 바인딩의 `debug.*` 6 개 (F2 · F3 · F4 · Ctrl+C · Ctrl+V · Backspace) 와 `handleDebugActions` 의 시험 동작 (글자 입력 · 캡처 ·
  커서 · 클립보드 토글). 함께 `m_text` · `typedText` · `eraseLastCodepoint` · `cursorName` 도 지웠다.
- 남긴 것: `app.quit` (`handleAppActions`).
- 진단 제목의 `글자[F2 …]` · `캡처[F3 …]` 는 "글자 입력" · "캡처" 로 바꿨다. 누가 켰든 지금 상태만 보인다.
- **`debug.escape` 는 시험용이 아니었다.** 선택 해제 · 편집기 취소 · 쥔 행동 놓기가 읽는다. 조사의 낱말 훑기가 놓쳤고 /WX 컴파일이 잡았다.
  지우지 않고 `app.cancel` (Esc) 로 이름만 바꿨다.
- `migrateLegacyBindings` (main 이 사용자 `input.json` · `--input` 을 합친 뒤 부른다): 6 개 이름을 빼고, 사용자가 다시 묶은
  `debug.escape` 는 `app.cancel` 로 옮긴다.
- 문서: 조사 보고서 (3번 항목 · LC-02 ✅), ADR-0216 보충 줄, qa/MANUAL-QA (Phase 6 · 7A · 7B 는 이력 표시), 17-SOURCE-MAP.

**왜** — 사용자 요청 (레거시 시험 코드 정리). 사용자가 Ctrl+C 를 누르면 시험 글자가 클립보드를 덮었다.

**검증** (Windows MSVC, 2026-11-30)
- 시험 3 케이스 · 42 단언: F2 · F3 · F4 · Ctrl+C/V · Esc · Backspace 가 창 상태 · 클립보드를 바꾸지 않는다, 진단 제목, 이전 (뺀 이름 · Esc 바인딩
  옮김 · 다른 덮어쓰기 그대로), 기본 바인딩 (debug.* 없음 · app.cancel 있음).
- Debug · /WX 빌드.
- CTest 99/101. 실패 2 개 (`net_server_probe_smoke` · `studio_test_session`) 는 localhost UDP 접속 실패다
  ("접속 실패: 127.0.0.1 (응답 없음)" · "서버에 player-1 가 들어오지 않았다"). `net_server_probe_smoke` 는 이번에 다시 빌드되지 않은
  SandboxServer · sbx_net_probe (13:02) 만 쓴다. 같은 실행 파일이 LC-01 실행 (101/101) 에서는 통과했다 → 이 기계의 네트워크 상태 (방화벽 공용
  프로필) 로 본다. 다음 실행에서 다시 본다.

**남은 일** — LC-03 (시험 훅 옵션) · LC-04 (ImGui 데모 창).

## 2026-11-30 — 레거시 정리 LC-01: 데모 삼각형 · 색 도는 바탕 제거 (ADR-0216)

**무엇을** — `ClientRenderer` 의 `TriangleDemo` (GPU 자원 5 개) 와 `hsv` 바탕을 지웠다. 월드가 없는 frame 은 고정 바탕색
(`kMenuClear` — 창 클래스 바탕과 같은 RGB 32,34,38) 으로 지우고 UI 만 그린다. 주석 (FrameRenderer · Win32Window) 과 06-RENDERING ·
qa/STUDIO-UX-AUDIT 10번을 고쳤다.

**왜** — 사용자 요청 (레거시 시험 코드 정리). Phase 7B 의 검증 장치가 홈 · 메뉴 화면 뒤에서 frame 마다 그렸다.

**검증** (Windows MSVC) — Debug · /WX (ci-werror) 빌드, 전체 CTest 101/101 (project_doctor 제외, 렌더 시험 포함). 실제 창의 시작 화면 ·
Debug Layer 는 보류 (창을 띄우지 않는다 — `SandboxClient.exe --rhi-debug --frames 120`).

**남은 일** — LC-02 ~ LC-04.

## 2026-11-30 — 레거시 시험 코드 전수 조사 (ADR-0216)

**무엇을** — 제품 실행 경로에 남은 데모 · 시험 훅을 참조 기준으로 조사했다 ([audit/LEGACY-TEST-CODE](docs/audit/LEGACY-TEST-CODE.md)).
24 항목을 REMOVE · TEST_ONLY · REPLACE · KEEP · BLOCKED 로 나눴고, 정리 작업은 LC-01 ~ LC-09 다. 결정은 ADR-0216 이다
(데모 삼각형 · `debug.*` 입력 액션 제거, 옛 바인딩 이전, `SBX_ENABLE_TEST_HOOKS`).
GraphicsUI 로드맵에는 연계 작업으로만 적었다 (태스크 81 에 넣지 않는다).

**왜** — 사용자 요청 ("레거시 테스트 코드 전수 조사 및 제품 코드 정리").

**검증** — check_docs (0 problem). 코드는 바꾸지 않았다 (LC-01 부터 다음 커밋들).

**남은 일** — LC-01 ~ LC-04 (이번 묶음), LC-05 · 06 · 07 · 09 [계획], LC-08 BLOCKED (UI-R1-10).

## 2026-11-30 — GraphicsUI 통합 UI-R2-04 일부: 작업 공간 메뉴 바 — GraphicsUI OverlayManager (ADR-0215)

**무엇을**

- `DockWorkspace::setMenuBar` — 창 맨 위 28 단위 띠 (칸 폭 80 — MenuMetrics 와 같다), 도킹은 그 아래 (배치 결과를 띠 높이만큼 옮긴다), 펼친 메뉴는
  GraphicsUI `OverlayManager` (배치 · 입력 · 테마 색 그리기 → overlay). 입력 차례: 메뉴가 먼저 (띠 누르기 · 열린 채 옮기기 · F10 · 열린 동안 포인터 ·
  키 · 글자 · 휠, 바깥 누르기 = 닫기만, 포커스 잃음 = 닫기), `wantsPointer` · `wantsKeyboard`, `takeMenuCommand` · `menuOpen` · `openMenu` ·
  `menuTitleBounds` · `menuLayers` · `paneTitle`.
- `StudioWorkspace::refreshMenu` (refreshShown 이 frame 마다) — ImGui 셸 메뉴와 같은 갈래 · 명령: 파일 · 편집 · 보기 (패널 하위 메뉴 · 배치 프리셋 ·
  격자 · 월드 맞춤 · 테마) · 실행 · 프로젝트 · 도움말. 이름 · 켜짐은 앱의 CommandService, 단축키는 글로만. takeIntent — 명령 = RunCommand, 패널 = 그
  탭, 프리셋 = applyPreset.
- ADR-0215, 문서: TASK_REGISTRY (R2-04 비고) · UI-R2 · FEATURE_MATRIX · UPSTREAM_REQUIREMENTS (GUI-UP-03) · CURRENT_STATUS · 17-SOURCE-MAP ·
  adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고에서 제안한 OverlayManager 메뉴 바). GraphicsUI 1e071e6 (ADR-0214) 로 GUI-UP-03 이 풀렸다.

**검증** (Windows MSVC, 2026-11-30)

- `unit_client` "workspace menu bar (ADR-0215)" — 111 단언: 명령 표로 만든 6 메뉴 (빈 메뉴 꺼짐 · 꺼진 명령 · 단축키 글 · keyHint), 도킹이 띠 아래 ·
  wantsPointer, 프로젝트 펼치기 · overlay, 꺼진 검사 그대로 · 빌드 = RunCommand studio.build, 같은 칸 닫기 · 옮겨 바꾸기, 보기 › 패널 › 콘텐츠 = 그 탭 ·
  체크, 배치 play, F10 (켜진 첫 메뉴) · → · Esc · Enter, when 이 참이 되면 켜짐, 바깥 누르기는 닫기만 (포커스 그대로).
- app (로컬 서버) — 앱의 명령 표로 6 메뉴 · 파일 › 월드 저장 · 프로젝트 › 빌드 · 도킹이 띠 아래. 앞선 1145 케이스 그대로.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외 — client_graphicsui_world_headless 포함), check_includes · check_docs.

**남은 일** — 툴바 (R2-04), 맥락 메뉴 · 툴팁 (R3-11), 콤보 (R3-03), 끌어다 놓기 (R3-10 · R6-03), 다중 선택 (R3-02).

## 2026-11-30 — GraphicsUI 통합: Core 를 1e071e6 으로 다시 가져오기 (ADR-0214)

**무엇을**

- `python tools/vendor_graphics_ui.py --ui D:/source/GraphicsUI --commit 1e071e6c00266c058bf26c893469533d34439feb` — external/graphics-ui 를
  fa1e371 → 1e071e6 (Core 소스 17 → 29 · 파일 76, 수정 없음). 업스트림 작업 트리의 커밋하지 않은 code_editor 수정은 들어오지 않았다 (git archive).
- 공개 헤더 diff 는 더하기뿐 — `DrawCommand` / `RenderCommand` 에 `DrawImage`. 과도기 ImDrawList 브리지에 그 갈래를 명시 (그리지 않는다 —
  resolver 없음).
- 새로 쓸 수 있는 것: OverlayManager (메뉴 · 맥락 메뉴 · 팝업 · 툴팁 — GUI-UP-03), DragDropManager (GUI-UP-05), CodeEditorModel · TextDocument ·
  구문 색 · LSP (GUI-UP-04), MultiSelectionModel (GUI-UP-09), PropertyGridModel, Splitter · Tab, NodeGraphModel (GUI-UP-06), VirtualCanvas,
  ApplicationHost.
- 작업 상태: R3-01 · R3-10 · R3-11 Blocked → Planned (Blocked 18 → 15). SDK 렌더러 (GUI-UP-01 · 02 의 렌더러 쪽) 는 GraphicsSDK 고정이 달라
  (9ae01bb7 ≠ 95967d2e) 가져오지 않는다 — Sandbox SDK 로 빌드되는지 조사가 R1-10 의 다음.
- ADR-0214 (ADR-0174 상태 줄에 고정 커밋 이동 표시), 문서: external/README · DEPENDENCY_CONTRACT · UPSTREAM_REQUIREMENTS (GUI-UP-01 ~ 09 상태) ·
  TASK_REGISTRY · CURRENT_STATUS · ARCHITECTURE · graphics-ui-refactor/README · adr/README.

**왜** — 사용자 요청 ("Graphics UI 쪽에서 추가 기능한 부분 확인해서 다음 단계") · 다시 가져오기 확인 (2026-11-30). 남은 작업 대부분이
GUI-UP-03 · 05 에 막혀 있었고 업스트림에 그 기능이 들어왔다 — Sandbox 쪽 임시 구현 (나중에 버려질 일) 대신.

**검증** (Windows MSVC, 2026-11-30)

- Debug · /WX (ci-werror) 빌드, 전체 CTest 101 / 101 (client_graphicsui_home_headless · 골든 WorldHash 시험 포함 — GraphicsUI 는 시뮬레이션 밖),
  check_includes · check_docs.

**남은 일** — OverlayManager 로 메뉴 바 (R2-04) → 맥락 메뉴 · 툴팁 (R3-11) · 콤보 (R3-03) → DragDropManager (R3-10 · R6-03) · 다중 선택 (R3-02),
SDK 렌더러 조사 (R1-10).

## 2026-11-30 — GraphicsUI 통합 UI-R5-04 ✅: 여러 파일 찾기 — Ctrl+Shift+F (ADR-0213)

**무엇을**

- `CodeEditor` — Shift 가 있는 Ctrl+F · H 는 소비자에게 (여러 파일).
- `ContentPanel` — Ctrl+Shift+F = 떠 있는 입력 칸 (처음 글 = 고른 한 줄 · 캐럿의 이름) → 색인 물음 `Search`, `setSearchResults` (참조 목록과 같은
  자리 · 머리 "찾기 'x' — n 곳 · 파일 m 개" · 누르면 navigateTo), 머리 줄을 `m_refsHeader` 로.
- `runGuiScriptAnalysis` — Search: scriptWorkspace (drafts) 의 파일마다 (ASCII 대소문자 무시) · 처음 500 곳 · 줄 · 미리보기.
- 같이: 색인 물음 집합 초기화 `ScriptNavRequest{kind, id, text, offset}` 가 칸 하나를 빼먹었다 — GCC -Wmissing-field-initializers (CI -Werror)
  를 피하려 채웠다.
- ADR-0213, 문서: TASK_REGISTRY (R5-04 Done — 40 / 81) · UI-R5 · FEATURE_MATRIX · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고에서 제안한 여러 파일 찾기, R5-04 의 마지막 칸).

**검증** (Windows MSVC, 2026-11-30)

- `unit_client` "content panel (ADR-0213)" — 팩 두 파일: Ctrl+F 는 파일 안 줄, Ctrl+Shift+F 처음 글 "twice", 4 곳 · 파일 2, "TWICE" 도 4, util 결과를
  누르면 rpg.util {0, 16} (작은 문제 칸이라 처음엔 줄이 보이지 않았다 — 시험이 휠로 내린다), util 을 고친 채 tick 에서 "again" → drafts 의 util 2 줄,
  없음 안내.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — R5-02 포맷 (포맷터 없음), R5-05 실기 IME · 대용량 (QA Q-06), 여러 파일 바꾸기 · 정규식 ([계획]).

## 2026-11-30 — GraphicsUI 통합 UI-R5-03 ✅: 디버거 패널의 손 중단점 · logpoint 줄 (ADR-0212)

**무엇을**

- `DebuggerPanel` — 팩 · 파일 · 줄 · logpoint 글 칸 + [놓기] (Enter), 줄이 양수 · 팩 · 파일이 있어야 켜짐, 서비스 `setBreakpoint` (같은 줄은
  글만 · 재생 중이면 멈출 때). 목록의 중단점을 고르면 네 칸이 그것으로.
- ADR-0212, 문서: TASK_REGISTRY (R5-03 Done — 39 / 81) · UI-R5 · FEATURE_MATRIX · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고에서 제안한 손 중단점 · logpoint, R5-03 의 마지막 칸).

**검증** (Windows MSVC, 2026-11-30)

- `unit_client` "debugger panel (ADR-0212)" — 실제 기록: 줄 "x" 면 꺼짐, 칸 + Enter 로 5 줄 logpoint, 코드 없는 6 줄 (열면 "그 줄에 코드 없음"),
  5 줄을 고르면 칸이 채워지고 글을 고쳐 놓으면 같은 줄 (수 2 그대로), logpoint 는 멈추지 않고 끝 (call 8) · "logpoint 글" 에 b= 줄. (처음엔
  doctest 의 `REQUIRE(a || b)` 가 컴파일되지 않아 고쳤다.)
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — R5-02 포맷 (포맷터 없음), R5-04 다중 파일 찾기, R5-05 실기 IME · 대용량 (QA Q-06).

## 2026-11-30 — GraphicsUI 통합 UI-R5-03 일부: 작업 공간 "디버거" 패널 · 편집기 줄 번호 칸 중단점 (ADR-0211)

**무엇을**

- `editor/gui/DebuggerPanel` (작업 공간 id 20 "디버거" — 출력 그룹의 알림 뒤) — 앱이 빌려 준 `ScriptDebugService` (ImGui 창과 같은 것):
  기록 ‹ › · 열기 · 다시 찾기, 틱 칸 · 시작 · 계속 · 한 줄 · 들어가기 · 나가기 · 그만 · 처음부터 · 편집기에서 보기 (상태마다), 가상 목록 (멈춘
  자리 · 호출 스택 · 지역 · 감시 · 중단점 · logpoint 글 · 결과), 감시 칸 · 더하기 · 빼기 (Delete), 보이는 동안 service.update().
- `CodeEditor::setBreakpointToggle` (줄 번호 칸 왼쪽 끝 16 px) · `breakpoints()` · `currentLine()`.
- `ContentPanel::setDebugger` (있을 때만 줄 번호 칸 왼쪽 끝 = toggleBreakpoint, layout 마다 breakpointLines · pausedAt 칠하기) ·
  `showScriptLine` (종류도 스크립트로 · drafts). 작업 공간이 디버거의 [편집기에서 보기] 를 showScriptLine + 콘텐츠 탭으로 잇는다.
- 앱 — 작업 공간을 만들 때 두 패널에 `m_scriptDebug` 를 빌려 준다.
- ADR-0211, 문서: TASK_REGISTRY (R5-03 Planned → Partial — Partial 15) · UI-R5 · FEATURE_MATRIX · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고에서 제안한 디버거).

**검증** (Windows MSVC, 2026-11-30)

- `unit_client` "debugger panel (ADR-0211)" (새 파일 test_gui_debugger.cpp — 서비스 시험과 같은 방법의 실제 기록): 86 단언 — 디버거 없음, 기록
  찾기, 열기 전 중단점, 감시 Enter, 열기 "rec1 · call 8 · 준비", 시작 → "중단점 scripts/regen.ts:5", gain 프레임에선 m.ticks 실패 → onTick 을
  누르면 "m.ticks = 1", 편집기에서 보기 콜백, 계속 → 안쪽 프레임, 중단점 빼기 → 끝 · 해시 일치, 처음부터, Delete 감시, 틱 칸 오류.
- `unit_client` "content panel (ADR-0211)" — 디버거 탭 자리, showScriptLine (종류 바꿔 그 줄 · 같은 항목 캐럿 · 다른 스크립트), 줄 번호 칸 왼쪽
  끝 중단점 놓기 · 지우기 · 칠하기, 디버거를 빼면 줄 고르기. 작업 공간 탭 수 시험 19 → 20.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — logpoint 글 · 손 중단점 입력 (R5-03), 다중 파일 찾기 (R5-04), 실기 IME (R5-05).

## 2026-11-30 — GraphicsUI 통합 UI-R5-01 ✅: 코드 편집 컨트롤의 접기 — 들여쓰기 기준 · 행 (ADR-0210)

**무엇을**

- `CodeEditor` 접기 — `foldable` · `foldEnd` (들여쓰기 — 닫는 줄 · 끝 빈 줄은 보인다), `foldAt` (가장 안쪽 · 이미 접혔으면 바깥) · `unfoldAt` ·
  `unfoldAll` · `folded` · `foldedLines`, 행 `rowCount` · `rowOf` · `lineAtRow` (접힘이 없으면 줄 = 행).
- 화면 계산을 모두 행으로 — 스크롤 · 캐럿 · 위아래 · PgUp/PgDn · 누르기 · hover · 그리기 (줄 · 줄 번호) · 떠 있는 목록 · 설명 · 입력 칸 자리.
- 줄 번호 칸 오른쪽 끝 ▾ / ▸ (누르면 바꾼다), Ctrl+Shift+[ · ], 접힌 줄 뒤 "⋯", 접을 때 숨은 캐럿은 접은 줄 끝으로, 캐럿이 숨은 줄로 가면 편다
  (revealCaret), 편집 뒤 접은 줄을 변경 기록으로 옮기고 더는 접을 수 없으면 편다.
- ADR-0210, 문서: TASK_REGISTRY (R5-01 Done — 38 / 81) · UI-R5 · FEATURE_MATRIX · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 단계 진행" — 지난 보고에서 제안한 접기, R5-01 의 마지막 칸).

**검증** (Windows MSVC, 2026-11-30)

- `unit_client` "code editor fold (ADR-0210)" — 64 단언: 범위, 행 대응 · 그린 줄 셋, ▾ / ▸ 누르기, Ctrl+Shift+[ 안쪽 → 바깥 · 숨은 캐럿 {2, 12},
  Ctrl+Shift+] (안쪽은 그대로), 위아래 건너뛰기, 위 줄 Enter 로 접은 줄 2 → 3 · Ctrl+Z 로 2, 캐럿이 들어가면 펴기, 안쪽 줄을 지우면 펴기, 5 만 줄
  블록 접기 (행 · 그린 줄 셋 · Ctrl+End).
- 앞선 code · content · syntax 시험 44 케이스 그대로 (리팩터 뒤). `sbx_bench --only gui.code_editor` (RelWithDebInfo): 10 만 줄 frame 0.034 ·
  치기 0.037 · 구문 색 치기 0.033 ms — 전과 같다.
- Debug · /WX (ci-werror) 빌드 (처음엔 목록 그리기의 이름 가림 C4456 — 고쳤다), 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — R5-03 디버거, R5-04 다중 파일 찾기, R5-05 실기 IME · 대용량 (QA Q-06).

## 2026-11-30 — GraphicsUI 통합 UI-R5-04 일부: 코드 편집 컨트롤의 찾기 · 바꾸기 (ADR-0209)

**무엇을**

- `CodeBuffer::findAll` (줄마다 겹치지 않게 · 대소문자 무시는 ASCII · 상한) · `replaceRanges` (걸친 줄 구역 하나 = 한 되돌리기 단계).
- `CodeEditor` 찾기 줄 — Ctrl+F · Ctrl+H (고른 한 줄 글이 찾을 말), 증분 고르기, Enter / Shift+Enter · ↑↓ · F3 / Shift+F3 (끝에서 돌기), 바꾸기 칸의
  Enter = 하나 바꾸고 다음, Ctrl+Enter = 모두 ("n 곳을 바꿨다"), Tab · Alt+C · Esc · 줄 밖 누르기, 일치 칠하기 · "n / m" · "Aa", 일치 캐시.
- ADR-0209, 문서: TASK_REGISTRY (R5-04 Planned → Partial — Partial 15) · UI-R5 · FEATURE_MATRIX · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("진행해줘" — 지난 보고에서 제안한 찾기 · 바꾸기). 파일 안 찾기 · 바꾸기는 컨트롤 혼자 할 수 있다 (앱 · 언어 서비스 없이).

**검증** (Windows MSVC, 2026-11-30)

- `unit_client` "code buffer find (ADR-0209)" — 대소문자 · "aaa" 의 "aa" 하나 · 줄바꿈 말 · 빈 말 · 상한 · 모두 바꾸기 한 단계 · 캐럿 · 되돌리기 ·
  10 만 줄에서 11 개.
- `unit_client` "code editor find (ADR-0209)" — 증분 · 다음 · 이전 · 돌기 · Alt+C · Backspace · Esc 뒤 고른 것 · F3 · 닫힌 뒤 키는 문서로,
  Ctrl+H 고른 글 · 하나 바꾸고 다음 · Ctrl+Enter 모두 (대소문자 지킴) · 한 단계 · Tab · 줄 밖 누르기 · 되돌리기 둘, 보기만은 찾기만.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — 다중 파일 찾기 (팩 스크립트 · drafts), 정규식 · 낱말 단위 (R5-04), 접기 (R5-01), 디버거 (R5-03).

## 2026-11-30 — GraphicsUI 통합 UI-R5-02 일부: 작업 공간 스크립트 drafts · F2 이름 바꾸기 (ADR-0208)

**무엇을**

- `CodeEditor::openInput` — 떠 있는 한 줄 입력 칸 (처음 글 모두 골라짐 · 확정 글자는 칸으로 · Backspace · Enter = done(글) · Esc · 바깥 누르기 ·
  다시 열기 = done(nullopt), 다른 키는 먹는다), `inputRect`.
- `ContentPanel` — drafts (`ScriptDrafts`): 항목 · 종류 · 정의로 옮기면 남기고, 다시 불러오면 그 글 (목록 ✎). F2 = 캐럿 둘레 이름으로 칸 →
  Rename 물음 → `applyRename` (이 파일 = 걸친 구역 하나를 한 단계로 · 캐럿은 새 이름 안 같은 자리, 다른 파일 = drafts, 문제 칸에 결과 줄).
  F12 의 "고친 것이 있으면 막기" 를 없앴다 (보관하고 간다).
- `runGuiScriptAnalysis` — Rename (ImGui 와 같은 renameSymbol), 모든 scriptWorkspace 에 drafts.
- ADR-0208 (ADR-0207 결정 3 일부 Superseded 표시), 문서: TASK_REGISTRY · UI-R5 · FEATURE_MATRIX · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고에서 제안한 F2 + drafts).

**검증** (Windows MSVC, 2026-11-30)

- `unit_client` "code editor input (ADR-0208)" — 골라진 글 바꾸기 · 이어 치기 · Backspace · 다른 키 · 문서 · 캐럿 그대로 · Enter · Esc · Ctrl+A ·
  바깥 누르기 (캐럿은 보통대로) · 다시 열기.
- `unit_client` "content panel (ADR-0208)" — 팩 두 파일: twice → doubled (이 파일 3 곳 · 캐럿 {3, 20} · Ctrl+Z 한 번에 원문 · Ctrl+Y), util 은
  drafts ✎ 의 글, drafts 를 쓴 진단 오류 없음, F12 → util 을 보관한 글 (고침) 로 · tick 은 보관, 버리기 뒤 보관 안 함, 이름 아닌 곳 안내 · Esc.
  "content panel (ADR-0207)" 은 "고친 채 F12 → 가고, 돌아오면 그 글" 로 바꿨다.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — 포맷 (언어 서비스에 포맷터 없음 — ImGui 에도 없음), 접기 (R5-01), 디버거 (R5-03), 찾기 · 바꾸기 (R5-04).

## 2026-11-29 — GraphicsUI 통합 UI-R5-02 일부: 작업 공간 스크립트 색인 — F12 · Shift+F12 · Ctrl+. (ADR-0207)

**무엇을**

- `scriptIdOfWorkspaceFile` (editor/services/ScriptAssist) — ImGui 콘텐츠 창의 숨은 idOfWorkspaceFile 을 옮겼다 (ImGui 창도 이것을).
  `ScriptAssist.hpp` 가 `script/lang/LanguageIndex.hpp` 를 같이 낸다.
- `ContentPanel` — F12 · Shift+F12 · Ctrl+. (편집기 KeyHook) → `scriptNavDue` → 앱 → `navigateTo` (이 항목 = 캐럿, 다른 스크립트 = 고친 것이
  없을 때 열고 그 자리 · 있으면 알림) · `setReferences` (문제 칸 "참조 'x' — n 곳" · "path:줄 미리보기" — 새 참조면 스크롤, 누르면 그 자리) ·
  `setQuickFixes` (떠 있는 목록 — ↑↓ · Enter/Tab · 누르기 · Esc) · `setNavMessage`.
- `runGuiScriptAnalysis` — ImGui 와 같은 findDefinition · findReferences · quickFixes (이 파일만).
- ADR-0207, 문서: TASK_REGISTRY (R5-02 비고) · UI-R5 · FEATURE_MATRIX · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고에서 제안한 정의로 가기). F2 이름 바꾸기는 새 이름 칸 · 다른 파일의 고친 글 보관 (drafts)
이 먼저라 [계획] 으로 남겼다.

**검증** (Windows MSVC, 2026-11-29)

- `unit_client` "content panel (ADR-0207)" — ContentLoader 로 읽은 팩 두 파일 (util 의 twice 를 tick 이 import): F12 같은 파일, Shift+F12
  참조 둘 · 미리보기 · 줄 누르기 (처음엔 60 px 문제 칸 밖이라 못 눌렀다 → 새 참조면 스크롤하게 고쳤다), F12 다른 스크립트 (rpg.util 을 그 자리로),
  고친 것이 있으면 알림, Ctrl+. "twcie" → "twice" 수정 · Enter, 없는 자리는 안내.
- ImGui 쪽 script assist · navigation 시험 그대로 (54 케이스 — 관련 묶음). Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외),
  check_includes · check_docs.

**남은 일** — F2 이름 바꾸기 · 포맷 (R5-02), 접기 (R5-01), 디버거 (R5-03), 찾기 · 바꾸기 (R5-04).

## 2026-11-29 — GraphicsUI 통합 UI-R5-02 일부: 작업 공간 스크립트 hover · 서명 안내 (ADR-0206)

**무엇을**

- `CodeEditor` — `CodeTip` (위/아래 · 색 갈래 줄 · 최대 480 폭 낱말 감기 · 자리가 모자라면 반대쪽), `hoverPos()` (글 위일 때만, 포인터가 떠나면
  없음), `tipRect()`.
- `ContentPanel` — hover: 같은 자리 0.35 초 → 진단 (markAt) + 기억한 hover, 없으면 `scriptHoverDue` 로 묻고 `setScriptHover` (storeHover).
  서명: 확정 글자 묶음의 마지막이 '(' 이고 앞이 이름이면 그 이름의 hover 를 그 줄 위에 (캐럿에 ')' 를 넣은 글로 묻는다), ')' · Esc · 다른 줄 ·
  '(' 앞 · 포커스 잃음 · 답 없음이면 닫는다. '.' · '(' · ')' 판단을 묶음의 마지막 글자로 (호스트가 연속 글자를 한 묶음으로 준다).
- `runGuiScriptAnalysis` 가 hover 물음도 (작업 공간이 없어도 nullopt 로 답).
- ADR-0206, 문서: TASK_REGISTRY (R5-02 비고) · UI-R5 · FEATURE_MATRIX · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고에서 제안한 서명 · hover). 서명 도움 API 가 없어 hover 제목을 '(' 에 보인다.

**검증** (Windows MSVC, 2026-11-29)

- `unit_client` "code editor tip (ADR-0206)" — hoverPos 규칙 (글 위 · 줄 끝 너머 · 줄 번호 칸 · 문서 끝 아래), 감기 · 최대 폭, 위 / 아래 바꿈.
- `unit_client` "content panel (ADR-0206)" — ContentLoader 로 읽은 팩 · 실제 언어 서비스: counter 위 0.35 초 뒤 "const counter: number" · 옮기면
  닫힘, "ctx.read(" 서명 (그 줄 위) · 인자 치는 동안 그대로 · ')' · Esc · 다른 줄이면 닫힘 · " + (" 는 없음. 처음엔 닫히지 않은 호출이라 hover
  가 없어 실패 → ')' 를 넣은 글로 묻게 고쳤다.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — 정의로 가기 · 포맷 (R5-02), 접기 (R5-01), 디버거 (R5-03), 찾기 · 바꾸기 (R5-04).

## 2026-11-29 — GraphicsUI 통합 UI-R5-02 일부: 작업 공간 스크립트 완성 — 편집기 안의 떠 있는 목록 (ADR-0205)

**무엇을**

- `CodeEditor` — `CodePopup` (붙는 자리 · 이름 · 서명 · 고른 줄) 을 글자 아래 (칸 끝이면 위) 에 그린다 (8 줄 · 고른 것이 보이게 · 서명은 남은
  폭으로 자름), `setPopupHandlers` (열린 동안 키가 먼저 · 줄 누르기), `replace` (바깥 편집 — 한 단계 · Changed), `lastTyped`.
- `ContentPanel` — ScriptAssist 완성 세션: '.' (lastTyped) · Ctrl+Space (KeyHook) → `scriptCompletionDue` → 앱 → `openScriptCompletion`,
  글 · 커서로 다시 거르기 (짧아지면 다시 묻기), ↑↓ · Enter/Tab · 누르기 = 넣기 (`acceptCompletion` → `replace`), Esc · 포커스 잃음 · 다른 글 =
  닫기. 편집기 자리 ↔ 글 바이트 (`offsetOf` · `markPos`).
- `runGuiScriptAnalysis` 가 완성 요청도 (같은 scriptWorkspace).
- ADR-0205, 문서: TASK_REGISTRY (R5-02 비고) · UI-R5 · FEATURE_MATRIX · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("진행해줘" — 지난 보고에서 제안한 완성). GraphicsUI 팝업 (GUI-UP-03) 을 기다리지 않고 편집기 안에서 그린다.

**검증** (Windows MSVC, 2026-11-29)

- `unit_client` "code editor popup (ADR-0205)" — 자리 (글자 아래 · 칸 끝이면 위), 열린 동안 ↑↓ · Enter 는 목록, 글자는 편집기, 줄 누르기 ·
  고른 것이 보이게 (11 → 4 ~ 11), 바깥 편집 한 단계 · lastTyped.
- `unit_client` "content panel (ADR-0205)" — ContentLoader 로 읽은 팩 · FakeHost · 실제 언어 서비스: "ctx." → read · write, "re" 거르기, ↓↑ ·
  Enter 넣기 = 보낼 글, Ctrl+Space "cou" → 줄 누르기 "counter", Esc 는 목록만, "(" 면 닫힘.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — 서명 도움 · hover (같은 떠 있는 칸), 정의로 가기 · 포맷 (R5-02), 접기 (R5-01).

## 2026-11-29 — GraphicsUI 통합 UI-R5-02 일부: 작업 공간 스크립트 편집의 실시간 진단 (ADR-0204)

**무엇을**

- `ContentPanel` — `ScriptAssist` 하나 (편집기가 고치면 edited, 다른 글 · 다른 항목이면 reset), `scriptAnalysisDue(now)` →
  `ScriptAnalysisRequest` (편집 번호 · id · 글), `setScriptMarks` (번호가 다르면 버림). 진단 → 편집기 밑줄 (`markPos` — CRLF 의 CR 은 줄 끝),
  문제 칸 끝에 "실시간 진단" 머리 · 진단 첫 줄 (오류색 · 경고색), 진단 줄을 누르면 그 자리로 캐럿 · 포커스. `CodeEditor::marks()`.
- `runGuiScriptAnalysis` (apps/client/ui/GuiContentModel) — ImGui 편집기와 같은 scriptWorkspace · analyzeScript. Application 이 콘텐츠
  패널이 보이는 frame 마다 (appSeconds).
- ADR-0204, 문서: TASK_REGISTRY (R5-02 Planned → Partial — Partial 14) · UI-R5 · FEATURE_MATRIX · CURRENT_STATUS · 17-SOURCE-MAP ·
  adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고에서 제안한 R5-02 첫 단계). 작업 공간의 스크립트 편집은 [검사] 를 눌러야 진단이 나왔다.

**검증** (Windows MSVC, 2026-11-29)

- `unit_client` "content panel (ADR-0204)" 둘: 패널 (JSON 은 묻지 않음, 처음은 곧, 밑줄 {1, 18} ~ {1, 21} · 진단 줄 첫 줄만 · 누르면 그
  자리 · 포커스, 고치면 stale · 300 ms 뒤에야 · 늦은 답은 버림 · 버리기면 곧 다시), runGuiScriptAnalysis (ContentLoader 로 읽은 팩 · FakeHost
  — 처음 문제 없음, 편집기로 틀린 줄을 쓰면 300 ms 뒤 그 줄에 오류 밑줄).
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — 완성 · 서명 · hover (편집기 안의 떠 있는 칸 또는 GUI-UP-03), 정의로 가기 · 포맷, 접기 (R5-01).

## 2026-11-29 — GraphicsUI 통합 UI-R5-01 · R3-05 일부: 콘텐츠 패널의 JSON · 스크립트를 코드 편집 컨트롤로, 줄 단위 구문 색 (ADR-0203)

**무엇을**

- `ContentPanel` — Prefab 폼이 아닌 고른 항목 (규칙 · 행동 · 트리거 JSON, 스크립트 소스) 은 `CodeEditor` 로 고친다: 고친 글 = `m_text`
  (검사 · 적용 · 버리기 · 팩 값으로 그대로), 바깥에서 바뀐 글은 편집기로, 보기만 역할은 readOnly, 숨은 동안 0 크기 · 포커스 못 받음.
  읽기만 글 줄은 없앴다.
- `editor/services/SyntaxTokens` — 줄 단위 훑기 `syntaxLine` (SandboxScript: 예약어 · 타입 · 숫자 · 문자열 · 템플릿 끼움 · 주석, JSON),
  줄 처음 상태 (블록 주석 · 템플릿 · 끼움 깊이). 예약어는 컴파일러 렉서의 Kw* 와 시험으로 맞춘다.
- `editor/gui/SyntaxHighlighter` — 줄 처음 상태 캐시, 편집하면 `CodeBuffer::firstChangedSince` (새 — 최근 64 편집의 첫 바뀐 줄) 뒤만 다시.
- 벤치 `gui.code_editor` 에 `typing_highlight`.
- ADR-0203, 문서: TASK_REGISTRY (R5-01 · R3-05 비고) · UI-R3 · UI-R5 · FEATURE_MATRIX · CURRENT_STATUS · PERFORMANCE_BASELINE 3.5 ·
  14-PERFORMANCE · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고에서 제안한 편집기 연결 · SandboxScript 구문 색). 처음엔 구문 색을 문서 전체 컴파일러
렉서로 만들었는데 벤치에서 편집마다 1 000 줄 3.7 ms · 1 만 줄 50 ms 라 줄 단위 훑기로 바꿨다 (같은 커밋).

**검증** (Windows MSVC, 2026-11-29)

- `unit_client` syntax tokens (주석 · 문자열 안의 // · 줄을 넘는 블록 주석 · 템플릿 끼움 · 줄 끝 상태 · 예약어 = 렉서 46 개 · JSON),
  syntax highlighter (상태 잇기 · CRLF · 2 만 줄에서 18 990 줄 편집 뒤 10 줄만 · 그대로면 훑지 않음), content panel (규칙을 편집기로 고쳐 적용 =
  편집기 글 · 버리기 · 보기만 readOnly).
- `sbx_bench --only gui.code_editor` (RelWithDebInfo, 1080p, 한 번): typing_highlight 1k 0.096 · 10k 0.033 · 100k 0.032 ms.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — 접기 (R5-01), 스크립트 진단 밑줄 · 완성 · hover (R5-02 — analyzeScript · LanguageService), 트리거 폼 · 그래프 (GUI-UP-03).

## 2026-11-29 — GraphicsUI 통합 UI-R5-01 일부: 여러 줄 코드 편집 컨트롤 (Sandbox Custom Control, ADR-0202)

**무엇을**

- `editor/gui/CodeBuffer` — 줄 버퍼 (CRLF 보존), 자리 = {줄, 바이트} · 확장 그래핌 경계 (GraphicsUI textBoundaries, ASCII 빠른 길), 편집 = 범위
  바꾸기, 되돌리기 = 반대 바꾸기 (1000 단계, 이어 치기 · 이어 지우기 합치기), 낱말 옮기기 · 지우기, Home (빈칸 뒤 ↔ 처음), Enter 들여쓰기 잇기,
  Tab / Shift+Tab (여러 줄).
- `editor/gui/CodeEditor` — 컴포넌트 하나에 거는 컨트롤: 보이는 줄만 그리기, 줄 번호 칸 (중단점 · 멈춘 줄 · 누르면 줄 고르기), 선택 · 캐럿 줄 ·
  진단 밑줄 (CodeMark), 구문 색 구간 (ICodeHighlighter), 글자 대상 (IME 확정 글자), 키 · Ctrl 조합 · 클립보드, 누르기 · Shift · 끌기 · 휠,
  보기만. 처리하지 않은 Esc · F 키 · Ctrl 조합은 화면의 KeyHook.
- 벤치 `gui.code_editor` (1k · 10k · 100k 줄 — load · still · typing · newline).
- ADR-0202, 문서: TASK_REGISTRY (R5-01 Blocked → Partial — 37 / 81, Partial 13 · Blocked 18) · UI-R5 · ROADMAP · CURRENT_STATUS ·
  FEATURE_MATRIX · UPSTREAM_REQUIREMENTS · PERFORMANCE_BASELINE 3.5 · 14-PERFORMANCE · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행" — 지난 보고에서 제안한 R5 Custom Control). UI-R5 다섯 작업이 모두 GUI-UP-04 (업스트림 여러 줄 편집)
뒤에 있었고, 계획 문서가 "upstream 이 늦으면 Sandbox Custom Control 을 ADR 로" 를 허용한다.

**검증** (Windows MSVC, 2026-11-29)

- `unit_client` code buffer (5) · code editor (3) — 146 단언: CRLF 왕복 · 여러 줄 바꾸기 · 되돌리기의 선택, 합치기 · 상한, 결합 문자 · 한글 ·
  ZWJ 이모지 · 낱말, 들여쓰기, 10 만 줄 편집 · 되돌리기 (원문과 같다), 키 · 클립보드 · 화면 키 (Esc · F5 · Ctrl+S → 화면, 글자 키는 먹음),
  누르기 · Shift · 끌기 · 줄 번호 칸 · 보기만, 10 만 줄에서 그린 줄 ≤ 보이는 줄 + 2 · Ctrl+End · PgUp · 휠 · DisplayList 명령 < 400.
- `sbx_bench --only gui.code_editor` (RelWithDebInfo, 1080p, 한 번): 10 만 줄 frame 0.037 · 치기 0.042 · 줄 넣기 0.129 · 읽기 26.4 ms.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — 접기, 작업 공간 스크립트 패널 · SandboxScript 구문 색 (R5-02 와 함께), 실기 한국어 IME (QA Q-06).

## 2026-11-29 — GraphicsUI 통합 UI-R3-03 일부: 작업 공간 인스펙터의 "Prefab 으로 만들기" (ADR-0201)

**무엇을**

- `editor/services/PrefabIds` — 새 Prefab id 규칙 `checkNewPrefabId(id, packLoaded, prefabExists)` (꼴 · 읽은 팩 · 이미 있음과 그 글). ImGui 쪽
  `editor::checkNewPrefabId(db, id)` (PrefabFromEntity) 는 DB 로 이것을 부른다 — 글 · 규칙 그대로.
- `InspectorView` 에 `canMakePrefab` · `suggestedPrefab` · `packs` (`makeGuiInspectorView` — ImGui 창과 같은 조건 · `suggestPrefabId`).
- `InspectorPanel` 맨 아래 줄 — 새 id 칸 (개체가 바뀌면 제안, 손대지 않은 칸은 새 제안을 따라감) · [만들기] / Enter, 칸에 포커스면 안내 줄 =
  검사 글. 의도 `WorkspaceIntent::Kind::MakePrefab` (command = id, entities = {개체}) → `Application` 이 `Editor::prefabFromEntity`.
- ADR-0201, 문서: TASK_REGISTRY (R3-03 그대로 Partial) · UI-R3 · FEATURE_MATRIX · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행"). R3-03 의 남은 것 중 업스트림 (GUI-UP-03) 없이 되는 유일한 것. 검사 함수가 SandboxEditor 에 있어 패널이
부를 수 없었다 — 다시 쓰면 두 UI 가 갈라진다.

**검증** (Windows MSVC, 2026-11-29)

- `unit_client` "inspector panel (ADR-0201)" — 제안 · 따라가기 · 쓴 칸은 그대로 · 다른 개체 · 검사 글 셋 · 역할 꺼짐 · 선택 없음 · 의도 (102 단언).
- app (로컬 서버, ADR-0179 시나리오에 단계 추가) — 토끼에서 제안 id 그대로 [만들기] → 서버 오버레이에 `eco.rabbit_variant` · 토끼의 core.prefab
  이 그것 · 제목 · 제안 `eco.rabbit_variant_variant`, 목록 포커스 Ctrl+Z 한 번에 Prefab · 잇기 둘 다 되돌림.
- `unit_editor` prefab from entity 그대로. Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — R3-03: 콤보 · 슬라이더 끌기 · 개체 참조 고르기 (GUI-UP-03).

## 2026-11-29 — GraphicsUI 통합 UI-R9-03 ✅: 콘텐츠 판 번호 · 보기 열쇠, GXML 바인딩 벤치 (ADR-0200)

**무엇을**

- `IEditorHost::contentRevision()` (기본 0 = 모름) — `NetworkSession` 은 1 부터, `refreshOverlay` 가 오버레이 DB 를 바꾸는 모든 길에서 올린다.
- `GuiContentKey` · `guiContentKey` (apps/client/ui/GuiContentModel) — makeGuiContentView 가 읽는 것 전부 (판 번호 · DB · worldGeneration · 종류 ·
  고른 항목 · 역할 · 카탈로그 · 콘텐츠 거절 줄). 앱은 열쇠가 같으면 보기를 다시 만들지 않는다 (판 번호 0 이면 매번), 작업 공간을 새로 만들면 비운다.
  시험용 `Application::guiContentViewsBuilt()`.
- 벤치: `gui.workspace_list` 콘텐츠의 `cached` 변형, 새 `gui.gxml_binding` (Studio 설정 DocumentView — 필드 그대로 / frame 마다 바꿈).
- ADR-0200, 문서: TASK_REGISTRY (R9-03 Done — 37 / 81) · UI-R9 · PERFORMANCE_BASELINE 3.4 · 14-PERFORMANCE · 17-SOURCE-MAP · CURRENT_STATUS ·
  adr/README.

**왜** — 사용자 요청 ("다음 개발 진행"). R9-03 의 남은 둘: 앱이 콘텐츠 패널의 보기를 frame 마다 처음부터 만들었다 (판 번호가 없어서), GXML 바인딩
비용을 재지 않았다. R5 (코드 편집기) 는 GUI-UP-04 에 막혀 있다.

**검증** (Windows MSVC, 2026-11-29)

- app (로컬 서버) "콘텐츠 패널의 보기는 열쇠가 바뀔 때만" — 숨은 탭 0, 보이면 1, 10 frame 그대로, 종류 바꾸면 +1, 서버가 받아들인 오버레이 (판 번호 오름)
  +1 (오버레이 수 1), 그 뒤 그대로.
- `sbx_bench --only gui.workspace_list` (RelWithDebInfo, 1080p): 콘텐츠 1k 0.117 → 0.085, 10k 0.440 → 0.089, 100k 15.146 → 0.094 ms (frame 마다 새
  보기 → cached). `--only gui.gxml_binding`: still 0.021 · changed 0.020 ms (필드 하나 바인딩은 잡음 안). 한 번 실행 — 같은 기계.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — R9-01 · 02 · 04 (창 · GPU · 목표 렌더러 뒤). 바인딩이 많은 GXML 화면이 생기면 필드 수 축.

## 2026-11-29 — GraphicsUI 통합 UI-R6-04 ✅: UI 디자이너 스타일 편집 (ADR-0199)

**무엇을**

- `UiDesignService`: 문서 옆 styles.json 을 같은 DocumentService 로 연다 (되돌리기 같은 줄). `styles()` (미리보기 표) 는 그 문서의 지금 글에서 (글이
  바뀔 때만 다시), `styleNames` · `style` · `styleIssues` · `addStyle` (팩 접두 · 겹침 · 이름 거절, 표가 없으면 `{"styles": {}}` 를 만든다) ·
  `setStyleField` (그 칸 하나만 가진 표를 parseUiStyles 에 — 틀리면 거절, 문서 그대로) · `removeStyleField`. `save` 는 UI 문서 · 고친 스타일 문서를 모두
  검사한 뒤 둘 다 쓴다 (하나라도 오류면 아무것도 쓰지 않는다).
- `GameUiDesignerPanel`: "스타일" 탭 — 스타일 목록 (● = 고른 노드의 것, 노드를 고르면 그 줄) · 노드에 쓰기 · 노드에서 빼기 · ‹ 칸 › · 값 칸 (Enter) ·
  안내 둘 · 적용 · 칸 빼기 · 새 이름 + 더하기.
- ADR-0199, 문서: TASK_REGISTRY (R6-04 Done — 36 / 81) · UI-R6 · FEATURE_MATRIX 18 · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행"). R6-04 의 남은 것. 스타일은 열 때 한 번 읽어 미리보기에만 썼다 — 고칠 수 없었고 다른 편집기의 편집을 몰랐다.

**검증** (Windows MSVC, 2026-11-29)

- `unit_editor` "ui designer (UI-R6-04)" 스타일 2 케이스 (rabbit_guard — 미리보기 표가 고친 글을 따름, 틀린 색 · fontSize 0 · 모르는 칸 · 없는 스타일
  거절 (문서 그대로), 칸 빼기, 더하기 · 겹침 · 틀린 이름, 되돌리기 · 다시, 저장 (UI 문서 바이트 그대로 · themes 그대로), 스타일 문서 오류면 저장 거절 /
  tictactoe — 표 없음: 편집 거절, 더하기가 styles.json 을 만든다 · 노드에 쓰기 · 저장) + `unit_client` dock "style tab" (뿌리의 eco.bar · color 값, border
  고치기, fontSize 0 거절, padding 빼기, 노드에서 빼기 · eco.meter 쓰기, title 더하기, 저장 둘 다). R6-04 6 케이스 521 단언, dock 32 케이스.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — 에셋 끌어 놓기 (GUI-UP-05), 이미지 텍스처 (R1-10), 실제 창 확인 (QA). 스타일 지우기 · 이름 바꾸기 · 테마 편집은 글 편집기로.

## 2026-11-29 — GraphicsUI 통합 UI-R6-04 🟡: UI 디자이너 이벤트 · 바인딩 탭 · 화면 비율 "모두" (ADR-0198)

**무엇을**

- `UiDesignService` (Editor Services — ImGui 창도 쓸 수 있다): `uiEventName` · `uiEventOf` · `setEvent` (`UiEventSpec` → 검사와 같은 모양의 `on`
  하나, 없음 = 빼기, 빈 대상 · 모르는 op · change 의 signal 아닌 것 · 이벤트 없는 요소 거절), `uiBindingSlots` (args/<i> + 끝 다음 칸 · progress
  value · max · list items · 입력 컨트롤 value (var: 만) · disabled) · `uiBindingOf` · `setBinding` (고정 수 · var · session · component — 식은
  `ui::checkBinding`) · `removeBinding` (꼭 있어야 하는 칸 거절, args 는 당겨지고 비면 뺀다), `targetCandidates` (이 문서의 "<문서>.<노드>") ·
  `themeCandidates` (문서 옆 styles.json 의 themes · none).
- `GameUiDesignerPanel`: 오른쪽 칸 위 [속성 · 이벤트 · 바인딩] 탭 — 보이지 않는 모드는 크기 0 상자 (그리지 않음 · 누를 수 없음 · 단추 · 칸 꺼짐).
  이벤트 = ‹ 종류 › · ‹ op › · 대상 칸 · 값 칸 · 후보 › · 적용 (Enter) + 안내 줄, 바인딩 = 값 칸 목록 · ‹ 출처 › (칸이 받는 것만) · 식 칸 · 적용 ·
  빼기 + 안내 둘. 위 막대 "모두" = 해상도 전부를 칸마다 (칸을 누르면 그 해상도).
- `kUiPreviewSizes` 6 — 1024 × 768 (4:3) · 2560 × 1080 (21:9) 를 끝에 (ImGui 창의 번호 그대로).
- ADR-0198, 문서: TASK_REGISTRY (R6-04 Partial) · UI-R6 · FEATURE_MATRIX 18 · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행"). 이벤트 · 바인딩을 JSON 칸으로 맞추면 모양 (op · target · change 는 signal 만 · value 는 var: 만 · 식 접두)
을 사람이 지켜야 하고 틀리면 저장 때에야 안다. 앵커가 비율마다 맞는지 ‹ › 로 하나씩 봐야 했다.

**검증** (Windows MSVC, 2026-11-29)

- `unit_editor` "ui designer (UI-R6-04)" 2 케이스 (ttt hud 의 버튼 c0 · 더한 checkbox · progress — 이벤트 · 바인딩 모양, 거절은 문서 그대로, 대상 후보
  14 / rabbit_guard 의 테마 후보 eco.night · none, 테마 이벤트) + `unit_client` dock "ui designer panel (UI-R6-04)" (rabbit_guard hud — 탭 · 크기 0 상자,
  feed 버튼 action → ui hide (후보 › 둘째) → theme (eco.night) → game → 없음 → signal (정수 아닌 값 거절 · 7), score args/2 고정 5 · session → var 거절 ·
  빼기, energy value 빼기 꺼짐 · max 빼기, "모두" 6 칸 → 1024 × 768, 저장). 3 케이스 352 단언. 기존 dock 30 · ui designer 7 케이스 그대로.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — 스타일 편집 (styles.json — R6-04 의 나머지), 에셋 끌어 놓기 (GUI-UP-05), 실제 창 확인 (QA).

## 2026-11-29 — GraphicsUI 통합 UI-R6-03 🟡: 작업 공간 "UI 디자이너" 패널 (ADR-0197)

**무엇을**

- `editor/gui/GameUiDesignerPanel` (pane `kUiDesigner` = 19 — 장면 그룹의 콘텐츠 뒤 탭, 세 프리셋): 문서 ‹ › · 해상도 ‹ › · 배율 − + · 저장 · 결과 줄,
  계층 (누르기 · ↑↓) · 위로 · 아래로 · 지우기 · ‹ 종류 › 더하기 (panel · scroll 안), 미리보기 (게임과 같은 그리기 + 노드 테두리 · 고른 노드 강조 ·
  누르면 고르기 · 끌면 오프셋), 속성 (키 — 값 JSON 목록 · 키 칸 · 값 칸 · 적용 / Enter · 키 지우기), 검사 줄. ImGui 창과 같은 UiDesignService 를 직접.
- `editor/gui/UiPaintRenderer.hpp` — ui::IUiRenderer → GraphicsUI FillRect · DrawText (zoom · origin · clip, 테두리 넷, 이미지 대체 색) — ADR-0196 의 이음매.
- `UiDesignService::drawPreview` (layout() 과 같은 배치 → ui::drawLayout, 문서 옆 styles.json 을 열 때 읽음) · 도우미 (uiDocumentFiles · kUiPreviewSizes ·
  fitPreview · pickNode · dragOffset) 를 ImGui 파일에서 Editor Services 로 옮김 (동작 그대로 — ImGui 창은 using).
- 앱: 보일 때만 서비스 · 문서 목록 (2 초쯤마다). 헤드리스 시험 "그룹 4 · 패널 19".
- ADR-0197, 문서: TASK_REGISTRY (R6-03 Partial) · UI-R6 · FEATURE_MATRIX 18 · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행"). ADR-0196 이 디자이너를 작업 공간 C++ 패널로 정했고, 끌어다 놓기 말고는 막힌 것이 없었다.

**검증** (Windows MSVC, 2026-11-29)

- `unit_client` "graphics ui dock workspace" 30 케이스 (3710 단언): ui paint renderer (zoom · origin · clip · 테두리 · 글자 상자 · 이미지 대체 색) /
  ui designer panel (rabbit_guard hud · styles — 열기 · 스타일 · 그리기 명령, 계층 누르기 · ↑↓, 뿌리 지우기 없음, 미리보기 누르기 = 첫 자식 · 끌기 = 오프셋 네 칸,
  gap 12 · JSON 아닌 값 거절 · kind 못 지움 · align 지우기, text 더하기 · 위로 · 더하기 꺼짐 · 지우기, 해상도 · 배율, 저장한 글, 되돌리기) / app (로컬
  서버 · 프로젝트의 tictactoe hud — 숨은 탭은 목록 없음, 탭 → 문서 › → 열기 · 그리기 · 검사 문제 없음). `unit_editor` ui designer 7 케이스.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes · check_docs.

**남은 일** — 에셋 끌어 놓기 (GUI-UP-05), 이미지 텍스처 (R1-10), R6-04 (스타일 · 이벤트 · 바인딩 편집), 실제 창에서 끌어 보기 (QA).

## 2026-11-29 — GraphicsUI 통합 UI-R6-02 ✅: 게임 UI 문서 왕복 시험 — 변환기 대신 (ADR-0196)

**무엇을**

- `tests/unit/editor/test_ui_design_service.cpp` "ui designer (UI-R6-02, ADR-0196)" — `samples/` · `content/` 의 `presentation/ui/*.json` 전부
  (styles.json 제외 — 디자이너가 편집하지 않는다): 편집 없는 저장 = 바이트 그대로, 디자이너 (UiDesignService) 가 뿌리를 같은 값으로 다시 쓰고 첫
  자식을 옮겼다 되돌린 뒤 저장한 글 = 같은 JSON 값 · 같은 모델 (id · layer · visible · 노드 수) · 같은 검사 결과 (U1 ~ U8 — 콘텐츠 표 없이) ·
  같은 배치 (1280 × 720), 되돌리기 끝 = 원래 글. 다시 쓴 글이 원래 바이트와 다른 문서가 하나 이상 (시험이 실제로 다시 쓴 글을 읽었다).
- 문서: TASK_REGISTRY (R6-02 Done — 35 / 81) · UI-R6 · FEATURE_MATRIX · CURRENT_STATUS.

**왜** — ADR-0196 이 형식을 바꾸지 않기로 해 변환기가 필요 없다. 남은 조건 "기존 프로젝트의 UI 데이터를 잃지 않는다" 는 디자이너가 문서를 다시 쓸 때
잃지 않는가로 바뀌었고, 지금까지는 tictactoe 한 문서만 바이트 그대로를 봤다.

**검증** (Windows MSVC, 2026-11-29) — 새 시험 90 단언 통과 (예제 4 문서), Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_docs.

**남은 일** — 사용자 프로젝트의 문서는 저장소에 없다 — 같은 규칙 (parseUiDocument → 디자이너) 이라 같은 보장이지만 실제 사용자 파일로 본 것은 아니다.
UI-R6-03 디자이너 패널 · IUiRenderer 어댑터.

## 2026-11-29 — GraphicsUI 통합 UI-R6-01 ✅: 게임 UI 문서 형식 — Sandbox 형식 유지 (ADR-0196)

**무엇을**

- ADR-0196 — 게임 UI 를 GXML · GCSS 로 옮길지 비교 (노드 · 배치 · 데이터 · 행동 · 스타일 · 검사 · 만드는 길 · 있는 데이터 · 게임 런타임) 하고
  (b) 를 골랐다: Sandbox 게임 UI 문서 (`presentation/ui/*.json` · `styles.json`, U1 ~ U8) 가 정본, GraphicsUI 는 그리기 (`ui::IUiRenderer` →
  DrawCommand 어댑터) · 입력 · 디자이너 화면만. (a) 변환은 손실 (GXML Core 노드 8 — 목록 · 스크롤 · 입력 컨트롤 · 진행 · 이미지 · 앵커 없음),
  (c) 둘 다 읽기는 검사 · 권한이 두 벌 — P9-07 · 안정 API 뒤 새 ADR.
- 문서: TASK_REGISTRY (R6-01 Done — 34 / 81, R6-02 = 변환기 대신 왕복 시험, R6-03 = 작업 공간 C++ 패널 + UiDesignService), UI-R6 · ROADMAP ·
  FEATURE_MATRIX (18 디자이너 · 게임 UI 문서 · 배치 줄) · CURRENT_STATUS · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행"). R6-02 ~ 04 와 FEATURE_MATRIX 의 "보류 — 형식 결정" 줄이 이 결정을 기다렸다.

**검증** — 문서만 (코드 변경 없음). 비교의 근거는 벤더링 사본 `external/graphics-ui` (`fa1e371` — document.hpp `DocumentKind` 8 종,
document_ir.hpp `loadDocumentIr`), `ui/model/UiDocument.hpp` (`UiKind` 13 종 · 한도), 예제의 `presentation/ui` 5 파일 (find). 문서 링크 확인.

**남은 일** — R6-02 왕복 시험, R6-03 디자이너 패널 · IUiRenderer 어댑터.

## 2026-11-29 — GraphicsUI 통합 UI-R8-06 ✅: 작업 공간의 비정상 종료 복구 — 알림 패널의 복구 카드 (ADR-0195)

**무엇을**

- `NoticesPanel` (editor/gui/StatusBar) — `RecoveryOffer` 가 있으면 알림 목록 위에 복구 카드: 머리 "비정상 종료 뒤 남은 작업" (경고색 띠) ·
  ImGui "복구" 창 (`drawRecoveryPrompt`) 과 같은 글 · 복구 (월드 복구본이 없으면 꺼짐) · 버리기. 의도 `WorkspaceIntent::Recovery` (1 = 복구, 0 = 버리기).
- `StudioWorkspace::setRecovery` — 처음 생기면 알림 탭을 앞으로 (같은 제안은 다시 빼앗지 않음, 사라졌다 새로 생기면 다시). 상태 표시줄 알림 단추 =
  "복구" (· 알림 n), 강조색 (`StatusBarModel::recovery`).
- 앱: 월드 안이면 `AutosaveService::pending` → `makeGuiRecoveryOffer` (apps/client/ui/GuiStatsModel), 의도 → ImGui 창과 같은 `restoreRecovery` ·
  `discard`. 작업 공간이 보이는 동안 ImGui "복구" 창은 그리지 않는다 (두 UI 를 겹쳐 그리지 않는다).
- 배치 (.guidock) 는 ADR-0178 그대로 (놓을 때마다 `writeFileAtomic`) — UI-R2-07 app 시험이 끝내기 전에 뜬 파일로 다음 실행을 되살리는 것을 확인.
- ADR-0195, 문서: TASK_REGISTRY (R8-06 Done — 33 / 81) · UI-R8 · CURRENT_STATUS · 17-SOURCE-MAP · adr/README.

**왜** — 사용자 요청 ("다음 개발 진행"). 프로젝트 안 작업 공간에서도 ImGui "복구" 창이 위에 떠 그려졌다 (ADR-0179 규칙 위반). 떠 있는 창
(GUI-UP-03) 없이 알림 패널에 둘 수 있어 막히지 않았다.

**검증** (Windows MSVC, 2026-11-29)

- `unit_client` "graphics ui dock workspace" 27 케이스 (3498 단언): recovery card — 글 셋 (시각 · tick · 문서), 탭 앞으로 · 다시 빼앗지 않음, 복구 /
  버리기 의도, 상태 표시줄 "복구" · "복구 · 알림 2", 월드 없으면 경고 줄 · 복구 꺼짐, 사라지면 다음 제안에 다시 / app (로컬 서버 · 깨끗하지 않은
  복구본 — 카드 = pending 값, 복구 → worlds/recovered-1 · 제안 사라짐, 다시 죽었다고 치고 버리기 → 복구본 지움) / UI-R2-07 app — 끝내기 전 .guidock 로 복원.
  (그 단위 시험의 서버는 세이브 폴더가 없어 recovered-1 불러오기는 거절 — 실제 불러오기 · WorldHash 확인은 `studio_recovery`.)
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes.

**남은 일** — 저장하지 않은 문서 글을 화면으로 되살리기 (코드 편집기 — UI-R5-01), 실제 창에서 죽여 보기 (QA).

## 2026-11-28 — GraphicsUI 통합 UI-R2-08 🟡: 작업 공간 "키" 패널 — 키 다시 묶기 · 겹침 표시 (ADR-0194)

**무엇을**

- `editor/gui/KeyBindingsPanel` — 목록 (겹침 줄 경고색 · "엔진 키" · "게임 키 (팩)" 머리 · "액션 | 키", 기본과 다르면 강조색) + 막대 (바꾸기 /
  바꾸는 중이면 취소 · 기본 · 모두 기본값 · 저장), ↑↓ (액션 줄만) · Enter = 바꾸기, 바꾸는 중에는 키를 쓰지 않는다.
- 의도 `WorkspaceIntent::KeyBinding` (value = KeysPanelRequest::Kind 차례 — static_assert) → 앱의 `applyKeysRequest` (ImGui "키" 창과 같다).
  모델 `makeGuiKeysModel(buildKeysView(...), KeysPanelState)` (apps/client/ui/GuiStatsModel). 보일 때만 (ADR-0191).
- `Application::handleKeyCapture` — 작업 공간이 그 자리를 가져가면 (`wantsPointer`) 마우스 버튼은 바인딩이 아니다 (ImGui wantMouse 와 같은 규칙).
- `StudioWorkspace::kKeys` = 18 (도구 그룹의 단축키 바로 뒤 — 세 프리셋). 헤드리스 시험 "그룹 4 · 패널 18".
- ADR-0194, 문서: TASK_REGISTRY · UI-R2 (R2-08 — 남은 것 떠 있는 팔레트), FEATURE_MATRIX 26, CURRENT_STATUS, 17-SOURCE-MAP.

**왜** — 사용자 요청 ("다음 개발 진행"). R2-08 의 남은 것 중 "단축키 바꾸기 · 충돌 표시" 는 팝업이 필요 없어 막히지 않았다.

**검증** (Windows MSVC, 2026-11-28)

- `unit_client` "graphics ui dock workspace" 25 케이스 (3367 단언): keys panel — ImGui 보기 → 모델, 줄 6 (겹침 · 머리 둘 · 액션 셋), 겹침 · 머리는
  고르지 않음, ↑↓ 가 머리를 건너뜀, 바꾸기 · 기본 (바뀐 것만) · 모두 기본값 · 저장 (저장 안 함 · 설정 폴더) 의도와 꺼짐, 바꾸는 중 "취소" · 키
  무시 · 다른 단추 꺼짐, 사라진 액션은 고른 것도 / app (홈 작업 공간) — 첫 엔진 액션을 패널로 바꾸기 → 패널 위 클릭은 바인딩이 아님 → F8 →
  그 액션 = F8 · 바뀜 · 저장 안 함 → 기본 → 바꾸기 · Esc = "바꾸지 않았다".
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes.

**남은 일** — 떠 있는 명령 팔레트 (GUI-UP-03 — 오버레이), 실제 창에서 키 잡기 확인 (QA).

## 2026-11-28 — GraphicsUI 통합 UI-R4-03 ✅: 장면 칸 = 기존 편집 도구 그대로 + 모드 띠 (ADR-0193)

**무엇을**

- `ScenePanel::setMode(글, live)` — 프로젝트 안 (통과) 장면 칸 위에 모드 띠: 왼쪽 위 배지 (ImGui 셸 modeBand 와 같은 자리 · 색 · 투명도)
  · 편집이 아니면 2 단위 강조 테두리. 바탕은 칠하지 않고 포인터도 받지 않는다. `StudioWorkspace::scene()`.
- 앱: 상태 표시줄 모델 (`makeGuiStatusModel`) 의 mode · live 를 장면 패널에도 준다.
- 툴은 그대로 — 통과 칸 → 게임 입력 → `Editor::update` (ImGui 셸의 가운데 노드와 같은 길), 오버레이는 월드 렌더러. 앱 시험으로 고정.
- ADR-0193, 문서: TASK_REGISTRY (R4-03 Done — 합계 32 Done · 40 %), UI-R4, CURRENT_STATUS, 17-SOURCE-MAP.

**왜** — 사용자 요청 ("다음 개발 진행"). R4-02 (Scene / Game 분리) 는 제품 줄에서 v0.21 로 미뤄져 있다 (ADR-0164). R4-03 은 툴이 이미
통과 칸으로 동작했지만 시험이 없었고, ImGui 셸의 모드 배지 · 플레이 테두리가 작업 공간 장면 칸에는 없었다.

**검증** (Windows MSVC, 2026-11-28)

- `unit_client` "graphics ui dock workspace" 24 케이스: scene pane — 띠 (배지 하나 · 글 · live 면 테두리 넷 · 가운데 칠하지 않음 · 포인터는
  게임) / app (로컬 서버) — 툴 패널로 배치 툴 · Prefab, 장면 칸을 누르면 그 Prefab 의 새 개체 (생태계가 도는 중이라 개체 수가 아니라 새 id),
  되돌리기 줄 "배치", 장면 포커스로 Ctrl+Z → 그 개체가 사라지고 다시 하기 줄로, 테스트 플레이 띠 "Game — 테스트 플레이" · live → 멈추면 편집.
- 시험 주입에서 Ctrl 키를 누르지 않고 Z 에 수정자 비트만 주면 게임 입력의 `editor.undo` 가 오지 않는다 (눌린 Ctrl 키를 본다) — 시험은
  사람처럼 LeftCtrl 을 누른 채 Z, 누르기 · 떼기를 다른 frame 에.
- Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외), check_includes.

**남은 일** — 장면 칸이 렌더 타깃이 되면 (R4-01 목표) 좌표를 다시 시험, 실제 창에서 띠 · 배치 확인 (QA Q-05).

## 2026-11-28 — GraphicsUI 통합 UI-R9-03 🟡: 나머지 대량 목록 — 콘텐츠 줄은 보기를 빌리고, 차례 키는 줄 수가 바뀔 때만 (ADR-0192)

**무엇을**

- 벤치 `gui.workspace_list` (새) — 콘텐츠 · 월드 · 스크립트 프로파일 패널을 앞 탭으로, 1k · 10k · 100k, frame 마다 앱처럼 새 모델 → frame,
  그중 모델 만들기 비용 (`model_ms`) 따로. `gui.workspace_hierarchy` 에 검색어 (`query=rabbit` — 검색 칸에 글자 입력으로) 를 더했다.
- `ContentPanel::Item::text` = `std::string_view` (보기의 팩 이름 · id 를 빌림). `setView` 가 새 보기로 곧바로 줄을 다시 만들고, 배치는
  거르기 · 종류가 바뀌었을 때만.
- `kit::setIndexKeys` (PanelKit) — 차례 키 (0 … n-1) 를 줄 수가 바뀔 때만 다시 만든다. 콘텐츠 · 월드 · 프로파일 · 게임 · 인스펙터 · 툴 패널.
- ADR-0192, 문서: TASK_REGISTRY · UI-R9 (R9-03 — 남은 것 GXML 바인딩), PERFORMANCE_BASELINE 3.2 (검색어) · 3.3 (새), 14-PERFORMANCE, CURRENT_STATUS.

**왜** — 사용자 요청 ("다음 개발 진행"). UI-R9-03 의 남은 것 (다른 목록 · 검색어). 재 보니 콘텐츠 패널이 배치마다 모든 id 를 복사했고
(10 만에서 패널 쪽 약 19 ms), 패널 여섯이 모델마다 줄 수만큼 키 벡터를 만들어 비교했다.

**검증** (Windows MSVC, 2026-11-28)

- A/B (같은 벤치 코드, 패널 코드만 고치기 전 · 뒤, 번갈아 3 회 — RelWithDebInfo): 콘텐츠 패널 쪽 (frame − 모델) 10 만 18.7 → 3.6 ms, 1 만
  0.33 → 0.27 ms (중앙값). 이 날 기계가 흔들려 100k 수치는 회마다 ±30 %. 월드 · 프로파일은 비용 대부분이 모델 (프로토콜 상한 256 · 64 줄
  안에서는 0.1 ms 대). 목록 검색어는 검색어 없을 때와 같거나 싸다.
- `unit_client` "graphics ui dock workspace" 24 케이스 (3124 단언 — 콘텐츠 패널 · 앱의 콘텐츠 고르기 · 적용 그대로), Debug · /WX (ci-werror)
  빌드, 전체 CTest (project_doctor 제외), check_includes.

**남은 일** — 앱의 콘텐츠 보기 만들기 (frame 마다 모든 id — 콘텐츠 데이터베이스에 판 번호가 없다), GXML 바인딩 비용 (R9-03).

## 2026-11-28 — GraphicsUI 통합 UI-R3-12 ✅: 바뀐 영역만 — 작업 공간은 보이는 패널의 모델만, 입력 먼저 (ADR-0191)

**무엇을**

- `DockWorkspace::shownPanes()` — 지금 배치 (마지막 frame 이 아니라 지금의 DockLayout) 에서 그룹마다 앞 탭 · 떠 있는 패널 · 띠.
  `StudioWorkspace::refreshShown()` · `shown(id)` — 비트로 둔다 (부르기 전에는 모두 보인다).
- 앱 `guiWorkspaceFrame` 의 차례를 setNotices → feed → refreshShown → 모델 → frame 으로. 빌드 · 테스트 · 통계 · 실행 · 접속자 · 프로파일 ·
  월드 · 목록 · 인스펙터 · 편집 · 콘텐츠의 모델은 보일 때만 만든다. 게임 모델은 늘 (쥔 행동 맞추기 = 장면 클릭이 쓰는 앱 상태).
- 벤치 `gui.workspace_hierarchy` 에 가장 큰 N 의 `shown=false` (scripting 프리셋 — 목록이 정보 뒤 탭, 앱과 같은 차례).
- Undo/Redo 는 새로 만들지 않았다 — 이미 하나의 줄 (`UndoService`) 을 인스펙터 Ctrl+Z · Y · 툴 패널 단추 · 전역 단축키가 같은 명령으로 쓴다.
- ADR-0191, 문서: TASK_REGISTRY (R3-12 Done — 합계 31 Done · 38 %), UI-R3, CURRENT_STATUS, MIGRATION_GUIDE 4b-10, PERFORMANCE_BASELINE 3.2,
  14-PERFORMANCE.

**왜** — 사용자 요청 ("다음 개발 진행"). `DockWorkspace::frame` 은 앞 탭만 그리는데 앱은 숨은 탭 (scene 프리셋에서 콘텐츠 · 편집 · 월드 ·
통계 · 빌드 · 테스트 · 프로파일 · 알림 …) 의 모델도 frame 마다 만들어 버렸다. 목록이 숨으면 개체 10 만에서 frame 마다 listEntities ·
buildHierarchy 가 헛돈다. 모델 → feed 차례는 누른 자리를 그린 것과 다른 줄로 찾을 수 있었다.

**검증** (Windows MSVC, 2026-11-28)

- `unit_client` "graphics ui dock workspace" 24 케이스 (3124 단언): partial update — scene 프리셋의 보이는 패널 (장면 · 목록 · 인스펙터 · 콘솔 ·
  띠) · 숨은 패널 8, 그룹마다 하나 + 띠, 탭을 누른 feed 뒤 · frame 전에 세면 새 탭, 알림이 처음 생기면 알림 탭, play 프리셋을 따른다 /
  app (로컬 서버 — 인스펙터 뒤 편집 탭은 모델이 없다가 누른 frame 에 생긴다, 통계는 보일 때 프레임 시간이 온다 — 홈 시험도).
- 벤치 (RelWithDebInfo, 2 회): 개체 10 만 목록 보임 5.829 · 8.370 ms → 숨음 0.032 · 0.018 ms per frame (보인 쪽은 이 날 기계 부하로 흔들림).
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest (project_doctor 제외), check_includes.

**남은 일** — GPU 쪽 "바뀐 것이 없으면 그리지 않기" (UI-R9-04 — 목표 렌더러 R1-10 뒤), 실제 창에서 탭 전환 확인 (QA).

## 2026-11-28 — GraphicsUI 통합 UI-R2-10 ✅: 상태 표시줄 진행 표시 — 빌드 · 테스트가 도는 동안, 누르면 그 패널 (ADR-0190)

**무엇을**

- `StatusBar` — 진행 칸 ("빌드 중…" · "테스트 N 실행 중" · 둘 다), 아래 오가는 짧은 막대 (90 frame 주기 — 호스트 frame 차례), 누르면 빌드 →
  테스트 패널을 앞 탭으로 (ShowPane). 돌지 않으면 칸 폭 0.
- `makeGuiStatusModel` — `BuildService::running` (ImGui 툴바의 "빌드 중…" 과 같은 값) · `TestService::processes` 의 Running 수, 패널 id 묶음
  (`GuiStatusPanes`).
- ADR-0190, 문서: TASK_REGISTRY (R2-10 Done — 합계 30 (37 %) · Partial 12), UI-R2, CURRENT_STATUS.

**왜** — 사용자 요청 ("다음 개발 진행"). UI-R2-10 의 남은 진행 표시. 서비스가 단계 · 퍼센트를 알리지 않아 지어내지 않고 "도는 중" 만 보인다.

**검증** (Windows MSVC, 2026-11-28)

- `unit_client` "graphics ui dock workspace" 23 케이스 (3081 단언): status bar — 두 일 · 한 일의 글, 누르면 빌드 패널 → (빌드 끝) 테스트 패널, 다
  끝나면 칸 폭 0.
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외 — studio_gui_smoke 는 건너뜀, 전과 같다), check_includes 840 파일 0 위반.

**남은 일** — 서비스의 단계 보고 (빌드 단계 · 테스트 끝 상태) 가 생기면 막대 대신 단계 [계획], 실제 창 확인 (QA).

## 2026-11-28 — GraphicsUI 통합 UI-R2-10 · R2-04 🟡: 작업 공간 상태 표시줄 · 알림 — 도킹 밖 아래 띠 · 알림 패널 (ADR-0189)

**무엇을**

- `DockWorkspace::setFooter` — 도킹 밖 창 아래 고정 높이의 화면 하나 (자기 UiHost, panes 에 `kFooterPane`). 도킹은 그만큼 위에서 배치,
  포인터만 (누르면 놓을 때까지 주인 · 키 포커스 그대로), 수정자 키 · 클립보드는 다른 패널과 같이, 배치 저장 바이트에는 없다.
- `editor/gui/StatusBar` — `StatusBar` (ImGui 셸 statusBar 와 같은 글: 프로젝트 · 배치 · 선택 · tick · 일시정지 (경고색) 또는 TPS · 배속,
  모드 배지 — 편집이 아니면 강조색, "알림 N" 단추) · `NoticesPanel` (출력 그룹 끝 탭 — 낱말 감싸기 · 넓은 낱말은 코드 포인트 단위 · 휠).
- `WorkspaceIntent::ShowPane` — `StudioWorkspace::takeIntent` 가 그 탭을 고르고 앱에 돌려주지 않는다. `setNotices` — 처음 생기면 한 번
  알림 탭을 보이게.
- 앱: `makeGuiStatusModel(shellInputs …)` (apps/client/ui/GuiStatsModel — workspaceModeName 까지 같다), 작업 공간 frame 에는 ImGui 알림 창을
  그리지 않는다. 패널 17 개 (헤드리스 시험 "그룹 4 · 패널 17").
- ADR-0189, 문서: TASK_REGISTRY (R2-04 · R2-10 Partial — 합계 Partial 13 · Blocked 19), FEATURE_MATRIX 2 · 7, UI-R2, CURRENT_STATUS,
  MIGRATION_GUIDE 4b-9, 17-SOURCE-MAP, 29-STUDIO-UI.

**왜** — 사용자 요청 ("다음 개발 진행"). 프로젝트 안 작업 공간 (ADR-0179) 은 ImGui 셸을 그리지 않아 상태 표시줄이 없었고, 알림 창은 ImGui 로
작업 공간 위에 겹쳐 그려졌다. 메뉴 · 툴바와 달리 팝업이 필요 없어 막히지 않았다.

**검증** (Windows MSVC, 2026-11-28)

- `unit_client` "graphics ui dock workspace" 23 케이스 (3052 단언): status bar · notices — 띠 자리 (창 아래 24 · 그룹은 그 위) · 프로젝트 밖 글
  · ImGui 와 같은 글 (60 TPS · ×2 · ×0.5 · 일시정지) · 알림 처음 한 번 보이게 · 다시 넣어도 빼앗지 않음 · "알림 2" 단추 → 알림 탭 (의도는 앱에
  가지 않음, 누를 때 포커스 그대로) · 감싸기 (폭 안 · 앞 공백 없음 · 한글 긴 낱말이 코드 포인트로 나뉘고 이으면 원문) / app (로컬 서버 월드 —
  상태 표시줄 모델 inWorld · tick · "Scene — 편집" · 띠 높이).
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외 — studio_gui_smoke 는 건너뜀, 전과 같다), check_includes 840 파일 0 위반.

**남은 일** — 빌드 · 테스트 진행 표시 (R2-10), 메뉴 · 툴바 (GUI-UP-03), 실제 창에서 띠 · 알림 확인 (QA).

## 2026-11-28 — GraphicsUI 통합 UI-R9-03 🟡: 대량 목록 비용 — 벤치 `gui.workspace_hierarchy`, 목록 패널 10 만 개체 29.6 → 4.7 ms (ADR-0188)

**무엇을**

- `bench/GuiBench.cpp` — `gui.workspace_hierarchy`: GraphicsUI 작업 공간 한 frame (앱과 같은 차례 setView → `DockWorkspace::frame`, 1080p)
  의 CPU, 목록 패널 개체 0 / 1k / 10k / 100k (그룹 10 개에 10 %). 창 · GPU 없이 (sbx_bench 가 SandboxStudioGui 를 링크).
- `HierarchyPanel` — 개체 줄의 글은 보이는 줄만 그릴 때 (`lineText`), 줄 구조는 글 없이 16 바이트 (그룹 머리 이름 · 글은 `GroupHead` 로
  따로 · `groupName`), 그리기 · 누르기의 줄 찾기는 `ListRow::index` (보이는 줄마다 키를 처음부터 찾지 않는다), 서비스 줄 · 다음 키 벡터는
  자리 재사용.
- ADR-0188, 문서: TASK_REGISTRY (R9-03 Partial), PERFORMANCE_BASELINE 3.2, UI-R9, CURRENT_STATUS, 14-PERFORMANCE, 17-SOURCE-MAP.

**왜** — 사용자 요청 ("다음 개발 진행") — 막히지 않은 UI-R9 항목. 대량 목록을 잰 적이 없었고, 재 보니 10 만 개체에서 목록 패널 하나가
frame 예산 (16.7 ms) 을 넘었다 (29.6 ms).

**검증** (Windows MSVC, 2026-11-28)

- `sbx_bench --only gui.` (RelWithDebInfo, 20 frame 평균의 5 회 중앙값): 고치기 전 0 / 1k / 10k / 100k = 0.039 / 0.278 / 2.690 / 29.611 ms →
  고친 뒤 0.041 / 0.092 / 0.407 ~ 0.451 / 4.707 ~ 5.000 ms (2 회).
- `unit_client` "hierarchy panel (UI-R9-03)" — 2 만 줄, 굴린 뒤 보이는 줄을 누르면 그 줄의 개체 · lineText · groupName. 기존 목록 시험은
  `lineText` 로.
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외 — studio_gui_smoke 는 건너뜀, 전과 같다), dock 22 케이스 (2983 단언), check_includes 838 파일 0 위반.

**남은 일** — 다른 목록 (콘텐츠 · 월드 · 프로파일) · GXML 바인딩 · 검색어가 있는 목록의 비용, 화면이 바뀌지 않을 때 건너뛰기 (R9-04),
창 FPS 비교 (R9-01).

## 2026-11-28 — GraphicsUI 통합 UI-R4-04 ✅: 작업 공간 · 게임 입력 나누기 — 누른 자리가 주인, Esc 로 키를 장면에 (ADR-0187)

**무엇을**

- `DockWorkspace::wantsPointer` — 누른 채면 누를 때의 패널 (m_capture) 이 주인: 통과 (장면) 면 게임, 아니면 작업 공간이 놓을 때까지. 전에는
  매 frame 지금 자리로 정해, 장면에서 끄는 박스 선택 · 이동 · 붓 · 카메라 끌기가 패널 위로 가면 끊겼고 (놓기를 못 받음), 패널에서 누른 것을
  장면에서 놓으면 게임이 반쪽 누르기를 받았다.
- `DockWorkspace::feed` — 글자 칸이 아닌 패널에 포커스가 있을 때 수정자 없는 Esc = 그 패널에 준 뒤 포커스를 보이는 통과 패널 (장면) 로. 그 Esc 는
  게임에 가지 않는다. 글자 칸 · 수정자 · 장면이 가려져 있으면 그대로.
- ADR-0187, 문서: TASK_REGISTRY (R4-04 Done · 합계 29 (36 %)), CURRENT_STATUS, UI-R4, MIGRATION_GUIDE 4b-8.

**왜** — 사용자 요청 ("다음 개발 진행") — UI-R4 중 막히지 않은 것. 패널이 늘수록 장면 ↔ 패널을 오가는 끌기 · 키가 잦다.

**검증** (Windows MSVC, 2026-11-28)

- `unit_client` "graphics ui dock workspace" 21 케이스 (2950 단언): input split — 장면에서 누르고 패널 위 = 게임 (고치기 전에는 작업 공간) · 놓으면
  자리대로 · 패널에서 누르고 장면 위 = 작업 공간 · 놓으면 게임 · 목록 포커스 = 키 작업 공간 · Esc → 장면 · 키 게임 · 글자 칸 Esc = 그대로 · Shift+Esc
  = 그대로 · 콘텐츠 탭이 장면을 가리면 그대로 / app (local server) — 장면에서 누른 채 게임 패널 위로 → mouseCaptured 아님 → 놓은 뒤 패널 위 =
  captured · 패널 누름 → keyboardCaptured → Esc → 장면 포커스 · 키가 게임으로.
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외 — studio_gui_smoke 는 건너뜀, 전과 같다), check_includes 837
  파일 0 위반.

**남은 일** — 실제 창의 끌기 QA (Q-05), 장면 / 게임 Viewport 분리 (R4-02).

## 2026-11-28 — GraphicsUI 통합: 작업 공간 게임 패널 — "게임" · "행동" 창을 한 패널로 (ADR-0186)

**무엇을**

- `editor/gui/GamePanel` — 위: 모드 이름 · 모드 정보 (id · 참가 수 · 자동 재시작) · 상태 한 줄 · 점수 · 자동 재시작 안내 · 시작 (Lobby 에서만) ·
  중단 (Starting · Running) · 재시작 (admin 아래면 꺼짐) · 결과. 아래: 행동 목록 ("[키] 이름 (반경 · 개수)" — 누르거나 ↑↓ + Enter · Space 로
  쥐고 다시 하면 놓기, 역할 player 아래면 못 고름) · 안내 · 결과. 의도 GameCommand · ArmAction.
- `apps/client/ui/GuiStatsModel` — `makeGuiGameModel(GameInfo, ActionsInfo, ActionPanelState)` — gameStateLine · scoreLine · "m:ss 뒤 자동
  재시작" · 행동 글 (두 창과 같은 글). Application 은 표시 이름 바꾸기 (localizeNames) · syncArmedAction 뒤 보기를 만들고, GameCommand =
  gameCommand, ArmAction = m_actionPanel.armed (장면 클릭이 보는 같은 상태) 에 쓰고 맞춘다.
- `StudioWorkspace` — 게임 (16) 은 도구 그룹의 월드 뒤 탭. 옛 .guidock 은 프리셋으로.
- ADR-0186, 문서: FEATURE_MATRIX 23 · 24, UI-R4, CURRENT_STATUS, 17-SOURCE-MAP.

**왜** — 사용자 요청 ("다음 개발 진행") — 월드 패널 (테스트 플레이) 다음, 프로젝트 안 작업 공간에 게임 시작 · 점수 · 행동 쥐기가 없었다.

**검증** (Windows MSVC, 2026-11-28)

- `unit_client` "graphics ui dock workspace" 20 케이스 (2858 단언): game panel — 자리 (월드 뒤) · 게임 없음 = 꺼짐 · 모드 정보 · 상태 줄
  (Lobby · Running 1:05 · Finished 승리 (빨강)) · 점수 · 자동 재시작 0:05 · Lobby = 시작만 · Running = 중단 · 재시작 · 역할 = 다 꺼짐 · 행동 글
  ([Q]) · 쥐기 · 놓기 · ↑ + Space · player 아래 = 못 고름 · 행동 없음 / app (local server ecosystem_small) — 게임 탭 → 첫 행동을 눌러
  app.actionPanel().armed = 그 id → 다시 눌러 놓기.
- `client_graphicsui_world_headless` — "그룹 4 · 패널 16". Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외 —
  studio_gui_smoke 는 건너뜀, 전과 같다), check_includes 837 파일 0 위반.

**남은 일** — 장면 / 게임 Viewport 분리 (R4-02), 실제 창 QA.

## 2026-11-28 — GraphicsUI 통합 UI-R4-06: 작업 공간 월드 패널 — 테스트 플레이 · 저장 · 기록 · 재생 (ADR-0185)

**무엇을**

- `editor/gui/WorldPanel` — ImGui "월드" 창과 같은 일: 상태 한 줄 (worldModeLine · 월드 #n) · 탐색 줄 (call 칸 · 탐색 · "/ N call (지금 n)") ·
  이름 칸 · 저장 · 기록 시작 / 끝 · 새로고침 · 테스트 플레이 / 멈추기 (되돌리기) · 세이브 · 리플레이 목록 (↑↓ · Enter = 불러오기 / 재생, 세이브를
  고르면 이름 칸이 그 이름) · 불러오기 / 재생 · 결과. 켜고 끄는 규칙은 ImGui 창과 같다 (admin 아래 = 새로고침만, 재생 중 기록 · 테스트 플레이
  꺼짐). 이름 칸은 쓰는 중이 아니면 앱의 이름을 따라간다. 탐색은 0 ~ 전체로 자른다.
- `apps/client/ui/GuiStatsModel` — `makeGuiWorldModel(WorldOpsInfo, 이름)` (nameOk = net::isValidSaveName, 목록 글 = ImGui 창과 같은 글,
  패널 op 번호 = client::WorldOp static_assert).
- `Application::requestWorldOp` — "월드" 창의 요청 처리 (테스트 플레이 전 자동 저장 → worldOp) 를 함수로 빼서 ImGui 창 · 패널이 같이 부른다
  (동작 그대로). 의도 WorldOp (저장 · 기록 시작은 이름을 다시 검사하고 m_worldPanel.name 에) · WorldName (Ctrl+S 와 같은 이름).
- `StudioWorkspace` — 월드 (15) 는 도구 그룹의 편집 뒤 탭. 옛 .guidock 은 프리셋으로.
- ADR-0185, 문서: TASK_REGISTRY (R4-06 Partial · 합계 일부 10), CURRENT_STATUS, UI-R4, FEATURE_MATRIX 22, MIGRATION_GUIDE 4b-7, 17-SOURCE-MAP.

**왜** — 사용자 요청 ("다음 개발 진행") — UI-R4 중 막히지 않은 것. 프로젝트 안 작업 공간에서 테스트 플레이 · 멈춤은 단축키로만 됐고 세이브 ·
리플레이는 할 곳이 없었다.

**검증** (Windows MSVC, 2026-11-28)

- `unit_client` "graphics ui dock workspace" 19 케이스 (2717 단언): world panel — 자리 (편집 뒤) · 월드 없음 = 꺼짐 · 상태 · 목록 글 · 저장 ·
  기록 시작 · 새로고침 · 테스트 플레이 · 이름 → WorldName · 틀린 이름 = 저장 꺼짐 · 세이브 고르기 → 이름 · 불러오기 · ↓ 리플레이 → Enter 재생 ·
  재생 중 탐색 9999 → 608 · 정수 아님 = 안 보냄 · 재생 중 기록 · 테스트 플레이 꺼짐 · 기록 끝 · 테스트 플레이 멈추기 · 역할 = 새로고침만 · 목록에서
  사라지면 놓기 / app (local server) — 월드 탭 → 테스트 플레이 → 서버 mode 3 · 상태 "테스트 플레이" → 멈추기 → mode 0.
- `client_graphicsui_world_headless` — "그룹 4 · 패널 15". Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외 —
  studio_gui_smoke 는 건너뜀, 전과 같다), check_includes 835 파일 0 위반.

**남은 일** — 탐색 슬라이더 (Core Slider + 끄는 동안의 값), 장면 / 게임 Viewport 분리 (R4-02), "게임" 창, 실제 창 QA.

## 2026-11-28 — GraphicsUI 통합 UI-R3-09 ✅: 작업 공간 스크립트 프로파일 — 표들을 한 가상 목록으로 (ADR-0184)

**무엇을**

- `editor/gui/RunPanels` — `ScriptProfilePanel`: 제목 · 가상 목록 (구역 머리 · 열 머리 · 줄 · 안내). 첫 열 (시스템 · 함수 자리) 은 남은
  폭, 나머지는 76 px — 좁으면 오른쪽 열이 잘린다. 줄 고르기 · ↑↓ · Ctrl / Cmd+C = 그 줄을 탭으로. 같은 모양 (줄 수) 이면 스크롤 · 고른
  줄이 남고, 바뀐 때만 목록을 다시.
- `apps/client/ui/GuiStatsModel` — `makeGuiScriptProfileModel(ScriptProfileInfo)` — 진단 창 "스크립트 프로파일" 과 같은 표 차례 (서버 ·
  서버 함수 · 엔진 시스템 · 클라이언트 · 클라이언트 함수) · 열 · 자릿수, 꺼짐 · 트랩 줄은 경고색, "표 상한으로 빠진 시스템 N".
- `StudioWorkspace` — 스크립트 프로파일 (14) 은 출력 그룹의 테스트 뒤 탭 (넓은 표). 옛 .guidock 은 프리셋으로.
- UI-R3-09 Done — 진단 창 다섯 (통계 · 네트워크 · 시뮬레이션 · 접속자 · 스크립트 프로파일) 이 모두 작업 공간에. 진행 28 / 81.
- ADR-0184, 문서: TASK_REGISTRY (R3-09 Done · 합계 28 (35 %)), CURRENT_STATUS, UI-R3, FEATURE_MATRIX 25, 17-SOURCE-MAP.

**왜** — 사용자 요청 ("다음 개발 진행") — 진단 창 중 이것만 프로젝트 안 작업 공간에 없었다 (R3-09 마지막).

**검증** (Windows MSVC, 2026-11-28)

- `unit_client` "graphics ui dock workspace" 18 케이스 (2388 단언): script profile — 자리 (테스트 뒤, 앞은 콘솔) · 없음 = 빈 모델 · 표 차례 ·
  열 수 · 자릿수 (30.0 · 100 · 1.500 · 0.0500 · 0.120) · 꺼짐 경고색 · 빠진 시스템 안내 · 함수 몫 80.0 % · 엔진 줄 · 열 자르기 (2000 → 10,
  첫 열 + 3 칸 → 4, 100 → 1) · 줄 고르기 · Ctrl+C 탭 글 · ↓ · 같은 모양 갱신 (고른 줄 남음) · 줄이 줄면 놓기 / app (local server) — 프로파일
  탭에 서버의 엔진 시스템 표가 온다.
- `client_graphicsui_world_headless` — "그룹 4 · 패널 14". Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외 —
  studio_gui_smoke 는 건너뜀, 전과 같다), check_includes 833 파일 0 위반.

**남은 일** — 열 정렬 · 가로 스크롤 (표마다 Core TableView 로 — 지금은 열이 다른 표 다섯을 한 목록에), 실제 창 QA.

## 2026-11-28 — GraphicsUI 통합 UI-R3-09: 작업 공간 실행 · 접속자 패널 — 진단 창과 같은 PanelActions · requestRole (ADR-0183)

**무엇을**

- `editor/gui/RunPanels` — `SimulationPanel` (제목 "월드 · tick" · 정보 줄 (게임 · 개체 · 진행 TPS — 못 따라가면 오류색, 일시정지는 경고색 ·
  틱 ms) · 일시정지 / 재개 · 한 틱 (일시정지 중에만) · 속도 − ×n + (canControl 이 아니면 꺼짐) · 격자 · 자세히 (켬 / 끔) · 월드 맞춤 · 줌 ·
  선택 글 · 선택 해제) — 의도 `Simulation` (value = SimAction). `PlayersPanel` (내 역할 · 접속자 줄 "이름 #번호 (나)" | 역할 (키 = clientId,
  ↑↓) · 안내 · 역할 단추 5 (지금 역할 강조 · 줄 수 있는 역할만) · 최근 결과) — 의도 `SetRole`.
- `apps/client/ui/GuiStatsModel` — `makeGuiSimulationModel(PanelInputs)` · `makeGuiPlayersModel(PlayersInfo)` (roleLabel · canAssignRole —
  서버와 같은 규칙). Application 은 Simulation 의도를 그 frame 의 PanelActions 에 합쳐 (`addSimAction`) 진단 창과 같은 applyPanelActions 로,
  SetRole 은 requestRole.
- `StudioWorkspace` — 시뮬레이션 (12) · 접속자 (13) 는 도구 그룹의 통계 뒤 탭. 옛 .guidock 은 프리셋으로.
- ADR-0183, 문서: TASK_REGISTRY (R3-09 비고), CURRENT_STATUS, UI-R3, FEATURE_MATRIX 25, MIGRATION_GUIDE 4b-6, 17-SOURCE-MAP.

**왜** — 사용자 요청 ("다음 개발 진행") — 편집 패널의 남은 것은 대부분 업스트림 (팝업 · 끌어다 놓기 · 여러 줄 글) 을 기다린다. 프로젝트 안
작업 공간에서 실행 속도 · 자세히 · 역할을 바꿀 곳이 없었다 (진단 창은 그리지 않는다).

**검증** (Windows MSVC, 2026-11-28)

- `unit_client` "graphics ui dock workspace" 17 케이스 (2320 단언): simulation · players — 자리 (통계 뒤) · 월드 없음 = 꺼짐 · 모델 글 (TPS
  오류색 · 일시정지) · 단추 → SimAction · 한 틱은 일시정지 중에만 · 선택 해제는 선택이 있을 때만 · canControl 이 아니면 실행 꺼짐 (맞춤은
  그대로) · admin 이 owner · 자기 · player 를 바꿀 수 있는지 (canAssignRole) · ↓ · SetRole (clientId · 역할) · 지금 역할 꺼짐 · 나간 사람 놓기 /
  app (local server) — 실행 탭 → 일시정지 → 세션이 멈춤 → 다시 → 재개 · 격자 켜짐 · 접속자 탭에 나 (owner).
- 처음엔 격자가 켜지지 않았다 — 작업 공간 frame 이 applyPanelActions 보다 먼저라 바로 쓴 값을 frame 처음 값이 덮었다. 의도를 그 frame 의
  PanelActions 에 합치게 고쳤다 (ADR-0183 결정 1).
- `client_graphicsui_world_headless` — "그룹 4 · 패널 13". Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외 —
  studio_gui_smoke 는 건너뜀, 전과 같다), check_includes 833 파일 0 위반.

**남은 일** — 스크립트 진단 창, 실제 창 QA.

## 2026-11-27 — GraphicsUI 통합 UI-R3-05: 작업 공간 콘텐츠 패널 — 장면 옆 문서 탭, Prefab 폼 · 검사 · 적용 (ADR-0182)

**무엇을**

- `editor/ContentItems` — ImGui 콘텐츠 창 파일의 익명 이름공간에 있던 contentItems (옛 itemsOf) · currentContentText (옛 currentTextOf) ·
  contentRawOf · scriptFileOf · scriptSourceOf 를 ImGui 없는 곳으로 옮겼다 (동작 그대로 — ImGui 창도 이것을 부른다).
- `editor/gui/ContentPanel` — 종류 단추 (규칙 · 행동 · Prefab · 트리거 · 스크립트) · 오버레이 수 · 왼쪽 (거르기 · 목록 — 팩별 묶음 머리 ·
  "●" 오버레이 · ↑↓ · 새 id + 새 항목) · 오른쪽 (제목 — 새 항목 / 월드 오버레이 / 팩 원본 · 고침 · 보기만, 내용 목록, 안내 줄, 값 칸 + 바꾸기 +
  기본값으로, 컴포넌트 빼기 + 더하기 이름 칸, 검사 · 적용 · 고친 것 버리기 · 팩 값으로, 결과 줄). Prefab 은 DataForm `prefabForm` 섹션을
  인스펙터와 같은 "이름 | 값" 줄로 (기본값은 흐리게 "(기본)") — 값 → `parseFieldText` → `setFormField`, `resetFormField`,
  `removePrefabComponent` · `addPrefabComponent` 로 고친 JSON 을 고치는 글에. 그 밖의 종류는 내용 줄 읽기만. 다시 불러오기 규칙은 ImGui
  창과 같다 (보낸 것이 받아들여짐 · 고치지 않은 채 남이 바꿈 · 없어짐).
- `apps/client/ui/GuiContentModel` — `makeGuiContentView` (패널이 고른 종류 · id 로: contentItems → groupByPack, 지금 값 · 오버레이 ·
  요약 줄 (`contentSummaryLines` — ImGui 요약과 같은 내용), 역할, 카탈로그 · 더할 컴포넌트, 콘텐츠 거절) · `runGuiContentIntent`
  (checkContentEdit · editContent · contentEditValue · contentTemplate).
- `InspectorPanel::kindText` 를 공개 (콘텐츠 패널의 안내 줄이 같이 쓴다). `WorkspaceIntent` — ContentCheck · ContentApply · ContentRevert ·
  ContentNew, `text`.
- `StudioWorkspace` — 콘텐츠 (id 11) 는 장면 옆 문서 탭 (모든 프리셋, 앞은 장면 — 크기 맞추기 전에 장면을 고른다). 옛 .guidock 은 프리셋으로.
- ADR-0182, 문서: TASK_REGISTRY (R3-05 Partial · 합계 일부 10), CURRENT_STATUS, UI-R3, FEATURE_MATRIX 11, MIGRATION_GUIDE 4b-5, 17-SOURCE-MAP,
  29-STUDIO-UI.

**왜** — 사용자 요청 ("다음 개발 진행") — 편집 (툴) 다음. 프로젝트 안 작업 공간에서 콘텐츠를 볼 · 고칠 곳이 없었다. GraphicsUI 글 칸은 한
줄이라 첫 조각은 폼으로 고칠 수 있는 Prefab 만 고치고 나머지는 읽기만.

**검증** (Windows MSVC, 2026-11-27)

- `unit_client` "graphics ui dock workspace" 16 케이스 (2097 단언): content panel — 자리 (장면 옆, 앞은 장면) · 프로젝트 밖 · 묶음 머리 · ● ·
  고르기 → 다음 보기에서 불러오기 · 요약 · 폼 줄 (set / 기본) · maxSpeed 3.25 · 100 → 64 · "fast" 오류 · Esc · bool Space · 기본값으로 ·
  컴포넌트 빼기 · "sens" → ai.sensor · 검사 의도 · 여러 줄 결과 · 적용 → 받아들여지면 다시 불러오기 · 남이 바꾸면 따라가기 · 고친 것 버리기 ·
  팩 값으로 · 새 항목 (openItem · 버리면 놓기) · 거르기 (머리 없음) · ↓ · 없어진 id 놓기 · 규칙 읽기만 · 보기만 역할 / app (local server
  ecosystem_small) — 콘텐츠 탭 → "eco.rabbit" 거르기 → 고르기 → core.movement.maxSpeed 7.25 → 적용 → 서버 오버레이에 7.25 · 결과 "보냈습니다"
  → 팩 값으로 → 오버레이 없음.
- `client_graphicsui_world_headless` — "그룹 4 · 패널 11". ImGui 콘텐츠 창 시험 (unit_editor) 그대로 통과.
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외 — studio_gui_smoke 는 건너뜀, 전과 같다), check_includes 831
  파일 0 위반.

**남은 일** — 여러 줄 JSON (규칙 · 행동 · 트리거) · 트리거 폼 · 그래프 · 스크립트 편집기 · 저장 · 새 스크립트 (여러 줄 글 칸 · 팝업 — 업스트림),
실제 창 QA.

## 2026-11-27 — GraphicsUI 통합: 작업 공간 편집 (툴) 패널 — 툴 단추 · 배치 Prefab · 붓, 상태는 Editor 그대로 (ADR-0181)

**무엇을**

- `editor/gui/ToolPanel` — ImGui "편집" 창 (drawEditorPanel) 과 같은 일을 고정 트리로: 제목 ("툴: 배치 (3)" · "— 보기만") · 툴 단추 5 개
  (지금 툴 = 강조, 역할로 못 쓰는 툴 꺼짐) · 툴 안내 · 거르기 칸 · 가상 목록 (배치 = 팩별 묶음 머리 + Prefab, 지형 = 머티리얼) · 값 줄
  (끌기 간격 0.5 칸 눈금 0.5 ~ 8 · 붓 반지름 0 ~ 8, − 값 +) · 켜고 끄기 (격자 맞춤 · 붓 모양) · 되돌리기 | 다시 (이름 = 무엇을) · 명령 수
  · 최근 거절 사유. 줄 누르기 · ↑↓ (머리 건너뜀) · 거르기 Enter (첫 Prefab) = 바로 설정, Ctrl+Z · Y = edit.undo · redo.
- `apps/client/ui/GuiToolModel` — `makeGuiToolView` (Editor 의 툴 · 설정 · 기록 · 통계 · 사유, toolAllowed · anyEdit, 콘텐츠 Prefab 을
  groupByPack 으로 한 번 · 머티리얼) · `applyGuiToolSettings` (범위를 다시 잘라 Editor::settings). Application 은 의도 SelectTool
  (toolAllowed → Editor::setTool) · ToolSettings 를 처리.
- `WorkspaceIntent` — SelectTool · ToolSettings, `ToolSettingsValues tools`.
- `StudioWorkspace` — 편집 (id 10) 은 도구 그룹, 인스펙터 바로 뒤 탭 (모든 프리셋). 옛 .guidock 은 프리셋으로.
- ADR-0181, 문서: TASK_REGISTRY (R3-03 비고), CURRENT_STATUS, UI-R3, FEATURE_MATRIX 10, MIGRATION_GUIDE 4b-4, 17-SOURCE-MAP, 29-STUDIO-UI.

**왜** — 사용자 요청 ("다음 개발 진행") — 프로젝트 안 작업 공간은 ImGui 셸 (툴바 · "편집" 창) 대신 그리므로 툴 · 배치 Prefab · 붓을 정할
곳이 없었다. 인스펙터 (R3-03) 다음.

**검증** (Windows MSVC, 2026-11-27)

- `unit_client` "graphics ui dock workspace" 15 케이스 (1730 단언): tool panel — 자리 (인스펙터 뒤 탭, 앞은 인스펙터) · 프로젝트 밖은 꺼짐 ·
  선택 툴 (목록 · 값 줄 꺼짐, 수 줄) · 툴 단추 → SelectTool · 묶음 2 개 = 머리 줄 · 줄 누르기 · ↓↑ 머리 건너뜀 · 끝에서 그대로 · Ctrl+Z · Y ·
  거르기 (대소문자 무시, 묶음 하나 = 머리 없음, Enter = 첫 Prefab, 맞는 것 없음) · 간격 2.0 → 2.5 · 0.5 · 8.0 자르기 · 격자 맞춤 (설정 전부를
  싣는다) · 되돌리기 / 다시 꺼짐 · 지형 머티리얼 · 반지름 0 (한 칸) · 그대로면 보내지 않음 · 8 · 붓 모양 · 보기만 역할 / app (local server
  ecosystem_small) — 편집 탭 → 배치 툴 단추 → `Editor::tool() == Place` → 다른 Prefab 줄 → `settings().prefab` → + → 간격 +0.5 → 격자 켬
  → 선택 툴.
- `client_graphicsui_world_headless` — "그룹 4 · 패널 10".
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외 — studio_gui_smoke 는 건너뜀, 전과 같다), check_includes 825
  파일 0 위반.

**남은 일** — 콘텐츠 창 (Rule · Behavior · Prefab — FEATURE_MATRIX 11), 슬라이더 끌기 (GUI-UP-03 뒤), 실제 창 QA.

## 2026-11-27 — GraphicsUI 통합 UI-R3-03: 작업 공간 인스펙터 — 속성 표 + 편집 줄, 값 검사는 DataForm (ADR-0180)

**무엇을**

- `editor/gui/InspectorPanel` — ImGui "인스펙터" 창과 같은 원천을 DataForm 섹션으로 보인다. 고정 트리: 제목 ("eco.rabbit #42 외 N" ·
  "보기만") · 속성 표 (가상 목록 — Prefab 에서 뺀 컴포넌트 · 섹션 머리 (접기, "(서버)", "● Prefab 과 다름 / 더함") · 필드 "이름 | 값"
  (오버라이드 = 경고색, 읽기만 = 흐리게)) · 안내 줄 (종류 · 범위 / 오류 / 더하기 후보) · 값 칸 + 적용 · 컴포넌트 빼기 + Prefab 값으로
  (되살리기 · Prefab 처럼) · 더하기 이름 칸 + 더하기. 값 글자 (`fieldText` — 각도는 도, 좌표 "x, y") → `parseFieldText` → DataForm
  `setFormField` (범위 자르기 · 정수 반올림 · 검증) 를 통과한 값만 의도 SetField. 바꾸지 않은 글은 보내지 않는다. bool = Space · 두 번
  누르기, Enter = 값 칸으로, Esc = 지금 값, Ctrl+Z · Y = `edit.undo` · `edit.redo`. 값 칸을 쓰는 중이 아니면 지금 값을 따라간다.
- `apps/client/ui/GuiInspectorModel` — `makeGuiInspectorView` (IEditorHost::components 이름 차례 · core.prefab 제목 · Editor::prefabOverrides
  · 역할 · 더할 수 있는 EditorVisible 이름 · 콘텐츠 Prefab id). Application 은 의도 4 가지를 Editor::setField · addComponent ·
  removeComponent · revertToPrefab 로 (ImGui 창과 같은 호출 — 역할 검사 · 되돌리기 기록 · 여러 개체).
- `WorkspaceIntent` — SetField · AddComponent · RemoveComponent · RevertToPrefab, `component` (stableId) · `json` (검사한 값).
- `TextField` — `setEnabled` (읽기만 필드) · `focusAll` (두 번 누르기 · Enter 로 값 칸).
- `StudioWorkspace` — 인스펙터 (id 9) 는 도구 그룹의 앞 탭 (scene 오른쪽 · scripting 왼쪽 · play 는 오른쪽 한 그룹 — 앞은 콘솔). 옛 .guidock 은 프리셋으로.
- ADR-0180, 문서: TASK_REGISTRY (R3-03 Partial), CURRENT_STATUS, UI-R3, FEATURE_MATRIX, MIGRATION_GUIDE 4b-3, 17-SOURCE-MAP, 29-STUDIO-UI.

**왜** — 사용자 요청 ("다음 개발 진행") — 프로젝트 안 작업 공간에서 고른 개체의 값을 보고 바꾸는 곳. 목록 (R3-02) 다음.

**검증** (Windows MSVC, 2026-11-27)

- `unit_client` "graphics ui dock workspace" 14 케이스: 값 글자 (각도 · 좌표 · bool 말 · 정수 · 개체 참조 읽기만) / 패널 — 줄 10 개 (뺀 것 ·
  머리 · reflect 차례 필드) · 고르기 → 안내 "core.movement.maxSpeed — 수 · 범위 0 ~ 64" · 3.25 → SetField · 100 → 64 (DataForm) · "fast"
  = 오류 · Esc · 바꾸지 않은 Enter = 없음 · 새 값 따라가기 · 좌표 · Space bool · 빼기 · Prefab 값으로 (오버라이드 없으면 꺼짐) · 되살리기 ·
  접기 · ↓ · Ctrl+Z · Y · 더하기 (후보 2 → 하나) · 보기만 · 선택 없음 / app (local server ecosystem_small) — 토끼를 골라 패널로 maxSpeed
  3.75 → 서버 값이 바뀜 → 목록에서 Ctrl+Z → 원래 값.
- `client_graphicsui_world_headless` — "그룹 4 · 패널 9".
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외 — studio_gui_smoke 는 건너뜀, 전과 같다), check_includes 821 파일 0 위반.

**남은 일** — 콤보 (Prefab · 행동 id) · 슬라이더 끌기 · 개체 참조 고르기 (GUI-UP-03), Prefab 으로 만들기 (Object → Prefab — 아직 ImGui),
편집 (툴) 창 · 콘텐츠 창.

## 2026-11-27 — GraphicsUI 통합 UI-R3-02: 작업 공간 목록 (Hierarchy) 패널 — HierarchyService 그대로, 일은 의도로

**무엇을**

- `editor/gui/HierarchyPanel` — ImGui "목록" 창과 같은 서비스 (parseHierarchyQuery · buildHierarchy): 그룹 머리 (▾ · ▸ · 맞은 수) · 펼친 그룹의 개체
  (들여쓰기) · 그룹 없는 개체, 가상 목록 (키 = netId · 그룹은 위 비트), 상태 줄 ("개체 N / M (관심 영역 안) · 선택 K"), 검색, 그룹 이름 · 묶기
  · 빼기 (선택 · 이름이 있을 때만 — ImGui 와 같다). 누르기 = 그것만, Ctrl · Cmd+누르기 = 더하기 · 빼기, 같은 줄을 20 frame 안에 다시 = 카메라
  맞추기 (호스트 frame 차례 — 결정적), 머리 = 접기 · 펴기, ↑↓ (개체만) · F · Enter · Delete (편집 권한).
- 보기 `HierarchyView` (빌린 줄 · EditorGroups · 콘텐츠 · 선택 — 그 frame 동안) → 배치 때 자기 줄로. 의도 `WorkspaceIntent` 6 가지 (SelectEntities ·
  FocusSelection · DeleteSelection · GroupSelection · UngroupSelection · ToggleGroup) → Application 이 Editor · IEditorHost (ImGui 창과 같은 호출).
  editor/gui 는 나머지 editor/ · core 를 직접 쓰지 않는다 (entities = u32).
- `DockWorkspace` — 수정자 키 (Ctrl · Shift · Alt · Super) 이벤트는 모든 패널 호스트로 (포커스가 없는 패널의 Ctrl+누르기).
- `StudioWorkspace` — 목록 (id 8, "목록") 은 scene · play 에서 장면 왼쪽, scripting 에서 도구 그룹의 탭. 장면 양옆 80 % 씩. 옛 .guidock 은 프리셋으로.
- `PanelKit` — `commitTree` · `keyDown` 을 모았다 (StudioPanels 의 사본 삭제).
- 문서: TASK_REGISTRY (R3-02 Partial), CURRENT_STATUS, UI-R3, FEATURE_MATRIX, MIGRATION_GUIDE 4b-2, 17-SOURCE-MAP.

**왜** — 사용자 요청 ("다음 개발 진행") — 프로젝트 안 작업 공간 (ADR-0179) 에 편집 창을. 첫째가 목록.

**검증** (Windows MSVC, 2026-11-27)

- `unit_client` "graphics ui dock workspace" 12 케이스 (887 단언): 목록 — 프로젝트 없음 안내 · 서비스 줄 5 (글 · 들여쓰기) · 상태 · 누르기 =
  {1} · 다시 = 맞추기 · 콘솔에 포커스인 채 Ctrl+누르기 = {1, 2} · 머리 = 접기 의도 → 접힌 줄 4 · ↓ · F · Delete · 묶기 (이름 없으면 꺼짐) · 빼기 ·
  검색 (#2 · rabbit) / app (local server ecosystem_small) — 목록에 실제 개체, 누르면 편집 호스트의 선택이 그 개체 / 기존 시험은 패널이 는 배치로.
- `client_graphicsui_world_headless` — "그룹 4 · 패널 8", 이제 `--safe-mode` (사용자의 지금 레이아웃에 따라 프리셋 · 그룹 수가 달라지던 것 — 이 PC 는 scripting 이라 실패했다).
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외), check_includes 817 파일 0 위반.

**남은 일** — 맥락 메뉴 (그룹 지우기 · 이것만 선택 — GUI-UP-03), 10 만 행 측정 (R9-03), 인스펙터 (R3-03).

## 2026-11-27 — GraphicsUI 통합 UI-R4-01 과도기: 프로젝트 안의 작업 공간 — 통과 장면 패널 (ADR-0179)

**무엇을**

- 사용자 결정 (1번 — 과도기 경로로 먼저). 조사: ImGui 셸은 장면을 텍스처로 그리지 않고 월드를 창 전체에 먼저 그린 뒤 DockSpace 가운데 노드를
  통과 (PassthruCentralNode) 로 둔다 — 같은 모델로 했다 (렌더러 · 카메라 · 월드 그리기는 그대로).
- `DockWorkspace::setPassthrough` — 그 패널이 활성인 그룹의 내용 칸 · 창 전체 바탕을 칠하지 않는다. `wantsPointer` (작업 공간 위이고 통과 칸 밖,
  분할선, 끄는 중) · `wantsKeyboard` (포커스 패널이 통과가 아니다).
- `ScenePanel` (id 7 "장면") — 프로젝트 안에서는 그리지 않음, 홈에서는 안내. `PanelContext::inWorld` — 정보의 단추가 "기존 UI 로".
  `StudioWorkspace::setInWorld`. 프리셋을 장면 가운데로 다시 — scene = 장면 | 도구 (단축키 · 통계 · 정보), 아래 출력 (콘솔 · 빌드 · 테스트),
  scripting = 도구가 왼쪽, play = 장면 | 나머지 전부. 장면 쪽 76 % · 72 % (분할 토큰이 개정에 묶여 하나씩 다시 배치하며).
- Application — `guiWorldActive` (`--ui graphicsui` 의 기본 · F1 로 숨김), 프로젝트 안이면 ImGui 셸 · 창들 (`m_panels.visible` 14 곳 → `shellVisible`)
  · 개발자 진단 창 대신 `guiWorldFrame` (작업 공간을 같은 `guiWorkspaceFrame` 으로). 입력: `setCapture` 에 작업 공간의 뜻을 더한다 (ImGui 와 같은
  자리 · 지난 frame 배치). "기존 UI 로" (Home 의도 — 프로젝트 안) · 명령 `view.graphicsui-workspace` 로 오간다. 홈의 "기존 UI 로" 는 프로젝트 안도
  끈다. `ensureGuiWorkspace` (홈을 거치지 않은 실행 — 측정기를 만든다). 단축키 막기는 프로젝트 안 작업 공간의 글자 칸도. 첫 그리기 로그 한 줄.
- 패널 목록이 바뀌어 옛 .guidock 은 프리셋으로 (ADR-0178).
- ADR-0179 · refactor 문서 (TASK_REGISTRY R4-01 Partial · R3-07 · 08 남음 갱신, CURRENT_STATUS, UI-R3 · UI-R4, MIGRATION_GUIDE 4c) · 29-STUDIO-UI ·
  17-SOURCE-MAP.

**왜** — 사용자 요청 ("1번으로 진행") — 빌드 · 테스트 패널을 프로젝트 안에서 쓰게. 목표 경로 (외부 텍스처 GUI-UP-02) 를 기다리지 않는다.

**검증** (Windows MSVC, 2026-11-27)

- `unit_client` "graphics ui dock workspace" 11 케이스 (752 단언): 장면 통과 — 홈이면 칠하고 가져감, 프로젝트 안이면 장면 칸 위 FillRect 0 개 ·
  장면 패널 그리기 없음 · 포인터 · 키를 가져가지 않음 · 패널을 누르면 키를 가져가고 장면을 누르면 돌려줌 · 끄는 중엔 장면 위도 · 배율 2 / app
  (local server ecosystem_small, --ui graphicsui) — 셸 DockSpace 를 만들지 않음 · 장면 칸 위 마우스 = 게임 (downstream mouseCaptured 거짓) ·
  도구 위 = 가로챔 · "기존 UI 로" → ImGui 셸 · 명령으로 다시 / 기존 시험은 장면 가운데 배치로.
- 새 CTest `client_graphicsui_world_headless` (`SandboxClient --headless --ui graphicsui --world ecosystem_small` — "그룹 3 · 패널 7").
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 101 / 101 (project_doctor 제외).

**남은 일** — 편집 창 (Hierarchy · 인스펙터 · 편집 · 콘텐츠 — R3-02 · 03) 을 작업 공간으로 (지금은 "기존 UI 로"), 메뉴 · 툴바 · 팔레트 (GUI-UP-03),
실제 창 QA (장면 칸 클릭 · 카메라 · 편집 도구), 목표 경로 (장면 렌더 타깃 — GUI-UP-02 · R1-10).

## 2026-11-27 — GraphicsUI 통합 UI-R3-08 · 09: 작업 공간 테스트 패널 · 통계 패널 (값 모델)

**무엇을**

- `TestPanel` (R3-08 일부) — 클라이언트 (1 ~ 4) · 지연 (±10 ms) · 흔들림 (±5 ms) · 손실 (±0.5 %) 의 − 값 + (ImGui 창과 같은 범위 — 의도
  `WorkspaceIntent::Kind::TestPlan` → Application 의 m_testPanel, studio.test-start 가 applyTestPanel 로 계획에), 서버 + 클라이언트 시작 · 모두
  끝내기 (studio.test-start · stop), 프로세스 목록 (ImGui 와 같은 글 `processLine` · 로그 경로는 툴팁 대신 줄 오른쪽). 도는 동안 값 · 시작 꺼짐,
  끝내기는 도는 동안만. 값 모델 `TestPanelModel` (`TestProcess::operator==` 추가).
- `StatsPanel` (R3-09 일부) — 프레임 시간 막대 · 줄 (CPU · GPU 패스 · 그리기 · 디바이스 · 네트워크 · 폰트). 값 모델 `StatsModel` 은
  `apps/client/ui/GuiStatsModel` (`makeGuiStatsModel`) 이 진단 창 (DebugPanels "통계" · "네트워크") 과 같은 입력 · 같은 글로 — 작업 공간이 열린
  동안만 만든다. 홈에서도 쓸 수 있는 첫 진단 패널.
- `StudioWorkspace` — 테스트 (id 5, 콘솔 옆 탭) · 통계 (id 6, 단축키 옆 탭). 프리셋에서 각 그룹의 앞 탭은 그대로 (단축키 · 콘솔).
- `WorkspaceIntent::of(...)` — 필드가 늘어도 부분 집합 초기화가 되지 않게 (GCC · Clang -Wmissing-field-initializers).
- 문서: TASK_REGISTRY (R3-08 · 09 Partial), CURRENT_STATUS (다음 = 프로젝트 안의 작업 공간 — R4-01 결정 필요), UI-R3, FEATURE_MATRIX,
  17-SOURCE-MAP.

**왜** — 사용자 요청 ("다음 개발 진행") — UI-R3 의 즉시 · 어댑터 패널 (테스트 · 통계).

**검증** (Windows MSVC, 2026-11-27)

- `unit_client` "graphics ui dock workspace" 9 케이스 (618 단언): 테스트 패널 — 프로젝트 없음이면 꺼짐 · 클라이언트 4 에서 멈춤 · 지연 +10 ·
  손실 0 아래로 안 감 · 시작 의도 · 도는 중 목록 2 줄 (글) · 값 꺼짐 · 끝내기 의도 / 통계 — 진단 입력 → 머리 글 "60 fps · 프레임 16.67 ms" ·
  막대 10 · 줄 5 (CPU · 월드 1.25 ms …) · 패널 목록 5 줄 · 막대 10 개 / app — 홈에서 통계 막대가 찬다 · 테스트 꺼짐 / 기존 시험은 탭이 늘어난
  배치로.
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 100 / 100 (project_doctor 제외), check_includes 815 파일 0 위반.

**남은 일** — 프로젝트 안에서 작업 공간 (R4-01 — 표시 길 결정), 시뮬레이션 · 접속자 · 스크립트 진단 창 (R3-09 나머지), Hierarchy (R3-02).

## 2026-11-27 — GraphicsUI 통합 UI-R3-06 · 07: 작업 공간 콘솔 마무리 (수준 · 지우기 · 복사), 빌드 패널 (값 모델)

**무엇을**

- `ConsolePanel` (R3-06 ✅) — 수준 단추 (전부 → 경고 이상 → 오류만, ImGui 콘솔의 consoleLineLevel 과 같은 머리 규칙 — `lineLevel`), 지우기
  (그때의 recentTotal 앞 줄을 숨긴다 — 로그는 그대로), 복사 (거른 줄 전부), 빈 목록 안내를 ImGui 와 같게. 단추는 `kit::bindButton`.
- `BuildPanel` (R3-07 일부) — 프로필 ‹ › (WorkspaceIntent::SelectProfile → Application 의 m_buildPanel.profileIndex — ImGui "빌드" 창과
  같은 상태) · 검사 · 빌드 (명령 studio.check · studio.build) · 빌드 중 · 마지막 보고 줄 (`reportLines` — ImGui 창과 같은 내용 · 차례, 가상
  목록). 프로젝트가 없거나 빌드 중이면 단추를 끈다. 값 모델 `BuildPanelModel` (비교 가능 — `BuildReport::operator==` 추가) 을 Application 이
  frame 마다 setModel, 바뀐 보고만 줄을 다시 만든다.
- `StudioWorkspace` — 빌드 패널 (id 4, "빌드") 을 어느 프리셋이든 콘솔 옆 탭으로. 패널 목록이 바뀌어 옛 .guidock 은 복원이 거절 →
  .broken + 프리셋 (ADR-0178 의 규칙대로).
- `PanelKit` — `bindButton` · `visualOf` · `disabledButton`. `WorkspaceIntent::value`.
- 문서: TASK_REGISTRY (R3-06 Done · R3-07 Partial), CURRENT_STATUS, UI-R3 (프로젝트 안의 패널 — R4-01 뒤), FEATURE_MATRIX, MIGRATION_GUIDE
  (값 모델 패널), 17-SOURCE-MAP.

**왜** — 사용자 요청 ("다음 개발 진행") — UI-R3 의 즉시 · 어댑터 패널. 빌드는 프로젝트가 있어야 쓰는데 GraphicsUI 작업 공간은 아직 홈에서만
연다 (프로젝트 안은 Viewport 합성 R4-01 뒤) — 그래서 패널 · 명령 · 보고를 값 모델로 먼저 옮기고 시험한다 (Partial).

**검증** (Windows MSVC, 2026-11-27)

- `unit_client` "graphics ui dock workspace" 7 케이스 (489 단언): 콘솔 수준 셋 · 복사 줄 수 · 지우기 뒤 새 줄 / 빌드 패널 — 프로젝트 없음이면
  꺼짐 · 보고 4 줄 (요약 · 그룹 · 오류 · 경고 색) · 검사 · 빌드 의도 · 프로필 ‹ › 감기 · 빌드 중 꺼짐 · 통과 보고 (패키지 · digest 16 자) /
  기존 시험은 패널이 늘어난 배치로 (그룹 수 대신 같은 그룹인가로).
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 100 / 100 (project_doctor 제외), check_includes 813 파일 0 위반.

**남은 일** — 프로젝트 안에서 작업 공간 (R4-01), 테스트 (R3-08) · 통계 (R3-09) · Hierarchy (R3-02) 패널.

## 2026-11-27 — GraphicsUI 통합 UI-R2-07: 작업 공간 배치 저장 · 복원 (ADR-0178) — 레이아웃 이름별 .guidock, ini 는 변환 없이 프리셋

**무엇을**

- `LayoutService` — 같은 이름의 `studio/layouts/<이름>.guidock` (DockLayout 저장 바이트): `loadDock` (없음 = nullopt, 크기 · "GUIDOCK" 머리
  글자가 틀리면 `.guidock.broken` + 경고), `saveDock` (같은 바이트면 안 씀 · 이름이 바뀌면 씀), `quarantineDock` (복원이 거절한 파일을 옆으로),
  `dockFileFor`, `isDockBytes`, `names()` 가 두 형식의 이름을 합친다. 안전 모드는 읽지도 쓰지도 않는다. 깨진 파일 옮기기를 `moveAside` 로
  모았다 (ini 경고 글은 그대로). `kMaxDockBytes` = GraphicsUI `dock_layout_byte_limit` (editor/gui 의 static_assert).
- `StudioWorkspace::applyPreset` — scene (정보 | 단축키, 아래 콘솔) · scripting (단축키 | 정보, 아래 콘솔) · play (정보 | 콘솔 + 단축키 탭),
  그 밖의 이름 = scene. 처음 한 그룹 배치 바이트에서 시작 (`resetLayout` 대신).
- `DockWorkspace::interacting` (탭 누름 · 끌기 · 분할선).
- Application — 작업 공간을 열 때 지금 레이아웃 이름의 배치를 읽는다 (처음 · 이름이 바뀐 뒤): 있으면 restore, 거절이면 quarantine + 프리셋,
  없으면 `presetFor(이름)` 의 프리셋 (그 이름의 ini 가 있으면 "옮기지 않는다" 한 줄). 저장은 frame 뒤 개정이 바뀌고 끄는 중이 아닐 때 ·
  Shutdown 때 — 열고 처음 배치한 개정은 기준만 (열기만으로는 파일을 만들지 않는다). "배치 초기화" = 그 이름의 프리셋.
- ADR-0178 · refactor 문서 (TASK_REGISTRY R2-07 Done, CURRENT_STATUS, UI-R2, MIGRATION_GUIDE 3장) · 25-STUDIO-ARCHITECTURE · 17-SOURCE-MAP.

**왜** — 사용자 요청 ("다음 개발 진행") — UI-R2-07. 작업 공간의 배치가 다시 열거나 다음 실행에 기본으로 돌아갔다.

**검증** (Windows MSVC, 2026-11-27)

- `unit_editor` "레이아웃: GraphicsUI 작업 공간 배치 (.guidock)" — 머리 글자 · 크기, 저장 · 같으면 안 씀, 이름별 · 목록 합치기, 깨진 파일 옮기기,
  거절 옮기기 뒤 다시 씀, 안전 모드.
- `unit_client` "studio workspace presets" — 셋의 모양 · 모르는 이름 = scene. app (LayoutService 를 임시 폴더로): 열기만으로는 파일 없음 →
  끄는 동안 안 씀 → 놓으면 default.guidock → 다음 실행에 같은 배치 → 다른 판 바이트는 .broken + 프리셋.
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 100 / 100 (project_doctor 제외).

**남은 일** — GraphicsUI 레이아웃 창 (고르기 · 다른 이름으로 — R2-04 메뉴와), 패널 열림 목록 (닫기 · 열기가 생기면), ImGui ini 정리 (UI-R10).

## 2026-11-27 — GraphicsUI 통합: 브랜치 코드의 부분 집합 초기화를 모든 필드로 (GCC · Clang -Werror 대비)

**무엇을** — `ComponentSpec{parent, type, key}` (필드 4) · `TextEdit{action, utf8}` (필드 4) · `MouseButtonDown{button, position}` (필드 3) 를
모든 필드로 (uihost/DocumentView · editor/gui/StudioHomeScreen · tests/unit/uihost 둘 · tests/unit/client/test_gui_studio_home). 동작은 같다.

**왜** — CI 의 GCC 13 · Clang 19 는 -Wextra -Werror 라 -Wmissing-field-initializers 가 실패가 된다 (v0.11 ~ 12 에 여러 번 — MSVC /WX 는 잡지
못한다). 이 브랜치는 아직 PR · CI 를 거치지 않았다 (Linux · macOS 확인은 리팩터링을 마친 뒤 — 사용자 요청) — 그때 왕복을 줄인다.

**검증** — Debug · /WX 빌드, 전체 CTest 100 / 100 (project_doctor 제외). GCC · Clang 실제 빌드는 CI 에서 (로컬에 없음).

**남은 일** — 없음 (CI 를 열 때 다시 본다).

## 2026-11-27 — GraphicsUI 통합 UI-R2-05: Dock 작업 공간 (ADR-0177) — DockLayout + 패널마다 UiHost, 첫 패널 정보 · 단축키 · 콘솔

**무엇을**

- `editor/gui/DockWorkspace` — GraphicsUI `DockLayout` (그리기 없는 모델) 위의 작업 공간. 패널 = IUiScreen 하나 = UiHost 하나 (자기 트리 ·
  입력 · 포커스), 그룹의 활성 탭만 배치 · 그린다. 크롬 (배경 · 탭 줄 · 탭 · 분할선, 포커스 탭 강조선) 과 끌기 미리보기는 그리기 명령 묶음
  (UI 단위, 토큰 색). 입력: 탭 누르기 = 고르기, 6 단위 넘게 끌면 옮기기 (놓을 자리: 탭 줄 = 그 탭 앞 · 뒤, 그룹 내용 가장자리 25 % = 위 ·
  아래 · 왼쪽 · 오른쪽 분할, 가운데 = 그 그룹의 탭, 자기 자리는 거절), 분할선 끌기 = 비율 (개정에 묶인 토큰 — 다시 배치해 같은 차례로
  이어 끈다), Esc · 창 포커스 잃음 = 끌기 취소, Ctrl+PageUp · PageDown = 그룹 안 탭 순회. 내용 영역의 포인터 · 휠 = 그 패널 (내용 원점
  기준 좌표 — 누른 패널이 뗄 때까지 잡는다), 키 · 글자 = 포커스 패널, IME 자리 = 패널 캐럿 + 원점. `save` · `restore` (GUIDOCK 바이트).
- `editor/gui/StudioPanels` — `ConsolePanel` (log::recentLines · 순번 키 · 바뀔 때만 다시 읽기 · 가상 목록 · 거르기 · 따라가기 · ↑↓ Home End
  · 고른 줄 복사 Ctrl/Cmd+C · 수준 색), `ShortcutPanel` (CommandService 검색 · ↑↓ · Enter = 실행 의도 · 꺼진 명령 흐리게 · 단축키 · 키 힌트),
  `InfoPanel` (판 · 테마 · 배율 · 조작 안내 · 홈으로 · 배치 초기화). 일은 `WorkspaceIntent` 로.
- `editor/gui/StudioWorkspace` — 패널 셋 + 기본 배치 (정보 | 단축키, 아래 콘솔) · 배치 초기화 · 테마 · 간격 · 배율 전달.
- 재사용 `editor/gui/TextField` (TextInput + 글자 대상 · 편집 콜백 · 눌러 캐럿 · 그리기 · KeyHook) · `editor/gui/PanelKit.hpp` (토큰 색 · fit ·
  intrinsic · 단추).
- 홈에 "작업 공간" 단추 (`Part::Workspace` · `OpenWorkspace`), `Application::guiWorkspaceFrame` — 크롬 → 패널 (원점 이동) → 미리보기를
  과도기 경로로 (`drawCommands` 추가 — `drawDisplayList` 가 그것을 부른다), 의도: 홈으로 · 배치 초기화 · 명령 실행 (`m_commands.run` — 팔레트와
  같은 길). 앱 단축키 막기는 지금 그리는 GraphicsUI 화면 (설정 → 작업 공간 → 홈) 의 글자 칸 기준으로.
- ADR-0177 · refactor 문서 (TASK_REGISTRY R2-05 Done · R2-08 · R3-06 Partial, CURRENT_STATUS, UI-R2, FEATURE_MATRIX, MIGRATION_GUIDE 1c장) ·
  17-SOURCE-MAP.

**왜** — 사용자 요청 ("Linux · macOS 확인은 리팩토링을 마친 뒤, 다음 단계 개발") — UI-R2-05. UI-R3 패널들이 들어갈 자리.

**검증** (Windows MSVC, 2026-11-27)

- `unit_client` "graphics ui dock workspace" 4 케이스 (266 단언): 기본 배치 · 탭을 그룹 탭으로 끌기 (미리보기) · 탭 고르기 · Ctrl+PageUp/Down ·
  Esc 취소 · 가장자리로 끌어 분할 · 분할선 +120 · 저장 → 초기화 → 복원 · 틀린 바이트 거절 / 옮긴 좌표 클릭 · 포커스 패널의 글자 · IME 자리 ·
  검색 + Enter = 명령 의도 · 배율 2 / 콘솔 로그 줄 · 거르기 · 따라가기 · 복사 / app: 홈 → 작업 공간 → 단축키 패널에서 view.theme-light →
  테마 바뀜 → 홈으로.
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 100 / 100 (project_doctor 제외 — client_graphicsui_home_headless 포함), check_includes 813 파일 0 위반.
- GCC · Clang 전용 경고 점검 — 새 코드의 부분 집합 초기화 (ComponentSpec · TextEdit · MouseButtonDown) 를 모든 필드로.

**남은 일** — 배치 파일 저장 · 프리셋 (R2-07), 콘솔 수준 거르기 · 지우기 (R3-06), 떠 있는 팔레트 (R2-08 — GUI-UP-03), 분리 창 (R2-06 — S-01),
간격 · 크기 토큰, 실제 창 QA (Q-02), Linux · macOS CI (리팩터링을 마친 뒤).

## 2026-11-27 — GraphicsUI 통합 UI-R2-03: Studio 디자인 토큰의 단일 정본 (ADR-0176) — ImGui · GraphicsUI C++ · GXML 이 같은 색

**무엇을**

- 정본 `editor/services/studio_tokens.json` (어두움 · 밝음 · 고대비 × 토큰 19 — 기본 12 + 단추 · 머리 · 입력 파생 7). 값은 옮기기 전
  `editor/ui/StudioTheme.cpp` 의 상수 · 삼항식과 같다.
- `tools/gen_studio_tokens.py` — JSON → `editor/services/StudioTokens.cpp` (커밋, `--check` = CTest `studio_tokens_sync`), `--gcss <테마>` →
  GCSS `:root` 토큰 변수 (선언 16 개 제한이라 블록을 나눈다). `StudioTokens.hpp` — `StudioTheme` · `studioThemeName` · `Rgba8` ·
  `StudioColors` · `studioColors`. `editor::theme::Theme` 은 그 별칭.
- ImGui 테마 (`StudioTheme.cpp`) 가 표를 ImVec4 로 옮겨 쓴다 (상수 · 삼항식 삭제).
- GraphicsUI 홈 (`StudioHomeScreen`) — 하드코딩 색 (파란 강조) 대신 `setTheme` 의 토큰 팔레트 (Studio 의 노란 강조 · 강조 위 글자색 · 단추
  누름 색). Application 이 ImGui 셸의 테마를 넘긴다.
- GXML — `sbx_gxml_core(… THEMES)` 가 테마마다 토큰 변수 + 화면 GCSS 로 컴파일 (`tools/gxml_theme_variant.py` — 함수 이름
  `document_<이름>_<테마>()`). 설정 GCSS 는 `var(--…)` 만. `StudioSettingsScreen::create(theme)` 가 문서를 고르고, 테마가 바뀌면
  Application 이 그 테마로 다시 만든다.

**왜** — 사용자 요청 ("다음 개발 진행") — UI-R2-03. GraphicsUI 화면이 ImGui 와 다른 색 · 테마를 바꿔도 그대로였다.

**검증** (Windows MSVC · Python 3.14.5, 2026-11-27)

- 빌드 로그 "GXML → C++ (studio_settings · dark | light | high-contrast)".
- `unit_client` "studio tokens" — 세 테마의 ImGui 토큰 = 표, 옮기기 전 값 (어두움 바탕 #15171B · 밝음 강조 #8A5A00), 이름 왕복, 홈 · GXML
  설정의 루트 바탕 = 그 테마의 background. app 시험 — 설정에서 밝음 → 설정 화면을 밝음 문서로 다시 만든다. `unit_editor` 93 (ImGui 테마
  시험 포함) 그대로. 헤드리스 실행 그대로.
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 100 / 100 (새 studio_tokens_sync).

**남은 일** — 간격 · 크기 토큰 (R2-05 와 함께), Dock 작업 공간 (UI-R2-05).

## 2026-11-26 — GraphicsUI 통합 UI-R2-02: GXML · GCSS 를 빌드 때 C++ 로 (AOT), uihost::DocumentView, 첫 GXML 화면 "Studio 설정"

**무엇을**

- **컴파일러 벤더링.** `tools/vendor_graphics_ui.py` 가 GXML 컴파일러의 Core 모드 6 파일 (gxmlc · gxml_schema · gxml_core · gcss_syntax ·
  gcss_core · gxml_ir — 순수 Python + 표준 expat) 을 같은 고정 커밋 (fa1e371) 에서 `external/graphics-ui/tools/` 로 가져온다. 그 커밋
  gxmlc.py 의 `compiler_inputs` 와 목록이 다르면 실패한다.
- **`cmake/SbxGxml.cmake` — `sbx_gxml_core(<타깃> NAME … MARKUP … [STYLE …] [MODEL …])`.** 빌드 때 `--compile-core` 로
  `<빌드>/generated/gxml/sandbox/gxml/<이름>.hpp` (SYSTEM include, `SBX_HAS_GXML`). 원본 · 컴파일러 파일이 바뀌면 다시 만든다. 생성물은
  커밋하지 않는다. Python ≥ 3.11 이 없으면 GXML 화면을 빼고 구성 로그에 알린다.
- **`uihost::DocumentView`** — GraphicsUI DocumentSession (자기 트리 · 상태 · 입력) 을 UiHost 와 같은 창 계약으로: 포인터 · 키
  (InputRouting), 배율, 확정 글자 → 누른 TextBox (`editText(id, replace_selection)` — 포커스 조회가 Core 에 없어 pointer down 의 대상으로
  추적), IME 자리 (그 상자의 왼쪽 아래), hitsUi, 통계. 첫 frame 전의 포인터는 버린다.
- **첫 GXML 화면 `editor/gui/StudioSettingsScreen`** — `editor/gui/gxml/studio_settings.{gxml,gcss,model.json}`: 상태 줄 ({Binding status}),
  테마 (어두움 · 밝음 · 고대비), 간격 바꾸기, 개발자 창 켜고 끄기, 닫기 → 의도. 홈에 "설정" 단추. Application 이 의도를 기존 명령
  (`view.theme-*` · `view.developer-panels`) · 간격 행동으로 처리 — ImGui 셸의 보기 메뉴와 같은 길 · 같은 studio.json 저장. 설정이 열린
  동안 홈은 입력 · 그리기를 받지 않는다. 글자 입력 켜고 끄기는 `syncGuiTextInput` 로 모았다.
- **CI** — 다섯 잡에 `actions/setup-python@v5` (3.12) — 러너의 기본 Python 판이 OS 마다 다르다.
- 문서: ADR-0175 (결정은 앞 커밋), MIGRATION_GUIDE 1b (GXML 화면 쓰는 법), UPSTREAM GUI-UP-14 (Tab 포커스 이동 · 편집 콜백의 클립보드가
  비어 있음을 더함), 15 · 17, external/README, DEPENDENCY_CONTRACT.

**왜** — 사용자 요청 ("다음 개발 진행") · 요청 4장 (GXML · GCSS · AOT 우선) — UI-R2-02.

**검증** (Windows MSVC · Python 3.14.5, 2026-11-26)

- 구성: "GXML AOT — Python 3.14.5", 빌드 로그 "GXML → C++ (studio_settings)" · "(test_form)".
- `unit_uihost` 16 (새 DocumentView 3: 시험 폼 — 첫 frame 전 클릭 무시, 글자 칸을 누르면 포커스 · IME 자리 = 상자, 한글 두 글자 확정 →
  값, Backspace, 검증기가 넘는 글자를 거절 → 값 그대로 · 버린 입력, 단추 → 명령 · 포커스가 칸을 떠나면 글자 무시, 배율 2 — 창 좌표 클릭 ·
  IME 자리 × 2, 등록이 모델과 다르면 거절).
- `unit_client` 설정 2: GXML 의 {Binding status} 가 그리기에 나온다 · 단추 다섯 → 의도, **Application**: 홈 "설정" → 설정 화면 → 밝음 →
  `studioTheme() == Light` · 개발자 창 → 바뀜 · 상태 줄 갱신 · 닫기 → 홈.
- 처음 DocumentView 시험의 글자 편집이 값에 들어가지 않았다 — DocumentSession 의 Edit 처리기가 값을 직접 게시해야 한다 (GraphicsUI 예제와
  같다). 시험 모델을 고쳤고 MIGRATION_GUIDE 1b 에 적었다.
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 99 / 99.

**남은 일** — GXML Hot Reload (.guir 다시 읽기) [계획], UI-R2-03 테마 토큰 → GCSS, GUI-UP-14 (GXML 글자 칸의 Tab · 클립보드 · 캐럿).

## 2026-11-26 — GraphicsUI 통합 UI-R2-01: Studio 의 GraphicsUI 화면 = editor/gui (ADR-0175), GXML 도입 방식 결정

**무엇을**

- 새 타깃 **SandboxStudioGui** (`editor/gui/`) — Editor Services · uihost 위의 GraphicsUI Studio 화면. 홈 화면을 옮겼다
  (`apps/client/studio/GuiStudioHome` → `editor/gui/StudioHomeScreen`, 이름 GuiStudioHome · GuiHomeModel · GuiHomeIntent →
  StudioHomeScreen · StudioHomeModel · StudioHomeIntent, 동작 그대로). Application 은 using 선언으로 연결만.
- UI 와 무관한 홈 도우미 (filterRecent · suggestProjectDir · suggestGameId · displayTime) 를 ImGui 파일 (StudioHome.cpp) 에서
  `editor/services/ProjectHome` 로 (동작 그대로). ImGui 홈은 using 선언으로 같은 함수를 부른다.
- 경계: check_includes — editor/gui 하위 경로 규칙 (foundation · script · ui · core · editor/services · editor/gui · uihost · platform/common
  만), 금지 헤더 (ImGui 등), GraphicsUI 허용 목록에 editor/gui. sbx_forbid_link — StudioGui ↛ Network · Render · Editor · ImGui,
  Server ↛ StudioGui. 자체 시험 예제 editor/gui/BadGui (2) · GuiOk → `arch_include_lint_selftest` 18 → 20.
- **ADR-0175** — 위 자리 + GXML · GCSS 도입 방식 (빌드 때 `--compile-core` AOT · 생성물 커밋 안 함 · 컴파일러 6 파일 벤더링 · Python ≥ 3.11,
  정적 화면 = GXML · 데이터 화면 = C++, DocumentSession 호스트 = uihost::DocumentView, 부족한 것은 GUI-UP-14). 구현은 다음 커밋.

**왜** — 사용자 요청 ("다음 개발 진행") — UI-R2-01 · 02 (현황 문서의 다음 작업). Studio 화면 26 개를 실행 파일 폴더에 둘 수 없다.

**검증** (Windows MSVC, 2026-11-26) — 구성 (링크 경계 검사) · Debug 빌드 통과, `unit_client` 124 케이스 통과 (홈 화면 · Application 시험 포함 —
이름만 바뀌었다), `check_includes` 0 · 자체 시험 20, 헤드리스 실행 그대로 (컴포넌트 36 · 그리기 명령 87). 전체 CTest 99 / 99 · /WX (ci-werror) 빌드 통과.

**남은 일** — UI-R2-02 구현 (GXML 컴파일러 벤더링 · sbx_gxml_core · DocumentView · 첫 GXML 화면 · CI Python 3.12).

## 2026-11-26 — GraphicsUI 통합 UI-R1-09: UI 배율 · DPI — ImGui 와 같은 크기

**무엇을**

- `UiHost::setScale` — 배치 · 그리기 명령 · hit-test 는 **UI 단위** (= 창 논리 단위 ÷ 배율). 창과 주고받는 것만 바꾼다: `frame(논리 크기)`
  는 배율로 나눠 화면의 viewport 로, 포인터 좌표는 나누고, `textInput()` 의 IME 자리는 곱한다, `hitsUi` 는 창 좌표를 받는다.
- 브리지 `drawDisplayList(…, scale)` — 좌표 · 글자 크기 · clip · 그림자 두께에 배율을 곱한다. 글자 측정 (`GuiImGuiTextMeasure`) 은 em 그대로라
  UI 단위와 맞는다.
- Application — 배율 = `ImGui::GetStyle().FontScaleDpi` (ImGuiLayer 가 정한 contentScale × 사용자 uiScale). 두 UI (GraphicsUI 홈 ·
  ImGui 셸) 가 같은 크기로 보인다.

**왜** — 사용자 요청 ("다음 개발 진행") — UI-R1 의 남은 Partial (R1-09). 125 % · 200 % 화면에서 GraphicsUI 홈만 작게 보였다.

**검증** (Windows MSVC, 2026-11-26)

- `unit_uihost` 13 (새 2: 배율 2 — viewport 200 × 120 · 창 좌표 hit-test · 클릭 · 0 이하 → 1, 배율 1.5 — IME 자리 × 1.5).
- `unit_client` 브리지: 같은 목록을 배율 2 로 그리면 꼭짓점 최대 x 가 두 배 (±2 %) · clip 짝. app: HeadlessWindow contentScale 1.5 → 호스트 배율 =
  FontScaleDpi = 1.5 · viewport = 1600 / 1.5 · 창 좌표로 종료 단추를 누르면 끝난다.
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 99 / 99.

**남은 일** — 실행 중 DPI 변경 (모니터 이동) 은 ImGui 와 같이 시작 배율을 유지한다 — 실기 Q-01d. UI-R1 의 남은 것: 창 실행 실기 (R1-12),
렌더러 공유 · 장치 손실 (GUI-UP-01).

## 2026-11-26 — GraphicsUI 통합 UI-R1-08 (글자 입력 · IME 자리 · 휠 · 클립보드) · UI-R2-09 홈 전체 (ImGui 홈의 행동 전부)

**무엇을**

- **uihost (UI-R1-08).** `UiHost::setTextTarget` — 창의 확정 글자 (PlatformEvent::TextInput) 를 이어 온 것끼리 한 묶음으로 포커스된
  글자 대상에 (IME 가 여러 글자를 한꺼번에 확정해도 한 편집 · 한 실행 취소 단계), 대상의 캐럿 → `textInput()` 의 화면 좌표 (IME 후보 창
  자리). `setWheelHandler` — 포인터 아래 가장 안쪽 처리기부터 조상으로 (처리하면 멈춤). `setClipboard` · `editCallbacks` — GraphicsUI
  TextInput 편집 (Ctrl+A · C · X · V · Z · Y) 의 클립보드 = 창의 것. `caretFromX` — 눌러 캐럿 놓기 (그래핌 경계, 결합 문자를 가르지 않음).
  화면 바꾸기가 대상 · 처리기를 지운다.
- **Application.** 글자 칸에 포커스가 있으면 창의 글자 입력 (IME) 을 켜고 `setTextInputArea` 를 캐럿에, 우리가 켠 것만 끈다 (홈을 떠날
  때 포함 — 게임 UI · ImGui 와 같은 규칙). GraphicsUI 글자 칸에 쓰는 동안 앱 단축키 (`dispatchShortcuts`) 를 막는다 (ImGui 의
  WantTextInput 과 같은 뜻). `--new-project` 자동화의 폼 채우기를 `fillHomeNewProject` 로 빼서 GraphicsUI 홈과 같이 쓴다. 홈의
  NewProject · OpenProject 명령이 꺼져 있으면 (canCreate · canOpen 아님) 결과 줄에 이유 (ImGui 홈은 단추가 꺼져 그 길이 없었다).
- **GuiStudioHome (UI-R2-09).** 최근 목록 = 전체 가상 목록 (GraphicsUI ListView — 앞 8 개 제한을 없앴다): 검색 칸
  (filterRecent — ImGui 홈과 같은 검색), ↑↓ · Home · End · Enter, 클릭 (누른 행에서 떼면 연다), 휠 (한 칸 = 세 줄). 새 프로젝트: 템플릿
  단추 (→ 2 차에 ‹ › 넘기기), 이름 · gameId · 폴더 칸 (이름을 쓰면 suggestGameId · suggestProjectDir — 손으로 고친 칸은 따라가지 않는다),
  만들기 · Enter. 폴더 열기 칸 · 단추. 결과 줄 = ImGui 홈의 message · failed. 넓으면 두 칸 (목록 | 폼), 좁으면 한 칸. 다시 마운트해도
  쓰던 글자를 남긴다. 첫 포커스 = 검색 칸.
  2 차: 목록에서 빼기 (단추 · Delete — ImGui 카드 메뉴와 같은 ForgetRecent), 복구 가능 표시 (AutosaveService::peek — ImGui 카드 배지와
  같은 조건 · 같은 시각 표시), 예제 복사 (예제 ‹ › · 복사할 곳 제안 — CopyExample), 간격 보통 ↔ 촘촘 (Density — 행 높이 · 여백 · 글자),
  템플릿 · 예제 고르기를 ‹ › 넘기기로 (템플릿 15 개 격자는 오른쪽 칸을 넘쳤다).

**왜** — 사용자 요청 ("다음 개발 진행") — 현황 문서 4장의 다음 작업 1 (UI-R1-08 → UI-R2-09).

**검증** (Windows MSVC, 2026-11-26)

- `unit_uihost` 11 케이스 (새 4: 한글 두 글자 한 번에 확정 · Ctrl+Z 한 번에 둘 다 · 포커스 없으면 버림 · 클립보드 없음 → 붙여넣기만 실패 ·
  붙여넣기 · 잘라내기 · 휠 안쪽 → 조상 · 화면 바꾼 뒤 처리기 없음 · caretFromX 결합 악센트).
- `unit_client` gui 5 + app 1: 검색 → 걸러진 목록 · Enter 로 열기 · IME 자리가 칸 안, 40 행 목록 클릭 · ↑↓ End Home · 휠 3 줄 · 목록 밖 휠 무시 ·
  Tab 으로 글자 칸 떠나기, 새 프로젝트 폼 (템플릿 · 제안 · 손으로 고친 gameId 유지 · 만들기 · Enter · 다시 마운트해도 글자 유지), 폴더 열기 ·
  클립보드 복사 · 붙여넣기 · 눌러 캐럿 놓기 · 좁은 화면, 브리지. **Application 시험**: `--ui graphicsui` 홈에서 이름 · 폴더를 쓰고 만들기 →
  `studio.new-project` 로 실제 프로젝트 폴더 · 최근 목록, 나쁜 gameId 는 만들지 않음, 창 글자 입력 켜짐 → "기존 UI 로" 뒤 꺼짐.
- `unit_client` "forget · recovery badge · example copy · density" — 단추 · Delete 로 빼기, 복구 배지 글 (displayTime 같음), 예제 넘기기 → 복사할
  곳 제안 · 복사 의도, 간격. Application 시험에 예제 복사 (실제 폴더 생김) · 목록에서 빼기 (최근 목록 하나 줄어듦) 를 더했다.
- 실제 실행 (헤드리스): `SandboxClient --headless --ui graphicsui` — 컴포넌트 36 · 그리기 명령 87 · 템플릿 15 (Debug 첫 배치 1.51 ms, 평균 0.19 ms).
- 좁은 창 (700 × 900) 에서 한 칸으로 쌓은 내용이 화면을 넘어 아래 단추가 잘린다 — 세로 스크롤이 없다 (R2-05 와 함께). 시험은 700 × 1200.
- Debug · /WX (ci-werror) 빌드 통과, 전체 CTest 99 / 99 (project_doctor 제외 — 이 PC 의 AppData 문제).

**남은 일** — 좁은 창 세로 스크롤 · 템플릿 설명 글. 칸 안 IME 조합 미리보기는 플랫폼의 조합 이벤트 (S-04) 뒤.
UI-R1-09 (사용자 UI 배율 · DPI 글꼴). 창 실행 QA Q-01 · Q-01c.

## 2026-11-26 — GraphicsUI 통합 UI-R0 (분석 · 설계) · UI-R1 기반 (호스트 · 입력 · 과도기 렌더 · `--ui graphicsui`) — ADR-0174

**무엇을**

- **UI-R0 (분석 · 설계 — docs/graphics-ui-refactor/).** 세 저장소 최신 상태 (gh api — fetch 없이), ImGui 사용 위치 (editor/ui 22 파일 ·
  apps/client 21 파일, `ImGui::` 줄 1,621), 자체 게임 UI (ui/ — 모델 · 그리기 이미 분리), GraphicsUI 공개 API · 진행 (fa1e371 — 105 중 완료
  84, P9-06 · P9-07 · P10-03 ~ 07 미완), GraphicsSDK 충돌 (GraphicsUI SdkRenderer 는 9ae01bb7 스냅숏만 · Sandbox 95967d2e — 한 프로세스
  한 SDK), 대응표 (Studio 화면 26 · 게임 UI · 공통 기반 · 의존 — 6 분류), upstream 요구 GUI-UP-01 ~ 13 · Sandbox 선행 S-01 ~ 03, 위험
  W1 ~ W8, 로드맵 UI-R0 ~ R10 (81 세부 작업 — TASK_REGISTRY), 마이그레이션 · 시험 · QA · 성능 기준선. ADR-0174.
- **UI-R1-01 빌드.** `cmake/SbxGraphicsUi.cmake` — CORE_SOURCES.txt 로 `GraphicsUICore` (별칭 `GraphicsUI::Core`, C++23 · SYSTEM ·
  /permissive- /utf-8 · 버전 헤더 생성). GraphicsUI 의 최상위 CMakeLists 는 쓰지 않는다 (연구 타깃 · Python · SDK 스냅숏이 함께 붙는다).
- **UI-R1-02 · 03 · 07 `uihost/` (SandboxUiHost — Foundation · Platform · GraphicsUI Core 만).** `UiHost` — 트리 · 상태 · 입력 소유,
  `feed` (직전 배치로 hit-test — 그린 자리 = 누르는 자리, Tab 포커스 순회, 창 포커스 잃음 = 포인터 cancel) · `frame` (StateSender 값 →
  배치 (LayoutCache) → 그리기 → DisplayList) · `setScreen` (빈 트리로 지난 세대 무효) · 통계. `InputRouting` — PlatformEvent → GraphicsUI
  입력 (키 코드 = Windows 가상 키 번호 — GraphicsUI 컨트롤 상수의 정본).
- **UI-R1-04 과도기 렌더.** `apps/client/ui/GraphicsUiImGuiBridge` — DisplayList → ImDrawList (사각형 · 글자 · 그라데이션 · 그림자 근사 ·
  clip 짝), ImGui 글꼴 측정 (`GuiImGuiTextMeasure`). 새 GPU 자원 · 펜스 없음 — 기존 ImGui 렌더러 (GraphicsSDK 세 백엔드).
- **UI-R1-05 선택 실행.** `SandboxClient --ui imgui|graphicsui` (기본 imgui). `GuiStudioHome` — 최근 목록 (앞 8) · 열기 · "기존 UI 로" ·
  종료 → ImGui 홈과 같은 `StudioHomeAction` 처리. 실패 · 기존 UI 로 = 트리를 비우고 ImGui 홈 (두 UI 가 같은 입력을 처리하지 않는다).
  끝에 "GraphicsUI 평균" 줄 (배치 · 그리기 명령 · 버린 입력 · 작업자 오류).
- **UI-R1-06 경계.** check_includes: `uihost` 모듈 (foundation · platform 만) · GraphicsUI 헤더는 uihost · apps · tests · bench · tools 만.
  sbx_forbid_link: Server 와 아래 계층 · 서비스 · Render ↛ SandboxUiHost · GraphicsUICore, uihost ↛ Core · Network · Render · Editor · ImGui.
  `sbx_forbid_link` 는 같은 타깃의 규칙을 이제 **더한다** (전에는 덮어썼다 — 두 번 부르면 앞 규칙이 사라졌다).
- 문서: 01 (타깃 · 강제 수단) · 15 (타깃) · 17 (소스 지도) · 25 6장 (UI 기술 재평가) · docs/README · AGENTS.md 4장 · external/README.

**왜** — 사용자 요청 (GraphicsUI 기반 단계적 통합 — UI-R0 완료, 선행이 되면 UI-R1 최소 통합 · 실행 검증). GraphicsUI 의 GPU 렌더러는
SDK 고정이 달라 같은 프로세스에 둘 수 없어 (ADR-0174 2), Core 만 들여오고 과도기 경로로 그린다.

**검증** (Windows 11 · MSVC 14.44, 2026-11-26)

- Debug 빌드 · `ci-werror` (/WX) 빌드 통과 (벤더링 Core 의 C4834 경고 1 — 우리 경고 정책 밖, GUI-UP-13).
- 전체 CTest (project_doctor 제외 — 이 PC 의 AppData 문제, 리팩터링 전부터): 99 / 99 통과 (커밋 75a71fd 의 상태). 새 시험 — `unit_uihost` (7 케이스:
  키 표 전부 · 이벤트 변환 · 마운트 · 클릭 · 밖에서 떼기 · Enter · Tab · 포커스 잃음 취소 · 다른 스레드의 작업자 값 · 지난 세대 거절 · 화면 바꾸기 ·
  음수 크기), `unit_client` gui 3 케이스 (홈 행 · 단추 · Enter · Space, 빈 목록 · 긴 목록 · 다시 마운트 · 좁은 화면, 브리지 명령 수 · clip 짝 ·
  ImGui 글꼴 측정), `client_graphicsui_home_headless`, `client_ui_rejects_unknown`, `arch_include_lint_selftest` (15 → 18 — 새 위반 3).
  `client_x11_graphicsui_home` (Linux CI · lavapipe 스왑체인) 은 등록만 — 이 브랜치의 CI 는 PR 을 열어야 돈다.
- 골든 WorldHash: det_* 16 개 통과 (시뮬레이션 코드를 고치지 않았다).
- 실제 실행 (헤드리스, Release): `SandboxClient --headless --ui graphicsui --frames 600` — 컴포넌트 13 · 그리기 명령 32 · 첫 배치 0.76 ~ 0.84 ms ·
  정상 상태 배치 0.008 ms · 그리기 명령 0.008 ~ 0.010 ms (3 회). 옵션 없이 = 기존과 같은 출력. `--ui qt` → 종료 코드 2.
- 문서: check_docs 0 건.

**남은 일**

- 창 실행 (Windows D3D12 · macOS Metal) — 사람 QA Q-01 (이 세션은 창을 띄우지 않았다). ImGui 기준선 FPS — Q-00.
- UI-R1-08 (글자 입력 · IME · 휠 · 클립보드) → UI-R2-09 (홈 전체), UI-R2-01 · 02 ADR, GUI-UP-01 · 03 · 04 를 GraphicsUI 작업으로.
- 커밋을 하나로 묶었다 (빌드 · 통합 · 화면 · 문서) — 단계마다 따로 빌드하지 않았다.

## 2026-11-26 — external: GraphicsUI Core 를 고정 커밋으로 가져온다 (UI-R1-01 의 1 단계)

**무엇을**

- `external/graphics-ui/` — GraphicsUI (https://github.com/blackvrice/GraphicsUI) `fa1e37157d148e31a2475fba034d600b9edaff0c` (main 최신,
  2026-11-26) 의 **Core 만**: 공개 헤더 `include/graphics-ui/core` · `src/core` · `cmake/GraphicsUIVersion.hpp.in` · `LICENSE` (MIT) ·
  Unicode 데이터 라이선스, 그리고 그 커밋 CMakeLists 의 `add_library(GraphicsUICore …)` 목록 (`CORE_SOURCES.txt`) · 버전 (`VERSION`) ·
  `VENDORED_COMMIT`. 수정 없음. SDK 렌더러 · 예제 · 연구 · Python 도구는 넣지 않는다.
- `tools/vendor_graphics_ui.py` — `git archive <커밋>` 으로 커밋 내용만 읽는다 (GraphicsUI 체크아웃에 사용자가 고치는 파일이 있다 —
  작업 트리를 읽지도 쓰지도 않는다). Core 목록 · 버전을 그 커밋의 CMakeLists 에서 읽어 적고, 목록의 소스가 없으면 실패.
- external/README 표. 빌드에는 아직 묶지 않았다 (다음 커밋 — cmake/SbxGraphicsUi.cmake).

**왜** — GraphicsUI 통합 (ADR-0174 — 다음 커밋). 고정 커밋 · 단독 갱신 커밋은 GraphicsSDK (ADR-0169) 와 같은 방식.

**검증** — 도구 실행 (46 파일 · Core 소스 17), b29d1cd 로 가져온 사본과 fa1e371 사본의 차이 = VENDORED_COMMIT 한 줄 (두 커밋의
Core 가 같다). 빌드 입력이 바뀌지 않았다 (CMake 가 아직 이 폴더를 보지 않는다).

**남은 일** — 다음 커밋에서 빌드 · 통합.

## 2026-11-23 — CI: client_x11_world_smoke 의 정규식 순서 (분석 2 의 후속)

**무엇을**

- 6af2e76 (분석 2) 이 client_x11_world_smoke 에 "GraphicsSDK 스왑체인" 을 요구하며 정규식을 `창 X11.*GraphicsSDK 스왑체인.*` 로 썼다.
  실제 로그는 스왑체인 줄 (렌더러 초기화) 이 "창 X11, 렌더러 …" 요약 줄보다 먼저라 Linux 세 잡 (b2ec1a2 CI) 이 모두 실패했다 —
  스왑체인은 lavapipe 로 만들어졌다 (실패는 시험의 순서만). `GraphicsSDK 스왑체인.*창 X11.*SandboxClient 끝 …` 로 고쳤다.

**검증**

- b2ec1a2 CI 의 linux-clang 시험 출력에 옛 · 새 정규식을 `cmake -P` (MATCHES) 로 대 봄: 옛 것 불일치 (CI 재현), 새 것 일치.
- Windows 는 이 시험이 없다 (xvfb) — 구성 · 전체 ctest 로 깨지지 않음만 확인. Linux 결과는 이 커밋의 CI.
  (ctest -j 8 에서 unit_project 의 "빌드 스냅숏" 이 staging 폴더 1 개를 더 봤다 — 단독으로 다시 돌리면 통과. 병렬 시험이 같은 임시
  폴더를 쓴 탓으로 보이며 이 변경과 무관, 그대로 둔다)

**남은 일**

- 없음.

## 2026-11-23 — 쓰이지 않는 volk 삭제 · 빌드 문서 정리 (분석 14)

**무엇을**

- external/CMakeLists.txt 의 sbx_vulkan_headers · sbx_volk 타깃 삭제 (ADR-0168 뒤 아무도 링크하지 않았다). external/volk 파일 삭제는
  앞 커밋 edfb2ef 에 함께 들어갔다 (index 에 먼저 올려 둔 삭제 — 내용은 이 항목). Vulkan-Headers 는 Graphics SDK 가 쓴다.
- 15-BUILD (타깃 · Linux 준비물 · macOS), 17-SOURCE-MAP (지운 dx12 · vulkan · metal 폴더 · 진입점 표), 06-RENDERING (자체 백엔드 절은 이력이라는
  머리말), external/README.md.

**검증** (Windows MSVC, 2026-11-23)

- volk 없이 새로 구성 · /WX 빌드 · 전체 ctest 96/96, check_docs.

**남은 일**

- 없음.

## 2026-11-23 — 제출 실패 · GPU 대기 시간 초과 (분석 13, ADR-0173 3 · 4)

**무엇을**

- CommandQueue::submit 실패: SDK 가 DeviceLost 면 `markDeviceLost` (다음 프레임부터 그리지 않는다), 그 밖은 오류. 돌려주는 값은
  지난 펜스 (제출되지 않은 일 — 기다릴 것이 없다).
- wait: 5 초 창 하나에서 시간 초과면 그냥 돌아가던 것을, 경고하며 계속 기다리고 합쳐 60 초 (창 12 개) 면 장치 손실로. DeviceLost 는
  곧바로 장치 손실.

**왜**

- 5 초 뒤 돌아가면 부르는 쪽이 아직 GPU 가 쓰는 자원을 재사용 · 해제했고, 제출의 장치 손실이 오류 수로만 남았다.

**검증** (Windows MSVC, 2026-11-23)

- 전체 ctest 96/96 · 렌더 시험 37/37 (정상 길 — 시간 초과 · 장치 손실은 이 PC 에서 일부러 만들 수 없어 시험하지 않았다).

**남은 일**

- 장치 손실을 일부러 일으키는 시험 (D3D12 의 RemoveDevice 등) 은 [계획].

## 2026-11-23 — 다중 큐 수명: 전용 Copy · Compute 큐가 쓰는 자원 · 프레임 슬롯 (분석 12, ADR-0173 1 · 2)

**무엇을**

- `deferRelease`: destroy 할 때 전용 Copy · Compute 큐에 끝나지 않은 일이 있으면 그 큐의 마지막 제출 값을 적어 (`SecondaryGarbage`)
  그 큐들이 거기까지 끝난 뒤 Graphics 지연 해제로 넘긴다 (`promoteSecondaryGarbage` — beginFrame · endFrame · waitIdle 은 모두 기다림).
  destroy 다섯 곳 (버퍼 · 텍스처 · 바인드 그룹 · 파이프라인 · 변형) 이 이 길.
- 전용 큐 제출은 `noteSecondarySubmission` 으로 프레임 슬롯의 copyFence · computeFence 에 — 슬롯을 다시 쓸 때 기다린다.

**왜**

- 수명 관리가 Graphics 큐 타임라인 하나만 봐, 전용 Copy 큐가 아직 쓰는 자원을 풀거나 그 슬롯의 명령 풀 · 업로드 링을 다시 쓸 수 있었다.

**검증** (Windows MSVC, 2026-11-23)

- 렌더 시험 (다중 큐 · 병렬 기록 시험 포함) D3D12 WARP · 실제 GPU · Vulkan 실제 GPU 37/37 — Debug Layer 경고 0, 전체 ctest 96/96.

**남은 일**

- 제출 실패 · 대기 시간 초과 (ADR-0173 3 · 4) — 다음 커밋.

## 2026-11-23 — 알파 보정이 SDK 결함을 가리지 않게 — 카나리아 시험 (분석 11, ADR-0172)

**무엇을**

- 어댑터의 SDK-REQ-009 보정 (불투명 클리어 + 알파 블렌드 뒤 Readback 알파를 255 로) 에 켜고 끄는 칸 (`GraphicsSdkDevice::
  setReadbackAlphaFixup` — 기본 켬) 과 처음 쓰일 때 로그 한 줄.
- 렌더 시험 "alpha canary": 보정 켬 = 255, 끔 = 맨 알파 — D3D12 · Vulkan 은 255 가 아니어야 (결함이 있음), 255 면 "SDK-REQ-009 가
  고쳐졌다 — 보정과 이 시험을 지운다" 로 실패. Metal 은 255. ColorRig 에 블렌드 인자.

**왜**

- 골든 시험은 보정 뒤 그림만 봐 SDK 의 알파 결함이 시험에 보이지 않았다 (고쳐져도 · 더 나빠져도 모른다).

**검증** (Windows MSVC, 2026-11-23)

- 맨 알파: D3D12 WARP 128 · 실제 GPU 127 · Vulkan 실제 GPU 127 (결함 그대로). 렌더 시험 37/37.

**남은 일**

- SDK 가 DestBlendAlpha 를 고치면 보정 · 카나리아를 지운다 (KNOWN_ISSUES OPEN-002).

## 2026-11-23 — 렌더 시험의 실제 창은 CI · SBX_GUI_TESTS=1 에서만 (분석 10)

**무엇을**

- sbx_render_tests 의 "swapchain: resize, minimize …" (R0.30) 가 실제 OS 창을 만든다 — CTest render_tests_warp 로 사람이 쓰는 PC 에서도
  창이 떴다. `CI` 또는 `SBX_GUI_TESTS=1` 일 때만 돌고, 아니면 이유와 함께 건너뛴다 (studio_gui_smoke 와 같은 규칙 · getenv 는 C4996 pragma).

**왜**

- 저장소 규칙: 창을 띄우는 시험은 CI 에서만 (사람의 화면 · 포커스를 빼앗지 않는다).

**검증** (Windows MSVC, 2026-11-23)

- 로컬 (CI 없음) 에서 그 시험이 "건너뜀" MESSAGE, CTest render_tests_warp 포함 전체 96/96 — 창이 뜨지 않았다. CI (CI=true) 는 그대로 돈다.

**남은 일**

- 없음.

## 2026-11-23 — Graphics SDK 리팩터링 문서의 정확성 — 커밋 해시 · 재검증 (분석 9)

**무엇을**

- docs/graphics-sdk-refactor (README · AI_HANDOFF · DEVELOPMENT_DASHBOARD · TEST_REPORT) 의 SDK 커밋 해시 9345c1816879… (SDK 저장소에
  없는 값) 를 실제 9345c1816b06391d… 로, 지금 고정 커밋은 external/graphics-sdk/VENDORED_COMMIT (ADR-0169) 임을 적었다. ADR-0168 은
  고치지 않는다 (ADR-0169 가 바로잡는다).
- TEST_REPORT 0장: 병합 뒤 재검증 표 (CI · CTest · GPU 시험 · Vulkan 검증 레이어 · Linux 창 · 셰이더 · 어댑터 계약) 와 고친 ADR.

**왜**

- 고정 커밋 해시가 틀려 재현할 수 없었고, 시험 보고의 숫자 (99/99 · "오프스크린 영향 없음") 가 다시 돌린 결과와 달랐다.

**검증**

- check_docs. 해시는 SDK 저장소에서 `git rev-parse 9345c18` 로 확인.

**남은 일**

- 없음.

## 2026-11-23 — Graphics SDK 어댑터: 텍스처 배열 모양은 TextureDesc::viewDim (ADR-0172 4)

**무엇을**

- `TextureDesc::viewDim` (기본 Tex2D) — 층이 하나여도 셰이더가 Texture2DArray 로 읽으면 Tex2DArray. AssetManager 아틀라스가 적는다.
  어댑터는 `layers > 1 || viewDim == Tex2DArray` 로 배열을 만들고 (debugName == "sprite atlas" 판정 삭제), 죽은 `arrayView` 칸을 지웠다.
- createBindGroup: Texture2DArray 칸에 2D 로 만든 층 하나 텍스처를 묶으면 이유와 함께 거절.
- 렌더 시험 "texture dim": "sprite atlas" 이름의 2D 텍스처는 거절 · "renamed atlas" + viewDim 은 성공.

**왜**

- 텍스처 모양을 디버그 이름으로 정해, 아틀라스 이름을 바꾸면 스프라이트가 그려지지 않았다.

**검증** (Windows MSVC, 2026-11-23)

- D3D12 WARP · 실제 GPU · Vulkan 실제 GPU 렌더 시험 36/36 (스프라이트 시험 포함), 끝 줄 "오류 12 (예상된 사용 오류 12)".

**남은 일**

- ADR-0172 끝. 다음: 문서 · 시험 정리 (SDK 커밋 해시 · 창을 띄우는 렌더 시험 · 알려진 문제).

## 2026-11-23 — Graphics SDK 어댑터: 컬링 흉내의 범위 · 흉내 밖은 알림 (ADR-0172 3)

**무엇을**

- `tryDrawWithCpuCulling` 이 Handled · DrawAll · Unsupported 를 돌려준다. 흉내 = 비인덱스 TriangleList · 인스턴스 1 · CPU 에서
  읽히는 정점 버퍼의 POSITION (RG32Float). 한 셰이더의 push constant 배치 (8 ~ 15 바이트 = scale 부호) 를 가정하던 감기 뒤집기를 지웠다.
- 흉내 밖 (drawIndexed · 인스턴스 · TriangleStrip · GPU 전용 정점 버퍼) 은 컬링 없이 그리되 파이프라인마다 한 번 오류
  (`cullUnsupported` · `GraphicsSdkPipeline::cullWarned`).
- 렌더 시험 culling 에 drawIndexed 두 번 → 둘 다 보이고 오류 하나.

**왜**

- 흉내 밖의 그리기가 컬링 없이 조용히 그려졌고, 다른 push constant 배치의 파이프라인에서는 감기 판정이 틀릴 수 있었다.

**검증** (Windows MSVC, 2026-11-23)

- D3D12 WARP · 실제 GPU 35/35, culling 골든 그림 그대로, 끝 줄 "오류 11 (예상된 사용 오류 11)".

**남은 일**

- SDK 의 cull 상태 (SDK-REQ-004) 가 생기면 흉내를 지운다. ADR-0172 4 (텍스처 모양).

## 2026-11-23 — Graphics SDK 어댑터: 띠 흉내가 인덱스 버퍼를 되돌림 · u32 (ADR-0172 2)

**무엇을**

- TriangleStrip → 인덱스 그리기 흉내 뒤 setIndexBuffer 로 묶어 둔 인덱스 버퍼를 다시 묶는다 (`m_boundIndex` · `restoreIndexBuffer`,
  begin 에서 비움). 변환 인덱스는 마지막 정점 번호가 0xFFFF 를 넘으면 u32.
- 렌더 시험 "triangle strip": ib 를 묶고 띠 (5 · 4 정점) 를 그린 뒤 drawIndexed 가 화면 전체를 덮는가, 정점 70,000 부터의 띠가 그려지는가.

**왜**

- 띠 흉내가 공용 · 업로드 링 인덱스 버퍼를 묶고 되돌리지 않아 뒤의 drawIndexed 가 띠의 인덱스로 그렸다. u16 변환은 65,536 정점부터 넘쳤다.

**검증** (Windows MSVC, 2026-11-23)

- D3D12 WARP · 실제 GPU 35/35. 고치기 전 코드로 되돌린 시험 (되돌림 끔 · u16 고정) 에서는 두 검사가 실패함을 확인 (파랑 · 초록 수).

**남은 일**

- ADR-0172 3 · 4 (컬링 · 텍스처 모양).

## 2026-11-23 — Graphics SDK 어댑터: 못 하는 블렌드는 거절 (ADR-0172 1)

**무엇을**

- `createGraphicsPipeline`: BlendMode::Additive · PremultipliedAlpha 는 이유 ("Graphics SDK 에 없다 — Opaque · Alpha 만, SDK-REQ-007")
  와 함께 실패. SDK 의 alphaBlend 는 `blend == Alpha` 일 때만. RhiTypes 의 enum 에 주석.
- 렌더 시험 validation 에 Alpha 성공 · 두 블렌드 거절 (예상 오류 5 → 7). ADR-0172 (어댑터 계약 수정 넷의 결정 — 이 커밋이 1).

**왜**

- 두 블렌드가 straight alpha 로 조용히 바뀌어 그려졌다 (예전 D3D12 백엔드는 셋 다 했다). 지금 쓰는 곳은 없지만 RHI 계약 위반.

**검증** (Windows MSVC, 2026-11-23)

- D3D12 WARP · 실제 GPU · Vulkan 실제 GPU 렌더 시험 34/34, 끝 줄 "오류 10 (예상된 사용 오류 10)".

**남은 일**

- ADR-0172 2 ~ 4 (띠 · 컬링 · 텍스처 모양) — 다음 커밋들.

## 2026-11-23 — CI windows-msvc 를 windows-2022 로 고정 (Graphics SDK 의 VS 2026 비호환)

**무엇을 · 왜**

- 47965df 의 CI windows-msvc 가 external/graphics-sdk 의 `src/backends/d3d12/D3D12.cpp(353)` 에서 C3779 (정의 전에 쓴 auto 반환
  멤버 함수) 로 실패했다 — windows-latest 가 VS 2026 (MSVC 14.52) 로 바뀌었다. 이 PC (MSVC 14.44) · SDK 자체 CI (windows-2022) 는
  받아들인다. 받은 SDK 는 고치지 않으므로 (ADR-0169) Sandbox CI 를 windows-2022 로 고정한다. KNOWN_ISSUES OPEN-005.

**검증**

- CI (다음 push). 로컬은 MSVC 14.44 로 계속 빌드된다.

**남은 일**

- SDK 저장소에서 고치고 다시 가져온 뒤 windows-latest 로 되돌린다.

## 2026-11-23 — 셰이더 원본 하나: D3D12 는 shaders/*.hlsl 그대로, Vulkan SPIR-V 는 출처 검사 (ADR-0171)

**무엇을**

- `cmake/SbxEmbedHlsl.cmake`: 구성 때 shaders/*.hlsl 7 개를 (`#include "common/…"` 를 풀고 줄 끝 LF 로) `render/generated/
  GraphicsSdkHlslSources.hpp` 에 — 글과 SHA-256. 어댑터 D3D12 는 이 글을 FXC (SM 5.1) 로 컴파일하고, 손으로 옮긴 HLSL 사본 7 개
  (GraphicsSdkShaders.cpp) 를 지웠다.
- 원본에 SDK 형식 공백의 뜻을 옮김: sprite `float page/flags` + `asuint` (R32Uint 정점 → Float), terrain `Texture2D<float>` + `× 65535`
  (R16Uint → R16UNorm). FXC 가 모르는 `[[vk::push_constant]]` → `SBX_PUSH_CONSTANT` (Common.hlsli, `__spirv__` 일 때만).
- Vulkan: `gen_gfxsdk_spirv.py` 가 원본 SHA-256 을 `GraphicsSdkSpirvData.hpp` 에 기록 (`--stamp-sources` 는 SPIR-V 를 두고 기록만),
  `verifyVulkanShaderSources` + 단위 시험이 지금 원본과 견준다.

**왜**

- 원본 (shaders/*.hlsl) 을 고쳐도 D3D12 · Vulkan 화면이 바뀌지 않았다 (이름으로 맞춘 사본 둘). Metal 의 MSL (원본의 uint) 은 어댑터의
  형식 대응 (Float · R16UNorm) 과 어긋났다.

**검증** (Windows MSVC, 2026-11-23)

- FXC 로 원본 14 단계 컴파일 확인. D3D12 WARP · 실제 GPU (GTX 1660 SUPER) · Vulkan 실제 GPU 렌더 시험 34/34 (골든 그림 그대로),
  단위 시험 (어댑터 · SPIR-V 출처). 출처 검사가 실제로 멈추는지: grid.hlsl 에 주석 한 줄 → 시험 실패 ("grid") → 되돌림 → 통과.

**남은 일**

- Vulkan 변형은 SDK 가 다중 set · push constant · GLSL.std.450 을 받을 때까지 생성기 안에 (SDK-REQ-001). Metal 실기는 CI 의 macOS.

## 2026-11-23 — Linux 렌더 표면: X11 창 → XCB, 자동 창 선택 X11 먼저 (ADR-0170)

**무엇을**

- `NativeWindowHandle::xcbConnection` — X11 창이 `XGetXCBConnection(Display*)` 를 함께 준다 (libX11-xcb 링크, 없으면 구성 오류 +
  apt 안내). 어댑터 `mapSurface` 는 Xlib + XCB 연결을 Graphics SDK 의 Xcb 표면으로 (창 id 그대로), XCB 연결이 없으면 Unsupported.
  Wayland 는 이유와 함께 Unsupported ("X11 (Xwayland) 창으로 그린다").
- Linux `createWindow` Auto: DISPLAY 가 있으면 X11 (Xwayland 포함), X 서버 없는 Wayland 세션만 Wayland.
- 시험: 어댑터 자체 검사에 Xlib→Xcb 매핑 · XCB 없는 Xlib 거절, test_x11_window 가 xcbConnection 확인, client_x11_world_smoke 는
  lavapipe 가 있으면 "GraphicsSDK 스왑체인" 을 요구하고 "렌더러 없이 계속합니다" 면 실패.

**왜**

- ADR-0168 뒤로 Linux 창 클라이언트 · Studio 가 스왑체인을 만들지 못했다 (Xlib · Wayland 핸들 거절 — SDK 는 XCB 만). 예전 자체 Vulkan
  백엔드는 둘 다 그렸다. 창 스모크는 프레임 수만 봐 잡지 못했다.

**검증** (Windows MSVC, 2026-11-23)

- Windows: 디버그 /WX 빌드 · 어댑터 자체 검사 (test_rhi_helpers) · 전체 ctest. Linux 쪽 코드 (X11Window · LinuxPlatform · libX11-xcb)
  는 이 PC 에서 컴파일되지 않는다 — CI (GCC 13 · Clang 19 · ASan) 의 platform_x11 · client_x11_world_smoke 가 검증한다.

**남은 일**

- 순수 Wayland 세션의 렌더링 — Graphics SDK 에 Wayland 표면 (SDK-REQ-008).

## 2026-11-23 — Graphics SDK 공급: external/graphics-sdk 고정 커밋 함께 빌드 — CI 복구 (ADR-0169)

**무엇을**

- `find_package(GraphicsSDK CONFIG REQUIRED)` (개발자 PC 의 설치본) 대신 `cmake/SbxGraphicsSdk.cmake`: 기본은
  `external/graphics-sdk/` (고정 커밋 `95967d2e…` 의 include · src · cmake · CMakeLists.txt · LICENSE — 35 파일, 수정 없음) 를
  `add_subdirectory(EXCLUDE_FROM_ALL SYSTEM)` 로 함께 빌드, `SBX_SYSTEM_GRAPHICS_SDK=ON` 이면 설치본. SDK 백엔드 옵션은
  Sandbox 옵션 (D3D12 = Windows · Vulkan = SBX_ENABLE_VULKAN + external/vulkan-headers · Linux XCB · Metal) 을 따른다.
- `tools/vendor_graphics_sdk.py` (git archive — 작업 트리를 건드리지 않음, 40자 해시만), `VENDORED_COMMIT`.
- 경계 자체 시험의 중첩 구성에 같은 공급 (설치본이면 GraphicsSDK_DIR) 을 넘긴다. 쓰이지 않던 `SBX_USE_GRAPHICS_SDK` 옵션 삭제,
  sbx_render_tests 의 두 번째 find_package 삭제. CI Linux 에 libxcb1-dev · libx11-xcb-dev · pkg-config.
- 문서: ADR-0169, 15-BUILD 3 · 5장, external/README.md, 17-SOURCE-MAP.

**왜**

- 517c914 의 CI 다섯 잡이 모두 구성 단계에서 실패 (러너에 SDK 없음), arch_link_boundary_selftest 도 로컬에서 실패. FetchContent 는
  SDK 저장소 (182 MB · 18,163 파일 — 17,087 개가 벤치 기록, 경로 최대 208 자) 가 Windows 에서 "Filename too long" 으로 받아지지 않았다.
- ADR-0168 의 고정 커밋 해시 9345c1816879… 는 SDK 저장소에 없는 값이었다 (실제 9345c1816b06…) — 재현성.

**검증** (Windows MSVC, 2026-11-23)

- 설치본 없이 새 빌드 폴더에서 구성 ("Sandbox: Graphics SDK — external/graphics-sdk (95967d2e…)") · Debug /WX 빌드 · ctest
  (아래 결과). project_doctor 는 이 PC 의 패키지 캐시 경로 가상화로 리팩터링 전 빌드에서도 실패해 제외했다 (CI 가 본다).

**남은 일**

- Linux 창 (Xlib · Wayland) 표면 — 다음 커밋. Linux · macOS 에서 SDK 가 GCC 13 · Clang 19 · Apple Clang 으로 빌드되는지는 CI.

## 2026-11-23 — Graphics SDK 기반 RHI 리팩토링 Phase 10 (`R0.35`, ADR-0168: Legacy 백엔드 제거 및 Graphics SDK 단독 체제 전환)

**무엇을**

- `render/dx12/` (7파일), `render/vulkan/` (7파일), `render/metal/` (5파일) — 총 19개 자체 백엔드 파일을 제거했다.
- `cmake/SbxOptions.cmake`, `render/CMakeLists.txt`, `render/rhi/Backends.hpp`, `render/rhi/RenderDeviceFactory.cpp`: `SBX_USE_GRAPHICS_SDK` 기본값을 `ON`으로 전환하고, `d3d12`/`dxgi`/`sbx_volk`/Metal 직접 링크를 제거하여 `GraphicsSDK::Core` 단일 백엔드 체제로 통합했다.
- `docs/adr/0168-graphics-sdk-rhi-backend.md`, `docs/adr/README.md`, `docs/17-SOURCE-MAP.md`, `docs/graphics-sdk-refactor/*`: `ADR-0168`을 추가하고 리팩토링 전체 완료(100%, 35/35) 상태를 반영했다.

**왜**

- 사용자 승인에 따라 Phase 10(`R0.35`)을 완료하여 3대 그래픽 API의 플랫폼별 중복 구현을 제거하고, `GraphicsSDK::Core` 단일 그래픽 기반으로 장기 유지보수 비용을 최소화하기 위해.

**검증** (Windows 11, NVIDIA GeForce GTX 1660 SUPER + WARP, MSVC 19.44.35228.0 RelWithDebInfo, 2026-11-23)

- `build/windows-msvc-gfxsdk` (`RelWithDebInfo`) 전체 타깃 클린 재링크 성공 (경고 0 · 오류 0).
- `sbx_render_tests` (**전체 35/35 PASS, 591 assertions**, 누수 0, 경고 0, 예상 오류 8/8): D3D12 WARP, D3D12 GTX 1660 SUPER, Vulkan GTX 1660 SUPER + VVL 1.3.290 모두 통과.
- `SandboxTests --test-suite=render`: **33/33 PASS** (340,535 assertions).
- `check_includes.py`, `check_docs.py`, `gen_roadmap.py --check`, `arch_link_boundary_selftest` 모두 통과.

**남은 일**

- 사용자가 최종 승인을 내리면 `refactor/graphics-sdk` 브랜치를 `master`에 병합한다.

## 2026-11-23 — Graphics SDK 기반 RHI 리팩토링 Phase 9 (`R0.33` ~ `R0.34`: 전체 CTest 최종 재검증 및 기본값 전환·병합 검토)

**무엇을**

- `docs/graphics-sdk-refactor/MERGE_PLAN.md`, `KNOWN_ISSUES.md`, `DEVELOPMENT_DASHBOARD.md`, `REFACTORING_ROADMAP.md`, `VERSION_HISTORY.md`, `AI_HANDOFF.md`:
  - Phase 0~8까지 완료된 모든 기능·최적화·멀티 플랫폼 매핑·SwapChain 안정화·GraphicsUI+ImGui 공존 구조에 대해 전체 100개 CTest 최종 재검증을 수행하고(`R0.33`), `SBX_USE_GRAPHICS_SDK` 기본값 전환 조건과 단계별 병합 게이트(Gate 1~4)를 확정했다(`R0.34`).
  - `origin/master`에 신규 커밋이 없어 충돌 0건임을 확인했다.

**왜**

- `refactor/graphics-sdk` 브랜치가 사용자 승인 후 안전하게 병합될 수 있도록 전 시스템 회귀 0건과 남은 외부 환경 제약(`OPEN-001`~`004`)을 명확히 문서화하기 위해.

**검증** (Windows 11, NVIDIA GeForce GTX 1660 SUPER + WARP, MSVC 19.44.35228.0 RelWithDebInfo, 2026-11-23)

- 전체 `ctest --test-dir build/windows-msvc-gfxsdk -C RelWithDebInfo -j 4`: **99/99 실행 테스트 100% PASS** (`render_tests_warp` 35/35 PASS 포함, `studio_gui_smoke` 1건 기본 Skipped), 결정론 골든 해시 16/16 일치.
- `check_includes.py` (803파일 0건), `check_docs.py` (302파일 0건), `gen_roadmap.py --check` (24문서 0건) 모두 통과.

**남은 일**

- Phase 10 (`R0.35`): 사용자 최종 승인 후 `refactor/graphics-sdk` → `master` 병합(Gate 2) 및 추후 Linux/macOS CI 검증 완료 시 기본값 `ON` 전환(Gate 3) · Legacy 백엔드 제거(Gate 4) 진행.

## 2026-11-23 — Graphics SDK 기반 RHI 리팩토링 Phase 8 (`R0.31` ~ `R0.32`: Graphics UI 연동 브리지 및 Dear ImGui 공존 구조)

**무엇을**

- `render/graphics_sdk/GraphicsSdkUiBridge.{hpp,cpp}` (신규), `render/graphics_sdk/GraphicsSdkCommandList.{hpp,cpp}`, `render/CMakeLists.txt`:
  - `GraphicsUI`가 Sandbox에 의존하지 않고 `GraphicsSDK::Core` 공개 API만 직접 사용할 수 있도록 호스트 브리지(`queryGraphicsSdkDevice`, `resolveGraphicsSdkTarget`, `recordNativeUiPass`)를 구현했다 (`R0.31`).
  - `GraphicsSdkCommandList`의 `Stage-Before-Record` 파이프라인에 `CmdNativeCallback`을 추가하여, 단일 커맨드 리스트 안에서 `World Pass → Native GraphicsSDK UI Pass → Dear ImGui` 순으로 정확한 상태 전이 및 합성이 보장되도록 했다.
- `tests/render/CMakeLists.txt`, `tests/render/test_imgui.cpp`: 동일 커맨드 리스트 · 동일 렌더 타깃 위에서 World Clear → Native GraphicsSDK UI Pass → Dear ImGui(`ImGuiRenderer`) 공존 합성을 픽셀 단위로 검증하는 GPU 테스트를 추가했다 (`R0.32`).
- `docs/17-SOURCE-MAP.md`, `docs/graphics-sdk-refactor/{DEVELOPMENT_DASHBOARD,REFACTORING_ROADMAP,TEST_REPORT,VERSION_HISTORY,AI_HANDOFF}.md`를 갱신했다.

**왜**

- 향후 `GraphicsUI` 프레임워크가 순환 의존성 없이 `GraphicsSDK` 공개 API로 직접 렌더링하면서도 Studio의 Dear ImGui와 동일 프레임·동일 타깃에서 충돌 없이 공존할 수 있는 기반을 확보하기 위해.

**검증** (Windows 11, NVIDIA GeForce GTX 1660 SUPER + WARP, MSVC 19.44.35228.0 RelWithDebInfo, 2026-11-23)

- `sbx_render_tests` (**전체 35/35 PASS, 591 assertions**, 누수 0, 경고 0, 예상 오류 8/8):
  - Graphics SDK D3D12 WARP: 35/35 PASS
  - Graphics SDK D3D12 GTX 1660 SUPER: 35/35 PASS
  - Graphics SDK Vulkan GTX 1660 SUPER + VVL 1.3.290: 35/35 PASS
  - Legacy D3D12 빌드: 컴파일 0 에러 0 경고
- `check_includes.py`, `check_docs.py`, `gen_roadmap.py --check` 모두 0 errors 통과.

**남은 일**

- Phase 9 (`R0.33` ~ `R0.34`): 전체 시나리오 최종 벤치마크 · 전체 CTest 재검증 및 `SBX_USE_GRAPHICS_SDK` 기본값 전환 검토 (`R0.35` Legacy 정리 및 `main` 병합은 사용자 승인 후 진행).

## 2026-11-23 — Graphics SDK 기반 RHI 리팩토링 Phase 7 (`R0.28` ~ `R0.30`: 멀티 플랫폼 매핑 · 프로파일링/메모리 예산 · SwapChain/Device Lost 안정화)

**무엇을**

- `render/graphics_sdk/GraphicsSdkTypes.cpp`: `verifyAdapterTypeMappings()`에 6종 OS Surface(Win32, Xcb, Cocoa→MetalLayer, Xlib/Wayland `Unsupported`, None `InvalidArgument`) 및 3종 `QueueType` 매핑 검증을 추가했다 (`R0.28`).
- `render/graphics_sdk/GraphicsSdkDevice.{hpp,cpp}`: `noteTearingSupport()`, `queryLocalMemoryUsageBytes()` (`queryMemoryBudget`), `checkDeviceStatus()` (`checkStatus`), `markDeviceLost()` 및 `reportSdkError()` 내 `DeviceLost` 자동 감지를 추가했다 (`R0.29`).
- `render/graphics_sdk/GraphicsSdkSwapChain.{hpp,cpp}`: `querySurfacePresentCapabilities()` 기반 `PresentMode::Tearing` 자동 선택, 최소화(`0×0`) 안전 건너뛰기, Vulkan 표면 크기 정합(`surfaceMetrics`), `InvalidState` 시 1회 `syncExtent()` 자동 복구, 런타임 `setVsync()` 스왑체인 재생성(실패 시 롤백)을 구현했다 (`R0.30`).
- `tests/render/CMakeLists.txt`, `tests/render/test_rhi_basic.cpp`: `SandboxPlatform`을 링크하고 실제 창 생성 → SwapChain `acquire/clear/present` → `resize` → `resize(0, 0)` 최소화 → 복귀 → `setVsync(false/true)` 수명 GPU 테스트를 추가했다.
- `docs/graphics-sdk-refactor/{PLATFORM_SUPPORT,DEVELOPMENT_DASHBOARD,REFACTORING_ROADMAP,TEST_REPORT,VERSION_HISTORY,AI_HANDOFF}.md`를 갱신했다.

**왜**

- 멀티 플랫폼 서피스 계약을 자동 테스트로 고정하고, 실기 창 환경에서 발생하는 창 리사이즈·최소화·VSync 토글·Device Lost 시 크래시나 검증 오류 없이 복구되며 VSync OFF Tearing 지연을 개선하기 위해.

**검증** (Windows 11, NVIDIA GeForce GTX 1660 SUPER + WARP, MSVC 19.44.35228.0 RelWithDebInfo, 2026-11-23)

- `SandboxTests --test-suite=render`: **33/33 PASS** (340,535 assertions).
- `sbx_render_tests` (**전체 34/34 PASS, 567 assertions**, 누수 0, 경고 0, 예상 오류 8/8):
  - Legacy D3D12 WARP: 34/34 PASS
  - Graphics SDK D3D12 WARP: 34/34 PASS
  - Graphics SDK D3D12 GTX 1660 SUPER (`tearing 지원`): 34/34 PASS
  - Graphics SDK Vulkan GTX 1660 SUPER + VVL 1.3.290 (`tearing 지원`): 34/34 PASS
- `SandboxClient` Tearing 적용 효과 (`ecosystem_small`, 1920×1080 `--vsync off`):
  - Graphics SDK D3D12: 1052.2 FPS, **1% Low 173.6 FPS** (Legacy 169.7 FPS 초과), **0.1% Low 123.0 FPS** (Legacy 121.9 FPS 초과)
  - Graphics SDK Vulkan: 1489.1 FPS, **0.1% Low 430.3 FPS** (Legacy 382.3 FPS 대비 +12.6% 우위)
- `check_includes.py`, `check_docs.py`, `gen_roadmap.py --check`, `arch_link_boundary_selftest` 모두 통과.

**남은 일**

- Phase 8 (`R0.31` ~ `R0.32`): Graphics UI 프레임워크 연동 인터페이스 및 Dear ImGui 공존 구조 구축.

## 2026-11-23 — Graphics SDK 기반 RHI 리팩토링 Phase 6 (`R0.25` ~ `R0.27`: 멀티스레드 기록 · 다중 Queue · 핫 패스 최적화)

**무엇을**

- `render/rhi/RhiTypes.hpp`, `render/graphics_sdk/GraphicsSdkTypes.cpp`: `QueueType`을 `{ Graphics, Copy, Compute }`로 확장하고 `mapQueueType()`에 1:1 매핑을 연결했다 (Legacy 백엔드는 기존처럼 Graphics 큐로 호환).
- `render/graphics_sdk/GraphicsSdkCommandQueue.{hpp,cpp}`, `GraphicsSdkDevice.{hpp,cpp}`:
  - `GraphicsSdkDevice`에 `m_copyQueue`/`m_computeQueue` 전용 큐 어댑터를 바인딩(`Queues G+Copy+Compute`)하고 `FrameSlot`별 `copyPool`/`computePool`을 분리했다.
  - `GraphicsSdkCommandQueue::submit()`의 1~16개 배치 제출에 스택 인라인 배열을 적용하여 매 프레임 힙 할당을 제거했다.
  - `allocateUpload()`에 4KB 정렬 패딩 병합을 적용하여 프레임당 `Buffer::write()` 호출 수를 1~2회로 최소화했고, `m_recordMutex`로 멀티스레드 병렬 기록(`allocateUpload`, `allocatePushConstant`, `resolvePipelineVariant`)의 스레드 안전성을 확보했다.
- `render/graphics_sdk/GraphicsSdkCommandList.cpp`:
  - `m_recordedPasses` / `m_recordedBindings` 풀 및 `m_passBuffersScratch` / `m_lastBufferStates` 스크래치 벡터 재사용(제출 후 `shared_ptr` 즉시 해제 + capacity 유지), 파이프라인 지연 발행, 동일 상태 버퍼 `transition()` 중복 제거, 정적 타임스탬프 이름 테이블, 디버그 마커 조건부 기록으로 핫 패스 CPU 오버헤드와 힙 할당을 대폭 절감했다.
- `tests/render/test_rhi_basic.cpp`: 4스레드 병렬 커맨드 기록 + 배치 제출(`R0.25`) 및 Copy Queue 전송·동기화(`R0.26`) GPU 테스트 2종을 추가했다.
- `apps/client/Application.{hpp,cpp}`, `apps/client/main.cpp`: `FrameTimings`에 `std::nth_element` 기반 1% Low / 0.1% Low FPS 분포 계측(`p99FrameMs`, `p999FrameMs`)을 추가했다 (`R0.27`).

**왜**

- Phase 5 완료 직후 식별된 CPU 기록·업로드 병목을 해소하고, 다중 Queue(`Copy`/`Compute`) 및 멀티스레드 병렬 커맨드 기록 기반과 1%/0.1% Low FPS 계측 도구를 확보하기 위해.

**검증** (Windows 11, NVIDIA GeForce GTX 1660 SUPER + WARP, MSVC 19.44.35228.0 RelWithDebInfo, 2026-11-23)

- `sbx_render_tests` (**전체 33/33 PASS, 559 assertions**):
  - Legacy D3D12 WARP: 33/33 PASS, 누수 0, Debug Layer 경고 0, 예상 오류 8/8.
  - Graphics SDK D3D12 WARP (`Queues G+Copy+Compute`): 33/33 PASS, 누수 0, 경고 0, 예상 오류 8/8.
  - Graphics SDK D3D12 GTX 1660 SUPER (`Queues G+Copy+Compute`): 33/33 PASS, 누수 0, 경고 0, 예상 오류 8/8.
  - Graphics SDK Vulkan GTX 1660 SUPER + VVL 1.3.290 (`Queues G+Copy+Compute`): 33/33 PASS, 누수 0, VVL 경고 0, 예상 오류 8/8.
- 핫 패스 최적화 효과 (`RelWithDebInfo`, 1920×1080 `--vsync off`):
  - D3D12 `ecosystem_small`: 1762.0 → **2016.2 FPS (+14.4%)**, `render 0.38 → 0.32 ms (-15.8%)`.
  - Vulkan `ecosystem_10k`: 294.1 → **369.4 FPS (+25.6%)**, `render 1.09 → 0.81 ms (-25.7%)`.
  - 동일 세션 0.1% Low FPS: Vulkan `ecosystem_small` 387.5 FPS vs Legacy 382.3 FPS, Vulkan `ecosystem_10k` 24.3 FPS vs Legacy 22.3 FPS (+9.0%).
- `check_includes.py`, `check_docs.py`, `gen_roadmap.py --check` 모두 0 errors 통과.

**남은 일**

- Phase 7 (`R0.28` ~ `R0.30`): 멀티 플랫폼 검증(Windows/Linux/macOS), GPU 프로파일러 통합 및 Device Lost/Resize 복구 안정화.

## 2026-11-23 — Graphics SDK 기반 RHI 리팩토링 Phase 3 · Phase 4 · Phase 5 (`R0.16` ~ `R0.24`)

**무엇을**

- `tools/shader/gen_gfxsdk_spirv.py`, `render/graphics_sdk/GraphicsSdkSpirvData.hpp`, `render/graphics_sdk/GraphicsSdkShaders.{hpp,cpp}`: 7종 내장 셰이더(14개 스테이지: `basic_color`, `basic_texture`, `sprite`, `terrain`, `grid`, `lines`, `imgui`)를 D3D12(`gfx::compileHlsl()` SM5.1 프로세스 캐시), Vulkan(단일 디스크립터 셋 SPIR-V 1.3 + `OpTypeImage` Depth 정규화), Metal(MSL)로 변환하는 셰이더 계층을 구현했다 (`SDK-REQ-001`).
- `render/graphics_sdk/GraphicsSdkTypes.cpp`: `Format::R16Uint` → `gfx::Format::R16UNorm`(`terrain.ps`에서 정확한 `u16` 복원), 정점 `Format::R32Uint` → `gfx::VertexFormat::Float`(`sprite.vs`에서 `asuint()` 복원) 매핑을 추가했다 (`SDK-REQ-002`).
- `render/graphics_sdk/GraphicsSdkPipeline.hpp`, `GraphicsSdkDevice.{hpp,cpp}`, `GraphicsSdkCommandList.cpp`:
  - 바인딩된 `RhiSampler` `(filter, address)` 조합별 PSO 변형 캐시(`resolvePipelineVariant`) 및 슬롯별 전용 `pushBuffer`(256 KB)를 구현했다 (`SDK-REQ-005`, `006`).
  - 공용 6-인덱스 쿼드 스트립 버퍼(`m_quadStripIndexBuffer`) + 동적 스트립→리스트 변환 및 2D CPU 와인딩 컬링(`tryDrawWithCpuCulling`)을 구현했다 (`SDK-REQ-003`, `004`).
  - `prepareAndReplay()`에 렌더 패스 진입 전 Vertex/Index/Constant 버퍼 상태 사전 전이 스캔을 추가했다.
  - 1-layer `"sprite atlas"` 텍스처를 `TextureDimension::Texture2DArray`로 생성하고, Vulkan 부분 업로드 전 1회 `fullSlice` 제로 초기화를 수행하도록 수정했다.
  - GraphicsSDK D3D12/Vulkan의 `DestBlendAlpha = ZERO` 불일치(`SDK-REQ-009`)에 대해 불투명 RT Readback 알파 불변량 보정(`applyOpaqueAlphaFixup`)을 구현했다.
  - 정적 매핑 Upload 버퍼의 `lastUploadedShadow` 변경 감지를 추가하여 `SandboxClient`의 `Cannot overwrite a buffer in flight` 오류를 해소했다.
- `tests/render/CMakeLists.txt`: `SBX_RENDER_TEST_FILTER`를 완전 제거하여 31개 전체 GPU 골든 이미지 테스트가 CTest 기본 대상이 되도록 전환했다.
- `docs/graphics-sdk-refactor/*`, `docs/17-SOURCE-MAP.md`: Phase 3~5 완료 상태, 테스트 보고서 및 `RelWithDebInfo` 성능 비교 기준선을 반영했다.

**왜**

- `GraphicsSDK::Core` 공개 API(고정 커밋 `9345c181`) 위에서 Sandbox의 모든 내장 셰이더, 스프라이트 배치, 지형·그리드·디버그 선 패스 및 Dear ImGui 1.92 렌더링을 수정 없이 100% 골든 이미지 일치로 구동하기 위해.

**검증** (Windows 11, NVIDIA GeForce GTX 1660 SUPER + WARP, MSVC 19.44.35228.0 RelWithDebInfo, 2026-11-23)

- `sbx_render_tests` (**전체 31/31 PASS, 527 assertions**):
  - D3D12 WARP + Debug Layer: 31/31 PASS, 누수 0, Debug Layer 경고 0, 예상 오류 8/8, 해제 382.
  - D3D12 GTX 1660 SUPER + Debug Layer: 31/31 PASS, 누수 0, Debug Layer 경고 0, 예상 오류 8/8, 해제 382.
  - Vulkan GTX 1660 SUPER + VVL 1.3.290: 31/31 PASS, 누수 0, VVL 경고 0, 예상 오류 8/8, 해제 382.
- `SandboxClient` 실기 검증:
  - `--world ecosystem_small --rhi dx12 --rhi-debug --frames 300 --vsync off --safe-mode --no-audio`: Debug Layer 경고 0 · 오류 0 정상 종료.
  - `RelWithDebInfo` 1920×1080 `--vsync off` (Phase 6 최적화 전): `ecosystem_small` D3D12 1762.0 FPS (`render 0.38 ms`) / Vulkan 1663.7 FPS (`render 0.41 ms`), `ecosystem_10k` D3D12 346.2 FPS (`render 0.81 ms`) / Vulkan 294.1 FPS (`render 1.09 ms`).
- 전체 `ctest --test-dir build/windows-msvc-gfxsdk -C RelWithDebInfo -j 4`: **99/99 실행 테스트 100% PASS** (`render_tests_warp` 31/31 0.99 sec 포함, `studio_gui_smoke` 1건 Skipped), 결정론 16/16 일치.
- `check_includes.py` (801파일 0건), `check_docs.py` (302파일 0건), `gen_roadmap.py --check` (24문서 0건) 모두 통과.

**남은 일**

- Phase 6 (`R0.25` ~ `R0.27`): ResourceSet 캐싱·스크래치 버퍼 재사용·멀티스레드 커맨드 기록, Dedicated Copy Queue 활용, Upload Ring 이중 복사 제거 및 1% Low / 0.1% Low FPS 벤치마크 하네스 구축으로 Legacy 대비 성능 개선 달성.

## 2026-11-22 — Graphics SDK 기반 RHI 리팩토링 Phase 0 · Phase 1 · Phase 2 (`R0.1` ~ `R0.15`)

**무엇을**

- `cmake/SbxOptions.cmake`, `render/CMakeLists.txt`: `SBX_USE_GRAPHICS_SDK` 옵션(기본값 `OFF`)을 추가하고, `ON`일 때 `find_package(GraphicsSDK CONFIG REQUIRED)`로 `GraphicsSDK::Core`를 `SandboxRender`에 `PRIVATE` 링크하며 `render/graphics_sdk/*.cpp`를 컴파일하도록 구성했다 (`OFF`일 때는 기존 `render/dx12/`, `render/vulkan/`, `render/metal/` 그대로 유지).
- `render/graphics_sdk/`: `GraphicsSdkTypes`, `GraphicsSdkResource`, `GraphicsSdkPipeline`, `GraphicsSdkCommandQueue`, `GraphicsSdkSwapChain`, `GraphicsSdkDevice`, `GraphicsSdkCommandList`, `GraphicsSdkFactory`를 구현했다.
  - Stage-Before-Record 지연 재생(`RecordedOp` + `flushPendingUploads`)으로 Sandbox의 지속 CPU 포인터(`allocateUpload`, `map`) 계약과 Graphics SDK의 `observedVersion` 계약을 정합시켰다.
  - `FrameSlot`별 `gfx::CommandPool` · `gfx::CommandList` 소유권 관리 및 슬롯별 SDK Upload 링 버퍼를 구현하여 멀티 프레임 링 래핑 시 Vulkan `Upload buffer busy`를 해결했다.
  - `HandlePool` 세대형 핸들, `DeferredDestructionQueue` 지연 해제, `beginTimestampScope`/`endTimestampScope` 기반 GPU 타임스탬프 변환, `PipelineValidation` 오프라인 리플렉션 검증을 연결했다.
- `docs/graphics-sdk-refactor/`: Phase 0 정밀 분석, API 호환성 매트릭스(`API_COMPATIBILITY.md`), SDK 확장 요구사항(`SDK_REQUIREMENTS.md`, `SDK-REQ-001`~`008`), 실측 성능 기준선(`BENCHMARK_BASELINE.md`), 비교표, 로드맵(`R0.1`~`R0.35`), 테스트 보고서 및 AI 인수인계 문서를 작성했다.

**왜**

- 자체 D3D12 · Vulkan · Metal 백엔드의 중복 구현을 독립적인 `GraphicsSDK::Core` 기반으로 통합하면서, 기존 Sandbox 기능·결정론·Legacy 백엔드와의 비침투적 공존을 보장하기 위해.

**검증** (Windows 11, NVIDIA GeForce GTX 1660 SUPER + WARP, MSVC 19.44.35228.0 RelWithDebInfo, 2026-11-22)

- Phase 0 Legacy 기준선: `sbx_render_tests` D3D12 WARP / D3D12 HW / Vulkan HW 31/31 PASS, `sbx_bench --only render` (10k: 0.235 ms, 50k: 1.218 ms), `SandboxClient` 1920×1080 `--vsync off` (`ecosystem_small`: D3D12 2843.8 FPS / Vulkan 3631.9 FPS, `ecosystem_10k`: D3D12 604.3 FPS / Vulkan 623.7 FPS).
- Phase 1·2 Graphics SDK 빌드(`SBX_USE_GRAPHICS_SDK=ON`):
  - `SandboxTests --test-suite=render`: 33/33 test cases (340,535 assertions) PASS (`verifyAdapterTypeMappings` 포함).
  - `sbx_render_tests` (Phase 7A + 8B Timestamps + 7B Validation 10개 코어 RHI 케이스): D3D12 WARP, D3D12 GTX 1660 SUPER, Vulkan GTX 1660 SUPER(+ VVL 1.3.290) 모두 10/10 PASS, 리소스 누수 0, Debug Layer / VVL 경고 0, 예상 오류 8/8.
  - 전체 `ctest` (`build/windows-msvc-gfxsdk`): 99/99 실행 테스트 100% PASS (`studio_gui_smoke` 1건 Skipped), 결정론 골든 해시 16/16 일치.
  - `python tools/check_includes.py --root .`, `python tools/check_docs.py --root .`, `python tools/gen_roadmap.py --root . --check` 모두 통과.

**남은 일**

- Phase 3 (`R0.16`~`R0.18`): `SDK-REQ-001`~`006`(오프라인 리플렉션 수용, `R16Uint`/`R32Uint`, `TriangleStrip`, `CullMode`, Push Constants, 동적 Sampler) 해소 후 셰이더 드로우 파이프라인(`test_rhi_draw`) 및 상위 렌더 패스(Phase 4~5) 전체 활성화.

## 2026-11-19 — Object → Prefab — 인스펙터 "Prefab 으로 만들기" (v0.13 ST-08-6, ADR-0167)

**무엇을**

- editor/PrefabFromEntity: 새 id 검사 ("<읽은 팩>.<이름>" · 이미 있음 거절), 개체 값 → Prefab JSON — 바탕 = 지금 Prefab 의 raw (render.* 같은
  표시 컴포넌트 · 태그 · 분류 — 개체 값으로 볼 수 없는 것), 덮어쓰기 = Inspector 컴포넌트 값, 빼기 = core.prefab · persist.persistence ·
  core.contacts · core.velocity · core.tags (V3 — 엔진 관리) · WorldState · transform 의 position · 개체 참조 필드. 제안 id (_variant).
- Editor::prefabFromEntity: EditContent (새 Prefab — 되돌리면 null) + core.prefab ChangeComponent (없으면 AddComponent) 를 한 되돌리기 단위.
- 인스펙터: "Prefab 으로 만들기" (접기) — id 칸 (제안) · [만들기] (검사가 틀리면 꺼지고 이유).

**왜**

- 사용자 창 QA: Object 에서 Prefab 을 만들 수 없다 (감사 2장 9) — Prefab 은 콘텐츠 창의 JSON 으로만.
- 시험 중 엔진 결함 둘을 찾아 앞 커밋 (e087879) 에서 고쳤다 (일시정지 편집 복제 · 보이지 않는 컴포넌트 오버라이드).

**검증** (Windows MSVC, 2026-11-19)

- 디버그 · /WX 빌드, test_prefab_from_entity (값 → JSON · 로컬 서버 일시정지 — 거절 둘 · 만들기 · 잇기 · 오버라이드 0 · 새 Prefab 배치 ·
  되돌리기), 전체 ctest. 단추 · 접기 · 제안은 창 QA — MANUAL-QA v0.13 ST-08-6 [ ].

**남은 일**

- 팩 파일로 남기기는 콘텐츠 창의 [저장] (Prefab JSON) — 한 단추로 묶기는 [계획]. P0 (ST-08-2 ~ 6) 끝 — 창 QA 와 P1 (v0.14).

## 2026-11-19 — 일시정지 편집의 컴포넌트 변경 복제 · 보이지 않는 컴포넌트 오버라이드 (ST-08-6 에서 찾음)

**무엇을**

- core SimulationWorld::applyPayload: AddComponent · ChangeComponent 와 Prefab 전파 (EditContent.propagate) 가 바뀐 틱을 시계 틱
  (m_clock.tick) 으로 찍었다. 복제 (ReplicationWriter) 는 변경 스탬프 (m_changeStamp — tick() 마다 오른다) 와 견준다. 일시정지면 시계 틱이
  멈춰 있어 변경이 기준 스탬프보다 작아 **클라이언트에 가지 않았다** (Inspector 로 고친 회전 · Prefab 잇기). 셋 다 m_changeStamp 로.
  시뮬레이션 값 · 해시와는 관계없다 (changedAt 은 복제만 쓴다 — 골든 해시 그대로, 아래 검증).
- editor Editor::prefabOverrides: Inspector 에 보이지 않는 컴포넌트 (EditorVisible 아님 — core.velocity · ai.path) 는 host.components 에
  없어 "Prefab 에서 뺌" 으로 나왔다 (토끼마다). 볼 수 없는 것은 판단하지 않는다.

**왜**

- Object → Prefab (ST-08-6) 을 일시정지 편집에서 시험하다 — 잇기 (core.prefab ChangeComponent) 가 받아들여졌는데 클라이언트 값이 그대로,
  잇고 난 개체에 오버라이드 둘이 남았다.

**검증** (Windows MSVC, 2026-11-19)

- test_editor_session 의 새 시험 (일시정지 — 회전 두 번 바꾸기가 둘 다 복제 · 갓 놓은 토끼의 오버라이드 0), 로컬 서버 편집 시험 셋,
  전체 ctest (골든 해시 · det_* 그대로).

**남은 일**

- 없음.

## 2026-11-19 — Sprite → Object — 에셋을 월드에 끌어 놓기 (v0.13 ST-08-5, ADR-0167)

**무엇을**

- editor/SpriteDrop: 계획만 (파일 · 월드를 바꾸지 않는다) — 프로젝트 팩 (content/ 아래 · 설치한 패키지 아님) 중 처음 읽은 것, 머티리얼
  "<팩 폴더>/<파일 이름>" (UI 디자이너의 image 끌어 놓기와 같은 이름), Prefab "<팩 id>.<id 마디>" = core.transform + render.sprite
  {material, size [1, 1], layer 10}, 같은 그림의 Prefab 은 재사용 · 같은 id 다른 그림이면 _2.
- Application::dropSpriteOnWorld: asset::ensureAssetMaterial (asset:<id> — 옮겨도 그대로) → WorldSession::reloadPackMaterials (디스크의
  materials.json 을 다시 — reloadPackMaterialsFromDisk; 콘텐츠의 원문은 팩을 읽은 때 것) → Editor::editContent (오버레이 Prefab — 되돌리기 ·
  세이브) → Editor::placePrefab (배치 툴과 같은 CreateEntity · 되돌리기 — placeAt 을 나눴다). 서버가 명령 차례대로 Prefab 다음 개체.
- 끌어 놓기: 에셋 끌기 (에셋 창 · 프로젝트 창, SBX_ASSET) 가 창이 없는 곳 (가운데 — 월드) 위면 풍선, 놓는 프레임에 그 자리 (카메라 →
  월드). 창 위에 놓으면 그 창의 것.

**왜**

- 사용자 창 QA: Sprite 를 끌어 Object 를 만들 수 없다 (감사 2장 8) — 배치는 Prefab 을 먼저 JSON 으로 만들어야 했다.

**검증** (Windows MSVC, 2026-11-19)

- 디버그 · /WX 빌드, test_sprite_drop (계획 + 헤드리스 앱 — 머티리얼 다시 읽기 · 개체 자리 · 거절 0 · edit.undo · 재사용 · 시작 월드 저장 →
  에셋 이름을 바꾸고 다시 열기), 전체 ctest. 마우스 끌기 · 그림 표시는 창 QA — MANUAL-QA v0.13 ST-08-5 [ ].

**남은 일**

- 그림 크기 (픽셀 → 칸) 는 1 × 1 고정 — 인스펙터의 render.sprite size 로 고친다 (ST-08-12). Prefab 은 개체 되돌리기와 따로 남는다.

## 2026-11-18 — 스크립트 열기 · 새 스크립트 · 스크립트 창 Ctrl+S (v0.13 ST-08-4, ADR-0167)

**무엇을**

- ContentPanel: scriptIdForFile (읽은 팩 폴더의 scripts/ 아래 · id 규칙 안의 .ts → 오버레이 id — 설치한 패키지 빼기), openScriptFile
  (팩에 있으면 openScript, 팩을 읽은 뒤 생긴 파일이면 디스크 글로 새 항목 · 저장 기준 = 연 때의 디스크), createScriptFile (틀 →
  saveScriptEdit — [저장 (팩 파일)] 과 같은 문서 서비스 길로 곧바로 파일, 이미 있는 파일 · id 거절).
- 프로젝트 창: .ts 두 번 클릭 = OpenScript, 팩 폴더의 맥락 메뉴 · [+ 스크립트] = 이름만 묻고 services::newScriptPath → NewScript.
  Application 이 콘텐츠 창을 연다.
- 스크립트 창에 초점이면 Ctrl+S = [저장 (팩 파일)] (ImGui 키 조합 — macOS 는 Cmd), 앱의 editor.save (월드 저장) 는 그때 쉰다.
  단추 글자 "저장 (팩 파일) Ctrl+S".

**왜**

- 사용자 창 QA: 스크립트를 어디서 여는지 · 새 파일을 어떻게 만드는지 모른다, Ctrl+S 가 스크립트를 저장하지 않는다 (감사 2장 6 · 7 · 15).

**검증** (Windows MSVC, 2026-11-18)

- 디버그 · /WX 빌드, test_script_assist (파일 → id · 열기 둘 · 새 스크립트 · 거절 · 다시 읽으면 컴파일), test_project_files (팩 폴더 판정 ·
  NewScript · 이름 거절), 전체 ctest. 두 번 클릭 · Ctrl+S 키는 창 QA — MANUAL-QA v0.13 ST-08-4 [ ].

**남은 일**

- 여러 스크립트 탭 · Ctrl+Shift+S (다른 이름으로) 는 ST-08-13 (v0.14). 창 QA.

## 2026-11-18 — Project Explorer — "프로젝트" 창 (v0.13 ST-08-3, ADR-0167)

**무엇을**

- editor/services/ProjectFiles (UI 없음): 프로젝트 폴더 트리 (폴더 먼저 · 이름 순 · .sandbox · build · .git · .meta · 심볼릭 링크 숨김) ·
  거르기 · 새 폴더 · 이름 바꾸기 · 옮기기 · 복제 · 휴지통 · 새 스크립트 자리. 새 이름은 project::checkRelativePath (P4), 고칠 경로는
  '..' · 절대 경로 · 숨김 · 심볼릭 링크 · 지킴 (매니페스트 · content · assets · worlds) 거절. assets/ 는 asset::moveAsset · deleteAsset
  (.meta 동행 · 경로 참조 고침 · 참조가 있으면 거절) — 폴더는 파일마다. 복제한 에셋은 .meta 없이 (같은 id 충돌 NG-12).
- editor/ui/ProjectExplorerPanel: 트리 (깊이 우선 목록 → TreeNode) · 찾기 · 맥락 메뉴 · F2 · Delete · 확인 창 · 끌기 (에셋 = SBX_ASSET
  id, 그 밖 = SBX_FILE) · 폴더로 놓기 · PNG 두 번 클릭 = 에셋 창. 2 초쯤마다 다시 훑는다 (밖에서 바뀐 파일).
- 셸: ShellView.project (기본 켜짐 — 에셋 창은 보기 메뉴로), scene 배치의 왼쪽 아래 · scripting 배치의 왼쪽, "windows" 이름 "project".

**왜**

- 사용자 창 QA: 프로젝트 파일 탐색기가 없다 (STUDIO-UX-AUDIT 2장 5). 에셋 창 (assets/) · 콘텐츠 창 (종류별 id) 으로 나뉘어 폴더 ·
  스크립트 파일이 보이지 않았다.

**검증** (Windows MSVC, 2026-11-18)

- 디버그 · /WX 빌드, test_project_files (서비스 다섯 경우 + 헤드리스 창 — 묻는 창 열림 · applyExplorerAsk (이름 바꾸기 · 에셋 id · 휴지통 거절). 클릭 · Enter 주입은 헤드리스에서 입력 칸에 닿지 않아 창 QA 로), test_studio_shell, 전체 ctest.
  심볼릭 링크 시험은 만들 권한이 없으면 건너뛴다 (Windows 개발자 모드 아님 — CI Linux 가 본다). 창 QA 는 사람 — MANUAL-QA v0.13 ST-08-3.

**남은 일**

- 스크립트 열기 · 새 스크립트 (ST-08-4), 에셋을 월드에 놓기 (ST-08-5). 휴지통 되살리기 화면 · 가져오기 (OS 파일 끌어 놓기) 는 [계획].

## 2026-11-18 — Studio 창 닫기 · Creator 기본 창 (v0.13 ST-08-2, ADR-0167)

**무엇을**

- 모든 Creator 도킹 창 (편집 · 인스펙터 · 목록 · 콘솔 · 빌드 · 테스트 · UI 디자이너 · 에셋 · 월드 · 게임 · 행동) 의 Begin 에 p_open —
  탭에 X, 닫으면 ShellView 칸이 꺼진다 (보기 메뉴로 다시). 그리기 함수에 `bool* open = nullptr` (기존 호출 그대로).
- ShellView 기본값 = scene 배치의 적은 창 (목록 · 인스펙터 · 편집 · 콘솔 · 에셋) — 빌드 · 테스트 · 월드 · 게임은 꺼짐.
  presetView (scene · scripting · play) — 배치를 고르면 그 창도 켠다.
- 켜진 창을 studio.json "windows" (이름 배열) 에 — 바뀔 때만 쓴다, 다음 실행도 같고 시작 프리셋이 덮지 않는다 (presetSetsView).
- CTest studio_layout 의 "그린 창" 을 콘솔로 (빌드 창은 기본으로 닫힘), studio_gui_smoke 는 "windows" 로 모든 창을 켠다.

**왜**

- 사용자 창 QA: 창이 너무 많고 닫을 수 없다 (STUDIO-UX-AUDIT 2장 2 · 3).

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드, test_studio_shell (배치 창 · windows 왕복 · 헤드리스 앱 — 기본 창 · 끄면 studio.json · play/scene) ·
  test_layout_service (windows 키), 전체 ctest. 창 (X 클릭 · 다시 열기) 은 사람 QA — MANUAL-QA v0.13 ST-08-2 [ ].

**남은 일**

- 창 QA. 프로젝트 창 (ST-08-3) 이 기본 창의 에셋 자리를 맡는다.

## 2026-11-18 — Studio UX 감사 · 보완 계획 — ST-08 묶음 (ADR-0167)

**무엇을**

- 사용자 창 QA 보고 (창이 많고 닫을 수 없음 · 프로젝트 탐색기 없음 · 스크립트 열기 · Sprite → Object · Object → Prefab · 빌드 메뉴 ·
  시작 삼각형 · 인스펙터 · 작업 공간 · 레이아웃) 를 소스 (StudioShell · Application · ClientRenderer · ContentPanel · AssetBrowser ·
  Inspector · Layout · Build · core/asset · core/content · CreateEntity) 와 맞춰 상태로 나눴다 — docs/qa/STUDIO-UX-AUDIT.md.
- 재사용 (AssetRefs · ensureAssetMaterial · openScript · scriptTemplate · DocumentService · CreateEntity · PrefabDiff · 명령 표) 과 새로
  만들 것 (ProjectFiles 서비스 · 프로젝트 창 · 월드의 끌어 놓기 받기 · Object → Prefab) 을 나눴다.
- ST-08-1 ~ 14 등록: P0 (ST-08-2 ~ 6) = v0.13, P1 (ST-08-7 ~ 13) = v0.14, P2 (ST-08-14) = v0.21. FEATURE_MATRIX F-133 ~ 138,
  29-STUDIO-UI 8장.

**왜**

- v0.13 의 "Studio 만으로 (CLI 없이)" 를 막는 것만 알파 진입 전제로 두고, 나머지는 그 버전으로 — v0.13 에 한꺼번에 넣지 않는다.
  Scene/Game 뷰 분리 (ST-06-11) 는 당기지 않는다. 스케일은 core.transform 에 필드가 없어 (시뮬레이션 · 세이브 호환) 만들지 않는다.

**검증**

- gen_roadmap (문제 0) · check_docs (0 problem). 코드 변경 없음.

**남은 일**

- ST-08-2 ~ 6 구현 (이어서). 모든 ST-08 의 창 QA 는 사람 (MANUAL-QA).

## 2026-11-18 — 자동 재시작 게임의 자동 플레이 — playFinished 가 Finished 에서 끝 (ADR-0166)

**무엇을**

- core playFinished = 게임 세션 Finished (또는 maxTicks) — restart: auto 도. 다음 판은 서버 (ServerHost::reachedStop ·
  autoRestartDue) 의 일이고 판정도 서버에 따로 있다. test_play_script 에 restart auto 오목 사본. 문서 13.

**왜**

- 오목 개발 (dogfood) 에서: restart auto 인 게임은 sbx test (헤드리스 러너 — 재시작 없음) 가 다음 판을 기다리며 단계 상한까지
  돌았다 (1600 단계 OutOfRange).

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,955,975 모두 통과, 전체 ctest 97 개 — 96 통과 · studio_gui_smoke SKIPPED (sample_omok 포함) — 앞 커밋
  (samples/omok) 과 같이 검증.

**남은 일**

- 없음.

## 2026-11-18 — v0.13 M7-T1: samples/omok — 오목 (v0.12 끝 dogfood, ADR-0166)

**무엇을**

- 사용자 요청 ("12 버전 끝나고 알파테스트 전에 프로젝트를 만들어 오목 개발"): 제작자의 길로 samples/omok — sbx new --template board
  에서 시작, 15 × 15 · 한 컴퓨터의 두 사람 · 다섯 줄 승리 (네 방향, 다섯 이상) · 무승부, HUD (차례 · 돌 수 · 승리 · 다시 하기),
  마우스 칸 고르기, 판 그리기 (onRender), 돌 그림 (PNG — sbx asset import). 자동 플레이 셋 (expect tick · hash).
- unit test_omok_sample (자동 플레이 셋 · 중간 판 세이브 → 로드), CTest sample_omok. 개발 기록 docs/qa/DOGFOOD-v0.12-omok.md
  (막힌 것 여덟 — 셋은 엔진을 고침: 앞 두 커밋과 다음 커밋, 넷은 [계획]). 등록부 M7-T1 Done, 17 · 13.

**왜**

- 알파 시험 전에 제작자 흐름에서 막히는 곳을 먼저 찾는다. M7-T1 의 기준 (스크립트 규칙 · UI · 세이브 — 자동 플레이 승자 · 해시,
  중간 판 세이브 → 로드) 을 채운다.

**검증** (Windows MSVC, 2026-11-18)

- sbx test samples/omok 셋 통과, 헤드리스 서버 = 로컬 플레이 = 패키지 (hash 0xb696055b754c77aa, tick 53), test_omok_sample ·
  sample_omok 통과. 전체 검증은 다음 커밋과 같이 (자동 재시작 고침이 이 샘플을 쓴다).

**남은 일**

- 창에서 마우스 · HUD · 다시 하기 (MANUAL-QA). 기록 3 장의 [계획] 넷.

## 2026-11-18 — sbx new --template --pack-id — 템플릿 팩 이름 바꾸기 (ADR-0166)

**무엇을**

- createProjectFromTemplate(…, packId) · sbx new --pack-id: 팩 폴더 · pack.json id · 팩 안 글 (json · ts · md) · 자동 플레이 ·
  시작 월드 (world.json · entities.jsonl) 의 "<옛>." · "<옛>/" · "<옛>" 낱말 (앞이 id 글자 · '.' 가 아닌 것만) · 매니페스트 (팩 ·
  게임 모드) 를 바꾸고, 시작 월드를 해시 확인 없이 열어 다시 저장, 자동 플레이의 expect.hash 를 뺀다. 문서: 15, 13.

**왜**

- 오목 개발 (dogfood) 에서: 팩을 손으로 바꾸면 시작 월드가 옛 팩 · 옛 컴포넌트 이름을 가리켜 P5 · D2 로 열리지 않았고, sbx resave
  도 실패 — world.json 의 해시를 손으로 고쳐야 했다.

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 통과, test_project_template "--pack-id" 통과. 다섯 템플릿 (board · dungeon · physics · minigame · survival) 을
  --pack-id mygame 으로 만들어 sbx test 모두 통과 (같은 결과 · 틱). 만들다 찾은 것: 넘겨받은 팩 id (string_view) 가 바꾸는
  매니페스트 칸을 가리켜 게임 모드가 안 바뀌었다 — 복사해 쓴다.

**남은 일**

- 팩이 여럿인 템플릿 · 이미 만든 프로젝트의 팩 이름 바꾸기 (Studio) [계획].

## 2026-11-18 — 게임 UI 행동 {"game": start · restart · abort} — "다시 하기" 버튼 (ADR-0166)

**무엇을**

- ui/model UiAction::Kind::Game (op start · restart · abort — 모르는 값 U1 · 다른 키 U3), Application 이 게임 명령으로
  (gameCommand — 게임 패널의 시작 · 중단 · 재시작과 같은 길, 권한은 서버). 문서: ADR-0166, 20 5장 이벤트, 13.

**왜**

- 오목 개발 (dogfood) 에서: 끝난 판 (Finished) 은 신호를 받지 않아 UI 로 새 판을 열 수 없었다 (게임 패널만).

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 통과, test_ui_document "게임 진행 버튼" 통과. 오목 HUD 의 "다시 하기" 가 쓴다 (samples/omok — 다음 커밋).

**남은 일**

- 창에서 누르기는 MANUAL-QA.

## 2026-11-18 — v0.12: GCC 시험 충돌 고침 (7e2834b 의 CI — test_data_form 의 매달린 범위 for)

**무엇을**

- test_data_form "팩 Prefab 왕복" 의 `for (… : componentForm(…)->fields)` — 임시 Expected 의 멤버를 범위 for 로 돌아 C++20 에서
  임시가 먼저 사라진다 (GCC Debug 에서 SIGSEGV, MSVC 는 우연히 살았다). 폼을 변수에 두고 돈다.

**검증**

- 디버그 빌드 · 그 시험 통과. GCC 는 다음 CI 로.

**남은 일**

- 없음.

## 2026-11-18 — v0.12: GCC · Clang 빌드 고침 (833256d 의 CI — ScriptProfileInfo 의 새 필드 engine)

**무엇을**

- RT-06-11 이 ScriptProfileInfo 에 더한 engine 을 test_client_script_session 의 지정 초기화가 빠뜨려 GCC
  (-Wmissing-field-initializers) · Clang (-Wmissing-designated-field-initializers) 이 오류 (CI = -Werror). 시험에 `.engine = {}`, 필드에
  기본 초기화 `{}`. MSVC 는 경고하지 않는다.

**검증**

- 디버그 빌드 · client 시험 통과. GCC · Clang 은 다음 CI 로.

**남은 일**

- 없음.

## 2026-11-18 — v0.12 NG-20: 통합 시험 — 보석 동굴 (ADR-0165)

**무엇을**

- samples/dungeon "보석 동굴" (템플릿 dungeon): 팩 dun — 지형 타일 (dun.floor · dun.wall + tiles.png 의 칸), Prefab 변형 (dun.slime_red
  inherits dun.slime), 주인공 애니메이터 (idle · walk · cheer), 키보드 + 게임패드 게임 키, 서버 dun.game (물리 앞 setVelocity · 트리거
  보석) · client dun.fx (키 → 신호, 보석 → playAnimation cheer). 시험용 단색 스프라이트 시트 셋 (.meta).
- unit test_v012_integration: 새 프로젝트 → 가져오기 → 콘텐츠 → 지형 칠하기 맵 → 시작 월드 저장 → 검사 → 빌드 → 패키지 자동 플레이
  (승리) + 리플레이 → 저장 · 불러오기 · 나란히 해시 → 리플레이 해시. 샘플 worlds/main 은 이 시험이 만든다 (SBX_NG20_WRITE_SAMPLE).
- CTest sample_dungeon (헤드리스 서버 = 로컬 플레이 = 패키지). 문서: ADR-0165, 13, 17, 등록부 NG-20 Done, v0.12 통합 시험 칸.

**왜**

- 카드 NG-20 (헤드리스 흐름 · 세이브 → 로드 · 리플레이 해시). v0.12 기능이 한 게임에서 같이 도는지 — 창 없이 매 커밋.

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드 통과 (/WX 가 getenv C4996 을 잡아 UserSettings 와 같은 꼴로), 단위 시험 assertions 1,955,868
  모두 통과, 전체 ctest 96 개 — 95 통과 · studio_gui_smoke SKIPPED
  (sample_dungeon · project_templates 포함). sbx test samples/dungeon — 통과 (tick 134 win).
- 시험을 쓰다 찾은 것: (1) client 스크립트의 `e.entity !== null` 은 필드라 좁혀지지 않는다 (S404) — 지역 변수로, 검사기의 필드
  좁히기는 [계획]. (2) 리플레이 헤더의 startWorldHash 는 부르는 쪽이 채운다 (sim_check 처럼 — 시작 세이브의 해시). (3) 일시정지로
  저장한 시작 월드는 자동 플레이가 돌지 않는다 — 바로 도는 게임은 sbx resave --resume 처럼 풀어서 저장.

**남은 일**

- 창에서 타일 · 애니메이션 그림 · 실제 패드는 MANUAL-QA. v0.12 릴리스 노트 · 제품 버전은 창 QA 뒤 (v0.8 ~ v0.11 과 같이).

## 2026-11-18 — v0.12 ST-06-11 판정: Scene/Game 뷰 분리를 v0.21 로 (ADR-0164)

**무엇을**

- ADR-0123 의 "v0.12 시작 때 판정" 을 v0.12 의 끝 (다른 태스크 Done) 에서 했다 — 목표 버전 v0.12 → v0.21 (팀 · 협업 · 플러그인),
  P3 그대로. ADR-0164, ADR-0123 Superseded (목표 버전), 등록부 (gen_roadmap).

**왜**

- 재검토 조건 셋이 모두 없다: 게임 카메라 · 비율이 필요한 템플릿 · 요청 없음 (v0.12 템플릿은 같은 뷰로 된다), 플랫폼 창 층의 다중 창
  없음, 렌더러 뷰 둘은 세 백엔드 변경인데 완료 기준이 창 QA 뿐 (자동 검증 없음).

**검증**

- 문서 검사 (check_docs) · gen_roadmap 통과. 코드 변경 없음.

**남은 일**

- v0.13 제작자 사용성 시험 (ST-06-12) 에서 요청이 나오면 다시 판정.

## 2026-11-18 — v0.12 ST-06-10: 데이터 폼 · 트리거 그래프 캔버스 (ADR-0163)

**무엇을**

- editor/services/DataForm: 컴포넌트 리플렉션 (필드 · Hint · FieldMeta) 으로 Prefab JSON ↔ 폼 — 종류 (켜기 · 정수 · 수 · 좌표 · 글자 ·
  Prefab · 행동 · 개체 참조 / 그 밖 = 읽기만), 정규 값 + set, setFormField (종류 · 범위 자르기 · 정수 반올림 · validateJson — 원자적),
  기본값으로, 컴포넌트 더하기 · 빼기 (엔진 관리 거절). "콘텐츠" 창의 Prefab "폼" 탭.
- editor/ui/TriggerCanvas: 트리거 "그래프" 탭 — 노드 상자 (범주 색) · 연결 곡선 (else 붉게), 자리 = pos 또는 깊이 · 행, 끌어 옮기기
  (pos 정수), 오른쪽 점에서 끌어 잇기 (Shift = else), 연결 점 오른쪽 클릭 = 지우기, 잇기 규칙 (거절 이유 표시). 도우미는 ImGui 없이.
- 문서: ADR-0163, 10 8장, 13, 17, 등록부 ST-06-10 Done.

**왜**

- 카드 ST-06-10 (스키마 → 폼 왕복). Prefab 은 JSON 글로만, 트리거는 목록 폼만 있었다 (10 8장 [계획]). 폼은 원본 JSON 하나를 고쳐
  검사 · 적용 길이 그대로다.

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,955,702 모두 통과 (test_data_form 셋 — 카탈로그 왕복 · 팩 Prefab 왕복 ·
  거절 · 그래프), 전체 ctest 95 개 — 94 통과 · studio_gui_smoke SKIPPED (project_templates 는 작업 중인 samples/dungeon 을 치운 뒤 따로 통과). 창의 폼 ·
  캔버스 조작은 MANUAL-QA.

**남은 일**

- Rule · Behavior 폼, 그래프의 노드 더하기 · 여러 개 고르기 · 확대 [계획].

## 2026-11-18 — v0.12: GCC · Clang 빌드 고침 (32c6c8e 의 CI — test_input_triggers 의 Rig{keys})

**무엇을**

- tests/unit/client/test_input_triggers.cpp 의 Rig 에 생성자 — Rig{keys} 가 나머지 필드 (in · raw · gate) 를 빠뜨려 GCC ·
  Clang 의 -Wmissing-field-initializers (CI = -Werror) 에 걸렸다. MSVC 는 경고하지 않는다.

**검증**

- 디버그 빌드 · 그 시험 통과. GCC · Clang 은 다음 CI 로 (로컬 clang-cl 없음).

**남은 일**

- 없음.

## 2026-11-18 — v0.12 ST-06-6: 편집기 그룹 · Hierarchy 검색 (ADR-0162)

**무엇을**

- editor/services/HierarchyService: 검색 낱말 (글자 · #번호 · prefab: · tag: · group: — 모두 맞아야, 대소문자 무시), 편집기 그룹
  (이름 · saveId 멤버 · 접기 — 개체 하나는 그룹 하나, editor.json 왕복), 목록 줄 만들기 (그룹 머리 → 펼친 개체 → 그룹 없는 개체).
- persist.persistence 에 Replicated — 클라이언트가 saveId 를 안다 (그룹이 세이브를 넘어 개체를 기억). EntityRow 에 saveId · 태그.
- Editor::groupSelection · ungroupSelection · saveGroups · loadGroups, 목록 패널 (검색 칸 · 그룹 이름 · 묶기 · 빼기 · 머리 줄 접기 ·
  그룹 지우기), Application 이 로컬 서버의 저장 · 불러오기가 받아들여지면 세이브 폴더 editor.json (IEditorHost::savedWorldFolder).
- 문서: ADR-0162, 02 14장, 10 11장, 13, 14 7.19, 17, 25, FEATURE_MATRIX F-105, 등록부 ST-06-6 Done.

**왜**

- 카드 ST-06-6 (10k 측정). netId 는 불러오기마다 새로라 그룹은 saveId 로 — 로컬 서버는 스레드에서 돌아 서버 월드를 읽을 수 없으니
  saveId 를 복제한다 (생성 때 한 번, 해시 · 세이브와 무관).

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드 통과 (/WX 가 시험의 for … break 를 C4702 로 잡아 if 로), 단위 시험 assertions 1,955,309 모두 통과
  (그룹 · 검색 · 목록 · 로컬 세션 saveId · editor.json),
  10k 측정 Debug 4.0 ms (처음 20 ms — saveId → 그룹 표로 5 배), 복제 · 세이브 · 해시 시험이 saveId 복제 뒤에도 그대로, 전체 ctest
  95 개 — 94 통과 · studio_gui_smoke SKIPPED. 골든 해시 그대로.

**남은 일**

- 멀티 편집의 그룹 공유 · 부모-자식 변환 [계획]. 목록 패널의 실제 창 조작은 MANUAL-QA.

## 2026-11-18 — v0.12 RT-06-11: AccessSet 선언 · Debug 검사 · 엔진 시스템 프로파일 (ADR-0161)

**무엇을**

- core/ecs/AccessSet (restricted · reads · writes — declare().read<…>().write<…>()), ISystem::access() (기본 = 선언 없음).
  기본 파이프라인의 여덟 (PathCollect · Sensor · Behavior · PathRequest · Movement · Lifecycle · Collision · RandomWalk) 이 선언,
  Interaction · ResolveIntents 는 Rule 리플렉션이라 선언 없음 (주석).
- Registry 접근 감시: SystemScheduler 가 System 실행 동안 선언을 걸고, read · tryRead · has · write · tryWrite · view (Read · Write ·
  Exclude) · poolByStableId 가 선언 밖이면 로그 + SBX_ASSERT (Debug 만 — Release 는 코드 없음). 결과 · 해시 그대로.
- 서버: ScenarioRunner::step 에 ISystemProfiler (steady 진단 시계) — ServerStats 끝에 엔진 시스템 표 (이름 · 단계 · 호출 · 합 · 최대,
  32 행), 프로토콜 22. Studio "스크립트 프로파일" 창에 "엔진 시스템" 표 (ms/틱 · 최대 · 몫) — 스크립트가 없어도 보인다.
- 문서: ADR-0161, 03 2.2, 08, 13, 17, 22 8장 · 버전 행, versioning · VERSION-MIGRATION-MATRIX (프로토콜 22), 등록부 RT-06-11 Done.

**왜**

- 카드 RT-06-11 (선언 밖 단언) — 22 8장 병렬화 계획의 ① ②. 선언이 있어야 RT-09-3 이 겹침을 판단하고, 단계 시간이 있어야 병렬의
  시작 조건 (단계 하나가 틱의 30 %) 을 본다.

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,951,368 모두 통과 — Debug 의 전체 단위 시험 · det 시나리오가 선언 밖 접근
  없이 돈다 (선언을 처음 넣은 그대로 통과), 위반 시험 (단언 둘) · 감시 해제, ServerStats 엔진 표, 전체 ctest 95 개 — 94 통과 ·
  studio_gui_smoke SKIPPED. 골든 해시 그대로.

**남은 일**

- 리소스 (SpatialIndex · IntentBuffer · EventStream) 의 선언 · 선언으로 자동 병렬은 RT-09-3 [계획].

## 2026-11-18 — v0.12 RT-06-13: 게임패드 바인딩 · Hold · Double Tap · Combo (ADR-0160)

**무엇을**

- ActionMap 바인딩 종류 Gamepad — "Pad.A" · "Pad.B" · "Pad.X" · "Pad.Y" · "Pad.LB" · "Pad.RB" · "Pad.Back" · "Pad.Start" · "Pad.LS" ·
  "Pad.RS" · "Pad.Up" · "Pad.Down" · "Pad.Left" · "Pad.Right" (연결된 어느 패드든, 수정자 없음 — 붙이면 오류). bindingPressed ·
  bindingActive · captureBinding (키 다시 묶기) 가 패드 버튼을 안다.
- 팩 input.json "triggers": hold · doubleTap · combo (ms 1 ~ 5000, combo 2 ~ 8 단계) = 바인딩 없는 가상 게임 키. buildPlayKeys 가
  검증 (틀린 정의는 경고 · 그것만 뺀다) 한 뒤 가상 키를 더하고, PlayGate::update(…, now) 가 Context 로 거른 원본으로 판정 — 앱은
  월드 입력 프레임 시계 (m_inputClock) 를 넘긴다. 스크립트 keyDown · keyPressed · onAction 이 그대로 읽는다.
- 문서: ADR-0160, 07 5장, 11 input.json, 13, FEATURE_MATRIX F-214, 등록부 RT-06-13 Done (gen_roadmap).

**왜**

- 카드 RT-06-13 (트리거 판정). 패드는 UI 이동에만 쓰였고, 길게 · 두 번 · 콤보는 스크립트가 프레임 시간을 세야 했다 — 메뉴
  Context 와 프레임 차례를 게임마다 다시 맞추지 않게 엔진의 게임 키 경로에 둔다.

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드 통과 (/WX 가 PlayGate::update 의 매개변수 now 가 지역 변수를 가린 것을 잡아 nowSeconds 로), 단위 시험
  assertions 1,951,296 모두 통과 (test_input_triggers 둘 — 패드 바인딩 · 트리거 판정),
  전체 ctest 95 개 — 94 통과 · studio_gui_smoke SKIPPED.

**남은 일**

- 스틱 · 트리거 축 바인딩 · 트리거 위의 트리거 · 키 설정 화면의 트리거 편집 [계획]. 실제 패드 (XInput) 는 MANUAL-QA.

## 2026-11-18 — v0.12 RT-06-15: 오디오 믹서 · 2D 위치 (ADR-0159)

**무엇을**

- client 스크립트 ctx.playSoundAt(id, x, y) (위치 소리 — 믹서의 패닝 · 감쇠 그대로) · ctx.stopSound(id) (그 id 로 낸 목소리 모두) ·
  ctx.setVolume(bus, v) ("master" · "sfx" · "ambient" · "ui", 0 ~ 1 자름). 재생 · 멈춤 · 볼륨은 한 줄 (ClientScriptSound::Op — 부른
  차례, 프레임마다 32). Host 지문 0x128b3513e1ca4c25, client 바인딩 31, SDK 다시 생성.
- 팩 sounds.json "loop" · "pitch" (0.25 ~ 4). PackSounds::applyScriptSounds (NetworkSession 이 부른다) · SoundLibrary 가 id 마다 낸
  목소리를 기억 (끝난 것은 다음 기록 때 거둠).
- 리스너 = 카메라 가운데 (Application — 월드 프레임마다 setListener). 사용자 client.json "audio" = 버스 볼륨 시작 값 (main).
- 문서: ADR-0159, 07 7장, 11 sounds.json, 15 client.json, 19 client API, 13, 21 · 22 · versioning · VERSION-MIGRATION-MATRIX (지문),
  FEATURE_MATRIX F-228, 등록부 RT-06-15 Done (gen_roadmap).

**왜**

- NG-17 의 믹서는 패닝 · 감쇠 · 버스 · 반복 · pitch 를 이미 안다 — 게임이 쓸 길 (자리 · 멈춤 · 볼륨) 과 리스너 연결이 빠져 있었다.

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,951,210 모두 통과 (test_audio_output "오디오 믹서 · 2D 위치" — 장치 없는
  믹서 표본으로 패닝 · 감쇠 · 반복 · 멈춤 · 버스 볼륨, client.json audio), 전체 ctest 95 개 — 94 통과 · studio_gui_smoke SKIPPED.

**남은 일**

- 실제 장치의 좌우 · 거리 소리는 MANUAL-QA (세 OS — NG-17 과 같이). 음악 스트리밍 · OGG · 효과 · 도플러 [계획].

## 2026-11-18 — v0.11: ALSA 설정 캐시 풀기 (9e936a2 의 CI — linux-clang-asan LeakSanitizer)

**무엇을**

- AlsaDevice 가 소멸할 때 (장치를 닫은 뒤 · dlclose 앞) snd_config_update_free_global 을 부른다 (이름으로 찾고, 없으면 건너뜀).

**왜**

- CI linux-clang-asan 의 project_own_png (SandboxClient 창 실행) 가 LeakSanitizer 로 실패 — snd_pcm_open 이 읽은 alsa.conf 의
  전역 캐시 (66,666 바이트 · 2,049 할당) 가 프로세스 끝까지 남는다 (열기에 실패해도). 같은 CI 의 GCC · Clang · macOS · Windows 는
  통과 (v0.11 GCC · Clang 고침 9e936a2 확인).

**검증**

- Windows 에서는 이 파일을 빌드하지 않는다 (Linux 전용) — 다음 CI 의 linux-clang-asan 으로 확인한다.

**남은 일**

- CI 결과 확인.

## 2026-11-18 — v0.12 ST-06-5: Prefab 변형 · 오버라이드 · 전파 (ADR-0158)

**무엇을**

- 변형: Prefab "inherits": "<부모 id>" — 로드 끝 (crossCheck 의 id 정렬 뒤) 에 부모의 푼 값 위에 컴포넌트마다 키 단위 덮어쓰기,
  "<컴포넌트>": null 로 빼기, tags · name · category 는 안 쓰면 부모 것. 깊이 4 · 순환 · 문자열 아님 = V2, 없는 부모 = 참조 검사 V2.
- 오버라이드 = 저장하지 않는 값의 차이: core/content/PrefabDiff (정규 JSON — 기본값 + 값 → readJson → writeJson, Changed ·
  Added · Removed, core.transform · 엔진 관리 제외, followPatch).
- 전파: EditContent.propagate (기본 false — 지금 명령 · 리플레이 · 골든 그대로, kSimVersion 4 그대로). true 면 같은 명령 안에서
  정의가 바뀐 Prefab · 변형의 개체마다 saveId 차례로 옛 값 그대로인 필드만 새 값 (patchJson 원자적), 새 컴포넌트 붙임, 없어진
  컴포넌트는 옛 값 그대로일 때만 뗌, 태그 · opaque 도. 와이어: EditContent 끝에 bool — 프로토콜 21. 명령 JSON 은 true 일 때만.
  EditContent 에 생성자 (propagate 를 생략한 {kind, id, value} 가 GCC · Clang -Wmissing-field-initializers 에 걸리지 않게).
- Studio: Prefab 편집 (Editor::editContent) 과 그 되돌리기는 propagate. Inspector 가 오버라이드 필드를 강조 · "● 더함" · "Prefab
  에서 뺌 [되살리기]" · "Prefab 값으로" (Editor::revertToPrefab — ChangeComponent · AddComponent · RemoveComponent, 되돌리기 한 칸).
- 문서: ADR-0158, 02 · 03 · 08 · 10 · 11 · 13 · 17 · 22 · 25, versioning · VERSION-MIGRATION-MATRIX (프로토콜 21), FEATURE_MATRIX
  F-108, 등록부 ST-06-5 Done (gen_roadmap).

**왜**

- 카드 ST-06-5 (det 시험 — 전파 순서 · 해시). 오버라이드 목록을 상태로 저장하면 세이브 · 해시 · 복제 · 모든 쓰기 경로가 목록을
  고쳐야 한다 — 차이 계산은 쓰기 경로를 모른다. EditContent 가 언제나 전파하면 kSimVersion 을 올려야 하고 골든은 툴체인마다 있어
  모든 툴체인을 다시 기록해야 한다 — 비트 하나로 고른다.

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,950,759 모두 통과 (test_prefab_variants 넷 — 변형 해석 · 거절 다섯 ·
  오버라이드 차이 · 전파 det (같은 입력 = 같은 해시 · propagate false 와 다름 · 세이브 → 로드 같은 해시 · JSON 왕복), 로컬 세션
  Studio Prefab 편집 · Inspector 되돌리기, test_messages 의 propagate 왕복 · 프로토콜 21), 전체 ctest 95 개 — 94 통과 ·
  studio_gui_smoke SKIPPED (CI 전용). 골든 해시 그대로 (det_*_golden 통과 — kSimVersion 4).

**남은 일**

- opaque (render.*) 전파는 서버 상태 · 세이브 · 새로 보는 클라이언트에 — 이미 보는 클라이언트는 다시 보일 때까지 늦다 [계획]
  (opaque 갱신 복제). 중첩 Prefab · 배열 원소 단위 오버라이드 · 명시 오버라이드 목록 [계획]. Inspector 강조는 MANUAL-QA (창).

## 2026-11-18 — v0.12 RT-06-14: 2D 애니메이션 클립 · 상태 기계 (ADR-0157)

**무엇을**

- 팩 presentation/animations.json (클라 전용 — contentHash 밖): 클립 (시트 머티리얼 · grid · frames · fps 1 ~ 60 · loop) · 애니메이터
  (initial · states → 클립 · 전이 from/"*" · to · when moving/still/end/always · flipWithVelocity). 틀린 항목은 그것만 빼고 경고, 다른
  팩의 클립을 써도 된다. 로더는 원문만 PackInfo.animations.
- apps/client/presentation/Animation (AnimationLibrary · stepAnimation): 시간 = 복제 월드의 렌더 틱 (30 TPS), 전이는 프레임마다 한 번
  (정의 차례 첫째), 좌우 속도로 뒤집기. SpriteExtraction 이 Prefab "render.animator" 개체마다 클립의 시트 · 칸 (NG-15 의 sub) ·
  kSpriteFlipX 를 채운다 (상태는 netId 마다, 사라진 개체는 가끔 정리).
- client 스크립트 ctx.playAnimation(e, state) — 전이 없이 그 상태를 처음부터 (프레임마다 256, 트랩난 호출의 것은 버림). Host 지문
  0xe8e97ec0f91deab4, client 바인딩 28, SDK 다시 생성.
- 문서: ADR-0157, 06 8.1, 11 animations.json, 13, 17, 19 client API, 21 · 22 · versioning · VERSION-MIGRATION-MATRIX (지문),
  FEATURE_MATRIX F-229, 등록부 RT-06-14 Done (gen_roadmap).

**왜**

- 걷기 · 맞기 같은 상태 그림 (카드 RT-06-14 — 상태 전이). 애니메이션은 보이는 것 — 시뮬레이션 컴포넌트로 두면 해시 · 세이브 · 복제
  대역을 그림에 쓴다. 같은 렌더 틱이면 클라이언트끼리 같은 프레임이라 결정론 표시에 충분하다.

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,950,533 모두 통과 (test_animation 넷 — 해석 · 경고 넷 · 팩 사이 클립,
  프레임 반복 · 멈춤 · 끝, 전이 · 뒤집기 · 같은 입력 = 같은 결과, 로컬 세션의 토끼 칸 · ctx.playAnimation → hit → idle), 전체 ctest
  95 개 — 94 통과 · studio_gui_smoke SKIPPED (CI 전용).
- 시험을 쓰다 찾은 것: JSON 객체 키는 이름 차례로 읽힌다 — states 의 상태 번호 · initial 기본값은 이름 차례 (문서에 적었다).

**남은 일**

- 블렌딩 · 뼈대 · 프레임 이벤트 · Studio 미리보기 [계획]. 실제 창에서의 재생은 MANUAL-QA (NG-20 통합 시험이 흐름을 잇는다).

## 2026-11-18 — v0.12 NG-15: 2D 타일맵 — 지형 머티리얼 + 시트의 칸 그림 (ADR-0156)

**무엇을**

- 타일 = 지형 머티리얼 (칠하기 PaintTerrain · 세이브 · WorldHash · 복제 · moveCost 막힘은 지금 것 그대로 — kSimVersion · 형식 ·
  프로토콜 그대로). 그림: presentation/materials.json 의 "terrain/<id>" 에 sprite 가 있으면 그 칸을 그림으로.
- 머티리얼 "cell": [열, 행] · "grid": [열 수, 행 수] → Material::sub (시트 한 장의 칸, 1 ~ 4096 · 둘이 같이 — 틀리면 오류) ·
  Material::textured. SpriteDraw::sub — SpriteBatcher 가 아틀라스 자리 안에서 비율로 uv (뒤집기 그대로).
- 클라이언트 추출: 그림 있는 머티리얼이 있으면 팔레트와 같이 타일 표 (TileSprite), 보이는 칸 (카메라 ∩ 월드) 마다 스프라이트 하나
  (레이어 0 · 깊이 가장 아래, 32,768 칸 넘으면 색만). 개체의 render.sprite 머티리얼도 sub 를 쓴다.
- 문서: ADR-0156, 05 3.2, 06 8.1, 11 materials.json, 13, FEATURE_MATRIX F-128, 등록부 NG-15 Done (gen_roadmap).

**왜**

- GM-39 — 지형 칠하기는 있고 스프라이트 타일 · 타일셋이 없었다. 따로 된 타일 층은 세이브 · 해시 · 복제 · 편집기를 두 겹으로 만든다 —
  지형이 곧 타일.

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,950,347 모두 통과 (test_tilemap 넷 — 머티리얼 칸 · 거절, 묶기의 sub uv · 뒤집기, emitTiles 보이는
  칸 · 상한, 팩 칠하기 → 저장 → 불러오기 → 같은 해시 · 벽 타일이 막음), 전체 ctest 95 개 — 94 통과 · studio_gui_smoke SKIPPED (CI 전용).

**남은 일**

- 장식 타일 층 · 자동 타일 · 타일 회전 [계획]. 실제 창에서 타일 그림 확인은 MANUAL-QA.

## 2026-11-18 — v0.12 RT-06-6: ShapeCast — ctx.shapeCast (ADR-0155)

**무엇을**

- ctx.shapeCast(x0, y0, x1, y1, radius) → Entity | null — 반지름 radius 의 원 쓸기 = 각 충돌 원의 반지름을 radius 만큼 키운 raycast
  (같은 식 · 차례 (t, saveId) · 시작에 겹치면 t 0 · 길이 256, 반지름 0 ~ 32). ScriptHost::raycast 를 sweep 으로 묶었다 (radius 0 =
  raycast 그대로).
- Host 표 매개변수 상한 kMaxHostParams 4 → 5 (.sbc import 인자 상한도 — 형식 번호 그대로). 지문 0xf8098f2fe1551dbf. SDK 다시 생성.
- 문서: ADR-0155, 19 질의 표, 22 5장 · 버전 행, 13, 21 · versioning · VERSION-MIGRATION-MATRIX (지문), FEATURE_MATRIX F-217, 등록부
  RT-06-6 Done (gen_roadmap).

**왜**

- 굵은 탄 · 몸통 쓸기 판정 (카드 RT-06-6 — raycast 시험과 같은 표). 다섯째 매개변수 (반지름) 때문에 상한을 올렸다 — 상태로 두면
  질의가 앞 호출에 기댄다.

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,950,307 모두 통과 (충돌 질의에 shapeCast 여덟 — 반지름 0 = raycast · 굵은
  원 · 사이 지나감 · 위 원 · 거꾸로 · 거절 셋), 전체 ctest 95 개 — 94 통과 · studio_gui_smoke SKIPPED.

**남은 일**

- layer · mask 거르기 (raycast 와 같이) [계획].

## 2026-11-18 — v0.11: GCC · Clang 빌드 고침 (5a2e8d1 의 CI — -Wmissing-field-initializers)

**무엇을**

- 시험의 집합 초기화가 새 필드를 빠뜨렸다 — SoundAsset::samples (test_action_map 의 Null 백엔드 시험 둘), PlayParams::position
  (test_audio_output 의 pitch 0 거절 — 이름 있는 변수로). MSVC 는 경고하지 않아 로컬 /WX 를 지났다.
- 같은 김에 GCC -Wsign-conversion 이 볼 자리 (WavDecoder 의 채널 곱 · 나눗셈, SimulationContacts 의 트리거 비트) 를 명시 변환으로,
  ALSA 장치의 쓰지 않는 필드 (m_channels — Clang -Wunused-private-field) 를 뺐다.

**왜**

- 5a2e8d1 의 CI (Linux gcc · clang · asan · macOS) 가 SandboxTests 컴파일에서 멈췄다 — Windows 만 통과.

**검증** (Windows MSVC, 2026-11-18)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,950,153 모두 통과. clang-cl 은 이 PC 에 없어 (VS LLVM 폴더에 clang-format ·
  clang-tidy 뿐) GCC · Clang 은 CI 로 본다.

**남은 일**

- CI 결과 확인.

## 2026-11-17 — v0.11 NG-19: 통합 시험 — 구슬 모으기 (samples/orbs · 템플릿 physics) · 폭주 시험 (ADR-0154)

**무엇을**

- samples/orbs (template.json — physics): 서버 orb.game (월드 상태 orb.play, 신호 orb.push → 방향, onPrePhysics 의 setVelocity —
  물리 명령, triggerEnter (구슬 쪽) → 동전 줍기 · 셋이면 승리 표시, collisionEnter → 벽 수), client orb.fx (onAction → 신호,
  onEvent → playSound, onRender → 구슬 둘레 원), 동전 = core.trigger, 머티리얼 (색) · 키 · sounds.json + assets/sfx (생성한 사인파 WAV) ·
  playthrough (오른쪽 → 위 → 왼쪽: 동전 틱 27 · 62 · 117, 벽 75, 승리 tick 118) · README.
- CTest sample_orbs (헤드리스 서버 = 로컬 플레이 (Null 오디오, sounds.json 올림) = 패키지 같은 결과, 서버 · client 스크립트 트랩 0),
  project_templates 에 physics.
- test_contact_events "폭주": 트리거 무더기 33 × 17 을 순간 이동으로 한 틱에 떼어 겹침 변화가 4,096 을 넘게 — 버리고 셈 · 이벤트 예산
  건너뜀 셈 · 트랩 0 · 계속.
- 문서: ADR-0154, 13, 15 (템플릿 physics), MANUAL-QA (창으로 orbs), 18 · CURRENT_STATUS, 등록부 NG-19 Done (gen_roadmap).

**왜**

- v0.11 의 기능 (8b · 물리 명령 · 트리거 · 충돌 이벤트 · onRender · 소리) 을 한 게임에서 같이 — 서버 (권위 · 해시) · 클라이언트 (입력 ·
  소리 · 그리기) · 렌더 (선 목록) · 오디오 (표시 쪽) 의 책임이 나뉘어 도는지. 폭주 (24 Q1) 는 정확히 세는 단위 시험으로.

**검증** (Windows MSVC, 2026-11-17)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,950,153 모두 통과 (새 "폭주"), 전체 ctest 95 개 — 94 통과 · studio_gui_smoke
  SKIPPED (새 sample_orbs 7 초 — 서버 · 로컬 플레이 · 패키지 같은 결과 Finished · win · tick 118 · 해시 0xae729fa32349bd6b, project_templates
  넷). 창 · 장치는 열지 않았다.

**남은 일**

- 수동 QA (창으로 orbs — 원 · 소리 · 승리, NG-17 세 OS 소리) 뒤 v0.11 출시 판정 · 릴리스 노트 (v0.8 ~ v0.10 과 같이).

## 2026-11-17 — v0.11 NG-17: 오디오 출력 — 소프트웨어 믹서 · OS 장치 · WAV · 팩 sounds.json (ADR-0153)

**무엇을**

- foundation/audio/WavDecoder — WAV PCM 8 · 16 · 24 · 32 · float (EXTENSIBLE), 1 · 2 채널, 8 ~ 192 kHz, 10 분 (믿지 않는 파일).
- platform/audio/MixerAudioBackend (IAudioBackend) — 선형 리샘플 (× pitch) · 볼륨 × 버스 × 마스터 · 2D 패닝 · 거리 감쇠 · 반복 · 끝 →
  update 가 거둔다, 한 뮤텍스. IAudioDevice · createSystemAudioDevice: Windows waveOut (winmm) · macOS AudioQueue · Linux ALSA
  (libasound.so.2 dlopen) · 그 밖 null.
- SoundAsset::samples (f32 PCM). 앱: 헤드리스 · --no-audio 면 Null, 아니면 장치 위의 믹서 (못 열면 Null — 경고).
- 팩 presentation/sounds.json (PackInfo.sounds — 원문, contentHash 밖) → apps/client/presentation/PackSounds (WAV 디코드 → 백엔드 →
  SoundLibrary), NetworkSession 이 열 때 올리고 client.playSound(id) 를 재생 (모르는 id 는 센다). importer .wav = "sound@1",
  A8 (부르지 않는 에셋) 이 sounds.json 의 file 도 참조로 본다.
- 문서: ADR-0153 (ADR-0095 결정 2 의 miniaudio 후보를 대신 — 상태 줄만), 07 7장, 26, 11, 13, 17, MANUAL-QA (세 OS 소리), FEATURE_MATRIX
  F-227 · F-228, CURRENT_STATUS, 등록부 NG-17 → Review (구현 · 시험 끝 — 세 OS 출력 수동 QA 남음) (gen_roadmap).

**왜**

- v0.11 의 "기본 오디오 출력" — 외부 라이브러리 (miniaudio) 를 받아 들이는 대신 필요한 만큼 (효과음 · 버스 · 2D) 직접 만들었다 (외부
  의존 · 원본 검토 없이). Linux 는 ALSA 개발 파일 없는 빌드 PC · CI 를 위해 dlopen.

**검증** (Windows MSVC, 2026-11-17)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,950,142 모두 통과 (새 test_audio_output 5 — 디코더 · 믹서 · 패닝 · 리샘플 · 팩
  sounds.json · playSound → 재생 · Null), 렌더 시험 통과, 전체 ctest 94 개 — 93 통과 · studio_gui_smoke SKIPPED (project_templates 의
  한 번 실패는 아직 커밋하지 않은 다음 작업의 예제가 디스크에 있었던 것 — 그 작업에서 고쳐 통과). 장치는 열지 않았다 (헤드리스 ·
  시험은 장치 없이 render).

**남은 일**

- 세 OS 에서 실제로 들리는지 (MANUAL-QA). OGG · 스트리밍 · 낮은 지연 (WASAPI · AUHAL) · 위치 소리 API (RT-06-15) · sounds.json 프로젝트
  검사 · 에셋 옮기기의 sounds.json 참조 고쳐 쓰기 [계획].

## 2026-11-17 — v0.11 RT-06-9: client onRender · Draw API (ADR-0152)

**무엇을**

- 콜백 표: client onRender Active (v0.11) — 허락 EcsRead · Draw. 검사기 (client 시스템만 — 서버면 S426, Draw 는 onRender 에서만 S404).
- .sbc 형식 16 — 시스템 표 onRender (client 만), 검증기 · 역어셈블 · 코드 생성.
- Host 표: client.drawColor (0xRRGGBBAA number — 호출마다 흰색) · drawLine · drawCircle · drawRect · drawText (월드 좌표), Draw 권한.
  지문 0xd9bce63b33f33c2b.
- ClientScriptHost 의 그리기 목록 (프레임 1,024 — 넘으면 버리고 센다, 좌표 · 반지름 · 색 거절은 HostError — 그 호출의 그리기를 버린다),
  ClientScriptSystems 가 모든 onLateUpdate 뒤에 onRender.
- 화면: apps/client/presentation/ScriptDraws — 선 · 원 (32) · 사각형 → RenderWorld::script (DebugPass 안 · debug 앞 — 렌더러는 선 목록만),
  글자 → ScriptOverlayInfo::texts → ImGui 배경 목록. NetworkSession::extract · scriptOverlay 가 옮긴다.
- SDK 다시 생성 (ClientSystemDefinition.onRender · draw 함수).
- 문서: ADR-0152, 19 21.5 · 26장, 22 (3장 표 · 버전 행), 24 C1, 06 8.1, 13, 17, 21 · versioning · VERSION-MIGRATION-MATRIX (.sbc 16 · 지문),
  18 · CURRENT_STATUS · FEATURE_MATRIX F-212, 등록부 RT-06-9 Done (gen_roadmap).

**왜**

- 조준선 · 범위 원 · 떠 있는 글자처럼 매 프레임 그리는 표시를 스크립트로 — 권위 ECS · GPU 는 만지지 못하게 (24 C1). 선 + 색 = 매개변수
  5 개라 Host 표 상한 (4) 을 늘리는 대신 색을 호출 안의 상태로 두었다.

**검증** (Windows MSVC, 2026-11-17)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,950,062 모두 통과 (새 test_client_render 4 — 검사기 · .sbc 16 · 차례 · 명령 ·
  화면 변환 · 상한 1,024 (1,100 → 76 셈) · 거절 트랩 · 도우미의 Draw 실행 검사), 렌더 시험 통과, 전체 ctest 94 개 — 93 통과 ·
  studio_gui_smoke SKIPPED. 창은 띄우지 않았다 (화면의 선 · 글자 모양은 수동 QA).

**남은 일**

- 화면 좌표 · 채운 도형 · 이미지 그리기 [계획] (HUD 는 게임 UI). 창에서 보이는지는 NG-19 의 수동 QA 와 같이.

## 2026-11-17 — v0.11 RT-06-5: 충돌 · 트리거 Enter / Exit — 단계 16a (ADR-0151)

**무엇을**

- GameEventKind CollisionEnter (8) · CollisionExit (9) · TriggerEnter (10) · TriggerExit (11) — 구독 키 collisionEnter … (tags 는
  자기 쪽). e.entity = 자기, e.targets = [상대] (새 GameEvent 칸 없음), e.x · y = 자기 위치. Host 지문 0xbfb4c2ec4ff6844e.
- CollisionSystem 이 밀기 전 겹침 쌍 (작은 saveId, 큰 · 트리거 비트) 을 SystemContext::contacts 로 모은다 (구독이 있을 때만 —
  항목마다 자기 목록 → 합쳐 정렬).
- core.contacts (Persistent — 세이브 · 해시): 겹친 양쪽 개체에 상대 saveId 오름차순 (16 까지) · 트리거 비트.
- 단계 16a (core/simulation/SimulationContacts): 개체마다 16 쌍 (양쪽이 남길 때만) → 지난 쌍 (core.contacts) 과 (a, b) 차례로 비교 →
  바뀐 쌍 (틱 4,096 — 넘으면 세고 버린다) → core.contacts 고쳐 쓰기. 17d 에 쌍마다 두 방향 사실 (죽은 쪽은 null · 틱 처음 위치).
- client 구독 → 복제 이벤트 (netId · targets [상대]) — 프로토콜 20 (GameEvents 가 받는 종류에 8 ~ 11).
- 검사기 · SDK (SystemEvents 키 넷) · 카탈로그 27.
- 문서: ADR-0151, 19 18장, 22 (버전 행 · 3 · 5장), 03, 05, 08 (프로토콜 20), 13, 17, versioning · VERSION-MIGRATION-MATRIX · 21 (지문 ·
  프로토콜), 18 · CURRENT_STATUS · FEATURE_MATRIX F-216, 등록부 RT-06-5 Done (gen_roadmap).

**왜**

- 충돌 · 트리거 미니게임 (NG-19) 의 바탕 — 스크립트가 "부딪혔다 · 들어왔다 · 나갔다" 를 이벤트로 받는다. 쌍 집합은 틱을 넘는 상태라
  세이브 · 해시에 있어야 불러온 월드가 같은 겹침을 다시 Enter 로 알리지 않는다 — 기존 세이브 · 해시가 그대로 싣는 개체 컴포넌트로
  두었다. 밀고 난 위치로 재면 반지름 합에 딱 닿아 깜빡이므로 밀기 전 겹침으로.

**검증** (Windows MSVC, 2026-11-17)

- 디버그 빌드 · /WX 빌드 통과 (첫 /WX 는 시험의 지역 이름 가림 C4456 — 고쳐 통과), 단위 시험 assertions 1,949,371 모두 통과 (새
  test_contact_events 4 — 틱 16 triggerEnter · 47 triggerExit · 52 collisionEnter, 세이브 → 로드 이벤트 · 해시, 지운 개체 Exit,
  16 쌍 상한, client 복제, 구독 없음), 렌더 시험 통과, 전체 ctest 94 개 — 93 통과 · studio_gui_smoke SKIPPED. 골든 해시 ·
  kSimVersion 4 그대로 (구독이 없으면 단계 · 상태 없음).

**남은 일**

- 둘 다 같은 틱에 지워진 쌍은 Exit 가 없다 (문서). Stay · 화면 좌표 그리기 없음. RT-06-9 onRender, NG-17 오디오, NG-19.

## 2026-11-17 — v0.11 RT-06-4: 트리거 표시 core.trigger · layer · mask 확인 (ADR-0150)

**무엇을**

- core.trigger (u8 reserved — Persistent · EditorVisible) — core.collider 와 함께 두면 겹쳐도 밀어내지 않는다 (밀지도 밀리지도).
  CollisionSystem 의 항목에 trigger, 겹침 판정 뒤 한쪽이라도 트리거면 push 를 더하지 않는다.
- layer · mask 거르기는 Phase 5B 부터 있었다 (두 쪽 다 (내 layer & 상대 mask) ≠ 0) — 시험으로 확인 (한쪽만 맞으면 겹치지 않는다).
- 카탈로그 26 (core.trigger). 시험 test_collision_trigger.
- 문서: ADR-0150, 05 4.3, 11, 22 5장, 13, FEATURE_MATRIX F-216, 등록부 RT-06-4 Done (gen_roadmap).

**왜**

- RT-06-5 의 triggerEnter · Exit 가 쓸 "겹침만" 콜라이더. core.collider 에 필드를 더하면 Hashed 컴포넌트라 모든 콜라이더 개체의
  해시 (골든 · 리플레이) 가 바뀌어 kSimVersion 5 가 필요하다 — 붙인 개체만 바뀌는 표시 컴포넌트로 했다.

**검증** (Windows MSVC, 2026-11-17)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,949,338 모두 통과 (새 test_collision_trigger — 보통 쌍 −0.4 · 0.6, 트리거 ·
  layer · mask 쌍은 그대로, 세이브 → 로드 해시), 렌더 시험 통과, 전체 ctest 94 개 — 93 통과 · studio_gui_smoke SKIPPED. 골든 해시 ·
  kSimVersion 4 그대로.

**남은 일**

- RT-06-5 (16a 겹침 쌍 → collision · trigger Enter · Exit), 스크립트에서 트리거 여부 읽기 (엔진 컴포넌트 표) 는 필요할 때.

## 2026-11-17 — v0.11 RT-06-3: 물리 명령 — applyForce · applyImpulse · setVelocity · teleport (ADR-0149)

**무엇을**

- Host 표: ctx.applyForce · applyImpulse · setVelocity · teleport (Entity, number, number) → void, HostCapability::PhysicsCommand —
  onPrePhysics 에서만 (onTick 은 S404 · HostError). Host API 1, 지문 0x7e7024b2d198fb7c.
- core/simulation/PhysicsCommand (명령 · 틱 상한 1,024 · 값 상한 ±1e6). ScriptHost::physics 가 호출마다 모으고 (거절은 지금 —
  없는 개체 · 유한하지 않은 값 · 컴포넌트 없음 · 틱 상한 → HostError), endCall(true) 가 SimulationWorld::queuePhysicsCommands 로.
- SimulationWorld::applyPhysicsCommands — 8b 의 모든 호출 뒤 · Movement 앞에 (saveId, 넣은 차례) stable sort, 질량 1 (힘 × 1/30 ·
  충격 = 속도 변화 · 속도 = 값 · 순간 이동은 경계로 자름). 틱 안에서 비운다 — 세이브 · 해시 · 리플레이에 새 칸 없음.
- SDK 다시 생성 (sdk/ · 예제 다섯).
- 문서: ADR-0149, 19 17.2, 22 (버전 행 · 3.2 · 5장), 03, 24 V3, 13, 21 · versioning · VERSION-MIGRATION-MATRIX (지문), 18 ·
  CURRENT_STATUS · FEATURE_MATRIX F-216, 등록부 RT-06-3 Done (gen_roadmap).

**왜**

- 물리 앞의 스크립트가 같은 틱의 적분에 힘 · 충격을 넣는 길. 22 3.2 의 "onTick (다음 틱 적용)" 은 틱을 넘는 대기열 (세이브 · 해시의
  새 칸) 이 되고 동결된 onTick 허락 집합에도 없다 — onPrePhysics 에서만으로 좁혔다 (onTick 은 ctx.write 로 같은 일).

**검증** (Windows MSVC, 2026-11-17)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,949,320 모두 통과 (새 test_physics_commands 4 — 속도 · 충격 · 힘 · 순간 이동의
  값 · 경계, 두 시스템의 차례, 거절 셋 (NaN · 컴포넌트 없음 · 틱 1,025 개 — 그 호출을 버린다), onTick S404, 세이브 → 로드 해시),
  렌더 시험 통과, 전체 ctest 94 개 — 93 통과 · studio_gui_smoke SKIPPED. 골든 해시 · kSimVersion 4 그대로 (명령이 없으면 같다).

**남은 일**

- RT-06-4 collider layer · mask · trigger → RT-06-5 충돌 · 트리거 이벤트, RT-06-9 onRender, NG-17 오디오, NG-19.

## 2026-11-17 — v0.11 RT-06-2: server onPrePhysics — 단계 8b (ADR-0148)

**무엇을**

- 콜백 표: server onPrePhysics Active (v0.11) — 허락 EcsRead · PhysicsCommand · Random · Time · Log. 검사기가 defineSystem 의
  onPrePhysics 를 받고 (서버 시스템만 — client 면 S426), 콜백 몸의 ctx 호출 Capability 는 기존 S404 (spawn · write 거절).
- .sbc 형식 15 — 시스템 표에 onPrePhysics 칸, 검증기 (서버만 · 콜백 서명 (ServerContext?) → void), 역어셈블은 있을 때만.
- SystemScheduler::run 에 prePhysics 훅 — Stage::Movement 이상의 첫 System 앞에 한 번 (없으면 끝). SimulationWorld 는
  onPrePhysics 가 있는 시스템이 있을 때만 넘긴다 (없으면 단계 없음 — 골든 · kSimVersion 4 그대로).
- ScriptSystemAdapter::runPrePhysics — (팩, id) 차례, 틱 통계 · 연료는 8b 가 새로 세고 16b · 17d 가 이어 쓴다.
- sbx check 요약 줄 "· onPrePhysics", SDK (ServerSystemDefinition.onPrePhysics) 다시 생성 (sdk/ · 예제 다섯).
- 문서: ADR-0148, 03 2.x, 22 3 · 5장, 19 17.1 · 26장, 24 V3, 13, versioning · VERSION-MIGRATION-MATRIX (.sbc 15), 18 · CURRENT_STATUS ·
  FEATURE_MATRIX F-216, 등록부 RT-06-2 Done (gen_roadmap).

**왜**

- v0.11 의 첫 조각 — 물리 앞에 스크립트가 끼어드는 자리. 물리 명령 (RT-06-3) 이 이 단계에 붙는다. Stage 는 정수 열거라 8 과 9
  사이 값이 없어 System 이 아닌 스케줄러 훅으로 두었다 (단계 번호 · 프로파일 이름을 밀지 않는다).

**검증** (Windows MSVC, 2026-11-17)

- 디버그 빌드 · /WX 빌드 통과, 단위 시험 assertions 1,948,808 모두 통과 (새 test_script_prephysics 4 — 8b 의 위치가 Movement 앞 ·
  읽기만 하면 해시 그대로 · 세이브 → 로드 해시 · 검사기 · .sbc 15), 렌더 시험 통과, 전체 ctest 94 개 — 93 통과 · studio_gui_smoke
  SKIPPED (첫 실행의 unit_script 실패 둘 = 예약 이름 · 메서드 목록 문구의 옛 기대 — 고쳐 다시 통과).
- Host 지문 그대로 (표를 바꾸지 않았다), 골든 해시 그대로 (onPrePhysics 없는 콘텐츠는 단계가 없다).

**남은 일**

- RT-06-3 PhysicsCommand (같은 단계 — 8b 끝에 적용), RT-06-4 · 5 충돌, RT-06-9 onRender, NG-17 오디오, NG-19.

## 2026-11-17 — v0.10 NG-18: 통합 시험 ng18_board_flow · sbx ui (ADR-0147)

**무엇을**

- sbx ui list · add · set · remove <프로젝트> <UI 문서> … — UI 디자이너의 모델 (editor/services/UiDesignService) 을 그대로 써서 UI 문서를
  화면 없이 고친다 (경로 "/" · "/0/2", 라이브러리 기본값, children · kind 거절, 검사 오류면 저장하지 않고 종료 코드 1). sbx 가
  SandboxEditorServices 를 링크한다 (UI · ImGui 없음 — 경계 안).
- CTest ng18_board_flow (tests/project/ng18_board_flow.cmake): Studio 홈 명령 (--new-project --template board) → sbx ui 로 HUD 에 [기권]
  버튼 (on.click 신호 ttt.resign) → 신호가 없으면 sbx check 오류 U6 → 신호 표 · rules.ts (기권 → 패배 표시) → sbx resave → 검사 오류 0 ·
  경고 0 → 헤드리스 서버 (돌 하나 → 기권 = lose) + --record, 원래 자동 플레이 win → 로컬 플레이 같은 결과 줄 · 기록 재생 해시 일치 →
  sbx build → 빈 캐시의 서버 · 로컬 플레이 같은 줄.
- test_sbx_options: ui 하위 명령 · 인자 수 · '-' 로 시작하는 JSON 값.
- 문서: ADR-0147, 15 (sbx ui), 13, 17, 28 (층 2 · G4 · G5), MANUAL-QA (NG-18 창 흐름), 18 0장, FEATURE_MATRIX, CURRENT_STATUS, v0.10
  체크리스트, 등록부 NG-18 · ST-06-4 → Review (자동 시험 끝 · 창 QA 남음 — UI-4 와 같은 처리) (gen_roadmap).

**왜**

- v0.10 의 통합 시험 — 템플릿 · UI · 스크립트 (신호 · 월드 상태) · 저장 · 기록 · 패키지가 한 게임에서 같이 도는가. UI 단계에 화면 없는
  길이 없어서 (NG-07 이 가져오기를 sbx asset import 로 갈음한 것처럼) 디자이너의 모델을 명령줄로 열었다 — CMake 가 JSON 을 직접 고치면
  디자이너의 기본값 · 검사 · 저장 거절을 지나지 않는다.

**검증** (Windows MSVC, 2026-11-17)

- 전체 ctest 94 개 모두 통과 (새 ng18_board_flow 8 초 — 결과 "Finished · lose · tick 19", 원래 자동 플레이 해시 0xa58a2e3be1b45bf9 = 샘플
  playthrough.json 의 기대값, 기록 재생 21 call · 해시 일치), 단위 시험 assertions 1,948,780 통과, /WX 빌드 통과, check_docs · check_includes 0.
- 창은 띄우지 않았다.

**남은 일**

- 사람의 창 확인 셋 (MANUAL-QA — ST-06-4 · ST-06-3 · NG-18) → v0.10 출시 판정 · 릴리스 노트 · 제품 판 (v0.8 · v0.9 도 같은 대기 — 0.7.0
  다음 판을 어떻게 올릴지는 그때 정한다).

## 2026-11-17 — v0.10 ST-06-4 · ST-06-3: Game UI Designer (모델 · 창) · Asset Browser (참조 · 옮기기 · 휴지통 · 썸네일 · 다시 읽기)

**무엇을**

- ST-06-4 (ADR-0145): editor/services/UiDesignService — UI 문서 JSON (presentation/ui) 을 DocumentService 위에서 편집 (노드 = 자식 번호
  경로, 고치기 하나 = setText 한 칸 → 되돌리기, 키 차례 지킴, 편집하지 않은 저장은 바이트 그대로), 라이브러리 13 종 (기본값이 검사를
  통과), 옮기기 · 지우기 (root · list 항목 틀 거절), layout (ui/ 배치 엔진 그대로 → 미리보기 사각형). editor/ui/UiDesignerPanel —
  "UI 디자이너" 창 (보기 메뉴): 문서 고르기 · 해상도 넷 · 배율 · 계층 · 라이브러리 · 미리보기 (누르면 가장 깊은 노드 · 끌면 오프셋) ·
  노드 JSON [적용] (자식 지킴) · 검사 · 저장. 경계: editor · editor/services 가 ui/ 를 안다 (check_includes · AGENTS · 01).
- ST-06-3 (ADR-0146): core/asset/AssetRefs — 참조 (프로젝트 팩 materials.json 의 sprite — asset:<id> · assets/<경로>), moveAsset (원본 ·
  .meta 같이, 경로 참조 고쳐 씀), deleteAsset (참조면 거절 · force → .sandbox/trash/<n>), ensureAssetMaterial (끌어다 놓기).
  editor/ui/AssetBrowserPanel — "에셋" 창: 목록 · 거르기 · 썸네일 (ImGui 1.92 사용자 텍스처, 48 픽셀, 내용 해시) · 가져오기 · 참조 ·
  옮기기 · 다시 읽기 · 지우기 (확인), 끌기 원천 SBX_ASSET → UI 디자이너 image 노드 (머티리얼을 만들고 material 로). render
  AssetManager::reloadSpriteFile (같은 스프라이트 id 를 다시 디코드 · 올리기) — 앱이 [다시 읽기] · 옮기기 · 가져오기 뒤 부른다.
- 문서: ADR-0145 · 0146, 25 5 · 8장, 26, 28 G2, 17, 13, AGENTS, 01, FEATURE_MATRIX F-111 · F-124, CURRENT_STATUS, v0.10 체크리스트,
  등록부 (ST-06-3 Done · ST-06-4 는 수동 QA 남아 Planned) (gen_roadmap).

**왜**

- v0.10 트랙 B 의 Studio 도구 둘 — UI 문서를 손으로 쓰지 않고 HUD · 버튼 · 메뉴를 화면에서 고치고, 에셋을 옮기거나 지워도 게임이
  깨지지 않게. 두 작업은 한 커밋이다: 끌어다 놓기 (에셋 → UI 디자이너 image) 가 두 창 · Application · StudioShell 의 같은 줄에 걸쳐
  있어 따로 떼면 첫 커밋이 빌드되지 않거나 반쪽 기능이 된다.

**검증** (Windows MSVC, 2026-11-17)

- 디버그 빌드 · /WX 빌드 (build/ci-werror) 통과, 단위 시험 assertions 1,948,764 모두 통과 (새 test_ui_design_service 3 ·
  test_ui_designer_panel 2 · test_asset_browser 3), 렌더 시험 통과 (새 "assets: hot reload" — D3D12 Debug Layer 경고 0).
- 전체 ctest 93 개 — 92 통과 · docs_roadmap_generated 는 수동 QA 줄을 더한 뒤 gen_roadmap 을 다시 돌려 통과 (studio_gui_smoke 는 CI 만).
- check_docs 0 · check_includes 0 (editor · editor/services → ui 허용).
- 창은 띄우지 않았다 (사람 화면 — 수동 QA 두 줄을 MANUAL-QA 에)

**남은 일**

- ST-06-4 수동 QA (창에서 HUD · 버튼 · 메뉴 만들기 — 사람, GUI). 디자이너 편집을 앱 되돌리기 줄에 넣기 · 폴더 나무 · Prefab 칸에 놓기 ·
  파일 감시 (바뀌면 저절로 다시 읽기) · 휴지통 비우기 [계획].

## 2026-11-17 — v0.10 M6-T2 조각 3: 생존 템플릿 survival (모닥불 지키기) — M6-T2 끝

**무엇을**

- samples/campfire (template.json — survival, order 3): 팩 camp — 서버 시스템 camp.waves (onStart: 모닥불 camp.fire 를 가운데에 ·
  camp.marker 를 붙임 · ctx.every(600, "wave"), onEvent timer: 판 가장자리 (결정적 randomInt) 에 늑대, onEvent death (태그 camp):
  꺼짐 표시 camp.lost), 월드 상태 camp.waves {count}, 행동 camp.fuel (장작 +30) · camp.trap (늑대를 없애고 점수 +1), 늑대 행동 camp.hunter ·
  규칙 camp.wolf_bites_fire (체력 −20), 게임 모드 camp.hold (camp.lost → 패배 · 90 초 → 승리), client HUD camp.hud (Energy · Health →
  UI 변수), HUD 문서 (장작 · 체력 · 덫 · 진행 막대 · 버튼 둘) · 키 Q · E, playthrough.json (15 초마다 장작 · 불 둘레 덫 — tick 2701 승리),
  README (만든 길 — sbx new · resave --resume).
- 시작 월드에 개체를 미리 두지 않는다 — 모닥불을 스크립트 onStart 가 만든다 (게임 규칙의 "개수 0 = 패배" 는 시작 틱에 먼저 판정되므로
  패배는 death 이벤트의 표시 개체로).
- CTest sample_campfire (헤드리스 서버 = 로컬 플레이 · client HUD 트랩 0 · 패키지도 같은 결과), project_templates EXPECT 셋 (minigame ·
  board · survival).
- 문서: 18 5.2 (template.json), 15 7장, 17, 13, FEATURE_MATRIX F-132, CURRENT_STATUS, v0.10 체크리스트 (M6-T2 칸 모두), 등록부 M6-T2 Done
  (gen_roadmap).

**왜**

- M6-T2 의 셋째 틀 — 노코드 규칙 (행동 · 생명 · 행동 그래프 · 게임 모드) 과 스크립트 (시작 배치 · 타이머 파도 · 패배 판정 · HUD) 를 섞은
  생존 게임. v0.10 에서 생긴 타이머 · 월드 상태 · client HUD 를 실제 게임에서 쓴다.

**검증** (Windows MSVC, 2026-11-17)

- 전체 ctest 93 개 — 92 통과 · studio_gui_smoke SKIPPED (새 sample_campfire, project_templates EXPECT 셋). 빌드 · 단위 시험은 조각 2 와 같다
  (C++ 변경 없음 — 976 개).
- sbx test samples/campfire: Finished · win · rule 2 · 점수 4 · tick 2701 · hash 0x42e99c66de31422e (Windows MSVC). 같은 프로젝트를 아무 행동
  없이 돌리면 tick 1203 (장작 0 — 약 40 초) 에 lose · rule 1 — 규칙이 실제로 판정한다 (임시 복사본으로 확인, 커밋하지 않음).
- check_docs 문제 0 · gen_roadmap --check 낡은 것 0. 창 (HUD 버튼 · 키) 은 띄우지 않았다.

**남은 일**

- v0.10 트랙 B: ST-06-3 Asset Browser · ST-06-4 Game UI Designer → NG-18 통합 시험. M6-T5 튜토리얼 (v0.13) 이 세 템플릿을 쓴다.

## 2026-11-17 — v0.10 M6-T2 조각 2: 스크립트 보드게임 템플릿 board (틱택토) · sbx resave

**무엇을**

- samples/tictactoe (template.json — board, order 2): 팩 ttt — 신호 ttt.place (칸 0 ~ 8), 컴포넌트 ttt.stone {cell, mark} (복제),
  월드 상태 ttt.board {x, o, over} (칸 비트), 서버 시스템 ttt.rules (onEvent signal — X 를 두고 O 를 고른다: 이기기 · 막기 · 가운데 ·
  모서리 · 변, 줄이면 표시 개체 ttt.victory · defeat · draw), client 시스템 ttt.hud (돌 → UI 변수 ttt.c0 ~ c8), 게임 모드 ttt.match
  (끝 조건 = 표시 개체 수), 3 × 3 버튼 HUD (누르면 신호), playthrough.json (X 0 · 8 · 6 · 3 — 갈래로 이긴다, tick 39), README (만든 길).
- sbx resave <폴더> [--resume]: 시작 월드를 지금 프로젝트 콘텐츠로 다시 저장 (Studio Ctrl+S 와 같다 — 개체 · 지형 · 틱 · 결속 그대로),
  --resume 은 일시정지를 편집 단계 명령으로 풀고 저장. 팩을 더한 빈 프로젝트의 P4 경고를 창 없이 없앤다 — 새 예제의 시작 월드를 이것으로.
- CTest sample_tictactoe (헤드리스 서버 = 로컬 플레이 · client HUD 트랩 0 · 패키지도 같은 결과), project_templates 의 EXPECT 에 board.
- 문서: 15 7장 (resave · board), 17 (samples/tictactoe), 13, FEATURE_MATRIX F-132, CURRENT_STATUS, v0.10 체크리스트, 등록부 M6-T2 메모.

**왜**

- M6-T2 의 둘째 틀 — 스크립트로 규칙을 쓰는 보드게임. 지금 엔진이 가진 것 (신호 · defineState · 서버 onEvent · client HUD · 게임 모드의
  개수 끝 조건) 만으로 바로 돌고, 스크립트에 "게임을 끝내는" API 가 없어도 표시 개체로 끝낸다 (새 API 없음). 시작 월드를 GUI 없이 만들
  길이 없어 (샘플은 Ctrl+S 로 만들었다) resave 를 더했다 — 팩을 고친 제작자도 같은 경고를 같은 명령으로 없앤다.

**검증** (Windows MSVC, 2026-11-17)

- 전체 ctest 92 개 — 91 통과 · studio_gui_smoke SKIPPED (새 sample_tictactoe 포함, project_templates 는 minigame · board). 단위 시험 976 개
  통과 (바뀜 없음). build\ci-werror (/WX) 경고 0, check_docs 문제 0 · gen_roadmap --check 낡은 것 0.
- sbx test samples/tictactoe: 게임 Finished · win · rule 1 · tick 39 · hash 0xa58a2e3be1b45bf9 (Windows MSVC — 다른 툴체인은 expect 의 hash 칸이
  없어 해시 비교를 건너뛴다).
- HUD 버튼을 창에서 눌러 보지는 않았다 (GUI 창을 띄우지 않는다) — 신호 · client HUD 는 자동 플레이 · 로컬 플레이 줄이 본다.

**남은 일**

- M6-T2 조각 3: survival (생존) 템플릿. 그 뒤 M6-T2 끝 (EXPECT minigame · board · survival).

## 2026-11-17 — v0.10 M6-T2 조각 1: 게임 템플릿 틀 — sbx new --template · Studio 고르기, minigame (ADR-0144)

**무엇을**

- core/project/ProjectTemplate: 템플릿 = samples/ 의 template.json 이 있는 예제 게임 프로젝트. listProjectTemplates (order · id 차례,
  깨진 것 · 겹친 id 경고) · readProjectTemplate · createProjectFromTemplate (복사 — .sandbox · build · template.json 제외, 매니페스트
  gameId · 이름 · 판 0.1.0 · 엔진 범위, worlds/*/world.json 의 게임 결속, SDK 를 이 엔진으로, 임시 폴더에서 검사 오류 · 경고 0 · 시작 월드
  열림 → 제자리로).
- sbx new <폴더> --template <id> --id <gameId> [--name] (--from · --mode · --content-root 와 같이 못 쓴다), sbx templates 에 "--template" 줄.
  Studio ProjectService 의 템플릿 목록에 게임 템플릿 (빈 월드 다음 · 시나리오 앞 — 고르면 createProjectFromTemplate), 예제 복사는
  template.json 을 뺀다.
- samples/rabbit_guard/template.json — minigame (노코드 미니게임 + HUD).
- CTest project_templates: 템플릿마다 new → check (오류 · 경고 0) → test (자동 플레이) → build. 지금 EXPECT minigame.
- 문서: ADR-0144, 15 7장, 17, 13, FEATURE_MATRIX F-132, CURRENT_STATUS, v0.10 체크리스트 (minigame · sbx new --template · Studio), 등록부
  M6-T2 메모 (Planned — gen_roadmap).

**왜**

- M6-T2 의 장르 틀은 콘텐츠 · UI · 스크립트 · 시작 월드 · 자동 플레이가 다 있는 게임이다 — 그건 이미 예제다. 같은 게임을 두 벌 두지 않고
  예제에 표시만 붙여, 새 프로젝트에서는 정체 (gameId · 이름 · 판 · 결속 · SDK) 만 바꾼다 (ADR-0144).

**검증** (Windows MSVC, 2026-11-17)

- 단위 시험 976 개 통과 (Debug — 앞 973 + 3). 새 test_project_template 3 개 (목록 · 경고 넷, 새 프로젝트 — 정체 · 빼는 파일 · 결속 ·
  SDK · 검사 · 거절 셋 (폴더를 남기지 않음), 저장소 minigame + Studio 프로젝트 서비스 고르기).
- 전체 ctest 91 개 — 90 통과 · studio_gui_smoke SKIPPED (새 project_templates 포함 — minigame new · check 경고 0 · test (자동 플레이 통과 —
  hash 0x02d03b52e9655a3f, 예제와 같다) · build). sbx templates 줄을 고친 뒤 다시 빌드해 프로젝트 CTest 18 개 통과, build\ci-werror (/WX)
  경고 0, check_docs 문제 0 · gen_roadmap --check 낡은 것 0.
- Studio 화면 (새 프로젝트 창의 목록) 은 창을 띄워 보지 않았다 — 목록 · 만들기는 ProjectService 시험이 본다.
- 벤치 해당 없음 (도구 · 프로젝트 만들기).

**남은 일**

- M6-T2 조각 2 · 3: board (스크립트 보드게임) · survival (생존) 템플릿 — 새 예제 + template.json + playthrough, CTest EXPECT 에 더한다.

## 2026-11-17 — v0.10 RT-06-8 조각 2: 입력 Context — 메뉴 · 모달이 게임 키를 먹는다 (ADR-0143) — RT-06-8 끝

**무엇을**

- 팩 presentation/input.json 에 선택 키 "contexts": { "play.<이름>": "game" | "menu" | "always" }. PlayKeys 가 떼어 읽고 (ActionMap
  형식 version 1 그대로), 합친 맵의 ActionId 마다 PlayContext (없으면 Game). 모르는 값 · 그 파일 actions 에 없는 이름은 경고 · 무시.
  사용자 키 묶기는 Context 를 바꾸지 않는다.
- PlayGate (apps/client/PlayKeys): Context 로 down · pressed · released 를 거른다 — 메뉴가 위면 menu · always 만, 아니면 game · always 만.
  보이던 키가 안 보이게 되면 (뗐거나 먹혔다) 그 프레임에 뗌 한 번.
- GameUiLayer::menuOpen — menu · modal 층 문서가 하나라도 보인다. Application 이 ActionState 다음에 PlayGate 를 돌리고, client 스크립트
  입력 (keyDown · keyPressed · keyReleased · onAction) 과 play.action.<id> 의 PlayerAction 이 그 값을 쓴다.
- 문서: ADR-0143, 07 5장, 11 (input.json), 19 21.4, 22 3.1 · 6장, 13, FEATURE_MATRIX F-209 (✅), CURRENT_STATUS, v0.10 체크리스트, 등록부
  RT-06-8 Done (gen_roadmap).

**왜**

- 게임 UI 의 메뉴를 연 동안에도 팩 키 (점프 · 공격 · 행동) 가 서버로 신호 · 행동을 보냈다. 키보드를 잡은 UI 는 이미 모든 키를 먹으니,
  남은 칸은 "메뉴 > 게임" 과 메뉴에서만 쓰는 키를 콘텐츠가 고르는 길 (22 6장). 눌린 채 먹힌 키의 뗌은 onAction 이 눌림에 갇히지 않게 —
  ADR-0143.

**검증** (Windows MSVC, 2026-11-17)

- 단위 시험 973 개 통과 (Debug — 앞 972 + 1). 새 test_play_keys "input context" (contexts 파싱 · 경고 둘 · 사용자 묶기와 무관 · allowed 표,
  PlayGate 프레임 — 눌린 game 키가 메뉴에 먹히면 뗌 한 번 · 메뉴에서 menu · always 키 · 먹힌 동안 뗀 키는 뗌 없음 · 메뉴가 닫혀도 always 는
  이어짐 · 게임에서 menu 키 먹힘), test_game_ui_layer 에 menuOpen (hud 만 false · modal 보이면 true · 숨기면 false).
- 전체 ctest 90 개 — 89 통과 · studio_gui_smoke SKIPPED (clang-format 뒤 빌드). build\ci-werror (/WX) 경고 0, check_docs 문제 0 ·
  check_includes 위반 0 · gen_roadmap --check 낡은 것 0. 시뮬레이션 밖 (해시 그대로).
- 앱 전체 (창 · 실제 키) 는 돌리지 않았다 — GUI 창을 띄우지 않는다. Application 의 연결은 PlayGate 한 줄 · 입력 둘 (스크립트 키 ·
  행동 키) 이고, 거르는 규칙은 PlayGate 시험이 본다. 창 QA 에서 "메뉴를 연 채 행동 키" 를 확인할 것.
- 벤치는 돌리지 않았다: 프레임마다 게임 키 수만큼 비교 몇 번 (클라이언트만).

**남은 일**

- 게임패드 버튼 바인딩 · Hold · Double Tap · Combo 가 같은 Context 를 따르게 (RT-06-13, v0.12).
- v0.10 트랙 A (RT-06-1 · 10 · 7 · 8) 끝. 남은 v0.10: 트랙 B ST-06-3 Asset Browser · ST-06-4 Game UI Designer · M6-T2 템플릿 3종 → NG-18.

## 2026-11-17 — v0.10 RT-06-8 조각 1: client onAction — 게임 키의 눌림 · 뗌을 ActionEvent 로 (ADR-0142)

**무엇을**

- API: SDK 구조체 ActionEvent { action: string, pressed: boolean, x, y: number } (script/api/SystemEvents kActionEventFields — 칸 종류에
  Bool 을 더함), 콜백 표의 client onAction 을 Active (v0.10 — 허락 묶음은 onUpdate 와 같다). Host 지문 0x6d51897bbd2ba715 →
  0x339421f28fd42c1c (kHostApiVersion 1 그대로).
- 검사기: onAction(ctx, a) — 둘째 매개변수 ActionEvent (declareSystemMethod 가 둘째 타입을 받는다), client 만 (서버의 onAction S426),
  client 콜백 목록 · 문장에 onAction. 검증기: 서명 (ClientContext?, ActionEvent?) → void (isEventStruct 로 GameEvent 와 같은 검사).
- .sbc 형식 13 → 14: 시스템 표에 onAction. 역어셈블에 " · onAction fn n". 코드 생성.
- ClientScriptSystems: 프레임마다 onEvent 뒤 · onUpdate 앞에 deliverActions — frame.input 의 키 (이름 순) 의 눌림 · 뗌마다, 시스템 차례 →
  키 차례, 한 프레임 탭은 눌림 다음 뗌. ActionEvent 칸 = action (텍스트) · pressed (boolean) · x · y (커서 — UI 위면 0).
- sandbox.d.ts 4 곳 다시 생성 (ActionEvent · onAction).
- 문서: ADR-0142, 19 21.4 · 26장, 22 3.1 · 3.3 · 6장 · 1장 번호, 13, 형식 · 지문 (versioning · VERSION-MIGRATION-MATRIX · 21 · MODULES),
  FEATURE_MATRIX F-209, CURRENT_STATUS, v0.10 체크리스트, 등록부 RT-06-8 (Planned — 조각 1 메모, gen_roadmap).

**왜**

- 키마다 반응하는 client 코드가 onUpdate 안에서 모든 키를 매 프레임 묻고 있었다. 바뀐 키만 차례대로 받는 콜백이 22 3.1 의 onAction 이다.
  ClientActionContext (불투명 타입 하나 더) 대신 둘째 매개변수 구조체로 — ABI 타입 · ctx 도우미가 갈리지 않는다 (22 3.2, ADR-0142).

**검증** (Windows MSVC, 2026-11-17)

- 단위 시험 972 개 통과 (Debug — 앞 969 + 3). 새 test_client_actions 3 개 (검사기 — 칸 타입 · 매개변수 · 도메인 · Capability, .sbc 형식
  14 왕복 · 역어셈블 · 검증기 거절 셋, ClientScriptSystems — 시스템 → 키 차례 · 눌림 · 뗌 · 한 프레임 탭 · onUpdate 앞 · send · playSound ·
  눌린 채면 없음 · UI 위 커서 0 · 입력 없으면 없음). 기대를 바꾼 시험: test_checker (지문), test_client_lifecycle (형식 ≥ 13 · 문장),
  test_client_scripts · test_script_callbacks · test_script_systems (문장), test_runtime_contract (Active 열하나), 커밋된 sandbox.d.ts.
- 전체 ctest 90 개 — 89 통과 · studio_gui_smoke SKIPPED (clang-format 뒤 빌드). 골든 해시 그대로 (시뮬레이션 밖). build\ci-werror (/WX)
  경고 0, check_docs 문제 0 · check_includes 위반 0 · gen_roadmap --check 낡은 것 0.
- 벤치는 돌리지 않았다: 클라이언트 프레임에 키 목록 한 바퀴 (onAction 이 있는 시스템만) — 서버 경로는 그대로, sbx_bench 에 client 시나리오가
  없다.
- 창 · Linux · macOS 는 CI 로.

**남은 일**

- RT-06-8 조각 2: 입력 Context — 메뉴 · 모달이 열리면 게임 키를 먹는다 (팩 input.json 의 context), 막힐 때 눌린 키의 뗌, PlayerAction
  키도 같은 규칙.

## 2026-11-17 — v0.10 RT-06-7 조각 2: client onEvent — 복제된 서버 이벤트 (GameEvents 프로토콜 19, ADR-0141) — RT-06-7 끝

**무엇을**

- 콜백 표: client onEvent 를 Active (v0.10) 로 — EcsRead · Time · Display · Ui · Sound. 검사기: client 시스템이 events · eventsPerTick ·
  onEvent 를 받는다 (areaEnter · timer 구독은 S426, 구독 없는 client onEvent 도 S426). 검증기도 같은 규칙.
- 시뮬레이션: syncScriptSystems 가 콘텐츠의 client 시스템 구독 종류 합 (clientEventKinds) 을 알고, 17d 의 사실 수집 · 트리거 스냅숏 ·
  action · signal 모으기를 "서버 구독 ∪ client 구독" (wantsEvent) 으로 연다 — 서버 어댑터가 없어도. collectClientEvents 가 client 종류의
  사실을 sim::ClientGameEvent (core/simulation/ClientGameEvents.hpp — netId · 자리 · 태그 · 수 · 이름 · 대상) 로 옮긴다. 틱 256, 넘으면
  새 것을 버리고 센다. 틱마다 비운다 (세이브 · 해시 밖).
- 프로토콜 18 → 19: GameEvents (id 32, Control) — ServerHost 가 틱을 돈 뒤 모두에게. 태그는 0 이 아닌 64 비트 칸만, 이름 ≤ 64 바이트,
  대상 ≤ 16 — 꽉 찬 메시지도 64 KB 안. 받는 종류는 다섯만.
- ClientSession: 세대별 큐 (1024 — 넘으면 새 것 버림 · 셈), takeGameEvents(upToTick) — 옛 세대 버림, 새 세대는 WorldChanged 를 기다림.
  NetworkSession: 복제 월드의 serverTick 까지 꺼내 netId 를 풀고 ClientScriptSystems::run 에 (client 시스템이 없으면 꺼내 버림).
- ClientScriptSystems: run = onStart → onEvent (시스템 → 구독 종류 → 받은 차례, 태그 거르기, 프레임 예산 eventsPerTick · 4096 — 넘으면
  cut) → onUpdate → onLateUpdate. GameEvent 칸은 서버 어댑터와 같은 배치 (지운 개체는 null). ClientScriptHost::entityHandle 을 공개.
- sandbox.d.ts 4 곳 다시 생성 (ClientSystemDefinition 에 events · eventsPerTick · onEvent). Host 지문 · .sbc 형식 그대로.
- 문서: ADR-0141, 08 (프로토콜 19 · 메시지 32), 19 21 · 21.3 · 26장, 22 3.1 · 3.2 · 7장, 24 Q1 · C2, 13, 17, versioning ·
  VERSION-MIGRATION-MATRIX (프로토콜), FEATURE_MATRIX F-209, CURRENT_STATUS, v0.10 체크리스트, 등록부 RT-06-7 Done (gen_roadmap).

**왜**

- 클라이언트는 복제 월드만 받아, 죽음 · 점수 바뀜 · 받아들여진 신호처럼 "일어난 일" 에 효과 · 소리 · HUD 를 붙일 자리가 없었다. 스냅숏
  차이로 만들면 까닭 · 전 값이 없고 관심 영역 출입과 생성이 섞인다 — 서버가 이미 모으는 17d 사실을 client 구독 종류만큼 보내는 것이 작고
  정확하다. 복제 월드가 그 틱에 닿은 프레임에 넘겨 spawn 의 개체가 클라이언트에 있다 (ADR-0141).

**검증** (Windows MSVC, 2026-11-17)

- 단위 시험 969 개 통과 (Debug — 앞 964 + 5). 새 test_client_events 3 개 (검사기 · 검증기, 서버가 client 구독 종류만 모음 · 해시
  같음 · 300 → 256 + 버린 44, ClientScriptSystems 차례 · 태그 · 예산 · 칸 · 지운 개체 null), test_client_event_session 1 개 (로컬 서버 —
  구독 없으면 모으지 않음, 오버레이 client 시스템이 서버의 CreateEntity 토끼를 복제 월드가 닿은 프레임에 개체와 함께 받음),
  test_messages "GameEvents" 1 개 (왕복 · Control · 꽉 찬 메시지 64 KB 안 · 거절 다섯). 기대를 바꾼 시험: test_messages (프로토콜 19),
  test_client_lifecycle · test_client_scripts · test_runtime_contract (Active 열) · test_script_callbacks (문장), 커밋된 sandbox.d.ts.
- 전체 ctest 90 개 — 89 통과 · studio_gui_smoke SKIPPED. det_* · 샘플 · 리플레이 골든 해시 그대로 (client 구독이 없는 콘텐츠는 17d ·
  트리거 스냅숏의 조건이 전과 같다). clang-format 뒤 다시 빌드해 단위 시험 969 개 통과, build\ci-werror (/WX) 경고 0, check_docs 문제 0 ·
  check_includes 위반 0 · gen_roadmap --check 낡은 것 0.
- 벤치는 돌리지 않았다: 서버 틱에 더한 것은 구독 비트 비교 (wantsEvent) 와 client 구독이 있을 때의 사실 모으기뿐이고, sbx_bench 시나리오
  (script.regen 등) 에는 client 시스템이 없다 — 그 경로의 일은 전과 같다 (추정).
- 창 · Linux · macOS 는 CI 로 (GUI 창은 띄우지 않았다).

**남은 일**

- 관심 영역으로 이벤트 거르기 (먼 곳의 죽음 · 생성 자리 노출 — ADR-0141 결과), 스크립트가 보내는 사용자 이벤트, 클라이언트 진단 칸에
  큐 · 버린 수 보이기.
- v0.10 의 다음: RT-06-8 onAction · 입력 Context. 그 뒤 ST-06-3 · ST-06-4 · M6-T2 · NG-18.
- Script 오버레이 세이브 해시 버그의 고침은 따로 세션의 브랜치 (claude/intelligent-albattani-088524, 45b9d3a) — 이 master 에는 아직 없다.

## 2026-11-16 — v0.10 RT-06-7 조각 1: client 수명주기 — onStart · onLateUpdate · onStop, 세션 = 복제 월드 하나 (ADR-0140)

**무엇을**

- 콜백 표: client onStart · onStop · onLateUpdate 를 Active (v0.10) 로 — 허락 Capability 는 EcsRead · Time · Display · Ui (입력 · 신호 ·
  소리는 onUpdate). client onEvent 는 아직 예약 (조각 2).
- 검사기: client 시스템은 onUpdate · onLateUpdate · onStart · onStop 중 하나 이상 (onUpdate 가 없어도 된다), server 의 onLateUpdate ·
  client 의 onMigrate 는 S426. 콜백 메서드의 몸에서 ctx 로 바로 부른 Host 함수의 Capability 가 그 콜백의 허락 밖이면 S404
  (FunctionInfo::callbackCaps — 22 3.2 의 검사기 겹. 도우미 함수 안은 실행 검사만).
- .sbc 형식 12 → 13: 시스템 표에 onLateUpdate. 검증기 · 역어셈블 (있을 때만 " · onLateUpdate fn n · onStart · onStop") · 코드 생성.
- ClientScriptSystems: run = (세션의 첫 프레임이면 모든 onStart) → 모든 onUpdate → 모든 onLateUpdate, stop = 모든 onStop (시작한 세션만 ·
  한 번), sessions · started. 같은 프레임 연료 · 트랩 정책 · 통계는 콜백 합. ClientScriptHost: 월드가 없으면 질의는 빈 목록 (전에는 HostError).
- NetworkSession: 첫 스냅숏이 적용된 뒤에만 run (onStart 가 빈 월드를 보지 않게), 복제 월드가 바뀌면 · 콘텐츠가 바뀌면 · 접속이 끝나면
  (끊김 · 소멸자) stopClientScripts. 출력 적용 (신호 · UI · 소리) 을 drainClientScriptOutputs 로 나눴다.
- ClientWorld::serial (프로세스 안의 만든 차례) — NetworkSession 이 주소와 같이 본다 (아래 "찾은 것").
- sandbox.d.ts 4 곳 다시 생성 (ServerSystemDefinition · ClientSystemDefinition · defineSystem 오버로드 둘). Host 지문 그대로
  (0x6d51897bbd2ba715 — 콜백 표는 지문 밖). 프로젝트 요약 줄에 " · client onLateUpdate".
- 문서: ADR-0140, 19 21 · 21.2 · 26장 · 17장 d.ts, 22 3.1 · 3.2, 24 C2, 13, 형식 번호 (versioning · VERSION-MIGRATION-MATRIX · 21 · MODULES),
  FEATURE_MATRIX F-209, CURRENT_STATUS, v0.10 세부 체크리스트 (onEvent 칸을 나눴다), 등록부 RT-06-7 (Planned — 조각 1 메모, gen_roadmap).

**왜**

- HUD 처음 값 · 월드가 바뀔 때 정리 · 카메라 (모든 onUpdate 뒤) 의 자리가 없었다. 세션을 "복제 월드 하나" 로 둔 것은 불러오기 · 재시작
  뒤 옛 월드의 HUD 값이 남지 않게, onStop 을 월드 없이 부르는 것은 끝을 알아챈 때 옛 복제 월드가 이미 없어서 (ClientSession 안에 "없애기
  전" 콜백을 두지 않는다) — ADR-0140.

**찾은 것**

- 복제 월드를 다시 만들면 (WorldChanged · 다시 접속) 옛 월드와 같은 주소에 놓일 수 있어 NetworkSession 의 `world != m_seenWorld` 가
  바뀜을 놓쳤다 — 두 번째 불러오기에서 시험이 잡았다. 같은 비교에 기대는 선택 비우기 · 추출 초기화 · 기다리던 에디터 명령 정리도 그때
  건너뛰었을 것이다. serial 을 같이 보아 고쳤다.
- Script 오버레이가 있는 월드는 저장 → 불러오기 · 테스트 플레이가 "다른 콘텐츠로 만든 세이브" 로 거절된다: 세이브는 오버레이를 얹은
  DB 의 contentHash 를, openSave 는 기본 콘텐츠의 것을 쓰고, Script 오버레이는 소스 파일 목록에 끼어 해시에 든다 (Rule 등 다른 오버레이는
  해시 밖). 이번 일과 무관해 고치지 않았다 — 시험은 팩에 client 시스템을 둔 콘텐츠 복사본으로 피했다.

**검증** (Windows MSVC, 2026-11-16)

- 단위 시험 964 개 통과 (Debug — 앞 958 + 6). 새 test_client_lifecycle 5 개 (검사기 S404 · S426, 형식 13 왕복 · 12 거절, 차례 · stop ·
  새 세션, 도우미 함수의 실행 검사 트랩, 꺼진 시스템의 onStop 없음), test_client_script_session "lifecycle" 1 개 (로컬 서버 — 첫 스냅숏 뒤
  onStart · 불러오기 두 번 · 오버레이로 콘텐츠 바뀜). 기대를 바꾼 시험: test_client_scripts (월드 없음 = 빈 질의 · 검증기 문장),
  test_runtime_contract (Active 아홉 · 예약 해제), test_script_capability (v0.10 콜백은 좁다), test_script_callbacks · test_script_systems
  (문장), test_script_debugger (형식 ≥ 12), 커밋된 sandbox.d.ts.
- 전체 ctest 90 개 — 89 통과 · studio_gui_smoke SKIPPED (clang-format 전 빌드 — 그 뒤 다시 빌드해 단위 시험 964 개 통과).
  build\ci-werror (/WX) 빌드 경고 0, check_docs 문제 0 · check_includes 위반 0 · gen_roadmap --check 낡은 것 0.
- 시뮬레이션 밖이라 골든 · kSimVersion 무관 (det_* 그대로 통과).
- 벤치는 돌리지 않았다: 바뀐 것은 클라이언트 프레임의 시스템 목록 두 바퀴 (콜백 없는 칸은 비교 한 번) — sbx_bench 에 client 스크립트
  시나리오가 없다. 서버 틱 경로는 바뀌지 않았다.
- 창 · Linux · macOS 는 CI 로 (GUI 창은 띄우지 않았다).

**남은 일**

- RT-06-7 조각 2: client onEvent — 복제된 서버 이벤트 (프로토콜 · 프레임마다 큐 상한 24 Q1) · Host 지문.
- Script 오버레이 세이브의 contentHash 불일치 (위 "찾은 것").
- Studio 스니펫 · 템플릿에 client 수명주기 예 (M6-T2), 콘텐츠 패널의 시스템 줄에 client 콜백.

## 2026-11-16 — v0.10 RT-06-10 조각 2: 월드 상태 — defineState · ctx.state · ctx.setState · script.state (ADR-0139) — RT-06-10 끝

**무엇을**

- 언어: `defineState({ … })` — defineComponent 와 같은 모양 · 규칙 · 타입 (ComponentRef<T>), 스키마에 state 표시 (ComponentSchema::state →
  ecs ComponentFlags::WorldState). 검사기: 상태를 ctx.read · write · has · query · add · remove 에, 컴포넌트를 ctx.state · setState 에
  넘기면 S404. 정의의 진단은 "defineState" 라고 부른다.
- Host API: ctx.state(s): T (null 아님 — Read · 연료 8) · ctx.setState(s, 값) (Write · 연료 16 — ctx.write 와 같은 쓰기 버퍼:
  ScriptHost::writeTo 로 몸을 나눴다). VM: Host 결과 ComponentData (T) 를 구조체로 (지금까지는 T | null 만 있었다).
- 엔진 컴포넌트 `script.state` { revision } (core/components/game/ScriptState.hpp — 카탈로그 25 개, 보호). SimulationWorld::ensureScriptState
  가 단계 16b 앞에서 상태 개체를 찾거나 만들고 빠진 상태 컴포넌트를 기본값으로 붙인다 (defineState 가 없으면 아무것도 안 한다).
- sandbox.d.ts 4 곳 다시 생성. Host 지문 0x3c0bbbceed44d584 → 0x6d51897bbd2ba715 (Host API 1 그대로). 컴포넌트 정규형 (오버레이 비교) 은
  state 일 때만 'w' 가 붙는다.
- HostApi.hpp 의 주석 자리 고침 (조각 1 에서 setOwner 의 주석이 타이머 항목 위에 남았다).
- 문서: ADR-0139, 19 16.2 · 26장, 03 (16b · 17d), 22 9장, 24 D2, 02 · 04 · 09 · 13 · 17, 지문 (versioning · 21 · VERSION-MIGRATION-MATRIX),
  FEATURE_MATRIX F-209, v0.10 체크리스트, 등록부 RT-06-10 Done (gen_roadmap).

**왜**

- 개체에 딸리지 않은 게임 값 (라운드 · 카운터) 을 둘 곳이 없어 스크립트가 "상태 개체" 를 직접 만들고 찾아야 했다 (첫 틱 차례 · 중복 · 로드 뒤
  다시 만들기). 22 9장 · 24 D2 대로 세이브 · 해시에 드는 ECS 데이터로. 세션 개체 대신 따로 표시한 개체 (세션 없는 월드), 구조 변경 버퍼
  대신 쓰기 버퍼 (한 틱의 여러 onEvent 가 쌓이게) — ADR-0139.

**검증** (Windows MSVC, 2026-11-16)

- 단위 시험 958 개 통과 (Debug). 새 test_script_state 3 개: 기본값 · 같은 호출의 읽기 · 한 틱의 onEvent 셋이 쌓임 (beats 3), 세이브 (틱 3) →
  로드 → 이어 돌린 WorldHash = 곧장 돌린 것 · 상태가 바뀌면 해시가 다름 · 리플레이 해시, 범위 밖 HostError · S404 둘 · S425 · S424 ·
  상태 없는 콘텐츠는 개체 없음 · 명령 거절. test_checker (지문) · test_catalog_serialization (25 개) 갱신.
- 골든: kSimVersion 4 그대로 — 전체 ctest 에서 det_* · 샘플 · 리플레이 해시 그대로 (defineState 가 없는 콘텐츠는 개체가 없다).
- 전체 ctest 90 개 — 89 통과 · studio_gui_smoke SKIPPED. build\ci-werror (/WX) 빌드 통과, check_docs 문제 0 · check_includes 위반 0 ·
  gen_roadmap --check 낡은 것 0.
- 벤치는 돌리지 않았다: 스크립트가 있는 월드의 틱마다 카탈로그를 한 번 훑는다 (컴포넌트 수십 개의 플래그 비교 — 추정으로 script.regen
  16 ms/틱 대비 잡음 아래). defineState 를 쓰는 벤치 시나리오는 없다.
- 창 · Linux · macOS 실기는 CI 로. 조각 1 (4e993bb) 의 linux-gcc CI 가 -Wsign-conversion 한 줄로 실패해 따로 고쳤다 (c4c05a6).

**남은 일**

- client.state (클라이언트에서 상태 읽기 — RT-06-7 뒤), 편집기에서 상태 개체 삭제 막기, Studio 스니펫 · 템플릿에 defineState 예 (M6-T2).
- v0.10 의 다음: RT-06-7 client 수명주기 · RT-06-8 onAction.

## 2026-11-16 — v0.10 RT-06-10 조각 1: 스크립트 타이머 — ctx.after · every · cancelTimer · script.timer (ADR-0138)

**무엇을**

- 엔진 컴포넌트 `script.timer` { system, key, dueTick, period } (core/components/game/ScriptTimer.hpp — Persistent · ServerOnly · EditorVisible,
  카탈로그 24 개). 타이머마다 개체 하나. 사용자 명령 · Prefab · ctx.add 로는 붙일 수 없다 (SimulationWorld 의 보호 컴포넌트).
- Host API: ctx.after(ticks, key) · ctx.every(ticks, key) · ctx.cancelTimer(key) — 서버만 · Structural · 연료 8. ScriptHost 가 인자를 보고
  (ticks 1 … 2^24, key 1 … 47 바이트 — 밖이면 HostError) 구조 변경 버퍼에 TimerAdd · TimerCancel 을 넣는다 (호출마다 64 개).
  SimulationWorld::applyScriptStructural 이 개체를 만들고 · 지운다 (시스템마다 1024 개 상한, 통계 timersAdded · timersCancelled).
- 단계 17d (SimulationScripts.cpp): 만기 타이머를 (dueTick, saveId) 순으로 모아 엔진이 먼저 진행 (한 번짜리는 지우고 every 는
  dueTick += period) → ScriptSystemAdapter 가 시스템마다 구독 이벤트 다음에 자기 타이머를 onEvent 로 (GameEventKind.Timer = 7, GameEvent.key).
  타이머가 있으면 콜백 없는 콘텐츠에서도 17d 가 돈다 (hasScriptTimers).
- 검사기 · 검증기: events: { timer } 는 S426, onEvent 만 있고 events 가 없는 시스템을 허용 (타이머만 받는다) — 검증기는 "구독이 있는데
  onEvent 가 없다" 만 거절.
- sandbox.d.ts 4 곳 다시 생성 (sdk · samples 셋). Host 지문 0xcfce033639142a66 → 0x3c0bbbceed44d584 (Host API 1 그대로).
- 문서: ADR-0138, 19 (16.2 타이머 · 18장 GameEvent · 26장), 03 (17d), 22 (3 · 9장), 24 D2, 02 · 04 · 09 · 13 · 17, 지문 (versioning · 21 ·
  VERSION-MIGRATION-MATRIX), FEATURE_MATRIX F-209, v0.10 체크리스트, 등록부 RT-06-10 비고.

**왜**

- 스크립트는 틱을 넘는 값을 VM 에 둘 수 없어 "N 틱 뒤 · N 틱마다" 를 컴포넌트에 세어야 했다 (매 틱 호출 비용 · 시스템마다 같은 코드).
  22 9장 · 24 D2 가 정한 대로 타이머를 세이브 · 해시에 드는 ECS 데이터로. 세션 개체에 두는 처음 안 대신 개체 하나씩 (가변 길이 필드를
  피한다), 번호 대신 키로 취소 (번호를 둘 곳이 필요 없다) — ADR-0138.

**검증** (Windows MSVC, 2026-11-16)

- 단위 시험 955 개 통과 (Debug). 새 test_script_timers 3 개: 만기 틱 · 키 (4:once · 6 · 11 · 16:beat) · 같은 호출의 취소 · every 의 취소,
  세이브 (틱 8) → 로드 → 이어 돌린 WorldHash = 곧장 돌린 것 · 리플레이 중간 · 끝 해시, ticks 0 HostError · onEvent 없는 시스템 · S426 ·
  명령 거절. test_script_callbacks (GameEvent 칸 12 개 배치 · 완화한 규칙) · test_checker (지문) · test_catalog_serialization (24 개) 갱신.
- 골든: kSimVersion 4 그대로 — det_* · 샘플 · 리플레이 해시가 전체 ctest 에서 그대로 (타이머가 없는 월드는 풀이 없다).
- 벤치 (Release sbx_bench --only script.regen, 이전 · 이후 번갈아 4 번, 측정값): 이전 15.94 · 10.31 · 16.13 · 15.43 ms, 이후 16.42 · 9.47 ·
  17.44 · 15.29 ms — 기계가 바빠 9 ~ 17 ms 로 흔들렸다 (잡음 안, 연료 59.0/개체 같음). 조용한 기계의 수치는 아니다.
- 전체 ctest 90 개 — 89 통과 · studio_gui_smoke SKIPPED (docs_roadmap_generated 포함). build\ci-werror (/WX) 빌드 통과, check_docs 문제 0 (252 파일) ·
  check_includes 위반 0 · gen_roadmap --check 낡은 것 0.
- 창 · Linux · macOS 실기는 CI 로.

**남은 일**

- RT-06-10 조각 2: defineState · ctx.state (세션 개체의 상태 컴포넌트 — 세이브 · 해시 시험). 끝나면 등록부 RT-06-10 Done.
- 타이머 payload · 없어진 시스템의 타이머 치우기 (ADR-0138 재검토 조건), Studio 에서 타이머 개체를 따로 보여 주기 (지금은 개체 목록에 보인다).

## 2026-11-12 — docs: 문서 체계 정리 — 현황 대시보드 · 기능 매트릭스 · 전체 로드맵 · 버전별 체크리스트 (생성)

**무엇을**

- 보는 문서 층을 더했다: docs/overview/ (CURRENT_STATUS · FEATURE_MATRIX · MODULES), docs/roadmap/MASTER_ROADMAP · versions/v0.5 ~ v1.0 (22),
  docs/development/DOCUMENTATION_GUIDE, 감사 기록 docs/audit/DOCS-AUDIT-2026-11-12.
- tools/gen_roadmap.py — 태스크 등록부 · releases · MANUAL-QA · 릴리스 노트 · CMake VERSION 을 읽어 MASTER_ROADMAP · versions/ · CURRENT_STATUS 의
  생성 구간 (버전 표 · 진행률 · 작업 체크리스트 · 미완료 · 완료 조건) 을 쓴다. `--check` = CTest docs_roadmap_generated (라벨 arch).
  버전 문서의 손으로 쓴 세부 체크리스트 (### <ID>) 를 등록부 상태와 맞춰 본다. v0.10 의 세부 체크리스트를 태스크 카드에서 옮겼다.
- 낡은 줄을 소스 · 등록부에 맞춤: versioning 5장 (Bytecode 10 → 12 · Protocol 16 → 18), 08 5장 제목, 18 2장 세 줄 (게임 UI · 게임플레이 API ·
  실행 구조), 28 1장 G1 · G2 · G5 · G8 · G9 의 "지금" 칸, 21 1장 머리에 안내, 루트 README · docs/README 의 상태 · 목차, AGENTS 1 · 6장,
  roadmap/README (보기 문서 · 검사 G), 13 · 17.

**왜**

- 현황이 18 2장 · 21 1장 · audit · 28 에 다른 날짜로 흩어져 서로 어긋났고, README 는 v0.8 이후를 모두 계획으로 적고 있었다. 버전마다 무엇이 끝났고
  무엇이 남았는지를 표 · 체크리스트로 보려면 등록부 167 행을 직접 읽어야 했다.
- 체크리스트를 손으로 또 쓰면 등록부와 어긋나므로 생성하고 CTest 로 묶었다. 번호 문서 (규범) 는 옮기거나 다시 쓰지 않았다 — ADR · 로그가 번호로 가리킨다.

**검증**

- tools/check_docs.py 문제 0 (251 파일), tools/gen_roadmap.py --check 낡은 것 0 · 문제 0, 새 문서의 표 열 수 · 코드 블록 · 앵커 · 적어 둔 소스 경로 ·
  시험 이름을 일회성 스크립트로 대조.
- Windows MSVC Debug 전체 ctest 90 개 — 89 통과 · studio_gui_smoke SKIPPED (2026-11-16). C++ 소스는 바꾸지 않았다 (tests/CMakeLists.txt 에 시험 하나).
- 창 · GPU · Linux · macOS 실기는 하지 않았다 (헤드리스 조사). 감사 기록 6장.

**남은 일**

- 감사 기록 4장의 기록만 한 발견: G-09 회전 · 크기 툴 · G-10 월드 추가 화면 (계획에 넣을지 결정), G-11 v0.8 · v0.9 창 QA, G-12 Git 태그,
  13 · 20 의 머리 줄. 호환 번호 · 등록부 시험 이름의 자동 대조는 제안 (문서 가이드 8장).

## 2026-11-12 — v0.10 RT-06-1: 호출 토큰의 콜백 · Capability 실행 검사 (ADR-0137)

**무엇을**

- ScriptHost::beginCall(…, 콜백 이름) · ClientScriptHost::beginCall(시스템, 콜백 이름) — 호출 토큰에 콜백과 허락 Capability (api::callbackCapabilities —
  kCallbacks, 모르는 이름은 0). Host 호출마다 함수의 capability 비트를 비교 — 밖이면 HostError (구현에 닿기 전).
- ScriptSystemAdapter 가 onTick · onStart · onStop · onEvent · onMigrate, ClientScriptSystems 가 onUpdate 를 넘긴다.
- Callbacks.hpp: callbackCapabilities, 주석 ("[계획 v0.6] 호출 토큰" → 실행 검사).
- 문서: ADR-0137, 22 3.2 · 19 26장 · 24 V3, 13, 등록부 RT-06-1 Done, roadmap · 23 다음 줄.

**왜**

- v0.10 트랙 A 의 첫 P0 — Capability 세 겹의 마지막 (실행). 계획 콜백 (onPrePhysics · onRender · client 수명주기) 이 생기기 전에 실행 경로가 콜백을 안다.

**검증**

- test_script_capability 3 새 시험 (표 전수 — 지금 콜백은 모두 허락 · 계획 콜백 토큰으로 부른 바이트코드의 spawn → HostError · 모르는 이름 · client
  onRender). script · content · core · network 시험 437 개 그대로 (골든 해시 · kSimVersion 그대로).
- 비용 (Release sbx_bench script.regen, 이전 · 이후 번갈아 6 번): 최솟값 16.39 → 16.40 ms (+0.1 %), 중앙값 +0.0 %.
- build/ci-werror 통과, clang-tidy 경고 없음, Windows MSVC Debug 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED.

**남은 일**

- 검사기 쪽 콜백별 S404 · 계획 콜백 (RT-06-2 · RT-06-7 · onRender) 은 그 태스크에서 — 새 콜백 경로는 beginCall 에 이름을 넘긴다. v0.10 트랙 A 의 다음:
  RT-06-10 타이머 · defineState, RT-06-7 client 수명주기, RT-06-8 onAction.

## 2026-11-12 — v0.9 ST-06-8 조각 2: Studio 스크립트 편집기의 색인 · drafts · 스니펫 (ADR-0136) — ST-06-8 끝, v0.9 태스크 끝

**무엇을**

- ScriptEditor: F12 · Shift+F12 · F2 · Ctrl+. → 커서 자리의 요청 (request), pendingEdits (활성이면 콜백 안에서 — 되돌리기에 남고 커서는 앞 편집만큼, 아니면
  글에 바로).
- ContentPanel: drafts (스크립트 id → 고친 글 — 옮겨도 남는다 · 목록 ✎ · 버리기가 지운다), openScript · goToDefinition (다른 파일을 연다) ·
  findScriptReferences (진단 목록 칸에 "파일:줄  그 줄") · renameInScripts (이 파일 pendingEdits · 다른 파일 drafts · 안내) · scriptQuickFixes ·
  applyQuickFix, 이름 바꾸기 · 빠른 수정 작은 창. showScriptLine 은 openScript 위로.
- ScriptAssist: scriptWorkspace 의 drafts (오버레이 · 원본보다 앞), acceptCompletion 이 스니펫 들여쓰기.
- LanguageService: CompletionItem::insertText · CompletionKind::Snippet, 문장 처음의 system · component · forquery 스니펫.
- 문서: ADR-0136, 27 0 · 4 · 8장, 17 · 13, 등록부 ST-06-8 Done, 18 · 23 · roadmap 다음 줄 (v0.9 태스크 끝), MANUAL-QA 줄.

**왜**

- ST-06-8 의 마지막 조각 — 색인을 Studio 에서. 정의로 · 이름 바꾸기가 파일을 옮겨 다니므로 고친 글을 버리지 않게 (drafts).

**검증**

- test_script_navigation 4 새 시험 (drafts · 정의 · 참조 · 이름 바꾸기 · 빠른 수정 · 스니펫 · 위젯 키 · 콜백 편집). 처음 짚은 것: 시험의 커서 기대값이 앞 줄
  import 편집의 밀림을 빼먹었다 (구현이 맞다 — 시험을 고침).
- script · editor 시험 265 개 통과, build/ci-werror 통과, clang-tidy 경고 없음, Windows MSVC Debug 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED.
  창 확인은 MANUAL-QA.

**남은 일**

- drafts 의 자동 저장 · 복구, 여러 파일 한 번에 적용 · 저장, Ctrl+클릭 정의로, 스니펫 자리 이동은 [계획]. v0.9 는 창 확인 (MANUAL-QA — NG-05 · M6-T8 ·
  ST-06-7 · ST-06-8) 뒤 0.9.0.

## 2026-11-12 — v0.9 ST-06-8 조각 1: 언어 서비스 색인 — 정의 · 참조 · 이름 바꾸기 · 빠른 수정 · 검사 결과 기억 (ADR-0135)

**무엇을**

- script/lang/LanguageIndex (새): findDefinition · findReferences (이름 마디 · import 이름 — 검사기와 같은 경로 규칙 · 타입 자리 · 선언), renameSymbol
  (as 이름 그대로, 렉서로 이름 검사, SDK · 의존 팩 거절, 바꾼 글을 다시 검사해 오류가 늘면 거절), quickFixes (S401 — sandbox · 팩의 다른 파일 ·
  의존 팩 import, 같은 import 줄에 더하기, 비슷한 이름 셋), editDistance · relativeImportSpec.
- script/lang/ProgramCache (새): analyzeCached — 입력 해시 + 전체 비교, 최근 넷. LanguageService 의 질의와 편집기 진단 (ScriptAssist) 이 함께 쓴다.
- LanguageService 의 이름 글자 주석 고침 (렉서는 비 ASCII 이름을 받지 않는다 — 시험이 짚었다).
- 문서: ADR-0135, 27 2 · 4 · 7 · 8장, 17 · 13, 등록부 ST-06-8 (조각 1), 18 · 23 · roadmap 다음 줄.

**왜**

- v0.9 의 마지막 태스크 ST-06-8 의 첫 조각 — Studio 의 F12 · Shift+F12 · F2 · 빠른 수정 (조각 2) 과 sbx lsp (ST-07-3) 가 쓸 함수.

**검증**

- test_language_index 6 새 시험 (정의 · 참조 · 이름 바꾸기 · 빠른 수정 · 편집 거리 · 기억 · 응답). 처음 짚은 것: 시험의 하위 폴더 파일이 "./mana" 로
  가져오고 있었다 (→ "../mana"), 한글 이름으로 바꾸기를 기대했는데 렉서가 받지 않는다 (거절이 맞다 — 시험 · 주석을 고침).
- 응답 (Release SandboxTests): 1,000 줄 참조 2.3 ms · 이름 바꾸기 2.4 ms, 5,000 줄 14.6 · 14.2 ms, 기억이 맞으면 0.05 · 0.27 ms (Debug 70 · 414 ms).
- script · editor 시험 261 개 그대로 통과 (검사 결과 기억으로 바꿈), build/ci-werror 통과, clang-tidy 경고 없음, Windows MSVC Debug 전체 ctest
  89 개 — 88 통과 · studio_gui_smoke SKIPPED.

**남은 일**

- 조각 2: Studio — F12 정의로 · Shift+F12 참조 목록 · F2 이름 바꾸기 (여러 파일 — 오버레이 · 팩 파일) · 빠른 수정 (Ctrl+.) · 스니펫. 필드 이름
  바꾸기 · 파일 단위 증분은 [계획].

## 2026-11-12 — v0.9 ST-06-7 조각 3: Studio 스크립트 디버거 창 · 편집기 줄 번호 칸 중단점 (ADR-0134) — ST-06-7 끝

**무엇을**

- editor/services/ScriptDebugService (새): 기록 찾기 (start/ + replay.sbxr, 이름은 UTF-8), 열기 (엔진 카탈로그 + 리플레이 팩을 콘텐츠 폴더에서 +
  시작 세이브 → ScriptDebugSession), 중단점 (세션 사이에 남는다 — 돌거나 끝난 동안 바꾼 것은 멈추면 · 처음부터에), 감시, 처음부터, 멈춘 자리.
- editor/ui/ScriptDebugPanel (새): "스크립트 디버거" 창 — 기록 · 시작 (틱에서 멈춤) · 계속 · 한 줄 · 들어가기 · 나가기 · 그만 · 처음부터, 멈춘 자리 ·
  [편집기에서 보기], 호출 스택 · 지역 · 감시 (바깥 프레임은 디버그 스레드에 묻는다) · 중단점 · logpoint 글 · 재생 결과.
- ScriptEditor: 줄 번호 칸 (breakpointGutter — 누른 줄 toggledLine, 중단점 빨간 점, 멈춘 줄 칠하기 · ▶ · 스크롤, 진단 점은 오른쪽으로).
- ContentPanel: 디버거 연결 (그 파일의 중단점 · 멈춘 줄 · 칸 누름 → toggleBreakpoint), showScriptLine.
- Studio: 보기 메뉴 · 명령 view.script-debugger · scripting 배치의 오른쪽, 앱 설정 savesRoot · contentRoot (main).
- 문서: ADR-0134, 27 6 · 8장, 17 · 13 · 25 · 28 (G7), 등록부 ST-06-7 Done, 18 · 23 · roadmap 다음 줄, MANUAL-QA 디버거 줄.

**왜**

- ST-06-7 의 마지막 조각 — 재생 디버거를 Studio 에서 쓰게 한다 (v0.9 목표 "재생 디버거로 고친다").

**검증**

- test_script_debug_service 2 새 시험 (서비스 — 기록 · 열기 · 중단점이 남는다 · 멈춘 자리 · 끝 · 해시 · 미룬 바꾸기 · 틱 · 오류, 창 · 편집기 칸 ·
  showScriptLine) — 두 번 돌려 같다. 처음 짚은 것: 한글 이름 폴더를 path::string() 으로 읽으면 던진다 (→ io::displayPath), 시험이 새 멈춤 전에
  바깥 프레임을 골라 창이 안쪽으로 되돌렸다 (창의 뜻대로 — 시험을 고침).
- build/ci-werror 통과, clang-tidy 경고 없음, Windows MSVC Debug 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED. 창은 MANUAL-QA.

**남은 일**

- 조건부 중단점 · 식 감시 · 멈춘 틱의 월드 · 되감기 · 단축키 · 테스트 플레이에서 바로 디버그 · 큰 기록의 비동기 열기는 [계획]. v0.9 의 남은 태스크는 ST-06-8.

## 2026-11-12 — v0.9 ST-06-7 조각 2: 스크립트 재생 디버그 세션 — 디버그 스레드 · 같은 해시 (ADR-0133)

**무엇을**

- core/script/ScriptDebugSession (새): (시작 세이브를 로드한 월드, 리플레이) → ReplayPlayer 를 디버그 스레드에서 call 마다. 팩마다 vm::Debugger,
  멈추면 훅 안에서 기다린다 (스냅숏 — 틱 · call · 팩 · 줄 · 프레임 (안쪽부터) · 지역 · 감시). 멈춘 동안의 요청 (감시 식 · 중단점 · 감시 목록) 은
  디버그 스레드가 한다. stopAtTick (armStep), resume (Continue · Into · Over · Out), abort, 소멸자가 BRK 를 거두고 훅을 뗀다.
- core/script/ScriptSystemAdapter: debugModule (팩의 실행자를 모듈 사본 위의 Interpreter 로) · attachDebugger.
- 문서: ADR-0133, 27 6 · 8장, 17 · 13, 등록부 ST-06-7 (조각 2), 18 · 23 · roadmap 다음 줄.

**왜**

- ST-06-7 의 둘째 조각 — "재생 중단 · 같은 해시" 완료 기준. Studio 창 (조각 3) 이 이 API 를 쓴다.

**검증**

- test_script_debug_session 3 새 시험 (중단점 → Into → 멈춘 동안 감시 → Out → 중단점 거두기 → 끝 · 해시 같음, logpoint · stopAtTick · abort ·
  멈춘 채 없애기, 스크립트 없는 월드 거절) — 세 번 돌려 같다. 처음 짚은 것: 첫 틱에 만든 개체도 그 틱의 시스템이 본다 (명령이 먼저 —
  logpoint 수 24).
- 같은 해시: 디버거로 재생한 해시 기록 수 · 끝 해시 = 디버거 없는 재생 = 기록한 리플레이의 끝 해시.
- build/ci-werror 통과, clang-tidy 경고 없음, Windows MSVC Debug 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED.

**남은 일**

- 조각 3: Studio 디버거 창 (리플레이 고르기 · 중단점 줄 · 계속 · 단계 · 스택 · 지역 · 감시 · logpoint 글). 시스템 · 이벤트 단위 멈춤, 멈춘 틱의
  월드 보기, 되감기, 클라이언트 시스템은 [계획].

## 2026-11-12 — v0.9 ST-06-7 조각 1: 스크립트 디버거 VM 쪽 — BRK 패치 · 지역 이름 표 (형식 12) · 단계 · logpoint (ADR-0132)

**무엇을**

- script/vm/Bytecode: BRK 명령 (검증기가 거절 — 디버그 사본에만), Function.locals (지역 이름 표 — 형식 11 → 12, 읽기가 모양 검사).
- script/lang/Codegen: 매개변수 · const · let · for-of 변수의 이름 · 레지스터 · pc 범위 (선언 뒤 ~ 둘러싼 문장 끝).
- script/vm/Interpreter: BRK 칸 (IDebugHook → 원래 명령, 연료 한 번), attachDebugger, 훅 안 읽기 (frameAt · regAt · containerSize · module).
- script/vm/Debug (새): CodePatches (주인 비트), lineStarts · resolveLine, describeValue · frameLocals · evaluateWatch (지역 · .필드 · [정수] ·
  .length — 구조체 타입은 필드로), Debugger (중단점 · logpoint · Into/Over/Out · armStep).
- 문서: ADR-0132, 27 6 · 8장, 19 (지역 이름 · BRK), 21, 17 · 13, 등록부 ST-06-7 (조각 1), 18 · 23 · roadmap 다음 줄.

**왜**

- ST-06-7 재생 디버거의 첫 조각 — 재생 세션 (조각 2) · Studio 창 (조각 3) 이 쓸 VM 쪽. 완료 기준의 "훅 비용 < 2 %" 를 여기서 잰다.

**검증**

- test_script_debugger 5 새 시험 (지역 표 · BRK · 중단점 + 결과 불변 · 단계 · logpoint/armStep). 처음 짚은 것: 인터프리터 생성자가 검증된
  모듈을 요구한다 (BRK 는 생성 뒤에 놓는다 — 헤더에 적음), 바이트코드에 구조체 이름이 없다 (타입을 필드로 보인다).
- 비용 (Release sbx_bench --only script, 이전 · 이후 바이너리를 번갈아 6 번, 최솟값 / 중앙값): script.regen 16.34 → 16.52 ms (+1.1 % / +0.4 %),
  merge sort n=100000 +0.2 % / +6.2 %, n=10000 −3.0 % / −3.1 %. 같은 코드의 sortNumbers 가 −22 ~ +13 % 로 흔들리는 머신 — 잡음 안.
- script · content 시험 229 개 그대로 통과 (형식 12), build/ci-werror 통과, clang-tidy 경고 없음, Windows MSVC Debug 전체 ctest 89 개 — 88 통과 ·
  studio_gui_smoke SKIPPED.

**남은 일**

- 조각 2: 재생 세션 (리플레이를 디버그 스레드에서 — 그 틱 · 그 시스템에서 멈춤, 같은 WorldHash), 조각 3: Studio 디버거 창. 조건부 중단점 ·
  식 감시 · ctx 읽기는 [계획].

## 2026-11-11 — v0.9 M6-T8 조각 3: [적용 (오버레이)] / [저장 (팩 파일)] 구분 — 줄 끝 보존 (ADR-0131) — M6-T8 끝

**무엇을**

- editor/services/ScriptAssist: saveScriptFile — base (이 창의 마지막 저장 · 팩을 읽은 때의 원문) 와 디스크를 대조 (바깥 변경 · 없어짐 →
  DiskChanged, force 면 쓴다), base 의 줄 끝으로 (applyLineEnding), 새 파일은 폴더까지, 쓰기는 DocumentService (원자적).
- core/content: ContentSourcePack::dir (로더가 읽은 팩 폴더 — 해시 밖).
- 콘텐츠 창: [적용 (오버레이)] · [저장 (팩 파일)] (검사 오류 → [오류가 있어도 저장], 바깥 변경 → [덮어쓰기]), 머리 줄 "팩 파일과 같음 · 다름 ·
  없음", 설치한 패키지는 거절. saveScriptEdit (id → 팩 파일 · saved 이어가기). Application 이 DocumentService 를 갖는다 (되돌리기 줄 밖).
- 문서: ADR-0131, 27 0 · 8 · 9장, 17 · 13 · 25 · 28 (G4), 등록부 M6-T8 Done, 18 · 23 · roadmap 다음 줄, MANUAL-QA 저장 줄.

**왜**

- M6-T8 의 마지막 조각 — 적용은 월드에만 남고 (16 KB 상한), 팩 파일에 남길 길이 없었다. 편집기의 LF 가 CRLF 파일을 섞지 않게.

**검증**

- test_script_assist 2 새 시험: 저장 (CRLF 되돌림 · LF · 섞임 · 바깥 변경 · 덮어쓰기 (열린 문서도) · 없어진 파일 · 새 파일), 콘텐츠 창 저장 (팩
  폴더의 파일 · base 이어가기 · 바깥 변경 · 새 id · 모르는 팩 · 다시 읽으면 컴파일).
- 측정 고침: 조각 2 의 Debug 812 ms 는 시험 파일이 6,544 줄이던 값 — 5,000 줄은 560 · 2.3 · 3.6 ms (ADR-0131 에 적음).
- build/ci-werror 통과, clang-tidy 경고 없음, Windows MSVC Debug 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED.

**남은 일**

- 저장한 팩 파일을 지금 DB 에 다시 읽기, 일반 파일 편집기 (DocumentService 문서 탭), 파일 감시, 구문 색은 [계획]. 창 확인은 MANUAL-QA.
- v0.9 의 다음: ST-06-7 재생 디버거 · ST-06-8 언어 서비스 색인.

## 2026-11-11 — v0.9 M6-T8 조각 2: 스크립트 편집기 위젯 — 밑줄 · 완성 팝업 · hover · 이동 (ADR-0130)

**무엇을**

- editor/services/ScriptAssist (새): 작업 공간 (팩 scripts · 오버레이 소스 · 편집 중인 글 · 의존 팩 "@…" — 로더의 compileScripts 와 같은
  입력), 진단 → 밑줄 범위, 입력 멈춤 300 ms (편집 번호 — 늦은 결과는 버림), 완성 세션 ('.' · Ctrl+Space 에 한 번 묻고 접두로 거르기 · 짧아지면
  다시 묻기 · 이름 밖이면 닫기), hover 기억.
- editor/ui/ScriptEditor (새): ImGui 여러 줄 입력 + 줄 번호 · 진단 점 · 물결 밑줄 (보이는 줄만) · 완성 팝업 (종류 · 서명 · 설명) · hover 툴팁 ·
  gotoOffset. 키: Enter · Tab 은 글자 거르기 콜백, 위아래는 커서 되돌리기, Esc 는 키 경로로 입력 칸보다 먼저 (ImGui 의 "Esc = 고친 것 모두
  되돌리기" 를 막는다). 입력 칸을 글 크기로 키우고 바깥 창이 스크롤, 바탕은 투명 · 밑줄은 그 아래.
- ContentPanel: 스크립트 칸 = ScriptEditor, 아래에 실시간 진단 목록 (누르면 그 자리로). LanguageService: completionWordStart ·
  filterCompletions 공개 (위젯이 같은 규칙).
- 문서: ADR-0130, 27 0 · 4 · 7 · 8장, 17 · 13 · 25 · 28 (G4 · G7), 등록부 M6-T8 (조각 2), 18 · 23 · roadmap 다음 줄, MANUAL-QA 창 확인 줄.

**왜**

- v0.9 P0 M6-T8 의 둘째 조각 — 조각 1 의 언어 서비스를 Studio 에 붙인다 (G4 의 `ctx.` 자동 완성 · G7 의 오류 자리로 이동).

**검증**

- test_script_assist 9 새 시험 — 서비스 6 (작업 공간 · 로더와 같은 진단 · 밑줄 범위 · 300 ms · 완성 세션 · hover 기억), 위젯 3 (ImGui 프레임 ·
  렌더러 없이 키 주입: 배치 왕복, '.' 팝업 → ↓ → Enter 넣기 · Esc · 300 ms 뒤 진단 · 바깥 변경, 5,000 줄 프레임 시간).
- 처음 시험이 짚은 것: 활성 입력 칸이 바깥에서 바꾼 글을 제 버퍼로 덮는다 (→ 입력 칸 id 를 바꾼다), 밑줄을 모든 진단에 그려 5,000 줄 ·
  진단 1,000 에서 ImGui 정점 한도 (→ 보이는 줄만). 프레임마다 줄을 처음부터 세던 자리 계산을 줄 시작 표 (이분 탐색) 로.
- 측정 (Release SandboxTests, 5,000 줄 · 밑줄 1,000): 첫 분석 21 ms, 쉬는 프레임 0.24 ms, 타자 프레임 0.56 ms (Debug 812 · 3.0 · 4.6 ms).
- 창 확인은 사용자의 전체 화면 창 때문에 하지 않았다 — MANUAL-QA 에 줄 (GUI 스모크는 CI).

**남은 일**

- 조각 3: [적용 (오버레이)] / [저장 (팩 파일 — 줄 끝 보존, DocumentService)]. 구문 색 · 마우스로 팝업 고르기 · 저절로 여는 이름 완성 ·
  트랩 메시지에서 편집기로 가기는 [계획].

## 2026-11-11 — v0.9 M6-T8 조각 1: 언어 서비스 — 타입 완성 · import · 이름 완성 · hover · 내장 멤버 표 (ADR-0129)

**무엇을**

- script/lang/LanguageService: complete · hover (LanguageQuery). 식 뒤 '.' = 자리표 이름으로 검사기 타입, import { } 완성, 이름 완성,
  hover (Host · 필드 · enum · 내장 · 함수 서명 + 주석 · 지역 · 상수 · 컴포넌트). 이름 글자에 비 ASCII (한글 이름).
- script/lang/MemberCatalog (새): 배열 · 문자열 · Map · Set · 컬렉션 8 종 · Math · vec2 의 멤버 (이름 · 서명 · 설명).
- script/lang/Checker: sandboxExportNames.
- 문서: ADR-0129, 27 3 · 7 · 8장, 17 · 13, 등록부 M6-T8 (조각 1), 다음 줄.

**왜**

- v0.9 P0 M6-T8 의 첫 조각 — 편집기 위젯 (다음 조각) 이 부를 순수 로직. "ctx." 글 방식 프로토타입을 타입 기반으로.

**검증**

- test_language_service 5 새 시험 (타입 완성 15 자리 · import · 이름 · hover 11 · 표 대조 · 응답 시간). 표 대조가 처음에 Map · Set 의 for-of
  커서 (next · keyAt · valueAt) · Heap.extract (extractMin · extractMax) 를 짚어 시험의 거르기를 고쳤다 (표는 그대로).
- 응답 (Release SandboxTests): 1,000 줄 완성 3.8 ms · hover 3.5 ms, 5,000 줄 18 · 22 ms (Debug 113 · 565 ms).
- build/ci-werror 통과, clang-tidy 경고 없음, Windows MSVC Debug 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED.

**남은 일**

- 조각 2: 편집기 위젯 (완성 팝업 · hover · 밑줄 · 입력 멈춤 300 ms), 조각 3: [적용 (오버레이)] / [저장 (팩 파일 — 줄 끝 보존)].
  객체 리터럴 · defineSystem 키 · events 완성, 시그니처 도움말, ctx.read 의 컴포넌트만 거르기는 [계획].

## 2026-11-11 — v0.9 NG-05: 텍스트 위치 계약 — TextPosition · 진단 발췌의 ^ · IME 자리 (ADR-0128)

**무엇을**

- foundation/text/TextPosition (새): lineColAt · offsetAt (코드 포인트 · UTF-16 · 화면 칸), lineAt, displayWidth (한글 2 · 결합 0),
  utf16Units, detectLineEnding · applyLineEnding.
- editor/ui/ContentPanel scriptExcerpt: 줄을 계약대로 (CRLF · CR · U+2028 — CR 숨김) + 열에 ^ (화면 칸 · 탭 보존 · 줄 번호 자리).
- platform: IWindow::setTextInputArea (기본 아무것도), Win32 (ImmSetCompositionWindow · ImmSetCandidateWindow), Cocoa (firstRectForCharacterRange
  가 커서 자리), Headless (시험이 본다). ImGuiLayer 가 Platform_SetImeDataFn 으로 부른다.
- 문서: ADR-0128, 27 9장 ✅ (줄 끝 = 렉서와 같게 — "LF 기준" 고침), 07 · 17 · 13 · MANUAL-QA, 등록부 NG-05 Done, 다음 줄.

**왜**

- v0.9 Script IDE 의 P0 — M6-T8 편집기 (자동 완성 · hover · 밑줄) 가 위치 단위 하나를 기댄다. 진단은 코드 포인트, 편집기는 바이트, LSP 는 UTF-16.

**검증**

- test_text_position 4 (첫 빌드에 통과), 컴파일러 진단 (줄, 열) = offset (CRLF · CR · 한글 · 그림 문자), test_script_editor 발췌 ^ 7 가지,
  test_imgui_layer 의 IME 자리 (글자 칸 → 창). 단위 913 통과.
- 조사: Win32 IME 는 시스템 조합 창 (DefWindowProc) · WM_CHAR 확정 글자만, Cocoa 는 insertText 만 TextInput — 조합 중 글자가 문서에 들어갈 길이
  없다 (구조). 렉서의 줄 끝이 LF · CRLF · CR · U+2028 · U+2029 라 계약을 렉서에 맞췄다 (27 9장이 "LF 기준" 이었다).
- 실제 조합 · 후보 창 자리는 MANUAL-QA [ ] (창 QA).
- build/ci-werror 통과, clang-tidy (-Wconversion -Wsign-conversion 포함) 경고 없음, Windows MSVC Debug 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED.

**남은 일**

- Wayland · X11 IME 자리, 자소 클러스터 커서, LSP UTF-16 (v0.21). 다음: M6-T8 스크립트 편집기 (저장은 applyLineEnding 으로 줄 끝 보존).

## 2026-11-11 — v0.9 M6-T4 조각 4: IScriptExecutor · 팩마다 실행자 · 계약 비교 (ADR-0127) — M6-T4 끝

**무엇을**

- script/vm: IScriptExecutor (Interpreter 가 구현 — final), ExecutorKind (따로 헤더), ScriptExecutor (makeScriptExecutor · executorKindName ·
  describeCallDifference).
- core: ScriptPackProgram.executor (기본 Interpreter), ScriptSystemAdapter · ClientScriptSystems 는 IScriptExecutor 만 쥔다.
- 문서: ADR-0127, 20 6장 · 19 9장 · 18 D-16 · 17 · 13, 등록부 M6-T4 Done, 다음 줄 (v0.9 의 남은 일 = 트랙 B).

**왜**

- M6-T4 의 마지막 조각 — ADR-0081 의 실행 계약을 코드로. 엔진이 실행자 종류를 모르고, 새 실행자를 견줄 기준이 생긴다.

**검증**

- test_vm 실행 경계 (12 호출 계약 비교 · 프로파일 · 비교의 차이 탐지). 결정론 골든 · 전체 시험 그대로 (동작 변화 없음).
- 빌드 중 ScriptSystemAdapter.obj 가 깨져 (LNK1236 — 손상된 COFF) 그 obj · SandboxCore.lib 를 지우고 다시 빌드 — 코드 문제 아님.
- 벤치 (Release sbx_bench --only script.regen — 시스템 호출마다 가상 호출 하나): 16.2 · 16.0 · 15.9 ms/틱 (전 조각 16.8 ~ 18.8 — 잡음 안), 연료 같음.
- build/ci-werror 통과, clang-tidy 경고 없음, Windows MSVC Debug 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED (CI 아님).

**남은 일**

- 콘텐츠가 실행자를 고르는 설정 · JIT/AOT (v1.x 검토). v0.9 의 다음: NG-05 텍스트 위치 계약 → M6-T8.

## 2026-11-11 — v0.9 M6-T4 조각 3: 스크립트 오류 메시지 — 고치는 법 표 · 문구 골든 · 트랩 호출 경로 (ADR-0126)

**무엇을**

- script/lang/DiagnosticHelp (새): 코드 76 개마다 뜻 · 고치는 법. Diagnostic.help (DiagnosticList 가 채움) · describeWithHelp ·
  describeAllWithHelp. ContentIssue.help · describeWithHelp — sbx check · doctor (→ 줄) · Studio 콘텐츠 창 · 빌드 보고 · 프로젝트 열기 ·
  오버레이 오류.
- Parser: export class · export var 는 S301 · S303 (예전 S320). Checker: Math.random 문장의 낡은 "ctx.random 은 [계획]" 을 고침.
- 트랩 호출 경로: CallResult.stack (16 칸), INTR 앞 프레임 pc, bc::describePath, describeTrapSite — 서버 · 클라이언트 트랩 로그 · lastTrap.
- 시험: test_diagnostic_help (표 = 소스의 코드, 골든 tests/data/script_diagnostics.golden.txt), test_vm 호출 경로, test_parser ·
  test_checker 의 export class 기대 코드.
- 문서: ADR-0126, 19 8 · 13장, 20 9장, 27 · 28 · 13 · 17, 등록부, 다음 줄.

**왜**

- M6-T4 의 "오류 메시지 (진단 문구 골든)" · 20 9장 R3. 고치는 법은 일부 문장에만 있었고, 문구가 바뀌어도 시험이 몰랐다.

**검증**

- 단위 907 통과. 골든을 처음 만들 때 export class 가 S320 (엉뚱한 안내) 으로 나오는 것을 찾아 고쳤다.
- 실행: 샘플 복사본에 export class · any · Math.random 파일 → sbx check "오류 S301 — class 는 없다 … / 고치는 법: interface 로 모양을, …",
  sbx doctor "→ interface 로 …". 도움 함수 안의 idiv(1, 0) → 서버 로그 "(content/ecosystem/scripts/regen.ts:6:10 (helper) ← :14:20 (onTick))".
- build/ci-werror (MSVC /WX) 통과 — getenv C4996 를 여기서 잡아 고쳤다. clang-tidy -Wshadow -Wmissing-field-initializers 경고 없음,
  바꾼 구조체의 지정 초기화 없음.
- 벤치 (Release sbx_bench --only script.stdlib, merge sort n=100000): 처음 짠 대로 (실행 루프의 트랩 람다가 captureStack 을 부름)
  119 · 126 · 135 · 139 · 146 · 156 ms — 그 둘을 뺀 빌드 111 · 113 · 114 · 128 ms 와 견줘 느렸다 (트랩 자리마다 코드가 늘어 루프가 무거워진
  것으로 본다). 경로 모으기를 run() 끝 (트랩 뒤에도 프레임이 남아 있다) 으로 옮기니 101 · 102 · 106 · 106 ms. sort(cmp) 73 ~ 77 ms (전 72 ~ 79).
  연료 같음.
- Windows MSVC Debug 빌드 · 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED (CI 아님). 마지막 손질 (경로를 run() 끝으로) 뒤 단위 907 통과.

**남은 일**

- M6-T4 조각 4: IScriptExecutor. 빠른 수정 · hover 의 고치는 법은 ST-06-8.

## 2026-11-11 — v0.9 M6-T4 고침 2: 시험의 지정 초기화에 새 필드 (GCC · Clang -Wmissing-field-initializers)

**무엇을** — test_client_script_session 의 `ScriptProfileInfo{.server …}` 에 serverFunctions · clientFunctions.

**왜** — CI 실행 42957340740 (06aa6b6): linux 셋 빌드 실패 (GCC "missing initializer for member serverFunctions" · Clang
-Wmissing-designated-field-initializers). MSVC 는 이 경고가 없고, 로컬 clang-tidy (VS 의 LLVM) 는 지정 초기화 경고가 없는 판이라 놓쳤다.
windows-msvc 는 러너 오류 ("A device which does not exist was specified" — 빌드 · 시험 전). macos 는 통과 (Cmd 시험 고침 확인).

**검증** — build/ci-werror 통과, unit_client 98 통과, 바꾼 구조체의 지정 초기화를 저장소 전체에서 찾아 이 한 곳뿐.

**남은 일** — 없음.

## 2026-11-11 — v0.9 M6-T4 고침: Codegen 의 PosScope 변수 이름 (-Wshadow 경고 = CI 오류)

**무엇을** — Codegen 의 `const PosScope at(...)` 를 `posScope` 로. statement() 안의 for-of 가 `const TypeId at` 을 따로 쓴다.

**왜** — CI 실행 42956202561 (d70c315) 다섯 잡 모두 빌드 실패: GCC "declaration of 'at' shadows a previous local [-Werror=shadow]",
MSVC C2220 (C4456). 로컬 windows-msvc 프리셋은 경고를 오류로 보지 않아 놓쳤다 — 앞으로 커밋 전에 build/ci-werror 도 빌드한다.

**검증** — build/ci-werror (MSVC /WX) 전체 빌드 통과, clang-tidy -Wall -Wextra -Wshadow (5c2cb9c 이후 바뀐 .cpp 16 개) 경고 없음,
unit_script 통과.

**남은 일** — 없음.

## 2026-11-11 — v0.8 ST-06-2 고침: macOS CI — 팔레트 단축키 시험이 Cmd 를 쓴다

**무엇을** — test_studio_shell 의 Ctrl+Shift+P 키 시험이 macOS 에서는 LeftSuper (Cmd) 를 누른다. 29 4장에 macOS 키 (Cmd+N · O · B ·
Shift+P) 와 행동 표 (물리 Ctrl) 의 차이를 적었다.

**왜** — CI 실행 42947933884 (5c2cb9c) macos 의 unit_client 실패 (test_studio_shell.cpp:189 palette().open). ImGui 는
ConfigMacOSXBehaviors (__APPLE__ 기본) 에서 AddKeyEvent 의 Ctrl ↔ Super 를 바꾼다 (external/imgui/imgui.cpp — "MacOS: swap Cmd(Super) and
Ctrl") — 물리 Ctrl 은 ImGuiMod_Super 라 "Ctrl+Shift+P" (ImGuiMod_Ctrl) 와 맞지 않는다. 앱 동작 (Cmd+Shift+P) 은 macOS 관례대로 맞다 — 시험이 틀렸다.

**검증** — Windows Debug unit_client 98 통과 (Ctrl 경로 그대로). macOS 경로는 CI 가 본다.

**남은 일** — 행동 표 키 (Ctrl+S · Ctrl+Z) 와 명령 표 키 (Cmd) 의 macOS 차이 — 사용자 키 다시 매기기와 함께 [계획].

## 2026-11-11 — v0.9 M6-T4 조각 2: 함수별 스크립트 프로파일 (자기 연료) · ServerStats 함수 표 (프로토콜 18, ADR-0125)

**무엇을**

- script/vm/Interpreter: FunctionProfile {calls, selfFuel} — 프레임이 바뀔 때만 (enterFrame · RET · run 끝) 맨 위 함수에 연료를 나눈다
  (chargeTop). profile() · resetProfile(). 실행 루프는 그대로.
- bc::Function 의 선언 자리 (줄 · 열 — 형식 11 에 더함, 아직 배포 전), describeFunction.
- core/script: ScriptFunctionRow · collectFunctionProfile, 서버 · 클라이언트 어댑터의 functionProfile, describeScriptSystems 끝에 상위 5 함수.
- network: 프로토콜 18 — ServerStats.scriptFunctions (≤ 16) · scriptFunctionFuel. ServerHost 가 채운다.
- apps/client: ScriptProfileInfo 의 서버 · 클라이언트 함수 표, "스크립트 프로파일" 창에 함수 표 (자리 · 호출 · 자기 연료 · 몫 · 연료/호출).
- 문서: ADR-0125, 08 (프로토콜 18), 19 12 · 22장, 27 · 22 · 28 · 13, 등록부, 다음 줄.

**왜**

- M6-T4 의 "함수별 프로파일 (프로파일 합 = 시스템 연료)". 시스템이 느릴 때 어느 함수가 연료를 쓰는지 알 수 없었다.

**검증**

- test_vm (호출 6 종의 합 = fuelUsed · 들어간 수 · 연료 끝 · 깊이 넘침 · 선언 자리 · 왕복), test_stdlib_callbacks (비교자 콜백),
  test_script_budget (함수 합 = 시스템 연료 합 · 자리 · 끝 줄), test_messages (프로토콜 18 왕복 · 상한), test_client_script_session
  (로컬 서버 세션의 서버 onTick · 클라이언트 onUpdate 함수 줄).
- 실행: SandboxServer --world samples/mana_regen --ticks 300 --exit — "스크립트 함수 content/ecosystem/scripts/regen.ts:8:3 (onTick):
  호출 20 · 자기 연료 93787 (100.0 %)" (시스템 줄의 연료 합 93787 과 같다). 처음에는 첫 명령의 자리 (9:18 — `0` 리터럴) 가 나와 선언 자리를 더했다.
- 벤치 (Release sbx_bench --only script — 다른 일이 도는 기계라 잡음 큼): merge sort n=100000 119.3 · 98.7 → 105.9 · 108.7 · 105.0 ms,
  sort(cmp) 77.9 · 68.5 → 72.3 · 71.5 · 72.7 ms, regen 18.1 · 18.8 → 17.2 · 16.9 · 16.8 ms/틱. 연료 같음. 잡음 안 — 늘 켬.
- clang-tidy 바뀐 파일 경고 없음. Windows MSVC Debug 빌드 · 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED (CI 아님).

**남은 일**

- M6-T4 조각 3 · 4: 오류 메시지 (진단 문구 골든), IScriptExecutor. 포함 연료 · 호출 그래프는 재생 디버거 (ST-06-7) 와.

## 2026-11-11 — v0.8 NG-07 후속: CI 에서 studio_gui_smoke 첫 실제 창 통과 기록

**무엇을** — 28 3.1 에 CI windows-msvc 의 studio_gui_smoke 통과 기록 (실행 42940155797 · 커밋 274f7e6), G7 행에 줄 표 시험.

**왜** — NG-07 은 "CI 첫 실행이 창을 만들지 못하면 SKIP 일 수 있다" 를 남은 일로 두었다. 실제로는 Debug · RelWithDebInfo 둘 다 창을 띄워 통과했다.

**검증** — CI 로그 (gh api …/jobs/130259763645/logs): "studio_gui_smoke … Passed 6.11 sec" · "… Passed 4.82 sec". check_docs 0 문제.

**남은 일** — 사람 손의 창 QA (UI-4 — MANUAL-QA) 는 그대로.

## 2026-11-11 — v0.9 M6-T4 조각 1: 바이트코드 줄 표 (.sbc 11) · 트랩 자리 파일:줄:열 (ADR-0124)

**무엇을**

- script/vm/Bytecode: LineEntry · Function.lines, 직렬화 (명령 뒤 개수 + (pc, 줄, 열)), 읽기의 모양 검사, findLine · functionFile ·
  functionShortName · describeSite. kFormatVersion 10 → 11.
- script/lang/Codegen: PosScope (문장 · 식 마디의 자리 — 호출은 부른 이름의 첫 글자), emit 이 자리가 바뀔 때만 칸.
- core/script: 서버 · 클라이언트 시스템 트랩 로그 · lastTrap 의 자리 = describeSite ("eco/scripts/a.ts:12:5 (onTick)").
- 문서: ADR-0124, 19 12장, 27 · 22 · 28 · 21 · 13, 등록부 M6-T4 (조각 1), 다음 줄.

**왜**

- v0.9 Script IDE 의 첫 조각 — 트랩이 함수 · pc 로만 나와 소스를 찾을 수 없었다. 프로파일 · 재생 디버거 · 편집기 줄 이동이 같은 표를 쓴다.

**검증**

- test_vm 줄 표 시험 (모든 함수 · 트랩 줄 셋 · 왕복 · 틀린 표 다섯), test_script_budget (lastTrap 의 10:46), test_script_callbacks (형식 상수).
  무작위 변형 보호 시험 그대로 통과 (읽기 검사가 새 표도 본다).
- 크기 (측정, Debug): 시험 프로그램 명령 256 · 칸 193, 모듈 바이트 5,019 → 7,335 (메모리에만 — .sbc 는 디스크에 없다). 인터프리터 · 검증기
  변경 없음 — 실행 비용 영향 없어 sbx_bench 는 돌리지 않았다. WorldHash · kSimVersion 그대로 (골든 시험 통과).
- 실행: samples/mana_regen 복사본의 regen.ts 10 째 줄에 idiv(1, n) 을 넣고 SandboxServer --ticks 40 --exit — 로그
  "onTick 트랩 DivideByZero — idiv(a, 0) (content/ecosystem/scripts/regen.ts:10:20 (onTick))" (열 20 = idiv 의 i).
- Windows MSVC Debug 빌드 · 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED (CI 아님).

**남은 일**

- M6-T4 조각 2 ~ 4: 오류 메시지 (진단 문구 골든), 함수별 프로파일 (프로파일 합 = 시스템 연료), IScriptExecutor. 편집기 줄 이동은 M6-T8.

## 2026-11-11 — v0.8: ST-06-11 (Scene/Game 뷰 분리 · 떼어 낸 창) 을 v0.12 로 (ADR-0123)

**무엇을**

- 등록부 ST-06-11 목표 v0.8 → v0.12 (P3 그대로 — v0.12 시작 때 판정), releases v0.8 태스크에서 빼고 v0.12 에 넣음, 다음 줄 (18 · 23 · roadmap/README),
  25 4장 (기본 레이아웃 셋은 UI-1 에서 ✅ — 낡은 [계획] 정리), 29 1 · 2장 표.

**왜**

- 조사 결과 게임 카메라가 없어 Game 뷰가 Scene 과 같은 그림, Renderer 는 한 프레임 한 번 그리기 전제, 떼어 낸 창은 플랫폼 다중 창 · 창별 스왑체인이
  필요하다. 완료 기준이 창 QA 인데 창 QA 도 밀려 있다. 사용자가 미루기를 골랐다 (2026-11-11).

**검증**

- check_docs 0 문제 (R 규칙 — 끝나지 않은 태스크가 releases 의 한 버전에만).

**남은 일**

- v0.8: UI-4 창 QA (사람 손) → 0.8.0 릴리스 준비. 트랙 A 다음 M6-T4 (v0.9).

## 2026-11-11 — v0.8 ST-06-2: 명령 팔레트 · 단축키 표 · 명령 표의 단축키 실행 · 테마 셋 (ADR-0122)

**무엇을**

- editor/ui/CommandPalette: 팔레트 (Ctrl+Shift+P — 찾기 · ↑ ↓ · Enter · Esc · 포커스 잃으면 닫기 · 끈 명령 흐림 · 줄마다 키),
  단축키 표 (키 · 이름 · id · 충돌), shortcutChord ("Ctrl+Shift+P" → ImGui 키 조합).
- CommandSpec.keyHint (보이기만 하는 키 — 행동 표가 듣는 Ctrl+S · Ctrl+Z · 1 ~ 5 · Space …), Application 이 명령 표의 shortcut 을
  ImGui::Shortcut (RouteGlobal) 로 실행 (글자 칸에 쓰는 중이면 쉰다) — 지금 Ctrl+N · O · B · Shift+P · F5 · Shift+F5.
- 셸 일을 명령으로 (world.* · edit.* · tool.* · view.* · studio.palette · studio.shortcuts): ShellActions 를 채워 다음 셸 단계에서
  툴바 · 메뉴와 같은 길 (applyShellActions).
- 테마 Dark · Light · HighContrast (StudioTheme — 같은 토큰, 고대비는 테두리 굵게), 보기 메뉴 · 명령 · studio.json "theme" (모르는 이름은 그 키만 무시).
- 문서: ADR-0122, 29 2 · 3 · 4장, 25 4장, 17 · 13 · MANUAL-QA, 등록부 ST-06-2 Done, 다음 줄.

**왜**

- v0.8 트랙 B — 명령 표의 단축키가 메뉴에 보이기만 하고 실행되지 않았고 (Ctrl+N · Ctrl+O · Ctrl+B), 명령을 찾을 곳이 메뉴뿐, 테마는 어두움 하나였다 (28 G10 고대비).

**검증**

- test_command_palette (단축키 글자 해석 · 거절, 세 테마 이름 왕복 · WCAG 대비 계산 — 본문 7 · 나머지 4.5 · 고대비 7, 적용 뒤 tokens()),
  test_layout_service (theme 키), test_studio_shell (명령 등록 · 충돌 없음 · keyHint, 명령으로 · Ctrl+Shift+P 키로 팔레트 열기 · 입력 칸 포커스 ·
  Esc 닫기, tool.* · view.theme-* 명령 → 툴 · 스타일 색, 단축키 표).
- 대비 수치는 계산값 (밝음 14.8 / 6.1 / 5.9 · 고대비 21 / 12.8 / 14.7 — 29 3장). 처음 밝음 강조로 어두움의 노랑을 쓰면 흰 바닥에서 1.8:1 이라 #8A5A00 으로.
- 팔레트가 매 프레임 포커스를 가져가면 다른 창을 누를 수 없어 — 연 프레임에만 포커스, 그 뒤 잃으면 닫는다.
- clang-tidy 바뀐 파일 경고 없음. 창 화면 (밝음 · 고대비의 읽힘 · 키) 은 MANUAL-QA [ ].
- 헤드리스 SandboxClient --safe-mode --run-command view.theme-high-contrast · tool.erase · studio.palette — "테마: high-contrast", 종료 0.
- Windows MSVC Debug 빌드 · 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED (CI 아님).

**남은 일**

- 사용자 키 다시 매기기 (명령 표 키 덮기) · 행동 표와 명령 표 합치기, 별칭 · 최근 쓴 차례, 편집기 글꼴 설정, keyHint 를 사용자 바인딩에서 읽기.

## 2026-11-10 — v0.8 NG-03: Player 모드 — --play · 파일 연결 인자 · 최근 게임 · 사람 말 오류 화면 (ADR-0121)

**무엇을**

- apps/client/player/PlayerLibrary (player.json 최근 게임 · recentGameOf — 패키지 index · describePlayError — 오류 코드마다 제목 · 할 일 · 자세히),
  PlayerScreens (최근 게임 화면 · 오류 화면 — Studio 위젯).
- 옵션 --play · --player · .sbpkg 경로 하나 (파일 연결), 같이 못 쓰는 옵션. main: 열지 못하면 사람 말 (헤드리스 2 · 창은 오류 화면),
  --play 로 들어가면 최근 게임에, Player 모드면 Studio 서비스 (홈 · 레이아웃 · 테스트 · 빌드) 를 넘기지 않는다.
- Application: Player 모드면 셸 · Studio 창 · 진단 창 끔, 월드 없으면 Player 화면 · 오류 화면 (열기 · 빼기 · 보고 묶음 · 다른 게임 · 끝내기),
  제목 "<게임> — Sandbox Player".
- 문서: ADR-0121, 25 12장, 15 · 13 · MANUAL-QA, 등록부 NG-03 Done, 다음 줄.

**왜**

- v0.8 트랙 B · ADR-0098 1 — 받는 사람에게도 Studio 셸 · 편집 창이 보였고, 열지 못하면 내부 문장 · 종료 코드 2 뿐이었다.

**검증**

- CTest player_mode (--play · 경로 하나 · player.json · studio.json 에 안 적음 · 잘린 파일 · 패키지 아님 · 없는 파일의 사람 말 · 같이 못 쓰는 옵션),
  test_player_mode 3 개 (최근 게임 · 사람 말 · 옵션 · 헤드리스 앱의 Player · 오류 화면).
- CMake 로는 NUL 을 담은 바이트를 쓰지 못해 잘린 파일이 머리부터 달라졌다 (손상이 아니라 ".sbpkg 아님") — 손상 · 판 분류는 단위 시험이 오류 코드로 본다.
- clang-tidy 바뀐 파일 경고 없음. 창 화면은 MANUAL-QA [ ].
- Windows MSVC Debug 빌드 · 전체 ctest 89 개 — 88 통과 · studio_gui_smoke SKIPPED (CI 아님).

**남은 일**

- OS 파일 연결 등록 (설치 프로그램 — PS-13-2), Esc 메뉴 · 설정 화면, 별도 실행 파일 (서명 배포 때).

## 2026-11-10 — v0.8 NG-07: Studio 시험 층 — 흐름 E2E · GUI smoke (CI 게이트) · QA 증거 양식 (ADR-0120)

**무엇을**

- CTest studio_flow_e2e (층 2): --new-project → sbx asset import → --run-command studio.build → 빈 캐시에서 --world <패키지> (InWorld).
- CTest studio_gui_smoke (층 3 · WIN32): --rhi-warp 1366×768 로 홈 · 워크스페이스 (studio.json developerPanels — 모든 창), 종료 0 · [error] 없음 ·
  렌더러 · 배치 저장 (목록 · 인스펙터 · 콘솔 · 통계). CI=true 또는 SBX_GUI_TESTS=1 일 때만 창을 띄우고, 아니면 · 창 · 디바이스가 없으면
  SKIP_REGULAR_EXPRESSION 으로 SKIPPED.
- qa/QA-EVIDENCE (층 4 양식 · 첫 기록 — UI-1 1366×768), 28 3.1 에 기준 G1 ~ G9 마다 증거 층 표, ADR-0120, 13, 등록부 NG-07 Done.

**왜**

- v0.8 트랙 B · 28 3.1 — 흐름 한 줄 시험 · GUI smoke · 실기 기록 양식이 없었다. 개발자 PC 의 기본 ctest 가 창을 띄우지 않게 (이번 세션에서
  사용자의 전체 화면 창 위로 띄울 뻔했다).

**검증**

- 로컬: studio_flow_e2e 통과 (7 초), studio_gui_smoke SKIPPED (CI · SBX_GUI_TESTS 아님 — 이 PC 에서 창을 띄우지 않았다). 실제 창 길은 GitHub
  Windows 러너 (CI=true · WARP) 에서 본다 — 이 커밋의 CI 결과를 아래 줄에.
- Windows MSVC Debug 빌드 · 전체 ctest 88 개 — 87 통과 · studio_gui_smoke SKIPPED (이 PC 는 CI 가 아니다).

**남은 일**

- Linux (xvfb · lavapipe) GUI smoke, Studio 화면 골든, 외부 사용성 시험 (ST-06-12).

## 2026-11-10 — v0.8 M5-T3: 기록 --record · 보고 묶음에 리플레이 · 재생의 게임 결속 (ADR-0119)

**무엇을**

- network: ServerHostDesc.recordName — start 가 첫 틱 전에 기록을 연다 (RecordStart 를 beginRecording 으로 나눠 같은 길). 재생 (Play) 은 시작
  세이브의 gameId 가 다르면 "다른 게임 '…' 의 리플레이" 로 거절 (Load 와 같은 규칙). LocalServerHost · NetworkSession 이 recordName 을 넘긴다.
- 앱: SandboxServer --record · SandboxClient --record (--world) · --report-on-exit (끝낼 때 — 로컬 서버가 기록을 쓴 뒤 — 묶음에 로그 + replay/).
- foundation diag::copyIntoReport, core readReportBundle 이 폴더를 읽고 formatReportBundle 이 "폴더 replay/ — 리플레이 기록 · 다시 보기 · 거르지 않았다".
- 문서: ADR-0119, 20 4장 · 7.1, 15 · 13, 등록부 M5-T3 Done, 다음 줄.

**왜**

- v0.8 트랙 B · 20 M5-T3 ("버그 보고에 리플레이가 붙는다", 자동 플레이 기록 → 재생 같은 해시), ADR-0116 이 미룬 결속.

**검증**

- CTest replay_record (rabbit_guard 복사본 — 서버 자동 플레이 기록 3692 call → 재생 해시 124 개 일치, 클라이언트 자동 플레이 기록 + 묶음 →
  sbx report 가 알림 → 묶음의 기록 재생 일치, 다른 게임 거절, 있는 이름은 서버가 시작하지 않음), test_world_ops (recordName — mode 1 · 쓰기 ·
  startTick 0), test_diagnostics (묶음의 폴더), unit_network · unit_project 165 케이스.
- 처음 시험: 기록 시작 tick 이 0 이 아니라 1 (프로젝트 시작 월드가 tick 1) — 시험이 tick 을 고정하지 않게. recordName 의 mode 가 통계에 안 보여
  start 에서 publishStatus. sbx report 의 "다시 보기" 가 묶음 폴더를 그대로 가리켰는데 프로젝트 기록은 프로젝트 worlds/ 에서만 콘텐츠가 맞는다 —
  안내를 고쳤다.
- clang-tidy 바뀐 파일 경고 없음.
- Windows MSVC Debug 빌드 · 전체 ctest 86/86 통과.

**남은 일**

- 충돌한 판의 기록 (흘려 쓰기), Studio 메뉴의 "보고 묶음 만들기", 리플레이 거르기.

## 2026-11-10 — v0.8 UI-4 (자동 흐름 부분): 흐름 A ~ E 를 시험에 잇기 · 창 QA 목록

**무엇을** 29 7장 — 사용자 요청의 흐름 다섯 (새 프로젝트 · 편집 저장 다시 열기 · 테스트 플레이 · 빌드 · 크래시 복구) 마다 화면 길 · 같은 길을 지나는
자동 시험 · 남은 창 QA 줄. 등록부 UI-4 = Review (자동 흐름 ✅ · 창 QA 남음), 다음 줄 (roadmap · 18 · 23).

**왜** 헤드리스 통과만으로 화면을 검증했다고 하지 않기 위해 — 무엇이 자동이고 무엇이 손인지 한 표로.

**검증** 표의 시험은 모두 이번 전체 ctest (85/85) 에 있다. 창 QA: 주 모니터에 다른 전체 화면 창 (게임) 이 떠 있어 이번에는 창을 띄우지 않았다.

**남은 일** 창 QA (1920×1080 · 배율 125/150/200 % · 홈 · 콘솔 · 메뉴 클릭 · 다시 열기) — 끝나면 UI-4 Done.

## 2026-11-10 — v0.8 UI-3: 편집기 통합 — 콘솔 · 목록 문맥 메뉴 · 툴바만의 툴 · Studio 창 제목

**무엇을**

- editor/ui/ConsolePanel "콘솔" (아래 도크 — 로그의 최근 줄, 수준 · 글자 거르기 · 지우기 · 복사 · 따라가기, log::recentTotal 이 바뀔 때만 다시 가져온다).
  foundation log::recentTotal (남긴 줄의 누계).
- Editor::deleteSelection (Delete 키와 같은 길 — 목록 문맥 메뉴가 부른다). 목록: 오른쪽 클릭 (이것만 선택 · 카메라 맞추기 · 지우기) · 선택 수.
- 편집 창: 툴 라디오를 뺐다 (툴바 · 1 ~ 5 가 한 곳) — 지금 툴과 그 설정만.
- 창 제목: AppConfig.studioTitle (main 이 켠다 — --console 이면 끔) 이면 "<프로젝트> [모드] — Sandbox Studio", 개발자 창이면 진단 줄.
- 문서: 29 UI-3 ✅, 17 · 13 · 15 · MANUAL-QA, 등록부 UI-3 Done.

**왜**

- 사용자 요청 (Studio UI 재설계 6장 · 29 1.2 P4 · P8) — 툴이 창 안 라디오, 결과가 터미널에만, 창 제목이 진단 줄.

**검증**

- test_console_panel (수준 · 보일 줄 · 지우기 · 누계), test_editor (deleteSelection · 권한 · 선택 없음), test_studio_shell (콘솔 도킹 · Studio 제목 ·
  개발자 창이면 진단 줄), unit_editor · unit_client 146 케이스. 기존 제목 시험 (test_application · test_editor_session) 은 studioTitle 이 꺼진
  기본값이라 그대로.
- UI-2 를 따로 커밋하려고 섞인 파일 다섯 (Application · main · CMakeLists 둘) 에서 UI-3 줄을 잠깐 빼고 빌드한 뒤 되돌렸다.
- clang-tidy 바뀐 파일 경고 없음. 창 확인은 MANUAL-QA [ ].
- Windows MSVC Debug 빌드 · 전체 ctest 85/85 통과.

**남은 일**

- 인스펙터의 컴포넌트 묶음 · 잘못된 입력 표시 (지금 리플렉션 위젯 그대로), 계층 (부모-자식) 은 모델에 없음 (25 7장), UI-4 검증.

## 2026-11-10 — v0.8 UI-2: Studio 홈 — 창 전체 · 카드 · 검색 · 단계형 새 프로젝트 · 예제 · 복구 표시

**무엇을**

- apps/client/studio/StudioHome 다시 짬: 창 전체 (위 막대 — 파일 · 보기 · 도움말 · 엔진 판, 사이드바 — 프로젝트 · 새 프로젝트 · 예제), 프로젝트 페이지
  (검색 · 프로젝트 열기 창 · 새 프로젝트 · 복구 알림 · 카드 — 이니셜 타일 · 이름 · gameId · 판 · 최근 연 때 · 경로 · 복구 가능 · 폴더 없음 · ⋯ 메뉴
  · 바탕 클릭 = 열기), 새 프로젝트 세 단계 (템플릿 카드 → 이름 · gameId — 바로 검사 · 이름으로 채우기 → 위치 — 비어 있지 않은 폴더 경고 ·
  만들고 열기), 예제 (복사해서 시작 — 위치 창). 복구 창은 문서 글이 "아직 화면 복구 없음" 이라고 적는다 (되살리는 것처럼 보이지 않게).
- 서비스: ProjectService — 최근 목록의 version · openedAt (studio.json · 매니페스트에서 지금 판), examples (samples/ 의 프로젝트),
  copyExample (.sandbox · build 빼고 복사 · 연다). AutosaveService::peek (들어가지 않고 복구본을 본다). core project::isValidGameId 를 밖으로.
- 앱: 홈 보기 (ProjectService · AutosaveService · 판 · 간격), 예제 복사 → 들어가기, 끝내기, 간격. 홈에서 진단 창을 그리지 않는다 (UI-1 에서
  월드 밖이면 그리던 것 — 홈 위에 겹쳤다). main: samples 폴더 (dataDir — SBX_DEFAULT_SAMPLES_DIR).
- 문서: 29 UI-2 ✅, 25 상태 표, 17 · 13 · 15 · MANUAL-QA, 등록부 UI-2 Done.

**왜**

- 사용자 요청 (Studio UI 재설계 4장 홈) — 폼 한 창이던 홈 (29 1.2 P5).

**검증**

- test_studio_home_data 4 개 · test_studio_shell 의 홈 2 개 (헤드리스 앱 — 창 전체 · 진단 창 없음), studio_new_project (CLI --new-project 가
  같은 명령 · 같은 폼 — gameId 꼴 검사가 만들기 조건에 들어가도 그대로), unit_client · unit_editor 139 케이스.
- 처음 복구 엿보기 시험은 onWorldSaved 없이 세이브를 흉내 내 finishClean 이 clean 을 적지 않았다 — 앱의 길 (markRequested · onWorldSaved) 로.
- 창 확인: 이번에는 다른 전체 화면 창 (권한 밖) 이 화면을 덮어 캡처하지 못했다 — MANUAL-QA [ ]. 실행 · 끝내기는 로그로 (MainMenu → Shutdown).
- clang-tidy 바뀐 파일 경고 없음.
- Windows MSVC Debug 빌드 · 전체 ctest 85/85 통과.

**남은 일**

- OS 폴더 고르기 창 · 프로젝트 미리보기 그림 · 튜토리얼 · 패키지 페이지 (기능이 없어 메뉴에 넣지 않았다) · 영어 UI.

## 2026-11-10 — v0.8 UI-0 · UI-1: Studio UI 설계 · 셸 (메뉴 · 툴바 · 도크 공간 · 프리셋 · 디자인 토큰, ADR-0118)

**무엇을**

- UI-0 (3d00555 · 0c28e82): 29-STUDIO-UI — 실제 UI 감사 (창 18 개 · 문제 P1 ~ P8), Roblox · Unity · Godot · Unreal 공식 문서 비교, 디자인
  시스템 · 정보 구조 · 배치 프리셋 · 단계. check_docs 가 UI-n 태스크 ID 를 안다 (3d00555 만으로는 docs_consistency 4 건 — 다음 커밋이 고쳤다).
- editor/ui/StudioTheme (색 토큰 · 간격 4 단위 · 밀도 → ImGuiStyle), StudioWidgets (페이지 제목 · 묶음 머리 · 주/보조 단추 · 툴바 토글 · 배지 ·
  상태 글 · 빈 상태 · 카드 · 이니셜 타일).
- apps/client/studio/StudioShell: 메뉴 막대 (파일 · 편집 · 보기 · 프로젝트 · 도움말) · 툴바 (툴 다섯 · 되돌리기 · 플레이/멈춤 · 일시정지 · 한 틱 ·
  저장 · 빌드 · 서버+N · 모드 배지) · 상태 막대 · 도크 공간 (가운데 통과 · 그 위 도킹 금지) · 모드 띠 (플레이 · 재생 중 노란 테두리) · 프리셋
  scene · scripting · play (DockBuilder — 저장된 배치가 없을 때만).
- Application: 셸을 다른 창보다 먼저, 고른 일은 기존 길 (Editor · PanelActions · WorldOp TestPlay/TestStop/Save · 명령 표 · LayoutService),
  개발자 창 (시뮬레이션 · 통계 · 네트워크 · 스크립트 프로파일 · 접속자 · 키 · 레이아웃) 은 보기 › 개발자 창 일 때만, 보기의 창 켜기. studio.json
  developerPanels · density (StudioSettings), 테마는 시작 · 간격을 바꿀 때.

**왜**

- 사용자 요청 (Studio UI 전면 재설계) — 셸 없이 떠 있던 창 · 제작/진단 섞임 · 월드 그림이 중심이 아님 (29 1.2).

**검증**

- test_studio_shell (이름 · 프리셋 · 토큰, 헤드리스 앱: scene 프리셋 도킹 · 가운데 빈 노드 · 개발자 창 숨김/보임 · 창 끄기 · play ↔ scene · F1),
  studio_layout · studio_build · studio_recovery · studio_new_project (저장된 ini 가 있으면 프리셋을 만들지 않아 배치 왕복 그대로).
- 창 (Windows · D3D12 · 1366×768): 셸이 그려지고 월드에서 고른 35 개가 목록 · 인스펙터와 같다, 끝내면 default.ini 에 도킹 11 창. 머리 · 고른
  줄의 옅은 노랑이 갈색으로 보여 중립 회색으로 바꿨다. 두 번째 실행은 Xbox Game Bar 가 화면을 덮어 캡처하지 못했다 — 1920×1080 · 배율 · 다시
  열기 · 메뉴 클릭은 MANUAL-QA [ ].
- ImGui 1.92.9 의 AddRect 는 thickness · flags 차례가 바뀌어 (옛 차례는 delete) 컴파일에서 고쳤다. clang-tidy 바뀐 파일 경고 없음.
- Windows MSVC Debug 빌드 · 전체 ctest 85/85 통과.

**남은 일**

- UI-2 홈 · UI-3 편집기 통합 (편집 창의 툴 라디오 → 툴바만, 목록 문맥 메뉴, 인스펙터 머리, 콘솔 창, 창 제목 — 아직 진단 줄) · UI-4 검증.

## 2026-11-10 — 버그: --net-sim 파서가 macOS 에서 컴파일되지 않음 (부동소수 from_chars)

**무엇을** network/transport parseSimulatedLink 가 숫자를 std::strtod 로 읽는다 (ClientOptions 의 --game-ui-scale 과 같은 길).

**왜** CI b8cc6e5 의 macos 가 "call to deleted function 'from_chars'" — Apple libc++ 에는 부동소수 from_chars 가 없다 (bb7b9e1 ST-06-9 에서
들어왔다. Windows · Linux 표준 라이브러리에는 있어 로컬 · 다른 CI 작업은 통과).

**검증** unit_network 74 케이스 (test_transport 의 --net-sim 글 — 틀린 글 · 범위 · nan 은 범위 검사에서 거절). macOS 는 CI 로 본다.

**남은 일** 없음.

## 2026-11-10 — v0.8 M5-T2: 리플레이 탐색 · 타임라인 — WorldOp Seek (프로토콜 17, ADR-0117)

**무엇을**

- network: WorldOpKind::Seek (10) · WorldOpRequest.target varint — 프로토콜 17. ServerHost::seekReplay — 재생 중인 리플레이의 call 로: 뒤면
  시작 세이브를 다시 열어 새 플레이어로 월드를 바꾸고 (WorldChanged Replay · Playback 은 들고 있다가 되돌린다 — replaceWorld 가 재생을
  지우므로), 앞이면 그대로. simStep 이 Sim 단계마다 20 ms 예산으로 빠르게 돌리고 (해시 비교 그대로) 닿으면 멈춘 채 보낸 사람에게
  WorldOpResult{Seek, "call N · tick T (ms)"}. ClientSession::requestWorldOp(op, name, target).
- 앱: WorldOp::Seek, IWorldSession::worldOp(op, name, target), "월드" 창의 재생 타임라인 (끌어 놓으면 탐색), --replay-seek <call> (끝 앞 →
  그 call → 끝 — 시험 · 측정).
- 문서: ADR-0117, 08 (프로토콜 17 · 표), 22 버전 표, 20 4장, 14 7.18 (측정), 15 · 13 · MANUAL-QA, 등록부 M5-T2 Done, 다음 줄.

**왜**

- v0.8 트랙 B · 20 X3 (seek · 타임라인 — "뒤로 가기가 같은 자리"), 체크포인트 캐시는 측정 뒤 결정 (20 4장).

**검증**

- test_world_ops "seek" (재생 중 아님 거절 → 30 (해시) → 55 · 멈춤 → 뒤로 30 = 같은 tick · 같은 해시 · generation +1 → 0 → 다른 이름 ·
  editor 거절 → 끝 넘어 = 재생 끝 일치), test_messages (프로토콜 17 · target 왕복 · op 11 형식 오류), CTest client_replay 탐색 단계 (119 → 30 →
  120 → 120 call 해시 5개 일치 · --replay-seek 만 = 2).
- 처음 탐색 시험이 SIGSEGV — replaceWorld 가 m_playback 을 지워 참조가 매달렸다. Playback 을 들고 있다가 새 플레이어로 되돌리게 고쳤다.
- 측정 (14 7.18, Release): 1 분 기록 가운데로 뒤로 0.13 초, 10 분 기록 3.1 초 — 캐시 없이 두고 긴 기록 (M5-T3 뒤) 에 체크포인트 [계획].
- CI: d0ba793 의 linux-clang 이 "Install toolchain" (apt) 에서 3 시간 멈춰 취소 · 다시 돌렸다 (코드와 무관).
- clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 경고 없음. 창 타임라인은 MANUAL-QA [ ].
- Windows MSVC Debug 빌드 · 전체 ctest 85/85 통과.

**남은 일**

- 체크포인트 캐시 (긴 기록), 탐색 중 진행 표시, --record · 보고 묶음 (M5-T3).

## 2026-11-10 — v0.8 M5-T1: 리플레이 뷰어 — SandboxClient --replay (ADR-0116)

**무엇을**

- ClientOptions --replay <기록 폴더>: replay.sbxr 가 있어야 (없으면 2), 옵션 단계에서 월드로 — <프로젝트>/worlds/<이름> 이면 --world <프로젝트>,
  아니면 --world <폴더>/start, --saves <부모>, 재생 이름 = 폴더 이름 (세이브 이름 규칙). --world · --connect · --new-project · --script ·
  --saves 와 같이 쓰지 않는다.
- IWorldSession::takeWorldOpOutcomes (NetworkSession 이 받은 WorldOpResult 를 모은다), Application replayFrame — 들어가면 WorldOp Play 한 번,
  Play 결과의 차례로 시작 · 끝을 가른다, 헤드리스면 "리플레이 끝: …" / "리플레이 실패: …" 를 쓰고 끝 (같으면 0, 아니면 1). 결과는 늘 꺼내
  쌓이지 않는다.
- 문서: ADR-0116, 20 4장, 15 · 13 · MANUAL-QA, 등록부 M5-T1 Done, 다음 줄.

**왜**

- v0.8 트랙 B · 20 X3 — 기록 폴더 하나로 다시 보는 실행 경로가 없었다 (서버 WorldOp · sim_check 만).

**검증**

- unit_client "client options: --replay …" (월드 · 세이브 폴더 · 이름, 끝 구분자, 같이 못 쓰는 옵션, NotFound, 이름 규칙, --net-sim ·
  --test-*), CTest client_replay (sbx_sim_check --replay-roundtrip 120 틱 → --replay "리플레이 끝: rec1 — 재생 끝 — 120 call, 해시 5개 일치" ·
  0 → 해시 레코드를 바꾼 기록 "기록과 다르다: call 29 tick 30" · 1 → 기록 아님 2 → 프로젝트 worlds/ 에 넣은 시나리오 기록 "다른 콘텐츠로
  기록한 리플레이" · 1).
- 처음 CTest 의 해시 바꾸기는 키 차례를 잘못 알아 (JSON 은 키 이름 순 — call · hash · k · tick) 아무것도 바꾸지 않았다 — 바뀌지 않으면
  시험이 멈추게 했다.
- clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 경고 없음. 성능: 재생은 서버의 기존 길 — 측정하지 않았다. 창 뷰어는 MANUAL-QA [ ].
- Windows MSVC Debug 빌드 · 전체 ctest 85/85 통과.

**남은 일**

- seek · 타임라인 (M5-T2), --record · 보고 묶음 · 기록 폴더의 패키지 digest (M5-T3).

## 2026-11-10 — 버그: 폴더 rename 이 Windows 에서 가끔 "Access is denied" (createProject · 패키지 풀기 · 원자적 쓰기)

**무엇을**

- foundation/io renameRetrying: rename 이 permission_denied (Windows ERROR_ACCESS_DENIED — 공유 위반 포함) 면 100 ms 씩 20 번까지 다시,
  다른 오류는 바로. writeFileAtomic · replaceDirectory · createProject (staging → 프로젝트) · 패키지 풀기 (GamePackage · PackSource) ·
  Install 이 쓴다.

**왜**

- 전체 ctest 에서 unit_client 의 앱 시험 (NG-06 (4) · (3b)) 이 두 번 createProject 의 "프로젝트 폴더를 넣을 수 없습니다: Access is denied" 로
  떨어졌다 (다시 돌리면 통과). 방금 쓰고 검사한 파일을 백신 · 색인기가 잠깐 열면 폴더 rename 이 거절된다 — 사용자 기기에서도 같은 일이
  sbx new · Studio 새 프로젝트 · 패키지 풀기에 생긴다.

**검증**

- test_file_io (폴더 안 파일을 열어 둔 채 rename → 300 ms 뒤 닫힘 → 성공 · 없는 원본은 1 초 안에 오류). Windows MSVC Debug 전체 ctest
  84/84 통과.
- 빌드 폴더의 CMakeCache 가 이 작업 중 바깥 (13:37 — 이 세션의 명령이 아니다) 에서 Ninja 없이 다시 구성돼 CMAKE_MAKE_PROGRAM-NOTFOUND 가
  됐다 — 프리셋으로 다시 구성했다 (저장소 변경 없음).

**남은 일**

- 없음 (다른 rename — 깨진 설정 옮기기 등 — 은 실패해도 경고로 끝나 그대로 둔다).

## 2026-11-10 — v0.8 ST-06-9: Studio 테스트 세션 — 서버 + N 클라이언트 · 지연 · 손실 흉내 (ADR-0115)

**무엇을**

- platform/process: spawnProcess · ChildProcess (기다리지 않음 · 출력은 로그 파일 · poll · terminate · waitFor · 소멸이 끝냄 — Windows 는
  Job 객체 KILL_ON_JOB_CLOSE 로 Studio 가 충돌해도 자식이 남지 않음, POSIX 는 SIGTERM · 소멸 SIGKILL).
- network: parseSimulatedLink ("latency=…,jitter=…,loss=…,kbps=…") · describeSimulatedLink · wrapSimulated (안쪽을 갖는 SimulatedTransport).
  SimulatedTransport::drain 이 늦춘 패킷 (끊기 포함) 을 기한 안에서 내보낸다 — 전에는 한 번만 pump 해서 지연이 있으면 상대가 "응답 없음" 으로
  봤다. 서버 · 클라이언트 (--connect) --net-sim.
- editor/services/TestService (프로세스 모름 — IProcessLauncher 주입): planTestSession (서버 먼저 · --bind 127.0.0.1 · 클라이언트 1 ~ 4 ·
  흉내 양쪽 · 자동 시험 = 헤드리스 F 프레임 + 서버 --ticks F/2+300 --exit), start (두 번 거절 · 못 띄우면 띄운 것을 끝냄) · poll · stopAll ·
  succeeded. editor/ui/TestPanel "테스트" 창. apps/client/studio/ProcessLauncher (spawnProcess). Application: 명령 studio.test-start ·
  studio.test-stop, 프레임마다 poll · 로그, --quit-after-commands 가 세션 끝을 기다림 (실패면 1), Shutdown 이 남은 세션을 끝냄. 옵션
  --test-clients · --test-net-sim · --test-port · --test-headless-frames.
- 문서: ADR-0115, 08 2장 · 15 · 17 · 13 · 25 3장 · 상태 표 · 28 G6 · MANUAL-QA, 등록부 ST-06-9 Done, 다음 줄.

**왜**

- v0.8 트랙 B · 28 G6 (멀티 = 서버 + 2 클라이언트 단추) · 감사 GM-23 · GM-24 — 멀티 시험은 손으로 프로세스를 띄워야 했고, 지연 흉내는 시험만
  썼다.

**검증**

- test_test_service 3 개 (계획 · 상태 · 진짜 프로세스 — 서버를 띄워 끝내고 · 스스로 끝나고 · 로그 · 없는 실행 파일), test_transport 1 개
  (drain · 멈춘 시계 · 글 · 감싼 전송), CTest studio_test_session (Studio 헤드리스가 서버 + 2 헤드리스 클라이언트, 흉내 40 ms · 2 % → 서버
  "들어옴: player-1 · player-2" · 클라이언트 InWorld · 양쪽 흉내 로그 · "나감 — 상대가 끊음" · 모두 종료 코드 0 — 15.8 초).
- 처음 실행에서 클라이언트가 "응답 없음" 으로 나갔다 — 흉내가 끊기를 지연 큐에 두었는데 drain 이 한 번만 pump 했다. drain 을 고치고 CTest 에
  "상대가 끊음" 을 넣었다.
- POSIX 의 terminate 는 SIGTERM — 서버는 신호를 받아 깨끗이 멈춰 종료 코드 0 일 수 있다 (시험이 Windows 만 0 이 아님을 본다).
- clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 새 경고 없음 (Windows.h 대소문자 · onInterrupt 프로토타입은 전부터). 성능: 틱 ·
  프레임 경로 밖 (poll 은 프로세스 몇 개의 상태 묻기) — 측정하지 않았다. 창 클라이언트는 MANUAL-QA [ ].
- Windows MSVC Debug 빌드 · 전체 ctest 83/84 — unit_client 하나가 다른 시험 (NG-06 (3b)) 의 createProject 폴더 바꾸기에서 "Access is
  denied" (M6-T7 때와 같은 것 — 이번 변경과 무관, 다음 커밋이 고친다). unit_client · unit_editor 를 두 번 다시 돌려 통과.

**남은 일**

- 편집 중인 (저장하지 않은) 월드로 시작 (ADR-0113 의 로컬 세이브 길), 세션 중 흉내 바꾸기, POSIX 부모 죽음 신호, 원격 기기 클라이언트.

## 2026-11-10 — v0.8 M6-T6: Studio 레이아웃 저장 · Studio 설정 (ADR-0114)

**무엇을**

- editor/services/StudioSettings: studio.json = 서비스마다 자기 키 (recentProjects · layout · autosaveSeconds) — 쓰기는 읽고 · 한 키 바꾸고 ·
  원자적으로 (다른 키 · 모르는 키 그대로), 깨진 파일 (객체 아님) → studio.json.broken, 틀린 키 하나는 그 키만 무시, 더 새 schemaVersion 은
  쓰지 않음. ProjectService 가 이것으로 쓴다 (전에는 통째로 써서 다른 키를 지웠다 · recentProjects 가 없으면 깨진 파일로 봤다 — ADR-0111 일부
  Superseded).
- editor/services/LayoutService: studio/layouts/<이름>.ini (이름 [a-z0-9_-] 1 ~ 32, default = 기본), select · save (같은 텍스트면 안 씀) ·
  saveAs · names, 깨진 ini (1 MiB · UTF-8 · NUL · 줄 모양) → <이름>.ini.broken + 기본 배치, 안전 모드 (폴더 없음) 는 파일 없음.
- 앱: ImGuiLayer applyLayout (ClearIniSettings → 이미 만든 창도 FirstUseEver 를 다시 → 적용) · layoutText · layoutChanged. Application — 시작에
  지금 레이아웃, ImGui 가 바뀌었다고 하면 저장, 끝낼 때 저장 (아직 적용 안 한 배치가 있으면 그것), 고르기 · 기본 배치로는 프레임 밖, "레이아웃"
  창 (editor/ui/LayoutPanel), 명령 studio.save-layout · studio.reset-layout, --layout <이름>. 패널 열두 개의 NoSavedSettings 를 뗐다.
  main: studio.json 을 서비스보다 먼저 읽고 (깨짐 알림 한 번), autosaveSeconds 를 자동 저장 기본 주기로.
- 문서: ADR-0114 (ADR-0111 일부 Superseded), 25 4장 · 상태 표 · 현행 표, 28 3장, 17 · 15 · 13 · MANUAL-QA, 등록부 M6-T6 Done, 다음 줄.

**왜**

- v0.8 트랙 B 의 다섯째 태스크 · 감사 R6 · GM-08 — 다시 열 때마다 창이 처음 자리였다 (IniFilename 없음 · 패널 대부분 NoSavedSettings).

**검증**

- test_layout_service 4 개 (설정 키 · 깨짐 · 틀린 키 · 새 판, 최근 목록 ↔ 레이아웃이 서로 지우지 않음, 이름 · ini 모양, 저장 · 고르기 · 기억 ·
  깨진 · 큰 ini · 안전 모드) · CTest studio_layout (qa.ini 의 편집 창 Pos=123,45 → 헤드리스 --layout qa → studio.save-layout 뒤 같은 자리 +
  실제 창 "빌드" → 기억 → 기본 배치로 (곧바로 끝내도 남음) → 깨진 ini 옮김 → 틀린 이름 2 → 안전 모드는 설정 폴더에 쓰지 않음).
- 처음 CTest 는 최근 목록이 남는지를 --world 실행으로 보려 했는데 --world 는 최근에 넣지 않는다 (홈의 열기 · 만들기만) — 시험이 studio.json 에
  미리 최근 목록 · autosaveSeconds 를 넣고 그대로인지 본다.
- clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 모두 경고 없음. 성능: 레이아웃 저장은 ImGui 가 바뀌었다고 할 때만 (몇 초 모아서)
  텍스트 몇 KB — 측정하지 않았다 (틱 · 프레임 경로 밖). 창 화면은 MANUAL-QA [ ].
- Windows MSVC Debug 빌드 · 전체 ctest 83/83 통과.

**남은 일**

- 기본 레이아웃 셋 (장면 편집 · 스크립트 · 테스트 — DockBuilder, M6-T8 · ST-06-11 과), 레이아웃 지우기 · 이름 바꾸기, 테마 · 글꼴 키 (ST-06-2),
  떼어 낸 창 (ImGui 뷰포트).

## 2026-11-10 — v0.8 M6-T7: Studio 자동 저장 · 크래시 복구 (ADR-0113)

**무엇을**

- editor/services/AutosaveService: 복구본 = 설정 폴더 recovery/<프로젝트 경로 해시>/ (world/ 세이브 · documents/ · recovery.json {project,
  savedAt, clean, documents} — tick · 해시는 세이브의 world.json 이 정본), begin (앞 실행이 깨끗하지 않으면 복구 제안 · 아니면 앞 복구본을
  지우고 먼저 clean false), due (주기 · requestNow · 기다림 · 제안 중 멈춤), onWorldSaved, saveDocuments (합 4 MiB), finishClean, restore
  (worlds/recovered-<n> — 덮어쓰지 않음), discard (지우지 못하면 몇 번 다시 · clean 으로).
- network: ServerHost::requestLocalSave · takeLocalSaves — 같은 프로세스의 편집기만, Sim 틱 사이에 편집 월드 (테스트 플레이 중이면 맡긴 원본)
  를 persist::saveWorld. 프로토콜 그대로 (16).
- 앱: IWorldSession::requestRecoverySave · takeRecoverySaves (NetworkSession — 로컬 서버만), Application autosaveFrame (결과 · 제안 · 요청),
  플레이 시작 전 requestNow, Shutdown 에 finishClean, "복구" 창 (StudioHome 옆 — [복구] [버리기]), --autosave-seconds · --recover ·
  (시험용) --abort-after-autosaves (std::_Exit(3)). main: AutosaveService (안전 모드면 끔).
- 문서: ADR-0113, 14 7.17 (측정), 25 · 24 D3 · 28 · 17 · 15 · 13 · MANUAL-QA, 등록부 M6-T7 Done, 다음 줄.

**왜**

- v0.8 트랙 B 의 넷째 태스크 · 출시 기준 D3 — 충돌 · 강제 종료 때 편집한 작업을 잃지 않는다.

**검증**

- test_autosave_service 4 개 · CTest studio_recovery (충돌 → 제안 → recovered-1 · 같은 tick · 해시 → 깨끗한 뒤 제안 없음). 손 실행: 자동 저장
  로그 · recovery.json · 복구 뒤 서버 "불러오기 'recovered-n' … tick T".
- 처음 CTest 는 시간 초과로 죽이는 길이었다 — execute_process 가 돌아온 뒤에도 프로세스가 몇 초 더 살아 자동 저장을 이어 써서 (tick 308 →
  339 → 432) recovery.json 과 세이브가 어긋났다. 고친 것: (1) tick · 해시의 정본을 세이브의 world.json 으로 (진짜 충돌도 둘 사이에 올 수
  있다), (2) 충돌 흉내를 --abort-after-autosaves (std::_Exit) 로, (3) begin 이 먼저 clean false 를 적는다. 시험 하나도 고쳤다 (없는 폴더
  "A/." 가 다른 키 — 끝 구분자).
- 측정 (14 7.17): 50k 개체 저장 853 ~ 868 ms (Windows Release, 옛 sbx_bench 0.2.0 — 추정) — 자동 저장이 지금 그만큼 틱을 멈춘다 (Worker
  직렬화는 [계획]).
- clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 모두 경고 없음. 창 화면은 MANUAL-QA [ ].
- Windows MSVC Debug 빌드 · 전체 ctest 81/82 — unit_client 하나가 NG-06 (4) 게임패드 앱 시험의 임시 폴더 createProject 에서 "Access is
  denied" (이번 변경과 무관 — 백신 · 잠깐 잡음으로 본다). unit_client · unit_editor 를 두 번 다시 돌려 통과 (2/2 · 2/2).

**남은 일**

- Worker 직렬화 (틱 경계 스냅숏), 원격 서버 자동 저장, 문서 글 복구 화면 (DocumentService 를 쓰는 편집기와 — M6-T8), v0.8 의 남은 태스크.

## 2026-11-09 — v0.8 M6-T3: Studio 빌드 — BuildService · "빌드" 창 · --run-command (ADR-0112)

**무엇을**

- editor/services/BuildService: check (validateProject — 오류 · 경고 · 에셋 그룹), buildNow (검사 → 오류가 없으면 package::buildPackage — 보고:
  경로 · gameId · 버전 · 파일 수 · 바이트 · digest · 시간, 부르지 않는 에셋은 검사의 A8 하나로), start (일꾼 스레드 하나 — 돌고 있거나 보고를
  가져가지 않았으면 거절), poll (메인 — 한 번), 소멸은 일꾼을 기다림.
- editor/ui/BuildPanel: "빌드" 창 (프로젝트 · Export Profile · [검사] [빌드] · 보고). Application: 지금 프로젝트 (--world <프로젝트> · 홈에서
  들어간 것 — setProject · export/*.json), 명령 studio.check · studio.build, 프레임마다 poll · 보고 로그, --run-command · --quit-after-commands
  (들어간 첫 프레임 · 끝나면 끝내기 · 실패면 종료 코드 1). main: BuildService · cfg.projectDir.
- 문서: ADR-0112, 28 G8 ✅, 25 · 26 · 17 · 15 · 13 · MANUAL-QA, 등록부 M6-T3 Done.

**왜**

- v0.8 트랙 B 의 셋째 태스크 — G8 (CLI 없이 빌드 · 누락 검사).

**검증**

- test_build_service 3 개 · CTest studio_build (명령 → 패키지 · A8 경고 → 빈 캐시 sbx check → 누락 에셋은 열지 않음 — 종료 코드 2) ·
  studio_new_project · client_* (9 개 통과). 손 실행: --run-command studio.build 로그 (시작 · 끝 · 2.3 초 · A8).
- 고친 것: 시험의 팩 폴더 이름 (eco 가 아니라 ecosystem), 같은 경고가 두 번 (검사 A8 + 빌드 보고) — 빌드 보고의 것을 뺐다, 누락 에셋
  프로젝트는 열리지 않아 (openProject 오류 — 종료 코드 2) CTest 의 기대를 실제 동작으로 바꿨다 (열린 뒤의 [빌드] 거절은 단위 시험).
- clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 모두 경고 없음. 창 화면은 MANUAL-QA [ ].
- Windows MSVC Debug 빌드 · 전체 ctest 81 / 81 통과 (경고 0 줄 — studio_build 하나 더). 앞 실행 하나는 세션이 끝나며 죽었다 (0x40010004 — project_pack 의 sbx test 가 그 순간), 다시 돌려 통과.

**남은 일**

- 빌드 취소 · 진행 표시 · [폴더 열기] · 배포 묶음 단추, 다음 태스크 M6-T7 자동 저장 · 크래시 복구.

## 2026-11-09 — v0.8 M6-T1: Studio 홈 — 새 프로젝트 · 열기 · 최근 (ADR-0111)

**무엇을**

- editor/services/ProjectService: 템플릿 (빈 월드 + 등록된 시나리오), create (core::createProject + validateProject 요약), open (검사 — 오류면
  ValidationFailed, 최근 그대로), inspect, 최근 (studio.json — 맨 앞 · 같은 경로 하나 · 10 개 · missing · 깨지면 .broken + 경고 · 파일 없음 =
  저장 안 함), forget.
- apps/client/studio/StudioHome: 홈 화면 (새 프로젝트 폼 · 템플릿 · 열기 · 최근 열기 · 빼기 · 결과 줄). Application: 명령 studio.new-project ·
  studio.open-project (명령 표 — when = 홈 · 폼), 월드가 없는 MainMenu 에서 홈, enterProject (AppConfig.openWorld → m_ownedWorld → 기존
  MainMenu → Connecting → InWorld), --new-project 는 폼을 채워 같은 명령 (실패 = 종료 코드 1).
- main: 세션 만들기를 makeSession 하나로 (--world · --connect 와 홈이 같은 길 — 머티리얼은 처음 한 번), ProjectService (설정 폴더 studio.json —
  안전 모드면 저장 안 함), --new-project · --game-id · --template · --project-name (ClientOptions).
- 문서: ADR-0111, 28 G1 ✅ (명령 id 를 ADR-0108 꼴로 — studio.new-project), 25 · 17 · 15 · 13 · MANUAL-QA, 등록부 M6-T1 Done.

**왜**

- v0.8 트랙 B 의 둘째 태스크 — 알파의 첫 막힘 G1 (CLI 없이 만들고 연다). 로직 (createProject · validateProject · --world 세션) 은 있었다.

**검증**

- test_project_service 3 개 · CTest studio_new_project (헤드리스 --new-project → 만들었다 (검사 0 · 0) → InWorld → studio.json → sbx check 0 · 0,
  같은 폴더 · 모르는 템플릿 실패) · client_* 7 개 (홈이 있어도 그대로). 손 실행: --new-project 로그 · sbx check "오류 0, 경고 0".
- 처음 실행에서 명령 등록이 거절됐다 (studio.newProject — 내 명령 id 규칙은 소문자) — id 를 studio.new-project 로 고치고 28 을 맞췄다.
- clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 모두 경고 없음. 창 화면은 MANUAL-QA [ ].
- Windows MSVC Debug 빌드 · 전체 ctest 80 / 80 통과 (경고 0 줄 — studio_new_project 하나 더).

**남은 일**

- OS 폴더 대화 상자, 홈으로 돌아가기 (세션 닫기), 템플릿 셋 (M6-T2), 키 단축키 (Ctrl+N · Ctrl+O 는 표에만 — ST-06-2), 다음 태스크 M6-T3 빌드 화면.

## 2026-11-09 — v0.8 ST-06-1 (3): 에디터가 되돌리기 줄의 World 참여자 — 월드 · 문서 하나의 Ctrl+Z (ADR-0110, ST-06-1 끝)

**무엇을**

- UndoService: 참여자 대답 Done · Started · Refused, finish(종류, ok) (되돌리기 — 그 사이 다시 하기가 비워졌으면 버림 (epoch), 다시
  하기 — 시작 때 자리에 끼움, 실패 — 버림), pending, dropOldest, 진행 중인 것도 clear 가 잊는다. DocumentService 는 Done · Refused.
- Editor: private IUndoParticipant, attachUndo (옛 기록 옮겨 적기 · 뗄 때 · 부술 때 World 칸 지우기), 붙으면 undo · redo · canUndo ·
  이름표가 줄의 것, undoLast · redoLast = replay → Started, 되돌리기가 끝나면 finish, 기다리는 동안 settleTxns 미룸 (끝나면 다시),
  dropRedo 가 기다리는 되돌리기의 다시 하기를 무름, 상한 100 → dropOldest, 12D → 줄의 World 칸만. 호스트는 undo · redo 를 부르는 동안만.
- 앱: Application 이 UndoService 하나 (에디터보다 먼저 선언) 를 갖고 에디터를 붙인다 (undoLine()).
- 문서: 10 6.2 · 25 · 01 · 17 · 13, ADR-0110 (0108 3 · 0109 1 일부 Superseded), 등록부 ST-06-1 Done, 다음 줄 (M6-T1 · T3 · T7).

**왜**

- ST-06-1 의 마지막 조각 — 사용자에게 Ctrl+Z 는 하나 (25 3장). 월드 되돌리기는 결과를 기다리는 비동기라 줄에 진행 중 상태가 필요했다.

**검증**

- test_editor_undo_line 4 개 (차례 · 기다림 · 거절 · 기다리는 동안의 문서 편집 · 다시 하기 중 새 편집 · 12D · 붙이기 · 떼기 · 상한) +
  unit_editor 36 개 모두 (옛 test_undo — 붙지 않은 에디터 — 그대로). 시험 기대값 하나를 고쳤다 (월드 편집이 문서의 다시 하기도 지운다 —
  한 줄이므로). clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 모두 경고 없음.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄).

**남은 일**

- 진행 중 (결과가 오지 않음) 시간 초과, 콘텐츠 창의 [저장 (팩 파일)] · 스크립트 편집을 DocumentService 로 (같은 줄), 앱 단축키를 명령
  표로 (ST-06-2), 다음 태스크 M6-T1 Studio 홈.

## 2026-11-09 — v0.8 ST-06-1 (2): DocumentService · 하나의 되돌리기 줄 UndoService (ADR-0109)

**무엇을**

- editor/services/UndoService: 줄의 칸 {World · Document, 이름, tag}, 참여자 IUndoParticipant (undoLast · redoLast · dropRedo) 가 내용을,
  서비스가 차례를. record · undo · redo (참여자가 못 하면 줄 그대로) · clear(종류) · clear(종류, tag) · 상한 1000.
- editor/services/DocumentService (Document 참여자): open (같은 경로 = 같은 문서) · apply (바이트 범위 — 범위 밖 · UTF-8 가운데 거절) ·
  setText · dirty · save (확장자 검사 — .json 기본 · 바깥 변경 (디스크 SHA-256) · 없어진 파일이면 거절, force · io::writeFileAtomic) · reload ·
  close (고친 채면 force) · diskState · setValidator.
- 문서: 01 · 17 · 25 · 13 · ADR-0109.

**왜**

- ST-06-1 의 둘째 조각 — 파일 편집의 한 길 (ADR-0089 2) 과 하나의 Ctrl+Z (25 3장) 의 바탕. 월드 참여자 (Editor 의 Undo) 는 (3).

**검증**

- test_document_service 4 개 (편집 · 저장 · 되돌리기 줄 (두 문서 + 가짜 월드) · 상한). 시험 하나를 고쳤다 (Expected 끼리 == — Error 에
  == 가 없어 값으로). clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 모두 경고 없음.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄).

**남은 일**

- ST-06-1 (3): Editor 의 월드 Undo 를 World 참여자로 (앱의 Ctrl+Z · Ctrl+Y 를 UndoService 로), ICommandSink 를 render 없는 헤더로 — 그다음
  콘텐츠 창의 [저장 (팩 파일)] 을 DocumentService 로.

## 2026-11-09 — tests: net_server_probe 스모크가 쓰인 포트면 다른 포트로 다시 (45e6ac5 CI linux-clang 고침)

**무엇을**

- tests/net/net_smoke.cmake: 서버 stderr 가 "UDP 포트를 열지 못했습니다" 면 PORT + 101 · + 202 로 두 번 더 (net_server_probe_smoke 47791 ·
  net_server_probe_project 47792 — 다른 시험이 쓰지 않는 포트).

**왜**

- 45e6ac5 (scroll — UI 만) 의 CI linux-clang RelWithDebInfo 에서 net_server_probe_smoke 하나가 실패 (서버가 47791 을 열지 못함). 고정
  포트가 Linux 의 임시 포트 범위 (32768 ~ 60999) 안이라 바쁜 CI 기계의 다른 연결이 먼저 잡을 수 있다 (같은 잡의 Debug 단계는 통과, 다른
  네 잡 통과). 전에도 같은 충돌이 한 번 있었다 (M2-T5 기록).

**검증**

- ctest -R net_server_probe 2 / 2. 47791 을 다른 SandboxServer 가 잡은 채로 net_server_probe_smoke — "포트 47791 가 쓰이고 있다 — 다른
  포트로 다시" 뒤 47892 로 접속 · 통과.

**남은 일**

- 없음 (포트를 OS 가 고르게 하려면 서버가 고른 포트를 알려야 한다 — 필요해지면).

## 2026-11-09 — v0.8 ST-06-1 (1): Editor Services 타깃 · include 규칙 · 명령 표 (ADR-0108)

**무엇을**

- editor/services/ — 새 정적 타깃 SandboxEditorServices (Core 만, 이름공간 sbx::editor::services). SandboxEditor 가 PUBLIC 으로 링크.
  루트 링크 경계: Network · Platform · Render · SandboxEditor · sbx_imgui 금지.
- tools/check_includes.py: 하위 경로 방향 규칙 SUBPATH_ALLOWED (editor/services/ → foundation · script · core · editor/services),
  editor/services/ 아래 금지 헤더 모두. 자체 시험 픽스처 (나쁜 서비스 1 · 허용 서비스 · 허용 툴) — 12 → 15 건.
- CommandService: 명령 {id · 제목 · 단축키 · context · when · run}, normalizeShortcut (수정자 차례 · 별칭 · F 키 · 이름 키), 등록 거절,
  run · runShortcut (그 곳 먼저 · global), search (제목 앞 → 안 → id), conflicts (겹치는 곳의 같은 단축키).
- 문서: 01 (타깃 표 · 검사 표) · AGENTS.md 경계 규칙 · 17 · 25 · 13 · ADR-0108.

**왜**

- v0.8 의 첫 태스크 ST-06-1 (Editor Services 층 · Command · Undo 통합 · check_includes 규칙). 이번은 층 · 규칙 · 명령 표 — 문서 서비스 ·
  Undo 통합은 (2) · (3).

**검증**

- test_command_service 3 개 · arch_include_lint_selftest 15 · arch_include_lint (실제 트리 0 건). clang-tidy (-Wall -Wextra -Wpedantic
  -Wshadow) 바뀐 파일 모두 경고 없음.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄).

**남은 일**

- ST-06-1 (2) DocumentService (열기 · 고침 · 원자적 저장 · 바깥 변경 감지) · UndoService (문서), (3) 월드 편집 Undo (Editor) 를 같은 기록 줄로 ·
  ICommandSink 를 render 없는 헤더로. 앱의 단축키를 명령 표로 (ST-06-2).

## 2026-11-09 — v0.7 종료: 0.7.0 게임 UI Runtime · 다국어 — 기준 판정 · 릴리스 노트 · 제품 버전 0.7.0

**무엇을**

- docs/releases/v0.7.0.md: 들어간 것 (M3-T1 ~ T6 · M4-T1 ~ T4 · NG-06 (1) ~ (4)), 호환 번호 (프로토콜 16 · .sbc 10 · kSimVersion 4 ·
  세이브 · 패키지 · 잠금 · 리플레이 그대로, Host API 1 의 지문만 0x1dfa888c39154dde → 0xcfce033639142a66 — 더하기만), release-gates v0.7
  행 판정 (항목마다 시험 이름), 계획 대비, 알려진 문제 (창 눈 확인 · IME 창 자리 · 게임패드는 Windows 만), 데모 · 재현.
- CMake project VERSION 0.7.0, README · docs/README · 18 · 23 · roadmap 의 지금 · 다음 줄 (다음 = v0.8 ST-06-1, 트랙 A M6-T4), versioning ·
  버전 매트릭스의 제품 버전.

**왜**

- v0.7 의 태스크 (releases.md v0.7 줄) 가 모두 Done — 버전이 끝날 때 제품 버전을 올린다 (18 4장).

**검증**

- 골든 · 콘텐츠 그대로 (`git diff 8dfab57 -- tests/golden content` 비어 있음) — 제품 버전만 바뀌었다. 기준 판정의 시험은 노트 4장.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). sbx --version = 0.7.0.

**남은 일**

- MANUAL-QA 의 v0.7 창 눈 확인 [ ] 줄, v0.8 ST-06-1 Editor Services.

## 2026-11-09 — v0.7 NG-06 (4): 게임패드 — Windows XInput 소스 · 게임 UI 탐색 (ADR-0107, NG-06 끝)

**무엇을**

- platform: GamepadState.pressed · wasPressed, NullGamepadSource · createGamepadSource (common/GamepadSource.cpp — Windows 밖은 없음),
  windows/XInputMap (순수 표 — 버튼 비트 · 스틱 죽은 영역 · 트리거, 모든 OS 에서 컴파일), windows/Win32Gamepad.cpp (XInput DLL 을 실행
  중에 — xinput1_4 → 1_3 → 9_1_0, 끊긴 칸은 120 번에 한 번). InputSystem::setGamepads (pressed · 포커스 없음 0 — I3), downstream 은 키보드
  캡처면 패드도 비운다 (I1).
- 앱: AppConfig.gamepads (main 이 createGamepadSource), 프레임마다 poll → setGamepads, routeGamepads (십자 · 왼 스틱 넘을 때 한 번 ·
  A 누르기 · B 놓기 · LB · RB 차례, 포커스가 없으면 첫 컨트롤에).
- 문서: NG-06 Done (등록부), v0.7 태스크 모두 ✅ (releases · roadmap README · 18 0장).

**왜**

- NG-06 의 마지막 조각 (ADR-0105 5) — I5 의 "콘텐츠가 요구할 때" 가 게임 UI 탐색이다.

**검증**

- test_gamepad 3 개 (XInput 표 · InputSystem · 소스) · test_game_ui_layer 앱 "게임패드" (가짜 소스 · 로컬 서버 — A 첫 포커스 · 십자 ·
  스틱 넘을 때 한 번 · B · 창 포커스 없으면 무시). 실행: SandboxClient --headless 가 "게임패드: XInput (xinput1_4.dll)" 을 남긴다.
  clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 모두 경고 없음.
- 실제 패드는 이 기계에 없다 — MANUAL-QA [ ].
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄).

**남은 일**

- Linux evdev · macOS GameController 소스, 스틱 · 십자 반복, 오른 스틱 밀기, 게임 키의 패드 바인딩 (RT-06-13), 0.7.0 릴리스.

## 2026-11-09 — v0.7 NG-06 (3b): 게임 UI scroll — 휠 · 포커스 따라 밀기 (ADR-0106)

**무엇을**

- ui/model: 요소 scroll (panel 과 같은 키 — 컨트롤 아님). ui/layout: scrollOf 콜백 → 0 ~ scrollRange (내용 높이 - 안쪽 높이) 로
  자르고 정수로, 자식의 부모 사각형을 밀린 만큼 위로 (clip 은 scroll), UiLayoutNode.scroll · scrollRange. ui/render: panel 처럼 +
  오른쪽 막대 (모든 노드 뒤 두 번째 돌기 — 자식 위).
- GameUiLayer: 밀기 표 (노드 · list 번호 → 픽셀, 원문이 바뀌면 잊음), wheel (층 차례 · modal 만 · 가장 안쪽 · 40 × 배율 · 끝에서도
  씀), revealFocus (Tab · 방향 포커스가 가려지면 가장 안쪽 scroll 을 민다).
- Application: 포인터 아래 scroll 이 휠을 쓰면 그 프레임 마우스를 게임에서 뺀다 (카메라 확대 없음).

**왜**

- NG-06 (3) 의 남은 ScrollView (ADR-0105 5). 게임패드 탐색만 플랫폼 게임패드 입력 (I5) 뒤로 남는다.

**검증**

- test_ui_scroll 4 개 (문서 · 배치 · 그리기 · 라우팅) · test_game_ui_layer "scroll" (휠 · Tab 보이게 · modal) · 앱 "HUD scroll 위의 휠"
  (로컬 서버 — 밀기 40, 카메라 pixelsPerUnit 그대로, 밖은 확대). 그리기 기대값 하나를 손 계산으로 고쳤다 (글자 y = 0 - 25).
  clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 모두 경고 없음.
- 창 눈 확인은 MANUAL-QA [ ].
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). 런타임: rabbit_guard 복사본에 menu scroll (글자 · 버튼) 문서를 더해 sbx check — 오류 0.

**남은 일**

- 막대 끌기 · 가로 밀기 · 겹친 scroll 의 바깥 맞추기 · dropdown 목록 밀기, 게임패드 탐색 (I5 뒤 — NG-06 의 마지막).

## 2026-11-09 — v0.7 NG-06 (3): 게임 UI dropdown · tabs (ADR-0105)

**무엇을**

- ui/model: 요소 dropdown (value = "var:<키>" 의 번호 · options 1 ~ 32 · on.change) · tabs (value · labels 1 ~ 32 · children 은
  labels 와 하나씩 — U1). ui/layout: dropdown 크기 (가장 긴 option + 여백 + 화살표 칸), tabs 머리 칸 (UiLayoutNode.parts) · 고른
  자식만 배치 (selectedOf · 크기는 가장 큰 자식), 목록 자리 optionListRect · optionAt. ui/render: dropdown 상자 · 고른 option · 화살표,
  tabs 머리 · 밑줄, 열린 목록 drawOptionList, tabs 의 포커스 고리는 머리 칸. ui/input: tabs 는 머리 칸 위에서만 잡는다 (partAt).
- GameUiLayer: 열린 목록 (하나) — 라우팅에서 문서들보다 먼저 (목록 위 포인터 · 고르기 · 밖 누르면 닫고 아래로 · 자신은 닫기만),
  모든 문서 뒤에 그리기. 고르기 select (같은 번호면 신호 없음), 키 choiceKey (왼 · 오른 한 칸, Enter 열기 · 위아래 · Enter 고르기 ·
  Esc 닫기), 포커스가 옮겨 가면 목록 닫기. option · label 의 "@<키>" 는 문자열 표.

**왜**

- 등록부 NG-06 의 셋째 단계. 게임패드 탐색은 플랫폼 게임패드 입력 (I5) 이 먼저, ScrollView 는 배치의 밀기 상태라 따로 (NG-06 (3b)).

**검증**

- test_ui_choice 4 개 (문서 · 배치 · 그리기 · 라우팅) · test_game_ui_layer "dropdown" (층 — 마우스 · 키 · tabs). 그리기 기대값 하나를
  손 계산으로 고쳤다 (글자 너비 = 영역 60 - 화살표 20 = 40). clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 모두 경고 없음.
- 창 눈 확인은 MANUAL-QA [ ].
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). 런타임: rabbit_guard 복사본에 tabs (머리 "@" 키) · dropdown (없는 키 option) 문서를 더해 sbx check — 오류 0, 없는 키는 U5 경고 하나.

**남은 일**

- NG-06 (3b) ScrollView (밀기 · 휠 · 포커스가 보이게 · 긴 목록), 게임패드 탐색 (I5 뒤), 타자로 option 찾기.

## 2026-11-09 — v0.7 NG-06 (2): 게임 UI 글자 칸 (textinput) · client ctx.uiVar · uiVarText (ADR-0104)

**무엇을**

- ui/model: 요소 textinput (value = "var:<키>" 의 글 · placeholder · maxLength 1 ~ 256 · multiline · on.change 신호). ui/input/UiTextEdit
  (새 파일): 코드 포인트 캐럿의 넣기 (제어 문자 · 상한) · 지우기 · 캐럿 줄 · 칸 이동. ui/layout 크기 (200 × 줄 + 글꼴 × 0.25 여백), ui/render
  글자 칸 (상자 · placeholder · 줄마다 글 · 캐럿 · 캐럿이 보이게 가로 · 세로 밀기), UiKey 에 Backspace · Delete · Home · End.
- GameUiLayer: text (확정 글자) · 편집 키 · Enter 보내기 (값 = 코드 포인트 수) · 떠날 때 바뀌었으면 보내기 (setFocus 한 곳), 글자 칸은
  hud 클릭도 포커스 · 편집 중 다른 곳 클릭은 놓기. draw 가 글자 재기를 받는다 (캐럿).
- Application: 글자 칸 편집 중 창의 글자 입력 (IME) 켜기 · 우리가 켠 것만 끄기, 확정 글자를 키보다 먼저, Space 는 글자.
- Host API: client.uiVar (수) · client.uiVarText (글) — 세션의 var 표 (ClientScriptFrame.uiData). 지문 0xd8e74d9eb927e9ae →
  0xcfce033639142a66 (더하기만 — 버전 1), SDK 4 곳 다시 생성.

**왜**

- 등록부 NG-06 의 둘째 단계. 글은 i32 신호로 보내지 못한다 — 프로토콜을 바꾸는 문자열 신호는 따로 결정하고 (ADR-0104 7), 이번은
  클라이언트 쪽 글자 칸 + 스크립트가 읽는 길 (사용자 결정: 클라이언트 쪽 먼저).

**검증**

- test_ui_textinput 5 개 (문서 · 편집 · 배치 · 그리기 · 라우팅) · test_game_ui_layer "글자 칸" (층) · 앱 "HUD 글자 칸" (로컬 서버 —
  창 글자 입력 켬 · 끔, 한글 · Space · Backspace, Enter → 서버 onEvent "signal eco.say 4", 일시정지 아님) · test_client_script_session
  "ctx.uiVar" · 지문 · 바인딩 수 (22). clang-tidy (-Wall -Wextra -Wpedantic -Wshadow) 바뀐 파일 모두 경고 없음.
- 한글 IME 창 눈 확인은 MANUAL-QA [ ]. 런타임: rabbit_guard 복사본에 글자 칸 문서 (한 줄 · multiline) 를 더해 sbx check — maxLength 300 은 U1 오류, 200 이면 오류 0 · 문서 2.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄).

**남은 일**

- 문자열 신호 ADR (글을 서버로 — 채팅 · 이름: 명령 · 프로토콜 17 · 길이 · 필터), IME 조합 창 위치 (창 API), 선택 · 복사 · 붙여넣기 ·
  누른 자리 캐럿 · 깜빡임, NG-06 (3) Dropdown · ScrollView · Tab · 게임패드 탐색 (I5).

## 2026-11-09 — v0.7 NG-06 (1): 게임 UI 입력 컨트롤 — checkbox · toggle · slider · 키보드 포커스 (ADR-0103)

**무엇을**

- ui/model: 요소 checkbox · toggle · slider (value = "var:<키>" — U4, on.change = 신호만, slider min · max · step), 버튼 · 컨트롤의
  disabled (참거짓 · 바인딩) · tabIndex. ui/layout 크기 (상자 = 글꼴 × 1.25 — controlBox), ui/render 그리기 (켬 · 끔 · 채움 · 손잡이 ·
  흐림 · 포커스 고리), ui/input 라우팅이 컨트롤도 잡는다 (UiPointerRoute::button → control), focusOrder · nearestFocus · UiKey.
- GameUiLayer: checkbox · toggle 누르기 · slider 끌기 (놓을 때 신호 하나) → var 쓰기 (setVarWriter → 세션 setUiVar — IWorldSession 에
  더함) · on.change 신호, key (Tab 차례 · 방향 · 누르기 · 놓기), 포커스는 menu · modal 클릭 · Tab 에서만.
- Application: 도구 패널이 키보드를 원하지 않을 때 Tab · 방향 · Enter · Space · Esc 를 게임 UI 에, 포커스가 있으면 키보드를
  게임에서 뺀다 (setCapture).

**왜**

- 등록부 NG-06 (v0.7 의 남은 태스크 — 2차 감사 4.6). 결정 (값 · 바뀜 · 포커스 규칙) 은 ADR-0103, 남은 컨트롤은 (2) · (3).

**검증**

- test_ui_controls 4 개 (문서 · 배치 · 그리기 · 라우팅 · 포커스 · 방향) · test_game_ui_layer "입력 컨트롤" (층) · 앱 "Tab 이 HUD
  checkbox 에" (로컬 서버 — Space 가 checkbox · 서버 onEvent, 일시정지 아님, Esc 뒤 Space 는 일시정지). 시험 기대값 둘을 손 계산으로
  고쳤다 (slider 길 y = 40 + 15 / 2 = 47, a 의 아래는 b 가 아니라 c — 점수 144 < 340).
- 창 눈 확인은 MANUAL-QA [ ] (다른 전체 화면 창). 옛 시험 하나 (test_ui_document — 모르는 요소의 보기로 "slider") 를 "knob" 으로.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). clang-tidy (LLVM 19, -Wall · -Wshadow — -Wswitch 포함) — 새 경고 없음.

**남은 일**

- NG-06 (2) TextInput (한 줄 · 여러 줄 · 최대 길이 · IME — 문자열 신호 결정), (3) Dropdown · ScrollView · Tab · 게임패드 탐색 (I5).

## 2026-11-09 — v0.7 M4-T4: 게임 UI 배율 설정 — client.json gameUiScale · --game-ui-scale (0.75 ~ 2)

**무엇을**

- client.json "gameUiScale" (0.75 ~ 2, 범위 밖 · 수 아님 = 깨진 설정), --game-ui-scale (strtod — 부동소수 from_chars 가 없는
  macOS libc++ 를 피한다), AppConfig.gameUiScale → GameUiLayer::layout 의 배율 (M3-T6 의 배치 · 테두리 길 그대로). 안전 모드는 1.

**왜**

- 등록부 M4-T4 (ADR-0083 5 — UI 배율 0.75 ~ 2.0). 배율 계산은 M3-T6 에 있었고 클라이언트가 1 로 고정했다.

**검증**

- test_ui_layout 데모 HUD 골든 0.75 · 1.5 (손 계산 — 첫 실행에 맞았다), test_user_settings "게임 UI 배율", test_game_ui_layer 앱 HUD
  클릭을 배율 1.5 로 (버튼 180 × 60 · 가운데 클릭 → PlayerAction). SandboxClient --headless --game-ui-scale 1.5 · 3 (거절).
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). clang-tidy (LLVM 19, -Wshadow 포함) — 새 경고 없음.

**남은 일**

- 창에서 배율 · 높은 DPI 눈 확인 (MANUAL-QA [ ]), 실행 중 배율 바꾸기 (설정 UI — 로케일과 함께).

## 2026-11-09 — v0.7 M4-T3: 키 다시 묶기 — "키" 패널 · 바꾸기 · 되돌리기 · 겹침 · 저장 (ADR-0102)

**무엇을**

- platform ActionMap: set (없으면 이름 순 자리에) · remove · overridesFrom (base 와 다른 것만 — merge 의 역), captureBinding (이
  프레임에 새로 누른 키 · 마우스 버튼 + 눌린 순간의 수정자, 수정자 키 자신은 아니다).
- apps/client/ui/KeysPanel: KeyBindingEditor (엔진 기본 · 지금 맵 — rebind · reset (엔진 = 기본, play.* = 덮어쓰기 빼기) · resetAll ·
  overrides · dirty), buildKeysView (엔진 · 게임 키 줄 · 겹침 — 엔진 × 게임 함께), drawKeysPanel.
- Application: 바꾸는 동안 누른 키는 바인딩이 되고 엔진 · 게임 키 · 월드 입력에 가지 않는다 (Esc 취소), 바꾸면 ActionId 를 다시
  찾고 (lookupActionIds) 게임 키를 다시 만든다. 저장 = <설정 폴더>/input.json 에 기본과 다른 것만 (안전 모드는 저장하지 않음).
- ADR-0102: 사용자 파일은 M1-T3 의 input.json (ADR-0083 5 의 bindings.json 대신 — 0083 은 일부 Superseded).

**왜**

- 등록부 M4-T3 (v0.7 P1 — "사용자가 게임 키를 바꾼다"). 읽기는 M1-T3 에 있었고 바꾸기 · 저장 · 되돌리기 · 겹침 표시가 없었다.

**검증**

- test_key_bindings 4 개 (ActionMap 왕복 · 키 잡기 · 편집기 · 보기 겹침 · 앱 헤드리스 — 바꾸는 중 Ctrl+Q 가 끝내지 않는다, 저장 →
  다시 읽기, 되돌리면 Ctrl+Q 가 끝낸다, 안전 모드). 처음에 시험이 Ctrl 을 누른 채로 두지 않아 (수정자는 누르고 있는 키로 본다)
  Q 만 잡혔다 — 시험을 고쳤다. 기본 키 G 가 view.grid 라 겹침 시험 키를 Alt+J 로.
- 창의 패널 눈 확인은 MANUAL-QA [ ] (다른 전체 화면 창).
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). clang-tidy (LLVM 19, -Wshadow 포함) — 새 경고 없음.

**남은 일**

- 게임패드 바인딩 (I5), 프로젝트별 키 설정 (ADR-0102 재검토 조건), 한 액션에 여러 키를 패널에서 더하기 (지금은 하나로 바꾼다 —
  파일로는 여럿).

## 2026-11-09 — v0.7 M4-T2 (2): 폰트 대체 사슬 · 없는 글자 □ 와 경고 한 번 (M4-T2 끝)

**무엇을**

- apps/client/ui/FontFallback: buildFontChain (--font → client.json fonts → OS 묶음 — 묶음마다 처음 있는 파일, 없는 파일 경고 ·
  같은 파일 한 번), GlyphCoverage (사슬에 없는 글자 → □ · '?', 코드 포인트마다 캐시 · 처음 것만 경고), describeCodepoint.
- ImGuiLayer: 사슬의 첫 파일이 바탕, 나머지는 MergeMode 로 합친다 (로그 "폰트 a + b + c"). client.json "fonts" (8 개까지 — 안전
  모드는 읽지 않는다).
- 게임 UI 그리기 · 재기 (ImGuiUiRenderer · ImGuiTextMeasure) 가 같은 덮은 글자를 쓴다, 앱이 새 없는 글자를 경고로.

**왜**

- 등록부 M4-T2 의 남은 몫 (ADR-0083 4 — "글자가 없으면 다음 폰트, 끝까지 없으면 □ 와 경고 한 번"). 전에는 바탕 폰트 하나뿐 (맑은
  고딕에 없는 기호 · 라틴 확장은 '?').

**검증**

- test_font_fallback (사슬 · 덮기 · 실제 ImGui 헤드리스 — 이 기계 malgun + segoeui + seguisym) · test_user_settings "fonts".
- SandboxClient --headless --console: en 도움말에 😀 · Ω 를 넣은 복사본 → U+1F600 경고 한 번, Ω 는 사슬에 있다 (MANUAL-QA).
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). clang-tidy (LLVM 19, -Wshadow 포함) — 바꾼 파일 모두 새 경고 없음.

**남은 일**

- 창에서 □ 눈 확인 · Linux · macOS 의 OS 묶음 (MANUAL-QA [ ]), ImWchar 32 비트 (이모지 — 색 글꼴은 v1.x), 도구 패널 글자 덮기.

## 2026-11-09 — CI 고침: test_ui_document 의 람다 매개변수가 지역 변수를 가린다 (-Wshadow, e6e5d46)

- 무엇을 · 왜: Linux GCC 빌드가 -Werror=shadow 로 멈췄다 — v0.7 M4-T1 (2) 의 표시 이름 시험에서 람다 매개변수 `text` 가 같은
  범위의 `std::string text` 를 가렸다. 매개변수를 `needle` 로. 커밋 전에 clang-tidy 를 그 시험 파일에 돌리지 않았다 — 바꾼 파일
  모두에 돌린다 (12-CODING-STANDARDS 체크리스트 그대로).
- 검증: clang-tidy (-Wshadow 포함) — 새 경고 없음, M4 시험 통과. 남은 일: 없음.

## 2026-11-09 — v0.7 M4-T2 (1): 게임 UI 글자 늘어남 — overflow clip · wrap · fit

**무엇을**

- ui/model: text · button 의 "overflow" (clip 기본 · wrap · fit — 모르는 값 U1, 다른 요소 U3).
- ui/layout: 넘침 글자가 쓸 수 있는 너비 (size · row 의 남은 자리 · column 의 안쪽 너비 · 부모 안쪽 오른 끝) 를 재기에 넘기고,
  wrap 은 wrapText (빈칸 · 긴 낱말은 코드 포인트 · '\n') 로 줄을 나눠 UiLayoutNode.lines · lineHeight 에, fit 은 글꼴을 너비에
  맞게 (kMinFitScale 0.5 까지) UiLayoutNode.fontSize 에. ui/render 는 줄마다 그린다.
- 데모 rabbit_guard 도움말에 "overflow": "fit".

**왜**

- 등록부 M4-T2 (ADR-0083 4 — 글자 늘어남은 배치가 감당, "긴 번역 배치 (잘림 없음)"). 폰트 대체 목록은 ImGui 글꼴 합치기 ·
  없는 글자 경고라 (2) 로 나눴다.

**검증**

- test_ui_layout (wrapText · overflow · 번역 2 배 · 배율 2 골든) · test_ui_document "overflow" · test_ui_render "wrap". 배율 2
  골든의 도움말은 M3-T6 때 띠 밖으로 잘렸고 (432 픽셀 — 남은 자리 338) 이제 fit 으로 든다 (손 계산 {918, 40, 338, 32}). 번역 2 배
  시험을 처음 1024 너비로 적었다가 en 이 절반 글꼴로도 넘쳐 (자르는 것이 맞다) 데모의 기준 크기 1280 으로 고쳤다.
- SandboxClient --headless --locale en --width 1000 · sbx check samples/rabbit_guard (오류 · 경고 0). 창 확인은 이번에 하지 못했다
  (다른 전체 화면 창이 앞에 있었다 — MANUAL-QA 에 [ ] 로 남김).
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). clang-tidy (LLVM 19) — 새 경고 없음.

**남은 일**

- M4-T2 (2): 폰트 대체 목록 (설정 · OS 의 라틴 · 한국어 · 기호 — ImGui 글꼴 합치기), 끝까지 없는 글자 □ 와 경고 한 번.
- list 항목 · 버튼의 wrap 은 배치가 하지만 버튼 높이가 커지는 디자인은 제작자 몫 (fit 을 권한다).

## 2026-11-09 — v0.7 M4-T1 (2): client 스크립트 ctx.uiText · uiFormat · 표시 이름 "@<키>" — Host 결과 String (M4-T1 끝)

**무엇을**

- VM: Host 결과에 String (HostResult::text → 이 호출의 아레나 문자열 — 검사기 · 검증기는 이미 String 결과를 알았다).
- Host 표 끝에 client.uiText(key) · client.uiFormat(key, arg0, arg1) (Capability Ui · 읽기). ClientScriptFrame.strings = 앱의
  게임 UI 층의 표 (세션 setUiStrings — 없으면 키 그대로). Host API 지문 0x43ee8d9ef79b762a → 0xd8e74d9eb927e9ae (더하기만 — 버전 1),
  sdk/ · 샘플 셋의 sdk 다시 생성.
- 표시 이름: 행동 · 게임 모드 · 결과 팀 · 점수 줄의 name 이 "@<키>" 면 도구 패널 ("게임" · "행동") 이 표의 글로 (GameUiLayer::
  displayName). 프로젝트 검사가 표시 이름의 없는 키 · 모양 밖을 U5 경고로. 문서가 없어도 표만 있으면 세션이 원문을 준다.

**왜**

- 등록부 M4-T1 의 남은 몫 (ADR-0083 2 — client ctx.ui.text · 콘텐츠 표시 이름). Host ABI 에 가변 인자 · 문자열 배열이 없어
  ctx.ui.text(key, args) 를 uiText · uiFormat (인자 둘) 로 — M3-T4 의 setUi 처럼 평평한 이름.

**검증**

- test_client_script_session "ctx.uiText" (로컬 서버 — 오버레이 client 시스템, 표 없음 · ko · en · 없는 키 경고 한 번) ·
  test_game_ui_layer "표시 이름" · test_ui_document (행동 · 모드 이름의 U5) · test_checker 지문 · test_client_scripts 20 ·
  test_script_host SDK. 처음에 시험 스크립트가 String(3) 을 써서 (SandboxScript 에 없다 — "" + n) 시스템이 조용히 로드되지 않았다
  (오버레이의 컴파일 오류가 드러나지 않는 알려진 후속 일).
- 창 확인: rabbit_guard 복사본의 행동 이름을 "@eco.hud.feed" · "@eco.hud.trap" 로 바꾸고 --locale en → "행동" 패널이
  "[Q] Feed" · "[E] Set trap" (MANUAL-QA v0.7 M4-T1). 저장소 데모 콘텐츠의 이름은 그대로 (contentHash · 자동 플레이 기대값).
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄).

**남은 일**

- 실행 중 로케일 바꾸기 (설정 UI — M4-T4 와 함께), macOS CFLocale, 오버레이 client 스크립트 컴파일 오류 드러내기.

## 2026-11-09 — v0.7 M4-T1 (1): 문자열 표 · 로케일 대체 — presentation/strings · "@<키>" · --locale · 검사

**무엇을**

- ui/strings: 표 읽기 parseStringTable (U1 모양 · U2 키 이름공간 · U7 1 KiB · 4,096), StringTable (팩마다 표 — 찾는 차례 = 사용자
  로케일 → 언어 → 팩의 기본 표 → 키 그대로 + 경고 한 번), normalizeLocale · localeChain · formatString · resolveText. UI 글자
  "@<키>" 는 표의 글에 args 바인딩을 넣는다 (formatText), "@@…" = 글자 "@…".
- core/content: 팩 presentation/strings/<로케일>.json 원문 → PackInfo.uiStrings (32 개까지 — 클라 전용, contentHash 밖).
- 프로젝트 검사: 파일 이름 · 같은 로케일 U2, 문서의 없는 키 U5, 빠진 번역 U5 (경고), sbx check 요약 "문자열 표: 로케일 N · 키 M".
- 클라이언트: GameUiInfo.strings → GameUiLayer (setLocale — 원문을 다시 읽어도 남는다), --locale · client.json locale ·
  platform::userLocale (Windows API · POSIX 환경) 순. 데모 rabbit_guard HUD 를 키로 바꾸고 ko · en 표.

**왜**

- 등록부 M4-T1 (v0.7 P1, ADR-0083) — 완료 기준 "데모가 ko · en 으로 바뀐다". ctx.ui.text (Host API 지문이 바뀐다) · 행동 · 모드
  표시 이름은 (2) 로 나눴다 (M3-T4 처럼 — 한 커밋에 Host API 변경을 섞지 않는다).
- 팩의 기본 표 규칙 (여럿이면 en, 없으면 이름 순) 은 ADR-0083 3 의 "표가 하나면 그것" 을 여러 표로 넓힌 것 — pack.json 에 새 키 없이
  결정적이다 (20 5장에 적었다).

**검증**

- test_ui_strings (로케일 꼴 · 찾는 차례 · 표 검사 · 인자 · "@" 글자) · test_ui_document "ui strings project" · test_game_ui_layer
  "ko · en" · test_user_settings "로케일". test_ui_layout 데모 골든은 ko 표의 글로 재고 사각형이 그대로다. 첫 실행에 모두 맞았다.
- sbx check samples/rabbit_guard — "문자열 표: 로케일 2 · 키 4", 오류 · 경고 0. SandboxClient 창에서 --locale en · OS (ko-KR) 를
  눈으로 확인 (MANUAL-QA v0.7 M4-T1). --locale english → 명령줄 오류.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). clang-tidy (LLVM 19, -Wall -Wextra -Wpedantic -Wshadow) — 새 경고 없음.

**남은 일**

- M4-T1 (2): client ctx.ui.text (Host API) · 행동 · 게임 모드 표시 이름 "@<키>" · 실행 중 로케일 바꾸기. macOS CFLocale.
- 복수형 · 성별 (v0.6 이후 — ICU 류 의존 결정), 도구 문자열 번역 (v0.9).

## 2026-11-09 — v0.7 M3-T6: 게임 UI 테마 · 배율 — styles.json themes · theme 버튼 · 테두리 배율 · 배율 2 골든

**무엇을**

- ui/model: UiStylePatch (적은 칸만 — color · border · fontSize · padding) · UiTheme · applyTheme. styles.json 에 선택 키 "themes"
  {"<팩>.<테마>": {"<스타일>": 덮기}} (이름 U2 · 모양 U1 · 키 U3). 버튼 이벤트 ui "theme" (target = 테마 · "none").
- 클라이언트 GameUiLayer: 바탕 스타일 + 테마 표, setTheme / theme 이벤트 → 테마를 씌운 표로 다음 배치 · 그리기. ui/render 테두리 두께 × 배율.
- 프로젝트 검사: 없는 스타일을 덮는 테마 = U5 경고, 없는 테마로 바꾸는 버튼 = U6. 데모 rabbit_guard styles.json 에 eco.night.

**왜**

- 등록부 M3-T6 (v0.7 P1) — "테마를 바꾸면 같은 배치에 다른 색", 배율 배치 골든.

**검증**

- test_ui_document "ui themes" · test_ui_render "ui theme" (같은 사각형 · 다른 색 · 테두리 × 2) · test_ui_layout "배율 2" (데모 HUD 8 사각형 —
  손 계산, 버튼 위 · 아래 26.5 → 27 반올림) · test_game_ui_layer "테마 버튼". 첫 실행에 모두 맞았다. sbx check samples/rabbit_guard — 오류 · 경고 0.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). clang-tidy (LLVM 19) — 새 경고 없음.

**남은 일**

- 사용자 UI 배율 설정 (M4-T4 — 지금 클라이언트는 1), 테마를 고르는 사용자 설정 · client 스크립트 (필요해지면 Host API).

## 2026-11-05 — v0.7 M3-T5: 게임 UI 버튼 이벤트 마무리 — 행동 자리 · session:message · 서버까지 E2E

**무엇을**

- 버튼 행동의 자리: 첫째 선택 개체 → 내 개체 (game.owner — ownedEntity 로 묶음) → 화면 가운데 (IWorldSession uiActionPoint).
  위치 없는 행동을 시뮬레이션에 더하지 않고 클라이언트가 자리를 고른다 (kSimVersion · 골든 그대로).
- 바인딩 "session:message" — 이 클라이언트가 보낸 PlayerAction · PlayerSignal 의 마지막 결과 ("<명령> 적용 (tick N)" · 거절 문장).
  U4 검사가 받는 session 칸에 더함.
- M3-T3 의 signal · action · ui 이벤트를 서버 스크립트까지 잇는 시험.

**왜**

- 등록부 M3-T5 (v0.7 P0) — "버튼이 게임 규칙을 부른다": 버튼 → PlayerSignal → 서버 이벤트 · 거절이 화면에 보이는 길.

**검증**

- test_game_ui_layer "버튼 → PlayerSignal" (앱 + 로컬 서버 + ImGui 헤드리스): signal 버튼 → 서버 스크립트 onEvent 로그
  "signal eco.ring 3 <플레이어>" · session:message 적용, 선언 없는 신호 → "PlayerSignal 거절" · 서버 이벤트 없음, 선택한 개체의 자리 =
  uiActionPoint · range 0.25 행동 적용. 첫 실행에 모두 맞았다.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). clang-tidy (LLVM 19) — 새 경고 없음.

**남은 일**

- 진짜 위치 없는 행동 (대상 = 내 개체 · 선택 — 시뮬레이션 계약, 필요해지면 ADR), 버튼 누름 뒤 결과를 기다리는 동안의 표시 (끄기 · 다시 누름 막기).

## 2026-11-04 — v0.7 M3-T4 (2): client 스크립트 ctx.setUi · setUiText · showUi — Host API 더하기 (M3-T4 끝)

**무엇을**

- Host 표 끝에 client.setUi(key, number) · client.setUiText(key, text) · client.showUi(doc, visible) (Capability Ui — onUpdate 의 허락에
  더함). 2.5 의 ctx.ui.set · show 를 평평한 이름으로 (Host ABI 에 중첩 객체가 없다). ClientScriptHost 가 프레임마다 64 개까지 모으고
  트랩난 호출의 것은 버린다 (신호 · 소리와 같은 규칙). NetworkSession 이 var 값을 세션 표에, 문서 보이기를 takeUiShows 로 앱에 →
  GameUiLayer.apply.
- Host API 지문 0x1dfa888c39154dde → 0x43ee8d9ef79b762a (더하기만 — 버전 1 그대로), sdk/ · samples 셋의 sdk/sandbox.d.ts 다시 생성 (sbx sdk).

**왜**

- 등록부 M3-T4 의 나머지 — client 스크립트가 HUD 값을 정한다 (2.5).

**검증**

- test_client_script_session "ctx.setUi" (오버레이로 더한 client 시스템 — var 수 · 글자 · 보이기 하나, 뒤 시스템의 트랩 호출 값은 버림),
  test_checker (지문) · test_client_scripts (항목 18) · test_runtime_contract (Ui 허락) · test_script_host (커밋된 SDK = 생성).
- 시험이 찾은 것: 시험 스크립트의 == (S311 — === 를 쓴다) 로 시스템이 실리지 않았는데 ns.overlayError() 는 비어 있었다 — sbx check 로
  찾았다. client 스크립트 컴파일 오류가 오버레이 오류 줄에 보이지 않는 것은 따로 남은 일.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). clang-tidy (LLVM 19) — 새 경고 없음.

**남은 일**

- 오버레이로 더한 client 스크립트의 컴파일 오류를 overlayError · 콘텐츠 패널에 (지금은 조용히 실리지 않는다).
- ctx.ui.text (문자열 표 — M4-T1), 0.7.0 출시 노트에 Host API 지문 · 새 함수.

## 2026-11-04 — v0.7 M3-T4 (1): 게임 UI 바인딩 평가 · 클라이언트 데이터 — var · session · component@owned|selected

**무엇을**

- ui/binding: UiScalar (수 · 글자 · 참거짓 · 모름 — 표시 글자: 정수면 정수, 아니면 최단 십진, 모름 "-"), IUiDataSource, evaluate ·
  formatText ("{n}" → 인자 값) · progressOf (value / max, 0 ~ 1) · listCountOf (0 ~ 256).
- 클라이언트: IWorldSession uiData() — NetworkSession 의 UiData: session tick · time · state · team · score[i] (게임 세션 · 복제 틱),
  component@owned (game.owner == 내 clientId — 명령 issuer 와 같다, netId 가 가장 작은 개체) · @selected (첫째 선택) — 카탈로그 getNumber,
  var (setUiVar — 256 키). GameUiLayer.setData — 글자 · progress · list 수가 데이터를 쓴다 (M3-T3 의 "-" 대신).

**왜**

- 등록부 M3-T4 (v0.7 P0) — "HUD 가 점수 · 보관함 값을 따라간다". (2) 는 client 스크립트 ctx.ui.set · show (Host API).

**검증**

- test_ui_binding 3 · test_game_ui_layer "ui data (local server)" — 행동 (spawn owner: true) 으로 만든 내 토끼의 기운이 @owned 로 보이고,
  @selected 가 복제 월드에서 직접 읽은 값과 같다. 첫 실행에 모두 맞았다.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). clang-tidy (LLVM 19) — 새 경고 없음.

**남은 일**

- (2) client 스크립트 ctx.ui.set(key, value) · ctx.ui.show(docId, bool) — Host API 더하기 (지문 · SDK · 샘플 sdk/ 다시 생성).
- list 항목마다 다른 글자, 바뀐 것만 평가 (측정 뒤), entity:<netId> 대상.

## 2026-11-04 — v0.7 M3-T3: 게임 UI 그리기 · 입력 — ImGui 배경 그리기 목록 · 라우팅 · 버튼 이벤트 (화면 확인)

**무엇을**

- ui/render drawLayout → IUiRenderer (panel · list 색 · 테두리, 버튼 채움 · 누름 밝게 · 글자, progress 바탕 + 채움 0 ~ 1, image).
  ui/input routePointer — modal (보이면 전부) → menu (root 안) → 도구 패널 (ImGui wantMouse) → hud 버튼 → 게임, 같은 층은 뒤 문서가 위.
  배치에 숨긴 노드 (UiLayoutOptions.hidden — 자리도 빠짐), UiLayoutNode.padding (배율 곱한 여백).
- 클라이언트: IWorldSession gameUi() (팩 presentation/ui 원문) · playerSignal(), GameUiLayer (원문 지문으로 다시 읽음 · 읽지 못한 문서
  경고 한 번 · 배치 · 라우팅 · 버튼 이벤트 · show / hide / toggle · 누름 표시 · "{n}" 자리), ImGuiUiRenderer · ImGuiTextMeasure (배경
  그리기 목록 — 게임 화면 위 · 도구 패널 아래, 논리 좌표). Application: ImGui beginFrame 뒤 routeGameUi — 잡으면 게임 입력에서 마우스를
  뺀다, signal → PlayerSignal 명령 · action → 화면 가운데 PlayerAction.

**왜**

- 등록부 M3-T3 (v0.7 P0) — 완료 조건 "데모 HUD 가 게임 화면에 보인다".

**검증**

- test_ui_render 3 · test_game_ui_layer 3 (앱: 로컬 서버 + ImGui 헤드리스 — HUD 버튼 클릭이 PlayerAction "적용", 배치 툴이어도 배치 0).
- 시험이 찾은 것: 앱 시험의 첫 판은 클릭이 가지 않았다 — 진단해 보니 그 자리에 ImGui "행동" 창이 있어 ImGui wantMouse = 참,
  차례 (도구 패널이 hud 보다 먼저) 대로 동작한 것이었다. 시험은 F1 로 도구 패널을 감추고 누른다 (라우팅 자체는 ui 시험이 본다).
  ImGui 1.92.8 의 AddRect 인자 차례 (thickness · flags 바뀜 — 옛 차례는 delete) 도 빌드가 잡았다.
- 화면 (MANUAL-QA v0.7 M3-T3): SandboxClient --world samples/rabbit_guard → F1 — 위쪽 띠 (그림 · "토끼 - · 점수 -" · 기운 막대 · 두 버튼 ·
  ? · 도움말) 가 보이고, ? 로 도움말이 사라졌다 다시 보이고, 먹이 주기 → 서버가 "게임이 진행 중일 때만 (지금 Lobby)" 로 거절 (로그).
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄 — 처음 돌림에서 docs_consistency 가 22 의 [계획 v0.5 M3-T3] 줄을 잡아 고쳤다). clang-tidy (LLVM 19) — 새 경고 없음.

**남은 일**

- 바인딩 평가 · 데이터 소스 (M3-T4 — "-" 대신 값), image 텍스처, 위치 없는 행동, 창 크기 · DPI 확인 (MANUAL-QA 두 줄), menu 와 ImGui 창이
  겹칠 때 둘 다 반응 (ImGui 가 이벤트를 먼저 받는다).

## 2026-11-04 — v0.7 M3-T2: 게임 UI 배치 엔진 — 앵커 · 쌓기 · 맞춤 · 배율 · 자름 (헤드리스 골든)

**무엇을**

- ui/layout layoutDocument: 가장자리 = 부모 앵커 위치 + offset · 배율 (네 가장자리 같은 식 — 20 2.3 의 예 [8, 8, -8, 48] = 늘린 띠 높이 40),
  size 는 먼 가장자리 대신, 없으면 내용 (ITextMeasure — 글자, 쌓은 자식, list 항목). 쌓는 부모 (row · column · list) 는 차례 + gap +
  align (start · center · end · stretch). 여백 = panel · 스타일 padding 중 큰 쪽, 글꼴 = 스타일 fontSize (16) · 배율 (0.5 ~ 4 로 자름).
  가장자리마다 floor(v + 0.5), clip = 조상 사각형의 교집합, 결과 4,096 노드까지. 글자 · list 항목 수는 콜백 (바인딩은 M3-T4).
- FixedTextMeasure (코드 포인트 × advance × 글꼴 — 헤드리스 · 시험).

**왜**

- 등록부 M3-T2 (v0.7 P0) — 그리기 백엔드 (M3-T3) · 입력 판정이 같은 사각형을 쓴다. 같은 입력 = 같은 사각형 (헤드리스 시험 · 서버 없음).

**검증**

- test_ui_layout 6 — 기대 사각형은 모두 손으로 계산했다 (글꼴 16 = 글자 8 × 20): 위쪽 띠 · align 넷 · 배율 2 · 창 크기 · 점 앵커 둘 ·
  반올림 (101 → 51 + 50) · 긴 글자 clip · 겹친 panel 맞춤 · 한글 · list · 상한 · 데모 HUD 1280 × 720 8 사각형. 첫 실행에 모두 맞았다.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (경고 0 줄). clang-tidy (LLVM 19) -Wall -Wextra -Wpedantic -Wshadow — 새 경고 없음.

**남은 일**

- 스크롤 (list), 줄 바꿈 (글자는 한 줄), 노드 visible. 그리기 · 입력 라우팅 M3-T3, 바인딩 평가 M3-T4.

## 2026-11-04 — v0.7 M3-T1: 게임 UI 타깃 SandboxGameUI — 문서 모델 · 검사 U1 ~ U8 · sbx check 연결

**무엇을**

- 새 타깃 SandboxGameUI (ui/ — Foundation 만, check_includes 규칙 · 픽스처 ui/BadCore): ui/model UiDocument — 팩의 presentation/ui/<이름>.json
  (panel · text · image · button · progress · list, 앵커 · offset · size · stack · gap · padding · align, 값 = 수 | bind, 이벤트 = signal ·
  action · ui) 와 styles.json 을 읽고 U1 ~ U8 을 낸다. 콘텐츠는 UiCheckContext (nullptr = 그 검사를 건너뜀).
- core/content 로더는 원문만 (PackInfo.uiDocuments · uiStyles — 팩마다 32). core/project validateProject 가 검사를 부른다 — 신호 (signals) ·
  행동 (playerActions) · 스타일 · material (팩 materials.json + ValidateOptions.engineAssets), 문서 사이 ui 대상 (U6), 게임 예산 (문서 32 ·
  노드 4,096 — U7). openProject 는 보지 않는다. sbx check 는 실행 파일 옆 assets/ 를 엔진 에셋으로 주고 "게임 UI: 문서 N · 노드 M" 줄.
- ADR-0101 (Core 가 GameUI 를 링크 — 검사의 단일 진입점), 데모 HUD samples/rabbit_guard/content/ecosystem/presentation/ui (eco.hud ·
  styles — 점수 · 기운 · 먹이 · 덫 · 도움말 토글).

**왜**

- 등록부 M3-T1 (v0.7 P0, 20 10장 Phase 3) — 제작자가 HUD · 메뉴 · 버튼을 만드는 첫 단계. 배치 (M3-T2) · 백엔드 (M3-T3) 가 이 모델 위에 선다.

**검증**

- test_ui_document 7 (모양 · U1 ~ U8 규칙마다 · 스타일 · 바인딩 식 20 · 퍼즈 3,000 · 데모 HUD 통과 · 문제 문서는 검사만 막음),
  arch_include_lint (582 → 0 위반) · selftest 12.
- 처음 판의 결함 (시험이 잡음): U6 행동을 db.actions() (Rule 의 action 이름) 로 모아 데모의 eco.feed · eco.trap 이 "없다" 였다 →
  playerActions () 의 id.
- 실행: sbx check samples/rabbit_guard → "게임 UI: 문서 1 · 노드 8" · 오류 0 · 경고 0, 복사본에 없는 스타일 · material → U5 · U8 경고.
- Windows MSVC Debug 빌드 · 전체 ctest 79 / 79 통과 (unit_ui 더함, 경고 0 줄). clang-tidy (LLVM 19) 로 바뀐 .cpp 5 개 -Wall -Wextra -Wpedantic -Wshadow — 새 경고 없음.

**남은 일**

- 컴포넌트 칸 존재 (M3-T4 — 바인딩 데이터 소스와 함께) · 문자열 키 존재 (M4-T1) · 노드 visible · theme. 배치 M3-T2 다음.

## 2026-11-04 — v0.6 종료: 0.6.0 — 릴리스 노트 · 기준 판정 · 제품 버전

**무엇을**

- docs/releases/v0.6.0.md: 들어간 것 (NG-12 · NG-13 · M6-T9 · NG-01 · NG-14 · NG-04 · RT-06-12 · NG-08 · NG-02 · 24 P7), 호환 번호 (프로토콜
  15 → 16 · .sbc 9 → 10 · .sbpkg 2 → 3 (에셋 있을 때) · 매니페스트 migrations 선택 키, 시뮬레이션 · 세이브 · Host API · 잠금 · 리플레이 그대로),
  release-gates v0.6 행 판정 (항목마다 시험 이름), 계획 대비, 알려진 문제, 데모 · 재현.
- CMake project VERSION 0.6.0, README · docs/README · 18 · 23 · roadmap 의 지금 · 다음 줄, versioning · 버전 매트릭스, 21 · 22 의 낡은 번호.

**왜**

- releases.md v0.6 "태스크" 줄이 모두 ✅ (등록부 목표 v0.6 인 미완료 태스크 없음) — 버전이 끝날 때 제품 버전을 올린다 (18 4장).

**검증**

- 골든 · 콘텐츠 그대로 (`git diff 8613d9e -- tests/golden content` 비어 있음) — 시뮬레이션 동작 그대로, 제품 버전만 바뀌었다.
- 판정 중 바로잡음: 0.5 엔진은 migrations 를 쓴 매니페스트를 모르는 키 (P1) 로 거절한다 (처음 초안은 "거절하지 않는다" 였다 — 코드로 확인).
- Windows MSVC Debug 빌드 · 전체 ctest 78 / 78 통과 (경고 0 줄), sbx --version = 0.6.0.

**남은 일**

- 태그 · GitHub 릴리스 (배포 묶음 업로드) 는 하지 않았다 — 사용자가 정한다. NG-04 의 서버 수준 적용 중 트랩 시험, 실기 QA (verifiedTargets).

## 2026-11-04 — CI 고침: BuildOptions 의 지정 초기화 경고 (GCC · Clang -Werror)

**무엇을** package::BuildOptions 의 멤버에 기본 초기화 ({}) — `{.profile = "win"}` 처럼 일부만 지정하면 GCC
-Wmissing-field-initializers · Clang -Wmissing-designated-field-initializers 가 나머지 (std::function) 를 경고했다.

**왜** 6fd3cc4 (NG-08) 의 CI 가 Linux 세 잡에서 빌드 실패 — Windows MSVC 는 이 경고가 없어 로컬에서 놓쳤다.

**검증** VS 의 clang-tidy (LLVM 19) 로 바뀐 .cpp 14 개를 -Wall -Wextra -Wpedantic -Wshadow 로 돌려 그 경고 0 (같은 모양의 시험 파일로
잡히는 것을 먼저 확인), Windows MSVC Debug unit_project · unit_tools · project_assets · project_package 통과.

**남은 일** 로컬에서 GCC · Clang 경고를 보는 길 (지금은 clang-tidy 로 대신). 규칙은 12 리뷰 체크리스트에 한 줄 더했다.

## 2026-11-04 — v0.6 24 P7: 악성 PNG — 디코드 전 파일 64 MiB · 헤더 가로 · 세로 4096

**무엇을**

- render loadPng: 읽기 전 파일 크기 (64 MiB — stb 는 int 길이), 디코드 전 stbi_info 로 헤더의 가로 · 세로 (4096) — 넘으면 OutOfRange.
  4096² × RGBA = 64 MiB 가 한 이미지의 최대 메모리. 실패는 지금처럼 그 스프라이트만 마젠타 (AssetManager).

**왜**

- release-gates v0.6 행의 P7 (악성 PNG). 작은 파일이 거대한 크기를 적는 압축 폭탄: stb 자신은 1 GiB 넘는 것만 막아, 16000² (1 GB) 를
  적은 PNG 하나가 Worker 에서 1 GB 를 잡을 수 있었다. 24 P7 의 "디코드 4096² 상한" 은 [계획 v0.23] 이었다 — 출시 기준이라 당겼다 (퍼즈는 그대로 RH-23-1).

**검증**

- test_image "huge size is refused before decode": IHDR + 빈 IDAT 의 16000² PNG = OutOfRange (처음 판은 IDAT 이 없어 stb 의 머리 훑기가
  실패해 디코드 쪽 ParseError 로 갔다 — stb 는 첫 IDAT 까지 훑는다), 4096 × 1 받음 · 4097 × 1 거절, 64 MiB 넘는 파일은 읽기 전 거절.
- Windows MSVC Debug 빌드 · 전체 ctest 78 / 78 통과 (경고 0 줄).

**남은 일**

- 퍼즈 · 픽스처 말뭉치 (RH-23-1 v0.23). 아틀라스보다 큰 스프라이트는 지금처럼 "가득" 마젠타.

## 2026-11-04 — v0.6 NG-02: Asset Group — assets/groups.json · .meta labels · 빌드 보고 (A7 · A8)

**무엇을**

- .meta 선택 키 labels ([a-z0-9_-] 1 ~ 32, 16 개, 정렬 · 겹침 없음 — 없으면 .meta 바이트 그대로). AssetEntry.labels = 사본들의 라벨 합.
- core/asset/AssetGroups: assets/groups.json {"groups": [{name, include: [glob · "label:<라벨>"]}]} (A7 — 모양 · 이름 · 겹침 · include),
  assets/ 기준 glob (* 폴더 안 · ** 폴더 여럿 · ?), materialAssetIds (정적 참조), summarizeAssetUsage (그룹마다 개수 · 크기, 고르는 것
  없는 include 경고, A8 어디서도 부르지 않는 에셋 — 경고 하나). groups.json 은 에셋이 아니다 (훑기 · 가져오기 · 패키지가 건너뛴다).
- 프로젝트 검사 (validateProject 만 — 게임 열기는 막지 않는다): A7 · A8 · 그룹 줄. sbx build: groups.json 오류면 멈춤, 보고 (그룹마다 ·
  부르지 않는 에셋 — 그래도 싣는다). Export Profile 의 assetGroups 는 있는 그룹만 (ExportCheck.groups — 패키지 프로필을 파일과 견줄
  때는 groups.json 이 없어 보지 않는다). 푼 패키지의 검사 (toolFiles = false — sbx check <패키지>) 는 groups.json 을 싣지 않았으므로
  그룹 · A8 · 프로필의 그룹 이름을 보지 않는다 (처음 판은 패키지 검사에 A8 · P10 이 섞였다 — project_assets 가 잡았다).
- 이 커밋에 NG-08 (6fd3cc4) 파일의 clang-format 정리도 들었다 (동작 변화 없음).

**왜**

- 등록부 NG-02 (ADR-0097 2, 2차 감사 4.2) — 스크립트가 이름으로 만드는 참조는 따라갈 수 없어 선언이 필요하고, 쓰지 않는 에셋을 알 길이
  없었다. v0.6 범위는 그룹 · 라벨 · 보고 — 패키지는 지금처럼 모든 에셋을 싣는다 (그룹만 싣기 · 원격 묶음은 RT-08-4).

**검증**

- test_asset_groups 4 (labels · glob 9 · A7 12 · 프로젝트 그룹 · 크기 · A8 · groups.json 은 에셋 아님), test_game_package "Asset Group"
  (보고 · 싣기 · 검증 · validateProject · 푼 패키지 검사는 그룹 · A8 없음 · 프로필 그룹 · 깨진 groups.json 은 빌드만 멈춤),
  test_export_profile (있는 · 없는 · 보지 않는 그룹), project_assets (가져온 뒤 A8 경고 하나 → groups.json → 경고 0 · 그룹 줄 · 빌드 보고 ·
  패키지 검사 경고 0).
- 실행: sbx new → assets/enemies/slime.png · misc/old.png · groups.json → sbx asset import (2) → sbx check "그룹 enemies — 1 개 · 75 바이트"
  + A8 (old.png) rc 0 → sbx build 보고 "에셋 그룹 enemies — 1 개 · 75 바이트" · 부르지 않는 에셋 1 경고.
- Windows MSVC Debug 빌드 · 전체 ctest 78 / 78 통과 (경고 0 줄).

**남은 일**

- 그룹으로 고른 것만 싣기 · 원격 묶음 · 실행 중 그룹 밖 이름 진단 (스크립트 에셋 API) — RT-08-4. Asset Browser 의 라벨 편집 (ST-06-3).
- v0.6 의 태스크는 끝났다 — 0.6.0 출시 (버전 · 출시 노트: 프로토콜 16 · .sbc 10 · .sbpkg 3 · index profile · 더 새 세이브 거절).

## 2026-11-04 — v0.6 NG-08: Export Profile — export/<이름>.json 검사 P10 · sbx build --profile · 다른 플랫폼 경고

**무엇을**

- core/project/ExportProfile: export/<이름>.json {platform (windows · linux · macos), arch (x64 · arm64), renderBackends (d3d12 · vulkan ·
  metal — 하나 이상, 앞 = 먼저), assetGroups?}. 오류 = 모양 · 모르는 키 · 플랫폼이 낼 수 없는 백엔드 · 없는 Asset Group (NG-02 전), 경고 =
  실기 기록 없는 대상 "미검증" (verifiedTargets — docs/qa/MANUAL-QA.md 에 통과 기록이 없어 비었다) · .json 아닌 파일. hostTarget (전처리기).
- 프로젝트 검사 (validateProject — sbx check · doctor) 가 export/ 를 모두 본다 (P10, "Export Profile: N"). openProject 는 보지 않는다 —
  내보내기 설정이 게임 실행을 막지 않게.
- 패키지: BuildHooks → BuildOptions {profile, beforeRead, afterRead}. --profile = 그 프로필만 검사 (없음 NotFound · 오류 = 만들지 않음),
  파일을 스냅숏에 싣고 index 선택 키 profile {name, platform, arch, renderBackends}. 형식 번호와 무관 (옛 엔진은 모르는 키를 지나친다 —
  형식 2 그대로). 읽을 때 그 파일이 있어야 하고, 파일을 볼 때 프로필을 다시 검사해 대상이 같아야 한다 (index 만 고친 패키지 거절).
- 다른 플랫폼 · 아키텍처에서 열면 경고 (package::profileHostWarning — sbx check <패키지> · WorldSource → 서버 · 클라이언트 로그). 막지 않는다.

**왜**

- 등록부 NG-08 (ADR-0097 6, 2차 감사 4.8) — 제작자가 어느 대상을 내보내는지 적을 곳이 없었고, 검증되지 않은 플랫폼을 알 길이 없었다.

**검증**

- test_export_profile 4 (대상 · 미검증 경고 · 오류 17 · 왕복 · 폴더 · hostTarget), test_game_package "Export Profile" (프로필 없는 빌드 = 같은
  digest · P10 · --profile · 고친 대상 · 없는 파일 · 없는 · 오류 프로필 · 다른 플랫폼 경고), test_sbx_options build.
- 실행: sbx new → export/win.json · mac.json (vulkan — P10 오류 rc 1) → mac 을 metal 로 → build --profile win · mac (미검증 경고) · nope
  (NotFound rc 2) → sbx check mac.sbpkg "이 패키지는 macos-arm64 용으로 내보냈다 … 지금 windows-x64" → SandboxServer --world mac.sbpkg
  --ticks 2 --exit 가 같은 경고 (warn) 로 tick 2.
- Windows MSVC Debug 빌드 · 전체 ctest 78 / 78 통과 (경고 0 줄).

**남은 일**

- textureMaxSize · 플랫폼별 텍스처 변환 · 압축 (측정 뒤), Studio 빌드 화면의 프로필 고르기 (v0.8), 실기 QA 기록이 생기면 verifiedTargets.
- 0.6.0 출시 노트에: .sbpkg index profile 선택 키.

## 2026-11-04 — v0.6 RT-06-12: 비동기 에셋 로드 — 로드 순서 무관 표시 확인

**무엇을**

- AssetManager 의 비동기 로드 (requestSprite → 바로 SpriteId · 흰색 자리, Worker 디코드, 프레임 예산 업로드, 같은 경로 = 같은 id) 는
  Phase 8A 에 있었다. 등록부의 완료 조건 "로드 순서 무관 표시" 를 GPU 테스트로 묶었다 — 코드 변경 없음.
- test_sprites "load order does not change the picture": 빨강 6×6 · 초록 8×8 · 파랑 4×4 PNG 를 앞 · 뒤 차례로 요청 (JobSystem 2 · 업로드
  예산 1 바이트 = 프레임마다 하나라 아틀라스 자리가 다르다) → 셋 다 Ready → 같은 RenderWorld 의 두 그림이 바이트까지 같다.

**왜**

- 등록부 RT-06-12 (v0.6, P2) — RT-08-4 (스트리밍 · 메모리 예산) 의 앞 단계. 순서에 따라 그림이 바뀌면 스트리밍이 결정적 화면을 깬다.

**검증**

- Windows MSVC Debug 빌드 · 전체 ctest 통과 (render_tests_warp 포함). 처음 판은 stats().ready 가 내장 자리 (흰색 · 마젠타) 를 세어 5 ≠ 3
  — 요청한 id 마다 state == Ready 로 바꿨다.

**남은 일**

- 해제 · refcount · 핫 리로드 · 디스크 캐시는 RT-08-4 (v0.8) 와 06 7.4 의 [계획].

## 2026-11-04 — v0.6 NG-04 (2): 세이브 게임 버전 마이그레이션 — migrations · 체인 · 백업 · 더 새 세이브 거절 (NG-04 끝)

**무엇을**

- 매니페스트 migrations [{from, to, system}] (schemaVersion 3 의 선택 키 — network 처럼 번호를 올리지 않음): SemVer from < to, 같은 from 없음,
  system = 스크립트 시스템 id, from 순으로 기록 (모양 P1 · 버전 P3). 프로젝트 검사 P9: 시스템이 없거나 onMigrate 가 없음 (오류) · to 가 게임 버전 뒤 (경고).
- core/scenarios/SaveMigration: planSaveMigration (같음 · 더 새 세이브 VersionMismatch · 옛 세이브 + 단계 없음 = 알림 (지금까지) · 체인 — 빠진 ·
  넘어가는 단계 NotFound) · backupSave (<이름>.bak-<세이브 버전> 재귀 복사 · 처음 것을 덮지 않음) · applyMigration (단계마다 onMigrate).
- 서버의 세이브 불러오기 (ServerHost WorldOp Load): 게임 버전이 다르면 계획 → (단계가 있으면) 백업 → 열기 → 단계 적용 → 바꿔 끼우기. 실패하면 연 월드를
  버린다 (지금 월드 · 세이브 파일 그대로). 버전이 SemVer 가 아닌 옛 세이브는 지금까지처럼 열고 알린다. ServerHostDesc.migrations (setGameProject).

**왜**

- ADR-0098 2 · 2차 감사 SG-09 — 게임이 0.1 → 0.2 로 바뀌면 세이브를 옮기는 길이 없었고, 더 새 게임의 세이브를 옛 게임이 조용히 열었다.

**검증**

- test_save_migration (계획 7 경우 · 백업 3 경우), test_game_project (migrations 왕복 · 오류 8 · P9 4), test_script_callbacks (체인 · 실패 단계 이름 ·
  같은 세이브 두 번 + 같은 체인 = 같은 해시, 10 틱 뒤도), test_world_ops (더 새 세이브 거절 · 빠진 단계 = 세이브 파일 · 백업 없음).
- Windows MSVC Debug 빌드 · 전체 ctest 78 / 78 통과 (경고 0 줄).
- 바로잡기: 앞 항목 (project_own_png 가 "돌지 않았다") 은 CI 시간만 보고 한 추정이었다 — 고친 판도 "OK" 줄과 함께 0.21 ~ 0.55 초로 통과한다 (Linux
  Release + lavapipe 는 그만큼 빠르다). 앞 판이 돌았는지는 확인할 수 없다. "OK" 줄 통과 조건은 그대로 둔다 (실제로 돈 것을 보장).

**남은 일**

- 서버 시작 (--world <프로젝트>) 의 시작 월드는 프로젝트의 것이라 마이그레이션하지 않는다. 클라이언트 단독 (로컬) 세션의 불러오기도 같은 ServerHost 길.
- 0.6.0 출시 노트에: 프로토콜 16 · .sbc 10 · .sbpkg 3 · 더 새 게임의 세이브 거절.

---

## 2026-11-04 — v0.6 NG-04 (1): 스크립트 onMigrate — 세이브 마이그레이션 콜백 (.sbc 형식 10)

**무엇을**

- defineSystem 의 새 콜백 onMigrate(ctx) (server 도메인): 콜백 표 (Active, v0.6, 서버 Capability 묶음) · 검사기 (onMigrate 만 있는 시스템도 된다 ·
  client 시스템은 S426) · 코드 생성 · 바이트코드 시스템 표 (형식 9 → 10 — 옛 형식은 다시 컴파일) · 검증기 · 덤프 (있을 때만) · SDK d.ts · sbx check 요약.
- ScriptSystemAdapter::runMigration(world, tick, id) · SimulationWorld::runScriptMigration(id) — 단계 밖에서 한 번 (틱 연료 하나 · 트랩 정책 그대로 —
  트랩 · 연료면 쓰기를 버리고 오류), 구조 변경까지 적용, 틱은 진행하지 않는다. 틱 · 17d 에서는 부르지 않는다.
- SDK 다시 만듦 (sdk/ · samples 셋 — onMigrate 두 줄).

**왜**

- NG-04 (ADR-0098 2) 의 실행 길 — 게임 버전이 바뀐 세이브를 게임 스크립트가 결정적으로 고친다. 어느 세이브에 언제 부르나는 (2) 에서.

**검증**

- test_script_callbacks "onMigrate": 검사기 · 형식 10 왕복 · 틱에는 부르지 않음 (다른 콜백이 더한 값 그대로) · 한 번 (+100 · 틱 그대로) · 트랩이면 오류와 쓰기
  버림 · 없는 · onMigrate 없는 시스템 오류. test_runtime_contract (Active 여섯) · test_script_systems (메서드 목록 문장) 갱신.
- 처음 판의 실수: 시험 스크립트에 i32 타입 (S401 — 쓸 수 없는 이름), 같은 팩의 다른 시스템이 값을 더한 것을 기준선 없이 비교 → 고침.
- Windows MSVC Debug 빌드 · 전체 ctest 78 / 78 통과 (경고 0 줄).

**남은 일**

- NG-04 (2): 매니페스트 migrations [{from, to, system}] · 세이브의 게임 버전과 견줘 체인 · 빠진 단계 거절 · 더 새 게임의 세이브 거절 · 적용 전 백업 ·
  실패면 원본 그대로 — 서버의 세이브 불러오기에. (3) E2E.
- .sbc 형식 번호: M6-T4 (줄 표) 는 이제 11.

---

## 2026-11-04 — v0.6 NG-14: 시뮬레이션 해시 · 표시 digest 분리 — 프로토콜 16, 표시만 다르면 접속 + 경고

**무엇을**

- 콘텐츠 로더가 팩마다 presentation/** 의 지문 (PackInfo.presentationDigest — FNV-1a64, 상대 경로 순 · 링크 건너뜀) 을 남긴다 (contentHash 밖 그대로).
- scenario::presentationDigest(content, projectDir) — 팩마다 (로드 순) id · 지문 + 프로젝트 에셋 (경로 · id · SHA-256 · id 없는 원본). openWorldSource 가
  WorldSource.presentationDigest 로.
- 프로토콜 15 → 16: Auth · Welcome 끝에 presentationDigest u64. 서버 (SandboxServer · LocalServerHost) 는 ServerHostDesc 로 받아 Welcome 에 싣고, Auth 의
  값이 다르면 기록만 (info) 하고 들여보낸다. 클라이언트 (NetworkSession) 는 로컬이면 서버와 같은 값, 원격이면 자기 콘텐츠 (프로젝트 없음) 의 값을 보내고,
  Welcome 과 다르면 경고 "보이는 것이 서버와 다를 수 있습니다" · presentationMismatch(). contentHash 가 다르면 지금처럼 거절.

**왜**

- 2차 감사 SG-05 · ADR-0097 5 — 다른 그림 · 머티리얼을 가진 클라이언트가 조용히 다른 화면을 봤다 (M6-T9 로 게임이 자기 그림을 갖게 되어 원격 클라이언트는
  asset: 참조가 마젠타). 시뮬레이션이 같으면 막을 이유는 없고, 알려야 한다.

**검증**

- test_messages: 프로토콜 16 · Auth · Welcome 왕복. test_network_session: 원격 — 서버와 같은 digest = 경고 없음, 다른 digest = 들어가고 플래그.
  test_pack_materials: digest 가 presentation 의 아무 파일 · 같은 id 다른 그림에 바뀌고 contentHash 는 그대로, 프로젝트 없는 값은 다르다.
- Windows MSVC Debug 빌드 · 전체 ctest 78 / 78 통과 (경고 0 줄).

**남은 일**

- 원격 클라이언트가 게임 패키지 (그림) 를 받는 길 — 지금은 경고만 (패키지 배포 · Player 는 v0.8 NG-03 · v0.15).
- 0.5 (프로토콜 15) 와는 접속하지 않는다 — 다음 출시 노트 (0.6.0) 에 적는다.

---

## 2026-11-04 — 시험 고침: project_own_png 가 Linux CI 에서 실제로 돌지 않았다 (명령줄 목록이 갈라짐) · 통과 = "OK" 줄

**무엇을**

- project_own_png: CLIENT_CMD 를 세미콜론 목록 (`xvfb-run;-a;-s;…;SandboxClient`) 으로 -D 에 넘겼더니 add_test 가 목록을 따로 인자로 갈라
  cmake 가 스크립트를 돌리지 않고 0 으로 끝났다 — CI 에서 "통과 0.26 · 0.82 초" (만들기 + 빌드 + 150 프레임 창이 그 시간에 될 수 없다).
  XVFB · CLIENT 를 따로 받고 명령 목록은 스크립트 안에서 만든다. 스크립트 끝에 "project_own_png OK", CTest 는 PASS_REGULAR_EXPRESSION 으로 그 줄만 통과로.
- project_assets 에도 같은 "OK" 줄 · 통과 조건 (보험 — CI 의 0.32 · 1.49 초는 Release 에서 그럴 만하지만).

**왜**

- 57a3cb5 의 CI 기록을 읽다가 시간이 맞지 않아 찾았다. 실행하지 않은 시험이 통과로 보였다 — 고치기 전까지 Linux 의 자기 PNG E2E 는 확인된 적이 없다.

**검증**

- 고친 스크립트를 이 PC 의 실제 창으로: "에셋: … 프로젝트 파일 1 (준비 1 · 실패 0)" · "project_own_png OK". project_assets 통과 (5.7 초).
- Linux 에서의 실제 실행은 이 커밋의 CI 에서 처음 — 결과를 다음 항목에 적는다.

**남은 일**

- 다른 cmake -P 시험에도 "OK" 줄을 둘지 — 지금 CI 시간으로는 모두 실제로 돈다 (tech_alpha_e2e 72 초 · release_bundle 13 초 …).

---

## 2026-11-04 — v0.6 NG-01: 빌드 스냅숏 — 검사한 것 = 실은 것, 빌드 중 바뀐 파일 거절, 옛 출력 · 임시 정리

**무엇을**

- buildPackage (core/package): 입력 파일을 한 번 읽은 바이트가 이 빌드의 입력 (스냅숏).
  1. 그 바이트로 만든 패키지를 읽는 쪽 규칙으로 검증 (verifyBytes — index · SHA-256 · 팩 · 에셋 요약; verifyPackage · extractPackage 와 같은 함수로
     합침) — 훑은 뒤 · 읽기 전에 바뀐 에셋도 여기서 걸린다.
  2. 그 바이트만 임시 폴더 (.sbx-build-* — 범위를 벗어나면 지운다) 에 풀어 openProject (toolFiles 끔) — 첫 검사는 디스크에서 따로 읽었으므로,
     검사와 읽기 사이의 고침이 검사 안 된 채 실리던 틈을 막는다.
  3. 쓰기 직전 원본을 다시 해시 — 다르면 "빌드 중 바뀐 파일 '<경로>'" (옛 출력은 그대로 — 아직 쓰지 않았다).
- BuildHooks {beforeRead, afterRead} (시험 — 그 사이의 편집 흉내 · Studio 진행 표시).
- io::writeFileAtomic: 쓰기 실패에도 반쯤 쓴 .tmp 를 지운다 (지금까지는 이름 바꾸기 실패 때만).

**왜**

- 2차 감사 4.1 · ADR-0097 1 — 빌드가 파일을 두 번 (검사 · 싣기) 따로 읽어 그 사이의 저장이 검사 안 된 내용으로 실릴 수 있었다.

**검증**

- test_game_package "빌드 스냅숏": 읽은 뒤 저장 → 바뀐 파일 이름 · 옛 출력 바이트 그대로 · .tmp 없음, 검사와 읽기 사이 콘텐츠 깨뜨림 → 실을 내용 검사 실패,
  훑은 뒤 에셋 바꿈 → 만든 패키지 검증 실패, 바뀌지 않으면 만든다 · 임시 폴더 안 남음. 같은 바이트 (기존 시험) · tech_alpha_e2e · sample_stash ·
  project_reproduce 그대로.
- 비용 (14 7.16): sbx build 가 검사 한 번만큼 늘었다 (Debug — stdlib_tour ~ 120 ms, mana_regen ~ 400 ms). 바꾸기 전 실행 파일은 남기지 않아 sbx check 로 추정.
- Windows MSVC Debug 빌드 · 전체 ctest 78 / 78 통과 (경고 0 줄).

**남은 일**

- v0.6: NG-02 Asset Group · NG-14 해시 분리 · NG-08 Export Profile · NG-04 SaveGame · RT-06-12.
- 큰 프로젝트 · Release 의 빌드 시간은 M6-T3 (빌드 화면) 전에 다시 잰다.

---

## 2026-11-04 — v0.6 M6-T9 (2): 게임의 자기 머티리얼 · 에셋을 클라이언트가 그린다 — asset:<id> · 팩 materials.json · A6 (M6-T9 끝)

**무엇을**

- 팩 presentation/materials.json (클라 전용 — 로더가 원문만 PackInfo.materials 에, contentHash 밖): 엔진 머티리얼 위에 팩 로드 차례로 (같은 이름은
  뒤가 이긴다). sprite = "asset:<id>" (core/asset 색인 → 프로젝트 파일, 옮겨도 그대로) · "assets/…" (프로젝트 기준, 대소문자 그대로) · 그 밖 (엔진 루트).
- render: AssetManager::requestSpriteFile(key, 파일) — 루트 밖 파일을 대소문자 그대로 연다 (requestSprite 는 정규화한 소문자 경로 — 06 9장, Linux 에서
  대소문자 섞인 이름을 못 찾는다). "project:" 이름공간, 빈 파일 = 실패 (마젠타), stats files · filesReady · filesFailed. MaterialLibrary 에 SpriteResolver.
  render 는 core 를 모른다 — 풀이는 apps/client/presentation/PackMaterials.
- LocalServerHost::projectDir (패키지면 푼 폴더) → NetworkSession (로컬) 이 팩 머티리얼을 읽는다. 창 클라이언트가 끝날 때 "에셋: … 프로젝트 파일 N
  (준비 · 실패)".
- 프로젝트 검사 A6: 팩 materials.json 이 부르는 없는 id · 파일 (대소문자 다름 · 밖 포함) = 오류 (빌드를 막는다 — 받는 쪽은 마젠타), 읽지 못하는 문서 = 경고.

**왜**

- M6-T9 완료 기준 "자기 PNG 를 넣은 게임이 다른 폴더 · 빈 캐시에서 보인다" (v0.6, ADR-0090 4 · 5).

**검증**

- test_pack_materials: 풀이 (id · 경로 · 없는 id · 밖 · 엔진 · 프로젝트 없음 · 이름 바꾼 뒤 id 그대로), 팩이 엔진 것을 덮음, 깨진 문서 경고, 로컬 세션
  (프로젝트 · 형식 3 패키지). test_sprites "project file" (WARP — 대소문자 섞인 파일 Ready · 같은 key · 이름공간 · 빈 경로 Failed · 머티리얼 풀이로 빨간 픽셀).
  test_asset_database A6. 처음 판은 시험 프로젝트를 엔진 0.6 범위로 만들어 (지금 엔진 0.5) 세션이 열리지 않았다 → 0.1.
- 실제 창 (이 PC — Win32 · D3D12): tests/project/project_own_png.cmake 를 SandboxClient 를 직접 주어 돌림 — A 프로젝트 → 패키지만 다른 폴더 → 빈 설정 ·
  캐시 · 임시 폴더로 열어 "에셋: 스프라이트 6 · 준비 6 · 실패 0 · 프로젝트 파일 1 (준비 1 · 실패 0)", "팩 머티리얼 1 개". CTest project_own_png 는 Linux
  (Xvfb + lavapipe) 에서만 등록 — Windows CI 는 창 시험이 없다.
- check_includes 0 위반. Windows MSVC Debug 빌드 · 전체 ctest 78 / 78 통과 (경고 0 줄).

**남은 일**

- v0.6 의 나머지: NG-01 빌드 스냅숏 · NG-02 Asset Group · NG-14 해시 분리 · NG-08 Export Profile · NG-04 SaveGame · RT-06-12 비동기 로드.
- 원격 접속 (--connect) 은 프로젝트 파일이 없어 asset: 참조가 마젠타 — 표시 digest (NG-14) · 패키지 받기와 함께.
- PNG 디코드 크기 상한 (4096²) 은 아직 없다 — 24 P7 [계획 v0.23 RH-23-1].

---

## 2026-11-03 — v0.6 M6-T9 (1): sbx asset import · newid · 게임 패키지 형식 3 (프로젝트 에셋 싣기)

**무엇을**

- sbx asset import <프로젝트> (id 없는 원본마다 .meta — 겹치지 않는 새 id) · sbx asset newid <프로젝트> <assets/경로> (복제본에 새 id — A3 고침).
  끝에 훑기 요약 · 문제.
- .sbpkg 형식 3: index "assets" [{path, id, sha256}] (원본마다 — 같은 id 사본도, 경로 순), 원본 · .meta 를 files 에 싣는다. 에셋이 없는 게임은 형식 2 그대로
  (0.5 엔진도 열고 바이트 · digest 같음 — 샘플 · tech_alpha_e2e 그대로). 읽을 때 목록 모양 · files 와 sha256 · .meta 있음 · 같은 id = 같은 내용 ·
  assets/ 아래 몰래 실은 파일 없음, 파일을 볼 때 (검증 · 풀기) .meta 의 id 와 목록을 견줌. 빌드는 훑기 오류 (A3 · A5) · id 없는 원본 (A1 · A2) 이면 거절,
  짝 없는 .meta (A4) 는 싣지 않는다.

**왜**

- M6-T9 의 첫 조각 — A 가 그린 그림이 패키지로 B 에게 간다 (ADR-0090 5). 받는 쪽이 id 로 찾으려면 실린 에셋마다 id 가 있어야 한다.

**검증**

- test_game_package (형식 2 · 3, 거절 · 사본 · 짝 없음 · 읽기 · 검증 · 풀기 · 같은 바이트 · 목록 id 변조 · A3, 형식 4 = VersionMismatch) ·
  test_sbx_options (asset 인자) · CTest project_assets (sbx 흐름 끝까지 — 서버가 형식 3 패키지로 돈다). 처음 판은 빈 프로젝트로 서버를 돌려
  (일시정지라 틱이 안 감) 시간 초과 → ecosystem_small 템플릿으로.
- Windows MSVC Debug 빌드 (경고 0 줄) · 전체 ctest 78 / 78 통과. 앞 커밋 2db7335 의 CI: Windows (링크 갈래가 실제로 도는 러너) · macOS · Linux GCC · Clang · ASan 다섯 잡 모두 통과.

**남은 일**

- M6-T9 (2): 클라이언트 에셋 루트 차례 (패키지 → 프로젝트 → 엔진) · "asset:<id>" 참조 · 콘텐츠가 부르는 에셋 누락 검사 · 자기 PNG 게임 E2E.

---

## 2026-11-03 — v0.6 NG-12 고침: 에셋 훑기가 링크를 경로로 풀던 것 · 시험의 복사 루프 (CI 8c1e11a 실패)

**무엇을**

- core/asset/AssetDatabase: 상대 경로를 fs::relative 대신 lexically_relative 로. fs::relative 는 심볼릭 링크를 풀어 "assets/../secret.txt" 가 됐고
  (A5 가 "assets/link.png" 로 나오지 않음), 반복자와 같은 error_code 를 덮어 훑기를 조용히 멈출 수 있었다.
- test_asset_database: `for (const std::string bad : {...})` → `const std::string&` (GCC · Clang -Wrange-loop-construct, CI -Werror).

**왜**

- CI run 41619619020 (8c1e11a) 다섯 잡 실패 — Linux · macOS 는 컴파일 (-Werror), Windows 는 링크 갈래 (CI 러너는 링크를 만들 수 있다 — 로컬은 권한이 없어
  건너뛰었다). 로컬 빌드는 경고를 오류로 다루지 않아 잡지 못했다.

**검증**

- Windows MSVC Debug 빌드 · unit_project 통과 (로컬은 링크 갈래가 여전히 건너뜀 — CI 가 본다).

**남은 일**

- 로컬에서도 경고 = 오류로 빌드하는 길 (프리셋 · 스크립트) — 같은 실수를 미리 잡게.

---

## 2026-11-03 — v0.6 NG-12: 에셋 id 충돌 정책 — core/asset/AssetDatabase (.meta · 훑기 · 가져오기 · 새 id)

**무엇을**

- 새 모듈 core/asset/AssetDatabase (ADR-0090 3 의 자리 — UI · 렌더 모름, 시뮬레이션 밖):
  - .meta = {"id": 32 hex (128 비트), "importer", "settings"} — 읽기 (모르는 키 · 모양 거절) · 정규형 쓰기 (같은 meta = 같은 바이트).
  - scanProjectAssets (읽기만): <프로젝트>/assets 를 훑어 id → 경로 · SHA-256 · 크기 색인. 같은 id · 같은 내용 = 하나 (사본 목록), 같은 id · 다른
    내용 = 오류 A3 (두 경로를 보여 주고 고르지 않음), .meta 없음 A2 · 깨짐 A1 = id 없는 에셋 (경고 — 경로 해시 id 로 돌아가지 않음), 짝 없는 .meta A4,
    경로 (P4 규칙) · 64 MiB · 링크 · 개수 · 대소문자 A5.
  - importAssets: id 없는 원본마다 겹치지 않는 새 id (이미 쓰인 · 짝 없는 .meta 의 id 를 피함). assignNewAssetId: 복제본에 새 id (importer · settings 그대로).
- 프로젝트 검사 (validateProject — sbx check · doctor) 가 assets/ 가 있으면 A1 ~ A5 를 붙이고, sbx check 가 "에셋: id N · id 없음 M".

**왜**

- 2차 감사 4.11 · ADR-0097 3 — M6-T9 가 제작자 에셋을 패키지에 담기 전에, 복사한 .meta 로 생긴 같은 id 를 빌드 순서가 조용히 고르지 않게.

**검증**

- test_asset_database 6 케이스 (78 단언): 형식 왕복 · 거절, 사본, 충돌 → 새 id 로 고침, 없음 · 깨짐 → 가져오기, 짝 없음 · 경로 · 대소문자 · 링크
  (Windows 에서는 대소문자 · 링크 갈래가 건너뜀 — MESSAGE), 프로젝트 검사.
- check_includes 0 위반 (core/asset 은 render · UI 를 include 하지 않는다). Windows MSVC Debug 빌드 · 전체 ctest 77 / 77 통과.

**남은 일**

- M6-T9 — 가져오기 명령 (sbx · Studio) · 복제 자동 감지 · .sbpkg 형식 3 (에셋 싣기 · pkg:<name>/ 이름공간) · 클라이언트 에셋 루트 차례 · "asset:<id>" 참조.

---

## 2026-11-03 — v0.6 NG-13: 경로 정책 — 대소문자만 다른 경로 거절 · sbx build 의 심볼릭 링크 거절

**무엇을**

- project::findCaseConflict (core/project/GameProject): 경로의 앞 마디마다 ASCII 소문자로 견줘 대소문자만 다른 파일 · 폴더 (파일과 폴더가 한 이름도)
  를 찾는다. sbx build (buildPackage) · 팩 스냅숏 (snapshotPack — 설치 · digest) · 패키지 index 읽기 (readPackageIndex) 가 거절한다.
- buildPackage 의 addTree: 심볼릭 링크를 따라가지 않고 거절 — 프로젝트 안의 링크가 밖의 파일을 패키지에 싣지 않게 (24 P6). 팩 스냅숏은 전부터 거절했다.
- 조사로 확인한 것 (바꾸지 않음): 기존 P4 (checkRelativePath) 가 이미 ASCII [A-Za-z0-9_.-] · "/" · 200 바이트 · ".." · 끝 "." · Windows 예약 이름을
  거절한다 — ASCII 만 받으니 NFC 문제는 생기지 않는다 (비 ASCII 이름을 받을 때 NFC 를 함께 [계획]). 길이는 2차 감사 4.12 의 240 대신 기존 200 그대로.

**왜**

- 2차 감사 SG-11 · NG-13 (ADR-0097 4): Linux 에서 만든 패키지 · 팩이 Windows · macOS 에서 파일을 잃거나 폴더가 합쳐진다. M6-T9 (프로젝트 에셋) 이
  제작자 파일을 패키지에 담기 전에 막아야 한다.

**검증**

- test_game_project: findCaseConflict — 같은 철자 · 다른 이름 괜찮음, 파일 · 폴더 · 파일과 폴더 충돌, 보여 주는 문장.
- test_game_package: 대소문자 두 파일 · 밖을 가리키는 링크로 빌드 실패 → 고치면 빌드. Windows (NTFS — 대소문자 안 가름, 링크 권한 없음) 에서는 두 갈래가
  건너뛰고 MESSAGE 를 남겼다 (실행 확인) — Linux CI 가 실제로 돈다.
- Windows MSVC Debug 빌드 · 전체 ctest 77 / 77 통과.
- 덧붙여 찾은 것: doctest --success 로 돌리면 시험 도우미의 REQUIRE_MESSAGE(x.has_value(), x.error().describe()) 가 성공일 때도 메시지를 만들어
  std::expected 단언에 걸린다 (기존 — ctest 는 --success 를 쓰지 않아 영향 없음). 이번에 고치지 않았다.

**남은 일**

- NG-12 에셋 id 충돌 정책 → M6-T9.

---

## 2026-11-03 — v0.5 M7-T5: 버전 종료 0.5.0 (Technical Alpha) — 기준 판정 · 릴리스 노트 · 제품 버전

**무엇을**

- docs/releases/v0.5.0.md: 들어간 것 (M1 · M2 · M8 · M7-T6 · 문서 · 계획), 호환 번호 (프로토콜 14 → 15 — 0.4 와 접속 안 함, .sbc 5 → 9, Host API 지문,
  kSimVersion · 세이브 · 패키지 · 잠금 · 리플레이 그대로), release-gates v0.5 행 판정 (항목마다 시험 이름), 처음 계획 (20 13.1) 의 done · deferred ·
  removed 와 새 목표 버전, 알려진 문제, 데모 · 재현 명령.
- CMake project VERSION 0.5.0. README · docs/README · 18 · 23 · roadmap (README · releases · task-registry · versioning) · VERSION-MIGRATION-MATRIX 의
  지금 · 다음 줄.

**왜**

- ADR-0096 으로 v0.5 를 Technical Alpha 로 줄였고, 그 목표 (CLI 게임이 다른 환경에서 같은 해시) 를 M7-T6 이 시험으로 보였다.

**검증**

- 판정의 근거 시험 이름은 tests/ 에 파일이 있는지 확인. 골든 · 콘텐츠: `git diff 637be03..HEAD -- tests/golden content` 비어 있음 (데모 해시 그대로).
- Windows MSVC Debug 빌드 · 전체 ctest 77 / 77 통과 (server_version · client_version 이 "0.5.0", release_bundle · tech_alpha_e2e 의 zip 이름).
- CI: 앞 커밋 (564c8d5 · f40558c) run 41606261977 — 이 커밋 시점에 macOS · Linux GCC 통과, 나머지 셋은 진행 중 (push 는 그 결과 뒤).

**남은 일**

- 다음 버전 v0.6 (에셋 · 패키지 · SaveGame 기반) — NG-12 · NG-13 → M6-T9, NG-04. 트랙 A 병렬 M3-T1 (v0.7).

---

## 2026-11-03 — v0.5 M7-T6: Technical Alpha A → B E2E (CTest tech_alpha_e2e) · 패키지 검사에서 P6 끔

**무엇을**

- CTest tech_alpha_e2e (tests/project/tech_alpha_e2e.cmake): 만든 사람 A 의 프로젝트 (samples/stash — 스크립트 + 의존 패키지 inventory) 를 빈 사용자
  폴더로 복사 · sbx install · sbx test · 헤드리스 서버 자동 플레이 (결과 줄 = 기준, WorldHash 포함) · sbx build → .sbpkg 와 자동 플레이 대본만 건네고
  A 를 지운다. B 는 배포 묶음 (make_release zip) 의 엔진을 다른 폴더에 풀고 설정 · 캐시 · 보고 · 임시 폴더를 새로, 작업 폴더도 따로 →
  sbx check (digest = A, 오류 · 경고 0) · 서버 · 로컬 플레이가 같은 결과 줄 · 패키지는 B 의 임시 폴더에 풀림 · B 의 팩 캐시는 비어 있음 ·
  한 바이트 덧붙인 패키지 거절.
- 시험이 찾은 결함: 패키지를 검사 · 열면 P6 ("스크립트가 있는데 SDK 선언이 없다 — IDE 자동 완성용") 가 늘 나왔다 — 패키지는 sdk/ 를 싣지 않으니
  받는 사람이 고칠 수 없는 경고. project::ValidateOptions{toolFiles} 를 validateProject · openProject 에 더하고, sbx check (.sbpkg) ·
  sbx doctor (패키지) · 서버 · 클라이언트의 패키지 열기 (WorldSource) 가 끈다. 프로젝트 폴더는 그대로.

**왜**

- v0.5 Technical Alpha 의 목표 (roadmap/releases v0.5) — 기존 시험은 조각만 봤다 (sample_stash: 같은 엔진 · 같은 PC 의 다른 폴더,
  release_bundle: 저장소 샘플, project_reproduce: digest). "패키지 파일 하나 + 배포 엔진 + 빈 사용자 환경 → 같은 해시" 를 한 번에 보는 시험이 없었다.

**검증**

- tech_alpha_e2e 통과 (결과 줄 "게임 없음 · tick 900 · hash 0xaf95ab21bf58d0cb" 가 A 프로젝트 = B 서버 = B 로컬 플레이). 첫 실행은 P6 로 실패 → 위 고침.
- test_game_project: toolFiles = false 면 P6 없음 · 경고가 정확히 하나 (P6) 줄어듦 (P4 · P5 해시 경고는 그대로).
- Windows MSVC Debug 빌드 · 전체 ctest 77 / 77 통과 (tech_alpha_e2e 141 초).

**남은 일**

- M7-T5 0.5.0 — release-gates v0.5 행 판정 · 릴리스 노트 · VERSION 0.5.0. 실제 다른 PC 한 번 (수동 QA) 은 Closed Creator Alpha (v0.13 M7-T3) 몫.

---

## 2026-11-03 — 로드맵 2차 배치 (v0.10 나눔 · Closed Creator Alpha v0.13 · 안정화 v0.22 · v0.23 · RC v0.24 · GA 승인, ADR-0099 · ADR-0100)

**무엇을**

- 1차 배치 (ADR-0096) 의 v0.10 22 태스크를 v0.10 Creator Foundation (7) · v0.11 Gameplay Runtime (6) · v0.12 Advanced Creator Tools (9) 로 나누고
  버전마다 통합 시험 태스크 (NG-18 ~ 20) 를 더함. Closed Creator Alpha v0.11 → v0.13, 뒤 버전을 순서대로 다시 매김 (v0.14 계정 ~ v0.21 팀 · 플러그인).
- 1차 v0.20 안정화를 v0.22 Reliability & Performance · v0.23 Security & Release Hardening 으로 나누고, 빠졌던 검증 태스크 RH-22-1 ~ 7 (Soak ·
  Sanitizer · 누수 · 성능 기준선 · 네트워크 조건 · 교차 툴체인 결정론) · RH-23-1 ~ 8 (퍼저 · 탈출 · 네트워크 · 계정 · 공급망 · 복구 · 런북 · 실기 ·
  개인정보) · RH-24-1 ~ 5 (RC 정책 · 회귀 · 감사 조치 · 문서 · GA 승인) 를 더함. 런북 · 개인정보는 정의가 없어 상태 Missing.
- v0.12 의 NG-15 Tilemap · RT-06-14 애니메이션 P2 → P1 (통합 시험이 쓴다). 병렬화 Review 넷은 측정이 예산 초과일 때만, 아니면 v1.x.
- 새 문서 roadmap/stabilization (v0.22 ~ GA 검증 방법 · 지금 상태 — CI 에 TSan · 퍼저 · Soak · SBOM · Actions SHA 고정이 없음을 소스 · 워크플로로 확인),
  release-gates 를 다시 씀 (버전 행 · 성숙 단계 · 안정화 · RC · GA 차단 조건 · 기록 기반 최종 승인). ADR-0096 · 0098 은 버전 표기만 일부 Superseded.
- check_docs: D (선행이 같거나 앞 버전) · R (끝나지 않은 태스크는 releases 한 버전에만, 그 버전 = 등록부 목표) · RH ID · --expect,
  CTest docs_consistency_selftest (tests/docs/fixtures — 정확히 9 건).

**왜**

- v0.10 한 버전에 사용자 목표 셋 · 22 태스크 — ADR-0096 자신의 기준 (목표 하나 · P0 대략 10 개 이하) 을 어겼다. GA 기준은 목록만 있고 그것을
  만드는 태스크 · 방법 · 기록 형식이 없었다.

**검증**

- `python -X utf8 tools/check_docs.py --root .` → 181 files, 0 problem(s) (첫 실행 142 건 — 1차 배치 그대로인 releases · 버전 목록 · 아직 없던 ADR).
  자체 시험 `--root tests/docs/fixtures --expect 9` 통과 (L · A · T 2 · S · V · D · R 2).
- 버전별 태스크 수를 등록부에서 셈: v0.10 8 · v0.11 7 · v0.12 10 (통합 시험 포함), 상태 Done 21 · Planned 93 · Proposed 42 · Review 4 · Missing 2.
- Windows MSVC Debug 빌드 · 전체 ctest 76 / 76 통과 (docs_consistency · docs_consistency_selftest 포함).
- 안 한 것: 새 태스크의 구현 (CI 워크플로 · 퍼저 · Soak 는 각 태스크에서), 측정 (예산 수치는 14 그대로 — 새 수치는 [추정] 또는 "확정: 태스크").

**남은 일**

- 다음 P0 은 그대로 M7-T6 → M7-T5, 병렬 NG-12 · NG-13 → M6-T9 · M3-T1 · NG-04. 서비스 없이 일찍 시작할 수 있는 안정화: RH-22-3 (TSan 잡) ·
  RH-22-5 (기준선) · RH-23-4 (Actions SHA 고정 · SBOM).

---

## 2026-11-03 — 2차 공백 분석 · 로드맵 재구성 (작은 MINOR v0.5 ~ v0.21+, ADR-0096 ~ 0098) · 문서 일관성 검사기

**무엇을**

- 1차 Studio 감사 (GM-01 ~ 44 · R1 ~ R10) 를 M2 다섯 커밋 뒤의 소스로 다시 확인 — 트랙 B 공백은 그대로, GM-35 만 넓어짐 (client.send),
  R7 은 조금 나빠짐 (Application 828 · NetworkSession 1,099 줄). 지우지 않고 audit/SECOND-PASS-GAP-ANALYSIS 2 · 3장에 해결 여부 · 새 목표를 이음.
- 새 설계 NG-01 ~ NG-17 (빌드 스냅숏 · Asset Group · Player 모드 · SaveGame 마이그레이션 · 텍스트 위치 · UI 입력 컨트롤 · Studio 시험 층 ·
  Export Profile · 출시 채널 · 롤백 · Plugin API 버전 · 에셋 id 충돌 · 경로 정책 · 해시 분리 · 1.0 전환 · 타일맵 · 오디오 출력) — 감사 4장,
  요지는 20 2.6 · 25 9 · 12장 · 26 8장 · 27 9장 · 28 3.1 · 3.2.
- 로드맵 재구성 (ADR-0096): 제품 버전은 정수 SemVer (v0.10 > v0.9), MINOR 하나 = 목표 하나, 성숙 단계는 기준으로 따로 붙임, v1.0 = GA 기준 통과.
  v0.5 = Technical Alpha (M1 · M2 · M8 + M7-T6 E2E), Closed Creator Alpha = v0.11. 정본 docs/roadmap/ (README · versioning · task-registry ·
  releases · release-gates). 태스크 ID 는 그대로 (원래 · 목표 두 칸), 옛 번호 표 (ADR-0090 · 0091 의 재사용 번호).
- ADR-0097 (패키지 · 데이터 무결성) · ADR-0098 (배포 수명주기). ADR-0039 · 0078 · 0082 · 0088 · 0092 · 0095 는 버전 배치만 "일부 Superseded".
- tools/check_docs.py + CTest docs_consistency (arch): 링크 · ADR 참조 · 태스크 ID · 목표 버전 · Done 태스크의 [계획] 잔재.
  첫 실행 18 건 → 낡은 줄 10 개 고침 · 근거 줄 5 개에 ✅ · v0.2 이력 1 건 KNOWN → 0 건 (audit/ROADMAP-CONSISTENCY).
- 시험 더함: test_semver "0.x 의 자리는 정수" (0.10 > 0.9 · 0.20 > 0.19 · 프리릴리스 · 1.0 > 0.99 · 범위 <1.0.0 이 0.21 을 받고 1.0 을 거절),
  test_user_settings 피드에서 v0.10.0 > v0.9.3.

**왜**

- 옛 v0.5 한 칸에 M3 ~ M7 · Studio 감사 몫 · 2차 감사의 NG 가 몰려 끝낼 수 없는 크기였다. 버전이 진척을 보여 주지 못하고, "v1.0 = v0.9 다음"
  은 기준과 무관하게 번호를 1.0 으로 보낸다. 문서 사이의 태스크 번호 · 상태 어긋남은 사람이 찾기 어렵다 — 검사기로 고정.

**검증**

- `python -X utf8 tools/check_docs.py --root .` → 178 files, 0 problem(s). 음성 시험 (복사본에 잘못된 ID · ADR · 링크 · 목표 · 상태를 넣음) → 다섯 종류 모두 검출, 종료 코드 1.
- 감사의 시험 이름 · 소스 근거 (상수 · 줄) 는 이 커밋에서 grep · 직접 읽기로 확인 (VERSION-MIGRATION-MATRIX 의 시뮬레이션 행은 Replay.cpp ·
  WorldSave.cpp 를 읽고 "거절" 을 "해시 비교 건너뜀" 으로 고침).
- Windows MSVC Debug 빌드 · 전체 ctest 75 / 75 통과 (docs_consistency 포함 — 문서를 마저 고친 뒤 docs_consistency · unit_foundation · unit_client 를 다시 돌려 통과).
- 안 한 것: NG 설계의 구현 · 시험 (모두 [계획]), GUI · 실기 QA, 벤치 (코드 경로를 바꾸지 않음).

**남은 일**

- 다음 P0: M7-T6 (Technical Alpha E2E) → M7-T5 0.5.0, 병렬로 NG-12 · NG-13 → M6-T9 (v0.6), M3-T1 (v0.7), NG-04.
- 옛 문서의 "[계획 v0.x]" 표기는 고쳐 쓰지 않았다 — versioning 4장 변환표로 읽는다.

---

## 2026-11-03 — v0.5 M2-T6: client 입력 · send · 소리 이벤트 · 오디오 결정 (D-14) — M2 끝

**무엇을**

- Host 표 Client 항목 일곱 (평평한 이름 — VM 에 중첩 객체가 없다): keyDown · keyPressed · keyReleased(name) (팩 input.json 의 "play.<name>"),
  pointerX · pointerY (커서의 월드 좌표, UI 위면 0), send(signal, value: i32) (PlayerSignal), playSound(id). 새 효과 HostEffect::Output.
  Capability InputRead · ClientSend · Sound — onUpdate 의 허락 묶음에 더함. 지문 → 0x1dfa888c39154dde.
- ClientScriptHost: 프레임 입력 (ClientScriptInput — 게임 키 이름 정렬 · 커서), 내보낸 신호 · 소리 (프레임마다 8 · 32, 넘으면 버리고 셈 —
  droppedOutputs), 트랩난 호출의 것은 버림.
- 앱: Application 이 게임 키 (ActionState — ActionId 가 이름 순) · 커서로 입력을 만들어 setScriptInput, NetworkSession 이 client 시스템을 돌린 뒤
  신호를 PlayerSignal 명령으로 보내고 소리 이벤트를 모은다 (takeScriptSounds — 앱이 세고 debug 로그).
- D-14 정함 (ADR-0095): v0.5 = 소리 이벤트 · Null 백엔드 (센다), 실제 출력 · sound importer · sounds.json 은 v0.6.

**왜**

- 20 3.8 · 23 1장 카드 (P0) — client 스크립트가 클릭 · 키를 신호로 보내고 서버 스크립트가 판정하는 길 (UI 버튼 M3-T5 · 템플릿 · 오목의 바탕).
  20 3.8 의 ctx.input.down 같은 중첩 이름은 평평하게 바꿨다.

**검증**

- test_client_scripts: 입력 없음 · 키 down · pressed · released · 없는 이름 · 커서 (UI 위면 0), send · playSound 값 · 시스템, 다음 프레임은 새로,
  프레임 상한 8 (2 개 버림), 트랩난 호출의 신호 · 소리 버림, Client 항목 15.
- test_client_script_session (로컬 세션 끝까지): 키 누름 → client.send → PlayerSignal → 서버 onEvent "signal" 로그 (값 · 보낸 쪽 = 서버 플레이어 표의
  id), 소리 이벤트를 가져가면 비운다.
- Windows MSVC Debug 빌드 · 전체 ctest 74 / 74 통과, check_includes 0 위반.

**남은 일**

- M2 끝. 다음 M3-T1 (게임 UI — ui/ 타깃 · 문서 모델 · 검사), 트랙 B 는 M6-T9. 오디오 출력 · sounds.json 은 v0.6.

---

## 2026-11-03 — v0.5 M2-T7: Runtime v2 계약 동결 — 콜백 표 · 예약 콜백 · Host capability 열 · 매니페스트 network.model

**무엇을**

- script/api/Callbacks.hpp — kCallbacks: 콜백마다 (이름 · 도메인 · Active | Planned · 버전 · 허락 Capability) 와 HostCapability (지금 쓰는 일곱 +
  예약 여덟). Active = server onTick · onStart · onStop · onEvent, client onUpdate. Planned = server onPrePhysics (v0.6), client onAction ·
  onEvent · onLateUpdate · onRender · onStart · onStop (v0.6) · onTick (v0.7).
- 검사기: 예약 이름 → S426 "<이름> 는 <도메인> 시스템의 예약된 콜백 이름이다 — [계획 vX]" (다른 도메인의 예약 이름도), onPostPhysics → S426
  "두지 않는다 (onTick 이 물리 뒤)". 빠진 콜백 오류를 겹치지 않게 했다. client onTick 의 진단이 "onUpdate 뿐" 에서 예약 문장으로 바뀌었다
  (시험 둘의 기대값 고침).
- Host 표: HostFunction::capability 열 (36 항목 — Read → EcsRead, tick · time · frame · dt → Time, Write · Structural · Random · Log · Display 는 같은 이름).
  정규 서명 · 지문에 든다 → 0xad8eea732d7a8f8b (kHostApiVersion 1 · .sbc 9 그대로). 실행 경로는 이 열을 읽지 않는다 (grep — 지문 계산만).
- 매니페스트: network { model } — schemaVersion 3 의 키, "snapshot" 만 (없으면 snapshot), "predicted" 는 P2 [계획 v0.7], 다른 값 P2, 모르는 키 ·
  객체 아님 P1. GameManifest::networkModel.

**왜**

- ADR-0086 6 · 23 1장 카드 (P0) — v0.6 ~ v0.8 의 콜백 · Capability · 예측 모델을 나중에 넣어도 v0.5 게임 · SDK 의 뜻이 바뀌지 않게 이름 · 자리를
  지금 고정. M2-T6 의 client 함수가 처음부터 Capability 를 단 채로 생기게 (T6 앞).

**검증**

- 새 test_runtime_contract (예약 이름 9 경우 · 지금 콜백 그대로 · 표 일관 · Host 함수의 capability ⊂ 그 도메인 Active 콜백 허락 · 정규 서명),
  test_game_project 에 network.model 7 경우, test_checker 지문 · 정규 서명 문자열, test_client_scripts · test_script_systems 의 client onTick 문장.
- 벤치 (script.regen · script.stdlib 회귀 < 2 % — 카드의 완료 기준) 는 돌리지 않았다: 같은 기계의 이전 빌드 기준선이 따로 필요하고, 이 변경은
  실행 경로에 닿지 않는다 (capability 를 읽는 곳은 HostApi.cpp 의 정규 서명뿐 — grep). 측정은 v0.6 RT-06-1 (실행 검사 — 호출 토큰) 에서.
- Windows MSVC Debug 빌드 · 전체 ctest 74 / 74 통과, check_includes 0 위반.

**남은 일**

- 다음 M2-T6 (client 입력 · send · 소리 · D-14). 콜백 단계별 Capability 실행 검사는 v0.6 RT-06-1.

---

## 2026-11-03 — v0.5 M2-T5 (4b): 주인 적기 — actions.json spawn "owner": true · ctx.setOwner (M2-T5 끝)

**무엇을**

- 콘텐츠: spawn 효과에 "owner" (bool, 기본 false) — PlayerAction 에서 true 면 만든 개체에 game.owner = 명령 issuer (서버가 낸 행동은 주인 없음).
  Rule 의 spawn 에 쓰면 V3 오류, bool 이 아니면 V3.
- 스크립트: ctx.setOwner(e, player: i32) — 서버만 · Structural (구조 변경 버퍼 — 호출 끝 적용, 같은 호출의 새 개체 핸들, 붙이기 · 떼기와 같은 상한).
  없으면 붙이고 있으면 바꾼다, 0 ~ 65535 밖이면 HostError. 구조 변경 종류 SetOwner. Host API 지문 → 0xf2ff39fd63bfbaf9, sandbox.d.ts 넷.

**왜 · 바꾼 계획**

- 20 3.6 · 23 카드는 "엔진이 늘 적기 + kSimVersion 5" 였다. kSimVersion 은 WorldHash 머리에 들어가 모든 골든 (Windows · Linux GCC · Clang) 과 샘플
  기대 해시를 다시 찍어야 하고, 옛 리플레이는 "규칙 차이" 가 된다. 콘텐츠 키 · 스크립트 함수로 켜면 기존 결과는 그대로다 (04 6장 — 콘텐츠 데이터 변경은
  contentHash 가 구분) → ADR-0094, kSimVersion 4 그대로.
- 신호는 개체를 만들지 않는다 — 받은 스크립트가 e.player 로 setOwner.

**검증**

- test_player_table: "owner": true → owner = issuer 5 · 서버 행동 = 없음 · 켜지 않은 효과 = 없음, "owner": "yes" · Rule 의 owner = V3, ctx.setOwner 새
  핸들 (7) → 바꾸기 (9) → 70000 트랩 (그대로 9 · 트랩 1). test_checker 지문.
- Windows MSVC Debug 빌드 · 전체 ctest 74 / 74 통과 (det_* 골든 · 샘플 자동 플레이 그대로), check_includes 0 위반.

**남은 일**

- M2-T5 끝. 다음 M2-T7 Runtime v2 계약 동결 → M2-T6.

---

## 2026-11-03 — v0.5 M2-T5 (4a): 플레이어 표 — 서버 명령 PlayerJoin · PlayerLeave · ctx.playerCount · playerId · playerRole

**무엇을**

- SimulationWorld 안의 플레이어 표 (players() — std::map<ClientId, { role, name }>, id 순). ECS 개체가 아니고 세이브 · WorldHash 밖.
- 서버 명령 PlayerJoin { player, role, name (64 바이트) } (같은 id = 바꾸기) · PlayerLeave { player } — issuer 가 서버가 아니면 거절. 리플레이 JSON
  op "player.join" · "player.leave". 와이어 형식 없음 (코덱은 쓰려 하면 단언, 읽는 쪽은 태그가 없어 형식 오류) — 프로토콜 15 그대로.
- ServerHost: roster 이벤트에 이름 · 역할 · 역할만 바뀜을 싣고, Sim 절반이 서버 명령으로 넣는다 (issuer 0 — 같은 틱의 클라이언트 명령 · 스크립트보다
  먼저). 월드를 바꾼 뒤 (처음 · 불러오기 · 재시작 · 테스트 플레이 · 재생 끝) 한 번 맞추기. 재생 중에는 표만 고치고 명령은 넣지 않는다.
- 스크립트 (서버): ctx.playerCount() · ctx.playerId(index) (범위 밖 -1) · ctx.playerRole(id) (없으면 -1). Host API 지문 0xf5e11716b49e9a6e →
  0xd3dc282f66cc8820 (Host API 1 · .sbc 9 그대로), sandbox.d.ts 넷 다시 만듦.

**왜 · 바꾼 설계**

- 20 3.4 · 23 카드 — 스크립트가 플레이어를 알아야 하고, 결정론을 지키려면 명령으로 들어와야 한다.
- 처음 구현은 플레이어 = ECS 개체 (game.player 컴포넌트) 였다. 전체 ctest 에서 sample_playthrough · sample_mana_regen · sample_stash 가 실패 —
  클라이언트 호스트의 로컬 플레이어 개체가 뒤 개체의 saveId 를 밀어 (saveId 키 난수) **같은 게임이 헤드리스 서버 (점수 −60) 와 클라이언트 (−74)
  에서 달랐다**. 접속이 게임 결과를 바꾸면 안 되므로 버리고 ECS 밖 표로 바꿨다 (ADR-0093 — 측정 근거 포함). 그 구현에서 고쳤던 개체 수 시험들은
  되돌렸다.
- 20 3.4 의 ctx.players(): PlayerInfo[] 는 구조체 배열 결과가 필요해 스칼라 함수 셋으로. 이름 · 팀 · 클라이언트 쪽은 [계획].
- 행동 · 신호 · spawn 의 owner 자동 적기는 기존 리플레이 결과를 바꾸므로 kSimVersion 을 올리는 따로 조각 (4b).

**검증**

- 새 test_player_table (넣기 · 바꾸기 · 빼기 · 서버만 · 잘못된 값 · 개체 수 · WorldHash 그대로 (뒤 개체 saveId 그대로) · JSON 왕복 · 스크립트 세 함수),
  test_roles_overlay 에 접속 둘 → 표 둘 · 역할 바꿈 · 나감. test_checker 지문 고정.
- kSimVersion 4 그대로. Windows MSVC Debug 빌드 · 전체 ctest 74 / 74 통과 (sample_playthrough · mana_regen · stash 포함), check_includes 0 위반.

**남은 일**

- M2-T5 (4b) owner 적기 (kSimVersion 5) → M2-T7 → M2-T6. 이름을 스크립트에서 읽기 (Host 문자열 결과) 는 [계획].

---

## 2026-11-03 — Studio 감사: 벤치마크 · Gap Matrix · Studio · 에셋 · 스크립트 IDE 설계 · 로드맵 세 트랙 (+ 언어 서비스 프로토타입)

**무엇을**

- 감사 문서 docs/audit/: ENGINE-BENCHMARK (Roblox · Unity · Unreal · Godot 공식 문서 13 건 — 확인 · 일반 지식 구분), SANDBOX-GAP-MATRIX (44 행 —
  Implemented ~ Missing, ⟂접근 · ⟂낡음 · ⟂불일치 표시), ARCHITECTURE-REVIEW (구조적 위험 10 · 재사용 · 새 설계 · 문서 충돌), ALPHA-READINESS
  (G1 ~ G9 판정 — 알파 준비 안 됨), VERIFICATION-RESULTS (실행한 것 · 안 한 것과 이유).
- 설계 문서 25 (Studio — Client 모드 + editor/services 층 · 화면 10 와이어프레임 · UI 기술 대안), 26 (에셋 — .meta 안정 id · 데이터 수명주기),
  27 (스크립트 IDE — 언어 서비스 · 재생 디버거 · LSP), 28 (제작자 흐름 기준 G1 ~ G9 · 사용성 시험 계획 · 양식 — 결과 없음).
- ADR-0089 (Studio 층) · 0090 (에셋 DB · .sbpkg 형식 3) · 0091 (언어 서비스) · 0092 (세 트랙 · v0.5 M6 +T6 ~ T9 · T3 확장).
- 로드맵: 23 (0.1 세 트랙 · 1.1 v0.5 트랙 B 카드 · 2.1 v0.6 ST-06-* · 7 DAG + Mermaid · 8 미룰 순서), 20 10장 Phase 6, 18 (0 · 6 · 6.6 · 7),
  21 1장, 24 (P5 ~ P8 · D3 · C3 · v0.5 차단 줄), README 지도, 17.
- 코드 (프로토타입 — 엔진 동작 바꾸지 않음): script/lang/LanguageService — contextMembers(domain) · completeAt(source, offset, domain) ("ctx."
  후보를 Host 표에서 도메인으로 거른다), 시험 test_language_service.

**왜 · 찾은 것**

- 알파 목표 (CLI 없이 만들어 다른 PC 에서) 대조: 프로젝트 생성 · 빌드 로직은 core 에 있으나 UI 가 없고 (CLI 만), **패키지가 에셋을 싣지 않으며
  클라이언트는 전역 에셋 루트 하나** (core/package/GamePackage.cpp · apps/client/main.cpp:189) → 자기 그림을 쓴 게임은 v0.5 C1 (A → B) 을 통과할
  수 없다. 에셋 id 는 경로 해시라 이름 바꾸기가 참조를 끊는다. Studio 의 콘텐츠 "적용" 은 월드 오버레이에만 (팩 파일 저장 경로 없음). 자동 저장 ·
  레이아웃 저장 없음 (ImGuiLayer 의 "[계획] … (Phase 12)" 는 낡았다).
- 버전 이름 · 목표는 그대로 두고 (참조 안정), 요청의 Technical Alpha · Closed Creator Alpha 는 트랙 B 단계 이름으로 (ADR-0092).
- 기존 M6-T3 이 이미 "검사 · 시험 · 빌드" 패널이어서 GUI 빌드를 새 태스크로 만들지 않고 T3 에 누락 검사를 더했다 (중복 방지).

**검증**

- 프로토타입: 빌드 · unit_* 14 / 14 통과 (test_language_service — 서버에 label 없음 · 클라이언트에 write · spawn 없음 · 이름 순 · 설명 있음 ·
  접두 · 수신자 검사). 문서 상대 링크 0 깨짐 (스크립트 — 기존 ADR-0085 의 0057 링크 깨짐은 기존 ADR 이라 고치지 않았다).
- Windows MSVC Debug 전체 ctest 74 / 74 통과, check_includes 562 파일 · 0 위반.
- 실행하지 않은 것: Studio 화면 프로토타입 (와이어프레임만), 다른 PC A → B, 외부 사용성 시험, 성능 측정 — 이유는 VERIFICATION-RESULTS 4장.

**남은 일**

- 트랙 A 다음: M2-T5 (4). 트랙 B 다음: M6-T9 (에셋 · .sbpkg 3) → M6-T3 (Build) · M6-T1 (홈) · M6-T7 (자동 저장). 결정 필요: D-15 (편집기 위젯 —
  자체 · 외부 라이브러리), D-16 (3D 범위), D-17 (문서 동시 편집 — 잠금 · 3-way).

---

## 2026-11-02 — v0.5 M2-T5 (3): PlayerSignal · signals.json · 프로토콜 15 · onEvent "signal"

**무엇을**

- 콘텐츠 signals.json (팩마다, 선택): [{ id, min?, max?, perTick? }] — i32 범위 (기본 0 · 0), perTick 1~8 (기본 1), 팩 전체 64 개.
  새 규칙 V13 (범위 · perTick · 개수), 중복 · 이름공간 V1, 모르는 키 V3. ContentDatabase::signals · findSignal.
- 명령 PlayerSignal { name, value: i32 } — CommandJson {"op": "signal"}, 와이어 태그 31 (프로토콜 14 → 15), 권한 = 플레이어 행동 열
  (player 부터). 적용: 선언 · 범위 · 세션이 있으면 Running · 그 틱의 (issuer, id) 마다 perTick — 셈은 단계 0 에서 비운다. 월드는
  바꾸지 않는다.
- 스크립트: 구독 종류 signal (GameEventKind.Signal = 6), GameEvent 칸 signal (string) — player · value 를 같이 쓴다. Host API 지문
  0xaf93f2870c649b98 → 0xf5e11716b49e9a6e (Host API 1 · .sbc 9 그대로), sandbox.d.ts 넷 다시 만듦.

**왜**

- 20 3.7 · 23 1장 카드 — UI 버튼 (M3-T5) · client 스크립트 send (M2-T6) 가 서버 규칙을 부르는 유일한 길.
- 설계를 바꾼 것: 이름마다 "초당 rate" → "틱마다 perTick". 초 단위 창은 틱을 넘는 상태가 되어 세이브 → 로드 · 리플레이와 이어
  돌린 실행의 판정이 갈릴 수 있다 (04). 클라이언트마다의 초당 120 토큰 버킷은 그대로 (08).
- kReplayVersion 1 그대로 — 리플레이는 명령 JSON 줄이고 op 집합은 열려 있다 (옛 리플레이는 그대로 읽힌다, 새 리플레이의 signal
  줄은 옛 엔진이 거절).

**검증**

- 새 test_player_signal (로드 · V13 · V1 · V3 · 적용 차례 · perTick 의 issuer 별 셈 · 다음 틱 · 해시 그대로 · 세션 · JSON 왕복),
  test_messages (프로토콜 15 · 태그 31 왕복 — i32 끝값 · 분류), test_script_callbacks (signal 이벤트 · 거절된 신호 없음 · 칸 배치),
  test_checker 지문 고정.
- 명령 적용 차례 = (executeTick, issuer, sequence) — 시험의 기대값을 처음에 넣은 차례로 적어 틀렸고 고쳤다.
- kSimVersion 4 그대로 (det_* 골든 · 리플레이 해시 통과). Windows MSVC Debug 빌드 · 전체 ctest 74 / 74 통과, check_includes 0 위반.

**남은 일**

- M2-T5 (4) ctx.players · session · owner 적기. 클라이언트에서 신호를 보내는 길 (ctx.send · UI 버튼) 은 M2-T6 · M3-T5. 변형 퍼즈에
  PlayerSignal 넣기는 [계획] (24 N1).

---

## 2026-11-02 — v0.5 M2-T5 (2): server onEvent "action" — 받아들여진 PlayerAction 을 스크립트로

**무엇을**

- 구독 종류 action (GameEventKind.Action = 5, 종류 차례 맨 끝 — 기존 종류의 전달 차례 그대로). GameEvent 에 칸 셋: action (string —
  PlayerAction id), player (i32 — 명령의 issuer, 0 = 서버), targets (Entity[] — 고른 대상 중 17d 에 살아 있는 것, (거리², saveId)
  차례). x · y = 고른 점, entity null. 다른 종류는 action "" · player 0 · targets [].
- 엔진: applyCommand 가 받아들인 PlayerAction 을 (구독이 있을 때만) 이번 틱 목록에 — 적용 차례, 대상은 applyPlayerAction 이 고른 것.
  17d 가 산 대상만 넘긴다. 틱마다 비운다 (명령과 17d 가 같은 틱 — 세이브할 것 없음).
- VM: Interpreter::call 의 구조체 칸에 string (글 목록의 자리) · 불투명 값 배열 (개수 + 원소) 잎. 검사기 · 검증기 · d.ts 가 새 칸
  종류 (GameEventField String · EntityList) 를 안다.
- Host API 지문에 이벤트 종류 · GameEvent 필드를 넣었다 — onEvent 의 구조체 배치가 바뀌면 옛 바이트코드가 지문으로 거절된다 (전에는
  지문 밖이라 검증기의 "GameEvent 모양" 오류로만 걸렸다). 지문 0x6f75b0cc967a534f → 0xaf93f2870c649b98 (kHostApiVersion 1, .sbc 9
  그대로). sandbox.d.ts 넷 다시 만듦.

**왜**

- 20 3.5 · 23 1장 카드 — 오목의 "돌 놓기" 처럼 콘텐츠 행동 뒤의 규칙을 스크립트가 쓴다 (M7-T1 · M6-T2 의 선행).

**검증**

- test_script_callbacks: 글 · 개체 목록 칸 (값 · 자리 밖 · 개수 넘침 · 음수 = BadCall), 17d action (한 틱의 받아들임 · 거절 ·
  지운 대상 — 로그 차례 · 값, 대상 핸들로 쓰기), 구독 없는 월드와 같은 해시. 기존 칸 시험은 새 배치로. test_checker 지문 고정.
- kSimVersion 4 그대로 — 구독이 없으면 모으지 않고, 모아도 상태를 바꾸지 않는다 (det_* 골든 · 리플레이 해시 통과).
- Windows MSVC Debug 빌드 · 전체 ctest 74 / 74 통과 (det_* · 리플레이 골든 포함), check_includes 0 위반. clang-format 은 고친 줄만.

**남은 일**

- M2-T5 (3) PlayerSignal · signals.json · 프로토콜 15 · onEvent "signal" (23 1장). action 구독 거르기 (id 목록) 는 넣지 않았다 —
  스크립트가 e.action 으로 가른다 (필요하면 바이트코드 구독 표에 [계획]).

---

## 2026-11-02 — Runtime v2 · 통합 로드맵 v0.5 ~ v1.0 · 보안 출시 기준 (문서 — 22 · 23 · 24, ADR-0086 ~ 0088)

**무엇을**

- 새 문서 22-RUNTIME-V2: 실행 도메인 9 개 (Server · Network · Client · Physics · Render Prep · Render Submit · Worker · Asset I/O ·
  NetworkModule) 의 소유 · 공유 · 큐 · 주기 · 블로킹 · 동기화 · 종료 · 오류 · 예산 · OS 스레드 표, 규칙 T7 ~ T10, 콜백 표 (server ·
  client · network · worker — 상태 · 버전), Capability 모델 (세 겹 검사), Client 고정 Tick · 예측, 물리 단계, 입력, NetworkModule ·
  이벤트 · 비동기 계약, ECS 병렬화 순서, 상태 · 타이머, 렌더 · UI · 애니 · 오디오 · 에셋, 프로파일 · 권장 사양, 외부 엔진 비교 18 항목
  (출처 7 · 확인 못 한 것 표시).
- 새 문서 23-ROADMAP: 우선순위 P0 ~ P3, 14 칸 태스크 카드 (v0.5 의 M2-T5 (2) · (3) · (4) · M2-T7 · M2-T6), v0.6 ~ v0.9 의 RT-* 태스크,
  v1.0 동결, DAG · 병렬 가능 · 미룰 순서.
- 새 문서 24-SECURITY-GATES: 위협 표 (VM · ENet · NetworkModule SSRF · DNS 재바인딩 · TLS · 패키지 · 세이브 · 클라이언트 · 큐 · 운영 ·
  Worker) 와 버전별 릴리스 차단.
- ADR-0086 (Runtime v2), ADR-0087 (Client 고정 Tick · 예측 — 게임마다), ADR-0088 (배치 갱신 — 등급전 · 순위표 v0.8, ADR-0082 상태 줄에
  "일부 Superseded").
- 규범 문서에 [계획] 절: 01 5.4 · 03 2.x · 04 7.x · 07 5.x · 08 9.x · 19 26장. 20 10장 (M2-T5 를 네 조각, M2-T7 추가, 진행 차례),
  18 (0 · 6 · 6.6 · 7장), 21 3 · 4장, ADR README, docs/README 지도, platform 초안 (architecture 01 · 04 · 05 · 11 · 12, roadmap v0_5 ~
  v1_0) 머리에 현행 계획 링크 — 초안 본문은 그대로.

**왜**

- 통합 개발 계획 재설계 요청 — v0.6 ~ v1.0 의 콜백 · 물리 · 예측 · 외부 네트워크를 스레드 · Context 를 늘리지 않고 넣을 계약, 그리고
  버전마다 보안 · 안정성 출시 기준. v0.5 목표 (Creator Alpha) 는 그대로, 호환이 걸린 이름 · 자리만 v0.5 (M2-T7) 에 고정.

**결정 요지**

- onTick 은 16b 그대로 (이미 물리 뒤) — server onPostPhysics 는 두지 않고 onPrePhysics (8b) 만 더한다.
- ABI Context 는 둘 그대로, 단계는 호출 토큰 · Capability 로 — .sbc 형식 영향 없음.
- 예측은 게임마다 (network.model), 자기 개체만, 권위 아님. 입력은 고정 Tick 프레임으로 묶는다.
- NetworkModule 은 v0.8 서버만 · 응답은 명령 (리플레이) · SSRF · DNS 재바인딩 · TLS 차단이 릴리스 조건.

**검증**

- 문서만 — 코드 · 형식 · 번호 변경 없음. 새 · 고친 문서의 상대 링크가 실제 파일을 가리키는지 스크립트로 확인. Windows MSVC Debug
  빌드 · 전체 ctest 74 / 74 통과 (59eebc9 와 같은 빌드 — 이 커밋은 문서만).

**남은 일**

- 다음 구현: v0.5 M2-T5 (2) onEvent "action" (23 1장 카드). 열린 결정: 리플레이 명령 종류 추가가 kReplayVersion 을 올리는지
  (M2-T5 (3) 첫 단계), D-14 오디오 백엔드 (M2-T6), 권장 사양 기준 기기 등급 (v0.9).

---

## 2026-11-02 — 문서 상태 동기화: 21 1장 · 18 (1.1 · 2 · 8장) · README — v0.5 M8 뒤의 실제 값

**무엇을**

- 21 1장: v0.4.0 시점 (637be03) 의 표를 c651339 의 소스로 다시 맞춤 — Host API 지문 e02f109682ecb304 → 0x6f75b0cc967a534f,
  .sbc 5 → 9, ctest 67 → 74, 오류 보고 Missing → Implemented (M1-T1 · T2), 진단 Partial → Implemented (sbx doctor), 자동 업데이트
  Missing → Partial (알림 · 안전 모드 · 피드), Host API 의 v0.5 함수, 새 줄 (표준 라이브러리 · 물리 · 충돌 · 실행 구조). 버전 번호
  한 줄 (.sbc 9 · Host API 1 · kSimVersion 4 · 프로토콜 14 · .sbpkg 2 · 리플레이 1 · 세이브 1/1 — 각 헤더 값).
- 18: 1.1 의 "CI 를 읽을 수 없다" → 다섯 잡 녹색 (gh 로 읽음), macOS CI 잡 ✅ · 실기 QA 남음. 2장 날짜 · 줄 (진단 · 게임플레이 API ·
  표준 라이브러리 · 실행 구조 v2 · 게임 UI). 8장 기준선에 M1-T4 (3) ~ M8 줄 + CI 줄 (로컬과 따로).
- docs/README 0장 버전 줄에 v0.5 ◐.

**왜**

- 통합 계획 재설계 요청의 Phase A — 문서가 코드보다 늦은 곳 (21 의 옛 지문 · v0.4 상태, 18 의 CI 문장) 을 먼저 고친다.

**검증**

- 값은 헤더 (script/vm/Bytecode.hpp kFormatVersion · script/api/HostApi.hpp · core/simulation kSimVersion · network kProtocolVersion) 와
  test_checker 의 지문 고정, DEVELOPMENT_LOG 의 ctest 줄, `gh run list` (11e11fe · de65518 success, 3322110 failure → 0e1adab) 로 대조.
- 문서만. Windows MSVC Debug 빌드 · 전체 ctest 74 / 74 통과 (render_tests_warp 포함, 로컬).

**남은 일**

- 22 · 23 · 24 · ADR-0086 ~ 0088 (다음 커밋 — 설계 · 로드맵).

---

## 2026-11-02 — v0.5 M8-T8 (2): 충돌 질의 raycast · overlap

**무엇을**

- Host 표 +2 (서버): ctx.raycast(x0, y0, x1, y1) → Entity | null — 선분이 처음 닿는 core.collider 원 (매개변수 t 가 작은 것,
  같으면 saveId, 시작점이 원 안이면 t = 0, 길이 256 까지), ctx.overlap(x, y, r) → Entity[] — 거리 ≤ r + 반지름, saveId 순
  (r 128 · 1,024 개까지). 후보는 단계 4 색인을 충돌 반지름 상한 (2) 만큼 넓혀서, 후보마다 연료 1.
- 지문 → 0x6f75b0cc967a534f (Host API 1 그대로), sandbox.d.ts 넷 (sdk · 샘플 셋) 다시 만듦.

**왜**

- ADR-0085 11 · 20 M8-T8 — 지금 충돌 구조 (원) 가 받치는 만큼. layer · mask 거르기 · 연속 충돌 · 물리 반응은 [계획].

**검증**

- test_script_engine_queries 에 충돌 질의 케이스 (raycast 8 경우 · overlap 5 경우). unit_script 전체 통과. Windows MSVC Debug 전체
  ctest 74 / 74 통과.

**남은 일**

- M8 끝. 다음은 M2-T5 나머지 (20 10장 진행 차례).

---

## 2026-11-02 — v0.5 M8-T9: 표준 라이브러리 예제 · 벤치 · 안내

**무엇을**

- 예제 프로젝트 samples/stdlib_tour (sbx new + 팩 tour): 인벤토리 (Map<Kind, i32> · Set · sortNumbers · unique · sum), RTS 유닛
  AI (ctx.kNearest · PriorityQueue · vec2.distance · ctx.requestPath / pathState), 보드게임 AI (Graph 6 × 6 · bfs · pathTo ·
  topoSort). Prefab 다섯, playthrough.json (300 틱 · Windows 해시), README. 빈 시작 월드는 world.json 의 content ·
  components 를 지금 콘텐츠로 맞췄다 (엔티티 0 — 다시 저장과 같은 결과, sbx check 경고 0).
- CTest sample_stdlib_tour (tests/project/sbx_test_sample.cmake — sbx test 의 종료 코드 · 출력 줄, UTF-8 로 읽는다).
- 벤치 script.stdlib (bench/ScriptBench.cpp): 내장 대 스크립트 반복문, n 100 · 1k · 10k · 100k (그래프는 노드 상한 밖이면
  건너뜀). 측정 14 7.15.
- 안내 docs/tutorials/stdlib.md (제작자용).

**왜**

- 20 10장 M8-T9 · 제작자 요청의 예제 셋 (인벤토리 · RTS AI · 보드 AI) 과 실측 성능.

**검증**

- sbx check samples/stdlib_tour 오류 0 · 경고 0, sbx test 통과 (두 번 — 같은 해시 0x5c11cde6edb4b5dd), 스크립트를 tsc 5.6
  --strict (node:22 컨테이너) 가 받는다, 보드 결과 (닿는 칸 28 · 최소 수 10 · 기술 차례) 는 손으로 센 값과 같다.
- 벤치는 i7-14700K · MSVC 19.44 RelWithDebInfo 실측 (5 번 중앙값). Windows MSVC Debug 전체 ctest 74 / 74 통과 (새 sample_stdlib_tour).

**남은 일**

- M8-T8 (2) raycast · overlap, 그다음 M2-T5 나머지. 비교자 콜백 호출 비용 (sort(cmp) 가 스크립트 병합 정렬과 비슷) 은 측정 근거로
  [계획].

---

## 2026-11-02 — v0.5 M8-T8 (1): 엔진 질의 · 스크립트 경로 요청

**무엇을**

- Host 표 +7 (서버): ctx.nearest · kNearest · inBox (단계 4 색인 — (거리², saveId) · saveId 순, 상한 k 1,024 · 한 변 256 ·
  결과 1,024), ctx.requestPath · pathState · pathPoints · cancelPath. ABI NumberList (number[] — 끝에 더함: 검증기 ·
  검사기 · 인터프리터 · d.ts). 지문 → 0x3b37e380f77eddfd (kHostApiVersion 1 그대로), sandbox.d.ts 셋 다시 만듦.
- 경로 요청은 새 요청 표 없이 개체의 ai.path 를 쓴다: ScriptHost 가 호출 동안 모았다가 endCall(commit) 에 Pending (goal ·
  경유점 비움) · 취소는 None — 트랩이면 버린다. 제출 (단계 8, saveId 순 · 틱 예산) · 결과 (다음 틱 단계 5) · 세이브의
  Submitted 다시 계산은 엔진 흐름 그대로 (03 7.1). 요청 id = 개체 (개체마다 하나), 결과는 덮어쓸 때까지 컴포넌트에 남는다.

**왜**

- ADR-0085 11 — RTS AI (가까운 적 · 사각형 선택 · 이동 명령). "틱 안의 무제한 동기 A*" 없이 엔진의 예산 · 결정성을 쓴다.
  비동기 요청 표 (id · 만료) 를 따로 두지 않은 이유: 세이브 · 리플레이에 새 상태가 생기지 않게 (영속 상태는 ECS).

**검증**

- test_script_engine_queries 3 케이스 76 단언 (질의 동점 · 상한, 요청 → Pending → Submitted → Following · 경유점 · 취소 ·
  ai.path 없음 · 트랩 버림, 두 월드 같은 해시). unit_script 지문 고정 갱신. Windows MSVC Debug 전체 ctest 73 / 73 통과.
- 같이 고침 (따로 커밋 0e1adab): M8-T2 ~ T7 의 배열 내장 switch 에 default — CI (GCC · Clang -Wswitch) 실패. Docker CI 재현
  (sbx-ci-linux) 으로 linux-gcc debug 78 / 78 · relwithdebinfo 81 / 81, linux-clang debug 78 / 78 확인.

**남은 일**

- M8-T8 의 raycast · overlap (core.collider · 색인 위), M8-T9 예제 · 벤치 · 안내.

---

## 2026-11-02 — v0.5 M8-T7: Graph — BFS · DFS · Dijkstra · A* · 위상 정렬 · 연결 성분

**무엇을**

- 컬렉션 종류 Graph (Coll — 원소 칸 i32), 내장 10 (Graph.new · addEdge · neighbors · bfs · dfs · dijkstra · pathTo · astar ·
  topoSort · components). 내장 표의 인자 칸 4 → 6 (astar 다섯), collMask 를 u16 으로 (종류 8).
- VM: 노드마다 (끝, 가중치) 넣은 차례. 음수 · NaN · 무한 가중치는 넣지 않는다 (false). 최단 경로는 지연 삭제 힙 —
  (점수, h, 노드) 가 작은 것부터, 처음으로 짧아진 간선을 지킨다. DFS 는 재귀 앞 순서, Kahn 은 작은 번호 먼저, 성분은
  union-find (작은 뿌리). 연료 = 방문 · 간선 · 큐 연산마다 1, 상한 노드 65,536 · 간선 칸 1,048,576.
- 언어: "sandbox" 의 Graph (값 · 타입), 메서드 · size, addEdge 의 가중치 기본 1, pathTo · astar · topoSort = i32[] | undefined.
  d.ts class.

**왜**

- ADR-0085 10 · 19 25.6 — 보드게임 AI (BFS · 최소 수), 퍼즐 · 기술 트리 (위상 정렬), 지도 위 경로 (A*).

**검증**

- test_stdlib_graph 5 케이스 — 기대값은 같은 프로그램을 tsc 5.6 --strict 로 옮겨 node:22 에서 같은 동점 규칙의 JS 구현
  (선택 정렬 · 재귀 DFS) 으로 돌린 값과 모두 같다. unit_script 154 케이스. Windows MSVC Debug 전체 ctest 73 / 73 통과 (골든 · 리플레이 그대로).

**남은 일**

- M8-T8 엔진 API (nearest · kNearest · inBox · 비동기 경로 요청).

---

## 2026-11-02 — v0.5 M8-T6: 알고리즘 · 수학 · vec2

**무엇을**

- 내장 40 ("sandbox" 이름 내보내기): sortNumbers · binarySearch · lowerBound · upperBound · sum · average · minOf · maxOf ·
  countIf · prefixSum · rotate · unique · partition · shuffle (배열 경로), clamp (i32 판 따로) · lerp · inverseLerp ·
  smoothstep · smootherstep · repeat · pingPong · approximately · degToRad · radToDeg · vec2.* 15 (값 내장 — 받는 쪽 없음).
  서명 틀 ArrayNumeric · ArrayOrderable · ArrayKey · F64Array · Vec2 ({ x: f64, y: f64 } 모양).
- 코드 생성: 내장 인자의 자리 0 도 틀대로 바꾼다 (값 내장의 number 자리에 i32). 검사기: SdkFunction (Symbol::function =
  내장 번호) · vec2 이름공간, clamp 는 셋 다 i32 · 정수 상수면 i32. d.ts 선언 (오버로드 · 제네릭 · namespace vec2).
- 결정론: sum · prefixSum 은 차례대로, sortNumbers 는 안정 전순서, shuffle = SplitMix64 → Fisher–Yates (씨앗 = i32 —
  ctx.randomInt 로).

**왜**

- ADR-0085 · 19 25.5 — 게임 수학 · 집계 · 결정적 섞기.

**검증**

- test_stdlib_algo 7 케이스 — 기대값은 같은 프로그램을 tsc 5.6 --strict 로 옮겨 node:22 에서 같은 뜻의 JS 구현 (BigInt
  SplitMix64 포함) 으로 돌린 값과 모두 같다 (셔플 차례도). unit_script 149 케이스. Windows MSVC Debug 전체 ctest 73 / 73 통과 (골든 · 리플레이 그대로).

**남은 일**

- M8-T7 Graph.

---

## 2026-11-02 — v0.5 M8-T5: Stack · Queue · Deque · PriorityQueue · MinHeap · MaxHeap · BitSet

**무엇을**

- 바이트코드 형식 9: 타입 Coll (종류 CollKind · 원소 — 힙은 f64, BitSet 은 bool, 검증기), 내장 21 (Coll.new · BitSet.new ·
  size · clear, Seq.pushBack · pushFront · popBack · popFront · peekBack · peekFront, PriorityQueue.push · pop · peek ·
  peekPriority, Heap.insert · extract · peek, BitSet.set · clear · test · count). 검증기는 내장마다 받는 쪽으로 허락된 종류
  (collMask) 를 본다.
- VM: SeqData — Stack · 힙 = 배열 · 이진 힙, Queue · Deque = 고리 버퍼 (2^k), PriorityQueue = (원소 · 우선순위 · 넣은 차례) 힙
  (같은 우선순위 = 넣은 차례, -0 = 0, NaN 은 넣지 않고 false), MinHeap · MaxHeap = 전순서 (-0 < +0, NaN 가장 큼). 늘림은 논리
  용량 (vector::capacity 를 쓰지 않는다 — 플랫폼마다 늘림 시점 · 연료 · 아레나가 같게). 연료 = 연산 1 + 힙 단계 · 늘림 원소.
- 언어: "sandbox" 의 Stack · Queue · Deque · PriorityQueue · MinHeap · MaxHeap · BitSet (값 = new, 타입 = 같은 이름, d.ts
  class 선언). 꺼내기 · 보기 = T | undefined, size 속성. 가져오지 않고 new 하면 S401 (import 안내).

**왜**

- ADR-0085 · 19 25.4 — RTS AI (우선순위 큐 · 큐 BFS), 보드 판정 (비트셋).

**검증**

- test_stdlib_seq 6 케이스 — 기대값은 같은 프로그램을 tsc 5.6 --strict 로 옮겨 node:22 에서 같은 뜻의 JS 구현 (정렬 배열) 으로
  돌린 값과 모두 같다. unit_script 142 케이스. Windows MSVC Debug 전체 ctest 73 / 73 통과 (골든 · 리플레이 그대로).

**남은 일**

- M8-T6 알고리즘 · 수학 · vec2.

---

## 2026-11-02 — v0.5 M8-T4: Map · Set

**무엇을**

- 바이트코드 형식 8: 타입 Map (키 · 값) · Set (키) — 키는 i32 · f64 · bool · string (검증기). 내장 25 (Map.new · set · get ·
  has · delete · clear · size · keys · values · next · keyAt · valueAt, Set.new · from · add · has · delete · clear · size ·
  values · next · valueAt, setUnion · setIntersection · setDifference) 과 서명 틀 (Map · Set · Key · MapVal · OptMapVal · …).
- VM: 객체 종류 Map · Set — 넣은 차례의 항목 (지운 것은 자리를 지킨다) + 선형 탐사 색인. 지운 키를 다시 넣으면 그 키의 칸을
  다시 쓴다 (키마다 칸 하나). 해시 고정 (섞기 · FNV-1a), SameValueZero, -0 은 +0 으로 저장. 연료 = 탐사 칸 · 건너뛴 항목 ·
  다시 만들기, 아레나 = 항목 · 색인 바이트, 항목 상한 = maxArrayLength.
- 언어: Map<K, V> · Set<T> 타입, new Map · new Set (타입 인자 · 선언의 타입 · 배열에서), 메서드 · size 속성, for-of 의 Set ·
  m.keys() · m.values() (커서 — 반복 중 바꾸기가 JS 와 같다), Array.from (Set · keys · values · 배열), "sandbox" 의 집합 연산 셋
  (d.ts 다시 만듦). keys() 값 · entries · forEach · [k, v] for-of 는 S404 · S406 (튜플 · 반복자 값 [계획]).

**왜**

- ADR-0085 4 · 7 — 인벤토리 · 소유 목록 · 방문 집합. 보드게임 판정 (M7-T1) 의 바탕.

**검증**

- test_stdlib_collections 6 케이스 — 기대값은 같은 프로그램을 tsc 5.6 --strict 로 JS 로 옮겨 node:22 에서 돌린 값과 모두 같다
  (반복 중 지우기 · 넣기 · clear 포함). unit_script 136 케이스. Windows MSVC Debug 전체 ctest 73 / 73 통과 (골든 · 리플레이 그대로).

**남은 일**

- M8-T5 컬렉션 (Stack · Queue · Deque · PriorityQueue · 힙 · BitSet). Map · Set 의 forEach · entries · Entity 키는 [계획].

---

## 2026-11-02 — v0.5 M8-T3: 함수 참조 · 캡처 없는 화살표 · 콜백 메서드

**무엇을**

- 바이트코드 형식 7: 타입 Func (매개변수 → 결과) · 명령 LOADFN (값 = 함수 번호 + 1, 0 = 없음). 검증기는 Func 를 레지스터에만
  두게 한다 (배열 원소 · 필드 · 상자 · 함수 매개변수 · 결과 거절) — 바깥 (call 인자 · Host 결과 · 객체) 에서 함수 번호를 넣을
  길이 없어 LOADFN 이 서명을 본 값만 콜백이 된다. 콜백 서명 틀 (FnPred · FnEach · FnMap · FnCmp · FnReduce · MapResult · Same2).
- 인터프리터: run = 준비 + loop(stopDepth). 내장이 콜백을 invoke 로 같은 루프에서 부른다 — 연료 · 깊이 · 칸 · Host 호출 예산이
  하나, 콜백의 트랩은 그 자리 (함수 · pc) 가 그대로 결과에 남는다.
- 내장 9: sort(cmp) (안정 — 16 덩어리 삽입 + 병합, 복사본 정렬 후 다시 쓰기, NaN = 0) · find · findIndex · some · every ·
  filter · map · forEach · reduce (초기값 필수). 비교 · 원소마다 연료 1 + 콜백 연료.
- 파서: 화살표를 Arrow 마디로 (async 화살표는 S305, (a): T => … 의 => 를 함수 타입으로 읽지 않게). 검사기: 콜백 인자 자리만
  (그 밖 S304), 숨은 최상위 함수 "<화살표 줄:칸>", 매개변수 · 반환 타입은 문맥 · 적은 타입, 바깥 함수 · 화살표의 지역 이름은
  캡처 S304. 함수 이름 참조 (콜백 인자로만 — 그 밖은 S411). 코드 생성: 식 몸 = RETV.

**왜**

- ADR-0085 6 · 8 — 콜백의 우선순위 (1) 함수 참조 (2) 캡처 없는 화살표. 클로저 · 함수 값 변수는 [계획].

**검증**

- test_stdlib_callbacks 6 케이스 (시험 프로그램을 tsc 5.6 --strict 가 받고, JS 로 옮겨 node:22 에서 돌린 값 = 기대값),
  test_parser (화살표 → S305 만 파서), test_stdlib_array (map 은 이제 서명 오류 S404). unit_script 130 케이스. Windows MSVC
  Debug 전체 ctest 73 / 73 통과 (골든 · 리플레이 그대로).

**남은 일**

- M8-T4 Map · Set. 콜백의 세 번째 인자 (배열) · thisArg · 클로저는 [계획].

---

## 2026-11-02 — v0.5 M8-T2: 내장 표 · INTR · T | undefined · Array 메서드

**무엇을**

- script/vm/Intrinsics.hpp: VM 내장 표 (이름 · 인자 수 · 서명 틀 · 결과 틀 · 기본 연료) — 검사기 · 코드 생성 · 검증기 · VM 이
  같이 읽는다. 명령 INTR a b c (.sbc 형식 5 → 6), 검증기는 서명 틀 (배열 · 원소 · 원소 | undefined · 같은 타입 · 기본 타입) 을
  레지스터 타입으로 본다.
- 타입 T | undefined: TypeTable 의 Null · Nullable 에 맛 (index 1), kUndefined, optionalOf. null 맛과 서로 넣을 수 없고 섞으면
  S331 (T | null | undefined) · S404 · S422. 파서는 undefined 를 Null · NullType 마디 (Undefined 표지) 로, 금지 이름 표에서 뺐다.
  좁히기 안내 낱말 (null · undefined).
- Array 메서드 14: pop · shift (T | undefined) · unshift · slice · concat · reverse · fill · copyWithin · splice (지우기만) ·
  indexOf · lastIndexOf · includes · join · sort() (string[]). JS 의 상대 첨자 · NaN · -0 · SameValueZero 그대로, 선택 인자의
  기본값은 코드 생성이 채운다. 수 배열의 sort() 는 S404 (JS 는 문자열 비교), (T | null)[] 의 pop 은 S404.
- 연료: 내장마다 기본 2 + 원소 (옮김 · 찾기 · 복사) 마다 1, 정렬은 n·⌈log2 n⌉ (실제 비교 수는 표준 라이브러리마다 달라 쓰지
  않는다). 새 배열 · 문자열은 아레나 바이트, 길이 · 문자열 상한은 OutOfMemory.

**왜**

- ADR-0085 · 19 25.2 — 콜백 (M8-T3) · 컬렉션 (M8-T4) 의 바탕 (표 · 명령 · undefined).

**검증**

- test_stdlib_array 7 케이스 58 단언. 기대값은 같은 식을 node:22 (Docker node:22-alpine) 에서 돌린 값과 모두 같다, 시험 프로그램을
  tsc 5.6 --strict (sandbox.d.ts · lib ES2020) 가 받는다. Windows MSVC Debug 전체 ctest 72 / 73 — unit_script 의 옛 기대 다섯
  (.sbc 형식 == 5 넷, const x = undefined 가 S413) 을 새 규칙 (형식 = bc::kFormatVersion, S414) 으로 고친 뒤 unit_script 통과
  (124 케이스). 골든 · 리플레이 그대로 (스크립트 없는 콘텐츠 · 샘플 스크립트 모두).

**남은 일**

- M8-T3 (함수 참조 · 캡처 없는 화살표 · 콜백 메서드), splice 의 넣기 인자 · 세 번째 콜백 인자는 [계획].

---

## 2026-11-02 — v0.5 M8-T1: 스크립트 표준 라이브러리 — 분석 · 지원 매트릭스 · ADR-0085 · 계획 다시 쓰기

**무엇을**

- 저장소 분석 (script/lang · vm · api · sdk, core/path · world/SpatialIndex): 배열은 length · push · 첨자 · for-of 뿐, 문자열은
  length, Math 표 17 함수, 함수 값 · new · 제네릭 · undefined 없음, 객체 종류 String · Array · Struct · Box (호출 아레나), 경로는
  개체 단위 비동기 PathfindingService, 공간 색인은 반경 · AABB 순회.
- ADR-0085: 언어 수준 내장 = VM 내장 표 (INTR — 형식 6), 엔진 상태 = Host 표, 스크립트 stdlib (B) 는 쓰지 않음, "sandbox" 이름
  내보내기 하나 (하위 경로 없음), 내장 컬렉션만 new, T | undefined (null 과 다른 타입), 콜백 = 함수 참조 · 캡처 없는 화살표,
  넣은 차례 반복 · SameValueZero · 고정 해시, 안정 병합 정렬, 연료 · 아레나 규칙, 그래프 · 비동기 경로 요청.
- 19 25장 지원 매트릭스 (있음 · M8-Tn · Host · [계획]) 와 의미 (경계 · NaN · -0 · 빈 것 · 연료). 20 10장 Phase 8 (M8-T1 ~ T9) ·
  진행 차례 · M2 ~ M7 과의 충돌 (.sbc 형식 6 · 7, 지문) · 시험 · 벤치 계획, 18 0장 다음 = M8-T2.

**왜**

- 제작자 요청 (TS 같은 컬렉션 · 알고리즘 · 그래프 · 엔진 질의). M7 데모 · M6 템플릿이 쓰므로 M2-T5 나머지보다 먼저.

**검증**

- 문서만 — 코드 · 골든 그대로.

**남은 일**

- M8-T2 ~ T9 (20 10장 Phase 8), 그다음 M2-T5 나머지.

---

## 2026-11-02 — v0.5 M2-T5 (1): game.owner — 엔진 컴포넌트 · 접근 표 · 골든 영향 측정

**무엇을**

- 새 엔진 컴포넌트 game.owner { player: u32 } (Persistent · Replicated · EditorVisible — 해시에 든다), 카탈로그 23 개.
- 스크립트 접근 표에 Owner (player I32 — 읽기 server · client, 쓰기 server). static_assert · 쓰기 목록에 GameOwner.
- 지문 → 0xbc0adcf8244e2bca, sandbox.d.ts 셋 다시 만듦. 시험: 카탈로그 수 23 (test_catalog_serialization), 표 = 카탈로그 시험이
  Owner 를 본다.

**왜**

- 20 3.6 · ADR-0080 7 — 행동 · 신호 · spawn 의 "누구의 것" 과 클라이언트 "@owned" 의 근거. 첫 단계에서 골든 영향을 잰다 (20 의 약속).

**검증 (골든 영향)**

- Windows MSVC Debug 전체 ctest — det_* (random_walk · world_save_load · eco_lifecycle · 리플레이 넷) 모두 통과 = 해시 그대로. WorldHash
  는 풀이 있는 Hashed 컴포넌트만 센다 (붙은 개체가 없으면 풀이 없다). 세이브는 components 버전 표에 "game.owner": 1 이 더해질 뿐
  (읽기는 그대로) → kSimVersion 4 그대로 (04 6장에 줄).
- 그 실행에서 실패는 unit_ecs 하나 — 카탈로그 수 22 를 센 시험 (고쳤다). 고친 뒤 전체 ctest 72 / 73 — 실패한
  net_server_probe_smoke 는 포트 47791 충돌 (같은 시각 다른 작업 트리에서 이 시험을 100 번 돌리던 서버에 client #2 로 붙었다 —
  stderr "UDP 포트를 열지 못했습니다"). 혼자 다시 10 번 = 10 / 10 통과.

**남은 일**

- M2-T5 나머지: 행동 · 신호 · spawn 이 owner 를 적기, action · signal 이벤트, PlayerSignal (signals.json · 프로토콜 15), ctx.players ·
  session.

---

## 2026-11-02 — v0.5 M2-T4: ctx.time · random · randomInt · near · nearWith

**무엇을**

- Host 표 +5 (서버): ctx.time (속성 — tick / 30) · random () · randomInt (lo, hi — 양 끝 포함) · near (x, y, r) · nearWith (x, y, r,
  Comp). ABI 는 그대로 (Vec2 없이 x, y).
- 난수 흐름: RandomService 에 Purpose::Script (= 10, 뒤에 더함), 키 = fnv1a64(시스템 id). ScriptHost 가 틱마다 (키 → CounterRng) 를
  두고 같은 시스템의 호출들이 이어 쓴다 — 시스템을 더하거나 빼도 다른 시스템의 수열은 그대로, 세이브할 상태 없음.
  SimulationWorld::random() 접근자.
- near: 단계 4 공간 색인 (forEachInRadius) → saveId 오름차순, nearWith 는 풀 소속으로 거름, 반경 0 ~ 128 · 1,024 개 상한
  (HostError), 연료 개체마다 1.
- 지문 → 0x10737afc6916fb38 (kHostApiVersion 1 그대로), sandbox.d.ts 셋 다시 만듦.
- 시험: test_script_random 6. 문서: 19 16.3, 20 (3.3 · M2-T4), 03 9장 (Purpose 표), 04 6장, 18, 13.

**왜**

- 20 3.3 · ADR-0080 4 · 5. 20 과 다른 점: near 의 순서를 netId 가 아니라 saveId 로 (세이브 → 로드 뒤에도 같게 — query 와 같다),
  위치는 (x, y).

**검증**

- 스크립트 suite 117 케이스, SandboxTests 670 케이스, check_includes 0 위반. kSimVersion 그대로 — 스크립트 없는 골든 그대로.
- Windows MSVC Debug 전체 ctest 72/73 — net_server_probe_smoke 가 한 번 서버 충돌 (access violation). 충돌 보고 (M1) 의 콜스택:
  ServerHost::simStep → ReplicationWriter::build → collect → vector<Current>::push_back (ReplicationWriter.cpp:256) — 스크립트가
  없는 random_walk_1k (이번 변경의 길이 아니다). 같은 시험 20 번 되풀이는 모두 통과 — 간헐적. 복제 쪽의 경쟁 · 힙 손상이 의심되어
  따로 조사한다 (남은 일).

**남은 일**

- M2-T5 플레이어 · 세션 · game.owner · action · signal (프로토콜 15 — 골든 영향 측정).
- 간헐적 서버 충돌 (ReplicationWriter::collect — 위) 조사.

---

## 2026-11-02 — v0.5 M2-T3: 스크립트의 구조 변경 — spawn · destroy · add · remove · 상한

**무엇을**

- Host 표 +4 (서버, 효과 Structural): ctx.spawn(prefab, x, y): Entity | null · destroy(e) · add(e, Comp, value) · remove(e, Comp).
  ABI EntityOrNull 을 끝에 더함 (검사기 = nullable Entity, 레지스터 = 상자, 인터프리터가 결과를 상자로, 검증기 · 로더 범위).
- core/script/ScriptHost: 호출마다 ScriptStructuralBatch 에 모은다. 같은 호출의 새 개체는 표지 0x5E01 핸들 (read null · has false ·
  write HostError · add · destroy · remove 의 대상). 상한 (호출마다 spawn 64 · destroy 256 · add/remove 256, 틱마다 spawn 1,024) ·
  없는 Prefab · 경계 밖 · NaN · 죽은 핸들 · 엔진 컴포넌트는 버리고 센다. add 의 값은 write 와 같은 검사 (encodeDynamic — write 에서
  나눔). endCall(true) 가 월드 큐로, 트랩이면 버림.
- core/simulation: ScriptStructural.hpp (Op · Batch · Stats), SimulationWorld::queueScriptStructural · applyScriptStructural — 16b 는
  17 의 Native ECB · Prefab 생성 다음, 17d 는 그 끝에 넣은 차례로 (instantiate · registry.destroy · emplaceDefaultRaw + 값 · pool
  remove → syncIdentityLogs — 정체성 = 만든 차례). 통계 scriptStructuralStats (세이브 · 해시 밖).
- 검사기: add · remove 에 엔진 컴포넌트 = S404 (붙이기 권한이 표에 없다 — [계획]).
- 지문 0x873d… → 0x02fafbb0c03cb29b (kHostApiVersion 1 그대로), sandbox.d.ts 셋 다시 만듦.
- 시험: test_script_structural 6. 문서: 19 16.2, 20 (3.2 · M2-T3), 03 2장, 04 6장, 18, 17, 13.

**왜**

- 20 3.2 · ADR-0080 2 · 3 — 보드 · 수집 · 생성 규칙 (오목의 돌 놓기). 20 과 다른 점: spawn 은 (x, y) — Vec2 ABI 를 새로 두지
  않으려고, add 의 값은 필수, 엔진 컴포넌트 붙이기는 [계획].

**검증**

- 스크립트 suite 111 케이스, Windows MSVC Debug 전체 ctest 73/73 · SandboxTests 664 케이스, check_includes 0 위반.
  kSimVersion 그대로 — 스크립트 없는 골든 그대로 (det_* 통과).

**남은 일**

- M2-T4 random · near · time. 엔진 컴포넌트 붙이기 권한 (표에 attach), spawn 결과의 세이브 → 로드 · 리플레이 시험은 M5 (리플레이
  뷰어) 와 함께.

---

## 2026-11-02 — v0.5 M2-T2: 엔진 컴포넌트 쓰기 규칙

**무엇을**

- 접근 표에 쓰기 (EngineWrite None · Server) 와 필드 규칙 (EngineFieldRule ClampToWorld) — 쓰기 Server: Transform · Velocity ·
  Movement · Health · Energy, 엔진 관리 (None): Collider · GameSession. ClampToWorld: Transform.position · Movement.goal.
- core/script/EngineComponentAccess::applyEngineFieldValues: 칸 → 유한 · f32 확인 → ClampToWorld 는 WorldGrid::clampPoint →
  JSON patch → 카탈로그 patchJson (FieldMeta 범위 · 타입, 원자적 — 엔진 명령과 같은 검사). 표 검사에 ClampToWorld 는 Vec2 만 ·
  쓰기 Server 항목은 trivially copyable 목록 (static_assert) 안.
- ScriptHost::write: 권한 먼저 (쓰기 None 이면 개체에 없어도 "엔진 관리"), 그다음 현재 바이트 복사 → apply → 쓰기 버퍼 (스크립트
  컴포넌트와 같은 람다 — 호출 끝에 쓴 차례로, 트랩이면 버림, read-your-writes).
- 검사기: ctx.write 는 쓰기 None 항목만 S404 ("엔진 관리"). d.ts: 쓰기 None 항목만 readonly, 머리 줄에 쓰기 도메인. 지문에 쓰기 ·
  필드 규칙 (0xd03b… → 0x873db25651702f35, kHostApiVersion 1 그대로), 커밋된 sandbox.d.ts 셋 다시 만듦.
- 시험: test_engine_components +3 (버퍼 · 범위 · NaN · 트랩이면 앞 쓰기도 버림 / 경계 자름 · 다음 틱 공간 색인 / 체력 0 → 죽음 ·
  같은 WorldHash), 검사기 · d.ts 갱신, 보호 시험 (Transform 쓰기 거절 → Collider "엔진 관리"). 문서: 19 16.1, 20 (3.1 ·
  M2-T2), 04 6장 (simVersion 그대로 — 이유), 18, 17, 13.

**왜**

- 20 3.1 · ADR-0080 1 — 스크립트로 이동 · 체력 규칙을 쓴다. 범위를 표에 다시 적지 않고 카탈로그 FieldMeta 를 쓴다 (엔진 명령과
  한 규칙 — 어긋날 수 없다).

**검증**

- 스크립트 suite 105 케이스 통과, Windows MSVC Debug 전체 ctest 73/73 · SandboxTests 658 케이스, check_includes 0 위반.
  kSimVersion 그대로 — 스크립트 없는 골든 그대로 (det_* 통과).

**남은 일**

- M2-T3 구조 변경 (spawn · destroy · add · remove — 호출 버퍼 → ECB · 상한), M2-T4 random · near · time.

---

## 2026-10-29 — v0.5 M2-T1: 엔진 컴포넌트 접근 표 · 읽기 (server · client) · d.ts

**무엇을**

- script/api/EngineComponents: 접근 표 kEngineComponents — Collider · Energy · GameSession · Health · Movement · Transform ·
  Velocity (id · 스크립트 이름 · 읽기 도메인 · 필드 이름 순 · 종류). Collider · Movement 는 복제하지 않아 서버만.
- 검사기: import { Transform } from "sandbox" → ComponentRef<Transform> + 데이터 타입. ctx.write 에 엔진 컴포넌트 = S404 "읽기만",
  클라이언트 함수에 서버만 항목 = S404, 표에 없는 이름 = S416. 심볼 · 타입 인덱스에 kEngineComponentFlag (P.components 와 따로 —
  카탈로그에 넣는 스크립트 정의와 섞지 않는다). 코드 생성은 LOADK 의 id = 표의 id (stableId 규칙이 같다 — fnv1a64).
- 검증기: 엔진 이름공간 id 는 접근 표에 있을 때만 (v0.3 의 "엔진 이름공간 전부 거절" 을 좁힘).
- core/script/EngineComponentAccess: 카탈로그의 writeJson 에서 표의 필드만 칸으로 (I32 · F32 → f64 · Bool · Vec2 두 칸 —
  스크립트 컴포넌트와 같은 칸 규칙), checkEngineAccessTable (표 = 카탈로그). ScriptHost · ClientScriptHost 의 read · has ·
  query 가 받는다 (클라이언트는 Both 만), write 는 엔진 컴포넌트를 거절 ("읽기만").
- SDK: 항목마다 interface · const (readonly 필드). Host API 지문에 표 (0xe02f… → 0xd03bc50223a4ef73, kHostApiVersion 1 그대로
  — 더하기만, ADR-0080 9). 커밋된 sandbox.d.ts 셋 (sdk · samples/mana_regen · samples/stash) 을 다시 만들었다.
- 시험: test_engine_components 5, test_script_protection (위조 id 를 표에 없는 core.lifetime 으로 — core.transform 은 이제 읽기
  허용, Transform 쓰기 거절 추가), test_checker (지문 고정값). 문서: 19 16 · 16.1, 20 (3.1 · M2-T1), 18 (0 · 6.6), 17, 13.

**왜**

- 20 3.1 · ADR-0080 1 — 스크립트가 HUD · 규칙에서 위치 · 체력을 본다 (X2 게임플레이 API 의 첫 단계). 쓰기는 M2-T2.
- 20 3.1 과 다른 점: 표를 core/script 가 아니라 script/api 에 (검사기 · d.ts 가 Foundation 만 안다), tags · prefab · score 는
  칸 종류가 없어 [계획].

**검증**

- Windows MSVC Debug 빌드 · 전체 ctest 73/73 · SandboxTests 655 케이스, check_includes 0 위반. 시뮬레이션은 바뀌지 않았다 — 엔진
  컴포넌트 읽기만 (det_* 골든 그대로).

**남은 일**

- M2-T2 쓰기 규칙 (경계 자름 · 범위 · 공간 색인 갱신은 엔진이), M2-T3 구조 변경, game.owner (M2-T5).

---

## 2026-10-29 — v0.5 M1-T4 (4): 릴리스 피드 URL — 시스템 curl (ADR-0084) · SandboxProcess → M1 끝

**무엇을**

- 프로세스 실행기를 tools/sbx/Process 에서 새 타깃 SandboxProcess (platform/process — 의존 Foundation 만) 로 옮겼다
  (git mv). sbx 는 package::ProcessResult 로 바꾸는 어댑터만. 경계: SandboxProcess 는 Core · Network · Platform · Render ·
  Editor · ImGui 를 링크하지 않는다.
- ReleaseFeed: https:// URL 은 시스템 curl 을 셸 없이 (curlArguments — https 만 · 리디렉트도 · 5 초 · 1 MiB · "--" 뒤 URL,
  평문 http 등 거절). checkReleaseFeed 는 로그를 쓰지 않고 FeedCheck (알림 · 이유 한 줄) — 클라이언트는 URL 을 떼어 낸
  스레드 (packaged_task) 에서 읽고 Application::pollLateFeed 가 프레임에서 받아 로그 · "알림" 창.
- 기본 피드 URL 은 넣지 않았다 (공개 채널이 생기는 M7-T4 에서) — 사용자가 줄 때만 외부로 요청한다.
- ADR-0084. 문서: 20 (7.6 · M1-T4 ✅), 18 (0 — 다음 M2-T1 · 6.6), 01 (타깃 표), 15, 17, 13.

**왜**

- 20 7.6 의 공개 채널 읽기. 새 서드파티 없이 (ADR-0072 의 git 과 같은 길) — 대안 (OS API 셋 · libcurl) 은 ADR-0084.

**검증**

- test_user_settings +1 (URL 인자 · 거절 · 거절한 스킴은 curl 을 띄우지 않음), client_safe_mode 에 닿지 않는 https · 평문 http.
- 실행: `SandboxClient --headless --frames 400 --update-feed https://api.github.com/repos/blackvrice/Sandbox/releases` → "새 버전
  없음 (지금 0.4.0, 피드 0 개)", 릴리스가 있는 공개 저장소 피드 (cli/cli) → "새 버전 2.103.3 이 있다 … 받기 · 설치는 직접" 알림.
- 전체 ctest 73/73 · SandboxTests 650 케이스, check_includes 0 위반. CI 는 push 뒤.

**남은 일**

- M7-T4: 공개 채널 · 기본 피드 URL · GitHub Releases 에 묶음 올리기.

---

## 2026-10-29 — v0.5 M1-T4 (3): 배포 묶음 — sbx_release (zip · 기호 · SHA-256) · 실행 파일 옆 데이터 폴더 · CI 아티팩트

**무엇을**

- foundation/io/AppPaths: executablePath (Windows GetModuleFileNameW 선언만 — Console.cpp 처럼 windows.h 없이, Linux
  /proc/self/exe, macOS _NSGetExecutablePath), dataDir(이름, 빌드 때 경로) — 실행 파일 옆 폴더가 있으면 그것.
  SandboxServer · SandboxClient · sbx (new --from) 가 content/ · assets/ 를 이것으로 찾는다. 서버 로그 "콘텐츠 루트 …".
- tools/release: 타깃 sbx_release → make_release.cmake — sandbox-<버전>-<플랫폼>.zip (실행 파일 · content · assets ·
  samples · sdk · docs · README · BUILD.txt, .sandbox · *-saves 빼고) · -symbols.zip (PDB) · SHA256SUMS.txt. cmake -E tar
  --format=zip (세 OS 같은 길, 추가 도구 없음).
- CI windows 잡: 시험을 통과한 RelWithDebInfo 로 sbx_release → actions/upload-artifact (14 일).
- CTest release_bundle. 문서: 20 7.7 · 7.8, 15, 17, 13, 18.

**왜**

- 빌드가 저장소의 절대 경로를 실행 파일에 넣어서, 그대로 zip 으로 옮기면 다른 PC 에서 콘텐츠 · 에셋을 찾지 못했다 — 배포
  묶음 (7.7 · C1 "패키지만 옮겨 실행") 의 바탕.

**검증**

- release_bundle: 묶음을 build/…/unpacked 에 풀어 SandboxServer 가 "콘텐츠 루트 …/unpacked/sandbox-0.4.0-test-x/content",
  ecosystem_small · samples/rabbit_guard (--start-game) 30 틱, sbx doctor 오류 0, SandboxClient --headless 30 프레임.
- `cmake --build --preset windows-msvc-debug --target sbx_release` → zip 9,869,360 바이트 (287 파일) · 기호 zip ·
  SHA256SUMS.txt. 전체 ctest 73/73 (+ release_bundle), check_includes 0 위반. CI 아티팩트는 push 뒤 확인.
- 다른 PC (깨끗한 Windows) 에서 푸는 것은 하지 않았다 — 같은 PC 의 무관한 폴더까지 (M7-T4 수동 QA).

**남은 일**

- M1-T4 마지막: 릴리스 피드 URL (7.6). GitHub Releases 에 올리기는 M7-T4.

---

## 2026-10-29 — v0.5 M1-T4 (2): macOS CI — sbx_net_probe 의 부동소수 from_chars

**무엇을**

- 9ee17fa 의 CI (run 40823345024): windows-msvc · linux-gcc · linux-clang · linux-clang-asan 은 처음으로 통과 (Debug ·
  RelWithDebInfo 빌드 + 전체 ctest — Windows 는 render_tests_warp 포함). macOS 하나만 실패 —
  `tools/net_probe/NetProbeOptions.cpp:24: call to deleted function 'from_chars'` (Apple libc++ 에는 부동소수 from_chars 가
  없다). `__cpp_lib_to_chars` 가 없으면 C 로케일에 묶은 strtod_l (script/lang/Lexer.cpp 가 이미 쓰는 길).

**검증**

- Windows MSVC Debug 빌드 · 전체 ctest 72/72, test_net_probe_options 2 통과. macOS 는 push 뒤 CI (끝에 적는다).

---

## 2026-10-29 — v0.5 M1-T4 (1): CI 를 처음으로 녹색으로 — 경고 = 오류 고침 · render_tests_warp 배리어

**무엇을**

- CI (`.github/workflows/ci.yml` — Windows MSVC · Linux GCC · Clang · Clang ASan · macOS) 가 첫 실행 (2026-10-14) 부터 59 번
  모두 실패 · 취소였다 (gh run view --log-failed 로 확인). 원인은 CI 만 켜는 경고 = 오류 — 로컬 빌드는 꺼져 있어 쌓였다:
  - MSVC: C4702 (JsonVisitor decode 의 가지가 바로 돌려줌 · 시험의 break 루프), C4996 (InspectorPanel strncpy · 시험 getenv),
    C4127 (test_assert 상수 조건)
  - GCC · Clang: -Wmissing-field-initializers (집합 초기화에서 기본값 없는 필드 — ScriptPackProgram::events ·
    SaveOptions::game · Firing::tags · ReportInfo::stack · HostResult::values 에 기본 초기화자 {}, Codegen 의 TypeDesc 는
    도우미로), -Wtrigraphs (Checker 메시지의 "??=" → "?\?="), -Wshadow (setScriptClock 의 clock), -Wunused-local-typedef
- render_tests_warp: 시험 (world passes · imgui · sprites) 이 같은 대상에 두 번 그리며 배리어 "이전 상태" 를 늘 Undefined 로
  줬다 — 실제는 readback 뒤 CopySrc. D3D12 Debug Layer 가 오류로 막아 v0.2 부터 로컬에서 빼고 돌렸다 (18 의 "이 기계에서
  실패") — 엔진이 아니라 시험 버그. 대상 상태를 기억한다.
- project_doctor: 환경 줄 기대값이 Windows 전용이었다 (Linux 는 지원 매트릭스상 경고가 맞다).
- ci.yml 빌드에 `-- -k 0` (실패해도 끝까지 컴파일). 13 8장을 실제 잡 · 현황 · 로컬 재현 방법으로 고침.

**왜**

- M1-T4 완료 기준 "CI 녹색" — 그리고 이식성 문제를 CI 가 잡게 (13 8장의 원래 목적).

**검증**

- Windows MSVC 경고 = 오류 (build/ci-werror): Debug 빌드 · ctest 72/72 (render_tests_warp 포함), RelWithDebInfo 빌드 ·
  ctest 75/75. 정식 프리셋 빌드 · 전체 ctest 72/72 (render_tests_warp 포함 — 다시 넣었다), check_includes 0 위반, det_* 골든
  그대로 (기본 초기화자 · 이름 바꾸기 — 시뮬레이션 동작 무관).
- Linux (Docker ubuntu:24.04 + ci.yml 의 패키지): GCC 13 · Clang 19 Debug 경고 = 오류 빌드 통과, ctest 76/77 — 남은 하나가
  project_doctor 환경 줄 (위에서 고침). Linux ASan · RelWithDebInfo 와 macOS 는 로컬에서 끝내지 못했다 (Docker VM 이 동시
  빌드 넷에 내려갔다) — push 뒤 CI 결과로 본다 (끝에 적는다).

**남은 일**

- M1-T4 나머지: 배포 묶음 (zip · SHA-256) · 릴리스 피드 URL · 지원 매트릭스 문서.
- 로컬 기본 빌드도 경고 = 오류로 할지 (다시 쌓이지 않게) — 정하지 않았다.

---

## 2026-10-29 — v0.5 M1-T3: 사용자 설정 · 안전 모드 · 새 버전 알림

**무엇을**

- apps/client/UserSettings: 사용자 설정 폴더 (SBX_CONFIG_DIR · %APPDATA%\sandbox · macOS Application Support · XDG) 의
  client.json (schemaVersion 1 — uiScale · updateCheck · updateFeed) · input.json (키 바인딩). 클라이언트에 저장되는 사용자 설정이
  처음 생겼다 (그전엔 --input 뿐). 깨진 파일은 "<이름>.broken-<UTC>" 로 옮기고 알림 · 기본값, 더 새 판은 그대로 두고 읽지 않는다.
- --safe-mode: 두 파일 · UI 배율 · 패키지 캐시 (매번 빈 sbx-packages-safe — openWorldSource · LocalServerDesc ·
  NetworkSessionDesc 에 packageCache 자리) 없이 시작.
- apps/client/ReleaseFeed: GitHub Releases "List releases" 형식 피드 (파일) → 새 버전이면 알림만. --update-feed · client.json
  updateFeed (updateCheck false 면 끔). URL 은 [계획] (M1-T4 — 채널 · HTTPS 클라이언트와 함께).
- 알림: 로그 "알림: …" + ImGui "알림" 창 (F1 과 무관, 닫기). ImGuiLayerDesc.uiScale (DPI 배율에 곱한다).
- 시험: test_user_settings 4, CTest client_safe_mode. 문서: 20 (7.5 · 7.6 · M1-T3 · M1-T4 에 피드 URL), 18 (0 · 6.6), 15
  (클라이언트 옵션), 07 8장 (설정 폴더), 17, 13.

**왜**

- 20 7.5 · 7.6, 초안 요구 4 와 21 의 12번 기능 (업데이트 · 복구) 중 v0.5 몫 — 깨진 설정이 시작을 막지 않게, 새 버전을 알게.
- 피드를 파일로 먼저: 공개 Alpha 채널이 아직 없다 (M1-T4) — 없는 URL 을 읽는 코드는 검증할 수 없다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 71/71 통과 (+ client_safe_mode) · SandboxTests 649
  케이스, check_includes 0 위반. 새 경고 없음 (test_client_view.cpp:150 C4702 는 그 파일이 다시 컴파일되며 보인 기존 경고 —
  이번 변경과 무관). det_* 골든 그대로 (시뮬레이션 무관).
- 실행: CTest 출력 — "× 2.00" (uiScale 2) · "알림: 안전 모드 …" · "× 1.00" · "설정 파일 input.json 이 깨져 input.json.broken-
  20261029-032032 로 옮겼다 (JSON 구문 오류)" · "새 버전 99.0.0 이 있다 (지금 0.4.0) — https://example.invalid/v99". 창 모드
  (D3D12) `SandboxClient --console --frames 90 --safe-mode` → 알림 창과 함께 90 프레임 · Shutdown.
- macOS · Linux 의 설정 폴더 경로는 이 환경에서 실행하지 않았다.

**남은 일**

- M1-T4: 피드 URL (HTTPS) · CI · 배포 묶음. 클라이언트 오류 화면 (doctor 문장 · 복사 단추) 은 여전히 [계획].
- 설정을 바꾸는 UI (배율 · 업데이트 확인 끄기) 는 없다 — 파일을 고친다 (M4 다국어 · 접근성 설정과 함께).

---

## 2026-10-28 — v0.5 M1-T2: sbx doctor · sbx report · 충돌 콜스택 · 문맥

**무엇을**

- core/project/Diagnostics: `diagnose` → DiagnosticReport — 영역 (엔진 · 환경 · 패키지 · 매니페스트 · 엔진 범위 · 의존 · 설치 ·
  콘텐츠 · 시작 월드 · 도구) 마다 수준 · 한 줄 문장 · 고치는 법. 검사는 validateProject · readPackageIndex · extractPackage 그대로
  쓰고 결과를 묶어 문장을 붙인다. 엔진 범위는 범위의 비교자로 "더 새 엔진 (엔진 X 이상을 받는다)" · "옛 엔진용" 을 가른다. 깨진
  패키지는 머리 · 목록 (잘렸거나 .sbpkg 가 아님) 과 내용 (목록과 다름) 을 가르고, 풀지 못해도 목록의 엔진 범위를 본다. 지원
  매트릭스 (Windows 통과, Linux · macOS "검증 안 됨" 경고).
- 보고 묶음 읽기 `readReportBundle` · `listReportBundles` · `formatReportBundle` (덤프 알림 · 여는 법 · 버전 차이, 더 새 형식 거절).
- sbx doctor <폴더 | .sbpkg> (오류면 종료 1) · sbx report [<묶음 | 이름>] [--lines] [--reports-dir] (없으면 목록).
- 충돌 처리기: 콜스택 (report.json "stack" — Windows 예외 문맥 StackWalk64 + PDB 기호 · 줄, 파일은 이름만 / POSIX backtrace),
  `crash::setContext` (잠금 — 처리기는 try_lock). 서버는 월드를 연 뒤 game · package · packs 를 문맥에, --crash-test 도 --world
  면 연 뒤. 클라이언트 문맥 connect · world.
- 시험: test_diagnostics 6, CTest project_doctor, crash_report (콜스택 · 문맥 · sbx report). 문서: 20 (7.1 · 7.2 · 7.3 · M1-T2),
  18 (0 · 6.6), 15 (sbx doctor · report · --crash-test), 07 8장, 17, 13.

**왜**

- 20 7.2 · 7.3 · 완료 기준 C2 ("일부러 만든 호환성 문제를 doctor 가 문장으로") 와 초안 요구 4 (에러 대시보드의 로컬 몫).
- 콜스택이 없으면 묶음이 "access violation at 0x…" 뿐이라 덤프를 열 줄 아는 사람만 원인을 본다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 70/70 통과 (+ project_doctor) · SandboxTests 645
  케이스, check_includes 0 위반. det_* 골든 그대로 (시뮬레이션 무관).
- 실행: `sbx doctor samples/rabbit_guard` · `samples/stash` → 영역마다 통과 · "진단: 오류 0 · 경고 0". crash_report_server 묶음을
  `sbx report` 로 — 콜스택 9 프레임 (#0 crashForTest (CrashHandlerWin.cpp:177) · #1 runWorldServer (main.cpp:162) · #2 main …),
  문맥 packs = eco · world, 덤프 알림.
- POSIX backtrace 경로는 이 환경에서 컴파일 · 실행하지 않았다.

**남은 일**

- 클라이언트 오류 화면 (같은 문장 · 복사 단추) · GPU · 드라이버 항목 — [계획] (M1-T3 안전 모드와 함께).
- Release 빌드의 PDB 배포 여부 (기호 없는 콜스택은 모듈+오프셋만) — M1-T4 배포 묶음에서 정한다.

---

## 2026-10-28 — v0.5 M1-T1: 충돌 처리 · 로그 고리 · 보고 묶음 · 민감정보 제거 (새 타깃 SandboxCrash)

**무엇을**

- foundation/log: 최근 줄 고리 (마지막 256 줄 · 줄마다 1,024 바이트 — 싱크와 무관), recentLines · recentLinesForCrash (잠금을 못
  잡아도 읽는다).
- foundation/diag: scrub (비밀 → <SECRET> · 사용자 폴더 — '\' · '/' · 대소문자 → <HOME> · 사용자 이름 낱말 → <USER> · IPv4 → <IP>
  (127.0.0.1 · 0.0.0.0 그대로) · 전자우편 → <EMAIL>), 보고 묶음 createReportDir (<UTC 시각>-<앱>, 같은 초 -2) · writeReport
  (report.json — 앱 · 이유 · 시각 · 버전 · 커밋 · 툴체인 · 명령줄 · 문맥 · 파일 목록, log.txt — 모두 거른다), 보고 폴더
  (SBX_REPORTS_DIR · %LOCALAPPDATA% · XDG).
- platform/crash — 새 타깃 SandboxCrash (의존 Foundation 만 — 서버는 SandboxPlatform 을 링크하지 않고 platform/common 은 OS 헤더
  금지라 따로): Windows SEH → 미니덤프 crash.dmp (dbghelp) · std::terminate · SIGABRT, POSIX 시그널 (대체 스택 · 다시 올림).
  경계 규칙 (SandboxCrash 는 Core · Network · Platform · Render · Editor · ImGui 를 링크하지 않는다).
- SandboxServer · SandboxClient: 시작할 때 처리기 (소유자 열쇠를 비밀로), --crash-test (시험용 — 일부러 충돌).
- 시험: test_diag 3, CTest crash_report_server · crash_report_client. 문서: 20 (7.1 · M1-T1 — 자리를 platform/crash 로 고침),
  01 (타깃 표), 07 8장, 15 (서버 · 클라이언트), 17, 13, 18 (0 · 6.6).

**왜**

- 초안 v0.5 요구 4 (버그 리포트 · 충돌 로그 — 민감정보 제거) 와 완료 기준 C2 (다른 환경의 원인 진단) 의 바탕.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 69/69 통과 (+ crash_report_server · client), 첫
  실행에서. check_includes 0 위반. det_* 골든 그대로 (시뮬레이션 무관).
- 실행: `SBX_REPORTS_DIR=… SandboxServer --world ecosystem_small --port 0 --owner-key HUNTER2SECRET --crash-test` → stderr "충돌
  보고: …/20261028-094757-SandboxServer", 묶음 crash.dmp · log.txt · report.json ("exception 0xC0000005 (access violation) at …",
  version 0.4.0 · commit · toolchain, 명령줄의 열쇠는 "<SECRET>", files [log.txt, crash.dmp]), log.txt 에 마지막 줄 "[error] [crash]
  --crash-test: 일부러 잘못된 메모리에 쓴다".
- Linux · macOS 의 POSIX 처리기는 이 환경에서 컴파일 · 실행하지 않았다 (지원 매트릭스 — 검증 안 됨).

**남은 일**

- M1-T2: sbx report (묶음 읽기 — 덤프에 메모리가 든다는 알림) · sbx doctor. 묶음에 게임 · 패키지 digest 넣기.
- 스택 넘침의 덤프 (별도 스레드에서 쓰기) 는 [계획].

---

## 2026-10-28 — v0.5 계획: Creator Alpha 확장 설계 · 구현 상태 분석 · v0.6~v1.0 배치 (ADR-0078~0083) — 문서만

**무엇을**

- docs/21-PLATFORM-FEATURES.md (분석): v0.1~v0.4 의 구현 상태를 코드 · 시험 · 문서로 대조 (Implemented · Partial · Planned · Missing —
  게임 UI · 다국어 · 오디오 출력 · 충돌 보고 · 자동 업데이트는 Missing, 리플레이 보기 · 관전 · 입력 · Host API 는 Partial), 신규 기능
  12 종의 분석 (겹침 · 신규 · API · 의존 · 서버 권위 · 복잡도 · 버전 · 시험), 외부 참고의 확인 범위 (이 작업에서 외부 원문을 다시 보지
  않았다고 적음), v0.5~v1.0 배치 표와 초기 제안에서 바꾼 것.
- docs/20-CREATOR-ALPHA.md (계획 · 규범): 초안 v0.5 요구 R1~R6 · 완료 기준 C1~C4 그대로 + 확장 X1~X5, 게임 UI (문서 형식 · 배치 ·
  바인딩 · 이벤트 · 입력 순서 · 상한), 게임플레이 API 계약 (접근 표 · 구조 변경 · random · near · 플레이어 · 이벤트 · 신호 · client),
  리플레이 뷰어, 다국어 · 접근성 기반, 실행 경계 · 프로파일, 진단 · 보고 · 채널 · 지원 매트릭스, 제작 UX · 템플릿, 스크립트 개선,
  Phase 7 개 · 마일스톤 M1~M7 · 태스크 34 개 (모듈 · 인터페이스 · 선행 · 시험 · 완료), 데모 · 사용자 흐름 1~9, 시험 · 벤치 계획,
  완료 기준 · 릴리스 차단, 위험.
- ADR-0078 (범위) · 0079 (게임 UI — GraphicsUI 를 기다리지 않음) · 0080 (게임플레이 API) · 0081 (실행 경계 — JIT/AOT v1.x) · 0082
  (v0.6~v1.0 배치) · 0083 (다국어 · 접근성).
- 18-PLATFORM: 0장 (다음 = v0.5 M1-T1), 1장 표, 2장 표의 낡은 줄 (패키지 Partial → Implemented, 노드 캔버스 v0.6, 새 줄), 6장 요약 ·
  6.1 결정 D-12~D-16 · 6.6 v0.5 마일스톤, 7장. docs/README (지도 · 읽는 순서, "프로토콜 지금 13" → 14), 19 의 [계획] 두 곳을 v0.5
  계획으로, 13 · 14 머리에 v0.5 계획 가리키기.

**왜**

- v0.5 진입 전 계획 커밋 (v0.4 와 같은 방식). 요청: 초안 v0.5 를 줄이지 않고 게임 UI · 게임플레이 API · 리플레이 · 다국어를 더하고,
  신규 기능 12 종을 의존에 맞게 v0.6~v1.0 에 배치, 구현은 다음 단계.

**검증**

- 문서만 — 코드 변경 없음. 새 문서 · ADR 의 상대 링크가 모두 실제 파일을 가리키는지 확인 (스크립트). 빌드 · 전체 CTest 를 돌려 바뀐
  것이 없는지 확인 (아래 커밋 직전 실행).
- GraphicsUI (D:\source\GraphicsUI) 는 README · ROADMAP 을 읽어 "연구 단계 · 제품 UI Core 없음" 을 확인했다. 외부 엔진 · 플랫폼의
  공식 문서는 이 작업에서 열어 보지 않았다 (21 3장에 그렇게 적음).

**남은 일**

- v0.5 M1-T1 (충돌 처리 · 보고 묶음). M2-T1 (엔진 컴포넌트 접근 표) 도 선행 없이 시작할 수 있다.
- 열린 결정 D-14 (오디오 출력 백엔드) — M2-T6 에서.

---

## 2026-10-28 — v0.4 M6-T2: 버전 종료 — 요구사항 판정 · 릴리스 노트 · 제품 버전 0.4.0 → v0.4 완료

**무엇을**

- docs/releases/v0.4.0.md: 들어간 것 (M1~M6 · ADR-0071~0077), 호환성 번호 (제품 0.4.0 · 프로토콜 14 · kSimVersion 4 · 세이브 1 · 1 ·
  .sbc 5 · Host API 1 그대로, 매니페스트 3 · pack.json license · dependencies · sandbox.lock 1 · 패키지 형식 2 새것), 초안의 요구마다
  done / deferred / removed 와 근거, 미룬 것의 버전 재할당, 알려진 문제 (심볼릭 링크 시험을 이 PC 에서 건너뜀 · 재현되지 않은 실패
  둘 포함), 데모 · 실패 시 기대 오류.
- CMake project VERSION 0.4.0. 14 7.14 (패키지 명령 시간 — sbx RelWithDebInfo 로 resolve · install · check · build · check <패키지>).
- 18 (0 · 1 · 4장 · 6.4 M6 · 6.5 요구사항 검토 · 7 · 8장), README · docs/README 의 버전 표.

**왜**

- v0.4 의 끝 (ADR-0039 2 — 버전마다 요구사항 판정 · 노트 · 제품 버전).

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 67/67 통과, SandboxTests 636 케이스. 골든 · 데모
  해시 그대로 (rabbit_guard 0x02d03b52e9655a3f · mana_regen 0x51ddbf1f7d1ab7e9 · stash 0xaf95ab21bf58d0cb).
- 실행: sbx --version "sbx 0.4.0", sbx new 의 엔진 범위 ">=0.4.0 <1.0.0". 패키지 명령 시간 (5 번 중앙값): resolve 87 · 68 ms,
  install 193 · 104 ms (빈 캐시 · 캐시), check 61 ms, build 95 ms, check <패키지> 97 ms.

**남은 일**

- v0.5 Creator Alpha 계획 커밋 (진입 조건 · 열린 결정 → ADR · 마일스톤 · 태스크).

---

## 2026-10-28 — v0.4 M6-T1: 패키지 데모 — samples/packages/inventory 를 설치하는 samples/stash, CTest sample_stash

**무엇을**

- samples/packages/inventory (Feature 패키지 1.0.0 · MIT): 컴포넌트 inventory.bag {items · capacity} + export function store ·
  isFull, 서버 시스템 inventory.collect (30 틱마다 하나씩), Prefab inventory.crate.
- samples/stash (게임 sandbox.stash): sbx new (빈 월드) → content/stash (requires inventory — Prefab stash.cart 가 패키지의
  컴포넌트를, 스크립트 stash.bonus 가 "@inventory/bag" 의 함수를 쓴다) → sbx add inventory --path ../packages/inventory --version
  ^1 (sandbox.lock · tsconfig paths) → 클라이언트에서 Ctrl+S 로 시작 월드를 지금 콘텐츠로 저장 (검사 경고 0). playthrough.json
  (상자 넷 · 수레 둘 · 300 단계에 상자 하나, 900 틱 — expect tick · 해시), README.
- .gitignore 에 .sandbox/ (설치 폴더는 잠금에서 다시 만든다). README.md · 15 · 13 5.1 · 17 · 18 (0 · 6.4 · 7장).
- CTest sample_stash (tests/project/sample_package.cmake): 다른 폴더에 저장소 파일만 복사 → 설치 전 check P8 ("설치되지
  않았다") → 빈 캐시 sbx install → sbx test (오류 · 경고 0, 통과) → sample_playthrough.cmake (헤드리스 서버 = 로컬 플레이 · 게임
  패키지로도 같은 결과 줄).

**왜**

- v0.4 의 끝-끝 목표 (ADR-0071 — "다른 제작자의 Feature 를 설치 → 빌드 → 테스트 플레이") 를 저장소의 데모 하나와 CTest 로.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 67/67 통과 (+ sample_stash). det_* 골든 그대로.
- 실행: sbx check samples/stash 오류 0 · 경고 0 (시스템 inventory.collect — .sandbox/packages/inventory/… · stash.bonus —
  content/stash/…), sbx test "통과 playthrough.json — 게임 없음 · tick 900 · hash 0xaf95ab21bf58d0cb", 헤드리스 서버 로그
  "inventory.collect t300: 보관함 7 · 가득 4" · "stash.bonus t450: 아이템 합 100" (상자 5 × 10 + 수레 2 × 25), 스크립트 트랩 0.
  sample_stash: "같은 결과: 게임 결과: 게임 없음 · tick 900 · hash 0xaf95ab21bf58d0cb" · "패키지도 같은 결과".
- 처음 sample_stash 는 설치 전 check 의 기대 문구를 "잠금 없음" 쪽 (P8 "설치하지 않았다") 으로 써서 실패했다 — 샘플은 잠금을
  담으므로 맞는 P8 은 "설치되지 않았다" 다 (엔진은 맞게 동작) — 시험의 기대값을 고쳤다.
- 시작 월드 저장 (Ctrl+S) 은 클라이언트 창에 키 입력이 가야 해서, 다른 알림 창이 포커스를 잡고 있을 때 바탕화면 셸의 클릭
  권한을 받아 창 제목을 눌러 포커스를 옮긴 뒤 했다 (세이브 로그 "월드 저장 'main' (#1): tick 0 · 엔티티 0").

**남은 일**

- M6-T2: 버전 종료 — 요구사항 done / deferred / removed, releases/v0.4.0, 제품 버전 0.4.0.

---

## 2026-10-28 — v0.4 M5-T2: 라이선스 요약 (SBOM) — .sbpkg 형식 2 → M5 완료 (ADR-0077)

**무엇을**

- core/package/GamePackage: 형식 2 (kFormatVersion 2, 1 도 읽는다). index packs = 읽은 팩마다 (팩 id 순) id · version · license ·
  팩 digest · 폴더. 빌드가 파일 목록에서 팩 digest 를 만들고 (packDigestOf — PackSource 와 같은 규칙), readPackageIndex 가 다시
  계산해 견주며 (모양 · 순서 · 폴더 규칙 포함), verifyPackage · extractPackage 가 pack.json 의 id · version · license 와 견준다
  (checkPackClaims). game digest 는 그대로 (파일 목록만).
- sbx build "팩 n — <라이선스> <수> · …", sbx check <패키지> 팩마다 "팩 <id> <version> · <license> · <폴더> · digest …".
- 시험: test_game_package 1 (+ 형식 번호 0 · 3 거절). 문서: ADR-0077, 09 9장, 15 7장, 18 (0 · 6.4 · 7장), 17, 13.

**왜**

- ADR-0071 의 M5 — 배포한 게임에 든 남의 팩과 그 라이선스 · 버전을 패키지만으로, 고칠 수 없게 확인한다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 66/66 통과, 첫 실행에서. det_* 골든 그대로.
- 실행: 프로젝트 팩 eco + 설치한 inv (MIT) 프로젝트 → `sbx build` "팩 2 — MIT 1 · 라이선스 없음 1" → `sbx check <패키지>`
  "팩 eco 0.1.0 · 라이선스 없음 · content/ecosystem · digest a27f8180…", "팩 inv 0.1.0 · MIT · .sandbox/packages/inv · digest
  2f5485be…" (sandbox.lock 의 inv digest 와 같다), 검사 오류 0 → `SandboxServer --world <패키지> --ticks 30 --exit` 종료 0
  (스크립트 inv.tick 호출 1 · 트랩 0).

**남은 일**

- M6-T1: 데모 samples/packages/inventory 를 다른 게임이 설치 → 빌드 → 자동 플레이.

---

## 2026-10-28 — v0.4 M5-T1: 패키지 거부 시험 · 깨끗한 머신 재현 (SBOM 은 M5-T2 로)

**무엇을**

- tests/unit/project/test_package_rejects: 좋은 설치 뒤 나쁜 소스마다 updateProject (sbx update · add 의 길) 가 거절하고,
  매니페스트 · sandbox.lock · .sandbox/packages 의 모든 바이트가 그대로이며 임시 폴더가 남지 않는다 — 충돌 · 설치 훅 (모르는 키
  "postinstall") · id 바꿔치기 · 깨진 JSON · 스크립트 오류 · 16 MiB 넘는 파일 · 절대 경로 · 위로 나가는 path 의존 · Git
  "ext::" · '-' rev (git 실행 0 번) · 심볼릭 링크. 고친 캐시는 소스가 그대로면 잠금 그대로 다시 설치 (캐시도 회복).
- tests/project/project_reproduce.cmake (CTest project_reproduce): 기계 A 에서 new --pack · new · add · build, 다른 폴더 B 에
  저장소에 둘 파일만 복사 · 빈 캐시로 install · build — game digest · .sbpkg · 잠금 바이트가 같다. B 에서 공유 팩을 고치면
  install 이 거절.
- 엔진 코드 변경 없음 (시험이 찾은 결함 없음). 로드맵: SBOM (패키지 형식 2) 을 M5-T2 로 나눴다.
- 문서: 13 표, 09 12장, 18 (0 · 6.4 · 7장), 17.

**왜**

- ADR-0071 의 v0.4 목표 — "깨끗한 머신에서 같은 잠금 파일로 같은 game digest, 충돌 · 악성 패키지는 설치 전에 거절".

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 66/66 통과 (+ project_reproduce), 첫 실행에서.
- project_reproduce: A · B 모두 game digest 3e0e450044a6d280…, 패키지 · 잠금 바이트 같음. B 의 바뀐 소스는 "'kit': 소스 (path)
  가 잠금과 다르다 (digest ede93ddd… → 71fb120a…) — sbx update" 로 종료 2.
- 심볼릭 링크 경우는 이 기계에서 건너뛰었다 ("A required privilege is not held by the client" — 링크를 만들 권한 없음). 링크
  거절 자체는 이 기계에서 확인되지 않았다 (개발자 모드 · 관리자 · Linux CI 에서 돈다).

**남은 일**

- M5-T2: SBOM — .sbpkg index 형식 2 (팩마다 id · version · license · 팩 digest · 출처), sbx build · check 의 라이선스 줄.

---

## 2026-10-28 — v0.4 M4-T3: 에디터의 팩별 목록 (배치 Prefab · 콘텐츠 창) → M4 완료

**무엇을**

- editor/PackGroups groupByPack: 항목 id 의 첫 마디 = 팩, 출처는 그 팩을 읽은 자리 (ContentSourcePack::folder — "content/…"
  프로젝트 · ".sandbox/packages/…" 설치한 패키지 · 그 밖 팩), 차례 프로젝트 → 설치 → 팩 → 기타, 머리 글 ("eco · 프로젝트",
  "inv 0.1.0 · MIT · 설치한 패키지"). ImGui 를 모른다.
- "편집" 패널의 배치 Prefab 목록과 "콘텐츠" 창의 목록이 묶음마다 SeparatorText 머리를 단다 — 묶음이 하나면 머리 없이 지금처럼.
- 시험: test_pack_groups 1. 문서: 10 2장, 18 (0 · 6.4 · 7장), 17, 13.

**왜**

- ADR-0071 8 — 설치한 Feature 팩의 Prefab · 스크립트를 프로젝트의 것과 나눠 찾게 한다 (어느 패키지 · 버전 · 라이선스인지).

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 65/65 통과. det_* 골든 그대로 (에디터만).
- 실행 (화면): sbx new --from ecosystem_small + sbx new --pack inv --license MIT + sbx add → SandboxClient --world <프로젝트> (로컬
  플레이) → "편집" 패널 배치 툴 (3) — "eco · 프로젝트" (eco.grass · eco.rabbit · eco.wolf) 와 "inv 0.1.0 · MIT · 설치한 패키지"
  (inv.thing) 두 묶음. "콘텐츠" 창 Prefab 탭도 같은 두 묶음, 규칙 탭 (eco 만) · 스크립트 탭 (inv 만) 은 머리 없는 한 목록.
  콘텐츠 창의 좁은 목록에서 긴 머리는 잘린다 ("설치한 패키…" — 배치 목록에는 다 보인다).
- 확인 중 스크래치 폴더의 파일 하나 (앞 태스크의 m4t1/game/content/ecosystem/pack.json) 가 0 바이트들로 지워져 있었다 — 이번
  명령이 쓴 파일이 아니고, 저장소는 git fsck · git status 모두 깨끗했다. 같은 무렵 스크래치의 빌드 스크립트가 사라진 일도 있어
  스크래치 (임시 폴더) 쪽 문제로 보고 새 폴더 (m4t3) 에서 다시 했다. 원인은 확인하지 못했다.

**남은 일**

- M5-T1: 거부 시험 (충돌 · 악성 매니페스트 · 깨진 · 고친 파일 · 큰 파일 · 경로 탈출), 라이선스 요약 (SBOM), 깨끗한 머신 재현.

---

## 2026-10-28 — v0.4 M4-T2: sbx test · sbx new --pack (ADR-0076), 에디터 묶음은 M4-T3 으로

**무엇을**

- sbx test <프로젝트>: 프로젝트 검사 → playthrough.json · tests/*.json (scenario::projectPlayScripts) 을 스크립트마다 새로 연
  월드에서 같은 프로세스로 끝까지 (runPlayScript · playStepLimit) → expect. 실패가 하나라도 있으면 종료 1.
- sbx new --pack <폴더> --id <팩> [--license]: core/package/PackTemplate createPack — pack.json · scripts/main.ts (컴포넌트 ·
  export 함수) · scripts/tick.ts (시스템) · prefabs/thing.json, 임시 폴더에서 콘텐츠 검사 · 훑기를 통과해야 제자리로. 기본 라이선스
  LicenseRef-proprietary.
- 로드맵: 원래 M4-T2 의 "에디터 팔레트 · 콘텐츠 창의 패키지별 묶음" 을 M4-T3 으로 나눴다 (도구와 에디터를 한 커밋에 섞지 않는다).
- 시험: test_pack_template 3, test_sbx_options 1, CTest project_pack. 문서: ADR-0076, 13 (5.1 · 표), 15 7장, 18 (0 · 6.4 · 7장), 17.

**왜**

- ADR-0071 7 의 남은 CLI — 패키지 제작 (new --pack) → 설치 (add) → 시험 (test) 을 sbx 로 잇는다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 65/65 통과 (+ project_pack). det_* 골든 그대로.
- 실행: CTest project_pack 이 실제 sbx 로 — new --pack kit --license MIT ("… 팩 kit 0.1.0 · MIT · 파일 4") → 같은 폴더에 다시 new
  --pack 은 종료 2 → sbx new 게임 → add kit --path ../kit → check "시스템 kit.tick — .sandbox/packages/kit/scripts/tick.ts · onTick
  (30 틱마다)" → test "자동 플레이 0 개" · "시험: 통과 0 · 실패 0" → tests/smoke.json (maxTicks 30, expect tick 31) "통과
  tests/smoke.json — 게임 없음 · tick 31" → tests/wrong.json (expect tick 99) 종료 1 "시험: 통과 1 · 실패 1" → samples/rabbit_guard
  "통과 playthrough.json — 게임 Finished …".
- 첫 빌드에서 test_pack_template 의 게임 팩 id 를 "game" 으로 써서 시스템 id "game.twice" 가 엔진 이름공간으로 거절됐다 (S426 —
  검사기가 맞게 거절) — 시험의 팩 id 를 arena 로 고쳤다.

**남은 일**

- M4-T3: 에디터 팔레트 · 콘텐츠 창에서 설치한 팩 · 프로젝트 팩을 나눠 보이기.

---

## 2026-10-28 — v0.4 M4-T1: 팩 사이 스크립트 import "@<팩>/<경로>" — 정적 링크, tsconfig paths (ADR-0075)

**무엇을**

- script/lang/Checker: import "@<팩>/<경로>" → 그 팩의 "@<팩>/scripts/<경로>.ts" (PackImports — 팩마다 직접 의존만, 아니면 ·
  모양 · 없는 파일 S416). 의존 팩 모듈 안의 상대 경로는 그 팩 안에서. 이 팩의 모듈에서 import 로 닿는 모듈만 링크 (검사 · 코드
  생성), 의존 팩의 defineSystem 은 시스템 표에 넣지 않는다. Codegen: 의존 팩 모듈의 export 는 넣지 않는다.
- ContentLoader: 팩마다 컴파일할 때 의존 팩 (이어지는 의존까지) 의 scripts 를 "@<팩>/…" 로 함께, 의존 팩의 진단은 버리고
  (그 팩이 이미 냈다), 의존 팩의 컴포넌트는 등록하지 않는다 (정의한 팩이 한 번).
- script/sdk: generateTsconfig(팩들) — "@<팩>/*" paths · baseUrl · 설치 폴더 include (팩이 없으면 v0.3 바이트 그대로).
  project::refreshTsconfig — 만든 그대로의 tsconfig.json 만 고친다. sbx install · update · add · remove 가 부른다.
- 시험: test_pack_import 2 (링크 · 소유 · 월드에서 도는 함수, S416 넷 · 진단 한 번), test_game_project tsconfig 1.
  문서: ADR-0075, 19 (5 · 14장), 18 (0 · 6.4 · 7장), 15 7장, 17, 13.

**왜**

- ADR-0071 8 — 설치한 Feature 팩의 컴포넌트 · 함수를 게임 팩이 쓴다. VM · 바이트코드 · 세이브 · 복제를 바꾸지 않는 가장 작은
  모델이 정적 링크 (최상위에 상태가 없어 같은 함수를 두 팩이 따로 가져도 뜻이 같다).

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 64/64 통과. det_* 골든 그대로 (import 가 없는
  팩의 바이트코드 · 해시는 그대로 — 의존 팩 파일은 링크하지 않는다).
- 실행: sbx new --from ecosystem_small + content/rpg (requires inv · eco, scripts/regen.ts 가 import { Mana, refill } from
  "@inv/mana") → `sbx add <프로젝트> inv --path ../shared/inv --version ^1` "… · tsconfig.json paths 갱신" (paths "@inv/*" →
  .sandbox/packages/inv/scripts/*, "@rpg/*" → content/rpg/scripts/*) → `sbx check` 오류 0 · "스크립트: 팩 2 · 컴포넌트 1 · 시스템 1"
  "시스템 rpg.regen — content/rpg/scripts/regen.ts · onTick" → `SandboxServer --world … --ticks 61 --exit` 종료 0, 로그
  "[script] rpg.regen t30: mana 0" · "t60" (시작 월드에 inv.mana 개체가 없어 0 — 값이 채워지는 것은 test_pack_import 의 월드가 본다).

**남은 일**

- M4-T2: 에디터 팔레트 · 콘텐츠 창의 패키지별 묶음, sbx test, sbx new --pack.

---

## 2026-10-27 — v0.4 M3-T3: sbx install · update · add · remove, 매니페스트와 잠금의 일치 → M3 완료 (ADR-0074)

**무엇을**

- core/package/Install: installProject (잠금이 없으면 해결해서 만든다, 있으면 잠금 그대로 — 매니페스트와 맞아야 하고 팩마다
  캐시 digest → 없으면 소스를 다시 받아 digest 가 같을 때만), updateProject (Refresh All · One · None — 바뀌면 안 되는 잠긴
  팩이 바뀌면 거절). Lockfile: checkLockMatches (의존마다 잠금에 있고 소스가 같다, 잠금의 팩은 모두 매니페스트에서 닿는다).
- GameProject P8 에 더함: 잠금이 매니페스트와 어긋남, 잠금 없이 path · git 의존. M1-T2 의 "path · git 의존도 content/ 에서
  찾는다" 를 끝냈다 (소스 없는 의존만 content/ — ADR-0074 6).
- sbx install · update [팩] · add <팩> (--path | --git --rev, --version) · remove <팩> (모두 --cache-dir). add · remove 는
  설치가 성공한 뒤에 매니페스트를 쓴다.
- 시험: test_install "명령의 바탕", test_game_project (소스 없는 의존 · 설치 안 한 path 의존 P8), test_sbx_options (새 명령),
  CTest project_install (실제 sbx · 서버). 문서: ADR-0074, 09 12장, 15 7장, 18 (0 · 5.2 · 6.4 · 7장), 17, 13.

**왜**

- ADR-0071 7 의 CLI 와 ADR-0073 7 이 남긴 매니페스트 ↔ 잠금 일치. 잠금 하나로 같은 설치를 재현하고, 한 팩 명령이 다른 팩을
  몰래 바꾸지 않게 한다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 64/64 통과 (+ project_install), SandboxTests 624
  케이스 (+2). det_* 골든 그대로. check_includes 0 위반.
  중간 실행 한 번에서 det_eco_lifecycle 이 1.2 초 만에 실패했다 (보통 16 초 — 출력을 남기지 못했다). 엔진 코드는 그 앞 실행과
  같았고, 따로 세 번 (ctest --repeat until-fail:3) · 직접 실행 · 마지막 전체 실행에서 모두 통과 (D1 · D2 · D5 일치, 골든 그대로) —
  세이브 폴더 입출력이 잠깐 막힌 것으로 보지만 원인은 확인하지 못했다.
- 실행: CTest project_install 이 실제 sbx · SandboxServer 로 — sbx add inv --path ../shared/inv --version ^1 → 매니페스트
  schemaVersion 3 · 잠금 팩 2 · check 의 "(.sandbox/packages/inv)" · 서버 30 틱 → 원본 · 설치 폴더를 지우고 sbx install (캐시에서,
  같은 잠금 바이트) → 고친 설치를 check (종료 1, P8) · 서버 (실패) 가 거절 → install 로 고쳐짐 → 없는 소스의 add 는 매니페스트 ·
  잠금 그대로 → remove 뒤 설치 폴더에서 빠짐 · check 통과.
- 처음 빌드에서 test_install 의 "바뀐 원본" 이 core.transform 에 없는 필드를 써서 설치의 콘텐츠 검사에 걸렸다 (설치 트랜잭션은
  맞게 거절) — 올바른 Prefab 을 더하는 것으로 시험을 고쳤다.

**남은 일**

- M4-T1: 팩 사이 스크립트 import (링크 모델 — 먼저 ADR), sandbox.d.ts · tsconfig 갱신.
- 매니페스트 쓰기가 설치 뒤에 실패하면 잠금과 어긋난다 — 열기가 P8 로 알린다 (ADR-0074 위험).

---

## 2026-10-27 — v0.4 M3-T2: sandbox.lock · 설치 트랜잭션 · 로더가 .sandbox/packages 를 읽기, 열기의 P8 (ADR-0073)

**무엇을**

- core/package/Lockfile: sandbox.lock (lockVersion 1, 팩 id 순 — version · license · 소스 · digest · dependencies) 의 정규형
  쓰기 · 읽기 (모양 오류 모두), lockFromResolution, verifyInstalled (설치 폴더 ↔ 잠금 — 없음 · id · digest · 남는 폴더).
  content/ 팩은 digest 로 잠그지 않는다 (제작자가 고치는 원본 — ADR-0073 2).
- core/package/Install: installPackages — staging 에 캐시의 팩을 훑기 파일만 복사 → digest 확인 → 콘텐츠 검사 (content/ +
  staging) → packages ↔ staging 이름 바꿔 끼우기 + 잠금 원자적 쓰기. 실패하면 프로젝트 그대로.
- ContentLoader: 루트 여럿 (ContentRoot — dir · 표시 접두사). 프로젝트 열기는 content/ 다음 .sandbox/packages 를 읽고, 팩 폴더
  표시가 "content/<팩>" · ".sandbox/packages/<팩>" 이 된다 (contentHash 와 무관 — 골든 그대로).
- GameProject: P8 (잠금 모양 · 고친 · 빠진 · 남는 · 잠금 없는 설치 → 설치 폴더를 읽지 않는다), 의존 요약 줄 끝에 읽은 폴더.
  GamePackage: .sbpkg 가 sandbox.lock 과 설치 팩을 담는다.
- 시험: test_install 4 (잠금 왕복 · 모양, 설치 → 열기 · .sbpkg, P8, 실패한 설치는 그대로). test_game_project 요약 줄 기대값.
- 문서: ADR-0073, 09 12장, 18 (0 · 5.2 · 6.4 · 7장), 15 7장, 17, 13.

**왜**

- ADR-0071 5 · 6 — 받은 남의 팩을 digest 로 고정하고, 고쳐진 팩은 열기 전에 거절한다. 설치는 중간 상태의 프로젝트를 남기지 않는다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 63/63 통과, SandboxTests 622 케이스 (+4).
  det_* 골든 그대로. check_includes 0 위반.
  SandboxTests 를 직접 한 번 돌렸을 때 1 케이스가 실패했으나 (어느 케이스인지 출력을 남기지 못함) 이어서 세 번 · ctest 에서는
  재현되지 않았다.
- 실행 (sbx install 은 T3 라 손으로 설치 — 팩 복사 + `sbx digest` 값으로 잠금): sbx new --from ecosystem_small + 의존 inv
  (path ../shared/inv, eco 를 요구) → 원본 폴더를 지워도 `sbx check` 오류 0, "inv ^1 → 1.2.0 · MIT · path ../shared/inv
  (.sandbox/packages/inv)", Prefab 4 → `SandboxServer --world <프로젝트> --ticks 60 --exit` 종료 0 → `sbx build` → .sbpkg 의 check ·
  서버 30 틱 종료 0. 설치 파일을 고치면 sbx check 종료 1 "P8 — .sandbox/packages/inv: digest a5f48c2a… 가 잠금의 296ce0e6… 와
  다르다", 서버는 ValidationFailed 종료 2. 잠금을 지우면 P8 "설치한 패키지가 있는데 sandbox.lock 이 없다".

**남은 일**

- M3-T3: sbx add · remove · update · install (잠금 그대로), 매니페스트 dependencies 와 잠금의 일치, 열기가 잠금을 확인.
- 열 때마다 설치 팩 전체를 SHA-256 으로 훑는다 — 큰 팩이 늘면 캐시 ([계획], ADR-0073 위험).

---

## 2026-10-27 — v0.4 M3-T1: 의존 그래프 해결 — 팩마다 한 버전 · 범위 확인 · 충돌 · 고정 · 순환, sbx resolve (ADR-0071)

**무엇을**

- core/package/Resolve: 매니페스트 dependencies 에서 너비 우선으로 소스를 받아 (content/ · path → 캐시 · git → 캐시) pack.json 의
  dependencies · requires 를 따라간다. 팩 id 마다 한 버전 — 같은 id 를 다른 소스로 가리키면 받아서 digest 를 견주고 (같으면 하나,
  다르면 충돌), 프로젝트가 직접 적은 팩은 고정 (다른 소스를 받지 않는다). 모든 범위 확인 (고정한 팩도), 순환, content/ 에 없는 팩,
  Git 실행기 없음, Git 패키지의 path 의존, 모양, 자기 자신 — 오류는 모두 모은다. 결과는 팩 id 순 (version · license · digest ·
  소스 · 읽을 폴더 · dependencies · requiredBy). readPackDependencies.
- sbx resolve <프로젝트> [--cache-dir].
- 시험: test_resolve 4. 문서: 09 11장, 15 7장, 18 (0 · 6.4 · 7장), 17, 13.

**왜**

- D-05 (ADR-0071 4) 의 해결 규칙을 코드로 — 잠금 파일 (M3-T2) 과 설치 (M3-T3) 가 이 결과를 쓴다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 63/63 통과, SandboxTests 618 케이스. det_* 골든 그대로.
- 실행: 스크래치 프로젝트 (dependencies {"inv": {"version": "^0.1", "path": "../shared/inv"}}, inv 의 pack.json 이 eco 를 git
  bare 저장소 태그 v0.1.0 으로) → `sbx resolve` "의존 그래프: 팩 2 · 오류 0", eco 0.1.0 · git … @ v0.1.0 · digest ed163556… ← inv,
  inv 0.1.0 · MIT · path ../shared/inv ← project (종료 0).

**남은 일**

- M3-T2: sandbox.lock · 설치 트랜잭션 · 로더가 .sandbox/packages 를 읽기.

---

## 2026-10-27 — v0.4 M2-T2: Git 소스 — 시스템 git 을 셸 없이, sbx fetch → M2 완료 (ADR-0072)

**무엇을**

- core/package/GitSource: url · rev 모양 검사 ('-' 시작 · 공백 · 제어 문자 · "::" 원격 도우미 · ".." 거절 — git 을 띄우기 전),
  fetchGitPack (clone --no-checkout → checkout --detach <rev> → rev-parse HEAD → 꺼낸 폴더를 캐시에, 임시 폴더 지움). 실행기
  (ProcessRunner) 는 부르는 쪽이 넣는다 — core 는 OS 헤더를 모른다.
- tools/sbx/Process: 셸 없는 실행 (Windows CreateProcessW + CommandLineToArgvW 따옴표 규칙, 그 밖 posix_spawnp + addchdir),
  stdout · stderr 를 합쳐 1 MiB 까지, 없는 실행 파일 NotFound.
- sbx fetch --git <URL> --rev <rev> [--id] [--cache-dir].
- 시험: test_git_source 3 (실행기 따옴표 왕복 · 모양 · 가짜 실행기 · 로컬 bare 저장소의 태그 · 커밋 · main · 없는 rev · 다른 id ·
  autocrlf 와 무관한 digest). 문서: ADR-0072, 09 10장, 15 7장, 18 (0 · 6.4 · 7장), 17, 13.

**왜**

- ADR-0071 의 Git 소스. 다른 제작자가 쓴 URL · rev 가 셸 · 옵션 · 원격 도우미로 읽히지 않게 경계를 코드로.

**검증**

- 실행 (스크래치 bare 저장소 — mana_regen 의 eco 팩, 태그 v0.1.0): 처음 `sbx fetch` 의 digest (f2771ff9…, 11,746 바이트) 가 같은
  팩의 `sbx digest` (ed163556…, 11,443 바이트) 와 달랐다 — 이 PC 의 core.autocrlf=true 가 꺼낼 때 LF 를 CRLF 로 바꿨다 (머신마다
  digest 가 달라지는 재현성 버그). 모든 git 호출에 -c core.autocrlf=false -c core.eol=lf 를 넣고 다시 → ed163556… (같다), 시험에도
  넣었다. `sbx fetch --git "--upload-pack=x" --rev v1` → "git URL 은 '-' 로 시작할 수 없다" (종료 2).
- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 63/63 통과, SandboxTests 614 케이스. M2-T1 의 미뤘던 전체
  ctest 는 63/63 통과 (이 작업 전에).

**남은 일**

- M3-T1: 그래프 해결. 로컬 폴더 소스의 digest 는 디스크 바이트 그대로 (autocrlf 로 꺼낸 폴더면 다르다) — M5 재현 시험에서 다시.

---

## 2026-10-27 — v0.4 M2-T1: 패키지 digest · 로컬 소스 · 사용자 캐시, sbx digest (ADR-0071)

**무엇을**

- core/package/PackSource: snapshotPack (팩 폴더 → 파일마다 SHA-256 → packageDigest, 팩 기준 경로 · .git · .svn · .hg 와 캐시 표시
  파일은 뺀다, 링크 · 장치 · 경로 규칙 · 4,096 개 · 16 MiB · 256 MiB 거절, pack.json id 필수), cacheLocalPack (임시 폴더에 복사 →
  다시 훑기 → 이름 바꾸기, 이미 있으면 그대로, 고쳐졌으면 다시, 의존 키와 다른 id 거절), findCachedPack (오프라인 — digest 로만),
  defaultUserCache (SBX_CACHE_DIR · 플랫폼 캐시 폴더), resolveLocalSource.
- sbx digest <팩 폴더> [--cache | --cache-dir].
- 시험: test_pack_source 4. 문서: 09 10장, 15 7장, 18 (0 · 6.4 · 7장), 17, 13.

**검증**

- 빌드 OK (중단된 세션이 남긴 손상된 .obj · vc140.pdb 때문에 다섯 대상의 중간 폴더를 지우고 다시 빌드했다).
- SandboxTests project · tools 스위트 통과 (593 단언). **전체 ctest 는 이 커밋에서 다시 돌리지 않았다** (사용 한도 — 바뀐 것은 새 모듈 ·
  sbx 명령 · 시험뿐, 다음 작업에서 전체를 돌린다). check_includes 위반 0.
- 실행: `sbx digest samples/mana_regen/content/ecosystem --cache-dir <임시>` → "팩 eco 0.1.0 — 파일 17 · 11443 바이트", digest
  ed163556…, "캐시 …/packages/ed163556bc4c75d0 (넣음)", 다시 돌리면 "(이미 있음)".

**남은 일**

- 전체 ctest 확인. M2-T2: Git 소스 (시스템 git · 태그 · 커밋 · 로컬 bare 저장소 시험).

---

## 2026-10-27 — v0.4 M1-T2: 프로젝트 매니페스트 schemaVersion 3 dependencies → M1 완료 (ADR-0071)

**무엇을**

- GameManifest::dependencies (팩 id 순 — pack.json 과 같은 모양: 범위 | {version?, path} | {version?, git, rev}), kManifestSchemaVersion
  3 (1 · 2 도 읽는다, 2 의 매니페스트에 dependencies 는 P1), 모양 · 팩 id · 16 개 상한 P7, 정규형 쓰기 (범위만이면 문자열 —
  writePackDependency).
- loadedPacks = content.packs + 거기 없는 의존 팩 — 프로젝트 검사 · 열기 (월드가 쓰는 팩 P5 검사 포함), .sbpkg 만들기, WorldSource
  가 같이 쓴다. 검사가 범위를 적은 의존마다 불러온 팩의 version 을 확인 (P7) 하고 요약 줄 (ProjectReport::dependencies →
  sbx check "의존:").
- sbx new: 새 프로젝트는 지금 판 (3) — --mode 가 판을 2 로 낮추던 것을 max 로.
- 시험: test_game_project +2 (매니페스트 3 · 프로젝트 검사의 의존), 판 숫자 기대 갱신 (test_game_project · project_demo.cmake). 문서: 18 (0 · 5.2 · 6.4 · 7장), 15, 13.

**왜**

- 게임 프로젝트가 쓰는 패키지와 그 범위를 매니페스트에 적어야 해결 · 잠금 (M3) 이 그것을 출발점으로 삼는다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 63/63 통과, SandboxTests 607 케이스. det_* 골든 그대로.
  (첫 실행에서 project_demo_protect 가 sbx new --mode 의 판을 2 로 고정해 보고 있어 실패 — "2 이상" 으로 고치고 project_* 12 개를 다시
  돌렸다.)
- 실행: rabbit_guard 복사본 (schemaVersion 3, content.packs ["eco"], dependencies {"inv": {"version": "^0.1", "path":
  "../shared/inv"}}) — `sbx check` → "의존: 1 / inv ^0.1 → 0.1.0 · MIT · path ../shared/inv (받기는 [계획 v0.4 M2] — 지금은
  content/)", 오류 0 (종료 0). `SandboxServer --world <그 폴더> --start-game --ticks 30 --exit` → "팩 2 개" 로 열고 tick 30.
  (처음에 --start-game 없이 돌려 게임 모드의 로비에서 틱이 오르지 않아 멈춘 것은 실행 실수 — 끝냈다.)

**남은 일**

- M2-T1: 패키지 digest · 로컬 폴더 소스 · 사용자 캐시 · 오프라인.

---

## 2026-10-27 — v0.4 M1-T1: pack.json 의 license · dependencies, SemVer 범위 "~" · "*", 검사 V12 (ADR-0071)

**무엇을**

- core/content/PackManifest: SPDX 식의 모양 검사 (식별자 · "+" · LicenseRef- · AND · OR · WITH · 괄호, 연산자 대문자, 256 바이트),
  의존 하나 (범위 문자열 | {version?, path} | {version?, git, rev} — 상대 경로만 · git 은 rev 필수 · 모르는 키 거절).
- ContentLoader: pack.json 에 license · dependencies (키는 requires 와 같은 뜻 — 로드 순서 · 팩 경계, 자기 자신 · core 거절),
  PackInfo::license · packages. 팩을 다 찾은 뒤 범위를 적은 의존마다 찾은 팩의 version 이 SemVer · 범위 안인지 (V12 — "팩 'a' 은
  'b' ^1.2 을 요구하는데 'b' 은 1.1.9 이다"). 범위가 없으면 version 을 보지 않는다 (지금 팩들 그대로). 소스 (path · git) 는 기록만.
- SemVer: "~1.2.3" (= >=1.2.3 <1.3.0) · "~1.2" · "~1" · "*" (모든 버전, 프리릴리스 포함). "||" · "1.x" · 하이픈은 계속 Unsupported.
- 시험: test_pack_manifest 4 · test_semver +1 (기존 "~" · "*" 거절 줄을 바꿨다) · test_game_project (engine 범위 예). 문서: 11 1.3 · V12, 18 (0 · 4장 · 6.4 · 7장),
  17, 13.

**왜**

- v0.4 의 패키지 = 콘텐츠 팩 (ADR-0071). 정체성 · 라이선스 · 의존 범위를 매니페스트에 적고 확인하는 것이 해결 · 잠금 (M3) 의 바닥.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 63/63 통과 (첫 실행에서 unit_project 의 매니페스트
  시험이 "~0.1" 을 거절 예로 쓰고 있어 실패 — 이제 맞는 범위라 "0.x" · "^0 || ^1" 로 바꾸고 다시 돌렸다). SandboxTests 605 케이스.
  det_* 골든 그대로 (콘텐츠 · 시뮬레이션 변경 없음). check_includes 위반 0.
- 실행: rabbit_guard 복사본에 팩 inv ({"license": "MIT", "dependencies": {"eco": "^0.1"}}) 을 더해 `sbx check` → 오류 0 (종료 0),
  범위를 "^0.2" 로 → "content/inv/pack.json:/dependencies/eco: 오류 V12 — 팩 'inv' 은 'eco' ^0.2 을 요구하는데 'eco' 은 0.1.0 이다"
  (종료 1).

**남은 일**

- M1-T2: 프로젝트 매니페스트 schemaVersion 3 dependencies · sbx check 의 의존 요약. 소스에서 받기는 M2.

---

## 2026-10-27 — v0.4 Package Manager 계획 · D-05 결정 (ADR-0071)

**무엇을**

- ADR-0071: 패키지 = 콘텐츠 팩 (pack.json 에 version · license · dependencies), 프로젝트 매니페스트 schemaVersion 3 dependencies,
  소스 = 로컬 폴더 · Git (시스템 git) · 오프라인 캐시 (digest), D-05 — 팩 id 마다 한 버전 · 소스가 곧 버전 · 범위는 확인 · 다른
  소스는 충돌 (프로젝트 고정이 이긴다) · 범위 문법에 "~" · "*", sandbox.lock, 트랜잭션 설치 (실패면 그대로) · 설치 훅 없음,
  v0.4 밖 (Registry · 서명 · 권한 심사 · 원격 받기 · 여러 버전 공존 · EULA).
- 18: 0장 (v0.4 ◐ 계획 · 다음 M1-T1), 1장, 4장 (제품 버전 0.3.0 · 범위 문법 예정), 6.1 D-05 결정, 6.4 마일스톤 · 태스크 (M1 정체성 ·
  M2 소스 · 캐시 · M3 해결 · 잠금 · 설치 · M4 Export/Import · M5 보안 · 재현 · M6 E2E · 릴리스), 7장 문서 계획.

**왜**

- v0.3 이 끝났다 — 다음 버전에 들어가기 전에 범위와 열린 결정 (D-05) 을 정하고 태스크로 쪼갠다 (ADR-0039 2). 지금 있는 팩 · .sbpkg ·
  SemVer 위에 쌓는다.

**검증**

- 문서만 바꿨다 (코드 · 빌드 그대로 — 바로 앞 커밋 38ea924 의 ctest 63/63). 링크한 ADR · 문서 파일이 있는지 확인했다.

**남은 일**

- v0.4 M1-T1: pack.json 넓히기 · 범위 "~" "*" · 검사 V12.

---

## 2026-10-27 — v0.3 종료: 요구사항 done / deferred / removed, 릴리스 노트, 제품 버전 0.3.0 (v0.3 M6-T3)

**무엇을**

- CMake project VERSION 0.3.0 (sbx · SandboxServer · SandboxClient --version = 0.3.0, sbx new 의 engine 범위 기본값 ">=0.3.0 <1.0.0").
- 릴리스 노트 docs/releases/v0.3.0.md: M1~M6 · 호환성 번호 (프로토콜 14 · kSimVersion 4 · .sbc 형식 5 · Host API 1 · 지문 · 세이브
  1 · 1 그대로) · 초안 요구 (3장 8 · 5장 4 · 6장 데모 · 9장 DoD) 의 done / deferred / removed · 미룬 것의 버전 재할당 · 알려진 문제 ·
  데모 재현 명령과 실패 시 기대 오류.
- 18 (0장 v0.3 ✅ · 다음 = v0.4 계획, 1장, 6.2 T3 ✅ · M6 · v0.3 완료, 6.3 요구사항 검토, 7 · 8장), 19 머리, README · docs/README ·
  16 의 버전 표시.

**왜**

- v0.3 완료 기준 (초안 5장) 이 모두 자동 시험으로 섰다 — 버전을 닫고, 못 한 것을 다음 버전에 이름으로 남긴다 (DoD 9-4).

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 63/63 통과 (det_* 골든 · v0.2 데모 해시 · v0.3 데모 해시
  그대로 — 시뮬레이션 변경 없음, kSimVersion 4). SandboxTests 600 케이스. `sbx --version` → 0.3.0.

**남은 일**

- v0.4 Package Manager 계획: 18 6장을 마일스톤 · 태스크로 (새 6.4), 열린 결정 D-05 를 ADR 로. v0.1 실기 검증 (18 1.1) 그대로.

---

## 2026-10-27 — v0.3 M6-T2: 스크립트 보호 시험 · 바이트코드 변형 퍼즈 · script.regen 벤치 (ADR-0070)

**무엇을**

- tests/unit/script/test_script_protection (5): 무한 루프 · 무한 재귀 · 메모리 폭탄 시스템 (쓰기를 먼저 하고 끝나지 않는다) → 그
  시스템만 3 번 트랩 · 꺼짐, 끝 WorldHash = 그 시스템이 없는 콘텐츠의 해시. client 무한 루프 → 그 시스템만. 엔진 컴포넌트 —
  손으로 고친 컴포넌트 표는 검증기가, 엔진 ref 는 Host 가 거절. 무작위 개체 · ctx 위조 2,000 번 · 서버 핸들을 클라이언트 Host 에.
  직렬화한 모듈의 결정적 변형 3,000 개 — 거절 또는 검증된 모듈, 검증된 것은 함수를 불러도 죽지 않는다.
- 검증기: (1) 컴포넌트 표의 엔진 이름공간 거절 (새 규칙 — .sbc 형식 그대로), (2) 퍼즈가 찾은 버그 — CALLH 결과가 Entity[] 일 때
  없는 결과 레지스터를 범위 확인 전에 F->regs[in.a] 로 읽던 것 (Debug 단언 · Release 에선 범위 밖 읽기) 을 고쳤다.
- bench/ScriptBench — script.regen: 스크립트 컴포넌트 개체 10k (--quick 1k), 서버 시스템 하나가 매 틱 질의 · 읽기 · 쓰기, 스크립트
  없는 같은 월드와 tick 비교, 진단 시계로 스크립트 ms/틱 · ns/개체 · 연료/개체.
- 문서: ADR-0070, 19 (0 · 12 · 24장), 14 (2장 표 · 6장 후보 · 7.13 측정), 18 (M6-T2 ✅ · 다음 M6-T3), 13, 17.

**왜**

- v0.3 완료 기준의 "실행량 초과 · 권한 위반 · VM 크래시 보호" 를 끝 결과로 판정 (죽지 않는다 + 흔적이 없다). 스크립트 비용의
  기준 수치.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 63/63 통과 (det_* 골든 그대로). SandboxTests 600 케이스.
  check_includes 위반 0.
- 퍼즈: CTest 3,000 개 (거절 2,918 · 검증 82 · 부른 함수 328), 한 번 300,000 개 (씨앗 777 — 거절 292,030 · 검증 7,970 · 부른 함수
  31,880, 크래시 0, 약 22 초 Debug).
- 실행: 마나 콘텐츠 + 무한 루프 · 메모리 폭탄 시스템의 `SandboxServer --world ecosystem_small --content-root <루트> --ticks 90 --exit`
  → "eco.bad.loop … OutOfFuel" · "eco.bad.bomb … OutOfMemory" 3 번 뒤 꺼짐, 틱 90 해시 0xe7f8e361bd4eb697 = 나쁜 스크립트 없는 루트.
- 벤치 (MSVC 19.44 RelWithDebInfo, build/bench — SBX_BUILD_BENCH=ON, 사용자 PC 28 논리 코어): `sbx_bench --only script` →
  10k: tick 10.13 ms (스크립트 없이 0.193) · 스크립트 9.93 ms/틱 · 993 ns/개체 · 연료 59/개체, --quick 1k: 0.878 ms/틱.
  참고 sim.random_walk 10k 1.14 ms. 머신 기준선 파일은 만들지 않았다 (전체 실행이 아니라서).

**남은 일**

- M6-T3: 버전 종료 (요구사항 판정 · 릴리스 노트 · 0.3.0). 스크립트 Host 경로 최적화 (핸들 · 쓰기 버퍼 · 배치) 는 14 6장 조건으로
  [계획], 커버리지 퍼즈 (libFuzzer) 는 v0.4 검토.

---

## 2026-10-27 — v0.3 M6-T1: 스크립트 데모 samples/mana_regen · E2E (ADR-0069)

**무엇을**

- 계획의 M6-T1 (데모 + 보호 시험 + 10k 벤치) 을 셋으로 나눴다 — 이번은 데모 E2E, T2 = 보호 시험 · 벤치, T3 = 버전 종료 (18 6.2).
- samples/mana_regen (게임 모드 없음): 생태계 팩 복사본 + scripts/ — mana.ts (컴포넌트 eco.mana {current · max · regen}),
  regen.ts (server — 15 틱마다 채움 · 10 초마다 로그), newborn.ts (server — spawn 이벤트 → 마나 50), hud.ts (client — 토끼 위 값 ·
  "스크립트" 칸). 토끼 Prefab 에 eco.mana, 행동 eco.energize (조건 target.eco.mana.current >= 30 → 마나 −30 · 기운 +30), 키 R.
  스크립트를 넣은 콘텐츠 루트로 `sbx new --from ecosystem_small --content-root` — 시작 월드의 토끼 75 마리가 마나 50.
  playthrough.json (8 배속 · 기운 주기 20 번 · 1800 틱 · expect tick · 툴체인별 해시), README.
- CTest sample_mana_regen: sample_playthrough.cmake 에 RESULT_MATCH · SERVER_MATCH · CLIENT_MATCH 매개변수와 샘플 이름의 패키지
  파일을 더해 같은 스크립트로 — 헤드리스 서버 = 로컬 플레이 (프로젝트 · 패키지), 서버 끝 줄의 스크립트 시스템 · 트랩 0, 클라이언트
  끝 줄의 client 시스템.
- unit_core test_mana_regen_sample 4: 열기 · 자동 플레이 두 번 같다 (기운 주기 받아들여진 수까지) · 세이브 → 로드 → 이어 돌린 해시 ·
  로컬 세션 (멈춘 뒤 복제 월드의 마나 바이트 = 서버, client 글자 수, Inspector 값 · ChangeComponent 편집).
- sbx check 의 스크립트 요약에 " · client onUpdate".
- 문서: ADR-0069, 18 (M6 셋으로 · T1 ✅ · 다음 M6-T2), 19 (0 · 23장), 13 5.1, 15 7장, 17, README.

**왜**

- v0.3 완료 기준 "스크립트로 Mana Component · Regeneration System" 을 사용자가 따라 할 예제와 자동 검증으로. 컴포넌트 · 주기 ·
  이벤트 · client · Rule 연결을 한 게임에서 다 쓴다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 63/63 통과 (+ sample_mana_regen 약 36 초, det_* 골든
  그대로). SandboxTests 595 케이스. check_includes 위반 0.
- 실행: `sbx check samples/mana_regen` 오류 0 · 경고 0 (시스템 3). `SandboxServer --world samples/mana_regen --script …` 와
  `SandboxClient --headless --world samples/mana_regen --script …` 둘 다 "게임 결과: 게임 없음 · tick 1801 · hash
  0x51ddbf1f7d1ab7e9", 서버 로그 "토끼 75 · 마나 합 6480" (t300) … "토끼 124 · 마나 합 12084" (t1800), 클라이언트 끝 줄
  "[eco.mana.hud] 토끼 124 · 마나 가득 108".
- 창 (ImGui) 에서 R 키 · 글자를 눈으로 보지는 못했다 — 행동 · 표시는 자동 플레이와 세션 시험이 본다.

**남은 일**

- M6-T2: 보호 시험 (무한 루프 · 권한 위반 · 불법 바이트코드 · 핸들 위조) · 10k 대상 벤치 (sbx_bench 스크립트 단계). M6-T3: 버전 종료.

---

## 2026-10-27 — v0.3 M5-T4: 스크립트 프로파일 — 주입한 진단 시계, ServerStats 스크립트 표, "스크립트 프로파일" 패널 (ADR-0068, 프로토콜 14)

**무엇을**

- core/script/ScriptClock (u64 (*)() noexcept — 단조 나노초): ScriptSystemAdapter · ClientScriptSystems 의 setClock,
  SimulationWorld::setScriptClock (다시 만든 어댑터에도). 시계가 있으면 호출마다 앞뒤를 재어 통계에만 (ScriptSystemCounters::nanos ·
  maxNanos, 틱 · 프레임 통계 nanos, 클라이언트 시스템별 지난 연료 · 시간). describeScriptSystems · describeClientScriptSystems 에
  " · 시간 <합> ms · 최대 <호출 하나> ms" (시계가 있을 때만 — sbx_sim_check 끝 줄은 그대로).
- ServerHost: 단계마다 그 월드에 steady_clock 시계를 넣고, ServerStats (1 초) 끝에 windowSeconds · 스크립트 시스템 표 (창의 호출 ·
  연료 · 시간 = 누적 차이, 누적 트랩 · 예산 · 건너뜀 · 최대 연료 · 최대 시간 · 꺼짐, 64 줄 · scriptsOmitted). 프로토콜 13 → 14.
- 클라이언트: IWorldSession::scriptProfile — 서버 표 + client 시스템의 최근 1 초. apps/client/ui/ScriptPanel 의 "스크립트 프로파일"
  패널 (서버 · 클라이언트 표 — 호출/초 · 연료/호출 · ms/초 · ms/호출 · 최대 ms · 최대 연료 · 트랩 · 예산 · 건너뜀 · 상태,
  scriptProfileRow). M5-T3 의 "스크립트" 칸 안 통계 접기는 이 패널로 옮겼다 (ScriptOverlayInfo::systems 없앰).
- sbx_net_probe: 받은 서버 스크립트 표를 줄마다.
- 시험: test_client_scripts +1 (시계 — 해시 그대로), test_client_script_session +1 (프로파일 세션 · 패널 · 줄 계산),
  test_messages +1 (표 왕복 · 상한), 프로토콜 14. 문서: ADR-0068, 08, 19 (0 · 9 · 19 · 21 · 22장), 18 (M5-T4 ✅ · M5 완료 · 다음
  M6-T1), 10 9장, 15, 17, 13.

**왜**

- 통계에 시간이 없어 "어느 스크립트가 느린가" 를 볼 수 없었고, 끝 줄로만 보였다. 게임을 돌리면서 서버 · 클라이언트 표를 본다.
- 04 (시뮬레이션은 벽시계를 보지 않는다) 를 약속이 아니라 경계로: core 는 시계를 모르고, 부르는 쪽이 넣은 값이 통계로만 흐른다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 62/62 통과 (det_* 골든 그대로 — kSimVersion 4).
  SandboxTests 591 케이스. check_includes 위반 0.
- 실행 (스크래치 clientroot — 생태계 + Mana 스크립트 + client 시스템 eco.hud):
  `SandboxServer --world ecosystem_small --content-root <clientroot> --port 7791 --ticks 240 --exit` 에
  `sbx_net_probe --connect 127.0.0.1:7791 --content-root <clientroot> --seconds 3` → 1 초마다 "스크립트 eco.mana.regen: 창 1.03 초
  호출 1 · 연료 4564 · 1.289 ms | … 최대 1.430 ms", 서버 끝 줄 "스크립트 eco.mana.regen: 호출 8 · … · 시간 10.68 ms · 최대 1.510 ms".
  `SandboxClient --headless … --frames 120` 끝 줄 "클라이언트 스크립트 eco.hud: 호출 116 · … · 시간 259.15 ms · 최대 6.030 ms"
  (Debug — 프레임 하나 약 2.2 ms, 글자 75).
- 성능: 시뮬레이션 경로는 호출마다 시계 포인터 확인 하나 (시계를 넣으면 steady_clock 두 번) — 벤치는 돌리지 않았다. sbx_bench
  스크립트 단계는 M6-T1 (저장소 콘텐츠에 스크립트가 아직 없다).
- 패널을 창에서 눈으로 보지는 못했다 — 그리기는 헤드리스 ImGui 시험이 부른다.

**남은 일**

- M6-T1: 데모 samples/mana_regen · 보호 시험 · 10k 대상 벤치 (스크립트 단계 — 시계를 넣어 시스템별 시간). 함수별 프로파일 · 기록
  그래프 · 패널에서 시스템 끄고 켜기 · Native 시스템별 시간 (ServerStats) 은 [계획].

---

## 2026-10-26 — v0.3 M5-T3: 클라이언트 스크립트 최소 — domain "client" · onUpdate, 복제 월드 읽기 · 화면 글자 (ADR-0067)

**무엇을**

- 계획의 M5-T3 (IClientContext 최소 + 프로파일) 을 둘로 나눴다 — 이번은 클라이언트 스크립트, 프로파일은 M5-T4 (18 6.2).
- Host 표: 주인 ClientContext · 도메인 Client 항목 8 — client.tick · frame · dt · read · has · query (복제 월드, netId 순) · label ·
  print (새 효과 display). 더하기만이라 kHostApiVersion 1 그대로, 지문 0388e85856c3e9f3 → e02f109682ecb304. AbiType::ClientContext
  를 검사기 · 코드 생성 · 검증기 · .sbc 읽기 · d.ts 에.
- 검사기: defineSystem({ domain: "client", onUpdate(ctx) }) — domain 을 먼저 읽어 (리터럴, 키 순서와 무관) 메서드의 ctx 를
  ClientContext 로. client 시스템의 onTick · onStart · onStop · onEvent · intervalTicks · events · eventsPerTick, server 시스템의
  onUpdate, 상수 이름 domain 은 S426 (한 잘못에 진단 하나).
- .sbc 형식 4 → 5: 시스템 표에 도메인 (u8) · onUpdate. 검증기가 client = onUpdate 하나 · (ClientContext?) → void · 주기 1 · 구독
  없음, server = onUpdate 없음. 역어셈블 "system <id> <파일> client onUpdate fn n".
- 바인딩 계약을 도메인마다: BasicHostBinding<Host> · HostBindingShape · checkHostBindingShapes(…, 도메인) — 서버 hostBindings 는
  Server 항목만, 다른 도메인 항목의 구현은 문제. 컴포넌트 값 → VM 칸 변환을 ScriptValues.hpp 로 꺼내 서버 · 클라이언트가 나눈다.
- core/script/ClientScriptHost (IHost — 복제 월드 읽기, 줄마다 256 바이트 · 프레임마다 글자 1024 · 줄 64, 트랩이면 그 호출의 표시
  버림) · ClientScriptSystems (프레임마다 onUpdate, 프레임 연료 2,000,000, 트랩 3 번이면 끔 — 메모리에만, 통계 ·
  describeClientScriptSystems).
- 서버: ScriptSystemAdapter 가 client 시스템을 건너뛰고, SimulationWorld 는 server 시스템이 있을 때만 어댑터를 만든다
  (ScriptPrograms::systemCount(도메인)). 어댑터를 다시 만들 때 새 것을 먼저 만들고 바꿔 낀다 (옛 자리를 다시 써서 "다시 만들었다"
  시험이 우연에 기대던 것).
- 클라이언트: NetworkSession 이 콘텐츠 (오버레이 포함) 에 client 시스템이 있을 때 ClientScriptSystems 를 두고 스냅숏 적용 뒤
  돌린다 (바이트코드가 바뀌면 새로). IWorldSession::scriptOverlay → apps/client/ui/ScriptPanel 이 글자를 개체의 그린 자리 위에,
  줄을 "스크립트" 칸에 (패널을 숨겨도). 헤드리스 끝 줄에 시스템 통계 · 마지막 프레임 줄.
- d.ts: SystemDefinition.domain?: "server" | "client", onUpdate?(ctx: ClientContext), interface ClientContext.
- 시험: test_client_scripts 5 · test_client_script_session 1, 기존 시험의 형식 5 · 지문 · 서버 바인딩 수 · S426 문구 갱신.
  문서: ADR-0067, 19 (0 · 9 · 10 · 12 · 14 · 17 · 19 · 21장), 18 (M5-T3 ✅ · T4), 10 9장, 11 11장, 15, 17, 13.

**왜**

- 게임 제작자가 서버 규칙과 함께 화면 쪽 표시 (개체 위 값 · HUD 줄) 를 같은 언어로 쓰게. 읽기 · 표시만이라 서버 권위 ·
  결정론 · 해시 · 세이브에 닿지 않는다 — 쓰기 · 명령은 서버 검증을 다시 거쳐야 해서 최소 범위 밖.
- 도메인을 주인 타입으로 가르면 서버 항목 (ctx.write · ctx.log) 을 클라이언트 코드에서 부르는 일이 타입 검사에서 막힌다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 62/62 통과 (det_* 골든 그대로 — kSimVersion 4).
  SandboxTests 588 케이스. check_includes 위반 0.
- 실행 (스크래치 clientroot — 생태계 팩 + M4 의 Mana 스크립트 + client 시스템 eco.hud: 마나 있는 개체마다 글자 · 합계 줄):
  `SandboxClient --headless --world ecosystem_small --content <clientroot> --frames 120` → "클라이언트 스크립트 eco.hud: 호출 116 ·
  트랩 0 · … 최대 4348", "마지막 프레임 116: 글자 75 · 줄 1", "[eco.hud] tick 58 frame 116 rabbits 75 mana 3825".
  `SandboxServer --world ecosystem_small --content-root <clientroot> --ticks 60 --exit` 의 끝 줄은 서버 시스템 둘뿐 (eco.hud 없음).
- 성능: 서버 시뮬레이션 경로는 client 시스템을 건너뛰는 비교 하나뿐이라 벤치를 돌리지 않았다. 클라이언트 프레임 비용은 위 실행의
  연료 (프레임 평균 약 4,300 · 토끼 75) — 시간 측정은 M5-T4 프로파일에서.
- 창 (ImGui) 의 글자 · 칸을 눈으로 확인하지는 못했다 — 그리기 함수는 헤드리스 ImGui 시험이 부르고, 자리 계산은 카메라 변환 그대로.

**남은 일**

- M5-T4: 프로파일 (서버 · 클라이언트 스크립트 시스템의 연료 · 시간을 에디터 · 패널에). 클라이언트 스크립트의 명령 보내기 · 입력 ·
  그리기 · 엔진 컴포넌트 읽기 · 개체 참조 풀기는 [계획] (M6 데모가 요구하면).

---

## 2026-10-26 — 문서 정리: 입구 · 상태 줄 · 소스 지도 · 남은 [계획] 표시를 코드와 맞춤

**무엇을**

- 입구: README.md (Phase 12 시점의 상태 문단 → 버전 표 · 핵심 기술 · 해 보기 · 스크립트 예 — 예는 sbx check 로 컴파일 확인),
  docs/README.md (지도의 성격 · 설명 · 0장 "지금 어디인가" · 읽는 순서에 스크립트 · 게임 제작, Phase 0 문구 뺌), AGENTS.md 1장
  ("지금" = 18-PLATFORM 0장, 스크립트 코드 → 19).
- 상태: 16-ROADMAP 을 v0.1 Phase 이력 문서로 (머리 · 4장의 Phase 3 티켓 목록 → 남은 실기 검증), 18-PLATFORM (기준일 · 0장 v0.3
  진행 · 1장 · 2장 표의 SandboxScript · 사용자 Component 행이 Planned → Implemented, 사용자 System · 스크립트 도구 행, 3장 모듈).
- 17-SOURCE-MAP 2장: 설계 때의 폴더 트리 → 실제 트리 (없는 Validator · CommandApplier · time/ · metrics/ · Miniaudio 를 빼거나
  [계획] 으로, script/ · core/game · trigger · project · package · scenarios · script 를 넣음), 4장 "이 기능은 어디에?" 줄 더함.
- 규범 문서 머리의 상태 줄: 01 · 02 · 03 · 04 · 09 · 10 (설계 → 규범) · 11 · 13 · 15 에 v0.2 · v0.3 을. 15 4장 타깃 표에
  SandboxScript.
- 구현된 것에 남은 [계획]: 02 (Prefab · Binary Visitor · Opaque · EntityRef 복제), 03 (4.1 검증 · 스크립트 단계), 19 (M1~M3 에
  구현된 9 곳 — 검사기 · f32 · 쓰기 버퍼 · VM · .sbc 머리), 11 (점수 이벤트), 13 (--replay-roundtrip), 06 ([계획 12B]),
  14 · 16 ([계획 15] — Phase 15 가 끝났다).
- 같은 날 따로: `script:` 커밋 — 진단 문구 · 주석의 낡은 마일스톤 (ctx.random [계획 v0.3 M2] 등).

**왜**

- 문서 입구 (README · 지도 · AGENTS) 가 Phase 0 · 12 시점에 머물러 지금 어디인지 · 무엇이 있는지 알 수 없었다. 버전 계획으로
  넘어간 뒤 16 과 18 의 몫이 겹쳤다 — 16 = 이력, 18 = 지금 · 다음으로 나눴다.

**검증**

- 문서 안 상대 링크 전부 (README · AGENTS · docs/*.md) 가 있는 파일을 가리킨다 (스크립트 확인 — 끊긴 링크 0).
- [계획] 표시마다 코드를 찾아 보았다 (예: --record-replay · 오토세이브 · Miniaudio · Chat · TagMask · D6 은 아직 없어 그대로).
- `script:` 커밋: 빌드 · ctest 62/62 (render_tests_warp 제외).

**남은 일**

- docs/adr/README.md 의 표 다시 맞춤 (공백) 은 이 작업 전부터 작업 트리에 있던 바깥 변경이라 넣지 않았다.

---

## 2026-10-26 — v0.3 M5-T2: 스크립트 오버레이 · 에디터 "콘텐츠" 창의 스크립트 편집 (ADR-0066, 프로토콜 13)

**무엇을**

- 오버레이 종류 Script (4): 항목 = 팩의 scripts/ 파일 하나, id = "<팩>.<경로 마디를 '.' 로>" (`scriptOverlayId` ·
  `scriptOverlayPath`), 값 {"id", "source"}. 세이브 overlay/scripts/<id>.json. 오버레이 지문은 v0.2 의 넷 다음 종류가 비어 있으면 넣지
  않는다 (스크립트 없는 오버레이 · 세이브 해시가 그대로 — 시험이 옛 계산과 맞춘다). 프로토콜 12 → 13.
- ContentLoader: 오버레이에 Script 항목이 있으면 0 단계에서 소스를 팩 파일 목록에 넣고 (바꾸기 · 더하기 — applyScriptOverlay) 다시
  컴파일. 컴포넌트 정의 지문 (정의 자리 빼고) · id 목록이 팩 DB 와 다르면 V11, 카탈로그는 팩 DB 의 것을 나눈다. 구독 태그 풀기는
  이번에 컴파일한 것에만. loadOverlay 는 Script 를 건너뛴다.
- SimulationWorld::syncScriptSystems: 콘텐츠의 바이트코드가 바뀌면 (생성 · 오버레이) 어댑터를 다시 만들고 이어진 트랩 · 꺼짐을
  digest 가 같은 팩만 옮긴다.
- 에디터 "콘텐츠" 창 종류 "스크립트": 팩의 scripts/*.ts + 더한 파일, 소스 편집, 검사 (오류마다 "  12 | <그 줄>" — scriptExcerpt),
  적용 (contentEditValue → EditContent Script), 이 파일의 시스템 요약, 새 파일 틀 (scriptTemplate).
- CommandJson 의 content 오류 문구에 trigger · script.
- 시험: test_script_overlay 3 · test_script_editor 2 · test_roles_overlay +1 (루프백 — kind 4), test_messages · test_roles_overlay 의
  프로토콜 · 종류 상한 갱신. 문서: ADR-0066, 08, 09 3장, 10 8장, 11, 19 (0 · 20장), 18 (M5-T2 ✅), 17, 13.

**왜**

- 스크립트를 고치려면 팩 파일을 바꾸고 서버를 다시 열어야 했다. 오버레이 경로 (권한 · 서버 검증 · 복제 · 되돌리기 · 세이브 ·
  리플레이) 를 그대로 쓰면 게임을 멈추지 않고 모두에게 같게 바뀐다.
- 컴포넌트 정의는 살아 있는 월드의 풀 배치라 오버레이로 바꾸지 않는다 — 시스템 코드 편집이 대부분이다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 62/62 통과 (det_* 골든 그대로). SandboxTests 581 케이스.
  check_includes 위반 0.
- 실행 (스크래치 EditProj — sbx new + M4 의 Mana 스크립트): 자동 플레이 스크립트 (단계 60 에 eco.regen_system 을 intervalTicks 10 ·
  "v2" 로그로 바꾸고, 단계 100 에 "export default 3" 으로 깨뜨린다) 를 `SandboxServer --world EditProj --script editplay.json` 과
  `SandboxClient --world EditProj --script editplay.json --headless` 로 — 둘 다 "eco.mana.regen t90/t120/t150/t180: v2 regen …"
  (바꾼 시스템이 그 뒤로 10 틱마다, 깨뜨린 편집은 거절되어 v2 그대로), 끝 해시가 같다 (0x2c4188b3b238866f).
- 에디터 창 (ImGui) 을 손으로 눌러 보는 확인은 하지 못했다 — 이 기계의 화면에서 클라이언트 창을 잡지 못했다 (다른 앱이 열린
  사용자 데스크톱). 창의 검사 · 적용 · 틀 함수는 단위 시험이, 와이어 · 서버 적용 · 클라이언트 컴파일은 루프백 시험과 위 실행이 본다.

**남은 일**

- M5-T3: IClientContext 최소 (onUpdate) · 프로파일. 스크립트 편집기의 줄 번호 · 구문 색 (v0.5 검토), 16 KiB 를 넘는 파일, 오버레이로
  컴포넌트 정의 바꾸기 (월드 다시 열기와 함께) 는 [계획].

---

## 2026-10-26 — v0.3 M5-T1: sbx new 의 스크립트 SDK 파일 · sbx check 의 스크립트 요약 · P6 (ADR-0065)

**무엇을**

- 18-PLATFORM 6.2 의 M5-T1 (CLI + 에디터 + 프로토콜) 을 둘로 나눴다: T1 = CLI (sbx new · check), T2 = 에디터의 스크립트 오류 줄 ·
  적용 (오버레이 Script — 프로토콜 ++), 옛 T2 (IClientContext · 프로파일) → T3.
- `script::sdk::generateTsconfig` (strict · noEmit, include = sdk/sandbox.d.ts · content/*/scripts/**/*.ts). `project::createProject`
  가 sdk/sandbox.d.ts · tsconfig.json 을 만든다 (스크립트가 없어도).
- `project::validateProject` 5 단계 (P6 경고): sdk/sandbox.d.ts 가 이 엔진의 생성 결과와 다름 (CR 은 빼고 비교) · 스크립트가 있는데
  없음, tsconfig.json 이 JSON 아님. ProjectReport 에 스크립트 팩 · 컴포넌트 수 · 시스템 줄 · SDK 상태.
- sbx check: "스크립트: 팩 n · 컴포넌트 n · 시스템 n · SDK … 최신|다름|없음" 과 시스템마다 한 줄. sbx new 가 SDK 파일을 알린다.
- 시험: test_game_project +2. 문서: ADR-0065, 18 (5.2 P6 · 6.2 M5 나눔), 15 7장, 19 14장, 17, 13.

**왜**

- 스크립트 진단은 M3-T2 부터 sbx check 에 나오지만, 새 프로젝트에 IDE 가 읽을 SDK 선언 · tsconfig 가 없었고, 엔진을 올리면 프로젝트의
  d.ts 가 낡아도 알 길이 없었다. 경고 (P6) 로 둔 것은 IDE 파일이 게임 실행과 무관하기 때문이다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 62/62 통과. unit_project +2. check_includes 위반 0.
- 실행 (스크래치): `sbx new NewScripted --id studio.newscripted --from ecosystem_small` → sdk/ · tsconfig.json 생성 · 검사 통과,
  M4 의 스크립트 셋을 넣고 `sbx check` → "스크립트: 팩 1 · 컴포넌트 1 · 시스템 3 · SDK sdk/sandbox.d.ts 최신" 과 시스템 셋 줄
  (onTick (30 틱마다) · onStart · onEvent (death · spawn)), sdk/ 를 지우면 "sdk/sandbox.d.ts:/: 경고 P6 — 스크립트가 있는데 SDK
  선언이 없다".
- tsc 로 템플릿을 검증하지는 못했다 — 이 기계 (빌드 체인) 에 Node 가 없다. tsconfig 는 오래된 tsc 도 읽는 옵션만 썼다 (ADR-0065).

**남은 일**

- M5-T2: 에디터 "콘텐츠" 창의 스크립트 오류 줄 · 적용 (오버레이 Script — 프로토콜 ++). sbx sdk 가 tsconfig 를 보존하며 갱신하는 길은
  필요해지면.

---

## 2026-10-26 — v0.3 M4-T3: 스크립트 예산 · 트랩 정책 · 시스템별 통계 (ADR-0064) → M4 완료

**무엇을**

- 호출 예산에 Host 호출 상한 (`vm::Limits::maxHostCalls` 65,536 — 넘으면 HostError). ScriptHost 의 ctx.log 는 틱 256 줄
  (넘으면 버리고 `droppedLogs` 로 센다).
- `ScriptSystemAdapter`: 틱 연료 4,000,000 을 16b + 17d 의 모든 호출이 나눠 쓴다 — 호출마다 min(1,000,000, 남은 연료), 남은 연료로
  멈춘 호출은 "예산" (쓰기 버림, 트랩 정책 밖), 남은 연료가 0 이면 "건너뜀". 트랩이 3 번 이어지면 시스템을 끈다 (경고 한 줄).
  이어진 트랩 · 꺼짐 = 시뮬레이션 상태 → `state()` / `restoreState()` (팩 바이트코드 digest 가 다르면 버리고 다시 켠다).
  시스템별 누적 통계 (호출 · 트랩 · 예산 · 건너뜀 · 연료 합 · 최대 · 마지막 트랩) 와 `describeScriptSystems`.
- 세이브: world.json "scriptSystems" (선택 키 — 기본값이 아닌 시스템만). 로드가 되살리고, 바뀐 · 없는 시스템은 경고.
- SandboxServer · sbx_sim_check 가 끝날 때 시스템마다 한 줄.
- 고친 것: 트랩 로그의 함수 이름이 깨져 나왔다 (M4-T1 부터) — 삼항의 공통 타입이 std::string 이라 string_view 가 임시값을
  가리켰다. std::string 으로 받고 시험이 함수 이름을 본다.
- 시험: test_script_budget 4 케이스 (unit_script). 문서: ADR-0064, 09 2장, 15, 19 (0 · 13 · 14 · 17 · 19장), 18 (M4 완료, 다음
  M5-T1), 17, 13.

**왜**

- 호출 예산만으로는 시스템 수만큼 틱이 길어지고, 계속 망가진 시스템이 틱마다 연료를 태운다. 연료 (명령 수) 로 끊어 결정적이다
  (벽시계를 보지 않는다 — 04).
- 끈 상태를 메모리에만 두면 세이브 → 로드가 시스템을 다시 켜 두 월드가 갈린다 (D2). digest 로 고친 스크립트는 저절로 다시 켠다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 62/62 통과 (det_* 골든 그대로). unit_script +4.
  `tools/check_includes.py`: 478 파일 위반 0.
- 실행 (스크래치 sysroot — M4-T1 · T2 의 재생 · 이벤트 시스템 + 틱 1 ~ 3 에 트랩 나고 그 뒤에 값을 쓰는 `eco.mana.buggy`):
  `sbx_sim_check --scenario ecosystem_small --content-root sysroot --ticks 300 --repeat 2 --save-at 135 --threads 0,1` →
  "eco.mana.buggy t3: 트랩이 3 번 이어져 시스템을 껐다 (마지막: … (ecosystem/scripts/buggy_system.ts:onTick pc 7))", D1 · D2 · D5
  일치 (꺼진 상태를 세이브가 잃으면 틱 136 부터 값을 써서 갈린다), 끝 해시가 M4-T2 실행과 같다 (꺼진 시스템은 아무것도 안 썼다),
  끝 줄 "스크립트 eco.mana.buggy: 호출 3 · 트랩 3 · 예산 0 · 건너뜀 0 · 연료 합 27 · 최대 9 · 꺼짐" 외 둘.
- 벤치: 스크립트 없는 월드의 경로는 그대로 (어댑터 없음). 틱 연료의 실제 시간은 M6-T1 벤치에서 맞춘다.

**남은 일**

- M5-T1: sbx check 스크립트 진단 · 템플릿 tsconfig · 에디터 스크립트 오류 · 적용. 시스템 켜고 끄기 명령 · 시스템별 시간 프로파일은
  M5 [계획]. 시스템별 예산 키는 M6 벤치 뒤 검토.

---

## 2026-10-26 — v0.3 M4-T2: onStart · onStop · onEvent — 단계 17d, 그 틱의 이벤트 (ADR-0063)

**무엇을**

- `script/api/SystemEvents`: 이벤트 종류 (death · spawn · areaEnter · score — events 키 · GameEventKind 멤버), GameEvent 필드 (이름
  순 = 칸), 예산 상한. 검사기 · 검증기 · 엔진 · d.ts 가 같이 읽는다.
- 검사기: defineSystem 에 onStart · onStop · onEvent 메서드, `events` 구독 (종류마다 하나 — tags { all · any · none } 이름,
  areaEnter 의 min · max [x, y] — f32 로 반올림), `eventsPerTick` (기본 256). onTick 은 선택이 됐다 (콜백이 하나는 있어야 한다).
  SDK enum GameEventKind · 구조체 GameEvent (onEvent 의 e — 적지 않으면 그 타입). 잘못은 S426.
- 바이트코드 .sbc 형식 4: 시스템 표에 콜백 함수 번호 (없으면 0xFFFFFFFF) · eventsPerTick · 구독. 검증기가 콜백 서명 (onEvent =
  (ServerContext?, GameEvent?) — 구조체 모양까지) · 구독 차례 · 사각형 · 태그 · 예산을 본다.
- VM: `Interpreter::call(함수, 인자, 칸)` — 구조체 매개변수를 칸 목록으로 이 호출의 아레나에 만든다 (Host 결과와 같은 잎 규칙,
  칸 수가 다르면 BadCall).
- 콘텐츠: 로드 1 단계 (태그) 뒤 구독의 태그 이름을 태그 비트로 풀어 `ScriptPackProgram::events` 에 — 없는 태그는 V7 (시스템 id ·
  정의 자리).
- 단계 17d (`core/simulation/SimulationScripts.cpp`, 17c 뒤): 시작 (세션이 Running 이 된 틱 · 세션 없으면 틱 1) · 끝 (Finished 가
  된 틱) · Died · EntitySpawned · 지금 개체 · 점수 칸을 모아 `ScriptSystemAdapter::runCallbacks` 로 — ① onStart ② onEvent (시스템 →
  종류 → 일어난 차례, eventsPerTick · 틱 4096 예산 — 넘으면 cut) ③ onStop. 단계 0 스냅숏을 트리거와 공용으로 — 스크립트가 death ·
  areaEnter · score 를 구독하면 세션 없는 월드에서도 뜬다.
- sandbox.d.ts: GameEventKind · GameEvent · TagFilter · SystemEvents, SystemDefinition 의 콜백 · events · eventsPerTick.
- 시험: test_script_callbacks 9 케이스 (unit_script), M4-T1 시험의 바뀐 문구 · 형식 번호.
- 문서: ADR-0063, 03 2장 (17d · 그림), 04 (simVersion 이력 — 올리지 않음), 11 (8 · 11장), 19 (0 · 9 · 11 · 12 · 13 · 17 · 18장),
  18 (M4-T2 ✅, 다음 M4-T3), 17, 13.

**왜**

- "그 틱에 일어난 일" (죽음 · 생성 · 점수 · 세션 끝) 은 17 · 17b · 17c 가 끝나야 다 있다. 16b 에서 지난 틱의 이벤트를 받으면 사이의
  세이브가 이벤트를 잃거나 대기열이 세이브 상태가 된다 — 17d 에서 그 틱 안에 답한다.
- 시작 · 끝을 틱 번호 · 세션 stateTick 으로만 알아내 세이브 → 로드한 월드가 onStart 를 다시 부르지 않는다 (D2).
- 이벤트 원천 (스냅숏 · Died · 영역 규칙) 을 트리거와 같게 — 콘텐츠의 트리거와 스크립트가 같은 일을 같은 뜻으로 본다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 62/62 통과 (det_* 골든 그대로). unit_script +9.
  `tools/check_includes.py`: 477 파일 위반 0.
- 작업 중 `tests/unit/script/test_bytecode.cpp` 1 줄 앞에 바깥에서 들어간 '+' 가 있어 빌드가 깨졌다 — 사용자에게 묻고 지웠다
  (HEAD 와 같아져 이 커밋에는 없다).
- 실행 (스크래치): 저장소 ecosystem 팩 복사본 (토끼에 eco.mana · M4-T1 의 재생 시스템) 에 `eco.mana.events` (onStart 로그,
  events { death · spawn — tags all prey }, spawn 이면 그 토끼의 current = 50, death 면 위치 · 까닭 로그) 를 더해
  `sbx_sim_check --scenario ecosystem_small --content-root sysroot --ticks 300 --repeat 2 --save-at 135 --threads 0,1,4` →
  onStart 는 실행마다 t1 한 번 (로드한 월드는 다시 없음), D1 · D2 · D5 일치. `--ticks 1500 --save-at 700` → 늑대에게 잡힌 토끼
  53 마리의 "rabbit died at x, y cause 3" (t637 부터), tick 700 저장 → 로드 월드가 끝까지 같은 해시.

**남은 일**

- M4-T3: 예산 (연료 · 메모리 · 질의 · 이벤트 · HostCall — 호출 · 틱) · 트랩 정책 (시스템 끄기) · 시스템별 통계. 스크립트의 생성 ·
  파괴 · 점수 Host 항목이 생기면 17d 의 이어짐 (그 이벤트를 같은 틱 목록 끝에). 영역 나감 · 머묾은 트리거와 함께 [계획].

---

## 2026-10-26 — v0.3 M4-T1: defineSystem · ScriptSystemAdapter · 단계 16b (ADR-0062)

**무엇을**

- 검사기: `export default defineSystem({ id, domain?, intervalTicks?, onTick(ctx) { … } })` — 상수 정의를 `Program::systems` 로,
  onTick 메서드 하나 = 함수 하나 (ctx 를 적지 않으면 ServerContext, 반환 void). 진단 S426 (정의) · S427 (자리), S423 은 "export
  default 의 다른 식 · defineSystem 밖의 메서드" 로 좁혔다. 가져오지 않은 defineSystem 은 import 를 안내하는 S401.
- 바이트코드 .sbc 형식 3: 모듈의 시스템 표 (id 오름차순 — id · 파일 · onTick 함수 번호 · intervalTicks). 검증기가 id 규칙 · 순서 ·
  겹침 · 함수 번호 · onTick 서명 · 주기를 본다. 코드 생성이 표를 id 순으로 쓴다.
- 콘텐츠: 로드 0 단계가 팩마다 만든 모듈을 `ContentDatabase::scriptPrograms` (core/content/ScriptPrograms) 에 둔다 — 오버레이 DB 와
  나눈다. 팩 사이 같은 시스템 id 는 V1.
- `core/script/ScriptSystemAdapter`: 팩 모듈마다 인터프리터, ScriptHost 하나. 단계 16b (Native System 뒤, 17 Structural② 앞) 에서
  (팩 순서, id) 차례로 틱 % intervalTicks == 0 인 시스템의 onTick 을 부른다 (beginCall → call → endCall(트랩 아님)). 트랩이면 그
  호출의 쓰기만 버리고 다음 시스템으로, 로그는 시스템마다 첫 트랩 한 줄. SimulationWorld 는 콘텐츠에 시스템이 있을 때만 만든다.
- sandbox.d.ts 에 SystemDefinition · defineSystem (sbx sdk sdk 로 다시 만듦 — Host 표 지문은 그대로).
- 시험: test_script_systems 7 케이스 (unit_script), test_component_host 의 형식 번호 2 → 3.
- 문서: ADR-0062, 03 2장 (16b · 그림), 04 (simVersion 이력 — 올리지 않음), 11 (8 · 11장), 19 (0 · 1 · 9 · 11 · 12 · 14 · 17장),
  18 (M4-T1 ✅, 다음 M4-T2), 17, 13.

**왜**

- 스크립트가 컴포넌트를 정의 · 읽기 · 쓰기까지 하지만 시뮬레이션이 부르는 자리가 없었다. ADR-0057 7 의 조건 (단계 하나, 순서 = 팩
  순서 · id, 스크립트 없는 월드는 그대로) 을 구체화했다.
- 16b (17 앞) 는 앞으로의 생성 · 파괴 (ECB) 가 같은 틱에 반영될 자리이고, 17b · 17c 가 스크립트 결과를 같은 틱에 본다. 스케줄러의
  System 으로 넣지 않아 스크립트 없는 월드의 스케줄러 목록 · 프로파일이 그대로다.
- 주기를 틱 번호로만 정해 세이브에 스크립트 상태가 생기지 않는다 (ADR-0056 4).

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 62/62 통과 (det_* 골든 그대로 — kSimVersion 4).
  unit_script +7. `tools/check_includes.py`: 474 파일 위반 0.
- 실행 (스크래치): ManaGame 프로젝트에 `eco.mana.regen` (intervalTicks 30 — 16장의 regen 을 부르고 90 틱마다 ctx.log) 을 더해
  `sbx check` 통과, `SandboxServer --world ManaGame --ticks 300 --exit --port 0` 이 "[script] eco.mana.regen t90/t180/t270" 로그 뒤
  tick 300. 저장소 ecosystem 팩 복사본 (토끼에 eco.mana) 으로 `sbx_sim_check --scenario ecosystem_small --content-root sysroot
  --ticks 300 --repeat 2 --save-at 135 --threads 0,1,4` 가 토끼 75 마리를 재생하며 D1 · D2 · D5 일치. intervalTicks 0 · stage 키를
  넣으면 `sbx check` 가 "content/ecosystem/scripts/regen_system.ts:5:18: 오류 S426 — …" 두 줄로 거절.
- 벤치: 스크립트 없는 월드의 틱 경로는 포인터 검사 하나라 sbx_bench 를 다시 재지 않았다. 스크립트 시스템의 비용 (10k 대상) 은 M6-T1.

**남은 일**

- M4-T2: onStart · onStop · onEvent, M4-T3: 예산 · 트랩 정책 (시스템 끄기) · 시스템별 통계. 스크립트의 생성 · 파괴 (ECB) 는 Host 항목과
  함께 [계획].

---

## 2026-10-26 — v0.3 M3-T4: 스크립트 컴포넌트의 세이브 자동 마이그레이션 (ADR-0061) → M3 완료

**무엇을**

- `persist::migrateScriptComponent` (core/persist/Migration): 저장 version < 스키마 version 이면 스키마에 없는 필드는 버리고 (이름을
  모은다), i32 · enum 이 된 필드의 정수인 실수 (3.0) 는 정수로. 없는 필드는 그대로 (읽기가 기본값). 저장 version > 스키마 =
  VersionMismatch ("스크립트를 되돌렸나").
- `loadWorld`: 스크립트 컴포넌트 (dynamicLayout) 는 MigrationRegistry 없이 위 함수로. 옮긴 뒤 엄격한 읽기가 실패하면 "'id' v1 → v2
  마이그레이션 뒤 읽지 못했다 (필드의 종류 · 범위가 바뀌었다)". 같은 version 에서 스키마에 없는 필드 = 실패 ("version 을 올린다"),
  저장 값에 없는 필드 (더하기만) = 기본값 + 옮긴 것으로 친다. 컴포넌트마다 경고 한 줄 (개체 수 · 버린 필드).
- 시험: test_script_content +2 케이스. 문서 09 6장, 19 (0 · 15장), 18 (M3 완료), 17, 13, ADR-0061.

**왜**

- 스크립트 컴포넌트는 제작자가 자주 바꾸는데 C++ 마이그레이션 함수를 줄 자리가 없다 (스크립트에 전역 실행이 없다). 더하기 · 빼기를
  자동으로 하고, 값이 바뀌는 변환은 오류로 드러낸다 (04 — 세이브 값을 조용히 바꾸지 않는다).
- 같은 version 의 "더하기만" 을 처음엔 그대로 읽게 했는데, 컴포넌트 바이트가 달라 로드 해시 비교 (D2) 가 "해시 불일치" 로 실패했다
  (시험이 잡았다) — 옮긴 것으로 쳐서 해시 비교를 건너뛰고 경고하도록 고쳤다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 62/62 통과 (det_* 골든 그대로). unit_content +2.
- 실행 (스크래치): 저장소 ecosystem 팩 복사본에 eco.mana v1 (current · old) 을 더하고 토끼 Prefab 에 붙여
  `sbx_sim_check --scenario ecosystem_small --content-root migroot --ticks 120 --save-at 60 --save-dir migsave` (D2 일치) →
  스크립트를 v2 (old 빼고 shield 더함) 로 → `SandboxServer --world migsave --content-root migroot --port 0 --ticks 90 --exit` 가
  "세이브: 스크립트 컴포넌트 'eco.mana' 를 v1 → v2 로 옮겼다 (개체 75) — 버린 필드: old" 경고 뒤 tick 90 까지. 같은 세이브를
  version 1 · old 없는 스크립트로 열면 "필드 'old' 가 스크립트 컴포넌트 'eco.mana' (version 1) 에 없다 — … version 을 올린다" 로 거절.

**남은 일**

- M4-T1: defineSystem · ScriptSystemAdapter · 단계 ADR. 이름 바꾸기 · 단위 변환 (스크립트 onMigrate) 은 v0.4 검토.

---

## 2026-10-26 — v0.3 M3-T3: 스크립트의 컴포넌트 읽기 · 질의 · 쓰기 + 호출 단위 쓰기 버퍼 (ADR-0060)

**무엇을**

- Host 표에 ctx.read(e, ref): T | null · ctx.has · ctx.query(ref): Entity[] · ctx.write(e, ref, T). 제네릭 ABI 타입 Component ·
  ComponentData · ComponentDataOrNull · EntityList (kHostApiVersion 1 그대로 — 더하기만, 지문 0388e85856c3e9f3).
- 검사기: TypeKind::Component (ComponentRef<T> — defineComponent 의 const 가 값이 된다), componentHostCall 이 ref 인자로 T 를 풀어
  나머지를 검사. 코드 생성: ComponentRef = 불투명 Component, LOADK + 모듈의 컴포넌트 표 → .sbc 형식 2. 검증기: 표의 id 규칙 ·
  겹침, LOADK, Entity[] 결과.
- VM: ComponentData 인자를 칸 목록으로 펼치고 (HostArg::fields), ComponentDataOrNull · EntityList 결과를 칸 목록에서 만든다
  (레지스터 타입을 따라 — 잎 모양 · 칸 수가 다르면 HostError), HostResult::extraFuel.
- ScriptHost: beginCall(tick, 이름, 월드) · endCall(commit). 호출마다 개체 핸들 표, 질의 saveId 순 (상한 65,536 · 개체마다 연료 1),
  읽기는 쓰기 버퍼 먼저, 쓰기는 바이트로 검사 (범위 · 유한 · f32 범위 · 개체 참조 → saveId) 해 버퍼에 — endCall(true) 가 적용,
  트랩이면 버림. 스크립트 컴포넌트만 (엔진 컴포넌트 · 붙이기 · 떼기는 [계획]).
- sandbox.d.ts 갱신 (read<T> … write<T>). ADR-0057 상태 줄에 "4 의 Query · 초안 setField 는 ADR-0060 이 대신" 표시.
- 시험: test_component_host 7 케이스 (unit_script), 기존 시험 갱신 (지문 고정값 · 형식 번호 · 컴포넌트 const 가 값이 된 것).

**왜**

- v0.3 완료 기준 "Mana 재생 시스템" 의 몸통 — 시스템 단계에서 부르기 (M4-T1) 전에 Host 쪽 의미 (순서 · 버퍼 · 검사 · 핸들) 를 시험으로 고정한다.
- 질의를 배열로, 쓰기를 값 통째로 한 것: 새 VM 객체 종류 · 필드 이름 문자열 없이 기존 규칙 (for-of · 구조체 맞추기 · d.ts 제네릭)
  으로 끝난다 (ADR-0060 5 · 6). VM 쪽 잎 모양 검사는 검증기가 T 를 모르는 대신 메모리 안전을 지킨다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 62/62 통과 (det_* 골든 그대로 — 엔진은 아직 스크립트를
  부르지 않는다, kSimVersion 그대로). unit_script 59 → 66 케이스.
- 실행: 스크래치 프로젝트 ManaGame (M3-T2) 에 regen.ts (query → read → Math.min → write) 를 더해 `sbx check` 오류 0, 일부러 빠진
  필드로 ctx.write 하면 "content/ecosystem/scripts/regen.ts:15:85: 오류 S404 — Mana 의 필드 'regen' 가 빠졌다" · 종료 코드 1.
  `SandboxServer --world ManaGame --port 0 --ticks 300 --exit` → tick 300 hash 0x6a9e46df903c0e1a (스크립트를 부르는 단계는 M4).
- `sbx sdk sdk` 로 sdk/sandbox.d.ts 를 다시 만들어 골든 시험 통과.

**남은 일**

- M3-T4: 스키마 version · 세이브 필드 마이그레이션. M4-T1: 시스템 단계에서 부르기 (그때 버퍼 적용이 틱 안 — 복제 changed 표시 맞음).
- 엔진 컴포넌트의 ComponentRef (권한 표), 붙이기 · 떼기 · 생성 · 파괴 (ECB), 여러 컴포넌트 질의, 질의 정렬 비용 측정 (M6 벤치).

---

## 2026-10-26 — v0.3 M3-T2: 콘텐츠 팩 scripts/ 컴파일 → 콘텐츠마다 카탈로그 → Prefab · 명령 · 세이브 · 복제

**무엇을**

- `core/content/ContentLoader`: 로드 0 단계 — 팩 순서로 `scripts/**/*.ts` 를 팩마다 검사 + 코드 생성. 진단은 콘텐츠 문제
  ("<팩 폴더>/scripts/a.ts:줄:열: 오류 S404 — …", 규칙 = 진단 코드). defineComponent 가 정의한 컴포넌트를 엔진 카탈로그의 복사에
  넣어 그 카탈로그로 Prefab · Rule · 트리거를 검사한다 (겹치는 id = V1). 다른 함수에 오류가 있어도 오류 없는 정의는 넣는다.
  오버레이는 스크립트를 다시 컴파일하지 않고 base 의 카탈로그를 나눈다. 동적 컴포넌트가 든 카탈로그를 받으면 그것을 빼고 시작한다.
- `ContentDatabase::worldCatalog(엔진)` · `scriptCatalog` · `scriptComponents`. 스크립트 컴포넌트가 없으면 카탈로그를 만들지 않는다
  (엔진 카탈로그 그대로 — 스크립트 없는 월드는 지금과 같다).
- 월드가 그 카탈로그를 쓴다: SimulationWorld 생성자 · persist::loadWorld · ClientWorld::create · 에디터 NetworkSession::catalog
  (복제 월드가 있으면 그 카탈로그 — Inspector · 되돌리기). ComponentCatalog::hasDynamic · withoutDynamic.
- `core/script/ScriptComponents`: 문제를 구조체 ScriptComponentProblem 으로 (모듈 · 줄 · 열 · id · 이유).
- 시험: test_script_content 8 케이스 (unit_content), test_replication +1 (unit_network). 문서 11 (1 · 1.2 · 8 · 11장), 19, 02, 18, 17, 13.

**왜**

- ADR-0059 6 의 "콘텐츠마다 카탈로그": 한 프로세스의 월드들 (에디터의 편집 · 테스트 플레이, 도구) 이 섞이지 않게 카탈로그를 콘텐츠
  DB 가 든다. 부르는 쪽 (서버 · 클라이언트 · 도구 · 에디터) 은 엔진 카탈로그를 그대로 넘기고, 월드를 만드는 세 곳이 고른다 —
  배선을 바꾸는 곳이 셋뿐이다.
- 진단을 콘텐츠 문제로 내면 sbx check · 서버 로드 · 클라이언트가 같은 목록을 본다 (v0.3 M5-T1 의 "sbx check 의 스크립트 진단" 중
  CLI 부분이 여기서 된다 — 에디터 "콘텐츠" 창 표시는 M5-T1 그대로).

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 62/62 통과 (det_* 골든 그대로 — 스크립트 없는 콘텐츠는
  카탈로그 · 순서가 같다, kSimVersion 그대로). unit_content +8, unit_network +1 (스크립트 컴포넌트가 복제 표에 · serverOnly 는
  빠짐 · 첫 스냅숏과 바뀐 값이 같은 바이트로 수렴).
- 실행 (스크래치 폴더): `sbx new ManaGame --id studio.mana --from ecosystem_small` → `content/ecosystem/scripts/mana.ts` 에 eco.mana,
  토끼 Prefab 에 `"eco.mana": {"current": 5}` → `sbx check` 오류 0 (경고 2 = 시작 월드가 다른 contentHash 로 저장됨 — 예상) →
  `SandboxServer --world ManaGame --port 0 --ticks 900 --exit` 두 번 = tick 900 hash 0x240b869605933f4e entities 548 (같다) →
  `sbx build` · `sbx check mana.sbpkg` · 패키지로 서버 = 같은 해시 → `SandboxClient --headless --world ManaGame --frames 120` =
  스냅숏 29 · 다시 맞춤 0. 기본값을 범위 밖 (500) 으로 바꾸면 `sbx check` 가
  "content/ecosystem/scripts/mana.ts:4:32: 오류 S424 — 기본값 500 이 범위 [0, 100] 밖이다" + Prefab V3 로 종료 코드 1.

**남은 일**

- M3-T3: Host ctx.read · has · query · 필드 쓰기 + 호출 단위 쓰기 버퍼. M3-T4: 스키마 version · 필드 마이그레이션.
- 바이트코드를 DB 에 두기 (M4-T1 — 시스템과 함께). 에디터 "콘텐츠" 창의 스크립트 오류 줄 (M5-T1).

---

## 2026-10-26 — v0.3 M3-T1: 스크립트 컴포넌트 정의 → 스키마 → 동적 풀 · 카탈로그 (ADR-0059, D-03)

**무엇을**

- ADR-0059 (D-03 결정): defineComponent 는 최상위 const 의 상수 정의 — 검사기가 실행하지 않고 스키마로 읽는다. 필드는 이름 순,
  저장은 바이트 배치 동적 풀, 형식은 내장 컴포넌트의 방문자를 그대로 (같은 JSON · 해시 · 복제 바이트), 카탈로그는 콘텐츠마다 [M3-T2].
- `script/api/ComponentSchema`: 정규 스키마 (id · version · 플래그 · 필드 — 종류 i32 · f32 · f64 · bool · vec2 · entity · enumOf, 기본값 ·
  범위 · enum 멤버), 이름 규칙 · 엔진 이름공간 · f32 반올림. Foundation 만.
- 검사기: SDK 이름 defineComponent · field · Vec2. `const X = defineComponent({ … })` → Program::components (스키마 · 심볼 · 값 구조체).
  새 진단 S424 (정의 모양 · id · version · 필드 · 기본값 · 범위 · 플래그) · S425 (정의 밖의 defineComponent · field, 컴포넌트를 값으로 —
  ctx.read 는 M3-T3). 심볼 종류 Component.
- `core/ecs/DynamicComponent`: DynamicComponentLayout (이름 순 · 자연 정렬 · stride 8 의 배수 · 기본값 바이트), reflectDynamic
  (칸 → 타입 있는 임시값 → 방문자 field()), DynamicComponentPool (ComponentPoolBase + 바이트 배열), dynamicComponentTypeId (이름 → 번호
  프로세스 표).
- `core/ecs/ComponentCatalog`: ComponentInfo 의 함수 칸을 std::function 으로 (부르는 곳은 그대로), dynamicLayout, addDynamic.
- `core/script/ScriptComponents`: 스키마 → DynamicComponentDesc → 카탈로그 (엔진 이름공간 · 겹친 이름은 "파일:줄: 컴포넌트 'id' — 이유").
- sandbox.d.ts: Vec2 · Field · FieldRange · field 이름공간 · ComponentDefinition · ComponentRef · defineComponent (sbx sdk sdk 로 갱신).
- 계획 변경 (18 6.2): M3 을 넷으로 — T1 정의 · 카탈로그 (이번), T2 콘텐츠 로드 · 콘텐츠마다 카탈로그 · Prefab · 세이브 · 복제 ·
  Inspector, T3 Host ctx.read · has · query · 쓰기 버퍼, T4 version · 필드 마이그레이션. 원래 T1 의 "Host 읽기 · 질의 · 쓰기 버퍼" 는 T3 으로.

**왜**

- 초안의 "Native 와 사용자 컴포넌트는 같은 스키마 · 레지스트리 계약": 카탈로그 한 곳을 지나면 세이브 · WorldHash · 복제 · Rule ·
  Inspector 경로가 이미 있다. 형식 규칙을 두 벌 쓰지 않으려고 같은 방문자를 부른다 — 어긋나면 조용히 세이브 · 복제가 달라진다.
- 이름 순은 선언 순서를 바꾸는 흔한 편집이 세이브 · 해시를 바꾸지 않게 (VM 구조체 배치도 이름 순 — ADR-0058).
- M3 을 나눈 것: 콘텐츠마다 카탈로그는 서버 · 클라이언트 · 에디터 · 도구의 카탈로그 배선 전체를 건드린다 — 정의 · 저장 형식을 먼저
  시험으로 고정하고 배선을 따로 커밋한다.

**검증**

- Windows MSVC Debug `ctest --preset windows-msvc-debug -E render_tests_warp`: 62/62 통과 (det_* 골든 그대로 — 시뮬레이션 동작 변경
  없음, kSimVersion 그대로). unit_script +8 (test_components), unit_ecs +5 (test_dynamic_component — 같은 C++ 컴포넌트와 JSON · 해시 ·
  바이트 · 오류 메시지가 같다). check_includes 468 파일 위반 0.
- 벤치 (ComponentInfo → std::function): 같은 기계 Windows MSVC Release `sbx_bench --only save.world` (50k 저장 · 로드 + 해시 검증).
  바꾸기 전 (git stash) 저장 501 · 542 ms, 로드 588 · 596 ms / 바꾼 뒤 저장 493 · 484 ms, 로드 555 · 577 ms — 차이 없음 (측정값, 두 번씩.
  바꾼 뒤 첫 실행 1319 / 1033 ms 는 빌드 직후 냉시작이라 뺐다).
- 실행: 헤드리스 서버 `SandboxServer --scenario random_walk_1k --ticks 60` → tick 60 hash 0x0028fa3b59616a46, 종료 코드 0
  (스크립트 없는 월드 그대로).

**남은 일**

- M3-T2: 콘텐츠 팩 scripts/ 컴파일 → 콘텐츠마다 카탈로그 → Prefab · 세이브 · 복제 · Inspector. M3-T3: Host 컴포넌트 항목 · 쓰기 버퍼.
  M3-T4: 마이그레이션. enum 필드의 JSON 값이 멤버인지 보는 검사는 아직 없다 (내장 enum 과 같다 — i32 범위만).
- tsc --strict 로 sandbox.d.ts + defineComponent 예제를 확인하는 CI 작업 (Node 있는 기계) [계획 — M2-T2 와 같다].

---

## 2026-10-26 — v0.3 M2-T2: Host 바인딩 core/script · 계약 검사 · sandbox.d.ts 생성 → M2 완료

**무엇을**

- `core/script/ScriptHost`: hostBindings (엔진 구현의 명시 목록 — ctx.tick · ctx.log), checkHostBindings (표의 항목마다 구현 정확히
  하나 · 서명 = 표 · 표에 없는 구현 · 함수 없음), ScriptHost (vm::IHost — beginCall 마다 새 ctx 핸들, 지난 · 위조한 · 열리지 않은
  ctx 는 HostError, ctx.log = 로그 "script" 범주 + recentLogs, 한 줄 1024 바이트를 UTF-8 경계에서 자른다). SandboxCore 가
  SandboxScript 를 링크한다.
- `script/sdk/SdkGenerator` + `sbx sdk [<폴더>]`: Host 표 · 불투명 타입 · SDK 내장 → sandbox.d.ts. Host 표에 매개변수 이름
  (paramNames — 정규형 · 지문에는 들어가지 않는다, 지문 그대로). 저장소 `sdk/sandbox.d.ts` (생성해 커밋) = 생성 결과 (골든 시험).
- 계획 변경: 호출 단위 쓰기 버퍼는 M3-T1 로 — 지금 Host 항목은 읽기 · 로그뿐이라 버퍼에 넣을 것이 없다 (18 6.2).
- 시험 test_script_host 6 케이스 · test_sbx_options +1. 문서 19 (14장), 18 (M2 완료), 01, 15, 17, 13.

**왜**

- ADR-0057 의 "넷이 어긋나지 않게": 검사기 (M1-T2) · 검증기 (M1-T3) 에 이어 바인딩 (계약 검사) · d.ts (골든) 가 같은 표를 본다.
- ctx 핸들을 호출마다 새로 내는 것은 "핸들은 호출이 끝나면 무효" (ADR-0057 4) — 스크립트가 전역에 ctx 를 둘 수는 없지만
  (ADR-0056 4) 위조한 불투명 값은 VM 경계에서 막는다.

**검증**

- Windows MSVC Debug: 빌드, unit_script 51 케이스, unit_tools 12, 전체 ctest 62/62 (render_tests_warp 제외).
- `sbx sdk sdk` 를 실제로 돌려 sdk/sandbox.d.ts 를 만들었다 (그 파일이 골든). 시뮬레이션 변경 없음.

**남은 일**

- v0.3 M3-T1: D-03 (동적 컴포넌트 풀) ADR, defineComponent → 스키마 → 카탈로그, ctx.read · ctx.query, 호출 단위 쓰기 버퍼.
- d.ts 를 tsc --strict 로 확인하는 시험은 Node 가 있는 CI 잡에서 [계획].

## 2026-10-26 — v0.3 M2-T1: SandboxScript 인터프리터 · JS 수 규칙

**무엇을**

- `script/vm/Interpreter`: 검증한 모듈을 돌린다 — 레지스터 칸 한 줄 (프레임마다 0 으로), 호출마다 새 아레나 (문자열 · 배열 ·
  구조체 · 상자, 상수 문자열은 표를 그대로), 예산 Limits (연료 · 깊이 · 칸 · 아레나 · 배열 · 문자열), 트랩 10 종 (CallResult —
  함수 · pc · 설명 · 쓴 연료, 예외 없음, 트랩 뒤에도 다시 부를 수 있다), Value (8 바이트 칸), IHost (CALLH — 문자열 인자는 내용으로).
- `script/vm/Numbers`: JS 수 규칙 — ToInt32, Number#toString (to_chars 의 가장 짧은 왕복 자릿수 + JS 의 지수 규칙), round (반은
  +∞ 쪽 · -0), pow (pow(1, NaN) = NaN 등 C 와 다른 곳), min/max (NaN · -0), UTF-16 길이, Math 실행 (자리 → 함수는 consteval 이름
  찾기라 표와 어긋나면 컴파일 오류). 검사기의 상수 접기도 같은 toInt32 · jsPow 를 쓴다 (컴파일 때 값 = 실행 때 값).
- 시험 test_vm 8 케이스. 문서 19 (13장 · 0 · 6 · 9장), 18, 17, 13.

**왜**

- v0.3 요구 7 (fuel · 메모리 · 스택 제한) 과 M2 의 실행. 엔진 바인딩 (M2-T2) 없이 가짜 Host 로 VM 만 시험할 수 있게 IHost 로 나눴다.
- JS 와 같은 뜻 (ADR-0056 3) 을 지키는 곳은 C 표준 함수와 다른 가장자리 (pow · round · min · toString) — 표로 고정했다.

**검증**

- Windows MSVC Debug: 경고 없이 빌드, unit_script 45 케이스 · 4193 단언, 전체 ctest 62/62 (render_tests_warp 제외).
- 같은 호출 = 같은 결과 · 같은 연료, 200 번 불러도 아레나가 쌓이지 않음. 시뮬레이션 변경 없음.
- 성능 벤치는 아직 없다 — 10k 대상 벤치는 v0.3 M6-T1 (sbx_bench).

**남은 일**

- v0.3 M2-T2: core/script Host 바인딩 (표 항목마다 구현 등록 + 계약 검사, 호출 단위 버퍼), sandbox.d.ts 생성기 · 골든.
- 예산 기본값은 M4-T3 에서 시스템 예산과 함께.

## 2026-10-21 — v0.3 M1-T3: SandboxScript 코드 생성 · 바이트코드 .sbc · 검증기 (ADR-0058) → M1 완료

**무엇을**

- ADR-0058: 레지스터 기계, 레지스터마다 타입 · 0 초기화, 8 바이트 칸, 구조체 배치는 필드 이름 순, 선형 검증기, 따로 된 IR 층 없음
  (검사기의 Program 이 타입 있는 IR), 팩 하나 = 모듈 하나, .sbc 에 체크섬 없음.
- `script/vm/Bytecode`: 명령 68 종 (타입별 산술 · 비교 · 변환 · 문자열화, 타입을 나누지 않는 배열 · 필드 · 상자, 흐름 · 호출 · Host
  호출), 타입 표 · 모듈 · export, serialize · deserialize (개수마다 상한 · 남은 크기 검사, 남는 바이트 거절) · disassemble.
- `script/vm/Verifier`: verify (번호 범위 · 피연산자 타입 · 서명 · 끝 명령 · pad · 타입 표 · UTF-8 · import = Host 표 · export
  겹침 · 머리 — 다르면 VersionMismatch), sameType (구조적, 재귀), loadModule.
- `script/lang/Codegen`: Program → Module — 지역 변수 레지스터, 문장마다 타입별 임시 재사용, 넣는 자리 변환 (I2F · 상자 · null ·
  좁힌 이름 UNBOX · Nullable(A) → Nullable(B)), ===/!== 의 null 가능 · 문자열 내용 비교, 짧은 회로, ??, 복합 대입 (비트 연산은
  number 도 i32 로 계산해 되돌린다), for-of (길이를 돌 때마다), switch, 가변 Math 는 둘씩. 만든 모듈은 바로 검증 (S502).
- `script/api/MathBuiltins`: Math 표를 검사기에서 옮겼다 (검증기 · VM 공용 — 자리 = MATHF 번호).
- 검사기: 구조체 필드는 readonly 도 양쪽으로 맞춘다 (배치가 같아야 해서), Math.min · max 에 i32 와 정수 상수를 섞으면 i32.
- 시험 test_bytecode 7 케이스 (+ test_checker 2 단언). 문서 19 (12장 · 5 · 8 · 9장), 18 (M1 완료), 17, 13, adr/README.

**왜**

- v0.3 M2 의 VM 이 돌릴 형식. 바이트코드는 파일로 올 수 있어 (믿지 않는 입력) 메모리 안전을 검증기에 모았다 — 흐름 분석 없이 한 번
  훑기로 끝나게 레지스터 타입을 고정했다.
- 디스어셈블이 드러낸 문제: C++ 함수 인자의 계산 순서 (MSVC 는 오른쪽부터) 에 gen(a) · gen(b) 를 맡겨 a() > b() 가 b 를 먼저
  불렀다 — JS 순서 위반이자 툴체인마다 다른 바이트. 하나씩 지역 변수로 차례를 고정하고 시험으로 묶었다.

**검증**

- Windows MSVC Debug: 경고 없이 빌드, unit_script 37 케이스 · 3459 단언 (모든 바이트 × 8 비트 뒤집기 포함), 전체 ctest 62/62
  (render_tests_warp 제외). 같은 소스 = 같은 바이트, 직렬화 왕복 = 같은 바이트.
- 시뮬레이션 변경 없음.

**남은 일**

- v0.3 M2-T1: 인터프리터 (연료 · 스택 · 호출 아레나 · 트랩 · JS Number#toString · UTF-16 길이).
- 최적화 (명령 융합 · 죽은 코드) 는 M6 벤치 뒤 [재검토 — ADR-0058].

## 2026-10-21 — v0.3 M1-T2: SandboxScript 이름 · 타입 검사기, Host API 표 첫 항목

**무엇을**

- `script/lang/Types`: TypeTable (기본 · T[] · T | null · 구조체 · enum · 불투명), 넣기 규칙 (i32 → number · enum → 수 · null → T | null,
  배열 원소 · 구조체 필드는 양쪽 — 참조라, 재귀 구조체는 비교 중인 짝을 가정).
- `script/lang/Checker`: checkProgram (팩의 스크립트 전부) → Program — 파일 경로 정렬 파싱, import 그래프 (resolveImportPath · 없는
  파일 · 없는 export · 순환 S416, 파싱 오류 모듈의 이름은 Error 타입), 모듈마다 의존 순서로 이름 · interface (재귀) · type 별칭 (순환
  S417) · 함수 서명 · enum · 최상위 const (소스 순서, 기본 타입 상수식 S415), 함수 몸 (반환 타입 추론 — 처음 부를 때, 재귀 S421).
  식: number · i32 규칙 (정수 상수는 i32 자리에, 비트 연산은 i32, 상수 접기는 실행 규칙대로 — i32 감싸기), null 좁히기 (&& · || · ! ·
  ? : · 빠져나가는 if, 대입 없는 이름만), 흐름 (모든 길 return · switch 떨어짐 · break/continue 자리), 객체 · 배열 리터럴 (기대 타입),
  Math 내장, 금지 이름 (S413, 이유와 대안). 마디마다 NodeSema (타입 · 심볼/필드/Host/내장/enum 멤버/length/push) · ConstValue.
- `script/api/HostApi`: ADR-0057 의 단일 정의 표 — ctx.tick · ctx.log, 불투명 타입 Entity · ServerContext, 정규형 · 지문 (kHostApiVersion 1).
  계획에 적은 "읽기 · 질의" 는 컴포넌트 타입이 필요해 v0.3 M3 로 옮겼다 (18 6.2).
- 시험 test_checker 14 케이스. 문서 19 (5 · 10 · 11장, S4xx 표), 17, 13, 18.

**왜**

- v0.3 요구 1 (타입 · 숫자 · 할당 · 모듈 · 결정론 규범) 의 검사 쪽. IR (M1-T3) 이 타입 · 상수 · 참조가 정해진 나무를 받게 한다.
- "SandboxScript 가 받으면 tsc 도 받는다" 를 지키려고 TS 보다 엄격한 쪽을 골랐다: 조건은 boolean, 좁히기는 대입 없는 이름만, 배열 ·
  필드는 양쪽으로, let 에 초기값 (19 11장의 "TS 와 다른 점").

**검증**

- Windows MSVC Debug: 경고 없이 빌드, unit_script 30 케이스 · 1833 단언, 전체 ctest 62/62 (render_tests_warp 제외).
- 잘린 소스 (3 바이트마다) · 타입이 엉망인 소스에서 죽지 않는다. 시뮬레이션 변경 없음.

**남은 일**

- v0.3 M1-T3: 타입 있는 IR → .sbc · 검증기. 숫자 → 문자열 (JS Number#toString) 은 VM (M2).
- 표 · 구조체 상수 (최상위), 문자열 첨자 · 메서드, 배열 pop 등은 [v0.3 뒤 검토].

## 2026-10-21 — v0.3 M1-T1: SandboxScript 렉서 · 파서 → AST · 진단, 모듈 script/, 규범 문서 19

**무엇을**

- 새 모듈 `script/` = 타깃 SandboxScript (Foundation 만, sbx_simulation_flags). 경계: `sbx_forbid_link(SandboxScript SandboxCore …)`,
  `check_includes.py` (script/ → foundation · script, 그래픽 · OS 헤더 금지 — 픽스처 script/BadCore.hpp, 자체 시험 8 → 10 건).
- `script/lang/`: Diagnostic ("파일:줄:열: 오류 Sxxx — …", 모음), Token · Lexer (예약어 · 문맥 낱말, 숫자 — 정확 반올림 (from_chars, 없으면
  C 로케일 strtod_l) · 진법 · 구분자 · 정수 표시, 이스케이프 · 서로게이트 짝, 템플릿 중괄호 깊이 스택, 줄바꿈 표시, ASCII 밖 · UTF-8 ·
  4 MiB 상한), Ast (평평한 마디 풀 · 자식 구간 · dump S 식), Parser (JS 의 ASI, 우선순위 · ** 오른쪽 결합 · >> 타입 인자 나누기,
  as const, 부분집합 밖 문법 S301~S336 을 알아보고 대안을 말한다, 대입 · ++ -- 는 식 문장 맨 위에만 (S334 — 나무 전체를 한 번),
  문장 단위 회복, 깊이 200 · 오류 64 상한).
- 시험 unit_script: test_lexer 6 · test_parser 10 케이스 (S3xx 표 전부, 잘린 Mana 소스의 모든 앞부분 · 의사 난수 바이트열 300 개).
- 문서: 19-SANDBOXSCRIPT (규범 — 0~9장, 타입 · VM 은 [계획]), 01 2장 (타깃 · 경계), 04 4.6, 13, 17, 18 (M1-T1 ✅), README, AGENTS 4장.

**왜**

- v0.3 요구 1 "언어 부분집합 규범 동결" 의 앞단. 검사기 (M1-T2) 가 받을 나무와 진단 형식을 먼저 고정한다.
- 부분집합 밖 문법을 "알 수 없는 낱말" 이 아니라 이유 · 대안과 함께 거절해야 TS 사용자가 고칠 수 있다 (ADR-0056 2).
- 소스는 믿지 않는 입력 (패키지로 온다) — 깊이 · 오류 · 크기 상한과 "잘린 · 아무 바이트 소스에서 죽지 않는다" 를 시험으로 묶었다.

**검증**

- Windows MSVC Debug (windows-msvc): 경고 없이 빌드, unit_script 16 케이스 · 1195 단언 통과, 전체 ctest 62/62 (render_tests_warp 제외),
  arch_include_lint · _selftest (10 건) 통과, 링크 경계 검사 10 타깃.
- clang-cl 은 이 PC 에 없어 windows-clangcl 프리셋을 돌리지 못했다 (Linux clang -Werror 는 CI 에서).
- 시뮬레이션 변경 없음 (골든 그대로).

**남은 일**

- v0.3 M1-T2: 이름 · 타입 검사 (최상위 상수식 · import 순환 · number/i32 · null 좁히기 · Host 표 첫 항목), 이름 수준 금지 (any · undefined …).
- 이름의 한글 등 ASCII 밖 글자 (S101) 는 [v0.3 뒤 검토].

## 2026-10-21 — v0.3 진입: D-01 언어 (ADR-0056) · D-04 Host API (ADR-0057) · v0.3 마일스톤

**무엇을**

- ADR-0056 (D-01): SandboxScript = TypeScript 의 엄격한 부분집합 (tsc --strict 도 받는 파일), 자체 C++ 컴파일러 (Node 없음),
  number = f64 · i32 = 32 비트 감싸기 (JS 의 | 0 · Math.imul), f32 는 필드 종류, GC · 예외 · 스크립트 전역 가변 상태 없음 —
  호출 아레나, 트랩 = 그 호출의 쓰기를 버림, 정적 import 만 (순환 오류), 소스가 패키지에 들어가고 로드 때 컴파일 · 검증기는 항상.
  모듈 script/ = SandboxScript 하나 (Foundation 만) + 바인딩 core/script.
- ADR-0057 (D-04): Host API 단일 정의 = C++ constexpr 표 (script/api) → 컴파일러 타입 검사 · 로드 때 이름으로 묶기 (인덱스
  영속 없음, .sbc 에 표 지문) · 바인딩 등록 검사 · sandbox.d.ts 생성 (골든 파일). 쓰기는 호출 단위 버퍼 (read-your-writes),
  질의는 saveId 오름차순, 엔진 관리 컴포넌트 · 범위 밖 · 죽은 개체 쓰기 = 트랩, 난수 Purpose::Script, hostApiVersion.
- 18: 0장 (다음 = v0.3 M1-T1), 1 · 3장, 6.1 (D-01 · D-04 결정, D-03 = M3-T1), 6.2 v0.3 마일스톤 M1~M6 · 완료 기준, 7장.
  03 6.4 (ADR 연결), 16 (버전 줄), adr/README.

**왜**

- v0.3 진입 조건 (18 6.1 "D-01 v0.3 진입 전"). 언어 · Host API 계약이 정해져야 컴파일러 · VM · 바인딩을 작은 태스크로 나눌 수 있다.
- 결정의 축은 04 (결정론 최우선): 스크립트 상태가 컴포넌트 밖에 없으면 세이브 · 리플레이 · 해시 · 복제가 새 책임을 지지 않는다.

**검증**

- 문서만 (코드 변경 없음). Windows MSVC Debug ctest 61/61 (render_tests_warp 제외) — 아래 커밋 직전 실행.

**남은 일**

- v0.3 M1-T1: 규범 문서 19-SANDBOXSCRIPT · 모듈 script/ · 렉서 · 파서 · 진단.
- D-03 (동적 풀) 은 M3-T1, 스크립트 단계는 M4-T1 의 ADR.

## 2026-10-21 — v0.2 M6-T2: 버전 종료 — 요구사항 done / deferred / removed, 제품 버전 0.2.0

**무엇을**

- 제품 버전 CMake `project(Sandbox VERSION 0.2.0)` (BuildInfo → `sbx --version` · `SandboxServer --version` = 0.2.0, 새 프로젝트의
  engine 기본 범위 ">=0.2.0 <1.0.0"). 샘플 rabbit_guard 의 ">=0.1.0 <1.0.0" 은 그대로 맞는다.
- CTest sample_playthrough: 프로젝트로 두 호스트를 비교한 뒤 `sbx build` 로 패키지를 만들어 `--world <.sbpkg>` 로도 헤드리스 서버 ·
  로컬 플레이가 같은 "게임 결과:" 줄을 쓰는지 본다 (작업 폴더 = 빌드 폴더의 sample_playthrough, 끝나면 지운다).
- 릴리스 노트 `docs/releases/v0.2.0.md` (새 폴더 — 이력, 버전마다 새 파일): 들어간 것 (M1~M6 · ADR), 호환성 번호 (제품 0.2.0 ·
  프로토콜 12 · kSimVersion 4 · 세이브 1 · 1 · 매니페스트 1 · 2 · 패키지 format 1), 초안 요구 3 · 5 · 9장의 done / deferred / removed
  표와 근거 시험, 미룬 것의 버전 재할당, 알려진 문제.
- 문서: 18 (0 · 1 · 2 · 4장, 5.1 M6-T2 ✅, 5.3 요구사항 검토, 7 · 8장), 13 5.1, 16 (버전 줄), 17 (docs/releases), README (문서 지도).

**왜**

- v0.2 DoD 4 "미구현 항목을 릴리스 노트에 명시하고 다음 버전으로 재할당". 요구 6 "하나의 GamePackage 를 헤드리스 서버와 로컬
  플레이에서" 는 M6-T1 이 프로젝트 폴더로만 비교했다 — 패키지 경로도 자동 시험으로 묶었다.
- 18 2장의 SaveGame · Visual Trigger · Edit ↔ Test Play 가 "Partial (M4 · M5 계획)" 으로 남아 있었다 — 구현에 맞춰 고쳤다.

**검증**

- Windows MSVC Debug (windows-msvc): 빌드, `chcp 65001` 뒤 ctest 61/61 통과 (render_tests_warp 제외 — 알려진 문제).
- sample_playthrough: 프로젝트 · 패키지 × SandboxServer --script · SandboxClient --headless --script 모두
  `게임 Finished · win · team 0 · rule 3 · 점수 -60 · tick 3691 · hash 0x02d03b52e9655a3f`.
- 골든 det_* 그대로 (시뮬레이션 코드 변경 없음, kSimVersion 4).

**남은 일**

- v0.3 진입: D-01 (SandboxScript 언어 부분집합) · D-04 (Host API 단일 정의) ADR → 18 6장을 마일스톤으로.
- v0.1 열린 항목 (실기 QA · 50k 판정 · Actions 결과) 그대로. 미룬 것 목록은 releases/v0.2.0 5장.

## 2026-10-21 — v0.2 M6-T1: 데모 미니게임 samples/rabbit_guard · 자동 플레이 스크립트 — 헤드리스 서버 = 로컬 플레이 (ADR-0055)

**무엇을**

- `samples/rabbit_guard/` — 커밋한 게임 프로젝트 (sbx new --from ecosystem_small --mode eco.protect 그대로) + README +
  `playthrough.json` (8 배속 · 시작 · 늑대가 처음 있던 자리에 덫 15 번 · 30 초마다 먹이, expect = Finished · win · rule 3 ·
  tick 3691 · 해시 (MSVC 키)).
- `core/scenarios/PlayScript`: 스크립트 읽기 (format 1 · steps {at, command — 리플레이 JSON} · maxTicks · expect — 해시는 툴체인
  키별), attachPlayScript (ScenarioRunner::replaceScenario — 서버 러너의 시나리오로), playFinished · describePlayResult ("게임 결과:"
  한 줄 — 상태 · 결과 · team · rule · 점수 · tick · hash) · checkPlayExpectation · runPlayScript.
- ServerHostDesc.stopWhenGameFinished + reachedStop (게임 Finished — 자동 재시작 모드 말고 — 이거나 stopAtTick). --exit 와
  --script 가 켠다 → `--ticks N --exit` 가 일찍 끝난 게임에서 멈추지 않던 문제도 고쳤다 (테스트 플레이 중은 제외).
- SandboxServer · SandboxClient `--script <파일>` (클라이언트는 LocalServerDesc.script · AppConfig::quitWhen — 헤드리스면
  로컬 서버가 멈출 때 끝, 서버 월드의 결과 줄). expect 가 다르면 종료 코드 1.
- 시험: test_play_script (3 — 저장소 샘플을 같은 프로세스에서 끝까지 두 번), test_server_options +1, CTest sample_playthrough
  (헤드리스 서버와 로컬 플레이의 결과 줄이 같다).
- 문서: ADR-0055, 13 5.1, 15 7장, 17, 18 (M6-T1 ✅ — 다음 M6-T2), adr/README, samples/rabbit_guard/README.

**왜**

- v0.2 완료 기준 "템플릿만으로 미니게임을 만들어 저장 · 실행 · 종료" 를 사람 없이 자동으로. 서버가 넣는 명령은 러너 단계에
  묶여 있어 실시간 서버 (Threaded) 와 고정 dt 로컬 플레이 (Inline) 가 같은 입력을 받는다.

**검증**

- Windows MSVC Debug: ctest 61/61 통과 (render_tests_warp 제외). 수동: SandboxServer --script 16 초 · SandboxClient --headless
  --script 9 초, 둘 다 "게임 Finished · win · team 0 · rule 3 · 점수 -60 · tick 3691 · hash 0x02d03b52e9655a3f".
  sbx check samples/rabbit_guard 오류 · 경고 0.
- 골든 · 와이어 · 세이브 형식 · kSimVersion 그대로.

**남은 일**

- M6-T2 버전 종료 (요구사항 정리 · 제품 버전 0.2.0). 봇 클라이언트 (접속자 입력) 자동 플레이, 스크립트 녹화, Linux 툴체인의 샘플
  해시 기록 — [계획].

---

## 2026-10-20 — v0.2 M5-T2: 게임 패키지 .sbpkg · 세이브 결속 → M5 완료 (ADR-0054, D-02 결정)

**무엇을**

- `foundation/hash/Sha256` (FIPS 180-4).
- `core/package/GamePackage`: .sbpkg = magic · format 1 · index(JSON, 키 정렬) · 파일 바이트. 파일마다 SHA-256, digest =
  SHA-256("<sha256> <size> <path>\n" path 순). buildPackage (openProject 검사 → 매니페스트 · 읽은 팩 · 시작 월드만 → 원자적
  쓰기), readPackageIndex · verifyPackage · extractPackage (캐시 <임시>/sbx-packages/<digest 16>/, 다시 쓸 때 파일마다 확인),
  packageSavesRoot (<이름>-saves). 압축 · 서명 없음 (D-02).
- `openWorldSource`: .sbpkg 를 검증 · 풀어 프로젝트로 연다 (WorldSource.package · projectDir — 재시작의 시작 월드는 풀어 둔 폴더).
  서버 · 로컬 서버 · 클라이언트 세이브 기본값이 패키지 옆.
- 세이브 결속: persist::GameBinding · SaveOptions.game → world.json "game" {gameId, version, package?}. ServerHost 가 저장 ·
  기록 시작 세이브에 쓰고, 불러오기에서 다른 게임 거절 · 다른 버전 · 패키지 빌드는 결과에 알린다. SaveSummary.game.
- sbx: `build <폴더> [--out]`, `check <파일.sbpkg>`.
- 시험: test_sha256 (2), test_game_package (4), test_world_ops +1 (결속), CTest project_package.
- 문서: ADR-0054, 09 (2 · 9장), 15 7장, 13, 17, 18 (D-02 결정 · M5 ✅ — 다음 M6-T1), adr/README.

**왜**

- 게임 하나를 파일 하나로 주고받고, 고친 파일을 거절하고, 같은 프로젝트는 같은 바이트 (초안 02 7장 A · B · E). 세이브가 어느
  게임의 것인지 알아 다른 게임 세이브를 막는다.

**검증**

- Windows MSVC Debug: ctest 60/60 통과 (render_tests_warp 제외). 수동: 데모 프로젝트를 두 번 빌드 → 같은 바이트, sbx check 오류 ·
  경고 0, `SandboxServer --world <패키지> --start-game --ticks 120 --exit` 정상 · 세이브 폴더가 패키지 옆, 한 바이트를 고친
  패키지는 sbx check · 서버 모두 "sha256 과 다르다" 로 거절.
- 골든 · 와이어 · kSimVersion · worldVersion · schemaVersion 그대로 (world.json "game" 은 선택 키).

**남은 일**

- M6-T1 데모 미니게임 프로젝트 (samples/). 압축 · 서명 · 흐름 읽기, 원격 클라이언트의 패키지 받기, 캐시 지우기, 게임 버전 간
  세이브 마이그레이션 — [계획].

---

## 2026-10-20 — v0.2 M5-T1: 테스트 플레이 — 편집 월드는 서버 메모리에 맡기고 복사본으로, 멈추면 되돌린다 (ADR-0053)

**무엇을**

- ServerHost: WorldOp `TestPlay` — 편집 월드를 임시 폴더에 저장하고 다시 열어 복사본을 만들고 (폴더는 바로 지움), 원본 runner 는
  `m_editRunner` 에 그대로 맡긴다 (replaceWorld 의 keepOld). 게임 프로젝트면 복사본의 세션을 Lobby 로 놓고 GameControl Start,
  일시정지였으면 ResumeSimulation 을 서버가 넣는다. `TestStop` — 복사본을 버리고 맡긴 원본으로 되돌린다.
  그 동안 불러오기 · 재생 · 재시작 · 기록 시작 거절, 저장은 된다, 자동 재시작 없음. ServerStats mode 3.
- 프로토콜 11 → 12: WorldOp op 8 · 9, WorldChanged reason 4 · 5, ServerStats mode 3.
- 클라이언트 "월드" 패널: "테스트 플레이" · "테스트 플레이 멈추기 (되돌리기)" 단추, 상태 줄. WorldOp 열거 값 TestPlay · TestStop.
- 시험: test_game_control +1 (서버 끝까지), test_world_panel +1 (로컬 서버) · 패널 모드 3, test_messages +1 (프로토콜 12).
- 문서: ADR-0053, 08 (머리말 · 5장 표 · 프로토콜 12), 10 9장, 13, 18 (M5-T1 ✅ — 다음 M5-T2), adr/README.

**왜**

- 편집 → 플레이 → 되돌리기를 저장 · 불러오기 없이. 원본 객체를 그대로 맡겨 "원본 오염 없음" 을 가장 확실하게 (세이브에 담지
  않는 상태까지 그대로).

**검증**

- Windows MSVC Debug: ctest 59/59 통과 (render_tests_warp 제외). 멈춘 뒤 편집 월드의 틱 · WorldHash · 개체 수 · 세션 Lobby 가 시작
  전과 같다 (test_game_control). 골든 · 세이브 형식 · kSimVersion 그대로.

**남은 일**

- M5-T2 GamePackage. 메모리 직렬화 (임시 폴더 없이), 여러 사람이 각자 테스트 플레이 — [계획].

---

## 2026-10-20 — v0.2 M4-T3: 트리거 편집 — 오버레이 종류 Trigger (프로토콜 11) · "콘텐츠" 창의 트리거 폼 → M4 완료 (ADR-0052)

**무엇을**

- 오버레이 종류 `ContentKind::Trigger` (값 3, "trigger", 폴더 "triggers"): EditContent 로 트리거를 바꾸거나 더하거나 뺀다.
  로더 loadTriggerJson (팩 · 오버레이 공용) — 바꾼 것은 팩의 실행 순서 자리, 더한 것은 맨 뒤 (TriggerDef.overlay).
  와이어 kind 0~3 → 프로토콜 11. 세이브 overlay/triggers/<id>.json (worldVersion 그대로). 리플레이 {"kind": "trigger"}.
- 에디터 `editor/ui/TriggerForm`: 표(TriggerSchema) 기반 노드 양식 (종류별 위젯 · 선택 키 "사용" · 노드 더하기/지우기 · id 바꾸면
  연결도), 연결 표 (from → to · else), 이름 · 틱마다. 순수 함수 triggerTemplate · defaultTriggerNode · freeNodeId ·
  removeTriggerNode · describeTriggerNode · describeProgram.
- "콘텐츠" 창: 종류 "트리거", 폼 · JSON 탭 (같은 글), 요약에 실행 표현 줄. 검사 · 적용 · 되돌리기는 기존 경로.
- 시험: test_trigger_form (editor 4), test_trigger_run +1 (오버레이 순서 · 게임 중 EditContent · 세이브 왕복), test_messages ·
  test_roles_overlay (프로토콜 11 · trigger 왕복 · kind 4 거절).
- 문서: ADR-0052, 08 (프로토콜 11), 09 3장, 10 2 · 8장, 11 10장, 13, 17, 18 (M4 ✅ — 다음 M5-T1), adr/README.

**왜**

- 트리거를 에디터에서 만들고 고치게 (v0.2 "비개발자가 템플릿으로"). 오버레이를 그대로 쓰면 서버 검사 · 역할 · 되돌리기 · 세이브 ·
  복제 · 해시가 따라온다. 폼은 표에서 위젯을 만들어 노드 종류가 늘어도 코드가 늘지 않는다.

**검증**

- Windows MSVC Debug: ctest 59/59 통과 (render_tests_warp 제외). 골든 그대로 (오버레이 없는 월드). 모든 노드 종류의 기본값이
  로더 검사를 통과 (시험). 세이브 왕복 후 같은 해시.
- 와이어: 프로토콜 10 → 11 (열거 값). 세이브 형식: 선택 폴더 하나 (worldVersion 1). kSimVersion 그대로.

**남은 일**

- M5-T1 Test Play. 노드 그래프 캔버스, 행동 · 규칙 폼, 오버레이를 팩으로 내보내기 — [계획].

---

## 2026-10-20 — v0.2 M4-T2: Trigger 실행 — 단계 17c, 틱 처음 스냅숏, 같은 틱 이어짐, 예산 (ADR-0051)

**무엇을**

- 단계 17c Triggers (`core/simulation/SimulationTriggers.cpp` — SimulationWorld 의 일부): 세션이 Running 일 때만. 단계 0 (명령 전)
  스냅숏 = 점수 칸 + (area_enter · death 트리거가 있으면) 개체 saveId · 위치 · 태그. 처음 목록 (game_start · tick · timer ·
  score 가장자리 · area_enter 밖→안 · 이번 틱 Died) 을 FIFO 로, 효과가 낸 이벤트 (destroy → death · spawn → area_enter ·
  score.add → score) 는 같은 틱에 목록 끝으로. 예산 perTick · 틱 1024 실행 · 65536 줄 (lastTriggerStats). game.end 로 끝.
  조건 count · score · time · field · tags · chance (Purpose::Trigger).
- 효과 실행기 `applyEffectNow` — PlayerAction 의 효과 코드를 옮겨 Trigger 와 공용 (같은 동작 · 같은 난수 키).
  game::scoreSlot · game::finishGame (GameRules).
- eco 팩 트리거 `eco.rabbit_lost` (토끼가 죽으면 점수 −1) — 데모 "토끼 지키기" 의 점수 = 덫 − 잃은 토끼.
- 시험: test_trigger_run (core 8). 문서: ADR-0051, 03 2장 (17b · 17c 표 · 글 · 그림), 04 · SimVersion 이력, 11 (0 · 10장),
  13, 17, 18 (M4-T2 ✅ — 다음 M4-T3), adr/README.

**왜**

- M4-T1 의 실행 표현을 서버 권위 · 결정적으로 돌린다. 앞 상태를 저장된 상태에서 다시 만드는 스냅숏으로 잡아 세이브/로드한
  월드도 같다. 같은 틱 이어짐이라 "덫 → 죽음 → 점수 → 보너스" 가 읽히는 대로 한 틱에 끝나고, 예산이 고리를 끊는다.

**검증**

- Windows MSVC Debug: ctest 59/59 통과 (render_tests_warp 제외). 골든 · 리플레이 해시 그대로 (세션 없는 월드), PlayerAction
  시험 그대로 (공용 실행기). 세이브 왕복 후 같은 해시 (chance · 스냅숏). `sbx_sim_check --validate-content eco` 오류 · 경고 0.
- 와이어 · 세이브 형식 · kSimVersion 그대로. eco contentHash 는 바뀐다 (triggers/ 추가).

**남은 일**

- M4-T3 트리거 에디터 폼 · 오버레이로 고치기. 영역 나감 · 머묾, 세션 없는 월드의 트리거, 스냅숏 비용 측정 — [계획].

---

## 2026-10-20 — v0.2 M4-T1: Visual Trigger 스키마 — triggers/*.json · 노드 종류 표 · 실행 표현 · V10 (ADR-0050)

**무엇을**

- `core/trigger/TriggerSchema`: 노드 종류 표 21 종 (event 6 · cond 6 · effect 9) — 키 · 타입 · 범위 · 필수, 대상(subject) 규칙,
  권한 (모두 ServerGameplay). 로더와 에디터 폼(M4-T3)이 같은 표를 읽는다.
- `core/trigger/TriggerCompiler::compileGraph`: 원본 그래프의 모양 검사 (이벤트 하나 · 이벤트로 들어옴 없음 · 들어오는 연결 하나 ·
  순환 · 닿음 · else 는 조건에서만 · 노드 64 · 깊이 16 · 대상) 와 나무 → 명령열 (Cond · Effect · Jump) 펼치기.
- 콘텐츠: 팩의 `triggers/*.json` → `TriggerDef` (event · conditions · effects · program · perTick · raw 원본).
  ContentLoader::loadTrigger — 값은 표로 (V3 · V7 · V2 · 초는 V8), 모양은 V10. crossCheck: id 중복 V1, 256 개 V10, 팀 id V2 경고,
  재진입 고리 (score.add → event.score · destroy → event.death · spawn → event.area_enter) V10 경고. ContentDatabase::triggers ·
  findTrigger. 효과는 RuleEffect 를 그대로 (실행기 재사용 — M4-T2), game.end 만 새것.
- 시험: test_trigger (content 5).
- 문서: ADR-0050, 11 (1 · 8 · 10장), 03 6.4, 13, 17, 18 (M4-T1 ✅ — 다음 M4-T2), adr/README.

**왜**

- 월드 수준 규칙 (타이머 · 영역 · 점수 · 죽음 → 조건 → 효과) 을 콘텐츠로. Rule 은 개체 둘의 interact 에 묶여 있어 못 쓴다.
- 나무 + 펼친 명령열: 실행 순서가 분명하고 예산 · 깊이 검사가 쉽다. 원본(편집 배치)과 실행 표현을 나눠 에디터가 배치를 바꿔도
  실행은 같다.

**검증**

- Windows MSVC Debug: ctest 59/59 통과 (render_tests_warp 제외, `chcp 65001` 뒤). 골든 · 리플레이 해시 그대로 — 시뮬레이션은
  아직 트리거를 읽지 않는다. 와이어 · 세이브 · kSimVersion 그대로. eco 팩에는 트리거를 넣지 않았다 (contentHash 그대로).

**남은 일**

- M4-T2 실행: Stage 위치, 이벤트 수집 (영역 진입 = 이전 틱 위치 비교, 점수 가장자리), cond.chance 난수 키, perTick 예산.
- M4-T3 에디터 폼 · 월드 오버레이로 고치기. 합류 · 변수 · 반복 · 대기 노드 — [계획].

---

## 2026-10-20 — v0.2 M3-T3: 게임 키 · 카메라 처음 자리 · 데모 모드 "토끼 지키기" → M3 완료 (ADR-0049)

**무엇을**

- 게임 키: 콘텐츠 팩의 `presentation/input.json` (sandbox.input 형식) — 로더는 원문만 `PackInfo.inputBindings` 로 (contentHash ·
  검사 밖). 클라이언트 `apps/client/PlayKeys` 가 팩 순서로 합치고 play.* 만 남기며 (다른 이름 경고) `--input` 의 play.* 가 마지막에
  이긴다, 엔진 키와 겹치면 경고. `play.action.<id>` 를 누르면 커서 자리에 PlayerAction (Application::handlePlayKeys — 엔진 키와
  따로 둔 ActionMap · ActionState). "행동" 패널이 키를 보인다. `ActionMap::withPrefix` 추가.
- 카메라 처음 자리: 컴포넌트 `game.camera_start {height}` (월드에 놓는다). NetworkSession::cameraStart() (netId 가 가장 작은 것 ·
  generation), Application 이 월드마다 한 번 · Home 으로 맞춘다 (없으면 월드 전체).
- 데모: `content/ecosystem` 에 modes/protect.json (eco.protect "토끼 지키기"), actions.json (eco.feed · eco.trap),
  presentation/input.json (Q · E). `createProject` 의 gameMode · `sbx new --mode` (없는 모드는 NotFound + 있는 모드 목록).
- 시험: test_play_keys (client 4), test_game_score +1 (저장소 eco 의 데모 진행), test_game_project +1, test_content_loader +1,
  test_action_map (withPrefix), 카탈로그 22, CTest project_demo_protect.
- 문서: ADR-0049, 02 · 07 · 10 · 11 · 13 · 15 · 17 · 18 (M3 ✅ — 다음 M4-T1), adr/README.

**왜**

- 게임이 자기 키 · 처음 화면을 주고, `sbx new` 한 줄로 바로 해 볼 수 있는 미니게임이 있어야 v0.2 완료 기준("템플릿만으로
  미니게임")에 닿는다. 키는 표현이라 팩의 클라 전용 폴더에 두어 원격 클라이언트도 받고 해시는 그대로다.

**검증**

- Windows MSVC Debug: ctest 59/59 통과 (render_tests_warp 제외 — M3-T2 항목 참고, `chcp 65001` 뒤). 골든 · 리플레이 해시 그대로
  (det_*), 프로토콜 10 · 세이브 형식 · kSimVersion 그대로.
- 런타임: `sbx new <d> --from ecosystem_small --mode eco.protect` → `SandboxClient --headless --world <d> --frames 90` (InWorld,
  Lobby tick 1 · 개체 301, 게임 키 경고 없음) · CTest 의 `SandboxServer --start-game --ticks 150`.
- eco 팩 contentHash 가 바뀌었다 (actions.json · modes/ 추가) — 예전 eco 세이브 · 리플레이는 P5 경고로 열린다.

**남은 일**

- M4-T1 Visual Trigger 스키마.
- 행동 말고 다른 play.* 키, 카메라 따라가기 · 이동 범위, 카메라 처음 자리 표시 아이콘 — [계획].
- (이전 항목의 알림 그대로) `--ticks N --exit` 이 게임이 일찍 끝나면 멈추는 문제는 따로 고친다.

---

## 2026-10-20 — v0.2 M3-T2: 점수 · 팀 · 스폰 지점 — game.score · 효과 score.add · 끝 조건 score · 팀 태그 · game.spawn_point (ADR-0048)

**무엇을**

- 컴포넌트 `game.score` (core/components/game/GameScore.hpp): points[9] — 0 공용, 1..8 GameMode.teams 순서. 세션 엔티티에
  붙고 엔진 관리 (명령 PermissionDenied · Prefab V3). resetSession · GameControl Start 가 0 으로 (없으면 붙인다).
- 효과 op `score.add {value 정수 ±1,000,000, team?, who 기본 target}` — Rule (Stage 11) · PlayerAction 이 `game::addScore` 를 쓴다.
  칸 = team → who 의 팀 태그 → 공용. 세션이 Running 일 때만, ±10억 으로 자른다. 어느 모드에도 없는 team 은 V2 경고.
- GameMode: `teams[].tag` (팀 소속 = 태그, V7 · 중복 V8), 끝 조건 `when.score {team?, op, value}` (time · count 와 AND).
- 컴포넌트 `game.spawn_point {prefab, count 1~64, radius 0~16}` (사용자 편집): GameControl Start 를 적용하면 saveId 순으로 지점마다
  prefab 을 ±radius 안에 만든다 (난수 Purpose::GameStart, 없는 prefab 건너뜀, 4096 개까지, 결과 created).
- 클라이언트 "게임" 패널 점수 줄 (GameInfo.scores · scoreRows · scoreLine).
- 시험: test_game_score (core 5), test_content_loader +3, test_game_panel +1 (+ 로컬 서버 복제 점수), 카탈로그 21.
- 문서: ADR-0048, 11 (0 · 8 · 9장), 03 (2 · 4 · 6.3장), 02, 04 (simVersion 이력), 10 9장, 13, 17, 18 (M3-T2 ✅ — 다음 M3-T3),
  adr/README, SimVersion.hpp 이력 주석.

**왜**

- "10 점 먼저" · 팀 대결 같은 미니게임을 콘텐츠만으로 (M3 Feature Bundle). 점수가 세션과 수명이 같아 재시작 = 0 점이고,
  세이브 · 리플레이 · 복제 · 인스펙터가 그대로 다룬다. 팀을 태그로 정하면 Prefab · 태그 식 · V7 을 그대로 쓴다.
- 스폰 지점: 시작 월드를 고치지 않고 판마다 같은 배치 (지점 saveId 로 결정적).

**검증**

- Windows MSVC Debug (windows-msvc 프리셋): ctest 58/58 통과 (render_tests_warp 제외). 골든 · 리플레이 해시 그대로
  (det_* 통과 — kSimVersion 4 그대로). 와이어 (프로토콜 10) · 세이브 형식 변경 없음.
- 런타임: `sbx new --from ecosystem_small` 프로젝트에 팀 태그 · score 끝 조건 모드와 늑대 Rule 의 score.add 를 넣고
  `SandboxServer --world <프로젝트> --start-game --ticks 600 --exit` 두 번 — 같은 해시 0x12019dabc96ea151.
- 알림 (이번 변경 전부터, 고치지 않음):
  - Windows 에서 CMake 가 도구의 UTF-8 출력을 콘솔 코드 페이지(cp949)로 읽어 project_new_* · project_game_start ·
    net_server_probe_* 가 실패한다 — `chcp 65001` 뒤 ctest 면 통과.
  - render_tests_warp: doctest 28/28 통과지만 D3D12 Debug Layer 배리어 메시지 (imgui target · world pass target 의
    COMMON → COPY_SOURCE) 로 "render tests OK" 를 내지 않는다.
  - 수동 재시작 모드에서 게임이 N 틱 전에 Finished 가 되면 `--ticks N --exit` 가 끝나지 않는다 (Finished 는 틱을 멈춘다).

**남은 일**

- M3-T3 카메라 · 입력 바인딩 기본값, 데모 모드 (생태계 "토끼 지키기").
- 다시 나오기 (respawn) · 주기적 스폰, 접속자별 점수, 가장 높은 팀 승리 (M4 트리거), 스폰 지점 표시 아이콘 — [계획].

---

## 2026-10-20 — v0.2 M3-T1: 플레이어 행동 — 콘텐츠 PlayerAction (actions.json) · 명령 PlayerAction · "행동" 패널 (ADR-0047)

**무엇을**

- 콘텐츠: 팩의 `actions.json` → `content::PlayerActionDef` (id · name · targets · range 0~32 · maxTargets 1~64 · conditions ·
  effects). 검사 V9 (who · 조건 경로는 target 뿐, 범위, 팩 전체 64 개) + V3 · V7 · V1. Rule 의 조건 · 효과 파서를
  `parseRuleConditions` · `parseRuleEffects` 로 떼어 Rule 과 함께 쓴다 (Rule 동작 그대로 — 기존 content 시험 통과).
- 명령 `PlayerAction{action, position}` (와이어 태그 30, 리플레이 JSON "action"): SimulationWorld 가 명령 단계에서 대상을
  고르고 (core.transform · 반경 · 태그 · 조건 · (거리², saveId) 순 maxTargets) 효과를 바로 적용 (field · destroy · spawn
  (난수 Purpose::PlayerAction) · tag · event). 대상이 없으면 거절 (원자적). 게임 세션이 있으면 Running 에서만.
  CommandClass::PlayerAction = 역할 player 부터. 프로토콜 10.
- 클라이언트 "행동" 패널 (apps/client/ui/ActionPanel): 행동을 쥐면 월드 왼쪽 클릭 = PlayerAction (에디터 · 선택은 클릭을 받지
  않는다), Esc = 놓기, 결과 · 거절 줄. NetworkSession::playerActions() · playerAction().
- 시험: test_player_action (core 5), test_content_loader +2, test_action_panel (client 2), test_messages (프로토콜 10 ·
  태그 30), test_multi_client 역할 표 +PlayerAction (player 부터).
- 문서: ADR-0047, 11 (머리말 · 0 · 6 · 8장 V9), 03 (0 · 4장), 08 (머리말 · 5 · 5.1장), 10 7 · 9장, 13, 17, 18 (M3-T1 ✅ —
  다음 M3-T2), adr/README.

**왜**

- D-11 (ADR-0045) 결정의 구현. 역할 player 가 처음으로 쓸 수 있는 명령이고, 콘텐츠만으로 플레이어 상호작용을 만든다.
- 대상을 시뮬레이션이 위치로 고른다: 복제 지연 · 관심 영역 밖 · 치트 검사가 필요 없고 리플레이에서 같다.

**검증**

- Linux clang 19 Debug -Werror: ctest 63/63. 골든 · 리플레이 해시 그대로 (명령이 없으면 아무것도 하지 않는다).
- 와이어: 프로토콜 9 → 10 (명령 태그 하나). 세이브 형식 · kSimVersion 그대로.

**남은 일**

- 행동 쿨다운 · 비용 (플레이어별 상태), 대상 직접 지정 · 인자, 행동 단축키, 월드 오버레이로 행동 고치기 — [계획].
- M3-T2 점수 · 팀 (game.score, 효과 op score.add, 끝 조건 score), 스폰 지점.

---

## 2026-10-20 — v0.2 M2-T3: 게임 시작 · 중단 · 재시작, "게임" 패널, 프로토콜 9 → M2 완료 (ADR-0046)

**무엇을**

- 명령 `GameControl{start | abort}` (core/command, 와이어 태그 24, 리플레이 JSON {"op": "game", "action": …}):
  start = Lobby → Starting, abort = Starting · Running → Finished (결과 없음). 권한 = 실행 제어 (admin 부터).
  서버는 역할 player 이상 접속자가 GameMode.players.min 에 모자라면 start 를 거절한다.
- `game::resetSession` — 세션을 Lobby 로 (없으면 만든다). openProject 가 gameMode 가 있으면 부른다 (시작 월드는 언제나 Lobby).
- WorldOp `Restart` (op 7): 서버가 시작 월드를 다시 열고 (openSave — contentHash 가 달라도 경고만) 세션을 Lobby 로 →
  WorldChanged{Restart}. GameMode.restart auto 면 Finished 뒤 delay 만큼 서버 단계가 지나면 스스로.
  `net::setGameProject` 로 서버 · 로컬 서버가 시작 월드 · 모드 · players.min 을 받는다. 프로토콜 9.
- SandboxServer `--start-game` (헤드리스 · CI 에서 Lobby 를 넘는다).
- 클라이언트 "게임" 패널 (apps/client/ui/GamePanel): 모드 · 상태 한 줄 (카운트다운 · 경과 · 결과와 팀) · 시작 · 중단 · 재시작 ·
  거절 줄. NetworkSession::game() 은 복제된 game.session 을 읽는다 (클라이언트에는 saveId 가 없어 세션 찾기에 대체 규칙).
- 시험: test_game_control (network 3), test_game_panel (client 2), test_game_rules +2, test_game_project (openProject = Lobby),
  test_messages (프로토콜 9 · 태그 24), test_multi_client 역할 표 +2 명령 · Restart, test_server_options, CTest project_game_start.
- 문서: ADR-0046, 08 (머리말 · 4 · 5 · 5.1장), 10 7 · 9장, 15 7장, 03 (2 · 4장), 13, 17, 18 (M2 ✅ — 다음 M3-T1), adr/README.

**왜**

- 시작 · 중단은 시뮬레이션 상태 전이라 명령이어야 리플레이 · 결과 · 역할 검사를 그대로 탄다. 재시작은 한 판의 모든 변경을
  되돌려야 해서 시작 월드를 다시 여는 것(12D 불러오기와 같은 경로)이 가장 확실하다.

**검증**

- Linux clang 19 Debug -Werror: ctest 63/63 (+ project_game_start). 골든 · 리플레이 해시 그대로 (세션 없는 월드).
- 와이어: 프로토콜 8 → 9 (명령 태그 · 열거 값만 늘었다). 세이브 형식 변경 없음.

**남은 일**

- players.max (접속 · 역할 제한), 준비(ready) · 팀 고르기, 여러 맵 순환 — [계획].
- M3-T1 PlayerAction (콘텐츠 actions.json, 역할 player).
- (알림) ADR-0045 에 M2-T2 에서 "구체화" 절을 더했다 — AGENTS.md 6장은 기존 ADR 을 고치지 않는다고 하므로, 이후 결정은
  ADR-0046 처럼 새 ADR 로 쓴다.

---

## 2026-10-20 — v0.2 M2-T2: game.session · 단계 17b GameRules (ADR-0045 구체화)

**무엇을**

- 컴포넌트 `game.session` (core/components/game/GameSession.hpp): mode · state(Lobby · Starting · Running · Finished) ·
  stateTick · result · team · rule. Persistent · Replicated · EditorVisible. 엔진 관리 — 사용자 명령(Create · Add ·
  Change · Remove)은 PermissionDenied, Prefab 의 components 는 V3.
- `core/game/GameRules`: 세션 찾기 (saveId 가 가장 작은 것), `gameHoldsSimulation` (Lobby · Finished), 끝 조건 평가
  (time · count(core.tags 태그 식) · AND), `stepGameRules` (Starting 경과 ≥ 카운트다운 → Running, Running 에서 end 를
  위에서부터 → Finished).
- SimulationWorld::tick: 세션이 Lobby · Finished 면 편집 단계 (clock.paused 와 별개, Step 을 쓰지 않는다), 17 (ECB ·
  Prefab 생성) 다음에 단계 17b GameRules.
- 시험: tests/unit/game/test_game_rules.cpp 8 케이스 (unit_core), unit_ecs 카탈로그 19, unit_content Prefab 의 game.session.
- 문서: ADR-0045 구체화 절, 03 (0 · 2장 17b · 그림), 04 6장 이력 (4), 02 (game.session), 11 9장, 17, 18 (T2 ✅ — 다음 T3),
  13, SimVersion.hpp 이력.

**왜**

- 게임의 진행 상태가 시뮬레이션 안에 있어야 세이브 · 리플레이 · WorldHash · 복제가 게임 진행을 안다 (ADR-0045 2).
- System(Stage 5~16)이 아니라 17 다음 단계로: ECB 적용 뒤라 그 틱의 파괴 · 생성이 끝 조건 수에 바로 보이고, 기존 System
  순서가 그대로다.

**검증**

- Linux clang 19 Debug -Werror: ctest 62/62. 골든 det_random_walk · det_world_save_load · det_ecosystem_small ·
  det_eco_lifecycle 과 리플레이 det_replay_* 그대로 — 세션이 없는 월드의 결과가 같다 (kSimVersion 4 그대로).
- 와이어 형식 변경 없음 (복제 표는 Welcome 이 stableId 로 싣는다 — 새 Replicated 컴포넌트는 같은 빌드끼리 자동).
  세이브: 새 컴포넌트만 더해졌다 (옛 세이브는 그대로 읽힌다).

**남은 일**

- M2-T3 시작 · 재시작 명령 (세션 만들기 · Lobby → Starting · Finished → 재시작), 역할 권한, 클라이언트 "게임" 패널,
  restart.auto 의 지연.
- M3-T1 PlayerAction.

---

## 2026-10-20 — v0.2 M2-T1: GameMode 콘텐츠 · 매니페스트 schemaVersion 2 gameMode — D-11 결정 (ADR-0045)

**무엇을**

- 콘텐츠 팩의 `modes/<이름>.json` → `content::GameMode` (id · name · description · players{min, max} · teams ≤ 8 ·
  start{countdownSeconds} · end[{when{time, count}, result, team?}] ≤ 32 · restart{manual|auto, delaySeconds}). 초는 로드할
  때 틱으로 (×30). `ContentDatabase::modes()` · `findMode(id)`, contentHash 에 든다. 검사 규칙 V8 (모르는 키 V3, 태그 V7,
  중복 id V1) — 문제가 있으면 그 모드는 넣지 않는다.
- 매니페스트 schemaVersion 2 (1 도 읽는다): 선택 키 `gameMode` (콘텐츠 id). v1 에서 쓰면 P1, 프로젝트 콘텐츠에 없으면 P5.
  `sbx check` 가 "게임 모드" 줄을 찍는다.
- ADR-0045: GameMode = 콘텐츠, 진행 상태 = 시뮬레이션 안의 game.session (M2-T2), 플레이어 행동(D-11) = 콘텐츠 PlayerAction
  부터 (M3-T1), 유닛 지시 · 직접 조작은 뒤로.
- 시험: unit_content 3 케이스 (로드 · 해시 · V8 오류 모음), unit_project 2 케이스 (v2 gameMode, P5).
- 문서: ADR-0045, 11 (1 · 8 · 9장 GameMode), 18 (2 · 5.2 · 6.1 D-11 · 7 · 8장, 다음 M2-T2), 13, adr/README.

**왜**

- 엔진에 "게임"(시작 · 끝 · 승패)이 없다. 승패 규칙은 게임 규칙이라 팩에 둔다 — V-규칙 검사 · contentHash 일치 · 오버레이 ·
  공유를 그대로 얻는다. 데이터를 먼저 고정하고 상태기계(T2) · 명령(T3)을 그 위에 올린다.

**검증**

- Linux clang 19 Debug -Werror: ctest 62/62. unit_content · unit_project 통과.
- 와이어 · 세이브 · 시뮬레이션 형식 변경 없음 (modes/ 가 없는 팩의 contentHash 는 그대로 — 골든 해시 그대로).
- 기존 v1 매니페스트 (tests/data/projects/minimal 등)는 그대로 읽힌다. 새로 쓰는 매니페스트는 schemaVersion 2.

**남은 일**

- M2-T2 game.session 컴포넌트 · GameSystem (Starting → Running → Finished, 끝 조건). game.session 이 없는 월드는 결과가
  같아야 한다.
- M2-T3 시작 · 재시작 명령 · 역할 · UI. GameMode 를 월드 오버레이로 고치기는 M4.

---

## 2026-10-20 — v0.2 M1-T5: 프로젝트의 세이브 폴더 = worlds/, Ctrl+S = 시작 월드 → M1 완료 (ADR-0044)

**무엇을**

- `project::projectSavesRoot(폴더)` = <프로젝트>/worlds, `project::entryWorldSaveName(매니페스트)` = entryWorld 가
  "worlds/<이름>" 이면 그 이름.
- SandboxServer: --world 가 프로젝트이고 --saves 가 없으면 세이브 · 리플레이 폴더 = <프로젝트>/worlds (로그 "세이브 폴더: …").
- SandboxClient: `worldSaveDefaults(ClientOptions)` — --saves 가 이기고, 프로젝트면 <프로젝트>/worlds 와 시작 월드 이름
  (세이브 이름 규칙에 맞을 때), 아니면 saves · quicksave. `AppConfig.saveName` → "월드" 창 · Ctrl+S 의 처음 이름.
- 시험: unit_client 2 케이스 (기본값 표, 프로젝트 싱글플레이에서 30 프레임 → Ctrl+S → worlds/main 이 바뀌고 프로젝트 검사
  오류 · 경고 0 · 시작 틱이 늘었다), unit_project (이름 규칙 표), CTest server_project_saves_root.
- 문서: ADR-0044, 18 (M1 ✅ — 다음 M2-T1), 10 9장, 15 7장 (서버 · 클라이언트 --saves), 13, adr/README.

**왜**

- 에디터에서 고친 맵이 작업 폴더의 saves/quicksave 로 가서 게임에 들어가지 않았다. 월드 = 세이브 폴더(ADR-0040)이므로 저장
  위치와 처음 이름만 맞추면 "고치고 저장하면 게임이 바뀐다". 새 메시지 · 명령은 없다.

**검증**

- Linux clang 19 Debug -Werror: ctest 62/62 (+1). unit_client · unit_project 통과.
- 와이어 · 세이브 · 시뮬레이션 형식 변경 없음.

**남은 일**

- M2 GameMode · 라이프사이클 (서버 권위 상태기계) — 먼저 D-11 (플레이어 행동 모델)을 정한다.
- M5-T1 Test Play: 실행 상태가 Ctrl+S 로 시작 월드가 되는 것 — 편집 원본과 분리.

---

## 2026-10-20 — v0.2 M1-T4: 새 프로젝트 만들기 — createProject · 도구 sbx (ADR-0043)

**무엇을**

- `project::createProject(폴더, {gameId, name?, fromScenario?, contentRoot, seed}, 엔진, 카탈로그)`:
  - 템플릿 = 빈 월드(내장 콘텐츠 · 16 × 16 청크 · 일시정지) 또는 시나리오(requiredPacks + requires 를 content/ 로 복사, 한 틱
    돌린 월드 = worlds/main). 매니페스트 version 0.1.0, entryWorld worlds/main, 엔진 범위 `defaultEngineRange`
    (1.0 전 ">=<엔진> <1.0.0", 이후 "^<major>").
  - 폴더는 없거나 비어 있어야 한다 (AlreadyExists). "<폴더>.sbx-new" 에 만들고 validateProject 오류 · 경고 0 이면 rename,
    실패하면 임시 폴더를 지운다. 끝의 '/' 는 정규화.
- 도구 `sbx` (tools/sbx, Core 만 — 경계 규칙 등록): `new <폴더> --id … [--name] [--from] [--content-root] [--seed]`,
  `check <폴더>`, `templates`, `--version`. 종료 코드 0 · 1 검사 오류 · 2 인자/실패.
- T1 의 `sbx_sim_check --validate-project` 를 지우고 `sbx check` 로 옮겼다 (sim_check 소스는 T1 전과 같아졌다).
  CTest project_minimal_validate · project_bad_manifest_* 는 이름 그대로 명령만 sbx check.
- 시험: unit_tools test_sbx_options (명령 · 인자 오류), unit_project 3 케이스 (빈 월드 · 시나리오 템플릿 — 서버 경로로 연다 ·
  덮어쓰기 거절 · 실패 시 아무것도 안 남김 · 알 수 없는 시나리오 · 팩 없는 루트), CTest project_new_empty ·
  project_new_from_scenario (tests/project/project_new.cmake — new → check → SandboxServer 30 틱 → 다시 new 거절).
- 문서: ADR-0043, 18 (T4 ✅, T5 = 에디터 저장 위치, 5.2 검사 명령, 7 · 8장), 15 (sbx · 타깃 · 옵션 표), 17, 13, adr/README.

**왜**

- v0.2 "프로젝트 생성 · 빌드 · 실행"의 생성: 손으로 매니페스트를 쓰고 세이브를 복사하지 않게. 시나리오가 이미 팩 · 경계 ·
  초기 배치를 가지므로 템플릿 형식을 따로 만들지 않았다. 만든 직후 같은 검사로 확인 — 서버가 열지 않는 프로젝트를 만들지 않는다.
- 결정론 하네스(sbx_sim_check)와 사용자용 프로젝트 도구를 나눴다 (v0.4 패키지 관리자가 sbx 에 붙는다).

**검증**

- Linux clang 19 Debug -Werror: ctest 61/61 (+2). unit_project · unit_tools 통과.
- 실행: `sbx new demo/Arena --id studio.arena --name 아레나 --from ecosystem_small` → 팩 eco, worlds/main tick 1 · 엔티티 300;
  `sbx check demo/Arena` → 오류 0 · 경고 0; 같은 폴더에 다시 new → AlreadyExists, 종료 코드 2.
- 세이브 · 와이어 · 시뮬레이션 형식 변경 없음.

**남은 일**

- M1-T5: 프로젝트 서버의 세이브 폴더 = <프로젝트>/worlds, Ctrl+S 기본 이름 = 시작 월드 (편집한 맵이 게임이 된다).

---

## 2026-10-19 — v0.2 M1-T3: 핸드셰이크가 게임 정체성을 싣는다 — 프로토콜 8 (ADR-0042)

**무엇을**

- `net::GameIdentity{gameId, name, version}` 을 Welcome 끝 · Reject 끝에 (kProtocolVersion 7 → 8, 상한 64 · 256 · 128 바이트,
  gameId 없이 name · version 만 있으면 형식 오류). `gameIdentityOf(매니페스트)`. ServerHostDesc.game — 서버가 상한으로 자르고
  모든 Welcome · Reject 에 싣는다. SandboxServer · LocalServerHost 가 WorldSource.game 에서 채운다.
- 클라이언트: WorldInfo.game → "월드" 패널 "게임 <이름> — <gameId> <버전>", --headless 끝 "game …" 줄, sbx_net_probe "게임 …" 줄.
  ContentMismatch 로 팩을 못 읽거나 해시가 다르면 실패 문구에 "--content <프로젝트 폴더>/content" 안내.
- 매니페스트 content.packs ≤ 16 (P2) — Reject 가 실을 수 있는 팩 수와 같게 (static_assert).
- 시험: test_messages (왕복 · 형식 오류 · 상한 · 프로토콜 8 고정), test_server_host (Welcome · Reject 의 게임, 이름 자르기),
  test_network_session (로컬 프로젝트 표시 · 시나리오는 빈 값 · 원격 팩 실패 안내), test_game_project (팩 17 개 P2),
  test_world_ops 의 "== 7" 고정을 ">= 7" 로 (지금 판 고정은 test_messages). CTest net_server_probe_project (실제 UDP —
  net_smoke.cmake 에 WORLD · WORLD_NAME · GAME, 게임이 아닌 서버는 게임 줄이 없어야 한다).
- 문서: ADR-0042, 08 (머리말 · 4장 게임 · 5장 표 · 프로토콜 8 이력), 18 (T3 ✅ · 다음 T4 · 5.2 팩 상한 · 8장), 15 7장, 13,
  adr/README.

**왜**

- 접속한 클라이언트가 어떤 게임인지 몰랐다 (월드 이름은 64 바이트로 잘림). 프로젝트 팩은 저장소 content/ 에 없어 원격 접속이
  "팩을 찾을 수 없다"로만 끝났다 — 무엇을 어디서 읽어야 하는지 알려 준다. 자동 탐색 · 다운로드는 무결성 문제로 뒤로 (v0.5 · v0.7).

**검증**

- Linux clang 19 Debug -Werror: ctest 59/59 (+1). unit_network · unit_client · unit_project 통과.
- 실행: `SandboxClient --headless --world tests/data/projects/minimal` → "game Minimal — sandbox.minimal 0.1.0".
  probe (실제 UDP) → 게임 sandbox.minimal 0.1.0 "Minimal".
- 프로토콜 7 클라이언트는 VersionMismatch 로 거절된다 (정확 일치 규칙 그대로). 세이브 · 시뮬레이션 형식 변경 없음.

**남은 일**

- M1-T4: 새 프로젝트 만들기 (템플릿 → 매니페스트 + 빈 월드 + 팩 뼈대), 에디터 저장을 프로젝트 worlds/ 로.

---

## 2026-10-19 — v0.2 M1-T2: 서버 · 클라이언트가 게임 프로젝트를 연다 (ADR-0041)

**무엇을**

- `project::openProject` — validateProject 와 같은 검사(공용 함수 checkProject 로 나눔)를 하고, 오류가 없으면 콘텐츠와 시작
  월드를 넘긴다 (검사 때 연 월드를 그대로 — 두 번 열지 않는다). 오류면 ValidationFailed (처음 5 개 문제). `isProjectFolder`.
- `scenario::openWorldSource`: 시나리오 → 게임 프로젝트(sandbox.project.json) → 세이브 폴더 순서. 프로젝트는 이 엔진 버전
  (BuildInfo)으로 검사, 팩 = <프로젝트>/content (--content-root 를 쓰지 않음), 월드 이름 = 매니페스트 name,
  `WorldSource.game` = 매니페스트. 그래서 `SandboxServer --world <프로젝트>` 와 `SandboxClient --world <프로젝트>`
  (LocalServerHost) 가 같은 길로 연다. 서버는 게임 정보를 로그에, 도움말 · NotFound 문구에 프로젝트.
- 시험: unit_project 5 케이스 더 (열기 · 직접 로드와 같은 해시 · 엔진 범위 · gameId 오류 문구 · 경고 · WorldSource 세 갈래),
  CTest server_project_exit · server_project_invalid · client_local_project_headless. tests/data/projects/minimal 의 월드는
  일시정지를 풀었다 (서버가 60 틱까지 돈다).
- 문서: ADR-0041, 18 (0 · 2 · 3 · 5.1 — T2 ✅, T3 = 핸드셰이크 게임 정체성, T4 = 새 프로젝트 · 저장 · 7 · 8장), 15 7장,
  08 (WorldSource), 17, 13, adr/README.

**왜**

- M1-T1 의 프로젝트를 실제로 돌릴 길. 서버와 싱글플레이가 한 함수로 월드를 여는 구조(ADR-0026)라 거기에 더했다.
- 검사 오류가 있으면 시작하지 않는다 — 접속자가 깨진 콘텐츠 · 월드를 받지 않게. 경고(다른 콘텐츠로 저장된 월드 등)는 열린다.

**검증**

- Linux clang 19 Debug -Werror: ctest 58/58 (+3). unit_project 20 케이스 · 225 단언.
- 실행: `SandboxServer --world tests/data/projects/minimal --port 0 --ticks 60 --exit` → "게임 프로젝트 sandbox.minimal 0.1.0
  Minimal", "listening udp … world Minimal", "tick 60 hash …". bad_manifest → P2 · P3 · P4 세 줄과 종료 코드 2.
  `SandboxClient --headless --world tests/data/projects/minimal --frames 60` → 스냅숏 받음, 다시 맞춤 0.
- 와이어 · 세이브 · 시뮬레이션 형식 변경 없음 (프로토콜 7 · kSimVersion 그대로, det_* 통과).

**남은 일**

- M1-T3: Welcome · Reject 에 게임 정체성 (프로토콜 8) — 원격 클라이언트는 지금 `--content <프로젝트>/content` 로 접속한다.
- M1-T4: 새 프로젝트 만들기, 에디터 저장을 프로젝트 worlds/ 로.

---

## 2026-10-19 — v0.2 M1-T1: GameProject 매니페스트 · SemVer · 프로젝트 검사 (ADR-0040)

**무엇을**

- `foundation/version/SemVer`: SemVer 2.0.0 엄격 파서 (세 숫자 · 앞자리 0 금지 · 프리릴리스 · 빌드 · u32), 11장 우선순위,
  `VersionRange` (>= > <= < = ^, 부분 버전은 npm 과 같은 뜻, 공백 = AND). `||` · `~` · `*` · 하이픈은 Unsupported (D-05).
- `core/project/GameProject`: `sandbox.project.json` schemaVersion 1 (gameId · name · version · engine · description? ·
  content.packs? · entryWorld) 읽기 · 정규형 쓰기 · 원자적 저장, 경로 검사 (상대 · '/' · '..' · Windows 예약 이름),
  `validateProject` — 매니페스트 → 엔진 범위 → `<프로젝트>/content` 팩 (ContentLoader V1~V7) → 시작 월드 (요약 · 팩 ·
  contentHash · persist::loadWorld 로 실제로 열기). 문제는 ContentIssue (P1~P5) 로 모두 모은다.
- `sbx_sim_check --validate-project <폴더>` (다른 실행 · 검사 옵션과 함께 쓰면 거절).
- 시험: unit_foundation (test_semver), 새 스위트 unit_project (test_game_project 15 케이스 — eco 팩을 복사하고
  ecosystem_small 3 틱을 저장한 프로젝트를 실제로 연다), unit_tools (옵션), CTest project_minimal_validate ·
  project_bad_manifest_rejected · project_bad_manifest_message, 데이터 tests/data/projects/{minimal,bad_manifest}.
- 문서: ADR-0040, 18 (현황 표 · 5.1 T1 ✅ · 5.2 규범 · 8장), 17, 13, 11 1장, 09 3장, adr/README.

**왜**

- v0.2 의 첫 조각: 게임 하나를 담는 단위가 없었다 (서버는 시나리오 이름 · 세이브 폴더 + 저장소 content/ 만 안다).
  새 맵 형식을 만들지 않고 세이브 폴더를 월드로, 기존 팩을 프로젝트 안에 — 저장 · 마이그레이션 · 해시 · 에디터 경로 재사용.
- 검사가 월드를 실제로 여는 이유: "형식은 맞는데 안 열린다"를 서버 시작 전에 잡는다.

**검증**

- Linux clang 19 Debug -Werror: ctest -LE "balance|bench" 55/55 (기준 51 + 4). unit_project 15 케이스 · 167 단언.
- 실행: `sbx_sim_check --validate-project tests/data/projects/minimal` → 오류 0 · 경고 0, 시작 월드 열림 (tick 3, 엔티티 3);
  bad_manifest → P2 · P3 · P4 세 줄, 종료 코드 1.
- 시뮬레이션 · 세이브 · 와이어 형식은 바뀌지 않았다 (kSimVersion · 골든 그대로, det_* 통과).

**남은 일**

- M1-T2: WorldSource 가 프로젝트를 연다 → SandboxServer · SandboxClient `--world <프로젝트>`, 핸드셰이크에 게임 정체성.
- M1-T3: 새 프로젝트 만들기 · 에디터 저장을 프로젝트 worlds/ 로.

---

## 2026-10-19 — 플랫폼 범위 · 버전 줄 (ADR-0039), 18-PLATFORM 통합 계획, 설계 초안 원본 (docs/platform/)

**무엇을**

- 사용자의 플랫폼 설계 초안(2026-10-13, 28 문서)을 `docs/platform/` 에 원본 그대로 (동결 · 비규범).
- ADR-0039: 제품 = Sandbox Platform (Engine + Game Creator + SandboxScript + Package Manager + Hub + Cloud + Marketplace).
  Phase 0~15 = v0.1 Engine Foundation, 이후 작업 단위는 "v0.N Mk-Tn". 스크립팅은 v0.3 TypeScript 부분집합 → 자체 VM (Lua · WASM
  후보에서 뺌), 공개 인터넷은 v0.7 전 보안 전송 ADR, 결제 · 호스팅은 v0.8. 바뀌지 않는 것(서버 권위 · 30 TPS · 결정론 · 경계 ·
  3 백엔드)을 명시.
- 18-PLATFORM (새 계획 문서): 버전 줄 · v0.1 의 열린 항목 · 초안 대비 현황 표(Implemented / Partial / Planned — 소스 · 시험
  근거) · 모듈 계획 · 버전 규칙 · v0.2 마일스톤 M1~M6 과 태스크 · 열린 결정 D-01~D-11 · 문서/ADR 계획 · 기준선.
- 00 (1장 플랫폼 문단, 7장 스크립팅 비목표), 03 6.4 (언어 후보), 16 (머리말 · 2장 버전 줄 · 6장 범위 밖 · R14), docs/README
  (지도 · 읽는 순서), adr/README, README.

**왜**

- 새 방향이 기존 규범과 6 군데 부딪혔다 (00 비목표 · 16 범위 밖 · 03 6.4 언어 후보 · ADR-0011 명시 등록 · R6 평문 ENet ·
  Phase/버전 번호). 한쪽을 조용히 무시하지 않고 ADR 로 처리 방법과 시점을 정했다.
- 초안의 "현행 구현"은 2026-10-13 기준이라 그 뒤의 13A~15 가 빠져 있다 — 현황 표는 2026-10-19 소스 · 시험으로 다시 썼다.

**검증**

- 문서만 바꿨다. 기준선: master f4a72c1 (= GitHub master, git ls-remote) Linux clang 19 Debug -Werror ctest 51/51 통과.
- 표 정렬 (열 폭 유지), 링크 대상 파일 존재 확인.

**남은 일**

- v0.2 M1-T1 (다음 커밋): GameProject 매니페스트 · SemVer · 프로젝트 검사.
- v0.1 열린 항목: 사용자 PC 실기 QA · 50k 판정, CI 결과, macOS.

---

## 2026-10-19 — Phase 15A · 15B: 50k 시나리오, 결과가 같은 최적화 — 태그 종류 색인 · 행동 병렬 · Prefab 템플릿 · 스냅숏 공유

**무엇을**

- 측정: `ecosystem_50k` (448 × 448, 50,000 개체, 1,000 틱 — 10k 와 같은 밀도). sbx_bench sim.ecosystem 이 10k · 50k 를 함께.
- 15A 시뮬레이션:
  - 공간 색인: 위치 SoA, u32 순열 정렬, 태그 집합 → 종류 번호(intern), 종류별 고운 색인 (4 × 4 타일, 행마다 원의 현 안 칸만 —
    순서 S1 아님, 순서와 무관한 질의만). 셀 계산 인라인 (floor 호출 없이).
  - 감지: 그래프 × 태그 종류 일치 표, 일치하는 종류의 색인만 (늑대가 풀을 건너뛴다).
  - 충돌: 후보의 콜라이더 · 위치를 항목 표(엔티티 index → 항목)에서, 후보 반경의 상대 반지름 = 이번 틱 최대 반지름(전에는
    상한 2), 지형 밀어내기 계산을 Worker 와. `Registry::slotCount`.
  - 행동: 평가를 Worker 와 나눈다 — 자기 Behavior · Movement · Path 만 쓰고 남의 Transform 만 읽는다 (04 7장에 Worker 쓰기
    조건 (a)~(e)).
  - 번식: 이웃의 Prefab 비교를 엔티티 index → Prefab 번호 표로. `WorldGrid::moveCostAt` 인라인 (청크 찾기 · floorDiv 없이).
  - Prefab 템플릿: 덮어쓰기 없는 생성은 첫 JSON 생성의 컴포넌트 값을 BinaryCodec 바이트로 기억해 다음부터 읽는다
    (contentRevision 이 바뀌면 버린다).
- 15B 스냅숏: (엔티티, 컴포넌트) 인코딩을 build 마다 한 번 · 클라이언트끼리 공유, 관심 엔티티는 청크별 목록에서, netId 기수
  정렬, 복제 mask 를 풀마다 훑어 index 표로.
- 문서: ADR-0038, 14(상태 · 6장 판정 · 7.12), 04(7장 Worker 쓰기 조건), 03(행동 병렬), 05(4.4 색인), 08(6.3 15B),
  13(시나리오 표), 16(Phase 15 — 15A · 15B ◐, 판정 대기), README.

**왜**

- Phase 15 완료 기준(50k 평균 < 10 ms · p99 < 25 ms)을 잴 시나리오가 없었다. 2코어 측정: 50k Worker 1 평균 46.6 ms — 감지 20 ·
  충돌 9.3 · 행동 6.6 ms. 비용은 이웃 수를 따른다 (14 7.5): 감지 후보의 84 % 가 풀인데 늑대는 풀을 보지 않는다.
- 결과가 비트 단위로 같은 최적화만 했다 — 감지 주기 같은 동작 변경은 밸런스와 함께 따로 (ADR-0038).

**검증**

- 해시: 바꾸기 전 sbx_sim_check 로 ecosystem_small(900) · eco_lifecycle(600) · ecosystem_10k(600) · ecosystem_50k(300) 를 50 틱마다
  기록해 두고 단계마다 비교 — 모두 같음, --threads 0,1,4 같음 (D5). TSan (ecosystem_10k 60 틱 · Worker 3) 경고 0.
  스냅숏: 바이트 · 관심 개체 수가 6 경우 모두 같음. ctest 51/51 (골든 · D2 · D3 · net 수렴 포함).
- 성능 (2코어 클라우드, master + 50k 시나리오만 넣은 빌드와 번갈아 두 번씩 — 14 7.12): 50k Worker 0 63.7 → 38.5 ms,
  Worker 1 46.6 → 29.6 ms (p99 81 → 53), 10k Worker 0 9.4 → 5.5 ms. 50k 첫 틱(배치) 650 → 455 ms. 스냅숏 클라 16 · 월드 전체
  219 → 127 ms, 클라 4 · 월드 전체 64 → 34 ms, 클라 16 · 화면 25 → 20 ms.
- 시도했지만 이득이 없던 것: 색인 SoA 만으로는 감지가 그대로였다 (범위 안 후보의 갱신이 비용) — 종류별 색인에서 줄었다.
  색인 재구성은 SoA · 종류 작업으로 0.2 ms 쯤 늘었다 (질의는 25 % 빨라짐).
- Linux clang (-Werror) · gcc Debug ctest 51/51, MinGW 경고 0 (커밋마다).

**남은 일**

- 사용자 PC 측정: `sbx_bench --only sim.ecosystem --threads <코어 수 − 1>` → 50k 평균 < 10 ms · p99 < 25 ms 면 Phase 15 ✅.
  넘으면 남은 직렬 몫(번식 · 재구성 · 이동 · 충돌 모으기)을 15C 로.
- [계획] 스냅숏 Net 스레드 · 메시지 아레나 (클라 16 < 3 ms), 색인 증분 갱신, 시스템 간 병렬, 감지 원 안 칸 합산.

---

## 2026-10-19 — Phase 14C: Metal 백엔드 — 공유 이벤트 타임라인, 그릴 때 묶는 번호 표, CAMetalLayer 스왑체인 (구현 완료 · macOS 검증 대기)

**무엇을**

- render/metal (Objective-C++ · ARC): `MetalDevice.hpp` (내부 헤더 — ObjC++ 밖에서 include 하면 #error), `MetalDevice.mm`
  (Metal 3 장치 · MTLCommandQueue · MTLSharedEvent 타임라인 · 명령 버퍼 오류 수집 · Private/Shared 버퍼 · Private 2D/2DArray
  텍스처와 뷰 · 업로드 링 · 지연 해제 · 프레임), `MetalPipeline.mm` (MSL newLibraryWithSource · 샘플러 · 레이아웃 서명 ·
  바인드 그룹 리소스 목록 · 정점 서술자 · 블렌드 · 리플렉션 번호 표), `MetalCommandList.mm` (렌더 · 블리트 인코더, 기억한
  상태를 draw 때 묶기, push = buffer 0 setBytes, 시저 자르기, 디버그 그룹), `MetalSwapChain.mm` (CAMetalLayer · nextDrawable ·
  별도 명령 버퍼 presentDrawable · @autoreleasepool).
- RHI: `Backends.hpp` 에 metal::createDevice, 팩토리 Auto = D3D12 → Vulkan → Metal, `backendCompiled(Metal)`.
  CMake: `SBX_ENABLE_METAL` (macOS 기본 ON), OBJCXX · -fobjc-arc · Metal · QuartzCore · Foundation, `SBX_HAS_METAL`.
  sbx_render_tests 는 Metal 빌드에도 (루트 CMakeLists 조건).
- 시험: CTest `render_tests_metal` (`--rhi metal --debug --skip-unsupported` — 새 옵션: 디바이스가 Unsupported 면 77 →
  건너뜀). 팩토리 시험 · `--rhi` 시험이 Metal 이 든 빌드를 다룬다. client: `--rhi metal`, `--version` 의 render 목록,
  client_version 정규식에 Metal. Vulkan 의 Cocoa 표면 메시지는 "--rhi metal" 을 가리킨다.
- build: macOS 배포 목표 13.0 → 13.4 (따로 커밋). Apple libc++ 의 std::format 은 std::to_chars(double) 을 쓰는데 그 시스템
  라이브러리가 13.3/13.4 부터라 13.0 이면 모든 std::format TU 가 "unavailable" 로 컴파일 오류 — 14B 를 macOS 에서 빌드해 보지
  않아 놓쳤다 (리뷰 에이전트가 Apple 포럼 사례로 찾음).
- 문서: ADR-0037, 06(상태 · 2 · 3.4 · 3.5 · 5.3 · 6.1 · 13 · 14장), 13, 15(1 · 3 · 4 · 6 · 9장), 16(Phase 14 = 구현 완료 ·
  macOS 검증 대기 — ◐ 의 뜻을 적었다), 17, MANUAL-QA 14C (14B 의 "render none" 을 고쳤다), README.

**왜**

- Phase 14 의 마지막 단계. 사용자: "완료는 Test 후이고 Mac 이 없으니 완료는 대기 상태로" — 코드 · 빌드 · 시험 · 문서를 끝내고
  상태를 "구현 완료 · macOS 검증 대기"로 둔다 (✅ 는 macOS 결과가 온 뒤).
- 펜스를 MTLSharedEvent 로 하면 프레임 슬롯 · 업로드 링 · 지연 해제가 다른 백엔드와 같은 코드다. Argument Buffer 대신 그릴 때
  setBuffer — 지금 규모에서 단순하고, MSL 쪽(ADR-0035 의 고정 번호)을 바꾸지 않는다.

**검증**

- macOS 가 없어 **빌드 · 실행하지 못했다**. render/metal 의 .mm 넷: GNUstep 헤더 + 검사용 Apple 선언(14B 의 머리 파일에 Metal
  프로토콜 · 서술자 · 열거를 더함, -fblocks)으로 `clang++-19 -fsyntax-only -fobjc-arc -Wall -Wextra -Wpedantic -Wshadow` —
  우리 코드의 오류 · 경고 0. Metal API 의 제약은 Apple 문서로 확인한 것만 검사에 넣었다 (copyBuffer 4 의 배수 · 인덱스 오프셋 =
  인덱스 크기의 배수).
- 독립 리뷰(서브 에이전트가 Apple 문서 JSON 으로 셀렉터 · 열거 · 가용 버전을 대조): 이름 · 시그니처 오류 없음. 고친 것 —
  패스 밖에서 연 디버그 그룹을 패스 안에서 닫으면 짝이 어긋남, 빠진 색 첨부가 번호를 당김 · 파이프라인 형식과 패스 첨부가
  다른 draw, 묶지 않은 정점 버퍼, 2D 복사의 bytesPerImage(0 이어야), 깊이 텍스처 복사, 빈 제출의 명령 버퍼가 nil 이면 펜스만
  오름, 블리트 인코더 안의 쓰기-쓰기 · 읽기-쓰기, 정수 형식 블렌딩, 버퍼 밖 오프셋의 크기 계산, METAL_DEVICE_WRAPPER_TYPE.
- Linux clang 19 (-Werror, MSL 켬) · gcc 13 Debug: ctest 51/51. MinGW 경고 0 (커밋마다).

**남은 일**

- CI 의 macOS 잡 첫 실행 (빌드 · platform_cocoa · render_tests_metal — 실행기의 GPU 가 Metal 3 가 아니면 건너뛴다, dxc 가 없으면
  그리기 케이스 없음) → 로그를 받아 고친다. Mac 이 있으면 MANUAL-QA 14B · 14C. 통과하면 Phase 14 ✅.
- [계획] Metal 타임스탬프 · 깊이 · metallib · Argument Buffer · --rhi-capture, Slang 재평가 스파이크(14.0).

---

## 2026-10-19 — Phase 14B: macOS Cocoa 창 — AppKit (Objective-C++ · ARC), 가상 키 코드 표, NSTextInputClient (미검증)

**무엇을**

- platform/macos: `CocoaWindow.mm` — NSApplication(Regular · 앱 메뉴 ⌘Q = 닫기 요청), NSWindow + flipped 내용 뷰
  (layer = CAMetalLayer → NativeWindowHandle{Cocoa}), 위임으로 닫기 요청 · 크기 · 배율 · 최소화 · 포커스, 키(keyCode →
  `MacKeyMap`, 반복 = isARepeat, flagsChanged 의 장치별 비트로 왼 · 오른 수정자, Caps Lock 누름 + 뗌, ⌘ keyUp 직접 전달),
  글자(켜져 있을 때만 interpretKeyEvents → insertText, 조합 중 글자는 버림), 마우스(other 버튼 2 · 3 · 4, clickCount, 휠 =
  scrollingDelta, 정밀 ÷ 10), 캡처(CGAssociate + 델타), NSCursor, NSPasteboard, poll/wait = nextEventMatchingMask.
  `MacKeyMap` (kVK 표 — AppKit 없음, 모든 OS 컴파일), `MacPlatform.cpp` ("Cocoa"), `MacWindows.hpp`.
- CMake: APPLE 이면 OBJCXX · CocoaWindow.mm 만 -fobjc-arc · AppKit · QuartzCore · CoreGraphics, SBX_HAS_COCOA. 배포 목표 13.0.
  stub 창은 이제 "X11 · Wayland 를 모두 끈 Linux" 뿐.
- client: macOS 한글 UI 글꼴 (Apple SD 산돌고딕 Neo → 나눔고딕 → AppleGothic). client_version 정규식에 Cocoa.
- 시험: unit_platform Mac 키 표 (모든 OS), 스위트 `cocoa` (test_cocoa_window.mm, macOS 만) · CTest `platform_cocoa`.
- 문서: ADR-0036, 07(상태 · 1 · 2 · 6.3 · 9장), 13, 15(1 · 4 · 9장), 16(14B ◐ · 14C), 17, MANUAL-QA 14B, README.

**왜**

- Phase 14 의 두 번째 단계. Metal 백엔드(14C)가 받을 CAMetalLayer 를 창이 만든다.
- 가상 키 코드는 물리 위치 — 세 OS 가 같은 Key 를 낸다. 엔진이 이벤트 루프를 쥐어 다른 OS 와 같은 poll/wait 계약.

**검증**

- macOS 가 없어 **빌드 · 실행하지 못했다**. 대신: GNUstep 헤더(libgnustep-gui-dev) + 없는 Apple API 를 적은 검사용 머리 파일로
  `clang++-19 -fsyntax-only -fobjc-arc -fobjc-runtime=gnustep-2.0` — CocoaWindow.mm · test_cocoa_window.mm 오류 · 경고 0
  (문법 · C++ 형 · ARC 만 — Apple API 이름 · 시그니처는 확인 못 함).
- Linux clang 19 · gcc 13 Debug: ctest 51/51 (Mac 키 표 시험 151 단언). MinGW 경고 0 (커밋마다).
- 사고 하나: .clang-format 이 Objective-C 를 지원하지 않아 clang-format 이 .mm 에 빈 출력을 냈고 그것으로 파일을 덮어썼다 —
  대화 기록에서 되살렸다. 이제 서식 도구는 실패하면 건너뛴다 (클라우드 스크립트), 15-BUILD 9장에 적었다.

**남은 일**

- 첫 확인: push 후 CI 의 macOS 잡 (빌드 · platform_cocoa), Mac 이 있으면 MANUAL-QA 14B. 오류 로그를 받아 고친다.
- [계획] 조합 중 글자 UI, GCMouse 가속 없는 캡처, 대각선 크기 커서, 전체 화면.
- 다음: 14C — Metal 백엔드 (내장 MSL 실행 중 컴파일 · 번호 표 · MTLSharedEvent 타임라인).

---

## 2026-10-14 — Phase 14A: 셰이더 MSL 경로 — 벤더링한 SPIRV-Cross 호스트 도구, Metal 번호 규칙, MSL 소스 내장

**무엇을**

- external: SPIRV-Cross 1.4.304.1 (Debian orig 묶음, 서명된 .dsc 의 SHA256 7c9ffa18…, 수정 없음)의 코어 · GLSL · MSL 소스와
  라이선스만 → `sbx_spirv_cross` (경고 끔).
- tools/shader: `sbx_msl` (SPIR-V 한 단계 → .metal, MSL 3.0 · macOS · 인자 버퍼 없음). 번호는 정하지 않고 `--bind` 로 받는다
  — 셰이더가 쓰는 리소스가 번호를 받지 못했으면 실패.
- `sbx_shader_gen.py`: 프로그램의 바인딩을 (group, binding) 순서로 종류마다 Metal 번호 (버퍼 1.. · 텍스처 0.. · 샘플러 0..,
  push constant = buffer 0, 정점 버퍼 = 30 - slot, 한계 26 · 31 · 16) → `ReflectedBinding::metalIndex` · reflect.json, `--msl-tool`
  이면 sbx_msl 을 불러 `ShaderBytecode::msl` · `mslEntry` 로 내장. 자체 시험에 번호 · 한계.
- `render/rhi/ShaderTypes.hpp`: `kMetal*` 상수 · `metalVertexBufferIndex`, 필드 셋. 옵션 `SBX_SHADER_MSL` (macOS + 셰이더면 기본
  ON, 교차 빌드 불가), 정의 `SBX_HAS_MSL`. macOS 에서도 PATH 의 dxc 로 셰이더를 켠다.
- 시험: unit_render `test_shader_msl` (상수, 내장 셰이더 7 개의 번호, MSL 의 진입점 · 한정자 · "<이름> [[texture(n)]]" ·
  push constant buffer 0).
- 덤 (버그): `UploadRing` 이 비면 처음으로 돌아가던 것을 "끝에 자리가 없을 때만" 으로. GPU 가 프레임마다 다 끝내면(빈 링)
  위치가 늘 0 이라 render_tests_lavapipe 의 "링 감기" 검사가 부하(ctest -j8)에 따라 실패했다 (13B 부터 가끔 보였다).
  unit 시험 하나 추가.
- 문서: ADR-0035, 06(상태 · 5.3 · 6.1 · 6.3), 13, 15(3 · 4 · 5 · 9장), 16(Phase 14 를 14A · 14B 로), 17, external/README, README.

**왜**

- 개발 · 검증 환경에 macOS 가 없다 — Metal 을 돌릴 수 없으니 여기서 시험할 수 있는 셰이더 경로부터 (사용자 선택).
- 배포판 spirv-cross 는 판이 제각각(Ubuntu 24.04 = 2021 판)이고 Windows 에 없다 → 소스를 고정해 세 OS 가 같은 MSL 을 만든다.
- 번호를 생성기 한 곳에서 정하면 백엔드(리플렉션)와 셰이더(MSL)가 어긋날 수 없다.
- metallib 는 Xcode 전체가 필요하고 Linux 에서 시험할 수 없다 → MSL 소스를 내장해 Metal 이 실행 중에 컴파일 (14B).

**검증**

- Linux clang 19 Debug, `-D SBX_SHADER_MSL=ON` (셰이더 = Wine 의 dxc): sbx_msl 빌드 · 셰이더 7 개 × 2 단계 MSL 생성, ctest 51/51
  세 번 연속 (-j8), unit_render 31 케이스. 생성 MSL 을 눈으로: sprite VS `[[stage_in]]` + `push [[buffer(0)]]` + `[[vertex_id]]`,
  PS `atlas [[texture(0)]]` · `atlasSampler [[sampler(0)]]`, terrain `tiles [[texture(0)]]` · `palette [[texture(1)]]`.
  sbx_msl 에 샘플러 번호를 빼면 "Metal 번호를 받지 못한 리소스: atlasSampler(2:1)" 로 실패.
- MinGW (MSL 끔) 경고 0, gcc 13 Debug (MSL 켬) — 커밋마다.

**남은 일**

- 14B: Cocoa 창 · Metal 백엔드 (MSL 실행 중 컴파일 · 번호 표), 내장 MSL 을 Metal 로 컴파일하는 macOS 시험, 기준 이미지.
- [계획] metallib, 인자 버퍼, 14.0 Slang 스파이크 (14B 이후), CI 에서 MSL 생성 (Linux CI 에 dxc 고정이 먼저).

---

## 2026-10-13 — Phase 13C: Linux Wayland 창 — libdecor · xkbcommon · text-input-v3, 실행 중 창 시스템 선택, Linux CI

**무엇을**

- platform/linux: `WaylandWindow` (libwayland + libdecor 틀 — 서버 장식이 있으면 서버 것, 없으면 플러그인. configure 크기 ·
  최대화를 풀면 떠 있던 크기 · SUSPENDED = 최소화 · close → CloseRequested, 렌더러 전 wl_shm 어두운 버퍼), 키 = 같은 evdev 표,
  `WaylandInput` (xkbcommon 키맵 · 수정자 · 글자 · compose 데드 키 · repeat_info 로 클라이언트 자동 반복 · 버튼 코드 · 더블클릭),
  text-input-v3 입력기, pointer-constraints lock + relative-pointer 캡처, wl_data_device 클립보드, wl_cursor 테마, 정수 배율.
  확장 프로토콜 C 는 빌드 때 wayland-scanner 로 (`cmake/SbxWayland.cmake`). 옵션 `SBX_ENABLE_WAYLAND` (Linux 기본 ON).
- `WindowDesc.system` (Auto · X11 · Wayland) · `IWindow::backendName()` · `LinuxPlatform` 의 선택 (Auto = WAYLAND_DISPLAY →
  Wayland, 안 되면 X11 · 강제한 쪽은 대신하지 않음 · 한쪽만 든 빌드는 그쪽만).
- render/vulkan: Wayland 표면 (vkCreateWaylandSurfaceKHR), Linux 인스턴스 확장 = surface + 있는 것.
- client: `--platform auto|x11|wayland`, 로그 "창 <실제 백엔드>" (--headless 는 "Headless").
- 시험: unit_platform 에 xkb 키맵 이름으로 Wayland 입력(us · fr · us intl, 반복 시각, 수정자 키 반복 없음, 키맵 없음, 버튼,
  더블클릭), 강제 Wayland, 창 시스템 이름 · unit_client --platform. 스위트 `wayland` (실제 컴포지터 — 핸들 · 크기 · 제목 ·
  클립보드 · 커서 · 캡처 · 두 연결). CTest `platform_wayland` · `client_wayland_world_smoke` — `tools/wayland/run_headless.sh`
  (weston headless, 자기 XDG_RUNTIME_DIR), ASan 은 `tools/wayland/lsan.supp` (libdecor cairo 플러그인의 fontconfig · pango 캐시).
- CI: `.github/workflows/ci.yml` (문서에는 있었지만 커밋 기록에 없던 파일을 이번에 넣는다) — Linux 잡에 X11 · Wayland 개발 파일 · Xvfb · weston,
  push 트리거를 main → master (이 저장소의 브랜치).
- 문서: ADR-0034, 07(상태 · 1 · 2 · 6.2 · 9장), 06(상태 · 5.2), 13(CTest · CI 표), 15(1 · 4 · 7 · 8 · 9장), 16(13C ✅), 17,
  MANUAL-QA 13C, README.

**왜**

- 지금 데스크톱의 기본 세션은 Wayland 다. Xwayland 위의 X11 창은 배율이 흐리고 입력기가 XIM 을 거친다.
- GNOME 은 서버 장식이 없다 — libdecor 가 GNOME 에선 틀을 그리고 다른 서버에선 서버 틀을 쓴다 (SDL · GLFW 와 같은 선택).
- Wayland 키 코드 = evdev → 13B 의 표 그대로, 두 창 시스템이 같은 Key 를 낸다. 반복은 Wayland 규약상 클라이언트 몫이다.
- 한 바이너리가 X11 · Wayland 세션 모두에서 돌아야 한다 (배포판 패키지 하나).

**검증**

- Linux clang 19 Debug (-Werror) · gcc 13 Debug: ctest 51/51 (platform_wayland · client_wayland_world_smoke 추가).
  ASan · UBSan: platform_x11 · platform_wayland · unit_platform · client 창 스모크 둘 — 보고 없음 (억제 파일 적용 뒤).
  Wayland 만 · X11 만 · 둘 다 끈 구성: SandboxClient · SandboxTests 경고 0, --version "window Wayland" · "window X11",
  Wayland 만 든 빌드는 WAYLAND_DISPLAY 가 없어도 기본 소켓을 해 본다, X11 만 든 빌드의 --platform wayland = 오류.
- Xvfb 위 weston(x11 백엔드) + xdotool QA: libdecor cairo 틀(한글 제목 · 단추)에 월드 · 패널 (lavapipe FIFO 4장), 로그
  "Wayland 창 … · libdecor · 상대 이동 있음". 최대화 단추 → Resized 1300×804 → 복원 → 900×560, 모서리 끌기 → 820×496
  까지 매 단계 Resized, 닫기 단추 → CloseRequested → Shutdown. --no-render --log-input: 클릭 · F2 글자 a Z 9 ! · 키 반복
  (1 초에 약 25 번) · Ctrl+C → wl-paste "aZ9!xxx…" · wl-copy "붙여넣기" → Ctrl+V → Ctrl+C → wl-paste "붙여넣기" ·
  F3 캡처 중 MouseMove 위치 (500, 368) 그대로 Δ(15, -5) 셋 · 더블클릭 ×2 · 휠 (0, -1) · 가로 (-1, 0) · Ctrl+Q.
- 처음 잡은 것: 버퍼가 없는 표면은 지도에 오르지 않아 --no-render 창이 보이지도 입력을 받지도 않았다 (wl_shm 버퍼),
  libdecor 제목 줄 · 단추 클릭이 우리 wl_pointer 로도 와 게임 클릭으로 샜다 (표면 비교), 최대화를 풀 때 configure 에
  크기가 없어 최대화 크기에 남았다 (떠 있던 크기 기억), weston x11 백엔드에서 잠금이 늦게 켜져 캡처 중 절대 위치가
  움직였다 (캡처 중 위치 고정), 입력이 없는 창의 set_selection 은 weston 이 거절한다 (규약 — 시험을 그에 맞춤).
- MinGW (-D SBX_ENABLE_VULKAN=ON) 경고 0 (커밋마다).

**남은 일**

- 사용자 Linux PC: MANUAL-QA Phase 13C (GNOME · KDE · 한글 입력기 text-input-v3 · 배율 2 · 실제 GPU). CI 첫 실행 확인.
- [계획] 분수 배율 (wp-fractional-scale), 조합 중 글자 UI, wp-cursor-shape, 전체 화면, 닫은 뒤 클립보드, DnD, Linux CI dxc 고정.
- 다음: Phase 14 — macOS (Cocoa · Metal).

---

## 2026-10-13 — Phase 13B: Linux X11 창 — Xlib · evdev 키 표 · XIM · XInput2 Raw · 클립보드, Xlib 표면으로 Linux 클라이언트

**무엇을**

- platform/linux: `X11Window` (Xlib — WM_DELETE_WINDOW · ConfigureNotify 크기 · Unmap/_NET_WM_STATE_HIDDEN 최소화 · 포커스(키보드
  잡기 때문의 가짜 포커스는 뺀다) · Xft.dpi 배율 · _NET_WM_NAME 제목 · cursorfont 커서 · 빈 커서), 키 = keycode(evdev + 8) →
  `X11KeyMap` (순수 표, 모든 OS 에서 컴파일 · 시험), XKB detectable auto-repeat (없으면 같은 시각 Release + Press 쌍), XIM + XIC 텍스트
  입력 (Xutf8LookupString, 끄면 XUnsetICFocus + 조합 버림), 더블클릭 직접 판정, 휠 4 ~ 7 · X1/X2 8 · 9, 캡처 = XGrabPointer +
  XInput2 RawMotion (없으면 가운데로 되돌리기), CLIPBOARD UTF8_STRING (SelectionRequest 응답 · XConvertSelection 읽기),
  poll 기다림. `LinuxPlatform` (백엔드 이름 "X11", 잠자기). 옵션 `SBX_ENABLE_X11` (Linux 기본 ON — libx11-dev, libxi-dev 는 있으면).
- render/vulkan: Xlib 표면 — VulkanSwapChain.cpp 만 Xlib.h · vulkan_xlib.h 를 보고 vkCreateXlibSurfaceKHR 은 vkGetInstanceProcAddr 로,
  인스턴스 확장 VK_KHR_xlib_surface.
- client: Linux 한글 UI 글꼴 (Noto Sans CJK · 나눔고딕을 찾는다), --version "window X11".
- 시험: unit_platform X11 키 표 (모든 Key 왕복 · 한/영 · 한자), SandboxTests 스위트 `x11` (실제 X 서버 + XSendEvent 합성 이벤트 —
  닫기 · 키 · 반복 · 수정자 · 글자 켬/끔 · 버튼 · 더블클릭 · 휠 · X1 · 이동 · 크기 · 포커스 · 클립보드 · UTF-8 제목 · 커서 · 캡처),
  CTest `platform_x11` · `client_x11_world_smoke` (xvfb-run -noreset 이 있으면 가상 화면, 클라이언트는 lavapipe 로 월드를 그린다).
- 문서: ADR-0033, 07(상태 · 1 · 6.2 · 9장), 06(상태 · 5.2), 13, 15(1 · 3 · 4 · 7장), 16(13B ✅), 17, MANUAL-QA 13B, README.

**왜**

- Xlib 은 XIM · 글자 변환 · 클립보드가 있고 Vulkan 의 VK_KHR_xlib_surface 가 그대로 받는다 (XCB 만으로는 IME 가 없다).
- evdev keycode 는 물리 위치 그대로라 ADR-0017 의 Key 와 뜻이 같다 — Wayland(13C)도 같은 표를 쓴다.
- XInput2 Raw 가 Win32 Raw Input 과 같은 "가속 없는 상대 이동" 이다.
- 합성 이벤트는 같은 처리 함수를 지나므로 표 · 상태 기계를 실제 X 서버에서 자동 시험할 수 있다.

**검증**

- Linux clang 19 · gcc 13 Debug: ctest 49/49. ASan · UBSan 빌드: x11 · platform · client 스위트 56 케이스, 클라이언트 창(lavapipe)
  120 프레임 — 보고 없음.
- Xvfb + xdotool(XTEST — 실제 입력 경로): 월드 창(FIFO 3장, 제목 줄 "Vulkan (소프트웨어) 88 fps"), 한글 패널 글자, 휠 확대(줌 8.5 →
  22.4 px/칸) · 가운데 끌기 · D 키 이동 · 박스 선택("선택 eco.rabbit #275 …"), ImGui 글자 칸 입력 · xclip 붙여넣기("붙여넣기") ·
  Ctrl+C → xclip -o, G 격자 · F1, 창 크기 1200×760 · 500×300 · unmap/map · 1000×640 뒤 창을 채운다. --log-input: F3 캡처 중
  mousemove_relative 15,-5 → MouseMove Δ(15, -5) (XInput2 Raw), F2 글자 'a' 'Z' '9' '!' · Backspace 는 글자 아님, 더블클릭 ×2,
  휠 아래 · 왼쪽, Ctrl+Q.
- 처음 잡은 것: X.h 의 `CursorShape` 매크로가 우리 enum 을 가렸다 (#undef), Xvfb 가 마지막 클라이언트가 나갈 때 리셋해 다음 창이
  2 초 늦거나 연결이 거절됐다 (CTest 에 -noreset).
- MinGW (-D SBX_ENABLE_VULKAN=ON) 경고 0.

**남은 일**

- 사용자 Linux PC (실제 창 관리자 · 한글 입력기 · GPU): MANUAL-QA Phase 13B. Windows 는 다시 빌드 → ctest (바뀐 것은 X11 키 표뿐).
- [계획] XSETTINGS 로 실행 중 배율, 클립보드 INCR · 닫은 뒤 남기기, on-the-spot 조합 글자 그리기, Xcursor 테마, 전체 화면.
- 다음: 13C — Wayland (libdecor · xkbcommon · text-input-v3) + --platform + Linux CI.

---

## 2026-10-13 — Phase 13A: Vulkan 백엔드 — volk + 벤더링한 헤더, 타임라인 세마포어, lavapipe 로 D3D12 와 같은 기준 이미지

**무엇을**

- external: Vulkan-Headers 1.4.309 (C 헤더만) · volk 1.4.304 — Debian orig 묶음에서 (서명된 .dsc 의 SHA256), 수정 없음.
  `sbx_vulkan_headers` (VK_NO_PROTOTYPES, Windows 는 VK_USE_PLATFORM_WIN32_KHR) · `sbx_volk`. 옵션 `SBX_ENABLE_VULKAN` (Linux 기본 ON,
  Windows · macOS 기본 OFF — 계획의 SBX_ENABLE_VULKAN_ON_WINDOWS 를 대신한다).
- render/vulkan: VulkanDevice (인스턴스 1.3 · Validation · debug utils, 장치 고르기 — --rhi-warp = CPU 장치, 타임라인 큐, 리소스마다
  vkAllocateMemory, 업로드 링 · 지연 해제 · 타임스탬프 = D3D12 와 같은 프로토콜), VulkanPipeline (셰이더 · 샘플러 · 세트/파이프라인
  레이아웃 캐시 · 바인드 그룹 = 디스크립터 세트 · dynamic rendering 파이프라인), VulkanCommandList (프레임 슬롯마다 커맨드 풀,
  텍스처 전이 + 보수적인 전역 메모리 배리어, 음수 높이 뷰포트), VulkanSwapChain (Win32 표면, acquire · present binary 세마포어를
  큐가 맡는다, OUT_OF_DATE · VSync 바꿈 → 다시 만들기). DeviceCaps 정렬은 D3D12 값 이상.
- render/rhi/RenderDeviceFactory: createRenderDevice · defaultBackend · backendCompiled · parseBackend, SBX_HAS_D3D12 ·
  SBX_HAS_VULKAN. render/stub 을 지웠다.
- 셰이더: Linux 는 PATH 의 dxc (또는 SBX_DXC) 가 있으면 내장 셰이더를 켠다. sbx_shader_gen 이 내장 SPIR-V 에서 -fspv-reflect 의
  SPV_GOOGLE_* 확장 · 장식을 뺀다 (리플렉션은 원본으로 — self-test 추가).
- 시험: sbx_render_tests `--rhi auto|dx12|vulkan`, Vulkan 빌드면 Linux 에서도. CTest `render_tests_lavapipe`. SandboxTests: 백엔드
  팩토리 (이름 · 빌드에 든 것 · 없는 백엔드 = Unsupported), 클라이언트 --rhi. 고친 시험: 16 바이트 변수에서 256 바이트를 읽던 상수
  버퍼 업로드 (ASan 이 잡았다), 대소문자를 가리는 파일 시스템의 에셋 이름 (Green.png → green.png).
- client: `--rhi auto|dx12|vulkan`, --version 의 render 에 빌드에 든 다른 백엔드 ("D3D12 (+Vulkan)"), 상태 줄 · 디버그 패널의 검증
  경고 문구를 백엔드 이름으로, 소프트웨어 장치 표시 "(소프트웨어)".
- 문서: ADR-0032, 06(상태 · 2 · 3.2 · 5.2 · 12 · 13 · 14장), 07 6.2, 13, 15(1 · 3 · 4 · 5 · 7 · 9장), 16(Phase 13 = 13A · 13B · 13C,
  13A ✅), 17, external/README, MANUAL-QA 13A, README.

**왜**

- 창(13B)을 기다리면 백엔드 버그와 창 버그가 섞인다. 헤드리스 렌더 시험이 백엔드의 거의 전부를 덮고, 스왑체인은 이미 있는
  Win32 창으로 먼저 시험한다 (로드맵의 "Vulkan 을 Windows 에서 먼저").
- volk + 벤더링한 헤더: SDK · import 라이브러리 없이 재현 가능한 빌드, 로더가 없는 PC 에서도 D3D12 클라이언트가 뜬다.
- 타임라인 세마포어는 D3D12 펜스와 같은 모양이라 FrameContext · 업로드 링 · 지연 해제가 그대로다. binary 세마포어는 큐 안에
  숨겨 ISwapChain · ICommandQueue 를 바꾸지 않았다 (ADR-0032 결정 3).
- 정렬 · NDC Y · 기준 이미지를 D3D12 에 맞춰 "상위 코드 diff 0 줄" 을 기준 이미지로 증명한다 — 백엔드별 기준을 두지 않았다.

**검증**

- Linux clang 19 Debug (커밋마다 -Werror — 셰이더 없이 7A 케이스) · gcc 13 Debug: ctest 47/47. 셰이더(tools/wine/dxc.sh)를 켠
  빌드의 sbx_render_tests --rhi vulkan --warp: 커밋된 기준 이미지로 28 케이스 · 누수 0 · Validation 경고 0 · 오류 = 예상 8,
  --gbv (동기화 검증) 도 0. ASan · UBSan 빌드의 sbx_render_tests 0.
- MinGW Release (-D SBX_ENABLE_VULKAN=ON) 경고 0 (커밋마다) + Wine 11: sbx_render_tests --rhi vulkan (winevulkan → lavapipe) ·
  기본 dx12 (vkd3d) 모두 28 케이스, SandboxTests 348 케이스. 창 ecosystem_small --rhi vulkan: 스왑체인 FIFO 3장, 제목 줄
  "Vulkan (소프트웨어) 88 fps", 지형 · 스프라이트 · 패널, SetWindowPos 로 1200×800 · 0×0 · 1100×760 (다시 만들기 · 최소화) 뒤에도
  창을 채운다, Ctrl+Q.
- 처음 돌렸을 때 잡은 것: 스왑체인 확장을 표면 없는 인스턴스에서 켜던 것 (VUID-…-01387), SPIR-V 의 GOOGLE 확장 (08742), 복사 전용
  텍스처의 이미지 뷰 (04441), 디바이스 detach 순서 (시험 끝 SIGSEGV).

**남은 일**

- 사용자 PC (MSVC): `render/stub/StubRenderDevice.cpp` 지우기 → 다시 빌드 → ctest (render_tests_warp), `-DSBX_ENABLE_VULKAN=ON` 으로
  실제 GPU 의 --rhi vulkan (MANUAL-QA Phase 13A).
- [계획] VMA · 서브 할당, 디스크립터 프레임 링 · bindless, VkPipelineCache, 세밀한 버퍼 배리어, 전송 큐, 깊이 첨부.
- 다음: 13B — X11 창 · 입력 · Xlib 표면 → Linux 클라이언트. 13C — Wayland · Linux CI.

---

## 2026-10-12 — Phase 12D: 세이브 · 로드 · 리플레이 UI + 완료 기준 — 서버가 틱 사이에 하고, 월드를 바꾸면 generation (프로토콜 7). Phase 12 완료

**무엇을**

- core: `replay/ReplayPlayer` — 시작 틱 · 해시 확인 뒤 step() 마다 call 하나 (그 call 의 명령 + tick(), 해시 레코드 · 끝 해시
  비교 — 불일치는 처음 것을 기억하고 끝까지). playReplay 는 이것으로. 시나리오 `edit_session` (두 사람의 편집 명령 로그 600틱 —
  이동 · 값 · 컴포넌트 더하기/빼기 · 지형 · Rule · Prefab · Behavior 오버레이, 일시정지 편집 · 한 틱 · 속도, 일부러 거절 하나).
  `WorldSource`: openSave (이미 읽은 콘텐츠로 세이브 열기 — contentHash 가 다르면 거절) · readSaveSummary.
- network: 프로토콜 7 — WorldOp(65) · WorldOpResult(66) · WorldList(67) · WorldChanged(68, Bulk), Welcome · Snapshot 의
  generation, ServerStats 의 기록 · 재생 상태. ServerHost: Net 절반이 권한으로 거르고(목록 = 모두, 나머지 = admin 부터) Sim
  절반이 틱 사이에 저장 · 불러오기 · 기록 시작/끝 · 재생 (<savesRoot>/<이름>, 이름 = [A-Za-z0-9_-]{1,48}). 월드 바꾸기 =
  generation++ · ReplicationWriter::resetWorld(새 epoch) · WorldChanged · 오버레이 전체 · 그 배치의 명령 거절. 재생 중 편집은
  거절, Pause · Resume · Step · Speed 는 재생 제어, 끝나면 모두에게 결과 · 일시정지. 멈출 때 기록 중인 리플레이를 쓴다.
  ClientSession: requestWorldOp · 결과 · 목록 · generation (새 generation 스냅숏은 WorldChanged 까지 쥐고, 옛 것은 버리고,
  Welcome 보다 먼저 온 WorldChanged 로 시작). SandboxServer `--saves`, LocalServerDesc::savesRoot.
- editor: IEditorHost::worldGeneration — 바뀌면 되돌리기 · 다시 하기 · 기다리던 편집 · EditPreview 를 비운다.
- client: NetworkSession — worldOps · worldOp (접속하면 목록, 받아들여진 결과마다 다시), 재생 중 Space · . · = / - 는 재생 제어,
  상태 줄에 기록 · 재생. `ui/WorldPanel` ("월드"), Ctrl+S (`editor.save`) = 그 이름으로 저장, SandboxClient `--saves`.
- 테스트 (Phase 12 완료 기준): network test_world_ops (메시지 · 저장 · 불러오기 · 같은 배치 거절 · 늦게 들어옴 · 콘텐츠 다름 ·
  기록 → 재생 · 재생 제어 · 멈출 때 쓰기 · 스냅숏 쥐기 · 이른 WorldChanged), test_multi_client (5 역할 × 명령 12 종 + 월드 요청 5 종,
  두 editor 동시 편집 수렴), core edit_session (+ CTest det_edit_session · det_replay_edit_session), editor
  test_editor_world_change, client test_world_panel, 옵션 시험.
- 문서: ADR-0031, 10-EDITOR(상태 · 2 · 7 · 9 · 10장), 08(상태 · 4 · 5 · 12 · 13장, 프로토콜 7), 09 4.1, 01 4장, 13, 15, 16(12D ✅ ·
  Phase 12 완료), 17, MANUAL-QA 12D, README.

**왜**

- 클라이언트는 월드를 갖지 않는다 (ADR-0026) — 저장 · 불러오기는 서버의 일이다. 원격 클라이언트가 서버 파일을 고르는 것은
  "저장 폴더 안의 이름" 으로만 (경로 · .. 금지).
- 월드를 통째로 바꾸는 것은 epoch 재동기화(ADR-0025)와 같은 길에 얹고, 경계가 바뀔 수 있어 복제 월드를 다시 만든다. 채널 사이
  순서가 보장되지 않아 "옛 스냅숏이 새 월드에 붙는" 경우를 generation 으로 막는다 (ADR-0031 결정 3).
- 재생을 서버 월드로 하면 모두가 같은 재생을 보고, 끝난 자리에서 그대로 이어 편집한다. call 단위라 일시정지 편집까지 같다 (D3).
- 되돌리기 기록은 netId 로 대상을 가리킨다 — 다른 월드에서는 엉뚱한 개체를 바꾸므로 비운다.

**검증**

- Linux clang Debug (커밋마다) · gcc Debug: ctest 46/46 (골든 그대로 — det_edit_session · det_replay_edit_session 추가).
  TSan network · net · client · editor · content 129 케이스 경고 0.
- MinGW Release 빌드 경고 0 (커밋마다) + Wine 230 → 238 → 243 케이스. Wine 창 ecosystem_small --saves (sbx_sim_check 로 만든
  리플레이 · 세이브): 접힌 "월드 — 보통" 제목 줄, 펼친 패널의 목록([리플레이] · tick · 개체) · Ctrl+S → 목록에 quicksave · 결과
  줄. 처음 둔 펼친 패널은 인스펙터 · 편집 패널과 겹쳐 접어 두고 제목 줄에 상태를 보이게 바꿨다. Ctrl+S 가 처음엔 에디터 없는
  선택 경로에만 있어 듣지 않았다 — 월드 입력 공통 자리로 옮기고 앱 시험(Ctrl+S → 세이브 폴더)을 더했다.
- Wine · xdotool 의 클릭이 ImGui 단추에 닿지 않아 불러오기 · 재생 단추는 단위 시험(로컬 서버 · 패널 그리기)으로 확인했다.

**남은 일**

- 사용자 PC (MSVC): 다시 빌드(프로토콜 7 — 서버 · 클라이언트 둘 다) → ctest, MANUAL-QA Phase 12D.
- [계획] 세이브 지우기 · 이름 바꾸기 · 썸네일 · 자동 저장, 클라이언트로 내려받기 · 올리기, 재생 되감기 · 시크, 저장을 Worker 로.
- 다음: Phase 13 (Linux — X11 → Vulkan → Wayland).

---

## 2026-10-12 — Phase 12C: 역할 · 접속자 · 콘텐츠 편집 — 역할은 Net 절반의 접속자 표로, 콘텐츠는 EditContent → 월드 오버레이 (프로토콜 6)

**무엇을**

- core: `content/ContentOverlay` (종류 · id → JSON, 지문). 로더가 읽은 파일 텍스트를 DB 에 남기고(ContentSources)
  `ContentLoader::applyOverlay` 가 팩 원본 + 오버레이로 다시 만든다 (팩 항목을 바꾸면 그 자리를 건너뛰고 오버레이 쪽을 읽는다,
  Rule 은 원래 정의 순서). 항목마다 raw JSON · overlay 표시, findRule. 명령 `EditContent` (CommandJson "content").
  SimulationWorld = 팩 DB + 오버레이 DB, content() 는 지금 것, contentRevision · setContentOverlay · 행동 상태를 상태 id 로 옮기기.
  WorldHash 끝에 오버레이 지문 (비면 없음), 세이브 overlay/<종류>/<id>.json · 로드(실패면 경고 + 팩 콘텐츠).
- network: 프로토콜 6 — 명령 태그 8, ContentOverlay(42) · PlayerList(61) · SetRole(63) · SetRoleResult(64), Auth.ownerKey.
  ServerHost: 접속자 표 알림 · 역할 바꾸기(net::roleCanAssign) · 토큰 표에 역할 · 주인 열쇠, Sim 절반이 오버레이 차이 · 들어온
  클라이언트 전체를 보낸다. ClientSession: players · role · requestRole · overlay. CommandValidator: EditContent = ContentEdit.
  SandboxServer `--owner-key`.
- editor: EditPermissions (IEditorHost::permissions) — 막힌 툴 숨김 · 선택 툴로, Delete · Inspector · 되돌리기 막기.
  `Editor::editContent` (되돌리기 한 칸 — 이전 오버레이 값). `ui/ContentPanel` ("콘텐츠" 창 — 목록 · JSON · 검사 · 적용 · 팩 값으로 ·
  새 항목 · 요약), 편집 패널의 "콘텐츠 창" 단추 · 막힌 툴 숨김, 인스펙터 "보기만".
- client: NetworkSession — 오버레이를 팩 콘텐츠에 얹어 content(), permissions, players · requestRole, `--owner-key`.
  `ui/PlayersPanel` ("접속자"), 시뮬레이션 패널의 실행 제어를 역할로 끈다.
- 테스트: content/core/persist test_content_overlay, network test_roles_overlay (+ test_messages · test_server_host), editor
  test_editor_roles (FakeEditorHost 에 perms · contentDb), client test_roles_content, 옵션 시험.
- 문서: ADR-0030, 10-EDITOR(상태 · 2 · 7 · 8 · 9 · 10장), 08(상태 · 4 · 5장, 프로토콜 6), 03 4장, 04 5장, 09 3 · 7장, 11 0 · 1.2장,
  13, 15, 16(12C ✅), 17, MANUAL-QA 12C, README.

**왜**

- 역할은 시뮬레이션 상태가 아니다 — 명령이 아니라 Net 절반의 메시지로 두면 Sim 스레드를 거치지 않고 판단 · 알린다. 표 전체를
  보내 접속자 패널이 그대로 쓴다 (ADR-0030 결정 1 · 2).
- 콘텐츠 DB 는 색인 · action 번호 · 감지 질의 · 교차 참조가 얽혀 있다 — 부분 패치 대신 로더 한 길로 다시 만들어 팩과 같은 검증 ·
  같은 결과를 보장한다. 불변 DB 를 갈아 끼우면 System 코드는 그대로다 (결정 3).

**검증**

- Linux clang · gcc Debug: ctest 44/44 (골든 그대로). TSan network · net · client · editor · content 116 케이스 경고 0.
- MinGW Release 빌드 경고 0 + Wine 229 케이스. Wine 창: 원격 서버(--default-role player --owner-key) + 두 클라이언트 — 손님 창의
  접속자 표 · 선택 툴만 · 2 키 거절 문구 · 실행 제어 꺼짐. 로컬 "콘텐츠" 창(규칙 JSON · 요약). 처음 둔 접힌 콘텐츠 창이 목록
  패널 제목과 겹쳐 "편집" 패널의 단추로 여닫는 창으로 바꿨다 (열 때 앞으로). Wine · xdotool 의 클릭이 ImGui 단추에 닿지 않아
  창 안의 조작은 단위 시험(패널 그리기)과 기본값을 바꾼 임시 빌드의 화면으로 확인했다.

**남은 일**

- 사용자 PC (MSVC): 다시 빌드(프로토콜 6) → ctest, MANUAL-QA Phase 12C.
- [계획] 폼 · 노드 그래프 편집, 팩 항목 끄기 · 오버레이를 팩으로 내보내기, 태그 · 머티리얼 편집, 강퇴 · 차단, 소유 개체.
- 다음: 12D 세이브 · 로드 · 리플레이 UI + 완료 기준 (edit_session D3 · 두 클라이언트 동시 편집 · 역할 × 명령 매트릭스).

---

## 2026-10-12 — Phase 12B: 인스펙터 · 목록 · 되돌리기 — 서버 전용 값은 선택 상세로 (프로토콜 5), 받아들여진 편집 한 번 = 한 칸

**무엇을**

- network: 프로토콜 5 — InspectEntry.components[] {stableId, json ≤ 4 KB} × ≤ 16. buildInspect 가 복제되지 않는 EditorVisible
  컴포넌트(core.movement · life.age · ai.sensor …)의 리플렉션 JSON 을 담는다.
- editor: `Undo.{hpp,cpp}` (UndoEntry · IdRemap · paintInverse · recreateCommand · withoutEntityRefs). Editor 에 기록(편집 한 번 =
  한 칸, 결과가 다 오면 받아들여진 명령만) · undo · redo (기다리는 동안 막기, 거절이면 칸 빼기) · setField · addComponent ·
  removeComponent · 카메라 맞추기 요청. 툴이 보내는 명령마다 역명령 (이동 -delta, 배치 → 새 netId 지우기, 지우기 → 다시 만들기,
  지형 → 이전 머티리얼). `ui/InspectorPanel` ("인스펙터" — 리플렉션 필드 위젯, 이름 순, "(서버)", 더하기 · 빼기 / "목록"),
  편집 패널에 되돌리기 · 다시 단추. IEditorHost 에 catalog · components · listEntities · positionOf.
- client: NetworkSession 이 위 넷을 구현 (복제 월드 + 선택 상세). Application: Ctrl+Z · Ctrl+Y · F(editor.focus), 두 패널.
- 테스트: editor test_undo (FakeEditorHost.hpp 로 가짜 host 공유), network (선택 상세 컴포넌트), client (로컬 서버에서 고치기 →
  되돌리기 · 지운 개체 되살리기 · 앱 Ctrl+Z).
- 문서: ADR-0029, 10-EDITOR(상태 · 2 · 4 · 6.2 · 9 · 10장), 08(상태 · 5장, 프로토콜 5), 13, 15, 16(12B ✅), 17, MANUAL-QA 12B, README.

**왜**

- 복제 월드에는 복제 컴포넌트뿐이라 사용자가 고칠 값 대부분(maxSpeed · 감지 반경 · 수명)이 안 보였다. 전부 복제하면 모든 개체의
  대역폭이 늘어난다 — 고른 개체만 오가는 선택 상세 길에 얹었다 (ADR-0029).
- 되돌리기는 10-EDITOR 6.2 그대로 — 서버가 받아들인 것만, 역명령도 보통 명령. 지운 개체는 새 netId 로 돌아오므로 기록을 잇는 표가
  필요했다.

**검증**

- Linux clang · gcc Debug: ctest 44/44. TSan client · editor · network 88 케이스 경고 0.
- MinGW Release 빌드 경고 0 + Wine: 187 케이스. Wine 창: 박스 선택 → 인스펙터(복제 · 서버 컴포넌트) · 목록, 배치 두 번 → Ctrl+Z
  (서버 수락 4 · 거절 0). 컴포넌트가 stableId 순이라 뒤섞여 보여 이름 순으로, 목록 패널을 네트워크 패널과 겹치지 않는 자리로 옮겼다.

**남은 일**

- 사용자 PC (MSVC): 다시 빌드 → ctest, MANUAL-QA Phase 12B.
- [계획] 덮어쓰기 경고 · 잠금, 되살린 개체의 saveId · 관계, enum 이름 · 태그 칩 · EntityRef 고르기 · "뷰에서 선택", batchId.
- 다음: 12C 역할 · Players · 콘텐츠 편집, 12D 세이브 · 리플레이 UI · 완료 기준 시험.

---

## 2026-10-09 — Phase 12A: 에디터 툴 — SandboxEditor · IEditorHost · 선택 · 이동 · 배치 · 지형 · 지우기 · EditPreview

**무엇을**

- editor/ = SandboxEditor (새 라이브러리, Core + Render + imgui, Network 금지): `EditorHost.hpp` (ICommandSink · IEditorHost),
  `Editor` (툴 다섯 · 설정 · EditPreview · 결과 처리 · 덧그림 · 상태 줄), `ui/EditorPanel` ("편집" 패널 — 툴 · Prefab 목록 ·
  거르기 · 끌기 간격 · 머티리얼 · 브러시 반지름 · 모양 · 격자 맞춤 · 명령 수 · 거절 사유). 루트 CMake 가 늘 만든다.
- client: NetworkSession 이 IEditorHost — submit(=명령 보내기) · 결과를 에디터 몫으로 · 콘텐츠 · 복제 지형 · 스냅숏 고르기 ·
  setSelection · setPreview(그릴 때 스냅숏 위치에 더한다) · 연결이 바뀌면 기다리던 결과를 거절로. IWorldSession::editorHost.
  Application: 세션이 host 를 주면 왼쪽 · 오른쪽 · Delete · Esc · 숫자 키(editor.tool.* = Digit1 ~ 5)를 에디터로, 덧그림 ·
  편집 패널 · 제목 줄 "툴 …". host 가 없으면(가짜 세션) 8B 선택 그대로.
- 테스트: editor 스위트 (test_editor — 가짜 host), client (test_editor_session — 로컬 서버까지, 앱 숫자 키 · 클릭). CTest unit_editor.
- 문서: ADR-0028, 10-EDITOR(상태 · 2 · 3 · 6.1 · 9 · 10장), 06 10장, 13, 15(타깃 · 실행), 16(Phase 12 를 12A ~ 12D 로, 12A ✅), 17,
  MANUAL-QA 12A, README.

**왜**

- Phase 12 는 1차 목표선이지만 일곱 묶음이라 넷으로 나눈다 (ADR-0028). 12A 로 "놓고 · 옮기고 · 칠하고 · 지운다" 가 서버 권한
  그대로(싱글플레이도) 돈다 — Inspector · Undo · 역할 · 콘텐츠 편집은 그 위에.
- 10-EDITOR E2: 에디터는 Network 를 모른다 — 복제 월드 · 선택 · 명령 결과를 가진 NetworkSession 이 host.
- 원안 단축키 Q W E B X 는 카메라 W A S D 와 겹친다 → 숫자 키.

**검증**

- Linux clang · gcc Debug: ctest 44/44 (unit_editor 7 케이스, client 28 케이스). TSan client · editor 35 케이스 경고 0.
- MinGW Release 빌드 경고 0 + Wine: network · net · core · foundation · client · editor 179 케이스.
- Wine 창 (ecosystem_small, 일시정지): 3 배치 클릭 · 4 지형 끌기(바위 띠 · 브러시 원) · 2 이동(끄는 동안 preview 자리 = 놓은 뒤 서버
  자리, 깜빡임 없음), 서버 "수락한 명령 12 · 거절 0". 편집 패널이 오른쪽 아래에서 잘려 크기를 고정했다.

**남은 일**

- 사용자 PC (MSVC): 다시 빌드 → ctest, MANUAL-QA Phase 12A (원격 편집 · player 역할 거절).
- 12B Inspector · Hierarchy · Undo/Redo, 12C 역할 · Players · 콘텐츠 편집, 12D 세이브 · 리플레이 UI · 완료 기준 시험.
- [계획] 배치 미리보기 그림, 툴 커서 모양, 패널을 SandboxEditor 로 옮기고 도킹 레이아웃.

---

## 2026-10-08 — 측정: 사용자 PC (MSVC Release) sbx_bench --only net.

**무엇을** 사용자가 보낸 결과를 14-PERFORMANCE 7.11 · 16-ROADMAP Phase 11 에 기록. 바이트 · 관심 개체 · late_join 스냅숏 수가
컨테이너(clang)와 정확히 같고, 만들기 시간은 클라 16 · 화면 13.5 ms (컨테이너 37 ms), 훑기 약 2 ms.

**남은 일** 14 1.4 의 3 ms 목표는 여전히 [계획 15]. MANUAL-QA 11 의 나머지 (확대 · 다시 접속).

---

## 2026-10-08 — 문서: sbx_bench 는 SBX_BUILD_BENCH=ON 으로 구성해야 생긴다

**무엇을** MANUAL-QA Phase 11 · 15-BUILD 에 sbx_bench 를 켜는 방법(CLion 프로필 CMake options 에 `-DSBX_BUILD_BENCH=ON`)을
적었다. 15-BUILD 4장의 sbx_bench 링크 목록을 실제대로 (Core Network Render).

**왜** 사용자 보고 "sbx_bench 빌드가 안 된다" — cmake-build-release 의 캐시가 `SBX_BUILD_BENCH=OFF`(기본값)라 타깃이 없었다.
MANUAL-QA 11 이 켜는 단계 없이 실행 명령만 적었다.

**검증** MinGW Release 에서 SBX_BUILD_BENCH=ON 으로 sbx_bench 빌드 경고 0, Wine 에서 `sbx_bench --quick` 끝까지 (net.* 포함).
MSVC 로는 아직 빌드한 적 없다 — 사용자 PC 에서 처음.

---

## 2026-10-08 — Phase 11: 관심 영역 — Subscribe 청크 사각형 · 지연 해제 · 예산 우선순위 · 관심 지형 · 세션 토큰 다시 접속

**무엇을**

- network: 프로토콜 4 — `Subscribe` (청크 사각형 또는 all). `ReplicationWriter`: 스냅숏마다 위치 → 청크를 한 번 훑고,
  클라이언트마다 관심 = 구독 청크 비트맵 ∪ 늘 보낼 것(`setAlwaysRelevant` — Inspect 로 선택한 개체 · 위치 없는 개체).
  빠진 청크는 30 스냅숏 지연 해제, 관심 밖 = despawn · 들어오면 spawn. 예산이 있으면 늘 보낼 것 → spawn → update, 같은
  단계는 중심 거리 − 미룬 틱 × 0.5 칸 (round-robin 삭제). 지형은 관심 청크만 · 가까운 것부터 · 클라이언트가 들고 있다.
  ServerHost: Subscribe → setInterest, Inspect 집합 → setAlwaysRelevant. 세션 토큰 표 (60 초, ClientQuit 면 지움, 살아 있는
  연결의 토큰이면 옛 연결 Kicked). ClientSession::subscribe · desc.token. LoopbackTransport::severAll (시험).
- client: `IWorldSession::setView` (Application 이 카메라 visibleRect), `NetworkSession::interestFor` (+ 1 청크 · 경계로 자름 ·
  전체면 all, 초당 2 번). --connect 가 시간 초과로 끊기면 같은 토큰으로 2 초마다 다시 (60 초), 그동안 옛 복제본. 네트워크
  패널 "관심 영역" · "다시 접속".
- bench: `net.snapshot` · `net.late_join` (bench/NetBench.cpp, sbx_bench 가 SandboxNetwork 링크).
- 테스트: test_interest (새 파일), test_server_host (토큰), test_network_session (interestFor · 원격 다시 접속), test_messages.
- 문서: ADR-0027, 08(상태 · 4 · 5 · 6.1 · 6.3 · 8 · 12 · 13장, 프로토콜 4), 13, 14(1.4 · 2 · 6 · 7.11), 15, 16(Phase 11 ✅), 17,
  MANUAL-QA 11, README.

**왜**

- Phase 10 은 모든 엔티티를 모든 클라이언트에 보냈다 — 50k 면 클라이언트당 스냅숏 1 MB (14 MB/s). 256 KB/s 예산에서는
  화면 안 개체도 늦게 왔다 (14 7.9). 완료 기준: 바이트 ∝ 가시 엔티티, Late Join < 2 초.
- 처음 구현(거리 순 우선순위만)은 50k 화면 새 접속이 77 스냅숏(5.1 초) — 가까운 개체의 매 틱 갱신이 예산을 먹었다 →
  spawn 을 update 앞에 두어 5 스냅숏(0.33 초).
- 다시 접속: 16-ROADMAP 11.4. 무선 · 잠깐의 끊김에 월드를 잃지 않게.

**검증**

- Linux clang · gcc Debug: ctest 43/43. TSan network · net · client 73 케이스 경고 0.
- MinGW Release 빌드 경고 0 + Wine: network · net · core · foundation · client 170 케이스.
- Wine 창 (ecosystem_survival, 서버 스레드): Home(월드 전체) 2,316 개체 → 휠 확대(22.6 px/칸) 뒤 관심 "청크 -1..2 × -2..1",
  클라이언트 개체 692 · 받은 KB/s 425 → 145.
- 측정 (14 7.11, Release `sbx_bench --only net.`): 바이트 ≈ 관심 개체 × 19.6 B (월드 전체 978 KB · 화면 49 KB), 새 접속 화면
  0.33 초 · 월드 전체 6.07 초, 클라 16 화면 만들기 37 ms.

**남은 일**

- 사용자 PC (MSVC): 다시 빌드 → ctest, MANUAL-QA Phase 11 (확대 · 다시 접속 — resmon 으로 서버 일시 중단).
- [계획 15] 클라이언트 16 · 50k 스냅숏 만들기 < 3 ms (14 1.4) — 같은 개체 인코딩 바이트 재사용 · Net 스레드 인코딩.
  위치 양자화 · 필드 마스크 (예산 없이 화면 하나 600 ~ 720 KB/s). 소유 개체 alwaysRelevant · 역할 바꾸기 (Phase 12).
- 다음: Phase 12 — Multiplayer Editor.

---

## 2026-10-08 — Phase 10B: SandboxClient 가 서버의 복제본을 그린다 — LocalServerHost · NetworkSession · 보간 · Inspect · --direct-sim 삭제

**무엇을**

- core: `scenarios/WorldSource` (`openWorldSource` — 시나리오 이름 · 세이브 폴더 → 월드). SandboxServer --world 의 코드를 옮겨
  클라이언트 --world 와 같이 쓴다.
- network: 프로토콜 3 — `Inspect`(볼 netId ≤ 32) · `InspectResult`(행동 상태 · 감지 반경 · 남은 경로 · 목표 · 대상 netId, Snapshot
  채널). ServerHost: 클라이언트별 선택 상세 집합, 스냅숏 간격을 실제 시간으로 (×8 에서도 15 Hz). `LocalServerHost`
  (ServerHost + Loopback 둘, 역할 owner · 예산 없음, Threaded | Inline). `InterpolationClock` (서버 틱 추정 · renderTick,
  지연 0.1 초 · 앞으로만 · 일시정지 · 재개 · 다시 맞춤). ClientWorld: `sampleTransform` (선형 · 최단 회전 · 순간이동 · 같은 틱),
  직전 표본 틱 ≥ 직전 스냅숏 틱. ClientSession: `setInspect` · `inspect`.
- client: `NetworkSession` (IWorldSession — 로컬 · 원격 접속, 콘텐츠가 다르면 서버 팩을 읽어 다시, 첫 스냅숏까지 Connecting,
  거절 · 끊김이면 실패, 일시정지 · 한 틱 · 속도 = 서버 명령, 선택 netId + Inspect, 받은 KB/s · 적용 ms). SpriteExtraction 은
  ClientWorld + renderTick 에서 (render.sprite Opaque 캐시 netId 별, 지형은 바뀐 청크만). Application: Connecting 에서 update ·
  ready 대기 · failure 면 종료 코드 1. "네트워크" 패널. 옵션 `--world` · `--connect` · `--name` (--direct-sim · DirectSim 삭제).
- foundation: `console::utf8Arguments` — Windows 에서 명령줄을 UTF-16 에서 UTF-8 로 (Wine 원격 QA 에서 `--name 원격` 이 "??" 로
  보여 찾았다). SandboxClient · SandboxServer · sbx_net_probe · sbx_sim_check 에 적용, shell32 링크.
- 테스트: unit_network (Inspect 메시지 · 보간 시계 · 표본 · 선택 상세 · LocalServerHost ×8 15 Hz · 없는 월드), unit_client
  (test_network_session — test_direct_sim 대신), foundation (명령줄 UTF-8). CTest `client_local_world_headless` (tick 28 ·
  다시 맞춤 0) · `client_world_bad_name` (client_direct_sim_headless 대신).
- 문서: ADR-0026 (ADR-0021 Superseded, 0020 결정 5 입력 · 6 대체), 08(상태 · 4 · 5 · 6.3 · 6.4 · 9 · 12 · 13장, 프로토콜 3), 06 9장,
  01, 07 6.1, 13, 14 7.10, 15, 16(Phase 10 ✅), 17, MANUAL-QA 10B (8A ~ 8C 명령을 --world 로), README.

**왜**

- 16-ROADMAP 2장 · 10.5: "--direct-sim 은 Phase 10 완료 기준에서 삭제를 강제한다" — 싱글플레이도 명령 · 권한 · 복제를 같은 길로.
- 선택 상세(8B 의 감지 반경 · 경로 · 대상)는 서버 전용 컴포넌트라 복제되지 않는다 → 고른 개체만 Inspect 로.
- 10A 의 "Simulation 단계 2 번마다" 스냅숏은 ×8 에서 120 Hz 가 되어 대역폭 · 클라이언트 적용이 속도에 비례했다 → 실제 시간.

**검증**

- Linux clang Debug: ctest 43/43. 헤드리스 `--world ecosystem_small --frames 60` 이 두 번 모두 tick 28 (결정적).
- 네이티브 원격: Release SandboxServer ecosystem_survival · 10k + 헤드리스 SandboxClient --connect (15 Hz, 다시 맞춤 0).
- Wine (MinGW Release): SandboxClient --world ecosystem_small 창 (55 fps, 네트워크 패널, 패널 버튼 일시정지 = 서버 명령),
  SandboxServer + SandboxClient --connect --name 원격 (콘텐츠 다시 맞추기, 4.3k 개체, 한글 이름).
- 측정 (14 7.10): 10k Release 추출 1.9 ms · 스냅숏 적용 약 8 ms (15 Hz), Debug 적용 약 45 ms.

**남은 일**

- 사용자 PC (MSVC): 다시 빌드 → ctest, MANUAL-QA Phase 10B (8A ~ 8C 의 남은 항목도 이제 --world 로).
- [계획] 스냅숏 디코드 · 적용을 클라이언트 Net 스레드로 (10k 에서 66 ms 마다 튐), 메뉴 · 다시 접속 UI, 외삽, Phase 11 Interest ·
  재접속 토큰, Phase 12 인스펙터.

---

## 2026-10-08 — Phase 10A: 복제 — 변경 순번 · ReplicationWriter · ClientWorld · 프로토콜 2 · net_convergence

**무엇을**

- core: `SimulationWorld::changeStamp` — tick() 마다 `max(이전 + 1, 틱)` 로 오르는 변경 순번을 레지스트리 currentTick 으로 쓴다
  (일시정지 편집 단계도 다른 값). `core/serialization/BinaryCodec` (리플렉션 ↔ 바이트: LEB128 · zigzag · f32 비트 그대로 ·
  EntityRef 는 EntityRefCodec), `ComponentInfo::writeBinary/readBinary`.
- network: 프로토콜 2 (Welcome.replicated · Snapshot · SnapshotAck · TerrainChunk 길이 부호화, 스트림 메시지 16 MB).
  `ReplicationWriter` — 클라이언트별 스냅숏 기록 32 개, ack 된 기준 + inflight 합으로 spawn · update · despawn, 바이트 예산
  round-robin, 기준을 잃으면 epoch 으로 다시 맞추기, 바뀐 지형 청크 (스냅숏당 64). `ClientWorld` — 시뮬레이션 없는 복제 월드
  (Registry · WorldGrid · netId 표 · Opaque · transform 표본). ServerHost: 단계 2 번마다 스냅숏(일시정지 중에도), 클라이언트당
  예산, roster · ack 큐, replicationMs. ClientSession: Welcome 뒤 ClientWorld 를 만들고 적용 · ack, Welcome 보다 먼저 온 지형을
  모아 둔다.
- SandboxServer `--snapshot-kbps` (기본 256, 0 = 제한 없음), 끝 줄 `replication X ms`. sbx_net_probe 가 복제 개체 수를 보인다.
- 테스트: unit_network 에 복제 6 케이스, CTest `net_convergence` (서버 + 클라이언트, Loopback · 100 ms ± 20 · 5 % 손실 양방향 ·
  64 KB/s — 복제 컴포넌트 · Opaque · 지형이 바이트 단위로 같다). `unit_*` · `net_convergence` 는 케이스가 0 개면 실패.
- 문서: ADR-0025, 08(상태 · 4 · 5 · 6 · 7 · 9 · 12 · 13장), 02 8장, 03, 09 5장, 13, 14 7.9, 15, 16(Phase 10 → 10A ✅ · 10B),
  17, MANUAL-QA 10A, README.

**왜**

- 16-ROADMAP Phase 10 — LocalServerHost 와 --direct-sim 삭제(10B)는 클라이언트가 서버 월드를 받아 볼 수 있어야 시작할 수 있다.
  Phase 10 을 10A(복제 자체 · 수렴 시험)와 10B(SandboxClient 연결 · 보간)로 나눠 복제를 그리기 없이 바이트 비교로 먼저 확정한다.
- 틱 번호만으로는 일시정지 편집을 놓쳤고, 편집 순번을 기준에 섞으면 같은 틱에 움직인 엔티티를 모두 다시 보냈다 (29 개 대
  2 개) → 변경 순번 (ADR-0025).
- 사용자 PC 에서 다시 빌드하지 않은 ctest 가 unit_network 0 케이스로 "통과" 했다 → 0 케이스 실패 규칙.

**검증**

- Linux clang Debug · gcc Debug: ctest 42/42 (새: net_convergence — Loopback 249 개체, 나쁜 링크 330 개체 수렴). 결정론 골든
  그대로 (변경 순번은 해시와 무관).
- TSan: SandboxTests network · net 36 케이스, 경고 0.
- MinGW 전체 빌드 경고 0. Wine 11: SandboxTests network · net · core · foundation 132 케이스.
- Release, ecosystem_10k + probe (ENet 127.0.0.1): 스냅숏 만들기 제한 없음 5.4 ~ 5.7 ms · 256 KB/s 1.5 ms, 틱 7 ms 안팎 (14 7.9).

**남은 일**

- 사용자 PC (MSVC): **다시 빌드한 뒤** ctest (net_convergence 포함), MANUAL-QA Phase 10A.
- [계획 10B] NetworkSession · `SandboxClient --connect` · LocalServerHost, 그리기를 ClientWorld 에서, 보간(SnapshotBuffer),
  선택 상세(Inspect), --direct-sim 삭제, Network 패널. [계획] 양자화 · 필드 마스크 · Event 복제 · EntityRef 대기 목록 ·
  Opaque 갱신 · 클라이언트 간 바이트 재사용. [계획 11] Interest · 우선순위.

---

## 2026-10-08 — Phase 9: 네트워크 기초 — ENet · 핸드셰이크 · 명령 · ServerHost · SandboxServer --world · sbx_net_probe

**무엇을**

- `external/enet`: ENet v1.3.18 C 소스를 수정 없이 (Debian `enet_1.3.18+ds.orig.tar.xz`, SHA256 = 서명된 .dsc 값). `sbx_enet`
  정적 라이브러리 — 루트가 C 언어를 켠다, Linux 는 업스트림과 같은 configure 검사, Windows 는 ws2_32 · winmm.
- `network/` (SandboxNetwork, PUBLIC Core): Transport 계약(`INetworkTransport` — wait · drain · boundPort, ConnectionId 재사용 없음),
  LoopbackTransport(+ 허브, 스레드 사이) · SimulatedTransport(지연 · 지터 · 대역폭 · Snapshot 손실 · 옛것 버림 · 신뢰 채널 재전송
  지연, seed · 주입 시계) · EnetTransport(채널 3, disconnect_later, 15 초). BitStream(LSB 우선 · LEB128 · zigzag · 상한 · 엄격한
  UTF-8 · 오류 플래그). Messages(kProtocolVersion 1, Hello · Challenge · Auth · Welcome · Reject · Command · CommandResult ·
  ServerStats · Disconnect, 나머지 id 는 예약) · CommandCodec(명령 11 종, JSON 값은 텍스트).
- ServerHost: Net 절반(핸드셰이크 · 거절 6 가지 · 10 초 시간 초과 · ProtocolError 끊기 · CommandValidator) + Sim 절반(ScenarioRunner,
  executeTick = 다음 틱, 네트워크 명령의 결과만 돌려줌, 1 초마다 ServerStats), inbox · outbox · status 큐. Inline · Threaded.
  CommandValidator: 순번 → 속도 제한(초당 120) → 권한(10 7장 표 — 편집 Editor, 시뮬레이션 제어 Admin). ErrorCode::RateLimited.
- ClientSession: 핸드셰이크 · 명령 · 결과 · 통계 · 끊기 이유.
- SandboxServer `--world <시나리오|세이브 폴더> --port --bind --max-clients --default-role --threads --ticks N --exit`, Ctrl+C 로
  서버 종료 알림, 실제 포트 출력, SIGPIPE 무시. `sbx_net_probe`(tools/net_probe): 접속 · 명령 · 결과 · 통계, 콘텐츠가 다르면
  서버가 알려 준 팩을 읽어 다시 접속.
- 문서: ADR-0024, 08(상태 · 2 · 4 · 5 · 5.1 · 10 · 12 · 13장), 01 · 03 · 09 · 10 상태, 13, 15, 16(Phase 9 ✅), 17, MANUAL-QA 9,
  external/README, README.

**왜**

- 16-ROADMAP Phase 9 — 에디터(12)가 처음부터 명령을 서버로 보내는 구조로 태어나야 하고(2장), Phase 10 복제 · LocalServerHost 가
  이 위에 선다. --direct-sim 을 지우려면(10.5) 네트워크 경로가 먼저 있어야 한다.
- 검증을 Net 쪽에 두어 거절될 명령이 Simulation 스레드에 닿지 않게, Inline 모드로 핸드셰이크 · 시간 초과 · 속도 제한을 실제
  시간 없이 결정적으로 시험한다 (ADR-0024).

**검증**

- Linux clang Debug: ctest 41/41 (새: unit_network 28 케이스 · server_world_exit · server_world_bad_name · net_server_probe_smoke).
  `SandboxServer --world random_walk_1k --ticks 60 --exit` 의 해시가 헤드리스 `--scenario random_walk_1k --ticks 60` 과 같다.
- MinGW 전체 빌드 경고 0. Wine 11: SandboxTests network · server · tools · foundation 76 케이스 (ENet 이 winsock 위에서),
  SandboxServer.exe + sbx_net_probe.exe 두 프로세스 (콘텐츠 해시 다시 맞추기 · 명령 3 개 수락 · 나감 로그).
- 수동: 서버 + probe 로 MANUAL-QA 9 의 흐름 (Pause/Step/Resume/Speed/Create 수락, editor 의 Pause 거절 → 종료 코드 3, Ctrl+C →
  probe 에 "서버 종료", 서버 없음 → 10 초 뒤 접속 실패).

**남은 일**

- 사용자 PC (MSVC): ctest, MANUAL-QA Phase 9 (방화벽 · 다른 PC 접속).
- [계획 Phase 10] 복제(NetEntityId · Snapshot · Bulk · 보간), SandboxClient 의 네트워크 세션 · LocalServerHost, --direct-sim 삭제.
  [계획 11] Subscribe · Interest · 재접속 토큰. [계획 12] 역할 바꾸기 · Chat · ContentOverlay. 서버 --record-replay · --autosave.

---

## 2026-10-07 — Phase 8C: ImGui (1.92 docking) · 기본 패널 — Phase 8 완료

**무엇을**

- `external/imgui`: Dear ImGui v1.92.9b docking 을 수정 없이 벤더링 (crates.io dear-imgui-sys 0.18.0 의 cimgui 서브모듈 사본,
  crate SHA256 external/README 에). 정적 라이브러리 `sbx_imgui` (IMGUI_DISABLE_OBSOLETE_FUNCTIONS, 경고 끔).
- `render/imgui/ImGuiRenderer` + `shaders/imgui.hlsl`: 1.92 동적 텍스처 프로토콜(RendererHasTextures) — 만들기 · 바뀐 사각형
  갱신 · 지연 해제, ImTextureID = 칸 + 1, Alpha8 → 흰색 + 알파. 업로드 링 정점 · uint16 인덱스, 명령마다 scissor +
  drawIndexed(VtxOffset), ResetRenderState 는 platformIo 콜백. `Renderer::record` 에 UI 콜백 + 타임스탬프 kMarkUi →
  `GpuPassTimes.uiMs`.
- `apps/client/ui/ImGuiLayer`: PlatformEvent → ImGuiIO (수정자는 좌우 키 상태), WantCaptureMouse/Keyboard →
  `InputSystem::setCapture` (I1), 커서 모양 · 클립보드 · 글자 칸에서 IME 켜기/끄기, 키보드 내비게이션 끔, imgui.ini 안 씀.
  폰트: `--font` → 맑은 고딕 → 내장 벡터 폰트 (동적 아틀라스 — 쓴 글자만).
- `apps/client/ui/DebugPanels`: "시뮬레이션"(tick · TPS · 일시정지 · 한 틱 · 속도 · 격자 · 자세히 · 맞춤 · 선택 설명 · 해제),
  "통계"(fps 그래프 · CPU 구간 · GPU 패스 · Draw · UI · 디바이스 · ImGui 데모). 패널은 `PanelActions` 를 돌려주고
  Application 이 단축키와 같은 함수로 적용. F1 숨기기. `IFrameRenderer::info()` · `IWorldSession::info()` 가 수치를 준다.
- 옵션 `--font <파일>`, `--no-ui`. ADR-0023. 06 10 · 14장, 07 (I1), 13, 15, 16 (Phase 8 완료), 17, MANUAL-QA 8C.

**왜**

- 16-ROADMAP 8.4 — Phase 8 의 마지막 항목. 에디터(Phase 12)와 이후 디버깅이 화면 패널을 전제한다.
- 1.92 동적 텍스처: 한글 UI 에서 정적 아틀라스는 수 MB 를 굽는다. 요청 처리는 RHI 에 이미 있는 텍스처 생성 · 영역 복사뿐.
- 패널 → 액션: 동작이 키보드 단축키와 한 곳에서 정해지고, 단위 테스트가 그리지 않고 액션을 본다.

**검증**

- 단위 (SandboxTests, client 스위트): test_imgui_layer 5 케이스 — 키 · 커서 변환 전부, 이벤트 → io, 가로채기 · IME 켜기/끄기,
  Application + UI (I1: 패널 위 클릭이 선택을 만들지 않는다, F1), 패널 액션.
- GPU (sbx_render_tests, Wine + lavapipe): test_imgui 2 케이스 — 기준 이미지 imgui_basic (내장 비트맵 폰트, 허용 8 · 2%),
  창 밖은 지운 색 그대로, 두 번째 프레임에 텍스처를 다시 만들지 않음, 큰 폰트 → 갱신, 화면 밖 창 = Draw 0, 끝나면 텍스처 수 원래대로.
  render 28 케이스 통과, 끝 로그 살아 있는 리소스 0.
- 빌드 · ctest: Linux clang Debug · RelWithDebInfo, gcc Debug 37/37 (경고 0), MinGW 전체 빌드 경고 0. 헤드리스 클라이언트 tick 28 유지.
- Wine 창 QA: 한글 패널(Noto CJK 를 --font 로), 일시정지 버튼 클릭 → 멈춤.

**남은 일**

- 사용자 PC: `ctest -L render` (imgui_basic), MANUAL-QA 8C (맑은 고딕 · 패널 · F1 · 입력 가로채기 · 데모 창 한글 입력), UI GPU 시간.
- [계획] imgui.ini · 도킹 레이아웃 · 인스펙터는 Phase 12 에디터와 함께 (SandboxEditor 로 옮긴다).

---

## 2026-10-07 — Phase 8B 측정: 사용자 PC 의 실제 GPU

**무엇을**

- 사용자 PC (MSVC Release, `--direct-sim ecosystem_10k --vsync off`, 4.3 px/칸) 제목 줄 수치를 14-PERFORMANCE 7.8 · 16-ROADMAP 에 적었다:
  1,628 fps · 렌더 CPU 0.4 ms · 추출 0.1 ms · Draw 2 · GPU 0.05 ms (지형 0.04 · 스프라이트 0.01 · 격자 0.00 · 선 0.00) ·
  30.0/30 TPS · 틱 5.2 ms (개체 9,652). 그 전의 8A 빌드는 VSync 켬에서 144 fps (모니터 상한).

**왜**

- Wine + lavapipe 수치(지형 3 ~ 5 ms)는 소프트웨어 래스터라 실제 비용을 말하지 않는다 — 실제 GPU 로 확인했다.

**검증**

- 사용자 스크린숏의 제목 줄. Phase 8 완료 기준 "10k 스프라이트 60 FPS · Draw ≤ 16" 충족.

**남은 일**

- MANUAL-QA 8B 의 선택 · 격자 · --rhi-debug 항목, ctest -L render.

---

## 2026-10-07 — Phase 8B: 지형 · 격자 · 선택 · 디버그 선 · 패스별 GPU 시간

**무엇을**

- RHI: GPU 타임스탬프 — `ICommandList::writeTimestamp(i)` · `resolveTimestamps(n)`, `IRenderDevice::completedTimestamps()`
  (프레임 슬롯마다 32 칸, beginFrame 이 슬롯을 다시 쓰기 전에 옮긴다 — GPU 를 기다리지 않음). D3D12 쿼리 힙 + Readback 버퍼.
  `Format::R16Uint`.
- TerrainPass: 타일 머티리얼 번호 텍스처(R16 UINT) + 팔레트(RGBA8 1 행), 월드를 덮는 사각형 하나 · Draw 1개, revision 이
  바뀐 청크만 영역 업로드(프레임 4 MB), TerrainCache(순수 로직). 확대하면 타일마다 밝기 결, 없는 번호 = 마젠타.
- GridPass(타일 · 청크 선 · 월드 경계를 픽셀 셰이더로), LinePass(선마다 인스턴스, 화면 픽셀 두께) — SelectionPass · DebugPass.
  DebugDrawList(line · rect · box · circle · arrow · polyline). Renderer 순서: Clear → Terrain → Sprite → Grid → Selection →
  Debug, 각 뒤에 타임스탬프 → RendererStats.gpu (패스별 ms). 셰이더 terrain · grid · lines.
- 클라이언트: capture 가 지형 청크를 revision 이 바뀔 때만 복사(스냅숏끼리 공유) · 팔레트 = "terrain/<id>" 색, 선택한 개체
  (최대 32)의 프리팹 · 상태 · 에너지 · 체력 · 감지 반경 · 경로 · 목표 · 대상 · 속도. presentation/SelectionOverlay(고르기 ·
  외곽선 · 자세히 · 제목 줄). IWorldSession 에 선택 API. 조작: 왼쪽 클릭 · 끌기 박스 · Shift 더하기/빼기 · Esc · G 격자 · V 자세히,
  카메라 끌기는 가운데 버튼만. 일시정지 중 선택이 바뀌면 진행 없이 다시 capture. 배경 스프라이트는 지형이 대신한다.
- 제목 줄: "선택 eco.rabbit #… · flee · 에너지 … · 체력 … · 경로 …", "GPU … ms (지형 · 스프라이트 · 격자 · 선)".
- assets/ecosystem/materials.json: 흙 · 물 · core.* 지형 색.
- 문서: ADR-0022, 06(상태 · 8.1 · 8.3 · 8.4 · 8.5 · 8.6 · 9 · 14장), 11(지형 색), 13, 14(7.8), 15, 16(8.3 · 8.6 ✅), 17,
  MANUAL-QA 8B, README.

**왜**

- 8A 의 월드는 단색 사각형 위의 개체뿐이었다 — 호수 · 흙이 안 보이고, 무엇이 왜 움직이는지 볼 방법이 없었다.
- 타일 하나 = 텍셀 하나면 정점 메시 없이 청크 수와 무관하게 Draw 1개, 구현마다 같은 픽셀 (ADR-0022).
- 줌 범위(0.25 ~ 512 px/칸)에서 선이 보이려면 화면 픽셀 두께여야 한다.

**검증**

- Linux: clang Debug/RWD · gcc Debug — 경고 0, CTest 37/37. TSan client · render · foundation 2회 경고 0.
- Wine 11.19 + lavapipe: sbx_render_tests 26 케이스 통과 (terrain · overlay 기준 이미지를 확대해 검토, vkd3d 도 타임스탬프를
  준다), 누수 0. SandboxClient ecosystem_survival: 지형 · 격자 · 박스 선택 21개 · 감지 반경 · 속도 화살표 스크린숏.
- ecosystem_10k 헤드리스 RWD: 틱 13.9 ~ 14.3 ms (8B 전 14.4 — 지형 capture 비용이 보이지 않는다), emit 0.10 ms (14 7.8).

**남은 일**

- 사용자 PC: ctest -L render (terrain · overlay 를 WARP 로), MANUAL-QA 8B (실제 GPU 의 패스별 ms).
- `[계획]` 지형 타일 그림 · 경계 섞기 · 밉맵, 화면 글자 지표(8C ImGui), 스트리밍 월드의 지형 고리 텍스처.

---

## 2026-10-07 — Phase 8A 후속: --direct-sim 을 Simulation 스레드로 (Debug 3 ~ 6 fps)

**무엇을**

- 사용자 보고: `--direct-sim ecosystem_10k --vsync off` 가 3 ~ 6 fps (MSVC Debug), Release 로 바꾸니 올랐다.
- 원인: DirectSim 이 렌더 스레드에서 ScenarioRunner.step 을 부르고 밀리면 한 프레임에 4 틱까지 따라잡았다. Debug 의 틱
  (clang -O0 82.6 ms, MSVC Debug 는 더 느림)이 틱 간격 33 ms 보다 길어 늘 4 틱 → 프레임 ≈ 틱 × 4.
- DirectSim: 창 = **Threaded** (Simulation 스레드가 월드 소유, 30 TPS × 속도 시각표, 0.25 초 넘게 밀리면 버림, 일시정지 ·
  한 틱 · 속도는 mutex + condition_variable), 헤드리스 · 테스트 = **Inline** (그대로). 시뮬레이션 Worker 를 DirectSim 이 소유
  (`--threads n`, 기본 코어 수 - 2 를 1 ~ 4, 헤드리스 0).
- SpriteExtraction: `capture`(Simulation 스레드, 틱마다 → 불변 WorldSnapshot — 직전 · 지금 위치, 크기, 회전, 스프라이트, 색,
  레이어, 배경) + `emit`(Main 스레드, 프레임마다 보간). 스냅숏은 shared_ptr<const> 로 내놓고 이전 버퍼를 다시 쓴다.
- 제목 줄: 시뮬레이션 "29.8/30 TPS · 틱 12.3 ms", Application "144 fps · 월드 · 추출 · 렌더 ms" (0.5 초 평균).
  끝날 때 프레임 · 틱 평균을 출력.
- 문서: ADR-0021 (ADR-0020 결정 5 · 6 대체), 01(상태), 06 9장, 13, 14 7.7, 15, 16, 17, MANUAL-QA 8A(fps 는 Release 로).

**왜**

- 느린 틱이 화면 · 카메라까지 막았다. 01 5장의 스레드 모델(Simulation 스레드, T1 · T2)대로 나누면 틱 비용과 무관하게 그린다.
- 헤드리스는 Inline 으로 남겨 CTest client_direct_sim_headless 의 틱 수(28)가 시간과 무관하게 고정된다.

**검증**

- Wine 11.19 + lavapipe(소프트웨어, 2코어), ecosystem_10k --vsync off 40 초: MinGW Debug **4 → 52 fps**(평균 69.8, 시뮬레이션
  9.3/30 TPS · 틱 105 ms 로 표시), Release 60 → 57 fps(평균 68.9, 29.8/30 TPS) — 2코어 소프트웨어 렌더라 Release 차이는 작다.
- 단위 테스트: Threaded(Worker 2) 진행 · 일시정지 · 한 틱 정확히 하나 · 같은 틱에서 Inline(Worker 0) 과 위치가 같다 (D5).
  TSan(linux-clang-tsan, clang 19) client · foundation 3회 경고 0. Linux clang · gcc Debug/RWD CTest, MinGW 경고 0.
- 헤드리스 끝 요약으로 틱 · 추출을 Debug/RWD 비교 (14-PERFORMANCE 7.7).

**남은 일**

- 사용자 PC: Release ecosystem_10k 의 fps · TPS · 렌더 ms, Debug 에서 카메라가 부드러운지 (MANUAL-QA 8A).
- `[계획]` Debug 의 틱 자체(MSVC 반복자 검사)는 그대로 느리다. Phase 10 에서 --direct-sim 이 LocalServerHost 로 바뀐다.

---

## 2026-10-07 — Phase 8A: 스프라이트 렌더러 · AssetManager · --direct-sim 관찰

**무엇을**

- Phase 8 을 셋으로 나눴다 (ADR-0020): 8A 에셋 · 스프라이트 · Renderer · --direct-sim → 8B 지형 · 디버그 패스 · 지표 → 8C ImGui.
- `render/renderer`: Camera2D(월드 y 위, 줌 = px/칸, 커서 기준 줌 · 끌기 · 맞춤), RenderWorld · SpriteDraw, 정렬 키
  [pass|layer|pipeline|material|depth], SpriteBatcher(컬링 → 안정 LSD 기수 정렬 → 아틀라스 · 상한별 묶음), Renderer
  (AssetManager.update → 배치 → 인스턴스를 업로드 링에 → Clear + WorldSpritePass, 묶음마다 draw(4, n)).
- `shaders/sprite.hlsl`: 정점 버퍼 없이 SV_VertexID 사각형 + 48 바이트 인스턴스 정점(위치 · 크기 · 회전 · 층 · uv · 색),
  카메라 push constant, Texture2DArray 아틀라스.
- `render/asset`: AssetManager(경로 정규화 id, JobSystem Worker 디코드, 요청 순 선반 패킹 + 1 텍셀 테두리, 프레임 예산 8 MB 의
  영역 업로드, 흰색 자리 · 마젠타 실패), ShelfPacker, MaterialLibrary(`assets/<팩>/materials.json`, 대체 색).
- `assets/ecosystem`: 풀 · 토끼 · 늑대 32² 자리 표시 그림(새로 그린 단순 도형)과 머티리얼 표.
- SandboxClient: ClientRenderer(ClearRenderer 를 바꿈 — 월드면 Renderer, 메뉴면 Clear + 7B 삼각형, AssetManager 소유),
  IWorldSession · DirectSim(`--direct-sim <시나리오>` — ScenarioRunner 30 TPS × ¼ ~ 8, 일시정지 · 한 틱, 따라잡기 4 틱),
  presentation/SpriteExtraction(render.sprite Opaque → 머티리얼 · 크기 · 레이어, saveId 캐시, 틱 사이 보간, depth = -y,
  월드 배경). Application: 세션이 있으면 InWorld 로, WASD · 휠 · 끌기 · Home · Space · . · = · -. 옵션 --seed · --content · --assets.
  SandboxClient 가 SandboxCore 를 링크한다 (01 의 계획대로).
- 테스트: sbx_render_tests 6 케이스(sprite · camera · order · batch_1k · assets · materials) + 기준 이미지 2장, SandboxTests
  render(카메라 · 키 · 배치 · 기수 = 기준 stable_sort · 패커 · id) · client(DirectSim · Extraction · 앱 InWorld · 옵션),
  CTest client_direct_sim_headless. 벤치 render.sprite_batch.
- 문서: 06(상태 · 7 · 8 · 9 · 14장), 11(material 의미), 13, 14(7.6), 15, 16(Phase 8 표), 17, MANUAL-QA 8A, README, ADR-0020.

**왜**

- Phase 8 의 "화면에 보인다" 를 지형 · UI 보다 먼저 스프라이트로 — 시뮬레이션(Phase 5)을 처음으로 눈으로 본다.
- 인스턴스 정점 버퍼 · 고정 아틀라스 · push constant 카메라는 프레임마다 바인드 그룹을 다시 쓰지 않는 가장 단순한 조합 (ADR-0020).

**검증**

- Linux: clang · gcc Debug/RelWithDebInfo, clang ASan — 경고 0, CTest 전부 통과 (37~41개). include 경계 0.
- MinGW + Wine 11.19 + lavapipe: sbx_render_tests 22 케이스 · 313 단언 통과, 누수 0. 7A · 7B 기준 이미지 7장은 그대로.
  sprite · batch_1k 는 확대해 검토. SandboxClient --direct-sim ecosystem_small 스크린숏(풀 · 토끼 · 늑대, 휠 줌 ×2.3 이 커서 기준),
  ecosystem_10k 12,877 스프라이트 · Draw 1 · 54 fps (소프트웨어 렌더 — 하드웨어 수치 아님).
- 벤치(RWD, 2코어 컨테이너): 50k 배치 4.85 ms(비교 정렬) → 2.19 ms(기수 정렬), 10k 0.44 ms. 14-PERFORMANCE 7.6.
- 고친 것: batch_1k 는 처음에 회전한 3.6 px 스프라이트 + 날카로운 텍스처라 구현마다 다를 수 있어 픽셀 정렬 · 무회전 · 완만한
  텍스처로 바꿨다. DirectSim 따라잡기에서 fmod 나머지가 다음 프레임에 틱을 하나 더 넣던 것을 밀린 시간 통째 버리기로.

**남은 일**

- 사용자 PC: ctest -L render (sprite · batch_1k 를 WARP 로), MANUAL-QA 8A (실제 GPU 에서 ecosystem_10k fps).
- `[계획]` 8B TerrainPass(호수 · 지형) · Grid · Selection · DebugDraw · 타임스탬프, 8C ImGui, 아틀라스 해제 · 밉 · 핫 리로드.

---

## 2026-10-07 — 규칙: 수정 작업은 커밋 · push 까지

**무엇을**

- AGENTS.md 5장을 "커밋 · Push 규칙" 으로 바꿨다: 파일을 고친 작업은 커밋과 push 까지 해야 완료. 순서(빌드 · 테스트 → 범위 확인 →
  경로 지정 add → 작업 단위별 커밋 → push → 해시 · 결과 보고), 무관한 변경 제외, 강제 push 금지, git 을 직접 못 쓰는 환경의
  bundle 전달 절차. 2장 절차에 11번 Commit & Push. `.gitignore` 에 `*.bundle`.

**왜**

- 사용자 요청. Phase 2~7B 가 초기 커밋 뒤로 한 번도 커밋되지 않은 채 쌓여 있었다 (2026-10-07 에 항목별 8 커밋으로 정리).

**검증**

- 문서 변경만. 원격 세션은 `.git` 에 쓸 수 없어(기기 브리지 제한) 이 커밋도 bundle 로 전달했다.

---

## 2026-10-07 — Phase 7B: 셰이더 빌드 · 파이프라인 · BindGroup · Triangle · Texture

**무엇을**

- 셰이더 빌드 (ADR-0019): `cmake/SbxShaders.cmake` — DXC 를 NuGet `Microsoft.Direct3D.DXC` 1.9.2609.5 (SHA256 고정)로 처음 구성 때
  `.cache/dxc/` 에 내려받는다 (Windows). `SBX_BUILD_SHADERS`(기본 Windows ON) · `SBX_DXC` · `sbx_add_shader()`. HLSL → DXIL + SPIR-V →
  `tools/shader/sbx_shader_gen.py`(자체 SPIR-V 리플렉션, Python 표준 라이브러리만) → `<Pascal>Shader.{hpp,cpp}`(내장 바이트코드 ·
  리플렉션 표 · cbuffer/push 구조체 + offsetof/sizeof static_assert) + `.reflect.json`. 생성기가 DXIL 서명(dxil.dll)을 검사한다.
- 셰이더: `shaders/basic_color.hlsl`(정점 색 · Frame tint · push 변환), `basic_texture.hlsl`(Texture2D + Sampler, 그룹 2),
  `common/Common.hlsli`. 바인딩 규칙 register(xN, spaceG) — G = 그룹, N = 그룹 안 고유 binding, push = b0 space7.
- RHI: `ShaderTypes`(단계 · 바인딩 종류 · ShaderReflection · ShaderBytecode), Sampler · BindGroupLayout · BindGroup · GraphicsPipeline Desc,
  `layoutFromReflection`, `RangeAllocator`, `PipelineValidation`(레이아웃 · 파이프라인 ↔ 리플렉션 · 바인드 그룹 검사 — 그래픽 API 전에),
  ICommandList 의 setPipeline · setBindGroup · pushConstants · setVertexBuffer · setIndexBuffer · draw · drawIndexed, DeviceStats 의
  livePipelines · descriptorsUsed.
- D3D12 (`Dx12Pipeline.cpp`): shader-visible CBV/SRV/UAV 65,536 · Sampler 2,048 힙, 바인드 그룹 = 연속 구간(지연 반납), 루트 시그니처를
  레이아웃 모양 + push 크기로 만들어 캐시([루트 상수] → 슬롯마다 리소스 표 + 샘플러 표), PSO(CCW 앞면 · 블렌드 4종 · 깊이 끔).
  Garbage 를 일반화(객체 + 해제 콜백). `Com<T>` 변환 이동 생성자.
- 테스트: `tests/render/test_rhi_draw.cpp` 8케이스 — triangle · coord_convention(래스터 사분면 == 업로드 사분면, 비트 단위) ·
  culling_ccw · push/상수 버퍼 · drawIndexed · texture(nearest == 사분면, linear) · 검증 오류 5종 · 수명. 기준 이미지 4장 추가.
  끝의 누수 검사에 파이프라인 객체 · 디스크립터. 실패해도 이미 만든 것을 해제하도록 ColorRig 를 정리.
  SandboxTests `render`: `test_pipeline_validation.cpp`(RangeAllocator 참조 모델 · 검사 · 생성 셰이더). CTest `shader_gen_selftest`.
- SandboxClient: 셰이더가 내장된 빌드는 Clear 위에 도는 삼각형(가로세로비 보정 · 뒷면 컬링 — 규약 확인용).
- 시험 도구: `tools/wine/dxc.sh`(Windows dxc.exe 를 Wine 으로 — 교차 빌드), `run.sh` 에 `WINE` · Mono/Gecko 끔.
- 문서: 06(상태 · 3.2 · 3.4 · 5.1 · 6장 · 8.6 · 14장), 13, 15(옵션 · 함정), 16(7.4~7.6 ✅), 17, MANUAL-QA Phase 7B, README, ADR-0019.

**왜**

- ADR-0007 의 "도구 버전 고정 · SPIR-V 리플렉션 · 오프라인 컴파일" 을 사용자 PC 와 클라우드 세션 양쪽에서 같은 바이트로 하려면
  NuGet 이 맞았다 (GitHub 릴리스는 세션에서 막힘). 리플렉션에 필요한 정보는 SPIR-V 장식에 다 있어 SPIRV-Cross 빌드를 미뤘다.
- 바인딩 오류를 D3D12 런타임 오류(또는 조용한 잘못된 바인딩)가 아니라 원인 문장으로 받으려고 검사를 백엔드 앞에 뒀다.

**검증**

- Linux (셰이더 OFF): clang-19 · gcc-13 Debug/RelWithDebInfo, clang ASan — 빌드 경고 0, CTest 전부 통과 (36~40개).
- MinGW 교차 빌드 + `tools/wine/dxc.sh`(Wine 9 의 dxc.exe)로 셰이더까지 빌드 → **Wine 11.19 (WineHQ devel, dpkg -x)** d3d12(vkd3d) +
  lavapipe: `sbx_render_tests --fl11` 16케이스 · 222 단언 통과, 끝 "버퍼 0 · 텍스처 0 · 파이프라인 객체 0 · 디스크립터 0 · 경고 0 ·
  오류 6 (예상 6)". 7A 기준 이미지 3장은 바이트 단위로 그대로, 새 4장은 확대해 눈으로 검토. SandboxTests render 16케이스 통과.
  SandboxClient 실제 창: 삼각형이 돌고 가로세로비가 맞다 (스크린숏 2장).
- Ubuntu 의 Wine 9.0(vkd3d 1.10)은 PSO 생성에서 "Failed to compile shader, vkd3d result -4" — DXIL 미지원이라 시험 환경을 올렸다.
- GCC 13 -Warray-bounds 오진(RangeAllocator::allocate 의 vector::erase) → 반복자 루프로 바꿔 없앴다.

**남은 일**

- 사용자 PC: 첫 구성의 DXC 내려받기 · `ctest -L render`(WARP + Debug Layer 에서 기준 이미지 4장 재확인) · MANUAL-QA Phase 7B.
- `[계획]` Compute 파이프라인 · dispatch, 깊이 버퍼, PSO 캐시 (Phase 8). D3D12MA (Phase 8).

---

## 2026-10-06 — Phase 7A 후속: 사용자 PC 의 Debug Layer 성능 경고

**무엇을**

- 사용자 PC (MSVC, WARP, Debug Layer 켬): `render_tests_warp` 8 케이스는 모두 통과했지만 끝 검사에서 실패 — Debug Layer 경고 5건
  "ClearRenderTargetView: The application did not pass any clear value to resource creation". 정확성 문제가 아니라 성능 안내다.
- `Dx12Device` 의 InfoQueue 저장 필터에 `D3D12_MESSAGE_ID_CLEARRENDERTARGETVIEW_MISMATCHINGCLEARVALUE` ·
  `CLEARDEPTHSTENCILVIEW_MISMATCHINGCLEARVALUE` 를 뺐다 (스왑체인 백버퍼는 최적 Clear 값을 가질 수 없어 매 프레임 났을 것).
- 사용 오류 테스트가 일부러 낸 `[error]` 로그 앞에 안내 MESSAGE.

**검증**

- 사용자 PC 관찰: FL 12_1 · Microsoft Basic Render Driver · Debug Layer 켬 — 기준 이미지 3장 · 수명 · 링 감기 모두 통과 (Debug Layer 메시지 외).
- Wine 재실행 통과 (Wine 에는 Debug Layer 가 없어 필터 자체는 사용자 PC 에서 다시 확인).

---

## 2026-10-06 — Phase 7A: RHI 골격 · D3D12 디바이스 · 스왑체인 Clear · 프레임 자원 · 기준 이미지 테스트

**무엇을**

- Phase 7 을 둘로 나눴다 (ADR-0018): 7A 디바이스·Clear·프레임 자원·기준 이미지 틀 → 7B 셰이더·파이프라인·Triangle·Texture.
- `SandboxRender` (Platform 만 의존, 항상 빌드):
  - `render/rhi`: `RhiTypes`(핸들·Format·MemoryType·Usage·ResourceState·Desc·Caps·DeviceStats), `RenderDevice`(IRenderDevice ·
    ICommandList · ICommandQueue · ISwapChain · createRenderDevice), `HandlePool`, `DeferredDestructionQueue`, `UploadRing`
  - `render/dx12`: `Dx12Device`(어댑터 선택 — WARP · 고성능 하드웨어 · 소프트웨어, FL 12_0 기본, committed 리소스, RTV 힙,
    업로드 링, 프레임 슬롯, 지연 해제, InfoQueue 경고·오류 집계, DRED, 디바이스 제거 원인), `Dx12CommandList`(배리어 · Clear ·
    MRT · 버퍼/텍스처 복사 + 배치 검증 · PIX 마커), `Dx12SwapChain`(FLIP_DISCARD · tearing · resize · 최소화 skip), `Com<T>`
  - `render/asset/Image`(RGBA8 · PNG 읽기/쓰기 · 비교 · 차이 그림), stb 벤더링(`external/stb`, f58f558)
  - `render/stub` — 백엔드가 없는 OS 의 `createRenderDevice` = Unsupported
- RHI 추가 (06 3.2 초안 대비): beginFrame/endFrame/frameIndex/waitIdle, map, allocateUpload, copyTextureToBuffer, destroy 오버로드,
  alive · textureDesc · stats, lastSubmittedValue, DeviceDesc.allowFeatureLevel11 (시험 전용)
- `sbx_render_tests` (Windows, `tests/render`): clear · 두 색 첨부 · upload_quadrants · region_copy · 버퍼 왕복 + 링 감기 · 수명 ·
  사용 오류. 기준 이미지 3장. 끝에 누수 0 · Debug Layer 경고 0 · 예상한 오류 수. CTest `render_tests_warp`
- SandboxClient: `IFrameRenderer` 경계 + `ClearRenderer`(실제 시간으로 천천히 색이 바뀌는 Clear, 제목 줄에 fps), 옵션
  `--no-render --rhi-debug --rhi-gbv --rhi-warp --rhi-fl11 --vsync on|off --frames-in-flight 2|3`. 렌더러가 있으면 페이싱은 VSync
- `tools/wine/`: Wine(vkd3d) + lavapipe 실행 래퍼와 시험용 Vulkan 레이어
- 단위 테스트 스위트 `render` (모든 OS): 핸들 풀 · 지연 해제 · 업로드 링(참조 모델 2,000프레임) · 포맷 · PNG 왕복(한글 경로) · 비교.
  `client`: 가짜 렌더러 · 새 옵션

**왜**

- Phase 7 (16): 렌더러(8)가 올라설 RHI 와 첫 백엔드. 06 8.6 순서 "Window → Clear → Triangle → Texture" 의 Clear 까지.

**도중에 바꾼 것 / 발견한 것**

- MinGW 의 d3d12.h 는 d3d12sdklayers.h 를 포함하지 않는다 → 직접 include. D3D_FEATURE_LEVEL_12_2 도 없다 → 값으로.
- Wine 의 d3d12(vkd3d)가 lavapipe 에서 FL 11_0 도 거절: viewportSubPixelBits 가 0 → 시험용 Vulkan 레이어로 8. 그래도 타일드
  리소스가 없어 FL 12_0 은 안 된다 → allowFeatureLevel11 (sbx_render_tests --fl11, SandboxClient --rhi-fl11).
- 지연 해제를 "마지막 제출 값" 으로 기록하면 기록 중 파괴에서 사용 후 해제가 된다 → "다음 제출 값".
- waitIdle 이 업로드 링의 이번 프레임 구간까지 반납하면, 아직 제출 전인 업로드를 덮어쓸 수 있다 → 끝난 프레임만 반납.
- VSync 가 없는 Xvfb 에서 클라이언트가 1,500 fps 로 돌아 프레임 기반 시간의 색 변화가 깜빡였다 → 렌더러에 실제 시간을 넘긴다.
- stb 의 stbi_write_png_to_mem 은 공개 선언이 없다 → stbi_write_png_to_func. 파일 IO 는 foundation/io (Windows 한글 경로).

**검증**

```text
linux-clang(19.1.1): Debug 36/36 (bench_quick 포함), RelWithDebInfo 39/39 (balance 포함). linux-gcc(13.3): 35/35 · 38/38. 경고 0
linux-clang-asan Debug 35/35 (bench·balance 제외). doctest Linux 203 케이스 · Windows(Wine) 202 케이스
MinGW GCC 13 교차 빌드 → Wine 9 (d3d12 = vkd3d → lavapipe, Xvfb):
  sbx_render_tests --fl11: 8 케이스 통과, 누수 0, 해제 13, 경고 0 (Wine 에는 Debug Layer 가 없다 — 안내 후 계속 확인)
  SandboxClient --rhi-fl11: 스왑체인 640×400 BGRA8 · 버퍼 3, Clear 색이 시간에 따라 바뀜(스크린샷), 900×500 으로 크기 변경,
  제목 줄 "D3D12 … fps VSync 켬", Ctrl+Q 종료
  SandboxTests.exe 202 케이스 통과 (Wine 은 LANG=C.UTF-8 이어야 한글 경로를 만든다 — tools/wine/run.sh)
기준 이미지 3장의 픽셀 값을 스크립트로 확인 (clear (51,102,204) · 사분면 빨강/초록/파랑/흰색 · 노란 패치 위치)
include lint 0건, clang-format 적용
```

**미검증 / 남은 일**

- 사용자 PC: MSVC 빌드, `ctest -L render` (WARP + Debug Layer — "그래픽 도구" 설치 시), qa/MANUAL-QA Phase 7A
  (실제 VSync · DPI · 최소화 · --rhi-debug 경고 0). Wine 은 Debug Layer · Microsoft 런타임 동작을 대신하지 못한다.
- Windows 골든 4개 재기록(5C) · Phase 6 수동 QA 는 그대로 남아 있다.
- [계획] 7B: DXC 셰이더 빌드(sbx_add_shader · 리플렉션 JSON · 헤더 생성), 루트 시그니처 · PSO · BindGroup, Triangle · Texture ·
  좌표 규약 기준 이미지. Phase 8: D3D12MA, Copy 큐, 업로드 예산, 타임스탬프.

---

## 2026-10-06 — Phase 6: Windows 플랫폼 (창 · 입력 · ActionMap · Null 오디오 · SandboxClient 빈 창)

**무엇을**

- `SandboxPlatform` (Foundation 만 의존, ActionMap 파싱에 nlohmann/json PRIVATE). 항상 빌드한다 — 입력·오디오 단위 테스트가 쓴다.
  - `platform/common`: `Key`(물리 위치 · 이름 표), `PlatformEvent`/`PlatformEventQueue`, `IWindow`/`WindowDesc`/`NativeWindowHandle`,
    `HeadlessWindow`(OS 창 없는 IWindow — inject), `InputSystem`(I1 setCapture/downstream · I3 · I4 · 눌린 순간 수정자),
    `ActionMap`(settings/input.json · 정확 수정자 · 충돌 · 병합 · toJson) + `ActionState`(가장자리), `Gamepad` 인터페이스(I5),
    `IAudioBackend`, `FramePacer`/`PreciseSleeper`, `attachConsole`
  - `platform/windows`: `Win32Window`(Per-Monitor DPI v2 · WM_DPICHANGED · Raw Input 캡처 · IME 컨텍스트 분리 · WM_CHAR 서로게이트 ·
    SetCapture · 더블클릭 · 휠 · 클립보드 · 커서 · Alt 메뉴/경고음 차단 · AltGr·Shift·PrintScreen 보정), `Win32Platform`
    (고해상도 대기 타이머 · 콘솔), `Win32KeyMap`(windows.h 없는 순수 표 — 모든 OS 에서 테스트)
  - `platform/audio/NullAudioBackend`, `platform/stub`(창이 없는 OS: createWindow = Unsupported)
- `SandboxClient` (`apps/client`): 앱 상태기계(Boot → MainMenu → Connecting → InWorld(Play|Edit) → Shutdown, 전이 표, 프레임 끝 적용),
  프레임 루프(이벤트 → 입력 → 액션 → 디버그 동작 → 오디오 → 제목 줄), 제목 줄 입력 모니터(수동 QA), 기본 바인딩 JSON 내장 +
  `--input`, `--headless --frames --fps --width --height --console --log-input`. Windows: GUI 서브시스템 + main, DPI 매니페스트
- `foundation/text/Utf8.hpp`. 기본 로그 싱크가 줄마다 stderr flush
- 옵션 `SBX_BUILD_CLIENT`(ON). CTest `unit_platform` · `unit_client` · `client_version` · `client_rejects_unknown_option` ·
  `client_headless_smoke`
- ADR-0017 (물리 키 · 텍스트 입력 기본 끔 · 정확 수정자 + 눌린 순간 수정자 · HeadlessWindow · 오디오 update(dt))

**왜**

- Phase 6 (16): 렌더러(7·8)가 그릴 창과, 에디터(12)가 쓸 입력 경로를 먼저 확정한다. 실제 창 없이도 앱 루프를 시험할 수 있어야
  CI 와 Linux 에서 클라이언트 코드가 회귀하지 않는다.

**도중에 바꾼 것 / 발견한 것**

- 07 초안의 "scancode 기준 바인딩" 은 OS 마다 값이 달라 설정 파일에 적을 수 없다 → Key 자체를 물리 위치로 정의 (ADR-0017).
- 같은 프레임에 연속 두 번 탭하면 ActionState 가 두 번째를 놓쳤다 (지난 프레임도 켜짐) → 바인딩 키가 새로 눌린 프레임은 pressed.
- Wine + xdotool 시험에서 `Ctrl+Q` 가 안 먹었다: 한 프레임 안에 Ctrl↓ Q↓ Ctrl↑ Q↑ 가 모두 와서 프레임 끝 수정자가 비어 있었다
  → 키가 눌린 순간의 수정자를 InputState 에 기록 (keyPressMods).
- 두 Shift 보정이 누르지 않은 쪽 KeyUp 까지 냈다 → 알린 Shift 만 뗀다.
- Wine 에서 강제 종료하면 로그가 사라졌다 (Windows CRT 가 파이프로 넘긴 stderr 를 버퍼링) → 로그 싱크 flush.
- 07 의 `IAudioBackend::update()` → `update(dtSeconds)` (Null 이 목소리 수명을 정하려면 시간이 필요).

**검증**

```text
linux-clang(19.1.1): Debug 35/35 (bench_quick 포함), RelWithDebInfo 38/38 (balance 포함). linux-gcc(13.3): 34/34 · 37/37. 경고 0
linux-clang-asan Debug 34/34 (bench·balance 제외), doctest 193 케이스
MinGW GCC 13 (posix) 교차 빌드 → Wine 9: SandboxTests.exe 193 케이스 전부 통과, SandboxClient --version · --headless 통과
Wine 9 + Xvfb + xdotool 로 실제 Win32Window: 키(스캔 코드 → Key)·Shift·F2 글자 "hi"·클릭·더블클릭 ×2·휠·가운데 버튼·
  F3 캡처 중 Raw Input Δ(30, 10)·Esc 해제·창 크기 변경 → Resized 1000×700·제목 줄(한국어)·Ctrl+Q 종료
include lint 0건 (195 파일), clang-format 적용
```

**미검증 / 남은 일**

- MSVC 빌드와 qa/MANUAL-QA Phase 6 체크리스트 (사용자 PC): DPI 모니터 이동, 한글 IME 조합, Alt+Tab, 최소화 CPU, 클립보드.
  Wine 은 Per-Monitor DPI 를 지원하지 않는다 ("DPI 를 켜지 못했습니다" 경고는 Wine 에서만 나와야 한다).
- Windows 골든 4개 재기록(Phase 5C 에서 남은 일)은 그대로 남아 있다.
- [계획] 사용자 설정 경로(platformPaths) 자동 로드, IME 캐럿 위치·현지 배열 키 이름(Phase 8), 게임패드 구현, miniaudio.
- 다음: Phase 7 — DirectX 12 RHI (Device · SwapChain Clear → Triangle → Texture, 셰이더 빌드, WARP 기준 이미지).

---

## 2026-10-06 — Phase 5C: 리플레이(D3) · 생태계 시나리오 · 밸런스 · 10k 성능 (Phase 5 완료)

**무엇을**

- 리플레이 (D3, ADR-0016): `core/command/CommandJson`(명령 ↔ JSON, 엔티티 참조 변환), `SimulationWorld::setCommandObserver`
  (수락된 명령을 적용 전에 netId → saveId 로 바꿔 넘김), `core/replay/Replay`(ReplayRecorder · JSON Lines 파일 · playReplay).
  명령의 위치 = tick() 호출 번호(call). `sbx_sim_check --replay-roundtrip [--replay-dir]` · `--replay <file>`
- 시나리오 `ecosystem_small`(64×64, 300) · `ecosystem_survival`(256×256, 1,500, 18,000틱) · `ecosystem_10k`(192×192, 10,000) —
  풀·토끼·늑대 70/25/5 %, 호수·흙, **보충 없음**
- 밸런스: `life.reproduce` 밀도 제한(crowdRadius · crowdMax), 초식 행동(배고프고 풀이 보일 때만 찾기, 대상을 잃으면 배회),
  육식(energy < 80 일 때 사냥, 15초 휴식), 수치 조정 (11 7장 — 초안 대비 표)
- 성능: 색인 항목에 core.tags 사본, flee 가 통행 가능한 목표를 고름, 감지·충돌 읽기 패스를 Worker 와 나눔(`parallelFor`,
  `SystemContext.jobs`)
- `sbx_bench --only <접두사> --threads n` + `sim.ecosystem` (평균·p95·p99·최대·System 별·종별 수)
- `sbx_sim_check --require-prefabs` (끝에 0 이면 실패) + 종별 개체 수 출력
- kSimVersion 3 → 4, 골든 4개 (ecosystem_small 신규)
- 테스트: 명령 JSON 왕복, 리플레이 왕복(일시정지 편집·Step 포함)·변조 검출·시작 월드 불일치·파일 오류(잘림·magic·CRLF),
  옵션. CTest `det_replay_*` 4개, `det_ecosystem_small(_golden)`, `balance_ecosystem_survival_{1,2,3}`(최적화 빌드만)

**왜**

- Phase 5 완료 조건(16): 시드 3개 18,000틱 공존, D1~D5, 10k 평균 < 10 ms · p99 < 25 ms. 리플레이는 Phase 9 오토세이브·
  Phase 12 에디터 명령 로그의 바탕이다.

**도중에 바꾼 것 / 발견한 것**

- 리플레이 위치를 (tick, editSequence) 대신 tick() 호출 번호로 — 미리 큐에 넣으면 실행 틱이 편집 단계 몫까지 가져간다.
  대상은 saveId 로 — 시작 세이브를 로드한 월드는 netId 를 다시 매긴다 (ADR-0016).
- 첫 survival 실행이 10분 넘게 걸렸다: 풀이 지도를 다 덮을 때까지 지수적으로 늘었다 → 밀도 제한. 초안 수치에서는 토끼가
  "풀이 안 보이면 멈춘다" 행동 때문에 굶었고, 늑대가 토끼를 다 잡은 뒤 굶었다. 풀 crowdMax 6 은 시드 3 에서 붕괴, 8 에서 공존.
- 512×512 의 "10k" 는 3,000틱 뒤 27,000 개체가 된다 → 평형 밀도에서 10,000 근처를 유지하는 192×192 로. 비용은 밀도를 따른다.
- 물 위 flee 목표가 A* 를 확장 상한까지 헤매게 해 경로 비용 4.5 ms/틱 → 통행 가능한 점을 고르게 해 0.08 ms.
- survival 맵을 문서 초안 512×512 에서 256×256 으로 (시드 3개를 수 분 안에 — 13 6장).
- Windows 골든 항목(simVersion 3)은 더 이상 맞지 않아 지웠다 (남겨 두면 SKIP 이 아니라 "갱신 필요" 실패) → 다시 기록 필요.

**검증**

```text
linux-clang(19.1.1) · linux-gcc(13.3): Debug 30/30, RelWithDebInfo 33/33 (balance 3개 포함), -Werror
linux-clang-asan Debug 29/29 (bench 제외), doctest 168 케이스
D1·D2·D5 ecosystem_small --repeat 2 --save-at 450 --threads 0,1,8 일치
D3  det_replay_{random_walk_1k, world_save_load, eco_lifecycle, ecosystem_small} 일치. 리플레이 한 줄을 고치면
    다음 해시 레코드에서 "불일치 (D3) … 버그 (같은 simVersion)" (수동 + 단위 테스트)
D4  골든 4개 kSimVersion 4 — Clang 19 · GCC 13 같은 해시
공존 ecosystem_survival 18,000틱 시드 1·2·3: 풀 7,218/7,868/7,535 · 토끼 1,005/981/987 · 늑대 262/251/255
성능 sim.ecosystem (ecosystem_10k → 14,710 개체): Worker 1 평균 7.83 · p99 13.56 ms, Worker 0 평균 10.48 · p99 15.95 ms
MinGW GCC 13 (posix) 교차 빌드 성공, include lint 0건 (161 파일), clang-format 적용
```

**미검증 / 남은 일**

- Windows: 골든 4개 다시 기록 (`--record-golden`, ecosystem_small 포함), ctest 전체 (balance 는 Release/RelWithDebInfo 구성에서).
- Worker 0 에서 ecosystem_10k 평균 10.5 ms (기준 10 ms 근소 초과) — 감지 TagMask 색인(S5)·반경 조정 후보 (14 7.5).
- 경로 캐시·HPA*, 바이너리 리플레이(Phase 9), 에디터 명령 로그 시나리오 edit_session(Phase 12).
- 다음: Phase 6 — Windows 플랫폼 (IWindow · Win32Window · InputSystem · SandboxClient 빈 창).

---

## 2026-10-05 — Phase 5B: 감지 · 행동 · 상호작용 · 경로 · 충돌 · JobSystem

**무엇을**

- 컴포넌트 5개 (카탈로그 18개): `core.movement`(maxSpeed·accel·arriveRadius·goal·hasGoal), `core.collider`(radius·layer·mask),
  `ai.sensor`(radius), `ai.behavior`(graph·state·enteredTick·target(saveId)·blackboard[8]),
  `ai.path`(start·goal·state·submittedTick·partial·waypoints ≤16·cursor). 틱 캐시 필드는 reflect 하지 않는다 (ADR-0015)
- 콘텐츠 link 단계: action 번호·action 별 Rule 색인(priority 내림, 정의 순)·Behavior 감지 질의(sensed·seek·flee 의 TagExpr,
  그래프당 ≤ 8, 넘으면 V7). `ContentDatabase::actions/findAction/rulesForAction`
- System 7개 + Movement 조향 (`core/systems/`, 등록 `DefaultSystems.cpp`):
  Stage 5 PathCollect · 6 Sensor · 7 Behavior(FSM, 노드 어휘 전부) · 8 PathRequest · 9 Movement(조향) · 10 Interaction ·
  11 ResolveIntents(Effect op 전부: field.add/set · destroy · spawn · tag.add/remove · event) · 16 Collision
- 경로 (`core/path/`): `PathGridSnapshot`(불변, 바뀐 청크만 다시 복사), `tileLineClear`(Amanatides–Woo, 코너 컷 금지),
  A*(8방향, 정수 비용, (f, h, 순번) 전순서, 확장 상한·부분 경로, 직선 검사로 경유점 줄이기), `PathfindingService`
  (Job 계약 T→T+1, 로드 후 Submitted 재제출)
- `foundation/job/JobSystem`(Worker 풀, 0 = 그 자리 실행, `JobGroup::wait`). `SimulationWorld::setJobSystem`
- `SimulationWorld`: `SaveIndex`(saveId → EntityId), `IntentBuffer`, `PathfindingService`, `resolveSave`,
  `SystemContext` 에 catalog · saves · intents · paths. `RandomService::Purpose::Interaction`
- `sbx_sim_check --threads n[,n..]` (D5) — 실행마다 자기 JobSystem, 나란히 비교. CTest `det_eco_lifecycle` 에 `--threads 0,1,8`
- eco 팩: rabbit·wolf 에 이동·충돌·감지·행동·경로. 늑대 targetInRange 0.9 · Rule range 1.0 (충돌 반지름 합 0.7 보다 넉넉히)
- kSimVersion 2 → 3, 골든 3개 재기록
- 테스트: JobSystem, 경로(스냅샷 불변·직선 검사·우회·부분 경로·서비스 D5), 콘텐츠 link·V7, AI(사냥→먹기·이벤트·파괴,
  배타 Rule, "*" 자기 전이·stateTime, 경로 T→T+1 우회·Worker 0/4 동일, **진행 중 Job 저장→로드 D2**, 조향, 충돌)

**왜**

- 생태계가 "먹고 먹히는" 상태가 되어야 5C 의 밸런스·리플레이·성능 측정이 의미가 있다. 경로 Job 은 첫 Worker 사용처라
  D5 검사를 여기서 세운다 (Phase 3 에서 이월).

**도중에 바꾼 것 / 발견한 것**

- 문서의 ai.path_request + ai.path_follow → ai.path 하나 (구조 변경 없이 상태 전이). ai.sensor 의 mask → 그래프 질의.
  대상 참조는 saveId. 진행 중 Job 은 저장하지 않고 로드 때 같은 입력으로 다시 제출 (ADR-0015).
- 처음엔 Behavior 그래프 캐시를 포인터로 두었다가 02 C2(컴포넌트에 포인터 금지)에 맞춰 인덱스 + id 확인으로 바꿨다.
- "*" → 지금 상태 자신으로의 전이는 건너뛴다 — 그렇지 않으면 eco.herbivore 의 flee 가 매 틱 다시 들어가 stateTime 이 0.
- 중심 거리 사거리와 충돌 분리: 분리가 반지름 합까지 밀어내므로 targetInRange·range 를 그보다 크게 둬야 먹을 수 있다.
- 클라우드 컨테이너가 2코어·8 GB 인데 -j16 으로 빌드하다 cc1plus 가 OOM 으로 죽었다 → -j2. 빌드 도중 헤더를 고쳐
  서로 다른 레이아웃으로 컴파일된 목적 파일이 섞인 바이너리가 D2 테스트를 깨뜨린 일이 있었다 (다시 빌드하니 통과) —
  검증 결과는 소스를 고정한 뒤 처음부터 다시 돌린 것만 적는다.

**검증**

```text
linux-clang(19.1.1) · linux-gcc(13.3) × Debug · RelWithDebInfo, -Werror → 각 ctest 24/24 (소스를 고정한 뒤 처음부터 다시 돌린 결과)
linux-clang-asan Debug → 23/23 (bench 제외)
doctest 162 케이스
D1·D2·D5 eco_lifecycle --repeat 2 --save-at 900 --threads 0,1,8 일치. 저장 시점 101~110·211·333·517·700 에서도 D2 일치
D2  단위 테스트: 경로 Job 이 진행 중(Submitted)일 때 저장 → 로드(해시 검증 일치) → 400틱 매 틱 같은 해시
D4  골든 3개 kSimVersion 3 으로 재기록 — Clang 19 · GCC 13 같은 해시
D5  sbx_sim_check --threads 0,1,8 · 경로 서비스 단위 테스트(Worker 0·1·4) 같은 결과
실행 SandboxServer --scenario eco_lifecycle --ticks 300 정상 종료 (overruns 0)
성능 (RelWithDebInfo) eco_lifecycle 평균 tick 0.11 ms (~500 개체), random_walk_10k 2.0 ms (Phase 4: 1.9) — 14-PERFORMANCE 7.4
MinGW GCC 13 (posix) 크로스 컴파일 (Windows 대상, -Werror) 성공 (실행은 못 함)
include lint 0건 (152 파일), clang-format 적용 (사용자가 고친 test_error.cpp 는 그대로 둠)
```

**후속 (2026-10-06, 사용자 PC 피드백)**

- 사용자가 `cmake-build-debug\bin` 에서 `--record-golden tests/golden/...` 을 실행 → 상대 경로라 파일이 없었고, 도구는 골든 파일이
  없으면 기본 시나리오(random_walk_1k)를 돌린 뒤 쓰기 단계에서야 실패했다 (세 명령 모두 random_walk_1k 로 돌았다).
  → 골든 파일이 없으면 시뮬레이션 전에 절대 경로·현재 폴더와 함께 거절, 새 골든은 `--scenario` 필수, 쓸 폴더가 없으면 거절.
- Windows 콘솔(cp949)에서 한국어 출력이 깨졌다 → `foundation/io/Console`(SetConsoleOutputCP 65001, windows.h 없이 선언 하나)을
  sbx_sim_check · SandboxServer 시작 때 부른다.
- MSVC 19.44 에서 Phase 5B 코드가 빌드·실행됐다 (사용자 출력: random_walk_1k simVersion 3 최종 해시 0x3c9524ea60fc4ef7 —
  Linux 골든과 같다). 검증: linux-clang Debug 24/24, MinGW 교차 빌드, include lint 0건.
- 사용자가 저장소 루트에서 골든 3개에 Windows-x86_64-MSVC-19.44 항목을 기록했다 (simVersion 3). 세 파일 모두 Clang 19 · GCC 13 ·
  MSVC 19.44 의 **모든 체크포인트 해시가 같다** — 생태계(감지·FSM·A*·충돌, sqrt 포함)까지 세 컴파일러 일치. 콘솔 한국어 정상 출력.

**미검증 / 남은 일**

- Windows ctest 전체 (Phase 5A·5B 코드). 사용자 PC: 골든 3개에 `--record-golden` (simVersion 3 — 지금 Windows 항목 없음).
- 밸런스: 1800틱 eco_lifecycle 에서 토끼가 늘고 풀이 줄어드는 쪽 — 7장 수치 조정·18,000틱 3시드 공존은 5C.
- 경로 캐시·HPA*·그룹 경로, 감지 TagMask(S5), 10k 에서 경로 예산·감지 비용 측정 (5C 의 sbx_bench sim.ecosystem).
- 다음: 5C — Replay 기록·재생(D3), ecosystem_small/ecosystem_survival, sbx_bench sim.ecosystem 10k, 밸런스.

---

## 2026-10-05 — Phase 5A: 콘텐츠 · 생명 주기

**무엇을**

- Phase 5 를 셋으로 나눴다: **5A** 콘텐츠·생명 주기 → 5B 행동·상호작용·경로 → 5C 리플레이·밸런스·성능 (16-ROADMAP).
- 필드 타입 `FixedString<N>` / `ContentId`(47 바이트) — JSON 문자열, 해시는 길이+바이트. `Hint::PrefabRef`·`BehaviorRef`.
  `FieldAccess` 방문자로 `ComponentInfo::fields`·`findField`·`getNumber`·`applyNumber`(FieldMeta 범위로 자르기) — Rule 조건·효과용
- 콘텐츠 (`core/content/`): `TagSet`(256 비트)·`TagExpr{all, any, none}`, `ContentModel`(Prefab·Rule·BehaviorGraph·PackInfo),
  `ContentLoader` — pack.json 탐색·requires 위상 정렬·태그·머티리얼·Prefab·Rule·Behavior 파싱, 검증기 V1~V7(모든 문제를 모아
  "<파일>:<JSON 포인터>" 로 보고), contentHash(CRLF 정규화, presentation/ 제외). 내장 "core" 팩
- 컴포넌트: `core.tags`, `core.prefab`(출처), `life.energy`·`life.health`·`life.growth`·`life.reproduce` (카탈로그 13개)
- 생성: `CreateEntity{prefab}` 명령과 System 의 `SpawnQueue` 가 같은 `SimulationWorld::instantiate` 를 쓴다
  (Prefab + 덮어쓰기 키 단위 병합, 위치 우선순위, 검증, 경계). SpawnQueue 는 (parent saveId, seq) 정렬, uniqueTile
- `LifecycleSystem` 재작성: 에너지 소모·체력·나이·수명 → 사망(saveId 순, `Died` 이벤트 + `DeathCause`), 성장, 번식
  (cooldown·minEnergy·minStage·chance, `stream(Spawn, saveId)`, AdjacentEmptyTile/Nearby)
- 팩 `content/ecosystem` ("eco"): 태그 7, 머티리얼 3, Prefab grass·rabbit·wolf(11 7장 수치 + Opaque render.sprite),
  Rule 3(먹기), Behavior 2(초식·육식) — Rule·Behavior 실행은 5B
- 세이브: world.json 에 content{packs, contentHash}·tags[]·opaqueComponents[], 로드 때 태그 비트 재매핑·콘텐츠 차이 경고,
  로드 해시 검증 조건을 Opaque 이름 집합 비교로 (ADR-0014)
- 시나리오 `eco_lifecycle` (128×128, 풀 400·토끼 60·늑대 10, 300틱마다 토끼 +10, 1800틱), `IScenario::requiredPacks`
- 도구: `sbx_sim_check --validate-content <팩…>`·`--content-root`, `SandboxServer --content-root`, 기본 콘텐츠 경로
  `SBX_DEFAULT_CONTENT_DIR`
- 테스트: 콘텐츠 로더(정상 팩 + 규칙별 틀린 팩), 필드 접근, Prefab 생성·생명 주기·번식·SpawnQueue 순서, 세이브 태그 재매핑.
  CTest `det_eco_lifecycle`, `det_eco_lifecycle_golden`, `content_eco_validate`, `unit_content`. 골든 `eco_lifecycle`

**왜**

- 5B 의 Behavior·Rule 실행은 콘텐츠 모델과 Prefab 생성이 먼저 있어야 시험할 수 있다. 9개 티켓을 한 번에 검증하면
  결정론 위반의 원인을 좁히기 어렵다 — 행동 없이 생명 주기만 도는 시나리오로 먼저 D1·D2·D4 를 고정한다.

**도중에 바꾼 것 / 발견한 것**

- Prefab 생성은 ECB 가 아닌 SpawnQueue (ADR-0014 1번) — 5B 에서 System 을 Job 으로 나눠도 saveId 할당 순서가 그대로다.
- Phase 4 의 opaqueEntities("Opaque 가 있으면 해시 비교 건너뜀")로는 render.sprite 를 가진 생태계 세이브가 검증되지 않는다
  → 저장·로드 프로세스의 Opaque 이름 집합이 같으면 비교 (ADR-0014 3번, ADR-0013 2번 일부 대체).
- nlohmann::json `*j.items().begin()` 을 구조적 바인딩으로 잡으면 임시 프록시에 매달린다 — Debug 는 통과, RelWithDebInfo 에서
  invalid_iterator 예외. `j.begin()` 반복자로 고쳤다. 최적화 빌드 테스트가 잡았다.
- `requires` 는 C++20 키워드라 `PackInfo::dependencies` 로. 11 5장 예시의 flags "water" → 구현은 "Water"(대문자) — 11 0장에 기록.
- 기존 골든(random_walk_1k, world_save_load)이 변하지 않았다 → kSimVersion 은 2 그대로.

**검증**

```text
linux-clang(19.1.1) · linux-gcc(13.3) × Debug · RelWithDebInfo, -Werror → 각 ctest 24/24
linux-clang-asan Debug → 23/23 (bench 제외)
doctest 144 케이스
콘텐츠 content/ecosystem 오류·경고 0 (content_eco_validate)
D1  eco_lifecycle --repeat 2 일치
D2  eco_lifecycle 900틱 저장 → 1800틱까지 동일, 로드 해시 검증 일치 (태그 표 · Opaque render.sprite 를 지나는 왕복)
D4  eco_lifecycle 골든 신규 — Clang 19 · GCC 13 기록, 두 컴파일러 같은 해시. 기존 골든 2개 변화 없음
MinGW GCC 13 크로스 컴파일 (Windows 대상, -Werror) 성공 (실행은 못 함)
include lint 0건, clang-format 적용
```

**사용자 PC 결과 반영 (Windows · MSVC 19.44 · CLion Debug, Phase 4 코드 — 2026-10-05 19:30 의 CTest 로그)**

- 19개 중 17개 통과. D1·D2(폴더 교체 rename 포함) 통과 — Windows 실행 첫 확인. `random_walk_1k`·`world_save_load` 의
  최종 해시(600틱)가 Linux 골든과 같다 (Clang·GCC·MSVC 세 컴파일러 일치). 골든 2개는 Windows 항목이 없어 SKIP.
- 실패 1 `arch_include_lint_selftest`: 린터가 위반 메시지의 '—' 를 cp949 콘솔에 쓰다 UnicodeEncodeError.
  → 스크립트가 stdout/stderr 를 UTF-8 로 고정. 사용자가 `-X utf8` 을 붙인 수정은 유지하되, 그 수정이 들어간 쪽이
  `arch_include_lint`(저장소 전체 검사)여서 이 테스트가 픽스처를 검사하게 바뀌어 있었다 → `--root` 를 저장소로 되돌리고
  `-X utf8` 은 두 테스트 모두에 적용.
- 실패 2 `arch_link_boundary_selftest`: 중첩 CMake 구성의 링크가 LNK1104(kernel32.lib) — IDE 가 vcvars 환경을 CTest 에
  주지 않는다. → MSVC 면 구성 시점의 LIB·INCLUDE·LIBPATH 를 테스트 환경으로 넘기고, 컴파일러 자체를 못 쓰면 SKIP.
- 사용자가 `test_error.cpp` 에 `<ostream>`·`<string_view>` 를 넣은 MSVC 컴파일 수정은 유지. 같은 문제가 다른 테스트에서
  나지 않게 `sbx_doctest` 에 `DOCTEST_CONFIG_USE_STD_HEADERS` (doctest 가 std 를 앞선언하지 않고 헤더를 포함).
- IDE 가 표를 정렬한 ADR 0003~0011·external/README 는 기기 쪽을 그대로 가져왔다.

**미검증 / 남은 일**

- Phase 5A 코드의 MSVC 빌드 (MinGW 크로스만 확인). 사용자 PC: 골든 3개(`random_walk_1k`·`world_save_load`·`eco_lifecycle`)에
  `--record-golden` 으로 Windows 항목 기록 — 그 전까지 `det_*_golden` 은 SKIP 이 정상.
- Prefab 상속(`inherits`), enum 필드의 이름 표기, actions.json(Phase 12) — 11 0장 `[계획]`.
- SpawnQueue 상한 (5C 성능 측정에서), EntityRef 2-pass (5B 의 ai.* 대상 참조와 함께).
- 다음: 5B — SensorSystem·BehaviorSystem(FSM)·InteractionSystem·Rule 효과, 조향 이동·충돌, PathfindingService + JobSystem(D5).

---

## 2026-10-05 — Phase 4: World · Save/Load

**무엇을**

- 월드 (`core/world/`): `ChunkCoord`(floorDiv, y 우선 비교), 지형 레이어(SoA: material·flags·moveCost·height),
  `Chunk`(terrainRevision, revision 키 해시 캐시), `WorldGrid`(고정 경계, 기본 16×16 청크, paint, 점 포함·자르기)
- 콘텐츠 (`core/content/`): 최소 `ContentDatabase` — `TerrainMaterial` (id 정렬 인덱스, 검증, 내장 4종, contentHash)
- 명령: `PaintTerrain{materialId, cells | center·shape·radius}` — id 로 지정, 경계·상한 검증, 바뀐 청크만 revision +1
- 경계: Create/Move/AddComponent·ChangeComponent(core.transform)가 월드 밖이면 OutOfRange, Movement 는 경계로 자른다
- 공간 색인: 월드 경계 안 격자 + 카운팅 정렬, `forEachInChunk`·`countInChunk`
- WorldHash: 지형 추가 (머티리얼은 id 의 stableId). `kSimVersion` 1 → 2, 골든 재기록
- 세이브 (`core/persist/`): `saveWorld`/`loadWorld` — world.json · entities.jsonl · chunks/*.chunk, 머티리얼 재매핑,
  Opaque 보존, 컴포넌트 `MigrationRegistry`, 로드 시 worldHash 검증 (ADR-0013). `foundation/io/FileIo`
- 시나리오 `world_save_load`(128×128, 300 개체, 10틱마다 지형 칠하기). `ScenarioRunner` 가 로드한 월드로 이어 돌리기
- `sbx_sim_check --save-at T [--save-dir]` (D2: 저장→로드한 월드를 나란히 끝까지 비교)
- 테스트: 월드 격자·지형·콘텐츠·PaintTerrain·경계, 청크 파일, 마이그레이션, D2 왕복, 재매핑, Opaque, 손상 세이브, CRLF,
  커밋된 샘플 세이브 `tests/data/saves/v1_sample`. CTest `det_world_save_load`, `det_random_walk_save_paused`,
  `det_world_save_load_golden`, `unit_persist`
- 벤치: `save.world` 50k

**왜**

- 세이브 왕복(D2)이 되어야 리플레이(Phase 5)의 시작점과 에디터의 저장(Phase 12)이 성립한다. 청크는 저장·전송·경로·렌더의
  공통 단위라 (05 2.1) 먼저 고정 경계로 단순하게 세운다.

**도중에 바꾼 것 / 발견한 것**

- 원자성: 파일별 rename(초안) 대신 폴더 교체 — 세트 불일치와 지난 세이브의 청크 파일 잔재를 함께 막는다 (ADR-0013).
- 로드가 world.json 의 worldHash 와 스스로 비교한다. 첫 구현에서 "Opaque 를 가진 프로세스가 저장 → 그 컴포넌트를 아는
  프로세스가 로드" 경로가 해시 불일치로 실패하는 것을 테스트가 잡았다 → world.json 에 opaqueEntities 를 남기고 그때는 비교를 건너뛴다.
- 지형 해시를 머티리얼 인덱스가 아닌 id 로 — 콘텐츠 순서가 바뀐 재매핑 로드에서도 검증이 성립한다.
- Chunk 에 entityCount·state 를 두지 않았다 (공간 색인이 O(16) 으로 계산, state 는 스트리밍과 함께) — 05 0장.
- 공간 색인 카운팅 정렬로 50k 재구성 6.8 → 1.1 ms, 1k tick 0.29 → 0.18 ms, 10k 3.8 → 1.9 ms.
- 사용자 PC 의 IDE 가 docs 의 마크다운 표를 열 맞춤으로 바꿔 둔 것을 확인 (내용 변화 없음). 이번 문서 수정도 같은 형식으로 맞췄다.
  00·06·10·design 문서는 표 정렬 외의 차이도 있어 기기 쪽을 기준으로 가져왔다 (Phase 3 커밋 때).

**검증**

```text
linux-clang(19.1.1) · linux-gcc(13.3) × Debug · RelWithDebInfo, -Werror → 각 ctest 20/20
linux-clang-asan Debug → 19/19 (bench 제외)
doctest 126 케이스
D1  det_random_walk_repeat · det_world_save_load(--repeat 2) 일치
D2  world_save_load 250틱 저장 → 600틱까지 동일, random_walk_1k 일시정지 300틱 저장 → 420틱까지 동일, 로드 해시 검증 일치
D4  random_walk_1k(simVersion 2), world_save_load — Clang 19 · GCC 13 기록, 두 컴파일러 같은 해시
성능 (RelWithDebInfo, 클라우드 컨테이너) 50k 저장 188 ms / 로드 504 ms (기준 저장 < 1 s)
MinGW GCC 13 크로스 컴파일 (Windows 대상, -Werror) 성공 (실행은 못 함)
include lint 0건, clang-format 적용
```

**미검증 / 남은 일**

- Windows 실행·MSVC. Windows 에서 폴더 교체 rename 이 실제로 동작하는지 (탐색기·백신이 폴더를 잡는 경우) — 사용자 PC 확인 필요.
- 사용자 PC: `det_*_golden` 2개는 SKIP 이 정상 → 두 골든 파일에 `--record-golden` (simVersion 2 로 바뀌었으므로 Phase 3 에서
  기록한 Windows 항목이 있다면 그것도 다시).
- 증분 저장·zstd·Worker 직렬화 (Phase 9 오토세이브), EntityRef 2-pass (Phase 5), 스키마 마이그레이션 체인.
- 다음: Phase 5 Ecosystem (ContentDatabase 완성, Sensor·Behavior·Interaction·Rule, Pathfinding Job, Replay, D3·D5).

---

## 2026-10-05 — Phase 3: 헤드리스 시뮬레이션 · 결정론 하네스

**무엇을**

- 시뮬레이션 (`core/simulation/`): `SimulationClock`(일시정지·Step·속도·editSequence), `ISystem`/`SystemContext`/`Stage`,
  `SystemScheduler`(Stage → 등록 순서, System 별 ECB + 구조 잠금, `ISystemProfiler` 훅), `SimulationWorld`
  (Stage 0·2·3·4·5~16·17, 일시정지 편집 단계), `EventStream`, `kSimVersion = 1`
- 명령 (`core/command/`): `SimCommand` variant (Create/Delete/Move/Add/Remove/ChangeComponent, Pause/Resume/Step/Speed),
  `CommandQueue`((executeTick, issuer, sequence) 정렬), `CommandResult`. 적용기는 명령마다 원자적
- 정체성: `persist.persistence{saveId}`, `net.identity{netId}` — SimulationWorld 가 생성 직후 부여, 명령으로 변경 불가
- 난수 (`core/random/`): `CounterRng`(SplitMix64 카운터, 동결), `RandomService.stream(Purpose, saveId)`
- 공간 색인 (`core/world/SpatialIndex`): 정렬 배열 격자, radius/AABB/nearest, 결과 순서 (셀 y, 셀 x, saveId)
- System (`core/systems/`): RandomWalk(Stage 7, 진단용), Movement(9), Lifecycle(15: `core.lifetime`, `life.age`)
- WorldHash (`core/replay/`): saveId 순서, Hashed 컴포넌트 stableId 순서, 구조 오류는 Error. 엔티티별 해시·JSON 진단
- 시나리오 (`core/scenarios/`): `IScenario`, `ScenarioRunner`, `random_walk_1k`/`random_walk_10k` (명령만으로 월드를 바꾼다)
- 도구: `sbx_sim_check` (`tools/sim_check/`, `SBX_BUILD_TOOLS`) — `--repeat`(D1), `--golden`/`--record-golden`(D4),
  불일치 시 엔티티→컴포넌트→필드 진단, `--inject-divergence`(하네스 자체 시험)
- 서버: `SandboxServer --scenario <name> [--ticks] [--seed] [--realtime]` 헤드리스 실행 (최종 해시·시간 출력)
- 골든: `tests/golden/random_walk_1k.json` (Linux-x86_64-Clang-19, Linux-x86_64-GNU-13) — 툴체인별 (ADR-0012)
- 빌드 정보: `kToolchainKey` 추가
- 벤치: `sim.random_walk` 1k/10k, `sim.spatial` 50k
- 테스트: RNG(동결 값), 명령 큐, 공간 색인 단위 + 속성(전수 탐색 대조), SimulationWorld(명령 경로·원자성·일시정지·
  Lifecycle·ECB 정체성·스케줄 순서·해시 성질), 시나리오(D1 축소판), sim_check·서버 옵션.
  CTest `det_random_walk_repeat`, `det_random_walk_golden`(항목 없으면 SKIP), `det_harness_selftest`, `server_scenario_smoke`

**왜**

- 렌더러보다 먼저 헤드리스로 "정답"을 고정한다 (16-ROADMAP 순서의 이유). 이후 모든 Phase 의 회귀는 골든 해시와
  `--repeat` 로 잡는다. 시나리오가 사람(에디터)과 같은 명령 경로를 쓰므로 Phase 12 의 편집 경로가 지금부터 시험된다.

**도중에 바꾼 것 / 발견한 것**

- 사용자 Windows 실행 결과 (CLion, MinGW GCC 15.2, `cmake-build-debug`): 8개 중 7개 통과 (property 3.9 s 포함).
  `arch_link_boundary_selftest` 가 "unable to find a build program corresponding to Ninja" 로 실패 — CLion 은 Ninja 를
  PATH 가 아니라 CMAKE_MAKE_PROGRAM 으로 넘기는데 중첩 cmake 호출이 그것을 받지 못했다. → `CMAKE_MAKE_PROGRAM`·
  `CMAKE_TOOLCHAIN_FILE` 을 전달하도록 수정, PATH 에 ninja 가 없는 환경을 만들어 재현·검증. Python3 은 여전히 못 찾음
  (arch_include_lint 미등록 — 15-BUILD 9장에 안내 추가).
- WorldHash 엔티티 순서를 문서 초안의 `EntityId.index` 에서 **saveId** 로 바꿨다 (로드 후 index 가 달라져도 같은 해시 — D2).
- 골든을 툴체인별로 기록 (ADR-0012). 시나리오(입력) 변경은 simVersion 대상이 아니라는 예외를 04 6장에 명시.
- JSON 읽기 버그 (Phase 2 코드): 코드에서 만든 `Json(100)` 은 signed 정수로 저장되는데 부호 없는 필드가 이를 거절했다.
  파일에서 읽은 JSON 은 양수를 unsigned 로 만들기 때문에 Phase 2 테스트가 못 잡았다. 음수만 거절하도록 수정.
- SpatialIndex: AABB 가 int32 전 범위를 덮으면 폭×높이(2^32 × 2^32)가 u64 를 넘쳐 0 이 되고, 격자 순회가 사실상 무한 루프.
  단위 테스트("huge query")가 잡았다 → 폭·높이를 먼저 셀 수와 비교.
- `editSequence` 가 실행 중 적용된 PauseSimulation 에도 오르던 것 → "이번 tick() 이 편집 단계인가" 로 판정.
- System 시간 측정은 Core 밖에서 주입 (`ISystemProfiler`) — Core 에 `<chrono>` 를 들이지 않는다 (04 4.5).
- `--threads`(D5)는 JobSystem 이 없어 Unsupported 로 거절하고 Phase 5 로 옮겼다 (16-ROADMAP 5.9). 단일 스레드에서 D5 를
  "통과"로 표시하지 않기 위해서다.
- 측정: SpatialIndex 50k 재구성 6.8 ms — 05-WORLD 4.1 의 1 ms 조건 초과. Phase 4 카운팅 정렬로 대응 (05-WORLD 4.4).

**검증**

```text
linux-clang(19.1.1) · linux-gcc(13.3) × Debug · RelWithDebInfo, -Werror → 각 ctest 16/16
linux-clang-asan Debug → 15/15 (bench 제외)
doctest 111 케이스 / 단언 약 152만 (대부분 속성 테스트)
D1  sbx_sim_check --repeat 2 --ticks 600: 일치.  하네스 자체 시험: tick 60 에서 saveId 1 의 core.transform.position 까지 좁힘
D4  Clang 19 · GCC 13 항목 기록, 두 컴파일러 × 두 빌드 설정 모두 같은 해시 (0x0a5ae056a0fb401b @600)
성능 (RelWithDebInfo, 클라우드 컨테이너) random_walk 1k 평균 0.29 ms (기준 < 2 ms), 10k 3.8 ms
MinGW GCC 13 크로스 컴파일 (Windows 대상, -Werror): Server·Tests·sim_check·bench 빌드 성공 (실행은 못 함)
arch_link_boundary_selftest: PATH 에 ninja 없이 CMAKE_MAKE_PROGRAM 만 준 구성에서 통과
include lint 0건, clang-format 적용
```

**미검증 / 남은 일**

- Windows 실행 (MSVC·MinGW): 사용자 PC 에서 `det_random_walk_golden` 은 SKIP 이 정상 →
  `sbx_sim_check --record-golden tests/golden/random_walk_1k.json` 으로 기록해 커밋. MSVC 빌드 자체도 아직 미검증.
- D5(`--threads`), p99 tick 측정, 공간 색인 카운팅 정렬, 명령 권한·속도 제한 — Phase 4·5·9~12.
- 다음: Phase 4 World (Chunk · Terrain · Save/Load, D2).

---

## 2026-10-05 — Phase 2: Core ECS

**무엇을**

- Foundation: `SmallVector<T,N>`, `Vec2`/`Vec2i`
- ECS (`core/ecs/`): `EntityId`, `EntityManager`(LIFO·퇴역 슬롯), `ComponentPool`(4096 페이지 sparse set, P1~P3 `validate()`),
  `SBX_COMPONENT`/`ComponentTraits`(이름 규칙 컴파일 타임 검사, Persistent→Hashed 자동, `NotHashed`),
  `Registry`(구조 잠금, emplaceOrReplace, 리소스, `forEachEntityByIndex`, `poolsByStableId`, `adoptPool`),
  `View<Read/Write/Exclude>`(최소 풀 드라이버, Write 시 changed 틱), `EntityCommandBuffer`(PendingEntity, 상쇄),
  `ComponentCatalog`(명시 등록 — ADR-0011)
- 직렬화: 리플렉션 계약(`reflect(V&, T&)`), `JsonWriter/Reader`(기본값 유지·타입/범위/모르는 키 오류), `HashVisitor`(H1)
- 컴포넌트: `core.transform`, `core.velocity` + `registerCoreComponents`
- 외부: nlohmann/json v3.12.0 vendored (`external/nlohmann_json`), `external/CMakeLists.txt` 로 타깃화
- 테스트: 단위(ecs 스위트 신설), 속성 테스트(Registry vs `std::map` 참조 모델, 시드 3개), 결정성(같은 시퀀스 → 같은 id·순서)
- 벤치: `sbx_bench`(`SBX_BUILD_BENCH`), `ecs.iterate`·`ecs.churn`, 기준선 `bench/baselines/cloud-sandbox-container.json`
- CMake: MinGW 로 구성하면 경고 (사용자 CLion 이 기본 MinGW 프로필로 구성한 것을 확인했기 때문)

**왜**

- Phase 3(시뮬레이션 루프)이 올라설 저장소·순회·구조 변경·해시의 기반. 해시·세이브가 리플렉션 하나를 공유해
  "해시에 빠진 필드"(RTS H3) 문제를 구조로 막는다.

**도중에 바꾼 것 / 발견한 것**

- 구조 잠금 중 emplace 는 Release 에서도 중단 (참조 반환이라 무시 불가) — 02-ECS 0장에 반영.
- ECB emplace = 있으면 교체. Registry 에 emplaceOrReplace 추가.
- 벤치 첫 실행에서 4-컴포넌트 시나리오가 빈 view 를 재고 있었다(0.13 ns) → 방문 수 검사를 넣어 무의미한 측정이면 중단하게 함.
- GCC 13 -O2 `-Warray-bounds` 오진 (SmallVector relocate 의 memmove) → 명시적 루프로 우회.
- doctest `REQUIRE_MESSAGE` 에 삼항식을 넣으면 컴파일 실패 → `INFO` + `REQUIRE` 로.

**검증**

```text
linux-clang(19.1.1) · linux-gcc(13.3) · linux-clang-asan  ×  Debug · RelWithDebInfo, -Werror
→ 6개 조합 각 ctest 11/11 (doctest 76 케이스, 단언 약 147만 — 대부분 속성 테스트)
MinGW GCC 13 크로스 컴파일 (Windows 대상, -Werror): Server·Tests·bench 빌드 성공 (실행은 못 함)
include lint 58 파일 0건, 링크 경계 3 타깃 통과
벤치 (RelWithDebInfo, 클라우드 컨테이너): 10k×4 컴포넌트 8.2 ns/entity, 50k×4 10.9 ns/entity
사용자 PC(D:\Game\Sandbox\cmake-build-debug) 확인: CLion 기본 MinGW GCC 15.2 로 Phase 1 SandboxServer 빌드 성공,
  테스트는 빌드·실행되지 않았고 Python 을 찾지 못함 (arch 테스트 미등록)
```

**미검증 / 남은 일**

- MSVC 빌드 (특히 `SBX_COMPONENT` 의 전역 네임스페이스 특수화, View 의 템플릿 람다) — 사용자 PC 또는 CI.
- EnTT 기준선 비교, Opaque 컴포넌트, Binary/Bit/ImGui Visitor, `removedLog<T>` — 해당 Phase.
- 다음: Phase 3 헤드리스 시뮬레이션.

---

## 2026-10-05 — Phase 1: 저장소 골격

**무엇을**

- 빌드: 루트 `CMakeLists.txt`, `CMakePresets.json`(7 configure 프리셋, Ninja Multi-Config), `cmake/Sbx*.cmake`
  - `sbx_warnings`(MSVC `/utf-8` 포함), `sbx_strict_conversions`, `sbx_simulation_flags`(Core 가 PUBLIC 전파)
  - 표준 라이브러리 기능 확인(`std::expected`/`format`/`source_location`) — 안 되면 원인 한 줄로 중단
  - `CMAKE_CXX_SCAN_FOR_MODULES OFF`, 실행 파일은 `build/<preset>/bin/<Config>/`
  - `BuildInfo.hpp` 생성(버전·커밋·컴파일러)
- 경계 강제: `sbx_check_link_boundaries()`(전이적 링크 그래프), `tools/check_includes.py`(모듈 방향·금지 헤더·SFML/OpenGL·`#import`),
  각각 자체 시험(`arch_link_boundary_selftest`, `arch_include_lint_selftest` + `tests/arch/fixtures`)
- Foundation: `Types`, `Error`/`Expected`, `SBX_ASSERT`/`SBX_VERIFY`(처리기 교체 가능), `log`, `Fnv1a64`(동결 상수 테스트), `Handle<Tag>`
- Core: `core/simulation/SimConstants`(30 TPS, 고정 dt, 스냅샷 주기 약수 규칙)
- SandboxServer: `--help`/`--version`/`--log-level`, 종료 코드 0/1/2
- SandboxTests: doctest v2.5.0 vendored, 29 케이스
- 저장소 설정: `.gitignore`, `.gitattributes`, `.editorconfig`, `.clang-format`(적용 완료), `.clang-tidy`
- CI: `.github/workflows/ci.yml` (Windows MSVC, Linux clang-19/gcc-13/asan, macOS 15)

**왜**

- Phase 0 에서 정한 경계(ADR-0005)를 문서가 아니라 빌드·테스트 실패로 강제하기 위해. RTS 에서 "core 는 SFML 을 모른다"가
  문서에만 있고 코드에서 깨져 있던 것을 반복하지 않는다.

**도중에 바꾼 것**

- Clang 18 + libstdc++ 13 은 `std::expected`를 비활성화한다 → Linux 최소 요구를 Clang 19 로 올리고 구성 단계 검사 추가.
- CMake 3.28 + C++23 은 모듈 스캔을 켜서 clang-scan-deps 가 없으면 전부 실패한다 → 모듈 스캔 끔.
- `toString(enum)` 자유 함수가 doctest 와 ADL 충돌 → `errorCodeName`/`levelName`으로 개명, 규칙을 12-CODING-STANDARDS 에 추가.
- `SmallVector`는 첫 사용처인 Phase 2 로 이동.

**검증** (Linux 클라우드 환경)

```text
linux-clang (clang 19.1.1) · linux-gcc (gcc 13.3) · linux-clang-asan   ×   Debug · RelWithDebInfo, -Werror
→ 6개 조합 모두 ctest 8/8 통과 (doctest 29 케이스 / 68 단언)
SandboxServer --version → "SandboxServer 0.1.0 (commit unknown, Linux, Clang 19.1.1) / tick 30 Hz, dt 0.0333333 s"
인자 없음 → 종료 코드 1, 잘못된 인자 → 2
boundary selftest: 중간 INTERFACE 타깃을 거친 Server→Platform 링크를 구성 단계에서 FATAL_ERROR
include lint: 실제 트리 22 파일 0건, 픽스처 8건 정확히 검출
clang-18 지정 시 구성 단계에서 원인 메시지와 함께 중단됨을 확인
```

**미검증 / 남은 일**

- Windows MSVC, macOS 빌드는 이 세션에서 실행할 수 없었다 → 사용자 PC 에서 `cmake --preset windows-msvc` 1회, CI 첫 실행.
- `.github/workflows/ci.yml` 은 원격 쓰기가 금지된 경로라 채팅으로 전달했다 → 사용자가 직접 배치.
- `git init`·원격 저장소 생성은 사용자 작업 (16-ROADMAP 1.1b). 커밋 해시가 생기면 BuildInfo 에 반영된다(재구성 시).
- LICENSE (열린 질문 Q1).
- 다음: Phase 2 Core ECS.

---

## 2026-10-05 — Phase 0: 문서 세트 작성

**무엇을**

- 저장소 루트: `README.md`, `AGENTS.md`, `DEVELOPMENT_LOG.md`
- `docs/00~17` 규범·설계·절차 문서, `docs/adr/0001~0010`
- `docs/design/SANDBOX_ARCHITECTURE.md`: RTS 저장소 분석과 전체 설계의 원본 (Phase 0 입력, 이후 수정하지 않음)

**왜**

- 새 프로젝트를 코드 없이 시작하면서, 구현 전에 경계·불변식·순서를 먼저 고정하기 위해.
- 원본 설계서는 한 파일 2,000줄이라 작업 중 참조하기 어렵다. 주제별 규범 문서로 나누고
  구현에 필요한 세부(API 모양, 와이어 포맷, 스키마, 체크리스트)를 보강했다.

**검증**

- 문서 간 상대 링크 전수 확인, 코드 블록 짝 확인.
- 원본 설계서의 30개 장과 결정 항목이 분할 문서 어디로 갔는지 `docs/README.md` 4장에 대응표로 남김.

**남은 일**

- Phase 1: 저장소 골격(CMake 프리셋, Foundation/Core/Tests 타깃, CI, include 린트). [16-ROADMAP](docs/16-ROADMAP.md)
- 부록의 열린 질문(저장소 이름·라이선스 등)은 결정되는 대로 ADR로.
