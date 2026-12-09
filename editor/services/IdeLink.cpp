#include "editor/services/IdeLink.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <format>
#include <random>
#include <system_error>

#include <nlohmann/json.hpp>

#include "foundation/io/AppPaths.hpp"
#include "foundation/io/FileIo.hpp"

namespace sbx::editor::services {

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kInstanceFormat = "sandbox.ipc.ide";
constexpr std::string_view kRequestFormat = "sandbox.ipc.request";
constexpr i64 kMaxPosition = 10'000'000;

std::string utf8(const fs::path& p) {
    const std::u8string s = p.generic_u8string();
    return {s.begin(), s.end()};
}

fs::path fromUtf8(std::string_view s) {
    return fs::path(std::u8string(s.begin(), s.end()));
}

i64 msFromSeconds(double s) {
    return static_cast<i64>(s * 1000.0);
}

// 기록 파일 하나 읽기
std::optional<IdeInstance> readInstance(const fs::path& file) {
    auto text = io::readFile(file);
    if (!text) {
        return std::nullopt;
    }
    const nlohmann::json j = nlohmann::json::parse(*text, nullptr, false);
    if (!j.is_object() || j.value("format", std::string()) != kInstanceFormat || !j.contains("version") || !j["version"].is_number_unsigned() ||
        j["version"].get<u32>() != kIdeLinkVersion) {
        return std::nullopt;
    }
    IdeInstance out;
    out.id = j.value("id", std::string());
    out.project = fromUtf8(j.value("project", std::string()));
    out.heartbeatMs = j.value("heartbeatMs", i64{0});
    if (out.id.empty()) {
        return std::nullopt;
    }
    return out;
}

std::string randomHex() {
    std::random_device rd;
    std::mt19937_64 gen((static_cast<u64>(rd()) << 32) ^ rd() ^ static_cast<u64>(nowUnixMs()));
    return std::format("{:016x}", gen());
}

} // namespace

i64 nowUnixMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

fs::path defaultIdeLinkDir() {
    return io::userConfigDir() / "ipc";
}

bool sameProjectPath(const fs::path& a, const fs::path& b) {
    if (a.empty() || b.empty()) {
        return false;
    }
    std::error_code ec;
    fs::path x = fs::weakly_canonical(fs::absolute(a, ec), ec).lexically_normal();
    fs::path y = fs::weakly_canonical(fs::absolute(b, ec), ec).lexically_normal();
    std::string sx = utf8(x);
    std::string sy = utf8(y);
    while (sx.size() > 1 && sx.back() == '/') {
        sx.pop_back();
    }
    while (sy.size() > 1 && sy.back() == '/') {
        sy.pop_back();
    }
#ifdef _WIN32
    // Windows 경로는 대소문자를 가리지 않는다 (ASCII 만 접는다 — 드라이브 글자 · 영문 폴더)
    const auto lower = [](std::string& s) {
        std::ranges::transform(s, s.begin(), [](char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; });
    };
    lower(sx);
    lower(sy);
#endif
    return sx == sy;
}

// ---- 요청 글 ----

std::string formatOpenRequest(const IdeOpenRequest& request) {
    const nlohmann::json j = {{"format", kRequestFormat}, {"version", kIdeLinkVersion}, {"kind", "openFile"},
                              {"project", utf8(request.project)}, {"path", request.path}, {"line", request.line},
                              {"column", request.column}, {"from", request.from}};
    return j.dump();
}

Expected<IdeOpenRequest> parseOpenRequest(std::string_view json) {
    const nlohmann::json j = nlohmann::json::parse(json, nullptr, false);
    if (!j.is_object() || j.value("format", std::string()) != kRequestFormat) {
        return makeError(ErrorCode::ParseError, "요청이 아니다 (format)");
    }
    if (!j.contains("version") || !j["version"].is_number_unsigned()) {
        return makeError(ErrorCode::ParseError, "요청에 version 이 없다");
    }
    if (const u32 v = j["version"].get<u32>(); v != kIdeLinkVersion) {
        return makeError(ErrorCode::VersionMismatch, std::format("요청 판 {} — 이 IDE 는 {} 만 안다", v, kIdeLinkVersion));
    }
    if (j.value("kind", std::string()) != "openFile") {
        return makeError(ErrorCode::Unsupported, std::format("모르는 요청 '{}'", j.value("kind", std::string())));
    }
    IdeOpenRequest r;
    if (!j.contains("project") || !j["project"].is_string() || !j.contains("path") || !j["path"].is_string()) {
        return makeError(ErrorCode::ParseError, "요청에 project · path 가 없다");
    }
    r.project = fromUtf8(j["project"].get<std::string>());
    r.path = j["path"].get<std::string>();
    for (const auto& [key, out] : {std::pair<const char*, u32*>{"line", &r.line}, std::pair<const char*, u32*>{"column", &r.column}}) {
        if (!j.contains(key)) {
            continue;
        }
        if (!j[key].is_number_integer() || j[key].get<i64>() < 0 || j[key].get<i64>() > kMaxPosition) {
            return makeError(ErrorCode::ParseError, std::format("요청의 {} 가 범위 밖", key));
        }
        *out = static_cast<u32>(j[key].get<i64>());
    }
    r.from = j.value("from", std::string());
    if (r.project.empty() || r.path.empty()) {
        return makeError(ErrorCode::ParseError, "요청의 project · path 가 비었다");
    }
    return r;
}

