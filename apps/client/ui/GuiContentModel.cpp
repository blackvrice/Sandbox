#include "apps/client/ui/GuiContentModel.hpp"

#include <algorithm>
#include <array>
#include <format>

#include "core/content/ContentDatabase.hpp"
#include "core/content/ContentLoader.hpp"
#include "core/content/ScriptPrograms.hpp"
#include "editor/ContentItems.hpp"
#include "editor/PackGroups.hpp"
#include "editor/services/ScriptAssist.hpp"
#include "editor/services/TriggerNodes.hpp"
#include "editor/ui/ContentPanel.hpp"
#include "foundation/text/TextPosition.hpp"
#include "script/tools/LanguageIndex.hpp"

namespace sbx::client {

std::vector<std::string> contentSummaryLines(const content::ContentDatabase& db, content::ContentKind kind,
                                             std::string_view id) {
    std::vector<std::string> out;
    switch (kind) {
    case content::ContentKind::Rule:
        if (const content::Rule* r = db.findRule(id)) {
            out.push_back(std::format("action {} · 우선순위 {} · 범위 {:.1f} · 조건 {} · 효과 {}{}", r->action, r->priority,
                                      static_cast<double>(r->range), r->conditions.size(), r->effects.size(),
                                      r->exclusive ? " · 배타" : ""));
        }
        break;
    case content::ContentKind::Behavior:
        if (const content::BehaviorGraph* g = db.findBehavior(id)) {
            out.push_back(std::format("상태 {} · 전이 {}", g->states.size(), g->transitions.size()));
            for (usize i = 0; i < g->states.size(); ++i) {
                const auto& st = g->states[i];
                out.push_back(std::format("  • {}{}  (들어갈 때 {} · 틱마다 {} · 나갈 때 {})", st.id, i == g->initial ? " ◀ 처음" : "",
                                          st.onEnter.size(), st.onTick.size(), st.onExit.size()));
            }
            for (const content::Transition& t : g->transitions) {
                const std::string from = t.from == content::kAnyState ? std::string("*") : g->states.at(t.from).id;
                out.push_back(std::format("  • {} → {}  (우선순위 {})", from, g->states.at(t.to).id, t.priority));
            }
        }
        break;
    case content::ContentKind::Trigger:
        if (const content::TriggerDef* t = db.findTrigger(id)) {
            static constexpr std::array<const char*, 6> kEvents{"게임 시작", "매 틱", "타이머", "영역 진입", "점수", "죽음"};
            out.push_back(std::format("{} · 조건 {} · 효과 {} · 틱마다 {}{} — 실행 표현 {} 줄",
                                      kEvents.at(static_cast<usize>(t->event.kind)), t->conditions.size(), t->effects.size(),
                                      t->perTick, t->hasSubject ? " · 대상 있음" : "", t->program.size()));
            for (const std::string& line : editor::describeProgram(*t)) {
                out.push_back("  " + line);
            }
        }
        break;
    case content::ContentKind::Script: {
        // 이 파일이 정의한 시스템 (콘텐츠의 바이트코드 — 마지막으로 받아들여진 소스)
        const auto path = content::scriptOverlayPath(id);
        const auto& programs = db.scriptPrograms();
        if (const auto f = editor::scriptFileOf(db, id)) {
            out.push_back(f->display);
        }
        if (!path || !programs) {
            break;
        }
        for (const content::ScriptPackProgram& pp : programs->packs) {
            if (pp.pack != path->pack) {
                continue;
            }
            for (const script::bc::SystemDesc& s : pp.module.systems) {
                if (s.module != path->rel) {
                    continue;
                }
                std::string line = std::format("시스템 {}", s.id);
                if (s.onTick != script::api::kNoCallback) {
                    line += s.intervalTicks == 1 ? " · onTick" : std::format(" · onTick ({} 틱마다)", s.intervalTicks);
                }
                line += s.onStart != script::api::kNoCallback ? " · onStart" : "";
                line += s.onEvent != script::api::kNoCallback ? " · onEvent" : "";
                line += s.onStop != script::api::kNoCallback ? " · onStop" : "";
                out.push_back(std::move(line));
            }
        }
        break;
    }
    case content::ContentKind::Prefab:
        if (const content::Prefab* p = db.findPrefab(id)) {
            std::string names;
            for (const content::PrefabComponent& c : p->components) {
                names += (names.empty() ? "" : " · ") + c.name;
            }
            out.push_back(std::format("{} · 태그 {}", p->name.empty() ? "(이름 없음)" : p->name, db.describeTags(p->tags)));
            out.push_back(names);
        }
        break;
    }
    return out;
}

editor::gui::ContentView makeGuiContentView(const editor::gui::ContentPanel& panel, const editor::Editor& editor,
                                            editor::IEditorHost& host) {
    editor::gui::ContentView v;
    const content::ContentDatabase* db = host.content();
    if (db == nullptr) {
        return v; // 접속 전
    }
    v.available = true;
    v.editable = host.permissions().content;
    v.kind = panel.kind();
    v.overlayCount = db->overlay().size();
    // 팩별 묶음은 전부로 한 번 — 패널이 묶음 안에서 거른다 (ImGui 창은 거른 뒤 묶는다 — 묶음 차례는 팩 · 출처로 정해져 같다)
    const std::vector<editor::ContentItem> items = editor::contentItems(*db, v.kind);
    std::vector<std::string_view> ids;
    for (const editor::ContentItem& it : items) {
        ids.push_back(it.id);
    }
    for (const editor::PackGroup& g : editor::groupByPack(*db, ids)) {
        editor::gui::ContentListGroup group;
        group.label = g.label;
        for (const usize i : g.items) {
            group.items.push_back({items[i].id, items[i].overlay});
        }
        v.groups.push_back(std::move(group));
    }
    v.selected = panel.selected();
    if (!v.selected.empty()) {
        v.current = editor::currentContentText(*db, v.kind, v.selected);
        v.inOverlay = db->overlay().find(v.kind, v.selected) != nullptr;
        v.summary = contentSummaryLines(*db, v.kind, v.selected);
    }
    v.catalog = host.catalog();
    v.content = db;
    if (v.kind == content::ContentKind::Prefab) {
        for (const content::Prefab& p : db->prefabs()) {
            v.prefabs.push_back(p.id);
        }
        if (v.catalog != nullptr) {
            for (const ecs::ComponentInfo& info : v.catalog->all()) {
                if (ecs::hasFlag(info.flags, ecs::ComponentFlags::EditorVisible) &&
                    !content::isEngineManagedComponent(info.name)) {
                    v.addable.emplace_back(info.name);
                }
            }
            std::ranges::sort(v.addable);
        }
    }
    // ImGui 창과 같이 — Editor 의 마지막 사유 중 콘텐츠 거절만
    if (editor.lastMessage().find("콘텐츠") != std::string::npos) {
        v.message = editor.lastMessage();
    }
    return v;
}

GuiContentKey guiContentKey(const editor::gui::ContentPanel& panel, const editor::Editor& editor, const editor::IEditorHost& host) {
    GuiContentKey k;
    k.revision = host.contentRevision();
    k.known = k.revision != 0;
    k.db = host.content();
    k.generation = host.worldGeneration();
    k.kind = panel.kind();
    k.selected = panel.selected();
    k.editable = host.permissions().content;
    k.catalog = host.catalog();
    // makeGuiContentView 와 같은 거름 — 콘텐츠 거절만 보기에 든다
    if (editor.lastMessage().find("콘텐츠") != std::string::npos) {
        k.message = editor.lastMessage();
    }
    return k;
}

void runGuiContentIntent(const editor::gui::WorkspaceIntent& intent, editor::gui::ContentPanel& panel, editor::Editor& editor,
                         editor::IEditorHost& host) {
    using K = editor::gui::WorkspaceIntent::Kind;
    const auto kind = static_cast<content::ContentKind>(intent.value);
    const content::ContentDatabase* db = host.content();
    std::vector<editor::ContentPanelState::Issue> found;
    const auto result = [&](bool sent) {
        std::vector<editor::gui::ContentIssueLine> lines;
        for (editor::ContentPanelState::Issue& i : found) {
            lines.push_back({i.error, std::move(i.text)});
        }
        panel.setResult(std::move(lines), sent);
    };
    switch (intent.kind) {
    case K::ContentCheck:
        (void)editor::checkContentEdit(host, kind, intent.command, intent.text, found);
        if (found.empty()) {
            found.push_back({false, "문제 없음"});
        }
        result(false);
        return;
    case K::ContentApply: {
        if (!host.permissions().content) {
            return;
        }
        bool sent = false;
        if (editor::checkContentEdit(host, kind, intent.command, intent.text, found) &&
            editor.editContent(host, kind, intent.command, editor::contentEditValue(kind, intent.command, intent.text))) {
            found.push_back({false, "보냈습니다 — 서버가 받아들이면 모두에게 적용됩니다"});
            sent = true;
        }
        result(sent);
        return;
    }
    case K::ContentRevert: // 팩 값으로 = 오버레이에서 뺀다
        if (host.permissions().content) {
            result(editor.editContent(host, kind, intent.command, nullptr));
        }
        return;
    case K::ContentNew: {
        if (db == nullptr || !host.permissions().content || intent.command.empty() || kind == content::ContentKind::Script) {
            return;
        }
        const std::optional<std::string> existing = editor::currentContentText(*db, kind, intent.command);
        panel.openItem(intent.command, existing ? *existing : editor::contentTemplate(kind, intent.command).dump(2),
                       !existing.has_value());
        return;
    }
    default:
        return;
    }
}

void runGuiScriptAnalysis(editor::gui::ContentPanel& panel, const editor::IEditorHost& host, f64 now) {
    if (const std::optional<editor::gui::ScriptCompletionRequest> c = panel.scriptCompletionDue()) {
        if (const content::ContentDatabase* db = host.content()) {
            if (const std::optional<editor::ScriptWorkspace> ws = editor::scriptWorkspace(*db, c->id, c->text, &panel.scriptDrafts())) {
                panel.openScriptCompletion(*ws);
            }
        }
    }
    if (const std::optional<editor::gui::ScriptNavRequest> n = panel.scriptNavDue()) {
        // 색인 (ADR-0207) — ImGui 콘텐츠 창의 goToDefinition · findScriptReferences · scriptQuickFixes 와 같은 언어 색인
        using Kind = editor::gui::ScriptNavRequest::Kind;
        const content::ContentDatabase* db = host.content();
        const std::optional<editor::ScriptWorkspace> ws =
            db != nullptr ? editor::scriptWorkspace(*db, n->id, n->text, &panel.scriptDrafts()) : std::nullopt;
        const auto own = content::scriptOverlayPath(n->id);
        if (!ws || !own) {
            panel.setNavMessage("이 스크립트는 팩을 읽은 작업 공간이 없어 색인을 쓸 수 없다");
        } else if (n->kind == Kind::Definition) {
            const std::optional<script::SourceRange> def = script::findDefinition(ws->query(n->offset));
            const std::optional<std::string> id =
                !def ? std::nullopt : def->file == ws->file ? std::optional<std::string>(n->id) : editor::scriptIdOfWorkspaceFile(*ws, def->file, own->pack);
            if (def && id) {
                panel.navigateTo(*id, def->begin);
            } else {
                panel.setNavMessage("F12 — 정의를 찾지 못했다 (이름 위에서)");
            }
        } else if (n->kind == Kind::Rename) {
            // F2 (ADR-0208) — ImGui 창의 renameInScripts 와 같은 renameSymbol: 이 파일은 패널이 한 단계로, 다른 파일은 drafts
            const script::RenameResult r = script::renameSymbol(ws->query(n->offset), n->newName);
            if (!r.ok()) {
                panel.setNavMessage(r.error);
            } else {
                std::vector<script::FileEdit> here;
                std::map<usize, std::vector<script::FileEdit>> byFile;
                for (const script::FileEdit& e : r.edits) {
                    if (e.file == ws->file) {
                        here.push_back(e);
                    } else {
                        byFile[e.file].push_back(e);
                    }
                }
                std::map<std::string, std::string, std::less<>> others;
                for (auto& [file, edits] : byFile) {
                    const std::optional<std::string> id = editor::scriptIdOfWorkspaceFile(*ws, file, own->pack);
                    if (!id) {
                        continue;
                    }
                    std::string text = ws->files[file].text; // 작업 공간의 글 = draft · 오버레이 · 팩 원본
                    std::ranges::sort(edits, [](const script::FileEdit& a, const script::FileEdit& b) { return a.begin > b.begin; });
                    for (const script::FileEdit& e : edits) {
                        text.replace(e.begin, e.end - e.begin, e.text);
                    }
                    others[*id] = std::move(text);
                }
                panel.applyRename(n->newName, std::move(here), std::move(others));
            }
        } else if (n->kind == Kind::Search) {
            // 여러 파일 찾기 (ADR-0213) — 작업 공간의 파일마다 줄 안에서 (대소문자 무시는 ASCII — 편집기의 찾기와 같다), 처음 500 곳
            constexpr usize kLimit = 500;
            const auto lower = [](char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; };
            std::string needle = n->newName;
            std::ranges::transform(needle, needle.begin(), lower);
            std::vector<editor::gui::ScriptReference> hits;
            bool capped = false;
            for (usize file = 0; file < ws->files.size() && !capped; ++file) {
                const std::string& text = ws->files[file].text;
                std::string folded = text;
                std::ranges::transform(folded, folded.begin(), lower);
                const std::optional<std::string> id =
                    file == ws->file ? std::optional<std::string>(n->id) : editor::scriptIdOfWorkspaceFile(*ws, file, own->pack);
                if (!id || needle.empty() || needle.find('\n') != std::string::npos) {
                    continue;
                }
                for (usize at = folded.find(needle); at != std::string::npos; at = folded.find(needle, at + needle.size())) {
                    if (hits.size() == kLimit) {
                        capped = true;
                        break;
                    }
                    const u32 line = text::lineColAt(text, at).line;
                    std::string preview(text::lineAt(text, line));
                    const usize first = preview.find_first_not_of(" \t");
                    preview = first == std::string::npos ? std::string() : preview.substr(first);
                    hits.push_back({*id, ws->files[file].path, at, line, std::move(preview)});
                }
            }
            panel.setSearchResults(n->newName, std::move(hits), capped);
        } else if (n->kind == Kind::References) {
            std::string of;
            std::vector<editor::gui::ScriptReference> refs;
            for (const script::SourceRange& r : script::findReferences(ws->query(n->offset))) {
                const std::string& fileText = ws->files[r.file].text;
                if (of.empty()) {
                    of = fileText.substr(r.begin, r.end - r.begin);
                }
                const std::optional<std::string> id =
                    r.file == ws->file ? std::optional<std::string>(n->id) : editor::scriptIdOfWorkspaceFile(*ws, r.file, own->pack);
                if (!id) {
                    continue;
                }
                const u32 line = text::lineColAt(fileText, r.begin).line;
                std::string preview(text::lineAt(fileText, line));
                const usize first = preview.find_first_not_of(" 	");
                preview = first == std::string::npos ? std::string() : preview.substr(first);
                refs.push_back({*id, ws->files[r.file].path, r.begin, line, std::move(preview)});
            }
            panel.setReferences(std::move(of), std::move(refs));
        } else {
            std::vector<script::QuickFix> fixes = script::quickFixes(ws->query(n->offset));
            std::erase_if(fixes, [&](const script::QuickFix& f) { // 이 파일만 고치는 것 (ImGui 창과 같다)
                return std::ranges::any_of(f.edits, [&](const script::FileEdit& e) { return e.file != ws->file; });
            });
            panel.setQuickFixes(std::move(fixes));
        }
    }
    if (const std::optional<editor::gui::ScriptHoverRequest> h = panel.scriptHoverDue()) {
        std::optional<script::HoverInfo> info;
        if (const content::ContentDatabase* db = host.content()) {
            if (const std::optional<editor::ScriptWorkspace> ws = editor::scriptWorkspace(*db, h->id, h->text, &panel.scriptDrafts())) {
                info = script::hover(ws->query(h->offset));
            }
        }
        panel.setScriptHover(h->offset, std::move(info));
    }
    const std::optional<editor::gui::ScriptAnalysisRequest> req = panel.scriptAnalysisDue(now);
    if (!req) {
        return;
    }
    std::vector<editor::ScriptMark> marks;
    if (const content::ContentDatabase* db = host.content()) {
        // 팩을 읽지 않은 스크립트 (새 오버레이 파일 등) 면 작업 공간이 없다 — 진단 없음 (ImGui 편집기와 같다)
        if (const std::optional<editor::ScriptWorkspace> ws = editor::scriptWorkspace(*db, req->id, req->text, &panel.scriptDrafts())) {
            marks = editor::analyzeScript(*ws);
        }
    }
    panel.setScriptMarks(req->version, std::move(marks));
}

} // namespace sbx::client
