// 월드 진행 · 세션 흐름 (APP-B-02 조각 5, ADR-0257 — Application 없이): stepWorld (관심 영역 = 카메라 · update(dt) · 스크립트 소리
// 세기 · RenderWorld 를 비우고 다시 채움), advanceSession (MainMenu → Connecting → 준비되면 InWorld · 실패면 Shutdown 과 그 글자 ·
// 이미 요청이 있으면 그대로)
#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "apps/client/WorldStep.hpp"

using namespace sbx;
using namespace sbx::client;

namespace {

class StepSession final : public IWorldSession {
public:
    bool isReady = false;
    std::optional<std::string> fail;
    std::vector<f64> updates;
    std::vector<render::WorldRect> views;
    std::vector<std::string> sounds;
    int extracts = 0;

    void update(f64 dt) override { updates.push_back(dt); }
    [[nodiscard]] bool ready() const override { return isReady; }
    [[nodiscard]] std::optional<std::string> failure() const override { return fail; }
    void extract(render::RenderWorld& out) override {
        ++extracts;
        out.sprites.push_back({}); // 이번 프레임의 그릴 거리 하나
    }
    [[nodiscard]] render::WorldRect bounds() const override { return {{-8.f, -8.f}, {8.f, 8.f}}; }
    void setView(render::WorldRect visible) override { views.push_back(visible); }
    void togglePause() override {}
    void stepOnce() override {}
    void changeSpeed(int) override {}
    [[nodiscard]] std::string status() const override { return "step"; }
    [[nodiscard]] std::vector<std::string> takeScriptSounds() override { return std::exchange(sounds, {}); }
};

} // namespace

TEST_SUITE("client") {
    TEST_CASE("world step: stepWorld — view = camera, update(dt), script sounds counted, RenderWorld refilled") {
        StepSession world;
        render::RenderWorld rw;
        render::Camera2D cam;
        cam.viewportWidth = 800;
        cam.viewportHeight = 600;
        cam.center = {3.f, 4.f};
        rw.sprites.push_back({});
        rw.sprites.push_back({}); // 지난 프레임의 것 — 비워야 한다
        world.sounds = {"hit", "coin"};

        const WorldStepResult r = stepWorld(world, rw, cam, 1.0 / 60.0);
        REQUIRE(world.updates.size() == 1);
        CHECK(world.updates[0] == doctest::Approx(1.0 / 60.0));
        REQUIRE(world.views.size() == 1);
        const render::WorldRect expect = cam.visibleRect();
        CHECK(world.views[0].min.x == doctest::Approx(expect.min.x));
        CHECK(world.views[0].max.y == doctest::Approx(expect.max.y));
        CHECK(r.scriptSounds == 2);
        CHECK(world.sounds.empty());
        CHECK(world.extracts == 1);
        CHECK(rw.sprites.size() == 1);
        CHECK(r.worldS >= 0.0);
        CHECK(r.extractS >= 0.0);

        const WorldStepResult quiet = stepWorld(world, rw, cam, 0.5);
        CHECK(quiet.scriptSounds == 0);
        CHECK(world.updates.back() == doctest::Approx(0.5));
        CHECK(rw.sprites.size() == 1);
    }

    TEST_CASE("world step: advanceSession — MainMenu → Connecting → (ready) InWorld, failure → Shutdown") {
        StepSession world;
        AppStateMachine states;
        REQUIRE(states.request(AppState::MainMenu));
        (void)states.applyPending();

        CHECK_FALSE(advanceSession(states, world));
        REQUIRE(states.pending());
        CHECK(states.applyPending() == std::optional<AppState>(AppState::Connecting));
        // 준비 전에는 그대로
        CHECK_FALSE(advanceSession(states, world));
        CHECK_FALSE(states.pending());
        world.isReady = true;
        CHECK_FALSE(advanceSession(states, world));
        CHECK(states.applyPending() == std::optional<AppState>(AppState::InWorld));
        CHECK_FALSE(advanceSession(states, world));
        CHECK_FALSE(states.pending());
        // 월드가 끊겼다 — Shutdown 과 그 글자
        world.fail = "서버와 끊겼다";
        const auto failed = advanceSession(states, world);
        REQUIRE(failed);
        CHECK(*failed == "서버와 끊겼다");
        CHECK(states.applyPending() == std::optional<AppState>(AppState::Shutdown));
    }

    TEST_CASE("world step: advanceSession leaves an existing request alone, connect failure ends the app") {
        StepSession world;
        AppStateMachine states;
        REQUIRE(states.request(AppState::MainMenu));
        (void)states.applyPending();
        REQUIRE(states.request(AppState::Shutdown)); // 앱이 먼저 끝내기를 요청했다
        world.fail = "x";
        CHECK_FALSE(advanceSession(states, world));
        CHECK(states.applyPending() == std::optional<AppState>(AppState::Shutdown));

        AppStateMachine connecting;
        REQUIRE(connecting.request(AppState::MainMenu));
        (void)connecting.applyPending();
        REQUIRE(connecting.request(AppState::Connecting));
        (void)connecting.applyPending();
        world.fail = "접속 실패";
        world.isReady = true; // 실패가 준비보다 먼저
        const auto failed = advanceSession(connecting, world);
        REQUIRE(failed);
        CHECK(connecting.applyPending() == std::optional<AppState>(AppState::Shutdown));
    }
}
