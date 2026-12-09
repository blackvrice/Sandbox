// GenesyraServer 진입점. 창·GPU·오디오 없이 실행된다 (docs/01-ARCHITECTURE.md 4장).
//   --world    네트워크 서버 (Phase 9): ServerHost(Simulation 스레드 + Net IO 스레드) + ENet
//   --scenario 헤드리스 시나리오 (Phase 3): 이 스레드에서 최대 속도 또는 30 Hz
#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "apps/server/ServerOptions.hpp"
#include "core/components/RegisterCoreComponents.hpp"
#include "core/game/GameRules.hpp"
#include "core/replay/WorldHash.hpp"
#include "core/scenarios/PlayScript.hpp"
#include "core/scenarios/Scenario.hpp"
#include "core/scenarios/WorldSource.hpp"
#include "core/script/ScriptSystemAdapter.hpp"
#include "core/simulation/SimConstants.hpp"
#include "core/version/ProgramVersion.hpp"
#include "foundation/BuildInfo.hpp"
#include "foundation/diag/Report.hpp"
#include "foundation/io/AppPaths.hpp"
#include "foundation/io/Console.hpp"
#include "foundation/io/FileIo.hpp"
#include "foundation/job/JobSystem.hpp"
#include "foundation/log/Log.hpp"
#include "network/server/ServerHost.hpp"
#include "network/transport/EnetTransport.hpp"
#include "network/transport/SimulatedTransport.hpp"
#include "platform/crash/CrashHandler.hpp"

namespace {

// 종료 코드: 0 정상, 1 아직 구현되지 않은 동작 또는 실행 오류, 2 잘못된 인자
constexpr int kExitOk = 0;
constexpr int kExitNotImplemented = 1;
constexpr int kExitBadArgs = 2;

// 최대 몇 틱까지 밀린 것을 연속 실행으로 따라잡는가 (docs/03-SIMULATION.md 3장)
constexpr int kMaxCatchUpTicks = 3;

std::atomic<bool> g_interrupted{false};

// 옵션의 UTF-8 경로 → path (Windows 의 path(std::string) 은 ANSI 코드 페이지로 읽는다 — 한글 사용자 폴더)
std::filesystem::path pathOfUtf8(const std::string& s) {
    return std::filesystem::path(std::u8string(s.begin(), s.end()));
}

extern "C" void onInterrupt(int) {
    g_interrupted.store(true);
}

std::filesystem::path contentRootOf(const sbx::server::ServerOptions& opts) {
    // 배포 묶음이면 실행 파일 옆 content/ (v0.5 M1-T4), 개발 빌드면 저장소의 content/
    return opts.contentRoot.empty() ? sbx::io::dataDir("content", SBX_DEFAULT_CONTENT_DIR)
                                    : std::filesystem::path(opts.contentRoot);
}

// Phase 3 헤드리스 실행 (네트워크 없음)
int runScenario(const sbx::server::ServerOptions& opts) {
    using Clock = std::chrono::steady_clock;
    sbx::ecs::ComponentCatalog catalog;
    if (auto r = sbx::comp::registerCoreComponents(catalog); !r) {
        sbx::log::error("server", "{}", r.error().describe());
        return kExitNotImplemented;
    }
    auto sc = sbx::scenario::makeScenario(*opts.scenario);
    if (sc == nullptr) {
        sbx::log::error("server", "알 수 없는 시나리오 '{}'", *opts.scenario);
        return kExitBadArgs;
    }
    const sbx::sim::Tick ticks = opts.ticks.value_or(sc->defaultTicks());
    auto contentDb = sbx::scenario::loadScenarioContent(*sc, contentRootOf(opts), catalog);
    if (!contentDb) {
        sbx::log::error("server", "{}", contentDb.error().describe());
        return kExitBadArgs;
    }
    sbx::scenario::ScenarioRunner runner(catalog, *contentDb, std::move(sc), opts.seed);
    sbx::log::info("server", "시나리오 {} seed {} ticks {}{}", *opts.scenario, opts.seed, ticks,
                   opts.realtime ? " (realtime)" : "");

    const auto start = Clock::now();
    auto next = start;
    double busyNs = 0;
    double maxNs = 0;
    std::uint64_t overruns = 0;
    std::uint32_t stalled = 0;
    while (runner.world().currentTick() < ticks) {
        if (opts.realtime) {
            const auto interval = std::chrono::nanoseconds(runner.world().clock().tickIntervalNanos());
            next += interval;
            const auto now = Clock::now();
            if (now < next) {
                std::this_thread::sleep_until(next);
            } else if (now - next > interval * kMaxCatchUpTicks) {
                // 너무 밀렸다: 조용히 틱을 버리지 않고, 기준점을 다시 잡고 기록한다
                ++overruns;
                next = now;
            }
        }
        const auto before = runner.world().currentTick();
        const auto t0 = Clock::now();
        runner.step();
        const auto ns =
            static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - t0).count());
        busyNs += ns;
        maxNs = ns > maxNs ? ns : maxNs;
        stalled = runner.world().currentTick() == before ? stalled + 1 : 0;
        if (stalled > sbx::scenario::ScenarioRunner::kMaxStalledSteps) {
            sbx::log::error("server", "tick {} 에서 일시정지가 풀리지 않습니다", before);
            return kExitNotImplemented;
        }
    }
    const double wallMs =
        static_cast<double>(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count()) / 1e3;
    const auto hash = runner.world().worldHash();
    if (!hash) {
        sbx::log::error("server", "{}", hash.error().describe());
        return kExitNotImplemented;
    }
    const double ticksDone = static_cast<double>(runner.world().currentTick());
    std::printf("tick %llu hash %s entities %zu  avg tick %.3f ms  max %.3f ms  wall %.1f ms  overruns %llu\n",
                static_cast<unsigned long long>(runner.world().currentTick()), sbx::replay::formatHash(*hash).c_str(),
                runner.world().registry().aliveCount(), ticksDone > 0 ? busyNs / ticksDone / 1e6 : 0.0, maxNs / 1e6,
                wallMs, static_cast<unsigned long long>(overruns));
    return kExitOk;
}

