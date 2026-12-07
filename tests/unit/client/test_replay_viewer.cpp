// 리플레이 뷰어 (v0.8 M5-T1 · T2 — APP-C-02 조각 1, ADR-0262 — 게임 런타임 ReplayViewer, 게임 앱이 돌린다): InWorld 가 되면 재생 요청 ·
// 수락 = 재생 중 · 끝 = 한 번만 (수락 = 기록과 같다), 거절 = 실패, 전이 요청이 걸린 프레임은 쉰다, --replay-seek 은 끝 앞 → 그 call → 끝,
// 탐색 실패 = 실패. GameApp: quitAtEnd 면 끝에 끝내고 실패면 종료 코드 1, 호스트가 WorldOp 결과를 먼저 본다
#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "apps/client/DefaultInput.hpp"
#include "apps/client/GameApp.hpp"
#include "apps/client/ReplayViewer.hpp"
#include "platform/audio/NullAudioBackend.hpp"
#include "platform/common/HeadlessWindow.hpp"

using namespace sbx;
using namespace sbx::client;
using namespace sbx::platform;

namespace {

struct Op {
    WorldOp op;
    std::string name;
    u64 target;
};

class ReplaySession final : public IWorldSession {
public:
    std::vector<Op> ops;
    std::vector<WorldOpOutcome> pending;
    std::optional<WorldOpsInfo> opsInfo;

    void update(f64) override {}
    [[nodiscard]] bool ready() const override { return true; }
    [[nodiscard]] std::optional<std::string> failure() const override { return std::nullopt; }
    void extract(render::RenderWorld&) override {}
    [[nodiscard]] render::WorldRect bounds() const override { return {{-1.f, -1.f}, {1.f, 1.f}}; }
    void togglePause() override {}
    void stepOnce() override {}
    void changeSpeed(int) override {}
    [[nodiscard]] std::string status() const override { return "replay"; }
    [[nodiscard]] std::optional<WorldOpsInfo> worldOps() const override { return opsInfo; }
    std::vector<WorldOpOutcome> takeWorldOpOutcomes() override { return std::exchange(pending, {}); }
    void worldOp(WorldOp op, std::string name, u64 target) override { ops.push_back({op, std::move(name), target}); }
};

WorldOpOutcome outcome(WorldOp op, std::string name, bool accepted) {
    WorldOpOutcome o;
    o.op = op;
    o.name = std::move(name);
    o.accepted = accepted;
    return o;
}

struct OutcomeHost final : IGameAppHost {
    usize seen = 0;
    void worldOpOutcomes(std::span<const WorldOpOutcome> outcomes) override { seen += outcomes.size(); }
};

} // namespace

