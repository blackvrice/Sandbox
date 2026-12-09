# vendored 서드파티를 CMake 타깃으로 노출한다. 목록·버전은 external/README.md.
# SYSTEM include: 서드파티 헤더의 경고를 우리 경고 정책에서 뺀다.

add_library(sbx_nlohmann_json INTERFACE)
target_include_directories(sbx_nlohmann_json SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/nlohmann_json/include")
# 암묵적 변환(json → T) 을 끈다. 타입이 틀린 읽기가 조용히 통과하지 않게.
target_compile_definitions(sbx_nlohmann_json INTERFACE JSON_USE_IMPLICIT_CONVERSIONS=0)
add_library(nlohmann_json::nlohmann_json ALIAS sbx_nlohmann_json)

add_library(sbx_doctest INTERFACE)
target_include_directories(sbx_doctest SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
# doctest 는 기본으로 std::ostream 등을 앞선언만 한다. MSVC 에서는 그 상태로 std::string_view 를 문자열화하지 못해
# CHECK(sv == ...) 가 컴파일되지 않는다 (Windows 에서 실제로 발생 — test_error.cpp). 표준 헤더를 직접 포함하게 한다.
target_compile_definitions(sbx_doctest INTERFACE DOCTEST_CONFIG_USE_STD_HEADERS)

# stb_image · stb_image_write (공개 도메인 / MIT). 구현은 render/asset/StbImpl.cpp 한 곳에서 (STB_*_IMPLEMENTATION).
add_library(sbx_stb INTERFACE)
target_include_directories(sbx_stb SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/stb")

# ENet 은 지웠다 — Nexoryta 네트워크 SDK 바이너리 패키지 안에 있다 (network/CMakeLists.txt, ADR-0293).

# Vulkan-Headers · Graphics SDK · GraphicsUI 소스 사본은 지웠다 — 업스트림이 만든 바이너리 패키지를 받는다 (cmake/SbxGraphicsPackage.cmake,
# ADR-0291). volk 는 자체 Vulkan 백엔드 (ADR-0168 로 제거) 만 썼다 — 지웠다.

# SPIRV-Cross 1.4.304.1 (Apache-2.0 또는 MIT) — 빌드 때만 쓰는 호스트 도구 sbx_msl (SPIR-V → MSL, tools/shader/sbx_msl.cpp)
# 에 링크한다. 실행 파일 · 엔진 라이브러리에는 들어가지 않는다 (ADR-0035). 코어 · GLSL · MSL 컴파일러만 넣었다.
if(SBX_SHADER_MSL)
    add_library(sbx_spirv_cross STATIC
        spirv-cross/spirv_cross.cpp
        spirv-cross/spirv_parser.cpp
        spirv-cross/spirv_cross_parsed_ir.cpp
        spirv-cross/spirv_cfg.cpp
        spirv-cross/spirv_glsl.cpp
        spirv-cross/spirv_msl.cpp)
    target_include_directories(sbx_spirv_cross SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/spirv-cross")
    target_compile_features(sbx_spirv_cross PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(sbx_spirv_cross PRIVATE /w)
    else()
        target_compile_options(sbx_spirv_cross PRIVATE -w)
    endif()
endif()
