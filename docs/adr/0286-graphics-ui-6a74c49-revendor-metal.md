# ADR-0286. GraphicsUI 를 6a74c49 로 다시 가져온다 — SDK 렌더러의 Metal 외부 장치 · macOS 글리프

- 상태: **Accepted** · 날짜: 2026-12-08
- 관련: [ADR-0174](0174-graphics-ui-integration.md) (고정 커밋으로 가져오기 — 이 ADR 이 고정 커밋을 4906ae6 → 6a74c49 로 옮긴다),
  [ADR-0281](0281-graphics-ui-4906ae6-revendor.md) (앞선 다시 가져오기), [ADR-0256](0256-graphics-ui-sdk-renderer-external.md) (SDK 렌더러 EXTERNAL),
  [ADR-0282](0282-graphics-ui-gpu-layer-window-drawing.md) (GPU 층), [ADR-0285](0285-imgui-free-graphics-ui-window.md) (ImGui 없는 창), [ADR-0279](0279-ci-windows-only-until-linux-macos-devices.md)

## 맥락

ImGui 를 GraphicsUI 로 대체하는 마지막 단계 (UI-R10 — ImGui 삭제) 의 걸림돌 하나는 Metal 이었다: 4906ae6 의 SdkRenderer 는 소비자 장치 (EXTERNAL) 로
D3D12 · Vulkan 만 받아, macOS 에서는 GPU 층을 만들 수 없고 ImGui 길 (과도기 브리지 · ImGui 렌더러) 이 대체였다 (ADR-0282 · 0285). 업스트림 GraphicsUI 가
그 뒤 5 커밋 (`a94c88e1` ~ `6a74c491`, 2026-12-08 — main 에 push 됨) 에서 Metal 을 SdkRenderer 에 넣었다 (MSL 셰이더 · CoreText 글리프 · CAMetalLayer 표면).

## 결정

1. `external/graphics-ui` 를 `6a74c49170d3a85244ee0d03801a95fecbeceeed` 로 다시 가져온다 (`tools/vendor_graphics_ui.py` — 수정 없이). Core 소스 목록 (69) · SDK 요구 버전 (0.0.1 —
   GraphicsSDK `681f0b33`) 은 그대로.
2. 가져오는 SDK 렌더러 파일에 `src/sdk/metal_shaders.hpp` (renderer.cpp 가 늘 include) 와 `src/sdk/glyph_atlas_macos.mm` (CoreText) 를 더한다.
   macOS 글리프 소스는 따로 `SDK_RENDERER_APPLE_SOURCES.txt` 에 적고, `cmake/SbxGraphicsUiSdk.cmake` 가 Apple 이면 Windows 글리프 (`glyph_atlas.cpp`)
   대신 쓴다 (Objective-C++ · ARC · Foundation · CoreText · CoreGraphics — 업스트림 CMakeLists 의 `elseif(APPLE)` 와 같다).
3. GPU 층 (`GraphicsUiGpuLayer`) 은 바꾸지 않는다 — 장치의 백엔드를 SdkRenderer 에 넘기고 받는지는 업스트림이 정한다. Metal 이면 이제 층을 만든다.
4. 업스트림의 새 플랫폼 호스트 (`include/graphics-ui/platform` — Wayland · AppKit ApplicationHost) 는 가져오지 않는다 (Genesyra 는 자기 창 · 입력).
   Core 의 `game_runtime` 계약 (HUD · 월드 공간 UI · 게임패드 포커스 — P17-11 ~ 15) 은 Core 와 함께 들어오지만 쓰지 않는다 — 게임 UI 의 형식 · 배치는
   Genesyra 것 (ADR-0196), GraphicsUI 는 그리기만.
5. 검증 범위: Windows (D3D12 WARP · /WX). macOS 빌드 · Metal 실행은 하지 않는다 (ADR-0279 — Linux · macOS 빌드 없음, 사용자 결정 — 업스트림이 macOS 를
   검증한 뒤 확인).

## 결과

- 얻는 것: 모든 렌더 백엔드 (D3D12 · Vulkan · Metal) 에서 GraphicsUI 화면이 GPU 층으로 — ImGui 대체 길이 더 필요 없다 (UI-R10 에서 지운다).
- 잃는 것 · 위험: macOS 빌드는 이 저장소에서 확인하지 않았다 (Objective-C++ 소스가 처음 들어온다 — 장비 · CI 가 생기면 처음 빌드에서 확인). Linux 는 여전히
  글리프 공급자가 없다 (Pango 소스를 가져오지 않는다 — Linux 빌드 없음).
- 검증: /WX 빌드 · 서버 전용 · 전체 CTest (GPU 층 시험 `render_tests_warp` 그대로), check_includes · check_docs.
