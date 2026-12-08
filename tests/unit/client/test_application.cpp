// GenesyraClient: 앱 상태기계 · 프레임 루프(HeadlessWindow) · 기본 바인딩 · 명령줄. docs/16-ROADMAP.md 6.5.
#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <format>
#include <fstream>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "apps/client/Application.hpp"
#include "apps/client/ClientOptions.hpp"
#include "apps/client/DefaultInput.hpp"
#include "platform/audio/NullAudioBackend.hpp"
#include "platform/common/HeadlessWindow.hpp"
#include "render/rhi/RenderDevice.hpp"

using namespace sbx;
using namespace sbx::client;
using namespace sbx::platform;

namespace {

ActionMap defaults() {
    auto m = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
    REQUIRE_MESSAGE(m.has_value(), (m ? std::string() : m.error().describe()));
    return std::move(*m);
}

struct Rig {
    HeadlessWindow window;
    NullAudioBackend audio;
    Application app;

    explicit Rig(AppConfig cfg = {}) : app(window, defaults(), audio, withTitleEveryFrame(cfg)) { audio.init({}); }

    static AppConfig withTitleEveryFrame(AppConfig c) {
        c.titleEveryFrames = 1;
        return c;
    }

    void tap(Key k, Modifiers mods = {}) {
        window.inject(KeyDown{k, 0, mods, false});
        window.inject(KeyUp{k, 0, mods});
    }
};

} // namespace

namespace {

struct FakeRenderer final : IFrameRenderer {
    int renders = 0;
    std::vector<std::pair<u32, u32>> resizes;
    void resize(u32 w, u32 h) override { resizes.emplace_back(w, h); }
    void render(f64, const render::RenderWorld*, ImDrawData*) override { ++renders; }
    [[nodiscard]] std::string status() const override { return "Fake 60 fps"; }
};

} // namespace

