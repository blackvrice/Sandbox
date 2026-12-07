# ADR-0263. 실행 파일마다 main — 공용 준비 · 끝 보고는 게임 층 GameLaunch, SandboxClient 는 Studio 앱 · 제작 코드를 링크하지 않는다

- 상태: **Accepted** · 날짜: 2026-12-04
- 관련: [ADR-0262](0262-player-application-game-layer.md) (PlayerApplication — 조각 1), [ADR-0260](0260-studio-application-library.md)
  (SandboxStudioApp), [ADR-0241](0241-sandbox-studio-separate-executable.md) (SandboxStudio 실행 파일), [ADR-0243](0243-platform-program-separation-plan.md)
  (APP-C-02 · D3)

## 맥락

조각 1 로 SandboxClient 의 앱 클래스는 게임 층 (`PlayerApplication`) 이 됐지만, 실행 파일 둘은 여전히 같은 `main.cpp` (SBX_APP_STUDIO 로 갈림) 와
같은 앱 라이브러리 `SandboxClientApp` (→ SandboxStudioApp) 를 링크했다. main 에 Studio 서비스 (studio.json · 프로젝트 · 자동 저장 · 레이아웃 · 테스트
세션 · 빌드) 의 include 가 있어 Client 도 Editor · EditorServices · StudioGui 를 끌고 왔다 (D3).

## 결정

1. **`GameLaunch`** (`apps/client/GameLaunch.{hpp,cpp}` — 게임 층 SandboxClientGame) — 옛 main 의 공용 부분을 그대로: `parse` (UTF-8 명령줄 ·
   앱마다의 거절 · 콘솔 · 도움말 · 판 · 로그 단계 · 충돌 보고 · --crash-test) → `start` (사용자 설정 · 안전 모드 · 피드 · 키 바인딩 · 창 · 렌더러 ·
   오디오 · 시작 세션 · ImGui · 게임패드 · 페이싱) → `fill(GameConfig&)` → `run(app, beforeShutdown)` (끝 보고 · 렌더러 · UI · 오디오 닫기 · 끝 줄).
   세션 길 `openWorld()` 은 홈 (Studio 프로젝트 · Player 게임 파일) 이 같이 쓴다. 부수는 차례는 멤버 선언 (창 → Worker → 렌더러 → 오디오 → 세션 →
   ImGui) 의 반대, 끝까지 돌지 않아도 같다.
2. **main 둘** — `apps/client/main.cpp` = SandboxClient (GameLaunch + PlayerLibrary + PlayerApplication), `apps/client/studio/main.cpp` = SandboxStudio
   (GameLaunch + Studio 서비스 + StudioApplication + GraphicsUI 평균 줄). `SBX_APP_STUDIO` 정의는 지웠다.
3. **링크** — `SandboxClient` → `SandboxClientGame` 만, `SandboxStudio` → `SandboxStudioApp`. 명령줄 (`ClientOptions`) · 기본 데이터 폴더
   (`SBX_DEFAULT_*_DIR`) · 충돌 보고 (SandboxCrash) · 시험 훅 정의 (sbx_test_hooks) 는 게임 층으로. `SandboxClientApp` 라이브러리는 없앴고
   옛 이름 헤더 `apps/client/Application.hpp` 는 Studio 앱에 (시험이 쓴다).
4. **경계 검사** — `sbx_forbid_link(SandboxClient SandboxStudioApp SandboxEditor SandboxEditorServices SandboxStudioGui SandboxIdeGui SandboxIdeServices)`:
   configure 가 막는다 (전이적).

## 결과

- 얻는 것: APP-C-02 의 받아들이기 조건 — SandboxClient 링크 목록에 Editor · StudioGui · EditorServices 가 없다 (configure 의 경계 검사가 증명).
  실행 파일의 include 도 제작 코드가 없다.
- 동작 변경 없음 — 같은 차례 · 같은 로그 · 같은 끝 줄 (client_* · studio_* · player_mode · client_replay · sample_* · release_bundle 그대로).
- 잃는 것: 없음 (옛 SBX_APP_STUDIO 분기 · 별칭 라이브러리가 빠진다).