// Phase 9 네트워크 서버
int runWorldServer(const sbx::server::ServerOptions& opts) {
    sbx::ecs::ComponentCatalog catalog;
    if (auto r = sbx::comp::registerCoreComponents(catalog); !r) {
        sbx::log::error("server", "{}", r.error().describe());
        return kExitNotImplemented;
    }
    sbx::log::info("server", "콘텐츠 루트 {}", contentRootOf(opts).generic_string());
    auto world = sbx::scenario::openWorldSource(*opts.world, contentRootOf(opts), opts.seed, catalog);
    if (!world) {
        sbx::log::error("server", "{}", world.error().describe());
        return kExitBadArgs;
    }
    for (const auto& warning : world->warnings) {
        sbx::log::warn("server", "{}: {}", world->game ? "프로젝트" : "세이브", warning);
    }
    if (world->game) {
        sbx::log::info("server", "게임 프로젝트 {} {} \"{}\" — 팩 {} 개, 시작 월드 {}", world->game->gameId,
                       world->game->version.toString(), world->game->name, world->packs.size(),
                       world->game->entryWorld);
    }
    if (world->package) {
        sbx::log::info("server", "게임 패키지 digest sha256:{} — 파일 {} 개 (검증함)", world->package->digest,
                       world->package->files.size());
    }
    // 충돌 보고 묶음의 문맥 (v0.5 M1-T2) — 어떤 게임 · 패키지 · 팩이었나
    if (world->game) {
        sbx::crash::setContext("game", world->game->gameId + " " + world->game->version.toString());
    }
    if (world->package) {
        sbx::crash::setContext("package", "sha256:" + world->package->digest);
    }
    std::string packs;
    for (const std::string& p : world->packs) {
        packs += (packs.empty() ? "" : ", ") + p;
    }
    sbx::crash::setContext("packs", packs.empty() ? std::string("(내장)") : packs);
#if SBX_TEST_HOOKS
    if (opts.crashTest) { // 시험 훅 (ADR-0216)
        sbx::crash::crashForTest();
    }
#endif
    const unsigned hc = std::thread::hardware_concurrency();
    const sbx::u32 workers = opts.threads.value_or(std::clamp(hc > 2 ? hc - 2 : 1u, 1u, 4u));
    sbx::JobSystem jobs(workers);
    world->runner->world().setJobSystem(&jobs);

    auto enet = sbx::net::EnetTransport::create();
    if (!enet) {
        sbx::log::error("server", "{}", enet.error().describe());
        return kExitNotImplemented;
    }
    std::unique_ptr<sbx::net::INetworkTransport> transport = std::move(*enet);
    if (opts.netSim) { // 지연 · 손실 흉내 (v0.8 ST-06-9) — 서버가 보내는 쪽
        sbx::log::info("server", "네트워크 흉내: {}", sbx::net::describeSimulatedLink(*opts.netSim));
        transport = sbx::net::wrapSimulated(std::move(transport), *opts.netSim);
    }
    sbx::net::ServerHostDesc desc;
    desc.worldName = world->name;
    desc.maxClients = opts.maxClients;
    desc.defaultRole = sbx::net::parseRole(opts.defaultRole).value_or(sbx::net::Role::Editor);
    desc.ownerKey = opts.ownerKey;
    // 게임 프로젝트면 세이브 폴더 기본값 = <프로젝트>/worlds (v0.2 M1-T5, ADR-0044 — "월드" 창 저장이 프로젝트의 월드),
    // 패키지면 <패키지 폴더>/<이름>-saves (v0.2 M5-T2 — 풀어 둔 캐시가 아니다)
    desc.savesRoot = !world->game || opts.savesGiven ? std::filesystem::path(opts.saves)
                     : world->package                ? sbx::package::packageSavesRoot(*opts.world)
                                                     : sbx::project::projectSavesRoot(*opts.world);
    if (world->game && !opts.savesGiven) {
        sbx::log::info("server", "세이브 폴더: {} ({})", sbx::io::displayPath(desc.savesRoot),
                       world->package ? "패키지 옆" : "프로젝트의 worlds/");
    }
    desc.buildId = sbx::net::localBuildId();
    desc.packs = world->packs;
    desc.presentationDigest = world->presentationDigest;
    if (world->game) {
        sbx::net::setGameProject(desc, *world->game, world->projectDir, world->runner->world().content());
        desc.packageDigest = world->package ? world->package->digest : std::string();
    }
    // 게임 진행 (v0.2 M2-T3): 모드가 있으면 세션은 Lobby — admin 이 "게임" 창에서 (또는 --start-game) 시작한다
    if (!desc.gameMode.empty()) {
        auto& w = world->runner->world();
        if (opts.startGame) {
            w.enqueue(sbx::cmd::SimCommand{sbx::cmd::CommandHeader{w.currentTick() + 1, sbx::cmd::kServerIssuer, 1},
                                           sbx::cmd::GameControl{sbx::cmd::GameControlOp::Start}});
        }
        sbx::log::info("server", "게임 모드 {} — {}", desc.gameMode,
                       opts.startGame ? "바로 시작 (--start-game)" : "Lobby (admin 이 시작)");
    } else if (opts.startGame) {
        sbx::log::error("server", "--start-game: 게임 모드가 있는 프로젝트가 아닙니다");
        return kExitBadArgs;
    }
    desc.mode = sbx::net::ServerMode::Threaded;
    desc.stopAtTick = opts.exitAtTicks ? *opts.ticks : 0;
    // --exit 는 게임이 끝나도 끝낸다 (Finished 는 틱을 멈춘다 — v0.2 M6-T1)
    desc.stopWhenGameFinished = opts.exitAtTicks;
    // 자동 플레이 스크립트 (v0.2 M6-T1, ADR-0055): 서버 러너의 시나리오로 — 로컬 플레이와 같은 단계에 같은 명령
    std::optional<sbx::scenario::PlayScript> script;
    if (opts.script) {
        auto loaded = sbx::scenario::loadPlayScript(*opts.script);
        if (!loaded) {
            sbx::log::error("server", "{}", loaded.error().describe());
            return kExitBadArgs;
        }
        script = std::move(*loaded);
        desc.stopWhenGameFinished = true;
        if (script->maxTicks != 0 && !opts.exitAtTicks) {
            desc.stopAtTick = world->runner->world().currentTick() + script->maxTicks;
        }
        sbx::log::info("server", "자동 플레이 '{}' — 명령 {} 개, 최대 {} 틱", script->name, script->steps.size(),
                       script->maxTicks);
        sbx::scenario::attachPlayScript(*world->runner, *script);
    }
    desc.snapshotBytesPerSecond = static_cast<sbx::usize>(opts.snapshotKBps) * 1024;
    desc.recordName = opts.record; // v0.8 M5-T3 — 첫 틱부터 기록 (멈추면 replay.sbxr)
    sbx::net::ServerHost host(*transport, std::move(world->runner), desc);
    if (auto r = host.start({opts.bind, opts.port}); !r) {
        sbx::log::error("server", "{}", r.error().describe());
        return kExitNotImplemented;
    }
    // 실제 포트 (--port 0 이면 OS 가 고른 것) — 스크립트가 읽을 수 있게 표준 출력에
    std::printf("listening udp %s:%u world %s workers %u\n", opts.bind.empty() ? "*" : opts.bind.c_str(),
                static_cast<unsigned>(host.boundPort()), desc.worldName.c_str(), static_cast<unsigned>(workers));
    std::fflush(stdout);
    // 분리 실행 (genesyra server start — APP-E-03): 준비 파일 = 실제 포트 · 월드. 원자적으로 (읽는 쪽이 반쯤 쓴 파일을 보지 않게)
    const std::filesystem::path readyFile = opts.readyFile.empty() ? std::filesystem::path() : pathOfUtf8(opts.readyFile);
    const std::filesystem::path stopFile = opts.stopFile.empty() ? std::filesystem::path() : pathOfUtf8(opts.stopFile);
    if (!readyFile.empty()) {
        const nlohmann::json ready = {{"port", host.boundPort()}, {"world", desc.worldName}};
        if (auto w = sbx::io::writeFileAtomic(readyFile, ready.dump() + "\n"); !w) {
            sbx::log::error("server", "준비 파일: {}", w.error().describe());
        }
    }
    std::signal(SIGINT, onInterrupt);
    std::signal(SIGTERM, onInterrupt);
#ifdef SIGPIPE
    // 표준 출력이 닫힌 파이프여도(예: CTest 의 파이프 끝 프로세스가 먼저 끝남) 서버가 죽지 않게
    std::signal(SIGPIPE, SIG_IGN);
#endif

    auto lastReport = std::chrono::steady_clock::now();
    bool stopRequested = false;
    while (!g_interrupted.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        const auto s = host.stats();
        if (s.reachedStopTick) {
            break;
        }
        std::error_code stopEc;
        if (!stopFile.empty() && std::filesystem::exists(stopFile, stopEc)) {
            stopRequested = true; // genesyra server stop — 창 없는 프로세스엔 Ctrl+C 를 보낼 수 없다 (Windows)
            break;
        }
        if (std::chrono::steady_clock::now() - lastReport > std::chrono::seconds(10)) {
            lastReport = std::chrono::steady_clock::now();
            sbx::log::info("server", "tick {} · 접속 {} · 명령 수락 {} · 거절 {}{}", s.tick, s.clients,
                           s.commandsAccepted, s.commandsRejected, s.paused ? " · 일시정지" : "");
        }
    }
    if (g_interrupted.load() || stopRequested) {
        sbx::log::info("server", "{} — 접속자에게 서버 종료를 알립니다", stopRequested ? "멈춤 파일" : "중단 요청");
    }
    host.stop();
    {
        std::error_code ec; // 다음 start 가 옛 준비 · 멈춤 파일을 보지 않게
        if (!readyFile.empty()) {
            std::filesystem::remove(readyFile, ec);
        }
        if (!stopFile.empty()) {
            std::filesystem::remove(stopFile, ec);
        }
    }
    const auto s = host.stats();
    const auto hash = host.world().worldHash();
    if (!hash) {
        sbx::log::error("server", "{}", hash.error().describe());
        return kExitNotImplemented;
    }
    std::printf("tick %llu hash %s entities %zu  accepted %llu  rejected %llu  overruns %llu  replication %.2f ms\n",
                static_cast<unsigned long long>(host.world().currentTick()), sbx::replay::formatHash(*hash).c_str(),
                host.world().registry().aliveCount(), static_cast<unsigned long long>(s.commandsAccepted),
                static_cast<unsigned long long>(s.commandsRejected), static_cast<unsigned long long>(s.overruns),
                s.replicationMs);
    // 스크립트 시스템마다 한 줄 (v0.3 M4-T3 — 호출 · 트랩 · 예산 · 건너뜀 · 연료 · 꺼짐)
    if (const sbx::script::ScriptSystemAdapter* systems = host.world().scriptSystems()) {
        for (const std::string& line : sbx::script::describeScriptSystems(*systems)) {
            std::printf("%s\n", line.c_str());
        }
    }
    if (script || sbx::game::findSession(host.world().registry()) != nullptr) {
        std::printf("게임 결과: %s\n", sbx::scenario::describePlayResult(host.world()).c_str());
    }
    if (script) {
        const auto diff = sbx::scenario::checkPlayExpectation(host.world(), script->expect);
        for (const auto& d : diff) {
            sbx::log::error("server", "자동 플레이 기대와 다름 — {}", d);
        }
        if (!diff.empty()) {
            return kExitNotImplemented; // 1 = 실패
        }
    }
    return kExitOk;
}

} // namespace

