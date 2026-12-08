# GraphicsUI SDK 렌더러 (GraphicsUI::SdkRenderer — ADR-0256, GUI-UP-01). GraphicsUI 의 DisplayList 를 GPU 로 그리는 렌더러를
# Genesyra 의 GraphicsSDK::Core (external/graphics-sdk) 와 함께 빌드한다 — 업스트림의 EXTERNAL 모드 (한 프로세스 한 SDK).
#
#   소스        external/graphics-ui 의 SDK_RENDERER_SOURCES.txt (그 커밋의 add_library(GraphicsUISdkRenderer …) + 글리프 공급자 —
#               tools/vendor_graphics_ui.py)
#   버전 계약   SDK_REQUIRED_VERSION (업스트림 gui_sdk_required_version) = external/graphics-sdk 의 project VERSION — 다르면 구성을 멈춘다
#               (업스트림 GraphicsSDKDependency.cmake 의 EXTERNAL 검사와 같은 판정). 렌더러 소스의 static_assert (gfx::version) 도 본다
#   백엔드      장치의 것 (ADR-0282) — 업스트림 외부 장치 경로 = D3D12 · Vulkan (미리 만든 SPIR-V) · Metal (MSL — ADR-0286).
#               모든 OS 에서 만든다: Windows = DirectWrite 글리프 (dwrite), macOS = CoreText 글리프 (SDK_RENDERER_APPLE_SOURCES.txt —
#               Objective-C++ · ARC), 그 밖 = 업스트림 glyph_atlas.cpp 의 "글리프 공급자 없음" (Linux 빌드 없음 — ADR-0279).
#               Windows 의 D3D12 밖과 Windows 밖은 미검증 (사용자 결정 — 업스트림이 Vulkan · macOS 를 검증한 뒤)
#   설치본 SDK  SBX_SYSTEM_GRAPHICS_SDK=ON 이면 만들지 않는다 (설치본의 버전 변수가 render/ 범위라 같은 판정을 할 수 없다)
#
# render/ (GraphicsSDK::Core 를 만드는 곳) 뒤에 include 한다. 쓰는 곳: GenesyraAppShell (apps/shell/GraphicsUiSdkRenderer) · GPU 시험.
include_guard(GLOBAL)

if(SBX_SYSTEM_GRAPHICS_SDK OR NOT TARGET GraphicsSDK::Core OR NOT TARGET GraphicsUICore)
    message(STATUS "Genesyra: GraphicsUI SDK 렌더러 — 없음 (함께 빌드한 GraphicsSDK 만, ADR-0256)")
    return()
endif()

set(_sbx_gui_dir "${PROJECT_SOURCE_DIR}/external/graphics-ui")
foreach(_f SDK_RENDERER_SOURCES.txt SDK_RENDERER_APPLE_SOURCES.txt SDK_REQUIRED_VERSION)
    if(NOT EXISTS "${_sbx_gui_dir}/${_f}")
        message(FATAL_ERROR "external/graphics-ui/${_f} 가 없다 — tools/vendor_graphics_ui.py 로 다시 가져온다")
    endif()
endforeach()
file(STRINGS "${_sbx_gui_dir}/SDK_RENDERER_SOURCES.txt" _sbx_gui_sdk_sources)
file(STRINGS "${_sbx_gui_dir}/SDK_RENDERER_APPLE_SOURCES.txt" _sbx_gui_sdk_apple_sources)
file(STRINGS "${_sbx_gui_dir}/SDK_REQUIRED_VERSION" _sbx_gui_sdk_required LIMIT_COUNT 1)
if(APPLE) # Windows 글리프 (DirectWrite) 대신 CoreText — 업스트림 CMakeLists 의 elseif(APPLE) 와 같다
    list(FILTER _sbx_gui_sdk_sources EXCLUDE REGEX "glyph_atlas\\.cpp$")
    list(APPEND _sbx_gui_sdk_sources ${_sbx_gui_sdk_apple_sources})
    enable_language(OBJCXX)
endif()
list(TRANSFORM _sbx_gui_sdk_sources PREPEND "${_sbx_gui_dir}/")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_sbx_gui_dir}/SDK_RENDERER_SOURCES.txt" "${_sbx_gui_dir}/SDK_RENDERER_APPLE_SOURCES.txt"
    "${_sbx_gui_dir}/SDK_REQUIRED_VERSION")

# 소비자 SDK 의 패키지 버전 — 함께 빌드한 디렉터리의 project VERSION (업스트림 EXTERNAL 모드와 같은 읽기)
get_target_property(_sbx_gfx_alias GraphicsSDK::Core ALIASED_TARGET)
get_target_property(_sbx_gfx_source_dir ${_sbx_gfx_alias} SOURCE_DIR)
get_directory_property(_sbx_gfx_version DIRECTORY "${_sbx_gfx_source_dir}" DEFINITION GraphicsSDK_VERSION)
if(NOT _sbx_gfx_version STREQUAL _sbx_gui_sdk_required)
    message(FATAL_ERROR "GraphicsUI SDK 렌더러는 GraphicsSDK ${_sbx_gui_sdk_required} 를 요구한다 (external/graphics-sdk = '${_sbx_gfx_version}') — "
                        "두 고정 커밋을 맞춘다 (docs/graphics-ui-refactor/DEPENDENCY_CONTRACT.md)")
endif()

add_library(GraphicsUISdkRenderer STATIC ${_sbx_gui_sdk_sources})
add_library(GraphicsUI::SdkRenderer ALIAS GraphicsUISdkRenderer)
set_target_properties(GraphicsUISdkRenderer PROPERTIES CXX_EXTENSIONS OFF FOLDER "external")
target_compile_features(GraphicsUISdkRenderer PUBLIC cxx_std_23)
# 공개 헤더 (include/graphics-ui/sdk) 는 Core 와 같은 include 경로 (SYSTEM — 우리 경고 정책 밖)
target_link_libraries(GraphicsUISdkRenderer PUBLIC GraphicsUI::Core PRIVATE GraphicsSDK::Core)
if(WIN32)
    target_link_libraries(GraphicsUISdkRenderer PRIVATE dwrite) # 글리프 공급자 (DirectWrite)
elseif(APPLE)
    target_link_libraries(GraphicsUISdkRenderer PRIVATE "-framework Foundation" "-framework CoreText" "-framework CoreGraphics")
    set_source_files_properties("${_sbx_gui_dir}/src/sdk/glyph_atlas_macos.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
endif()
target_compile_definitions(GraphicsUISdkRenderer
    PRIVATE GRAPHICSUI_SDK_REQUIRED_VERSION="${_sbx_gui_sdk_required}"
    PUBLIC SBX_HAS_GRAPHICS_UI_SDK=1)
if(MSVC)
    target_compile_options(GraphicsUISdkRenderer PRIVATE /permissive- /utf-8)
    target_compile_definitions(GraphicsUISdkRenderer PRIVATE NOMINMAX)
endif()

message(STATUS "Genesyra: GraphicsUI SDK 렌더러 — EXTERNAL (GraphicsSDK ${_sbx_gfx_version}, 장치의 백엔드)")
