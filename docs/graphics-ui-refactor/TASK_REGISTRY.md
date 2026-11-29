# GraphicsUI 통합 — 세부 작업 등록부 (UI-R0 ~ UI-R10)

> **상태 · 선행의 정본** (이 리팩터링 줄만). 제품 태스크 등록부 [roadmap/task-registry](../roadmap/task-registry.md) 와 따로 둔다
> ([ADR-0174](../adr/0174-graphics-ui-integration.md) 7 — Graphics SDK 리팩터링과 같은 방식). 작업 ID 는 바꾸지 않는다.
> 상태: **Done** (구현 · 자동 시험 근거) · **Partial** (일부 — 남은 것을 적는다) · **Planned** · **Blocked** (선행 · 업스트림 대기) ·
> **QA** (구현 · 자동 시험은 끝, 사람이 창 · 실기로 볼 것만 남음). "구분" 칸: 6장의 대응표 분류 ([FEATURE_MATRIX](FEATURE_MATRIX.md) 1장).
> 기준: 2026-11-26, 브랜치 `refactor/graphics-ui-integration`. 커밋 해시는 [CURRENT_STATUS](CURRENT_STATUS.md) 5장.

## 1. 진행률

| Phase | 작업 수 | Done | Partial · QA | Blocked | 비고 |
|---|---:|---:|---:|---:|---|
| UI-R0 현황 분석 · 설계 | 12 | 11 | 1 (QA) | 0 | 창 실행 FPS 기준선은 실기 (UI-R0-09) |
| UI-R1 통합 기반 | 12 | 9 | 1 | 2 | 렌더러 공유 · 장치 손실은 GUI-UP-01 |
| UI-R2 Studio Shell | 10 | 7 | 2 | 1 | R2-01 · 02 · 03 · 05 · 07 · 09 · 10 ✅, R2-04 상태 표시줄 · R2-08 단축키 일부 |
| UI-R3 편집 패널 | 12 | 3 | 5 | 3 | R3-06 콘솔 · R3-09 진단 · R3-12 Undo · 부분 갱신 ✅, R3-02 목록 · 03 인스펙터 · 05 콘텐츠 · 07 빌드 · 08 테스트 일부 |
| UI-R4 Viewport | 6 | 2 | 2 | 1 | R4-03 장면 칸 편집 도구 · R4-04 입력 나누기 ✅, R4-01 과도기 (통과 장면), R4-06 월드 패널 (테스트 플레이 · 멈춤) |
| UI-R5 Script IDE | 5 | 0 | 2 | 0 | R5-01 코드 편집 컨트롤 (Sandbox Custom Control — ADR-0202) · R5-02 실시간 진단 (ADR-0204) |
| UI-R6 Game UI Designer | 4 | 3 | 1 | 0 | R6-01 형식 결정 ✅ (ADR-0196 — Sandbox 형식 유지) · R6-02 왕복 시험 ✅ · R6-03 디자이너 패널 일부 (ADR-0197) · R6-04 이벤트 · 바인딩 · 화면 비율 · 스타일 ✅ (ADR-0198 · 0199) |
| UI-R7 게임 런타임 UI | 5 | 0 | 0 | 5 | GraphicsUI P9-07 미진행 |
| UI-R8 플랫폼 · 안정성 | 6 | 1 | 0 | 0 | R8-06 비정상 종료 복구 ✅ (ADR-0195) |
| UI-R9 성능 | 4 | 1 | 0 | 0 | R9-03 대량 목록 · 바인딩 ✅ (ADR-0188 · 0192 · 0200) |
| UI-R10 기존 UI 제거 | 5 | 0 | 0 | 5 | 기능 동등 · GUI-UP-01 뒤 |
| **합계** | **81** | **37 (46 %)** | 14 | 18 | |

**작업 수 비율은 기능 완료가 아니다.** 화면 기준으로는 Studio 화면 26 개 중 1 개 (홈 — ImGui 홈의 행동 전부: 검색 · 가상 최근 목록 ·
열기 · 목록에서 빼기 · 복구 표시 · 새 프로젝트 · 폴더 열기 · 예제 복사 · 간격 · 종료) 를 GraphicsUI 로 옮겼다 (약 4 %,
[FEATURE_MATRIX](FEATURE_MATRIX.md) 2장). 그 밖에 미리보기: Dock 작업 공간 (UI-R2-05) 의 패널 셋 — 콘솔 (일부) · 단축키 표 · 정보. 기본 UI 는 ImGui, GPU 렌더러는 과도기 경로다.

## 2. 등록부

