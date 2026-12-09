# ADR-0290. 예전 ImGui 설정을 한 번 옮긴다 — 레이아웃 .ini → .ini.old, studio.json "windows" 지움 (UI-R10-04)

- 상태: **Accepted** · 날짜: 2026-12-08
- 관련: [ADR-0289](0289-remove-imgui-libraries.md) (ImGui 라이브러리 삭제), [ADR-0287](0287-remove-imgui-studio-ui.md) (ImGui Studio UI 삭제 —
  레이아웃은 .guidock 만, "windows" 를 잃는다), [ADR-0178](0178-studio-dock-layout-persistence.md) (GraphicsUI 작업 공간 배치 .guidock),
  [ADR-0167](0167-studio-ux-creator-workflow-tasks.md) (ST-08-2 켜진 창 "windows"), [ADR-0114](0114-studio-layout-settings-file.md) (레이아웃 .ini ·
  studio.json — .ini 부분을 이 ADR 이 대체), 문서 [graphics-ui-refactor TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R10-04

## 맥락

ImGui 셸은 사용자 설정 폴더에 두 가지를 남겼다: `studio/layouts/<이름>.ini` (ImGui 창 배치 텍스트 — 창 이름 · 도크 노드 id · 픽셀) 와
studio.json 의 `"windows"` (켜진 창 이름 — v0.13 ST-08-2). ADR-0287 · 0289 뒤 둘 다 읽는 코드가 없다. 그런데 LayoutService 는 아직 .ini 를
읽고 · 쓰고 · 깨짐 검사하는 API 를 들고 있었고 (쓰는 곳 없음), 목록에 .ini 이름을 섞었으며, Studio 는 레이아웃을 열 때마다 "예전 .ini 는
쓰지 않는다" 를 알렸다. StudioSettings 는 "windows" 를 읽어 모양을 검사했다 (값은 버려진다). 사용자 결정 (2026-12-08): ImGui 대체의 남은
단계를 끝까지.

GUIDOCK 으로 바꾸기는 하지 않는다 — DockLayout 은 안정 패널 ID · 비율로 저장하고 ImGui ini 는 창 이름 · 노드 id · 픽셀이라, 바꾼 결과가
프리셋보다 낫다는 보장이 없다 (MIGRATION_GUIDE 의 판단 그대로).

## 결정

1. **레이아웃 `.ini`** — Studio 가 시작할 때 (안전 모드가 아니면) `LayoutService::retireLegacyLayouts()` 가 폴더의 `*.ini` 를 `*.ini.old` 로
   옮긴다 (지우지 않는다 — 사용자가 되돌리거나 볼 수 있다, 같은 이름의 `.old` 는 바꾼다). 옮긴 파일마다 로그 한 줄 ("예전 ImGui 배치를 …
   로 옮겼다"). 그 이름의 배치는 `.guidock` 이 없으면 프리셋에서 시작한다 (지금과 같다). 한 번 옮기면 다음 실행은 아무 것도 하지 않는다.
2. **studio.json `"windows"`** — 읽지 않는다 (`StudioSettings::windows` 없음, 있다는 것만 `legacyWindows`). 남아 있으면 Studio 가 시작할 때
   `removeStudioSetting(file, "windows")` 로 그 키만 지운다 (다른 키 · 모르는 키는 그대로, 더 새 판이면 지우지 않는다) — 로그 한 줄.
   켜진 창은 작업 공간 배치 (.guidock) 가 든다.
3. **LayoutService 는 .guidock 만** — `isLayoutText` · `fileFor` · `loadActive` · `save` · `saveAs` · `kMaxBytes` 를 지운다 (ImGui 텍스트 API — 쓰는
   곳 없음). `select(name)` 은 `Expected<void>` (텍스트를 돌려주지 않는다 — 이름 검사 · 기억만). `names()` 는 `.guidock` 이 있는 이름만.
   Studio 가 레이아웃을 열 때 "예전 .ini 는 쓰지 않는다" 알림은 없다 (시작 때 옮겼다).
4. **StudioShell** — `openWindowNames` · `applyWindowNames` · `ShellState::presetSetsView` (ImGui 셸의 "windows" 왕복 — 쓰는 곳 없음) 를 지운다.
5. 안전 모드 · 더 새 studio.json 은 아무 것도 옮기거나 지우지 않는다 (지금 규칙 그대로).

## 결과

- 얻는 것: 사용자 폴더에 읽히지 않는 ImGui 설정이 조용히 남지 않는다 (옮겼다는 로그가 있다 · 파일은 .old 로 남는다). LayoutService ·
  StudioSettings 에 ImGui 형식의 흔적이 없다.
- 잃는 것: 예전 ImGui 배치 · 켜진 창 목록은 GraphicsUI 배치로 이어지지 않는다 (프리셋에서 시작 — ADR-0287 에서 이미 잃었다).
- 시험: `test_layout_service` (.ini → .ini.old · 한 번만 · 안전 모드 · removeStudioSetting — 다른 키 그대로 · 없는 키는 쓰지 않음 · 더 새 판),
  CTest `studio_layout` 5 단계 (헤드리스 Studio — .ini.old · "windows" 지움 · 다른 키 그대로 · 다음 실행은 옮기지 않음).
