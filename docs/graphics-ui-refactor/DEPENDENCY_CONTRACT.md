# 의존성 계약 — GraphicsUI · GraphicsSDK

> 결정: [ADR-0174](../adr/0174-graphics-ui-integration.md) (GraphicsUI) · [ADR-0169](../adr/0169-graphics-sdk-vendored-pinned-commit.md) (GraphicsSDK).

## 1. 고정 커밋

| 의존 | 고정 | 어디 | 가져오는 것 | 도구 |
|---|---|---|---|---|
| GraphicsUI | `6a74c49170d3a85244ee0d03801a95fecbeceeed` (2026-12-08 12:35 +0900 커밋 "P1: fix Linux/macOS ApplicationHost …" · GraphicsUI 1.0.0 — ADR-0286, 앞은 `4906ae6` · `4d54489` · `1e071e6` · `fa1e371`) | `external/graphics-ui/VENDORED_COMMIT` | Core 만 — `include/graphics-ui/core` · C ABI 헤더 `include/graphics-ui/c_api` (4906ae6 부터 Core 소스 c_api.cpp 가 쓴다) · `src/core` · `cmake/GraphicsUIVersion.hpp.in` · `LICENSE` (MIT) · Unicode 라이선스 · GXML 컴파일러 Core 모드 6 파일 (`tools/` — 그 커밋 gxmlc.py 의 컴파일러 입력 목록 (compiler_inputs · 1.0.0 부터 _COMPILER_INPUT_NAMES) 과 같은지 도구가 검사, ADR-0175). `CORE_SOURCES.txt` = 그 커밋의 `add_library(GraphicsUICore …)` 목록, `VERSION` = project VERSION. SDK 렌더러 (ADR-0256 · 0286) — `include/graphics-ui/sdk` · `src/sdk` 의 6 파일 (Windows 글리프 · macOS 글리프 · SPIR-V · MSL), `SDK_RENDERER_SOURCES.txt` (그 커밋의 `add_library(GraphicsUISdkRenderer …)` + Windows 글리프) · `SDK_RENDERER_APPLE_SOURCES.txt` (macOS 글리프 — Apple 이면 Windows 글리프 대신) · `SDK_REQUIRED_VERSION` (`gui_sdk_required_version` — external/graphics-sdk 의 project VERSION 과 같아야 구성된다) | `tools/vendor_graphics_ui.py` |
| GraphicsSDK | `681f0b33a5c4ae866ccc5bf7a89e77639ddccb5d` (0.5.0 — ADR-0254, 앞은 `95967d2e`) | `external/graphics-sdk/VENDORED_COMMIT` | 코어 (ADR-0169) | `tools/vendor_graphics_sdk.py` |

- 2026-12-08 갱신 (ADR-0281): 4d54489 → 4906ae6 (66 커밋 — GUI-UP-15 스크롤 그리기 · GUI-UP-16 부동소수 from_chars 충족) — Core 소스 42 → 69 (테마 엔진 · GCSS 패키지 · 컨트롤 템플릿 · 확장 컨트롤 · 배치 · 리치 텍스트 · 차트 · 대화상자 · 리소스 컴파일러 · 디자이너 · 렌더 정책 · C ABI 등 — 아직 쓰지 않는다), 바뀐 공개 헤더는 더하기 · 주석뿐. SDK 요구 버전 0.0.1 · GraphicsSDK `681f0b33` 그대로. `SBX_HAS_FLOAT_FROM_CHARS` 우회 (language_service.cpp 빼기) 를 지웠다.
- 2026-12-08 갱신 (ADR-0286): 4906ae6 → 6a74c49 (5 커밋) — SDK 렌더러가 Metal 외부 장치 (MSL · CoreText 글리프) · Xcb · CAMetalLayer 표면을 받는다 (`Route::metal`), Core `game_runtime` 계약 (HUD · 월드 공간 · 게임패드 — 아직 쓰지 않는다 · ADR-0196 그대로). Core 소스 69 그대로, SDK 요구 버전 0.0.1 · GraphicsSDK `681f0b33` 그대로. 플랫폼 호스트 (`include/graphics-ui/platform` — Wayland · AppKit) 는 가져오지 않는다 (Genesyra 는 자기 창).
- 2026-12-03 갱신 (ADR-0253): 1e071e6 → 4d54489 (GraphicsUI 1.0.0, Windows GA) — Core 소스 29 → 42 (command_bars · dialog_tooltip · semantic_tree · resources · ide_workspace · workspace_index · build_pipeline · terminal_git · debugger_dap · profiler · package_catalog · designer_engine · game_runtime), 바뀐 공개 헤더는 더하기 · 주석뿐 (Genesyra 코드 그대로). 업스트림의 GraphicsSDK 고정은 0.5.0 `681f0b33` — Genesyra 도 따로 올린다.
- 2026-11-30 갱신 (ADR-0214): fa1e371 → 1e071e6 — Core 소스 17 → 29 (overlay · drag_drop · code_editor · text_document · syntax · language_service · multi_selection · property_grid · splitter_tabs · node_graph · virtual_canvas · application_host), 공개 헤더는 더하기뿐 (`DrawCommand` 에 `DrawImage` — 과도기 브리지는 그리지 않는다). 업스트림 작업 트리의 커밋하지 않은 code_editor 수정은 들어오지 않았다 (git archive). SDK 렌더러의 GraphicsSDK 고정은 여전히 `9ae01bb7` — 가져오지 않는다.
- 2026-11-26 조사: GraphicsUI main 은 이 세션 중에 b29d1cd → fa1e371 로 움직였다. 두 커밋의 Core 파일은 같다 (`git diff b29d1cd fa1e371 --
  include/graphics-ui/core src/core` 비어 있음) — 최신 main 으로 고정했다.
