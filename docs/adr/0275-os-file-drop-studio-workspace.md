# ADR-0275. 바깥 (OS) 파일 끌어 놓기 — 플랫폼 FilesDropped · Studio 작업 공간의 탐색기 · 장면

- 상태: **Accepted** · 날짜: 2026-12-07
- 관련: [ADR-0017](0017-physical-keys-event-queue-headless-window.md) (PlatformEvent), [ADR-0272](0272-studio-panel-drag-drop.md) (패널 사이 끌어다 놓기),
  [ADR-0167](0167-studio-ux-creator-workflow-tasks.md) (ProjectFiles), [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R3-10

## 맥락

UI-R3-10 의 남은 반쪽은 파일 관리자에서 Studio 창으로 파일을 끌어 넣는 것이었다. 플랫폼 층에 그 이벤트가 없었고 (PlatformEvent 는
키 · 글자 · 포인터 · 창 상태뿐), 바깥 파일을 프로젝트에 복사하는 서비스도 없었다 (ProjectFiles 의 복제는 프로젝트 안끼리, 에셋 창의
[가져오기] 는 assets/ 에 이미 있는 파일에 id 를 줄 뿐).

## 결정

1. **플랫폼** — `PlatformEvent` 에 `FilesDropped{position, paths}` (UTF-8 절대 경로, 놓은 차례, 논리 좌표). `IWindow::setFileDropEnabled`
   (기본 끔 · 아무것도 하지 않음) · `fileDropEnabled`. Win32 가 구현 — `DragAcceptFiles`, `WM_DROPFILES` → `DragQueryPoint` ·
   `DragQueryFileW` · `DragFinish` (shell32). X11 (XDND) · Wayland (wl_data_device) · Cocoa (NSDraggingDestination) 는 [계획] — 켜도
   이벤트가 오지 않는다. HeadlessWindow 는 켬 상태를 들고 시험은 `inject(FilesDropped{…})`.
2. **켜는 때** — Studio 가 GraphicsUI 작업 공간을 그린 frame 에만 켠다 (`m_guiWorkspaceDrawn` — ImGui 셸 · 게임은 받지 않는다, 커서도
   "놓을 수 없음" 그대로).
3. **서비스** — `services::importExternalFiles(projectDir, destFolderRel, files)` → `ExternalImport{imported, skipped}`. 일반 파일만 복사
   (폴더 · 심볼릭 링크 · .meta · 없는 것은 그 파일만 건너뛰고 이유를 남긴다), 이름은 경로 규칙 (`checkRelativePath`), 같은 이름은
   `<이름>_2<확장자>` … (덮어쓰지 않는다), assets/ 아래에 넣은 것이 있으면 `asset::importAssets` (새 id). 넣을 폴더 자체가 틀리면 오류.
4. **작업 공간** — `StudioWorkspace::dropExternalFiles(창 논리 좌표, 경로)` 가 놓은 그룹의 앞 패널을 찾는다:
   - 프로젝트 탐색기 → 그 자리의 폴더 (`ProjectExplorerPanel::dropFolderAt` — 폴더 줄 = 그 폴더, 파일 줄 = 그 위, 빈 곳 = assets),
   - 장면 → assets (없으면 앱이 만든다) 에 넣고 가져온 첫 그림을 놓은 자리의 개체로 (패널 사이 끌기와 같은 `dropSpriteOnWorld`),
   - 그 밖 · 프로젝트 밖 → 탐색기 상태 줄.
   의도는 `ImportExternalFiles` (command = 폴더, json = 경로, value = 0 탐색기 · 1 장면, at) — 다음 `takeIntent` 가 먼저 돌려준다.
   앱 (`importGuiExternalFiles`) 이 서비스를 부르고 탐색기를 다시 훑고 FilesChanged (에셋 · UI 문서 목록 — ImGui 탐색기와 같은 처리),
   결과 ("n 개를 폴더 에 가져왔다 · 건너뜀 …") 는 탐색기 상태 줄.

## 결과

- UI-R3-10 Done (Windows). Linux · macOS 의 파일 놓기 이벤트는 그 플랫폼 단계 ([계획]).
- 시험: `unit_editor` "project files (UI-R3-10, ADR-0275)", `unit_client_dock` "workspace (UI-R3-10, ADR-0275)" (놓은 패널 · 폴더 · 상태 줄),
  app (헤드리스 창에 FilesDropped — 장면 = assets/ 복사 · 새 id · dropSpriteOnWorld 의 이유, 탐색기 = 그 폴더 · 다시 훑기). 실제 파일
  관리자에서 끄는 것은 실기 (QA — R8-01 의 DnD).
