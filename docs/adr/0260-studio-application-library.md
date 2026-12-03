# ADR-0260. Studio 앱 라이브러리 SandboxStudioApp — StudioApplication (옛 Application) 은 GameApp 위의 Studio

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0259](0259-game-app-frame-loop-host.md) (GameApp · IGameAppHost — 조각 7), [ADR-0250](0250-client-game-layer-library.md) (게임 층),
  [ADR-0241](0241-sandbox-studio-separate-executable.md) (SandboxStudio 실행 파일), [ADR-0243](0243-platform-program-separation-plan.md) (APP-B-02 · C-02)

## 맥락

조각 7 로 프레임 루프는 게임 층 (`GameApp`) 에 있고, `Application` 에는 Studio 일 (IGameAppHost 훅 · 셸 · 패널 · 명령 · 홈 · 빌드 · 테스트
세션 · 자동 저장 · GraphicsUI 작업 공간) 만 남았다. 그런데 그 클래스는 여전히 `SandboxClientApp` (실행 파일 둘의 앱 코드) 안에 명령줄 ·
옛 Studio 창과 섞여 있어, Studio 를 빼고 링크할 단위가 없었다.

## 결정

1. **`SandboxStudioApp`** (정적 라이브러리, apps/client/CMakeLists) — `studio/StudioApplication.{hpp,cpp}` (옛 `Application.{hpp,cpp}` 를
   git mv, 클래스 이름 `StudioApplication`) 와 Studio 쪽 창 · 모델 (studio/StudioHome · StudioShell · EditChannel · ProcessLauncher,
   ui/DebugPanels · PlayersPanel · WorldPanel · GamePanel · Gui*Model · ScriptPanel). 제작 코드 (Editor · EditorServices · StudioGui) 는 여기서부터.
2. **`SandboxClientApp`** = 명령줄 (ClientOptions) + 옛 이름 헤더 (`apps/client/Application.hpp` — `using Application = StudioApplication`).
   main · 시험은 그대로. 실행 파일 둘은 아직 같은 앱 코드 (Client 의 분리는 C-02).
3. **링크 규칙** — 게임 층 · 런타임 · 테마 · 공통 서비스 · Hub · CLI 는 `SandboxStudioApp` 을 링크하지 않는다 (sbx_forbid_link 에
   SandboxClientApp 옆에). 서버 · 도구 전용 구성의 GUI 타깃 목록에 더한다.
4. GamePanel ("게임" 창 — 게임 모드 · 점수 · 명령) 은 아직 Studio 앱에 둔다 — Player 화면 호스트 (C-02) 를 만들 때 게임 층으로 옮긴다.

## 결과

- 얻는 것: APP-B-02 의 받아들이기 조건 (게임 앱 클래스 GameApp — 게임 층 · StudioApplication — Studio 라이브러리 · 시험 통과) 이 찼다.
  "게임만" 링크 단위 (SandboxClientGame) 와 "Studio" 링크 단위 (SandboxStudioApp) 가 나뉘어 C-02 는 Client main 을 GameApp + Player 호스트로
  세우는 일만 남는다.
- 잃는 것: 옛 이름 헤더 하나 (별칭 — 시험 · main 을 한꺼번에 바꾸지 않으려고).
- 동작 변경 없음 (파일 이동 · 이름 · 링크 단위만).
