# ADR-0227. 떠 있는 명령 팔레트 — DockWorkspace 의 떠 있는 창 + CommandPalette (SandboxGuiKit), SandboxIDE 가 먼저 (IDE-P3-09 · UI-R2-08)

- 상태: **Accepted** · 날짜: 2026-12-01
- 관련: [ADR-0215](0215-workspace-menu-bar-overlay-manager.md) (메뉴 바), [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md) (SandboxGuiKit),
  graphics-ui-refactor UI-R2-08 (명령 팔레트 · 단축키 — 남은 것: 떠 있는 팔레트), [docs/ide](../ide/README.md)

## 맥락

명령이 늘었다 (IDE 메뉴 7 개 · 50 개 넘는 항목). Studio 에는 ImGui 명령 팔레트가 있다. 그러나 GraphicsUI 작업 공간의 떠 있는 팔레트는 없다
(UI-R2-08 Partial — 오버레이 · GUI-UP-03). DockWorkspace 는 패널 (도킹) · 아래 띠 · 메뉴 (OverlayManager) 만 그린다. 글 칸이 있는 화면을 도킹 위에
띄울 자리가 없다. OverlayManager 의 팝업은 그리기 · 히트 테스트만 하고 글 입력 컴포넌트를 담지 않는다.

## 결정

1. **DockWorkspace 의 떠 있는 창** (`openModal` · `closeModal` · `modalOpen` · `kModalPane`).
   - 화면 하나를 자기 UiHost 에 띄운다 (패널 · 아래 띠와 같은 Pane). 자리는 가운데 · 위에서 15 %, 창보다 크면 줄인다.
   - 열린 동안 키 · 글자 · 포인터는 모두 그 창으로 (펼친 메뉴가 먼저). 창 밖 누르기 = 닫기 — 아래 패널을 누르지 않는다.
   - IME 자리 (textInput) · 글자 칸 (textFocused) · wantsKeyboard · wantsPointer 도 그 창이다.
   - 닫기는 다음 feed · frame 처음에 한다 — 창이 자기 이벤트 안에서 닫아도 호스트를 지우지 않는다.
   - 그리는 차례: 패널 → 아래 띠 → 떠 있는 창 → 펼친 메뉴 (overlay).
2. **CommandPalette** (editor/gui, SandboxGuiKit) — CommandService (Studio 의 명령 표 — 같은 search) 위의 화면.
   - 찾기 칸 (열면 포커스), 결과 목록 (제목 · 단축키 또는 keyHint · 꺼진 명령은 흐리게), 안내 줄.
   - ↑↓ (끝에서 돌아간다) · PgUp · PgDn · Enter = 고른 명령 (켜진 것만 — 닫고 pick), Esc = 닫기, 줄 누르기 = 그 명령.
   - 실행은 쓰는 곳 (pick) 이 한다. 명령 표 · 테마는 빌린다.
3. **SandboxIDE**
   - Ctrl+Shift+P · F1 · 보기 › 명령 팔레트.
   - 명령 표는 열 때 **지금 메뉴를 펼쳐** 만든다: "파일 › 저장" · 단축키는 keyHint (보이기만 — 키는 작업 공간이 듣는다) · 켜짐은 메뉴 그대로 ·
     하위 메뉴 (최근 프로젝트) · 확인 칸 (켜짐 · 꺼짐). 메뉴와 팔레트가 어긋나지 않는다.
   - 고른 명령은 다음 frame 에 메뉴와 같은 길 (dispatch) 로 — 팔레트는 이미 닫혔다.
4. **[계획] Studio 작업 공간 연결** (UI-R2-08 의 남은 것) — `studio.palette` (Ctrl+Shift+P) 가 GraphicsUI 작업 공간이면 이 팔레트를 연다 (앱의 명령 표
   그대로). ImGui 팔레트는 ImGui 셸에 남는다.

## 결과

- 얻는 것: 키보드만으로 모든 IDE 명령을 이름으로 찾아 실행한다. 같은 떠 있는 창에 다른 화면 (설정 · 빠른 열기 [계획]) 도 띄울 수 있다.
- IDE-P3-09 Done. UI-R2-08 은 Studio 연결까지 Partial.
- 시험: `unit_ide` "ide palette".
  - Ctrl+Shift+P → 떠 있는 창 크기 · 펼친 명령 ("파일 › 저장" keyHint Ctrl+S · 최근 하위 메뉴).
  - 글자는 팔레트로 (편집기 그대로) · "밝게" → 테마 하나 → Enter → 닫힘 · 테마 light.
  - 꺼진 명령 Enter → 그대로 · Esc 닫기 · F1 · ↓↑ (돌아감) · 밖 누르기 닫기 (아래를 누르지 않음) · 줄 누르기 → 찾기 결과 패널.
  - Studio 작업 공간 시험 (`unit_client` dock · workspace) 은 DockWorkspace 를 바꾼 뒤 그대로.
