# ADR-0248. 게임 런타임 라이브러리 SandboxClientRuntime — 제작 코드를 링크하지 않는 게임 쪽, 세션 글자는 UI 밖으로

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0247](0247-edit-channel-outside-world-session.md) (편집 통로를 세션 밖으로 — 조각 1), [ADR-0243](0243-platform-program-separation-plan.md)
  (APP-B-01), [ADR-0241](0241-sandbox-studio-separate-executable.md) (SandboxClientApp — 실행 파일 둘이 같이), [MIGRATION_PLAN](../platform-apps/MIGRATION_PLAN.md)
  B-01 조각 2, [MODULE_DEPENDENCIES](../platform-apps/MODULE_DEPENDENCIES.md) 2 장

## 맥락

SandboxClient (게임) 와 SandboxStudio (제작) 는 정적 라이브러리 `SandboxClientApp` 하나를 같이 쓰고, 그 라이브러리가 Editor · StudioGui ·
EditorServices 를 링크한다. 게임만 필요한 것 — 월드 세션 (NetworkSession), 복제 월드 → 그릴 거리 (presentation/), 입력 기본값 · 플레이 키 ·
사용자 설정 · 배포 소식 — 을 경계가 있는 라이브러리로 떼어야 Client 가 제작 코드 없이 링크될 수 있다 (C-02). 조각 1 (ADR-0247) 뒤에 남은 걸림은
NetworkSession 이 ImGui 패널 헤더 (ui/GamePanel · ScriptPanel) 에서 UI 와 무관한 함수 (scoreRows · scriptProfileRow) 를 가져다 쓴 것.

## 결정

1. **`SandboxClientRuntime` 정적 라이브러리** (apps/client/CMakeLists): WorldSession · NetworkSession · SessionFormat · presentation/ · DefaultInput ·
   PlayKeys · UserSettings · ReleaseFeed. 링크는 Network · Render · Platform · Core · GameUI · Process. `SandboxClientApp` 은 이것을 PUBLIC 으로
   링크하고 (앱 · Studio 코드), SandboxTests 도 같은 라이브러리를 링크한다 (소스를 다시 컴파일하지 않는다). 파일은 옮기지 않는다 (경로 ·
   include 그대로).
2. **경계 둘**:
   - 링크 — `sbx_forbid_link(SandboxClientRuntime …)`: Editor · EditorServices · StudioGui · GuiKit · IdeGui · IdeServices · AppShell · ClientApp
     (configure 가 막는다, 전이 검사). ImGui 는 링크로 막지 않는다 — Render 가 과도기 ImGui 렌더 백엔드로 PRIVATE 링크한다 (정적 라이브러리라
     전이된다).
   - include — `tools/check_includes.py` 의 `CLIENT_RUNTIME`: 엔진 모듈 (foundation · script · ui · core · network · platform · render) 과 런타임
     파일만, ImGui · 창 · 그래픽 API 헤더 금지. 자체 시험 픽스처 (apps/client/presentation/BadRuntime · RuntimeOk — 23 건).
3. **세션 글자는 UI 밖** — `apps/client/SessionFormat` (gameStateLine · scoreRows · scoreLine · gameClock · scriptProfileRow): 패널 헤더가
   이것을 include 해 부르는 쪽은 그대로.
4. 서버 · 도구 전용 구성 (APP-C-03) 의 GUI 타깃 검사 목록에 SandboxClientRuntime 을 더한다 (Render · Platform 을 쓴다).
5. **남은 것** — player/ (Player 화면) 는 Studio 의 ImGui 테마 · 위젯 (editor/ui/StudioTheme · StudioWidgets — 토큰은 EditorServices) 을 써서 아직
   ClientApp 에 둔다. 그 테마 · 위젯 · 토큰을 앱 공용 자리로 옮기는 일은 B-02 (게임 프레임을 런타임 쪽으로) 와 함께. 게임 UI 의 ImGui 그리기
   (ui/GameUiImGui) 도 같다.

## 결과

- 얻는 것: 게임 쪽 코드의 경계가 configure · 린터로 증명된다. 다음 조각 (Application 나누기) 의 아래층이 생겼다.
- 잃는 것: 런타임 파일이 apps/client 안에 섞여 있어 린터 규칙이 경로 목록이다 — 런타임 파일을 더하면 목록 (CLIENT_RUNTIME · CMake 목록) 을 같이 고친다.
- 실행 파일 · 형식 · 동작은 같다 (SandboxClient · SandboxStudio 는 여전히 ClientApp 을 링크 — C-02).
