# 레거시 시험 코드 전수 조사 — 제품 실행 경로에 남은 데모 · 시험 훅 (2026-11-30)

- 범위: `apps/` `core/` `foundation/` `platform/` `render/` `network/` `script/` `editor/` `ui/` `uihost/` `tools/` (외부 `external/` · 시험 `tests/` ·
  벤치 `bench/` 는 "쓰는 곳" 으로만 본다)
- 기준 커밋: `cf1e61d` (refactor/graphics-ui-integration)
- 결정: [ADR-0216](../adr/0216-legacy-test-code-cleanup-test-hooks-option.md)
- 관련: [qa/STUDIO-UX-AUDIT](../qa/STUDIO-UX-AUDIT.md) 10번 (시작 화면의 삼각형), [GraphicsUI 리팩토링](../graphics-ui-refactor/README.md)

## 1. 방법

```text
1. 낱말 훑기      Demo · Dummy · Mock · Fake · TestOnly · Placeholder · Temporary · Legacy · Stub · Hardcoded · ForTest ·
                  "시험용" · "임시" · "데모" · "흉내" · "Phase 6/7" (대소문자 무시, .cpp .hpp .h .mm)
                  — 낱말 수 (2026-11-30): Demo 5 · Dummy 5 (모두 ImGui::Dummy — 간격 위젯) · Placeholder 9 · Stub 2 · ForTest 7 ·
                  시험용 10 · 임시 32 (대부분 "임시 파일 · 임시 표") · 흉내 17 (대부분 --net-sim) · Mock/Fake/TestOnly/Legacy/Hardcoded 0
2. 참조 따라가기  낱말이 걸린 심볼마다 grep 으로 부르는 곳 (제품 · 시험 · CTest 스크립트 · 문서) 을 찾고, 제품 실행 경로에서 언제 도는지 본다
3. 셰이더 · 입력  shaders/*.hlsl 마다 쓰는 곳, DefaultInput 의 액션마다 Application 이 읽는지
4. 분류           REMOVE · MOVE · TEST_ONLY · REPLACE · KEEP · BLOCKED (이름 · 주석만으로 정하지 않는다 — 참조가 근거)
```

## 2. 발견 · 분류

