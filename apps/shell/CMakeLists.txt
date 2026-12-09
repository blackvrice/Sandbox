# GenesyraAppShell — 창을 가진 앱 (GenesyraClient · GenesyraStudio · GenesyraIDE · GenesyraHub) 이 같이 쓰는 앱 셸 (ADR-0217, IDE-P1-02).
#   FontFallback           글꼴 사슬 (--font → 설정 폰트 → OS 묶음) · 글자 덮기 · 글꼴 파일 재기 (loadUiTextFonts)
#   UiRenderer             바탕 지우기 + GPU 층 덮기 (IDE · Hub — 월드 렌더러 없이, ADR-0246 · 0285)
#   GraphicsUiSdkRenderer  GraphicsUI 의 GPU 렌더러 (SdkRenderer — EXTERNAL, Genesyra 의 GraphicsSDK 장치 · 큐) 로 DisplayList → 텍스처
#                          (GUI-UP-01, ADR-0256 — 장치의 백엔드: D3D12 · Vulkan · Metal, ADR-0282 · 0286)
#   GraphicsUiGpuLayer     창 렌더러 하나의 GPU 층 — SdkRenderer 가 그린 창 크기 텍스처 (UI-R1-10, ADR-0282)
#   GuiWindowHost          GraphicsUI 창 frame — 글꼴 재기 · 합성기 · GPU 층 (IDE · Hub 는 창에 직접, Client · Studio 는 게임 렌더러가
#                          월드 위에 — ADR-0285 · 0288). ImGui 는 없다 (UI-R10-02 · 03, ADR-0289)
# Core (ECS) · Network · Editor · Studio 화면을 모른다 (루트의 sbx_forbid_link).
add_library(GenesyraAppShell STATIC
    FontFallback.hpp
    FontFallback.cpp
    UiRenderer.hpp
    UiRenderer.cpp
    GraphicsUiSdkRenderer.hpp
    GraphicsUiSdkRenderer.cpp
    GraphicsUiGpuLayer.hpp
    GraphicsUiGpuLayer.cpp
    GuiWindowHost.hpp
    GuiWindowHost.cpp
)
add_library(Genesyra::AppShell ALIAS GenesyraAppShell)
target_link_libraries(GenesyraAppShell PUBLIC GenesyraPlatform GenesyraUiHost GraphicsUI::Core PRIVATE GenesyraRender sbx_warnings) # Render — UiRenderer (바탕 + 층 덮기)
if(TARGET GraphicsUI::SdkRenderer) # Graphics 패키지 (ADR-0291) — 고정 패키지에는 늘 있다
    # GraphicsSDK::Core — 어댑터가 SDK 장치 · 텍스처 (gfx::) 를 렌더러에 넘긴다 (render/ 의 GraphicsSdkUiBridge 로 얻는다)
    target_link_libraries(GenesyraAppShell PRIVATE GraphicsUI::SdkRenderer GraphicsSDK::Core)
endif()
