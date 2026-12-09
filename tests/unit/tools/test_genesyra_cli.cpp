#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <string_view>

#include "appservices/ServerRegistry.hpp"
#include "foundation/io/FileIo.hpp"
#include "platform/process/Process.hpp"
#include "tools/genesyra/GenesyraCliOptions.hpp"

using namespace sbx;
using namespace sbx::tool;
using namespace sbx::apps;
namespace fs = std::filesystem;

TEST_SUITE("tools") {
    TEST_CASE("genesyra cli: 도움말 · 판 · 게시 (서비스 없음)") {
        CHECK(parseGenesyraCli({})->verb == GenesyraVerb::Help);
        constexpr std::array<std::string_view, 1> help{"help"};
        CHECK(parseGenesyraCli(help)->verb == GenesyraVerb::Help);
        constexpr std::array<std::string_view, 1> version{"version"};
        CHECK(parseGenesyraCli(version)->verb == GenesyraVerb::Version);
        constexpr std::array<std::string_view, 1> dashVersion{"--version"};
        CHECK(parseGenesyraCli(dashVersion)->verb == GenesyraVerb::Version);
        constexpr std::array<std::string_view, 2> versionExtra{"version", "x"};
        CHECK_FALSE(parseGenesyraCli(versionExtra).has_value());
        constexpr std::array<std::string_view, 3> publish{"publish", "MyGame", "--store"};
        CHECK(parseGenesyraCli(publish)->verb == GenesyraVerb::Publish);
        CHECK(sandboxUsage().find("server start") != std::string::npos);
    }

    TEST_CASE("genesyra cli: 플랫폼 이름은 sbx 명령으로 — create · validate · package, 그 밖은 그대로") {
        constexpr std::array<std::string_view, 4> create{"create", "MyGame", "--id", "studio.my"};
        const auto c = parseGenesyraCli(create);
        REQUIRE(c.has_value());
        CHECK(c->verb == GenesyraVerb::Forward);
        REQUIRE(c->forward.size() == 4);
        CHECK(c->forward[0] == "new");
        CHECK(c->forward[3] == "studio.my");
        constexpr std::array<std::string_view, 2> validate{"validate", "MyGame"};
        CHECK(parseGenesyraCli(validate)->forward[0] == "check");
        constexpr std::array<std::string_view, 4> package{"package", "MyGame", "--out", "a.sbpkg"};
        const auto p = parseGenesyraCli(package);
        CHECK(p->forward[0] == "build");
        CHECK(p->forward[2] == "--out");
        constexpr std::array<std::string_view, 2> doctor{"doctor", "MyGame"};
        CHECK(parseGenesyraCli(doctor)->forward[0] == "doctor");
        constexpr std::array<std::string_view, 1> helpSbx{"help-sbx"};
        CHECK(parseGenesyraCli(helpSbx)->forward[0] == "--help");
    }

    TEST_CASE("genesyra cli: open · run — 대상 하나, --ide 는 open 만, -- 뒤는 그대로") {
        constexpr std::array<std::string_view, 3> open{"open", "MyGame", "--ide"};
        const auto o = parseGenesyraCli(open);
        REQUIRE(o.has_value());
        CHECK(o->verb == GenesyraVerb::Open);
        CHECK(o->target == "MyGame");
        CHECK(o->ide);
        constexpr std::array<std::string_view, 3> runIde{"run", "MyGame", "--ide"};
        CHECK_FALSE(parseGenesyraCli(runIde).has_value());
        constexpr std::array<std::string_view, 6> run{"run", "g.sbpkg", "--dry-run", "--", "--name", "Ann"};
        const auto r = parseGenesyraCli(run);
        REQUIRE(r.has_value());
        CHECK(r->verb == GenesyraVerb::Run);
        CHECK(r->dryRun);
        REQUIRE(r->extra.size() == 2);
        CHECK(r->extra[0] == "--name");
        constexpr std::array<std::string_view, 1> noTarget{"run"};
        CHECK_FALSE(parseGenesyraCli(noTarget).has_value());
        constexpr std::array<std::string_view, 3> twoTargets{"open", "a", "b"};
        CHECK_FALSE(parseGenesyraCli(twoTargets).has_value());
    }

    TEST_CASE("genesyra cli: server start · stop · list") {
        constexpr std::array<std::string_view, 7> start{"server", "start", "MyGame", "--name", "dev-1", "--port", "0"};
        const auto s = parseGenesyraCli(start);
        REQUIRE(s.has_value());
        CHECK(s->verb == GenesyraVerb::ServerStart);
        CHECK(s->name == "dev-1");
        CHECK(s->port == 0);
        constexpr std::array<std::string_view, 3> defaults{"server", "start", "MyGame"};
        const auto d = parseGenesyraCli(defaults);
        CHECK(d->name == "default");
        CHECK(d->port == kSandboxDefaultPort);
        constexpr std::array<std::string_view, 5> badName{"server", "start", "MyGame", "--name", "../x"};
        CHECK_FALSE(parseGenesyraCli(badName).has_value());
        constexpr std::array<std::string_view, 5> badPort{"server", "start", "MyGame", "--port", "70000"};
        CHECK_FALSE(parseGenesyraCli(badPort).has_value());
        constexpr std::array<std::string_view, 3> stop{"server", "stop", "dev-1"};
        CHECK(parseGenesyraCli(stop)->name == "dev-1");
        constexpr std::array<std::string_view, 2> stopDefault{"server", "stop"};
        CHECK(parseGenesyraCli(stopDefault)->name == "default");
        constexpr std::array<std::string_view, 2> list{"server", "list"};
        CHECK(parseGenesyraCli(list)->verb == GenesyraVerb::ServerList);
        constexpr std::array<std::string_view, 2> unknown{"server", "restart"};
        CHECK_FALSE(parseGenesyraCli(unknown).has_value());
        CHECK(isValidServerName("a_B-9"));
        CHECK_FALSE(isValidServerName(""));
        CHECK_FALSE(isValidServerName("a b"));
        CHECK_FALSE(isValidServerName(std::string(33, 'a')));
    }

    TEST_CASE("genesyra server 기록: 쓰기 · 읽기 · 목록 · 준비 파일 · 지우기") {
        const fs::path dir = fs::temp_directory_path() / "sbx-tests" / "sandbox_servers";
        std::error_code ec;
        fs::remove_all(dir, ec);
        const ServerRecord rec{"dev", 4242, 7777, "D:/Games/한글 게임", "Minimal"};
        REQUIRE(writeServerRecord(dir, rec).has_value());
        REQUIRE(writeServerRecord(dir, ServerRecord{"alpha", 7, 0, "x", ""}).has_value());
        const auto back = readServerRecord(dir, "dev");
        REQUIRE(back.has_value());
        CHECK(back->pid == 4242);
        CHECK(back->port == 7777);
        CHECK(back->target == "D:/Games/한글 게임");
        CHECK(back->world == "Minimal");
        const auto all = listServerRecords(dir);
        REQUIRE(all.size() == 2);
        CHECK(all[0].name == "alpha"); // 이름 순
        CHECK_FALSE(readServerRecord(dir, "missing").has_value());

        CHECK_FALSE(readServerReady(serverReadyPath(dir, "dev")).has_value());
        REQUIRE(io::writeFileAtomic(serverReadyPath(dir, "dev"), R"({"port": 51234, "world": "Minimal"})").has_value());
        const auto ready = readServerReady(serverReadyPath(dir, "dev"));
        REQUIRE(ready.has_value());
        CHECK(ready->port == 51234);
        CHECK(ready->world == "Minimal");
        REQUIRE(io::writeFileAtomic(serverReadyPath(dir, "dev"), "{not json").has_value());
        CHECK_FALSE(readServerReady(serverReadyPath(dir, "dev")).has_value());

        removeServerFiles(dir, "dev");
        CHECK_FALSE(fs::exists(serverRecordPath(dir, "dev")));
        CHECK_FALSE(fs::exists(serverReadyPath(dir, "dev")));
        CHECK(listServerRecords(dir).size() == 1);
        fs::remove_all(dir, ec);
    }

    TEST_CASE("proc::processAlive — 지금 프로세스는 살아 있고, pid 0 은 아니다") {
        const auto self = proc::currentProcessId();
        CHECK(self != 0);
        CHECK(proc::processAlive(self));
        CHECK_FALSE(proc::processAlive(0));
    }
}
