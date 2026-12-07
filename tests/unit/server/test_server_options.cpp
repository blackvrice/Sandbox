#include <doctest/doctest.h>

#include <array>
#include <string_view>

#include "apps/server/ServerOptions.hpp"

using sbx::server::parseServerOptions;

TEST_SUITE("server") {

    TEST_CASE("server options: empty args parse to defaults") {
        const auto r = parseServerOptions({});
        REQUIRE(r.has_value());
        CHECK_FALSE(r->showHelp);
        CHECK_FALSE(r->showVersion);
        CHECK_FALSE(r->logLevel.has_value());
    }

    TEST_CASE("server options: flags are recognised") {
        constexpr std::array<std::string_view, 4> args{"--version", "-h", "--log-level", "debug"};
        const auto r = parseServerOptions(args);
        REQUIRE(r.has_value());
        CHECK(r->showVersion);
        CHECK(r->showHelp);
        CHECK(r->logLevel == sbx::log::Level::Debug);
    }

    TEST_CASE("server options: unknown option is an error") {
        constexpr std::array<std::string_view, 1> args{"--world"};
        const auto r = parseServerOptions(args);
        REQUIRE_FALSE(r.has_value());
        CHECK(r.error().code == sbx::ErrorCode::InvalidArgument);
    }

    TEST_CASE("server options: log level requires a valid value") {
        constexpr std::array<std::string_view, 1> missing{"--log-level"};
        CHECK_FALSE(parseServerOptions(missing).has_value());
        constexpr std::array<std::string_view, 2> bad{"--log-level", "loud"};
        CHECK_FALSE(parseServerOptions(bad).has_value());
    }

    TEST_CASE("server options: headless scenario run") {
        constexpr std::array<std::string_view, 7> args{"--scenario", "random_walk_1k", "--ticks", "90", "--seed",
                                                       "7",          "--realtime"};
        const auto r = parseServerOptions(args);
        REQUIRE(r.has_value());
        CHECK(r->scenario == "random_walk_1k");
        CHECK(r->ticks == 90u);
        CHECK(r->seed == 7u);
        CHECK(r->realtime);
        constexpr std::array<std::string_view, 4> root{"--scenario", "eco_lifecycle", "--content-root", "/c"};
        CHECK(parseServerOptions(root)->contentRoot == "/c");
    }

    TEST_CASE("server options: scenario numbers are validated and --ticks needs --scenario") {
        constexpr std::array<std::string_view, 4> neg{"--scenario", "x", "--ticks", "-1"};
        CHECK_FALSE(parseServerOptions(neg).has_value());
        constexpr std::array<std::string_view, 2> alone{"--ticks", "10"};
        CHECK_FALSE(parseServerOptions(alone).has_value());
    }

    TEST_CASE("server options: network world server (Phase 9)") {
        constexpr std::array<std::string_view, 15> args{
            "--world",        "ecosystem_small", "--port",    "0", "--bind",  "127.0.0.1", "--max-clients", "4",
            "--default-role", "admin",           "--threads", "2", "--ticks", "300",       "--exit"};
        const auto r = parseServerOptions(args);
        REQUIRE(r.has_value());
        CHECK(r->world == "ecosystem_small");
        CHECK(r->port == 0);
        CHECK(r->bind == "127.0.0.1");
        CHECK(r->maxClients == 4u);
        CHECK(r->defaultRole == "admin");
        CHECK(r->threads == 2u);
        CHECK(r->ticks == 300u);
        CHECK(r->exitAtTicks);
        CHECK(r->snapshotKBps == 256u);
        constexpr std::array<std::string_view, 4> kbps{"--world", "w", "--snapshot-kbps", "0"};
        CHECK(parseServerOptions(kbps)->snapshotKBps == 0u);

        constexpr std::array<std::string_view, 2> plain{"--world", "w"};
        CHECK(parseServerOptions(plain)->port == sbx::server::kDefaultPort);
        constexpr std::array<std::string_view, 4> ticksOnly{"--world", "w", "--ticks", "10"};
        CHECK_FALSE(parseServerOptions(ticksOnly).has_value()); // --exit 없이
        constexpr std::array<std::string_view, 3> exitOnly{"--world", "w", "--exit"};
        CHECK_FALSE(parseServerOptions(exitOnly).has_value());
        constexpr std::array<std::string_view, 4> both{"--world", "w", "--scenario", "s"};
        CHECK_FALSE(parseServerOptions(both).has_value());
        constexpr std::array<std::string_view, 4> port{"--world", "w", "--port", "70000"};
        CHECK_FALSE(parseServerOptions(port).has_value());
        constexpr std::array<std::string_view, 4> role{"--world", "w", "--default-role", "god"};
        CHECK_FALSE(parseServerOptions(role).has_value());
        constexpr std::array<std::string_view, 3> scenarioExit{"--scenario", "s", "--exit"};
        CHECK_FALSE(parseServerOptions(scenarioExit).has_value());
    }

    TEST_CASE("server options: --owner-key (12C)") {
        constexpr std::array<std::string_view, 4> ok{"--world", "w", "--owner-key", "비밀"};
        CHECK(parseServerOptions(ok)->ownerKey == "비밀");
        constexpr std::array<std::string_view, 2> none{"--world", "w"};
        CHECK(parseServerOptions(none)->ownerKey.empty());
        constexpr std::array<std::string_view, 4> scenario{"--scenario", "s", "--owner-key", "k"};
        CHECK_FALSE(parseServerOptions(scenario).has_value());
        const std::string longKey(65, 'k');
        const std::array<std::string_view, 4> tooLong{"--world", "w", "--owner-key", longKey};
        CHECK_FALSE(parseServerOptions(tooLong).has_value());
    }

    TEST_CASE("server options: --saves (12D)") {
        constexpr std::array<std::string_view, 2> none{"--world", "w"};
        CHECK(parseServerOptions(none)->saves == "saves");
        constexpr std::array<std::string_view, 4> ok{"--world", "w", "--saves", "D:/worlds"};
        CHECK(parseServerOptions(ok)->saves == "D:/worlds");
        constexpr std::array<std::string_view, 4> scenario{"--scenario", "s", "--saves", "x"};
        CHECK_FALSE(parseServerOptions(scenario).has_value());
        constexpr std::array<std::string_view, 4> empty{"--world", "w", "--saves", ""};
        CHECK_FALSE(parseServerOptions(empty).has_value());
        CHECK(sbx::server::serverUsage().find("--saves") != std::string::npos);
    }

    TEST_CASE("server options: --start-game (v0.2 M2-T3)") {
        constexpr std::array<std::string_view, 2> none{"--world", "w"};
        CHECK_FALSE(parseServerOptions(none)->startGame);
        constexpr std::array<std::string_view, 3> ok{"--world", "w", "--start-game"};
        CHECK(parseServerOptions(ok)->startGame);
        constexpr std::array<std::string_view, 3> scenario{"--scenario", "s", "--start-game"};
        CHECK_FALSE(parseServerOptions(scenario).has_value());
        CHECK(sbx::server::serverUsage().find("--start-game") != std::string::npos);
    }

    TEST_CASE("server options: --script (v0.2 M6-T1) — --world 와, --start-game 과는 같이 쓰지 않는다") {
        constexpr std::array<std::string_view, 4> ok{"--world", "samples/x", "--script", "p.json"};
        const auto r = parseServerOptions(ok);
        REQUIRE(r.has_value());
        CHECK(r->script == "p.json");
        constexpr std::array<std::string_view, 2> alone{"--script", "p.json"};
        CHECK_FALSE(parseServerOptions(alone).has_value());
        constexpr std::array<std::string_view, 5> both{"--world", "w", "--script", "p.json", "--start-game"};
        CHECK_FALSE(parseServerOptions(both).has_value());
        CHECK(sbx::server::serverUsage().find("--script") != std::string::npos);
    }

    TEST_CASE("server options: --crash-test 는 시험 훅 구성에만 (ADR-0216)") {
        const std::vector<std::string_view> args{"--crash-test"};
        const auto o = parseServerOptions(args);
#if SBX_TEST_HOOKS
        REQUIRE(o.has_value());
        CHECK(o->crashTest);
        CHECK(sbx::server::serverUsage().find("--crash-test") != std::string::npos);
#else
        CHECK_FALSE(o.has_value()); // 배포 구성 — 모르는 옵션
        CHECK(sbx::server::serverUsage().find("--crash-test") == std::string::npos);
#endif
    }

    TEST_CASE("server options: --ready-file · --stop-file (APP-E-03 — genesyra server) 는 --world 와") {
        constexpr std::array<std::string_view, 6> ok{"--world", "w", "--ready-file", "r.json", "--stop-file", "s.stop"};
        const auto o = parseServerOptions(ok);
        REQUIRE(o.has_value());
        CHECK(o->readyFile == "r.json");
        CHECK(o->stopFile == "s.stop");
        constexpr std::array<std::string_view, 4> noWorld{"--scenario", "random_walk_1k", "--stop-file", "s"};
        CHECK_FALSE(parseServerOptions(noWorld).has_value());
        constexpr std::array<std::string_view, 4> empty{"--world", "w", "--ready-file", ""};
        CHECK_FALSE(parseServerOptions(empty).has_value());
        CHECK(sbx::server::serverUsage().find("--stop-file") != std::string::npos);
    }

} // TEST_SUITE
