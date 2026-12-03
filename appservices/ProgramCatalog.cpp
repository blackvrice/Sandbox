#include "appservices/ProgramCatalog.hpp"

#include <array>
#include <format>

#include "foundation/io/AppPaths.hpp"
#include "platform/process/Process.hpp"

namespace sbx::apps {

namespace fs = std::filesystem;

namespace {

constexpr std::array<ProgramInfo, 7> kPrograms{{
    {"SandboxHub", "런처 — 프로그램 · 프로젝트 · 게임 라이브러리"},
    {"SandboxClient", "게임 — 플레이 · 접속"},
    {"SandboxStudio", "제작 — 월드 · 콘텐츠 · 테스트 플레이"},
    {"SandboxIDE", "개발 — 스크립트 · 데이터 · 디버그"},
    {"SandboxServer", "서버 — 헤드리스 · 전용"},
    {"sandbox", "명령줄 — 만들기 · 검사 · 패키지 · 서버"},
    {"sbx", "프로젝트 도구 (sandbox 와 같은 명령 — 호환)"},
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
    return {"SandboxStudio", {"--world", utf8Of(project)}};
}

LaunchCommand openInIde(const fs::path& project) {
    return {"SandboxIDE", {"--project", utf8Of(project)}};
}

LaunchCommand runGame(const fs::path& target) {
    return {"SandboxClient", {"--world", utf8Of(target)}};
}

LaunchCommand playPackage(const fs::path& package) {
    return {"SandboxClient", {"--play", utf8Of(package)}};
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

void probeVersions(std::vector<InstalledProgram>& programs) {
    for (InstalledProgram& p : programs) {
        if (p.present) {
            p.version = programVersionLine(p.path);
        }
    }
}

} // namespace sbx::apps
