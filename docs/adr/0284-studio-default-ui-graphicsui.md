# ADR-0284. Studio 의 기본 UI 를 GraphicsUI 로 — `--ui imgui` 는 UI-R10 까지 남는다

- 상태: **Accepted** · 날짜: 2026-12-08 · 결정 2 (`--ui imgui` · "기존 UI 로") 는 [ADR-0287](0287-remove-imgui-studio-ui.md) 로 **Superseded**
- 관련: [ADR-0174](0174-graphics-ui-integration.md) (`--ui imgui|graphicsui` 선택 실행), [ADR-0179](0179-workspace-in-world-passthrough-scene.md)
  (프로젝트 안의 GraphicsUI 작업 공간), [ADR-0282](0282-graphics-ui-gpu-layer-window-drawing.md) (GPU 층), [ADR-0283](0283-graphics-ui-images-and-asset-panel.md)
  (그림 · 에셋 패널), 문서 [graphics-ui-refactor ROADMAP](../graphics-ui-refactor/ROADMAP.md) · [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md)

## 맥락

GraphicsUI 는 지금까지 선택 실행 (`--ui graphicsui`) 뒤에 있었고 기본은 ImGui 였다 (ADR-0174). 그 사이 홈 · 설정 · 프로젝트 안 작업 공간
(ADR-0179 — 장면 통과 · 목록 · 인스펙터 · 편집 · 콘텐츠 · 탐색기 · 에셋 · 콘솔 · 빌드 · 테스트 · UI 디자이너 · 키 · 알림 · 상태 띠) 이
옮겨졌고, 화면은 GraphicsUI 의 GPU 렌더러로 그린다 (ADR-0282), 그림도 (ADR-0283). 사용자 결정 (2026-12-08): ImGui 를 GraphicsUI 로 대체하는
순서의 4 단계 — Studio 남은 화면을 옮기고 **기본 UI 를 GraphicsUI 로**. 기본이 바뀌지 않으면 실제 사용 · 수동 QA 가 GraphicsUI 를 거치지
않는다.

## 결정

1. `ClientOptions::graphicsUi` 의 기본을 `true` 로 — 옵션 없이 띄운 GenesyraStudio 는 GraphicsUI 홈, 프로젝트 안은 GraphicsUI 작업 공간.
   도움말은 `--ui graphicsui|imgui  Studio 의 UI (기본 graphicsui …)`.
2. `--ui imgui` 는 그대로 — 기존 ImGui 홈 · 셸 (아직 작업 공간에 없는 화면 · 비교 QA · 문제가 생겼을 때의 탈출구). UI-R10 (ImGui 제거) 에서
   옵션째 지운다. 실행 중의 "기존 UI 로" 단추 · 명령도 그대로.
3. `--no-ui` 면 GraphicsUI 를 묻지 않는다 (`graphicsUiHome = graphicsUi && !noUi`) — UI 레이어가 없어 어차피 그릴 수 없고, 기본이 바뀐 뒤
   "UI 레이어가 없다 — 기존 UI 로" 경고가 매번 나오지 않게.
4. GenesyraClient (Player) 는 이 옵션을 쓰지 않는다 — 게임 런타임 UI 는 6 단계 (Genesyra 쪽).
5. 제품 태스크 등록 시점을 고친다: refactor ROADMAP 은 "기본 UI 를 GraphicsUI 로 바꾸는 판정 때 제품 태스크 (트랙 B) 로 등록" 이었다.
   이 바꿈은 리팩터 가지 (`feature/graphicsui-renderer`) 에 있고, 제품 판정은 그 가지를 master 에 합칠 때다 — 그때 목표 버전을 정해
   [태스크 등록부](../roadmap/task-registry.md) 에 등록한다 (v0.13 은 "새 핵심 기능 없음" 원칙이라 목표 버전은 사람이 정한다).

## 결과

- 얻는 것: 기본 실행 · 헤드리스 시험이 GraphicsUI 길을 지난다 (`studio_headless_smoke` 가 GraphicsUI 홈을 요구한다). ImGui 길은 명시적인 시험
  (`studio_imgui_home_headless` · `studio_imgui_world_headless` · `studio_layout`) 으로 남는다.
- 잃는 것 · 위험: ImGui 셸에만 있는 것 (메뉴 · 툴바 · 여러 줄 콘텐츠 편집 · 일부 창 — FEATURE_MATRIX) 은 "기존 UI 로" 를 한 번 더 눌러야 한다.
  ImGui 배치 (`studio/layouts/<이름>.ini`) 는 작업 공간에 옮기지 않는다 (ADR-0179 — 형식이 다르다, 작업 공간은 `.guidock`). 실제 창 (D3D12 ·
  Vulkan · macOS) 의 GPU 층은 사람 QA (Q-08) 전 — Vulkan · macOS 는 사용자 결정으로 검증하지 않았다, 문제가 생기면 `--ui imgui` 또는
  `GENESYRA_GUI_BRIDGE=1`.
- 검증: `unit_client` (옵션 — 기본 · imgui · graphicsui · 틀린 값 · 도움말), CTest `studio_headless_smoke` (기본 = GraphicsUI 홈),
  `studio_imgui_home_headless` · `studio_imgui_world_headless` (GraphicsUI 화면이 생기면 FAIL), `studio_no_ui_headless` (경고 없음),
  `studio_layout` (ImGui `.ini` 왕복 — `--ui imgui` 로), 전체 CTest.
