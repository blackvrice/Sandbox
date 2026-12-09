#pragma once
// 다른 Transport 를 감싸 나쁜 네트워크를 흉내 낸다 (시험 · Studio 의 지연 · 손실 모의 — v0.8 ST-06-9 의 --net-sim,
// ADR-0115). docs/08-NETWORK.md 2 · 12장, docs/13-TESTING.md L3′.
//
// 보내는 쪽에서만 흉내 낸다 — 양방향을 보려면 양쪽 Transport 를 각각 감싼다.
//   지연      latencyMs ± jitterMs (균등). 대역폭 제한이 있으면 직렬화 시간이 더해진다
//   손실      Snapshot(비신뢰) 채널만 lossRate 로 버린다. 신뢰 채널은 잃지 않고 재전송 시간(지연 × 2)만큼 늦어진다
//   순서      신뢰 채널은 연결 · 채널별 순서를 지킨다. Snapshot 은 지터로 순서가 바뀔 수 있고, 먼저 간 것보다 옛
//             패킷은 버린다 (ENet 의 unreliable sequenced 와 같은 규칙)
//   끊기      disconnect 는 그 연결에 쌓인 패킷이 다 나간 뒤에 안쪽 Transport 로 간다
// 시간은 now() 함수가 준다 (기본 steady_clock). 테스트는 손으로 움직이는 시계를 넘겨 결정적으로 돌린다.
// 난수는 seed 로 정해진다 (splitmix64 — 툴체인과 무관).
// 흉내 엔진은 Nexoryta 의 SimulatedTransport (바이너리 패키지 — ADR-0293, 같은 난수 흐름 · 같은 도착 시각 — Nexoryta 의
// 오라클 시험). --net-sim 해석 · 설명 글 · wrapSimulated 는 Genesyra 의 것.

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "network/transport/Transport.hpp"

namespace sbx::net {

struct SimulatedLinkDesc {
    f64 latencyMs = 0;
    f64 jitterMs = 0;
    f64 lossRate = 0;             // 0 ~ 1, Snapshot 채널만
    f64 bandwidthBytesPerSec = 0; // 0 = 제한 없음
    u64 seed = 1;
};

struct SimulatedStats {
    u64 delayed = 0;
    u64 dropped = 0;       // 손실로 버림
    u64 droppedStale = 0;  // 순서가 바뀌어 옛것이라 버림 (Snapshot)
    u64 retransmitted = 0; // 신뢰 채널 손실 → 늦게 보냄
};

class SimulatedTransport final : public INetworkTransport {
public:
    using Clock = std::function<f64()>; // 밀리초

    SimulatedTransport(INetworkTransport& inner, SimulatedLinkDesc desc, Clock now = {});
    ~SimulatedTransport() override;

    [[nodiscard]] Expected<void> listen(const Endpoint& at, u32 maxConnections) override;
    [[nodiscard]] u16 boundPort() const noexcept override;
    [[nodiscard]] Expected<ConnectionId> connect(const Endpoint& to) override;
    void send(ConnectionId to, Channel channel, std::span<const std::byte> data) override;
    void flush() override;
    void poll(std::vector<TransportEvent>& out) override;
    void wait(u32 maxMs) override;
    void disconnect(ConnectionId connection, DisconnectReason reason) override;
    // 끝내기 전: 늦춘 패킷 (끊기 알림 포함) 이 나갈 때까지 maxMs 안에서 기다린 뒤 안쪽의 drain (v0.8 ST-06-9 — 전에는
    // 한 번만 pump 해서 지연이 있으면 끊기가 나가지 않아 상대는 "응답 없음" 으로 봤다). 기한은 벽시계 — 손으로 움직이는
    // 시계의 시험에서도 끝난다
    void drain(u32 maxMs) override;
    [[nodiscard]] TransportStats stats(ConnectionId connection) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "Simulated"; }

    void setDesc(const SimulatedLinkDesc& desc);
    [[nodiscard]] const SimulatedStats& simulatedStats() const noexcept;
    [[nodiscard]] usize inFlight() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

[[nodiscard]] Expected<SimulatedLinkDesc> parseSimulatedLink(std::string_view spec);
// 사람이 읽는 한 줄 ("지연 80±10 ms · 손실 5%") — 로그 · Studio "테스트" 창
[[nodiscard]] std::string describeSimulatedLink(const SimulatedLinkDesc& desc);
// 안쪽 Transport 를 갖는 SimulatedTransport (앱이 진짜 전송 — ENet — 을 감쌀 때. SimulatedTransport 자체는 안쪽을
// 빌린다)
[[nodiscard]] std::unique_ptr<INetworkTransport> wrapSimulated(std::unique_ptr<INetworkTransport> inner,
                                                               SimulatedLinkDesc desc);

} // namespace sbx::net
