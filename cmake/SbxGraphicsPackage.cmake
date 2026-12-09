# GraphicsSDK · GraphicsUI 바이너리 패키지 (ADR-0291 — ADR-0169 · 0174 · 0256 의 소스 사본을 대신한다).
#
# GenesyraRender 의 그래픽 백엔드 GraphicsSDK::Core, UI 코어 GraphicsUI::Core, GPU UI 렌더러 GraphicsUI::SdkRenderer, GXML AOT 컴파일러
# (share/GraphicsUI/compilers) 를 업스트림이 만든 설치 prefix 하나에서 가져온다. 렌더러는 같은 SDK 로 빌드됐다 (한 프로세스 한 SDK —
# 업스트림 EXTERNAL 모드). 패키지 = GraphicsUI tools/package_windows_sdk_renderer.py 가 GraphicsSDK tools/windows_combined_package.py 의
# ZIP 위에 만든 ZIP: Windows x64 · D3D12 + Vulkan · Debug (/MDd, 'd' 접미사) + Release (/MD).
#
#   기본    고정 ZIP (아래 이름 · URL · SHA-256) 을 받아 SBX_GRAPHICS_CACHE (기본 <저장소>/.cache/graphics — DXC 와 같은 곳, .gitignore) 에 푼다 — 한 번만, 프리셋끼리 같이 쓴다
#   선택    SBX_GRAPHICS_PACKAGE_ZIP — 받지 않고 이 ZIP 을 푼다 (해시는 같아야 한다 — 오프라인 · 릴리스 전 시험)
#           SBX_GRAPHICS_PACKAGE_DIR — 이미 풀린 prefix 를 그대로 쓴다 (업스트림을 고치며 시험할 때 · Windows 밖). 고정 패키지와
#           다를 수 있다 — 결과를 적을 때 그 prefix 의 share/GraphicsUI/package.json 을 함께 적는다
#
# 고정 패키지는 Windows x64 MSVC (clang-cl 포함) 만 — 다른 OS 의 GUI 구성은 SBX_GRAPHICS_PACKAGE_DIR 이 없으면 멈춘다 (ADR-0279 ·
# 0291). RelWithDebInfo · MinSizeRel 은 패키지의 Release 를 쓴다. 갱신: docs/15-BUILD.md "Graphics 패키지 갱신".
#
# 결과: GraphicsSDK::Core · GraphicsUI::Core · (있으면) GraphicsUI::SdkRenderer 타깃, SBX_GRAPHICS_PREFIX (쓴 prefix —
# 중첩 구성 시험이 넘긴다), SBX_GRAPHICS_UI_COMPILERS (gxmlc.py 가 있는 폴더). 루트 CMakeLists 에서 include 한다 (가져온 타깃은
# 그 디렉터리와 아래에서 보인다).
include_guard(GLOBAL)

set(SBX_GRAPHICS_PACKAGE_NAME "GraphicsUI-1.0.0-windows-x64-60f65b7e7d06-sdk-0.0.1-9df433f55b25")
set(SBX_GRAPHICS_PACKAGE_URL "https://github.com/blackvrice/Sandbox/releases/download/graphics-60f65b7e7d06-9df433f55b25/${SBX_GRAPHICS_PACKAGE_NAME}.zip")
set(SBX_GRAPHICS_PACKAGE_SHA256 "eeae523c5cae2044025050476207d1ad139da55fa3df025b26816f5739f3601f")
set(SBX_GRAPHICS_UI_VERSION "1.0.0")
set(SBX_GRAPHICS_SDK_VERSION "0.0.1")

set(SBX_GRAPHICS_PACKAGE_DIR "" CACHE PATH "풀린 GraphicsUI + GraphicsSDK 설치 prefix (비우면 고정 패키지 — ADR-0291)")
set(SBX_GRAPHICS_PACKAGE_ZIP "" CACHE FILEPATH "받지 않고 풀 고정 패키지 ZIP (SHA-256 이 같아야 한다)")
set(SBX_GRAPHICS_CACHE "${PROJECT_SOURCE_DIR}/.cache/graphics" CACHE PATH "받은 Graphics 패키지를 푸는 곳 (프리셋끼리 같이 쓴다)")

