# GenesyraPlatform — 창 · 입력 · 오디오. 의존: Foundation (+ nlohmann/json 은 ActionMap 파싱에만, PRIVATE).
# Core · Render · Network 를 링크하면 루트의 경계 검사가 구성을 중단한다. docs/07-PLATFORM.md 1장.
add_library(GenesyraPlatform STATIC
    common/Key.hpp
    common/PlatformEvent.hpp
    common/Window.hpp
    common/Window.cpp
    common/HeadlessWindow.hpp
    common/HeadlessWindow.cpp
    common/Gamepad.hpp
    common/GamepadSource.cpp
    common/InputSystem.hpp
    common/InputSystem.cpp
    common/ActionMap.hpp
    common/ActionMap.cpp
    common/Audio.hpp
    common/Platform.hpp
    common/FramePacer.cpp
    common/Locale.cpp
    audio/NullAudioBackend.hpp
    audio/NullAudioBackend.cpp
    audio/SonorytaAudioBackend.hpp
    audio/SonorytaAudioBackend.cpp
    # 순수 표 — 모든 OS 에서 컴파일해 단위 테스트가 확인한다 (AppKit 을 쓰지 않는다). 키 코드 표 자체는 Afferoryta (ADR-0297)
    macos/MacKeyMap.hpp
    macos/MacKeyMap.cpp
)
add_library(Genesyra::Platform ALIAS GenesyraPlatform)

if(WIN32)
    target_sources(GenesyraPlatform PRIVATE
        windows/Win32Common.hpp
        windows/Win32Window.cpp
        windows/Win32Platform.cpp)
    # 유니코드 API, Windows 10 API (GetDpiForWindow · AdjustWindowRectExForDpi · Per-Monitor v2)
    target_compile_definitions(GenesyraPlatform PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
                                                       _WIN32_WINNT=0x0A00 WINVER=0x0A00)
    target_link_libraries(GenesyraPlatform PRIVATE user32 imm32 shell32)
elseif(SBX_ENABLE_X11 OR SBX_ENABLE_WAYLAND)
    # Linux 창: X11 (Phase 13B, ADR-0033) · Wayland (Phase 13C, ADR-0034). 둘 다 켜면 실행 중에 고른다
    # (WAYLAND_DISPLAY 가 있으면 Wayland, 안 되면 X11 — --platform 으로 강제).
    target_sources(GenesyraPlatform PRIVATE
        linux/LinuxWindows.hpp
        linux/LinuxPlatform.cpp)
    if(SBX_ENABLE_X11)
        # libX11 은 링크, XInput2(libXi)는 있으면 캡처 중 Raw 이동에 쓴다.
        find_package(X11)
        if(NOT X11_FOUND)
            message(FATAL_ERROR "X11 개발 파일이 없습니다 — Debian/Ubuntu: sudo apt install libx11-dev libxi-dev "
                                "(X11 창 없이 빌드하려면 -D SBX_ENABLE_X11=OFF)")
        endif()
        # libX11-xcb: Xlib 연결의 XCB 연결 (XGetXCBConnection) — 렌더러의 XCB 표면 (Graphics SDK, ADR-0170)
        if(NOT TARGET X11::X11_xcb)
            message(FATAL_ERROR "libX11-xcb 개발 파일이 없습니다 — Debian/Ubuntu: sudo apt install libx11-xcb-dev "
                                "(렌더러가 X11 창에 그리려면 필요하다)")
        endif()
        target_sources(GenesyraPlatform PRIVATE linux/X11Window.cpp)
        target_link_libraries(GenesyraPlatform PRIVATE X11::X11 X11::X11_xcb)
        if(TARGET X11::Xi)
            target_link_libraries(GenesyraPlatform PRIVATE X11::Xi)
            target_compile_definitions(GenesyraPlatform PRIVATE SBX_HAS_XINPUT2=1)
        else()
            message(STATUS "Genesyra: XInput2(libxi-dev)가 없다 — 커서 캡처는 가운데로 되돌리는 방식 (가속이 섞인다)")
        endif()
        # 렌더러 (XCB 표면 — NativeWindowHandle::xcbConnection) 와 시험이 안다
        target_compile_definitions(GenesyraPlatform PUBLIC SBX_HAS_X11=1)
    endif()
    if(SBX_ENABLE_WAYLAND)
        include(SbxWayland)
        sbx_wayland_protocols(GenesyraPlatform
            unstable/text-input/text-input-unstable-v3.xml
            unstable/relative-pointer/relative-pointer-unstable-v1.xml
            unstable/pointer-constraints/pointer-constraints-unstable-v1.xml)
        target_sources(GenesyraPlatform PRIVATE
            linux/WaylandInput.hpp
            linux/WaylandInput.cpp
            linux/WaylandWindow.cpp)
        target_link_libraries(GenesyraPlatform PRIVATE PkgConfig::SBX_WAYLAND)
        # C 리스너 표(libdecor 의 reserved 칸 · 버전 밖 이벤트)는 일부만 채운다 — 나머지는 nullptr 이 맞다
        if(NOT MSVC)
            set_source_files_properties(linux/WaylandWindow.cpp PROPERTIES COMPILE_OPTIONS -Wno-missing-field-initializers)
        endif()
        # Vulkan 의 Wayland 표면 · 시험이 안다
        target_compile_definitions(GenesyraPlatform PUBLIC SBX_HAS_WAYLAND=1)
    endif()
