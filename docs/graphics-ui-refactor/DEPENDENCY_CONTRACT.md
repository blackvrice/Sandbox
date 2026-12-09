# 의존성 계약 — GraphicsUI · GraphicsSDK

> 결정: [ADR-0174](../adr/0174-graphics-ui-integration.md) (GraphicsUI) · [ADR-0169](../adr/0169-graphics-sdk-vendored-pinned-commit.md) (GraphicsSDK) →
> 공급은 [ADR-0291](../adr/0291-graphics-binary-package.md) (바이너리 패키지).

## 1. 고정 패키지 (ADR-0291)

소스 사본 (`external/graphics-ui` · `external/graphics-sdk`) 은 지웠다 — 업스트림이 만든 Windows x64 바이너리 패키지 하나를 받는다
(`cmake/SbxGraphicsPackage.cmake` 의 이름 · URL · SHA-256, [15-BUILD](../15-BUILD.md) 5.1).

| 의존 | 고정 소스 커밋 | 만드는 도구 (업스트림) | 들어오는 것 |
|---|---|---|---|
| GraphicsUI 1.0.0 | `60f65b7e7d064c6416071260023d6942d04814c3` (`31d5e932` + 패키지 설치 규칙 · `EXPORT_NAME SdkRenderer`, 앞은 소스 사본 `6a74c49`) | `tools/package_windows_sdk_renderer.py` | `GraphicsUI::Core` · `GraphicsUI::SdkRenderer` (EXTERNAL — 아래 SDK 로 빌드) · `share/GraphicsUI/compilers` (gxmlc 와 모듈 — ADR-0175) · LICENSE · THIRD_PARTY_NOTICES · Unicode 라이선스 |
| GraphicsSDK 0.0.1 (RHI 0.5.0) | `9df433f55b25e752e98fc30cea1c9eb8f7bb45db` (`681f0b33` 의 코드 + Windows `DEBUG_POSTFIX d`) | `tools/windows_combined_package.py` | `GraphicsSDK::Core` (D3D12 + Vulkan) · LICENSE · Vulkan-Headers 라이선스 |

두 패키지는 한 prefix 로 묶여 있다 (UI 패키지가 SDK ZIP 위에 설치된다) — 렌더러와 Genesyra 가 같은 `GraphicsSDK::Core` 를 링크한다.
`share/GraphicsUI/package.json` 에 두 소스 커밋 · SDK ZIP 의 SHA-256 이 있다.

- 2026-12-09 (ADR-0291): 소스 사본 → 패키지. GraphicsUI `6a74c49` → `60f65b7e` (사이의 공개 헤더 변경은 더하기뿐 — Genesyra 코드 그대로),
  GraphicsSDK 코드 그대로 (`681f0b33`).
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

## 3. 갱신 절차

[15-BUILD](../15-BUILD.md) 5.1 의 "갱신" (두 업스트림에서 패키지 → GitHub Release → 이름 · URL · SHA-256). 공개 API 차이는 두 소스 커밋의
`git diff <앞> <새> -- include/graphics-ui` (GraphicsSDK 는 `include/graphics`) 를 2장 표와 대조하고, uihost/ 에서 흡수한다 (화면 코드까지
번지지 않게). 못 하면 이 문서 · UPSTREAM 에 적는다. 전체 빌드 (ci-werror 포함) · ctest · client_graphicsui_home_headless.

## 4. 바이너리 · ABI

- 미리 빌드한 정적 라이브러리 (ADR-0291) — Debug (`/MDd`, `d` 접미사, `/Z7`) · Release (`/MD`). Genesyra 의 RelWithDebInfo · MinSizeRel 은
  Release 를 쓴다 (같은 런타임). 만든 툴체인 = VS 2022 (MSVC 14.4x — package.json) — Genesyra 의 링커는 그보다 오래되면 안 된다.
- 컴파일 옵션은 업스트림 자기 빌드 (C++23, MSVC `/W4 /permissive- /utf-8`). 경고는 Genesyra 경고 정책 (`sbx_warnings`) 밖 —
  가져온 타깃의 include 는 SYSTEM, 업스트림 CI 가 본다 (GUI-UP-13 은 기록).
