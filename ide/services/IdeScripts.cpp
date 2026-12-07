#include "ide/services/IdeScripts.hpp"

#include <algorithm>
#include <format>
#include <set>
#include <utility>

#include <nlohmann/json.hpp>

#include "foundation/io/FileIo.hpp"

namespace sbx::ide::services {

namespace fs = std::filesystem;

namespace {

bool isScriptRel(std::string_view inPack) {
    return inPack.starts_with("scripts/") && inPack.ends_with(".ts");
}

std::string utf8Name(const fs::path& p) {
    const std::u8string s = p.generic_u8string();
    return std::string(s.begin(), s.end());
}

} // namespace

bool ideInstalledPath(std::string_view rel) noexcept {
    return rel.starts_with(".sandbox/packages/");
}

void IdeScriptIndex::addPack(const IdeProject& project, const std::string& packJsonRel, bool installed) {
    auto path = project.resolve(packJsonRel);
    auto text = path ? io::readFile(*path) : Expected<std::string>(std::unexpected(path.error()));
    if (!text) {
        m_problems.push_back(std::format("{}: 읽지 못했다 — {}", packJsonRel, text.error().describe()));
        return;
    }
    const nlohmann::json doc = nlohmann::json::parse(*text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object() || !doc.contains("id") || !doc["id"].is_string()) {
        m_problems.push_back(std::format("{}: pack.json 이 아니다 (\"id\" 글자가 필요하다)", packJsonRel));
        return;
    }
    IdePack p;
    p.id = doc["id"].get<std::string>();
    p.installed = installed;
    const usize slash = packJsonRel.rfind('/');
    p.folder = slash == std::string::npos ? std::string() : packJsonRel.substr(0, slash);
    if (const auto it = doc.find("requires"); it != doc.end() && it->is_array()) {
        for (const nlohmann::json& r : *it) {
            if (r.is_string()) {
                p.dependencies.push_back(r.get<std::string>());
            }
        }
    }
    if (this->pack(p.id) != nullptr) {
        m_problems.push_back(std::format("{}: 팩 id '{}' 가 두 폴더에 있다", packJsonRel, p.id));
        return;
    }
    m_packs.push_back(std::move(p));
}

void IdeScriptIndex::rebuild(const IdeProject& project) {
    m_packs.clear();
    m_problems.clear();
    for (const editor::services::ProjectFileEntry& e : project.files()) {
        if (e.kind != editor::services::ProjectFileKind::Folder && e.name == "pack.json") {
            addPack(project, e.rel, false);
        }
    }
    // 설치 패키지 (탐색기에는 숨김) — 폴더 이름 순 (같은 순서로 다시 만든다)
    std::error_code ec;
    const fs::path packages = project.root() / ".sandbox" / "packages";
    std::vector<std::string> names;
    for (fs::directory_iterator it(packages, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->is_directory(ec) && !it->is_symlink(ec) && fs::is_regular_file(it->path() / "pack.json", ec)) {
            names.push_back(utf8Name(it->path().filename()));
        }
    }
    std::ranges::sort(names);
    for (const std::string& n : names) {
        addPack(project, ".sandbox/packages/" + n + "/pack.json", true);
    }
}

const IdePack* IdeScriptIndex::pack(std::string_view id) const {
    const auto it = std::ranges::find(m_packs, id, &IdePack::id);
    return it != m_packs.end() ? &*it : nullptr;
}

std::optional<std::pair<const IdePack*, std::string>> IdeScriptIndex::scriptOf(std::string_view rel) const {
    const IdePack* best = nullptr;
    for (const IdePack& p : m_packs) {
        const bool inside = p.folder.empty() || (rel.size() > p.folder.size() && rel.starts_with(p.folder) && rel[p.folder.size()] == '/');
        if (inside && (best == nullptr || p.folder.size() > best->folder.size())) {
            best = &p; // 가장 안쪽 팩
        }
    }
    if (best == nullptr) {
        return std::nullopt;
    }
    std::string inPack(best->folder.empty() ? rel : rel.substr(best->folder.size() + 1));
    if (!isScriptRel(inPack)) {
        return std::nullopt;
    }
    return std::pair{best, std::move(inPack)};
}

void IdeScriptIndex::addScripts(const IdeProject& project, const IdePack& p, std::string_view prefix, const IdeUnsaved& unsaved,
                                std::map<std::string, std::string>& out) const {
    // 디스크에서 훑는다 — 설치 패키지는 탐색기 트리 (숨김 폴더 빼기) 에 없다. 심볼릭 링크는 따라가지 않는다
    const fs::path packDir = p.folder.empty() ? project.root() : project.root() / fs::path(std::u8string(p.folder.begin(), p.folder.end()));
    std::error_code ec;
    for (fs::recursive_directory_iterator it(packDir / "scripts", fs::directory_options::none, ec), end; !ec && it != end;
         it.increment(ec)) {
        if (it->is_symlink(ec)) {
            it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file(ec) || it->path().extension() != ".ts") {
            continue;
        }
        const std::string inPack = utf8Name(fs::relative(it->path(), packDir, ec));
        if (ec || !isScriptRel(inPack)) {
            ec.clear();
            continue;
        }
        const std::string rel = p.folder.empty() ? inPack : p.folder + "/" + inPack;
        std::string text;
        if (const auto u = unsaved.find(rel); u != unsaved.end()) {
            text = u->second;
        } else if (auto t = io::readFile(it->path()); t) {
            text = std::move(*t);
        }
        out[std::string(prefix) + inPack] = std::move(text);
    }
}

std::optional<editor::ScriptWorkspace> IdeScriptIndex::workspace(const IdeProject& project, std::string_view rel,
                                                                std::string_view text, const IdeUnsaved& unsaved) const {
    const auto own = scriptOf(rel);
    if (!own) {
        return std::nullopt;
    }
    std::map<std::string, std::string> scripts;
    addScripts(project, *own->first, {}, unsaved, scripts);
    scripts[own->second] = std::string(text); // 편집 중인 글 (새 파일이라 트리에 아직 없어도)
    editor::ScriptWorkspace ws;
    for (auto& [name, source] : scripts) {
        if (name == own->second) {
            ws.file = ws.files.size();
        }
        ws.files.push_back(script::SourceFile{name, std::move(source)});
    }
    // 의존 팩 (이어지는 의존까지) — 콘텐츠 로더 · Studio 의 scriptWorkspace 와 같은 이름 "@<팩>/scripts/…" · 같은 imports
    ws.imports.push_back({std::string(), own->first->dependencies});
    std::vector<std::string> pending = own->first->dependencies;
    std::set<std::string> seen;
    while (!pending.empty()) {
        const std::string id = std::move(pending.back());
        pending.pop_back();
        const IdePack* dep = pack(id);
        if (!seen.insert(id).second || dep == nullptr) {
            continue; // 프로젝트 밖 팩 — 검사기가 알린다
        }
        std::map<std::string, std::string> depScripts;
        addScripts(project, *dep, std::format("@{}/", id), unsaved, depScripts);
        for (auto& [name, source] : depScripts) {
            ws.files.push_back(script::SourceFile{name, std::move(source)});
        }
        ws.imports.push_back({id, dep->dependencies});
        pending.insert(pending.end(), dep->dependencies.begin(), dep->dependencies.end());
    }
    return ws;
}

std::optional<std::string> IdeScriptIndex::relOf(std::string_view ownRel, std::string_view workspacePath) const {
    const IdePack* p = nullptr;
    std::string_view inPack = workspacePath;
    if (workspacePath.starts_with('@')) {
        const usize slash = workspacePath.find('/');
        if (slash == std::string_view::npos) {
            return std::nullopt;
        }
        p = pack(workspacePath.substr(1, slash - 1));
        inPack = workspacePath.substr(slash + 1);
    } else if (const auto own = scriptOf(ownRel)) {
        p = own->first;
    }
    if (p == nullptr || !isScriptRel(inPack)) {
        return std::nullopt;
    }
    return p->folder.empty() ? std::string(inPack) : p->folder + "/" + std::string(inPack);
}

} // namespace sbx::ide::services
