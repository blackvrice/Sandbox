#include "core/project/GameProject.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <map>
#include <set>
#include <tuple>

#include "core/asset/AssetDatabase.hpp"
#include "core/asset/AssetGroups.hpp"
#include "core/content/ScriptPrograms.hpp"
#include "core/game/GameRules.hpp"
#include "core/package/Lockfile.hpp"
#include "core/persist/WorldSave.hpp"
#include "core/project/ExportProfile.hpp"
#include "core/replay/WorldHash.hpp"
#include "core/scenarios/WorldSource.hpp"
#include "foundation/io/FileIo.hpp"
#include "foundation/text/Utf8.hpp"
#include <semantoryta/sbs/api/HostApi.hpp>
#include <semantoryta/sbs/sdk/SdkGenerator.hpp>
#include "script/GenesyraScript.hpp"
#include "ui/model/UiDocument.hpp"
#include "ui/strings/UiStrings.hpp"

namespace sbx::project {
namespace {

namespace fs = std::filesystem;
using content::ContentIssue;
using nlohmann::json;
using nlohmann::ordered_json;
using Severity = ContentIssue::Severity;

constexpr usize kMaxGameIdBytes = 64;
constexpr usize kMaxNameChars = 64;
constexpr usize kMaxDescriptionChars = 1024;
constexpr usize kMaxPathBytes = 200;

constexpr std::array kManifestKeys{"schemaVersion", "gameId",      "name",    "version",
                                   "engine",        "description", "content", "entryWorld"};
constexpr std::array kManifestKeysV2{"gameMode"}; // schemaVersion 2 에서 더한 키
// schemaVersion 3 (v0.4 M1-T2 · network = v0.5 M2-T7 · migrations = v0.6 NG-04 — 선택 키라 번호를 올리지 않았다)
constexpr std::array kManifestKeysV3{"dependencies", "network", "migrations"};
constexpr usize kMaxMigrationSteps = 64;

bool isLowerIdentChar(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}
bool isLowerIdent(std::string_view s) noexcept {
    return !s.empty() && std::all_of(s.begin(), s.end(), isLowerIdentChar);
}

// "studio.arena": 소문자 식별자 마디 둘 이상
bool isGameId(std::string_view s) noexcept {
    if (s.size() > kMaxGameIdBytes) {
        return false;
    }
    usize segments = 0;
    while (true) {
        const usize dot = s.find('.');
        if (!isLowerIdent(s.substr(0, dot))) {
            return false;
        }
        ++segments;
        if (dot == std::string_view::npos) {
            return segments >= 2;
        }
        s.remove_prefix(dot + 1);
    }
}

// 1~max 글자, 제어 문자(U+0000~U+001F, U+007F) 없음. JSON 파서가 UTF-8 유효성은 이미 검사했다
bool isDisplayText(std::string_view s, usize maxChars, bool allowEmpty) noexcept {
    if (s.empty()) {
        return allowEmpty;
    }
    if (utf8::length(s) > maxChars) {
        return false;
    }
    return std::none_of(s.begin(), s.end(), [](char c) {
        const auto u = static_cast<unsigned char>(c);
        return u < 0x20 || u == 0x7F;
    });
}

bool isWindowsReserved(std::string_view segment) noexcept {
    std::string stem(segment.substr(0, segment.find('.')));
    std::transform(stem.begin(), stem.end(), stem.begin(),
                   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    if (stem == "con" || stem == "prn" || stem == "aux" || stem == "nul") {
        return true;
    }
    return stem.size() == 4 && (stem.starts_with("com") || stem.starts_with("lpt")) && stem[3] >= '1' && stem[3] <= '9';
}

class Collector {
public:
    explicit Collector(std::vector<ContentIssue>& out) : m_out(out) {}

    void error(std::string file, std::string pointer, std::string rule, std::string message) {
        m_out.push_back({Severity::Error, std::move(rule), std::move(file), std::move(pointer), std::move(message)});
    }
    void warning(std::string file, std::string pointer, std::string rule, std::string message) {
        m_out.push_back({Severity::Warning, std::move(rule), std::move(file), std::move(pointer), std::move(message)});
    }

private:
    std::vector<ContentIssue>& m_out;
};

usize countSeverity(const std::vector<ContentIssue>& issues, Severity s) noexcept {
    return static_cast<usize>(
        std::count_if(issues.begin(), issues.end(), [s](const ContentIssue& i) { return i.severity == s; }));
}

// 매니페스트의 문자열 필드 하나 (필수면 없을 때 P1)
const std::string* stringField(const json& j, const char* key, bool required, Collector& c) {
    const std::string file(kManifestFile);
    const auto it = j.find(key);
    if (it == j.end()) {
        if (required) {
            c.error(file, std::format("/{}", key), "P1", std::format("필수 키 '{}' 가 없다", key));
        }
        return nullptr;
    }
    if (!it->is_string()) {
        c.error(file, std::format("/{}", key), "P1", std::format("'{}' 는 문자열", key));
        return nullptr;
    }
    return it->get_ptr<const std::string*>();
}

} // namespace

bool isValidGameId(std::string_view id) noexcept {
    return isGameId(id);
}

bool ManifestParseResult::ok() const noexcept {
    return countSeverity(issues, Severity::Error) == 0;
}

bool ProjectReport::ok() const noexcept {
    return errorCount() == 0;
}
usize ProjectReport::errorCount() const noexcept {
    return countSeverity(issues, Severity::Error);
}
usize ProjectReport::warningCount() const noexcept {
    return countSeverity(issues, Severity::Warning);
}

std::optional<std::string> checkRelativePath(std::string_view path) {
    if (path.empty()) {
        return "빈 경로";
    }
    if (path.size() > kMaxPathBytes) {
        return std::format("{} 바이트를 넘는다", kMaxPathBytes);
    }
    if (path.find('\\') != std::string_view::npos) {
        return "구분자는 '/' (역슬래시 금지)";
    }
    if (path.front() == '/' || (path.size() >= 2 && path[1] == ':')) {
        return "프로젝트 폴더 기준 상대 경로여야 한다";
    }
    std::string_view rest = path;
    while (true) {
        const usize slash = rest.find('/');
        const std::string_view seg = rest.substr(0, slash);
        if (seg.empty()) {
            return "빈 마디 ('//' 또는 '/' 로 끝남)";
        }
        if (seg == "." || seg == "..") {
            return "'.' · '..' 마디는 쓸 수 없다 (프로젝트 밖을 가리키지 않는다)";
        }
        const bool charsOk = std::all_of(seg.begin(), seg.end(), [](char ch) {
            return isLowerIdentChar(ch) || (ch >= 'A' && ch <= 'Z') || ch == '-' || ch == '.';
        });
        if (!charsOk) {
            return std::format("마디 '{}' 에 [A-Za-z0-9_.-] 밖의 문자가 있다", seg);
        }
        if (seg.back() == '.') {
            return std::format("마디 '{}' 가 '.' 로 끝난다 (Windows 에서 다른 이름이 된다)", seg);
        }
        if (isWindowsReserved(seg)) {
            return std::format("마디 '{}' 는 Windows 예약 이름", seg);
        }
        if (slash == std::string_view::npos) {
            return std::nullopt;
        }
        rest.remove_prefix(slash + 1);
    }
}

std::optional<std::string> findCaseConflict(std::span<const std::string> paths) {
    // 앞 마디 (폴더) 까지 본다 — "Data/a.png" · "data/b.png" 도 한 폴더로 합쳐져 경로 철자가 달라진다
    std::map<std::string, std::string_view> seen; // 소문자 → 처음 본 철자
    for (const std::string& path : paths) {
        for (usize end = path.find('/');; end = path.find('/', end + 1)) {
            const std::string_view prefix = std::string_view(path).substr(0, end);
            std::string lower(prefix);
            std::transform(lower.begin(), lower.end(), lower.begin(),
                           [](char ch) { return ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch; });
            const auto [it, inserted] = seen.emplace(std::move(lower), prefix);
            if (!inserted && it->second != prefix) {
                return std::format("'{}' · '{}'", it->second, prefix);
            }
            if (end == std::string::npos) {
                break;
            }
        }
    }
    return std::nullopt;
}

ManifestParseResult parseManifest(std::string_view jsonText) {
    ManifestParseResult out;
    Collector c(out.issues);
    const std::string file(kManifestFile);
    const json j = json::parse(jsonText, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        c.error(file, "", "P1", "JSON 객체가 아니다 (문법 · UTF-8 확인)");
        return out;
    }
    GameManifest& m = out.manifest;

    // schemaVersion 이 다르면 나머지 키의 뜻이 다를 수 있다 — 여기서 멈춘다
    const auto sv = j.find("schemaVersion");
    if (sv == j.end() || !sv->is_number_unsigned()) {
        c.error(file, "/schemaVersion", "P1", "필수 키 'schemaVersion' (양의 정수)");
        return out;
    }
    if (sv->get<u64>() < kMinManifestSchemaVersion || sv->get<u64>() > kManifestSchemaVersion) {
        c.error(file, "/schemaVersion", "P3",
                std::format("schemaVersion {} 은 이 엔진이 모른다 (지원: {} ~ {})", sv->get<u64>(),
                            kMinManifestSchemaVersion, kManifestSchemaVersion));
        return out;
    }
    m.schemaVersion = static_cast<u32>(sv->get<u64>());

    for (const auto& [k, _] : j.items()) {
        if (std::find(kManifestKeys.begin(), kManifestKeys.end(), k) != kManifestKeys.end()) {
            continue;
        }
        if (std::find(kManifestKeysV2.begin(), kManifestKeysV2.end(), k) != kManifestKeysV2.end()) {
            if (m.schemaVersion < 2) {
                c.error(file, std::format("/{}", k), "P1",
                        std::format("'{}' 는 schemaVersion 2 의 키 (지금 {})", k, m.schemaVersion));
            }
            continue;
        }
        if (std::find(kManifestKeysV3.begin(), kManifestKeysV3.end(), k) != kManifestKeysV3.end()) {
            if (m.schemaVersion < 3) {
                c.error(file, std::format("/{}", k), "P1",
                        std::format("'{}' 는 schemaVersion 3 의 키 (지금 {})", k, m.schemaVersion));
            }
            continue;
        }
        c.error(file, std::format("/{}", k), "P1", std::format("모르는 키 '{}'", k));
    }
    // network (v0.5 M2-T7 — Runtime v2 계약, ADR-0087): { "model": "snapshot" } 만 — "predicted" 는 v0.7 (예약), 없으면
    // snapshot
    if (const auto net = j.find("network"); net != j.end() && m.schemaVersion >= 3) {
        if (!net->is_object()) {
            c.error(file, "/network", "P1", "network 는 객체 {\"model\": \"snapshot\"}");
        } else {
            for (const auto& [k, _] : net->items()) {
                if (k != "model") {
                    c.error(file, std::format("/network/{}", k), "P1", std::format("모르는 키 '{}'", k));
                }
            }
            if (const auto model = net->find("model"); model != net->end()) {
                if (!model->is_string()) {
                    c.error(file, "/network/model", "P1", "model 은 문자열");
                } else if (model->get<std::string>() == "predicted") {
                    c.error(file, "/network/model", "P2",
                            "\"predicted\" (클라이언트 예측) 는 [계획 v0.7] — 지금은 \"snapshot\" 만 (ADR-0087)");
                } else if (model->get<std::string>() != "snapshot") {
                    c.error(file, "/network/model", "P2",
                            std::format("model '{}' — \"snapshot\" (기본) 만 (\"predicted\" 는 v0.7)",
                                        model->get<std::string>()));
                } else {
                    m.networkModel = "snapshot";
                }
            }
        }
    }
    // migrations (v0.6 NG-04): [{ "from": "0.1.0", "to": "0.2.0", "system": "<스크립트 시스템 id>" }] — from 순, 같은
    // from 없음
    if (const auto mig = j.find("migrations"); mig != j.end() && m.schemaVersion >= 3) {
        if (!mig->is_array() || mig->size() > kMaxMigrationSteps) {
            c.error(file, "/migrations", "P1",
                    std::format("migrations 는 {{from, to, system}} 의 배열 ({} 개까지)", kMaxMigrationSteps));
        } else {
            for (usize i = 0; i < mig->size(); ++i) {
                const json& e = (*mig)[i];
                const std::string where = std::format("/migrations/{}", i);
                if (!e.is_object()) {
                    c.error(file, where, "P1", "단계는 객체 {from, to, system}");
                    continue;
                }
                bool shapeOk = true;
                for (const auto& [k, _] : e.items()) {
                    if (k != "from" && k != "to" && k != "system") {
                        c.error(file, std::format("{}/{}", where, k), "P1", std::format("모르는 키 '{}'", k));
                        shapeOk = false;
                    }
                }
                MigrationStep step;
                for (const char* key : {"from", "to"}) {
                    if (!e.contains(key) || !e[key].is_string()) {
                        c.error(file, std::format("{}/{}", where, key), "P1",
                                std::format("'{}' 는 SemVer 문자열", key));
                        shapeOk = false;
                        continue;
                    }
                    auto v = parseSemVer(e[key].get<std::string>());
                    if (!v) {
                        c.error(file, std::format("{}/{}", where, key), "P3",
                                std::format("SemVer 가 아니다 — {}", v.error().message));
                        shapeOk = false;
                        continue;
                    }
                    (std::string_view(key) == "from" ? step.from : step.to) = *v;
                }
                if (!e.contains("system") || !e["system"].is_string() ||
                    !content::isValidContentId(e["system"].get<std::string>())) {
                    c.error(file, where + "/system", "P1", "system 은 스크립트 시스템 id (\"<팩>.<이름>\")");
                    shapeOk = false;
                } else {
                    step.system = e["system"].get<std::string>();
                }
                if (!shapeOk) {
                    continue;
                }
                if (compareSemVer(step.from, step.to) >= 0) {
                    c.error(
                        file, where, "P3",
                        std::format("from {} 이 to {} 보다 앞이어야 한다", step.from.toString(), step.to.toString()));
                    continue;
                }
                if (std::any_of(m.migrations.begin(), m.migrations.end(),
                                [&](const MigrationStep& o) { return o.from == step.from; })) {
                    c.error(
                        file, where, "P3",
                        std::format("from {} 인 단계가 둘이다 — 체인이 하나로 정해지지 않는다", step.from.toString()));
                    continue;
                }
                m.migrations.push_back(std::move(step));
            }
            std::sort(m.migrations.begin(), m.migrations.end(),
                      [](const MigrationStep& a, const MigrationStep& b) { return compareSemVer(a.from, b.from) < 0; });
        }
    }
    if (m.schemaVersion >= 2) {
        if (const std::string* s = stringField(j, "gameMode", false, c)) {
            if (content::isValidContentId(*s)) {
                m.gameMode = *s;
            } else {
                c.error(file, "/gameMode", "P2", "gameMode 는 콘텐츠 id '<팩>.<이름>'");
            }
        }
    }
    if (const std::string* s = stringField(j, "gameId", true, c)) {
        if (isGameId(*s)) {
            m.gameId = *s;
        } else {
            c.error(file, "/gameId", "P2",
                    std::format("gameId 는 소문자·숫자·'_' 마디 둘 이상을 '.' 로 이은 것 (≤ {} 바이트, 예: "
                                "\"studio.arena\")",
                                kMaxGameIdBytes));
        }
    }
    if (const std::string* s = stringField(j, "name", true, c)) {
        if (isDisplayText(*s, kMaxNameChars, false)) {
            m.name = *s;
        } else {
            c.error(file, "/name", "P1", std::format("name 은 1~{} 글자, 제어 문자 없이", kMaxNameChars));
        }
    }
    if (const std::string* s = stringField(j, "version", true, c)) {
        if (auto v = parseSemVer(*s)) {
            m.version = std::move(*v);
        } else {
            c.error(file, "/version", "P3", std::format("SemVer 가 아니다 — {}", v.error().message));
        }
    }
    if (const std::string* s = stringField(j, "engine", true, c)) {
        if (auto r = parseVersionRange(*s)) {
            m.engine = std::move(*r);
        } else {
            c.error(file, "/engine", "P3", std::format("엔진 버전 범위 — {}", r.error().message));
        }
    }
    if (const std::string* s = stringField(j, "description", false, c)) {
        if (isDisplayText(*s, kMaxDescriptionChars, true)) {
            m.description = *s;
        } else {
            c.error(file, "/description", "P1",
                    std::format("description 은 {} 글자 이하, 제어 문자 없이", kMaxDescriptionChars));
        }
    }
    if (const auto ct = j.find("content"); ct != j.end()) {
        if (!ct->is_object()) {
            c.error(file, "/content", "P1", "content 는 객체 {\"packs\": [...]}");
        } else {
            for (const auto& [k, _] : ct->items()) {
                if (k != "packs") {
                    c.error(file, std::format("/content/{}", k), "P1", std::format("모르는 키 '{}'", k));
                }
            }
            if (const auto p = ct->find("packs"); p != ct->end()) {
                if (!p->is_array()) {
                    c.error(file, "/content/packs", "P1", "packs 는 팩 id 배열");
                } else if (p->size() > kMaxContentPacks) {
                    c.error(file, "/content/packs", "P2", std::format("팩은 {} 개까지", kMaxContentPacks));
                } else {
                    std::set<std::string> seen;
                    for (usize i = 0; i < p->size(); ++i) {
                        const json& id = (*p)[i];
                        const std::string at = std::format("/content/packs/{}", i);
                        if (!id.is_string() || !isLowerIdent(id.get<std::string>())) {
                            c.error(file, at, "P2", "팩 id 는 소문자·숫자·'_' 문자열");
                        } else if (id.get<std::string>() == "core") {
                            c.error(file, at, "P2", "'core' 는 엔진 예약 팩이다");
                        } else if (!seen.insert(id.get<std::string>()).second) {
                            c.error(file, at, "P2", std::format("팩 '{}' 가 두 번 있다", id.get<std::string>()));
                        } else {
                            m.contentPacks.push_back(id.get<std::string>());
                        }
                    }
                }
            }
        }
    }
    if (m.schemaVersion >= 3) {
        if (const auto deps = j.find("dependencies"); deps != j.end()) {
            if (!deps->is_object()) {
                c.error(file, "/dependencies", "P7",
                        "dependencies 는 {팩 id: 범위 | {version, path | git + rev}} 객체");
            } else if (deps->size() > kMaxContentPacks) {
                c.error(file, "/dependencies", "P7", std::format("의존은 {} 개까지", kMaxContentPacks));
            } else {
                for (const auto& [id, value] : deps->items()) { // nlohmann::json 객체는 키 순 — 팩 id 순
                    const std::string at = std::format("/dependencies/{}", id);
                    if (!isLowerIdent(id) || id == "core") {
                        c.error(file, at, "P7",
                                std::format("'{}' 는 팩 id 가 아니다 (소문자 · 숫자 · '_', core 는 엔진)", id));
                        continue;
                    }
                    content::PackDependency d;
                    d.pack = id;
                    if (auto bad = content::parsePackDependency(value, d)) {
                        c.error(file, at + bad->pointer, "P7", bad->message);
                        continue;
                    }
                    m.dependencies.push_back(std::move(d));
                }
            }
        }
    }
    if (const std::string* s = stringField(j, "entryWorld", true, c)) {
        if (const auto why = checkRelativePath(*s)) {
            c.error(file, "/entryWorld", "P4", std::format("entryWorld 경로 — {}", *why));
        } else {
            m.entryWorld = *s;
        }
    }
    return out;
}

std::string writeManifest(const GameManifest& m) {
    ordered_json j;
    j["schemaVersion"] = m.schemaVersion;
    j["gameId"] = m.gameId;
    j["name"] = m.name;
    j["version"] = m.version.toString();
    j["engine"] = m.engine.text;
    if (!m.description.empty()) {
        j["description"] = m.description;
    }
    if (!m.contentPacks.empty()) {
        j["content"]["packs"] = m.contentPacks;
    }
    j["entryWorld"] = m.entryWorld;
    if (!m.gameMode.empty()) {
        j["gameMode"] = m.gameMode;
    }
    for (const content::PackDependency& d : m.dependencies) {
        j["dependencies"][d.pack] = content::writePackDependency(d);
    }
    for (const MigrationStep& s : m.migrations) {
        ordered_json e;
        e["from"] = s.from.toString();
        e["to"] = s.to.toString();
        e["system"] = s.system;
        j["migrations"].push_back(std::move(e));
    }
    return j.dump(2) + "\n";
}

std::vector<std::string> loadedPacks(const GameManifest& m) {
    std::vector<std::string> out = m.contentPacks;
    for (const content::PackDependency& d : m.dependencies) {
        if (std::find(out.begin(), out.end(), d.pack) == out.end()) {
            out.push_back(d.pack);
        }
    }
    return out;
}

Expected<void> saveManifest(const std::filesystem::path& projectDir, const GameManifest& manifest) {
    return io::writeFileAtomic(projectDir / std::string(kManifestFile), writeManifest(manifest));
}

namespace {

// 검사가 연 콘텐츠 · 월드를 openProject 가 가져가려고 남긴다 (validateProject 는 버린다)
struct Opened {
    std::unique_ptr<content::ContentDatabase> db; // world 가 가리킨다 — world 보다 먼저 만들고 늦게 없앤다
    std::unique_ptr<sim::SimulationWorld> world;
};

// 스크립트 요약 (v0.3 M5-T1) — 팩 · 컴포넌트 수, 시스템마다 "id — content/<팩>/scripts/a.ts · onTick (n 틱마다) ·
// onEvent … · client onUpdate"
void summarizeScripts(const content::ContentDatabase& db, ProjectReport& r) {
    r.scriptComponents = db.scriptComponents().size();
    const auto& programs = db.scriptPrograms();
    if (!programs) {
        return;
    }
    r.scriptPacks = programs->packs.size();
    for (const content::ScriptPackProgram& p : programs->packs) {
        for (const script::bc::SystemDesc& s : p.module.systems) {
            std::string line =
                std::format("{} — {}/{}", s.id, p.folder, s.module); // folder = "content/<팩>" · 설치 폴더
            if (s.onPrePhysics != script::api::kNoCallback) {
                line += " · onPrePhysics"; // 단계 8b — Movement 앞 (v0.11 RT-06-2)
            }
            if (s.onTick != script::api::kNoCallback) {
                line += s.intervalTicks == 1 ? " · onTick" : std::format(" · onTick ({} 틱마다)", s.intervalTicks);
            }
            if (s.onStart != script::api::kNoCallback) {
                line += " · onStart";
            }
            if (s.onEvent != script::api::kNoCallback) {
                line += " · onEvent (";
                for (usize i = 0; i < s.events.size(); ++i) {
                    const script::api::GameEventKindInfo* k = script::api::gameEventKindInfo(s.events[i].kind);
                    line += std::format("{}{}", i == 0 ? "" : " · ", k != nullptr ? k->key : std::string_view("?"));
                }
                line += ")";
            }
            if (s.onStop != script::api::kNoCallback) {
                line += " · onStop";
            }
            if (s.onMigrate != script::api::kNoCallback) {
                line += " · onMigrate";
            }
            if (s.onUpdate != script::api::kNoCallback) {
                line += " · client onUpdate"; // 클라이언트 프레임마다 (v0.3 M5-T3)
            }
            if (s.onLateUpdate != script::api::kNoCallback) {
                line += " · client onLateUpdate"; // 모든 onUpdate 뒤 (v0.10 RT-06-7)
            }
            r.scriptSystems.push_back(std::move(line));
        }
    }
}

// 의존 (v0.4 M1-T2, ADR-0071) — 범위를 적은 의존은 불러온 그 팩의 version 이 SemVer · 범위 안 (P7), 요약 한 줄씩.
// 팩을 찾지 못한 것은 로더의 V2 가 이미 말했다
void checkDependencies(const GameManifest& m, const content::ContentDatabase& db, ProjectReport& r, Collector& c) {
    for (const content::PackDependency& d : m.dependencies) {
        const content::PackInfo* found = nullptr;
        for (const content::PackInfo& p : db.packs()) {
            if (p.id == d.pack) {
                found = &p;
            }
        }
        if (found == nullptr) {
            continue;
        }
        const std::string at = std::format("/dependencies/{}", d.pack);
        const std::string range = d.range ? d.range->text : std::string("*");
        if (d.range) {
            const auto v = parseSemVer(found->version);
            if (!v) {
                c.error(std::string(kManifestFile), at, "P7",
                        std::format("팩 '{}' 의 version '{}' 이 SemVer 가 아니다 — 범위 '{}' 를 확인할 수 없다", d.pack,
                                    found->version, range));
            } else if (!d.range->contains(*v)) {
                c.error(std::string(kManifestFile), at, "P7",
                        std::format("프로젝트는 '{}' {} 을 요구하는데 그 팩은 {} 이다", d.pack, range, found->version));
            }
        }
        std::string line =
            std::format("{} {} → {}{}", d.pack, range, found->version.empty() ? "?" : found->version,
                        found->license.empty() ? std::string(" · 라이선스 없음") : " · " + found->license);
        if (d.source == content::PackSource::Path) {
            line += std::format(" · path {}", d.path);
        } else if (d.source == content::PackSource::Git) {
            line += std::format(" · git {} @ {}", d.git, d.rev);
        }
        // 읽은 폴더 — content/<팩> 또는 .sandbox/packages/<팩> (설치 — v0.4 M3-T2)
        if (const auto& sources = db.sources()) {
            for (const content::ContentSourcePack& sp : sources->packs) {
                if (sp.info.id == d.pack) {
                    line += std::format(" ({})", sp.folder);
                }
            }
        }
        r.dependencies.push_back(std::move(line));
    }
}

// 줄바꿈을 \n 으로 (Git 이 CRLF 로 꺼낸 파일도 같은 것으로 본다)
std::string withoutCarriageReturns(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (const char ch : text) {
        if (ch != '\r') {
            out += ch;
        }
    }
    return out;
}

// P6 (v0.3 M5-T1, ADR-0065): sdk/sandbox.d.ts 가 이 엔진의 SDK 와 다르다 · 스크립트가 있는데 없다, tsconfig.json 이
// JSON 이 아니다
void checkSdkFiles(const fs::path& projectDir, ProjectReport& r, Collector& c) {
    const std::string dtsRel = std::format("{}/{}", script::sdk::kProjectSdkDir, script::sdk::kDtsFileName);
    const fs::path dts = projectDir / script::sdk::kProjectSdkDir / script::sdk::kDtsFileName;
    const bool hasScripts =
        r.scriptPacks > 0 || std::any_of(r.issues.begin(), r.issues.end(), [](const ContentIssue& i) {
            return i.rule.starts_with("S") && i.file.find("/scripts/") != std::string::npos;
        });
    std::error_code ec;
    if (fs::is_regular_file(dts, ec)) {
        const auto text = io::readFile(dts);
        const bool same = text && withoutCarriageReturns(*text) == script::sdk::generateSandboxDts();
        r.sdk = same ? ProjectReport::SdkState::Current : ProjectReport::SdkState::Stale;
        if (!same) {
            c.warning(
                dtsRel, "", "P6",
                std::format("이 엔진의 SDK 와 다르다 (Host API 지문 {:016x}) — sbx sdk <프로젝트>/{} 로 다시 만든다",
                            script::api::hostApiFingerprint(), script::sdk::kProjectSdkDir));
        }
    } else if (hasScripts) {
        c.warning(dtsRel, "", "P6",
                  std::format("스크립트가 있는데 SDK 선언이 없다 — IDE 자동 완성 · tsc 검사용 (sbx sdk <프로젝트>/{})",
                              script::sdk::kProjectSdkDir));
    }
    const fs::path tsconfig = projectDir / script::sdk::kTsconfigFileName;
    if (fs::is_regular_file(tsconfig, ec)) {
        const auto text = io::readFile(tsconfig);
        if (!text || nlohmann::json::parse(*text, nullptr, false).is_discarded()) {
            c.warning(script::sdk::kTsconfigFileName, "", "P6",
                      "JSON 이 아니다 — IDE 가 읽지 못한다 (sbx new 의 것을 본보기로)");
        }
    }
}

// 팩의 presentation/materials.json 의 sprite 중 프로젝트 에셋 참조 ("asset:<id>" · "assets/…") 가 있는가 (v0.6 M6-T9,
// 규칙 A6). 읽지 못하는 문서는 경고 (클라이언트도 경고하고 건너뛴다), 없는 에셋은 오류 (빌드를 막는다 — 받는 쪽은
// 마젠타)
void checkMaterialRefs(const content::ContentDatabase& db, const asset::AssetScan& scan, Collector& c) {
    const auto hasPath = [&](std::string_view path) {
        for (const asset::AssetEntry& e : scan.assets) {
            if (e.path == path || std::find(e.copies.begin(), e.copies.end(), path) != e.copies.end()) {
                return true;
            }
        }
        return std::find(scan.unidentified.begin(), scan.unidentified.end(), path) != scan.unidentified.end();
    };
    for (const content::PackInfo& p : db.packs()) {
        if (p.materials.empty()) {
            continue;
        }
        const std::string file = std::format("{}/presentation/materials.json", p.id);
        const json doc = json::parse(p.materials, nullptr, false);
        if (doc.is_discarded() || !doc.is_object() || !doc.contains("materials") || !doc["materials"].is_object()) {
            c.warning(file, "", "A6", "읽지 못한다 — {\"materials\": {이름: {sprite, color}}} (클라이언트가 건너뛴다)");
            continue;
        }
        for (const auto& [name, m] : doc["materials"].items()) {
            if (!m.is_object() || !m.contains("sprite") || !m["sprite"].is_string()) {
                continue; // 모양은 클라이언트의 MaterialLibrary 가 본다
            }
            const std::string sprite = m["sprite"].get<std::string>();
            const std::string pointer = std::format("/materials/{}/sprite", name);
            if (sprite.starts_with("asset:")) {
                if (scan.find(std::string_view(sprite).substr(6)) == nullptr) {
                    c.error(
                        file, pointer, "A6",
                        std::format("에셋 id '{}' 가 프로젝트 assets/ 에 없다 (sbx asset import · .meta 의 id 확인)",
                                    sprite.substr(6)));
                }
            } else if (sprite.starts_with(std::string(asset::kAssetDir) + "/")) {
                if (checkRelativePath(sprite) || !hasPath(sprite)) {
                    c.error(file, pointer, "A6",
                            std::format("'{}' 가 프로젝트 assets/ 에 없다 (대소문자까지 같아야 한다)", sprite));
                }
            }
        }
    }
}

// 게임 UI (v0.7 M3-T1 — ui/model, U1 ~ U8): 팩마다 presentation/ui/styles.json 과 문서. 신호 · 행동은 콘텐츠, material
// 은 팩 materials.json + 엔진 에셋 (engineAssets — 비면 U8 을 보지 않는다), 문자열 키는 팩 presentation/strings (v0.7
// M4-T1 — 없는 키 U5 경고), 컴포넌트 칸은 [계획]
void checkGameUi(const content::ContentDatabase& db, const fs::path& engineAssets, ProjectReport& r) {
    using Names = std::set<std::string, std::less<>>;
    Names signals;
    Names actions;
    Names styles;
    Names materials;
    for (const content::SignalDef& s : db.signals()) {
        signals.insert(s.id);
    }
    for (const content::PlayerActionDef& a : db.playerActions()) { // 팩의 actions.json (Rule 의 action 이름이 아니다)
        actions.insert(a.id);
    }
    const auto addMaterials = [&](std::string_view text) {
        const json doc = json::parse(text, nullptr, false);
        if (doc.is_object() && doc.contains("materials") && doc["materials"].is_object()) {
            for (const auto& [name, m] : doc["materials"].items()) {
                materials.insert(name);
            }
        }
    };
    std::error_code ec;
    const bool knowMaterials = !engineAssets.empty() && fs::is_directory(engineAssets, ec);
    if (knowMaterials) {
        for (fs::directory_iterator it(engineAssets, ec), end; !ec && it != end; it.increment(ec)) {
            if (const auto text = io::readFile(it->path() / "materials.json")) {
                addMaterials(*text);
            }
        }
    }
    const auto issue = [](std::string file, const ui::UiIssue& i) {
        return ContentIssue{i.severity == ui::UiIssue::Severity::Error ? Severity::Error : Severity::Warning, i.rule,
                            std::move(file), i.pointer, i.message};
    };
    std::vector<std::tuple<std::string, std::string, ui::UiTheme>> themes; // (파일, 이름, 덮기)
    // 스타일 · material 먼저 (모든 팩) — 문서는 다른 팩의 스타일 · material 도 부를 수 있다
    for (const content::PackInfo& p : db.packs()) {
        if (!p.materials.empty()) {
            addMaterials(p.materials);
        }
        if (p.uiStyles.empty()) {
            continue;
        }
        const ui::UiStylesResult st = ui::parseUiStyles(p.uiStyles, p.id);
        for (const ui::UiIssue& i : st.issues) {
            r.issues.push_back(issue(std::format("{}/presentation/ui/styles.json", p.id), i));
        }
        for (const auto& [name, s] : st.styles) {
            styles.insert(name);
        }
        for (const auto& [name, theme] : st.themes) {
            themes.emplace_back(std::format("{}/presentation/ui/styles.json", p.id), name, theme);
        }
    }
    // 테마 (v0.7 M3-T6): 덮는 스타일이 없으면 경고 (그 칸은 쓰이지 않는다), 이름 표는 ui theme 이벤트가 본다
    Names themeNames{std::string(ui::kNoTheme)};
    for (const auto& [file, name, theme] : themes) {
        themeNames.insert(name);
        for (const auto& [style, patch] : theme) {
            if (!styles.contains(style)) {
                r.issues.push_back(ContentIssue{Severity::Warning, "U5", file,
                                                std::format("/themes/{}/{}", name, style),
                                                std::format("테마 '{}' 가 덮는 스타일 '{}' 이 없다", name, style)});
            }
        }
    }
    // 문자열 표 (v0.7 M4-T1 — ui/strings): 파일 이름 = 로케일 (U2), 표마다 모양 · 이름공간 · 상한. 키 모음은 문서의
    // "@<키>" 가 본다 (없으면 U5 경고). 같은 팩의 다른 표에 있는 키가 빠진 표는 경고 한 번 (기본 표의 글이 보인다)
    Names stringKeys;
    Names locales;
    for (const content::PackInfo& p : db.packs()) {
        std::map<std::string, std::pair<std::string, ui::StringEntries>> tables; // 맞춘 로케일 → (파일, 항목)
        for (const auto& [stem, text] : p.uiStrings) {
            const std::string file = std::format("{}/presentation/strings/{}.json", p.id, stem);
            if (!ui::isLocaleCode(stem)) {
                r.issues.push_back(
                    ContentIssue{Severity::Error, "U2", file, "",
                                 std::format("파일 이름 '{}' 이 로케일 (BCP 47 — ko · en · pt-BR …) 이 아니다", stem)});
                continue;
            }
            const std::string locale = ui::normalizeLocale(stem);
            if (tables.contains(locale)) {
                r.issues.push_back(
                    ContentIssue{Severity::Error, "U2", file, "",
                                 std::format("로케일 '{}' 의 표가 둘이다 ({})", locale, tables.at(locale).first)});
                continue;
            }
            ui::StringTableResult st = ui::parseStringTable(text, p.id);
            for (const ui::UiIssue& i : st.issues) {
                r.issues.push_back(issue(file, i));
            }
            for (const auto& [key, value] : st.entries) {
                stringKeys.insert(key);
            }
            locales.insert(locale);
            tables.emplace(locale, std::make_pair(file, std::move(st.entries)));
        }
        if (tables.size() < 2) {
            continue;
        }
        Names packKeys;
        for (const auto& [locale, table] : tables) {
            for (const auto& [key, value] : table.second) {
                packKeys.insert(key);
            }
        }
        for (const auto& [locale, table] : tables) {
            usize missing = 0;
            std::string first;
            for (const std::string& key : packKeys) {
                if (!table.second.contains(key)) {
                    if (missing++ == 0) {
                        first = key;
                    }
                }
            }
            if (missing > 0) {
                r.issues.push_back(ContentIssue{
                    Severity::Warning, "U5", table.first, "",
                    std::format("로케일 '{}' 에 이 팩의 다른 표에 있는 키 {} 개가 없다 (첫째 '{}') — 기본 표의 글을 "
                                "보인다",
                                locale, missing, first)});
            }
        }
    }
    r.uiLocales = locales.size();
    r.uiStrings = stringKeys.size();
    // 콘텐츠의 표시 이름 (v0.7 M4-T1 (2)): "@<키>" 로 시작하면 (행동 · 게임 모드 · 팀) 키가 표에 있어야 한다 — 없으면
    // 키 그대로 보인다 (U5 경고). "@@…" 는 글자 "@…"
    const auto checkName = [&](std::string_view name, std::string file, std::string pointer, std::string_view what) {
        if (!name.starts_with('@') || name.starts_with("@@")) {
            return;
        }
        const std::string_view key = name.substr(1);
        if (!ui::isUiKey(key)) {
            r.issues.push_back(ContentIssue{Severity::Warning, "U5", std::move(file), std::move(pointer),
                                            std::format("{} 이름 '{}' — \"@<팩>.<키>\" 꼴이 아니다", what, name)});
        } else if (!stringKeys.contains(key)) {
            r.issues.push_back(ContentIssue{
                Severity::Warning, "U5", std::move(file), std::move(pointer),
                std::format("{} 이름의 문자열 키 '{}' 가 문자열 표에 없다 — 키를 그대로 보인다", what, key)});
        }
    };
    for (const content::PlayerActionDef& a : db.playerActions()) {
        checkName(a.name, a.file, "", std::format("행동 '{}'", a.id)); // actions.json 은 배열 — 자리는 id 로
    }
    for (const content::GameMode& m : db.modes()) {
        checkName(m.name, m.file, "/name", std::format("게임 모드 '{}'", m.id));
        for (usize i = 0; i < m.teams.size(); ++i) {
            checkName(m.teams[i].name, m.file, std::format("/teams/{}/name", i), std::format("팀 '{}'", m.teams[i].id));
        }
    }

    std::vector<std::pair<std::string, ui::UiDocument>> docs; // (파일, 문서)
    Names targets;                                            // 문서 id · "<문서>.<노드>"
    usize nodes = 0;
    for (const content::PackInfo& p : db.packs()) {
        const ui::UiCheckContext context{p.id,    &signals,   &actions, &styles, knowMaterials ? &materials : nullptr,
                                         nullptr, &stringKeys};
        for (const auto& [stem, text] : p.uiDocuments) {
            const std::string file = std::format("{}/presentation/ui/{}.json", p.id, stem);
            ui::UiParseResult parsed = ui::parseUiDocument(stem, text, context);
            for (const ui::UiIssue& i : parsed.issues) {
                r.issues.push_back(issue(file, i));
            }
            if (parsed.document) {
                targets.insert(parsed.document->id);
                for (std::string& id : ui::nodeIds(*parsed.document)) {
                    targets.insert(std::move(id));
                }
                nodes += parsed.document->nodeCount;
                docs.emplace_back(file, std::move(*parsed.document));
            }
        }
    }
    for (const auto& [file, doc] : docs) {
        for (const ui::UiTargetRef& t : ui::uiTargets(doc)) {
            if (t.theme && !themeNames.contains(t.target)) {
                r.issues.push_back(
                    ContentIssue{Severity::Error, "U6", file, t.pointer,
                                 std::format("테마 '{}' 가 없다 (styles.json 의 themes · \"none\")", t.target)});
            } else if (!t.theme && !targets.contains(t.target)) {
                r.issues.push_back(ContentIssue{Severity::Error, "U6", file, t.pointer,
                                                std::format("ui 대상 '{}' — 그런 문서 · 노드가 없다", t.target)});
            }
        }
    }
    if (docs.size() > 32) { // 20 2.4 예산 — 게임의 문서 수 (팩마다 32 는 로더가 자른다)
        r.issues.push_back(ContentIssue{Severity::Error, "U7", "presentation/ui", "",
                                        std::format("게임 UI 문서 {} 개 — 게임마다 32 개까지", docs.size())});
    }
    if (nodes > 4096) { // 20 2.4 예산 — 게임의 노드 합
        r.issues.push_back(ContentIssue{Severity::Error, "U7", "presentation/ui", "",
                                        std::format("게임 UI 노드 합 {} 이 4096 을 넘는다", nodes)});
    }
    r.uiDocuments = docs.size();
    r.uiNodes = nodes;
}

// 설치한 패키지 (v0.4 M3-T2 · T3, ADR-0071 5): sandbox.lock 이 있으면 모양 · 매니페스트 dependencies 와 맞는가 · 설치
// 폴더 (.sandbox/packages) 와 같은가. 없으면 path · git 의존이 없어야 하고 설치 폴더도 비어야 한다 (P8). 설치 폴더를
// 콘텐츠 루트로 써도 되면 true
bool checkInstalled(const fs::path& projectDir, const GameManifest& m, Collector& c) {
    const std::string lockName(package::kLockFile);
    const fs::path installDir = projectDir / fs::path(std::string(package::kInstallDir));
    std::error_code ec;
    if (!fs::exists(projectDir / lockName, ec)) {
        bool ok = true;
        for (const content::PackDependency& d : m.dependencies) {
            if (d.source != content::PackSource::Root) {
                c.error(std::string(kManifestFile), std::format("/dependencies/{}", d.pack), "P8",
                        std::format("'{}' ({}) 를 설치하지 않았다 — sbx install", d.pack,
                                    d.source == content::PackSource::Path ? "path" : "git"));
                ok = false;
            }
        }
        bool any = false;
        for (const auto& e : fs::directory_iterator(installDir, ec)) {
            any = any || e.is_directory(ec);
        }
        if (any) {
            c.error(std::string(package::kInstallDir), "", "P8",
                    "설치한 패키지가 있는데 sandbox.lock 이 없다 — sbx install 로 다시 설치한다");
            ok = false;
        }
        return ok;
    }
    const auto text = io::readFile(projectDir / lockName);
    if (!text) {
        c.error(lockName, "", "P8", std::format("잠금 파일을 읽을 수 없다 — {}", text.error().describe()));
        return false;
    }
    const package::LockParseResult lock = package::parseLockFile(*text);
    for (const std::string& e : lock.errors) {
        c.error(lockName, "", "P8", e);
    }
    if (!lock.ok()) {
        return false;
    }
    const std::vector<std::string> stale = package::checkLockMatches(lock.lock, m.dependencies);
    for (const std::string& e : stale) {
        c.error(lockName, "", "P8", e + " — 잠금이 낡았다 (sbx install · sbx update)");
    }
    const std::vector<std::string> bad = package::verifyInstalled(projectDir, lock.lock);
    for (const std::string& e : bad) {
        c.error(lockName, "", "P8", e);
    }
    return stale.empty() && bad.empty();
}

// validateProject · openProject 공용: 매니페스트 → 엔진 범위 → 팩 → 시작 월드. 오류가 있어도 가능한 데까지 본다
void checkProject(const std::filesystem::path& projectDir, const SemVer& engine, const ecs::ComponentCatalog& catalog,
                  const ValidateOptions& options, ProjectReport& r, Opened& out) {
    Collector c(r.issues);
    const std::string file(kManifestFile);

    // 1. 매니페스트
    const auto text = io::readFile(projectDir / std::string(kManifestFile));
    if (!text) {
        c.error(file, "", "P1", std::format("매니페스트를 읽을 수 없다 — {}", text.error().describe()));
        return;
    }
    ManifestParseResult parsed = parseManifest(*text);
    r.issues.insert(r.issues.end(), parsed.issues.begin(), parsed.issues.end());
    if (!parsed.ok()) {
        return; // 필드가 비었을 수 있다 — 디스크 검사로 넘어가지 않는다
    }
    r.manifest = std::move(parsed.manifest);
    r.manifestRead = true;
    const GameManifest& m = r.manifest;

    // 2. 엔진 범위
    if (!m.engine.contains(engine)) {
        c.error(file, "/engine", "P3",
                std::format("이 엔진 {} 는 범위 \"{}\" 밖이다", engine.toString(), m.engine.text));
    }

    // 3. 콘텐츠 — 팩이 없으면 내장 콘텐츠 (세이브 폴더를 여는 규칙과 같다, WorldSource). 루트는 content/ 다음 설치한
    // 패키지 (.sandbox/packages — 잠금과 같을 때만, v0.4 M3-T2)
    const fs::path contentRoot = projectDir / "content";
    const fs::path installDir = projectDir / fs::path(std::string(package::kInstallDir));
    const bool installedOk = checkInstalled(projectDir, m, c);
    const std::vector<std::string> packs = loadedPacks(m);
    if (packs.empty()) {
        out.db = std::make_unique<content::ContentDatabase>(content::ContentDatabase::builtin());
    } else {
        std::error_code ec;
        std::vector<content::ContentRoot> roots;
        if (fs::is_directory(contentRoot, ec)) {
            roots.push_back({contentRoot, "content/"});
        }
        if (installedOk && fs::is_directory(installDir, ec)) {
            roots.push_back({installDir, std::string(package::kInstallDir) + "/"});
        }
        if (roots.empty()) {
            c.error("content", "", "P5", "content.packs · dependencies 가 있는데 content/ 폴더 · 설치한 패키지가 없다");
        } else {
            content::ContentLoadResult loaded = content::ContentLoader::load(roots, packs, catalog);
            const std::string rootDisplay = io::displayPath(roots.front().dir);
            for (ContentIssue& i : loaded.issues) {
                // 팩 파일은 "<루트 prefix><팩 폴더>/…", 루트 자체의 문제(팩을 찾을 수 없다 등)는 첫 루트의 전체 경로로
                if (i.file == rootDisplay) {
                    i.file = roots.front().prefix.substr(0, roots.front().prefix.size() - 1);
                }
                r.issues.push_back(std::move(i));
            }
            if (loaded.ok()) {
                out.db = std::make_unique<content::ContentDatabase>(std::move(loaded.db));
            }
        }
    }
    if (out.db) {
        r.contentHash = out.db->contentHash();
        r.prefabs = out.db->prefabs().size();
        summarizeScripts(*out.db, r);
        checkDependencies(m, *out.db, r, c);
    }
    // 5. 도구 파일 (P6 — 경고만: 게임 실행에는 쓰지 않는다). 콘텐츠 · 월드 결과와 무관하게 본다
    if (options.toolFiles) {
        checkSdkFiles(projectDir, r, c);
    }
    // 6. 프로젝트 에셋 (v0.6 NG-12) — 표시 전용이라 콘텐츠 · 월드 결과와 무관하게 본다
    {
        std::error_code ec;
        r.hasAssets = fs::is_directory(projectDir / std::string(asset::kAssetDir), ec);
        asset::AssetScan scan;
        if (r.hasAssets) {
            scan = asset::scanProjectAssets(projectDir);
            r.assets = scan.assets.size();
            r.unidentifiedAssets = scan.unidentified.size();
            r.issues.insert(r.issues.end(), std::make_move_iterator(scan.issues.begin()),
                            std::make_move_iterator(scan.issues.end()));
        }
        // 6b. 팩 presentation/materials.json 이 부르는 프로젝트 에셋 (v0.6 M6-T9 — A6): 없는 id · 파일은 받는 쪽에서
        // 마젠타
        if (out.db) {
            checkMaterialRefs(*out.db, scan, c);
        }
    }
    // 7. 세이브 마이그레이션 단계 (v0.6 NG-04 — P9): 단계의 시스템이 있고 onMigrate 가 있다, to 가 게임 버전을 넘지
    // 않는다
    for (usize i = 0; i < m.migrations.size(); ++i) {
        const MigrationStep& step = m.migrations[i];
        const std::string where = std::format("/migrations/{}", i);
        if (compareSemVer(step.to, m.version) > 0) {
            c.warning(file, where, "P9",
                      std::format("to {} 이 게임 버전 {} 보다 뒤 — 이 단계는 아직 쓰이지 않는다", step.to.toString(),
                                  m.version.toString()));
        }
        if (!out.db) {
            continue; // 콘텐츠 오류가 먼저
        }
        bool found = false;
        bool migrates = false;
        if (const auto& programs = out.db->scriptPrograms()) {
            for (const content::ScriptPackProgram& p : programs->packs) {
                for (const script::bc::SystemDesc& sd : p.module.systems) {
                    if (sd.id == step.system) {
                        found = true;
                        migrates = sd.onMigrate != script::api::kNoCallback;
                    }
                }
            }
        }
        if (!found || !migrates) {
            c.error(file, where + "/system", "P9",
                    found ? std::format("시스템 '{}' 에 onMigrate 가 없다", step.system)
                          : std::format("스크립트 시스템 '{}' 이 콘텐츠에 없다", step.system));
        }
    }

    // 3b. GameMode (schemaVersion 2) — 프로젝트 콘텐츠에 있어야 한다
    if (out.db && !m.gameMode.empty() && out.db->findMode(m.gameMode) == nullptr) {
        c.error(file, "/gameMode", "P5",
                std::format("gameMode '{}' 가 프로젝트 콘텐츠에 없다 (팩의 modes/*.json)", m.gameMode));
    }

    // 4. 시작 월드: 폴더 · 요약 · 팩 · 실제로 열기
    const fs::path worldDir = projectDir / fs::path(m.entryWorld);
    const std::string worldFile = m.entryWorld + "/world.json";
    std::error_code ec;
    if (!fs::is_directory(worldDir, ec)) {
        c.error(m.entryWorld, "", "P4", "entryWorld 폴더가 없다");
        return;
    }
    auto summary = scenario::readSaveSummary(worldDir);
    if (!summary) {
        c.error(worldFile, "", "P4", std::format("월드 요약을 읽을 수 없다 — {}", summary.error().describe()));
        return;
    }
    bool packsOk = true;
    for (usize i = 0; i < summary->packs.size(); ++i) {
        const std::string& p = summary->packs[i];
        if (std::find(packs.begin(), packs.end(), p) == packs.end()) {
            c.error(worldFile, std::format("/content/packs/{}", i), "P5",
                    std::format("월드가 쓰는 팩 '{}' 가 매니페스트 content.packs · dependencies 에 없다", p));
            packsOk = false;
        }
    }
    if (!out.db || !packsOk) {
        return; // 콘텐츠가 없으면 월드를 열어 볼 수 없다 (오류는 이미 있다)
    }
    if (summary->contentHash != out.db->contentHash()) {
        c.warning(worldFile, "/content/contentHash", "P5",
                  std::format("월드는 다른 콘텐츠로 저장됐다 (월드 {}, 프로젝트 {}) — 열리지만 다시 저장 권장",
                              replay::formatHash(summary->contentHash), replay::formatHash(out.db->contentHash())));
    }
    auto loaded = persist::loadWorld(catalog, *out.db, worldDir);
    if (!loaded) {
        c.error(worldFile, "", "P4", std::format("월드를 열 수 없다 — {}", loaded.error().describe()));
        return;
    }
    for (const std::string& w : loaded->warnings) {
        c.warning(worldFile, "", "P4", w);
    }
    r.worldOpened = true;
    r.worldTick = loaded->world->clock().tick();
    r.worldEntities = summary->entities;
    out.world = std::move(loaded->world);
}

} // namespace

ProjectReport validateProject(const std::filesystem::path& projectDir, const SemVer& engine,
                              const ecs::ComponentCatalog& catalog, const ValidateOptions& options) {
    ProjectReport r;
    Opened opened;
    checkProject(projectDir, engine, catalog, options, r, opened);
    // Asset Group (v0.6 NG-02 — A7 · A8) · Export Profile (v0.6 NG-08 — P10): 검사에만. 여는 길 (openProject) 은
    // 빌드 · 내보내기 설정으로 막지 않는다
    asset::AssetGroupsFile groups = asset::loadAssetGroups(projectDir);
    r.issues.insert(r.issues.end(), std::make_move_iterator(groups.issues.begin()),
                    std::make_move_iterator(groups.issues.end()));
    std::vector<std::string> groupNames;
    for (const asset::AssetGroup& g : groups.groups) {
        groupNames.push_back(g.name);
    }
    if (options.toolFiles && r.hasAssets && groups.ok() && opened.db) { // 정적 참조는 콘텐츠가 있어야 안다
        const asset::AssetScan scan = asset::scanProjectAssets(projectDir);
        asset::AssetUsage usage =
            asset::summarizeAssetUsage(scan, groups.groups, asset::materialAssetIds(*opened.db, scan));
        for (const asset::GroupSummary& g : usage.groups) {
            r.assetGroups.push_back(std::format("{} — {} 개 · {} 바이트", g.name, g.ids.size(), g.bytes));
        }
        r.unreferencedAssets = usage.unreferenced.size();
        r.issues.insert(r.issues.end(), std::make_move_iterator(usage.issues.begin()),
                        std::make_move_iterator(usage.issues.end()));
    }
    // 패키지를 푼 폴더 (toolFiles = false) 에는 groups.json 이 없다 — 빌드 쪽 선언이라 그룹 · A8 을 보지 않는다
    ExportProfiles exports = loadExportProfiles(projectDir, {.groups = options.toolFiles ? &groupNames : nullptr});
    r.exportProfiles = exports.profiles.size();
    if (opened.db) {
        checkGameUi(*opened.db, options.engineAssets, r);
    }
    r.issues.insert(r.issues.end(), std::make_move_iterator(exports.issues.begin()),
                    std::make_move_iterator(exports.issues.end()));
    return r;
}

Expected<bool> refreshTsconfig(const std::filesystem::path& projectDir) {
    const fs::path file = projectDir / script::sdk::kTsconfigFileName;
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) {
        return false;
    }
    const auto text = io::readFile(file);
    if (!text) {
        return std::unexpected(text.error());
    }
    // 만든 그대로인가 — paths · baseUrl 을 빼면 생성 결과와 같다 (include 는 설치 폴더 줄이 있거나 없거나)
    json have = json::parse(*text, nullptr, false);
    const json base = json::parse(script::sdk::generateTsconfig());
    if (!have.is_object() || have.size() != 2 || !have.contains("compilerOptions") || !have.contains("include") ||
        !have["compilerOptions"].is_object()) {
        return false;
    }
    have["compilerOptions"].erase("baseUrl");
    have["compilerOptions"].erase("paths");
    json withInstalled = base["include"];
    withInstalled.push_back(script::sdk::kInstalledScriptsInclude);
    if (have["compilerOptions"] != base["compilerOptions"] ||
        (have["include"] != base["include"] && have["include"] != withInstalled)) {
        return false;
    }
    // 스크립트가 있는 팩 — content/ 먼저, 같은 id 는 처음 것 (열기는 둘 다 있으면 V1 로 거절한다)
    std::vector<script::sdk::TsPackPath> packs;
    for (const auto& [root, prefix] : {std::pair{projectDir / "content", std::string("content/")},
                                       std::pair{projectDir / fs::path(std::string(package::kInstallDir)),
                                                 std::string(package::kInstallDir) + "/"}}) {
        std::vector<fs::path> dirs;
        for (const auto& e : fs::directory_iterator(root, ec)) {
            if (e.is_directory(ec) && fs::is_directory(e.path() / "scripts", ec)) {
                dirs.push_back(e.path());
            }
        }
        std::sort(dirs.begin(), dirs.end());
        for (const fs::path& d : dirs) {
            const auto pj = io::readFile(d / "pack.json");
            const json j = pj ? json::parse(*pj, nullptr, false) : json();
            if (!j.is_object() || !j.contains("id") || !j["id"].is_string()) {
                continue;
            }
            const std::string id = j["id"].get<std::string>();
            if (std::none_of(packs.begin(), packs.end(), [&](const auto& p) { return p.pack == id; })) {
                packs.push_back({id, prefix + d.filename().generic_string()});
            }
        }
    }
    const std::string next = script::sdk::generateTsconfig(packs);
    if (next == withoutCarriageReturns(*text)) {
        return false;
    }
    if (auto w = io::writeFileAtomic(file, next); !w) {
        return std::unexpected(w.error());
    }
    return true;
}

Expected<OpenedProject> openProject(const std::filesystem::path& projectDir, const SemVer& engine,
                                    const ecs::ComponentCatalog& catalog, const ValidateOptions& options) {
    ProjectReport r;
    Opened opened;
    checkProject(projectDir, engine, catalog, options, r, opened);
    if (!r.ok() || !opened.world) {
        std::string msg = std::format("게임 프로젝트 오류 {}개", r.errorCount());
        usize shown = 0;
        for (const ContentIssue& i : r.issues) {
            if (i.severity == Severity::Error && shown++ < 5) {
                msg += "\n  " + i.describeWithHelp();
            }
        }
        return makeError(ErrorCode::ValidationFailed, msg, io::displayPath(projectDir));
    }
    OpenedProject out;
    out.manifest = std::move(r.manifest);
    out.content = std::move(opened.db);
    out.world = std::move(opened.world);
    for (const ContentIssue& i : r.issues) {
        out.warnings.push_back(i.describe()); // ok() 이므로 모두 경고
    }
    // 게임 모드가 있으면 시작 월드는 언제나 Lobby 에서 시작한다 (세이브된 세션 상태와 무관 — v0.2 M2-T3, ADR-0045).
    // 검사가 모드가 콘텐츠에 있는 것을 보았다 (P5)
    if (!out.manifest.gameMode.empty()) {
        if (auto s = game::resetSession(*out.world, out.manifest.gameMode); !s) {
            return std::unexpected(s.error());
        }
    }
    return out;
}

std::filesystem::path projectSavesRoot(const std::filesystem::path& projectDir) {
    return projectDir / "worlds";
}

std::optional<std::string> entryWorldSaveName(const GameManifest& manifest) {
    constexpr std::string_view kPrefix = "worlds/";
    const std::string_view e = manifest.entryWorld;
    if (!e.starts_with(kPrefix) || e.size() == kPrefix.size() ||
        e.find('/', kPrefix.size()) != std::string_view::npos) {
        return std::nullopt;
    }
    return std::string(e.substr(kPrefix.size()));
}

bool isProjectFolder(const std::filesystem::path& dir) {
    std::error_code ec;
    return fs::is_regular_file(dir / std::string(kManifestFile), ec);
}

std::string defaultEngineRange(const SemVer& engine) {
    // 1.0 전에는 minor 마다 깨질 수 있다는 SemVer 의 뜻(^0.x)을 그대로 따르면 엔진이 0.2.0 이 되는 순간 지금 만든
    // 프로젝트가 모두 열리지 않는다 — 1.0 까지는 하한만 두고, 1.0 부터는 major 범위
    if (engine.major == 0) {
        return std::format(">={}.{}.{} <1.0.0", engine.major, engine.minor, engine.patch);
    }
    return std::format("^{}", engine.major);
}

namespace {

// contentRoot 아래 팩 폴더: pack.json 의 id → 폴더 (ContentLoader 와 같은 규칙 — 폴더 이름은 자유)
std::map<std::string, fs::path, std::less<>> packFolders(const fs::path& root) {
    std::map<std::string, fs::path, std::less<>> out;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(root, ec)) {
        if (!e.is_directory(ec)) {
            continue;
        }
        const auto text = io::readFile(e.path() / "pack.json");
        if (!text) {
            continue;
        }
        const json j = json::parse(*text, nullptr, false);
        if (j.is_object() && j.contains("id") && j["id"].is_string()) {
            out.emplace(j["id"].get<std::string>(), e.path());
        }
    }
    return out;
}

bool isEmptyOrMissing(const fs::path& dir) {
    std::error_code ec;
    if (!fs::exists(dir, ec)) {
        return true;
    }
    return fs::is_directory(dir, ec) && fs::is_empty(dir, ec);
}

} // namespace

