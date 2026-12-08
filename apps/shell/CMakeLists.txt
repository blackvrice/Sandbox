# GenesyraAppShell — 창을 가진 앱 (GenesyraClient · GenesyraStudio · GenesyraIDE · GenesyraHub) 이 같이 쓰는 앱 셸 (ADR-0217, IDE-P1-02).
#   ImGuiLayer             PlatformEvent → ImGui (입력 · IME · 클립보드 · 커서) · 글꼴 사슬 (FontFallback)
#   GraphicsUiImGuiBridge  GraphicsUI DisplayList → ImDrawList — 과도기 렌더 경로 (UI-R1-04, ADR-0174). GraphicsUI 의 GPU 렌더러가
#                          Genesyra 의 GraphicsSDK 를 쓰게 되면 (GUI-UP-01 · UI-R1-10) 지운다 — 그때 이 라이브러리는 창 · 입력만 남는다
#   UiRenderer             바탕 지우기 + UI 한 패스 (IDE · Hub — 월드 렌더러 없이, ADR-0246)
#   GraphicsUiSdkRenderer  GraphicsUI 의 GPU 렌더러 (SdkRenderer — EXTERNAL, Genesyra 의 GraphicsSDK 장치 · 큐) 로 DisplayList → 텍스처
#                          (GUI-UP-01, ADR-0256 — 장치의 백엔드: D3D12 · Vulkan, ADR-0282)
#   GraphicsUiGpuLayer     창 렌더러 하나의 GPU 층 — SdkRenderer 텍스처를 그 창의 ImGui 렌더러에 외부 텍스처로 (UI-R1-10, ADR-0282)
#   GraphicsUiPresenter    화면의 그리기 묶음 → 합친 DisplayList → GPU 층 (없으면 과도기 브리지) (UI-R1-10, ADR-0282)
#   GuiWindowHost          GraphicsUI 프로그램 (IDE · Hub) 의 창 frame — ImGui 없이 글꼴 재기 · GPU 층을 창에 직접, 안 되면 ImGui 길 (ADR-0285)
# Core (ECS) · Network · Editor · Studio 화면을 모른다 (루트의 sbx_forbid_link).
add_library(GenesyraAppShell STATIC
    ImGuiLayer.hpp
    ImGuiLayer.cpp
    FontFallback.hpp
    FontFallback.cpp
    GraphicsUiImGuiBridge.hpp
    GraphicsUiImGuiBridge.cpp
    UiRenderer.hpp
    UiRenderer.cpp
    GraphicsUiSdkRenderer.hpp
    GraphicsUiSdkRenderer.cpp
    GraphicsUiGpuLayer.hpp
    GraphicsUiGpuLayer.cpp
    GraphicsUiPresenter.hpp
    GraphicsUiPresenter.cpp
    GuiWindowHost.hpp
    GuiWindowHost.cpp
)
add_library(Genesyra::AppShell ALIAS GenesyraAppShell)
target_link_libraries(GenesyraAppShell PUBLIC GenesyraPlatform GenesyraUiHost GraphicsUI::Core PRIVATE GenesyraRender sbx_imgui sbx_warnings) # Render — UiRenderer (바탕 + UI 패스)
if(TARGET GraphicsUISdkRenderer)
    # GraphicsSDK::Core — 어댑터가 SDK 장치 · 텍스처 (gfx::) 를 렌더러에 넘긴다 (render/ 의 GraphicsSdkUiBridge 로 얻는다)
    target_link_libraries(GenesyraAppShell PRIVATE GraphicsUI::SdkRenderer GraphicsSDK::Core)
endif()
