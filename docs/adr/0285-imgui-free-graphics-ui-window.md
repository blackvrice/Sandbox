# ADR-0285. ImGui 없는 GraphicsUI 창 — 글꼴 파일로 재기 · GPU 층을 창에 직접 · GuiWindowHost (GenesyraIDE · GenesyraHub)

- 상태: **Accepted** · 날짜: 2026-12-08 · 결정 3 의 "ImGui 로 (대체)" 길 · 결정 4 의 sbx_imgui 링크는 [ADR-0289](0289-remove-imgui-libraries.md) 로 **Superseded** (대체 길 없음)
- 관련: [ADR-0282](0282-graphics-ui-gpu-layer-window-drawing.md) (GPU 층 · 글자 em 배율), [ADR-0283](0283-graphics-ui-images-and-asset-panel.md) (그림),
  [ADR-0217](0217-sandbox-ide-separate-executable-shared-gui-libraries.md) (GenesyraIDE) · [ADR-0246](0246-sandbox-hub-launcher.md) (GenesyraHub), 문서
  [graphics-ui-refactor ARCHITECTURE](../graphics-ui-refactor/ARCHITECTURE.md) 3장 · [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R1-10 · UI-R10

## 맥락

GenesyraIDE · GenesyraHub 의 화면은 이미 모두 GraphicsUI 다 (ImGui 창이 하나도 없다). 그런데도 frame 은 ImGui 를 지났다:

1. **글자 재기** — 배치가 ImGui 글꼴로 쟀다 (`GuiImGuiTextMeasure` — ImGui frame 안에서만).
2. **크기 · 배율** — ImGui 의 DisplaySize · FontScaleDpi.
3. **창에 놓기** — GPU 층 텍스처를 ImGui 배경 그리기 목록의 이미지로 (ADR-0282), ImGui 렌더러가 UI 패스에서 그렸다.

ImGui 를 지우는 순서 (ImGui → GraphicsUI 대체 5 단계: IDE · Hub · 셸) 의 첫걸음은 이 셋을 ImGui 없이 하는 것이다. GraphicsUI SDK 렌더러에는
글자 재기 API 가 없다 (그리기만 — DirectWrite).

## 결정

1. **글꼴 파일로 재기 `uihost::FontTextMeasure`** (Foundation · GraphicsUI Core 만 — uihost 경계 그대로) — TrueType · OpenType · 모음 (.ttc 첫
   글꼴) 의 `cmap` (형식 4 · 12) · `hmtx` · `hhea` · `maxp` 만 읽는다. 값은 **ImGui CalcTextSizeA 와 같게**: 크기 = 줄 높이
   (ascender − descender = 크기), 너비 = Σ advance × 크기 / (그 글꼴의 ascender − descender) — 사슬에서 그 글자가 처음 있는 글꼴 (ImGui
   MergeMode 와 같다), '\n' · '\r' · '\t' (공백 × 4) · 대체 글자 (U+FFFD → '?' → ' ') · 끝 줄 규칙도 ImGui 그대로. 커닝 · 모양 바꾸기 없음
   (ImGui 도 없다). 그래서 GPU 층의 em 배율 (ADR-0282) · 지금까지의 배치가 그대로다. 사슬은 ImGuiLayer 와 같은 것 (`appshell::loadUiTextFonts`
   — --font → 설정 글꼴 → OS 묶음).
2. **GPU 층을 ImGui 없이** — `GraphicsUiGpuLayer::create(device, imgui*)` 의 ImGui 렌더러가 없으면 텍스처를 ImGui 에 걸지 않고
   `GpuLayerFrame::target` 만 준다. 창 렌더러 (`UiRenderer::render(ui, layer)`) 가 바탕을 지우는 패스 안에서 그 텍스처를 덮는다 —
   `render::TextureOverlayPass` (내장 basic_texture 셰이더 · 곱하지 않은 알파 · 가장 가까운 픽셀, 새 셰이더 · SPIR-V 없음).
3. **`appshell::GuiWindowHost`** — GraphicsUI 프로그램의 창 frame 하나 (beginFrame → 논리 크기 · DPI 배율 / add / endFrame → 커서 · 그리기 ·
   present). 길은 셋:
   - ImGui 없이 (기본) — 위 1 · 2. 배율은 창의 DPI 배율을 frame 마다 (모니터를 옮기면 따라간다 — ImGui 길은 처음 값).
   - ImGui 로 (대체) — GPU 층을 만들 수 없는 곳 (Metal — 업스트림이 외부 장치를 거절 · Windows 밖 글자 · `GENESYRA_GUI_BRIDGE=1`) 이나 층이
     그리다 실패하면 예전 길 (ImGuiLayer + `GraphicsUiPresenter` — 과도기 브리지 · ImGui 이미지). 글자 재기는 이 길도 글꼴 파일 (두 길의
     배치가 같다).
   - 헤드리스 — 합치기까지 (그리지 않는다).
4. **GenesyraIDE · GenesyraHub 의 main 은 ImGui 를 모른다** — `GuiWindowHost` 만. `tools/check_includes.py` 가 `apps/ide/` · `apps/hub/` 의 ImGui ·
   창 · 그래픽 API 헤더를 막는다 (자체 검사 픽스처 `apps/ide/BadIdeMain.cpp`). 링크는 아직 앱 셸 (GenesyraAppShell) 을 통해 sbx_imgui 를 잇는다 —
   대체 길이 남아 있어서다 (Metal 을 업스트림이 받으면 대체 길과 함께 UI-R10 에서 끊는다).
5. Studio (GenesyraStudio) 는 그대로 ImGui frame — 아직 ImGui 창 (메뉴 · 툴바 · 여러 줄 콘텐츠 편집 · "기존 UI 로") 이 남았다.

## 결과

- 얻는 것: Windows (D3D12 · Vulkan — Vulkan 은 미검증, 사용자 결정) 의 IDE · Hub frame 에 ImGui 가 없다 (NewFrame · 폰트 아틀라스 · ImDrawList ·
  ImGui 렌더 패스 없음). 글자 재기가 frame 밖에서도 된다 (배치를 frame 밖에서 미리 할 수 있다). 같은 재기를 게임 런타임 UI (6 단계) 가 쓸 수 있다.
- 잃는 것 · 위험: 글자 재기를 우리가 맡는다 (글꼴 표 읽기 — 깨진 글꼴은 건너뛰고 경고, 하나도 없으면 어림). DirectWrite 의 커닝으로 그린 글자가
  잰 너비와 몇 픽셀 다를 수 있다 (ADR-0282 와 같은 조건). 실제 창은 사람 QA (Q-08).
- 검증: `unit_uihost` (만든 글꼴 — cmap 4 · 12 · .ttc · 깨진 글꼴 · ImGui 규칙), `unit_client` (이 기계의 글꼴 사슬로 잰 값 = ImGui 의 값 —
  라틴 · 한글 · 기호 · 탭 · 줄 바꿈, 크기 13 · 16 · 23.5, 상대 오차 1e-4 · GuiWindowHost 헤드리스), `render_tests_warp` (ImGui 없는 층 →
  TextureOverlayPass → 읽기: 불투명 · 투명 · 반투명 · 크기 바꾸기, Debug Layer 경고 0 · 남은 자원 0), IDE · Hub 헤드리스 CTest 전부,
  `arch_include_lint_selftest` (31).
