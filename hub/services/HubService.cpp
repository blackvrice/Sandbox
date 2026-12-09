#include "hub/services/HubService.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include "editor/services/ProjectService.hpp"
#include "foundation/io/FileIo.hpp"
#include "ide/services/IdeSettings.hpp"
#include "platform/process/Process.hpp"

namespace sbx::hub::services {

namespace fs = std::filesystem;

namespace {

// 같은 폴더인가 — 목록마다 적은 모양이 다를 수 있다 (끝의 '/' · '.' · 대소문자는 OS 가 정한다 — 여기서는 모양만 맞춘다)
fs::path folderKey(const fs::path& dir) {
    fs::path p = dir.lexically_normal();
    if (!p.has_filename() && p.has_parent_path() && p != p.root_path()) {
        p = p.parent_path();
    }
    return p;
}

bool isGuiProgram(std::string_view name) {
    return name == "GenesyraClient" || name == "GenesyraStudio" || name == "GenesyraIDE";
}

} // namespace

std::string_view sectionTitle(HubSection section) noexcept {
    switch (section) {
    case HubSection::Programs:
        return "프로그램";
    case HubSection::Projects:
        return "프로젝트";
    case HubSection::Games:
        return "게임";
    case HubSection::Servers:
        return "서버";
    case HubSection::Account:
        return "계정 · 스토어";
    }
    return {};
}

std::vector<HubProject> mergeRecentProjects(std::span<const HubProject> studio, std::span<const HubProject> ide) {
    std::vector<HubProject> out;
    const auto absorb = [&out](const HubProject& p) {
        const fs::path key = folderKey(p.dir);
        const auto it = std::find_if(out.begin(), out.end(), [&](const HubProject& q) { return folderKey(q.dir) == key; });
        if (it == out.end()) {
            out.push_back(p);
            return;
        }
        // 둘 다 기억한다 — Studio 쪽 정보 (gameId · 판 · 매니페스트 이름) 를 남기고 늦은 시각 · 두 출처
        it->inStudio = it->inStudio || p.inStudio;
        it->inIde = it->inIde || p.inIde;
        it->sandbox = it->sandbox || p.sandbox;
        it->missing = it->missing && p.missing;
        if (it->gameId.empty()) {
            it->gameId = p.gameId;
            it->version = p.version;
        }
        if (it->name.empty()) {
            it->name = p.name;
        }
        it->openedAt = std::max(it->openedAt, p.openedAt);
    };
    for (const HubProject& p : studio) {
        absorb(p);
    }
    for (const HubProject& p : ide) {
        absorb(p);
    }
    // 늦게 연 것이 앞 (시각이 없는 옛 항목은 뒤 — 같으면 원래 차례: Studio 먼저)
    std::stable_sort(out.begin(), out.end(), [](const HubProject& a, const HubProject& b) { return a.openedAt > b.openedAt; });
    return out;
}

HubService::HubService(HubPaths paths, HubLauncher launcher) : m_paths(std::move(paths)), m_launcher(std::move(launcher)) {}

void HubService::refresh(bool probeVersions) {
    m_warnings.clear();

    m_programs = apps::findPrograms(m_paths.programDir, m_paths.exeExt);
    if (probeVersions) {
        apps::probeVersions(m_programs);
        // 판이 섞인 설치 (APP-F-02, ADR-0265) — 다른 묶음을 같은 곳에 풀었을 때. 형식이 다르면 서로의 세이브 · 패키지 · 접속을 못 쓴다
        const apps::CompatReport compat = apps::checkCompatibility(m_programs);
        for (const std::string& e : compat.errors) {
            m_warnings.push_back(std::format("프로그램 호환 안 됨: {}", e));
        }
        for (const std::string& n : compat.notes) {
            m_warnings.push_back(std::format("프로그램 판: {}", n));
        }
    }

    // 프로젝트 — 설정 폴더가 비면 (시험 · 안전 모드) 아무것도 읽지 않는다
    std::vector<HubProject> studio;
    std::vector<HubProject> ide;
    if (!m_paths.configDir.empty()) {
        if (auto read = editor::services::readRecentProjects(m_paths.configDir / "studio.json")) {
            for (const editor::services::RecentProject& r : *read) {
                HubProject p;
                p.dir = r.dir;
                p.name = r.name;
                p.gameId = r.gameId;
                p.version = r.version;
                p.openedAt = r.openedAt;
                p.missing = r.missing;
                p.sandbox = true;
                p.inStudio = true;
                studio.push_back(std::move(p));
            }
        } else {
            m_warnings.push_back(std::format("Studio 최근 목록: {}", read.error().describe()));
        }
        ide::services::IdeSettings settings(m_paths.configDir / "ide.json");
        settings.loadReadOnly();
        for (std::string& w : settings.takeWarnings()) {
            m_warnings.push_back(std::move(w));
        }
        for (const ide::services::IdeRecent& r : settings.recent()) {
            HubProject p;
            p.dir = r.dir;
            p.name = r.name;
            p.openedAt = r.openedAt;
            p.missing = r.missing;
            p.sandbox = r.sandbox;
            p.inIde = true;
            ide.push_back(std::move(p));
        }
    }
    m_projects = mergeRecentProjects(studio, ide);

    m_games.clear();
    if (!m_paths.configDir.empty()) {
        if (auto read = apps::readRecentGames(m_paths.configDir / "player.json")) {
            m_games = std::move(*read);
        } else {
            m_warnings.push_back(std::format("게임 라이브러리: {}", read.error().describe()));
        }
    }

    m_servers.clear();
    if (!m_paths.configDir.empty()) {
        for (apps::ServerRecord& r : apps::listServerRecords(m_paths.configDir / "servers")) {
            HubServer s;
            s.alive = proc::processAlive(r.pid);
            s.record = std::move(r);
            m_servers.push_back(std::move(s));
        }
    }
}

bool HubService::launchable(usize program) const {
    return program < m_programs.size() && m_programs[program].present && isGuiProgram(m_programs[program].name);
}

HubResult HubService::launch(const apps::LaunchCommand& command) {
    const std::vector<std::string> argv = apps::commandLine(m_paths.programDir, m_paths.exeExt, command);
    std::error_code ec;
    const fs::path exe = fs::path(std::u8string(argv.front().begin(), argv.front().end()));
    if (!fs::is_regular_file(exe, ec)) {
        return {std::format("{} 가 없다 ({}) — Hub 와 같은 폴더에 있어야 한다", command.program, io::displayPath(exe)), true};
    }
    if (!m_launcher) {
        return {std::format("띄우기를 쓸 수 없다: {}", apps::displayCommand(argv)), true};
    }
    auto pid = m_launcher(argv);
    if (!pid) {
        return {std::format("{} 를 띄우지 못했다: {}", command.program, pid.error().describe()), true};
    }
    return {std::format("{} 시작 — pid {}", command.program, *pid), false};
}

HubResult HubService::launchProgram(usize program) {
    if (program >= m_programs.size()) {
        return {"프로그램을 고르지 않았다", true};
    }
    const apps::InstalledProgram& p = m_programs[program];
    if (!p.present) {
        return {std::format("{} 가 설치되지 않았다 ({})", p.name, io::displayPath(p.path)), true};
    }
    if (p.name == "GenesyraHub") {
        return {"이미 Hub 다", true};
    }
    if (!isGuiProgram(p.name)) {
        return {std::format("{} 는 창이 없는 프로그램이다 — 터미널에서 {} --help", p.name, p.name), true};
    }
    return launch({p.name, {}});
}

HubResult HubService::openProject(usize project, bool inIde) {
    if (project >= m_projects.size()) {
        return {"프로젝트를 고르지 않았다", true};
    }
    const HubProject& p = m_projects[project];
    if (p.missing) {
        return {std::format("폴더가 없다: {}", io::displayPath(p.dir)), true};
    }
    if (!inIde && !p.sandbox) {
        return {"Genesyra 프로젝트가 아니다 (sandbox.project.json 없음) — IDE 로 연다", true};
    }
    return launch(inIde ? apps::openInIde(p.dir) : apps::openInStudio(p.dir));
}

HubResult HubService::newProject() {
    return launch({"GenesyraStudio", {}});
}

HubResult HubService::playGame(usize game) {
    if (game >= m_games.size()) {
        return {"게임을 고르지 않았다", true};
    }
    const apps::RecentGame& g = m_games[game];
    if (g.missing) {
        return {std::format("게임 파일이 없다: {}", io::displayPath(g.path)), true};
    }
    return launch(apps::playPackage(g.path));
}

HubResult HubService::stopServer(usize server) {
    if (server >= m_servers.size()) {
        return {"서버를 고르지 않았다", true};
    }
    const HubServer& s = m_servers[server];
    if (!s.alive) {
        return {std::format("서버 {} 는 이미 끝났다", s.record.name), true};
    }
    if (auto w = apps::requestServerStop(m_paths.configDir / "servers", s.record.name); !w) {
        return {std::format("멈춤을 요청하지 못했다: {}", w.error().describe()), true};
    }
    return {std::format("서버 {} 에 멈춤을 요청했다 (pid {}) — 새로 고침으로 확인", s.record.name, s.record.pid), false};
}

} // namespace sbx::hub::services
