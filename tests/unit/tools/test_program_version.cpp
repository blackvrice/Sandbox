// APP-F-02 (ADR-0265): 기계가 읽는 프로그램 판 (--version-json) · 판이 섞인 설치의 호환 검사 · 명령줄.
#include <doctest/doctest.h>

#include <array>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "apps/client/ClientOptions.hpp"
#include "apps/hub/HubOptions.hpp"
#include "apps/server/ServerOptions.hpp"
#include "appservices/ProgramCatalog.hpp"
#include "core/simulation/SimVersion.hpp"
#include "core/version/ProgramVersion.hpp"
#include "foundation/BuildInfo.hpp"
#include "tools/genesyra/GenesyraCliOptions.hpp"
#include "tools/sbx/SbxOptions.hpp"

using namespace sbx;
using namespace sbx::apps;

namespace {

ProgramVersionInfo infoOf(std::string_view program, std::string_view version, u32 protocol, u32 sim = sim::kSimVersion) {
    const version::FormatVersion extra[] = {{"protocol", protocol, protocol}, {"sim", sim, sim}};
    nlohmann::json j = nlohmann::json::parse(version::programVersionJson(program, extra));
    j["version"] = std::string(version);
    auto parsed = parseProgramVersion(j.dump());
    REQUIRE(parsed.has_value());
    return *parsed;
}

} // namespace