function(_sbx_graphics_fetch out_prefix)
    if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT MSVC)
        message(FATAL_ERROR "고정 Graphics 패키지는 Windows x64 MSVC (clang-cl) 만 있다 — 이 구성은 SBX_GRAPHICS_PACKAGE_DIR 로 "
                            "그 OS 의 GraphicsUI + GraphicsSDK 설치 prefix 를 준다 (ADR-0291)")
    endif()
    set(prefix "${SBX_GRAPHICS_CACHE}/${SBX_GRAPHICS_PACKAGE_NAME}")
    set(${out_prefix} "${prefix}" PARENT_SCOPE)
    # 풀기는 마지막의 이름 바꾸기로 끝난다 — 이 파일이 있으면 온전히 풀린 것
    if(EXISTS "${prefix}/share/GraphicsUI/package.json")
        return()
    endif()
    if(SBX_GRAPHICS_PACKAGE_ZIP)
        set(zip "${SBX_GRAPHICS_PACKAGE_ZIP}")
    else()
        set(zip "${SBX_GRAPHICS_CACHE}/${SBX_GRAPHICS_PACKAGE_NAME}.zip")
    endif()
    if(EXISTS "${zip}")
        file(SHA256 "${zip}" digest)
        if(NOT digest STREQUAL SBX_GRAPHICS_PACKAGE_SHA256)
            if(SBX_GRAPHICS_PACKAGE_ZIP)
                message(FATAL_ERROR "SBX_GRAPHICS_PACKAGE_ZIP 의 SHA-256 이 다르다: ${digest} (고정 ${SBX_GRAPHICS_PACKAGE_SHA256})")
            endif()
            file(REMOVE "${zip}") # 반쯤 받은 파일 — 다시 받는다
        endif()
    endif()
    if(NOT EXISTS "${zip}")
        message(STATUS "Genesyra: Graphics 패키지 받기 — ${SBX_GRAPHICS_PACKAGE_URL}")
        string(RANDOM LENGTH 8 tag)
        set(partial "${zip}.${tag}.part") # 같은 캐시를 쓰는 다른 구성과 겹쳐도 서로의 파일을 덮지 않는다
        file(DOWNLOAD "${SBX_GRAPHICS_PACKAGE_URL}" "${partial}" TLS_VERIFY ON
             EXPECTED_HASH SHA256=${SBX_GRAPHICS_PACKAGE_SHA256} STATUS status)
        list(GET status 0 code)
        if(NOT code EQUAL 0)
            file(REMOVE "${partial}")
            list(GET status 1 reason)
            message(FATAL_ERROR "Graphics 패키지를 받지 못했다 (${code}: ${reason}) — 네트워크가 없으면 SBX_GRAPHICS_PACKAGE_ZIP 으로 "
                                "받아 둔 ZIP 을 준다 (docs/15-BUILD.md)")
        endif()
        file(RENAME "${partial}" "${zip}" RESULT renamed NO_REPLACE)
        if(NOT renamed EQUAL 0) # 다른 구성이 먼저 받았다 — 해시가 고정이라 같은 파일
            file(REMOVE "${partial}")
        endif()
    endif()
    string(RANDOM LENGTH 8 tag)
    set(staging "${SBX_GRAPHICS_CACHE}/.extract-${tag}")
    # TOUCH: ZIP 의 시각은 시간대 없는 지역 시각 — 만든 곳 (KST) 보다 서쪽 (CI 의 UTC) 에서 풀면 설정 파일이 미래가 되어 ninja 가
    # build.ninja 를 끝없이 다시 만든다 ("still dirty after 100 tries"). 푼 시각으로 맞춘다
    file(ARCHIVE_EXTRACT INPUT "${zip}" DESTINATION "${staging}" TOUCH)
    if(NOT EXISTS "${staging}/${SBX_GRAPHICS_PACKAGE_NAME}/share/GraphicsUI/package.json")
        file(REMOVE_RECURSE "${staging}")
        message(FATAL_ERROR "${zip} 에 ${SBX_GRAPHICS_PACKAGE_NAME}/share/GraphicsUI/package.json 이 없다")
    endif()
    file(RENAME "${staging}/${SBX_GRAPHICS_PACKAGE_NAME}" "${prefix}" RESULT renamed NO_REPLACE)
    file(REMOVE_RECURSE "${staging}") # 이름 바꾸기가 졌으면 (다른 구성이 먼저 풀었다) 그쪽을 쓴다
    if(NOT EXISTS "${prefix}/share/GraphicsUI/package.json")
        message(FATAL_ERROR "Graphics 패키지를 ${prefix} 에 풀지 못했다 (${renamed})")
    endif()
