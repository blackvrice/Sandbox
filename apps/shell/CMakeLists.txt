# SandboxAppShell — 창을 가진 앱 (SandboxClient · SandboxIDE) 이 같이 쓰는 앱 셸 (ADR-0217, IDE-P1-02).
#   ImGuiLayer             PlatformEvent → ImGui (입력 · IME · 클립보드 · 커서) · 글꼴 사슬 (FontFallback)
#   GraphicsUiImGuiBridge  GraphicsUI DisplayList → ImDrawList — 과도기 렌더 경로 (UI-R1-04, ADR-0174). GraphicsUI 의 GPU 렌더러가
#                          Sandbox 의 GraphicsSDK 를 쓰게 되면 (GUI-UP-01 · UI-R1-10) 지운다 — 그때 이 라이브러리는 창 · 입력만 남는다
# Core (ECS) · Network · Editor · Studio 화면을 모른다 (루트의 sbx_forbid_link).
add_library(SandboxAppShell STATIC
    ImGuiLayer.hpp
    ImGuiLayer.cpp
    FontFallback.hpp
    FontFallback.cpp
    GraphicsUiImGuiBridge.hpp
    GraphicsUiImGuiBridge.cpp
)
add_library(Sandbox::AppShell ALIAS SandboxAppShell)
target_link_libraries(SandboxAppShell PUBLIC SandboxPlatform SandboxUiHost GraphicsUI::Core PRIVATE sbx_imgui sbx_warnings)
