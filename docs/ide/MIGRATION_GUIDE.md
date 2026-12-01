# 클라이언트 안 스크립트 IDE → SandboxIDE 이전 안내

| 지금 (SandboxClient · Studio) | SandboxIDE | 언제 |
|-------------------------------|-----------|------|
| 콘텐츠 패널의 코드 편집 | 편집기 패널 (같은 CodeEditor — SandboxGuiKit) | 지금 |
| `apps/client/ui/ImGuiLayer.hpp` 등 (include 경로) | `apps/shell/…` (SandboxAppShell). 옛 헤더는 이름만 넘긴다 — 새 코드는 apps/shell 을 include | 지금 (ADR-0217) |
| SandboxStudioGui 의 DockWorkspace · CodeEditor | SandboxGuiKit (같은 파일 · 같은 이름) — 새 코드는 GuiKit 을 링크 | 지금 |
| 진단 (`runGuiScriptAnalysis` — 월드의 IEditorHost) | 프로젝트 파일에서 만드는 작업 공간 (IdeScriptIndex — ADR-0218) | 지금 |
| 완성 · hover · 서명 · 정의로 · 참조 · 이름 바꾸기 · 빠른 수정 (콘텐츠 패널 — ADR-0205 ~ 0208) | 같은 키 · 같은 언어 서비스 (ScriptCodeAssist — ADR-0219). [계획] 콘텐츠 패널도 ScriptCodeAssist 로 | 지금 |
| 여러 파일 찾기 (Ctrl+Shift+F — ADR-0213) | 프로젝트 안 검색 · 바꾸기 (Ctrl+Shift+F · H — ADR-0226, 범위는 프로젝트 전체) | 지금 |
| 디버거 패널 (editor/gui/DebuggerPanel — 이제 SandboxGuiKit) | IDE "디버거" 패널 (같은 클래스 · 같은 ScriptDebugService — ADR-0223) | 지금 |
| 클라이언트 안 스크립트 IDE 지우기 | IDE-P14 — 기능 동등 시험이 통과한 뒤 | 마지막 |

규칙: 클라이언트 기능을 먼저 지우지 않는다. IDE 에 같은 기능 · 같은 시험이 생긴 뒤에 지운다.