TEST_SUITE("client") {
    TEST_CASE("replay viewer: 재생 요청 · 시작 · 끝 한 번, 거절 = 실패, 전이 요청 중에는 쉰다, 뷰어가 아니면 아무것도 하지 않는다") {
        ReplaySession s;
        {
            ReplayViewer idle;
            const std::vector<WorldOpOutcome> o{outcome(WorldOp::Play, "rec", true)};
            CHECK_FALSE(idle.frame(s, true, false, o).has_value());
            CHECK(s.ops.empty());
        }
        ReplayViewer v(ReplayPlan{"rec", std::nullopt});
        CHECK_FALSE(v.frame(s, false, false, {}).has_value()); // 아직 InWorld 아님
        CHECK_FALSE(v.frame(s, true, true, {}).has_value());   // 전이 요청 중
        CHECK(s.ops.empty());
        CHECK_FALSE(v.frame(s, true, false, {}).has_value());
        REQUIRE(s.ops.size() == 1);
        CHECK(s.ops[0].op == WorldOp::Play);
        CHECK(s.ops[0].name == "rec");
        std::vector<WorldOpOutcome> o{outcome(WorldOp::Save, "rec", true), outcome(WorldOp::Play, "other", true),
                                      outcome(WorldOp::Play, "rec", true)};
        CHECK_FALSE(v.frame(s, true, false, o).has_value()); // 시작 (다른 op · 이름은 본체 아님)
        CHECK_FALSE(v.finished());
        o = {outcome(WorldOp::Play, "rec", true)};
        const auto ended = v.frame(s, true, false, o);
        REQUIRE(ended.has_value());
        CHECK(*ended);
        CHECK(v.finished());
        CHECK_FALSE(v.frame(s, true, false, o).has_value()); // 한 번만
        CHECK(s.ops.size() == 1);

        ReplayViewer rejected(ReplayPlan{"rec", std::nullopt});
        (void)rejected.frame(s, true, false, {});
        o = {outcome(WorldOp::Play, "rec", false)};
        const auto failed = rejected.frame(s, true, false, o);
        REQUIRE(failed.has_value());
        CHECK_FALSE(*failed);
    }

    TEST_CASE("replay viewer: --replay-seek — 끝 앞 → 그 call (call 수로 자른다) → 끝, 탐색 거절 = 실패") {
        ReplaySession s;
        ReplayViewer v(ReplayPlan{"rec", u64{30}});
        (void)v.frame(s, true, false, {});
        std::vector<WorldOpOutcome> o{outcome(WorldOp::Play, "rec", true)};
        (void)v.frame(s, true, false, o); // 시작 — 아직 call 수 모름
        CHECK(s.ops.size() == 1);
        WorldOpsInfo info;
        info.mode = 2;
        info.replayCalls = 20;
        s.opsInfo = info;
        (void)v.frame(s, true, false, {});
        REQUIRE(s.ops.size() == 2);
        CHECK(s.ops[1].op == WorldOp::Seek);
        CHECK(s.ops[1].target == 19);
        o = {outcome(WorldOp::Seek, "rec", true)};
        (void)v.frame(s, true, false, o);
        REQUIRE(s.ops.size() == 3);
        CHECK(s.ops[2].target == 20); // 30 → call 수 20 으로
        (void)v.frame(s, true, false, o);
        REQUIRE(s.ops.size() == 4);
        CHECK(s.ops[3].target == 20); // 끝
        o = {outcome(WorldOp::Play, "rec", true)};
        CHECK(v.frame(s, true, false, o) == std::optional<bool>(true));

        ReplaySession s2;
        s2.opsInfo = info;
        ReplayViewer bad(ReplayPlan{"rec", u64{3}});
        (void)bad.frame(s2, true, false, {});
        o = {outcome(WorldOp::Play, "rec", true)};
        (void)bad.frame(s2, true, false, o);
        (void)bad.frame(s2, true, false, {}); // 끝 앞으로
        o = {outcome(WorldOp::Seek, "rec", false)};
        CHECK(bad.frame(s2, true, false, o) == std::optional<bool>(false));
    }

    TEST_CASE("game app: --replay — 끝에 끝내기, 실패면 종료 코드 1, 호스트가 WorldOp 결과를 먼저 본다") {
        for (const bool accept : {true, false}) {
            CAPTURE(accept);
            ReplaySession s;
            HeadlessWindow window;
            NullAudioBackend audio;
            audio.init({});
            auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
            REQUIRE(map.has_value());
            GameConfig c;
            c.world = &s;
            c.fixedDt = 1.0 / 30.0;
            c.replayName = "rec";
            c.replayQuitAtEnd = true;
            GameApp app(window, std::move(*map), audio, c);
            OutcomeHost host;
            for (int i = 0; i < 6 && s.ops.empty(); ++i) {
                REQUIRE(app.frame(host));
            }
            REQUIRE(app.state() == AppState::InWorld);
            REQUIRE(s.ops.size() == 1);
            s.pending = {outcome(WorldOp::Play, "rec", true)};
            REQUIRE(app.frame(host)); // 시작
            s.pending = {outcome(WorldOp::Play, "rec", accept)};
            CHECK_FALSE(app.frame(host)); // 끝 → Shutdown
            CHECK(app.exitCode() == (accept ? 0 : 1));
            CHECK(host.seen == 2);
        }
    }
}
