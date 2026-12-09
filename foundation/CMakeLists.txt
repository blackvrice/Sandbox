# GenesyraFoundation — 의존 없음. docs/01-ARCHITECTURE.md 2장.
add_library(GenesyraFoundation STATIC
    audio/WavDecoder.hpp
    audio/WavDecoder.cpp
    types/Types.hpp
    types/Error.hpp
    types/Error.cpp
    assert/Assert.hpp
    assert/Assert.cpp
    log/Log.hpp
    log/Log.cpp
    diag/Scrub.hpp
    diag/Scrub.cpp
    diag/Report.hpp
    diag/Report.cpp
    hash/Fnv1a.hpp
    hash/Sha256.hpp
    hash/Sha256.cpp
    handle/Handle.hpp
    container/SmallVector.hpp
    container/FixedString.hpp
    math/Vec2.hpp
    io/FileIo.hpp
    io/FileIo.cpp
    io/Console.hpp
    io/Console.cpp
    io/AppPaths.hpp
    io/AppPaths.cpp
    job/JobSystem.hpp
    job/JobSystem.cpp
    version/SemVer.hpp
    version/SemVer.cpp
    text/Utf8.hpp
    text/TextPosition.hpp
    text/TextPosition.cpp
)
add_library(Genesyra::Foundation ALIAS GenesyraFoundation)

# include 루트는 저장소 루트다: #include "foundation/hash/Fnv1a.hpp"
# 모듈 간 include 방향은 tools/check_includes.py 가 검사한다.
target_include_directories(GenesyraFoundation PUBLIC
    "${PROJECT_SOURCE_DIR}"
    "${SBX_GENERATED_DIR}")
target_compile_features(GenesyraFoundation PUBLIC cxx_std_23)
target_link_libraries(GenesyraFoundation PRIVATE sbx_warnings sbx_strict_conversions)
# JobSystem (std::thread)
find_package(Threads REQUIRED)
target_link_libraries(GenesyraFoundation PUBLIC Threads::Threads)
# io/Console 의 utf8Arguments (CommandLineToArgvW)
if(WIN32)
    target_link_libraries(GenesyraFoundation PUBLIC shell32)
endif()

# --- Axiontela 이전 (feature/axiontela-integration) ------------------------------------------------------------
# SBX_USE_AXIONTELA=ON: foundation 의 범용 헤더 (types · assert · log · hash · handle · version · container · math · text · io ·
# job) 가 Axiontela 로 전달되고, 그 .cpp 는 컴파일하지 않는다. 원래 파일은 지우지 않는다 — OFF 로 되돌리면 옛 구현 그대로.
# 남는 것: audio/WavDecoder · diag/Scrub · diag/Report (Sandbox 전용).
option(SBX_USE_AXIONTELA "foundation 범용 코드를 Axiontela 로 전달" OFF)
# 기본 PACKAGE: axiontela.lock.json 의 버전 · 체크섬으로 GitHub Releases 바이너리를 받는다 (캐시 AXIONTELA_CACHE_DIR). SDK 를 고치며 시험할 때만 SOURCE.
set(SBX_AXIONTELA_MODE "PACKAGE" CACHE STRING "Axiontela 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_AXIONTELA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(_sbx_axiontela_default "${PROJECT_SOURCE_DIR}/../Axiontela")
if(NOT EXISTS "${_sbx_axiontela_default}/CMakeLists.txt" AND EXISTS "${PROJECT_SOURCE_DIR}/../CoreSDK/CMakeLists.txt")
    set(_sbx_axiontela_default "${PROJECT_SOURCE_DIR}/../CoreSDK")
endif()
set(SBX_AXIONTELA_SOURCE_DIR "${_sbx_axiontela_default}" CACHE PATH "Axiontela 체크아웃 (SOURCE 모드)")

if(SBX_USE_AXIONTELA)
    set(AXIONTELA_INSTALL OFF CACHE BOOL "" FORCE) # Sandbox 배포물에 Axiontela 헤더 · lib 를 설치하지 않는다
    include("${PROJECT_SOURCE_DIR}/cmake/AxiontelaDependency.cmake")
    axiontela_dependency(
        MODE ${SBX_AXIONTELA_MODE}
        LOCKFILE "${PROJECT_SOURCE_DIR}/axiontela.lock.json"
        SOURCE_DIR "${SBX_AXIONTELA_SOURCE_DIR}"
        COMPONENTS Base Diagnostics Utility Text Math Collections IO Platform Task)
    # 전달된 헤더의 .cpp — 같은 이름을 두 번 정의하지 않도록 빌드에서 뺀다
    set_source_files_properties(
        types/Error.cpp assert/Assert.cpp log/Log.cpp hash/Sha256.cpp version/SemVer.cpp text/TextPosition.cpp
        io/FileIo.cpp io/Console.cpp io/AppPaths.cpp job/JobSystem.cpp
        PROPERTIES HEADER_FILE_ONLY ON)
    target_link_libraries(GenesyraFoundation PUBLIC
        Axiontela::Base Axiontela::Diagnostics Axiontela::Utility Axiontela::Text Axiontela::Math
        Axiontela::Collections Axiontela::IO Axiontela::Platform Axiontela::Task)
    target_compile_definitions(GenesyraFoundation PUBLIC SBX_USE_AXIONTELA=1)
else()
    target_compile_definitions(GenesyraFoundation PUBLIC SBX_USE_AXIONTELA=0)
endif()
