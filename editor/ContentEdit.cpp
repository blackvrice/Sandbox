#include "editor/ContentEdit.hpp"

#include <filesystem>
#include <format>
#include <string_view>
#include <utility>

#include "core/content/ContentDatabase.hpp"
#include "core/content/ContentLoader.hpp"
#include "core/content/ScriptPrograms.hpp"
#include "core/ecs/ComponentCatalog.hpp"
#include "editor/ContentItems.hpp"
#include "editor/services/TriggerNodes.hpp"
#include "foundation/text/TextPosition.hpp"
#include "foundation/text/Utf8.hpp"

namespace sbx::editor {

bool checkContentEdit(const IEditorHost& host, content::ContentKind kind, const std::string& id,
                      const std::string& text, std::vector<ContentIssue>& out) {
    out.clear();
    const content::ContentDatabase* db = host.content();
    const ecs::ComponentCatalog* catalog = host.catalog();
    if (db == nullptr || catalog == nullptr) {
        out.push_back({true, "접속 전입니다"});
        return false;
    }
    ecs::Json value = contentEditValue(kind, id, text);
    if (value.is_discarded() || !value.is_object()) {
        out.push_back({true, "JSON 객체가 아닙니다 (괄호 · 따옴표 · 쉼표를 확인하십시오)"});
        return false;
    }
    content::ContentOverlay overlay = db->overlay();
    overlay.set(kind, id, std::move(value));
    const content::ContentLoadResult r = content::ContentLoader::applyOverlay(*db, overlay, *catalog);
    std::string file = std::format("overlay/{}/{}.json", content::contentKindFolder(kind), id);
    if (kind == content::ContentKind::Script) {
        // 스크립트 진단은 팩 파일 자리로 온다 ("<팩 폴더>/scripts/a.ts" · 포인터 "줄:열")
        const auto f = scriptFileOf(*db, id);
        file = f ? f->display : file;
    }
    for (const content::ContentIssue& i : r.issues) {
        const bool error = i.severity == content::ContentIssue::Severity::Error;
        if (error || i.file == file) { // 경고는 이 항목 것만 (팩의 다른 경고는 늘 있던 것)
            std::string line = i.describe();
            if (kind == content::ContentKind::Script && i.file == file) {
                line += scriptExcerpt(text, i.pointer);
            }
            if (!i.help.empty()) {
                line += "\n  고치는 법: " + i.help; // v0.9 M6-T4
            }
            out.push_back({error, std::move(line)});
        }
    }
    return r.ok();
}

ScriptSaveResult saveScriptEdit(const content::ContentDatabase& db, services::DocumentService& docs,
                                const std::string& id, const std::string& text,
                                std::map<std::string, SavedScript, std::less<>>& saved, bool force) {
    ScriptSaveResult r;
    const auto file = scriptFileOf(db, id);
    if (!file || file->disk.empty()) {
        r.message = std::format("'{}' 의 팩 폴더를 모릅니다 — 팩 파일에 저장할 수 없습니다", id);
        return r;
    }
    if (file->installed) {
        r.message = std::format(
            "{} — 설치한 패키지의 파일은 고치지 않습니다 (프로젝트 팩에서 고치거나 [적용 (오버레이)])", file->display);
        return r;
    }
    std::optional<std::string_view> base;
    if (const auto it = saved.find(id); it != saved.end()) {
        base = it->second.written;
    } else if (file->text != nullptr) {
        base = *file->text;
    }
    r = saveScriptFile(docs, file->disk, text, base, force);
    if (r.status == ScriptSaveResult::Status::Saved) {
        saved[id] = SavedScript{r.written, text};
    }
    return r;
}

ecs::Json contentEditValue(content::ContentKind kind, const std::string& id, const std::string& text) {
    if (kind == content::ContentKind::Script) {
        return ecs::Json{{"id", id}, {"source", text}}; // 스크립트 오버레이 값 (ADR-0066)
    }
    return ecs::Json::parse(text, nullptr, false);
}

std::string scriptExcerpt(const std::string& source, std::string_view pointer) {
    // pointer = "줄:열" (1 부터 — 열은 코드 포인트, 진단과 같은 단위) → "\n  12 | <그 줄>\n     |     ^" (길면 자른다).
    // 줄 · 열은 텍스트 위치 계약으로 (v0.9 NG-05 — 줄 끝 CRLF · CR · U+2028 도 컴파일러와 같게, 줄 끝 글자는 보이지
    // 않는다). ^ 줄은 화면 칸 (한글 2 칸) 만큼 띄우고 탭은 탭으로 (그 줄과 같은 들여쓰기 — 고정폭 글꼴에서 맞는다)
    const usize colon = pointer.find(':');
    const auto number = [](std::string_view d) {
        u32 n = 0;
        if (d.empty() || d.size() > 9) {
            return u32{0};
        }
        for (const char ch : d) {
            if (ch < '0' || ch > '9') {
                return u32{0};
            }
            n = n * 10 + static_cast<u32>(ch - '0');
        }
        return n;
    };
    const u32 line = number(pointer.substr(0, colon));
    const u32 column = colon == std::string_view::npos ? 0 : number(pointer.substr(colon + 1));
    if (line == 0 || text::lineColAt(source, source.size()).line < line) {
        return {};
    }
    const std::string_view whole = text::lineAt(source, line);
    constexpr usize kMax = 160;
    usize cut = whole.size();
    if (cut > kMax) {
        cut = kMax;
        while (cut > 0 && (static_cast<unsigned char>(whole[cut]) & 0xC0) == 0x80) {
            --cut; // UTF-8 글자 가운데를 자르지 않는다
        }
    }
    std::string out = std::format("\n  {} | {}{}", line, whole.substr(0, cut), cut < whole.size() ? "…" : "");
    if (column >= 1) {
        const usize at = text::offsetAt(whole, {1, column});
        if (at <= cut) {
            std::string pad;
            for (usize i = 0; i < at;) {
                const usize start = i;
                const char32_t cp = utf8::decodeNext(whole, i);
                pad += cp == U'\t' ? std::string("\t")
                                   : std::string(text::displayWidth(whole.substr(start, i - start)), ' ');
            }
            out += std::format("\n  {} | {}^", std::string(std::to_string(line).size(), ' '), pad);
        }
    }
    return out;
}


std::optional<std::string> scriptIdForFile(const content::ContentDatabase& db, const std::filesystem::path& file) {
    namespace fs = std::filesystem;
    if (db.sources() == nullptr || file.extension() != ".ts") {
        return std::nullopt;
    }
    std::error_code ec;
    const fs::path target = fs::weakly_canonical(file, ec);
    for (const content::ContentSourcePack& sp : db.sources()->packs) {
        if (sp.dir.empty() || sp.folder.starts_with(".sandbox/packages/")) {
            continue; // 설치한 패키지의 파일은 고치지 않는다
        }
        const fs::path rel = target.lexically_relative(fs::weakly_canonical(sp.dir, ec));
        const std::string r = rel.generic_string();
        if (rel.empty() || r.starts_with("..") || !r.starts_with("scripts/")) {
            continue;
        }
        if (auto id = content::scriptOverlayId(sp.info.id, r)) {
            return id;
        }
    }
    return std::nullopt;
}

std::string createScriptFile(const content::ContentDatabase& db, services::DocumentService& docs,
                             const std::filesystem::path& file) {
    std::error_code ec;
    if (std::filesystem::exists(file, ec)) {
        return std::format("{} 가 이미 있습니다", file.filename().generic_string());
    }
    const std::optional<std::string> id = scriptIdForFile(db, file);
    if (!id) {
        return std::format("{} — 이 월드가 읽은 팩의 scripts/ 아래가 아니라 스크립트 id 를 만들 수 없습니다",
                           file.generic_string());
    }
    if (currentContentText(db, content::ContentKind::Script, *id)) {
        return std::format("스크립트 '{}' 가 이미 있습니다", *id);
    }
    std::map<std::string, SavedScript, std::less<>> saved;
    const ScriptSaveResult r = saveScriptEdit(db, docs, *id, scriptTemplate(*id), saved, false);
    return r.status == ScriptSaveResult::Status::Saved ? std::string() : r.message;
}

std::string scriptTemplate(const std::string& id) {
    return std::format(R"(import {{ defineSystem }} from "sandbox"

// 19-SANDBOXSCRIPT 17 · 18장 — ctx.query · ctx.read · ctx.write (16장)
export default defineSystem({{
  id: "{}",
  onTick(ctx) {{
  }},
}})
)",
                       id);
}

