#include "ide/services/IdeRun.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <format>
#include <fstream>
#include <utility>

#include "core/components/RegisterCoreComponents.hpp"
#include "core/ecs/ComponentCatalog.hpp"
#include "foundation/BuildInfo.hpp"

namespace sbx::ide::services {

namespace fs = std::filesystem;
using editor::services::TestLaunch;
using editor::services::TestProcess;
using editor::services::TestProcessState;

namespace {

std::string utf8(const fs::path& p) {
    const std::u8string s = p.generic_u8string();
    return std::string(s.begin(), s.end());
}

} // namespace

// ---- IdeBuild ----

IdeBuild::IdeBuild(fs::path engineAssets) : m_catalog(std::make_unique<ecs::ComponentCatalog>()) {
    (void)comp::registerCoreComponents(*m_catalog); // 엔진 컴포넌트 — 실패는 검사가 모르는 컴포넌트로 알린다
    m_service = std::make_unique<editor::services::BuildService>(
        *m_catalog, SemVer{build::kVersionMajor, build::kVersionMinor, build::kVersionPatch, {}, {}}, std::move(engineAssets));
}

IdeBuild::~IdeBuild() = default; // 서비스 (일꾼을 기다린다) 가 카탈로그보다 먼저 — 멤버 차례의 거꾸로

editor::services::BuildReport IdeBuild::check(const fs::path& project) const {
    return m_service->check(project);
}

bool IdeBuild::start(editor::services::BuildRequest request) {
    return m_service->start(std::move(request));
}

bool IdeBuild::running() const noexcept {
    return m_service->running();
}

std::optional<editor::services::BuildReport> IdeBuild::poll() {
    return m_service->poll();
}

editor::services::BuildReport IdeBuild::buildNow(const editor::services::BuildRequest& request) const {
    return m_service->buildNow(request);
}

// ---- 실행 구성 ----

Expected<IdeRunConfig> parseIdeRunConfig(std::string_view text) {
    const auto bad = [](std::string why) {
        return makeError(ErrorCode::InvalidArgument, why + " — 예: \"2\" · \"3 latency=80,jitter=10,loss=0.05\"");
    };
    while (!text.empty() && text.front() == ' ') {
        text.remove_prefix(1);
    }
    while (!text.empty() && text.back() == ' ') {
        text.remove_suffix(1);
    }
    const usize space = text.find(' ');
    const std::string_view count = text.substr(0, space);
    std::string_view rest = space == std::string_view::npos ? std::string_view() : text.substr(space + 1);
    IdeRunConfig c;
    u32 n = 0;
    if (count.empty() || std::from_chars(count.data(), count.data() + count.size(), n).ptr != count.data() + count.size()) {
        return bad(std::format("클라이언트 수 '{}' 가 수가 아니다", count));
    }
    if (n < 1 || n > editor::services::TestService::kMaxClients) {
        return bad(std::format("클라이언트 수 {} — 1 ~ {}", n, editor::services::TestService::kMaxClients));
    }
    c.clients = n;
    while (!rest.empty() && rest.front() == ' ') {
        rest.remove_prefix(1);
    }
    while (!rest.empty()) {
        const usize comma = rest.find(',');
        const std::string_view kv = rest.substr(0, comma);
        rest = comma == std::string_view::npos ? std::string_view() : rest.substr(comma + 1);
        const usize eq = kv.find('=');
        if (eq == std::string_view::npos) {
            return bad(std::format("'{}' — 키=값", kv));
        }
        const std::string_view key = kv.substr(0, eq);
        const std::string value(kv.substr(eq + 1));
        // strtod — 부동소수 from_chars 가 없는 표준 라이브러리 (macOS libc++) 가 있다 (ClientOptions · SimulatedTransport 와 같은 길)
        char* end = nullptr;
        const f64 v = value.empty() ? 0.0 : std::strtod(value.c_str(), &end);
        if (value.empty() || end != value.c_str() + value.size()) {
            return bad(std::format("{} 의 값 '{}' 가 수가 아니다", key, value));
        }
        if (key == "latency" && v >= 0 && v <= 2000) {
            c.netSim.latencyMs = v;
        } else if (key == "jitter" && v >= 0 && v <= 2000) {
            c.netSim.jitterMs = v;
        } else if (key == "loss" && v >= 0 && v <= 0.5) {
            c.netSim.lossRate = v;
        } else {
            return bad(std::format("'{}' — latency · jitter 0 ~ 2000 (ms), loss 0 ~ 0.5", kv));
        }
    }
    return c;
}

std::string formatIdeRunConfig(const IdeRunConfig& config) {
    return config.netSim.active() ? std::format("{} {}", config.clients, config.netSim.arg()) : std::to_string(config.clients);
}

// ---- 실행 계획 ----

Expected<std::vector<TestLaunch>> planIdeRun(IdeRunKind kind, const fs::path& project, const IdeRunPaths& paths, const IdeRunConfig& config) {
    if (project.empty()) {
        return makeError(ErrorCode::InvalidArgument, "프로젝트가 없다");
    }
    if (paths.clientExe.empty()) {
        return makeError(ErrorCode::NotFound, "GenesyraClient 실행 파일을 모른다 (IDE 옆에 없다)");
    }
    const fs::path logDir = project / ".sandbox" / "run";
    if (kind == IdeRunKind::Play) {
        return std::vector<TestLaunch>{
            TestLaunch{"게임", {utf8(paths.clientExe), "--world", utf8(project)}, logDir / "play.log", {}}};
    }
    if (paths.serverExe.empty()) {
        return makeError(ErrorCode::NotFound, "GenesyraServer 실행 파일을 모른다 (IDE 옆에 없다)");
    }
    editor::services::TestPlan plan;
    plan.project = project;
    plan.clients = config.clients;
    plan.netSim = config.netSim;
    plan.serverExe = paths.serverExe;
    plan.clientExe = paths.clientExe;
    plan.logDir = logDir;
    return editor::services::planTestSession(plan);
}

// ---- IdeRunner ----

IdeRunner::~IdeRunner() {
    stopAll();
}

Expected<void> IdeRunner::start(const std::vector<TestLaunch>& launches) {
    if (running()) {
        return makeError(ErrorCode::AlreadyExists, "이미 실행 중이다 — 먼저 중지한다 (Shift+F5)");
    }
    m_processes.clear();
    m_read.clear();
    for (const TestLaunch& l : launches) {
        Expected<u32> h = m_launcher.launch(l);
        if (!h) {
            stopAll();
            return makeError(h.error().code, std::format("{} 을 띄우지 못했다 — {}", l.label, h.error().message), h.error().context);
        }
        m_processes.push_back({l.label, l.log, *h, TestProcessState::Running, 0});
        m_read.push_back(0);
    }
    return {};
}

std::vector<std::string> ideShellArgs(std::string_view command) {
#if defined(_WIN32)
    // cmd.exe 는 백슬래시로 감싼 따옴표를 모른다 (띄우는 쪽이 CommandLineToArgvW 규칙으로 따옴표를 붙인다) — PowerShell 은 그 규칙대로 읽는다.
    // 출력은 UTF-8 로 (로그 파일 — 한글 경로 · 메시지)
    return {"powershell.exe", "-NoLogo", "-NoProfile", "-NonInteractive", "-Command",
            "$OutputEncoding = [Console]::OutputEncoding = [Text.Encoding]::UTF8; " + std::string(command)};
#else
    return {"/bin/sh", "-c", std::string(command)};
#endif
}

std::vector<std::string> IdeRunner::poll() {
    std::vector<std::string> events;
    for (TestProcess& p : m_processes) {
        if (p.state != TestProcessState::Running) {
            continue;
        }
        if (const std::optional<int> code = m_launcher.exitCode(p.handle)) {
            p.state = TestProcessState::Exited;
            p.exitCode = *code;
            events.push_back(std::format("{} 끝남 (종료 코드 {}) — 로그 {}", p.label, *code, utf8(p.log)));
        }
    }
    return events;
}

std::vector<IdeRunner::Line> IdeRunner::tail(usize maxLines) {
    std::vector<Line> out;
    for (usize i = 0; i < m_processes.size() && out.size() < maxLines; ++i) {
        std::ifstream in(m_processes[i].log, std::ios::binary);
        if (!in) {
            continue; // 아직 만들지 않았다
        }
        in.seekg(0, std::ios::end);
        const auto size = static_cast<u64>(in.tellg());
        if (size <= m_read[i]) {
            continue;
        }
        in.seekg(static_cast<std::streamoff>(m_read[i]));
        std::string chunk(static_cast<usize>(std::min<u64>(size - m_read[i], u64{1} << 20)), '\0');
        in.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
        // 끝난 줄만 — 마지막 줄바꿈 뒤 (아직 쓰는 중) 는 다음에
        usize at = 0;
        for (usize nl = chunk.find('\n'); nl != std::string::npos && out.size() < maxLines; nl = chunk.find('\n', at)) {
            std::string line = chunk.substr(at, nl - at);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            out.push_back({m_processes[i].label, std::move(line)});
            at = nl + 1;
        }
        m_read[i] += at;
    }
    return out;
}

void IdeRunner::stopAll() {
    for (TestProcess& p : m_processes) {
        if (p.state == TestProcessState::Running) {
            m_launcher.stop(p.handle);
            p.state = TestProcessState::Stopped;
        }
    }
}

bool IdeRunner::running() const noexcept {
    return std::ranges::any_of(m_processes, [](const TestProcess& p) { return p.state == TestProcessState::Running; });
}

} // namespace sbx::ide::services
