# GenesyraNetwork — Transport · Protocol · ServerHost · ClientSession (docs/08-NETWORK.md, ADR-0024).
# 의존: Core (+ Foundation). Platform · Render · Editor 를 모른다 — GenesyraServer 가 이것과 Core 만으로 돈다.
add_library(GenesyraNetwork STATIC
    transport/Transport.hpp
    transport/Transport.cpp
    transport/LoopbackTransport.hpp
    transport/LoopbackTransport.cpp
    transport/SimulatedTransport.hpp
    transport/SimulatedTransport.cpp
    transport/EnetTransport.hpp
    transport/EnetTransport.cpp
    transport/NexorytaInterop.hpp
    transport/NexorytaInterop.cpp

    protocol/BitStream.hpp
    protocol/BitStream.cpp
    protocol/CommandCodec.hpp
    protocol/CommandCodec.cpp
    protocol/Messages.hpp
    protocol/Messages.cpp

    server/CommandValidator.hpp
    server/CommandValidator.cpp
    server/ServerHost.hpp
    server/ServerHost.cpp
    server/LocalServerHost.hpp
    server/LocalServerHost.cpp

    client/ClientSession.hpp
    client/ClientSession.cpp
    client/ClientWorld.hpp
    client/ClientWorld.cpp
    client/InterpolationClock.hpp
    client/InterpolationClock.cpp

    replication/ReplicationWriter.hpp
    replication/ReplicationWriter.cpp
    replication/Inspect.hpp
    replication/Inspect.cpp
)
add_library(Genesyra::Network ALIAS GenesyraNetwork)
# 전송 구현 (Loopback · Simulated · ENet) 은 Nexoryta 네트워크 SDK 바이너리 패키지 (ADR-0293). network/transport 의 헤더는
# sbx::net 이름 그대로이고 Nexoryta 는 그 .cpp 안에서만 보인다 (PRIVATE — check_includes.py 가 <nexoryta/…> 를 이 폴더로 막는다).
#   SBX_NEXORYTA_MODE  PACKAGE (기본 — nexoryta.lock.json 의 판 · SHA-256 으로 GitHub Release 를 받는다, 캐시 NEXORYTA_CACHE_DIR)
#                      SYSTEM (설치된 SDK — Nexoryta_DIR · CMAKE_PREFIX_PATH) · SOURCE (Nexoryta 체크아웃 — SDK 를 고치며 시험할 때만)
# Nexoryta 패키지는 Windows x64 만 나와 있다 — Linux · macOS 는 SOURCE 로 (ADR-0279 · 0293).
set(SBX_NEXORYTA_MODE "PACKAGE" CACHE STRING "Nexoryta 연결 방식 (PACKAGE · SYSTEM · SOURCE)")
set_property(CACHE SBX_NEXORYTA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_NEXORYTA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Nexoryta" CACHE PATH "Nexoryta 체크아웃 (SOURCE 모드)")
set(NEXORYTA_INSTALL OFF CACHE BOOL "" FORCE) # 배포물에 Nexoryta 헤더 · lib 를 설치하지 않는다 (정적 링크)

# 두 잠금 파일의 Axiontela 는 같아야 한다 — Nexoryta 패키지는 그 판으로 빌드됐고, 한 프로세스에 Axiontela 는 하나다
file(READ "${PROJECT_SOURCE_DIR}/axiontela.lock.json" _sbx_ax_lock)
file(READ "${PROJECT_SOURCE_DIR}/nexoryta.lock.json" _sbx_nx_lock)
string(JSON _sbx_ax_a GET "${_sbx_ax_lock}" sdks Axiontela)
string(JSON _sbx_ax_b GET "${_sbx_nx_lock}" sdks Axiontela)
string(JSON _sbx_ax_same EQUAL "${_sbx_ax_a}" "${_sbx_ax_b}")
if(NOT _sbx_ax_same)
    message(FATAL_ERROR "nexoryta.lock.json 의 sdks.Axiontela 가 axiontela.lock.json 과 다릅니다 — 둘을 같이 올립니다 (ADR-0293)")
endif()

include("${PROJECT_SOURCE_DIR}/cmake/NexorytaDependency.cmake")
nexoryta_dependency(
    MODE ${SBX_NEXORYTA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/nexoryta.lock.json"
    SOURCE_DIR "${SBX_NEXORYTA_SOURCE_DIR}"
    COMPONENTS Transport Simulation Enet)

# 패키지에는 Debug · Release 만 — RelWithDebInfo · MinSizeRel 은 Release lib (/MD) 로 (foundation/CMakeLists.txt 와 같은 이유)
get_property(_sbx_nexoryta_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
foreach(_t IN LISTS _sbx_nexoryta_targets)
    if(_t MATCHES "^(Nexoryta|Axiontela)::")
        set_target_properties(${_t} PROPERTIES MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release MAP_IMPORTED_CONFIG_MINSIZEREL Release)
    endif()
endforeach()

target_link_libraries(GenesyraNetwork
    PUBLIC  GenesyraCore
    PRIVATE Nexoryta::Transport Nexoryta::Simulation Nexoryta::Enet
            sbx_warnings
            sbx_strict_conversions)
