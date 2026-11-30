# ADR-0219. SandboxIDE 의 스크립트 언어 기능 — 공용 ScriptCodeAssist (완성 · hover · 서명 · 정의로 · 참조 · 이름 바꾸기 · 빠른 수정, IDE-P7-02)

- 상태: **Accepted** · 날짜: 2026-11-30
- 관련: [ADR-0218](0218-ide-diagnostics-from-project-files.md) (IDE 의 스크립트 작업 공간 · 진단), [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md)
  (SandboxGuiKit), Studio 콘텐츠 패널의 같은 기능 [ADR-0205](0205-workspace-script-completion-inline-popup.md) (완성) ·
  [ADR-0206](0206-workspace-script-hover-signature-tip.md) (hover · 서명) · [ADR-0207](0207-workspace-script-index-navigation.md) (색인) ·
  [ADR-0208](0208-workspace-script-drafts-rename-inline-input.md) (이름 바꾸기), [docs/ide](../ide/README.md)

## 맥락

Studio 콘텐츠 패널 (`editor/gui/ContentPanel`) 은 완성 · hover · 서명 · F12 · Shift+F12 · Ctrl+. · F2 를 한다. 그 코드는 두 곳에 나뉘어 있다.
- 패널 (키 · 떠 있는 목록 · 설명 · 입력 칸 · 캐럿) — 콘텐츠 종류 · 항목 · drafts · 역할 (`m_view.editable`) 상태와 섞여 있다.
- 앱 (`runGuiScriptAnalysis`) — 월드의 ContentDatabase 로 작업 공간을 만들어 언어 서비스를 부른다.

SandboxIDE 는 월드가 없고 작업 공간은 프로젝트 파일에서 만든다 (ADR-0218). 패널 코드를 IDE 에 베끼면 같은 키 · 같은 동작이 두 벌이 된다.

## 결정

1. **ScriptCodeAssist** (editor/gui, SandboxGuiKit) — 코드 편집 컨트롤 하나에 붙는 SandboxScript 언어 기능. 콘텐츠 패널과 같은 키 · 같은 ScriptAssist
   (300 ms 지연 · 완성 세션 · hover 기억) · 같은 언어 서비스 (`script::complete` · `hover` · `findDefinition` · `findReferences` · `renameSymbol` ·
   `quickFixes`) · 같은 떠 있는 목록 · 설명 · 입력 칸 (CodeEditor — ADR-0205 · 0206 · 0208).
   - 작업 공간은 소비자가 준다 (`Hooks::workspace(text)`). 다른 파일의 일도 소비자가 한다: 정의로 (`navigate`), 참조 목록 (`references`),
     이름 바꾸기의 다른 파일 (`renameOthers`), 안내 줄 (`message`).
   - 소비자는 편집기의 Changed · KeyHook 에서 `changed()` · `key()` 를, frame 마다 `frame(now, focused)` 를 부른다. 물음 (완성 · 색인 · hover) 은 그
     frame 에 답한다 — 앱을 거치지 않는다.
   - 진단도 이것이 한다 (ADR-0218 의 지연 · 밑줄). 시각은 `setTime` — 입력을 넣기 전에 준다 (편집의 지연이 앞 frame 시각으로 계산되지 않게).
2. **IDE 연결** (IdeEditorPanel · IdeWorkspace).
   - 작업 공간 = `IdeScriptIndex::workspace` (지금 문서 · 열린 다른 문서의 저장 안 한 글). 작업 공간 경로 → 프로젝트 경로는
     `IdeScriptIndex::relOf` ("scripts/…" = 지금 팩, "@팩/…" = 그 팩 · 설치 패키지).
   - F12 가 다른 파일이면 그 파일을 열고 그 자리로. 설치 패키지 (`.sandbox/packages`) 의 파일은 **읽기 전용** 으로 연다 (상태 표시줄 "읽기
     전용"). 읽기 전용 문서는 보기만 — 완성 · 빠른 수정 · 이름 바꾸기를 하지 않는다.
   - Shift+F12 는 새 패널 "찾기 결과" (`kReferences`) 에 "경로:줄  미리보기". 누르면 그 자리로. 키보드는 편집기에 남는다.
   - F2 의 다른 파일 편집은 그 문서를 열어 고친 글로 둔다 (탭 ● — **저장은 사용자가**). 하나라도 열 수 없으면 (프로젝트 밖 팩 · 설치 패키지)
     아무것도 고치지 않는다. 이 파일은 한 되돌리기 단계.
   - 의존 팩에 선언된 이름은 언어 서비스가 거절한다 ("그 팩에서 바꾼다") — Studio 와 같은 규칙이다.
   - 메뉴: 편집 (완성 · 빠른 수정 · 이름 바꾸기 — 쓸 수 있는 팩 스크립트), 이동 (정의로 · 참조 — 팩 스크립트), 보기 (찾기 결과).
3. **콘텐츠 패널은 이번에 바꾸지 않는다.** 같은 동작이 이미 시험으로 묶여 있고 (test_gui_dock_workspace), 패널 상태 (종류 · drafts · 역할 · 다른 항목
   열기) 와 얽혀 있다. [계획] 콘텐츠 패널이 ScriptCodeAssist 를 쓰게 바꾼다 (작업 공간 = 콘텐츠 DB, 다른 파일 = drafts) — 그때 패널의 같은 코드를 지운다.
4. 여러 파일 찾기 (Ctrl+Shift+F) 는 여기 넣지 않는다 — IDE 는 스크립트 작업 공간이 아니라 프로젝트 전체를 찾아야 한다 (IDE-P4-07).

## 결과

- 얻는 것: IDE 에서 월드 없이 Studio 와 같은 언어 기능. 같은 키 · 같은 동작을 한 클래스에 둔다 (콘텐츠 패널을 옮기면 한 벌).
- 당분간 같은 동작이 두 곳 (ContentPanel 과 ScriptCodeAssist) 에 있다 — 위 3 의 [계획] 까지.
- 시험: `unit_ide` "ide language (ADR-0219)" (F12 다른 팩 · Shift+F12 찾기 결과와 누르기 · hover 0.35 초 · Ctrl+Space 완성 · Esc · Enter 넣기 ·
  서명 '(' · ')' · F2 의존 팩 거절 · 같은 팩 다른 파일 이름 바꾸기 (저장 안 한 문서 · 디스크 그대로 · 캐럿 · 한 단계 Ctrl+Z) · 팩 밖 파일은 꺼짐),
  "ide language: 설치 패키지는 읽기 전용" (F12 로 연 설치 패키지 = 읽기 전용 · F2 거절 · Ctrl+. 빠른 수정 넣기).
