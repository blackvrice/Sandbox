# ADR-0271. Studio GraphicsUI 프로젝트 탐색기

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0270](0270-workspace-context-menu-tooltip.md) (맥락 메뉴), [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R3-01

## 맥락

GraphicsUI 작업 공간에는 프로젝트 파일 트리가 없었다 (ImGui "프로젝트" 창만). 파일 일 (새 폴더 · 이름 바꾸기 · 옮기기 · 복제 · 휴지통 · 새 스크립트
자리) 은 이미 UI 없는 서비스 `services::ProjectFiles` 에 있다.

## 결정

1. `editor/gui/ProjectExplorerPanel` — 같은 서비스 위의 패널 (탭 "프로젝트", `StudioWorkspace::kExplorer` = 21, 목록 뒤 탭). 앱이 frame 마다
   `setProject` (월드 안 = 프로젝트 폴더), 패널은 바뀐 뒤 · 120 frame 마다 다시 훑는다. 폴더 접기 (두 번 누르기 · Enter), 거르기 (거르는 중에는
   모두 편다), 이름은 위의 한 줄 칸 (Enter 하기 · Esc 그만), F2 · Delete · Shift+F10, 줄을 끌어 폴더 줄에 놓으면 옮기기 (빈 곳 = 맨 위).
2. **패널 메뉴** — `PanelContext::menu` (`PanelMenuItem` — 글 · 일 · 켜짐 · 구분선). 작업 공간이 `takeIntent` 에서 `openContextMenu` 로 열고
   (id = `kPanelMenuBase` 0x20000 부터), 고르면 그 일을 부른다. 휴지통은 한 번 더 묻는 메뉴 (휴지통으로 · 참조가 있어도 · 그만). 지킴 경로
   (project.json · content · assets · worlds) 는 꺼진 항목.
3. 앱에 가는 일은 의도 — `OpenProjectFile` (.ts = 팩이 아는 스크립트면 `showScriptLine`, 팩을 읽은 뒤 생긴 파일이면 디스크 글로 새 항목
   `ContentPanel::openScriptText`, 그 밖은 상태 줄), `NewScriptFile` (ImGui 와 같은 `createScriptFile` — 틀을 팩 파일에 저장 후 열기),
   `ProjectFilesChanged` (`applyProjectExplorerAction` FilesChanged — 에셋 · UI 문서 목록 · 옮긴 에셋 스프라이트, `asset` = 에셋 id).

## 결과

- UI-R3-01 Done. 다른 패널도 `PanelContext::menu` 로 맥락 메뉴를 연다.
- 남은 것: 패널 사이 끌어다 놓기 (R3-10 — 에셋을 장면 · 인스펙터로), 그림 썸네일 (R3-04).