| ID | 제목 | 상태 | 선행 | 대상 모듈 | 완료 기준 · 검증 |
|---|---|---|---|---|---|
| UI-R0-01 | 세 저장소 최신 상태 (브랜치 · 커밋 · 작업 트리) | Done | — | — | [UI-R0](phases/UI-R0.md) 1장 (gh api · 로컬 체크아웃 — 2026-11-26) |
| UI-R0-02 | Sandbox ImGui 사용 위치 | Done | — | editor/ui · apps/client | UI-R0 2장 (파일 · 호출 수) |
| UI-R0-03 | 자체 게임 UI (ui/ · GameUiImGui) | Done | — | ui/ · apps/client | UI-R0 3장 |
| UI-R0-04 | GraphicsUI 기능 · 공개 API · 진행 상태 | Done | — | — | UI-R0 4장 (fa1e371 의 문서 · 헤더) |
| UI-R0-05 | GraphicsSDK 의존 · 버전 충돌 | Done | — | — | UI-R0 5장 · [DEPENDENCY_CONTRACT](DEPENDENCY_CONTRACT.md) |
| UI-R0-06 | 기능 대응표 (6 분류) | Done | R0-02 ~ 05 | — | [FEATURE_MATRIX](FEATURE_MATRIX.md) |
| UI-R0-07 | 부족 기능 · upstream 요구 | Done | R0-06 | — | [UPSTREAM_REQUIREMENTS](UPSTREAM_REQUIREMENTS.md) |
| UI-R0-08 | 기준선 — 빌드 · 시험 · 헤드리스 실행 | Done | — | — | [PERFORMANCE_BASELINE](PERFORMANCE_BASELINE.md) 1 · 2장 (master 0f97fbc) |
| UI-R0-09 | 기준선 — 창 실행 FPS · 입력 지연 (ImGui Studio) | QA | — | — | 사람의 창 실행 (QA_CHECKLIST Q-00) — 이 세션은 창을 띄우지 않았다 |
| UI-R0-10 | 전환 위험 분석 | Done | R0-06 | — | [ARCHITECTURE](ARCHITECTURE.md) 7장 |
| UI-R0-11 | 단계별 마이그레이션 계획 | Done | R0-10 | — | [ROADMAP](ROADMAP.md) · [MIGRATION_GUIDE](MIGRATION_GUIDE.md) |
| UI-R0-12 | 독립 브랜치 | Done | — | — | `refactor/graphics-ui-integration` (master 0f97fbc 에서) |
| UI-R1-01 | CMake 의존 통합 — GraphicsUI Core 고정 커밋 | Done | R0-05 | external/graphics-ui · cmake | `cmake/SbxGraphicsUi.cmake` · `tools/vendor_graphics_ui.py`, 구성 로그 "GraphicsUI Core 0.0.1 — … (fa1e371…)" |
| UI-R1-02 | Application Host (트리 · 상태 · 입력 소유, 프레임 수명) | Done | R1-01 | uihost/ | `unit_uihost` (마운트 · 배치 · 그리기 · 화면 바꾸기) |
| UI-R1-03 | 입력 라우팅 — 포인터 · 키 · 포커스 순회 · 포커스 잃음 | Done | R1-02 | uihost/ | `unit_uihost` (키 표 전부 · 클릭 · Enter · Tab · 취소) |
| UI-R1-04 | 과도기 렌더 경로 DisplayList → ImDrawList | Done | R1-02 | apps/client/ui | `unit_client` "gui bridge" (명령 수 · clip 짝) · `client_graphicsui_home_headless`. GPU 픽셀은 R1-12 |
| UI-R1-05 | 선택 실행 `--ui imgui\|graphicsui` — Studio 홈 | Done | R1-03 · 04 | apps/client | `unit_client` "gui studio home" · `client_graphicsui_home_headless` · `client_ui_rejects_unknown` |
| UI-R1-06 | 경계 — include · link 규칙 | Done | R1-01 | tools · CMake | `arch_include_lint_selftest` (18) · 구성 단계 sbx_check_link_boundaries |
| UI-R1-07 | 비동기 작업 결과 → UI 스레드 (StateSender) | Done | R1-02 | uihost/ | `unit_uihost` "worker values" (다음 frame 적용 · 지난 세대 거절) |
| UI-R1-08 | 글자 입력 · IME · 휠 · 클립보드 라우팅 | Done | R1-03 | uihost/ · apps/client | `UiHost::setTextTarget` (확정 글자 묶음 → 포커스 칸 · 캐럿 → IME 후보 창 자리) · `setWheelHandler` (안쪽 → 조상) · `setClipboard` · `editCallbacks` · `caretFromX`, 앱 단축키 막기 · 창 글자 입력 켜고 끄기. `unit_uihost` 4 케이스 · `unit_client` app 시험. 조합 중 미리보기는 OS 입력기 창 (S-04) |
| UI-R1-09 | DPI · 사용자 UI 배율 · 화면 크기 | Done | R1-02 | uihost/ · apps/client | `UiHost::setScale` — 배치 · 그리기 명령 · hit-test 는 UI 단위, 포인터 · IME 자리 · 화면 크기만 바꾼다. 배율 = ImGui 의 FontScaleDpi (contentScale × uiScale — 두 UI 가 같은 크기). 브리지가 배율을 곱해 그린다. `unit_uihost` 2 · `unit_client` 브리지 · app (DPI 1.5 창에서 클릭). 실행 중 DPI 변경은 ImGui 처럼 시작 배율 유지 (실기 Q-01d) |
| UI-R1-10 | GraphicsSDK 장치 공유 GraphicsUI 렌더러 | Blocked | GUI-UP-01 | uihost/ · render | 하나의 gfx::Device · 세 백엔드 · 과도기 경로 대체 |
| UI-R1-11 | 장치 손실 · 오류 복구 (UI 렌더 자원) | Blocked | R1-10 | render · uihost | 과도기 경로는 ImGui 렌더러의 복구를 따른다 (새 자원 없음) |
| UI-R1-12 | 실제 창 실행 검증 (X11 · Windows · macOS) | Partial | R1-05 | apps/client · CI | `client_x11_graphicsui_home` (CI · lavapipe) 등록 — 결과는 CI. Windows · macOS 창은 실기 (QA Q-01) |
| UI-R2-01 | Studio 화면의 자리 — editor/ 에 GraphicsUI 허용 범위 (ADR) | Done | R1 | editor/gui · editor/services | ADR-0175 — `editor/gui` (SandboxStudioGui), 홈 화면 옮김 (StudioHomeScreen), UI 무관 도우미 → `editor/services/ProjectHome`. check_includes (editor/gui 하위 경로 · GraphicsUI 허용) · sbx_forbid_link · `arch_include_lint_selftest` (20) |
| UI-R2-02 | GXML · GCSS 도입 방식 (AOT 도구 · 생성물 · Hot Reload 범위) | Done | R2-01 | cmake · uihost · editor/gui | ADR-0175. 컴파일러 6 파일 벤더링 (external/graphics-ui/tools), `cmake/SbxGxml.cmake` `sbx_gxml_core` (빌드 때 `--compile-core`, Python ≥ 3.11 — 없으면 GXML 화면을 빼고 알림), `uihost::DocumentView`, 첫 GXML 화면 **Studio 설정** (editor/gui/gxml/studio_settings — 홈의 "설정" 단추), CI 에 Python 3.12. `unit_uihost` DocumentView 3 · `unit_client` 설정 2 (app — 테마 · 개발자 창 · 닫기). Hot Reload (.guir) 는 [계획] |
| UI-R2-03 | Studio 테마 토큰 → GCSS 테마 (Dark · Light · High Contrast) | Done | R2-02 | editor/services · editor/ui · editor/gui · cmake | ADR-0176 — 정본 `editor/services/studio_tokens.json` → 커밋한 C++ 표 (`StudioTokens`, CTest `studio_tokens_sync`) · ImGui 테마 · GraphicsUI 홈 (`setTheme`) · GXML 의 GCSS 변수 (`sbx_gxml_core THEMES` — 테마마다 변형). `unit_client` "studio tokens" (ImGui · 홈 · 설정 바탕이 같은 값, 옮기기 전 값 그대로) · app (테마 바꾸면 설정을 그 테마 문서로). 간격 토큰은 R2-05 |
| UI-R2-04 | 메인 메뉴 · 툴바 · 상태 표시줄 | Partial | GUI-UP-03 | editor/gui · apps/client | 상태 표시줄 ✅ (`StatusBar` — 작업 공간 아래 띠 `DockWorkspace::setFooter`, ImGui 셸의 statusBar 와 같은 원천 · 글 · 모드 배지 — ADR-0189). 메뉴 · 툴바는 GUI-UP-03 (메뉴 · 팝업) |
| UI-R2-05 | Docking 작업 공간 (DockLayout) · 탭 이동 | Done | R2-01 | editor/gui · apps/client | ADR-0177 — `editor/gui/DockWorkspace` (DockLayout + 패널마다 UiHost, 탭 · 분할선 · 끌기 미리보기 크롬, 놓을 자리 탭 줄 · 가장자리 25 % · 가운데, 분할선 비율, Esc · 포커스 잃음 = 취소, Ctrl+PageUp · PageDown, 포인터는 내용 원점 기준 · 키는 포커스 패널, IME 자리, 저장 · 복원 바이트), `StudioWorkspace` (정보 · 단축키 · 콘솔 — 기본 배치 · 배치 초기화), 홈의 "작업 공간" 단추 · Application `guiWorkspaceFrame` (의도 → 기존 명령). 재사용 `TextField` · `PanelKit`. `unit_client` dock 3 + app 1 (끌어 분할 · 탭 · Esc · 분할선 · 저장 바이트 · 옮긴 좌표 · 배율 2 · 홈 → 작업 공간 → 테마 명령 → 홈). 분리 창 R2-06 · 파일 저장 R2-07 · 간격 토큰은 R2-04 와 [계획] |
| UI-R2-06 | 독립 OS 창 분리 · 재도킹 · 다중 모니터 | Blocked | Sandbox 다중 창 (S-01) · GUI-UP-01 | platform · uihost | 창마다 스왑체인 · DPI |
| UI-R2-07 | 레이아웃 저장 · 복원 · ImGui ini 마이그레이션 | Done | R2-05 | editor/services · editor/gui · apps/client | ADR-0178 — `LayoutService` 의 `<이름>.guidock` (loadDock · saveDock · quarantineDock — 크기 · GUIDOCK 머리 글자, 이름 목록에 합침, 안전 모드), `StudioWorkspace::applyPreset` (scene · scripting · play — ImGui 와 같은 presetFor), Application: 열 때 지금 이름의 배치 → 없으면 프리셋 (ini 는 옮기지 않는다 — 한 줄), 놓은 뒤 · 끝낼 때 저장 (열기만으로는 안 씀), 거절 → .broken + 프리셋, 배치 초기화 = 그 이름의 프리셋. `unit_editor` 레이아웃 .guidock 1 · `unit_client` 프리셋 1 + app 1 (저장 → 다음 실행 복원 → 다른 판 바이트 옮기기). 남음: GraphicsUI 레이아웃 창 (R2-04 와), 패널 열림 목록 |
| UI-R2-08 | 명령 팔레트 · 단축키 (CommandService 재사용) | Partial | R1-08 | editor/gui | 단축키 패널 (`ShortcutPanel` — 같은 명령 표 · 검색 · ↑↓ · Enter = 실행, 꺼진 명령은 흐리게, 단축키 · 키 힌트). 키 패널 (`KeyBindingsPanel` — 도구 그룹의 단축키 뒤, ImGui "키" 창과 같은 KeyBindingEditor: 엔진 · 게임 키 · 겹침 (경고색) · 바꾸기 (다음 키 · Esc 취소) · 기본 · 모두 기본값 · 저장 — ADR-0194). 남음: 떠 있는 팔레트 (Ctrl+Shift+P — 오버레이 · GUI-UP-03) |
| UI-R2-09 | Studio 홈 전체 (새 프로젝트 · 폴더 열기 · 예제 · 복구 · 검색) | Done | R1-08 | apps/client | 검색 · 가상 목록 (휠 · 키 · 클릭 · Delete) · 목록에서 빼기 · 복구 가능 표시 · 새 프로젝트 (템플릿 ‹ › · 이름 · gameId · 폴더 제안) · 폴더 열기 · 예제 복사 (예제 ‹ › · 복사할 곳 제안) · 간격 — ImGui 홈과 같은 StudioHomeAction · 명령. `unit_client` gui 5 + app 1 (실제 만들기 · 예제 복사 · 빼기). 남음: 좁은 창의 세로 스크롤 (R2-05 와 함께) · 템플릿 설명 글 |
| UI-R2-10 | 상태 · 알림 · 진행 표시 | Done | R2-04 | editor/gui · apps/client | 상태 표시줄 + 알림 패널 (`NoticesPanel` — 출력 그룹 끝 탭, 낱말 감싸기 · 휠, 처음 생기면 한 번 보이게, 상태 표시줄의 "알림 N" = ShowPane — ADR-0189). 작업 공간 frame 에는 ImGui 알림 창을 그리지 않는다. 진행 표시 (ADR-0190 — 빌드 중 · 테스트 N 실행 중, 오가는 막대, 누르면 그 패널). 실제 창 확인은 QA |
| UI-R3-01 | Project Explorer (TreeView · 맥락 메뉴 · 끌어다 놓기) | Blocked | GUI-UP-03 · 05 | editor/ | ProjectFiles 서비스 재사용 |
| UI-R3-02 | Hierarchy (가상 TreeView · 다중 선택 · 검색) | Partial | R2-05 | editor/gui · apps/client | `HierarchyPanel` (작업 공간 "목록" — 장면 왼쪽) — HierarchyService 그대로 (parseHierarchyQuery · buildHierarchy — 그룹 머리 · 펼친 그룹의 개체 · 그룹 없는 개체), 가상 목록, 검색 (낱말 · #번호 · prefab: · tag: · group:), 누르기 = 그것만 · Ctrl/Cmd+누르기 = 더하기 · 빼기 · 두 번 = 카메라 맞추기, ↑↓ · F · Enter · Delete, 그룹 이름 · 묶기 · 빼기, 머리 = 접기. 일은 의도 → Application 이 Editor · IEditorHost (ImGui 창과 같은 호출). 수정자 키는 모든 패널로 (DockWorkspace). `unit_client` "hierarchy panel" + app (local server — 누르면 실제 선택). 남음: 맥락 메뉴 (그룹 지우기 · 이것만 선택 — GUI-UP-03), 10 만 행 측정 (R9-03) |
| UI-R3-03 | Inspector · Component 편집 (DataForm → 속성 편집 컨트롤) | Partial | R1-08 | editor/gui · apps/client | `InspectorPanel` (작업 공간 "인스펙터" — 도구 그룹의 앞 탭, ADR-0180) — 속성 표 (가상 목록: Prefab 에서 뺀 컴포넌트 · 섹션 머리 (접기 · "(서버)" · "● Prefab 과 다름 / 더함") · 필드 "이름 | 값" (오버라이드는 경고색)) + 편집 줄 (값 칸 · 적용 — 글자 → parseFieldText → DataForm setFormField 로 범위 · 반올림 · 검증, bool 은 Space · 두 번 누르기, Esc = 되돌림) + 컴포넌트 빼기 · Prefab 값으로 / 되살리기 + 더하기 (이름 칸). 보기는 `makeGuiInspectorView` (IEditorHost::components · Editor::prefabOverrides — ImGui 창과 같은 원천), 일은 의도 → Editor::setField · addComponent · removeComponent · revertToPrefab, Ctrl+Z · Y = edit.undo · redo. `unit_client` "inspector panel" + app (local server — 토끼의 maxSpeed 를 패널로 바꾸고 Ctrl+Z 로 되돌림). **편집 (툴) 패널** `ToolPanel` (작업 공간 "편집" — 인스펙터 뒤 탭, ADR-0181): 툴 단추 5 (역할로 못 쓰는 것 꺼짐) · 배치 Prefab (팩별 묶음 · 거르기 · ↑↓) · 끌기 간격 · 격자 맞춤 · 지형 머티리얼 · 붓 반지름 · 모양 · 되돌리기 | 다시 · 명령 수 · 사유 — 의도 SelectTool · ToolSettings → Editor::setTool · settings() (`apps/client/ui/GuiToolModel`). `unit_client` "tool panel" + app (배치 툴 · Prefab · 간격 · 격자가 Editor 에). **Prefab 으로 만들기** (맨 아래 줄 — 새 id 칸: 개체가 바뀌면 제안 id, 손대지 않은 칸은 새 제안을 따라감 · [만들기] / Enter, 검사는 ImGui 창과 같은 `checkNewPrefabId` — Editor Services `PrefabIds` 로 옮김, 의도 MakePrefab → Editor::prefabFromEntity — ADR-0201, app: 토끼 → `eco.rabbit_variant` 오버레이 · 잇기 · Ctrl+Z 한 번에). 남음: 콤보 · 슬라이더 끌기 · 개체 참조 고르기 (GUI-UP-03) |
| UI-R3-04 | Asset Browser (썸네일) | Blocked | R1-10 | editor/ · render | 텍스처 핸들 → UI 이미지 |
| UI-R3-05 | Prefab Browser | Partial | R3-02 | editor/gui · apps/client · editor/ContentItems | `ContentPanel` (작업 공간 "콘텐츠" — 장면 옆 문서 탭, ADR-0182): 종류 단추 (규칙 · 행동 · Prefab · 트리거 · 스크립트) · 목록 (팩별 묶음 · 거르기 · ● 오버레이 · ↑↓) · 요약 · Prefab 폼 (DataForm — 속성 표 + 편집 줄: 값 · 기본값으로 · 컴포넌트 빼기 · 더하기) · 검사 · 적용 · 고친 것 버리기 · 팩 값으로 · 새 항목, 그 밖의 종류는 줄로 읽기만. 보기 · 일은 `apps/client/ui/GuiContentModel` (contentItems · groupByPack · currentContentText · checkContentEdit · Editor::editContent · contentTemplate — ImGui 창과 같은 함수). `unit_client` "content panel" + app (eco.rabbit maxSpeed 를 폼으로 고쳐 적용 → 서버 오버레이 → 팩 값으로). 여러 줄 JSON · 스크립트 소스는 코드 편집 컨트롤 (구문 색 · 고친 글 = 보낼 글 · 보기만 readOnly — ADR-0203). 남음: 트리거 폼 · 그래프 (팝업 — GUI-UP-03), 스크립트 진단 밑줄 · 완성 (R5-02) |
| UI-R3-06 | Console (가상 ListView · 거르기) | Done | R2-05 | editor/gui | `ConsolePanel` — log::recentLines (순번 키 · 바뀔 때만 다시 읽기) · 가상 목록 · 글자 거르기 (대소문자 무시 — ImGui 는 그대로) · 수준 (전부 · 경고 이상 · 오류만 — ImGui 와 같은 머리 규칙) · 지우기 (그 뒤 줄만) · 복사 (거른 줄 전부) · 따라가기 (휠로 밀면 끔 · End 로 켬) · ↑↓ Home End · 고른 줄 복사 (Ctrl · Cmd+C) · 수준 색. `unit_client` "console panel". 프로젝트 안에서는 아직 ImGui 콘솔 (작업 공간은 홈에서 연다 — 프로젝트 안 GraphicsUI 는 R4-01 뒤) |
| UI-R3-07 | Build 패널 | Partial | R2-05 | editor/gui · apps/client | `BuildPanel` — 프로필 ‹ › (SelectProfile → ImGui 창과 같은 profileIndex) · 검사 · 빌드 (명령 studio.check · studio.build) · 빌드 중 · 마지막 보고 줄 (BuildReport 그대로 — 요약 · 패키지 · digest · 에셋 그룹 · 오류 · 경고, 가상 목록), 프로젝트가 없으면 단추를 끈다. 값 모델 `BuildPanelModel` 을 Application 이 frame 마다 (바뀐 보고만 다시). 작업 공간의 콘솔 옆 탭 (패널 id 4). `unit_client` "build panel". 프로젝트 안 표시는 R4-01 과도기 (ADR-0179) 로 된다 — 남음: 실제 창 QA (빌드 · 검사를 작업 공간에서) |
| UI-R3-08 | Test 패널 | Partial | R2-05 | editor/gui · apps/client | `TestPanel` — 클라이언트 · 지연 · 흔들림 · 손실 (− 값 + — ImGui 창과 같은 범위, TestPlan 의도 → m_testPanel) · 서버 + 클라이언트 시작 · 모두 끝내기 (studio.test-start · stop) · 프로세스 목록 (상태 · 종료 코드 · 로그 경로 — 툴팁 대신 줄 오른쪽), 도는 동안 값 · 시작 꺼짐. 값 모델 `TestPanelModel` (`TestProcess::operator==`). `unit_client` "test panel". 프로젝트 안 표시는 R4-01 과도기 (ADR-0179) 로 된다 — 남음: 실제 창 QA |
| UI-R3-09 | 통계 · 네트워크 · 프로파일러 | Done | R2-05 | editor/gui · apps/client | `StatsPanel` — 프레임 시간 막대 (최근 120) · CPU · GPU 패스 · 그리기 · 디바이스 · 네트워크 줄. 값 모델 `StatsModel` 을 `apps/client/ui/GuiStatsModel` 이 진단 창과 같은 입력 (PanelState · PanelInputs) · 같은 글로 만든다 — **홈에서도 쓸 수 있다** (프레임 · GPU · 디바이스). `unit_client` "stats panel". **실행 · 접속자** (ADR-0183): `SimulationPanel` (월드 · TPS · 일시정지 · 한 틱 · 속도 · 격자 · 자세히 · 맞춤 · 선택 해제 — 의도 → 그 frame 의 PanelActions) · `PlayersPanel` (역할 표 · 역할 단추 5 — canAssignRole → requestRole), 값 모델은 같은 GuiStatsModel. `unit_client` "simulation · players" + app (패널로 일시정지 · 되돌리기 · 격자, 접속자에 나 — owner). **스크립트 프로파일** `ScriptProfilePanel` (ADR-0184 — 서버 · 함수 · 엔진 · 클라이언트 표를 한 가상 목록, 진단 창과 같은 자릿수, Ctrl+C = 줄). `unit_client` "script profile" + app (엔진 시스템 표가 서버에서 온다). 진단 창 다섯이 모두 작업 공간에 (2026-11-28) |
| UI-R3-10 | 끌어다 놓기 (패널 사이 · 바깥 파일) | Blocked | GUI-UP-05 | uihost | |
| UI-R3-11 | 맥락 메뉴 · 툴팁 | Blocked | GUI-UP-03 | uihost | |
| UI-R3-12 | Undo/Redo · 부분 갱신 (바뀐 영역만) | Done | R3-03 | editor/gui · apps/client | Undo/Redo — 하나의 줄 (`UndoService`) 을 인스펙터 Ctrl+Z · Y · 툴 패널 단추 (다음 칸 이름 · 수) · 전역 단축키가 같은 명령으로 (ADR-0180 · 0181). 부분 갱신 — 보이는 패널 (`DockWorkspace::shownPanes` · `StudioWorkspace::refreshShown` · `shown`) 의 모델만, 차례 = feed → 세기 → 모델 → frame (ADR-0191). 벤치 `gui.workspace_hierarchy` shown=false — 숨은 목록 10 만 개체 frame 0.02 ~ 0.03 ms. GPU 쪽 건너뛰기는 R9-04 |
| UI-R4-01 | Scene 렌더러 → 외부 렌더 타깃 → UI 합성 | Partial | R1-10 · GUI-UP-02 | editor/gui · apps/client | **과도기 (ADR-0179)** — 통과 장면 패널 (`ScenePanel` · `DockWorkspace::setPassthrough` — 월드를 창 전체에 먼저 그리고 그 칸을 칠하지 않는다, ImGui 셸과 같은 모델), 입력 `wantsPointer` · `wantsKeyboard` → InputSystem.setCapture, `--ui graphicsui` 는 프로젝트 안에서 셸 대신 작업 공간 ("기존 UI 로" · `view.graphicsui-workspace`), 장면이 가운데 · 크게 프리셋. `unit_client` 장면 1 + app 1 (local server — 장면 칸 = 게임 입력, 도구 위 = 가로챔, 오가기) · `client_graphicsui_world_headless`. 남음 (목표): 장면을 렌더 타깃으로 · UI 합성 (GUI-UP-02 · R1-10) |
| UI-R4-02 | Scene / Game Viewport 분리 | Planned | R4-01 | apps/client | ADR-0164 (v0.21) 과 함께 |
| UI-R4-03 | 피킹 · 기즈모 · 배치 · 격자 · 스냅 (기존 툴 재사용) | Done | R4-01 | editor/gui · apps/client | 툴은 그대로 — 통과 장면 칸의 포인터 · 키 → 게임 입력 → `Editor::update` (IEditorHost — ImGui 셸과 같은 길), 끌기 상자 · 붓 · 배치 자리 · 격자는 월드 렌더러. 장면 패널의 모드 띠 (`ScenePanel::setMode` — 배지 · 편집이 아니면 테두리, ImGui modeBand 와 같은 글 — ADR-0193). `unit_client` "scene pane" (띠) + app (배치 툴로 장면 칸을 누르면 그 Prefab 의 새 개체 · Ctrl+Z 로 사라짐 · 테스트 플레이 띠). 렌더 타깃 합성 (R4-01 목표) 뒤 다시 확인 |
| UI-R4-04 | UI 입력과 게임 입력 분리 | Done | R1-03 | editor/gui · apps/client | `DockWorkspace::wantsPointer` · `wantsKeyboard` → `InputSystem::setCapture` (ADR-0179) + 누른 자리가 놓을 때까지 주인 (장면에서 시작한 끌기가 패널 위로 가도 게임, 패널에서 누른 것은 게임으로 새지 않는다) + 글자 칸이 아닌 패널의 Esc = 키를 장면으로 (ADR-0187). `unit_client` "input split" + app (장면에서 누른 채 패널 위 → 게임이 마우스를 갖고, 놓은 뒤 작업 공간 · Esc → 키가 게임으로). 실제 창 끌기는 QA Q-05 |
| UI-R4-05 | 독립 창 Viewport · 반복 resize | Blocked | R2-06 · P9-06 | platform · render | 반복 resize 메모리 추세 (P9-06 위험) |
| UI-R4-06 | Test Play · Stop | Partial | R4-02 | editor/gui · apps/client | `WorldPanel` (작업 공간 "월드" — 편집 뒤 탭, ADR-0185): 테스트 플레이 / 멈추기 (되돌리기) · 저장 · 기록 시작 / 끝 · 새로고침 · 세이브 · 리플레이 목록 · 불러오기 / 재생 · 탐색 (call 칸) — 의도 → `Application::requestWorldOp` ("월드" 창과 같은 함수 — 테스트 플레이 전 자동 저장). `unit_client` "world panel" + app (패널로 테스트 플레이 → 서버 mode 3 → 멈추기 → 보통). 남음: 장면 / 게임 Viewport 분리 (R4-02) 뒤의 게임 칸 플레이, 탐색 슬라이더 |
| UI-R5-01 | 코드 편집기 컨트롤 (여러 줄 · 구문 색 · 접기 · 대용량) | Partial | GUI-UP-04 (대신 Sandbox Custom Control — ADR-0202) | editor/gui | 단일행 TextInput 으로 대신하지 않는다. `CodeBuffer` (줄 버퍼 · 확장 그래핌 경계 · CRLF 보존 · 반대 바꾸기 되돌리기 1000 단계 · 이어 치기 합치기 · 들여쓰기 잇기 · Tab / Shift+Tab 여러 줄) + `CodeEditor` (보이는 줄만 그리기 · 줄 번호 칸 · 중단점 · 멈춘 줄 · 선택 · 진단 밑줄 · ICodeHighlighter 구간 · 글자 대상 (IME 확정) · 키 · Ctrl 조합 · 클립보드 · 누르기 · 끌기 · 휠 · 보기만). `unit_client` code buffer · code editor (8 케이스), 벤치 `gui.code_editor` — 10 만 줄 frame 0.037 ms · 치기 0.042 ms. 구문 색 — 줄 단위 훑기 (SandboxScript · JSON, 줄 처음 상태 캐시 · 바뀐 줄 뒤만 — `typing_highlight` 1 만 줄 0.033 ms) · 콘텐츠 패널의 JSON · 스크립트 편집 (ADR-0203). 남음: 접기 |
| UI-R5-02 | LanguageService 연결 (완성 · 서명 · hover · 정의 · 진단 · 포맷) | Partial | R5-01 | editor/gui · apps/client | script/lang/LanguageService 그대로. **실시간 진단** (ADR-0204) — 콘텐츠 패널이 ScriptAssist 로 때 (입력 300 ms 멈춤 · 다른 글이면 곧), 앱의 `runGuiScriptAnalysis` 가 ImGui 편집기와 같은 scriptWorkspace · analyzeScript 로 답, 편집기 밑줄 · 문제 칸의 "실시간 진단" 줄 · 누르면 그 자리 (`unit_client` content panel (ADR-0204) 둘 — 패널 · 팩을 읽은 검사기). **완성** (ADR-0205) — 편집기 안의 떠 있는 목록 (CodePopup), '.' · Ctrl+Space 로 앱에 묻고 (같은 scriptWorkspace) ScriptAssist 세션으로 거르기 · ↑↓ · Enter/Tab · 누르기 · Esc (`unit_client` code editor popup · content panel (ADR-0205)). **hover · 서명** (ADR-0206) — 편집기 안의 떠 있는 설명 (CodeTip), 0.35 초 멈추면 진단 + script::hover, '(' 뒤 서명 (그 줄 위) (`unit_client` code editor tip · content panel (ADR-0206)). **색인** (ADR-0207) — F12 정의로 (다른 스크립트면 그 항목을 그 자리로 · 고친 것이 있으면 알림) · Shift+F12 참조 (문제 칸 · 누르면 그 자리) · Ctrl+. 빠른 수정 (떠 있는 목록), 작업 공간 파일 → id 는 서비스 (`unit_client` content panel (ADR-0207)). 남음: F2 이름 바꾸기 (새 이름 칸 · drafts) · 포맷 |
| UI-R5-03 | 디버거 (중단점 · 단계 · 변수) | Planned | R5-01 | editor/ | ScriptDebugService 그대로 |
| UI-R5-04 | 검색 · 치환 · 다중 파일 · Undo | Planned | R5-01 | editor/ | |
| UI-R5-05 | 한국어 IME · 대용량 문서 | Planned | R1-08 · R5-01 | uihost | |
| UI-R6-01 | GXML · GCSS 와 Sandbox 게임 UI 문서 (ui/) 비교 · 통합 방식 ADR | Done | R2-02 | ui/ · docs | ADR-0196 — (b) Sandbox 형식 유지 (노드 13 · 앵커 배치 · 바인딩 · U1 ~ U8 · 런타임 로드 — GXML Core 노드 8 · AOT 는 덮지 못한다), GraphicsUI 는 그리기 (`IUiRenderer` 어댑터) · 입력 · 디자이너 화면. 기존 데이터 변경 없음 |
| UI-R6-02 | 마이그레이션 경로 (변환기 · 왕복 시험) | Done | R6-01 | tests · editor/services | 형식을 바꾸지 않아 변환기 없음 (ADR-0196) — 왕복 시험 `unit_editor` "ui designer (UI-R6-02)": samples · content 의 presentation/ui 문서 전부 — 편집 없는 저장 = 바이트 그대로, 디자이너가 다시 쓰고 · 옮겼다 되돌린 글 = 같은 JSON 값 · 같은 모델 (id · layer · 노드 수) · 같은 검사 결과 · 같은 배치, 되돌리기 끝 = 원래 글 |
| UI-R6-03 | Designer 캔버스 · 계층 · 속성 · 소스 동기화 | Partial | R6-01 · R2-05 | editor/gui · editor/services | `GameUiDesignerPanel` (작업 공간 "UI 디자이너" — 콘텐츠 뒤 탭, ADR-0197): 문서 ‹ › · 해상도 · 배율 · 저장, 계층 (↑↓) · 위로 · 아래로 · 지우기 · 요소 더하기, 미리보기 = 게임과 같은 그리기 (drawPreview → `UiPaintRenderer`) + 테두리 · 누르면 고르기 · 끌면 오프셋, 속성 키 하나씩 (적용 · 키 지우기), 검사. ImGui 창과 같은 UiDesignService. 남음: 에셋 끌어 놓기 (GUI-UP-05), 이미지 텍스처 (R1-10) |
| UI-R6-04 | 화면 비율별 Preview · 스타일 편집 · 이벤트 · 바인딩 | Done | R6-03 | editor/gui · editor/services | 디자이너 패널의 [속성 · 이벤트 · 바인딩] 탭 (ADR-0198): 이벤트 = ‹ 종류 › · ‹ op › · 대상 · 값 · 후보 › (이 문서의 노드 · styles.json 의 테마) → `setEvent`, 바인딩 = 값 칸 목록 · ‹ 출처 › · 식 → `setBinding` (checkBinding) · `removeBinding`. 해상도 6 (4:3 · 21:9) · "모두" (칸마다 미리보기). 스타일 탭 (ADR-0199): 문서 옆 styles.json 을 같은 DocumentService — 목록 (● 노드의 것) · 노드에 쓰기 · 빼기 · ‹ 칸 › · 값 → `setStyleField` (parseUiStyles 로 검사) · 칸 빼기 · `addStyle` (표가 없으면 만든다), 저장은 둘 다 |
| UI-R7-01 | 게임 UI 렌더러 어댑터 (ui/ IUiRenderer → GraphicsUI 렌더) | Blocked | P9-07 · R1-10 | apps/client | |
| UI-R7-02 | 권한 · 자원 한도 (노드 · 텍스처 · 이벤트 · 바인딩 평가량) | Blocked | P9-07 | ui/ · uihost | 사용자 UI 는 Native · 파일 · 네트워크 · C++ 없음 |
| UI-R7-03 | 게임패드 · 게임 Action 연결 | Blocked | P9-07 | apps/client | |
| UI-R7-04 | 월드 공간 UI · 해상도 · 배율 | Blocked | P9-07 · R4-01 | render | |
| UI-R7-05 | 멀티플레이 UI 상태 · 자원 수명 | Blocked | P9-07 | apps/client | |
| UI-R8-01 | Windows D3D12 실기 매트릭스 (창 · DPI · IME · 클립보드 · DnD) | Planned | R2 | — | QA_CHECKLIST |
| UI-R8-02 | Linux Vulkan 실기 매트릭스 | Planned | R2 | — | |
| UI-R8-03 | macOS Metal 실기 매트릭스 | Planned | R2 | — | |
| UI-R8-04 | 장치 손실 · 종료 · 자원 해제 | Planned | R1-11 | — | |
| UI-R8-05 | 반복 resize · 도킹 · 메모리 추세 | Planned | R2-06 | — | 고정 Viewport 시험으로 대신하지 않는다 |
| UI-R8-06 | 비정상 종료 복구 (자동 저장 · 레이아웃) | Done | R2-07 | editor/gui · apps/client | AutosaveService 그대로 — 복구 제안은 알림 패널의 카드 (`NoticesPanel` — ImGui "복구" 창과 같은 글 · 복구 · 버리기, 처음 생기면 알림 탭을 앞으로, 상태 표시줄 "복구" — ADR-0195). 배치는 놓을 때마다 원자적으로 (ADR-0178) — 끝내기 전에 쓴 파일로 되살리는 시험. 실제 창에서 죽여 보기는 QA |
| UI-R9-01 | 같은 조건 비교 — 시작 · 로딩 · FPS · 1 % Low · P50/95/99 | Planned | R2 | bench | PERFORMANCE_BASELINE 의 같은 장면 |
| UI-R9-02 | CPU · GPU · RAM · VRAM · draw call · upload | Planned | R1-10 | bench | |
| UI-R9-03 | 배치 · 바인딩 · 대량 목록 비용 | Done | R3-02 | bench · editor/gui | 벤치 `gui.workspace_hierarchy` (작업 공간 한 frame · 목록 패널 개체 0 / 1k / 10k / 100k, 창 · GPU 없이) + 목록 패널 고침 (글은 보이는 줄만 · 줄 찾기는 목록 번호 — ADR-0188): 10 만 개체 29.6 → 4.7 ms (RelWithDebInfo). 다른 목록 — 벤치 `gui.workspace_list` (콘텐츠 · 월드 · 프로파일 × 1k · 10k · 100k, 모델 비용 따로) · 목록 검색어 (`query`), 콘텐츠 줄은 보기를 빌리고 차례 키는 줄 수가 바뀔 때만 (ADR-0192): 콘텐츠 패널 쪽 10 만 18.7 → 3.6 ms. 콘텐츠 판 번호 (`IEditorHost::contentRevision`) · 보기 열쇠 — 앱은 열쇠가 바뀔 때만 보기를 만든다 (ADR-0200): 10 만 항목 frame 15.1 → 0.09 ms (`cached`). GXML 바인딩 벤치 `gui.gxml_binding` — 필드 하나는 측정 잡음 안 (0.02 ms) |
| UI-R9-04 | 유휴 CPU · GPU (화면이 바뀌지 않을 때 그리지 않기) | Planned | R1-10 | apps/client | |
| UI-R10-01 | 기존 ImGui Studio UI 제거 | Blocked | R2 ~ R9 동등성 | editor/ui · apps/client | |
| UI-R10-02 | 과도기 브리지 · ImGui 렌더러 제거 | Blocked | R1-10 · R10-01 | render/imgui · apps/client | |
| UI-R10-03 | 의존 · CMake 정리 (sbx_imgui) | Blocked | R10-02 | external | |
| UI-R10-04 | 레거시 설정 마이그레이션 (imgui ini · studio.json) | Blocked | R2-07 | editor/services | |
| UI-R10-05 | 전체 회귀 · 사용자 시나리오 · 배포 빌드 | Blocked | R10-01 ~ 04 | — | QA_CHECKLIST 전부 |
