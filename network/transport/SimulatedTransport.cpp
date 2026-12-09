#include "network/transport/SimulatedTransport.hpp"

#include <cstdlib>
#include <format>

#include <nexoryta/simulation/SimulatedTransport.hpp>

#include "network/transport/NexorytaInterop.hpp"

namespace sbx::net {

namespace {

nexoryta::SimulatedLinkDesc toNx(const SimulatedLinkDesc& d) {
    nexoryta::SimulatedLinkDesc n;
    n.latencyMs = d.latencyMs;
    n.jitterMs = d.jitterMs;
    n.lossRate = d.lossRate;
    n.bandwidthBytesPerSec = d.bandwidthBytesPerSec;
    n.seed = d.seed;
    return n; // Nexoryta 확장 (중복 · 순서 바꿈 · 몰린 손실) 은 0 — 옛 흉내와 같은 난수 흐름
}

} // namespace

// 선언 순서 = 소멸 순서의 반대: 흉내 층이 먼저 없어지고 다리 (안쪽을 가리킨다) 가 나중에
struct SimulatedTransport::Impl {
    Impl(INetworkTransport& inner, const SimulatedLinkDesc& desc, Clock now)
        : bridge(inner), sim(bridge, toNx(desc), std::move(now)) {}
    interop::LegacyTransportBridge bridge;
    nexoryta::SimulatedTransport sim;
    SimulatedStats stats; // simulatedStats() 가 돌려주는 사본
};

SimulatedTransport::SimulatedTransport(INetworkTransport& inner, SimulatedLinkDesc desc, Clock now)
    : m_impl(std::make_unique<Impl>(inner, desc, std::move(now))) {}
SimulatedTransport::~SimulatedTransport() = default;

Expected<void> SimulatedTransport::listen(const Endpoint& at, u32 maxConnections) {
    auto r = interop::listen(m_impl->sim, at, maxConnections);
    if (auto inner = m_impl->bridge.takeInnerError()) {
        return std::unexpected(std::move(*inner)); // 안쪽 전송의 오류 그대로 (net_smoke 가 그 글을 본다)
    }
    return r;
}
u16 SimulatedTransport::boundPort() const noexcept {
    return m_impl->sim.boundPort();
}
Expected<ConnectionId> SimulatedTransport::connect(const Endpoint& to) {
    auto r = interop::connect(m_impl->sim, to);
    if (auto inner = m_impl->bridge.takeInnerError()) {
        return std::unexpected(std::move(*inner));
    }
    return r;
}
void SimulatedTransport::send(ConnectionId to, Channel channel, std::span<const std::byte> data) {
    interop::send(m_impl->sim, to, channel, data);
}
void SimulatedTransport::flush() {
    m_impl->sim.flush();
}
void SimulatedTransport::poll(std::vector<TransportEvent>& out) {
    interop::poll(m_impl->sim, out);
}
void SimulatedTransport::wait(u32 maxMs) {
    m_impl->sim.wait(maxMs);
}
void SimulatedTransport::disconnect(ConnectionId connection, DisconnectReason reason) {
    interop::disconnect(m_impl->sim, connection, reason);
}
void SimulatedTransport::drain(u32 maxMs) {
    m_impl->sim.drain(maxMs);
}
TransportStats SimulatedTransport::stats(ConnectionId connection) const {
    return interop::stats(m_impl->sim, connection); // 안쪽 RTT + 흉내 지연 (Nexoryta 도 한 번만 더한다)
}
void SimulatedTransport::setDesc(const SimulatedLinkDesc& desc) {
    m_impl->sim.setDesc(toNx(desc));
}
const SimulatedStats& SimulatedTransport::simulatedStats() const noexcept {
    const auto& n = m_impl->sim.simulatedStats();
    m_impl->stats = SimulatedStats{n.delayed, n.dropped, n.droppedStale, n.retransmitted};
    return m_impl->stats;
}
usize SimulatedTransport::inFlight() const noexcept {
    return m_impl->sim.inFlight();
}

// ---- --net-sim (v0.8 ST-06-9) ----

Expected<SimulatedLinkDesc> parseSimulatedLink(std::string_view spec) {
    if (spec.empty()) {
        return makeError(ErrorCode::InvalidArgument, "--net-sim 이 비었다 (예: latency=80,jitter=10,loss=0.05)");
    }
    SimulatedLinkDesc d;
    usize begin = 0;
    while (begin <= spec.size()) {
        usize end = spec.find(',', begin);
        if (end == std::string_view::npos) {
            end = spec.size();
        }
        const std::string_view item = spec.substr(begin, end - begin);
        const usize eq = item.find('=');
        const std::string_view key = item.substr(0, eq);
        const std::string_view text = eq == std::string_view::npos ? std::string_view() : item.substr(eq + 1);
        // strtod — 부동소수 from_chars 가 없는 표준 라이브러리 (macOS libc++ — 삭제된 함수) 가 있다 (ClientOptions 와 같은 길)
        const std::string number(text);
        char* end2 = nullptr;
        const f64 v = number.empty() ? 0.0 : std::strtod(number.c_str(), &end2);
        if (number.empty() || end2 != number.c_str() + number.size()) {
            return makeError(ErrorCode::InvalidArgument,
                             std::format("--net-sim '{}' — <키>=<수> (latency · jitter · loss · kbps)", item));
        }
        const auto range = [&](f64 lo, f64 hi) -> Expected<void> {
            if (!(v >= lo && v <= hi)) {
                return makeError(ErrorCode::InvalidArgument, std::format("--net-sim {} 은 {} ~ {}", key, lo, hi));
            }
            return {};
        };
        Expected<void> ok;
        if (key == "latency") {
            ok = range(0, 2000);
            d.latencyMs = v;
        } else if (key == "jitter") {
            ok = range(0, 2000);
            d.jitterMs = v;
        } else if (key == "loss") {
            ok = range(0, 0.5);
            d.lossRate = v;
        } else if (key == "kbps") {
            ok = range(0, 1000000);
            d.bandwidthBytesPerSec = v * 1000.0 / 8.0;
        } else {
            return makeError(ErrorCode::InvalidArgument,
                             std::format("--net-sim 의 모르는 키 '{}' (latency · jitter · loss · kbps)", key));
        }
        if (!ok) {
            return std::unexpected(ok.error());
        }
        begin = end + 1;
    }
    return d;
}

std::string describeSimulatedLink(const SimulatedLinkDesc& d) {
    std::string s = std::format("지연 {:.0f}±{:.0f} ms · 손실 {:.1f}%", d.latencyMs, d.jitterMs, d.lossRate * 100.0);
    if (d.bandwidthBytesPerSec > 0) {
        s += std::format(" · {:.0f} kbps", d.bandwidthBytesPerSec * 8.0 / 1000.0);
    }
    return s;
}

namespace {

// 안쪽을 갖고 SimulatedTransport 에 넘긴다 — 선언 순서가 소멸 순서를 정한다 (흉내 층이 먼저 없어진다)
class OwnedSimulatedTransport final : public INetworkTransport {
public:
    OwnedSimulatedTransport(std::unique_ptr<INetworkTransport> inner, SimulatedLinkDesc desc)
        : m_inner(std::move(inner)), m_sim(*m_inner, desc) {}
    [[nodiscard]] Expected<void> listen(const Endpoint& at, u32 maxConnections) override {
        return m_sim.listen(at, maxConnections);
    }
    [[nodiscard]] u16 boundPort() const noexcept override { return m_sim.boundPort(); }
    [[nodiscard]] Expected<ConnectionId> connect(const Endpoint& to) override { return m_sim.connect(to); }
    void send(ConnectionId to, Channel channel, std::span<const std::byte> data) override {
        m_sim.send(to, channel, data);
    }
    void flush() override { m_sim.flush(); }
    void poll(std::vector<TransportEvent>& out) override { m_sim.poll(out); }
    void wait(u32 maxMs) override { m_sim.wait(maxMs); }
    void disconnect(ConnectionId connection, DisconnectReason reason) override { m_sim.disconnect(connection, reason); }
    void drain(u32 maxMs) override { m_sim.drain(maxMs); }
    [[nodiscard]] TransportStats stats(ConnectionId connection) const override { return m_sim.stats(connection); }
    [[nodiscard]] std::string_view name() const noexcept override { return m_inner->name(); }

private:
    std::unique_ptr<INetworkTransport> m_inner;
    SimulatedTransport m_sim;
};

} // namespace

std::unique_ptr<INetworkTransport> wrapSimulated(std::unique_ptr<INetworkTransport> inner, SimulatedLinkDesc desc) {
    return std::make_unique<OwnedSimulatedTransport>(std::move(inner), desc);
}

} // namespace sbx::net
