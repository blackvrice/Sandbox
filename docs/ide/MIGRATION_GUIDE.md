# 클라이언트 안 스크립트 IDE → GenesyraIDE 이전 안내

| 지금 (GenesyraClient · Studio) | GenesyraIDE | 언제 |
|-------------------------------|-----------|------|
| 콘텐츠 패널의 코드 편집 | 편집기 패널 (같은 CodeEditor — GenesyraGuiKit) | 지금 |
| `apps/client/ui/ImGuiLayer.hpp` 등 (include 경로) | `apps/shell/…` (GenesyraAppShell). 옛 헤더는 이름만 넘긴다 — 새 코드는 apps/shell 을 include | 지금 (ADR-0217) |
| GenesyraStudioGui 의 DockWorkspace · CodeEditor | GenesyraGuiKit (같은 파일 · 같은 이름) — 새 코드는 GuiKit 을 링크 | 지금 |
| 진단 (`runGuiScriptAnalysis` — 월드의 IEditorHost) | 프로젝트 파일에서 만드는 작업 공간 (IdeScriptIndex — ADR-0218) | 지금 |
| 완성 · hover · 서명 · 정의로 · 참조 · 이름 바꾸기 · 빠른 수정 (콘텐츠 패널 — ADR-0205 ~ 0208) | 같은 키 · 같은 언어 서비스 (ScriptCodeAssist — ADR-0219). [계획] 콘텐츠 패널도 ScriptCodeAssist 로 | 지금 |
| 여러 파일 찾기 (Ctrl+Shift+F — ADR-0213) | 프로젝트 안 검색 · 바꾸기 (Ctrl+Shift+F · H — ADR-0226, 범위는 프로젝트 전체) | 지금 |
| 디버거 패널 (editor/gui/DebuggerPanel — 이제 GenesyraGuiKit) | IDE "디버거" 패널 (같은 클래스 · 같은 ScriptDebugService — ADR-0223) | 지금 |
| GenesyraClient 의 제작 기능 (Studio 홈 · 편집 · 테스트 세션 …) | GenesyraStudio (ADR-0241 — 같은 코드). GenesyraClient 는 게임 (ADR-0242 — 제작 옵션은 "GenesyraStudio 로") | 됨 (2026-12-02) |
| Studio 안 스크립트 편집 (콘텐츠 패널 · 디버거) 지우기 | 두기로 했다 (사용자 선택 2026-12-02) — GenesyraStudio 에 남고, "IDE 에서 열기" 로 GenesyraIDE 와 함께 | — |

규칙: 클라이언트 기능을 먼저 지우지 않는다. IDE 에 같은 기능 · 같은 시험이 생긴 뒤에 지운다.