ecs::Json contentTemplate(content::ContentKind kind, const std::string& id) {
    const std::string pack = id.substr(0, id.find('.'));
    switch (kind) {
    case content::ContentKind::Prefab:
        return ecs::Json{{"id", id},
                         {"name", ""},
                         {"tags", ecs::Json::array()},
                         {"components", ecs::Json{{"core.transform", ecs::Json::object()}}}};
    case content::ContentKind::Rule:
        return ecs::Json{
            {"id", id},
            {"action", "act"},
            {"range", 1.0},
            {"effects", ecs::Json::array({ecs::Json{{"op", "event"}, {"name", pack + ".event"}, {"who", "target"}}})}};
    case content::ContentKind::Trigger:
        return triggerTemplate(id);
    case content::ContentKind::Script:
        return ecs::Json{{"id", id}, {"source", scriptTemplate(id)}};
    case content::ContentKind::Behavior:
        return ecs::Json{
            {"id", id},
            {"initial", "idle"},
            {"states", ecs::Json::array(
                           {ecs::Json{{"id", "idle"}, {"onTick", ecs::Json::array({ecs::Json{{"action", "idle"}}})}}})},
            {"transitions", ecs::Json::array()}};
    }
    return ecs::Json::object();
}


} // namespace sbx::editor