endfunction()

if(SBX_GRAPHICS_PACKAGE_DIR)
    get_filename_component(SBX_GRAPHICS_PREFIX "${SBX_GRAPHICS_PACKAGE_DIR}" ABSOLUTE)
    set(_sbx_graphics_source "SBX_GRAPHICS_PACKAGE_DIR")
    set(_sbx_graphics_renderer OPTIONAL_COMPONENTS SdkRenderer)
else()
    _sbx_graphics_fetch(SBX_GRAPHICS_PREFIX)
    set(_sbx_graphics_source "${SBX_GRAPHICS_PACKAGE_NAME}")
    set(_sbx_graphics_renderer COMPONENTS SdkRenderer)
endif()

# 이 prefix 만 본다 (시스템에 설치된 다른 GraphicsSDK · GraphicsUI 를 섞지 않는다). SDK 를 먼저 찾아 두면 GraphicsUI 설정 파일의
# find_dependency(GraphicsSDK … EXACT) 가 같은 것을 쓴다
find_package(GraphicsSDK ${SBX_GRAPHICS_SDK_VERSION} EXACT CONFIG REQUIRED PATHS "${SBX_GRAPHICS_PREFIX}" NO_DEFAULT_PATH)
find_package(GraphicsUI ${SBX_GRAPHICS_UI_VERSION} EXACT CONFIG REQUIRED ${_sbx_graphics_renderer}
             PATHS "${SBX_GRAPHICS_PREFIX}" NO_DEFAULT_PATH)

set(_sbx_graphics_targets GraphicsSDK::Core GraphicsUI::Core)
if(TARGET GraphicsUI::SdkRenderer)
    list(APPEND _sbx_graphics_targets GraphicsUI::SdkRenderer)
    # 앱 셸의 어댑터 (apps/shell/GraphicsUiSdkRenderer.cpp) 가 렌더러가 있는 빌드인지 본다
    set_property(TARGET GraphicsUI::SdkRenderer APPEND PROPERTY INTERFACE_COMPILE_DEFINITIONS SBX_HAS_GRAPHICS_UI_SDK=1)
endif()
# 패키지는 Debug · Release 두 구성뿐 — 나머지 구성은 Release (같은 /MD 런타임). 비우면 CMake 가 처음 구성 (Debug, /MDd) 을 골라
# LNK2038 (런타임 불일치) 이 난다
set_target_properties(${_sbx_graphics_targets} PROPERTIES
    MAP_IMPORTED_CONFIG_RELWITHDEBINFO "Release" MAP_IMPORTED_CONFIG_MINSIZEREL "Release")

set(SBX_GRAPHICS_UI_COMPILERS "${SBX_GRAPHICS_PREFIX}/share/GraphicsUI/compilers")
set(_sbx_graphics_provenance "")
if(EXISTS "${SBX_GRAPHICS_PREFIX}/share/GraphicsUI/package.json")
    file(READ "${SBX_GRAPHICS_PREFIX}/share/GraphicsUI/package.json" _sbx_graphics_json)
    string(JSON _sbx_gui_commit ERROR_VARIABLE _sbx_json_error GET "${_sbx_graphics_json}" source_commit)
    string(JSON _sbx_gfx_commit ERROR_VARIABLE _sbx_json_error GET "${_sbx_graphics_json}" graphics_sdk source_commit)
    if(NOT _sbx_json_error)
        string(SUBSTRING "${_sbx_gui_commit}" 0 12 _sbx_gui_commit)
        string(SUBSTRING "${_sbx_gfx_commit}" 0 12 _sbx_gfx_commit)
        set(_sbx_graphics_provenance " — GraphicsUI ${_sbx_gui_commit} · GraphicsSDK ${_sbx_gfx_commit}")
    endif()
endif()
message(STATUS "Genesyra: Graphics 패키지 ${_sbx_graphics_source} (GraphicsUI ${GraphicsUI_VERSION} · GraphicsSDK "
               "${GraphicsSDK_VERSION}${_sbx_graphics_provenance}) — ${SBX_GRAPHICS_PREFIX}")
