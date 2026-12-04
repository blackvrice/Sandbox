# ADR-0262. Player 앱 PlayerApplication — SandboxClient 의 받는 사람 화면을 게임 층에, 리플레이 뷰어 · 알림은 공용

- 상태: **Accepted** · 날짜: 2026-12-04
- 관련: [ADR-0260](0260-studio-application-library.md) (StudioApplication — SandboxStudioApp), [ADR-0259](0259-game-app-frame-loop-host.md)
  (GameApp · IGameAppHost), [ADR-0242](0242-sandbox-client-game-only.md) (SandboxClient 는 늘 Player), [ADR-0121](0121-player-mode-client-option-library-error-screen.md) (Player 모드),
  [ADR-0243](0243-platform-program-separation-plan.md) (APP-C-02)

## 맥락

B-02 로 게임 프레임 (`GameApp` — SandboxClientGame) 과 Studio (`StudioApplication` — SandboxStudioApp) 가 나뉘었지만, SandboxClient 는 여전히
`StudioApplication` 을 `playerMode = true` 로 돌렸다 — Player 화면 · 오류 화면 · 보고 묶음 · 게임 열기가 Studio 클래스 안에 있었고, 그 모드에서도
Studio 편집 통로 (EditChannel) 가 붙어 월드 클릭 · 1~5 · Delete · Ctrl+Z · Ctrl+S 가 에디터로 갔다 (창은 없지만 키는 살아 있었다). 리플레이 뷰어
(`--replay` — SandboxClient 의 기능) 도 Studio 클래스에 있었다. 그래서 Client 실행 파일은 Studio 앱을 링크해야 했다 (C-02 의 막힘).

## 결정

1. **`PlayerApplication`** (`apps/client/player/PlayerApplication.{hpp,cpp}` — 게임 층 SandboxClientGame) — `IGameAppHost`. `PlayerConfig :
   GameConfig` (최근 게임 PlayerLibrary · 시작 때 열지 못한 게임 PlayError · 게임 파일 → 세션 `OpenWorldFn` · Player 제목). 하는 일:
   "알림" 창, 월드가 없으면 최근 게임 · 오류 화면 (열기 · 잊기 · 보고 묶음 · 돌아가기 · 끝내기), 늦은 피드, 제목 "Sandbox Player" ·
   "<게임> — Sandbox Player" (`--console` 이면 진단 줄). 편집 통로 · Studio 키 · 명령 · 셸 · 설정 (studio.json) 은 없다 — 월드 클릭은 게임의 박스 선택.
   ImGui 테마는 Studio 와 같은 위젯 테마 (theme/ — 어두움 · 보통 간격).
2. **리플레이 뷰어 `ReplayViewer`** (`apps/client/ReplayViewer.{hpp,cpp}` — 게임 런타임) — Studio 의 `replayFrame` 그대로 (재생 요청 · 시작 ·
   `--replay-seek` 탐색 · 끝 한 번). `GameApp` 이 렌더 뒤 · 호스트 `afterRender` 다음에 WorldOp 결과를 꺼내 새 훅 `worldOpOutcomes` (Studio 의
   편집기 그룹 — v0.12 ST-06-6) 에 먼저 주고 뷰어를 돌린다. `replayName · replayQuitAtEnd · replaySeek` 는 `GameConfig` 로.
3. **공용으로 옮긴 것** — `GameConfig` 에 `appName · engineVersion · notices · lateFeed` (두 앱이 같이 쓴다), `OpenedWorld` · `OpenWorldFn` 은
   GameApp.hpp, 늦은 피드 받기 `takeLateFeed` 는 런타임 ReleaseFeed, "알림" 창 `drawNotices` 는 게임 층 `ui/NoticesPanel` (DebugPanels 에서).
4. **Studio 에 Player 모드는 없다** — `AppConfig::playerMode · library · playError`, `playerFrame · playerOpen · playerReport` 를 지웠다
   (SandboxStudio 는 `--play` 를 거절 — ADR-0241). main 은 SandboxClient 면 `PlayerApplication`, SandboxStudio 면 `StudioApplication` 을 만든다
   (같은 main.cpp · 같은 준비 — 앞 · 끝 보고를 나누는 것과 링크 분리는 C-02 조각 2).

## 결과

- 얻는 것: Client 의 앱 클래스가 제작 코드 없이 선다 — 남은 Studio 의존은 main 하나 (조각 2 에서 나눈다). 리플레이 뷰어가 Player · Studio
  같은 길이다 (시험 `test_replay_viewer` — 뷰어 단위 · GameApp 통합).
- **동작 변경** (의도): SandboxClient 에서 Studio 에디터 키 (월드 클릭의 에디터 선택 · 1~5 툴 · Delete · Ctrl+Z/Y · F 초점 · Ctrl+S 빠른 저장)
  가 더는 듣지 않는다 — 월드 클릭은 게임의 박스 선택 (ADR-0242 "편집 없음" 이 키까지). Player 의 ImGui 테마는 studio.json 의 테마를 따르지 않고
  어두움. SandboxStudio 는 player.json 의 경고를 알림에 넣지 않는다 (Player 목록을 쓰지 않는다).
- SandboxClient 가 Studio 서비스를 만들지 않아 빨리 뜬다 — Studio 테스트 세션의 클라이언트가 서버보다 먼저 보내는 일이 늘 일어나, Windows UDP
  "연결 재설정" 경합 수정 ([ADR-0261](0261-enet-windows-udp-connreset.md)) 을 먼저 가져왔다.
- 시뮬레이션 · 와이어 · 세이브 형식 변경 없음 (WorldHash 그대로).
- 창에서 보는 확인 (Player 화면 · 알림 · 테마) 은 헤드리스 ImGui 시험만 — 실제 창 QA 는 C-05 와 같이.
