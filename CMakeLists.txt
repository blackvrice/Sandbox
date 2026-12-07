# Genesyra Simulation Maker — 루트 빌드 정의
#
# 타깃 경계와 의존 방향은 docs/01-ARCHITECTURE.md 2장이 정한다. 이 파일 끝의
# sbx_check_link_boundaries() 가 그 규칙을 구성 단계에서 강제한다.
cmake_minimum_required(VERSION 3.28)

# macOS 최소 버전 (06 2장 — Metal 3 · Apple Silicon). project() 앞에 둬야 한다. 다른 OS 에서는 쓰이지 않는다.
# 13.4: Apple libc++ 의 std::format 이 쓰는 std::to_chars(double) 이 그 버전의 시스템 라이브러리에 있다 (13.0 이면
# "'to_chars' is unavailable: introduced in macOS 13.3/13.4" 로 컴파일 오류 — SDK 15.4 기준 13.4).
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.4" CACHE STRING "macOS 최소 버전")

project(Genesyra
        VERSION 0.7.0
        DESCRIPTION "Genesyra Simulation Maker"
        LANGUAGES CXX)

if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
    message(FATAL_ERROR "소스 폴더 안에서 빌드하지 마십시오. cmake --preset <name> 을 사용하십시오.")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# C++20 모듈을 쓰지 않는다 (docs/12-CODING-STANDARDS.md 1장). 끄지 않으면 CMake 3.28+ 가
# clang-scan-deps 를 요구하고, 그것이 없는 환경에서 모든 컴파일이 실패한다.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# 실행 파일은 build/<preset>/bin/<Config>/ 에 모은다 (Ninja Multi-Config 가 구성 이름을 붙인다).
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(SbxOptions)
include(SbxCompilerSettings)
include(SbxBoundaries)
include(SbxBuildInfo)
include(SbxShaders)

if(SBX_BUILD_TESTS)
    include(CTest)
endif()

# --- 모듈 (의존 순서) -------------------------------------------------------
add_subdirectory(external)
# 셰이더 빌드 도구 (SPIR-V → MSL) — render 의 셰이더 생성이 쓰므로 render 보다 먼저 (ADR-0035)
if(SBX_SHADER_MSL)
    add_subdirectory(tools/shader)
endif()
add_subdirectory(foundation)
add_subdirectory(script)
add_subdirectory(ui)
add_subdirectory(theme) # 디자인 토큰 · ImGui 테마 (APP-B-02, ADR-0249)
add_subdirectory(core)
# Network 는 Core 위. 서버 · 클라이언트 · 테스트가 쓴다 (헤드리스 — OS 창 · GPU 없음)
add_subdirectory(network)
# GUI 스택 (SBX_BUILD_GUI — cmake/SbxOptions.cmake, APP-C-03 · ADR-0244): 창을 가진 프로그램 · 시험 · 벤치가 하나라도 있으면 만든다.
# 서버 · 도구 전용 구성은 창 · 렌더 · GraphicsSDK · GraphicsUI · ImGui 없이 — Platform 은 크래시 · 프로세스 하위 라이브러리만 (서버 · sbx 가 쓴다)
if(SBX_BUILD_GUI)
    # Platform: 클라이언트가 없어도 입력·오디오 단위 테스트가 쓴다 (창 구현은 OS 별, 없으면 stub).
    add_subdirectory(platform)
    # GraphicsUI 통합 (UI-R1 — ADR-0174): GraphicsUI Core (external/graphics-ui) 와 응용 호스트 GenesyraUiHost.
    # GPU · OS 창 의존이 없어 단위 테스트가 헤드리스로 돈다. 쓰는 곳은 클라이언트 · 시험뿐 (Server 는 링크하지 않는다)
    include(SbxGraphicsUi)
    include(SbxGxml) # GXML · GCSS → C++ (UI-R2-02, ADR-0175)
    add_subdirectory(uihost)
    # Render: RHI 의 순수 로직(핸들 풀·지연 해제·업로드 링)과 이미지 비교를 단위 테스트가 쓴다.
    # 백엔드가 없는 OS 는 createRenderDevice 가 Unsupported.
    add_subdirectory(render)
    include(SbxGraphicsUiSdk) # GraphicsUI SDK 렌더러 — render/ 의 GraphicsSDK::Core 와 (EXTERNAL, Windows — ADR-0256)
