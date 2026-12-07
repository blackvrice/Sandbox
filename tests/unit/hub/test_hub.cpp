// APP-E-01 (ADR-0246): GenesyraHub — 서비스 (Studio · IDE 최근 목록 합치기, 게임 라이브러리, 서버 기록, 읽기만 — 깨진 파일을 옮기지
// 않는다, 띄우기 명령 · 거절), 화면 (갈래 · 목록 · 행동 단추 · 키), 명령줄. 창 · GPU 없이 (UiHost + ApproxTextMeasure).
#include <doctest/doctest.h>

#include <filesystem>
#include <format>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "apps/hub/HubOptions.hpp"
#include "appservices/PlayerLibrary.hpp"
#include "appservices/ProgramCatalog.hpp"
#include "appservices/ServerRegistry.hpp"
#include "editor/services/ProjectService.hpp"
#include "hub/gui/HubScreen.hpp"
#include "hub/services/HubService.hpp"
#include "ide/services/IdeSettings.hpp"
#include "platform/common/PlatformEvent.hpp"
#include "platform/process/Process.hpp"
#include "uihost/UiHost.hpp"

using namespace sbx;
using namespace sbx::hub::services;
using sbx::hub::gui::HubScreen;
namespace fs = std::filesystem;
namespace gui = graphics_ui::core;

namespace {

std::string utf8(const fs::path& p) {
    const std::u8string u = p.generic_u8string();
    return {u.begin(), u.end()};
}

// 설정 폴더 · 프로그램 폴더 · 프로젝트 둘 (Studio 가 아는 A, IDE 만 아는 B) · 없는 폴더
struct HubRig {
    fs::path root;
    fs::path config;
    fs::path programs;
    fs::path projectA;
    fs::path projectB;
    std::vector<std::vector<std::string>> launched;

    HubRig() {
        root = fs::temp_directory_path() / std::format("sbx_hub_{}", std::random_device{}());
        config = root / "config";
        programs = root / "bin";
        projectA = root / fs::path(u8"프로젝트 A");
        projectB = root / "plain";
        fs::create_directories(config / "servers");
        fs::create_directories(programs);
        fs::create_directories(projectA);
        fs::create_directories(projectB);
        write(projectA / "sandbox.project.json",
              R"({"schemaVersion": 3, "gameId": "me.a", "name": "게임 A", "version": "1.2.0", "engine": ">=0.7.0 <1.0.0",
                  "content": {"packs": []}, "entryWorld": "worlds/main"})");
        // 프로그램 — 띄우기는 있는지만 본다 (실제로 띄우지 않는다)
        for (const char* name : {"GenesyraClient", "GenesyraStudio", "GenesyraIDE", "GenesyraServer", "genesyra"}) {
            write(programs / (std::string(name) + ".exe"), "");
        }
    }
    ~HubRig() {
        std::error_code ec;
        fs::remove_all(root, ec);
    }
    static void write(const fs::path& file, std::string_view text) { std::ofstream(file, std::ios::binary) << text; }
    [[nodiscard]] static std::string read(const fs::path& file) {
        std::ifstream in(file, std::ios::binary);
        std::stringstream s;
        s << in.rdbuf();
        return s.str();
    }
    void writeSettings() const {
        write(config / "studio.json",
              std::format(R"({{"recentProjects": [{{"path": "{}", "name": "옛 이름", "gameId": "me.a", "openedAt": "2026-12-01T10:00:00Z"}}]}})",
                          utf8(projectA)));
        write(config / "ide.json",
              std::format(R"({{"format": "sandbox.ide.settings", "version": 1, "recentProjects": [
                    {{"path": "{}", "name": "A", "sandbox": true, "openedAt": "2026-12-02T10:00:00Z"}},
                    {{"path": "{}", "name": "plain", "sandbox": false, "openedAt": "2026-11-30T10:00:00Z"}},
                    {{"path": "{}", "name": "gone", "sandbox": true, "openedAt": "2026-11-01T10:00:00Z"}}]}})",
                          utf8(projectA), utf8(projectB), utf8(root / fs::path(u8"없음"))));
        write(config / "player.json",
              std::format(R"({{"schemaVersion": 1, "recentGames": [{{"path": "{}", "gameId": "me.a", "name": "게임 A", "version": "1.2.0",
                    "playedAt": "2026-12-01T09:00:00Z"}}, {{"path": "{}", "name": "없는 게임"}}]}})",
                          utf8(root / "a.sbpkg"), utf8(root / fs::path(u8"없는.sbpkg"))));
        write(root / "a.sbpkg", "pkg");
    }
    HubService service() {
        return HubService({config, programs, ".exe"}, [this](const std::vector<std::string>& argv) -> Expected<u64> {
            launched.push_back(argv);
            return u64{4242};
        });
    }
};

