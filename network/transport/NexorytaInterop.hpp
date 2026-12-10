#pragma once
// Genesyra 전송 API (sbx::net) ↔ Nexoryta 네트워크 SDK (nexoryta::) 변환 — ADR-0293.
// network/transport 의 .cpp 만 include 한다 (tools/check_includes.py — <nexoryta/…> 는 network/transport 에서만).
// 이 헤더를 쓰는 쪽 밖의 코드는 Nexoryta 를 모른다: 공개 헤더 (Transport · Loopback · Simulated · EnetTransport.hpp) 는
// Genesyra 이름 그대로이고 구현은 pimpl 안에 Nexoryta 객체를 둔다.
//
// 와이어 값은 같다 — DisconnectReason 0 ~ 8, 채널 0 · 1 · 2 (Control · Snapshot · Bulk) = Nexoryta 의
// legacyThreeChannel(). 아래 static_assert 가 지킨다.

#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include <nexoryta/transport/Transport.hpp>

#include "network/transport/Transport.hpp"

namespace sbx::net::interop {

static_assert(static_cast<u8>(nexoryta::DisconnectReason::None) == static_cast<u8>(DisconnectReason::None));
static_assert(static_cast<u8>(nexoryta::DisconnectReason::ClientQuit) == static_cast<u8>(DisconnectReason::ClientQuit));
static_assert(static_cast<u8>(nexoryta::DisconnectReason::ServerShutdown) ==
              static_cast<u8>(DisconnectReason::ServerShutdown));
static_assert(static_cast<u8>(nexoryta::DisconnectReason::Timeout) == static_cast<u8>(DisconnectReason::Timeout));
static_assert(static_cast<u8>(nexoryta::DisconnectReason::Rejected) == static_cast<u8>(DisconnectReason::Rejected));
static_assert(static_cast<u8>(nexoryta::DisconnectReason::ProtocolError) ==
              static_cast<u8>(DisconnectReason::ProtocolError));
static_assert(static_cast<u8>(nexoryta::DisconnectReason::ServerFull) == static_cast<u8>(DisconnectReason::ServerFull));
static_assert(static_cast<u8>(nexoryta::DisconnectReason::Kicked) == static_cast<u8>(DisconnectReason::Kicked));
static_assert(static_cast<u8>(nexoryta::DisconnectReason::ConnectFailed) ==
              static_cast<u8>(DisconnectReason::ConnectFailed));
static_assert(nexoryta::kLastDisconnectReason == nexoryta::DisconnectReason::ConnectFailed);
static_assert(nexoryta::legacy::kControlChannel == static_cast<nexoryta::ChannelId>(Channel::Control));
static_assert(nexoryta::legacy::kSnapshotChannel == static_cast<nexoryta::ChannelId>(Channel::Snapshot));
static_assert(nexoryta::legacy::kBulkChannel == static_cast<nexoryta::ChannelId>(Channel::Bulk));

[[nodiscard]] inline nexoryta::DisconnectReason toNx(DisconnectReason r) noexcept {
    return static_cast<nexoryta::DisconnectReason>(static_cast<u8>(r));
}
[[nodiscard]] inline DisconnectReason fromNx(nexoryta::DisconnectReason r) noexcept {
    return static_cast<DisconnectReason>(static_cast<u8>(r));
}
[[nodiscard]] inline nexoryta::ConnectionId toNx(ConnectionId id) noexcept {
    return nexoryta::ConnectionId{id};
}
[[nodiscard]] inline ConnectionId fromNx(nexoryta::ConnectionId id) noexcept {
    return id.value;
}
[[nodiscard]] inline nexoryta::TransportEndpoint toNx(const Endpoint& e) {
    return nexoryta::TransportEndpoint{e.host, e.port};
}
[[nodiscard]] inline Endpoint fromNx(const nexoryta::TransportEndpoint& e) {
    return Endpoint{e.host, e.port};
}

// Nexoryta 오류 → Genesyra Error. 코드는 Axiontela 의 것으로 옮기되 Genesyra 가 받는 범위 (kLastErrorCode 까지) 밖이면
// IoError — 와이어 · 세이브의 범위 검사가 받지 않는 값을 만들지 않는다 (ADR-0292 3). what = 무엇을 하다가 (한국어)
[[nodiscard]] Error toSbx(const nexoryta::NetworkError& e, std::string_view what);

[[nodiscard]] TransportStats fromNx(const nexoryta::NetworkStatistics& s) noexcept;
[[nodiscard]] nexoryta::NetworkStatistics toNx(const TransportStats& s) noexcept;
[[nodiscard]] TransportEvent fromNx(nexoryta::TransportEvent&& e);
[[nodiscard]] nexoryta::TransportEvent toNx(TransportEvent&& e);

// ---- INetworkTransport 메서드의 공통 구현 — 안쪽 Nexoryta 전송으로 전달 ----
[[nodiscard]] Expected<void> listen(nexoryta::ITransport& t, const Endpoint& at, u32 maxConnections);
[[nodiscard]] Expected<ConnectionId> connect(nexoryta::ITransport& t, const Endpoint& to);
// 실패 (끊긴 연결 · 범위 밖 채널) 는 버린다 — Genesyra 계약 ("조용히 버린다. 끊김은 poll 의 Disconnected 로")
void send(nexoryta::ITransport& t, ConnectionId to, Channel channel, std::span<const std::byte> data);
void poll(nexoryta::ITransport& t, std::vector<TransportEvent>& out);
void disconnect(nexoryta::ITransport& t, ConnectionId connection, DisconnectReason reason);
[[nodiscard]] TransportStats stats(const nexoryta::ITransport& t, ConnectionId connection);

// 거꾸로: Genesyra INetworkTransport 를 nexoryta::ITransport 로 보이게 한다. SimulatedTransport 가 아무 Genesyra 전송
// (Loopback · ENet · 다른 Simulated) 이나 안쪽으로 받게 — 안쪽의 의미 (채널 · 순서 · 크기 상한) 는 그대로 안쪽이 정한다.
class LegacyTransportBridge final : public nexoryta::ITransport {
public:
    explicit LegacyTransportBridge(INetworkTransport& inner) noexcept : m_inner(inner) {}

