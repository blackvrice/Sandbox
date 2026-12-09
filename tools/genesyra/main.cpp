// genesyra — Genesyra 플랫폼 명령줄 (APP-E-03, ADR-0245). 그래픽 · 창 · 네트워크 · 시뮬레이션을 링크하지 않는다 — 프로젝트 명령은 sbx 와
// 같은 구현 (GenesyraCliCore), 프로그램 실행은 같은 폴더의 실행 파일을 따로 띄운다 (proc::spawnDetached — genesyra 가 끝나도 돈다).
//
//   genesyra create MyGame --id studio.mygame      (= sbx new)
//   genesyra server start MyGame --port 7777       서버를 띄우고 준비 파일을 기다린다 → 기록 <사용자 설정>/servers/default.json
//   genesyra server stop                            멈춤 파일 → 서버가 깨끗이 끝난다 (접속자에게 알림 · 기록 마무리)
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "appservices/ProgramCatalog.hpp"
#include "appservices/ServerRegistry.hpp"
#include "core/version/ProgramVersion.hpp"
#include "foundation/BuildInfo.hpp"
#include "foundation/io/AppPaths.hpp"
#include "foundation/io/Console.hpp"
#include "foundation/io/FileIo.hpp"
#include "platform/process/Process.hpp"
#include "tools/genesyra/GenesyraCliOptions.hpp"
#include "tools/sbx/SbxCli.hpp"
#include "tools/sbx/SbxOptions.hpp"

namespace {

using namespace sbx;
using namespace sbx::tool;
using namespace sbx::apps;
namespace fs = std::filesystem;

// 서버가 월드를 열고 듣기 시작할 때까지 (콘텐츠 · 스크립트 컴파일 포함) · 멈춤 파일을 보고 끝날 때까지
constexpr auto kServerReadyTimeout = std::chrono::seconds(30);
constexpr auto kServerStopTimeout = std::chrono::seconds(20);
constexpr auto kPollInterval = std::chrono::milliseconds(100);

void printErr(std::string_view s) {
    std::fprintf(stderr, "genesyra: %.*s\n", static_cast<int>(s.size()), s.data());
}

std::string utf8Of(const fs::path& p) {
    const std::u8string u = p.u8string();
    return {u.begin(), u.end()};
}

fs::path pathOfUtf8(std::string_view s) {
    return fs::path(std::u8string(s.begin(), s.end()));
}

// 같은 폴더의 프로그램 — 배포 묶음도 빌드 폴더 (bin/<구성>) 도 실행 파일이 한 폴더에 있다
fs::path siblingProgram(std::string_view name) {
    const fs::path self = io::executablePath();
    return self.parent_path() / (std::string(name) + self.extension().string());
}

// 대상 (프로젝트 폴더 · .sbpkg) — 띄운 프로그램은 다른 작업 폴더에서 돌 수 있으니 절대 경로로 넘긴다
Expected<fs::path> resolveTarget(const std::string& target) {
    std::error_code ec;
    const fs::path p = fs::absolute(pathOfUtf8(target), ec).lexically_normal();
    if (ec || !fs::exists(p, ec)) {
        return makeError(ErrorCode::NotFound, std::format("대상이 없다: {}", target));
    }
    return p;
}

// 띄우기 명령은 Hub 와 같다 (apps::openInStudio · openInIde · runGame) — 실행 파일은 이 프로그램 옆
int launchDetached(const GenesyraCliOptions& o, const LaunchCommand& command) {
    const fs::path self = io::executablePath();
    std::vector<std::string> argv = commandLine(self.parent_path(), utf8Of(self.extension()), command);
    argv.insert(argv.end(), o.extra.begin(), o.extra.end());
    if (o.dryRun) {
        std::printf("명령: %s\n", displayCommand(argv).c_str());
        return kExitOk;
    }
    std::error_code ec;
    if (!fs::is_regular_file(pathOfUtf8(argv.front()), ec)) {
        printErr(std::format("{} 를 찾지 못했다 ({}) — genesyra 와 같은 폴더에 있어야 한다", command.program, argv.front()));
        return kExitError;
    }
    auto pid = proc::spawnDetached(argv);
    if (!pid) {
        printErr(pid.error().describe());
        return kExitError;
    }
    std::printf("%s 시작 — pid %llu\n", command.program.c_str(), static_cast<unsigned long long>(*pid));
    return kExitOk;
}

int runOpen(const GenesyraCliOptions& o) {
    auto target = resolveTarget(o.target);
    if (!target) {
        printErr(target.error().describe());
        return kExitError;
    }
    if (o.ide) {
        return launchDetached(o, openInIde(*target));
    }
    return launchDetached(o, openInStudio(*target));
}

int runGameVerb(const GenesyraCliOptions& o) {
    auto target = resolveTarget(o.target);
    if (!target) {
        printErr(target.error().describe());
        return kExitError;
    }
    return launchDetached(o, runGame(*target));
}

int serverStart(const GenesyraCliOptions& o) {
    auto target = resolveTarget(o.target);
    if (!target) {
        printErr(target.error().describe());
        return kExitError;
    }
    const fs::path dir = serverStateDir();
    const fs::path ready = serverReadyPath(dir, o.name);
    const fs::path stop = serverStopPath(dir, o.name);
    const fs::path exe = siblingProgram("GenesyraServer");
    std::vector<std::string> argv{utf8Of(exe),          "--world",      utf8Of(*target), "--port",
                                  std::to_string(o.port), "--ready-file", utf8Of(ready),   "--stop-file",
                                  utf8Of(stop)};
    argv.insert(argv.end(), o.extra.begin(), o.extra.end());
    if (o.dryRun) {
        std::printf("명령: %s\n", displayCommand(argv).c_str());
        return kExitOk;
    }
    if (auto old = readServerRecord(dir, o.name)) {
        if (proc::processAlive(old->pid)) {
            printErr(std::format("서버 '{}' 가 이미 돈다 (pid {} · 포트 {}) — genesyra server stop {}", o.name, old->pid,
                                 old->port, o.name));
            return kExitError;
        }
    }
    removeServerFiles(dir, o.name); // 끝난 서버의 기록 · 남은 준비 / 멈춤 파일
    std::error_code ec;
    if (!fs::is_regular_file(exe, ec)) {
        printErr(std::format("GenesyraServer 를 찾지 못했다 ({}) — genesyra 와 같은 폴더에 있어야 한다", utf8Of(exe)));
        return kExitError;
    }
    if (auto made = io::createDirectories(dir); !made) {
        printErr(made.error().describe());
        return kExitError;
    }
    auto pid = proc::spawnDetached(argv);
    if (!pid) {
        printErr(pid.error().describe());
        return kExitError;
    }
    const auto deadline = std::chrono::steady_clock::now() + kServerReadyTimeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (const auto r = readServerReady(ready)) {
            const ServerRecord rec{o.name, *pid, r->port, utf8Of(*target), r->world};
            if (auto w = writeServerRecord(dir, rec); !w) {
                printErr(w.error().describe());
                (void)io::writeFileAtomic(stop, "stop\n"); // 기록 없이 남지 않게
                return kExitError;
            }
            std::printf("서버 %s 시작 — pid %llu · 포트 %u · 월드 %s\n", o.name.c_str(), static_cast<unsigned long long>(*pid),
                        static_cast<unsigned>(r->port), r->world.c_str());
            std::printf("멈추기: genesyra server stop %s\n", o.name.c_str());
            return kExitOk;
        }
        if (!proc::processAlive(*pid)) {
            removeServerFiles(dir, o.name);
            printErr(std::format("서버가 준비되기 전에 끝났다 — 직접 실행해 오류를 본다: {}", displayCommand(argv)));
            return kExitError;
        }
        std::this_thread::sleep_for(kPollInterval);
    }
    (void)io::writeFileAtomic(stop, "stop\n");
    printErr(std::format("서버가 {} 초 안에 준비되지 않았다 (pid {}) — 멈춤을 요청했다",
                         std::chrono::duration_cast<std::chrono::seconds>(kServerReadyTimeout).count(), *pid));
    return kExitError;
}

