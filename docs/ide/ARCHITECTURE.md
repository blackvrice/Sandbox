# GenesyraIDE 구조

## 1. 조사 결과 (IDE-P0, 2026-11-30 — refactor/graphics-ui-integration `0dc2ba2`)

| 영역 | 있는 것 | IDE 에서 |
|------|---------|----------|
| 파일 · 프로젝트 | `editor/services/ProjectFiles` — 트리 · 거르기 · 새 폴더 · 이름 · 옮기기 · 복제 · 휴지통 · 경로 검사 (P4). `ProjectService` — 새로 만들기 · 열기 · 최근 (studio.json) | 트리 · 경로 규칙을 쓴다. 파일 조작 UI 는 IDE-P4-05 |
| 문서 | `DocumentService` — 원자적 저장 · 저장 전 검사 · 바깥 변경 (SHA-256) · 되돌리기 | 그대로 (IdeDocuments 가 감싼다) |
| 언어 | `script/lang` — Lexer · Parser · Checker · LanguageService (완성 · hover · 서명 · 정의 · 참조 · 이름 바꾸기 · 빠른 수정). `editor/services/ScriptAssist` — 팩 작업 공간 · 진단 범위 · 300 ms 지연 · drafts | IDE-P7 (지금 ScriptAssist 는 ContentDatabase — 읽은 팩 — 가 필요하다. 프로젝트 파일에서 바로 작업 공간을 만드는 길이 IDE-P1-05) |
| 디버거 | `ScriptDebugService` — 리플레이 결정론 디버거 (중단점 · logpoint · 단계 · 스택 · 지역 · 감시) | IDE-P9 |
| 빌드 · 시험 | `BuildService` (sbx build 와 같은 길) · `TestService` · `apps/client/studio/ProcessLauncher` | IDE-P8 (ProcessLauncher 는 클라이언트 폴더 — 옮겨야 한다) |
| GraphicsUI 컨트롤 | `editor/gui` — DockWorkspace (메뉴 바 · 아래 띠) · CodeEditor (가상 그리기 · 접기 · 찾기 · 팝업 · 팁 · 입력 칸) · CodeBuffer · SyntaxHighlighter · TextField | **GenesyraGuiKit** 로 나눴다 (IDE-P1-01) |
| 창 · 입력 · 렌더 | `apps/client/ui` — ImGuiLayer (입력 · IME · 클립보드 · 글꼴) · GraphicsUiImGuiBridge (과도기 렌더) | **GenesyraAppShell** 로 옮겼다 (IDE-P1-02) |
| 호스트 | `uihost` — UiHost (트리 · 입력 · IME 대상 · 배율) | 그대로 |
| GraphicsUI 1e071e6 | ApplicationHost (창 · IME 조합 · 클립보드 — 창 여럿), CodeEditorModel · TextDocument (다중 커서 · 문서), language_service (범용 인터페이스), OverlayManager · DragDropManager | ApplicationHost 는 다중 창 때 (IDE-P3-12), CodeEditorModel 은 IDE-P6 |
| 결정 | ADR-0089 결정 1 — Studio 는 GenesyraClient 의 모드 (새 실행 파일 없음) | ADR-0217 이 IDE 에 대해서만 바꿨다 |

클라이언트에 묶여 있던 것: 스크립트 IDE 는 콘텐츠 패널 (`editor/gui/ContentPanel`) 안이다. 그 분석 요청은 앱 (`apps/client/ui/GuiContentModel`
`runGuiScriptAnalysis`) 이 월드의 IEditorHost 로 답한다 — 월드 없이는 진단이 없다.

## 2. 목표 구조

```text
실행 파일   GenesyraIDE (apps/ide) · GenesyraClient · GenesyraServer · sbx · [계획] GenesyraStudio (IDE-P13)

GenesyraIDE ──▶ GenesyraIdeGui (ide/gui) ──▶ GenesyraGuiKit (editor/gui 공용 컨트롤) ──▶ GenesyraUiHost ──▶ GraphicsUI Core
     │                │                            └──▶ GenesyraEditorServices (토큰 · 구문)
     │                └──▶ GenesyraIdeServices (ide/services) ──▶ GenesyraEditorServices ──▶ GenesyraCore · GenesyraScript
     ├──▶ GenesyraAppShell (apps/shell — 창 입력 · 글꼴 · 과도기 렌더 경로) ──▶ GenesyraPlatform · GenesyraUiHost
     └──▶ GenesyraRender (바탕 + UI 패스)

GenesyraClient ──▶ GenesyraStudioGui (Studio 패널) ──▶ GenesyraGuiKit
              └──▶ GenesyraAppShell
```

GenesyraCore 는 링크되지만 (Editor Services 가 PUBLIC 으로) IDE 는 Registry · 시뮬레이션 · 세션을 만들지 않는다. 링크와 실행은 다르다.
"월드 없이 시작" 은 CTest `ide_headless_*` 가 확인한다.

## 3. 프레임

```text
pollEvents → GuiWindowHost.beginFrame (창의 논리 크기 · DPI 배율 — ADR-0285) → IdeWorkspace.feed → frame:
    메뉴 명령 · 단축키 → 탭 · 상태 표시줄 · 메뉴 갱신 → DockWorkspace.frame (패널마다 UiHost 배치 · 그리기 — 글자 재기 = 글꼴 파일)
→ 묶음 → GuiWindowHost.add → IME 켜기 · 자리 → 창 제목 → GuiWindowHost.endFrame (합성기 → GPU 층 → UiRenderer 가 바탕 위에 직접, Hub 와 같이)
   GPU 층이 없는 곳 (Metal · GENESYRA_GUI_BRIDGE) 은 host 안에서 예전 ImGui 길 (ImGuiLayer · 과도기 브리지)
```

최소화 중에는 그리지 않고 이벤트를 기다린다 (유휴 CPU · GPU).

## 4. 책임 — GraphicsUI 와 Genesyra

| GraphicsUI 몫 (있으면 쓰고, 없으면 UPSTREAM 에) | Genesyra 몫 |
|----|----|
| 도킹 모델 · 오버레이 (메뉴) · 목록 · 스크롤 · 입력 디스패처 · [계획] 코드 편집 모델 (다중 커서) · 직접 렌더 | GenesyraScript 문법 · 컴파일러 · LanguageService · Formatter · 프로젝트 심볼 · 게임 검증 · 디버깅 · 테스트 플레이 연동 |
| 지금 Genesyra 가 들고 있는 범용 것: CodeEditor (GUI-UP-04 전 — Custom Control), 과도기 렌더 브리지 | IDE 셸 · 패널 · 파일 서비스 |
