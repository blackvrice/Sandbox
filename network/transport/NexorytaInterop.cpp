#include "network/transport/NexorytaInterop.hpp"

#include <format>
#include <utility>

namespace sbx::net::interop {

Error toSbx(const nexoryta::NetworkError& e, std::string_view what) {
    Error out = e.toAxiontelaError();
    if (static_cast<u16>(out.code) > static_cast<u16>(kLastErrorCode)) {
        out.code = ErrorCode::IoError; // Timeout · Cancelled · OutOfMemory · SystemError — Genesyra 범위 밖 (ADR-0292 3)
    }
    out.message = std::format("{} — {}", what, out.message);
    return out;
}

TransportStats fromNx(const nexoryta::NetworkStatistics& s) noexcept {
    TransportStats t;
    t.rttMs = s.rttMs;
    t.rttVarianceMs = s.rttVarianceMs;
    t.packetLoss = s.packetLoss;
    t.bytesSent = s.bytesSent;
    t.bytesReceived = s.bytesReceived;
    t.packetsSent = s.packetsSent;
    t.packetsReceived = s.packetsReceived;
    return t;
}

nexoryta::NetworkStatistics toNx(const TransportStats& s) noexcept {
    nexoryta::NetworkStatistics t;
    t.rttMs = s.rttMs;
    t.rttVarianceMs = s.rttVarianceMs;
    t.packetLoss = s.packetLoss;
    t.bytesSent = s.bytesSent;
    t.bytesReceived = s.bytesReceived;
    t.packetsSent = s.packetsSent;
    t.packetsReceived = s.packetsReceived;
    return t;
}

TransportEvent fromNx(nexoryta::TransportEvent&& e) {
    TransportEvent out;
    switch (e.type) {
    case nexoryta::TransportEvent::Type::Connected:
        out.type = TransportEvent::Type::Connected;
        break;
    case nexoryta::TransportEvent::Type::Disconnected:
        out.type = TransportEvent::Type::Disconnected;
        break;
    case nexoryta::TransportEvent::Type::Received:
        out.type = TransportEvent::Type::Received;
        break;
    }
    out.connection = fromNx(e.connection);
    out.channel = static_cast<Channel>(e.channel); // legacyThreeChannel — 0 · 1 · 2 만 나온다
    out.reason = fromNx(e.reason);
    out.data = std::move(e.data);
    return out;
}

nexoryta::TransportEvent toNx(TransportEvent&& e) {
    nexoryta::TransportEvent out;
    switch (e.type) {
    case TransportEvent::Type::Connected:
        out.type = nexoryta::TransportEvent::Type::Connected;
        break;
    case TransportEvent::Type::Disconnected:
        out.type = nexoryta::TransportEvent::Type::Disconnected;
        break;
    case TransportEvent::Type::Received:
        out.type = nexoryta::TransportEvent::Type::Received;
        break;
    }
    out.connection = toNx(e.connection);
    out.channel = static_cast<nexoryta::ChannelId>(e.channel);
    out.reason = toNx(e.reason);
    out.data = std::move(e.data);
    return out;
}

Expected<void> listen(nexoryta::ITransport& t, const Endpoint& at, u32 maxConnections) {
    if (auto r = t.listen(toNx(at), maxConnections); !r) {
        return std::unexpected(toSbx(r.error(), std::format("{} 에서 listen 하지 못했습니다", at.describe())));
    }
    return {};
}

Expected<ConnectionId> connect(nexoryta::ITransport& t, const Endpoint& to) {
    auto r = t.connect(toNx(to));
    if (!r) {
        return std::unexpected(toSbx(r.error(), std::format("{} 에 접속하지 못했습니다", to.describe())));
    }
    return fromNx(*r);
}

void send(nexoryta::ITransport& t, ConnectionId to, Channel channel, std::span<const std::byte> data) {
    (void)t.send(toNx(to), static_cast<nexoryta::ChannelId>(channel), data);
}

void poll(nexoryta::ITransport& t, std::vector<TransportEvent>& out) {
    std::vector<nexoryta::TransportEvent> events;
    t.poll(events);
    out.reserve(out.size() + events.size());
    for (auto& e : events) {
        out.push_back(fromNx(std::move(e)));
    }
}

void disconnect(nexoryta::ITransport& t, ConnectionId connection, DisconnectReason reason) {
    t.disconnect(toNx(connection), toNx(reason));
}

TransportStats stats(const nexoryta::ITransport& t, ConnectionId connection) {
    return fromNx(t.stats(toNx(connection)));
}

// ---- LegacyTransportBridge ----

nexoryta::NetworkStatus LegacyTransportBridge::listen(const nexoryta::TransportEndpoint& at, u32 maxConnections) {
    m_innerError.reset();
    if (auto r = m_inner.listen(fromNx(at), maxConnections); !r) {
        m_innerError = r.error();
        return nexoryta::makeNetworkError(nexoryta::NetworkErrorCode::ConnectionFailed, r.error().message, at.describe());
    }
    return {};
}

nexoryta::NetworkResult<nexoryta::ConnectionId> LegacyTransportBridge::connect(const nexoryta::TransportEndpoint& to) {
    m_innerError.reset();
    auto r = m_inner.connect(fromNx(to));
    if (!r) {
        m_innerError = r.error();
        return nexoryta::makeNetworkError(nexoryta::NetworkErrorCode::ConnectionFailed, r.error().message, to.describe());
    }
    return toNx(*r);
}

nexoryta::NetworkStatus LegacyTransportBridge::send(nexoryta::ConnectionId to, nexoryta::ChannelId channel,
                                                    std::span<const std::byte> data) {
    if (!m_layout.contains(channel)) {
        return nexoryta::makeNetworkError(nexoryta::NetworkErrorCode::InvalidArgument, "channel out of range");
    }
    m_inner.send(fromNx(to), static_cast<Channel>(channel), data);
    return {};
}

void LegacyTransportBridge::poll(std::vector<nexoryta::TransportEvent>& out) {
    std::vector<TransportEvent> events;
    m_inner.poll(events);
    out.reserve(out.size() + events.size());
    for (auto& e : events) {
        out.push_back(toNx(std::move(e)));
    }
}

nexoryta::TransportCapabilities LegacyTransportBridge::capabilities() const noexcept {
    nexoryta::TransportCapabilities c;
    c.reliable = true;
    c.unreliable = true;
    c.orderedDelivery = true;
    c.fragmentation = true;
    c.crossProcess = true;
    // 크기 상한은 안쪽 Genesyra 전송이 정한다 (흉내 층에서 따로 자르지 않는다 — 옛 SimulatedTransport 와 같다)
    c.maxMessageSize = std::numeric_limits<usize>::max();
    c.maxChannels = m_layout.size();
    return c;
}

} // namespace sbx::net::interop