else()
    add_subdirectory(platform/crash)
    add_subdirectory(platform/process)
endif()
# Editor (Phase 12): 툴 로직을 단위 테스트가 가짜 IEditorHost 로 돌린다. Network 는 모른다. 서버 · 도구 전용 구성은 Editor Services
# (UI 없는 Studio 서비스 — sbx 가 쓴다) 만 (editor/CMakeLists.txt)
add_subdirectory(editor)
# IDE 라이브러리 (ADR-0217) — 서비스 · 화면. 시험이 헤드리스로 쓴다 (실행 파일은 SBX_BUILD_IDE). 화면은 GUI 스택이 있을 때만
add_subdirectory(ide)
# 프로그램들이 같이 쓰는 UI 없는 서비스 (APP-E-01, ADR-0246) — 게임 라이브러리 · 서버 기록 · 프로그램 찾기 (Client · Hub · genesyra)
add_subdirectory(appservices)
# GenesyraHub 라이브러리 (APP-E-01, ADR-0246) — 서비스 (UI 없음 — 시험이 쓴다) · 화면 (GUI 스택이 있을 때만)
add_subdirectory(hub)

if(SBX_BUILD_SERVER)
    add_subdirectory(apps/server)
endif()

# 앱 셸 (ADR-0217) — 창을 가진 앱 (클라이언트 · Studio · IDE · Hub) 이 같이 쓰는 ImGuiLayer · 과도기 렌더 경로
if(SBX_BUILD_CLIENT OR SBX_BUILD_IDE OR SBX_BUILD_HUB)
    add_subdirectory(apps/shell)
endif()

if(SBX_BUILD_CLIENT)
    add_subdirectory(apps/client)
endif()

if(SBX_BUILD_IDE)
    add_subdirectory(apps/ide)
endif()

if(SBX_BUILD_HUB)
    add_subdirectory(apps/hub)
endif()

if(SBX_BUILD_TOOLS)
    add_subdirectory(tools/sim_check)
    add_subdirectory(tools/net_probe)
    add_subdirectory(tools/sbx)
    add_subdirectory(tools/genesyra) # 플랫폼 명령줄 (APP-E-03, ADR-0245) — sbx 명령 + 프로그램 실행 · 서버 시작 / 멈춤
    # 배포 묶음 타깃 sbx_release (v0.5 M1-T4) — 서버 · sbx (+ 클라이언트) 가 있어야 한다
    if(SBX_BUILD_SERVER)
        add_subdirectory(tools/release)
    endif()
endif()

# GPU 기준 이미지 테스트 (06 14장). 백엔드가 있는 빌드에서만 (Windows D3D12, Vulkan — ADR-0032, macOS Metal — ADR-0037).
if(SBX_BUILD_TESTS AND (WIN32 OR SBX_ENABLE_VULKAN OR SBX_ENABLE_METAL))
    add_subdirectory(tests/render)
endif()

if(SBX_BUILD_TESTS)
    add_subdirectory(tests)
endif()

if(SBX_BUILD_BENCH)
    add_subdirectory(bench)
endif()