    [[nodiscard]] nexoryta::NetworkStatus listen(const nexoryta::TransportEndpoint& at, u32 maxConnections) override;
    [[nodiscard]] u16 boundPort() const noexcept override { return m_inner.boundPort(); }
    [[nodiscard]] nexoryta::NetworkResult<nexoryta::ConnectionId> connect(const nexoryta::TransportEndpoint& to) override;
    [[nodiscard]] nexoryta::NetworkStatus send(nexoryta::ConnectionId to, nexoryta::ChannelId channel,
                                               std::span<const std::byte> data) override;
    void flush() override { m_inner.flush(); }
    void poll(std::vector<nexoryta::TransportEvent>& out) override;
    void wait(u32 maxMs) override { m_inner.wait(maxMs); }
    void disconnect(nexoryta::ConnectionId connection, nexoryta::DisconnectReason reason) override {
        m_inner.disconnect(fromNx(connection), fromNx(reason));
    }
    void drain(u32 maxMs) override { m_inner.drain(maxMs); }
    [[nodiscard]] nexoryta::NetworkStatistics stats(nexoryta::ConnectionId connection) const override {
        return toNx(m_inner.stats(fromNx(connection)));
    }
    [[nodiscard]] std::optional<nexoryta::TransportEndpoint> remoteEndpoint(nexoryta::ConnectionId) const override {
        return std::nullopt; // Genesyra 전송은 상대 주소를 내놓지 않는다
    }
    [[nodiscard]] std::string_view name() const noexcept override { return m_inner.name(); }
    [[nodiscard]] nexoryta::TransportCapabilities capabilities() const noexcept override;
    [[nodiscard]] const nexoryta::ChannelLayout& channelLayout() const noexcept override { return m_layout; }

    // 안쪽 listen · connect 가 마지막으로 낸 Genesyra 오류 — 감싼 쪽이 그대로 돌려준다 (코드 · 글이 바뀌지 않게)
    [[nodiscard]] std::optional<Error> takeInnerError() noexcept { return std::exchange(m_innerError, std::nullopt); }

private:
    INetworkTransport& m_inner;
    nexoryta::ChannelLayout m_layout = nexoryta::ChannelLayout::legacyThreeChannel();
    std::optional<Error> m_innerError;
};

} // namespace sbx::net::interop
