# ADR-0287. 예전 ImGui Studio UI 를 지운다 — 셸 · 창 · `--ui imgui` (UI-R10-01)

- 상태: **Accepted** · 날짜: 2026-12-08 · 결정 7 (ImGuiLayer 를 프레임 운반으로 남김) 은 [ADR-0288](0288-game-runtime-ui-graphicsui-window-frame.md) 로 **Superseded**
- 관련: [ADR-0284](0284-studio-default-ui-graphicsui.md) (기본 UI = GraphicsUI — `--ui imgui` 를 UI-R10 까지 남긴다 → 이 ADR 이 대체),
  [ADR-0179](0179-workspace-in-world-passthrough-scene.md) (프로젝트 안의 작업 공간), [ADR-0178](0178-studio-dock-layout-persistence.md)
  (작업 공간 배치 `.guidock`), [ADR-0118](0118-studio-shell-dockspace-design-system.md) (ImGui 셸), 문서 [UI-R10](../graphics-ui-refactor/phases/UI-R10.md) ·
  [FEATURE_MATRIX](../graphics-ui-refactor/FEATURE_MATRIX.md)

## 맥락

기본 UI 가 GraphicsUI 가 된 뒤 (ADR-0284) 예전 ImGui 셸 · 창 (`editor/ui/*` 14 묶음, `apps/client/ui` 의 진단 · 접속자 · 월드 · 게임 ·
스크립트 프로파일 창) 은 `--ui imgui` 와 실행 중 "기존 UI 로" 뒤에만 남았다. 사용자 결정 (2026-12-08): ImGui 를 GraphicsUI 로 대체하는
나머지 단계를 끝까지 — 그 첫 단계가 Studio 의 ImGui 화면을 지우는 것 (UI-R10-01). 렌더 쪽 (ImGuiLayer 를 프레임 운반으로 쓰는 길 · 과도기
브리지 · `render/imgui` · `theme/imgui` · `external/imgui`) 은 다음 단계 (UI-R10-02 · 03) 이고 게임 런타임 UI (UI-R7-01) 가 그 앞이다.

## 결정

1. **지운다**: `editor/ui/` 전부 (콘텐츠 · 인스펙터 · 편집 · 목록 · 레이아웃 · 명령 팔레트 · 콘솔 · 빌드 · 테스트 · 에셋 · 프로젝트 ·
   UI 디자이너 · 스크립트 편집기 · 스크립트 디버거 · 트리거 폼 · 트리거 캔버스 · 테마 별칭), `apps/client/ui/` 의 `DebugPanels` ·
   `PlayersPanel` · `WorldPanel` · `GamePanel` · `ScriptPanel`, `StudioShell` 의 ImGui 메뉴 · 툴바 · 도크 (DockBuilder) · 그리기,
   `StudioHome` 의 ImGui 홈 · 복구 창, 홈 화면의 "기존 UI 로" 단추 (`SwitchToClassic`), 명령 `view.graphicsui-workspace`.
   GenesyraEditor 는 GenesyraImGuiTheme · sbx_imgui 를 링크하지 않는다.
2. **UI 없는 규칙은 남긴다 — 자리를 옮겨서**:
   - `editor/ContentEdit` (GenesyraEditor) — 콘텐츠 창의 그리기 아닌 부분 그대로: `checkContentEdit` · `contentTemplate` ·
     `contentEditValue` · `saveScriptEdit` · `scriptIdForFile` · `createScriptFile (db, docs, file)` · `scriptTemplate` · `scriptExcerpt`,
     `ContentIssue` · `SavedScript`. GraphicsUI 콘텐츠 패널의 모델 · Studio 앱 (탐색기의 새 스크립트) 이 쓴다.
   - `apps/client/ui/StudioPanelState` — `PanelState` (보이기 · 프레임 시간 고리) · `PanelInputs` · `PanelActions` · `WorldPanelState` ·
     `roleLabel` · `canAssignRole` · `worldModeLine` (GraphicsUI 통계 · 실행 · 접속자 · 월드 패널의 모델이 쓴다).
   - `StudioShell` — `ShellState` (테마 · 간격 · 개발자 창) · `ShellInputs` · `ShellActions` · 프리셋 이름 · 켜진 창 이름,
     `BuildPanelState` · `chosenProfile` · `TestPanelState` · `applyTestPanel` (예전 빌드 · 테스트 창의 고른 값).
   - `theme::Density` · `theme::Theme` · `themeName` · `themeFromName` 은 `theme/DesignTokens.hpp` 로 (화면 상태가 ImGui 테마를 모른다).
