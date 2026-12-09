# GenesyraFoundation — 의존 없음. docs/01-ARCHITECTURE.md 2장.
add_library(GenesyraFoundation STATIC
    audio/WavDecoder.hpp
    audio/WavDecoder.cpp
    types/Types.hpp
    types/Error.hpp
    assert/Assert.hpp
    log/Log.hpp
    diag/Scrub.hpp
    diag/Scrub.cpp
    diag/Report.hpp
    diag/Report.cpp
    hash/Fnv1a.hpp
    hash/Sha256.hpp
    handle/Handle.hpp
    container/SmallVector.hpp
    container/FixedString.hpp
    math/Vec2.hpp
    io/FileIo.hpp
    io/Console.hpp
    io/AppPaths.hpp
    job/JobSystem.hpp
    version/SemVer.hpp
    text/Utf8.hpp
    text/TextPosition.hpp
)
add_library(Genesyra::Foundation ALIAS GenesyraFoundation)

# include 루트는 저장소 루트다: #include "foundation/hash/Fnv1a.hpp"
# 모듈 간 include 방향은 tools/check_includes.py 가 검사한다.
target_include_directories(GenesyraFoundation PUBLIC
    "${PROJECT_SOURCE_DIR}"
    "${SBX_GENERATED_DIR}")
target_compile_features(GenesyraFoundation PUBLIC cxx_std_23)
target_link_libraries(GenesyraFoundation PRIVATE sbx_warnings sbx_strict_conversions)

# 범용 기반 (types · assert · log · hash · handle · version · container · math · text · io · job) 은 Axiontela 바이너리 패키지
# (ADR-0292). 여기의 그 헤더는 sbx:: 이름으로 전달만 한다. GenesyraFoundation 에 남은 구현은 Genesyra 전용 —
# audio/WavDecoder · diag/Scrub · diag/Report.
#   SBX_AXIONTELA_MODE  PACKAGE (기본 — axiontela.lock.json 의 버전 · SHA-256 으로 GitHub Release 를 받는다, 캐시 AXIONTELA_CACHE_DIR)
#                       SYSTEM (설치된 SDK — Axiontela_DIR · CMAKE_PREFIX_PATH) · SOURCE (Axiontela 체크아웃 — SDK 를 고치며 시험할 때만)
set(SBX_AXIONTELA_MODE "PACKAGE" CACHE STRING "Axiontela 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_AXIONTELA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_AXIONTELA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Axiontela" CACHE PATH "Axiontela 체크아웃 (SOURCE 모드)")
set(AXIONTELA_INSTALL OFF CACHE BOOL "" FORCE) # 배포물에 Axiontela 헤더 · lib 를 설치하지 않는다 (정적 링크)
include("${PROJECT_SOURCE_DIR}/cmake/AxiontelaDependency.cmake")
axiontela_dependency(
    MODE ${SBX_AXIONTELA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/axiontela.lock.json"
    SOURCE_DIR "${SBX_AXIONTELA_SOURCE_DIR}"
    COMPONENTS Base Diagnostics Utility Text Math Collections IO Platform Task)
target_link_libraries(GenesyraFoundation PUBLIC
    Axiontela::Base Axiontela::Diagnostics Axiontela::Utility Axiontela::Text Axiontela::Math
    Axiontela::Collections Axiontela::IO Axiontela::Platform Axiontela::Task)

# 패키지에는 Debug · Release 만 있다 — RelWithDebInfo · MinSizeRel 은 Release lib (/MD) 로. 정하지 않으면 CMake 가 목록의
# 첫 구성 (Debug, /MDd) 을 골라 CRT 가 섞인다 (SbxGraphicsPackage 와 같다)
get_property(_sbx_axiontela_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
foreach(_t IN LISTS _sbx_axiontela_targets)
    if(_t MATCHES "^Axiontela::")
        set_target_properties(${_t} PROPERTIES MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release MAP_IMPORTED_CONFIG_MINSIZEREL Release)
    endif()
endforeach()
