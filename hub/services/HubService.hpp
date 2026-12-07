#pragma once
// GenesyraHub 의 데이터 · 행동 (APP-E-01, ADR-0246) — UI 없이. 화면 (hub/gui) 은 이것만 본다.
//
// 읽기만 한다: 다른 프로그램의 설정 (studio.json · ide.json · player.json) 과 서버 기록 (servers/) 을 그 프로그램과 같은 코드로 읽고
// (editor::services::readRecentProjects · ide::services::IdeSettings::loadReadOnly · apps::readRecentGames · apps::listServerRecords),
// 깨진 파일도 옮기지 않는다 — 고치는 것은 그 파일의 주인 프로그램. Hub 가 쓰는 것은 서버 멈춤 요청 (멈춤 파일 — genesyra server stop 과
// 같은 약속) 하나.
//
// 행동은 다른 프로그램을 따로 띄운다 (HubLauncher — 창 모드는 proc::spawnDetached, 시험은 기록만). Hub 가 끝나도 띄운 프로그램은
// 돈다. 명령의 인자는 genesyra open · run 과 같다 (apps::openInStudio · openInIde · playPackage).
//
// 계정 · 스토어 · 친구 · 클라우드 저장: 플랫폼 서비스가 없다 (PLATFORM_SERVICES — 가짜 데이터를 보이지 않는다).

#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "appservices/PlayerLibrary.hpp"
#include "appservices/ProgramCatalog.hpp"
#include "appservices/ServerRegistry.hpp"
#include "foundation/types/Error.hpp"

namespace sbx::hub::services {

// 화면의 갈래 — 차례 = 탭 차례
enum class HubSection : u8 { Programs, Projects, Games, Servers, Account };
inline constexpr usize kHubSectionCount = 5;
[[nodiscard]] std::string_view sectionTitle(HubSection section) noexcept;

// 최근 프로젝트 — Studio (studio.json) 와 IDE (ide.json) 의 최근 목록을 폴더로 합친 것
struct HubProject {
    std::filesystem::path dir;
    std::string name;
    std::string gameId;   // Studio 목록에서 (IDE 만 기억하면 빈 글)
    std::string version;  // 매니페스트의 게임 판 (Studio 목록에서)
    std::string openedAt; // 둘 중 늦은 것 (UTC ISO — 글자 비교로 순서가 맞다)
    bool missing = false; // 폴더가 없다 (외장 디스크 — 목록에서 지우지 않는다)
    bool sandbox = true;  // sandbox.project.json 이 있다 — 아니면 IDE 로만 연다 (그냥 폴더)
    bool inStudio = false;
    bool inIde = false;
};

struct HubServer {
    apps::ServerRecord record;
    bool alive = false; // 기록의 pid 가 아직 돈다
};

struct HubPaths {
    std::filesystem::path configDir;  // 사용자 설정 폴더 — studio.json · ide.json · player.json · servers/
    std::filesystem::path programDir; // 프로그램이 있는 폴더 (Hub 옆)
    std::string exeExt;               // ".exe" (Windows) · ""
};

// 띄우기 — argv[0] = 실행 파일 경로. pid 를 돌려준다
using HubLauncher = std::function<Expected<u64>(const std::vector<std::string>& argv)>;

// 행동의 결과 — 화면의 결과 줄
struct HubResult {
    std::string message;
    bool failed = false;
};

// Studio · IDE 최근 목록을 합친다 (같은 폴더는 하나, 늦게 연 것이 앞). 두 목록의 차례 · 개수는 그대로 받는다
[[nodiscard]] std::vector<HubProject> mergeRecentProjects(std::span<const HubProject> studio, std::span<const HubProject> ide);

class HubService {
public:
    HubService(HubPaths paths, HubLauncher launcher);

    // 다시 읽기. probeVersions = 있는 프로그램마다 --version (프로그램마다 수십 ms — 창 모드는 시작할 때 · 새로 고침 때)
    void refresh(bool probeVersions);

    [[nodiscard]] const HubPaths& paths() const noexcept { return m_paths; }
    [[nodiscard]] const std::vector<apps::InstalledProgram>& programs() const noexcept { return m_programs; }
    [[nodiscard]] const std::vector<HubProject>& projects() const noexcept { return m_projects; }
    [[nodiscard]] const std::vector<apps::RecentGame>& games() const noexcept { return m_games; }
    [[nodiscard]] const std::vector<HubServer>& servers() const noexcept { return m_servers; }
    // 읽다가 만난 것 (깨진 설정 파일 등) — refresh 마다 새로
    [[nodiscard]] const std::vector<std::string>& warnings() const noexcept { return m_warnings; }

    // 창이 있는 프로그램만 띄운다 (GenesyraClient · GenesyraStudio · GenesyraIDE). Hub 자신 · 서버 · 명령줄은 아니다 — 이유를 결과로
    [[nodiscard]] bool launchable(usize program) const;
    HubResult launchProgram(usize program);
    HubResult openProject(usize project, bool inIde);
    HubResult newProject(); // GenesyraStudio 를 홈으로 (만들기 · 템플릿 · 예제는 Studio 의 것)
    HubResult playGame(usize game);
    HubResult stopServer(usize server); // 멈춤 파일 — 기다리지 않는다 (다시 읽으면 끝난 것이 보인다)

private:
    HubResult launch(const apps::LaunchCommand& command);

    HubPaths m_paths;
    HubLauncher m_launcher;
    std::vector<apps::InstalledProgram> m_programs;
    std::vector<HubProject> m_projects;
    std::vector<apps::RecentGame> m_games;
    std::vector<HubServer> m_servers;
    std::vector<std::string> m_warnings;
};

} // namespace sbx::hub::services