3. **단축키**는 플랫폼 키 이벤트로: `CommandService::shortcutFromKey (keyName, mods)` → `runShortcut` (홈 = "home", 그 밖 = "global"),
   GraphicsUI 글자 칸에 포커스가 있으면 쉰다. ImGui 키 조합 (`shortcutChord`) 은 없다.
4. **레이아웃**은 작업 공간 배치만 (ADR-0178): 고르기 = 떠나는 배치를 저장하고 그 이름의 `.guidock` · 없으면 프리셋, 기본 배치로 = 그 이름의
   프리셋을 저장, `studio.save-layout` 은 `.guidock` 을 쓴다. 예전 `<이름>.ini` 는 읽지 않는다 (로그 한 줄 — 옮기기는 UI-R10-04).
5. **명령**의 "보기" (`view.console` · `view.script-debugger` · `studio.shortcuts`) 는 작업 공간의 그 패널 탭을 앞으로. 홈의 명령 팔레트는
   로그만 (팔레트는 작업 공간에 있다).
6. **`--ui`**: `graphicsui` 는 예전 명령줄 호환으로 받고, `imgui` 는 인자 오류 (이 ADR 을 가리킨다), 그 밖도 오류. `AppConfig::graphicsUiHome` ·
   `windows` (studio.json "windows" 적용) 는 없다 — UI 레이어가 있으면 GraphicsUI 홈 · 작업 공간.
7. **이번에 남기는 것**: ImGuiLayer 는 아직 프레임 운반 (presenter 가 ImGui 배경 목록 · GPU 층 이미지로 그린다, 글자 재기는
   `GuiImGuiTextMeasure`) — GuiWindowHost 로 바꾸는 것은 게임 런타임 UI 와 함께 다음 단계 (UI-R7-01), ImGui 라이브러리 삭제는 그 뒤 (UI-R10-02 · 03).

## 결과

- 얻는 것: Studio 화면이 하나 (GraphicsUI) 다 — 같은 일을 두 UI 로 고치지 않는다. GenesyraEditor 가 ImGui 를 모른다.
- 잃는 것 (FEATURE_MATRIX 2장에 적었다):
  - 트리거 그래프 캔버스 (13 — 노드 그래프 끌어 잇기) — GraphicsUI 대응이 없다 (GUI-UP-06). 트리거는 콘텐츠 패널의 양식 (노드 · 키 · 연결) 으로 고친다.
  - 레이아웃 창의 "다른 이름으로 저장" — 이름 고르기 · 기본 배치로는 상태 표시줄 · 명령에 있다.
  - studio.json "windows" (ImGui 창 켜기) 는 쓰지 않는다 — 작업 공간 배치가 대신 (옮기기 · 지우기는 UI-R10-04).
  - `--ui imgui` 비교 QA · 탈출구가 없다. GPU 층에 문제가 생기면 `GENESYRA_GUI_BRIDGE=1` (과도기 브리지) 만.
- 시험: ImGui 창 그리기 시험은 지웠다 (같은 화면의 GraphicsUI 시험이 있다 — `test_gui_*`). 그리기 아닌 시험은 옮긴 함수로 남긴다
  (`test_editor_roles` · `test_script_editor` · `test_script_assist` · `test_trigger_form` · `test_data_form` · `test_asset_browser` ·
  `test_ui_designer_panel` · `test_project_files` · `test_script_navigation` · `test_script_debug_service` · `test_world_panel` ·
  `test_studio_shell`), 명령 팔레트 시험은 `test_design_tokens` (대비) 로, 콘솔 창 시험은 지웠다 (작업 공간 콘솔 시험). CTest
  `studio_imgui_home_headless` · `studio_imgui_world_headless` → `studio_rejects_imgui` (`--ui imgui` 거절), `studio_layout` 은
  `.guidock` (저장 · 기억 · 되살리기 · 기본 배치로 · 깨진 배치 · 예전 .ini 무시 · 안전 모드).
