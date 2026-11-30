# ADR-0217. SandboxIDE 를 독립 실행 파일로 — 공용 앱 셸 · 공용 GraphicsUI 컨트롤 · IDE 서비스 · IDE 화면 라이브러리 (IDE-P1 · P2)

- 상태: **Accepted** · 날짜: 2026-11-30
- 관련: [ADR-0089](0089-studio-editor-services-layer-imgui-first.md) 결정 1 ("Studio 는 SandboxClient 의 모드 — 새 실행 파일을 만들지 않는다") 을 **IDE
  에 대해서만** 바꾼다 (Studio · Player 는 그대로 SandboxClient 의 모드), [ADR-0174](0174-graphics-ui-integration.md) (과도기 렌더
  경로), [ADR-0175](0175-studio-gui-location-gxml-adoption.md) (SandboxStudioGui), [ADR-0215](0215-workspace-menu-bar-overlay-manager.md) (메뉴 바),
  [docs/ide](../ide/README.md)

## 맥락

스크립트 IDE (코드 편집 컨트롤 · 구문 색 · 찾기 · 접기 · 진단 · 완성 · 디버거) 는 SandboxClient 안 Studio 작업 공간의 콘텐츠 패널에 있다.
그래서 스크립트 하나를 고치려 해도 게임 클라이언트 (렌더러 · 오디오 · 네트워크 · 로컬 서버) 를 띄운다. 사용자 요청은 Visual Studio 처럼 따로 도는
SandboxIDE 이고, 그다음 Studio · Client 분리다.

조사 (docs/ide/ARCHITECTURE.md 1장) 결과 이미 나뉜 것이 있었다.
- UI 를 모르는 서비스: editor/services — ProjectFiles · DocumentService · ScriptAssist · ScriptDebugService · BuildService.
- GraphicsUI 컨트롤: editor/gui — DockWorkspace · CodeEditor · CodeBuffer · SyntaxHighlighter · TextField.

하지만 다음은 클라이언트에 묶여 있었다.
- 컨트롤 묶음: SandboxStudioGui 라는 한 라이브러리에 Studio 패널과 함께 있다.
- 창 입력 · 글꼴 · 과도기 렌더 경로 (ImGuiLayer · FontFallback · GraphicsUiImGuiBridge): apps/client/ui 에 있다.

## 결정

1. **새 실행 파일 SandboxIDE** (apps/ide). 링크하는 것: IDE 화면 · IDE 서비스 · 앱 셸 · Platform · Render (바탕 + UI 패스 — 월드 렌더러 · 에셋 아틀라스 없음).
   - 링크하지 않는 것: SandboxNetwork · SandboxEditor (ImGui 패널) · SandboxStudioGui · 클라이언트 코드 (sbx_forbid_link).
   - 시작해도 게임 월드 · 시뮬레이션 · 서버를 만들지 않는다. 프로젝트 없이도 시작한다.
   - 지금 받는 옵션: `--project <폴더>` · `--open <경로>` · `--theme` · `--font` · `--size` · `--headless` · `--frames` · `--console` · `--log-level` ·
     `--version` · `--help`. 그 밖은 모르는 옵션이다.
2. **공용 라이브러리.**
   - `SandboxAppShell` (apps/shell): ImGuiLayer · FontFallback · GraphicsUiImGuiBridge 를 클라이언트에서 옮겼다 (namespace sbx::appshell).
     클라이언트의 옛 헤더는 이름만 넘긴다 — 클라이언트 · 시험 코드는 그대로다.
   - `SandboxGuiKit` (editor/gui, CMake 만): DockWorkspace · CodeEditor · CodeBuffer · SyntaxHighlighter · TextField · PanelKit.
     SandboxStudioGui 가 PUBLIC 으로 잇는다.
   - `SandboxIdeServices` (ide/services): UI 를 모른다. Editor Services 의 ProjectFiles · DocumentService 를 다시 쓴다.
   - `SandboxIdeGui` (ide/gui): GuiKit · uihost 위. Studio 화면 · ImGui · Render 를 모른다.
   - 사용자가 예로 든 다른 이름 (SandboxProjectServices · SandboxIdeCore · SandboxDebugServices) 은 지금 만들지 않는다. 이미 있는 Editor Services
     로 충분하다 — 둘로 나눌 이유 (Studio 없이 디버그 서비스만 쓰는 곳) 가 생기면 그때.
3. **경계.**
   - include: tools/check_includes 에 `ide` 모듈을 더했다.
     - ide/services: foundation · script · core · editor/services 만.
     - ide/gui: 위 + editor/gui · uihost · platform/common · GraphicsUI.
   - 링크: 루트의 sbx_forbid_link. 서버는 IDE · 앱 셸 · GuiKit 도 링크하지 않는다.
4. **렌더는 과도기 경로** (ADR-0174 와 같다): GraphicsUI 그리기 명령 → ImDrawList → render::ImGuiRenderer.
   - 이것은 최종 구현이 아니다. 최종 SandboxIDE 는 ImGui 를 쓰지 않는다.
   - GraphicsUI SDK 렌더러가 Sandbox 의 GraphicsSDK 를 쓰게 되면 (GUI-UP-01 · UI-R1-10) 그 경로로 바꾸고 앱 셸의 브리지를 지운다.
5. **클라이언트의 Studio 안 스크립트 IDE 는 유지한다.** 독립 IDE 가 기능 동등 (진단 · 완성 · 정의로 · 디버거) 을 검증할 때까지 지우지 않는다
   (IDE-P14).

## 근거

- 서비스 · 컨트롤이 이미 UI · 앱과 나뉘어 있어, 새 실행 파일은 얇은 셸 + 패널 몇 개로 된다. 컨트롤을 다시 만들지 않는다.
- 파일을 옮기지 않고 CMake 로만 나눈 GuiKit 은 git 이력 · 경로를 그대로 둔다.
- 앱 셸은 옮겼다 — IDE 가 클라이언트 폴더 (apps/client) 의 소스를 컴파일하지 않게.

## 결과

- 얻는 것: `SandboxIDE.exe` 를 클라이언트 없이 띄워 프로젝트 · 파일을 열고 고치고 저장한다 (헤드리스 CTest · 단위 시험).
- 포기하는 것 (지금):
  - 진단 · 완성 · 정의로: LanguageService 연결은 IDE-P7.
  - 빌드 · 실행: IDE-P8.
  - 디버거: IDE-P9.
  - 시작 화면의 최근 · 새 프로젝트 · 폴더 대화 상자: IDE-P3-07.
  - 끝내기 전 확인 · 작업 복구: IDE-P4.
- 위험: 과도기 렌더 경로 때문에 IDE 가 ImGui 를 링크한다 (4) — 결정 4 의 조건으로 지운다.

## 대안

| 안 | 판단 |
|----|------|
| Studio 작업 공간에 IDE 탭 더하기 (실행 파일 하나) | 요청 (독립 IDE) 과 다르다. 스크립트 하나에 클라이언트 전체를 띄운다 |
| IDE 가 apps/client 소스를 직접 컴파일 | 클라이언트 경계가 흐려진다 (요청: Client 무의존) |
| GraphicsUI ApplicationHost 로 새 호스트 | 다중 창 · IME 를 쓸 때 (IDE-P12 · S-01). 지금은 Sandbox 의 uihost (이미 시험된 입력 · IME) |

## 재검토 조건

- GUI-UP-01 이 풀리면 결정 4 를 바꾼다 (ImGui 제거).
- Studio 를 SandboxStudio.exe 로 나눌 때 (IDE-P13) 결정 2 의 라이브러리 경계를 다시 본다.
