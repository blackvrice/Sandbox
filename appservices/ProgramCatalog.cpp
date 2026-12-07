#include "appservices/ProgramCatalog.hpp"

#include <array>
#include <format>
#include <map>

#include <nlohmann/json.hpp>

#include "foundation/io/AppPaths.hpp"
#include "platform/process/Process.hpp"

namespace sbx::apps {

namespace fs = std::filesystem;

namespace {

constexpr std::array<ProgramInfo, 7> kPrograms{{
    {"GenesyraHub", "런처 — 프로그램 · 프로젝트 · 게임 라이브러리"},
    {"GenesyraClient", "게임 — 플레이 · 접속"},
    {"GenesyraStudio", "제작 — 월드 · 콘텐츠 · 테스트 플레이"},
    {"GenesyraIDE", "개발 — 스크립트 · 데이터 · 디버그"},
    {"GenesyraServer", "서버 — 헤드리스 · 전용"},
    {"genesyra", "명령줄 — 만들기 · 검사 · 패키지 · 서버"},
    {"sbx", "프로젝트 도구 (genesyra 와 같은 명령 — 호환)"},
}};

std::string utf8Of(const fs::path& p) {
    const std::u8string u = p.u8string();
    return {u.begin(), u.end()};
}

} // namespace

std::span<const ProgramInfo> platformPrograms() {
    return kPrograms;
}

std::vector<InstalledProgram> findPrograms(const fs::path& dir, std::string_view ext) {
    std::vector<InstalledProgram> out;
    out.reserve(kPrograms.size());
    for (const ProgramInfo& p : kPrograms) {
        InstalledProgram ip;
        ip.name = std::string(p.name);
        ip.role = std::string(p.role);
        ip.path = dir / (ip.name + std::string(ext));
        std::error_code ec;
        ip.present = fs::is_regular_file(ip.path, ec);
        out.push_back(std::move(ip));
    }
    return out;
}

std::vector<InstalledProgram> findProgramsNextToSelf() {
    const fs::path self = io::executablePath();
    return findPrograms(self.parent_path(), utf8Of(self.extension()));
}

std::string programVersionLine(const fs::path& exe) {
    const std::vector<std::string> argv{utf8Of(exe), "--version"};
    auto r = proc::runProcess(argv, {}, 64u << 10);
    if (!r) {
        return std::format("(--version 실패: {})", r.error().describe());
    }
    std::string line = r->output.substr(0, r->output.find_first_of("\r\n"));
    if (r->exitCode != 0) {
        line = std::format("(--version 종료 코드 {}) {}", r->exitCode, line);
    }
    return line;
}

LaunchCommand openInStudio(const fs::path& project) {
    return {"GenesyraStudio", {"--world", utf8Of(project)}};
}

LaunchCommand openInIde(const fs::path& project) {
    return {"GenesyraIDE", {"--project", utf8Of(project)}};
}

LaunchCommand runGame(const fs::path& target) {
    return {"GenesyraClient", {"--world", utf8Of(target)}};
}

LaunchCommand playPackage(const fs::path& package) {
    return {"GenesyraClient", {"--play", utf8Of(package)}};
}

std::vector<std::string> commandLine(const fs::path& dir, std::string_view ext, const LaunchCommand& command) {
    std::vector<std::string> argv{utf8Of(dir / (command.program + std::string(ext)))};
    argv.insert(argv.end(), command.args.begin(), command.args.end());
    return argv;
}

std::string displayCommand(std::span<const std::string> argv) {
    std::string out;
    for (const std::string& a : argv) {
        if (!out.empty()) {
            out += ' ';
        }
        out += a.find_first_of(" \t\"") == std::string::npos ? a : std::format("\"{}\"", a);
    }
    return out;
}

Expected<ProgramVersionInfo> parseProgramVersion(std::string_view json) {
    const nlohmann::json j = nlohmann::json::parse(json, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        return makeError(ErrorCode::ParseError, "--version-json 이 JSON 객체가 아니다");
    }
    const auto text = [&j](const char* key) -> std::string {
        const auto it = j.find(key);
        return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    ProgramVersionInfo info;
    info.program = text("program");
    info.version = text("version");
    if (info.program.empty() || info.version.empty()) {
        return makeError(ErrorCode::ParseError, "--version-json 에 program · version 이 없다");
    }
    info.commit = text("commit");
    info.system = text("system");
    info.compiler = text("compiler");
    info.toolchain = text("toolchain");
    if (const auto f = j.find("formats"); f != j.end() && f->is_object()) {
        for (const auto& [key, value] : f->items()) {
            info.formats.emplace_back(key, value.dump()); // 비교는 값 그대로 (dump 는 키 차례가 정해져 있다)
        }
    }
    info.json = std::string(json);
    while (!info.json.empty() && (info.json.back() == '\n' || info.json.back() == '\r')) {
        info.json.pop_back();
    }
    return info;
}

std::string versionLineOf(const ProgramVersionInfo& info) {
    return std::format("{} {} (commit {}, {}, {})", info.program, info.version, info.commit, info.system, info.compiler);
}

CompatReport checkCompatibility(std::span<const ProgramVersionInfo> programs, std::span<const std::string> unknown) {
    CompatReport r;
    // 형식마다 값 → 그 값을 알린 프로그램들 (키 · 값 차례가 정해진 map — 같은 입력이면 같은 문장)
    std::map<std::string, std::map<std::string, std::vector<std::string>>> byFormat;
    std::map<std::string, std::vector<std::string>> byVersion;
    std::map<std::string, std::vector<std::string>> byCommit;
    for (const ProgramVersionInfo& p : programs) {
        for (const auto& [key, value] : p.formats) {
            byFormat[key][value].push_back(p.program);
        }
        byVersion[p.version].push_back(p.program);
        byCommit[p.commit].push_back(p.program);
    }
    const auto describe = [](const std::map<std::string, std::vector<std::string>>& groups) {
        std::string out;
        for (const auto& [value, names] : groups) {
            std::string who;
            for (const std::string& n : names) {
                who += who.empty() ? n : ", " + n;
            }
            out += std::format("{}{} ({})", out.empty() ? "" : " · ", value, who);
        }
        return out;
    };
    for (const auto& [key, groups] : byFormat) {
        if (groups.size() > 1) {
            r.errors.push_back(std::format("형식 판이 다르다 — {}: {}", key, describe(groups)));
        }
    }
    if (byVersion.size() > 1) {
        r.notes.push_back(std::format("판이 섞였다 (형식이 같으면 같이 돈다): {}", describe(byVersion)));
    } else if (byCommit.size() > 1) {
        r.notes.push_back(std::format("같은 판의 다른 빌드가 섞였다: {}", describe(byCommit)));
    }
    for (const std::string& u : unknown) {
        r.notes.push_back(std::format("{} 의 형식 판을 알 수 없다 (--version-json 이 없는 옛 빌드)", u));
    }
    return r;
}

Expected<ProgramVersionInfo> probeProgramVersion(const fs::path& exe) {
    const std::vector<std::string> argv{utf8Of(exe), "--version-json"};
    auto r = proc::runProcess(argv, {}, 64u << 10);
    if (!r) {
        return std::unexpected(r.error());
    }
    if (r->exitCode != 0) {
        return makeError(ErrorCode::InvalidArgument, std::format("--version-json 종료 코드 {}", r->exitCode));
    }
    // 첫 줄 (프로그램이 앞에 다른 줄을 내지 않는다 — 그래도 JSON 객체로 시작하는 줄을 찾는다)
    std::string_view out = r->output;
    while (!out.empty()) {
        const usize nl = out.find('\n');
        const std::string_view line = out.substr(0, nl);
        if (line.starts_with('{')) {
            return parseProgramVersion(line);
        }
        if (nl == std::string_view::npos) {
            break;
        }
        out.remove_prefix(nl + 1);
    }
    return makeError(ErrorCode::ParseError, "--version-json 출력에 JSON 줄이 없다");
}

void probeVersions(std::vector<InstalledProgram>& programs) {
    for (InstalledProgram& p : programs) {
        if (!p.present) {
            continue;
        }
        if (auto info = probeProgramVersion(p.path)) {
            p.version = versionLineOf(*info);
            p.info = std::move(*info);
        } else {
            p.version = programVersionLine(p.path); // 옛 빌드 — 사람이 읽는 판만
            p.info.reset();
        }
    }
}

CompatReport checkCompatibility(std::span<const InstalledProgram> programs) {
    std::vector<ProgramVersionInfo> infos;
    std::vector<std::string> unknown;
    for (const InstalledProgram& p : programs) {
        if (!p.present) {
            continue;
        }
        if (p.info) {
            infos.push_back(*p.info);
        } else {
            unknown.push_back(p.name);
        }
    }
    return checkCompatibility(infos, unknown);
}

} // namespace sbx::apps