elseif(APPLE)
    # macOS 창 (Phase 14B, ADR-0036): AppKit · Objective-C++ (ARC). 창 · 이벤트는 메인 스레드 전용.
    enable_language(OBJCXX)
    target_sources(GenesyraPlatform PRIVATE
        macos/MacWindows.hpp
        macos/CocoaWindow.mm
        macos/MacPlatform.cpp)
    set_source_files_properties(macos/CocoaWindow.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
    target_link_libraries(GenesyraPlatform PRIVATE "-framework AppKit" "-framework QuartzCore" "-framework CoreGraphics")
    # Metal 백엔드(render/metal) · 시험이 안다
    target_compile_definitions(GenesyraPlatform PUBLIC SBX_HAS_COCOA=1)
else()
    # 창 구현이 없는 빌드: X11 · Wayland 를 모두 끈 Linux. createWindow 는 Unsupported.
    target_sources(GenesyraPlatform PRIVATE stub/StubPlatform.cpp)
endif()

# 오디오 (ADR-0295): 믹스 · 리샘플 · 버스 · WAV 디코드 · 출력 장치 (Windows WASAPI) 는 Sonoryta 오디오 SDK 바이너리 패키지.
# platform/audio/SonorytaAudioBackend 가 IAudioBackend 로 감싸고, Sonoryta 는 그 .cpp 안에서만 보인다 (PRIVATE —
# check_includes.py 가 <sonoryta/…> 를 platform/audio/ 로 막는다).
#   SBX_SONORYTA_MODE  PACKAGE (기본 — sonoryta.lock.json 의 판 · SHA-256 으로 GitHub Release 를 받는다, 캐시 SONORYTA_CACHE_DIR)
#                      SYSTEM (설치된 SDK — Sonoryta_DIR · CMAKE_PREFIX_PATH) · SOURCE (Sonoryta 체크아웃 — SDK 를 고치며 시험할 때만)
# Sonoryta 패키지는 Windows x64 만 나와 있다 — Linux · macOS 는 SOURCE 로 (출력 장치 백엔드는 아직 없다 — 앱은 Null 로).
set(SBX_SONORYTA_MODE "PACKAGE" CACHE STRING "Sonoryta 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_SONORYTA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_SONORYTA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Sonoryta" CACHE PATH "Sonoryta 체크아웃 (SOURCE 모드)")
set(SONORYTA_INSTALL OFF CACHE BOOL "" FORCE) # 배포물에 Sonoryta 헤더 · lib 를 설치하지 않는다 (정적 링크)

# 두 잠금 파일의 Axiontela 는 같아야 한다 — Sonoryta 패키지는 그 판으로 빌드됐고, 한 프로세스에 Axiontela 는 하나다
file(READ "${PROJECT_SOURCE_DIR}/axiontela.lock.json" _sbx_ax_lock)
file(READ "${PROJECT_SOURCE_DIR}/sonoryta.lock.json" _sbx_so_lock)
string(JSON _sbx_ax_a GET "${_sbx_ax_lock}" sdks Axiontela)
string(JSON _sbx_ax_b GET "${_sbx_so_lock}" sdks Axiontela)
string(JSON _sbx_ax_same EQUAL "${_sbx_ax_a}" "${_sbx_ax_b}")
if(NOT _sbx_ax_same)
    message(FATAL_ERROR "sonoryta.lock.json 의 sdks.Axiontela 가 axiontela.lock.json 과 다릅니다 — 둘을 같이 올립니다 (ADR-0295)")
endif()

include("${PROJECT_SOURCE_DIR}/cmake/SonorytaDependency.cmake")
sonoryta_dependency(
    MODE ${SBX_SONORYTA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/sonoryta.lock.json"
    SOURCE_DIR "${SBX_SONORYTA_SOURCE_DIR}"
    COMPONENTS DSP Core Audio)

# 패키지에는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release lib (/MD) 로 (foundation/CMakeLists.txt 와 같은 이유)
get_property(_sbx_sonoryta_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
foreach(_t IN LISTS _sbx_sonoryta_targets)
    if(_t MATCHES "^(Sonoryta|Axiontela)::")
        set_target_properties(${_t} PROPERTIES MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release MAP_IMPORTED_CONFIG_MINSIZEREL Release)
    endif()
endforeach()

# 입력 (ADR-0297): 물리 키 · 마우스 버튼 · 수정자 · 게임패드 열거와 이름, 키 코드 표 (Win32 스캔 코드 · evdev · macOS),
# 입력 상태 계산 (InputSystem — pressed · released · repeated · 포커스 잃음 해제), 게임패드 장치 (Windows XInput) 는
# Afferoryta 입력 SDK 바이너리 패키지. platform/common 의 공개 헤더 (Key.hpp · Gamepad.hpp · InputSystem.hpp) 는 그대로이고
# Key.hpp · Gamepad.hpp 가 Afferoryta 의 열거를 별칭으로 보여 준다 (PUBLIC — check_includes.py 가 <afferoryta/…> 를
# platform/ 으로 막는다). ActionMap (settings/input.json 형식) · 창 · PlatformEvent 는 Sandbox 에 남는다.
#   SBX_AFFERORYTA_MODE  PACKAGE (기본 — afferoryta.lock.json 의 판 · SHA-256 으로 GitHub Release 를 받는다, 캐시 AFFERORYTA_CACHE_DIR)
#                        SYSTEM (설치된 SDK — Afferoryta_DIR · CMAKE_PREFIX_PATH) · SOURCE (Afferoryta 체크아웃 — SDK 를 고치며 시험할 때만)
# Afferoryta 패키지는 Windows x64 만 나와 있다 — Linux · macOS 는 SOURCE 로 (ADR-0279).
set(SBX_AFFERORYTA_MODE "PACKAGE" CACHE STRING "Afferoryta 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_AFFERORYTA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_AFFERORYTA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Afferoryta" CACHE PATH "Afferoryta 체크아웃 (SOURCE 모드)")
set(AFFERORYTA_INSTALL OFF CACHE BOOL "" FORCE) # 배포물에 Afferoryta 헤더 · lib 를 설치하지 않는다 (정적 링크)
set(AFFERORYTA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(AFFERORYTA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

file(READ "${PROJECT_SOURCE_DIR}/afferoryta.lock.json" _sbx_af_lock)
string(JSON _sbx_ax_d GET "${_sbx_af_lock}" sdks Axiontela)
string(JSON _sbx_ax_same3 EQUAL "${_sbx_ax_a}" "${_sbx_ax_d}")
if(NOT _sbx_ax_same3)
    message(FATAL_ERROR "afferoryta.lock.json 의 sdks.Axiontela 가 axiontela.lock.json 과 다릅니다 — 둘을 같이 올립니다 (ADR-0297)")
endif()

include("${PROJECT_SOURCE_DIR}/cmake/AfferorytaDependency.cmake")
afferoryta_dependency(
    MODE ${SBX_AFFERORYTA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/afferoryta.lock.json"
    SOURCE_DIR "${SBX_AFFERORYTA_SOURCE_DIR}"
    COMPONENTS Keyboard Mouse Gamepad Event Input Platform)

get_property(_sbx_afferoryta_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
foreach(_t IN LISTS _sbx_afferoryta_targets)
    if(_t MATCHES "^(Afferoryta|Axiontela)::")
        set_target_properties(${_t} PROPERTIES MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release MAP_IMPORTED_CONFIG_MINSIZEREL Release)
    endif()
endforeach()

find_package(Threads REQUIRED)

target_link_libraries(GenesyraPlatform
    PUBLIC GenesyraFoundation
           Afferoryta::Keyboard Afferoryta::Mouse Afferoryta::Gamepad # Key.hpp · Gamepad.hpp 의 별칭 (ADR-0297)
    PRIVATE Afferoryta::Event Afferoryta::Input Afferoryta::Platform  # InputSystem · 게임패드 장치 — .cpp 에서만
            Sonoryta::Audio sbx_nlohmann_json sbx_warnings Threads::Threads)

# 충돌 처리기 — 따로 된 타깃 (서버도 링크한다, v0.5 M1-T1)
add_subdirectory(crash)
add_subdirectory(process)