int serverStop(const GenesyraCliOptions& o) {
    const fs::path dir = serverStateDir();
    auto rec = readServerRecord(dir, o.name);
    if (!rec) {
        printErr(rec.error().describe());
        return kExitError;
    }
    if (!proc::processAlive(rec->pid)) {
        removeServerFiles(dir, o.name);
        std::printf("서버 %s 는 이미 끝났다 — 기록을 지웠다\n", o.name.c_str());
        return kExitOk;
    }
    if (auto w = requestServerStop(dir, o.name); !w) {
        printErr(w.error().describe());
        return kExitError;
    }
    const auto deadline = std::chrono::steady_clock::now() + kServerStopTimeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (!proc::processAlive(rec->pid)) {
            removeServerFiles(dir, o.name);
            std::printf("서버 %s 멈춤 (pid %llu)\n", o.name.c_str(), static_cast<unsigned long long>(rec->pid));
            return kExitOk;
        }
        std::this_thread::sleep_for(kPollInterval);
    }
    printErr(std::format("서버 '{}' (pid {}) 가 {} 초 안에 멈추지 않았다 — 멈춤 파일은 그대로 둔다", o.name, rec->pid,
                         std::chrono::duration_cast<std::chrono::seconds>(kServerStopTimeout).count()));
    return kExitError;
}

int serverList() {
    const fs::path dir = serverStateDir();
    const std::vector<ServerRecord> records = listServerRecords(dir);
    if (records.empty()) {
        std::printf("띄운 서버 없음 (%s)\n", io::displayPath(dir).c_str());
        return kExitOk;
    }
    for (const ServerRecord& r : records) {
        const bool alive = proc::processAlive(r.pid);
        std::printf("%-16s pid %-8llu 포트 %-5u %s  %s\n", r.name.c_str(), static_cast<unsigned long long>(r.pid),
                    static_cast<unsigned>(r.port), alive ? "돈다" : "끝남 (기록 지움)", r.target.c_str());
        if (!alive) {
            removeServerFiles(dir, r.name);
        }
    }
    return kExitOk;
}

