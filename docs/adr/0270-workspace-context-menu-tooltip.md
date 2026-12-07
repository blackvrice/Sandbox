# ADR-0270. Studio 작업 공간의 맥락 메뉴 (목록 패널) · 떠 있는 툴팁

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0220](0220-ide-explorer-file-operations-context-menu.md) (DockWorkspace::openContextMenu — IDE 탐색기),
  [ADR-0215](0215-workspace-menu-bar-overlay-manager.md) (OverlayManager), [ADR-0229](0229-workspace-toolbar.md) (툴바 안내),
  [ADR-0269](0269-studio-workspace-palette-command-state.md), [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R3-02 · UI-R3-11

## 맥락

UI-R3-11 (맥락 메뉴 · 툴팁) 은 GUI-UP-03 (팝업 · 메뉴) 을 기다렸다. GraphicsUI 1e071e6 의 OverlayManager 로 메뉴 바 (ADR-0215) 와 IDE 탐색기의
맥락 메뉴 (ADR-0220 — `DockWorkspace::openContextMenu`) 가 들어왔지만, Studio 패널에는 맥락 메뉴가 없었고 (UI-R3-02 의 남은 칸 — ImGui "목록" 창의
"이것만 선택 · 카메라 맞추기 · 지우기 · 그룹 지우기"), 떠 있는 툴팁은 어디에도 없었다 (툴바는 띠 오른쪽 끝에 안내 글만).

## 결정

1. **목록 패널의 오른쪽 누르기** — 패널은 맥락 (개체 id · 그룹 이름 · 접힘) 을 남기고 (`HierarchyPanel::takeContext`), 고르지 않은 개체 줄이면
   그것만 고른다 (ImGui `BeginPopupContextItem` 과 같다). 작업 공간 (`StudioWorkspace::takeIntent`) 이 같은 `openContextMenu` 로 메뉴를 연다:
   개체 = 이것만 선택 · 카메라 맞추기 · (구분선) · 지우기 (편집 권한이 없으면 꺼짐), 그룹 = 접기 / 펴기 · 그룹 지우기 (개체는 그대로).
   항목은 의도 (`WorkspaceIntent`) 로 — 새 의도 `RemoveGroup` 은 앱이 `EditorGroups::remove` (ImGui 창과 같은 호출).
2. 맥락 메뉴 항목의 id 는 `kContextBase` (0x10000) 부터 — 메뉴 바의 항목 표는 frame 마다 다시 만들므로 겹치지 않게 따로 둔다.
3. **툴팁은 DockWorkspace 가 그린다** — 포인터가 `kTooltipFrames` (30) frame 머물면 (3 단위 안) 포인터 오른쪽 아래에 떠 있는 상자 (창 밖이면 왼쪽 ·
   위로). 글은 그 frame 의 `setTooltip` (패널 · 작업 공간이 고른 것 — frame 마다 다시), 없으면 툴바 단추의 안내. 펼친 메뉴 · 떠 있는 창 · 끌기 ·
   분할선 끄는 중에는 없고, 누르기 · 키 · 휠 뒤에는 다시 움직일 때까지 숨긴다. frame 차례로 세어 결정적이다 (시험이 벽시계를 보지 않는다).
   OverlayManager 의 `OverlayKind::tooltip` 팝업은 상자만 그리고 글을 담지 않아 쓰지 않는다 — 같은 겹침 (패널 · 메뉴 위) 에 직접 그린다.

## 결과

- UI-R3-02 · UI-R3-11 Done. IDE (같은 DockWorkspace) 도 툴바가 생기면 같은 툴팁을 얻는다.
- 남은 것: 다른 Studio 패널 (콘텐츠 목록 · 인스펙터 섹션) 의 맥락 메뉴는 그 패널이 같은 길 (`takeContext` → `openContextMenu`) 로 더한다.
