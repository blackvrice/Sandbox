# ADR-0246. SandboxHub — 다른 프로그램을 따로 띄우는 런처, 다른 프로그램의 파일은 같은 코드로 읽기만, 공통 서비스 SandboxAppServices

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0243](0243-platform-program-separation-plan.md) (APP-E-01), [ADR-0245](0245-sandbox-platform-cli.md) (sandbox — 서버 기록 · 멈춤 파일),
  [ADR-0244](0244-headless-server-tools-build.md) (서버 · 도구 전용 구성), [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md) (IDE — 앱 셸 · 과도기 렌더),
  [APPLICATION_BOUNDARIES](../platform-apps/APPLICATION_BOUNDARIES.md) 1 장, [PLATFORM_SERVICES](../platform-apps/PLATFORM_SERVICES.md)

## 맥락

플랫폼 분리 요청의 SandboxHub 는 프로그램 찾기 · 판 · 실행, 개발 프로젝트 목록 · 만들기, 게임 라이브러리, 계정 · 스토어를 요구하고, 런타임 ·
다른 프로그램을 품지 않으며 Hub 가 끝나도 다른 프로그램은 돌아야 한다. 데이터는 이미 다른 프로그램에 있다 — Studio 최근 목록 (studio.json —
ProjectService), IDE 최근 목록 (ide.json — IdeSettings), 게임 라이브러리 (player.json — 클라이언트의 PlayerLibrary), 띄운 서버 (servers/ — sandbox).
계정 · 스토어 · 업데이트의 플랫폼 서비스는 없다.

## 결정

1. **실행 파일 SandboxHub** (apps/hub) — 화면은 GraphicsUI (hub/gui · HubScreen, SandboxHubGui — 공용 컨트롤 GuiKit · uihost), 데이터 · 행동은 UI 없는
   서비스 (hub/services · HubService, SandboxHubServices). 창 · 입력 · 그리기는 IDE 와 같은 앱 셸 (ImGuiLayer · 과도기 렌더 — IdeRenderer 를
   `apps/shell/UiRenderer` 로 옮겨 IDE · Hub 가 같이 쓴다). `--headless` 는 창 · GPU 없이 같은 frame.
2. **다른 프로그램은 링크하지 않고 띄운다** — 프로그램 · Studio 로 열기 · IDE 로 열기 · 새 프로젝트 (Studio 홈) · 게임 플레이 (`SandboxClient --play`) 는
   Hub 옆의 실행 파일을 `proc::spawnDetached` 로 (Hub 를 닫아도 돈다). 인자는 sandbox open · run 과 같은 함수 (`apps::openInStudio` · `openInIde` ·
   `runGame` · `playPackage` — ProgramCatalog). 띄우기는 주입한 함수 — 헤드리스 · 시험은 명령만 로그에 (창을 띄우지 않는다).
   창이 있는 프로그램 (Client · Studio · IDE) 만 띄운다 — 서버 · 명령줄은 이유를 보인다.
3. **다른 프로그램의 파일은 그 프로그램과 같은 코드로 읽기만** — Studio: `editor::services::readRecentProjects` (ProjectService 도 이것으로 읽는다),
   IDE: `IdeSettings::loadReadOnly`, Player: `apps::readRecentGames` (PlayerLibrary 도 이것으로), 서버: `apps::listServerRecords` + `processAlive`.
   깨진 파일은 경고만 — 옮기지 않는다 (고치는 것은 주인 프로그램). Hub 가 쓰는 것은 서버 멈춤 요청 하나 (멈춤 파일 — sandbox server stop 과 같은
   약속, `apps::requestServerStop`). Studio · IDE 목록은 폴더로 합친다 (늦게 연 것이 앞, 두 출처 표시). 하나의 공통 목록 서비스는 APP-B-04.
4. **공통 서비스 SandboxAppServices** (appservices/) — 게임 라이브러리 (PlayerLibrary — apps/client/player 에서), 서버 기록 (ServerRegistry —
   tools/sandbox 에서), 프로그램 찾기 · 판 (ProgramCatalog — 새로, sandbox version 도 이것). 의존 Core · Process 만 — UI · 창 · 렌더 · 네트워크 ·
   Editor · 다른 앱 금지. 서버 · 도구 전용 구성에도 만든다 (sandbox 가 쓴다).
5. **계정 · 스토어** — 갈래는 있되 영역마다 "플랫폼 서비스 없음" (가짜 목록 · 가짜 로그인 없음 — ADR-0243 6). 인터페이스는 APP-F-04.
6. **경계** — `sbx_forbid_link`: SandboxHub ↛ Network · Editor · StudioGui · IdeGui · ClientApp, SandboxHubServices ↛ Platform · Render · UiHost ·
   GraphicsUI · GuiKit · AppShell · ImGui, SandboxHubGui ↛ Render · Editor · StudioGui · IdeGui · AppShell · ImGui. include 검사 (check_includes):
   appservices/ · hub/services/ · hub/gui/ 방향. 옵션 `SBX_BUILD_HUB` (기본 ON — GUI 스택을 켠다), 서버 · 도구 전용 구성은 끈다. 배포 묶음에 넣는다.

## 결과

- 얻는 것: 요청의 Hub 가 생기고 데이터 해석이 프로그램마다 갈라지지 않는다 (한 파일 = 한 읽기 코드). sandbox · Hub 의 띄우기 인자가 같다.
- 잃는 것: Hub 는 아직 과도기 렌더 (ImGui 렌더러) 를 쓴다 — GUI-UP-01 뒤 지운다 (IDE 와 같이). Hub 자신의 설정 (테마 · 창 크기 저장) 은 없다.
- 미검증: 실제 창에서 띄운 프로그램이 Hub 종료 뒤에도 도는지 (자동 시험은 헤드리스 — 명령만), Linux · macOS 실행 (리팩토링 뒤 — IDE-P12-01).
