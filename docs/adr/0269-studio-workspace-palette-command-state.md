# ADR-0269. Studio GraphicsUI 작업 공간의 명령 팔레트 · 명령의 켜진 상태 (툴바 눌린 모양 · 메뉴 체크)

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0215](0215-workspace-menu-bar-overlay-manager.md) (작업 공간 메뉴 바), [ADR-0227](0227-command-palette-modal-pane.md) (CommandPalette),
  [ADR-0229](0229-workspace-toolbar.md) (툴바), [ADR-0189](0189-workspace-status-bar-footer-notices-pane.md) (상태 표시줄 · 모드 배지),
  [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R2-04 · UI-R2-08

## 맥락

UI-R2-04 (메뉴 · 툴바 · 상태 표시줄) 와 UI-R2-08 (명령 팔레트 · 단축키) 의 남은 칸:

- Studio 의 GraphicsUI 작업 공간에서 `studio.palette` (Ctrl+Shift+P) 는 ImGui 팔레트를 열었다 — 떠 있는 GraphicsUI 팔레트 (CommandPalette,
  ADR-0227) 는 SandboxIDE 만 썼다.
- GraphicsUI 툴바는 지금 툴 · 일시정지 · 빌드 중의 **눌린 모양** 이 없었다. ImGui 툴바는 셸 입력 (ShellInputs) 에서 보지만, 작업 공간의 툴바 ·
  메뉴는 명령 표 (CommandService) 만 보고 명령 표에는 상태가 없었다.

## 결정

1. **`CommandService::setChecked(id, fn)` · `checked(id)` · `checkable(id)`** — 등록한 명령에 켜진 상태를 따로 단다. `CommandSpec` 에 칸을 더하지
   않는다: 명령 표를 만드는 곳 (Studio · IDE · 시험) 마다 위치 초기화를 고치게 되고 (GCC `-Wmissing-field-initializers`), 상태가 있는 명령은 몇
   개뿐이다.
2. Studio (StudioApplication) 가 상태를 단다 — ImGui 툴바와 같은 원천: `tool.*` (지금 툴), `world.pause`, `studio.build` (빌드 중), `view.grid`,
   `view.developer-panels`, `view.graphicsui-workspace`, `view.console`, `view.script-debugger`, `view.theme-*`.
3. 작업 공간 툴바의 단추 `checked` = `CommandService::checked`, 메뉴의 명령 항목은 상태가 있으면 체크 칸 (`MenuItemKind::checkbox`). 켜짐 · 상태만
   바뀌면 툴바는 그 자리 (다시 mount 하지 않는다 — ADR-0229 그대로).
4. **모드 배지** (편집 · 테스트 플레이 · 기록 · 재생) 는 작업 공간의 **아래 상태 표시줄** (ADR-0189 — 같은 원천) 에 둔다. 툴바에 또 그리지 않는다.
5. **`StudioWorkspace::openPalette()`** — DockWorkspace 의 떠 있는 창에 CommandPalette (명령 표 전체 · 켜짐 = when). 고르면 RunCommand (메뉴 ·
   툴바와 같은 길 — 앱의 CommandService 가 실행), Esc 는 닫기만. `studio.palette` 는 작업 공간이 열려 있으면 이것을, 아니면 ImGui 팔레트를 연다.

## 결과

- UI-R2-04 · UI-R2-08 Done — GraphicsUI 작업 공간이 ImGui 셸의 메뉴 · 툴바 · 상태 표시줄 · 팔레트 · 단축키 표와 같은 명령 · 상태를 쓴다.
- 비용: 상태를 단 명령은 매 frame 함수 하나를 부른다 (메뉴 · 툴바를 다시 만들 때 — 열 개 남짓).
- 남은 것: 툴바의 글이 상태로 바뀌는 것 ("일시정지" ↔ "재개", "빌드 중…") 은 ImGui 만 — 작업 공간은 눌린 모양으로 같은 뜻을 보인다.
