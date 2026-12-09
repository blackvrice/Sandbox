# 모듈 의존성 — 지금 · 목표 · 검사 (APP-A-03)

> 지금 그래프는 2026-12-02 CMake (`target_link_libraries`) 에서 읽었다 — [PLATFORM_ARCHITECTURE](PLATFORM_ARCHITECTURE.md) 2 장. 검사 도구:
> 루트 `CMakeLists.txt` 의 `sbx_forbid_link` (설정 때 링크 닫힘을 본다 — 어기면 configure 실패), `tools/check_includes.py` (include 층, CTest).

## 1. 실행 파일이 링크하는 것 (지금)

| 실행 파일 | 직접 링크 | GUI · GPU | 제작 코드 |
|-----------|-----------|-----------|-----------|
| GenesyraServer | Network · Core · Crash | 없음 (규칙) | 없음 |
| sbx (CLI) | Core · EditorServices · Process | 없음 (규칙) | EditorServices (BuildService · 프로젝트 파일 — 공통 Toolchain) |
| GenesyraIDE | IdeGui · IdeServices · AppShell · Platform · Render · Process · ImGui | GraphicsUI · GraphicsSDK (과도기 렌더 — GUI-UP-01) | GuiKit (공용 컨트롤) — Network · Editor · StudioGui 금지 (규칙) |
| GenesyraClient | **GenesyraClientGame** (→ ClientRuntime · Network · Render · Platform · Core · GameUI · AppShell · ImGuiTheme · AppServices · Crash · Process · ImGui — ADR-0263, configure 링크 목록에서 측정) | 있음 (게임 렌더) | **없음** — Editor · EditorServices · StudioGui · GuiKit · StudioApp · IDE 금지 (규칙) |
| GenesyraStudio | GenesyraStudioApp (→ ClientGame + Editor · EditorServices · StudioGui · GuiKit · UiHost) | 있음 | 있음 (제작 도구) |

## 2. 목표 그래프

```text
                     Foundation
          ┌───────────┼──────────────┬──────────────┐
        Script      GameUI        Platform       Crash · Process
          └─────┬─────┘              │
               Core ────────── Network            Render (GraphicsSDK)      UiHost (GraphicsUI)
                │                │                   │                         │
         EditorServices      Server Runtime     ClientRuntime ◄── Network · Render · Platform · GameUI · Core   (APP-B-01)
          │      │              (apps/server)        │
        GuiKit  sbx (CLI)                    ┌───────┴────────┐
       ┌──┴──────────┐                       │                │
   StudioGui     IdeGui                GenesyraClient     StudioApp ◄── ClientRuntime · Editor · StudioGui · EditorServices   (APP-B-02)
       │            │                   (게임만)              │
       └── StudioApp   GenesyraIDE                        GenesyraStudio
   GenesyraHub ◄── HubGui (GuiKit · UiHost) ◄── HubServices ◄── AppServices · IdeServices · EditorServices (최근 읽기) · Process   + AppShell
                (APP-E-01 ✅ ADR-0246 — Network · Render · Editor · StudioGui · IdeGui · ClientApp 을 링크하지 않는다)
```

규칙 (목표 — 지킨 것은 ✅):

| 규칙 | 상태 |
|------|------|
| Foundation · Script · Core · Network 는 그래픽 · 창 · ImGui · 오디오를 모른다 | ✅ check_includes · sbx_forbid_link |
| Server · sbx 는 Platform · Render · Editor · ImGui · UiHost · GraphicsUI · StudioGui 를 링크하지 않는다 | ✅ sbx_forbid_link |
| IDE 는 Network · Editor · StudioGui 를 링크하지 않는다 | ✅ sbx_forbid_link (ADR-0217) |
| **앱 라이브러리 사이 금지** — IdeGui ↛ ClientApp, ClientRuntime ↛ Editor · StudioGui · EditorServices · IdeGui, Hub ↛ Network · Render · Editor · StudioGui · IdeGui | ◐ IDE · Hub ✅ (ADR-0217 · 0246). ClientRuntime ✅ · ClientGame ✅ (ADR-0248 · 0250 — 링크 금지 + include 규칙 `CLIENT_RUNTIME`; StudioApp 도 금지 — ADR-0260; ImGui 는 Render 의 과도기 백엔드로 링크에 들어와 include 만 막는다) |
| GenesyraClient 실행 파일 ↛ Editor · StudioGui · EditorServices | ✅ sbx_forbid_link (APP-C-02 — PlayerApplication ADR-0262, main · 링크 ADR-0263) · main 의 include 도 `CLIENT_GAME` 규칙 |
| GraphicsSDK · GraphicsUI ↛ Genesyra | ✅ (벤더 — 고치지 않는다) |

## 3. 지금의 위반 · 기술 부채 (분리 대상)

| # | 무엇 | 어디 | 태스크 |
|---|------|------|--------|
| D1 | 게임 클라이언트와 Studio 가 한 클래스 | 옛 `apps/client/Application.{hpp,cpp}` (3,155 줄) | APP-B-02 ✅ — 게임 프레임 = `GameApp` (GenesyraClientGame, ADR-0259), Studio = `StudioApplication` (GenesyraStudioApp, ADR-0260 — 2,351 줄 · 셸 · 패널 · 명령 · 테스트 세션 · 빌드) |
| D2 | 게임 세션이 편집 통로를 같이 구현 | `NetworkSession : IWorldSession, editor::IEditorHost` (editor/EditorHost.hpp — 헤더만, core · render 만 앎) | APP-B-01 ✅ 조각 1 (ADR-0247) — 세션은 IWorldSession 만, 값은 Core `edit::`, Studio 의 `attachEditChannel` 이 IEditorHost 로 잇는다 |
| D3 | 클라이언트 앱이 Editor · StudioGui · EditorServices 를 링크 | apps/client/CMakeLists | APP-C-02 ✅ — 앱 = 게임 층 `PlayerApplication` (ADR-0262), main 이 따로 · 공용 준비는 게임 층 `GameLaunch` · GenesyraClient → GenesyraClientGame 만 (ADR-0263) |
| D4 | 스크립트 라이브러리가 컴파일러 · VM · 언어 서비스 · 서식을 한 덩어리로 | script/CMakeLists | APP-B-03 ✅ — 제작 도구 (언어 서비스 · 색인 · 멤버 목록 · 프로그램 캐시 · 서식) 는 `script/tools/` → GenesyraScriptTools (ADR-0268). 런타임 (Core · Network · Server · Client 쪽) 은 링크하지 않는다 — CMake `sbx_forbid_link` · check_includes `script-tools` |
| D5 | Core 가 GameUI 를 링크 (게임 UI 문서 검사) | core/CMakeLists | 받아들임 — GameUI 는 Foundation 만 (GPU · GraphicsUI 없음), 서버의 프로젝트 검사가 쓴다 |
| D6 | 프로젝트 목록 · 최근이 셋 | Studio (ProjectService — studio 설정), IDE (ide.json 최근), Player (player.json) | APP-E-01 ✅ — Hub 는 셋을 그 프로그램과 같은 코드로 읽기만 (`readRecentProjects` · `IdeSettings::loadReadOnly` · `readRecentGames`). 하나의 서비스로 합치기는 APP-B-04 |
| D7 | 과도기 렌더 — GraphicsUI → ImGui | AppShell (IDE · Studio · Client) | GUI-UP-01 (UPSTREAM) |