TEST_SUITE("client") {

    TEST_CASE("app drives the renderer: render per frame, resize on Resized, skip while minimized, status in title") {
        FakeRenderer fake;
        AppConfig cfg;
        cfg.renderer = &fake;
        Rig r(cfg);
        REQUIRE(r.app.frame());
        REQUIRE(r.app.frame());
        CHECK(fake.renders == 2);
        CHECK(r.window.title().find("| Fake 60 fps") != std::string::npos);

        r.window.injectResize(800, 600);
        REQUIRE(r.app.frame());
        REQUIRE(fake.resizes.size() == 1);
        CHECK(fake.resizes[0] == std::pair<u32, u32>{800, 600});

        r.window.setMinimized(true);
        REQUIRE(r.app.frame());
        CHECK(fake.renders == 3); // 최소화 중에는 그리지 않는다
        r.window.setMinimized(false);
        REQUIRE(r.app.frame());
        CHECK(fake.renders == 4);
    }

    TEST_CASE("app state transitions follow the table") {
        CHECK(transitionAllowed(AppState::Boot, AppState::MainMenu));
        CHECK_FALSE(transitionAllowed(AppState::Boot, AppState::InWorld));
        CHECK(transitionAllowed(AppState::MainMenu, AppState::Connecting));
        CHECK_FALSE(transitionAllowed(AppState::MainMenu, AppState::InWorld));
        CHECK(transitionAllowed(AppState::Connecting, AppState::InWorld));
        CHECK(transitionAllowed(AppState::Connecting, AppState::MainMenu));
        CHECK(transitionAllowed(AppState::InWorld, AppState::MainMenu));
        CHECK_FALSE(transitionAllowed(AppState::InWorld, AppState::Connecting));
        for (const AppState s : {AppState::Boot, AppState::MainMenu, AppState::Connecting, AppState::InWorld}) {
            CHECK(transitionAllowed(s, AppState::Shutdown));
            CHECK_FALSE(transitionAllowed(s, s));
            CHECK_FALSE(transitionAllowed(AppState::Shutdown, s));
        }
        CHECK(appStateName(AppState::MainMenu) == "MainMenu");
    }

    TEST_CASE("app boots into MainMenu after one frame and applies transitions at frame end") {
        Rig r;
        CHECK(r.app.state() == AppState::Boot);
        CHECK_FALSE(r.app.request(AppState::InWorld).has_value());
        REQUIRE(r.app.frame());
        CHECK(r.app.state() == AppState::MainMenu);
        CHECK(r.window.title().starts_with("Genesyra — MainMenu"));

        REQUIRE(r.app.request(AppState::Connecting).has_value());
        CHECK(r.app.state() == AppState::MainMenu); // 아직 적용 전
        CHECK_FALSE(r.app.setWorldMode(WorldMode::Edit).has_value());
        REQUIRE(r.app.frame());
        CHECK(r.app.state() == AppState::Connecting);
        REQUIRE(r.app.request(AppState::InWorld).has_value());
        REQUIRE(r.app.frame());
        CHECK(r.app.state() == AppState::InWorld);
        REQUIRE(r.app.setWorldMode(WorldMode::Edit).has_value());
        REQUIRE(r.app.frame());
        CHECK(r.window.title().starts_with("Genesyra — InWorld (Edit)"));

        // Shutdown 은 다른 요청보다 우선하고, 그 뒤 요청은 거절된다
        REQUIRE(r.app.request(AppState::Shutdown).has_value());
        CHECK_FALSE(r.app.request(AppState::MainMenu).has_value());
        CHECK_FALSE(r.app.frame());
        CHECK(r.app.state() == AppState::Shutdown);
        CHECK_FALSE(r.app.frame()); // 끝난 뒤 프레임은 돌지 않는다
    }

    TEST_CASE("app ends on window close, on Ctrl+Q, and after maxFrames") {
        {
            Rig r;
            REQUIRE(r.app.frame());
            r.window.inject(CloseRequested{});
            CHECK_FALSE(r.app.frame());
            CHECK(r.app.state() == AppState::Shutdown);
        }
        {
            Rig r;
            REQUIRE(r.app.frame());
            r.tap(Key::Q); // Ctrl 없이: 종료 아님
            REQUIRE(r.app.frame());
            r.window.inject(KeyDown{Key::LeftCtrl, 0, {}, false});
            r.tap(Key::Q);
            CHECK_FALSE(r.app.frame());
        }
        {
            AppConfig cfg;
            cfg.maxFrames = 5;
            Rig r(cfg);
            CHECK(r.app.run(nullptr) == 0);
            CHECK(r.app.frameCount() == 5);
            CHECK(r.app.state() == AppState::Shutdown);
        }
    }

    TEST_CASE("Phase 6 debug actions are gone (ADR-0216): F2 · F3 · F4 · Ctrl+C · Ctrl+V · Esc 가 창 상태 · 클립보드를 바꾸지 않는다") {
        Rig r;
        REQUIRE(r.app.frame());
        r.window.setClipboardText("사용자 글");
        r.tap(Key::F2);
        r.tap(Key::F3);
        r.tap(Key::F4);
        REQUIRE(r.app.frame());
        CHECK_FALSE(r.window.textInputActive());
        CHECK_FALSE(r.window.cursorCaptured());
        CHECK(r.window.cursor() == CursorShape::Arrow);
        r.window.inject(TextInput{U'한'});
        r.window.inject(KeyDown{Key::LeftCtrl, 0, {}, false});
        r.tap(Key::C);
        r.tap(Key::V);
        REQUIRE(r.app.frame());
        r.window.inject(KeyUp{Key::LeftCtrl, 0, {}});
        r.tap(Key::Escape);
        r.tap(Key::Backspace);
        REQUIRE(r.app.frame());
        CHECK(r.window.clipboardText() == "사용자 글"); // 예전에는 Ctrl+C 가 시험 글자로 덮었다
        CHECK(r.window.title().find("F2") == std::string::npos);
        CHECK(r.window.title().find("F3") == std::string::npos);
        // 진단 제목은 남이 켠 글자 입력 · 캡처를 그대로 보인다
        r.window.setTextInputActive(true);
        r.window.setCursorCaptured(true);
        REQUIRE(r.app.frame()); // 시험의 Rig 는 frame 마다 제목
        CHECK(r.window.title().find("글자 입력") != std::string::npos);
        CHECK(r.window.title().find("캡처") != std::string::npos);
        CHECK(r.window.textInputActive()); // 앱이 끄지 않는다 (켠 쪽이 끈다)
    }

    TEST_CASE("legacy debug bindings are migrated out of user overrides (ADR-0216)") {
        auto user = ActionMap::parse(R"({"format":"sandbox.input","version":1,"actions":{
            "debug.copy_text":["Ctrl+Shift+C"], "debug.text_input":["F6"], "debug.escape":["F7"], "camera.reset":["End"]}})",
                                     "<user>");
        REQUIRE(user.has_value());
        ActionMap m = defaults();
        m.merge(*user);
        REQUIRE(m.find("debug.copy_text").has_value());
        const std::vector<std::string> removed = migrateLegacyBindings(m);
        CHECK(removed == std::vector<std::string>{"debug.escape", "debug.text_input", "debug.copy_text"});
        CHECK_FALSE(m.find("debug.escape").has_value());
        // debug.escape 는 제품의 취소였다 — 사용자의 바인딩이 app.cancel 로 옮겨 간다
        REQUIRE(m.find("app.cancel").has_value());
        REQUIRE(m.bindings(*m.find("app.cancel")).size() == 1);
        CHECK(bindingName(m.bindings(*m.find("app.cancel"))[0]) == "F7");
        CHECK_FALSE(m.find("debug.copy_text").has_value());
        CHECK_FALSE(m.find("debug.text_input").has_value());
        REQUIRE(m.find("camera.reset").has_value()); // 다른 덮어쓰기는 그대로
        CHECK(m.bindings(*m.find("camera.reset")).size() == 1);
        CHECK(migrateLegacyBindings(m).empty());
    }

    TEST_CASE("app status line shows keys, buttons, double click, wheel and focus") {
        Rig r;
        r.window.inject(MouseMove{{100, 50}, {}});
        r.window.inject(KeyDown{Key::W, 0x11, {}, false});
        r.window.inject(MouseButtonDown{MouseButton::Middle, {100, 50}, 2});
        r.window.inject(MouseWheel{{0, 1}});
        r.window.inject(MouseWheel{{0, 1}});
        REQUIRE(r.app.frame());
        const std::string& t = r.window.title();
        CHECK(t.find("마우스 100,50 [Middle]") != std::string::npos);
        CHECK(t.find("더블클릭 Middle") != std::string::npos);
        CHECK(t.find("휠 +2") != std::string::npos);
        CHECK(t.find("키 W") != std::string::npos);
        CHECK(t.find("1600×900 px ×1.00") != std::string::npos);

        r.window.inject(FocusLost{});
        REQUIRE(r.app.frame());
        CHECK(r.window.title().find("포커스 없음") != std::string::npos);
        CHECK(r.window.title().find("키 -") != std::string::npos); // I3
    }

    TEST_CASE("app waits for events instead of spinning while minimized") {
        AppConfig cfg;
        cfg.maxFrames = 3;
        Rig r(cfg);
        r.window.setMinimized(true);
        CHECK(r.app.run(nullptr) == 0);
        CHECK(r.window.waitCount() == 2); // 마지막 프레임 뒤에는 기다리지 않는다
    }

    TEST_CASE("default bindings parse without conflicts and name the actions the client uses") {
        const ActionMap m = defaults();
        CHECK(m.conflicts().empty());
        for (const char* name : {"app.quit", "app.cancel", "camera.pan.up", "editor.undo", "sim.toggle_pause"}) {
            CAPTURE(name);
            CHECK(m.find(name).has_value());
        }
        for (const char* name : {"debug.text_input", "debug.capture_mouse", "debug.cycle_cursor", "debug.copy_text",
                                 "debug.paste_text", "debug.escape", "debug.erase_char"}) {
            CAPTURE(name);
            CHECK_FALSE(m.find(name).has_value()); // ADR-0216 — Phase 6 시험 액션은 기본 바인딩에 없다
        }
    }

    TEST_CASE("client options: Studio 의 기본 UI 는 GraphicsUI, --ui imgui 로 기존 UI (ADR-0284)") {
        const std::vector<std::string_view> none{};
        const std::vector<std::string_view> imgui{"--ui", "imgui"};
        const std::vector<std::string_view> gui{"--ui", "graphicsui"};
        const std::vector<std::string_view> bad{"--ui", "qt"};
        REQUIRE(parseClientOptions(none).has_value());
        CHECK(parseClientOptions(none)->graphicsUi);
        REQUIRE(parseClientOptions(imgui).has_value());
        CHECK_FALSE(parseClientOptions(imgui)->graphicsUi);
        REQUIRE(parseClientOptions(gui).has_value());
        CHECK(parseClientOptions(gui)->graphicsUi);
        CHECK_FALSE(parseClientOptions(bad).has_value());
        CHECK(clientUsage().find("기본 graphicsui") != std::string::npos);
    }

    TEST_CASE("client options: --crash-test · --abort-after-autosaves 는 시험 훅 구성에만 (ADR-0216)") {
        const std::vector<std::string_view> crash{"--crash-test"};
        const std::vector<std::string_view> abort{"--abort-after-autosaves", "2"};
        const auto c = parseClientOptions(crash);
        const auto a = parseClientOptions(abort);
#if SBX_TEST_HOOKS
        REQUIRE(c.has_value());
        CHECK(c->crashTest);
        REQUIRE(a.has_value());
        CHECK(a->abortAfterAutosaves == 2);
        CHECK(clientUsage().find("--crash-test") != std::string::npos);
#else
        CHECK_FALSE(c.has_value()); // 배포 구성 — 모르는 옵션
        CHECK_FALSE(a.has_value());
        CHECK(clientUsage().find("--crash-test") == std::string::npos);
        CHECK(clientUsage().find("--abort-after-autosaves") == std::string::npos);
#endif
    }

    TEST_CASE("client options: --replay 는 기록 폴더를 월드 · 세이브 폴더 · 이름으로 · --net-sim · --test-* (v0.8 "
              "M5-T1 · ST-06-9)") {
        namespace fs = std::filesystem;
        const fs::path root = fs::temp_directory_path() / std::format("sbx_opt_replay_{}", std::random_device{}());
        fs::create_directories(root / "saves" / "rec1" / "start");
        std::ofstream(root / "saves" / "rec1" / "replay.sbxr") << "{}";
        const std::string rec = (root / "saves" / "rec1").string();
        const std::vector<std::string_view> args{"--headless", "--replay", rec};
        const auto o = parseClientOptions(args);
        REQUIRE(o.has_value());
        CHECK(o->replayName == "rec1");
        CHECK(fs::path(*o->world) == (root / "saves" / "rec1" / "start").lexically_normal());
        CHECK(fs::path(*o->saves) == (root / "saves").lexically_normal());
        // 끝 구분자 · 같이 못 쓰는 옵션 · 기록 아님 · 이름 규칙
        const std::string recSlash = rec + "/";
        const std::vector<std::string_view> slash{"--replay", recSlash};
        CHECK(parseClientOptions(slash).value().replayName == "rec1");
        const auto fails = [](std::vector<std::string_view> v) { return !parseClientOptions(v).has_value(); };
        CHECK(fails({"--replay", rec, "--world", "ecosystem_small"}));
        CHECK(fails({"--replay", rec, "--connect", "127.0.0.1"}));
        const std::string start = (root / "saves" / "rec1" / "start").string();
        CHECK(parseClientOptions(std::vector<std::string_view>{"--replay", start}).error().code == ErrorCode::NotFound);
        fs::create_directories(root / "bad name");
        std::ofstream(root / "bad name" / "replay.sbxr") << "{}";
        const std::string bad = (root / "bad name").string();
        CHECK(fails({"--replay", bad}));

        // --net-sim · --test-*
        const std::vector<std::string_view> sim{"--connect",
                                                "127.0.0.1:7000",
                                                "--net-sim",
                                                "latency=50,loss=0.1",
                                                "--test-clients",
                                                "3",
                                                "--test-port",
                                                "7801",
                                                "--test-net-sim",
                                                "jitter=5",
                                                "--test-headless-frames",
                                                "90"};
        const auto so = parseClientOptions(sim);
        REQUIRE(so.has_value());
        CHECK(so->netSim->latencyMs == doctest::Approx(50));
        CHECK(so->testClients == 3u);
        CHECK(so->testPort == 7801);
        CHECK(so->testNetSim->jitterMs == doctest::Approx(5));
        CHECK(so->testHeadlessFrames == 90u);
        CHECK(fails({"--test-clients", "5"}));
        CHECK(fails({"--test-net-sim", "kbps=100"}));
        CHECK(fails({"--net-sim", "lag=3"}));
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    TEST_CASE("client options") {
        CHECK(parseClientOptions({}).has_value());
        constexpr std::array<std::string_view, 12> args{"--headless", "--frames",  "10",          "--fps",
                                                        "0",          "--width",   "800",         "--input",
                                                        "my.json",    "--console", "--log-input", "--version"};
        const auto o = parseClientOptions(args);
        REQUIRE(o.has_value());
        CHECK(o->headless);
        CHECK(o->frames == 10u);
        CHECK(o->fps == doctest::Approx(0.0));
        CHECK(o->width == 800u);
        CHECK(o->height == 900u);
        CHECK(o->inputFile == "my.json");
        CHECK(o->console);
        CHECK(o->logInput);
        CHECK(o->showVersion);

        const auto fails = [](std::initializer_list<std::string_view> a) {
            const std::vector<std::string_view> v(a);
            return !parseClientOptions(v).has_value();
        };
        CHECK(fails({"--frames"}));
        CHECK(fails({"--frames", "0"}));
        CHECK(fails({"--fps", "2000"}));
        CHECK(fails({"--width", "10"}));
        CHECK(fails({"--log-level", "loud"}));
        CHECK(fails({"--connect"}));
        CHECK(fails({"--vsync", "maybe"}));
        CHECK(fails({"--frames-in-flight", "4"}));
        const std::vector<std::string_view> rhi{"--rhi-debug", "--rhi-gbv",          "--rhi-warp", "--vsync",
                                                "off",         "--frames-in-flight", "3",          "--no-render"};
        const auto ro = parseClientOptions(rhi);
        REQUIRE(ro.has_value());
        CHECK(ro->rhiDebug);
        CHECK(ro->rhiGbv);
        CHECK(ro->rhiWarp);
        CHECK_FALSE(ro->vsync);
        CHECK(ro->framesInFlight == 3u);
        CHECK(ro->noRender);
        CHECK(parseClientOptions({}).value().vsync);
        // --rhi (13A): 이름은 백엔드 목록, 이 빌드에 없는 백엔드는 거절
        CHECK(fails({"--rhi"}));
        CHECK(fails({"--rhi", "opengl"}));
        CHECK(parseClientOptions({}).value().rhi == rhi::BackendType::Auto);
        const std::vector<std::string_view> autoRhi{"--rhi", "auto"};
        CHECK(parseClientOptions(autoRhi).value().rhi == rhi::BackendType::Auto);
        for (const auto& [name, type] :
             {std::pair{"vulkan", rhi::BackendType::Vulkan}, std::pair{"dx12", rhi::BackendType::D3D12},
              std::pair{"metal", rhi::BackendType::Metal}}) {
            CAPTURE(name);
            const std::vector<std::string_view> v{"--rhi", name};
            const auto p = parseClientOptions(v);
            CHECK(p.has_value() == rhi::backendCompiled(type));
            if (p) {
                CHECK(p->rhi == type);
            }
        }
        // --platform (13C): 이름은 어느 OS 에서나 받는다 (Linux 밖에서는 무시), 모르는 이름 · 대문자는 거절
        CHECK(parseClientOptions({}).value().platform == platform::WindowSystem::Auto);
        for (const auto& [name, sys] :
             {std::pair{"auto", platform::WindowSystem::Auto}, std::pair{"x11", platform::WindowSystem::X11},
              std::pair{"wayland", platform::WindowSystem::Wayland}}) {
            CAPTURE(name);
            const std::vector<std::string_view> v{"--platform", name};
            CHECK(parseClientOptions(v).value().platform == sys);
        }
        CHECK(fails({"--platform"}));
        CHECK(fails({"--platform", "Wayland"}));
        CHECK(fails({"--platform", "mir"}));
        CHECK(clientUsage().find("--headless") != std::string::npos);
        CHECK(clientUsage().find("--platform") != std::string::npos);
    }
}
