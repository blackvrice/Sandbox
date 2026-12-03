# SandboxHub — 플랫폼 런처 (APP-E-01, ADR-0246). 프로그램 · 프로젝트 · 게임 · 서버를 보이고 다른 프로그램을 따로 띄운다.
# 의존: Hub 화면 (SandboxHubGui) · Hub 서비스 · 앱 셸 (창 입력 · 과도기 렌더 경로 — IDE 와 같다) · Platform · Process.
# 링크하지 않는 것 (루트의 sbx_forbid_link): SandboxNetwork · SandboxEditor · SandboxStudioGui · SandboxIdeGui · SandboxClientApp.
add_executable(SandboxHub
    main.cpp
    HubOptions.hpp
    HubOptions.cpp
)
target_link_libraries(SandboxHub PRIVATE SandboxHubGui SandboxHubServices SandboxAppShell SandboxPlatform SandboxProcess sbx_imgui
                      sbx_warnings)

if(WIN32)
    set_target_properties(SandboxHub PROPERTIES WIN32_EXECUTABLE ON) # GUI 서브시스템 (로그는 --console)
    if(MSVC)
        target_link_options(SandboxHub PRIVATE /ENTRY:mainCRTStartup)
        target_sources(SandboxHub PRIVATE SandboxHub.manifest) # Per-Monitor DPI v2
    endif()
endif()