TEST_SUITE("tools") {
    TEST_CASE("program version: --version-json 한 줄 — 판 · 커밋 · Core 의 형식 판, extra 는 더하거나 이긴다") {
        const std::string text = version::programVersionJson("GenesyraServer");
        CHECK(text.find('\n') == std::string::npos);
        const nlohmann::json j = nlohmann::json::parse(text);
        CHECK(j["schema"] == version::kProgramVersionSchema);
        CHECK(j["program"] == "GenesyraServer");
        CHECK(j["version"] == std::string(build::kVersionString));
        CHECK(j["commit"] == std::string(build::kGitCommit));
        CHECK(j["formats"]["sim"] == sim::kSimVersion);
        CHECK(j["formats"]["package"]["min"].get<u32>() <= j["formats"]["package"]["max"].get<u32>());
        for (const version::FormatVersion& f : version::coreFormatVersions()) {
            CHECK(j["formats"].contains(std::string(f.key)));
        }
        CHECK_FALSE(j["formats"].contains("protocol")); // Core 는 네트워크를 모른다

        const version::FormatVersion extra[] = {{"protocol", 7, 7}, {"sim", 99, 99}};
        const nlohmann::json withExtra = nlohmann::json::parse(version::programVersionJson("GenesyraClient", extra));
        CHECK(withExtra["formats"]["protocol"] == 7);
        CHECK(withExtra["formats"]["sim"] == 99);
    }

    TEST_CASE("program version: 읽기 — 사람이 읽는 줄, 틀린 입력은 거절") {
        auto info = parseProgramVersion(version::programVersionJson("sbx") + "\r\n");
        REQUIRE(info.has_value());
        CHECK(info->program == "sbx");
        CHECK(info->json.back() == '}');
        CHECK_FALSE(info->formats.empty());
        CHECK(versionLineOf(*info) == std::format("sbx {} (commit {}, {}, {})", build::kVersionString, build::kGitCommit,
                                                  build::kSystemName, build::kCompilerId));
        CHECK_FALSE(parseProgramVersion("sbx 0.7.0").has_value());
        CHECK_FALSE(parseProgramVersion("[1,2]").has_value());
        CHECK_FALSE(parseProgramVersion(R"({"version":"1.0.0"})").has_value());
    }

    TEST_CASE("program version: 호환 — 같은 빌드는 그대로, 형식이 다르면 오류, 판 · 커밋만 다르면 참고") {
        const std::vector same{infoOf("GenesyraClient", "0.7.0", 22), infoOf("GenesyraServer", "0.7.0", 22)};
        const CompatReport ok = checkCompatibility(same);
        CHECK(ok.compatible());
        CHECK(ok.notes.empty());

        const std::vector protocol{infoOf("GenesyraClient", "0.7.0", 22), infoOf("GenesyraServer", "0.6.0", 21)};
        const CompatReport bad = checkCompatibility(protocol);
        CHECK_FALSE(bad.compatible());
        REQUIRE(bad.errors.size() == 1);
        CHECK(bad.errors[0] == "형식 판이 다르다 — protocol: 21 (GenesyraServer) · 22 (GenesyraClient)");
        REQUIRE(bad.notes.size() == 1);
        CHECK(bad.notes[0].starts_with("판이 섞였다"));

        // 판은 다르지만 형식이 같다 — 같이 돈다 (참고만)
        const std::vector versions{infoOf("GenesyraClient", "0.7.0", 22), infoOf("GenesyraServer", "0.7.1", 22)};
        const CompatReport mixed = checkCompatibility(versions);
        CHECK(mixed.compatible());
        CHECK(mixed.notes.size() == 1);

        // 형식이 둘 다르면 오류 둘 (키 차례)
        const std::vector two{infoOf("GenesyraClient", "0.7.0", 22, 4), infoOf("GenesyraServer", "0.7.0", 21, 5)};
        const CompatReport twoBad = checkCompatibility(two);
        REQUIRE(twoBad.errors.size() == 2);
        CHECK(twoBad.errors[0].starts_with("형식 판이 다르다 — protocol"));
        CHECK(twoBad.errors[1].starts_with("형식 판이 다르다 — sim"));

        // 한 프로그램만 아는 형식 (Hub 에는 protocol 이 없다) 은 비교하지 않는다 · 판을 모르는 옛 빌드는 참고
        auto hub = parseProgramVersion(version::programVersionJson("GenesyraHub"));
        REQUIRE(hub.has_value());
        const std::vector<ProgramVersionInfo> partial{*hub, infoOf("GenesyraServer", std::string(build::kVersionString), 22)};
        const std::vector<std::string> unknown{"GenesyraIDE"};
        const CompatReport withUnknown = checkCompatibility(partial, unknown);
        CHECK(withUnknown.compatible());
        REQUIRE(withUnknown.notes.size() == 1);
        CHECK(withUnknown.notes[0] == "GenesyraIDE 의 형식 판을 알 수 없다 (--version-json 이 없는 옛 빌드)");
    }

    TEST_CASE("program version: 설치 목록의 검사 — 없는 프로그램은 빼고, info 가 없으면 모름") {
        std::vector<InstalledProgram> programs(3);
        programs[0].name = "GenesyraClient";
        programs[0].present = true;
        programs[0].info = infoOf("GenesyraClient", "0.7.0", 22);
        programs[1].name = "GenesyraServer";
        programs[1].present = false; // 없다 — 비교하지 않는다
        programs[2].name = "sbx";
        programs[2].present = true; // 옛 빌드
        const CompatReport r = checkCompatibility(programs);
        CHECK(r.compatible());
        REQUIRE(r.notes.size() == 1);
        CHECK(r.notes[0].starts_with("sbx 의 형식 판을 알 수 없다"));
    }

    TEST_CASE("program version: 명령줄 — 프로그램마다 --version-json, genesyra version --json") {
        constexpr std::array<std::string_view, 1> vj{"--version-json"};
        CHECK(client::parseClientOptions(vj)->showVersionJson);
        CHECK(hub::parseHubOptions(vj)->showVersionJson);
        CHECK(server::parseServerOptions(vj)->showVersionJson);
        CHECK(tool::parseSbxOptions(vj)->command == tool::SbxCommand::VersionJson);
        CHECK(tool::parseGenesyraCli(vj)->verb == tool::GenesyraVerb::VersionJson);

        constexpr std::array<std::string_view, 2> versionJson{"version", "--json"};
        const auto o = tool::parseGenesyraCli(versionJson);
        REQUIRE(o.has_value());
        CHECK(o->verb == tool::GenesyraVerb::Version);
        CHECK(o->json);
        constexpr std::array<std::string_view, 1> plain{"version"};
        CHECK_FALSE(tool::parseGenesyraCli(plain)->json);
        constexpr std::array<std::string_view, 2> dashJson{"--version", "--json"}; // --version 은 사람이 읽는 판만
        CHECK_FALSE(tool::parseGenesyraCli(dashJson).has_value());
        constexpr std::array<std::string_view, 2> vjExtra{"--version-json", "x"};
        CHECK_FALSE(tool::parseGenesyraCli(vjExtra).has_value());
    }
}
