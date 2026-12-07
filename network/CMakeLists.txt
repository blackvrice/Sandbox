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
target_link_libraries(GenesyraNetwork
    PUBLIC  GenesyraCore
    PRIVATE sbx_enet                  # enet.h 는 transport/EnetTransport.cpp 안에서만 (check_includes.py)
            sbx_warnings
            sbx_strict_conversions)
