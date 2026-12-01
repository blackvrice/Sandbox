#include "ide/services/IdeSettings.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <optional>
#include <utility>

#include <nlohmann/json.hpp>

#include "core/components/RegisterCoreComponents.hpp"
#include "core/ecs/ComponentCatalog.hpp"
#include "core/project/GameProject.hpp"
#include "foundation/BuildInfo.hpp"
#include "foundation/io/FileIo.hpp"

namespace sbx::ide::services {

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kFormat = "sandbox.ide.settings";

std::string utcNow() {
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    return std::format("{:%Y-%m-%dT%H:%M:%SZ}", now);
}

std::string utf8(const fs::path& p) {
    const std::u8string s = p.generic_u8string();
    return std::string(s.begin(), s.end());
}

fs::path pathOf(const std::string& s) {
    return fs::path(std::u8string(s.begin(), s.end()));
}

// 같은 폴더인가 — 정규화한 경로로 (대소문자는 OS 가 정한다: 그대로 비교)
fs::path normal(const fs::path& dir) {
    std::error_code ec;
    const fs::path c = fs::weakly_canonical(dir, ec);
    return (ec ? dir : c).lexically_normal();
}

std::string toHex(const std::vector<std::byte>& bytes) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (const std::byte b : bytes) {
        const auto v = std::to_integer<unsigned>(b);
        out.push_back(kDigits[v >> 4]);
        out.push_back(kDigits[v & 0xF]);
    }
    return out;
}

std::optional<std::vector<std::byte>> fromHex(std::string_view hex) {
    if (hex.size() % 2 != 0) {
        return std::nullopt;
    }
    const auto digit = [](char c) -> int {
        if (c >= '0' && c <= '9') {
            return c - '0';
        }
        if (c >= 'a' && c <= 'f') {
            return c - 'a' + 10;
        }
        return -1;
    };
    std::vector<std::byte> out;
    out.reserve(hex.size() / 2);
    for (usize i = 0; i < hex.size(); i += 2) {
        const int hi = digit(hex[i]);
        const int lo = digit(hex[i + 1]);
        if (hi < 0 || lo < 0) {
            return std::nullopt;
        }
        out.push_back(static_cast<std::byte>((hi << 4) | lo));
    }
    return out;
}

} // namespace

void IdeSettings::load() {
    m_recent.clear();
    m_theme.clear();
    m_layout.clear();
    m_layoutVersion = 0;
    m_runConfig.clear();
    m_reopenLast = false;
    m_recovery = true;
    m_toolbar = true;
    m_readOnly = false;
    if (m_file.empty()) {
        return;
    }
    std::error_code ec;
    if (!fs::exists(m_file, ec)) {
        return; // 처음 — 기본값
    }
    auto text = io::readFile(m_file);
    const nlohmann::json j = text ? nlohmann::json::parse(*text, nullptr, false) : nlohmann::json();
    if (!text || j.is_discarded() || !j.is_object() || j.value("format", std::string()) != kFormat) {
        // 깨진 파일 — 옆으로 옮기고 기본값 (지우지 않는다 — 사람이 볼 수 있게)
        const fs::path aside = fs::path(m_file).concat(".broken");
        fs::remove(aside, ec);
        fs::rename(m_file, aside, ec);
        m_warnings.push_back(ec ? std::format("IDE 설정 {} 를 읽지 못했다 — 기본값으로 (옮기지도 못했다: {})", utf8(m_file), ec.message())
                                : std::format("IDE 설정 {} 가 깨져 {} 로 옮기고 기본값으로", utf8(m_file), utf8(aside)));
        return;
    }
    if (const int v = j.value("version", 0); v > kVersion) {
        m_readOnly = true;
        m_warnings.push_back(std::format("IDE 설정 {} 은 더 새 판 ({}) — 읽기만 하고 덮어쓰지 않는다", utf8(m_file), v));
    }
    if (const auto it = j.find("recentProjects"); it != j.end() && it->is_array()) {
        for (const nlohmann::json& r : *it) {
            if (!r.is_object() || !r.contains("path") || !r["path"].is_string() || m_recent.size() >= kMaxRecent) {
                continue;
            }
            IdeRecent e;
            e.dir = pathOf(r["path"].get<std::string>());
            e.name = r.value("name", utf8(e.dir.filename()));
            e.sandbox = r.value("sandbox", false);
            e.openedAt = r.value("openedAt", std::string());
            e.missing = !fs::is_directory(e.dir, ec);
            m_recent.push_back(std::move(e));
        }
    }
    m_theme = j.value("theme", std::string());
    m_runConfig = j.value("runConfig", std::string());
    if (const auto it = j.find("reopenLast"); it != j.end() && it->is_boolean()) {
        m_reopenLast = it->get<bool>();
    }
    if (const auto it = j.find("recovery"); it != j.end() && it->is_boolean()) {
        m_recovery = it->get<bool>();
    }
    if (const auto it = j.find("toolbar"); it != j.end() && it->is_boolean()) {
        m_toolbar = it->get<bool>();
    }
    m_layoutVersion = j.value("layoutVersion", 0U);
    if (const auto layout = fromHex(j.value("layout", std::string()))) {
        m_layout = *layout;
    } else {
        m_warnings.push_back("IDE 설정의 layout 이 16 진수가 아니다 — 기본 배치");
    }
}

Expected<void> IdeSettings::save() const {
    if (m_file.empty() || m_readOnly) {
        return {};
    }
    nlohmann::json recent = nlohmann::json::array();
    for (const IdeRecent& r : m_recent) {
        recent.push_back({{"path", utf8(r.dir)}, {"name", r.name}, {"sandbox", r.sandbox}, {"openedAt", r.openedAt}});
    }
    nlohmann::json j = {{"format", kFormat}, {"version", kVersion}, {"recentProjects", recent}, {"theme", m_theme},
                        {"layoutVersion", m_layoutVersion}, {"layout", toHex(m_layout)}, {"runConfig", m_runConfig},
                        {"reopenLast", m_reopenLast}, {"recovery", m_recovery},
                        {"toolbar", m_toolbar}};
    std::error_code ec;
    fs::create_directories(m_file.parent_path(), ec);
    return io::writeFileAtomic(m_file, j.dump(2) + "\n");
}

void IdeSettings::remember(const fs::path& dir, std::string name, bool sandbox) {
    const fs::path n = normal(dir);
    std::erase_if(m_recent, [&](const IdeRecent& r) { return normal(r.dir) == n; });
    m_recent.insert(m_recent.begin(), IdeRecent{n, std::move(name), sandbox, utcNow(), false});
    if (m_recent.size() > kMaxRecent) {
        m_recent.resize(kMaxRecent);
    }
}

void IdeSettings::forget(const fs::path& dir) {
    const fs::path n = normal(dir);
    std::erase_if(m_recent, [&](const IdeRecent& r) { return normal(r.dir) == n; });
}

std::vector<std::string> IdeSettings::takeWarnings() {
    return std::exchange(m_warnings, {});
}

Expected<void> createSandboxProject(const fs::path& dir, std::string_view gameId, std::string_view name) {
    ecs::ComponentCatalog catalog;
    if (auto r = comp::registerCoreComponents(catalog); !r) {
        return std::unexpected(r.error());
    }
    project::NewProjectOptions opts;
    opts.gameId = std::string(gameId);
    opts.name = std::string(name);
    const SemVer engine{build::kVersionMajor, build::kVersionMinor, build::kVersionPatch, {}, {}};
    auto made = project::createProject(dir, opts, engine, catalog);
    if (!made) {
        return std::unexpected(made.error());
    }
    return {};
}

} // namespace sbx::ide::services