# --- 경계 규칙 --------------------------------------------------------------
# 아직 존재하지 않는 타깃에 대한 규칙도 미리 선언해 둔다. 타깃이 생기는 순간부터 검사된다.
sbx_forbid_link(GenesyraFoundation GenesyraCore GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor)
sbx_forbid_link(GenesyraScript     GenesyraCore GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor)
sbx_forbid_link(GenesyraCore       GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor)
sbx_forbid_link(GenesyraNetwork    GenesyraPlatform GenesyraRender GenesyraEditor)
sbx_forbid_link(GenesyraPlatform   GenesyraCore GenesyraNetwork GenesyraRender GenesyraEditor)
sbx_forbid_link(GenesyraCrash      GenesyraCore GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor imgui)
sbx_forbid_link(GenesyraProcess    GenesyraCore GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor imgui)
sbx_forbid_link(GenesyraRender     GenesyraCore GenesyraNetwork GenesyraEditor)
sbx_forbid_link(GenesyraEditor     GenesyraNetwork)
sbx_forbid_link(GenesyraEditorServices GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor sbx_imgui)
sbx_forbid_link(GenesyraServer     GenesyraPlatform GenesyraRender GenesyraEditor imgui GenesyraUiHost GraphicsUICore GenesyraStudioGui
                                  GenesyraGuiKit GenesyraAppShell GenesyraIdeServices GenesyraIdeGui)
# GraphicsUI (UI-R1 — ADR-0174): 통합 계층 (GenesyraUiHost) · 클라이언트 · 시험만. 아래 계층 · 서비스 · 렌더는 GraphicsUI 를 모른다
foreach(_sbx_lower GenesyraFoundation GenesyraScript GenesyraGameUI GenesyraCore GenesyraNetwork GenesyraPlatform GenesyraRender
                   GenesyraEditorServices GenesyraCrash GenesyraProcess sbx_net_probe sbx GenesyraCliCore genesyra GenesyraAppServices
                   GenesyraHubServices)
    sbx_forbid_link(${_sbx_lower} GenesyraUiHost GraphicsUICore)
endforeach()
sbx_forbid_link(GenesyraUiHost     GenesyraCore GenesyraNetwork GenesyraRender GenesyraEditor GenesyraEditorServices imgui sbx_imgui)
sbx_forbid_link(GenesyraStudioGui  GenesyraNetwork GenesyraRender GenesyraEditor imgui sbx_imgui)  # UI-R2-01 (ADR-0175)
# 공용 GraphicsUI 컨트롤 (ADR-0217) — Studio 화면 · IDE 가 같이. 앱 셸 — ECS · 네트워크 · 편집기 · Studio 화면을 모른다
sbx_forbid_link(GenesyraGuiKit     GenesyraNetwork GenesyraRender GenesyraEditor GenesyraStudioGui imgui sbx_imgui)
sbx_forbid_link(GenesyraAppShell   GenesyraCore GenesyraNetwork GenesyraEditor GenesyraEditorServices GenesyraStudioGui GenesyraGuiKit)
# GenesyraIDE (ADR-0217) — 게임 월드 · 세션 · ImGui 패널 · Studio 화면을 링크하지 않는다. 서비스는 UI 를, 화면은 Studio · ImGui 를 모른다
sbx_forbid_link(GenesyraIDE         GenesyraNetwork GenesyraEditor GenesyraStudioGui)
sbx_forbid_link(GenesyraIdeServices GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor GenesyraUiHost GraphicsUICore GenesyraGuiKit
                                   GenesyraAppShell imgui sbx_imgui)
sbx_forbid_link(GenesyraIdeGui      GenesyraNetwork GenesyraRender GenesyraEditor GenesyraStudioGui GenesyraAppShell imgui sbx_imgui)
sbx_forbid_link(sbx_net_probe     GenesyraPlatform GenesyraRender GenesyraEditor imgui)
sbx_forbid_link(sbx               GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor imgui)
# 플랫폼 명령줄 (APP-E-03, ADR-0245) — 다른 프로그램은 따로 띄운다 (링크하지 않는다). 그래픽 · 창 · 네트워크 · GUI 없음
# 프로그램들이 같이 쓰는 서비스 (APP-E-01, ADR-0246) — UI · 창 · 렌더 · 네트워크 · 다른 앱을 모른다
sbx_forbid_link(GenesyraAppServices GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor GenesyraEditorServices GenesyraStudioGui
                                   GenesyraGuiKit GenesyraIdeGui GenesyraIdeServices GenesyraAppShell GenesyraStudioApp imgui sbx_imgui)
