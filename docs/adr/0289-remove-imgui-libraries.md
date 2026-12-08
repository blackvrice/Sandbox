# ADR-0289. ImGui 라이브러리를 지운다 — 앱 셸 층 · 과도기 브리지 · 렌더러 · 테마 · external/imgui (UI-R10-02 · 03)

- 상태: **Accepted** · 날짜: 2026-12-08
- 관련: [ADR-0288](0288-game-runtime-ui-graphicsui-window-frame.md) (게임 창 UI = GraphicsUI — 게임 앱에서 ImGui 를 뺐다),
  [ADR-0287](0287-remove-imgui-studio-ui.md) (Studio ImGui 화면 삭제), [ADR-0285](0285-imgui-free-graphics-ui-window.md) (ImGui 없는 창 —
  결정 3 의 "ImGui 로 (대체)" 길 · 결정 4 의 sbx_imgui 링크를 이 ADR 이 대체), [ADR-0282](0282-graphics-ui-gpu-layer-window-drawing.md) (GPU 층),
  [ADR-0249](0249-shared-design-tokens-imgui-theme.md) (토큰 · ImGui 테마 — ImGui 테마 부분을 이 ADR 이 대체), [ADR-0023](0023-imgui-docking-1-92-dynamic-textures-own-platform-layer.md)
  (Dear ImGui 사본) · [ADR-0008](0008-imgui-on-rhi.md) (ImGui 를 RHI 위에), 문서 [graphics-ui-refactor TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R10-02 · 03

## 맥락

ADR-0288 뒤 ImGui 를 쓰는 곳은 IDE · Hub 창의 대체 길 (GPU 층을 만들 수 없거나 층이 그리다 실패할 때 — ImGuiLayer + GraphicsUiPresenter ·
과도기 브리지) 과 그 시험뿐이었다. 남은 ImGui 는 쓰는 코드가 거의 없는 채로 빌드 · 링크 · 경계 규칙 · 문서를 무겁게 했다. 사용자 결정
(2026-12-08): ImGui 대체의 남은 단계를 끝까지 — 이 단계가 라이브러리 삭제다. Vulkan · macOS 쪽은 GraphicsUI 로 그리는 길로 잇되 검증은
하지 않는다 (업스트림이 검증한 뒤).

## 결정

1. **지운다**:
   - 앱 셸 (GenesyraAppShell): `apps/shell/ImGuiLayer` (PlatformEvent → ImGui), `GraphicsUiImGuiBridge` (DisplayList → ImDrawList — 과도기 브리지 ·
     `GuiImGuiTextMeasure` · `GuiBridgeImages`), `GraphicsUiPresenter` (묶음 → GPU 층 이미지 / 브리지).
   - 렌더: `render/imgui/ImGuiRenderer`, 셰이더 `shaders/imgui.hlsl` (내장 셰이더 표 · Vulkan 생성 SPIR-V `kImguiVs` · `kImguiPs` · 원본
     SHA-256 · 생성기 `tools/shader/gen_gfxsdk_spirv.py` 의 항목).
   - 테마: `theme/imgui/ImGuiTheme` · `ImGuiWidgets` (GenesyraImGuiTheme).
   - 서드파티: `external/imgui/` (Dear ImGui v1.92.9b docking) · CMake 타깃 `sbx_imgui`.
   - 시험: `test_imgui_layer` · `tests/render/test_imgui` (ImGuiRenderer 기준 이미지 · ui_bridge 공존), `test_gui_studio_home` 의 브리지 두 케이스,
     `test_font_fallback` 의 "ImGui 와 같은 값" 케이스. GPU 층 시험 (`test_graphics_ui_layer`) 은 TextureOverlayPass 하나로 (글자 · 그림 ·
     곱하지 않은 알파를 그대로 본다).
2. **대체 길이 없다** — `GuiWindowHost` 는 GPU 층 하나. 층을 만들 수 없으면 (글리프 공급자가 없는 OS · 업스트림이 백엔드를 거절) 창 프로그램
   (IDE · Hub) 은 바탕만 그리고 (로그 — path "GPU 층 없음 — …"), 층이 그리다 실패하면 경고 한 번 뒤 그 실행은 UI 없이 (게임 창과 같다 —
   ADR-0288 결정 9). `GuiWindowHost::imgui()` · `GuiWindowStats::imgui` 는 없다. 환경 변수 `GENESYRA_GUI_BRIDGE` 도 없다.
3. **인터페이스**: `UiRenderer::render(const GpuLayerFrame*)` (ImDrawData · `attachImGui` · `detachImGui` 없음),
   `GraphicsUiGpuLayer::create(device)` (ImGui 렌더러 인자 없음), `GpuLayerFrame` 은 `target` · 크기 · Draw 만 (ImTextureID 없음).
4. **경계 검사**: `tools/check_includes.py` — ImGui 헤더 (`imgui` 로 시작하는 경로 조각 — `<imgui.h>` · `theme/imgui/…` · `apps/shell/ImGuiLayer.hpp`)
   는 **어디서도** include 하지 않는다 (위반 종류 `imgui`, 그 전에 ImGui 가 되던 `editor/` · `apps/` · `theme/imgui/` 포함). 자체 검사 픽스처:
   `apps/shell/BadImGui.cpp` (앱 셸에서도 안 된다) 를 더하고 `theme/imgui/ThemeOk.cpp` 를 지운다 (기대 위반 35). 링크 규칙 (`sbx_forbid_link`) 에서
   `imgui` · `sbx_imgui` · GenesyraImGuiTheme 을 뺐다 (타깃이 없다). 서버 · 도구 전용 구성의 GUI 타깃 목록에서도.
5. **글자 크기 기준은 그대로** — Genesyra 의 글자 크기 = 줄 높이 (ascender − descender — 예전 ImGui 와 같은 뜻, `FontTextMeasure`), SdkRenderer
   에는 em 배율 (`textEmScale`) 로. 지금까지의 배치 · 화면 모양이 바뀌지 않는다.
6. 남는 이름: 명령줄 `--ui imgui` 는 인자 오류 그대로 (ADR-0287), `studio_rejects_imgui` 시험. 예전 레이아웃 `.ini` · studio.json "windows" 는
   UI-R10-04 (설정 옮기기) 가 다룬다.

## 결과

- 얻는 것: ImGui 가 저장소에 없다 — 빌드 (ImGui · ImGui 렌더러 · 테마 · 셰이더 하나), 링크, 경계 규칙이 줄고, UI 그리기는 GraphicsUI GPU 층 하나다.
- 잃는 것:
  - 대체 길 — GPU 층이 없는 곳 (Linux 글자 · 업스트림이 거절한 백엔드) 은 UI 가 없다. 지금 지원하는 곳은 Windows 뿐 (ADR-0279) 이고
    거기서는 D3D12 층이 검증됐다 (WARP GPU 시험).
  - 사람 QA 의 비교 길 (`GENESYRA_GUI_BRIDGE=1`) — QA_CHECKLIST Q-08 의 비교 단계를 뺐다.
- 시험: Debug · /WX 빌드, 전체 CTest (project_doctor 제외 — `render_tests_warp` 의 GPU 층 덮기 · 글자 · 그림, arch 자체 검사 35), 서버 전용 빌드,
  check_includes · check_docs.
