#pragma once
// 셸 없이 프로세스 하나를 띄우고 끝날 때까지 기다린다. 타깃 GenesyraProcess — 의존 Foundation 만 (sbx 의 git ·
// 클라이언트의 curl 이 함께 쓴다, v0.5 M1-T4 에 tools/sbx 에서 옮겼다 — v0.4 M2-T2 · ADR-0072 · ADR-0084). argv 를
// 그대로 넘긴다 (Windows 는 CommandLineToArgvW 규칙으로 따옴표를 붙여 CreateProcessW, 그 밖은 posix_spawnp) — 인자가 셸
// 문법으로 읽히지 않는다. stdout · stderr 를 합쳐 모은다 (maxOutputBytes 까지). 실행 파일을 찾을 수 없으면 NotFound.
// 시간 제한은 없다 — 부르는 프로그램의 옵션으로 (curl --max-time)
//
// spawnProcess (v0.8 ST-06-9 — Studio TestService 의 서버 + N 클라이언트, ADR-0115): 기다리지 않고 띄운다. 출력은 로그
// 파일로 (파이프는 읽지 않으면 자식이 막힌다). 끝 = poll (종료 코드) · terminate (Windows 강제 · POSIX SIGTERM — 테스트 세션은 저장할 것이
// 없다). ChildProcess 가 없어지면 아직 도는 자식을 끝낸다. Windows 는 Job 객체 (KILL_ON_JOB_CLOSE) 에 넣어 부모가
// 충돌로 죽어도 자식이 남지 않는다 (POSIX 는 소멸자에서만 — [계획] PR_SET_PDEATHSIG)

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>

#include "foundation/types/Error.hpp"

namespace sbx::proc {

inline constexpr usize kDefaultMaxOutputBytes = usize{1} << 20; // 1 MiB

struct ProcessResult {
    int exitCode = 0;
    std::string output; // stdout + stderr
};

[[nodiscard]] Expected<ProcessResult> runProcess(std::span<const std::string> argv, const std::filesystem::path& cwd,
                                                 usize maxOutputBytes = kDefaultMaxOutputBytes);

struct SpawnOptions {
    std::filesystem::path cwd;     // 비면 부모의 작업 폴더
    std::filesystem::path logFile; // stdout + stderr (새로 쓴다). 비면 버린다
};

class ChildProcess {
public:
    ChildProcess(const ChildProcess&) = delete;
    ChildProcess& operator=(const ChildProcess&) = delete;
    ~ChildProcess(); // 아직 돌면 끝내고 기다린다

    // 끝났으면 종료 코드 (강제로 끝냈으면 Windows 1 · POSIX 128 + 신호), 돌고 있으면 nullopt
    [[nodiscard]] std::optional<int> poll();
    // Windows TerminateProcess (종료 코드 1), POSIX SIGTERM (받는 프로그램이 깨끗이 끝낼 수 있다 — 서버는 멈추고 0)
    void terminate();
    // ms 동안 끝나기를 기다린다 — 끝났으면 true
    bool waitFor(u32 ms);
    [[nodiscard]] u64 pid() const noexcept;

    struct Impl;
    explicit ChildProcess(std::unique_ptr<Impl> impl);

private:
    std::unique_ptr<Impl> m_impl;
};

[[nodiscard]] Expected<std::unique_ptr<ChildProcess>> spawnProcess(std::span<const std::string> argv,
                                                                   const SpawnOptions& options = {});

// 띄우고 놓는다 (IDE-P10-01, ADR-0235 — Studio 가 GenesyraIDE 를): 기다리지도 끝내지도 않는다 — 부르는 프로그램이 끝나도 남는다. 입출력은
// 버린다 (NUL · /dev/null). Windows 는 상속 핸들 없이 · 부모의 Job 밖으로 (CREATE_BREAKAWAY_FROM_JOB — Job 이 허락하지 않으면 그 안에서),
// POSIX 는 새 세션 (POSIX_SPAWN_SETSID 가 있으면). 돌려주는 것은 pid. [계획] POSIX 는 끝난 자식을 거두지 않는다 (부모가 끝날 때까지 좀비)
[[nodiscard]] Expected<u64> spawnDetached(std::span<const std::string> argv, const std::filesystem::path& cwd = {});

// pid 의 프로세스가 아직 도는가 (APP-E-03 — genesyra server stop · list, ADR-0245). Windows OpenProcess + GetExitCodeProcess
// (STILL_ACTIVE · 열 권한이 없으면 돈다고 본다), POSIX: 이 프로세스의 자식이면 waitpid(WNOHANG) 로 거두고 (좀비를 끝난 것으로),
// 아니면 kill(pid, 0). pid 는 끝난 뒤 다시 쓰일 수 있다 — 짧은 기다림 (멈춤 확인) 에만 쓴다. pid 0 은 늘 false
[[nodiscard]] bool processAlive(u64 pid);
[[nodiscard]] u64 currentProcessId();

} // namespace sbx::proc
