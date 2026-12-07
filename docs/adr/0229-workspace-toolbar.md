# ADR-0229. 작업 공간 툴바 — DockWorkspace 메뉴 바 아래 띠 + Toolbar (GraphicsUI Button, SandboxGuiKit), SandboxIDE · Studio 가 같이 (IDE-P3-06 · UI-R2-04)

- 상태: **Accepted** · 날짜: 2026-12-01
- 관련: [ADR-0189](0189-workspace-status-bar-footer-notices-pane.md) (아래 띠), [ADR-0215](0215-workspace-menu-bar-overlay-manager.md) (메뉴 바),
  [ADR-0228](0228-ide-settings-screen-property-grid.md) (IDE 설정), graphics-ui-refactor UI-R2-04 (남은 것: 툴바), [docs/ide](../ide/README.md)

## 맥락

ImGui Studio 셸에는 툴바가 있다 (툴 · 되돌리기 · 플레이 · 저장 · 빌드 · 테스트 — StudioShell::toolbar). GraphicsUI 작업 공간 (Studio · SandboxIDE) 에는
메뉴 바 · 아래 띠 · 떠 있는 창만 있다 (UI-R2-04 Partial — 남음: 툴바, IDE-P3-06 Todo). 자주 쓰는 명령 (저장 · 빌드 · 실행) 을 한 번 눌러 할 수 없다.

## 결정

1. **DockWorkspace 의 툴바 띠** (`setToolbar(items)` · `toolbar()` · `toolbarBounds()` · `kToolbarPane`).
   - 메뉴 바 바로 아래, 높이 `Toolbar::kHeight` (34). 도킹은 그 아래에서 배치한다 (아래 띠와 같이 도킹 밖 — 저장한 배치와 상관없다).
   - 자기 UiHost 의 화면 하나 (아래 띠와 같은 Pane). **포인터만** 받는다 — 키 포커스를 가져가지 않는다 (같은 일은 메뉴 · 단축키 · 팔레트로).
   - 누른 단추의 command_id 는 메뉴 바와 같은 `takeMenuCommand` — 쓰는 곳은 한 길로 처리한다.
   - 같은 목록이면 아무 일도 하지 않는다 (frame 마다 불러도 된다). 단추 · 구분선의 모양이 바뀔 때만 다시 mount 하고, 켜짐 · 글만 바뀌면
     그 자리에서 바꾼다 (hover · 누름을 잃지 않는다). 빈 목록 = 띠 없음.
2. **Toolbar** (editor/gui, SandboxGuiKit) — 단추는 GraphicsUI Button (hover · 누름 · 떼면 실행 — kit::bindButton), 구분선, 오른쪽 끝에 hover 한
   단추의 안내 ("빌드 · Ctrl+B", 꺼졌으면 "(지금은 쓸 수 없다)"). 평평한 단추 (평소엔 바탕 없음, hover · 누름 · 켜진 토글만 칠한다), 글자 단추
   (아이콘 묶음은 없다 — [계획]). 꺼진 단추는 흐리게 · 누르지 못한다.
3. **SandboxIDE** — 열기 · 저장 · 모두 저장 | 검사 · 빌드 · 실행 · 테스트 세션 · 중지 | 프로젝트에서 찾기 · 명령 팔레트 · 설정.
   - 메뉴와 같은 Command · 같은 켜짐 (refreshMenu 가 같이 만든다).
   - 보기 › 툴바 (체크) · 설정 화면 "모양 › 툴바" 로 끄고 켠다 — ide.json `toolbar` (기본 true, 판 그대로 — ADR-0228 과 같은 규칙).
4. **Studio GraphicsUI 작업 공간** — ImGui 툴바와 같은 갈래의 명령: 툴 다섯 | 되돌리기 · 다시 | 플레이 · 멈춤 · 일시정지 · 한 틱 | 저장 · 빌드 ·
   서버 + 클라이언트 · 테스트 끝내기. 앱의 명령 표 (CommandService) 에 등록된 것만, 켜짐 = when, 누르면 메뉴와 같은 RunCommand.
   - [계획] 지금 툴의 눌린 모양 · 모드 배지 · 플레이/멈춤 한 칸 — 명령 표에 상태 (checked) 가 없다. 그때 CommandSpec 에 상태를 더한다.

## 결과

- 얻는 것: IDE · Studio 작업 공간에서 자주 쓰는 명령을 한 번 눌러 한다. 메뉴 · 팔레트 · 툴바가 같은 명령 · 같은 켜짐이다.
- 잃는 것: 도킹이 34 단위 낮아진다 (끌 수 있다 — IDE). Studio 앱 시험 하나는 인스펙터 줄이 보이게 창을 720 → 800 으로 키웠다.
- IDE-P3-06 Done. UI-R2-04 는 툴의 눌린 모양 · 모드 배지까지 Partial.
- 시험:
  - `unit_client` "workspace toolbar": 등록된 명령만 · 구분선 · 띠 자리 · 도킹은 아래 · hover 안내 · 꺼진 단추 · 누르면 RunCommand ·
    포커스 그대로 · 켜짐만 바뀌면 다시 mount 하지 않음 (hover 남음) · 빈 목록 = 띠 없음.
  - `unit_ide` "ide toolbar": 단추 차례 · 메뉴와 같은 켜짐 · 안내 · 저장 단추 (디스크 · 포커스) · 설정 · 팔레트 단추 · 보기 › 툴바 끄기 ·
    설정 왕복.
