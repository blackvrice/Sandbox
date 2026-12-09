# ADR-0256. GraphicsUI SDK 렌더러를 Sandbox 의 GraphicsSDK 장치 위에서 (EXTERNAL 모드) — 1 단계: 가져오기 · 빌드 · 텍스처까지

- 상태: **Accepted** (공급 — Genesyra 가 렌더러 소스를 빌드 — 은 [ADR-0291](0291-graphics-binary-package.md) 이 대체: 패키지의 같은 SDK 로 빌드된 렌더러. EXTERNAL · 한 SDK 결정은 그대로) · 날짜: 2026-12-03
- 관련: [ADR-0174](0174-graphics-ui-integration.md) (결정 2 — SdkRenderer 보류, 과도기 ImGui 브리지), [ADR-0253](0253-graphics-ui-core-1-0-0-revendor.md)
  (GraphicsUI 1.0.0), [ADR-0254](0254-graphics-sdk-0-5-0-revendor.md) (GraphicsSDK 0.5.0 — 같은 SDK 고정), [ADR-0168](0168-graphics-sdk-rhi-backend.md)
  (GraphicsSdkUiBridge), UPSTREAM GUI-UP-01 · UI-R1-10

## 맥락

ADR-0174 는 GraphicsUI 의 GPU 렌더러 (SdkRenderer) 를 쓰지 않았다 — 업스트림 렌더러가 자기 GraphicsSDK 스냅숏에 묶여 Sandbox 의 SDK 와
한 프로세스에 둘 수 없었다 (GUI-UP-01). GraphicsUI 1.0.0 은 EXTERNAL 모드 (소비자의 정적 `GraphicsSDK::Core` 와 빌드, 소비자의
`gfx::Device` · 큐를 빌림 — `Renderer::createExternal` · `submitExternalFrame`) 를 내놓았고, ADR-0254 로 두 저장소의 SDK 고정이 같다.
업스트림 1.0.0 의 제품 경로는 D3D12 뿐이다 (Vulkan P11-05 · Metal P11-06 은 다음 판).

## 결정

1. **가져오기** — `tools/vendor_graphics_ui.py` 가 같은 커밋에서 SDK 렌더러의 공개 헤더 (`include/graphics-ui/sdk`) 와 Windows 구현
   (`src/sdk/renderer.cpp` · `glyph_atlas.{cpp,hpp}` (DirectWrite) · `vulkan_shaders.hpp`) 를 함께 푼다. 소스 목록 = 그 커밋의
   `add_library(GraphicsUISdkRenderer …)` + Windows 글리프 (`SDK_RENDERER_SOURCES.txt`), 소비자 SDK 패키지 버전 =
   `cmake/GraphicsSDKDependency.cmake` 의 `gui_sdk_required_version` (`SDK_REQUIRED_VERSION`). 수정 없음, Linux 글리프 (Pango) 는 넣지 않는다.
2. **빌드** — `cmake/SbxGraphicsUiSdk.cmake` (render/ 뒤): Windows · 함께 빌드한 SDK 일 때만 `GraphicsUISdkRenderer` (`GraphicsUI::SdkRenderer`)
   = PUBLIC Core, PRIVATE `GraphicsSDK::Core` · dwrite. 업스트림 EXTERNAL 검사와 같은 판정으로 external/graphics-sdk 의 project VERSION 이
   `SDK_REQUIRED_VERSION` 과 다르면 구성을 멈춘다 (렌더러 소스의 `static_assert(gfx::version …)` 도). 서버 · 도구 전용 구성의 GUI 타깃 검사에 더한다.
3. **장치 공유** — render/ 의 `GraphicsSdkDevice` 가 `gfx::Device` 를 `shared_ptr` 로 쥐고 `GraphicsSdkUiBridge::shareGraphicsSdkDevice` 가
   강한 참조를 준다 (계약: 렌더러가 쓰는 동안 장치가 산다). 렌더러가 GraphicsSDK 로 직접 전이한 텍스처 상태는
   `noteExternalTextureState` 로 Sandbox 의 추적에 맞춘다. render/ 는 여전히 graphics-ui 를 모른다.
4. **어댑터 = `apps/shell/GraphicsUiSdkRenderer`** (SandboxAppShell — 헤더에 gfx · sdk 타입 없음): `create(IRenderDevice&)` — D3D12 장치만,
   어댑터 종류 (하드웨어 · WARP) 를 장치에 맞춰 요청, 제출은 렌더러 (`SubmissionOwner::renderer` — Sandbox 와 같은 그래픽 큐라 뒤의 Sandbox
   제출과 순서가 이어진다). `render(DisplayList, RGBA8 RhiTexture, clear, scale)` — 텍스처 전체를 지우고 그려 ShaderRead 로 둔다.
   `registerFont(FontId, 글꼴 이름)` (DirectWrite). 다른 백엔드 · 빌드는 Unsupported.
5. **아직 창에 쓰지 않는다** — 제품 화면 (Studio 홈 · 작업 공간 · IDE · Hub) 은 과도기 ImGui 브리지 그대로. 창 합성 (그 텍스처를 프레임에 —
   ImGui 이미지 또는 합성 패스), 글꼴 등록 (Sandbox 글꼴 사슬 ↔ FontId), 장치 손실, `--ui-render sdk` 선택 실행은 다음 단계 (UI-R1-10 ·
   11) — 사람 QA (창) 가 필요하다.

## 결과

- 얻는 것: GraphicsUI 의 GPU 렌더러가 Sandbox 의 장치 하나 · 큐 하나 위에서 돈다는 것이 시험으로 증명된다 (sbx_render_tests —
  WARP: 채운 사각형 · DirectWrite 글자 · 배율 2 · 지우기 색 · RGBA8 아닌 대상 거절, D3D12 Debug Layer 오류 0). ImGui 제거 (UI-R10) 의 선행
  조건 중 "같은 SDK 로 그리기" 가 풀렸다.
- 잃는 것: Windows 만 — Vulkan · Metal 은 업스트림 다음 판까지 ImGui 브리지 (두 경로가 한동안 같이 있다). 업스트림 렌더러 소스의
  경고 (MSVC C4244 — `shadowRamp`) 는 우리 경고 정책 밖 (Core 와 같다, GUI-UP-13 처럼 기록만). 앱 셸이 GraphicsSDK::Core 를 직접 링크한다
  (어댑터의 gfx 타입 — 구현 파일 안에서만).
