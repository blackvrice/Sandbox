# 빌드 옵션. 목록과 의미는 docs/15-BUILD.md 3장.
# 옵션은 해당 기능이 실제로 생기는 Phase 에 추가한다 (쓰이지 않는 옵션을 미리 만들지 않는다).

option(SBX_BUILD_SERVER         "GenesyraServer 빌드"                                   ON)
option(SBX_BUILD_CLIENT         "GenesyraClient 빌드 (Phase 6: 빈 창 + 앱 상태기계)"         ON)
option(SBX_BUILD_STUDIO         "GenesyraStudio 빌드 (제작 도구 — SBX_BUILD_CLIENT 가 켜졌을 때만, APP-G-01 · ADR-0266)" ON)
option(SBX_BUILD_IDE            "GenesyraIDE 빌드 (스크립트 · 코드 개발 환경 — ADR-0217)"    ON)
option(SBX_BUILD_HUB            "GenesyraHub 빌드 (플랫폼 런처 — APP-E-01, ADR-0246)"        ON)
option(SBX_BUILD_TESTS          "GenesyraTests 와 CTest 등록"                           ON)
option(SBX_BUILD_TOOLS          "개발 도구(sbx_sim_check) 빌드"                          ON)
option(SBX_BUILD_BENCH          "sbx_bench 벤치마크 빌드 (docs/14-PERFORMANCE.md)"         OFF)
option(SBX_WARNINGS_AS_ERRORS   "경고를 에러로 (CI 에서 ON)"                            OFF)
# 시험 훅 (ADR-0216): 일부러 죽이는 옵션 (--crash-test · --abort-after-autosaves) 을 실행 파일에 넣는다. 기본 = 시험을 만드는 구성.
# 배포 묶음 구성은 OFF — 꺼지면 그 옵션은 "모르는 옵션" 이고, 그 옵션을 쓰는 CTest 는 등록하지 않는다
option(SBX_ENABLE_TEST_HOOKS    "시험 훅 (--crash-test · --abort-after-autosaves) — 배포 구성은 OFF" ${SBX_BUILD_TESTS})

# GUI 스택 (APP-C-03, ADR-0244) — 창 · GPU · GraphicsSDK · GraphicsUI · ImGui · 렌더 · 셰이더 · 편집기 / IDE 화면 라이브러리. 옵션이 아니라
# 위 옵션에서 정한다: 창을 가진 프로그램 (Client · Studio · IDE · Hub) · 시험 · 벤치 중 하나라도 켜면 ON. 모두 끄면 (서버 · 도구 전용 구성)
# configure 가 그 타깃을 만들지 않고, 만들어졌으면 실패한다 (루트 CMakeLists 끝). 서버 · sbx · 헤드리스 도구만 남는다.
if(SBX_BUILD_CLIENT OR SBX_BUILD_IDE OR SBX_BUILD_HUB OR SBX_BUILD_TESTS OR SBX_BUILD_BENCH)
    set(SBX_BUILD_GUI ON)
else()
    set(SBX_BUILD_GUI OFF)
endif()

# 제작 화면 스택 (APP-G-01, ADR-0266) — ImGui 편집기 (GenesyraEditor) · 공용 GraphicsUI 컨트롤 (GenesyraGuiKit) · Studio 화면 (GenesyraStudioGui) ·
# IDE 화면 · Hub 화면 (둘 다 GuiKit 위). 옵션이 아니라 위 옵션에서: Studio · IDE · Hub · 시험 · 벤치 중 하나라도 켜면 ON. 게임만 구성
# (Client · Server · 도구 — Studio · IDE · Hub · 시험을 끔) 은 GUI 스택은 있어도 이 타깃을 만들지 않는다 (루트 CMakeLists 끝이 검사)
if(SBX_BUILD_GUI AND ((SBX_BUILD_CLIENT AND SBX_BUILD_STUDIO) OR SBX_BUILD_IDE OR SBX_BUILD_HUB OR SBX_BUILD_TESTS OR SBX_BUILD_BENCH))
    set(SBX_BUILD_AUTHORING_GUI ON)
else()
    set(SBX_BUILD_AUTHORING_GUI OFF)
endif()
# 시험은 Studio 실행 파일 · 제작 라이브러리를 쓴다 — Studio 를 끄면 시험도 끈다
if(SBX_BUILD_TESTS AND SBX_BUILD_CLIENT AND NOT SBX_BUILD_STUDIO)
    message(FATAL_ERROR "SBX_BUILD_STUDIO=OFF 는 SBX_BUILD_TESTS=OFF 와 함께 (시험이 GenesyraStudio 를 쓴다 — ADR-0266)")
endif()

# 렌더 백엔드 (docs/06-RENDERING.md 5장, ADR-0032). D3D12 는 Windows 에서 언제나. Vulkan 은 Linux 기본, Windows 는 켜서
# D3D12 와 함께 빌드한다 (--rhi vulkan 으로 고른다 — 같은 기준 이미지로 두 백엔드를 비교). macOS 는 Metal (14C, ADR-0037).
if(WIN32 OR APPLE)
    set(_sbx_vulkan_default OFF)
else()
    set(_sbx_vulkan_default ON)
endif()
option(SBX_ENABLE_VULKAN        "Vulkan 렌더 백엔드 (Graphics SDK 기반)" ${_sbx_vulkan_default})
if(APPLE)
    option(SBX_ENABLE_METAL     "Metal 렌더 백엔드 (Graphics SDK 기반, macOS 기본)"  ON)
else()
    set(SBX_ENABLE_METAL OFF)
endif()

# Linux 창 (docs/07-PLATFORM.md 6.2, ADR-0033). X11 은 Linux 기본 — libx11-dev (+ libxi-dev) 가 필요하다.
# 끄면 X11 창 없이 (둘 다 끄면 GenesyraClient --headless 만 — 서버 · 도구 빌드 머신용).
# Wayland 는 13C (ADR-0034) — libwayland-dev · wayland-protocols · libxkbcommon-dev · libdecor-0-dev. 둘 다 켜면 실행 중에
# 고른다 (WAYLAND_DISPLAY 가 있으면 Wayland, 안 되면 X11 — GenesyraClient --platform 으로 강제).
if(UNIX AND NOT APPLE)
    option(SBX_ENABLE_X11       "Linux X11 창 (platform/linux — Xlib · XIM · XInput2)"     ON)
    option(SBX_ENABLE_WAYLAND   "Linux Wayland 창 (platform/linux — libdecor · xkbcommon · text-input-v3)" ON)
else()
    set(SBX_ENABLE_X11 OFF)
    set(SBX_ENABLE_WAYLAND OFF)
endif()

# 경계 검사 자체를 검사하기 위한 내부 옵션. tests/ 의 arch_link_boundary_selftest 만 켠다.
# 켜면 GenesyraServer 에 금지된 링크를 일부러 추가하므로 구성이 반드시 실패해야 한다.
option(SBX_BOUNDARY_SELFTEST    "내부: 경계 검사 실패 경로 시험"                       OFF)
mark_as_advanced(SBX_BOUNDARY_SELFTEST)