Expected<NewProjectResult> createProject(const std::filesystem::path& projectDirArg, const NewProjectOptions& options,
                                         const SemVer& engine, const ecs::ComponentCatalog& catalog) {
    // "MyGame/" 처럼 끝에 구분자가 있으면 임시 폴더가 그 안("MyGame/.sbx-new")에 생긴다 — 마지막 마디로 맞춘다
    fs::path projectDir = projectDirArg.lexically_normal();
    if (projectDir.filename().empty()) {
        projectDir = projectDir.parent_path();
    }
    const std::string where = io::displayPath(projectDir);
    if (!isEmptyOrMissing(projectDir)) {
        return makeError(ErrorCode::AlreadyExists, "폴더가 비어 있지 않습니다 — 새 프로젝트는 빈 폴더에만 만든다",
                         where);
    }

    // 1. 매니페스트 (형식 검사는 parseManifest 와 같은 규칙 — 쓰고 다시 읽어 본다)
    GameManifest m;
    m.gameId = options.gameId;
    m.name = options.name.empty() ? options.gameId.substr(options.gameId.rfind('.') + 1) : options.name;
    m.version = SemVer{0, 1, 0, {}, {}};
    auto range = parseVersionRange(defaultEngineRange(engine));
    if (!range) {
        return std::unexpected(range.error());
    }
    m.engine = std::move(*range);
    m.entryWorld = "worlds/main";

    // 2. 템플릿: 콘텐츠와 시작 월드
    std::unique_ptr<scenario::IScenario> sc;
    if (!options.fromScenario.empty()) {
        sc = scenario::makeScenario(options.fromScenario);
        if (!sc) {
            return makeError(ErrorCode::NotFound,
                             std::format("그런 시나리오가 없습니다 (시나리오: {})", scenario::scenarioNames()),
                             options.fromScenario);
        }
        m.contentPacks = sc->requiredPacks();
    }
    if (!options.gameMode.empty()) {
        m.schemaVersion = std::max<u32>(m.schemaVersion, 2); // gameMode 는 2 부터 (새 프로젝트는 지금 판 그대로)
        m.gameMode = options.gameMode;                       // 콘텐츠에 있는지는 아래 2 에서 (형식은 지금)
    }
    const ManifestParseResult check = parseManifest(writeManifest(m));
    if (!check.ok()) {
        std::string msg = "매니페스트를 만들 수 없습니다";
        for (const ContentIssue& i : check.issues) {
            msg += "\n  " + i.describeWithHelp();
        }
        return makeError(ErrorCode::ValidationFailed, msg, where);
    }
    content::ContentDatabase db = content::ContentDatabase::builtin();
    if (sc) {
        auto loaded = scenario::loadScenarioContent(*sc, options.contentRoot, catalog);
        if (!loaded) {
            return std::unexpected(loaded.error());
        }
        db = std::move(*loaded);
    }
    if (!options.gameMode.empty() && db.findMode(options.gameMode) == nullptr) {
        std::string modes;
        for (const content::GameMode& gm : db.modes()) {
            modes += (modes.empty() ? "" : ", ") + gm.id;
        }
        return makeError(ErrorCode::NotFound,
                         std::format("게임 모드 '{}' 가 템플릿 콘텐츠에 없습니다 (있는 모드: {})", options.gameMode,
                                     modes.empty() ? "없음" : modes),
                         where);
    }

    // 3. 옆의 임시 폴더에 만든다 (실패하면 지운다 — 사용자 폴더에 반쯤 만든 프로젝트를 남기지 않는다)
    fs::path staging = projectDir;
    staging += ".sbx-new";
    std::error_code ec;
    fs::remove_all(staging, ec);
    struct Cleanup {
        fs::path dir;
        ~Cleanup() {
            std::error_code e;
            fs::remove_all(dir, e);
        }
    } cleanup{staging};
    if (auto r = io::createDirectories(staging); !r) {
        return std::unexpected(r.error());
    }
    NewProjectResult result;
    if (sc) {
        const auto folders = packFolders(options.contentRoot);
        for (const content::PackInfo& p : db.packs()) {
            const auto it = folders.find(p.id);
            if (it == folders.end()) {
                return makeError(ErrorCode::NotFound, std::format("팩 '{}' 의 폴더를 찾을 수 없습니다", p.id),
                                 io::displayPath(options.contentRoot));
            }
            fs::create_directories(staging / "content", ec);
            fs::copy(it->second, staging / "content" / it->second.filename(), fs::copy_options::recursive, ec);
            if (ec) {
                return makeError(ErrorCode::IoError,
                                 std::format("팩 '{}' 을 복사할 수 없습니다: {}", p.id, ec.message()),
                                 io::displayPath(it->second));
            }
            result.copiedPacks.push_back(p.id);
        }
        scenario::ScenarioRunner runner(catalog, db, std::move(sc), options.seed);
        runner.step(); // setup() 의 초기 명령이 첫 틱에 적용된다
        if (auto r = persist::saveWorld(runner.world(), staging / "worlds" / "main", persist::SaveOptions{"main"});
            !r) {
            return std::unexpected(r.error());
        }
    } else {
        sim::WorldDesc desc;
        desc.seed = options.seed;
        desc.startPaused = true; // 빈 월드는 편집부터
        sim::SimulationWorld world(catalog, db, desc);
        if (auto r = persist::saveWorld(world, staging / "worlds" / "main", persist::SaveOptions{"main"}); !r) {
            return std::unexpected(r.error());
        }
    }
    if (auto r = saveManifest(staging, m); !r) {
        return std::unexpected(r.error());
    }
    // SDK (v0.3 M5-T1, ADR-0065): sdk/sandbox.d.ts · tsconfig.json — 스크립트를 쓰기 시작할 때 IDE 가 바로 안다
    if (auto r = io::createDirectories(staging / script::sdk::kProjectSdkDir); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = io::writeFileAtomic(staging / script::sdk::kProjectSdkDir / script::sdk::kDtsFileName,
                                     script::sdk::generateSandboxDts());
        !r) {
        return std::unexpected(r.error());
    }
    if (auto r = io::writeFileAtomic(staging / script::sdk::kTsconfigFileName, script::sdk::generateTsconfig()); !r) {
        return std::unexpected(r.error());
    }

    // 4. 만든 것이 검사를 통과해야 제자리로 (경고도 없어야 한다 — 방금 만든 프로젝트다)
    const ProjectReport report = validateProject(staging, engine, catalog);
    if (!report.ok() || report.warningCount() != 0 || !report.worldOpened) {
        std::string msg = "만든 프로젝트가 검사를 통과하지 못했습니다 (엔진 버그)";
        for (const ContentIssue& i : report.issues) {
            msg += "\n  " + i.describeWithHelp();
        }
        return makeError(ErrorCode::ValidationFailed, msg, where);
    }
    if (fs::exists(projectDir, ec)) {
        fs::remove(projectDir, ec); // 빈 폴더 (위에서 확인)
    }
    if (projectDir.has_parent_path()) {
        fs::create_directories(projectDir.parent_path(), ec);
    }
    ec = io::renameRetrying(staging, projectDir); // 방금 쓴 · 검사한 파일을 백신 · 색인기가 잠깐 잡으면 다시 (Windows)
    if (ec) {
        return makeError(ErrorCode::IoError, std::format("프로젝트 폴더를 넣을 수 없습니다: {}", ec.message()), where);
    }
    result.manifest = std::move(m);
    result.worldTick = report.worldTick;
    result.worldEntities = report.worldEntities;
    return result;
}

} // namespace sbx::project
