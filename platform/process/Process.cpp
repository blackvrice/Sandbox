#include "platform/process/Process.hpp"

#include <chrono>
#include <format>
#include <limits>
#include <thread>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace sbx::proc {
namespace {

#if defined(_WIN32)
std::wstring widen(const std::string& s) {
    if (s.empty()) {
        return {};
    }
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(static_cast<usize>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

// CommandLineToArgvW 가 그대로 되돌리는 따옴표 (역슬래시 · 큰따옴표 규칙)
void appendQuoted(std::wstring& cmd, const std::wstring& arg) {
    if (!arg.empty() && arg.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
        cmd += arg;
        return;
    }
    cmd += L'"';
    for (usize i = 0;; ++i) {
        usize backslashes = 0;
        while (i < arg.size() && arg[i] == L'\\') {
            ++i;
            ++backslashes;
        }
        if (i == arg.size()) {
            cmd.append(backslashes * 2, L'\\');
            break;
        }
        if (arg[i] == L'"') {
            cmd.append(backslashes * 2 + 1, L'\\');
            cmd += L'"';
        } else {
            cmd.append(backslashes, L'\\');
            cmd += arg[i];
        }
    }
    cmd += L'"';
}
#endif

} // namespace

Expected<ProcessResult> runProcess(std::span<const std::string> argv, const std::filesystem::path& cwd,
                                   usize maxOutputBytes) {
    if (argv.empty()) {
        return makeError(ErrorCode::InvalidArgument, "실행할 프로그램이 없다");
    }
    ProcessResult result;
#if defined(_WIN32)
    std::wstring cmd;
    for (usize i = 0; i < argv.size(); ++i) {
        if (i > 0) {
            cmd += L' ';
        }
        appendQuoted(cmd, widen(argv[i]));
    }
    SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE readEnd = nullptr;
    HANDLE writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, &sa, 0)) {
        return makeError(ErrorCode::IoError, "파이프를 만들 수 없다");
    }
    SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = writeEnd;
    si.hStdError = writeEnd;
    PROCESS_INFORMATION pi{};
    const std::wstring dir = cwd.empty() ? std::wstring() : cwd.wstring();
    const BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                   dir.empty() ? nullptr : dir.c_str(), &si, &pi);
    CloseHandle(writeEnd); // 자식만 쓴다 — 닫아야 자식이 끝나면 읽기가 EOF 를 본다
    if (!ok) {
        const DWORD err = GetLastError();
        CloseHandle(readEnd);
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
            return makeError(ErrorCode::NotFound, std::format("'{}' 를 찾을 수 없다", argv[0]));
        }
        return makeError(ErrorCode::IoError, std::format("'{}' 를 띄울 수 없다 (오류 {})", argv[0], err));
    }
    char buf[4096];
    DWORD got = 0;
    while (ReadFile(readEnd, buf, sizeof(buf), &got, nullptr) && got > 0) {
        if (result.output.size() < maxOutputBytes) {
            result.output.append(buf, got);
        }
    }
    CloseHandle(readEnd);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    result.exitCode = static_cast<int>(code);
#else
    int fds[2];
    if (pipe(fds) != 0) {
        return makeError(ErrorCode::IoError, "파이프를 만들 수 없다");
    }
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&actions, fds[1], STDERR_FILENO);
    posix_spawn_file_actions_addclose(&actions, fds[0]);
    posix_spawn_file_actions_addclose(&actions, fds[1]);
    if (!cwd.empty()) {
        posix_spawn_file_actions_addchdir_np(&actions, cwd.c_str()); // glibc 2.29+ · macOS 10.15+
    }
    std::vector<std::string> args(argv.begin(), argv.end());
    std::vector<char*> cargs;
    for (std::string& a : args) {
        cargs.push_back(a.data());
    }
    cargs.push_back(nullptr);
    pid_t pid = 0;
    const int rc = posix_spawnp(&pid, cargs[0], &actions, nullptr, cargs.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fds[1]);
    if (rc != 0) {
        close(fds[0]);
        if (rc == ENOENT) {
            return makeError(ErrorCode::NotFound, std::format("'{}' 를 찾을 수 없다", argv[0]));
        }
        return makeError(ErrorCode::IoError, std::format("'{}' 를 띄울 수 없다: {}", argv[0], std::strerror(rc)));
    }
    char buf[4096];
    ssize_t got = 0;
    while ((got = read(fds[0], buf, sizeof(buf))) > 0) {
        if (result.output.size() < maxOutputBytes) {
            result.output.append(buf, static_cast<usize>(got));
        }
    }
    close(fds[0]);
    int status = 0;
    waitpid(pid, &status, 0);
    result.exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : 128;
