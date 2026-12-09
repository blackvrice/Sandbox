// Player 모드 (v0.8 NG-03 — apps/client/player, ADR-0121): 최근 게임 (player.json — 맨 앞 · 같은 경로 하나 · 10 개 ·
// 없어진 파일 · 깨진 파일 옮기기 · 안전 모드), 열지 못한 이유의 사람 말 (오류 코드마다), --play · 경로 하나 (파일 연결)
// 옵션, 헤드리스 Player 앱 (PlayerApplication — 게임 층, APP-C-02 ADR-0262) — Studio 창 · 셸 없음 · 월드 없으면 Player 화면 · 오류 화면 ·
// 게임 열기 (성공 · 실패) · 보고 묶음 · 제목 · 알림
#include <algorithm>
#include <doctest/doctest.h>

#include <filesystem>
#include <format>
#include <future>
#include <memory>
#include <fstream>
#include <random>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "apps/client/ClientOptions.hpp"
#include "apps/client/DefaultInput.hpp"
#include "apps/client/player/PlayerApplication.hpp"
#include "appservices/PlayerLibrary.hpp"
#include "apps/shell/GuiWindowHost.hpp"
#include "foundation/io/FileIo.hpp"
#include "platform/audio/NullAudioBackend.hpp"
#include "platform/common/HeadlessWindow.hpp"

using namespace sbx;
using namespace sbx::client;
using namespace sbx::apps;
using namespace sbx::platform;
namespace fs = std::filesystem;

namespace {

fs::path tempDir(std::string_view name) {
    const fs::path p = fs::temp_directory_path() / std::format("sbx_player_{}_{}", name, std::random_device{}());
    fs::create_directories(p);
    return p;
}

// 화면 부분의 가운데 (창 좌표 — UI 단위 × 배율)
Vec2 centerOf(PlayerApplication& app, gui::ComponentHandle h, f32 scale) {
    for (const gui::LayoutBox& b : app.uiHost()->lastLayout()->boxes()) {
        if (b.component == h) {
            return {static_cast<f32>((b.bounds.x + b.bounds.width / 2) * scale),
                    static_cast<f32>((b.bounds.y + b.bounds.height / 2) * scale)};
        }
    }
    FAIL("상자가 없다");
    return {};
}

void click(HeadlessWindow& window, Vec2 p) {
    window.inject(MouseMove{p, {0, 0}});
    window.inject(MouseButtonDown{MouseButton::Left, p, 1});
    window.inject(MouseButtonUp{MouseButton::Left, p});
}

PlayerScreenMode screenMode(PlayerApplication& app) {
    REQUIRE(app.screen() != nullptr);
    return app.screen()->model().mode;
}

} // namespace

