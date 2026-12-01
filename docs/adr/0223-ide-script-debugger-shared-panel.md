# ADR-0223. SandboxIDE 스크립트 디버거 — Studio 디버거 패널을 SandboxGuiKit 으로 옮겨 같이 쓴다 (IDE-P9-01)

- 상태: **Accepted** · 날짜: 2026-12-01
- 관련: [ADR-0211](0211-workspace-debugger-panel-shared-service.md) (Studio 작업 공간 디버거 패널), [ADR-0212](0212-debugger-panel-manual-breakpoints-logpoints.md) (손 중단점 · logpoint),
  [ADR-0134](0134-studio-script-debugger-window.md) (ScriptDebugService), [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md), [docs/ide](../ide/README.md)

## 맥락

Studio 의 스크립트 디버거는 기록 (리플레이) 을 디버그 스레드에서 다시 돌리며 중단점 · 단계 · 지역 · 감시를 보인다.
- 서비스: ScriptDebugService (editor/services — UI 를 모른다, Core 위).
- 화면: GraphicsUI 디버거 패널 (editor/gui/DebuggerPanel — SandboxStudioGui).

IDE 는 SandboxStudioGui 를 링크하지 않는다 (ADR-0217). 그런데 그 패널이 Studio 에서 쓰는 것은 PanelContext 의 테마 하나뿐이다.

## 결정

1. **DebuggerPanel 을 SandboxGuiKit 으로** — 파일은 editor/gui 그대로 두고 CMake 목록만 옮긴다 (ADR-0217 의 GuiKit 과 같은 방법).
   - 생성자가 PanelContext 대신 테마 참조를 받는다. Studio 작업 공간은 `ctx.theme` 을 넘긴다 — 동작 그대로.
   - Studio 시험 (`test_gui_debugger`) 은 생성만 바꿨다.
2. **IDE 연결** (IdeWorkspace)
   - 서비스: 작업 공간이 ScriptDebugService 를 하나 갖는다.
   - 패널: "디버거" (kDebugger — 찾기 결과 옆 탭). 그래서 배치 판을 2 로 올린다 — 판 1 의 저장한 배치는 기본 배치로 (ADR-0221).
   - 기록 · 팩: Sandbox 프로젝트를 열면 기록 = `<프로젝트>/worlds` (서버 · 싱글플레이의 세이브 · 리플레이 기본 폴더), 팩 = `<프로젝트>/content`.
     프로젝트를 닫거나 바꾸면 세션을 닫는다 (중단점은 서비스에 남는다).
   - 중단점: F9 (캐럿 줄) · 줄 번호 칸 왼쪽 끝 (CodeEditor 의 중단점 토글 — Studio 콘텐츠 패널과 같은 칸). 팩 스크립트만 — 프로젝트 경로를
     IdeScriptIndex 로 (팩 id, "scripts/…") 로 바꾼다.
   - 편집기: 지금 문서의 중단점 · 멈춘 줄을 frame 마다, 그리고 문서를 바꿀 때 칠한다.
   - [편집기에서 보기]: 팩 id · 팩 안 경로 → 그 팩 폴더의 파일 · 줄.
   - 서비스의 update (멈췄을 때 미뤄 둔 중단점 바꾸기) 는 패널이 보이지 않아도 frame 마다.
   - 메뉴: 빌드 › 중단점 놓기 · 빼기 (F9) · 디버거, 보기 › 디버거.
3. **[계획]**
   - 설치 패키지 (.sandbox/packages) 의 팩을 쓰는 기록 — 지금 콘텐츠 폴더는 프로젝트의 content/ 하나다.
   - IDE 에서 기록 만들기 (지금은 게임 · 서버가 worlds/ 에 남긴 기록을 연다).
   - 라이브 프로세스에 붙는 디버거 (IPC — IDE-P10).

## 결과

- 얻는 것: IDE 에서 월드 없이 기록을 디버그 재생한다. Studio 와 같은 서비스 · 같은 패널이라 같은 동작이다.
- 시험
  - `unit_ide` "ide debugger" — test_gui_debugger 와 같은 팩 · 기록을 프로젝트의 worlds/ 에 만든다.
    - F9 → 서비스 중단점 (t · scripts/regen.ts · 5) · 줄 번호 칸. JSON 문서는 거절 · 칠하지 않는다.
    - 패널 기록 1 · 열기 (sites 1) · 시작 → Paused · 편집기 멈춘 줄 4.
    - 다른 문서 → 칠하지 않는다 · [편집기에서 보기] → regen.ts 줄 4.
    - 프로젝트 닫기 → 세션 닫힘 · "디버거 없음".
  - `unit_client` "debugger panel" (Studio) 그대로 통과.
