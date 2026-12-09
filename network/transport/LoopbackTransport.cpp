#include "network/transport/LoopbackTransport.hpp"

#include <nexoryta/transport/LoopbackTransport.hpp>

#include "network/transport/NexorytaInterop.hpp"

namespace sbx::net {

struct LoopbackNetwork::Impl {
    nexoryta::LoopbackNetwork hub;
};

LoopbackNetwork::LoopbackNetwork() : m_impl(std::make_unique<Impl>()) {}
LoopbackNetwork::~LoopbackNetwork() = default;

struct LoopbackTransport::Impl {
    explicit Impl(nexoryta::LoopbackNetwork& hub) : transport(hub) {} // 기본 채널 = legacyThreeChannel
    nexoryta::LoopbackTransport transport;
};

LoopbackTransport::LoopbackTransport(LoopbackNetwork& network)
    : m_impl(std::make_unique<Impl>(network.m_impl->hub)) {}
LoopbackTransport::~LoopbackTransport() = default;

Expected<void> LoopbackTransport::listen(const Endpoint& at, u32 maxConnections) {
    return interop::listen(m_impl->transport, at, maxConnections);
}
u16 LoopbackTransport::boundPort() const noexcept {
    return m_impl->transport.boundPort();
}
Expected<ConnectionId> LoopbackTransport::connect(const Endpoint& to) {
    return interop::connect(m_impl->transport, to);
}
void LoopbackTransport::send(ConnectionId to, Channel channel, std::span<const std::byte> data) {
    interop::send(m_impl->transport, to, channel, data);
}
void LoopbackTransport::poll(std::vector<TransportEvent>& out) {
    interop::poll(m_impl->transport, out);
}
void LoopbackTransport::wait(u32 maxMs) {
    m_impl->transport.wait(maxMs);
}
void LoopbackTransport::disconnect(ConnectionId connection, DisconnectReason reason) {
    interop::disconnect(m_impl->transport, connection, reason);
}
TransportStats LoopbackTransport::stats(ConnectionId connection) const {
    return interop::stats(m_impl->transport, connection);
}
void LoopbackTransport::severAll() {
    m_impl->transport.severAll();
}
usize LoopbackTransport::openConnections() const {
    return m_impl->transport.openConnections();
}

} // namespace sbx::net