# GenesyraHub (APP-E-01, ADR-0246) — 런처. 다른 프로그램은 따로 띄운다 (링크하지 않는다): 게임 세션 · ImGui 패널 · Studio · IDE 화면 ·
# 클라이언트 앱 없음. 서비스는 UI · 창 · 렌더를, 화면은 Studio · IDE 화면 · ImGui · 렌더를 모른다
sbx_forbid_link(GenesyraHub         GenesyraNetwork GenesyraEditor GenesyraStudioGui GenesyraIdeGui GenesyraStudioApp GenesyraClientGame)
sbx_forbid_link(GenesyraHubServices GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor GenesyraUiHost GraphicsUICore GenesyraGuiKit
                                   GenesyraStudioGui GenesyraIdeGui GenesyraAppShell GenesyraStudioApp imgui sbx_imgui)
sbx_forbid_link(GenesyraHubGui      GenesyraNetwork GenesyraRender GenesyraEditor GenesyraStudioGui GenesyraIdeGui GenesyraAppShell
                                   GenesyraStudioApp imgui sbx_imgui)
sbx_forbid_link(GenesyraCliCore    GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor GenesyraStudioGui GenesyraGuiKit
                                  GenesyraIdeGui GenesyraAppShell imgui sbx_imgui)
sbx_forbid_link(genesyra           GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor GenesyraStudioGui GenesyraGuiKit
                                  GenesyraIdeGui GenesyraAppShell GenesyraStudioApp imgui sbx_imgui)
# 프로그램들이 같이 쓰는 모양 (APP-B-02, ADR-0249) — 토큰은 Foundation 만, ImGui 테마 · 위젯은 토큰 · ImGui 만
sbx_forbid_link(GenesyraDesignTokens GenesyraCore GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor GenesyraEditorServices
                                    GenesyraUiHost GraphicsUICore imgui sbx_imgui)
sbx_forbid_link(GenesyraImGuiTheme   GenesyraCore GenesyraNetwork GenesyraPlatform GenesyraRender GenesyraEditor GenesyraEditorServices
                                    GenesyraUiHost GraphicsUICore GenesyraStudioGui GenesyraAppShell GenesyraStudioApp)
# 게임 앱 층 (APP-B-02, ADR-0250) — 런타임 위의 게임 화면 (Player · 게임 UI 그리기 · 키 창 · 프레임 렌더러 · GameApp). ImGui · 앱 셸 · 테마는 되고
# 제작 코드 · IDE · Studio 앱 (ADR-0260) 은 링크하지 않는다
sbx_forbid_link(GenesyraClientGame  GenesyraEditor GenesyraEditorServices GenesyraStudioGui GenesyraGuiKit GenesyraIdeGui GenesyraIdeServices
                                   GenesyraStudioApp)
# 게임 런타임 (APP-B-01, ADR-0248) — GenesyraClient 와 GenesyraStudio 가 같이 쓰는 게임 쪽. 제작 코드 (Editor · Studio 화면 · Studio 서비스) ·
# IDE · 앱 셸 · Studio 앱을 링크하지 않는다. ImGui 는 include 만 막는다 (check_includes) — Render 의 과도기 ImGui 렌더 백엔드로 링크에는 들어온다
sbx_forbid_link(GenesyraClientRuntime GenesyraEditor GenesyraEditorServices GenesyraStudioGui GenesyraGuiKit GenesyraIdeGui
                                     GenesyraIdeServices GenesyraAppShell GenesyraStudioApp)
