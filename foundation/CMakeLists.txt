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