// 이 판 + 같은 폴더의 프로그램마다 스스로 알린 판 (--version-json — 없는 옛 빌드는 --version 첫 줄) + 형식 판 호환 검사 (APP-F-02,
// ADR-0265 — 같은 형식의 판이 다르면 종료 코드 1). 찾기 · 묻기 · 검사는 Hub 와 같은 코드 (apps::ProgramCatalog)
int runVersion(bool json) {
    std::vector<InstalledProgram> programs = findProgramsNextToSelf();
    std::erase_if(programs, [](const InstalledProgram& p) { return p.name == "genesyra"; }); // 이 프로그램은 따로
    probeVersions(programs);
    std::vector<ProgramVersionInfo> infos;
    if (auto self = parseProgramVersion(version::programVersionJson("genesyra"))) {
        infos.push_back(std::move(*self));
    }
    std::vector<std::string> unknown;
    for (const InstalledProgram& p : programs) {
        if (p.present && p.info) {
            infos.push_back(*p.info);
        } else if (p.present) {
            unknown.push_back(p.name);
        }
    }
    const CompatReport report = checkCompatibility(infos, unknown);
    if (json) {
        nlohmann::ordered_json j;
        j["schema"] = version::kProgramVersionSchema;
        j["programs"] = nlohmann::ordered_json::array();
        for (const ProgramVersionInfo& i : infos) {
            j["programs"].push_back(nlohmann::ordered_json::parse(i.json));
        }
        j["missing"] = nlohmann::ordered_json::array();
        for (const InstalledProgram& p : programs) {
            if (!p.present) {
                j["missing"].push_back(p.name);
            }
        }
        j["unknown"] = unknown;
        j["compatible"] = report.compatible();
        j["errors"] = report.errors;
        j["notes"] = report.notes;
        std::printf("%s\n", j.dump().c_str());
        return report.compatible() ? kExitOk : kExitCheckFailed;
    }
    std::printf("genesyra %.*s (%.*s · %.*s)\n", static_cast<int>(build::kVersionString.size()), build::kVersionString.data(),
                static_cast<int>(build::kGitCommit.size()), build::kGitCommit.data(),
                static_cast<int>(build::kToolchainKey.size()), build::kToolchainKey.data());
    for (const InstalledProgram& p : programs) {
        std::printf("  %-14s %s\n", p.name.c_str(), p.present ? p.version.c_str() : "없음");
    }
    if (report.compatible()) {
        std::printf("호환: 형식 판이 같다 (%zu 프로그램)\n", infos.size());
    }
    for (const std::string& e : report.errors) {
        std::printf("호환 안 됨: %s\n", e.c_str());
    }
    for (const std::string& n : report.notes) {
        std::printf("참고: %s\n", n.c_str());
    }
    return report.compatible() ? kExitOk : kExitCheckFailed;
}

} // namespace

int main(int argc, char** argv) {
    console::useUtf8Output();
    const std::vector<std::string> argStore = console::utf8Arguments(argc, argv);
    const std::vector<std::string_view> args(argStore.begin() + (argStore.empty() ? 0 : 1), argStore.end());
    const auto parsed = parseGenesyraCli(args);
    if (!parsed) {
        printErr(parsed.error().describe());
        std::fputs(sandboxUsage().c_str(), stderr);
        return kExitError;
    }
    const GenesyraCliOptions& o = *parsed;
    switch (o.verb) {
    case GenesyraVerb::Help:
        std::fputs(sandboxUsage().c_str(), stdout);
        return kExitOk;
    case GenesyraVerb::Version:
        return runVersion(o.json);
    case GenesyraVerb::VersionJson:
        std::printf("%s\n", version::programVersionJson("genesyra").c_str());
        return kExitOk;
    case GenesyraVerb::Open:
        return runOpen(o);
    case GenesyraVerb::Run:
        return runGameVerb(o);
    case GenesyraVerb::ServerStart:
        return serverStart(o);
    case GenesyraVerb::ServerStop:
        return serverStop(o);
    case GenesyraVerb::ServerList:
        return serverList();
    case GenesyraVerb::Publish:
        // 플랫폼 서비스 (계정 · 스토어 · 게시 — PS-12) 가 생기기 전에는 없다 (가짜 성공을 만들지 않는다 — ADR-0243 6)
        printErr("플랫폼 서비스 없음 — 게시 (계정 · 스토어) 는 아직 없다. 게임 패키지는 genesyra package <폴더> 로 만든다");
        return kExitNoService;
    case GenesyraVerb::Forward: {
        const std::vector<std::string_view> fwd(o.forward.begin(), o.forward.end());
        return runSbxCli(fwd, "genesyra");
    }
    }
    return kExitError;
}
