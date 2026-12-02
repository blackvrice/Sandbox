# ADR-0242. SandboxClient 는 게임 — 늘 Player 모드, 제작 옵션은 거절하고 SandboxStudio 로 (IDE-P14-01)

- 상태: **Accepted** · 날짜: 2026-12-02
- 관련: [ADR-0241](0241-sandbox-studio-separate-executable.md) (SandboxStudio — 같은 앱 코드), [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md)
  결정 5 (클라이언트 안 스크립트 IDE), [ADR-0121](0121-player-mode-client-option-library-error-screen.md) (Player 모드), [docs/ide/MIGRATION_GUIDE](../ide/MIGRATION_GUIDE.md)

## 맥락

IDE-P14-01 은 Todo 였다 — "SandboxClient 의 제작 기능 제거 (기능 동등 검증 뒤)". ADR-0241 로 SandboxStudio 가 같은 앱 코드 (SandboxClientApp) 로 따로
빌드된다 — 제작 기능의 동등은 코드가 같아서 성립한다. 사용자가 범위를 골랐다 (2026-12-02): **SandboxClient 를 게임 전용으로**, Studio 안의 스크립트 편집
(콘텐츠 패널 · 디버거) 은 SandboxStudio 에 그대로 둔다 (SandboxIDE 와 함께 쓰는 길 — "IDE 에서 열기", ADR-0235).

## 결정

1. **SandboxClient = 늘 Player 모드** (ADR-0121 — 편집 · 진단 · Studio 창 · 명령 팔레트 없음, 게임 · 행동 창만). 인자 없이 열면 Player 홈 (최근 게임).
   `--world` · `--connect` · `--play` · `--replay` · `--record` 는 그대로 (게임 · 보기). 최근 게임 목록에는 `--play` 로 연 것만 넣는다.
2. **제작 옵션은 거절** (종료 코드 2, "SandboxClient 는 게임이다 — 제작 옵션 (…) 은 SandboxStudio 로"): `--new-project` · `--template` · `--project-name` ·
   `--game-id` · `--recover` · `--autosave-seconds` · `--abort-after-autosaves` · `--run-command` · `--quit-after-commands` · `--test-*` · `--layout` · `--ui`
   (GraphicsUI Studio 화면). ClientOptions 가 받은 차례로 `studioOnly` 에 적고 main 이 판단한다 (SandboxStudio 는 받는다).
3. **누가 SandboxClient 를 띄우나** — 그대로 된다: SandboxIDE F5 (`--world <프로젝트>`) · 테스트 세션 (`--connect` — Studio · IDE 둘 다), Studio 의
   테스트 세션은 옆의 SandboxClient (ADR-0241), 배포 묶음.
4. **시험** — Studio 동작을 보던 CTest (studio_new_project · build · recovery · layout · flow_e2e · gui_smoke · test_session, client_graphicsui_home ·
   world, x11 graphicsui 홈) 는 SandboxStudio 로 (flow_e2e 의 "패키지로 플레이" 는 SandboxClient), ng18_board_flow 는 새 프로젝트만 SandboxStudio. 새 `client_rejects_studio_options` ·
   `client_rejects_studio_options_message`.
5. **하지 않는 것** — 코드 지우기: 제작 코드는 SandboxClientApp 에 남는다 (SandboxStudio 가 쓴다). Studio 안 스크립트 IDE 지우기 (사용자 선택 — 두기).
   SandboxClient 만의 더 작은 빌드 (제작 코드를 링크하지 않기) 는 [계획] (앱 코드를 게임 · 제작으로 나누는 큰 일).

## 결과

- 얻는 것: 실행 파일 셋의 역할이 이름대로 — SandboxClient (게임) · SandboxStudio (월드 · 콘텐츠 제작) · SandboxIDE (스크립트 · 데이터).
- 잃는 것: SandboxClient 로 Studio 를 열던 사람은 SandboxStudio 로 (같은 인자 — 안내 메시지). SandboxClient 실행 파일은 아직 제작 코드를 품어 크기는 그대로.
- IDE-P14-01 Done (게임 전용 — 사용자가 고른 범위).