#endif
    return result;
}

// ---- spawnProcess (v0.8 ST-06-9) ----

#if defined(_WIN32)
struct ChildProcess::Impl {
    HANDLE process = nullptr;
    HANDLE job = nullptr; // KILL_ON_JOB_CLOSE — 부모가 어떻게 끝나든 자식도 끝난다
    DWORD pid = 0;
    std::optional<int> exit;
    ~Impl() {
        if (process != nullptr) {
            if (!exit) {
                TerminateProcess(process, 1);
                WaitForSingleObject(process, 2000);
            }
            CloseHandle(process);
        }
        if (job != nullptr) {
            CloseHandle(job);
        }
    }
};

ChildProcess::ChildProcess(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {}
ChildProcess::~ChildProcess() = default;

std::optional<int> ChildProcess::poll() {
    if (!m_impl->exit && WaitForSingleObject(m_impl->process, 0) == WAIT_OBJECT_0) {
        DWORD code = 0;
        GetExitCodeProcess(m_impl->process, &code);
        m_impl->exit = static_cast<int>(code);
    }
    return m_impl->exit;
}

void ChildProcess::terminate() {
    if (!poll()) {
        // Job 전체 — 셸 (IDE 터미널의 cmd /c …) 이 띄운 자손까지 지금 끝낸다 (PR #1 리뷰). 프로세스만 끝내면 자손은 이 객체가 사라져
        // Job 이 닫힐 때까지 (KILL_ON_JOB_CLOSE) 돈다. Job 에 넣지 못했으면 (오래된 OS 의 겹친 Job) 그 프로세스만
        if (m_impl->job == nullptr || TerminateJobObject(m_impl->job, 1) == FALSE) {
            TerminateProcess(m_impl->process, 1);
        }
    }
}

bool ChildProcess::waitFor(u32 ms) {
    if (!m_impl->exit) {
        WaitForSingleObject(m_impl->process, ms);
    }
    return poll().has_value();
}

u64 ChildProcess::pid() const noexcept {
    return m_impl->pid;
}

Expected<std::unique_ptr<ChildProcess>> spawnProcess(std::span<const std::string> argv, const SpawnOptions& options) {
    if (argv.empty()) {
        return makeError(ErrorCode::InvalidArgument, "실행할 프로그램이 없다");
    }
    std::wstring cmd;
    for (usize i = 0; i < argv.size(); ++i) {
        if (i > 0) {
            cmd += L' ';
        }
        appendQuoted(cmd, widen(argv[i]));
    }
    SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    const std::wstring logPath = options.logFile.empty() ? std::wstring(L"NUL") : options.logFile.wstring();
    HANDLE out = CreateFileW(logPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE) {
        return makeError(ErrorCode::IoError, std::format("로그 파일을 열 수 없다 (오류 {})", GetLastError()),
                         options.logFile.generic_string());
    }
    HANDLE in = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = in;
    si.hStdOutput = out;
    si.hStdError = out;
    PROCESS_INFORMATION pi{};
    const std::wstring dir = options.cwd.empty() ? std::wstring() : options.cwd.wstring();
    // 콘솔 프로그램 (GenesyraServer) 은 창 없이 · 창 프로그램 (GenesyraClient) 은 자기 창. 멈춘 채 만들어 Job 에 넣고
    // 푼다
    const BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED,
                                   nullptr, dir.empty() ? nullptr : dir.c_str(), &si, &pi);
    CloseHandle(out);
    if (in != INVALID_HANDLE_VALUE) {
        CloseHandle(in);
    }
    if (!ok) {
        const DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
            return makeError(ErrorCode::NotFound, std::format("'{}' 를 찾을 수 없다", argv[0]));
        }
        return makeError(ErrorCode::IoError, std::format("'{}' 를 띄울 수 없다 (오류 {})", argv[0], err));
    }
    auto impl = std::make_unique<ChildProcess::Impl>();
    impl->process = pi.hProcess;
    impl->pid = pi.dwProcessId;
    impl->job = CreateJobObjectW(nullptr, nullptr);
    if (impl->job != nullptr) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(impl->job, JobObjectExtendedLimitInformation, &info, sizeof(info));
        AssignProcessToJobObject(impl->job, pi.hProcess); // 실패해도 (오래된 OS 의 겹친 Job) 소멸자가 끝낸다
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    return std::make_unique<ChildProcess>(std::move(impl));
}

