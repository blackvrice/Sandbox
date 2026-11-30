#include "ide/gui/IdeWorkspace.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include "foundation/text/Utf8.hpp"

namespace sbx::ide::gui {

using services::IdeDocuments;
using services::IdeFileType;
namespace fs = std::filesystem;

namespace {

constexpr usize kMaxOutputRows = 2000;
constexpr gui::KeyCode kKeyS = 'S', kKeyW = 'W', kKeyQ = 'Q', kKeyTab = 9;

bool command(gui::KeyModifiers m) noexcept { // Ctrl (macOS 는 Cmd 도)
    return m == gui::KeyModifiers::control || m == gui::KeyModifiers::meta;
}
bool commandShift(gui::KeyModifiers m) noexcept {
    return m == (gui::KeyModifiers::control | gui::KeyModifiers::shift) || m == (gui::KeyModifiers::meta | gui::KeyModifiers::shift);
}

std::optional<editor::SyntaxLanguage> syntaxOf(IdeFileType t) {
    switch (t) {
    case IdeFileType::SandboxScript:
        return editor::SyntaxLanguage::SandboxScript;
    case IdeFileType::Json:
        return editor::SyntaxLanguage::Json;
    default:
        return std::nullopt;
    }
}

std::string fileName(std::string_view rel) {
    const usize slash = rel.rfind('/');
    return std::string(slash == std::string_view::npos ? rel : rel.substr(slash + 1));
}

// 시작 글 — 프로젝트가 없을 때 · 문서가 없을 때 (읽기 전용)
std::string welcome(const services::IdeProject* project) {
    if (project == nullptr) {
        return "Sandbox IDE\n\n"
               "열린 프로젝트가 없다.\n\n"
               "  SandboxIDE --project <폴더>     프로젝트 (또는 아무 폴더) 를 열고 시작\n\n"
               "이 IDE 는 게임 월드 · 서버를 띄우지 않는다 — 스크립트 · 데이터 파일을 고친다.\n"
               "[계획] 시작 화면의 최근 프로젝트 · 새 프로젝트 · 폴더 열기 대화 상자 (IDE-P3-07)\n";
    }
    return std::format("{}\n\n왼쪽 프로젝트 탐색기에서 파일을 누르면 연다.\n\n"
                       "  Ctrl+S 저장 · Ctrl+Shift+S 모두 저장 · Ctrl+W 닫기 · Ctrl+Tab 다음 문서\n"
                       "  Ctrl+F 찾기 · Ctrl+H 바꾸기 · Ctrl+Shift+[ ] 접기 · 펴기\n"
                       "  팩 스크립트: Ctrl+Space 완성 · F12 정의로 · Shift+F12 참조 · F2 이름 바꾸기 · Ctrl+. 빠른 수정\n",
                       project->sandboxProject() ? "Sandbox 프로젝트: " + project->name() : "폴더: " + project->name());
}

} // namespace

IdeWorkspace::~IdeWorkspace() = default;

Expected<std::unique_ptr<IdeWorkspace>> IdeWorkspace::create(const uihost::ITextMeasure& text) {
    std::unique_ptr<IdeWorkspace> ws(new IdeWorkspace());
    ws->m_ctx = std::make_unique<IdeContext>();
    IdeWorkspace* self = ws.get();
    ws->m_ctx->globalKey = [self](const gui::KeyEvent& k) { return self->globalKey(k); };
    auto explorer = std::make_unique<IdeListPanel>(*ws->m_ctx, "프로젝트 없음");
    auto editorPanel = std::make_unique<IdeEditorPanel>(*ws->m_ctx);
    auto output = std::make_unique<IdeListPanel>(*ws->m_ctx, "출력");
    auto problems = std::make_unique<IdeListPanel>(*ws->m_ctx, "문제 없음");
    auto references = std::make_unique<IdeListPanel>(*ws->m_ctx, "찾기 결과 없음 — 스크립트의 이름 위에서 Shift+F12");
    ws->m_explorer = explorer.get();
    ws->m_editor = editorPanel.get();
    ws->m_output = output.get();
    ws->m_problems = problems.get();
    ws->m_references = references.get();
    std::vector<editor::gui::DockPaneSpec> panes;
    panes.push_back({kEditor, "편집기", std::move(editorPanel)});
    panes.push_back({kExplorer, "프로젝트 탐색기", std::move(explorer)});
    panes.push_back({kOutput, "출력", std::move(output)});
    panes.push_back({kProblems, "문제", std::move(problems)});
    panes.push_back({kReferences, "찾기 결과", std::move(references)});
    auto dock = editor::gui::DockWorkspace::create(text, std::move(panes));
    if (!dock) {
        return std::unexpected(dock.error());
    }
    ws->m_dock = std::move(*dock);
    auto status = std::make_unique<IdeStatusBar>(*ws->m_ctx);
    ws->m_status = status.get();
    if (auto r = ws->m_dock->setFooter(std::move(status), IdeStatusBar::kHeight); !r) {
        return std::unexpected(r.error());
    }
    ws->layoutDefault();
    ws->m_explorer->setActivate([self](usize row) {
        if (row < self->m_explorerRels.size() && !self->m_explorerRels[row].empty()) {
            if (auto r = self->openFile(self->m_explorerRels[row]); !r) {
                self->log("열지 못했다: " + r.error().describe());
            }
        }
    });
    ws->m_problems->setActivate([self](usize row) {
        // 문제 줄 — 그 파일을 열고, 진단이면 그 자리로
        if (row < self->m_problemList.size() && self->m_project) {
            const Problem p = self->m_problemList[row];
            self->goTo(p.rel, p.offset.value_or(0));
        }
    });
    ws->m_references->setActivate([self](usize row) {
        if (row < self->m_locations.size() && self->m_project) {
            const Location at = self->m_locations[row]; // 복사 — goTo 가 문서를 바꾼다
            self->goTo(at.rel, at.offset);
        }
    });
    ws->m_editor->setOnTab([self](usize tab) { self->activate(tab); });
    ws->m_editor->setOnChanged([self] { self->m_activeEdited = self->m_active.has_value(); });
    // 스크립트 편집 도움 (ADR-0219) — 작업 공간은 프로젝트 파일에서 (ADR-0218), 다른 파일의 일은 작업 공간이 (열기 · 탭 · 문서)
    editor::gui::ScriptCodeAssist::Hooks hooks;
    hooks.workspace = [self](std::string_view text) { return self->scriptWorkspace(text); };
    hooks.navigate = [self](const editor::ScriptWorkspace& ws, usize file, usize offset) {
        const std::string own = self->m_active ? self->m_docs.rel(*self->m_active) : std::string();
        if (const auto rel = self->m_scripts.relOf(own, ws.files[file].path)) {
            self->goTo(*rel, offset);
        } else {
            self->log("F12 — 정의가 프로젝트 밖 팩에 있다: " + ws.files[file].path);
        }
    };
    hooks.references = [self](std::string symbol, std::vector<editor::gui::ScriptRefLine> refs) {
        if (const auto ws = self->scriptWorkspace(self->m_editor->editor().text())) {
            self->showReferences(std::move(symbol), *ws, std::move(refs));
        }
    };
    hooks.renameOthers = [self](const editor::ScriptWorkspace& ws, const std::map<usize, std::string>& edited) {
        return self->renameOthers(ws, edited);
    };
    hooks.message = [self](std::string line) { self->log(std::move(line)); };
    ws->m_editor->assist().attach(ws->m_editor->editor(), std::move(hooks));
    ws->loadActive();
    ws->refreshMenu();
    ws->log("SandboxIDE 시작 — 게임 월드 · 서버 없이 (프로젝트 · 파일 편집)");
    return ws;
}

void IdeWorkspace::layoutDefault() {
    gui::DockLayout& layout = m_dock->layout();
    (void)layout.dock(kExplorer, kEditor, gui::DockSide::left);
    (void)layout.dock(kOutput, kEditor, gui::DockSide::bottom);
    (void)layout.dock(kProblems, kOutput, gui::DockSide::tab_after);
    (void)layout.dock(kReferences, kProblems, gui::DockSide::tab_after);
    // 크기 — 탐색기 22 %, 편집기 : 아래 = 72 : 28. 분할 토큰은 개정에 묶여 바꿀 때마다 다시 배치한다 (Studio 프리셋과 같은 방법)
    constexpr gui::LayoutSize kNominal{1600, 900};
    for (usize i = 0;; ++i) {
        auto fr = layout.arrange(kNominal);
        if (!fr || i >= fr->dividers.size()) {
            break;
        }
        const gui::DockDividerBox& dv = fr->dividers[i];
        (void)layout.resize(dv.key, dv.axis == gui::DockAxis::horizontal ? 0.22 : 0.72);
    }
    (void)layout.select(kOutput);
    (void)layout.select(kEditor);
}

void IdeWorkspace::setTheme(editor::services::StudioTheme theme) {
    m_ctx->theme = theme;
    m_dock->setTheme(theme);
}

Expected<void> IdeWorkspace::openProject(const fs::path& dir) {
    if (anyDirty()) {
        return makeError(ErrorCode::InvalidArgument, "고친 문서가 있다 — 먼저 저장하거나 닫는다");
    }
    auto p = services::IdeProject::open(dir);
    if (!p) {
        return std::unexpected(p.error());
    }
    for (const IdeDocuments::DocId id : m_order) {
        (void)m_docs.close(id, true);
    }
    m_order.clear();
    m_active.reset();
    m_activeEdited = false;
    m_project = std::move(*p);
    m_scripts.rebuild(*m_project);
    m_locations.clear();
    m_references->setRows({});
    m_references->setHeader("찾기 결과 없음 — 스크립트의 이름 위에서 Shift+F12");
    for (const std::string& problem : m_scripts.problems()) {
        log("팩: " + problem);
    }
    clearProblems();
    refreshExplorer();
    loadActive();
    log(std::format("{} 열기: {} (파일 · 폴더 {})", m_project->sandboxProject() ? "Sandbox 프로젝트" : "폴더",
                    m_project->root().generic_string(), m_project->files().size()));
    return {};
}

void IdeWorkspace::refreshProject() {
    if (m_project) {
        m_project->refresh();
        m_scripts.rebuild(*m_project);
        refreshExplorer();
        log(std::format("프로젝트 새로 고침 — 파일 · 폴더 {}", m_project->files().size()));
    }
}

void IdeWorkspace::refreshExplorer() {
    std::vector<IdeRow> rows;
    m_explorerRels.clear();
    if (m_project) {
        for (const editor::services::ProjectFileEntry& e : m_project->files()) {
            IdeRow r;
            r.indent = e.depth;
            if (e.kind == editor::services::ProjectFileKind::Folder) {
                r.text = "▾ " + e.name;
                r.tone = IdeTone::Muted;
                m_explorerRels.emplace_back();
            } else {
                const IdeFileType t = services::ideFileType(e.name);
                r.text = e.name;
                r.detail = std::string(services::ideFileTypeName(t));
                r.tone = t == IdeFileType::Binary ? IdeTone::Muted : IdeTone::Text;
                m_explorerRels.push_back(e.rel);
            }
            rows.push_back(std::move(r));
        }
        m_explorer->setHeader(std::format("{} — {}", m_project->name(), m_project->sandboxProject() ? "Sandbox 프로젝트" : "폴더"));
    } else {
        m_explorer->setHeader("프로젝트 없음 — SandboxIDE --project <폴더>");
    }
    m_explorer->setRows(std::move(rows));
}

Expected<void> IdeWorkspace::openFile(std::string_view rel) {
    if (!m_project) {
        return makeError(ErrorCode::NotFound, "열린 프로젝트가 없다");
    }
    auto id = m_docs.open(*m_project, rel);
    if (!id) {
        return std::unexpected(id.error());
    }
    syncEditor();
    if (std::ranges::find(m_order, *id) == m_order.end()) {
        m_order.push_back(*id);
        log("열기: " + std::string(rel));
    }
    m_active = *id;
    loadActive();
    (void)m_dock->focusPane(kEditor); // 키 · 글자를 편집기 패널로 (탐색기를 눌러 열어도)
    m_editor->focusEditor();
    return {};
}

void IdeWorkspace::syncEditor() {
    if (m_active && m_activeEdited && m_docs.isOpen(*m_active)) {
        (void)m_docs.setText(*m_active, m_editor->editor().text());
    }
    m_activeEdited = false;
}

void IdeWorkspace::loadActive() {
    bool script = false;
    if (m_active && m_docs.isOpen(*m_active)) {
        const IdeFileType t = m_docs.type(*m_active);
        const std::string rel = m_docs.rel(*m_active);
        // 설치 패키지 (.sandbox/packages — sbx add 가 쓴다) 는 읽기만 — 정의로 이동해 열어도 고치지 않는다
        m_editor->load(m_docs.text(*m_active), services::ideSupport(t).syntax ? syntaxOf(t) : std::nullopt,
                       services::ideInstalledPath(rel));
        script = m_scripts.scriptOf(rel).has_value();
    } else {
        m_editor->load(welcome(project()), std::nullopt, true);
    }
    m_activeEdited = false;
    m_editor->assist().setEnabled(script);
    m_editor->assist().reset(); // 다른 글 — 진단 · 목록 · 설명을 지우고 곧 분석
    m_diagProblems.clear();
    refreshProblems();
    refreshTabs();
}

void IdeWorkspace::activate(usize tab) {
    if (tab >= m_order.size() || m_active == m_order[tab]) {
        return;
    }
    syncEditor();
    m_active = m_order[tab];
    loadActive();
}

bool IdeWorkspace::dirty(IdeDocuments::DocId id) const {
    return (m_active == id && m_activeEdited) || (m_docs.isOpen(id) && m_docs.dirty(id));
}

bool IdeWorkspace::anyDirty() const {
    return std::ranges::any_of(m_order, [this](IdeDocuments::DocId id) { return dirty(id); });
}

Expected<void> IdeWorkspace::saveActive(bool force) {
    if (!m_active) {
        return makeError(ErrorCode::NotFound, "열린 문서가 없다");
    }
    syncEditor();
    const std::string rel = m_docs.rel(*m_active);
    if (auto r = m_docs.save(*m_active, force); !r) {
        problem(rel, r.error().describe());
        log(std::format("저장 실패: {} — {}", rel, r.error().describe()));
        return r;
    }
    log("저장: " + rel);
    return {};
}

Expected<usize> IdeWorkspace::saveAll() {
    syncEditor();
    usize saved = 0;
    std::optional<Error> first;
    for (const IdeDocuments::DocId id : m_order) {
        if (!m_docs.dirty(id)) {
            continue;
        }
        const std::string rel = m_docs.rel(id);
        if (auto r = m_docs.save(id); !r) {
            problem(rel, r.error().describe());
            log(std::format("저장 실패: {} — {}", rel, r.error().describe()));
            if (!first) {
                first = r.error();
            }
        } else {
            ++saved;
            log("저장: " + rel);
        }
    }
    if (first) {
        return std::unexpected(*first);
    }
    return saved;
}

Expected<void> IdeWorkspace::closeActive(bool force) {
    if (!m_active) {
        return {};
    }
    syncEditor();
    const IdeDocuments::DocId id = *m_active;
    if (!force && m_docs.dirty(id)) {
        log("고친 문서는 닫지 않는다 — 저장 (Ctrl+S) 한 뒤 닫는다: " + m_docs.rel(id));
        return makeError(ErrorCode::InvalidArgument, "고친 문서");
    }
    const std::string rel = m_docs.rel(id);
    if (auto r = m_docs.close(id, force); !r) {
        return r;
    }
    const auto at = std::ranges::find(m_order, id);
    const usize index = static_cast<usize>(at - m_order.begin());
    m_order.erase(at);
    m_active = m_order.empty() ? std::nullopt : std::optional(m_order[std::min(index, m_order.size() - 1)]);
    loadActive();
    log("닫기: " + rel);
    return {};
}

void IdeWorkspace::log(std::string line) {
    m_outputRows.push_back({std::move(line), {}, 0, IdeTone::Text});
    if (m_outputRows.size() > kMaxOutputRows) {
        m_outputRows.erase(m_outputRows.begin(), m_outputRows.begin() + static_cast<std::ptrdiff_t>(m_outputRows.size() - kMaxOutputRows));
    }
    m_output->setRows(m_outputRows);
    m_output->reveal(m_outputRows.size() - 1);
}

void IdeWorkspace::problem(std::string where, std::string what) {
    IdeRow row{where + ": " + what, "저장", 0, IdeTone::Error};
    m_saveProblems.push_back({std::move(where), std::nullopt, std::move(row)});
    refreshProblems();
}

void IdeWorkspace::clearProblems() {
    m_saveProblems.clear();
    m_diagProblems.clear();
    refreshProblems();
}

void IdeWorkspace::refreshProblems() {
    m_problemList = m_diagProblems;
    m_problemList.insert(m_problemList.end(), m_saveProblems.begin(), m_saveProblems.end());
    std::vector<IdeRow> rows;
    usize errors = 0;
    usize warnings = 0;
    for (const Problem& p : m_problemList) {
        rows.push_back(p.row);
        (p.row.tone == IdeTone::Error ? errors : warnings) += 1;
    }
    m_problems->setRows(std::move(rows));
    m_problems->setHeader(m_problemList.empty() ? std::string("문제 없음") : std::format("오류 {} · 경고 {}", errors, warnings));
}

void IdeWorkspace::goTo(const std::string& rel, usize offset) {
    if (!m_active || m_docs.rel(*m_active) != rel) {
        if (auto r = openFile(rel); !r) {
            log("열지 못했다: " + r.error().describe());
            return;
        }
    }
    m_editor->assist().moveTo(offset); // 편집기 글의 바이트 → 캐럿 (줄 끝 CR 도)
    (void)m_dock->focusPane(kEditor);
    m_editor->focusEditor();
}

services::IdeUnsaved IdeWorkspace::unsavedOthers() const {
    services::IdeUnsaved unsaved;
    for (const IdeDocuments::DocId id : m_order) {
        if (id != m_active && m_docs.isOpen(id) && m_docs.dirty(id)) {
            unsaved[m_docs.rel(id)] = m_docs.text(id);
        }
    }
    return unsaved;
}

std::optional<editor::ScriptWorkspace> IdeWorkspace::scriptWorkspace(std::string_view text) const {
    if (!m_active || !m_project) {
        return std::nullopt;
    }
    return m_scripts.workspace(*m_project, m_docs.rel(*m_active), text, unsavedOthers());
}

void IdeWorkspace::showReferences(std::string symbol, const editor::ScriptWorkspace& ws, std::vector<editor::gui::ScriptRefLine> refs) {
    const std::string own = m_active ? m_docs.rel(*m_active) : std::string();
    m_locations.clear();
    std::vector<IdeRow> rows;
    for (const editor::gui::ScriptRefLine& r : refs) {
        const std::optional<std::string> rel = m_scripts.relOf(own, ws.files[r.file].path);
        if (!rel) {
            continue; // 프로젝트 밖 팩 — 열 수 없다
        }
        rows.push_back({std::format("{}:{}  {}", *rel, r.line, r.preview), {}, 0,
                        services::ideInstalledPath(*rel) ? IdeTone::Muted : IdeTone::Text});
        m_locations.push_back({*rel, r.offset});
    }
    m_references->setHeader(symbol.empty() ? std::string("참조 — 찾지 못했다 (이름 위에서 Shift+F12)")
                                           : std::format("참조 '{}' — {} 곳 (누르면 그 자리로)", symbol, m_locations.size()));
    m_references->setRows(std::move(rows));
    (void)m_dock->layout().select(kReferences); // 보이게 — 키보드는 편집기에 남긴다
}

bool IdeWorkspace::renameOthers(const editor::ScriptWorkspace& ws, const std::map<usize, std::string>& edited) {
    if (!m_project || !m_active) {
        return false;
    }
    const std::string own = m_docs.rel(*m_active);
    // 먼저 모두 열 수 있는지 — 하나라도 못 열면 아무것도 고치지 않는다
    std::vector<std::pair<IdeDocuments::DocId, const std::string*>> targets;
    for (const auto& [file, text] : edited) {
        const std::optional<std::string> rel = m_scripts.relOf(own, ws.files[file].path);
        if (!rel) {
            log("F2 — 프로젝트 밖 팩의 파일은 고칠 수 없다: " + ws.files[file].path);
            return false;
        }
        if (services::ideInstalledPath(*rel)) {
            log("F2 — 설치 패키지 (.sandbox/packages) 는 읽기만 한다 — 이름을 바꾸지 않았다: " + *rel);
            return false;
        }
        auto id = m_docs.open(*m_project, *rel);
        if (!id) {
            log(std::format("F2 — 열지 못했다: {} — {}", *rel, id.error().describe()));
            return false;
        }
        targets.emplace_back(*id, &text);
    }
    for (const auto& [id, text] : targets) {
        if (auto r = m_docs.setText(id, *text); !r) {
            log(std::format("F2 — {}: {}", m_docs.rel(id), r.error().describe()));
        }
        if (std::ranges::find(m_order, id) == m_order.end()) {
            m_order.push_back(id); // 고친 채 탭에 (● — 저장은 사용자가)
        }
    }
    return true;
}

void IdeWorkspace::assistAction(editor::gui::ScriptCodeAssist::Action a) {
    if (!m_active) {
        return;
    }
    if (!m_editor->assist().enabled()) {
        log("팩 스크립트 (pack.json 이 있는 폴더의 scripts/*.ts) 에서만 된다");
        return;
    }
    (void)m_dock->focusPane(kEditor);
    m_editor->focusEditor();
    m_editor->assist().request(a);
}

void IdeWorkspace::showDiagnostics() {
    const std::string rel = m_active ? m_docs.rel(*m_active) : std::string();
    m_diagProblems.clear();
    for (const editor::ScriptMark& m : m_editor->assist().marks()) {
        const std::string first = m.text.substr(0, m.text.find('\n')); // "3:5: 오류 S406 — …" (고치는 법 줄은 뺀다)
        m_diagProblems.push_back({rel, m.begin, IdeRow{rel + ":" + first, m.code, 0, m.error ? IdeTone::Error : IdeTone::Warning}});
    }
    refreshProblems();
}

bool IdeWorkspace::globalKey(const gui::KeyEvent& k) {
    if (k.action != gui::KeyAction::down) {
        return false;
    }
    const gui::KeyModifiers m = k.chord.modifiers;
    if (command(m) && k.chord.key == kKeyS) {
        run(Command::Save);
    } else if (commandShift(m) && k.chord.key == kKeyS) {
        run(Command::SaveAll);
    } else if (command(m) && k.chord.key == kKeyW) {
        run(Command::Close);
    } else if (command(m) && k.chord.key == kKeyQ) {
        run(Command::Quit);
    } else if ((command(m) || commandShift(m)) && k.chord.key == kKeyTab) {
        if (!m_order.empty() && m_active) {
            const auto at = static_cast<usize>(std::ranges::find(m_order, *m_active) - m_order.begin());
            const usize n = m_order.size();
            activate(command(m) ? (at + 1) % n : (at + n - 1) % n);
        }
    } else {
        return false;
    }
    return true;
}

void IdeWorkspace::run(Command c) {
    switch (c) {
    case Command::Save:
        (void)saveActive();
        break;
    case Command::SaveAll:
        if (const auto n = saveAll(); n && *n == 0) {
            log("저장할 문서가 없다");
        }
        break;
    case Command::Close:
        (void)closeActive();
        break;
    case Command::Refresh:
        refreshProject();
        break;
    case Command::Quit:
        m_quit = true;
        break;
    case Command::Find:
    case Command::Replace:
        if (m_active) {
            (void)m_dock->focusPane(kEditor);
            m_editor->editor().openFind(c == Command::Replace);
            m_editor->focusEditor();
        }
        break;
    case Command::ShowExplorer:
        (void)m_dock->focusPane(kExplorer);
        break;
    case Command::ShowEditor:
        (void)m_dock->focusPane(kEditor);
        break;
    case Command::ShowOutput:
        (void)m_dock->focusPane(kOutput);
        break;
    case Command::ShowProblems:
        (void)m_dock->focusPane(kProblems);
        break;
    case Command::ShowReferences:
        (void)m_dock->focusPane(kReferences);
        break;
    case Command::Complete:
        assistAction(editor::gui::ScriptCodeAssist::Action::Complete);
        break;
    case Command::Definition:
        assistAction(editor::gui::ScriptCodeAssist::Action::Definition);
        break;
    case Command::References:
        assistAction(editor::gui::ScriptCodeAssist::Action::References);
        break;
    case Command::Rename:
        assistAction(editor::gui::ScriptCodeAssist::Action::Rename);
        break;
    case Command::QuickFix:
        assistAction(editor::gui::ScriptCodeAssist::Action::QuickFix);
        break;
    case Command::ThemeDark:
        setTheme(editor::services::StudioTheme::Dark);
        break;
    case Command::ThemeLight:
        setTheme(editor::services::StudioTheme::Light);
        break;
    case Command::ThemeHighContrast:
        setTheme(editor::services::StudioTheme::HighContrast);
        break;
    case Command::About:
        log("SandboxIDE — 스크립트 · 코드 개발 환경 (ADR-0217). 렌더: 과도기 경로 (GraphicsUI → ImGui 그리기 — GUI-UP-01 뒤 직접 렌더)");
        break;
    }
}

void IdeWorkspace::refreshMenu() {
    using gui::MenuItem;
    using gui::MenuItemKind;
    const auto item = [](Command c, std::string label, bool enabled = true) {
        MenuItem i;
        i.command_id = static_cast<u32>(c);
        i.label = std::move(label);
        i.enabled = enabled;
        return i;
    };
    const auto note = [](std::string label) { // [계획] 항목 — 꺼짐 (있는 척하지 않는다)
        MenuItem i;
        i.label = std::move(label);
        i.enabled = false;
        return i;
    };
    const auto sep = [] {
        MenuItem s;
        s.kind = MenuItemKind::separator;
        return s;
    };
    const bool doc = m_active.has_value();
    const bool proj = m_project.has_value();
    const bool script = doc && m_editor->assist().enabled();
    const bool writable = script && !m_editor->editor().readOnly();
    std::vector<gui::MenuBarItem> menus;
    const auto menu = [&](std::string label, std::vector<MenuItem> items) {
        gui::MenuBarItem m;
        m.menu_id = static_cast<u32>(menus.size() + 1);
        m.label = std::move(label);
        m.enabled = true;
        m.items = std::move(items);
        menus.push_back(std::move(m));
    };
    menu("파일", {note("폴더 열기… (IDE-P3-07 [계획])"), item(Command::Refresh, "프로젝트 새로 고침", proj), sep(),
                  item(Command::Save, "저장    Ctrl+S", doc), item(Command::SaveAll, "모두 저장    Ctrl+Shift+S", doc),
                  item(Command::Close, "닫기    Ctrl+W", doc), sep(), item(Command::Quit, "끝내기    Ctrl+Q")});
    menu("편집", {item(Command::Find, "찾기    Ctrl+F", doc), item(Command::Replace, "바꾸기    Ctrl+H", doc), sep(),
                  item(Command::Complete, "완성    Ctrl+Space", writable), item(Command::QuickFix, "빠른 수정    Ctrl+.", writable),
                  item(Command::Rename, "이름 바꾸기    F2", writable)});
    menu("이동", {item(Command::Definition, "정의로 이동    F12", script), item(Command::References, "참조 찾기    Shift+F12", script)});
    menu("보기", {item(Command::ShowExplorer, "프로젝트 탐색기"), item(Command::ShowEditor, "편집기"), item(Command::ShowOutput, "출력"),
                  item(Command::ShowProblems, "문제"), item(Command::ShowReferences, "찾기 결과"), sep(), item(Command::ThemeDark, "테마: 어둡게"),
                  item(Command::ThemeLight, "테마: 밝게"), item(Command::ThemeHighContrast, "테마: 고대비")});
    menu("빌드", {note("프로젝트 검사 (IDE-P8 [계획])"), note("빌드 (IDE-P8 [계획])"), note("실행 (IDE-P8 [계획])")});
    menu("도움말", {item(Command::About, "정보")});
    if (menus != m_menus) {
        m_menus = menus;
        (void)m_dock->setMenuBar(std::move(menus));
    }
}

void IdeWorkspace::refreshTabs() {
    std::vector<IdeEditorPanel::Tab> tabs;
    std::optional<usize> active;
    for (usize i = 0; i < m_order.size(); ++i) {
        tabs.push_back({fileName(m_docs.rel(m_order[i])), dirty(m_order[i])});
        if (m_active == m_order[i]) {
            active = i;
        }
    }
    if (tabs.empty()) {
        tabs.push_back({"시작", false});
        active = 0;
    }
    m_editor->setTabs(std::move(tabs), active);
}

void IdeWorkspace::refreshStatus() {
    std::string left = m_project ? m_project->name() : std::string("프로젝트 없음");
    std::string right;
    if (m_active && m_editor->assist().enabled()) {
        usize errors = 0;
        usize warnings = 0;
        for (const editor::ScriptMark& m : m_editor->assist().marks()) {
            (m.error ? errors : warnings) += 1;
        }
        left += m_editor->assist().marksStale() ? "  ·  검사 중" : std::format("  ·  오류 {} · 경고 {}", errors, warnings);
    }
    if (m_active && m_editor->editor().readOnly()) {
        left += "  ·  읽기 전용 (설치 패키지)";
    }
    if (m_active) {
        const editor::gui::CodePos caret = m_editor->editor().buffer().selection().caret;
        const std::string_view line = m_editor->editor().buffer().line(caret.line);
        const usize col = utf8::length(line.substr(0, std::min(caret.byte, line.size()))) + 1;
        right = std::format("UTF-8    줄 {}, 칸 {}    {}", caret.line + 1, col, services::ideFileTypeName(m_docs.type(*m_active)));
        left += dirty(*m_active) ? "  ·  고친 것 있음" : "  ·  준비";
    } else {
        left += "  ·  준비";
    }
    m_status->setText(std::move(left), std::move(right));
}

Expected<const editor::gui::WorkspaceDraw*> IdeWorkspace::frame(gui::LayoutSize logical) {
    if (const auto id = m_dock->takeMenuCommand(); id && *id >= 1 && *id <= static_cast<u32>(Command::About)) {
        run(static_cast<Command>(*id));
    }
    // 스크립트 편집 도움 — 완성 · hover · 색인의 답, 입력이 멈췄으면 분석 (새 진단이면 문제 패널)
    const bool focused = m_dock->focusedPane() == kEditor && m_editor->editorFocused();
    if (m_editor->assist().frame(m_now, focused)) {
        showDiagnostics();
    }
    refreshTabs();
    refreshStatus();
    refreshMenu();
    return m_dock->frame(logical);
}

std::string IdeWorkspace::title() const {
    std::string t = "SandboxIDE";
    if (m_project) {
        t += " — " + m_project->name();
    }
    if (m_active) {
        t += " — " + fileName(m_docs.rel(*m_active)) + (dirty(*m_active) ? " ●" : "");
    }
    return t;
}

} // namespace sbx::ide::gui
