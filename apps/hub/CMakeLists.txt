# GenesyraHub — 플랫폼 런처 (APP-E-01, ADR-0246). 프로그램 · 프로젝트 · 게임 · 서버를 보이고 다른 프로그램을 따로 띄운다.
# 의존: Hub 화면 (GenesyraHubGui) · Hub 서비스 · 앱 셸 (창 입력 · 과도기 렌더 경로 — IDE 와 같다) · Platform · Process.
# 링크하지 않는 것 (루트의 sbx_forbid_link): GenesyraNetwork · GenesyraEditor · GenesyraStudioGui · GenesyraIdeGui · GenesyraStudioApp.
add_executable(GenesyraHub
    main.cpp
    HubOptions.hpp
    HubOptions.cpp
)
target_link_libraries(GenesyraHub PRIVATE GenesyraHubGui GenesyraHubServices GenesyraAppShell GenesyraPlatform GenesyraProcess sbx_imgui
                      sbx_warnings)

if(WIN32)
    set_target_properties(GenesyraHub PROPERTIES WIN32_EXECUTABLE ON) # GUI 서브시스템 (로그는 --console)
    if(MSVC)
        target_link_options(GenesyraHub PRIVATE /ENTRY:mainCRTStartup)
        target_sources(GenesyraHub PRIVATE GenesyraHub.manifest) # Per-Monitor DPI v2
    endif()
endif()