Expected<u64> spawnDetached(std::span<const std::string> argv, const std::filesystem::path& cwd) {
    if (argv.empty()) {
        return makeError(ErrorCode::InvalidArgument, "실행할 프로그램이 없다");
    }
    std::wstring cmd;
    for (usize i = 0; i < argv.size(); ++i) {
        if (i > 0) {
            cmd += L' ';
        }
        appendQuoted(cmd, widen(argv[i]));
    }
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    const std::wstring dir = cwd.empty() ? std::wstring() : cwd.wstring();
    // 부모가 KILL_ON_JOB_CLOSE Job 안이면 (IDE 가 띄운 Studio 테스트 세션 등) 자식도 같이 죽는다 — 밖으로 나가 보고, 막혀 있으면 그 안에서.
    // CREATE_NO_WINDOW: 콘솔 프로그램 (GenesyraServer — genesyra server start) 이 부모의 콘솔에 붙지 않는다 — 출력이 사용자의 터미널에 섞이거나
    // 터미널을 닫을 때 같이 끝나지 않게 (창 프로그램에는 효과 없음)
    DWORD flags = CREATE_NEW_PROCESS_GROUP | CREATE_BREAKAWAY_FROM_JOB | CREATE_NO_WINDOW;
    BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, flags, nullptr, dir.empty() ? nullptr : dir.c_str(), &si, &pi);
    if (!ok && GetLastError() == ERROR_ACCESS_DENIED) {
        flags &= ~static_cast<DWORD>(CREATE_BREAKAWAY_FROM_JOB);
        ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, flags, nullptr, dir.empty() ? nullptr : dir.c_str(), &si, &pi);
    }
    if (!ok) {
        const DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
            return makeError(ErrorCode::NotFound, std::format("'{}' 를 찾을 수 없다", argv[0]));
        }
        return makeError(ErrorCode::IoError, std::format("'{}' 를 띄울 수 없다 (오류 {})", argv[0], err));
    }
    const u64 pid = pi.dwProcessId;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return pid;
}

bool processAlive(u64 pid) {
    if (pid == 0 || pid > 0xFFFFFFFFull) {
        return false;
    }
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
    if (h == nullptr) {
        return GetLastError() == ERROR_ACCESS_DENIED; // 있지만 열 수 없다 (다른 사용자 · 보호된 프로세스)
    }
    DWORD code = 0;
    const BOOL ok = GetExitCodeProcess(h, &code);
    CloseHandle(h);
    return ok != FALSE && code == STILL_ACTIVE;
}

u64 currentProcessId() {
    return GetCurrentProcessId();
}
#else
struct ChildProcess::Impl {
    pid_t pid = 0;
    std::optional<int> exit;
    ~Impl() {
        if (pid > 0 && !exit) {
            // 프로세스 그룹 전체 (spawnProcess 가 자식을 자기 그룹의 우두머리로 띄운다 — 셸의 자손까지)
            if (kill(-pid, SIGKILL) != 0) {
                kill(pid, SIGKILL);
            }
            int status = 0;
            waitpid(pid, &status, 0);
        }
    }
};

