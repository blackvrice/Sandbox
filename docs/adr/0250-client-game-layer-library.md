# ADR-0250. 게임 앱 층 SandboxClientGame — 런타임 위의 게임 화면 (ImGui 는 되고 제작 코드는 안 된다)

- 상태: **Accepted** · 날짜: 2026-12-03
- 관련: [ADR-0248](0248-client-runtime-library.md) (게임 런타임 — UI 기술 없음), [ADR-0249](0249-shared-design-tokens-imgui-theme.md) (theme/ — Player
  화면이 Editor 없이), [ADR-0243](0243-platform-program-separation-plan.md) (APP-B-02), [APPLICATION_BOUNDARIES](../platform-apps/APPLICATION_BOUNDARIES.md) 1 장

## 맥락

게임 런타임 (SandboxClientRuntime) 은 ImGui · 창을 모르는 층이다. 그런데 게임 프로그램에는 화면이 있다 — 프레임 렌더러 (월드 + ImGui 패스),
Player 화면 (게임 열기 · 최근 게임 · 오류), 게임 UI 의 ImGui 그리기, 키 다시 묶기 창. 이것들은 아직 SandboxClientApp (Studio 와 섞인 앱) 에 있어
Client 가 제작 코드 없이 링크될 수 없다. Application 의 게임 프레임을 옮기려면 (B-02) 받을 자리가 먼저 있어야 한다.

## 결정

1. **`SandboxClientGame` 정적 라이브러리** — 런타임 위, Studio 아래의 게임 화면 층: FrameRenderer · ClientRenderer · player/PlayerScreens ·
   ui/GameUiImGui · ui/FontFallback (앱 셸 이름) · ui/KeysPanel. 링크: ClientRuntime · AppShell (창 입력 · 글꼴) · ImGuiTheme · AppServices
   (게임 라이브러리) · Render · Platform · ImGui. ClientApp 이 PUBLIC 으로, SandboxTests 도 같은 라이브러리를 링크한다.
2. **무엇이 게임 쪽인가** — 게임 플레이어가 보는 것만: Player 화면 · 게임 UI · 키 설정 · 렌더. "월드" · "접속자" · "게임" · "행동" · 디버그 · 스크립트
   프로파일 패널은 Studio 디버그 UI (APPLICATION_BOUNDARIES 1 장의 Client "넣지 않는 것") 라 ClientApp 에 남는다. ScriptPanel 의 개체 위 글자
   (client 스크립트 표시 — 게임 화면) 는 프로파일 패널과 한 파일이라 게임 프레임을 옮길 때 나눈다.
3. **경계** — 링크 (`sbx_forbid_link(SandboxClientGame …)`): Editor · EditorServices · StudioGui · GuiKit · IdeGui · IdeServices · ClientApp.
   include (`check_includes.py` 의 `CLIENT_GAME`): 런타임이 쓰는 것 + 런타임 · 게임 층 파일 + theme · apps/shell · appservices, ImGui 헤더 허용
   (창 · 그래픽 API 헤더 금지). 픽스처 apps/client/player/BadPlayer (28 건). 서버 · 도구 전용 구성의 GUI 타깃 검사에 더한다.
4. 파일은 옮기지 않는다 (경로 · include 그대로 — 린터는 경로 목록).

## 결과

- 얻는 것: Application 의 게임 프레임 (상태 기계 · 월드 진행 · 카메라 · 입력 · 게임 UI · 오디오 · Player) 을 받을 층이 생겼고, 그 층이 제작 코드를
  모른다는 것이 configure · 린터로 증명된다.
- 잃는 것: apps/client 안에서 층이 경로 목록으로 갈린다 — 파일을 더하면 CMake 목록 · CLIENT_GAME 을 같이 고친다 (디렉터리로 옮기기는
  B-02 끝에 — 그때 include 가 한 번에 바뀐다).
- 실행 파일 · 동작은 같다.
