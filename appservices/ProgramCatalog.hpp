#pragma once
// 설치된 플랫폼 프로그램 찾기 (APP-E-01, ADR-0246) — SandboxHub 의 프로그램 화면 · `sandbox version` 이 같이 쓴다. 프로그램은 한 폴더에 있다
// (배포 묶음의 뿌리 · 빌드 폴더 bin/<구성>). 판은 각 프로그램이 스스로 알린 `--version` 의 첫 줄 — 이 코드가 판을 짐작하지 않는다.
// 다른 프로그램을 링크하지 않는다: 띄우기는 proc::spawnDetached, 판 묻기는 proc::runProcess.

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "foundation/types/Error.hpp"

namespace sbx::apps {

struct ProgramInfo {
    std::string_view name; // 실행 파일 이름 (확장자 없이)
    std::string_view role; // 사람이 읽는 한 줄
};

// 플랫폼의 프로그램 (요청의 여섯 + 호환 도구 sbx). 순서 = 화면 순서
[[nodiscard]] std::span<const ProgramInfo> platformPrograms();

struct InstalledProgram {
    std::string name;
    std::string role;
    std::filesystem::path path;
    bool present = false;
    std::string version; // --version 첫 줄 (probeVersions 뒤), 실패면 "(…)" 설명
};

// dir 의 프로그램마다 있는지 (ext = 실행 파일 확장자 — Windows ".exe", 그 밖 "")
[[nodiscard]] std::vector<InstalledProgram> findPrograms(const std::filesystem::path& dir, std::string_view ext);

// 이 실행 파일의 폴더 · 확장자로 (io::executablePath)
[[nodiscard]] std::vector<InstalledProgram> findProgramsNextToSelf();

// exe --version 의 첫 줄. 띄우지 못하거나 종료 코드가 0 이 아니면 "(…)" 로 이유
[[nodiscard]] std::string programVersionLine(const std::filesystem::path& exe);

// 프로그램을 띄우는 명령 — sandbox open · run 과 Hub 가 같은 인자를 쓴다 (프로그램의 옵션은 그 프로그램의 것 — 여기서 정하지 않고 따른다).
// target 은 절대 경로 (띄운 프로그램은 다른 작업 폴더에서 돈다)
struct LaunchCommand {
    std::string program;           // 실행 파일 이름 (확장자 없이)
    std::vector<std::string> args; // 프로그램 뒤의 인자
};
[[nodiscard]] LaunchCommand openInStudio(const std::filesystem::path& project); // SandboxStudio --world <폴더>
[[nodiscard]] LaunchCommand openInIde(const std::filesystem::path& project);    // SandboxIDE --project <폴더>
[[nodiscard]] LaunchCommand runGame(const std::filesystem::path& target);       // SandboxClient --world <폴더 · .sbpkg>
[[nodiscard]] LaunchCommand playPackage(const std::filesystem::path& package);  // SandboxClient --play <.sbpkg> (받는 사람의 모드)
// dir 의 실행 파일 + 인자 (argv[0] = 경로)
[[nodiscard]] std::vector<std::string> commandLine(const std::filesystem::path& dir, std::string_view ext,
                                                   const LaunchCommand& command);
// 사람이 읽는 한 줄 (빈칸 · 따옴표가 든 인자는 따옴표로)
[[nodiscard]] std::string displayCommand(std::span<const std::string> argv);

// 있는 프로그램마다 programVersionLine (차례로 — 프로그램마다 수십 ms)
void probeVersions(std::vector<InstalledProgram>& programs);

} // namespace sbx::apps