| # | 파일 · 심볼 | 참조 (제품 / 시험) | 목적 | 제품 경로 | 분류 | 위험 | 처리 · 검증 |
|---|-------------|--------------------|------|-----------|------|------|-------------|
| 1 | `apps/client/ClientRenderer.cpp` `TriangleDemo` · `m_demo` · `world == nullptr` 의 삼각형 | 제품: 메뉴 · 홈 · 오류 화면 뒤에서 frame 마다. 시험: 없음 (렌더 시험은 자기 파이프라인) | Phase 7B — 셰이더 · 파이프라인 · 바인드 그룹이 실제 창에서 도는지 보이기 | 예 (GPU 자원 5 개 — 레이아웃 · 파이프라인 · 버퍼 둘 · 바인드 그룹) | REMOVE | 낮음 — 같은 셰이더는 `sbx_render_tests` 의 `test_rhi_draw` 가 검사한다 | LC-01. 빌드 · `sbx_render_tests` · 시작 화면 실기 (아래 5장) |
| 2 | `ClientRenderer.cpp` `hsv()` — 30 초마다 색이 도는 바탕 | 제품: 월드 없는 frame 마다 | Phase 7A — 지우기가 매 frame 일어나는지 눈으로 | 예 | REMOVE → 고정 바탕색 | 없음 | LC-01. 바탕 = 창 클래스 바탕과 같은 색 (`Win32Window` RGB 32,34,38) |
| 3 | `apps/client/DefaultInput.cpp` `debug.text_input` (F2) · `debug.capture_mouse` (F3) · `debug.cycle_cursor` (F4) · `debug.copy_text` (Ctrl+C) · `debug.paste_text` (Ctrl+V) · `debug.escape` (Esc) · `debug.erase_char` (Backspace) | 제품: `Application::handleDebugActions` — **단 `debug.escape` 는 선택 해제 · 편집기 취소 · 쥔 행동 놓기도 읽는다 (낱말 훑기가 놓쳤고 컴파일이 잡았다)**. 시험: `test_application` "app debug actions …" · "default bindings …" | Phase 6 의 빈 창 — IME · 클립보드 · 커서 · 마우스 캡처를 손으로 시험 | 예 — 키를 누르면 창의 글자 입력 · 캡처 · 커서 · 클립보드를 바꾼다 (Ctrl+C 는 시험 글자로 클립보드를 덮는다) | REMOVE | 중간 — 같은 키가 다른 곳 (ImGui · GraphicsUI 편집기 · 게임 UI) 에서도 쓰인다. 그쪽은 이 액션을 보지 않는다 (자기 입력) | LC-02. `debug.escape` 는 지우지 않고 `app.cancel` 로 이름만 바꾼다 (사용자 바인딩도 옮긴다). 정상 IME · 클립보드는 게임 UI 글자 칸 (`m_gameUiTextInput`) · ImGui (`ImGuiLayer`) · GraphicsUI (`syncGuiTextInput`) 가 그대로 — 그 시험 (`test_imgui_layer` · `test_game_ui_layer` · `test_gui_*`) 통과 |
| 4 | `Application` `m_text` · `typedText()` · `eraseLastCodepoint` · `cursorName` · `kTextKeep` · `kTextShow` · frame 마다 `m_text +=` | 제품: frame 마다 글자를 모은다. 시험: `test_application` 만 | 3 의 입력 모니터 버퍼 | 예 (frame 마다 문자열 복사) | REMOVE | 낮음 | LC-02 |
| 5 | `Application::statusLine` 의 `글자[F2 …]` · `캡처[F3 …]` | 제품: 개발자 진단 제목 (`--console` 또는 보기 › 개발자 창) | 3 의 상태 표시 | 개발자 진단에서만 | REMOVE (그 두 칸만) | 없음 | LC-02. 나머지 진단 줄 (상태 · 마우스 · 키 · 렌더러) 은 KEEP — 명시적으로 켜는 개발자 진단 (#15) |
| 6 | `Application` 의 커서 바꾸기 (`m_cursor` 를 F4 로 돌리기) | 제품: 3 만 | 3 | 예 | REMOVE (바꾸기만 — `m_cursor` 는 ImGui 에 줄 앱 커서로 남는다) | 없음 | LC-02 |
| 7 | 사용자 설정 `input.json` 에 남은 `debug.*` 바인딩 | 제품: `ActionMap::merge` 가 모르는 액션도 넣는다 → "키" 창 · 겹침 경고에 보인다 | — | 예 (사용자가 다시 묶은 경우) | REPLACE (이전) | 낮음 | LC-02. `migrateLegacyBindings` — 읽은 뒤 7 개 이름을 빼고 로그 한 줄. 다음에 키를 저장하면 파일에서도 빠진다 (`overridesFrom`) |
| 8 | `--crash-test` (클라이언트 · 서버) · `crash::crashForTest()` | 제품: 옵션 해석 · main. 시험: CTest `crash_report_server` · `crash_report_client` (`tests/project/crash_report.cmake`) | 충돌 처리기 · 보고 묶음 · 콜스택을 실제 충돌로 검사 | 예 — 배포 실행 파일이 옵션을 받는다 | TEST_ONLY | 낮음 — 충돌 처리기 자체는 그대로 | LC-03. `SBX_ENABLE_TEST_HOOKS` 가 꺼지면 옵션이 없다 (모르는 옵션 오류) · `crashForTest` 도 빠진다. CTest 는 켜진 빌드에서만 등록 |
| 9 | `--abort-after-autosaves <n>` · `AppConfig::abortAfterAutosaves` · `std::_Exit(3)` | 제품: 자동 저장 뒤. 시험: CTest `studio_recovery` | 자동 저장 → 충돌 → 복구 흐름 시험 | 예 | TEST_ONLY | 낮음 — 자동 저장 · 복구 자체는 그대로 | LC-03 |
| 10 | `apps/client/ui/DebugPanels.cpp` "ImGui 데모" 체크 · `ImGui::ShowDemoWindow` | 제품: 통계 패널 (개발자 창). 시험: 없음 | ImGui 위젯 둘러보기 | 개발자 창에서만 | REMOVE | 없음 | LC-04 |
| 11 | `shaders/basic_color.hlsl` · `basic_texture.hlsl` | 제품: `render/graphics_sdk/GraphicsSdkShaders.cpp` 의 표 (등록만). 1 이 지워지면 그리는 곳은 시험 (`test_rhi_draw` · `test_pipeline_validation` · `test_shader_msl`) 만 | RHI 그리기 · 파이프라인 검증 셰이더 | 표에 바이트만 (그리지 않는다) | TEST_ONLY (지금은 KEEP) | 중간 — Graphics SDK 백엔드의 셰이더 표가 시험 장치에서도 같은 것을 찾는다 | LC-07 [계획] — 시험용 셰이더 표를 나누는 것은 렌더 시험 구조를 바꾼다 (별도) |
| 12 | `Application::dropSpriteForTest` | 시험: `test_sprite_drop` | 비공개 `dropSpriteOnWorld` 를 시험이 부르는 문 | 아니오 (부르는 제품 코드 없음 — 인라인 한 줄) | TEST_ONLY (KEEP) | — | 그대로 |
| 13 | `GamePackageOptions::beforeRead` · `afterRead` | 시험: `test_game_package` (빌드 중 편집 흉내) | 패키지 빌드의 경합 시험 | 비어 있으면 아무것도 안 한다 | TEST_ONLY (KEEP) | — | 그대로 |
| 14 | `HeadlessWindow` · `platform/stub/StubPlatform` · `NoAudioDevice` · Null 오디오 · `LoopbackTransport` · `SimulatedTransport` (`--net-sim`) · `--test-*` (Studio 다중 클라이언트 시험 세션) · `--no-render` · `--rhi-warp` · `--rhi-fl11` | 제품 · 시험 · CI | 헤드리스 · 창 없는 OS · 싱글플레이 · Studio 네트워크 시험 · 진단 | 예 (기능) | KEEP | — | 유지할 기능 (요청 5장) |
| 15 | `Application::statusLine` (상태 · 마우스 · 키 · 휠 · 렌더러) | 제품: `--console` 또는 개발자 창일 때 제목. 기본 제목은 `studioTitle` (프로그램 · 프로젝트 · 모드) | 개발자 진단 | 명시적으로 켤 때만 | KEEP | — | 5 의 두 칸만 뺀다 |
| 16 | `core/components/debug/RandomWalk` · `RandomWalkScenario` · `EditSessionScenario` | 제품: 컴포넌트 카탈로그 · 시나리오 목록. 시험: 골든 해시 · 부하 | 결정론 · 성능 기준 시나리오 | 예 (등록) | KEEP | 높음 — 지우면 골든 WorldHash · 벤치가 바뀐다 | 그대로 |
| 17 | `ui/layout/UiLayout` 헤드리스 글자 측정 · `script/api/EngineComponents` 검사기 스키마 · `platform/macos/MacKeyMap` 상수 | 제품 · 시험 | 헤드리스 서버 · 검사기 · 키 변환 | 예 | KEEP | — | 그대로 (주석의 "시험용" 은 "OS 없이도" 의 뜻) |
| 18 | `platform/windows/Win32Window.cpp` 창 클래스 바탕 브러시 | 제품: 첫 frame 전 · `--no-render` | 렌더러 전 깜빡임 막기 | 예 | KEEP | — | 주석만 고친다 (LC-01 — "Phase 7 에서 nullptr" 는 사실과 다르다) |
| 19 | `apps/client/ui/GraphicsUiImGuiBridge` (GraphicsUI → ImDrawList) | 제품: GraphicsUI 홈 · 작업 공간 | 과도기 렌더 경로 | 예 | BLOCKED | — | UI-R1-10 · GUI-UP-01 (GraphicsUI SDK 렌더러의 GraphicsSDK 고정 차이) — UI-R10 에서 지운다 |
| 20 | `render/graphics_sdk/GraphicsSdkResource.hpp` SDK-REQ-009 알파 보정 | 제품: 리드백 | GraphicsSDK 결함 우회 | 예 | BLOCKED | — | GraphicsSDK 쪽 고침 뒤 |
| 21 | 제품 제목에 저장 상태가 없다 (`studioTitle` — 프로그램 · 프로젝트 · 모드) | 제품 | — | 예 | REPLACE | 낮음 | LC-05 [계획] — 고친 문서 · 월드가 있으면 "●" (Studio · IDE 독립 실행 파일 작업과 함께) |
| 22 | 빈 상태 화면 — 프로젝트 없음 · 빈 장면 · 월드 읽는 중 · 렌더러 오류 | 제품 | — | 예 | REPLACE | — | LC-06 [계획] — 프로젝트 없음 = GraphicsUI 홈 (`--graphics-ui` 로 있음, 기본 전환은 UI-R2), 빈 장면 = 렌더러 격자 (있음), 읽는 중 · 렌더러 오류 화면은 UI-R2 · UI-R7 |
| 23 | CI 의 배포 묶음 (`sbx_release`) 이 시험 빌드 (훅 켜짐) 에서 만들어진다 | CI | — | 묶음에 훅이 든다 | REPLACE | 낮음 | LC-09 [계획] — 묶음 구성은 `-D SBX_ENABLE_TEST_HOOKS=OFF` 로 따로. 지금은 `BUILD.txt` 에 `test hooks: on/off` 를 적어 구분한다 (LC-03) |
| 24 | 주석의 "Phase 6 · 7 동작" (`Application.hpp` · `ClientOptions.hpp` · `FrameRenderer.hpp` · `main.cpp`) | — | 이력 | — | REPLACE (주석) | 없음 | 고치는 파일에서 같이 (LC-01 · LC-02) |

## 3. 정리 작업

| 작업 | 분류 | 완료 기준 | 상태 |
|------|------|-----------|------|
| LC-01 데모 삼각형 · 색 도는 바탕 | REMOVE | `TriangleDemo` · `hsv` 없음, 월드 없는 frame = 고정 바탕 지우기, 렌더 시험 · 전체 CTest 통과 | ✅ 2026-11-30 (88cc6f2) |
| LC-02 Phase 6 디버그 입력 액션 | REMOVE · REPLACE | `debug.*` 액션 · `handleDebugActions` 의 시험 동작 · `m_text` · `typedText` 없음, `app.quit` 그대로, 옛 사용자 바인딩 이전, 시험: F2 · Ctrl+C 가 창 상태 · 클립보드를 바꾸지 않는다. `debug.escape` → `app.cancel` (제품의 취소) | ✅ 2026-11-30 |
| LC-03 시험 훅 옵션 | TEST_ONLY | `SBX_ENABLE_TEST_HOOKS` (기본 = `SBX_BUILD_TESTS`), 꺼진 빌드는 `--crash-test` · `--abort-after-autosaves` 를 모른다, 훅 CTest 는 켜진 빌드에서만 (꺼진 빌드는 `*_rejects_crash_test`), `BUILD.txt` 에 표시 | ✅ 2026-11-30 |
| LC-04 ImGui 데모 창 | REMOVE | 체크 · `ShowDemoWindow` 없음 | ✅ 2026-11-30 |
| LC-05 제목의 저장 상태 | REPLACE | 고친 것이 있으면 제목에 표시 | [계획] |
| LC-06 빈 상태 화면 | REPLACE | 프로젝트 없음 · 읽는 중 · 렌더러 오류 화면 | [계획] — UI-R2 · UI-R7 |
| LC-07 시험 셰이더 분리 | TEST_ONLY | `basic_color` · `basic_texture` 가 제품 셰이더 표에 없다 | [계획] |
| LC-08 과도기 렌더 경로 | BLOCKED | GraphicsUI 직접 렌더 | UI-R1-10 · UI-R10 |
| LC-09 배포 묶음 구성 | REPLACE | CI 의 묶음이 훅 꺼진 구성에서 | [계획] — Linux · macOS CI 확인과 함께 |

## 4. 기존 기능에 미치는 영향

```text
시뮬레이션        건드리지 않는다 — 골든 WorldHash 그대로 (kSimVersion 그대로)
IME · 클립보드    정상 경로 (게임 UI 글자 칸 · ImGui · GraphicsUI 편집기) 는 debug.* 를 보지 않는다 — 그대로
마우스 캡처       게임용 캡처 API (IWindow::setCursorCaptured) 그대로 — F3 토글만 없어진다
키 겹침           Ctrl+C · Ctrl+V · Esc · Backspace 가 엔진 액션 표에서 빠진다 (게임 · 편집기의 자기 입력과 겹침 경고가 줄어든다)
충돌 · 복구       처리기 · 보고 묶음 · 자동 저장 · 복구 그대로 — 일부러 충돌시키는 옵션만 시험 빌드로
배포              훅 꺼진 구성의 실행 파일은 두 옵션을 "모르는 옵션" 으로 거절한다
```

## 5. 검증 기록

| 항목 | 결과 |
|------|------|
| Windows MSVC Debug · /WX (ci-werror) 빌드, 전체 CTest (project_doctor 제외) | 각 커밋의 DEVELOPMENT_LOG 항목 |
| WorldHash 회귀 (골든) | CTest `unit_core` · 시나리오 골든 — 그대로 |
| 렌더 시험 (`sbx_render_tests`) | CTest 에 포함 |
| 훅 꺼진 구성 (`-D SBX_ENABLE_TEST_HOOKS=OFF`) | 2026-11-30 Windows MSVC Debug (`build/hooks-off`): 서버 `--crash-test` · 클라이언트 `--crash-test` · `--abort-after-autosaves` = 종료 코드 2 (모르는 옵션), 도움말에 없음, CTest `server_rejects_crash_test` · `client_rejects_crash_test` · `unit_server` · `unit_client` 통과 |
| Linux GCC · Clang · macOS | 보류 — 사용자 지시 (리팩토링을 마친 뒤 한꺼번에 확인) |
| 실제 창의 시작 화면 · GPU 자원 해제 (Debug Layer) | 보류 — 이 세션은 사용자 화면에 창을 띄우지 않는다. 명령: `GenesyraClient.exe --rhi-debug --frames 120` (끝날 때 "Debug Layer 경고 0 · 오류 0") |
