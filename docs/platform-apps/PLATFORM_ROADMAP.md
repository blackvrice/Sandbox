# 플랫폼 프로그램 분리 — 로드맵 · 태스크 등록부 (APP-*)

> 상태: **Done** (코드 · 시험 근거), **Partial**, **Planned**, **Blocked** (선행 — 비고). OS: W = Windows 실행 확인, L · M = Linux · macOS (이 작업 미확인).
> 기존 등록부 ([roadmap/task-registry](../roadmap/task-registry.md) · [ide/TASK_REGISTRY](../ide/TASK_REGISTRY.md)) 의 ID 는 그대로 — 여기는 그것을 선행으로 적는다.
> 기술 부채는 [MODULE_DEPENDENCIES](MODULE_DEPENDENCIES.md) 3 장 (D1 ~ D7).

## A — 분석 · 아키텍처

| ID | 목적 · 범위 | 선행 | 완료 조건 | 상태 | OS | 시험 · 비고 |
|----|-------------|------|-----------|------|----|-------------|
| APP-A-01 | 저장소 분석 (타깃 · 진입점 · 의존 · 구현 상태 · 문서 차이) | — | PLATFORM_ARCHITECTURE · APPLICATION_BOUNDARIES · MODULE_DEPENDENCIES | Done | — | 2026-12-02 (3fd2c65) |
| APP-A-02 | 프로그램별 책임 · 기존 기능 매핑 | A-01 | APPLICATION_BOUNDARIES (요구 항목별 상태) | Done | — | — |
| APP-A-03 | 목표 의존성 그래프 · 앱 라이브러리 사이 링크 금지 규칙 | A-01 | MODULE_DEPENDENCIES 2 장 · sbx_forbid_link 규칙 (configure 가 막는다) | Partial | W | IDE · Server · sbx · genesyra · Hub (AppServices · HubServices · HubGui — ADR-0246) 규칙 ✅. ClientRuntime 규칙 ✅ (ADR-0248) |
| APP-A-04 | 마이그레이션 계획 | A-02 | MIGRATION_PLAN | Done | — | — |
| APP-A-05 | 시험 기준선 | — | PLATFORM_TEST_MATRIX 기준선 (CTest 118) | Done | W | — |

## B — 공통 라이브러리

| ID | 목적 · 범위 | 선행 | 완료 조건 | 상태 | OS | 비고 |
|----|-------------|------|-----------|------|----|------|
| APP-B-01 | 게임 클라이언트 런타임 라이브러리 GenesyraClientRuntime (NetworkSession — 편집 통로 빼고 · WorldSession · presentation · 입력 · 오디오 · 설정 · Player) | A-03 | 라이브러리 · 링크 금지 규칙 (Editor · StudioGui · EditorServices · IdeGui) · client_* · studio_* 통과 | Done | W | D2 — 조각 1 ✅ 편집 통로를 세션 밖으로 (ADR-0247). 조각 2 ✅ `GenesyraClientRuntime` (세션 · presentation · 입력 · 설정 — 링크 금지 · include 규칙, ADR-0248). Player 화면 (Studio 테마 · 위젯을 씀) 은 B-02 로 넘김 |
| APP-B-02 | Application 나누기 — 게임 프레임 (+ Player 화면 · ImGui 테마 · 위젯을 앱 공용 자리로 — B-01 에서 넘김) ↔ Studio 셸 · 패널 · 명령 | B-01 | 게임 앱 클래스 (런타임) · StudioApplication (Studio 라이브러리) · 시험 통과 | Done | W | D1 — 조각 1 ✅ 디자인 토큰 · ImGui 테마 · 위젯을 theme/ 로 (ADR-0249 — Player 화면이 Editor 없이). 조각 2 ✅ 게임 앱 층 `GenesyraClientGame` (Player 화면 · 게임 UI 그리기 · 키 창 · 프레임 렌더러 — ADR-0250). 조각 3 ✅ 게임 프레임 부품 — 상태 기계 · 구간 시간 (런타임), 키 다시 묶기 진행 · 게임 UI 한 프레임 (게임 층 — ADR-0251). 조각 4 ✅ 월드 입력 — 카메라 · 박스 선택 · 게임 키 (런타임 WorldControls — ADR-0252). 조각 5 ✅ 월드 진행 · 세션 흐름 (런타임 WorldStep), 개체 위 스크립트 글자 (게임 층 ScriptOverlay — ADR-0257). 조각 6 ✅ 게임의 월드 프레임을 한 곳에 — 게임 키 · 월드 입력 차례 · RenderWorld · 구간 시간, 에디터는 훅 (런타임 GameWorldFrame — ADR-0258). 조각 7 ✅ 게임 앱 클래스 GameApp — 프레임 루프를 게임 층에, Studio 는 IGameAppHost 훅 (ADR-0259). 조각 8 ✅ StudioApplication — Studio 앱 라이브러리 GenesyraStudioApp (ADR-0260) |
| APP-B-03 | Script 경계 — 컴파일러 · 언어 서비스 · 서식 ↔ VM | — | 측정 (서버 · 클라이언트 실행 파일 크기 · 링크) 뒤 ADR | Done | W | D4 ✅ — 언어 도구를 `script/tools/` GenesyraScriptTools 로, 런타임 링크 · include 금지 (ADR-0268). 측정: Release 실행 파일 크기 그대로 (Server 3,656,192 · Client 5,772,288 B — 정적 링크가 이미 빼고 있었다), 값은 경계 강제 |
| APP-B-04 | 프로젝트 목록 · 최근 공통화 (Studio · IDE · Player · Hub) | E-01 | 공통 서비스 하나 · 옛 파일 읽기 | Partial | W | D6 — 읽기 코드 공유 ✅ (`readRecentProjects` · `IdeSettings::loadReadOnly` · `readRecentGames` — Hub 와 주인 프로그램이 같은 해석, ADR-0246). 하나의 서비스 · 가져오기는 남음 |

