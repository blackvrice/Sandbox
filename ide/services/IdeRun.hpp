#pragma once
// GenesyraIDE 의 검사 · 빌드 · 실행 (IDE-P8, ADR-0222) — UI · 프로세스를 모른다.
//
//   IdeBuild   Studio 의 BuildService (sbx check · sbx build 와 같은 길 — validateProject · package::buildPackage) 를 엔진 컴포넌트
//              카탈로그와 함께 갖는다. 검사는 부르는 스레드에서, 빌드는 BuildService 의 일꾼 스레드 (poll 로 받는다)
//   planIdeRun 무엇을 어떤 인자로 띄울지
//                게임 실행     GenesyraClient --world <프로젝트>          (싱글플레이 — 같은 프로세스의 서버)
//                테스트 세션   Studio 와 같은 planTestSession (GenesyraServer + 클라이언트 n — 127.0.0.1)
//              로그는 <프로젝트>/.sandbox/run/<이름>.log (캐시 폴더 — 빌드 · 패키지 밖)
//   IdeRunner  띄운 프로세스의 상태 · 끝 · 강제 끝 · 로그 꼬리 (새로 쓴 줄). 띄우기 · 끝내기는 앱이 넘긴 IProcessLauncher
//              (TestService 와 같은 인터페이스 — editor/services 는 플랫폼을 모른다)
//
// 디스크의 프로젝트를 쓴다 — 저장하지 않은 문서는 들어가지 않는다 (IDE 가 알린다).

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "editor/services/BuildService.hpp"
#include "editor/services/TestService.hpp"

namespace sbx::ecs {
class ComponentCatalog;
}

namespace sbx::ide::services {

class IdeBuild {
public:
    explicit IdeBuild(std::filesystem::path engineAssets = {});
    ~IdeBuild();
    IdeBuild(const IdeBuild&) = delete;
    IdeBuild& operator=(const IdeBuild&) = delete;

    [[nodiscard]] editor::services::BuildReport check(const std::filesystem::path& project) const;
    bool start(editor::services::BuildRequest request); // 돌고 있으면 false
    [[nodiscard]] bool running() const noexcept;
    [[nodiscard]] std::optional<editor::services::BuildReport> poll();
    [[nodiscard]] editor::services::BuildReport buildNow(const editor::services::BuildRequest& request) const; // 시험

private:
    std::unique_ptr<ecs::ComponentCatalog> m_catalog;
    std::unique_ptr<editor::services::BuildService> m_service;
};

enum class IdeRunKind : u8 { Play, TestSession };

// 테스트 세션 구성 (IDE-P8-02, ADR-0224) — 글 "<클라이언트 수> [latency=80,jitter=10,loss=0.05]" (사용자 설정 ide.json 의 runConfig)
struct IdeRunConfig {
    u32 clients = 2;                          // 1 ~ 4 (TestService::kMaxClients)
    editor::services::NetSimSettings netSim;  // 보내는 쪽 흉내 (한 방향 · ms · 0 ~ 0.5)
    bool operator==(const IdeRunConfig&) const = default;
};
// 틀리면 InvalidArgument (사람 말 이유) — 범위는 planTestSession 과 같다
[[nodiscard]] Expected<IdeRunConfig> parseIdeRunConfig(std::string_view text);
[[nodiscard]] std::string formatIdeRunConfig(const IdeRunConfig& config);

struct IdeRunPaths {
    std::filesystem::path clientExe; // GenesyraClient (비면 실행 못 함)
    std::filesystem::path serverExe; // GenesyraServer (테스트 세션)
};

[[nodiscard]] Expected<std::vector<editor::services::TestLaunch>> planIdeRun(IdeRunKind kind, const std::filesystem::path& project,
                                                                             const IdeRunPaths& paths, const IdeRunConfig& config = {});

// 터미널 한 줄 명령 (IDE-P11-01, ADR-0239) — Windows `powershell.exe -NoProfile -NonInteractive -Command <명령>` (출력 UTF-8), 그 밖
// `/bin/sh -c <명령>`. 작업 폴더는 TestLaunch::cwd (프로젝트). 표준 입력은 없다 (대화형 프로그램은 바로 끝난다 — PTY 는 [계획])
[[nodiscard]] std::vector<std::string> ideShellArgs(std::string_view command);

class IdeRunner {
public:
    struct Line {
        std::string label; // "게임" · "서버" · "player-1"
        std::string text;
    };

    explicit IdeRunner(editor::services::IProcessLauncher& launcher) : m_launcher(launcher) {}
    ~IdeRunner(); // 남은 프로세스를 끝낸다
    IdeRunner(const IdeRunner&) = delete;
    IdeRunner& operator=(const IdeRunner&) = delete;

    // 차례대로 띄운다 — 돌고 있으면 거절 (AlreadyExists). 하나라도 못 띄우면 띄운 것을 끝내고 그 오류
    Expected<void> start(const std::vector<editor::services::TestLaunch>& launches);
    // 끝난 프로세스를 거둔다 — 사람이 읽을 일 ("게임 끝남 (종료 코드 0)")
    [[nodiscard]] std::vector<std::string> poll();
    // 로그 파일에 새로 쓴 줄 (끝난 줄만 — 마지막 줄바꿈 뒤는 다음에). maxLines 까지
    [[nodiscard]] std::vector<Line> tail(usize maxLines = 200);
    void stopAll();
    [[nodiscard]] bool running() const noexcept;
    [[nodiscard]] const std::vector<editor::services::TestProcess>& processes() const noexcept { return m_processes; }

private:
    editor::services::IProcessLauncher& m_launcher;
    std::vector<editor::services::TestProcess> m_processes;
    std::vector<u64> m_read; // 프로세스마다 읽은 로그 바이트
};

} // namespace sbx::ide::services