usize indexOfProgram(const HubService& s, std::string_view name) {
    for (usize i = 0; i < s.programs().size(); ++i) {
        if (s.programs()[i].name == name) {
            return i;
        }
    }
    FAIL("프로그램이 목록에 없다");
    return 0;
}

} // namespace

TEST_SUITE("hub") {

TEST_CASE("hub: Studio · IDE 최근 목록을 폴더로 합친다 — 늦게 연 것이 앞, 두 출처") {
    HubProject a{"D:/p/a", "A", "me.a", "1.0.0", "2026-12-01T10:00:00Z", false, true, true, false};
    HubProject b{"D:/p/b", "B", "me.b", "", "2026-11-01T10:00:00Z", false, true, true, false};
    HubProject a2{"D:/p/a/", "A (IDE)", "", "", "2026-12-03T08:00:00Z", false, true, false, true};
    HubProject c{"D:/p/c", "C", "", "", "", false, false, false, true};
    const std::vector<HubProject> studio{a, b};
    const std::vector<HubProject> ide{a2, c};
    const std::vector<HubProject> m = mergeRecentProjects(studio, ide);
    REQUIRE(m.size() == 3);
    CHECK(m[0].name == "A"); // Studio 의 이름 · gameId 를 남긴다
    CHECK(m[0].gameId == "me.a");
    CHECK(m[0].openedAt == "2026-12-03T08:00:00Z"); // 늦은 시각
    CHECK((m[0].inStudio && m[0].inIde));
    CHECK(m[1].name == "B");
    CHECK(m[2].name == "C"); // 시각 없는 항목은 뒤
    CHECK_FALSE(m[2].sandbox);
}

TEST_CASE("hub: 서비스 — 설정 셋 · 서버 기록을 읽고, 아무 파일도 고치지 않는다") {
    HubRig rig;
    rig.writeSettings();
    const std::string studioBefore = HubRig::read(rig.config / "studio.json");
    const std::string ideBefore = HubRig::read(rig.config / "ide.json");
    const std::string playerBefore = HubRig::read(rig.config / "player.json");
    // 살아 있는 서버 (이 프로세스) · 끝난 서버
    REQUIRE(apps::writeServerRecord(rig.config / "servers", {"live", proc::currentProcessId(), 7777, "D:/x", "main"}));
    HubService s = rig.service();
    s.refresh(false);

    REQUIRE(s.projects().size() == 3);
    CHECK(s.projects()[0].dir == rig.projectA);
    CHECK(s.projects()[0].name == "게임 A"); // 매니페스트의 지금 이름 (Studio 와 같은 해석)
    CHECK(s.projects()[0].version == "1.2.0");
    CHECK((s.projects()[0].inStudio && s.projects()[0].inIde));
    CHECK(s.projects()[1].dir == rig.projectB);
    CHECK_FALSE(s.projects()[1].sandbox);
    CHECK(s.projects()[2].missing);

    REQUIRE(s.games().size() == 2);
    CHECK(s.games()[0].name == "게임 A");
    CHECK_FALSE(s.games()[0].missing);
    CHECK(s.games()[1].missing);

    REQUIRE(s.servers().size() == 1);
    CHECK(s.servers()[0].alive);
    CHECK(s.servers()[0].record.port == 7777);

    CHECK(s.programs().size() == apps::platformPrograms().size());
    CHECK(s.programs()[indexOfProgram(s, "GenesyraStudio")].present);
    CHECK_FALSE(s.programs()[indexOfProgram(s, "GenesyraHub")].present); // 이 시험의 프로그램 폴더에는 없다
    CHECK(s.warnings().empty());

    CHECK(HubRig::read(rig.config / "studio.json") == studioBefore);
    CHECK(HubRig::read(rig.config / "ide.json") == ideBefore);
    CHECK(HubRig::read(rig.config / "player.json") == playerBefore);
}

TEST_CASE("hub: 서비스 — 깨진 설정은 경고만, 옮기지 않는다 (주인 프로그램이 고친다)") {
    HubRig rig;
    HubRig::write(rig.config / "studio.json", "{ 깨짐");
    HubRig::write(rig.config / "ide.json", "[1, 2]");
    HubRig::write(rig.config / "player.json", R"({"recentGames": 3})");
    HubService s = rig.service();
    s.refresh(false);
    CHECK(s.projects().empty());
    CHECK(s.games().empty());
    CHECK(s.warnings().size() == 3);
    for (const char* f : {"studio.json", "ide.json", "player.json"}) {
        CHECK(fs::exists(rig.config / f));
        CHECK_FALSE(fs::exists(rig.config / (std::string(f) + ".broken")));
    }
    // 주인 프로그램의 읽기는 그대로 옮긴다 (같은 해석 — 읽기만 다르다)
    apps::PlayerLibrary library(rig.config / "player.json");
    CHECK(fs::exists(rig.config / "player.json.broken"));
    CHECK(library.takeWarnings().size() == 1);
}

TEST_CASE("hub: 서비스 — 띄우기 명령은 genesyra open · run 과 같다, 못 하는 것은 이유") {
    HubRig rig;
    rig.writeSettings();
    REQUIRE(apps::writeServerRecord(rig.config / "servers", {"live", proc::currentProcessId(), 7777, "D:/x", "main"}));
    REQUIRE(apps::writeServerRecord(rig.config / "servers", {"dead", 0, 7778, "D:/y", "main"}));
    HubService s = rig.service();
    s.refresh(false);

    HubResult r = s.openProject(0, false);
    CHECK_FALSE(r.failed);
    REQUIRE(rig.launched.size() == 1);
    CHECK(rig.launched[0] == apps::commandLine(rig.programs, ".exe", apps::openInStudio(s.projects()[0].dir)));
    CHECK(rig.launched[0][1] == "--world");
    CHECK(r.message.find("4242") != std::string::npos);

    CHECK_FALSE(s.openProject(0, true).failed);
    CHECK(rig.launched.back()[1] == "--project");
    CHECK(s.openProject(1, false).failed); // 그냥 폴더 — Studio 로는 열지 않는다
    CHECK_FALSE(s.openProject(1, true).failed);
    CHECK(s.openProject(2, true).failed); // 폴더 없음
    CHECK(s.openProject(99, true).failed);

    CHECK_FALSE(s.playGame(0).failed);
    CHECK(rig.launched.back() == apps::commandLine(rig.programs, ".exe", apps::playPackage(s.games()[0].path)));
    CHECK(rig.launched.back()[1] == "--play");
    CHECK(s.playGame(1).failed); // 파일 없음

    CHECK_FALSE(s.newProject().failed);
    CHECK(rig.launched.back().size() == 1); // GenesyraStudio 만 — 홈
    const usize before = rig.launched.size();
    CHECK(s.launchProgram(indexOfProgram(s, "GenesyraServer")).failed); // 창 없는 프로그램
    CHECK(s.launchProgram(indexOfProgram(s, "genesyra")).failed);
    CHECK(s.launchProgram(indexOfProgram(s, "GenesyraHub")).failed); // 설치 안 됨 (이 폴더)
    CHECK(rig.launched.size() == before);
    CHECK(s.launchable(indexOfProgram(s, "GenesyraIDE")));
    CHECK_FALSE(s.launchProgram(indexOfProgram(s, "GenesyraIDE")).failed);

    // 서버 멈춤 = 멈춤 파일 (genesyra server stop 과 같은 약속). 끝난 서버는 거절
    usize live = 0;
    usize dead = 0;
    for (usize i = 0; i < s.servers().size(); ++i) {
        (s.servers()[i].record.name == "live" ? live : dead) = i;
    }
    CHECK_FALSE(s.stopServer(live).failed);
    CHECK(fs::exists(apps::serverStopPath(rig.config / "servers", "live")));
    CHECK(s.stopServer(dead).failed);
    CHECK_FALSE(fs::exists(apps::serverStopPath(rig.config / "servers", "dead")));

    // 실행 파일이 없으면 띄우지 않는다
    fs::remove(rig.programs / "GenesyraClient.exe");
    s.refresh(false);
    const usize n = rig.launched.size();
    CHECK(s.playGame(0).failed);
    CHECK(rig.launched.size() == n);
}

TEST_CASE("hub: 설정 폴더가 비면 아무것도 읽지 않는다 (헤드리스 기본)") {
    HubRig rig;
    rig.writeSettings();
    HubService s({{}, rig.programs, ".exe"}, {});
    s.refresh(false);
    CHECK(s.projects().empty());
    CHECK(s.games().empty());
    CHECK(s.servers().empty());
    CHECK_FALSE(s.programs().empty());
    CHECK(s.newProject().failed); // 띄우기가 없다
}

TEST_CASE("hub: 화면 — 갈래 · 목록 · 행동 단추 · 키") {
    HubRig rig;
    rig.writeSettings();
    HubService s = rig.service();
    s.refresh(false);
    uihost::ApproxTextMeasure text;
    auto host = uihost::UiHost::create(text);
    REQUIRE(host);
    HubScreen screen(s, "0.7.0");
    REQUIRE((*host)->setScreen(&screen));
    const auto frame = [&] { REQUIRE((*host)->frame({1100, 720})); };
    const auto key = [&](platform::Key k) {
        const std::vector<platform::PlatformEvent> ev{platform::KeyDown{k, 0, platform::Modifiers{0}, false},
                                                      platform::KeyUp{k, 0, platform::Modifiers{0}}};
        (*host)->feed(ev);
        frame();
    };
    frame();

    CHECK(screen.section() == HubSection::Programs);
    CHECK(screen.rowCount() == apps::platformPrograms().size());
    CHECK(screen.selected() == usize{0}); // GenesyraHub — 이 폴더에 없다
    CHECK(screen.actionLabel(0) == "실행");
    CHECK_FALSE(screen.actionEnabled(0));
    key(platform::Key::Down);
    CHECK(screen.selected() == usize{1}); // GenesyraClient
    CHECK(screen.actionEnabled(0));

    // → 로 갈래 넘기기 (목록에 포커스)
    key(platform::Key::Right);
    CHECK(screen.section() == HubSection::Projects);
    CHECK(screen.rowCount() == 3);
    CHECK(screen.actionLabel(1) == "IDE 로 열기");
    CHECK(screen.actionEnabled(0));
    CHECK(screen.actionEnabled(2));
    key(platform::Key::Enter); // 첫 행동 = Studio 로 열기
    REQUIRE(rig.launched.size() == 1);
    CHECK(rig.launched[0][1] == "--world");
    CHECK_FALSE(screen.statusFailed());
    key(platform::Key::End);
    CHECK(screen.selected() == usize{2});
    CHECK_FALSE(screen.actionEnabled(0)); // 없는 폴더
    CHECK_FALSE(screen.actionEnabled(1));

    // 탭 단추 클릭 — 계정 · 스토어: 서비스 없음, 행동 없음
    const auto tab = screen.handleOf(HubScreen::Part::Tab, static_cast<usize>(HubSection::Account));
    REQUIRE(tab);
    gui::LayoutRect box{};
    for (const gui::LayoutBox& b : (*host)->lastLayout()->boxes()) {
        if (b.component == *tab) {
            box = b.bounds;
        }
    }
    const Vec2 at{static_cast<f32>(box.x + box.width / 2), static_cast<f32>(box.y + box.height / 2)};
    (*host)->feed(std::vector<platform::PlatformEvent>{platform::MouseMove{at, {}},
                                                        platform::MouseButtonDown{platform::MouseButton::Left, at, 1},
                                                        platform::MouseButtonUp{platform::MouseButton::Left, at}});
    frame();
    CHECK(screen.section() == HubSection::Account);
    CHECK(screen.rowCount() == 5);
    for (usize slot = 0; slot < HubScreen::kActionSlots; ++slot) {
        CHECK_FALSE(screen.actionEnabled(slot));
    }

    // 서버 갈래 — 기록 없음
    screen.selectSection(HubSection::Servers);
    frame();
    CHECK(screen.rowCount() == 0);
    CHECK_FALSE(screen.selected());
    CHECK_FALSE(screen.actionEnabled(0));

    // F5 = 새로 고침 — 새 기록이 보인다
    REQUIRE(apps::writeServerRecord(rig.config / "servers", {"live", proc::currentProcessId(), 7777, "D:/x", "main"}));
    screen.setProbeOnRefresh(false);
    key(platform::Key::F5);
    CHECK(screen.rowCount() == 1);
    CHECK(screen.actionEnabled(0));

    CHECK_FALSE(screen.quitRequested());
    REQUIRE((*host)->setScreen(nullptr));
}

TEST_CASE("hub: 명령줄") {
    using hub::parseHubOptions;
    const auto parse = [](std::initializer_list<std::string_view> a) {
        const std::vector<std::string_view> v(a);
        return parseHubOptions(v);
    };
    auto o = parse({"--headless", "--frames", "30", "--section", "games", "--select", "2", "--action", "0", "--no-probe"});
    REQUIRE(o);
    CHECK(o->headless);
    CHECK(o->frames == u64{30});
    CHECK(o->section == "games");
    CHECK(hub::sectionIndex(*o->section) == usize{2});
    CHECK(o->select == u64{2});
    CHECK(o->action == u64{0});
    CHECK(o->noProbe);
    CHECK_FALSE(parse({"--section", "shop"}));
    CHECK_FALSE(parse({"--action", "0"})); // 헤드리스만
    CHECK_FALSE(parse({"--headless", "--action", "3"}));
    CHECK_FALSE(parse({"--theme", "pink"}));
    CHECK_FALSE(parse({"--nope"}));
    CHECK(parse({"--config-dir", "D:/cfg"})->configDir == "D:/cfg");
    CHECK(hub::hubUsage().find("--config-dir") != std::string::npos);
    // --launch-append (APP-G-01): 빈칸으로 나눈 인자들, 헤드리스만, 비면 거절
    auto la = parse({"--headless", "--launch-append", " --headless  --frames 30 "});
    REQUIRE(la);
    CHECK(la->launchAppend == std::vector<std::string>{"--headless", "--frames", "30"});
    CHECK_FALSE(parse({"--launch-append", "--headless"}));
    CHECK_FALSE(parse({"--headless", "--launch-append", "  "}));
    CHECK(hub::hubUsage().find("--launch-append") != std::string::npos);
}

} // TEST_SUITE