## C — Client · Server 독립화

| ID | 목적 · 범위 | 선행 | 완료 조건 | 상태 | OS | 비고 |
|----|-------------|------|-----------|------|----|------|
| APP-C-01 | Client 실행 경로에서 제작 기능 빼기 | IDE-P13-01 | 늘 Player 모드 · 제작 옵션 거절 | Done | W | ADR-0242 (IDE-P14-01) — client_rejects_studio_options |
| APP-C-02 | Client 실행 파일이 제작 코드를 링크하지 않음 | B-01 · B-02 | GenesyraClient 링크 목록에 Editor · StudioGui · EditorServices 없음 (sbx_forbid_link) | Done | W | D3 — 조각 1 ✅ Player 앱 PlayerApplication (게임 층 — 받는 사람 화면 · 알림 · 제목, 편집 통로 없음) · 리플레이 뷰어 ReplayViewer (런타임 — GameApp 이 돌린다) · Studio 의 Player 모드 지움 (ADR-0262). 조각 2 ✅ main 나누기 — 공용 준비 · 끝 보고는 게임 층 GameLaunch, GenesyraClient → GenesyraClientGame 만 (sbx_forbid_link — ADR-0263) |
| APP-C-03 | Server 전용 빌드 (Client · IDE · 시험 · GUI 끈 구성) 검증 | — | 구성 · 빌드가 GraphicsSDK · GraphicsUI · ImGui · 렌더 · 창 대상 없이 되고, 서버가 돈다 · CTest | Done | W | ADR-0244 — SBX_BUILD_GUI · 구성 검사 · CTest arch_headless_configure · CI server-only (L 미확인) |
| APP-C-04 | Client / Server 게임 패키지 분리 | B-03 | 1 단계 검사 (server 전용 스크립트 경고) → ADR → 형식 4 | Planned | — | PACKAGE_FORMAT 2 장 |
| APP-C-05 | 일반 Client 실행에 개발 화면 (지우기 색 데모 · 통계 · 강제 시뮬레이션) 없음 | C-01 | Player 홈 · 게임에서 진단 창 없음 (시험) · 창 QA | Done | W | 진단 창은 GenesyraStudioApp 에만 (Client 는 링크 안 함 — C-02). 끝 보고 "ImGui 창:" (AppShell ImGuiLayer::shownWindows) · player_mode 가 홈 · --world · --play 에 개발 창 없음을 본다. 메뉴 배경 고정 색. 실제 창 QA 는 수동 (MANUAL-QA) |

## D — Studio · IDE 독립화

| ID | 목적 · 범위 | 선행 | 완료 조건 | 상태 | OS | 비고 |
|----|-------------|------|-----------|------|----|------|
| APP-D-01 | Studio 실행 타깃 | — | GenesyraStudio | Done | W | ADR-0241 |
| APP-D-02 | IDE 독립 실행 프로그램 | — | GenesyraIDE (Network · Editor · StudioGui 링크 금지) | Done | W | ADR-0217 · IDE 42/52 |
| APP-D-03 | Studio → IDE 파일 · 위치 (IPC) | D-02 | 우편함 · 시험 | Partial | W | ADR-0235 — 두 창 QA 남음 |
| APP-D-04 | Studio 쪽 바깥 변경 살피기 · 저장 충돌 알림 | — | Studio 콘텐츠 · 스크립트 문서에 pollDisk (IDE 와 같은 DocumentService) | Planned | — | ADR-0232 의 [계획] |
| APP-D-05 | 게임 테스트 모드 여섯 정리 (미리보기 · Client · Server · 함께 · 다중 · 원격) | — | 모드마다 명령 · 시험 | Partial | W | 테스트 세션 ✅ (ST-06-9). 원격 서버 접속 명령 [계획] |
| APP-D-06 | Debug Protocol — IDE ↔ 라이브 Client · Server | D-02 | 프로토콜 ADR · 중단점 · 단계 · 변수 · 호출 스택 · 시험 | Planned | — | 지금은 기록 재생 |
| APP-D-07 | 테스트 실행이 원본 프로젝트를 고치지 않음 | — | 테스트 플레이 · 세션 뒤 프로젝트 바이트 같음 (시험) | Planned | — | — |
| APP-D-08 | Studio 경량 스크립트 편집 범위 (IDE 와 중복 줄이기) | D-03 | ADR (사용자 결정 2026-12-02 — 두기) | Planned | — | — |
| APP-D-09 | IDE Symbol Explorer | D-02 | 패널 · 시험 | Planned | — | — |

