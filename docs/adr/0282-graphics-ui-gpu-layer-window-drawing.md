# ADR-0282. GraphicsUI 화면을 GraphicsUI 의 GPU 렌더러로 창에 그린다 — GPU 층 (SdkRenderer 텍스처 → ImGui 외부 텍스처)

- 상태: **Accepted** · 날짜: 2026-12-08
- 관련: [ADR-0174](0174-graphics-ui-integration.md) (통합 · 과도기 브리지), [ADR-0256](0256-graphics-ui-sdk-renderer-external.md) (SDK 렌더러를
  Genesyra 장치 위에서 — 텍스처까지), [ADR-0281](0281-graphics-ui-4906ae6-revendor.md) (4906ae6 — Vulkan 외부 장치 경로), [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md)
  (Linux · macOS 빌드 안 함), 문서 [ARCHITECTURE](../graphics-ui-refactor/ARCHITECTURE.md) 3장 · [TASK_REGISTRY](../graphics-ui-refactor/TASK_REGISTRY.md) UI-R1-10

## 맥락

GraphicsUI 화면 (Studio 홈 · 설정 · 작업 공간, GenesyraIDE, GenesyraHub) 은 과도기 브리지 (`GraphicsUiImGuiBridge`) 로 그렸다 —
GraphicsUI 의 그리기 명령을 ImDrawList 로 옮겨 ImGui 렌더러가 그린다 (ADR-0174). GraphicsUI 의 GPU 렌더러 (`GraphicsUI::SdkRenderer`, EXTERNAL
모드) 는 Genesyra 의 GraphicsSDK 장치 위에서 RGBA8 텍스처까지 그렸지만 (ADR-0256) 창에 합성하지 않았고 D3D12 만 받았다. ImGui 를 지우려면 (UI-R10)
GraphicsUI 화면이 브리지 없이 그려져야 한다.

제약:

- SdkRenderer 는 한 번에 DisplayList 하나를 대상 전체에 그린다 (지우고). 화면은 한 frame 에 여러 묶음을 낸다 — 작업 공간의 chrome (탭 · 분할선) ·
  패널마다의 DisplayList (패널 원점) · overlay (끌기 미리보기).
- DisplayList 를 만드는 공개 경로는 Core 의 `buildDisplayList` (LayoutFrame + RenderNode) 뿐이다.
- 남은 ImGui 창 (알림 · 명령 팔레트 · ImGui 셸) 이 GraphicsUI 화면 위에 와야 하고, 작업 공간의 통과 영역 (장면 — 월드가 비친다) 은 투명해야 한다.
- 글자 크기 기준이 다르다 — 배치가 쓰는 측정 (ImGui 글꼴, `GuiImGuiTextMeasure`) 은 stb_truetype 의 "ascender − descender = 크기", SdkRenderer
  (DirectWrite) 는 em.
- 사용자 결정 (2026-12-08): Vulkan · macOS 백엔드도 GraphicsUI 로 그리는 방식으로 바꾸되 **검증하지 않는다** — GraphicsUI 가 Vulkan · macOS 를
  검증한 뒤 확인한다. GraphicsUI 의 게임 런타임 UI (업스트림 P17) 는 다른 곳에서 한다.

## 결정

1. **합성기 `uihost::DisplayListComposer`** — 한 frame 의 묶음 (명령 · DisplayList, UI 단위 원점) → DisplayList 하나. 명령 흐름을 합성 트리 (뿌리 =
   뷰포트, 그 아래 한 층의 조각) 로 옮긴다: 조각 = 같은 자르기 아래 이어진 그리기, 그 자르기 = 열린 PushClip 들 ∩ 뷰포트, 조각마다 `clip_to_bounds`,
   그림 원점은 배치 결과에 맞춘 `VisualState` 이동. 묶음 사이에 자르기가 새지 않는다 (닫지 않은 PushClip 은 묶음 끝에서 닫고 짝 없는 PopClip 은
   버린다 — 통계). 빈 교집합 아래의 그리기는 버린다. `setTextEmScale` 이 DrawText 의 em 만 곱한다. GPU · ImGui 를 모른다 (uihost — Foundation ·
   GraphicsUI Core). 시험: GraphicsUI MockRenderer 로 다시 그린 결과 = 묶음을 차례로 그린 결과 (같은 명령 · 보이는 영역 · 순서).
2. **GPU 층 `appshell::GraphicsUiGpuLayer`** — 창 렌더러 하나에 하나. SdkRenderer (장치의 백엔드) 로 창 프레임버퍼 크기 RGBA8 텍스처에 그리고
   (투명으로 지우고), 그 텍스처를 그 창의 ImGui 렌더러에 **외부 텍스처**로 건다. 크기가 바뀌면 다시 만든다 (앞 것은 지연 해제). 창 렌더러
   (`ClientRenderer` · 앱 셸의 `RhiUiRenderer`) 가 처음 `graphicsUi()` 를 부를 때 만들고 (GraphicsUI 화면이 없는 게임 클라이언트는 만들지 않는다),
   `detachImGui` · 파괴 때 ImGui 렌더러보다 먼저 지운다. 같은 그래픽 큐 — SdkRenderer 의 제출 뒤 창 프레임 (그 텍스처를 읽는 UI 패스), 큐 순서와
   렌더러의 배리어가 쓰기 → 읽기 · 앞 프레임의 읽기 → 다음 쓰기를 잇는다.