// ---- 보내는 쪽 ----

std::vector<IdeInstance> liveIdeInstances(const fs::path& dir, i64 nowMs) {
    std::vector<IdeInstance> out;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path& p = it->path();
        const std::string name = p.filename().string();
        if (!name.starts_with("ide-") || p.extension() != ".json") {
            continue;
        }
        if (auto inst = readInstance(p); inst && std::abs(nowMs - inst->heartbeatMs) <= msFromSeconds(kIdeStaleSeconds)) {
            out.push_back(std::move(*inst));
        }
    }
    std::ranges::sort(out, [](const IdeInstance& a, const IdeInstance& b) { return a.heartbeatMs > b.heartbeatMs; });
    return out;
}

std::optional<IdeInstance> findIdeFor(const fs::path& dir, const fs::path& project, i64 nowMs) {
    for (IdeInstance& i : liveIdeInstances(dir, nowMs)) {
        if (sameProjectPath(i.project, project)) {
            return std::move(i);
        }
    }
    return std::nullopt;
}

Expected<fs::path> sendOpenRequest(const fs::path& dir, const IdeInstance& to, const IdeOpenRequest& request, i64 nowMs) {
    static std::atomic<u32> counter{0};
    const fs::path inbox = dir / ("ide-" + to.id);
    std::error_code ec;
    if (!fs::is_directory(inbox, ec)) {
        return makeError(ErrorCode::NotFound, "그 IDE 의 받은 편지함이 없다 (끝났다)", io::displayPath(inbox));
    }
    const fs::path file = inbox / std::format("{:016}-{:04}-{}.json", nowMs, counter.fetch_add(1) % 10000, randomHex().substr(0, 8));
    if (auto w = io::writeFileAtomic(file, formatOpenRequest(request)); !w) {
        return std::unexpected(w.error());
    }
    return file;
}

std::vector<std::string> ideLaunchArgs(const IdeOpenRequest& request) {
    std::vector<std::string> args{"--project", utf8(request.project)};
    if (request.path.empty()) {
        return args;
    }
    args.insert(args.end(), {"--open", request.path});
    if (request.line > 0) {
        args.insert(args.end(), {"--line", std::to_string(request.line)});
        if (request.column > 0) {
            args.insert(args.end(), {"--column", std::to_string(request.column)});
        }
    }
    return args;
}

Expected<IdeOpenResult> openInIde(const fs::path& dir, const IdeOpenRequest& request, const IdeLauncher& launch, i64 nowMs) {
    if (const std::optional<IdeInstance> ide = findIdeFor(dir, request.project, nowMs)) {
        if (request.path.empty()) {
            return IdeOpenResult::AlreadyOpen;
        }
        if (auto sent = sendOpenRequest(dir, *ide, request, nowMs); sent) {
            return IdeOpenResult::Sent;
        }
        // 기록은 살아 있는데 받은 편지함이 없다 (막 끝나는 중) — 새로 띄운다
    }
    if (!launch) {
        return makeError(ErrorCode::Unsupported, "GenesyraIDE 를 띄울 수 없다 (실행 파일 없음)");
    }
    if (auto r = launch(ideLaunchArgs(request)); !r) {
        return std::unexpected(r.error());
    }
    return IdeOpenResult::Launched;
}

// ---- 받는 쪽 ----

Expected<IdeLinkEndpoint> IdeLinkEndpoint::open(fs::path dir, i64 nowMs) {
    (void)sweepStale(dir, nowMs);
    IdeLinkEndpoint e;
    e.m_dir = std::move(dir);
    e.m_id = randomHex();
    e.m_record = e.m_dir / ("ide-" + e.m_id + ".json");
    e.m_inbox = e.m_dir / ("ide-" + e.m_id);
    if (auto r = io::createDirectories(e.m_inbox); !r) {
        return std::unexpected(r.error());
    }
    (void)e.announce({}, nowMs, true);
    if (std::error_code ec; !fs::exists(e.m_record, ec)) {
        return makeError(ErrorCode::IoError, "IDE 기록을 쓰지 못했다", io::displayPath(e.m_record));
    }
    return e;
}

