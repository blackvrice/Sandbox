#include "appservices/ServerRegistry.hpp"

#include <algorithm>
#include <format>
#include <nlohmann/json.hpp>

#include "foundation/io/AppPaths.hpp"
#include "foundation/io/FileIo.hpp"

namespace sbx::apps {

namespace fs = std::filesystem;

namespace {

// 경로 → UTF-8 (Windows 의 path::string() 은 ANSI 코드 페이지 — 한글 폴더가 깨진다)
std::string utf8Of(const fs::path& p) {
    const std::u8string u = p.u8string();
    return {u.begin(), u.end()};
}

} // namespace

fs::path serverStateDir() {
    return io::userConfigDir() / "servers";
}

fs::path serverRecordPath(const fs::path& dir, const std::string& name) {
    return dir / (name + ".json");
}

fs::path serverReadyPath(const fs::path& dir, const std::string& name) {
    return dir / (name + ".ready");
}

fs::path serverStopPath(const fs::path& dir, const std::string& name) {
    return dir / (name + ".stop");
}

Expected<void> writeServerRecord(const fs::path& dir, const ServerRecord& r) {
    if (auto made = io::createDirectories(dir); !made) {
        return made;
    }
    const nlohmann::json j = {{"name", r.name}, {"pid", r.pid}, {"port", r.port}, {"target", r.target}, {"world", r.world}};
    return io::writeFileAtomic(serverRecordPath(dir, r.name), j.dump(2) + "\n");
}

Expected<void> requestServerStop(const fs::path& dir, const std::string& name) {
    return io::writeFileAtomic(serverStopPath(dir, name), "stop\n");
}

Expected<ServerRecord> readServerRecord(const fs::path& dir, const std::string& name) {
    const fs::path file = serverRecordPath(dir, name);
    auto text = io::readFile(file);
    if (!text) {
        return makeError(ErrorCode::NotFound, std::format("서버 '{}' 의 기록이 없다", name), utf8Of(file));
    }
    const nlohmann::json j = nlohmann::json::parse(*text, nullptr, false);
    if (!j.is_object() || !j.contains("pid") || !j["pid"].is_number_unsigned() || !j.contains("port") ||
        !j["port"].is_number_unsigned()) {
        return makeError(ErrorCode::ParseError, std::format("서버 '{}' 의 기록을 읽지 못했다", name), utf8Of(file));
    }
    ServerRecord r;
    r.name = name;
    r.pid = j["pid"].get<u64>();
    r.port = static_cast<u16>(std::min<u64>(j["port"].get<u64>(), 65535));
    if (j.contains("target") && j["target"].is_string()) {
        r.target = j["target"].get<std::string>();
    }
    if (j.contains("world") && j["world"].is_string()) {
        r.world = j["world"].get<std::string>();
    }
    return r;
}

std::vector<ServerRecord> listServerRecords(const fs::path& dir) {
    std::vector<ServerRecord> out;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path& p = it->path();
        if (p.extension() != ".json") {
            continue;
        }
        const std::string name = utf8Of(p.stem());
        if (auto r = readServerRecord(dir, name)) {
            out.push_back(std::move(*r));
        }
    }
    std::ranges::sort(out, {}, &ServerRecord::name);
    return out;
}

void removeServerFiles(const fs::path& dir, const std::string& name) {
    std::error_code ec;
    fs::remove(serverRecordPath(dir, name), ec);
    fs::remove(serverReadyPath(dir, name), ec);
    fs::remove(serverStopPath(dir, name), ec);
}

std::optional<ServerReady> readServerReady(const fs::path& file) {
    auto text = io::readFile(file);
    if (!text) {
        return std::nullopt;
    }
    const nlohmann::json j = nlohmann::json::parse(*text, nullptr, false);
    if (!j.is_object() || !j.contains("port") || !j["port"].is_number_unsigned()) {
        return std::nullopt; // 서버는 원자적으로 쓰지만 — 다른 것이 쓴 파일이면 무시
    }
    ServerReady r;
    r.port = static_cast<u16>(std::min<u64>(j["port"].get<u64>(), 65535));
    if (j.contains("world") && j["world"].is_string()) {
        r.world = j["world"].get<std::string>();
    }
    return r;
}

} // namespace sbx::apps