3. **ImGui 렌더러의 외부 텍스처** — `render::ImGuiRenderer::registerExternal(RhiTexture) → ImTextureID` · `unregisterExternal`. 칸 표에 `external`
   표시 — 텍스처를 파괴하지 않고 ImGui 의 텍스처 요청 (갱신 · 파괴) 이 건드리지 않는다. 바인드 그룹만 만든다. ShaderRead 상태는 만든 쪽 (SdkRenderer 가
   끝에 두고 `noteExternalTextureState` 로 RHI 추적을 맞춘다).
4. **`appshell::GraphicsUiPresenter`** — 화면이 쓰는 한 곳: `setGpu(renderer->graphicsUi())` · `begin(논리 크기, 배율)` · `add(묶음, 원점)` ·
   `present(ImGui 배경 그리기 목록)`. GPU 층이면 합친 목록 → 텍스처 → 배경 목록에 이미지 하나 (남은 ImGui 창이 그 위). 층이 없거나 그리기에 실패하면
   같은 합친 목록을 과도기 브리지로 (실패는 경고 한 번, 그 presenter 는 브리지로 남는다). 바꾼 곳: Studio 홈 · 설정 · 작업 공간
   (`StudioApplication::guiPresent`), GenesyraIDE 작업 공간, GenesyraHub.
5. **합성 = ImGui 의 알파 혼합 그대로** — SdkRenderer 의 결과는 곱하지 않은 RGBA (업스트림 resolve 셰이더) 라 ImGui 의 SrcAlpha · 1 − SrcAlpha
   혼합으로 맞게 섞인다. 투명 영역은 아래 (월드 · 바탕) 가 그대로 비친다.
6. **글꼴** — FontId 1 = 이 OS 의 UI 글꼴 후보 가운데 처음 등록되는 것 (`appshell::systemUiFonts` — Windows `Malgun Gothic` → `Segoe UI`, macOS
   `Apple SD Gothic Neo` → `Helvetica`, Linux `Noto Sans CJK KR` → `DejaVu Sans`; 첫째 = ImGui 사슬의 바탕과 같은 글꼴). 측정은 그대로 ImGui (배치가
   바뀌지 않는다) 이고, 그릴 때 em = 크기 × unitsPerEm / (hhea.ascender − hhea.descender) — 글꼴 파일의 head · hhea 표를 읽는다
   (`readFontVerticalMetrics` · `pixelHeightToEm`, 맑은 고딕 0.752 — 측정값). 크기를 맞춘 목록은 브리지로 다시 그리지 않는다 (실패한 frame 은 버린다).
7. **백엔드** — `GraphicsUiSdkRenderer::create` 가 장치의 백엔드를 그대로 요청한다 (D3D12 · Vulkan · Metal). 업스트림 4906ae6 의 외부 장치 경로는
   D3D12 · Vulkan (미리 만든 SPIR-V) — Metal 은 `unsupported_backend` 로 거절해 브리지로 간다. `cmake/SbxGraphicsUiSdk.cmake` 의 Windows 한정을 걷는다
   (DirectWrite 링크만 Windows). Windows 밖은 업스트림 `glyph_atlas.cpp` 가 글리프 공급자 없음 → `registerFont` 실패 → 층 없음 → 브리지.
   **D3D12 밖 · Windows 밖은 검증하지 않았다** (사용자 결정 · ADR-0279) — GPU 시험은 Vulkan · Metal 에서 결과만 남긴다.
8. **비교 · 되돌리기** — 환경 변수 `GENESYRA_GUI_BRIDGE=1` 이면 늘 브리지 (사람 QA 의 비교). 헤드리스 실행 (렌더러 없음) 은 브리지.

## 결과

- 얻는 것: D3D12 에서 GraphicsUI 화면이 GraphicsUI 의 렌더러 (DirectWrite 글자 · 업스트림 픽셀) 로 그려진다. 브리지는 폴백으로만 남아 ImGui 제거
  (UI-R10) 의 렌더 쪽 막힘이 줄었다 — 남은 것: 남은 ImGui 창 (알림 · 팔레트 · ImGui 셸 화면) 을 GraphicsUI 로, 그 뒤 GPU 층 이미지를 ImGui 없이
  창 패스에 놓기, 장치 손실 (UI-R1-11).
- 잃는 것: 창 크기 RGBA8 텍스처 하나 (창마다 — 1920 × 1080 이면 약 8 MB, 계산값) 와 frame 마다 SdkRenderer 제출 하나. 글자 측정 (ImGui) 과 그리기
  (DirectWrite) 의 글자 모양이 조금 다를 수 있다 (같은 글꼴 · 같은 크기 기준 — 글자 너비 · 기준선은 사람 QA).
- 검증: `unit_uihost` 합성기 4 케이스 · `unit_client` 글꼴 표 1 케이스, GPU 시험 `render_tests_warp` (D3D12 WARP · Debug Layer) — 층의 텍스처를 ImGui
  UI 패스로 합성해 읽어 본다 (불투명 · 투명 · 반투명 · 글자 · 크기 바꾸기 · 자원 누수 0), 헤드리스 실행 (브리지 길), /WX · 서버 전용 · 전체 CTest.
  실제 창 (Windows D3D12 · Vulkan) 은 사람 QA (QA_CHECKLIST Q-08).
