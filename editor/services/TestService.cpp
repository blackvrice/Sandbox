#include "editor/services/TestService.hpp"

#include <algorithm>
#include <filesystem>
#include <format>
#include <system_error>

#include "foundation/io/FileIo.hpp"

namespace sbx::editor::services {

namespace {

std::string pathArg(const std::filesystem::path& p) {
    const std::u8string u = p.generic_u8string();
    return {u.begin(), u.end()};
}

} // namespace

std::filesystem::path serverStopFile(const TestPlan& plan) {
    return plan.logDir / "server.stop";
}

std::string NetSimSettings::arg() const {
    return std::format("latency={},jitter={},loss={}", latencyMs, jitterMs, lossRate);
}

Expected<std::vector<TestLaunch>> planTestSession(const TestPlan& plan) {
    if (plan.clients < 1 || plan.clients > TestService::kMaxClients) {
        return makeError(ErrorCode::InvalidArgument,
                         std::format("클라이언트 수 {} — 1 ~ {}", plan.clients, TestService::kMaxClients));
    }
    if (plan.port == 0) {
        return makeError(ErrorCode::InvalidArgument,
                         "테스트 세션의 포트는 1 ~ 65535 (클라이언트가 같은 포트로 접속한다)");
    }
    if (plan.project.empty() || plan.serverExe.empty() || plan.clientExe.empty() || plan.logDir.empty()) {
        return makeError(ErrorCode::InvalidArgument,
                         "테스트 세션 — 프로젝트 · 서버 · 클라이언트 · 로그 폴더가 필요하다");
    }
    const NetSimSettings& n = plan.netSim;
    const auto inRange = [](f64 v, f64 hi) { return v >= 0 && v <= hi; };
    if (!inRange(n.latencyMs, 2000) || !inRange(n.jitterMs, 2000) || !inRange(n.lossRate, 0.5)) {
        return makeError(ErrorCode::InvalidArgument, "지연 · 흔들림 0 ~ 2000 ms, 손실 0 ~ 0.5");
    }
    std::vector<TestLaunch> out;
    TestLaunch server{"서버",
                      {pathArg(plan.serverExe), "--world", pathArg(plan.project), "--port", std::to_string(plan.port),
                       "--bind", "127.0.0.1"},
                      plan.logDir / "server.log",
                      {}};
    if (n.active()) {
        server.argv.insert(server.argv.end(), {"--net-sim", n.arg()});
    }
    if (plan.headlessFrames > 0) {
        // 클라이언트가 모두 끝나면 TestService::poll 이 이 파일을 쓴다 → 서버가 깨끗이 끝난다 (종료 코드 0)
        server.argv.insert(server.argv.end(), {"--stop-file", pathArg(serverStopFile(plan))});
    }
    out.push_back(std::move(server));
    for (u32 i = 1; i <= plan.clients; ++i) {
        const std::string name = std::format("player-{}", i);
        TestLaunch c{name,
                     {pathArg(plan.clientExe), "--connect", std::format("127.0.0.1:{}", plan.port), "--name", name},
                     plan.logDir / (name + ".log"),
                     {}};
        // 게임 프로젝트의 팩은 그 프로젝트의 content/ 에 있다 (ADR-0041) — 클라이언트의 기본 콘텐츠 (엔진 content/) 에는 없으니
        // 서버가 그 팩을 알리면 클라이언트가 여기서 읽는다. 없으면 (세이브 폴더 · 시나리오) 기본 그대로
        if (std::error_code ec; std::filesystem::is_directory(plan.project / "content", ec)) {
            c.argv.insert(c.argv.end(), {"--content", pathArg(plan.project / "content")});
        }
        if (n.active()) {
            c.argv.insert(c.argv.end(), {"--net-sim", n.arg()});
        }
        if (plan.headlessFrames > 0) {
            c.argv.insert(c.argv.end(), {"--headless", "--frames", std::to_string(plan.headlessFrames), "--fps", "60"});
        }
        out.push_back(std::move(c));
    }
    return out;
}

TestService::~TestService() {
    stopAll();
}

Expected<void> TestService::start(const TestPlan& plan) {
    if (running()) {
        return makeError(ErrorCode::AlreadyExists, "테스트 세션이 이미 돌고 있다 — 먼저 모두 끝낸다");
    }
    Expected<std::vector<TestLaunch>> launches = planTestSession(plan);
    if (!launches) {
        return std::unexpected(launches.error());
    }
    m_processes.clear();
    m_serverStopRequested = false;
    m_serverStopFile = plan.headlessFrames > 0 ? serverStopFile(plan) : std::filesystem::path();
    if (!m_serverStopFile.empty()) {
        std::error_code ec; // 앞 세션이 남긴 멈춤 파일이면 새 서버가 바로 끝난다
        std::filesystem::remove(m_serverStopFile, ec);
    }
    for (const TestLaunch& l : *launches) {
        Expected<u32> h = m_launcher.launch(l);
        if (!h) {
            stopAll();
            return makeError(h.error().code, std::format("{} 을 띄우지 못했다 — {}", l.label, h.error().message),
                             h.error().context);
        }
        m_processes.push_back({l.label, l.log, *h, TestProcessState::Running, 0});
    }
    return {};
}

std::vector<std::string> TestService::poll() {
    std::vector<std::string> events;
    for (TestProcess& p : m_processes) {
        if (p.state != TestProcessState::Running) {
            continue;
        }
        if (const std::optional<int> code = m_launcher.exitCode(p.handle)) {
            p.state = TestProcessState::Exited;
            p.exitCode = *code;
            events.push_back(std::format("{} 끝남 (종료 코드 {}) — 로그 {}", p.label, *code, pathArg(p.log)));
        }
    }
    // 자동 시험: 클라이언트 (서버 뒤의 모두) 가 끝났고 서버가 돌면 — 멈춤 파일로 서버를 깨끗이 끝낸다
    if (!m_serverStopFile.empty() && !m_serverStopRequested && m_processes.size() > 1 &&
        m_processes.front().state == TestProcessState::Running &&
        std::ranges::none_of(m_processes.begin() + 1, m_processes.end(),
                             [](const TestProcess& p) { return p.state == TestProcessState::Running; })) {
        m_serverStopRequested = true;
        if (Expected<void> w = io::writeFileAtomic(m_serverStopFile, "stop\n"); w) {
            events.push_back("클라이언트가 모두 끝났다 — 서버를 멈춘다 (멈춤 파일)");
        } else {
            events.push_back(std::format("서버 멈춤 파일을 쓰지 못했다 — {} (끝내기로 멈춘다)", w.error().describe()));
            stopAll();
        }
    }
    return events;
}

void TestService::stopAll() {
    for (TestProcess& p : m_processes) {
        if (p.state == TestProcessState::Running) {
            m_launcher.stop(p.handle);
            p.state = TestProcessState::Stopped;
        }
    }
}

bool TestService::running() const noexcept {
    return std::ranges::any_of(m_processes, [](const TestProcess& p) { return p.state == TestProcessState::Running; });
}

bool TestService::succeeded() const noexcept {
    return !m_processes.empty() && std::ranges::all_of(m_processes, [](const TestProcess& p) {
        return p.state == TestProcessState::Exited && p.exitCode == 0;
    });
}

} // namespace sbx::editor::services
