# SandboxIDE — 스크립트 · 코드 개발 환경 (ADR-0217, IDE-P2). SandboxClient 와 따로 실행한다.
# 의존: IDE 화면 (SandboxIdeGui) · IDE 서비스 · 앱 셸 (창 입력 · 과도기 렌더 경로) · Platform · Render (바탕 + UI 패스) ·
# Process (실행 — SandboxClient · SandboxServer 를 자식 프로세스로, ADR-0222).
# 링크하지 않는 것 (루트의 sbx_forbid_link): SandboxNetwork · SandboxEditor (ImGui 패널) · SandboxStudioGui (Studio 화면) — 게임 월드 ·
# 세션을 만들지 않는다. ImGui 는 과도기 렌더 경로 (GUI-UP-01 · UI-R1-10 뒤 지운다).
add_executable(SandboxIDE
    main.cpp
    IdeOptions.hpp
    IdeOptions.cpp
    IdeRenderer.hpp
    IdeRenderer.cpp
    IdeProcessLauncher.hpp
    IdeProcessLauncher.cpp
)
target_link_libraries(SandboxIDE PRIVATE SandboxIdeGui SandboxIdeServices SandboxAppShell SandboxPlatform SandboxRender SandboxProcess sbx_imgui sbx_warnings)
# 검사의 엔진 에셋 (sbx check · Studio 와 같은 U8 검사 — 배포 묶음은 실행 파일 옆 assets/, ADR-0222)
target_compile_definitions(SandboxIDE PRIVATE SBX_DEFAULT_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets")

if(WIN32)
    set_target_properties(SandboxIDE PROPERTIES WIN32_EXECUTABLE ON) # GUI 서브시스템 (로그는 --console)
    if(MSVC)
        target_link_options(SandboxIDE PRIVATE /ENTRY:mainCRTStartup)
        target_sources(SandboxIDE PRIVATE SandboxIDE.manifest) # Per-Monitor DPI v2
    endif()
endif()