ChildProcess::ChildProcess(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {}
ChildProcess::~ChildProcess() = default;

std::optional<int> ChildProcess::poll() {
    if (!m_impl->exit) {
        int status = 0;
        if (waitpid(m_impl->pid, &status, WNOHANG) == m_impl->pid) {
            m_impl->exit = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + (WIFSIGNALED(status) ? WTERMSIG(status) : 0);
        }
    }
    return m_impl->exit;
}

void ChildProcess::terminate() {
    if (!poll()) {
        // 그룹 전체 — IDE 터미널의 sh -c … 가 띄운 자손까지 (PR #1 리뷰). 그룹을 만들지 못했으면 그 프로세스만
        if (kill(-m_impl->pid, SIGTERM) != 0) {
            kill(m_impl->pid, SIGTERM);
        }
    }
}

bool ChildProcess::waitFor(u32 ms) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (!poll() && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return poll().has_value();
}

u64 ChildProcess::pid() const noexcept {
    return static_cast<u64>(m_impl->pid);
}

Expected<std::unique_ptr<ChildProcess>> spawnProcess(std::span<const std::string> argv, const SpawnOptions& options) {
    if (argv.empty()) {
        return makeError(ErrorCode::InvalidArgument, "실행할 프로그램이 없다");
    }
    const std::string logPath = options.logFile.empty() ? std::string("/dev/null") : options.logFile.string();
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, logPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    posix_spawn_file_actions_adddup2(&actions, STDOUT_FILENO, STDERR_FILENO);
    const std::string dir = options.cwd.string();
    if (!dir.empty()) {
        posix_spawn_file_actions_addchdir_np(&actions, dir.c_str());
    }
    std::vector<std::string> args(argv.begin(), argv.end());
    std::vector<char*> cargs;
    for (std::string& a : args) {
        cargs.push_back(a.data());
    }
    cargs.push_back(nullptr);
    // 자식을 새 프로세스 그룹의 우두머리로 (pgid = 자식 pid) — terminate · 소멸이 kill(-pid) 로 자손까지 끝낸다
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attr, 0);
    pid_t pid = 0;
    const int rc = posix_spawnp(&pid, cargs[0], &actions, &attr, cargs.data(), environ);
    posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&actions);
    if (rc != 0) {
        if (rc == ENOENT) {
            return makeError(ErrorCode::NotFound, std::format("'{}' 를 찾을 수 없다", argv[0]));
        }
        return makeError(ErrorCode::IoError, std::format("'{}' 를 띄울 수 없다: {}", argv[0], std::strerror(rc)));
    }
    auto impl = std::make_unique<ChildProcess::Impl>();
    impl->pid = pid;
    return std::make_unique<ChildProcess>(std::move(impl));
}

Expected<u64> spawnDetached(std::span<const std::string> argv, const std::filesystem::path& cwd) {
    if (argv.empty()) {
        return makeError(ErrorCode::InvalidArgument, "실행할 프로그램이 없다");
    }
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_adddup2(&actions, STDOUT_FILENO, STDERR_FILENO);
    const std::string dir = cwd.string();
    if (!dir.empty()) {
        posix_spawn_file_actions_addchdir_np(&actions, dir.c_str());
    }
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
#if defined(POSIX_SPAWN_SETSID)
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSID); // 새 세션 — 부모의 터미널 · 신호 묶음 밖
#endif
    std::vector<std::string> args(argv.begin(), argv.end());
    std::vector<char*> cargs;
    for (std::string& a : args) {
        cargs.push_back(a.data());
    }
    cargs.push_back(nullptr);
    pid_t pid = 0;
    const int rc = posix_spawnp(&pid, cargs[0], &actions, &attr, cargs.data(), environ);
    posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&actions);
    if (rc != 0) {
        if (rc == ENOENT) {
            return makeError(ErrorCode::NotFound, std::format("'{}' 를 찾을 수 없다", argv[0]));
        }
        return makeError(ErrorCode::IoError, std::format("'{}' 를 띄울 수 없다: {}", argv[0], std::strerror(rc)));
    }
    return static_cast<u64>(pid);
}

bool processAlive(u64 pid) {
    if (pid == 0 || pid > static_cast<u64>(std::numeric_limits<pid_t>::max())) {
        return false;
    }
    const auto p = static_cast<pid_t>(pid);
    int status = 0;
    const pid_t reaped = waitpid(p, &status, WNOHANG); // 이 프로세스의 자식이면 거둔다 — 좀비는 kill(0) 에 산 것으로 보인다
    if (reaped == p) {
        return false;
    }
    if (reaped == 0) {
        return true; // 자식이고 아직 돈다
    }
    return kill(p, 0) == 0 || errno == EPERM; // 자식이 아니다 (ECHILD) — 있는지만
}

u64 currentProcessId() {
    return static_cast<u64>(getpid());
}
#endif

} // namespace sbx::proc
