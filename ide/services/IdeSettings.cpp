#include "ide/services/IdeSettings.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <optional>
#include <type_traits>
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

// 최근 파일 경로로 쓸 수 있나 — 프로젝트 기준 '/' 경로만 (절대 경로 · '..' · '\\' · 빈 마디는 버린다. 여는 쪽이 다시 검사한다)
bool goodRel(std::string_view rel) {
    if (rel.empty() || rel.front() == '/' || rel.back() == '/' || rel.find('\\') != std::string_view::npos || rel.find(':') != std::string_view::npos) {
        return false;
    }
    usize start = 0;
    while (start <= rel.size()) {
        const usize end = std::min(rel.find('/', start), rel.size());
        const std::string_view part = rel.substr(start, end - start);
        if (part.empty() || part == "." || part == "..") {
            return false;
        }
        start = end + 1;
    }
    return true;
}

// rel 이 base 이거나 그 아래
bool under(std::string_view rel, std::string_view base) {
    return rel == base || (rel.size() > base.size() && rel.starts_with(base) && rel[base.size()] == '/');
}

std::vector<std::string> relList(const nlohmann::json& j, std::string_view key, usize max) {
    std::vector<std::string> out;
    if (const auto it = j.find(key); it != j.end() && it->is_array()) {
        for (const nlohmann::json& v : *it) {
            if (out.size() >= max) {
                break;
            }
            if (v.is_string() && goodRel(v.get_ref<const std::string&>()) && std::ranges::find(out, v.get<std::string>()) == out.end()) {
                out.push_back(v.get<std::string>());
            }
        }
    }
    return out;
}

// 타입이 틀린 키는 없는 것으로 (기본값) — nlohmann 의 value() 는 타입이 다르면 type_error 를 던져 IDE · Hub 가 뜨지 못한다
std::string textOf(const nlohmann::json& j, std::string_view key, std::string fallback = {}) {
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::move(fallback);
}

bool flagOf(const nlohmann::json& j, std::string_view key, bool fallback) {
    const auto it = j.find(key);
    return it != j.end() && it->is_boolean() ? it->get<bool>() : fallback;
}

template <class T>
T integerOf(const nlohmann::json& j, std::string_view key, T fallback) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number_integer()) {
        return fallback;
    }
    if constexpr (std::is_unsigned_v<T>) {
        return it->is_number_unsigned() ? it->get<T>() : fallback; // 음수는 없는 것으로
    } else {
        return it->get<T>();
    }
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

void IdeSettings::loadReadOnly() {
    m_moveBrokenAside = false;
    load();
    m_moveBrokenAside = true;
}

void IdeSettings::load() {
    m_recent.clear();
    m_theme.clear();
    m_layout.clear();
    m_layoutVersion = 0;
    m_runConfig.clear();
    m_reopenLast = false;
    m_recovery = true;
    m_toolbar = true;
    m_reopenFiles = true;
    m_autoReload = true;
    m_autoClose = true;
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
    if (!text || j.is_discarded() || !j.is_object() || textOf(j, "format") != kFormat) {
        if (!m_moveBrokenAside) {
            m_warnings.push_back(std::format("IDE 설정 {} 를 읽지 못했다", utf8(m_file)));
            return;
        }
        // 깨진 파일 — 옆으로 옮기고 기본값 (지우지 않는다 — 사람이 볼 수 있게)
        const fs::path aside = fs::path(m_file).concat(".broken");
        fs::remove(aside, ec);
        fs::rename(m_file, aside, ec);
        m_warnings.push_back(ec ? std::format("IDE 설정 {} 를 읽지 못했다 — 기본값으로 (옮기지도 못했다: {})", utf8(m_file), ec.message())
                                : std::format("IDE 설정 {} 가 깨져 {} 로 옮기고 기본값으로", utf8(m_file), utf8(aside)));
        return;
    }
    if (const int v = integerOf(j, "version", 0); v > kVersion) {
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
            e.name = textOf(r, "name", utf8(e.dir.filename()));
            e.sandbox = flagOf(r, "sandbox", false);
            e.openedAt = textOf(r, "openedAt");
            e.missing = !fs::is_directory(e.dir, ec);
            e.files = relList(r, "files", kMaxRecentFiles);
            e.open = relList(r, "open", kMaxOpenFiles);
            e.active = textOf(r, "active");
            if (std::ranges::find(e.open, e.active) == e.open.end()) {
                e.active.clear();
            }
            m_recent.push_back(std::move(e));
        }
    }
    m_theme = textOf(j, "theme");
    m_runConfig = textOf(j, "runConfig");
    if (const auto it = j.find("reopenLast"); it != j.end() && it->is_boolean()) {
        m_reopenLast = it->get<bool>();
    }
    if (const auto it = j.find("recovery"); it != j.end() && it->is_boolean()) {
        m_recovery = it->get<bool>();
    }
    if (const auto it = j.find("toolbar"); it != j.end() && it->is_boolean()) {
        m_toolbar = it->get<bool>();
    }
    if (const auto it = j.find("reopenFiles"); it != j.end() && it->is_boolean()) {
        m_reopenFiles = it->get<bool>();
    }
    if (const auto it = j.find("autoReload"); it != j.end() && it->is_boolean()) {
        m_autoReload = it->get<bool>();
    }
    if (const auto it = j.find("autoClose"); it != j.end() && it->is_boolean()) {
        m_autoClose = it->get<bool>();
    }
    m_layoutVersion = integerOf(j, "layoutVersion", 0U);
    if (const auto layout = fromHex(textOf(j, "layout"))) {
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
        recent.push_back({{"path", utf8(r.dir)}, {"name", r.name}, {"sandbox", r.sandbox}, {"openedAt", r.openedAt}, {"files", r.files},
                          {"open", r.open}, {"active", r.active}});
    }
    nlohmann::json j = {{"format", kFormat}, {"version", kVersion}, {"recentProjects", recent}, {"theme", m_theme},
                        {"layoutVersion", m_layoutVersion}, {"layout", toHex(m_layout)}, {"runConfig", m_runConfig},
                        {"reopenLast", m_reopenLast}, {"recovery", m_recovery},
                        {"toolbar", m_toolbar}, {"reopenFiles", m_reopenFiles}, {"autoReload", m_autoReload},
                        {"autoClose", m_autoClose}};
    std::error_code ec;
    fs::create_directories(m_file.parent_path(), ec);
    return io::writeFileAtomic(m_file, j.dump(2) + "\n");
}

