// 게임 앱 (APP-B-02 조각 7, ADR-0259 — Studio 없이): GameApp 만으로 MainMenu → Connecting → InWorld, 월드 진행 · 렌더 · 구간 시간,
// 제목 = 진단 줄, 창 닫기 · 종료 키 · maxFrames · quitWhen 으로 끝, 세션 실패 = 종료 코드 1, 호스트 훅의 차례 · 제목 · 에디터 오버레이
#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "apps/client/DefaultInput.hpp"
#include "apps/client/GameApp.hpp"
#include "platform/audio/NullAudioBackend.hpp"
#include "platform/common/HeadlessWindow.hpp"

using namespace sbx;
using namespace sbx::client;
using namespace sbx::platform;

namespace {

ActionMap defaults() {
    auto m = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
    REQUIRE(m.has_value());
    return std::move(*m);
}

class AppSession final : public IWorldSession {
public:
    bool isReady = false;
    std::optional<std::string> fail;
    int updates = 0, extracts = 0;

    void update(f64) override { ++updates; }
    [[nodiscard]] bool ready() const override { return isReady; }
    [[nodiscard]] std::optional<std::string> failure() const override { return fail; }
    void extract(render::RenderWorld&) override { ++extracts; }
    [[nodiscard]] render::WorldRect bounds() const override { return {{-8.f, -8.f}, {8.f, 8.f}}; }
    void togglePause() override {}
    void stepOnce() override {}
    void changeSpeed(int) override {}
    [[nodiscard]] std::string status() const override { return "app-session"; }
};

struct CountingRenderer final : IFrameRenderer {
    int renders = 0, withWorld = 0;
    void resize(u32, u32) override {}
    void render(f64, const render::RenderWorld* world, const appshell::GpuLayerFrame*) override {
        ++renders;
        withWorld += world != nullptr ? 1 : 0;
    }
    [[nodiscard]] std::string status() const override { return "count"; }
};

struct Rig {
    HeadlessWindow window;
    NullAudioBackend audio;
    GameConfig cfg;
    std::optional<GameApp> app;
    explicit Rig(GameConfig c) : cfg(std::move(c)) {
        audio.init({});
        cfg.titleEveryFrames = 1;
        app.emplace(window, defaults(), audio, cfg);
    }
};

// 호스트 훅의 차례 · 값
struct RecordingHost final : IGameAppHost {
    std::vector<std::string> calls;
    bool edit = false;
    std::optional<std::string> fixedTitle;
    void afterKeys() override { calls.emplace_back("keys"); }
    void afterWorldInput() override { calls.emplace_back("input"); }
    bool editsWorld() override { return edit; }
    void drawWorldOverlay(render::RenderWorld&) override { calls.emplace_back("overlay"); }
    void afterRender() override { calls.emplace_back("render"); }
    void stateApplied(AppState next) override { calls.emplace_back(std::string("state ") + std::string(appStateName(next))); }
    std::optional<std::string> title() override { return fixedTitle; }
    [[nodiscard]] std::string worldStatus() const override { return "host-status"; }
};

} // namespace

TEST_SUITE("client") {
    TEST_CASE("game app: no Studio — MainMenu → Connecting → InWorld, steps · renders the world, title = status line") {
        AppSession world;
        CountingRenderer renderer;
        GameConfig c;
        c.world = &world;
        c.renderer = &renderer;
        c.fixedDt = 1.0 / 30.0;
        Rig r(c);
        GameApp& app = *r.app;
        CHECK(app.state() == AppState::Boot);
        REQUIRE(app.frame()); // Boot → MainMenu
        CHECK(app.state() == AppState::MainMenu);
        REQUIRE(app.frame());
        CHECK(app.state() == AppState::Connecting);
        REQUIRE(app.frame());
        CHECK(app.state() == AppState::Connecting); // 아직 준비 안 됨 — 접속 진행만
        CHECK(world.updates >= 1);
        CHECK(world.extracts == 0);
        world.isReady = true;
        REQUIRE(app.frame());
        CHECK(app.state() == AppState::InWorld);
        REQUIRE(app.frame());
        CHECK(world.extracts == 1);
        CHECK(renderer.withWorld == 1);
        CHECK(renderer.renders == 5);
        CHECK(app.world().camera().viewportWidth > 1u);
        CHECK(app.world().stats().total().frames == 1);
        CHECK(r.window.title().find("app-session") != std::string::npos);
        CHECK(r.window.title().find("| count") != std::string::npos);

        world.fail = "끊김";
        REQUIRE_FALSE(app.frame()); // 실패 → Shutdown
        CHECK(app.exitCode() == 1);
        CHECK_FALSE(app.frame());
    }

    TEST_CASE("game app: ends on close · quit key · maxFrames · quitWhen") {
        {
            Rig r(GameConfig{});
            REQUIRE(r.app->frame());
            r.window.inject(CloseRequested{});
            CHECK_FALSE(r.app->frame());
            CHECK(r.app->exitCode() == 0);
        }
        {
            Rig r(GameConfig{});
            REQUIRE(r.app->frame());
            r.window.inject(KeyDown{Key::LeftCtrl, 0, {}, false}); // app.quit = Ctrl+Q
            r.window.inject(KeyDown{Key::Q, 0, Modifiers{Modifiers::kCtrl}, false});
            r.window.inject(KeyUp{Key::Q, 0, Modifiers{Modifiers::kCtrl}});
            CHECK_FALSE(r.app->frame());
        }
        {
            GameConfig c;
            c.maxFrames = 3;
            Rig r(c);
            CHECK(r.app->run(nullptr) == 0);
            CHECK(r.app->frameCount() == 3);
        }
        {
            int asked = 0;
            GameConfig c;
            c.quitWhen = [&asked] { return ++asked >= 2; };
            Rig r(c);
            REQUIRE(r.app->frame());
            CHECK_FALSE(r.app->frame());
        }
    }

    TEST_CASE("game app: host hooks — order, title, editor overlay instead of box overlay") {
        AppSession world;
        world.isReady = true;
        GameConfig c;
        c.world = &world;
        c.fixedDt = 1.0 / 30.0;
        Rig r(c);
        RecordingHost host;
        host.fixedTitle = "Studio 제목";
        REQUIRE(r.app->frame(host)); // Boot → MainMenu
        REQUIRE(r.app->frame(host)); // → Connecting
        REQUIRE(r.app->frame(host)); // → InWorld
        host.calls.clear();
        host.edit = true;
        REQUIRE(r.app->frame(host));
        const std::vector<std::string> want{"keys", "input", "overlay", "render"};
        CHECK(host.calls == want);
        CHECK(r.window.title() == "Studio 제목");
        host.fixedTitle.reset();
        REQUIRE(r.app->frame(host));
        CHECK(r.window.title().find("host-status") != std::string::npos); // 진단 줄 + 호스트의 월드 칸
        r.window.inject(CloseRequested{});
        host.calls.clear();
        CHECK_FALSE(r.app->frame(host));
        CHECK(host.calls.back() == "state Shutdown");
    }
}
