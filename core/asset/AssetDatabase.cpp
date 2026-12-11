#include "core/asset/AssetDatabase.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <map>
#include <mutex>
#include <set>

#include <nlohmann/json.hpp>
#include <thesoryta/core/ContentHash.hpp>
#include <thesoryta/core/Ids.hpp>
#include <thesoryta/registry/AssetIndex.hpp>

#include "core/project/GameProject.hpp"
#include "foundation/io/FileIo.hpp"

namespace sbx::asset {

namespace fs = std::filesystem;
using json = nlohmann::json;
using content::ContentIssue;
using Severity = ContentIssue::Severity;

namespace {

void add(std::vector<ContentIssue>& out, Severity s, std::string rule, std::string file, std::string message) {
    out.push_back({s, std::move(rule), std::move(file), "", std::move(message)});
}

bool endsWithMeta(std::string_view rel) noexcept {
    return rel.size() > kMetaSuffix.size() && rel.ends_with(kMetaSuffix);
}

// 훑기 결과 + 이 프로젝트에 이미 쓰인 모든 id (충돌한 것까지 — 새 id 가 그것과 겹치지 않게)
struct Scanned {
    AssetScan scan;
    std::set<std::string> usedIds;
};

// 폴더 걷기 · 내용 해시 · 사이드카 짝짓기 · id 충돌 판정은 Thesoryta (thesoryta::scanDirectory — ADR-0296) 가 한다.
// 여기에 남은 것은 Genesyra 의 규칙: .meta JSON 읽기 (외부 사이드카 훅), 문제 코드 A1 ~ A5 · 글, 프로젝트 경로 규칙 ·
// 대소문자 겹침, 사본의 라벨 합치기, groups.json 제외.
//   S1 사이드카 깨짐 → A1 (.meta 경로)   S2 사이드카 없음 → A2   S3 같은 id 다른 내용 → A3 (id 마다 하나)
//   S4 짝 없는 사이드카 → A4             S5 링크 · 경로 · 크기 → A5 (오류)   S6 사본 → copies (문제 아님)
Scanned scanImpl(const fs::path& projectDir) {
    Scanned out;
    AssetScan& r = out.scan;
    const fs::path root = projectDir / std::string(kAssetDir);
    std::error_code ec;
    if (!fs::is_directory(root, ec)) {
        return out;
    }
    const std::string prefix = std::string(kAssetDir) + "/";
    const std::string groupsRel = std::string(kGroupsFile).substr(prefix.size()); // "groups.json" (assets/ 기준)

    // .meta 를 읽은 결과 (원본 상대 경로 → 읽은 것 또는 깨진 이유). 훅은 Worker 에서 불릴 수 있다
    struct MetaRead {
        std::optional<AssetMeta> meta;
        std::string broken;
    };
    std::mutex metaMutex;
    std::map<std::string, MetaRead> metaByRel;
    const auto relOf = [&](const fs::path& p) { return p.lexically_relative(root).generic_string(); };

    thesoryta::ScanOptions opt;
    opt.virtualRoot = "assets://";
    opt.ignoreNames.clear(); // Genesyra 는 숨김 파일도 에셋 규칙으로 본다 (예전 훑기와 같게)
    opt.extraSidecarSuffixes = {std::string(kMetaSuffix)};
    opt.limits.maxFileBytes = kMaxAssetBytes;
    opt.limits.maxEntries = static_cast<thesoryta::u32>(kMaxAssets * 2); // 원본 + .meta
    opt.externalSidecar =
        [&](const fs::path& source) -> thesoryta::Result<std::optional<thesoryta::AssetMetadata>> {
        fs::path metaFile = source;
        metaFile += std::string(kMetaSuffix);
        std::error_code e;
        if (!fs::is_regular_file(metaFile, e)) {
            return std::optional<thesoryta::AssetMetadata>{};
        }
        const auto text = io::readFile(metaFile);
        auto meta = text ? parseAssetMeta(*text) : Expected<AssetMeta>(std::unexpected(text.error()));
        std::optional<thesoryta::AssetId> id;
        if (meta) {
            if (auto parsed = thesoryta::AssetId::parse(meta->id); parsed && parsed->valid()) {
                id = thesoryta::AssetId(*parsed);
            } else {
                // parseAssetMeta 가 이미 확인한 id (isAssetId) 다. 모두 0 인 id 는 Genesyra 에서 유효하지만 Thesoryta 는 nil 을 받지
                // 않으므로 그 id 에서 결정적으로 만든 대리 id 로 넘긴다. 결과의 id 는 .meta 의 글자 그대로 (metaByRel)
                id = thesoryta::AssetId::fromName("genesyra.asset.nil-id", meta->id);
            }
        }
        const std::lock_guard lock(metaMutex);
        if (!meta || !id) {
            const std::string why = !meta ? meta.error().message : "id 를 읽지 못했다";
            metaByRel[relOf(source)] = {std::nullopt, why};
            return axiontela::makeError(axiontela::ErrorCode::ParseError, why);
        }
        thesoryta::AssetMetadata m;
        m.id = *id;
        metaByRel[relOf(source)] = {std::move(*meta), {}};
        return std::optional<thesoryta::AssetMetadata>{std::move(m)};
    };

    auto scanned = thesoryta::scanDirectory(root, opt);
    if (!scanned) {
        const auto& e = scanned.error();
        add(r.issues, Severity::Error, "A5", std::string(kAssetDir),
            e.code == axiontela::ErrorCode::OutOfRange
                ? std::format("assets/ 의 파일이 {} 개를 넘는다", kMaxAssets * 2)
                : std::format("훑지 못했다 — {}", e.message));
        return out;
    }
    thesoryta::ScanResult& ts = *scanned;

    std::vector<std::string> all; // 프로젝트 경로 규칙 · 대소문자 검사 대상 (원본 + .meta)
    std::set<std::string> badPath;
    std::map<std::string, std::vector<std::string>> conflicts; // A3: id → 경로들
    std::set<std::string> copies;                              // S6 의 사본 경로
    for (const thesoryta::ScanIssue& i : ts.issues) {
        const std::string rel = prefix + i.path;
        if (i.path == groupsRel) {
            continue; // 그룹 선언 (NG-02) — 에셋이 아니다
        }
        if (i.code == "S1") {
            const auto it = metaByRel.find(i.path);
            add(r.issues, Severity::Warning, "A1", rel + std::string(kMetaSuffix),
                std::format(".meta 를 읽을 수 없다 — {} (id 없는 에셋으로 본다. 가져오기가 새 id 를 쓴다)",
                            it != metaByRel.end() ? it->second.broken : i.message));
        } else if (i.code == "S2") {
            add(r.issues, Severity::Warning, "A2", rel,
                "id 가 없다 (.meta 없음) — 가져오기가 새 id 를 쓴다. 경로로 부른 참조는 옮기면 끊긴다");
        } else if (i.code == "S3") {
            const auto it = metaByRel.find(i.path);
            if (it != metaByRel.end() && it->second.meta) {
                conflicts[it->second.meta->id].push_back(rel);
            }
        } else if (i.code == "S4") {
            add(r.issues, Severity::Warning, "A4", rel, "원본이 없는 .meta — 원본과 함께 옮기거나 지운다");
            all.push_back(rel);
            if (const auto text = io::readFile(root / fs::path(i.path))) {
                if (const auto meta = parseAssetMeta(*text)) {
                    out.usedIds.insert(meta->id); // 다시 나타날 원본의 id 를 새 id 로 쓰지 않게
                }
            }
        } else if (i.code == "S5") {
            add(r.issues, Severity::Error, "A5", rel,
                std::format("에셋이 될 수 없다 (링크 · 경로 · 크기 — 원본 {} MiB 까지) — {}", kMaxAssetBytes >> 20,
                            i.message));
        } else if (i.code == "S6") {
            copies.insert(i.path);
        }
    }
    for (auto& [id, paths] : conflicts) {
        // 경로 순 첫째와 내용이 다른 첫 파일을 글에 적는다 (어느 쪽도 고르지 않는다)
        std::sort(paths.begin(), paths.end());
        const auto hashOf = [&](const std::string& rel) {
            const auto bytes = io::readFile(projectDir / fs::path(rel));
            return bytes ? thesoryta::ContentHash::of(std::string_view(*bytes)).toString() : std::string{};
        };
        const std::string first = hashOf(paths.front());
        std::string other = paths.size() > 1 ? paths[1] : paths.front();
        for (usize k = 1; k < paths.size(); ++k) {
            if (hashOf(paths[k]) != first) {
                other = paths[k];
                break;
            }
        }
        out.usedIds.insert(id);
        add(r.issues, Severity::Error, "A3", paths.front(),
            std::format("id {} 가 내용이 다른 두 파일에 있다 — '{}' · '{}'. 어느 쪽도 고르지 않는다: 복사한 쪽에 새 id "
                        "(assignNewAssetId)",
                        id, paths.front(), other));
        all.insert(all.end(), paths.begin(), paths.end());
    }

    // 에셋 — .meta 로 id 를 가진 원본만 (Thesoryta 는 id 없는 원본에 경로 id 를 주지만 Genesyra 는 쓰지 않는다)
    std::map<std::string, AssetEntry> byId;
    for (const thesoryta::AssetMetadata& m : ts.assets) {
        const std::string rel = m.virtualPath.substr(std::string_view("assets://").size());
        if (rel == groupsRel) {
            continue;
        }
        const auto it = metaByRel.find(rel);
        all.push_back(prefix + rel);
        if (it == metaByRel.end() || !it->second.meta) {
            continue;
        }
        all.push_back(prefix + rel + std::string(kMetaSuffix));
        const AssetMeta& meta = *it->second.meta;
        out.usedIds.insert(meta.id);
        AssetEntry e{meta.id, prefix + rel, m.contentHash.toString(), m.fileSize, {}, meta.labels};
        byId.emplace(meta.id, std::move(e));
    }
    for (const std::string& rel : copies) {
        const auto it = metaByRel.find(rel);
        if (it == metaByRel.end() || !it->second.meta) {
            continue;
        }
        all.push_back(prefix + rel);
        all.push_back(prefix + rel + std::string(kMetaSuffix));
        if (const auto e = byId.find(it->second.meta->id); e != byId.end()) {
            e->second.copies.push_back(prefix + rel);
            std::set<std::string> labels(e->second.labels.begin(), e->second.labels.end());
            labels.insert(it->second.meta->labels.begin(), it->second.meta->labels.end());
            e->second.labels.assign(labels.begin(), labels.end());
        }
    }
    for (const std::string& rel : ts.unidentified) {
        if (rel == groupsRel) {
            continue;
        }
        r.unidentified.push_back(prefix + rel);
        all.push_back(prefix + rel);
        if (const auto it = metaByRel.find(rel); it != metaByRel.end()) {
            all.push_back(prefix + rel + std::string(kMetaSuffix)); // 깨진 .meta
        }
    }

    // 프로젝트 경로 규칙 (P4 — Thesoryta 의 이식성 규칙보다 좁다: 공백 · 비 ASCII …) · 대소문자 겹침
    std::sort(all.begin(), all.end());
    all.erase(std::unique(all.begin(), all.end()), all.end());
    for (const std::string& rel : all) {
        if (const auto why = project::checkRelativePath(rel)) {
            add(r.issues, Severity::Error, "A5", rel, std::format("에셋 경로: {}", *why));
            badPath.insert(rel);
        }
    }
    std::erase_if(all, [&](const std::string& p) { return badPath.contains(p); });
    if (const auto clash = project::findCaseConflict(all)) {
        add(r.issues, Severity::Error, "A5", std::string(kAssetDir),
            std::format("대소문자만 다른 경로 {} — Windows · macOS 에서 한 파일이 된다", *clash));
    }
    std::erase_if(r.unidentified, [&](const std::string& p) { return badPath.contains(p); });
    for (auto& [id, e] : byId) {
        std::erase_if(e.copies, [&](const std::string& p) { return badPath.contains(p); });
        if (badPath.contains(e.path)) {
            if (e.copies.empty()) {
                continue;
            }
            e.path = e.copies.front();
            e.copies.erase(e.copies.begin());
        }
        r.assets.push_back(std::move(e)); // id 순 (map)
    }
    std::sort(r.unidentified.begin(), r.unidentified.end());
    return out;
}

// 쓰인 id 와 겹치지 않는 새 id (생성기가 같은 값을 거듭 주면 오류 — 시험의 고정 생성기)
Expected<std::string> freshId(const IdGenerator& newId, std::set<std::string>& used) {
    for (int attempt = 0; attempt < 16; ++attempt) {
        std::string id = newId();
        if (!isAssetId(id)) {
            return makeError(ErrorCode::InvalidArgument,
                             std::format("새 id '{}' 가 32 글자 소문자 16 진수가 아니다", id));
        }
        if (used.insert(id).second) {
            return id;
        }
    }
    return makeError(ErrorCode::AlreadyExists, "이미 쓰인 id 와 겹치지 않는 새 id 를 만들지 못했다");
}

} // namespace

bool isAssetLabel(std::string_view text) noexcept {
    return !text.empty() && text.size() <= 32 && std::all_of(text.begin(), text.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}

bool isAssetId(std::string_view text) noexcept {
    return text.size() == 32 && std::all_of(text.begin(), text.end(),
                                            [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

Expected<AssetMeta> parseAssetMeta(std::string_view jsonText) {
    const json j = json::parse(jsonText, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        return makeError(ErrorCode::ParseError, "JSON 객체가 아니다");
    }
    for (const auto& [key, value] : j.items()) {
        if (key != "id" && key != "importer" && key != "settings" && key != "labels") {
            return makeError(ErrorCode::ValidationFailed, std::format("모르는 키 '{}'", key));
        }
    }
    AssetMeta m;
    if (!j.contains("id") || !j["id"].is_string() || !isAssetId(j["id"].get<std::string>())) {
        return makeError(ErrorCode::ValidationFailed, "\"id\" 는 32 글자 소문자 16 진수");
    }
    m.id = j["id"].get<std::string>();
    if (!j.contains("importer") || !j["importer"].is_string() || j["importer"].get<std::string>().empty()) {
        return makeError(ErrorCode::ValidationFailed, "\"importer\" 는 비지 않은 문자열 (\"image@1\")");
    }
    m.importer = j["importer"].get<std::string>();
    if (j.contains("settings") && !j["settings"].is_object()) {
        return makeError(ErrorCode::ValidationFailed, "\"settings\" 는 객체");
    }
    m.settings = j.contains("settings") ? j["settings"].dump() : "{}"; // nlohmann 객체는 키 순 — 정규형
    if (j.contains("labels")) {
        const json& l = j["labels"];
        if (!l.is_array() || l.size() > kMaxLabels) {
            return makeError(ErrorCode::ValidationFailed,
                             std::format("\"labels\" 는 {} 개까지의 문자열 배열", kMaxLabels));
        }
        for (const json& v : l) {
            if (!v.is_string() || !isAssetLabel(v.get<std::string>())) {
                return makeError(ErrorCode::ValidationFailed, "라벨은 [a-z0-9_-] 1 ~ 32 글자");
            }
            m.labels.push_back(v.get<std::string>());
        }
        std::sort(m.labels.begin(), m.labels.end());
        if (std::adjacent_find(m.labels.begin(), m.labels.end()) != m.labels.end()) {
            return makeError(ErrorCode::ValidationFailed, "같은 라벨이 두 번 있다");
        }
    }
    return m;
}

std::string writeAssetMeta(const AssetMeta& meta) {
    std::string labels;
    if (!meta.labels.empty()) {
        std::vector<std::string> sorted = meta.labels;
        std::sort(sorted.begin(), sorted.end());
        labels = std::format("  \"labels\": {},\n", json(sorted).dump());
    }
    return std::format("{{\n  \"id\": {},\n  \"importer\": {},\n{}  \"settings\": {}\n}}\n", json(meta.id).dump(),
                       json(meta.importer).dump(), labels, meta.settings.empty() ? std::string("{}") : meta.settings);
}

std::string randomAssetId() {
    // 128 비트 무작위 (Thesoryta AssetId — OS 난수). 프로젝트 사이에서 겹칠 걱정이 없는 크기. 시뮬레이션 밖
    return thesoryta::AssetId::generate().toString();
}

std::string importerFor(std::string_view relPath) {
    std::string ext(relPath.substr(relPath.find_last_of('.') == std::string_view::npos ? relPath.size()
                                                                                       : relPath.find_last_of('.')));
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    return ext == ".png" ? "image@1" : ext == ".wav" ? "sound@1" : "file@1"; // sound@1 — v0.11 NG-17
}

bool AssetScan::ok() const noexcept {
    return std::none_of(issues.begin(), issues.end(),
                        [](const ContentIssue& i) { return i.severity == Severity::Error; });
}

const AssetEntry* AssetScan::find(std::string_view id) const noexcept {
    const auto it = std::lower_bound(assets.begin(), assets.end(), id,
                                     [](const AssetEntry& e, std::string_view key) { return e.id < key; });
    return it != assets.end() && it->id == id ? &*it : nullptr;
}

AssetScan scanProjectAssets(const fs::path& projectDir) {
    return scanImpl(projectDir).scan;
}

Expected<usize> importAssets(const fs::path& projectDir, const IdGenerator& newId) {
    Scanned s = scanImpl(projectDir);
    for (const ContentIssue& i : s.scan.issues) {
        if (i.severity == Severity::Error) {
            return makeError(ErrorCode::ValidationFailed, std::format("에셋 문제를 먼저 고친다 — {}", i.describe()));
        }
    }
    usize written = 0;
    for (const std::string& rel : s.scan.unidentified) {
        auto id = freshId(newId, s.usedIds);
        if (!id) {
            return std::unexpected(id.error());
        }
        const AssetMeta meta{*id, importerFor(rel), "{}", {}};
        if (auto w = io::writeFileAtomic(projectDir / fs::path(rel + std::string(kMetaSuffix)), writeAssetMeta(meta));
            !w) {
            return std::unexpected(w.error());
        }
        ++written;
    }
    return written;
}

Expected<std::string> assignNewAssetId(const fs::path& projectDir, std::string_view relPath, const IdGenerator& newId) {
    const std::string rel(relPath);
    if (const auto why = project::checkRelativePath(rel)) {
        return makeError(ErrorCode::InvalidArgument, std::format("에셋 경로: {}", *why), rel);
    }
    if (!rel.starts_with(std::string(kAssetDir) + "/") || endsWithMeta(rel) || rel == kGroupsFile) {
        return makeError(ErrorCode::InvalidArgument, "assets/ 아래의 원본 파일 (.meta · groups.json 아님) 을 준다",
                         rel);
    }
    std::error_code ec;
    const fs::path file = projectDir / fs::path(rel);
    if (fs::is_symlink(file, ec) || !fs::is_regular_file(file, ec)) {
        return makeError(ErrorCode::NotFound, "원본 파일이 없다", io::displayPath(file));
    }
    Scanned s = scanImpl(projectDir);
    const fs::path metaFile = projectDir / fs::path(rel + std::string(kMetaSuffix));
    AssetMeta meta{"", importerFor(rel), "{}", {}};
    if (const auto text = io::readFile(metaFile)) {
        if (auto old = parseAssetMeta(*text)) {
            meta = std::move(*old); // importer · settings 는 그대로
        }
    }
    auto id = freshId(newId, s.usedIds);
    if (!id) {
        return std::unexpected(id.error());
    }
    meta.id = *id;
    if (auto w = io::writeFileAtomic(metaFile, writeAssetMeta(meta)); !w) {
        return std::unexpected(w.error());
    }
    return *id;
}

} // namespace sbx::asset