IdeLinkEndpoint::IdeLinkEndpoint(IdeLinkEndpoint&& other) noexcept
    : m_dir(std::move(other.m_dir)), m_id(std::move(other.m_id)), m_record(std::move(other.m_record)), m_inbox(std::move(other.m_inbox)),
      m_project(std::move(other.m_project)), m_lastAnnounce(other.m_lastAnnounce), m_announced(other.m_announced) {
    other.m_record.clear();
    other.m_inbox.clear();
}

IdeLinkEndpoint& IdeLinkEndpoint::operator=(IdeLinkEndpoint&& other) noexcept {
    if (this != &other) {
        close();
        m_dir = std::move(other.m_dir);
        m_id = std::move(other.m_id);
        m_record = std::move(other.m_record);
        m_inbox = std::move(other.m_inbox);
        m_project = std::move(other.m_project);
        m_lastAnnounce = other.m_lastAnnounce;
        m_announced = other.m_announced;
        other.m_record.clear();
        other.m_inbox.clear();
    }
    return *this;
}

IdeLinkEndpoint::~IdeLinkEndpoint() {
    close();
}

void IdeLinkEndpoint::close() noexcept {
    std::error_code ec;
    if (!m_record.empty()) {
        fs::remove(m_record, ec);
    }
    if (!m_inbox.empty()) {
        fs::remove_all(m_inbox, ec);
    }
    m_record.clear();
    m_inbox.clear();
}

bool IdeLinkEndpoint::announce(const fs::path& project, i64 nowMs, bool force) {
    if (m_record.empty()) {
        return false;
    }
    const bool changed = !m_announced || project != m_project;
    if (!force && !changed && nowMs - m_lastAnnounce < msFromSeconds(kIdeHeartbeatSeconds)) {
        return false;
    }
    const nlohmann::json j = {{"format", kInstanceFormat}, {"version", kIdeLinkVersion}, {"id", m_id},
                              {"project", project.empty() ? std::string() : utf8(project)}, {"heartbeatMs", nowMs}};
    if (!io::writeFileAtomic(m_record, j.dump())) {
        return false;
    }
    m_project = project;
    m_lastAnnounce = nowMs;
    m_announced = true;
    return true;
}

std::vector<IdeLinkEndpoint::Received> IdeLinkEndpoint::receive() {
    std::vector<Received> out;
    if (m_inbox.empty()) {
        return out;
    }
    std::vector<fs::path> files;
    std::error_code ec;
    for (fs::directory_iterator it(m_inbox, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() == ".json") { // .tmp 는 아직 쓰는 중
            files.push_back(it->path());
        }
    }
    std::ranges::sort(files);
    if (files.size() > kIdeInboxLimit) {
        files.resize(kIdeInboxLimit);
    }
    for (const fs::path& f : files) {
        Received r;
        r.file = f.filename().string();
        if (auto text = io::readFile(f); !text) {
            r.error = text.error().describe();
        } else if (auto req = parseOpenRequest(*text); !req) {
            r.error = req.error().message;
        } else {
            r.request = std::move(*req);
        }
        fs::remove(f, ec);
        out.push_back(std::move(r));
    }
    return out;
}

usize IdeLinkEndpoint::sweepStale(const fs::path& dir, i64 nowMs) {
    usize removed = 0;
    std::vector<fs::path> records;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = it->path().filename().string();
        if (name.starts_with("ide-") && it->path().extension() == ".json") {
            records.push_back(it->path());
        }
    }
    for (const fs::path& rec : records) {
        // 읽히면 heartbeat 로, 못 읽으면 (다른 판의 IDE · 깨진 파일) 파일의 수정 시각으로 — 살아 있는 새 판 IDE 를 지우지 않게
        bool stale = false;
        if (const std::optional<IdeInstance> inst = readInstance(rec)) {
            stale = nowMs - inst->heartbeatMs > msFromSeconds(kIdeSweepSeconds);
        } else if (const auto t = fs::last_write_time(rec, ec); !ec) {
            stale = fs::file_time_type::clock::now() - t > std::chrono::seconds(static_cast<i64>(kIdeSweepSeconds));
        }
        if (!stale) {
            continue;
        }
        fs::remove(rec, ec);
        fs::path inbox = rec;
        inbox.replace_extension();
        fs::remove_all(inbox, ec);
        ++removed;
    }
    return removed;
}

} // namespace sbx::editor::services
