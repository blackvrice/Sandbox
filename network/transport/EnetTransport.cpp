#include "network/transport/EnetTransport.hpp"

#include <nexoryta/enet/EnetTransport.hpp>

#include <format>
#include <string_view>

#include "network/transport/NexorytaInterop.hpp"

namespace sbx::net {

struct EnetTransport::Impl {
    std::unique_ptr<nexoryta::EnetTransport> transport;
};

Expected<std::unique_ptr<EnetTransport>> EnetTransport::create() {
    // 기본 옵션 = 옛 Genesyra 구현 (3 채널 · 32/5000/15000 · peer 8 · 체크섬 끔 · SIO_UDP_CONNRESET 끔)
    auto t = nexoryta::EnetTransport::create();
    if (!t) {
        return std::unexpected(interop::toSbx(t.error(), "ENet 을 초기화하지 못했습니다"));
    }
    auto impl = std::make_unique<Impl>();
    impl->transport = std::move(*t);
    return std::unique_ptr<EnetTransport>(new EnetTransport(std::move(impl)));
}

EnetTransport::EnetTransport(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {}
EnetTransport::~EnetTransport() = default;

Expected<void> EnetTransport::listen(const Endpoint& at, u32 maxConnections) {
    if (auto r = m_impl->transport->listen(interop::toNx(at), maxConnections); !r) {
        // 옛 구현과 같은 글 — tests/net/net_smoke.cmake 가 이 글을 보고 다른 포트로 다시 한다
        const std::string_view what = r.error().code == nexoryta::NetworkErrorCode::AddressInUse
                                          ? "UDP 포트를 열지 못했습니다 (이미 쓰는 중?)"
                                          : "UDP 포트를 열지 못했습니다";
        Error err = interop::toSbx(r.error(), std::format("{} [{}]", what, at.describe()));
        err.code = ErrorCode::IoError; // 옛 구현의 코드 그대로
        return std::unexpected(std::move(err));
    }
    return {};
}
u16 EnetTransport::boundPort() const noexcept {
    return m_impl->transport->boundPort();
}
Expected<ConnectionId> EnetTransport::connect(const Endpoint& to) {
    return interop::connect(*m_impl->transport, to);
}
void EnetTransport::send(ConnectionId to, Channel channel, std::span<const std::byte> data) {
    interop::send(*m_impl->transport, to, channel, data);
}
void EnetTransport::flush() {
    m_impl->transport->flush();
}
void EnetTransport::poll(std::vector<TransportEvent>& out) {
    interop::poll(*m_impl->transport, out);
}
void EnetTransport::wait(u32 maxMs) {
    m_impl->transport->wait(maxMs);
}
void EnetTransport::disconnect(ConnectionId connection, DisconnectReason reason) {
    interop::disconnect(*m_impl->transport, connection, reason);
}
void EnetTransport::drain(u32 maxMs) {
    m_impl->transport->drain(maxMs);
}
TransportStats EnetTransport::stats(ConnectionId connection) const {
    return interop::stats(*m_impl->transport, connection);
}

} // namespace sbx::net
