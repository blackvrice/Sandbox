# ADR-0272. Studio 작업 공간의 패널 사이 끌어다 놓기

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0271](0271-studio-project-explorer-panel.md) (프로젝트 탐색기), [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R3-10

## 맥락

ImGui Studio 에는 두 끌어다 놓기가 있다 — 에셋을 월드 (창이 없는 곳) 에 놓으면 그 그림의 개체 (`dropSpriteOnWorld` — v0.13 ST-08-5), UI 디자이너의
image 에 놓으면 그 그림의 머티리얼 (`dropAssetOnImage` — v0.10 ST-06-3). GraphicsUI 작업 공간에는 패널 안 끌기 (탐색기의 옮기기) 만 있었다.
패널마다 UiHost 가 따로라 GraphicsUI 의 DragDropManager (한 호스트 안) 로는 패널을 건너지 못한다.

## 결정

1. **원천이 끝까지 쥔다** — 탐색기는 줄을 누르면 `capturePointer` (DockWorkspace 도 누른 패널에 놓을 때까지 포인터를 보낸다 — ADR-0187). 목록 밖에서
   놓으면 의도 `DropProjectFile` (경로 · 에셋 id · 탐색기 패널의 UI 단위 자리). 끄는 동안 목록 밖이면 상태 줄이 놓을 곳을 알린다, Esc = 그만.
2. **작업 공간이 놓은 패널을 찾는다** (`StudioWorkspace::dropProjectFile`) — 자리를 작업 공간 단위로 바꿔 그 자리 그룹의 앞 탭:
   UI 디자이너 = `GameUiDesignerPanel::dropAsset` (고른 image 노드 — 앱에 가지 않는다), 장면 = 의도 `DropAssetOnScene` (에셋 id · 창 논리
   좌표 — 앱이 카메라로 월드 자리 · `dropSpriteOnWorld`), 그 밖 · id 없는 파일 = 탐색기 상태 줄.
3. UI 디자이너의 일은 서비스로 — `services::dropAssetOnUiImage` (ImGui 창의 `dropAssetOnImage` 도 이것을 부른다 — image 노드가 아니면 거절).

## 결과

- UI-R3-10 의 패널 사이 칸 완료. 다른 원천 (콘텐츠 목록의 Prefab → 장면 등) 도 같은 길 (원천이 쥐고 · 의도 · 작업 공간이 놓은 패널) 로 더한다.
- 남은 것: 바깥 파일 (OS 파일 끌어 놓기) — 플랫폼 (`platform::PlatformEvent`) 에 파일 놓기 이벤트가 없다. 그것이 먼저다.