void IdeSettings::remember(const fs::path& dir, std::string name, bool sandbox) {
    const fs::path n = normal(dir);
    IdeRecent e;
    if (const auto old = std::ranges::find_if(m_recent, [&](const IdeRecent& r) { return normal(r.dir) == n; }); old != m_recent.end()) {
        e = std::move(*old); // 최근 파일 · 탭은 그대로
        m_recent.erase(old);
    }
    e.dir = n;
    e.name = std::move(name);
    e.sandbox = sandbox;
    e.openedAt = utcNow();
    e.missing = false;
    m_recent.insert(m_recent.begin(), std::move(e));
    if (m_recent.size() > kMaxRecent) {
        m_recent.resize(kMaxRecent);
    }
}

void IdeSettings::forget(const fs::path& dir) {
    const fs::path n = normal(dir);
    std::erase_if(m_recent, [&](const IdeRecent& r) { return normal(r.dir) == n; });
}

IdeRecent* IdeSettings::find(const fs::path& dir) {
    const fs::path n = normal(dir);
    const auto it = std::ranges::find_if(m_recent, [&](const IdeRecent& r) { return normal(r.dir) == n; });
    return it == m_recent.end() ? nullptr : &*it;
}

const IdeRecent* IdeSettings::project(const fs::path& dir) const {
    return const_cast<IdeSettings*>(this)->find(dir);
}

void IdeSettings::rememberFile(const fs::path& dir, std::string_view rel) {
    IdeRecent* p = find(dir);
    if (!p || !goodRel(rel)) {
        return;
    }
    std::erase(p->files, rel);
    p->files.insert(p->files.begin(), std::string(rel));
    if (p->files.size() > kMaxRecentFiles) {
        p->files.resize(kMaxRecentFiles);
    }
}

void IdeSettings::forgetFile(const fs::path& dir, std::string_view rel) {
    IdeRecent* p = find(dir);
    if (!p) {
        return;
    }
    std::erase_if(p->files, [&](const std::string& f) { return under(f, rel); });
    std::erase_if(p->open, [&](const std::string& f) { return under(f, rel); });
    if (under(p->active, rel)) {
        p->active.clear();
    }
}

void IdeSettings::moveFile(const fs::path& dir, std::string_view from, std::string_view to) {
    IdeRecent* p = find(dir);
    if (!p || from == to || !goodRel(to)) {
        return;
    }
    const auto moved = [&](std::string& f) {
        if (under(f, from)) {
            f = std::string(to) + f.substr(from.size()); // from 아래 → to 아래
        }
    };
    for (std::vector<std::string>* list : {&p->files, &p->open}) {
        std::ranges::for_each(*list, moved);
        // 옮긴 자리에 같은 이름이 이미 있었으면 (앞의 것을 남기고) 하나로
        std::vector<std::string> once;
        for (std::string& f : *list) {
            if (std::ranges::find(once, f) == once.end()) {
                once.push_back(std::move(f));
            }
        }
        *list = std::move(once);
    }
    if (!p->active.empty()) {
        moved(p->active);
    }
}

void IdeSettings::clearRecentFiles(const fs::path& dir) {
    if (IdeRecent* p = find(dir)) {
        p->files.clear();
    }
}

void IdeSettings::setOpenFiles(const fs::path& dir, std::vector<std::string> open, std::string active) {
    IdeRecent* p = find(dir);
    if (!p) {
        return;
    }
    std::erase_if(open, [](const std::string& f) { return !goodRel(f); });
    if (open.size() > kMaxOpenFiles) {
        open.resize(kMaxOpenFiles);
    }
    if (std::ranges::find(open, active) == open.end()) {
        active.clear();
    }
    p->open = std::move(open);
    p->active = std::move(active);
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