TEST_SUITE("client") {
    TEST_CASE("player (v0.8 NG-03): 최근 게임 — 맨 앞 · 같은 경로 하나 · 10 개 · 다시 읽기 · 없는 파일 · 깨진 파일 · "
              "안전 모드") {
        const fs::path root = tempDir("lib");
        const fs::path file = root / "player.json";
        std::ofstream(root / "a.sbpkg") << "x";
        std::ofstream(root / "b.sbpkg") << "x";
        {
            PlayerLibrary lib(file);
            CHECK(lib.recent().empty());
            lib.remember({root / "a.sbpkg", "me.a", "A", "1.0.0", "", false});
            lib.remember({root / "b.sbpkg", "me.b", "B", "0.2.0", "", false});
            lib.remember({root / "a.sbpkg", "me.a", "A", "1.0.1", "", false}); // 같은 경로 — 맨 앞으로, 하나만
            REQUIRE(lib.recent().size() == 2);
            CHECK(lib.recent().front().gameId == "me.a");
            CHECK(lib.recent().front().version == "1.0.1");
            CHECK_FALSE(lib.recent().front().playedAt.empty());
            for (int i = 0; i < 12; ++i) {
                lib.remember({root / std::format("g{}.sbpkg", i), std::format("me.g{}", i), "", "", "", false});
            }
            CHECK(lib.recent().size() == PlayerLibrary::kMaxRecent);
        }
        PlayerLibrary again(file);
        REQUIRE(again.recent().size() == PlayerLibrary::kMaxRecent);
        CHECK(again.recent().front().gameId == "me.g11");
        CHECK(again.recent().front().missing); // g11.sbpkg 는 만들지 않았다 — 지우지 않고 표시
        again.forget(root / "g11.sbpkg");
        CHECK(again.recent().front().gameId == "me.g10");
        const nlohmann::json j = nlohmann::json::parse(io::readFile(file).value());
        CHECK(j["schemaVersion"] == 1);

        // 깨진 파일 — .broken 으로 옮기고 빈 목록 + 경고
        std::ofstream(file, std::ios::binary) << "{ broken";
        PlayerLibrary broken(file);
        CHECK(broken.recent().empty());
        CHECK(broken.takeWarnings().size() == 1);
        CHECK(fs::exists(root / "player.json.broken"));
        // 안전 모드 — 파일 없음
        PlayerLibrary safe({});
        safe.remember({root / "a.sbpkg", "me.a", "A", "", "", false});
        CHECK(safe.recent().size() == 1);
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    TEST_CASE("player (v0.8 NG-03): 열지 못한 이유의 사람 말 · 옵션") {
        CHECK(describePlayError(Error{ErrorCode::NotFound, "x", "p"}).title == "게임 파일을 찾을 수 없다");
        CHECK(describePlayError(Error{ErrorCode::VersionMismatch, "패키지 형식 9", ""}).title ==
              "이 Genesyra 와 맞지 않는 게임이다");
        CHECK(describePlayError(Error{ErrorCode::ValidationFailed, "digest 가 다르다", ""}).title ==
              "게임 파일이 손상됐다");
        CHECK(describePlayError(
                  Error{ErrorCode::ValidationFailed, "게임 패키지(.sbpkg)가 아니다 (머리 글자가 다르다)", ""})
                  .title == "게임 파일 (.sbpkg) 이 아니다");
        CHECK(describePlayError(Error{ErrorCode::OutOfRange, "x", ""}).title == "게임 파일이 너무 크다");
        const PlayError other = describePlayError(Error{ErrorCode::IoError, "디스크", "p"});
        CHECK(other.title == "게임을 열 수 없다");
        CHECK(other.detail.find("디스크") != std::string::npos);
        CHECK_FALSE(other.advice.empty());

        const auto parse = [](std::vector<std::string_view> v) { return parseClientOptions(v); };
        const auto play = parse({"--play", "D:/g.sbpkg"});
        REQUIRE(play.has_value());
        CHECK(play->player);
        CHECK(*play->world == "D:/g.sbpkg");
        const auto file = parse({"D:/g.sbpkg"}); // 파일 연결 — 경로 하나
        REQUIRE(file.has_value());
        CHECK(file->player);
        CHECK(*file->world == "D:/g.sbpkg");
        CHECK(parse({"--player"}).value().player);
        CHECK_FALSE(parse({"--play", "g.sbpkg", "--record", "r"}).has_value());
        CHECK_FALSE(parse({"--play", "g.sbpkg", "--connect", "127.0.0.1"}).has_value());
        CHECK_FALSE(parse({"notapackage.txt"}).has_value()); // .sbpkg 가 아닌 경로는 모르는 옵션
    }

    TEST_CASE("app (헤드리스 창 frame, v0.8 NG-03 · ADR-0288): Player 모드 — 월드 없으면 Player 화면 (GraphicsUI) · 오류 화면, Studio 화면 "
              "없음, 끝내기 단추") {
        const fs::path root = tempDir("app");
        PlayerLibrary lib(root / "player.json");
        HeadlessWindow window;
        appshell::GuiWindowHost gui(window, appshell::GameLayer{}); // 헤드리스 창 frame (ADR-0288)
        NullAudioBackend audio;
        audio.init({});
        PlayerConfig cfg;
        cfg.fixedDt = 1.0 / 30.0;
        cfg.ui = &gui;
        cfg.library = &lib;
        cfg.engineVersion = "0.8.0";
        auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
        REQUIRE(map.has_value());
        {
            PlayerApplication app(window, std::move(*map), audio, cfg);
            for (int i = 0; i < 4; ++i) {
                REQUIRE(app.frame());
            }
            CHECK(screenMode(app) == PlayerScreenMode::Home);
            CHECK(app.screen()->model().version == "0.8.0");
            CHECK(gui.shown() == std::vector<std::string>{"Genesyra Player"}); // Studio 홈 · 작업 공간이 아니다
            CHECK(window.title() == "Genesyra Player");
            // 끝내기 단추 — 홈의 행동이 앱으로 (같은 길: Quit → Shutdown)
            const auto quit = app.screen()->handleOf(PlayerScreen::Part::Quit);
            REQUIRE(quit.has_value());
            click(window, centerOf(app, *quit, gui.frame().scale));
            // 누른 frame 이나 그 다음 frame 에 Shutdown (행동은 그 frame 의 UI 뒤에 처리한다)
            const bool alive = app.frame();
            CHECK_FALSE((alive && app.frame()));
        }
        // 오류 화면
        cfg.playError = describePlayError(Error{ErrorCode::ValidationFailed, "digest 가 다르다", "g.sbpkg"});
        auto map2 = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
        REQUIRE(map2.has_value());
        PlayerApplication app2(window, std::move(*map2), audio, cfg);
        for (int i = 0; i < 4; ++i) {
            REQUIRE(app2.frame());
        }
        CHECK(screenMode(app2) == PlayerScreenMode::Error);
        REQUIRE(app2.screen()->model().error.has_value());
        CHECK(app2.screen()->model().error->title == "게임 파일이 손상됐다");
        // 다른 게임 열기 — 오류를 지우고 홈으로
        const auto back = app2.screen()->handleOf(PlayerScreen::Part::Back);
        REQUIRE(back.has_value());
        click(window, centerOf(app2, *back, gui.frame().scale));
        REQUIRE(app2.frame());
        CHECK_FALSE(app2.playError().has_value());
        REQUIRE(app2.frame());
        CHECK(screenMode(app2) == PlayerScreenMode::Home);
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    TEST_CASE("app (ADR-0288, PR #5 리뷰): Player 홈이 창보다 길면 스크롤 — 휠 · 포커스가 옮겨 간 줄이 보인다") {
        const fs::path root = tempDir("scroll");
        PlayerLibrary lib(root / "player.json");
        for (usize i = 0; i < PlayerLibrary::kMaxRecent; ++i) { // 10 줄 × 64 + 머리 > 480
            const fs::path game = root / std::format("g{}.sbpkg", i);
            std::ofstream(game) << "x";
            lib.remember({game, std::format("me.g{}", i), std::format("G{}", i), "1.0.0", "", false});
        }
        WindowDesc desc;
        desc.width = 900;
        desc.height = 480;
        desc.highDpi = false;
        HeadlessWindow window(desc);
        appshell::GuiWindowHost gui(window, appshell::GameLayer{});
        NullAudioBackend audio;
        audio.init({});
        PlayerConfig cfg;
        cfg.fixedDt = 1.0 / 30.0;
        cfg.ui = &gui;
        cfg.library = &lib;
        auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
        REQUIRE(map.has_value());
        PlayerApplication app(window, std::move(*map), audio, cfg);
        for (int i = 0; i < 4; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(screenMode(app) == PlayerScreenMode::Home);
        REQUIRE(app.screen()->model().recent.size() == PlayerLibrary::kMaxRecent);
        const double height = app.uiHost()->viewport().height;
        const auto last = app.screen()->forgetRow(PlayerLibrary::kMaxRecent - 1);
        REQUIRE(last.has_value());
        const auto boxOf = [&](gui::ComponentHandle h) -> gui::LayoutRect {
            for (const gui::LayoutBox& b : app.uiHost()->lastLayout()->boxes()) {
                if (b.component == h) {
                    return b.bounds;
                }
            }
            FAIL("상자가 없다");
            return {};
        };
        CHECK(app.screen()->scrollRange() > 0.0);
        CHECK(app.screen()->scrollOffset() == 0.0);
        CHECK(boxOf(*last).y > height); // 창 밖 — 스크롤 없이는 누를 수 없다

        // 휠 (아래로) — 끝까지, 마지막 줄이 창 안에 들어오고 그 자리를 누르면 그 줄이다
        window.inject(MouseMove{{450.f, 240.f}, {0, 0}});
        window.inject(MouseWheel{{0.f, -40.f}});
        for (int i = 0; i < 2; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(app.screen()->scrollOffset() == doctest::Approx(app.screen()->scrollRange()));
        const gui::LayoutRect seen = boxOf(*last);
        CHECK(seen.y >= 0.0);
        CHECK(seen.y + seen.height <= height);
        CHECK(app.uiHost()->lastLayout()->hitTest({seen.x + seen.width / 2, seen.y + seen.height / 2}) == *last);

        // 위로 되돌린 뒤 포커스를 마지막 줄로 — 그 줄이 보이게 따라간다
        window.inject(MouseWheel{{0.f, 40.f}});
        REQUIRE(app.frame());
        CHECK(app.screen()->scrollOffset() == 0.0);
        REQUIRE(app.uiHost()->input().setFocus(*last));
        for (int i = 0; i < 2; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(app.screen()->scrollOffset() > 0.0);
        const gui::LayoutRect focused = boxOf(*last);
        CHECK(focused.y + focused.height <= height);
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    TEST_CASE("player app (APP-C-02, ADR-0262): 게임 열기 — 성공이면 InWorld · 제목 = 게임 이름 · 최근 게임, 실패면 오류 화면 · "
              "보고 묶음, 늦은 피드 = 알림") {
        struct FakeGame final : IWorldSession {
            void update(f64) override {}
            [[nodiscard]] bool ready() const override { return true; }
            [[nodiscard]] std::optional<std::string> failure() const override { return std::nullopt; }
            void extract(render::RenderWorld&) override {}
            [[nodiscard]] render::WorldRect bounds() const override { return {{-8.f, -8.f}, {8.f, 8.f}}; }
            void togglePause() override {}
            void stepOnce() override {}
            void changeSpeed(int) override {}
            [[nodiscard]] std::string status() const override { return "fake"; }
            [[nodiscard]] WorldInfo info() const override {
                WorldInfo w;
                w.name = "월드";
                w.game = "초원 — me.grass 0.1.0";
                return w;
            }
        };
        const fs::path root = tempDir("open");
        PlayerLibrary lib(root / "player.json");
        HeadlessWindow window;
        appshell::GuiWindowHost gui(window, appshell::GameLayer{}); // 헤드리스 창 frame (ADR-0288)
        NullAudioBackend audio;
        audio.init({});
        FakeGame* opened = nullptr;
        int asked = 0;
        PlayerConfig cfg;
        cfg.fixedDt = 1.0 / 30.0;
        cfg.ui = &gui;
        cfg.library = &lib;
        cfg.openWorld = [&](const fs::path& p) -> Expected<OpenedWorld> {
            ++asked;
            if (p.filename() == "bad.sbpkg") {
                return makeError(ErrorCode::ValidationFailed, "digest 가 다르다");
            }
            auto g = std::make_unique<FakeGame>();
            opened = g.get();
            return OpenedWorld{std::move(g), {}};
        };
        // 늦은 피드 (v0.5 M1-T4) — 이미 끝난 결과
        std::promise<FeedCheck> feed;
        feed.set_value(FeedCheck{std::string("새 버전 9.9.9 이 있다"), "피드: 새 버전"});
        cfg.lateFeed = feed.get_future().share();
        auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
        REQUIRE(map.has_value());
        PlayerApplication app(window, std::move(*map), audio, cfg);
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        CHECK(app.state() == AppState::MainMenu);
        REQUIRE(app.notices().size() == 1);
        CHECK(app.notices().front().find("9.9.9") != std::string::npos);
        CHECK(app.noticesOpen());

        app.openGame(root / "bad.sbpkg"); // 실패 — 오류 화면 · 보고 묶음
        REQUIRE(app.playError().has_value());
        CHECK(app.playError()->title == "게임 파일이 손상됐다");
        CHECK(app.world() == nullptr);
        REQUIRE(app.frame());
        CHECK(screenMode(app) == PlayerScreenMode::Error);
        CHECK(app.screen()->model().notices.size() == 1); // 알림 카드도 같이

        app.openGame(root / "good.sbpkg");
        CHECK(asked == 2);
        REQUIRE(app.world() == opened);
        for (int i = 0; i < 4 && app.state() != AppState::InWorld; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(app.state() == AppState::InWorld);
        REQUIRE(app.frame());
        CHECK(window.title() == "초원 — me.grass 0.1.0 — Genesyra Player");
        REQUIRE_FALSE(lib.recent().empty());
        CHECK(lib.recent().front().path == root / "good.sbpkg");
        CHECK(screenMode(app) == PlayerScreenMode::World); // 월드 안 — 홈 없음, 알림 카드만
        // 알림 카드 닫기 → 그릴 것이 없다 (화면을 내린다)
        const auto close = app.screen()->handleOf(PlayerScreen::Part::CloseNotices);
        REQUIRE(close.has_value());
        click(window, centerOf(app, *close, gui.frame().scale));
        REQUIRE(app.frame());
        CHECK_FALSE(app.noticesOpen());
        REQUIRE(app.frame());
        // 첫 frame (MainMenu 앞) 은 알림 카드만, 그 뒤 홈 — 둘 다 한 번씩
        std::vector<std::string> shown = gui.shown();
        std::sort(shown.begin(), shown.end());
        CHECK(shown == std::vector<std::string>{"Genesyra Player", "알림"});
        std::error_code ec;
        fs::remove_all(root, ec);
    }
}