# GenesyraClient 실행 파일 (APP-C-02, ADR-0263) — 게임만 (GameLaunch + PlayerApplication). Studio 앱 · 제작 코드 (Editor · Studio 서비스 ·
# Studio 화면 · 공용 컨트롤) · IDE 를 링크하지 않는다 — 실행 파일의 링크 목록이 경계를 증명한다
sbx_forbid_link(GenesyraClient        GenesyraStudioApp GenesyraEditor GenesyraEditorServices GenesyraStudioGui GenesyraGuiKit GenesyraIdeGui
                                     GenesyraIdeServices)
# 스크립트 언어 도구 (APP-B-03, ADR-0268) — 게임 런타임은 컴파일러 · VM (GenesyraScript) 만. 언어 서비스 · 색인 · 서식 (GenesyraScriptTools) 은
# 제작 프로그램 (Editor Services 를 거쳐 Studio · IDE) 만
foreach(_sbx_runtime GenesyraCore GenesyraNetwork GenesyraServer GenesyraClientRuntime GenesyraClientGame GenesyraClient sbx_sim_check sbx_net_probe)
    sbx_forbid_link(${_sbx_runtime} GenesyraScriptTools)
endforeach()

# 서버 · 도구 전용 구성 (APP-C-03, ADR-0244): GUI 스택 타깃이 하나라도 생겼으면 구성을 멈춘다 (실수로 다시 들어오는 의존을 막는다).
# 아래 줄은 CTest arch_headless_configure 가 판정에 쓴다
if(NOT SBX_BUILD_GUI)
    foreach(_sbx_gui_target GenesyraPlatform GenesyraRender GraphicsSDKCore GenesyraUiHost GraphicsUICore GraphicsUISdkRenderer sbx_imgui GenesyraAppShell
                            GenesyraGuiKit GenesyraStudioGui GenesyraEditor GenesyraImGuiTheme GenesyraIdeGui GenesyraClientRuntime GenesyraClientGame GenesyraStudioApp GenesyraClient GenesyraStudio GenesyraIDE
                            GenesyraHubGui GenesyraHub)
        if(TARGET ${_sbx_gui_target})
            message(FATAL_ERROR "SBX headless build violation: GUI 타깃 ${_sbx_gui_target} 이 서버 · 도구 전용 구성에 생겼다 (APP-C-03)")
        endif()
    endforeach()
    message(STATUS "SBX headless build: no GUI targets — 창 · 렌더 · GraphicsSDK · GraphicsUI · ImGui 없이 구성 (APP-C-03)")
endif()

# 게임만 구성 (APP-G-01, ADR-0266): GUI 스택은 있지만 (Client) 제작 화면 스택이 없는 구성 — Studio · IDE · Hub · 시험 · 벤치를 끔.
# 제작 타깃이 하나라도 생겼으면 구성을 멈춘다. 아래 줄은 CTest arch_game_only_configure 가 판정에 쓴다
if(SBX_BUILD_GUI AND NOT SBX_BUILD_AUTHORING_GUI)
    foreach(_sbx_authoring_target GenesyraEditor GenesyraGuiKit GenesyraStudioGui GenesyraStudioApp GenesyraStudio GenesyraIdeGui GenesyraIDE
                                  GenesyraHubGui GenesyraHub)
        if(TARGET ${_sbx_authoring_target})
            message(FATAL_ERROR "SBX game-only build violation: 제작 타깃 ${_sbx_authoring_target} 이 게임만 구성에 생겼다 (APP-G-01)")
        endif()
    endforeach()
    message(STATUS "SBX game-only build: no authoring targets — Client · Server · 도구만, 편집기 · Studio · IDE · Hub 화면 없이 구성 (APP-G-01)")
endif()

if(SBX_BOUNDARY_SELFTEST)
    include(SbxBoundarySelftest)
endif()

sbx_check_link_boundaries()