## E — Hub · CLI

| ID | 목적 · 범위 | 선행 | 완료 조건 | 상태 | OS | 비고 |
|----|-------------|------|-----------|------|----|------|
| APP-E-01 | GenesyraHub — 프로그램 찾기 · 판 · 분리 실행, 프로젝트 목록 (Studio · IDE 최근 읽기) · 만들기, 게임 라이브러리 (player.json), 설정. 계정 · 스토어는 "서비스 없음" | A-03 | 실행 파일 · 링크 금지 (Core 시뮬레이션 · Network · Render · Editor · StudioGui · IdeGui) · 헤드리스 시험 · Hub 가 끝나도 띄운 프로그램이 돈다 | Partial | W | ADR-0246 — GenesyraHub · HubServices · HubGui · 공통 AppServices, 링크 금지, unit_hub · hub_* (헤드리스 — 띄우기 명령만), 배포 묶음. 남음: 실제 창 QA (띄운 프로그램이 Hub 종료 뒤 도는지), Hub 자신의 설정 저장 |
| APP-E-02 | Hub 계정 · 스토어 · 다운로드 · 업데이트 | E-01 · PS-12-2 · PS-13-2 | 서비스와 함께 | Blocked | — | 플랫폼 서비스 없음 |
| APP-E-03 | `genesyra` CLI — sbx 호환 + create · validate · package · open · run · server start / stop · version (publish 는 "서비스 없음") | — | 실행 파일 · CTest | Done | W | ADR-0245 — GenesyraCliCore (sbx 와 같은 구현) · 서버 --ready-file · --stop-file · 배포 묶음에 · CTest genesyra_cli · release_bundle |
| APP-E-04 | 공통 Toolchain (빌드 · 패키징 한 곳) | — | Studio · IDE · sbx · Hub 가 BuildService 를 쓴다 | Partial | W | Studio · IDE · sbx ✅ |

## F — 패키징 · 플랫폼 서비스 기반

| ID | 목적 · 범위 | 선행 | 완료 조건 | 상태 | OS | 비고 |
|----|-------------|------|-----------|------|----|------|
| APP-F-01 | 프로그램별 묶음 (Hub · Client · Studio · IDE · Server · SDK + CLI · 전체) | C-02 · E-01 · E-03 | make_release 구성 · release_bundle 시험 | Done | W | ADR-0264 — `COMPONENT` (hub · client · server · studio · ide · sdk), 같은 곳에 풀면 합쳐짐, sbx_release_components · CI, CTest release_components. 전체 묶음 ✅ (ADR-0240 · 0241) |
| APP-F-02 | 버전 · 호환 매니페스트 (기계가 읽는 --version · components.json) | — | 시험 | Done | W | ADR-0265 — 모든 실행 파일 `--version-json`, genesyra version · Hub 의 형식 판 검사, 묶음의 `components/<종류>.json`. CTest version_json_* · version_compat |
| APP-F-03 | 설치 · 업데이트 · 롤백 | F-01 · PS-20-1 | — | Blocked | — | 서명 · 서비스 |
| APP-F-04 | 플랫폼 서비스 클라이언트 인터페이스 ("없음" 구현만) | — | 인터페이스 · 시험 | Planned | — | PLATFORM_SERVICES 3 장 |

## G — 통합 · 최적화

| ID | 목적 · 범위 | 선행 | 완료 조건 | 상태 | OS | 비고 |
|----|-------------|------|-----------|------|----|------|
| APP-G-01 | 18 장 시나리오 통합 시험 | E-01 · F-01 | PLATFORM_TEST_MATRIX 전부 ✅ 또는 미검증 사유 | Done | W | 조각 1 게임만 구성 `SBX_BUILD_STUDIO` (ADR-0266). 조각 2 CTest platform_e2e — 합친 새 설치 · 빈 사용자 폴더의 전체 흐름, Studio 테스트 세션이 프로젝트 팩 게임에 접속 · 차례 게임도 끝남, Hub `--launch-append` (ADR-0267). 표의 ◐ 는 사유 (C-04 · D-04 · D-06 · F-03 · G-02 · G-03 · 수동 창 QA) |
| APP-G-02 | 프로그램별 시작 시간 · 메모리 · 게임 성능 회귀 | C-02 | 측정 기록 (Release) · 물리 GPU 는 미검증 표기 | Planned | — | — |
| APP-G-03 | Linux · macOS 빌드 · 실행 | — | CI · 실기 | Blocked | — | 사용자 지시 — 리팩토링 뒤 (IDE-P12-01) |