- GraphicsUI 의 로컬 체크아웃에는 사용자가 고치는 중인 파일이 있다 (CMakeLists.txt · docs · examples 등). 도구는 `git archive <커밋>` 로
  커밋 내용만 읽는다 — 작업 트리를 쓰지도 읽지도 않는다.
- 2026-12-03 (ADR-0254): GraphicsUI 1.0.0 의 GraphicsSDK 고정 (`681f0b33`, 0.5.0) 과 Genesyra 의 고정이 같아졌다 — SdkRenderer 의 EXTERNAL 모드
  (소비자의 정적 `GraphicsSDK::Core`) 로 한 프로세스 한 SDK 가 된다. 같은 날 SdkRenderer 를 가져왔다 (ADR-0256 — `GraphicsUISdkRenderer`, Windows ·
  D3D12, 어댑터 apps/shell/GraphicsUiSdkRenderer, 시험 sbx_render_tests). 창은 아직 과도기 ImGui 브리지 (합성은 UI-R1-10).
  앞서는 GraphicsUI 의 `9ae01bb7` 과 Genesyra 의 `95967d2e` 가 달라 가져올 수 없었다.

## 2. Genesyra 가 쓰는 GraphicsUI 공개 API

`<graphics-ui/core/...>` 만. `src/core/*.hpp` (비공개 — document_validation · layout_geometry · owner_id · paint_geometry · sha256 ·
utf8) 는 include 하지 않는다.

| 헤더 | 쓰는 것 | 어디 |
|---|---|---|
| `core.hpp` | `Result` · `ErrorCode` | uihost/UiHost |
| `component_tree.hpp` | `ComponentTree::create · commit · snapshot · resolve · close`, `ComponentSpec` · `ComponentHandle` · `ComponentSnapshot` | uihost · GuiStudioHome |
| `state_store.hpp` | `StateStore::create · define · read · transact · sender · drain · close`, `StateSender::post`, `StateWrite` | uihost · 시험 |
| `input_dispatcher.hpp` | `InputDispatcher::create · setHandler · setFocus · focus · moveFocus · dispatchPointer · dispatchKey · close`, 이벤트 타입 | uihost · GuiStudioHome |
| `controls.hpp` | `Button` (`setEnabled · handle · visualState`), 키 상수 (`enter_key` …) | uihost/InputRouting · GuiStudioHome |
| `layout.hpp` | `LayoutNode` · `LayoutStyle` · `LayoutCache::measure` · `arrangeLayout` · `LayoutFrame::hitTest · boxes` | uihost · GuiStudioHome |
| `render.hpp` | `RenderNode` · `DrawCommand` (FillRect · DrawText · LinearGradient · DropShadow) · `buildDisplayList` · `DisplayList::commands` · `PushClip` · `PopClip` | uihost · GraphicsUiImGuiBridge |
| `scroll.hpp` · `text.hpp` | `ListView` (setItems · select · reveal · scrollBy · visibleRange · visibleRow · hitTest) · `textBoundaries` | StudioHomeScreen · uihost (caretFromX) |
| `document.hpp` | `Document` · `DocumentSession` (create · render · pointer · key · editText · find · layout · display · focusedId · moveFocus · selection · scroll · scrollOffset — ADR-0255) · `DocumentHost` (+ read/write_clipboard) · `DocumentField` · `DocumentCommand` · 생성 헤더의 `graphics_ui::generated::document_*()` | uihost/DocumentView · StudioSettingsScreen |
| `sdk/renderer.hpp` · `sdk/external_context.hpp` (SDK 렌더러 — ADR-0256) | `Renderer::createExternal · registerFont · submitExternalFrame`, `ExternalDeviceContext` · `ExternalRenderTarget` · `ExternalFrameReceipt` · `Options` (backend · adapter_class · surface) · `DisplayListOptions::dpi_scale` | apps/shell/GraphicsUiSdkRenderer (구현 파일만) |

## 3. 갱신 절차 (GraphicsUI)

```text
1. GraphicsUI 의 새 커밋 (main) 을 고른다 — 그 커밋의 ROADMAP_STATUS 에서 Core 변경 · 진행 상태 확인
2. python tools/vendor_graphics_ui.py --ui <체크아웃> --commit <40자>        (Core 목록이 바뀌면 도구가 새 목록을 적는다)
3. git diff external/graphics-ui — 공개 헤더 변경을 2장 표와 대조 (API diff)
4. uihost/ 에서 흡수 (화면 코드까지 번지지 않게). 못 하면 이 문서 · UPSTREAM 에 적는다
5. 전체 빌드 (ci-werror 포함) · ctest · client_graphicsui_home_headless
6. 단독 커밋: "external: GraphicsUI <짧은 해시>" — external/README 표 · ADR-0174 · 이 문서 1장의 고정 커밋을 같은 커밋에서
```

GraphicsSDK 갱신은 ADR-0169 의 절차 (그대로). 둘을 한 커밋에 섞지 않는다.

## 4. 바이너리 · ABI

- 정적 라이브러리를 Genesyra 와 같은 구성 · 같은 런타임으로 함께 빌드한다 (설치본 · 미리 빌드한 바이너리를 섞지 않는다).
- 컴파일 옵션: C++23, MSVC `/permissive- /utf-8` (GraphicsUI 자체 빌드와 같다). 경고는 Genesyra 경고 정책 (`sbx_warnings`) 밖 —
  업스트림 CI 가 본다 (GUI-UP-13 은 기록).