int main(int argc, char** argv) {
    sbx::console::useUtf8Output(); // Windows 콘솔(cp949)에서 한국어 메시지가 깨지지 않게
    // Windows: argv 는 시스템 코드 페이지 — 한글 세이브 폴더 · 경로가 깨지지 않게 UTF-8 로 다시 (10B)
    const std::vector<std::string> argStore = sbx::console::utf8Arguments(argc, argv);
    std::vector<std::string_view> args(argStore.begin() + (argStore.empty() ? 0 : 1), argStore.end());

    const auto opts = sbx::server::parseServerOptions(args);
    if (!opts) {
        std::fprintf(stderr, "GenesyraServer: %s\n\n%s", opts.error().describe().c_str(),
                     sbx::server::serverUsage().c_str());
        return kExitBadArgs;
    }
    if (opts->logLevel) {
        sbx::log::setLevel(*opts->logLevel);
    }
    // 충돌 보고 (v0.5 M1-T1 — docs/20-CREATOR-ALPHA.md 7.1): 덤프 · 마지막 로그 · 빌드 정보, 소유자 열쇠 · 사용자
    // 폴더는 거른다
    sbx::crash::install({sbx::diag::defaultReportsRoot(),
                         "GenesyraServer",
                         argStore,
                         opts->ownerKey.empty() ? std::vector<std::string>{} : std::vector<std::string>{opts->ownerKey},
                         {{"world", opts->world.value_or(opts->scenario.value_or(""))}}});
#if SBX_TEST_HOOKS
    if (opts->crashTest && !opts->world) {
        sbx::crash::crashForTest(); // --world 면 월드를 연 뒤 (묶음의 game · packs 문맥까지 — runWorldServer)
    }
#endif
    if (opts->showHelp) {
        std::fputs(sbx::server::serverUsage().c_str(), stdout);
        return kExitOk;
    }
    if (opts->showVersionJson) { // APP-F-02 (ADR-0265)
        const sbx::version::FormatVersion protocol{"protocol", sbx::net::kProtocolVersion, sbx::net::kProtocolVersion};
        std::printf("%s\n", sbx::version::programVersionJson("GenesyraServer", std::span(&protocol, 1)).c_str());
        return kExitOk;
    }
    if (opts->showVersion) {
        std::printf("GenesyraServer %.*s (commit %.*s, %.*s, %.*s)\n%s\nprotocol %u\n",
                    static_cast<int>(sbx::build::kVersionString.size()), sbx::build::kVersionString.data(),
                    static_cast<int>(sbx::build::kGitCommit.size()), sbx::build::kGitCommit.data(),
                    static_cast<int>(sbx::build::kSystemName.size()), sbx::build::kSystemName.data(),
                    static_cast<int>(sbx::build::kCompilerId.size()), sbx::build::kCompilerId.data(),
                    sbx::sim::describeSimulationConstants().c_str(), static_cast<unsigned>(sbx::net::kProtocolVersion));
        return kExitOk;
    }

    if (opts->scenario) {
        return runScenario(*opts);
    }
    if (opts->world) {
        return runWorldServer(*opts);
    }
    std::fputs("GenesyraServer: --world <시나리오|세이브 폴더> 또는 --scenario <이름> 이 필요합니다.\n\n", stderr);
    std::fputs(sbx::server::serverUsage().c_str(), stderr);
    return kExitBadArgs;
}
