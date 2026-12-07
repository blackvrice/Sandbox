#include "ide/gui/IdeWorkspace.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <random>
#include <set>
#include <variant>
#include <utility>

#include "editor/services/ProjectFiles.hpp"
#include "editor/services/ProjectHome.hpp"
#include "editor/services/TestService.hpp"
#include "foundation/io/FileIo.hpp"
#include "foundation/text/Utf8.hpp"
#include "script/tools/Formatter.hpp"

namespace sbx::ide::gui {

using services::IdeDocuments;
using services::IdeFileType;
using editor::services::DiskState;
namespace fs = std::filesystem;

namespace {

constexpr usize kMaxOutputRows = 2000;
constexpr gui::KeyCode kKeyS = 'S', kKeyW = 'W', kKeyQ = 'Q', kKeyTab = 9;
constexpr gui::KeyCode kComma = 0xBC; // uihost::toGuiKey (VK_OEM_COMMA)
constexpr gui::KeyCode kF1 = 0x70, kF2 = 0x71, kDelete = 0x2E, kF5 = 0x74, kF7 = 0x76, kF9 = 0x78;
constexpr gui::KeyCode kBacktick = 0xC0;      // VK_OEM_3 (uihost::toGuiKey — Key::Grave) — Ctrl+` 터미널
constexpr u32 kRecentCommand = 1000;     // 파일 › 최근 프로젝트 › n = 1000 + n (Command 표와 겹치지 않게)
constexpr u32 kRecentFileCommand = 1100; // 파일 › 최근 파일 › n = 1100 + n (ADR-0230)

std::string utf8Path(const fs::path& p) {
    const std::u8string s = p.generic_u8string();
    return std::string(s.begin(), s.end());
}

fs::path pathFrom(std::string_view s) {
    return fs::path(std::u8string(s.begin(), s.end()));
}

// rel 이 base 자신이거나 그 아래인가 ('/' 경계)
bool underRel(std::string_view rel, std::string_view base) {
    return rel == base || (rel.size() > base.size() && rel.starts_with(base) && rel[base.size()] == '/');
}

std::string parentRel(std::string_view rel) {
    const usize slash = rel.rfind('/');
    return slash == std::string_view::npos ? std::string() : std::string(rel.substr(0, slash));
}

bool command(gui::KeyModifiers m) noexcept { // Ctrl (macOS 는 Cmd 도)
    return m == gui::KeyModifiers::control || m == gui::KeyModifiers::meta;
}
bool commandShift(gui::KeyModifiers m) noexcept {
    return m == (gui::KeyModifiers::control | gui::KeyModifiers::shift) || m == (gui::KeyModifiers::meta | gui::KeyModifiers::shift);
}

std::optional<editor::SyntaxLanguage> syntaxOf(IdeFileType t) {
    switch (t) {
    case IdeFileType::GenesyraScript:
        return editor::SyntaxLanguage::GenesyraScript;
    case IdeFileType::Json:
        return editor::SyntaxLanguage::Json;
    default:
        return std::nullopt;
    }
}

// GraphicsUI 강조기가 칠하는 형식 (ADR-0236)
std::optional<graphics_ui::core::SyntaxLanguage> guiSyntaxOf(IdeFileType t) {
    switch (t) {
    case IdeFileType::Gxml:
        return graphics_ui::core::SyntaxLanguage::gxml;
    case IdeFileType::Gcss:
        return graphics_ui::core::SyntaxLanguage::gcss;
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
        return "Genesyra IDE\n\n"
               "열린 프로젝트가 없다. 왼쪽 시작 목록에서 고른다:\n\n"
               "  폴더 열기…       프로젝트 (sandbox.project.json) 또는 아무 폴더 — 경로를 적는다\n"
               "  새 프로젝트…     빈 Genesyra 프로젝트를 만들고 연다 (sbx new 와 같다)\n"
               "  최근 프로젝트    누르면 연다 (오른쪽 누르기 = 목록에서 빼기)\n\n"
               "  GenesyraIDE --project <폴더>     명령줄로 열기\n\n"
               "이 IDE 는 게임 월드 · 서버를 띄우지 않는다 — 스크립트 · 데이터 파일을 고친다.\n"
               "[계획] OS 폴더 고르기 대화 상자 (IDE-UP-02)\n";
    }
    return std::format("{}\n\n왼쪽 프로젝트 탐색기에서 파일을 누르면 연다.\n\n"
                       "  Ctrl+S 저장 · Ctrl+Shift+S 모두 저장 · Ctrl+W 닫기 · Ctrl+Tab 다음 문서\n"
                       "  Ctrl+F 찾기 · Ctrl+H 바꾸기 · Ctrl+Shift+[ ] 접기 · 펴기\n"
                       "  팩 스크립트: Ctrl+Space 완성 · F12 정의로 · Shift+F12 참조 · F2 이름 바꾸기 · Ctrl+. 빠른 수정\n",
                       project->sandboxProject() ? "Genesyra 프로젝트: " + project->name() : "폴더: " + project->name());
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
    auto debugger = std::make_unique<editor::gui::DebuggerPanel>(ws->m_ctx->theme); // Studio 와 같은 패널 (GenesyraGuiKit — ADR-0223)
    auto changes = std::make_unique<IdeListPanel>(*ws->m_ctx, "Git — 프로젝트를 열면 바뀐 파일"); // ADR-0237
    auto terminal = std::make_unique<IdeListPanel>(*ws->m_ctx, "터미널 — Enter · Ctrl+` 로 명령 (프로젝트 폴더에서)"); // ADR-0239
    ws->m_explorer = explorer.get();
    ws->m_editor = editorPanel.get();
    ws->m_output = output.get();
    ws->m_problems = problems.get();
    ws->m_references = references.get();
    ws->m_debugger = debugger.get();
    ws->m_changes = changes.get();
    ws->m_terminal = terminal.get();
    ws->m_debug = std::make_unique<editor::services::ScriptDebugService>();
    std::vector<editor::gui::DockPaneSpec> panes;
    panes.push_back({kEditor, "편집기", std::move(editorPanel)});
    panes.push_back({kExplorer, "프로젝트 탐색기", std::move(explorer)});
    panes.push_back({kOutput, "출력", std::move(output)});
    panes.push_back({kProblems, "문제", std::move(problems)});
    panes.push_back({kReferences, "찾기 결과", std::move(references)});
    panes.push_back({kDebugger, "디버거", std::move(debugger)});
    panes.push_back({kChanges, "변경", std::move(changes)});
    panes.push_back({kTerminal, "터미널", std::move(terminal)});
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
        if (!self->m_project) {
            self->startActivate(row); // 시작 화면
            return;
        }
        if (row < self->m_explorerEntries.size() && !self->m_explorerEntries[row].folder) {
            if (auto r = self->openFile(self->m_explorerEntries[row].rel); !r) {
                self->log("열지 못했다: " + r.error().describe());
            }
        }
    });
    ws->m_explorer->setContext([self](std::optional<usize> row) { self->openExplorerContext(row); });
    ws->m_changes->setContext([self](std::optional<usize> row) { self->openChangesContext(row); });
    ws->m_terminal->setKeys([self](const gui::KeyEvent& k) { // 터미널 패널 — Enter = 명령 칸
        if (k.action == gui::KeyAction::down && k.chord.key == gui::enter_key && k.chord.modifiers == gui::KeyModifiers::none) {
            self->promptTerminal();
            return true;
        }
        return false;
    });
    ws->m_changes->setActivate([self](usize row) { // 변경 패널 — 그 파일 (지운 파일은 열 것이 없다)
        if (row < self->m_git.entries.size() && self->m_git.entries[row].change != services::IdeGitChange::Deleted) {
            if (auto r = self->openFile(self->m_git.entries[row].path); !r) {
                self->log("열지 못했다: " + r.error().describe());
            }
        }
    });
    ws->m_explorer->setKeys([self](const gui::KeyEvent& k) { return self->explorerKey(k); });
    // 끌어다 놓기 (ADR-0224) — 파일 · 폴더를 폴더 줄 (파일 줄이면 그 폴더, 빈 곳이면 맨 위) 로 옮긴다. 지킴 항목은 끌 수 없다
    IdeListPanel::DragDrop dnd;
    dnd.label = [self](usize row) -> std::optional<std::string> {
        if (!self->m_project || row >= self->m_explorerEntries.size()) {
            return std::nullopt;
        }
        const std::string& rel = self->m_explorerEntries[row].rel;
        if (editor::services::checkProjectEdit(self->m_project->root(), rel, true)) {
            return std::nullopt;
        }
        return fileName(rel);
    };
    dnd.canDrop = [self](usize from, std::optional<usize> to) {
        if (!self->m_project || from >= self->m_explorerEntries.size()) {
            return false;
        }
        const ExplorerEntry& e = self->m_explorerEntries[from];
        const std::string dest = self->explorerDropFolder(to);
        return dest != parentRel(e.rel) && !underRel(dest, e.rel); // 같은 폴더 · 자기 안으로는 아니다
    };
    dnd.drop = [self](usize from, std::optional<usize> to) {
        if (from < self->m_explorerEntries.size()) {
            const std::string rel = self->m_explorerEntries[from].rel; // 복사 — 옮기면 목록이 바뀐다
            (void)self->moveEntry(rel, self->explorerDropFolder(to));
        }
    };
    ws->m_explorer->setDragDrop(std::move(dnd));
    ws->m_problems->setActivate([self](usize row) {
        // 문제 줄 — 그 파일을 열고, 진단이면 그 자리로
        if (row < self->m_problemList.size() && self->m_project) {
            const Problem p = self->m_problemList[row];
            if (p.rel.empty()) {
                return; // 자리가 없는 문제 (빌드 실패 등)
            }
            if (p.lineCol) {
                self->goToLine(p.rel, p.lineCol->first, p.lineCol->second);
            } else {
                self->goTo(p.rel, p.offset.value_or(0));
            }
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
    hooks.workspace = [self](std::string_view source) { return self->scriptWorkspace(source); };
    hooks.navigate = [self](const editor::ScriptWorkspace& sw, usize file, usize offset) {
        const std::string own = self->m_active ? self->m_docs.rel(*self->m_active) : std::string();
        if (const auto rel = self->m_scripts.relOf(own, sw.files[file].path)) {
            self->goTo(*rel, offset);
        } else {
            self->log("F12 — 정의가 프로젝트 밖 팩에 있다: " + sw.files[file].path);
        }
    };
    hooks.references = [self](std::string symbol, std::vector<editor::gui::ScriptRefLine> refs) {
        if (const auto sw = self->scriptWorkspace(self->m_editor->editor().text())) {
            self->showReferences(std::move(symbol), *sw, std::move(refs));
        }
    };
    hooks.renameOthers = [self](const editor::ScriptWorkspace& sw, const std::map<usize, std::string>& edited) {
        return self->renameOthers(sw, edited);
    };
    hooks.message = [self](std::string line) { self->log(std::move(line)); };
    // 디버거 — 줄 번호 칸 왼쪽 끝 = 중단점, [편집기에서 보기] = 그 스크립트 · 줄
    ws->m_editor->editor().setBreakpointToggle([self](usize line) { (void)self->toggleBreakpoint(line); });
    ws->m_debugger->setShowInEditor([self](const editor::services::DebugLocation& at) { self->showDebugLocation(at); });
    ws->attachDebugger();
    ws->m_editor->assist().attach(ws->m_editor->editor(), std::move(hooks));
    ws->refreshExplorer();
    ws->loadActive();
    ws->refreshMenu();
    ws->log("GenesyraIDE 시작 — 게임 월드 · 서버 없이 (프로젝트 · 파일 편집)");
    return ws;
}

void IdeWorkspace::layoutDefault() {
    gui::DockLayout& layout = m_dock->layout();
    (void)layout.dock(kExplorer, kEditor, gui::DockSide::left);
    (void)layout.dock(kOutput, kEditor, gui::DockSide::bottom);
    (void)layout.dock(kProblems, kOutput, gui::DockSide::tab_after);
    (void)layout.dock(kReferences, kProblems, gui::DockSide::tab_after);
    (void)layout.dock(kDebugger, kReferences, gui::DockSide::tab_after);
    (void)layout.dock(kChanges, kDebugger, gui::DockSide::tab_after);
    (void)layout.dock(kTerminal, kChanges, gui::DockSide::tab_after);
    (void)layout.select(kOutput);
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
    m_settings.setTheme(std::string(editor::services::studioThemeName(theme)));
}

// ---- 설정 · 시작 화면 (IDE-P3-07 · 08, ADR-0221) ----

void IdeWorkspace::useSettings(fs::path file, bool applyTheme) {
    m_settings = services::IdeSettings(std::move(file));
    m_settings.load();
    for (const std::string& w : m_settings.takeWarnings()) {
        log(w);
    }
    if (applyTheme) {
        if (const auto t = editor::services::studioThemeFromName(m_settings.theme())) {
            setTheme(*t);
        }
    }
    m_editor->setAutoClose(m_settings.autoClose());
    m_runConfig = {};
    if (!m_settings.runConfig().empty()) {
        if (auto c = services::parseIdeRunConfig(m_settings.runConfig())) {
            m_runConfig = *c;
        } else {
            log("저장한 실행 구성을 읽지 못했다 — 기본 (클라이언트 2): " + c.error().message);
        }
    }
    if (!m_settings.layout().empty()) {
        if (m_settings.layoutVersion() != kLayoutVersion) {
            log(std::format("저장한 배치는 다른 판 ({}) — 기본 배치로", m_settings.layoutVersion()));
        } else if (auto r = m_dock->restore(m_settings.layout()); !r) {
            log("저장한 배치를 읽지 못했다 — 기본 배치로: " + r.error().describe());
            layoutDefault();
        }
    }
    refreshExplorer();
}

Expected<void> IdeWorkspace::saveSettings() {
    rememberSession(false); // 지금 탭 · 문서 (ADR-0230)
    m_settings.setTheme(std::string(editor::services::studioThemeName(m_ctx->theme))); // 지금 테마 (기본값이어도 적는다)
    if (auto bytes = m_dock->save(); bytes) {
        m_settings.setLayout(std::move(*bytes), kLayoutVersion);
    }
    return m_settings.save();
}

fs::path IdeWorkspace::suggestFolder(std::string_view leaf) const {
    // 가장 최근 프로젝트의 부모 폴더 (없으면 지금 작업 폴더) — Studio 홈의 suggestProjectDir 과 같은 기준
    std::error_code ec;
    fs::path base = m_settings.recent().empty() ? fs::current_path(ec) : m_settings.recent().front().dir.parent_path();
    return leaf.empty() ? base : base / pathFrom(leaf);
}

void IdeWorkspace::startActivate(usize row) {
    if (row >= m_startRows.size()) {
        return;
    }
    const StartRow r = m_startRows[row];
    switch (r.action) {
    case StartAction::OpenFolder:
        startCommand(Command::OpenFolder);
        return;
    case StartAction::NewProject:
        startCommand(Command::NewProject);
        return;
    case StartAction::Recent:
        (void)openRecent(r.recent);
        return;
    case StartAction::None:
        return;
    }
}

void IdeWorkspace::startCommand(Command c) {
    const auto ask = [this](std::string label, std::string initial, std::function<void(std::string)> then) {
        (void)m_dock->focusPane(kExplorer);
        m_explorer->prompt(std::move(label), std::move(initial), [then = std::move(then)](std::optional<std::string> text) {
            if (text && !text->empty()) {
                then(*text);
            }
        });
    };
    if (c == Command::OpenFolder) {
        if (anyDirty()) {
            log("고친 문서가 있다 — 저장하거나 닫은 뒤 다른 폴더를 연다");
            return;
        }
        ask("열 폴더 (절대 경로 — OS 대화 상자는 [계획]) — Enter 열기 · Esc 그만", utf8Path(suggestFolder({})) + "/", [this](std::string path) {
            if (auto r = openProject(pathFrom(path)); !r) {
                log("열지 못했다: " + r.error().describe());
            }
        });
    } else if (c == Command::NewProject) {
        if (anyDirty()) {
            log("고친 문서가 있다 — 저장하거나 닫은 뒤 새 프로젝트를 만든다");
            return;
        }
        ask("새 프로젝트 폴더 (없거나 빈 폴더) — Enter 다음 · Esc 그만", utf8Path(suggestFolder("new-game")), [this, ask](std::string path) {
            const fs::path dir = pathFrom(path);
            const std::string id = editor::services::suggestGameId(utf8Path(dir.filename()));
            ask(std::format("게임 id (<작성자>.<게임>) — {} — Enter 만들기 · Esc 그만", path), id, [this, dir](std::string gameId) {
                if (auto r = newProject(dir, gameId); !r) {
                    log("새 프로젝트 실패: " + r.error().describe());
                }
            });
        });
    }
}

Expected<void> IdeWorkspace::openRecent(usize index) {
    if (index >= m_settings.recent().size()) {
        return makeError(ErrorCode::NotFound, "최근 목록에 없다");
    }
    const services::IdeRecent r = m_settings.recent()[index];
    std::error_code ec;
    if (!fs::is_directory(r.dir, ec)) {
        log(std::format("폴더가 없다: {} — 목록에서 빼려면 오른쪽 누르기 › 목록에서 빼기", utf8Path(r.dir)));
        return makeError(ErrorCode::NotFound, "폴더가 없다");
    }
    auto opened = openProject(r.dir);
    if (!opened) {
        log("열지 못했다: " + opened.error().describe());
    }
    return opened;
}

Expected<void> IdeWorkspace::newProject(const fs::path& dir, std::string_view gameId) {
    if (anyDirty()) {
        return makeError(ErrorCode::InvalidArgument, "고친 문서가 있다 — 먼저 저장하거나 닫는다");
    }
    if (auto r = services::createSandboxProject(dir, gameId); !r) {
        return r;
    }
    log(std::format("새 프로젝트: {} ({})", utf8Path(dir), gameId));
    return openProject(dir);
}

Expected<void> IdeWorkspace::closeProject() {
    if (!m_project) {
        return {};
    }
    if (anyDirty()) {
        log("고친 문서가 있다 — 저장하거나 닫은 뒤 프로젝트를 닫는다");
        return makeError(ErrorCode::InvalidArgument, "고친 문서가 있다");
    }
    rememberSession(true); // 다음에 열 때 이 탭들 (ADR-0230)
    for (const IdeDocuments::DocId id : m_order) {
        (void)m_docs.close(id, true);
    }
    m_order.clear();
    m_active.reset();
    m_activeEdited = false;
    if (m_autosave) {
        (void)m_autosave->saveDocuments(m_docs.service()); // 고친 것 없이 닫는다 — 깨끗이
        m_autosave->finishClean();
    }
    log("프로젝트 닫기: " + m_project->name());
    m_project.reset();
    m_git = {};
    refreshChanges();
    attachDebugger();
    m_scripts = {};
    m_locations.clear();
    m_references->setRows({});
    clearProblems();
    refreshExplorer();
    loadActive();
    return {};
}

Expected<void> IdeWorkspace::openProject(const fs::path& dir) {
    if (anyDirty()) {
        return makeError(ErrorCode::InvalidArgument, "고친 문서가 있다 — 먼저 저장하거나 닫는다");
    }
    auto p = services::IdeProject::open(dir);
    if (!p) {
        return std::unexpected(p.error());
    }
    rememberSession(false); // 앞 프로젝트의 탭 (아래 remember 뒤 저장)
    for (const IdeDocuments::DocId id : m_order) {
        (void)m_docs.close(id, true);
    }
    m_order.clear();
    m_active.reset();
    m_activeEdited = false;
    if (m_autosave && m_project) {
        (void)m_autosave->saveDocuments(m_docs.service()); // 앞 프로젝트는 고친 것 없이 닫았다 — 깨끗이
        m_autosave->finishClean();
    }
    m_project = std::move(*p);
    m_settings.remember(m_project->root(), m_project->name(), m_project->sandboxProject());
    if (auto saved = m_settings.save(); !saved) {
        log("최근 목록을 저장하지 못했다: " + saved.error().describe());
    }
    m_scripts.rebuild(*m_project);
    attachDebugger();
    m_locations.clear();
    m_references->setRows({});
    m_references->setHeader("찾기 결과 없음 — 스크립트의 이름 위에서 Shift+F12");
    for (const std::string& problem : m_scripts.problems()) {
        log("팩: " + problem);
    }
    clearProblems();
    refreshExplorer();
    restoreSession();
    loadActive();
    log(std::format("{} 열기: {} (파일 · 폴더 {})", m_project->sandboxProject() ? "Genesyra 프로젝트" : "폴더",
                    m_project->root().generic_string(), m_project->files().size()));
    if (m_autosave) {
        m_autosave->begin(m_project->root(), m_now); // 깨끗이 끝나지 않은 복구본이 있으면 제안
        m_recoverySig = 0;
        offerRecovery();
    }
    m_git = {};
    refreshChanges();
    refreshGit();
    return {};
}

void IdeWorkspace::refreshProject() {
    if (m_project) {
        m_project->refresh();
        m_scripts.rebuild(*m_project);
        refreshExplorer();
        refreshGit();
        log(std::format("프로젝트 새로 고침 — 파일 · 폴더 {}", m_project->files().size()));
    }
}

void IdeWorkspace::refreshExplorer() {
    std::vector<IdeRow> rows;
    m_explorerEntries.clear();
    if (m_project) {
        std::map<std::string_view, services::IdeGitChange> changed; // Git 표시 (ADR-0237)
        for (const services::IdeGitEntry& g : m_git.entries) {
            changed.emplace(g.path, g.change);
        }
        for (const editor::services::ProjectFileEntry& e : m_project->files()) {
            IdeRow r;
            r.indent = e.depth;
            if (e.kind == editor::services::ProjectFileKind::Folder) {
                r.text = "▾ " + e.name;
                r.tone = IdeTone::Muted;
                m_explorerEntries.push_back({e.rel, true});
            } else {
                const IdeFileType t = services::ideFileType(e.name);
                r.text = e.name;
                r.detail = std::string(services::ideFileTypeName(t));
                r.tone = t == IdeFileType::Binary ? IdeTone::Muted : IdeTone::Text;
                if (const auto g = changed.find(e.rel); g != changed.end()) {
                    r.detail = std::format("{} · {}", services::ideGitLetter(g->second), r.detail);
                    r.tone = g->second == services::IdeGitChange::Conflict ? IdeTone::Error : IdeTone::Accent;
                }
                m_explorerEntries.push_back({e.rel, false});
            }
            rows.push_back(std::move(r));
        }
        m_explorer->setHeader(std::format("{} — {}", m_project->name(), m_project->sandboxProject() ? "Genesyra 프로젝트" : "폴더"));
    } else {
        // 시작 화면 — 폴더 열기 · 새 프로젝트 · 최근 프로젝트
        m_startRows.clear();
        const auto add = [&](IdeRow row, StartRow action) {
            rows.push_back(std::move(row));
            m_startRows.push_back(action);
        };
        add({"폴더 열기…", "Ctrl+O", 0, IdeTone::Accent}, {StartAction::OpenFolder, 0});
        add({"새 프로젝트…", {}, 0, IdeTone::Accent}, {StartAction::NewProject, 0});
        add({m_settings.recent().empty() ? std::string("최근 프로젝트 없음") : std::string("최근 프로젝트"), {}, 0, IdeTone::Muted},
            {StartAction::None, 0});
        for (usize i = 0; i < m_settings.recent().size(); ++i) {
            const services::IdeRecent& r = m_settings.recent()[i];
            add({r.name + (r.missing ? "  (없음)" : ""), utf8Path(r.dir), 1, r.missing ? IdeTone::Muted : IdeTone::Text},
                {StartAction::Recent, i});
        }
        m_explorer->setHeader("시작 — 프로젝트를 고른다");
    }
    m_explorer->setRows(std::move(rows));
}

std::optional<usize> IdeWorkspace::explorerRowOf(std::string_view rel) const {
    for (usize i = 0; i < m_explorerEntries.size(); ++i) {
        if (m_explorerEntries[i].rel == rel) {
            return i;
        }
    }
    return std::nullopt;
}

// ---- 탐색기 파일 조작 (IDE-P4-05 · 06, ADR-0220) ----

void IdeWorkspace::afterFileChange(std::string_view selectRel) {
    if (!m_project) {
        return;
    }
    m_project->refresh();
    m_scripts.rebuild(*m_project); // pack.json 을 옮기거나 지웠을 수 있다
    refreshExplorer();
    refreshGit();
    m_explorer->select(explorerRowOf(selectRel));
}

Expected<std::vector<std::pair<std::string, bool>>> IdeWorkspace::closeDocsUnder(std::string_view rel, std::string_view why) {
    syncEditor();
    std::vector<IdeDocuments::DocId> hit;
    for (const IdeDocuments::DocId id : m_order) {
        if (underRel(m_docs.rel(id), rel)) {
            if (m_docs.dirty(id)) {
                return makeError(ErrorCode::InvalidArgument,
                                 std::format("고친 문서 '{}' 가 있다 — 저장 (Ctrl+S) 하거나 닫은 뒤 {}", m_docs.rel(id), why));
            }
            hit.push_back(id);
        }
    }
    std::vector<std::pair<std::string, bool>> closed;
    if (m_loaded && std::ranges::find(hit, *m_loaded) != hit.end()) {
        stashView();
    }
    for (const IdeDocuments::DocId id : hit) {
        if (const auto v = m_views.find(id); v != m_views.end()) {
            m_movedViews[m_docs.rel(id)] = std::move(v->second); // 다시 열면 그 상태 (ADR-0231)
            m_views.erase(v);
        }
        closed.emplace_back(m_docs.rel(id), m_active == id);
        (void)m_docs.close(id, true);
        std::erase(m_order, id);
        if (m_active == id) {
            m_active.reset();
        }
    }
    return closed;
}

void IdeWorkspace::reopenMoved(const std::vector<std::pair<std::string, bool>>& closed, std::string_view from, std::string_view to) {
    std::optional<IdeDocuments::DocId> active;
    for (const auto& [rel, wasActive] : closed) {
        const std::string moved = std::string(to) + rel.substr(from.size()); // from 아래 → to 아래
        if (auto id = m_project ? m_docs.open(*m_project, moved) : Expected<IdeDocuments::DocId>(makeError(ErrorCode::NotFound, ""));
            id) {
            m_order.push_back(*id);
            if (const auto v = m_movedViews.find(rel); v != m_movedViews.end()) {
                m_views[*id] = std::move(v->second);
            }
            if (wasActive) {
                active = *id;
            }
        } else {
            log(std::format("다시 열지 못했다: {} — {}", moved, id.error().describe()));
        }
    }
    if (active) {
        m_active = active;
    }
}

Expected<std::string> IdeWorkspace::createFile(std::string_view parent, std::string_view name) {
    if (!m_project) {
        return makeError(ErrorCode::NotFound, "열린 프로젝트가 없다");
    }
    auto rel = editor::services::createProjectFile(m_project->root(), parent, name);
    if (!rel) {
        log("새 파일 실패: " + rel.error().describe());
        return rel;
    }
    log("새 파일: " + *rel);
    afterFileChange(*rel);
    if (services::ideFileType(*rel) != IdeFileType::Binary) {
        if (auto r = openFile(*rel); !r) {
            log("열지 못했다: " + r.error().describe());
        }
    }
    return rel;
}

Expected<std::string> IdeWorkspace::createFolder(std::string_view parent, std::string_view name) {
    if (!m_project) {
        return makeError(ErrorCode::NotFound, "열린 프로젝트가 없다");
    }
    auto rel = editor::services::createProjectFolder(m_project->root(), parent, name);
    if (!rel) {
        log("새 폴더 실패: " + rel.error().describe());
        return rel;
    }
    log("새 폴더: " + *rel);
    afterFileChange(*rel);
    return rel;
}

Expected<std::string> IdeWorkspace::renameEntry(std::string_view rel, std::string_view newName) {
    return moveOrRename(rel, [&](const fs::path& root) { return editor::services::renameProjectEntry(root, rel, newName); },
                        "이름 바꾸기");
}

Expected<std::string> IdeWorkspace::moveEntry(std::string_view rel, std::string_view destFolderRel) {
    return moveOrRename(rel, [&](const fs::path& root) { return editor::services::moveProjectEntry(root, rel, destFolderRel); },
                        "옮기기");
}

Expected<std::string> IdeWorkspace::moveOrRename(std::string_view relView,
                                                 const std::function<Expected<std::string>(const fs::path&)>& op,
                                                 std::string_view what) {
    if (!m_project) {
        return makeError(ErrorCode::NotFound, "열린 프로젝트가 없다");
    }
    const std::string rel(relView);
    // 먼저 규칙 (지킴 · 경로) — 열린 문서를 닫기 전에 거절할 것은 거절한다
    if (const auto bad = editor::services::checkProjectEdit(m_project->root(), rel, true)) {
        log(std::format("{} 실패: {}", what, *bad));
        return makeError(ErrorCode::InvalidArgument, *bad);
    }
    auto closed = closeDocsUnder(rel, what);
    if (!closed) {
        log(std::format("{} 거절: {}", what, closed.error().describe()));
        return std::unexpected(closed.error());
    }
    auto to = op(m_project->root());
    if (!to) {
        log(std::format("{} 실패: {}", what, to.error().describe()));
        reopenMoved(*closed, rel, rel); // 그대로 다시 연다
    } else {
        log(std::format("{}: {} → {}", what, rel, *to));
        reopenMoved(*closed, rel, *to);
        m_settings.moveFile(m_project->root(), rel, *to); // 최근 파일 · 탭도 새 자리로 (ADR-0230)
    }
    afterFileChange(to ? *to : rel);
    loadActiveOrLast();
    rememberSession(true);
    return to;
}

void IdeWorkspace::loadActiveOrLast() {
    if (!m_active && !m_order.empty()) {
        m_active = m_order.back();
    }
    loadActive();
}

Expected<std::string> IdeWorkspace::duplicateEntry(std::string_view rel) {
    if (!m_project) {
        return makeError(ErrorCode::NotFound, "열린 프로젝트가 없다");
    }
    auto copy = editor::services::duplicateProjectEntry(m_project->root(), rel);
    if (!copy) {
        log("복제 실패: " + copy.error().describe());
        return copy;
    }
    log(std::format("복제: {} → {}", rel, *copy));
    afterFileChange(*copy);
    return copy;
}

Expected<void> IdeWorkspace::trashEntry(std::string_view relView) {
    if (!m_project) {
        return makeError(ErrorCode::NotFound, "열린 프로젝트가 없다");
    }
    const std::string rel(relView);
    if (const auto bad = editor::services::checkProjectEdit(m_project->root(), rel, true)) {
        log("휴지통 실패: " + *bad);
        return makeError(ErrorCode::InvalidArgument, *bad);
    }
    auto closed = closeDocsUnder(rel, "휴지통으로");
    if (!closed) {
        log("휴지통 거절: " + closed.error().describe());
        return std::unexpected(closed.error());
    }
    auto at = editor::services::trashProjectEntry(m_project->root(), rel);
    if (!at) {
        log("휴지통 실패: " + at.error().describe());
        reopenMoved(*closed, rel, rel);
        loadActiveOrLast();
        return std::unexpected(at.error());
    }
    std::error_code ec;
    const fs::path shown = fs::relative(*at, m_project->root(), ec);
    log(std::format("휴지통으로: {} → {} (되살리려면 그 자리에서 옮긴다)", rel, ec ? at->generic_string() : shown.generic_string()));
    afterFileChange(parentRel(rel));
    loadActiveOrLast();
    m_settings.forgetFile(m_project->root(), rel); // 휴지통 — 최근 파일 · 탭에서 뺀다 (ADR-0230)
    rememberSession(true);
    return {};
}

std::string IdeWorkspace::explorerDropFolder(std::optional<usize> to) const {
    if (!to || *to >= m_explorerEntries.size()) {
        return {};
    }
    const ExplorerEntry& e = m_explorerEntries[*to];
    return e.folder ? e.rel : parentRel(e.rel);
}

Expected<void> IdeWorkspace::setRunConfig(std::string_view text) {
    auto c = services::parseIdeRunConfig(text);
    if (!c) {
        log("실행 구성: " + c.error().message);
        return std::unexpected(c.error());
    }
    m_runConfig = *c;
    m_settings.setRunConfig(services::formatIdeRunConfig(m_runConfig));
    (void)m_settings.save();
    log("실행 구성: 테스트 세션 = 서버 + 클라이언트 " + services::formatIdeRunConfig(m_runConfig));
    return {};
}

std::string IdeWorkspace::targetFolder() const {
    if (!m_target) {
        return {};
    }
    return m_target->folder ? m_target->rel : parentRel(m_target->rel);
}

void IdeWorkspace::openExplorerContext(std::optional<usize> row) {
    if (!m_project) {
        // 시작 화면 — 최근 줄이면 열기 · 목록에서 빼기
        if (!row || *row >= m_startRows.size() || m_startRows[*row].action != StartAction::Recent) {
            return;
        }
        m_targetRecent = m_startRows[*row].recent;
        std::vector<gui::MenuItem> items(2);
        items[0].command_id = kRecentCommand + static_cast<u32>(*m_targetRecent);
        items[0].label = "열기";
        items[1].command_id = static_cast<u32>(Command::ForgetRecent);
        items[1].label = "목록에서 빼기";
        (void)m_dock->openContextMenu(std::move(items));
        return;
    }
    m_target = row && *row < m_explorerEntries.size() ? std::optional(m_explorerEntries[*row]) : std::nullopt;
    using gui::MenuItem;
    const auto item = [](Command c, std::string label, bool enabled = true) {
        MenuItem i;
        i.command_id = static_cast<u32>(c);
        i.label = std::move(label);
        i.enabled = enabled;
        return i;
    };
    const auto sep = [] {
        MenuItem s;
        s.kind = gui::MenuItemKind::separator;
        return s;
    };
    std::vector<MenuItem> items;
    if (m_target) {
        // 지킴 (sandbox.project.json · 맨 위 content · assets · worlds) 이면 이름 바꾸기 · 옮기기 · 휴지통은 꺼짐 — 이유는 누르면 알 수 없으니 미리 끈다
        const bool editable = !editor::services::checkProjectEdit(m_project->root(), m_target->rel, true).has_value();
        if (!m_target->folder) {
            items.push_back(item(Command::OpenEntry, "열기", services::ideFileType(m_target->rel) != IdeFileType::Binary));
            items.push_back(sep());
        }
        items.push_back(item(Command::NewFile, "새 파일…"));
        items.push_back(item(Command::NewFolder, "새 폴더…"));
        items.push_back(sep());
        items.push_back(item(Command::RenameEntry, "이름 바꾸기…    F2", editable));
        items.push_back(item(Command::MoveEntry, "옮기기…", editable));
        items.push_back(item(Command::DuplicateEntry, "복제"));
        items.push_back(sep());
        items.push_back(item(Command::TrashEntry, "휴지통으로    Delete", editable));
    } else {
        items.push_back(item(Command::NewFile, "새 파일…"));
        items.push_back(item(Command::NewFolder, "새 폴더…"));
        items.push_back(sep());
        items.push_back(item(Command::Refresh, "새로 고침"));
    }
    // 자리 — 포인터가 탐색기 안이면 그 자리 (오른쪽 누르기), 아니면 (Shift+F10) 그 줄 아래
    std::optional<gui::LayoutPoint> at;
    if (const auto pane = m_dock->paneContent(kExplorer)) {
        const gui::LayoutPoint p = m_dock->pointer();
        const bool inside = p.x >= pane->x && p.x < pane->x + pane->width && p.y >= pane->y && p.y < pane->y + pane->height;
        if (!inside) {
            at = gui::LayoutPoint{pane->x + 24.0, pane->y + 24.0};
            if (const auto rb = row ? m_explorer->rowBounds(*row) : std::nullopt) {
                at = gui::LayoutPoint{pane->x + rb->x + 24.0, pane->y + rb->y + rb->height};
            }
        }
    }
    (void)m_dock->openContextMenu(std::move(items), at);
}

bool IdeWorkspace::explorerKey(const gui::KeyEvent& k) {
    if (k.action != gui::KeyAction::down || k.chord.modifiers != gui::KeyModifiers::none || !m_project) {
        return false;
    }
    const std::optional<usize> sel = m_explorer->selected();
    if ((k.chord.key != kF2 && k.chord.key != kDelete) || !sel || *sel >= m_explorerEntries.size()) {
        return false;
    }
    m_target = m_explorerEntries[*sel];
    explorerCommand(k.chord.key == kF2 ? Command::RenameEntry : Command::TrashEntry);
    return true;
}

void IdeWorkspace::explorerCommand(Command c) {
    if (!m_project) {
        return;
    }
    const auto ask = [this](std::string label, std::string initial, std::function<void(std::string)> then) {
        (void)m_dock->focusPane(kExplorer); // 키 · 글자를 탐색기 칸으로
        m_explorer->prompt(std::move(label), std::move(initial), [then = std::move(then)](std::optional<std::string> text) {
            if (text && !text->empty()) {
                then(*text);
            }
        });
    };
    const std::string folder = targetFolder();
    const std::string where = folder.empty() ? std::string("맨 위") : folder + "/";
    switch (c) {
    case Command::OpenEntry:
        if (m_target && !m_target->folder) {
            if (auto r = openFile(m_target->rel); !r) {
                log("열지 못했다: " + r.error().describe());
            }
        }
        return;
    case Command::NewFile:
        ask(std::format("새 파일 이름 ({}) — Enter 만들기 · Esc 그만", where), {},
            [this, folder](std::string name) { (void)createFile(folder, name); });
        return;
    case Command::NewFolder:
        ask(std::format("새 폴더 이름 ({}) — Enter 만들기 · Esc 그만", where), {},
            [this, folder](std::string name) { (void)createFolder(folder, name); });
        return;
    case Command::RenameEntry:
        if (m_target) {
            const std::string rel = m_target->rel;
            ask(std::format("새 이름 ({}) — Enter 바꾸기 · Esc 그만", rel), fileName(rel),
                [this, rel](std::string name) { (void)renameEntry(rel, name); });
        }
        return;
    case Command::MoveEntry:
        if (m_target) {
            const std::string rel = m_target->rel;
            ask(std::format("옮길 폴더 ({} — 프로젝트 기준, 빈 칸 = 맨 위) — Enter 옮기기 · Esc 그만", rel), parentRel(rel),
                [this, rel](std::string dest) { (void)moveEntry(rel, dest == "/" ? std::string() : dest); });
        }
        return;
    case Command::DuplicateEntry:
        if (m_target) {
            (void)duplicateEntry(m_target->rel);
        }
        return;
    case Command::TrashEntry:
        if (m_target) {
            (void)trashEntry(m_target->rel);
        }
        return;
    default:
        return;
    }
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
    m_settings.rememberFile(m_project->root(), m_docs.rel(*id)); // 최근 파일 맨 앞 (ADR-0230)
    rememberSession(true);
    return {};
}

void IdeWorkspace::rememberSession(bool save) {
    if (!m_project) {
        return;
    }
    std::vector<std::string> open;
    for (const IdeDocuments::DocId id : m_order) {
        if (m_docs.isOpen(id)) {
            open.push_back(m_docs.rel(id));
        }
    }
    const std::string active = m_active && m_docs.isOpen(*m_active) ? m_docs.rel(*m_active) : std::string();
    m_settings.setOpenFiles(m_project->root(), std::move(open), active);
    if (save) {
        (void)m_settings.save(); // 못 쓰면 다음 저장에 (최근 목록 · 끝낼 때의 saveSettings 가 알린다)
    }
}

void IdeWorkspace::restoreSession() {
    if (!m_project || !m_settings.reopenFiles()) {
        return;
    }
    const services::IdeRecent* r = m_settings.project(m_project->root());
    if (!r || r->open.empty()) {
        return;
    }
    const std::vector<std::string> open = r->open; // 아래 forgetFile 이 목록을 바꾼다
    const std::string active = r->active;
    usize reopened = 0;
    for (const std::string& rel : open) {
        auto id = m_docs.open(*m_project, rel);
        if (!id) {
            log(std::format("열려 있던 파일을 다시 열지 못했다 — 목록에서 뺀다: {} ({})", rel, id.error().describe()));
            m_settings.forgetFile(m_project->root(), rel);
            continue;
        }
        if (std::ranges::find(m_order, *id) == m_order.end()) {
            m_order.push_back(*id);
        }
        if (rel == active) {
            m_active = *id;
        }
        ++reopened;
    }
    if (!m_active && !m_order.empty()) {
        m_active = m_order.back();
    }
    if (reopened > 0) {
        log(std::format("열려 있던 파일 {} 개를 다시 열었다", reopened));
    }
}

Expected<void> IdeWorkspace::openRecentFile(usize index) {
    if (!m_project) {
        return makeError(ErrorCode::NotFound, "열린 프로젝트가 없다");
    }
    const services::IdeRecent* r = m_settings.project(m_project->root());
    if (!r || index >= r->files.size()) {
        return makeError(ErrorCode::NotFound, "최근 파일 목록에 없다");
    }
    const std::string rel = r->files[index];
    auto opened = openFile(rel);
    if (!opened) {
        // 없어진 파일만 목록에서 뺀다 (이진 · 큰 파일로 바뀐 것은 이유만 알린다)
        std::error_code ec;
        const auto path = m_project->resolve(rel);
        if (!path || !fs::is_regular_file(*path, ec)) {
            m_settings.forgetFile(m_project->root(), rel);
            (void)m_settings.save();
            log(std::format("최근 파일이 없다 — 목록에서 뺐다: {}", rel));
        } else {
            log(std::format("최근 파일을 열지 못했다: {} ({})", rel, opened.error().describe()));
        }
    }
    return opened;
}

void IdeWorkspace::openGoToFile(std::string query) {
    if (!m_project) {
        log("파일로 가기 — 열린 프로젝트가 없다");
        return;
    }
    (void)m_dock->openModal(nullptr, {}); // 열린 팔레트 · 설정 화면은 닫는다 (빌린 명령 표를 다시 만든다)
    m_palette = nullptr;
    m_settingsForm = nullptr;
    m_paletteCommands = {};
    // 차례 = 열린 파일 (탭 차례) → 최근 파일 → 나머지 프로젝트 파일 (트리 차례). 같은 파일은 한 번. 찾기는 경로 (제목) 로만
    std::set<std::string> files;
    for (const editor::services::ProjectFileEntry& e : m_project->files()) {
        if (e.kind != editor::services::ProjectFileKind::Folder && services::ideFileType(e.name) != IdeFileType::Binary) {
            files.insert(e.rel);
        }
    }
    std::set<std::string> seen;
    const auto add = [&](const std::string& rel, std::string_view hint) {
        if (!seen.insert(rel).second) {
            return;
        }
        editor::services::CommandSpec spec;
        spec.id = std::format("ide.file-{}", seen.size()); // 고르기만 — 사람이 치는 id 가 아니다 (searchIds 끔)
        spec.title = rel;
        spec.keyHint = std::string(hint);
        spec.run = [this, rel] { m_paletteFile = rel; };
        (void)m_paletteCommands.add(std::move(spec));
    };
    for (const IdeDocuments::DocId id : m_order) {
        if (m_docs.isOpen(id)) {
            add(m_docs.rel(id), "열림");
        }
    }
    if (const services::IdeRecent* r = m_settings.project(m_project->root())) {
        for (const std::string& rel : r->files) {
            if (files.contains(rel)) {
                add(rel, "최근");
            }
        }
    }
    for (const std::string& rel : files) {
        add(rel, "");
    }
    editor::gui::CommandPalette::Options options;
    options.placeholder = "파일로 가기 — 이름 · 경로 (예: main · scripts/)";
    options.noun = "파일";
    options.verb = "열기";
    options.searchIds = false;
    auto palette = std::make_unique<editor::gui::CommandPalette>(
        m_ctx->theme, m_paletteCommands, [this](const std::string& id) { (void)m_paletteCommands.run(id); },
        [this] {
            m_dock->closeModal();
            m_palette = nullptr;
        },
        std::move(options));
    editor::gui::CommandPalette* raw = palette.get();
    if (!query.empty()) {
        raw->setQuery(std::move(query));
    }
    if (auto r = m_dock->openModal(std::move(palette), editor::gui::CommandPalette::kSize); !r) {
        log("파일로 가기를 열지 못했다: " + r.error().describe());
        return;
    }
    m_palette = raw;
}

void IdeWorkspace::syncEditor() {
    if (m_active && m_activeEdited && m_docs.isOpen(*m_active)) {
        (void)m_docs.setText(*m_active, m_editor->editor().text());
    }
    m_activeEdited = false;
}

void IdeWorkspace::stashView() {
    if (m_loaded && m_docs.isOpen(*m_loaded)) {
        m_views[*m_loaded] = m_editor->editor().takeView();
    }
    m_loaded.reset();
}

void IdeWorkspace::loadActive() {
    // 앞 문서의 편집 상태 (되돌리기 · 캐럿 · 스크롤 · 접기) 를 두고, 닫힌 문서의 것은 버린다 (ADR-0231)
    stashView();
    std::erase_if(m_views, [&](const auto& v) { return std::ranges::find(m_order, v.first) == m_order.end(); });
    m_movedViews.clear();
    bool script = false;
    if (m_active && m_docs.isOpen(*m_active)) {
        const IdeFileType t = m_docs.type(*m_active);
        const std::string rel = m_docs.rel(*m_active);
        const std::optional<editor::SyntaxLanguage> syntax = services::ideSupport(t).syntax ? syntaxOf(t) : std::nullopt;
        const std::optional<graphics_ui::core::SyntaxLanguage> gui = services::ideSupport(t).syntax ? guiSyntaxOf(t) : std::nullopt;
        // 설치 패키지 (.sandbox/packages — sbx add 가 쓴다) 는 읽기만 — 정의로 이동해 열어도 고치지 않는다
        const bool readOnly = services::ideInstalledPath(rel);
        if (const auto v = m_views.find(*m_active); v != m_views.end()) {
            m_editor->restore(std::move(v->second), m_docs.text(*m_active), syntax, readOnly, gui);
            m_views.erase(v);
        } else {
            m_editor->load(m_docs.text(*m_active), syntax, readOnly, gui);
        }
        m_loaded = m_active;
        script = m_scripts.scriptOf(rel).has_value();
    } else {
        m_editor->load(welcome(project()), std::nullopt, true);
    }
    m_activeEdited = false;
    m_editor->assist().setEnabled(script);
    m_editor->assist().reset(); // 다른 글 — 진단 · 목록 · 설명을 지우고 곧 분석
    if (m_debug) {
        syncDebugMarks(); // 이 문서의 중단점 · 멈춘 줄 (다른 문서의 것을 남기지 않는다)
    }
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
        noteSaveRefusal(*m_active);
        return r;
    }
    m_disk.erase(*m_active);
    log("저장: " + rel);
    refreshGit();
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
                noteSaveRefusal(id); // 고르기는 처음 것만 (나머지는 탭 표시 · 출력)
            } else if (const DiskState s = m_docs.pollDisk(id, true); s != DiskState::Same) {
                m_disk[id] = s;
            }
        } else {
            m_disk.erase(id);
            ++saved;
            log("저장: " + rel);
        }
    }
    if (saved > 0) {
        refreshGit();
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
    rememberSession(true);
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
    m_saveProblems.push_back({std::move(where), std::nullopt, std::move(row), std::nullopt});
    refreshProblems();
}

void IdeWorkspace::clearProblems() {
    m_saveProblems.clear();
    m_diagProblems.clear();
    refreshProblems();
}

void IdeWorkspace::refreshProblems() {
    m_problemList = m_diagProblems; // 차례: 지금 문서의 진단 → 검사 · 빌드 → 저장 실패
    m_problemList.insert(m_problemList.end(), m_buildProblems.begin(), m_buildProblems.end());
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

void IdeWorkspace::goToLine(const std::string& rel, u32 line, u32 column) {
    if (!m_active || m_docs.rel(*m_active) != rel) {
        if (auto r = openFile(rel); !r) {
            log("열지 못했다: " + r.error().describe());
            return;
        }
    }
    auto& buf = m_editor->editor().buffer();
    // 검사기의 칸은 글자 차례 (1 부터) — 그 줄의 UTF-8 바이트로
    const usize l = line > 0 ? line - 1 : 0;
    const std::string_view text = buf.line(std::min(l, buf.lineCount() - 1));
    usize byte = 0;
    for (u32 c = 1; c < column && byte < text.size(); ++c) {
        (void)utf8::decodeNext(text, byte); // 한 글자 앞으로
    }
    buf.moveTo(buf.clamp({l, byte}), false);
    m_editor->editor().revealCaret();
    (void)m_dock->focusPane(kEditor);
    m_editor->focusEditor();
}

// ---- 검사 · 빌드 · 실행 (IDE-P8, ADR-0222) ----

void IdeWorkspace::setBuild(fs::path engineAssets) {
    m_engineAssets = std::move(engineAssets);
    m_build.reset();
}

void IdeWorkspace::setRunner(editor::services::IProcessLauncher* launcher, services::IdeRunPaths paths) {
    m_runner.reset(); // 남은 것을 끝낸다 (옛 런처로)
    m_launcher = launcher;
    m_runPaths = std::move(paths);
    m_term.reset();
    if (m_launcher != nullptr) {
        m_runner = std::make_unique<services::IdeRunner>(*m_launcher);
        m_term = std::make_unique<services::IdeRunner>(*m_launcher); // 터미널 — 게임 실행과 따로 (ADR-0239)
    }
}

bool IdeWorkspace::canBuild() const {
    return m_project && m_project->sandboxProject();
}

void IdeWorkspace::warnUnsaved(std::string_view what) {
    if (anyDirty()) {
        log(std::format("{} — 저장하지 않은 문서는 들어가지 않는다 (디스크의 프로젝트로 — 모두 저장 Ctrl+Shift+S)", what));
    }
}

std::optional<editor::services::BuildReport> IdeWorkspace::checkProject() {
    if (!canBuild()) {
        log("검사 — Genesyra 프로젝트 (sandbox.project.json) 를 연 때만");
        return std::nullopt;
    }
    if (building()) {
        log("검사 — 빌드가 돌고 있다");
        return std::nullopt;
    }
    if (!m_build) {
        m_build = std::make_unique<services::IdeBuild>(m_engineAssets);
    }
    syncEditor();
    warnUnsaved("검사");
    log("검사: " + m_project->name() + " …");
    editor::services::BuildReport r = m_build->check(m_project->root());
    showBuildReport(r);
    return r;
}

bool IdeWorkspace::buildProject() {
    if (!canBuild()) {
        log("빌드 — Genesyra 프로젝트 (sandbox.project.json) 를 연 때만");
        return false;
    }
    if (!m_build) {
        m_build = std::make_unique<services::IdeBuild>(m_engineAssets);
    }
    syncEditor();
    warnUnsaved("빌드");
    editor::services::BuildRequest req;
    req.project = m_project->root();
    if (!m_build->start(std::move(req))) {
        log("빌드 — 이미 돌고 있다");
        return false;
    }
    log("빌드 시작: " + m_project->name() + " (검사 → 패키지 — sbx build 와 같다)");
    return true;
}

void IdeWorkspace::showBuildReport(const editor::services::BuildReport& r) {
    m_lastBuild = r;
    m_buildProblems.clear();
    const auto parseLineCol = [](std::string_view p) -> std::optional<std::pair<u32, u32>> {
        const usize colon = p.find(':');
        if (colon == std::string_view::npos || colon == 0 || colon + 1 >= p.size()) {
            return std::nullopt;
        }
        u32 line = 0;
        u32 col = 0;
        for (const char c : p.substr(0, colon)) {
            if (c < '0' || c > '9') {
                return std::nullopt;
            }
            line = line * 10 + static_cast<u32>(c - '0');
        }
        for (const char c : p.substr(colon + 1)) {
            if (c < '0' || c > '9') {
                return std::nullopt;
            }
            col = col * 10 + static_cast<u32>(c - '0');
        }
        return std::pair{line, col};
    };
    usize issueErrors = 0;
    usize issueWarnings = 0;
    for (const editor::services::BuildIssue& i : r.issues) {
        (i.error ? issueErrors : issueWarnings) += 1;
        // 프로젝트 안의 파일이면 누르면 그 파일 (스크립트 "줄:칸" 이면 그 자리) — JSON pointer 는 파일 처음
        std::string rel;
        if (m_project && !i.file.empty()) {
            std::error_code ec;
            if (auto at = m_project->resolve(i.file); at && fs::is_regular_file(*at, ec)) {
                rel = i.file;
            }
        }
        IdeRow row{std::format("{}:{}: {} {} — {}", i.file, i.pointer.empty() ? "/" : i.pointer, i.error ? "오류" : "경고", i.rule, i.message),
                   "검사", 0, i.error ? IdeTone::Error : IdeTone::Warning};
        m_buildProblems.push_back({rel, std::nullopt, std::move(row), rel.empty() ? std::nullopt : parseLineCol(i.pointer)});
    }
    // 자리가 없는 문장 (빌드 실패 · 프로필) — errors · warnings 의 검사 문제 뒤
    for (usize k = issueErrors; k < r.errors.size(); ++k) {
        m_buildProblems.push_back({{}, std::nullopt, IdeRow{r.errors[k], "빌드", 0, IdeTone::Error}, std::nullopt});
    }
    for (usize k = issueWarnings; k < r.warnings.size(); ++k) {
        m_buildProblems.push_back({{}, std::nullopt, IdeRow{r.warnings[k], "빌드", 0, IdeTone::Warning}, std::nullopt});
    }
    refreshProblems();
    if (r.checkOnly) {
        log(std::format("검사 {}: 오류 {} · 경고 {} ({:.2f} 초)", r.ok ? "통과" : "실패", r.errors.size(), r.warnings.size(), r.seconds));
    } else if (r.ok) {
        log(std::format("빌드 완료: {} — 파일 {} · {} 바이트 · {} ({:.2f} 초)", r.file.generic_string(), r.files, r.bytes, r.digest, r.seconds));
    } else {
        log(std::format("빌드 실패: 오류 {} · 경고 {} — 문제 패널", r.errors.size(), r.warnings.size()));
    }
    if (!r.errors.empty()) {
        (void)m_dock->layout().select(kProblems); // 보이게 (키보드는 그대로)
    }
}

Expected<void> IdeWorkspace::runProject(services::IdeRunKind kind) {
    if (!canBuild()) {
        return makeError(ErrorCode::InvalidArgument, "실행 — Genesyra 프로젝트를 연 때만");
    }
    if (!m_runner) {
        return makeError(ErrorCode::Unsupported, "실행 — 프로세스 런처가 없다");
    }
    syncEditor();
    warnUnsaved("실행");
    auto plan = services::planIdeRun(kind, m_project->root(), m_runPaths, m_runConfig);
    if (!plan) {
        log("실행 못 함: " + plan.error().describe());
        return std::unexpected(plan.error());
    }
    if (auto r = m_runner->start(*plan); !r) {
        log("실행 못 함: " + r.error().describe());
        return r;
    }
    for (const editor::services::TestLaunch& l : *plan) {
        std::string cmd;
        for (const std::string& a : l.argv) {
            cmd += (cmd.empty() ? "" : " ") + a;
        }
        log(std::format("실행: {} — {}", l.label, cmd));
    }
    (void)m_dock->layout().select(kOutput);
    return {};
}

void IdeWorkspace::stopRun() {
    if (m_runner && m_runner->running()) {
        m_runner->stopAll();
        log("실행 중지 — 모두 끝냈다");
    }
}

// ---- 프로젝트 안 검색 · 바꾸기 (IDE-P4-07, ADR-0226) ----

services::IdeUnsaved IdeWorkspace::allUnsaved() {
    syncEditor(); // 편집기 글을 지금 문서로
    services::IdeUnsaved unsaved;
    for (const IdeDocuments::DocId id : m_order) {
        if (m_docs.isOpen(id) && m_docs.dirty(id)) {
            unsaved[m_docs.rel(id)] = m_docs.text(id);
        }
    }
    return unsaved;
}

std::string IdeWorkspace::searchSeed() const {
    if (m_active) {
        const auto& buf = m_editor->editor().buffer();
        const editor::gui::CodeSelection s = buf.selection();
        if (!s.empty() && s.begin().line == s.end().line) {
            return buf.selectedText();
        }
        const std::string_view line = buf.line(s.caret.line);
        const auto nameChar = [](char c) {
            return static_cast<unsigned char>(c) >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                   c == '_' || c == '$';
        };
        usize b = std::min(s.caret.byte, line.size());
        usize e = b;
        while (b > 0 && nameChar(line[b - 1])) {
            --b;
        }
        while (e < line.size() && nameChar(line[e])) {
            ++e;
        }
        if (e > b) {
            return std::string(line.substr(b, e - b));
        }
    }
    return m_search.query;
}

services::IdeSearchResult IdeWorkspace::findInProject(std::string_view query) {
    services::IdeSearchResult r;
    if (!m_project) {
        return r;
    }
    m_search.query = std::string(query);
    r = services::searchProject(*m_project, m_search, allUnsaved());
    m_locations.clear();
    std::vector<IdeRow> rows;
    for (const services::IdeSearchHit& h : r.hits) {
        rows.push_back({std::format("{}:{}  {}", h.rel, h.line, h.preview), {}, 0, IdeTone::Text});
        m_locations.push_back({h.rel, h.offset});
    }
    const std::string flags = std::string(m_search.caseSensitive ? " · 대소문자" : "") + (m_search.wholeWord ? " · 낱말" : "");
    m_references->setHeader(r.hits.empty()
                                ? std::format("찾기 '{}'{} — 없다 (파일 {} 개를 봤다)", query, flags, r.searched)
                                : std::format("찾기 '{}'{} — {} 곳{} · 파일 {} 개 (누르면 그 자리로)", query, flags, r.hits.size(),
                                              r.capped ? " (처음 것만)" : "", r.files));
    m_references->setRows(std::move(rows));
    (void)m_dock->layout().select(kReferences);
    log(std::format("프로젝트에서 찾기 '{}': {} 곳 · 파일 {} 개{}", query, r.hits.size(), r.files, r.capped ? " (처음 것만)" : ""));
    return r;
}

Expected<usize> IdeWorkspace::replaceInProject(std::string_view query, std::string_view replacement) {
    if (!m_project) {
        return makeError(ErrorCode::NotFound, "열린 프로젝트가 없다");
    }
    m_search.query = std::string(query);
    m_replacePlan = services::planReplace(*m_project, m_search, replacement, allUnsaved());
    m_replaceFrom = std::string(query);
    m_replaceTo = std::string(replacement);
    const usize n = m_replacePlan->count;
    applyReplace();
    return n;
}

void IdeWorkspace::applyReplace() {
    if (!m_replacePlan || !m_project) {
        return;
    }
    const services::IdeReplacePlan plan = std::move(*m_replacePlan);
    m_replacePlan.reset();
    usize files = 0;
    bool activeChanged = false;
    for (const auto& [rel, text] : plan.texts) {
        auto id = m_docs.open(*m_project, rel);
        if (!id) {
            log(std::format("바꾸지 못했다: {} — {}", rel, id.error().describe()));
            continue;
        }
        (void)m_docs.setText(*id, text);
        if (std::ranges::find(m_order, *id) == m_order.end()) {
            m_order.push_back(*id); // 고친 채 탭에 (● — 저장은 사용자가)
        }
        activeChanged = activeChanged || m_active == *id;
        ++files;
    }
    if (activeChanged) {
        loadActive(); // 지금 문서도 바꿨다 — 바뀐 줄만 한 되돌리기 단계로 다시 싣는다 (ADR-0231 — Ctrl+Z 로 그 문서의 바꾸기를 되돌린다)
    }
    log(std::format("바꾸기 '{}' → '{}': {} 곳 · 파일 {} 개 — 고친 채 열었다 (저장은 Ctrl+Shift+S)", m_replaceFrom, m_replaceTo, plan.count, files));
}

void IdeWorkspace::startProjectSearch(bool replace) {
    if (!m_project) {
        return;
    }
    (void)m_dock->focusPane(kReferences);
    const std::string flags = std::string(m_search.caseSensitive ? " · 대소문자 구분" : "") + (m_search.wholeWord ? " · 낱말 단위" : "");
    if (!replace) {
        m_references->prompt(std::format("프로젝트에서 찾기{} — Enter 찾기 · Esc 그만", flags), searchSeed(), [this](std::optional<std::string> q) {
            if (q && !q->empty()) {
                (void)findInProject(*q);
            }
        });
        return;
    }
    m_references->prompt(std::format("프로젝트에서 바꾸기 — 찾을 말{} — Enter 다음 · Esc 그만", flags), searchSeed(), [this](std::optional<std::string> q) {
        if (!q || q->empty()) {
            return;
        }
        const std::string from = *q;
        m_references->prompt(std::format("'{}' 을 바꿀 말 — Enter 미리 보기 · Esc 그만", from), from, [this, from](std::optional<std::string> to) {
            if (!to) {
                return;
            }
            const services::IdeSearchResult found = findInProject(from); // 바뀔 곳을 찾기 결과에 보인다
            if (found.hits.empty()) {
                return;
            }
            m_replacePlan = services::planReplace(*m_project, m_search, *to, allUnsaved());
            m_replaceFrom = from;
            m_replaceTo = *to;
            std::vector<gui::MenuItem> items(4);
            items[0].label = std::format("'{}' → '{}' — {} 곳 · 파일 {} 개", from, *to, m_replacePlan->count, m_replacePlan->texts.size());
            items[0].enabled = false;
            items[1].kind = gui::MenuItemKind::separator;
            items[2].command_id = static_cast<u32>(Command::ReplaceApply);
            items[2].label = "바꾸기 (고친 채 연다 — 저장은 사용자가)";
            items[3].command_id = static_cast<u32>(Command::ReplaceCancel);
            items[3].label = "취소";
            (void)m_dock->openContextMenu(std::move(items), menuPoint());
        });
    });
}

// ---- 명령 팔레트 (IDE-P3-09, ADR-0227) ----

void IdeWorkspace::openPalette() {
    (void)m_dock->openModal(nullptr, {}); // 열린 팔레트 · 설정 화면을 먼저 닫는다 (빌린 명령 표를 다시 만든다)
    m_palette = nullptr;
    m_settingsForm = nullptr;
    refreshMenu();
    m_paletteCommands = {};
    // 메뉴를 펼쳐 명령 표로 — "파일 › 저장" · 단축키는 보이기만 (keyHint — 키는 작업 공간이 듣는다) · 켜짐은 메뉴 그대로
    std::function<void(const std::string&, const std::vector<gui::MenuItem>&)> addItems = [&](const std::string& path,
                                                                                               const std::vector<gui::MenuItem>& items) {
        for (const gui::MenuItem& i : items) {
            if (i.kind == gui::MenuItemKind::separator) {
                continue;
            }
            const usize gap = i.label.find("    ");
            const std::string name = i.label.substr(0, gap);
            if (i.kind == gui::MenuItemKind::submenu) {
                addItems(path + " › " + name, i.submenu);
                continue;
            }
            if (i.command_id == 0) {
                continue; // [계획] 항목
            }
            editor::services::CommandSpec spec;
            spec.id = std::format("ide.c{}", i.command_id);
            spec.title = path + " › " + name + (i.kind == gui::MenuItemKind::checkbox ? (i.checked ? "  (켜짐)" : "  (꺼짐)") : "");
            if (gap != std::string::npos) {
                const usize k = i.label.find_first_not_of(' ', gap);
                spec.keyHint = k == std::string::npos ? std::string() : i.label.substr(k);
            }
            const bool enabled = i.enabled;
            spec.when = [enabled] { return enabled; };
            const u32 id = i.command_id;
            spec.run = [this, id] { m_paletteCommand = id; };
            (void)m_paletteCommands.add(std::move(spec)); // 같은 id 가 두 번이면 (같은 명령이 두 메뉴에) 처음 것만
        }
    };
    for (const gui::MenuBarItem& m : m_menus) {
        addItems(m.label, m.items);
    }
    auto palette = std::make_unique<editor::gui::CommandPalette>(
        m_ctx->theme, m_paletteCommands, [this](const std::string& id) { (void)m_paletteCommands.run(id); },
        [this] {
            m_dock->closeModal();
            m_palette = nullptr;
        });
    editor::gui::CommandPalette* raw = palette.get();
    if (auto r = m_dock->openModal(std::move(palette), editor::gui::CommandPalette::kSize); !r) {
        log("명령 팔레트를 열지 못했다: " + r.error().describe());
        return;
    }
    m_palette = raw;
}

editor::gui::CommandPalette* IdeWorkspace::palette() const {
    return m_dock->modalOpen() ? m_palette : nullptr;
}

// ---- 설정 화면 (IDE-P3-10, ADR-0228) ----

void IdeWorkspace::openSettings(std::string query) {
    (void)m_dock->openModal(nullptr, {}); // 열린 팔레트 · 설정 화면은 닫는다
    m_palette = nullptr;
    m_settingsForm = nullptr;
    using editor::gui::SettingsField;
    const auto field = [](std::string id, std::string label, std::string category, gui::PropertyValueKind kind, std::string help) {
        SettingsField f;
        f.schema.id = std::move(id);
        f.schema.label = std::move(label);
        f.schema.category = std::move(category);
        f.schema.kind = kind;
        f.help = std::move(help);
        return f;
    };
    const auto ranged = [&field](std::string id, std::string label, gui::PropertyValueKind kind, double lo, double hi, std::string help) {
        SettingsField f = field(std::move(id), std::move(label), "테스트 세션", kind, std::move(help));
        f.schema.min_number = lo;
        f.schema.max_number = hi;
        return f;
    };
    std::vector<SettingsField> fields;
    SettingsField theme = field("theme", "테마", "모양", gui::PropertyValueKind::text, "Studio 와 같은 색 토큰");
    for (const auto t : {editor::services::StudioTheme::Dark, editor::services::StudioTheme::Light, editor::services::StudioTheme::HighContrast}) {
        theme.choices.emplace_back(editor::services::studioThemeName(t));
    }
    theme.choiceLabels = {"어둡게", "밝게", "고대비"};
    fields.push_back(std::move(theme));
    fields.push_back(field("toolbar", "툴바", "모양", gui::PropertyValueKind::boolean, "메뉴 바 아래의 자주 쓰는 명령 (보기 › 툴바)"));
    fields.push_back(field("autoClose", "괄호 · 따옴표 자동 닫기", "편집기", gui::PropertyValueKind::boolean,
                           "여는 글자를 치면 닫는 글자까지 (선택은 감싼다) — 스크립트 · JSON"));
    fields.push_back(field("reopenLast", "시작할 때 마지막 프로젝트 열기", "시작 · 복구", gui::PropertyValueKind::boolean,
                           "명령줄에 --project 가 없을 때 최근 목록의 맨 앞"));
    fields.push_back(field("reopenFiles", "프로젝트를 열 때 열려 있던 파일 다시 열기", "시작 · 복구", gui::PropertyValueKind::boolean,
                           "마지막에 열려 있던 탭 · 지금 문서 그대로 (프로젝트마다)"));
    fields.push_back(field("autoReload", "바깥에서 바뀐 파일 다시 읽기", "시작 · 복구", gui::PropertyValueKind::boolean,
                           "고치지 않은 문서만 곧 (편집기에서는 한 되돌리기 단계) — 고친 문서는 늘 묻는다"));
    fields.push_back(field("recovery", "작업 복구", "시작 · 복구", gui::PropertyValueKind::boolean,
                           std::format("저장하지 않은 글을 {} 초마다 복구본에 — 끄면 남기지 않는다", kRecoveryInterval)));
    // 범위는 planTestSession 과 같다 (TestService — 확인할 때 parseIdeRunConfig 로 다시 검사)
    fields.push_back(ranged("clients", "클라이언트 수", gui::PropertyValueKind::integer, 1, editor::services::TestService::kMaxClients,
                            "테스트 세션 (Ctrl+F5) = 서버 + 클라이언트"));
    fields.push_back(ranged("latency", "지연 (ms)", gui::PropertyValueKind::floating, 0, 2000, "한 방향 · 0 ~ 2000"));
    fields.push_back(ranged("jitter", "흔들림 (ms)", gui::PropertyValueKind::floating, 0, 2000, "0 ~ 2000"));
    fields.push_back(ranged("loss", "손실", gui::PropertyValueKind::floating, 0, 0.5, "0 ~ 0.5 (스냅숏 채널)"));
    const editor::gui::SettingsForm::Values initial{
        {"theme", std::string(editor::services::studioThemeName(m_ctx->theme))},
        {"toolbar", m_settings.toolbar()},
        {"autoClose", m_settings.autoClose()},
        {"reopenLast", m_settings.reopenLast()},
        {"reopenFiles", m_settings.reopenFiles()},
        {"autoReload", m_settings.autoReload()},
        {"recovery", m_settings.recovery()},
        {"clients", static_cast<std::int64_t>(m_runConfig.clients)},
        {"latency", m_runConfig.netSim.latencyMs},
        {"jitter", m_runConfig.netSim.jitterMs},
        {"loss", m_runConfig.netSim.lossRate}};
    editor::gui::SettingsForm::Hooks hooks;
    hooks.apply = [this](const editor::gui::SettingsForm::Values& values) -> Expected<void> {
        const auto get = [&values](std::string_view id) -> const gui::PropertyValue& {
            static const gui::PropertyValue none;
            for (const auto& [k, v] : values) {
                if (k == id) {
                    return v;
                }
            }
            return none;
        };
        services::IdeRunConfig rc;
        rc.clients = static_cast<u32>(std::get<std::int64_t>(get("clients")));
        rc.netSim.latencyMs = std::get<double>(get("latency"));
        rc.netSim.jitterMs = std::get<double>(get("jitter"));
        rc.netSim.lossRate = std::get<double>(get("loss"));
        auto checked = services::parseIdeRunConfig(services::formatIdeRunConfig(rc)); // 실행 구성과 같은 검사
        if (!checked) {
            return std::unexpected(checked.error());
        }
        const auto chosen = editor::services::studioThemeFromName(std::get<std::string>(get("theme")));
        if (!chosen) {
            return makeError(ErrorCode::InvalidArgument, "모르는 테마");
        }
        setTheme(*chosen);
        m_settings.setToolbar(std::get<bool>(get("toolbar")));
        m_settings.setReopenLast(std::get<bool>(get("reopenLast")));
        m_settings.setReopenFiles(std::get<bool>(get("reopenFiles")));
        m_settings.setAutoReload(std::get<bool>(get("autoReload")));
        m_settings.setAutoClose(std::get<bool>(get("autoClose")));
        m_editor->setAutoClose(m_settings.autoClose());
        m_settings.setRecovery(std::get<bool>(get("recovery")));
        m_runConfig = *checked;
        m_settings.setRunConfig(services::formatIdeRunConfig(m_runConfig));
        if (auto r = saveSettings(); !r) {
            log("설정을 저장하지 못했다 (이 실행에는 적용): " + r.error().describe());
        } else {
            log(std::format("설정: 테마 {} · 마지막 프로젝트 열기 {} · 작업 복구 {} · 테스트 세션 {}", editor::services::studioThemeName(*chosen),
                            m_settings.reopenLast() ? "켜짐" : "꺼짐", m_settings.recovery() ? "켜짐" : "꺼짐",
                            services::formatIdeRunConfig(m_runConfig)));
        }
        return {};
    };
    hooks.action = [this](const std::string& id) -> std::string {
        if (id == "clearRecent") {
            m_settings.clearRecent();
            (void)m_settings.save();
            refreshExplorer();
            log("최근 프로젝트 목록을 비웠다");
            return "최근 프로젝트 목록을 비웠다 (곧 — 취소해도 그대로)";
        }
        return {};
    };
    hooks.close = [this] {
        m_dock->closeModal();
        m_settingsForm = nullptr;
    };
    const std::string where = m_settings.file().empty() ? std::string("설정 파일 없음 — 이 실행에서만 (--no-settings)")
                                                        : utf8Path(m_settings.file());
    auto form = editor::gui::SettingsForm::create(m_ctx->theme, "설정", where, std::move(fields), initial,
                                                  {{"clearRecent", "최근 목록 비우기"}}, std::move(hooks));
    if (!form) {
        log("설정 화면을 열지 못했다: " + form.error().describe());
        return;
    }
    editor::gui::SettingsForm* raw = form->get();
    if (!query.empty()) {
        raw->setQuery(std::move(query));
    }
    if (auto r = m_dock->openModal(std::move(*form), editor::gui::SettingsForm::kSize); !r) {
        log("설정 화면을 열지 못했다: " + r.error().describe());
        return;
    }
    m_settingsForm = raw;
}

editor::gui::SettingsForm* IdeWorkspace::settingsForm() const {
    return m_dock->modalOpen() ? m_settingsForm : nullptr;
}

bool IdeWorkspace::reopenLastProject() {
    if (!m_settings.reopenLast() || m_project || m_settings.recent().empty()) {
        return false;
    }
    const services::IdeRecent& last = m_settings.recent().front();
    if (last.missing) {
        log("마지막 프로젝트가 없다 — 시작 화면으로: " + utf8Path(last.dir));
        return false;
    }
    if (auto r = openRecent(0); !r) {
        log("마지막 프로젝트를 열지 못했다: " + r.error().describe());
        return false;
    }
    return true;
}

void IdeWorkspace::dispatch(u32 id) {
    if (id >= 1 && id <= static_cast<u32>(Command::About)) {
        run(static_cast<Command>(id));
    } else if (id >= kRecentCommand && id < kRecentCommand + services::IdeSettings::kMaxRecent) {
        (void)openRecent(id - kRecentCommand);
    } else if (id >= kRecentFileCommand && id < kRecentFileCommand + services::IdeSettings::kMaxRecentFiles) {
        (void)openRecentFile(id - kRecentFileCommand);
    }
}

// ---- 바깥 변경 (IDE-P4-04, ADR-0232) ----

void IdeWorkspace::feed(std::span<const platform::PlatformEvent> events) {
    for (const platform::PlatformEvent& e : events) {
        if (std::holds_alternative<platform::FocusGained>(e)) {
            m_diskFull = true; // 다른 앱 (편집기 · git) 에서 돌아왔다 — 같은 크기 · 같은 시각 칸의 고침까지 본다
            refreshGit();      // 다른 앱에서 커밋 · 가지 바꾸기를 했을 수 있다 (ADR-0237)
        }
    }
    m_dock->feed(events);
}

DiskState IdeWorkspace::diskState(IdeDocuments::DocId id) const {
    const auto it = m_disk.find(id);
    return it == m_disk.end() ? DiskState::Same : it->second;
}

bool IdeWorkspace::diskChoiceOpen() const noexcept {
    return m_diskChoice.has_value() && m_dock->menuOpen();
}

void IdeWorkspace::checkDisk(bool full) {
    full = std::exchange(m_diskFull, false) || full;
    m_lastDiskPoll = m_now;
    std::erase_if(m_disk, [&](const auto& d) { return std::ranges::find(m_order, d.first) == m_order.end(); });
    std::optional<IdeDocuments::DocId> conflict;
    for (const IdeDocuments::DocId id : m_order) {
        if (!m_docs.isOpen(id)) {
            continue;
        }
        const DiskState now = m_docs.pollDisk(id, full);
        if (now == diskState(id)) {
            continue; // 알린 그대로 — 다시 알리지 않는다
        }
        const std::string rel = m_docs.rel(id);
        if (now == DiskState::Same) {
            m_disk.erase(id);
            log("디스크가 다시 편집기의 것과 같다: " + rel);
            continue;
        }
        if (now == DiskState::Missing) {
            m_disk[id] = now;
            log(rel + " — 바깥에서 지워졌다. 편집기 글은 그대로 (저장하면 다시 만들지 묻는다)");
            continue;
        }
        if (id == m_active && m_activeEdited) {
            syncEditor(); // 편집기의 고침을 문서로 — 고쳤는지 문서 서비스로 판단 (바깥 변경이 있을 때만 — 고칠 때마다 하지 않는다)
        }
        if (!m_docs.dirty(id) && m_settings.autoReload()) {
            if (auto r = reloadFromDisk(id); r) {
                log("바깥에서 바뀌어 다시 읽었다: " + rel + (id == m_loaded ? " (앞 글은 Ctrl+Z)" : ""));
            } else {
                log(std::format("다시 읽지 못했다: {} — {}", rel, r.error().describe()));
            }
            continue;
        }
        m_disk[id] = now;
        log(rel + " — 바깥에서 바뀌었다" + (m_docs.dirty(id) ? " (저장하지 않은 고침이 있다)" : "") +
            ". 파일 › 디스크에서 다시 읽기 · 저장하면 덮어쓸지 묻는다");
        if (!conflict || id == m_active) {
            conflict = id;
        }
    }
    if (conflict && !m_dock->menuOpen()) {
        offerDiskChoice(*conflict, DiskState::Changed);
    }
}

Expected<void> IdeWorkspace::reloadFromDisk(IdeDocuments::DocId id) {
    if (!m_docs.isOpen(id)) {
        return makeError(ErrorCode::NotFound, "열린 문서가 아니다");
    }
    if (auto r = m_docs.reload(id); !r) {
        return r;
    }
    if (id == m_loaded) {
        // 편집기 글을 디스크의 것으로 — 바뀐 줄만 한 되돌리기 단계 (버린 고침은 Ctrl+Z 로 — 그러면 다시 고친 문서)
        (void)m_editor->editor().buffer().assign(m_docs.text(id));
        m_editor->assist().reset();
    }
    // 편집기에 실리지 않은 문서는 다시 실을 때 (IdeEditorPanel::restore) 둔 버퍼를 문서 글로 맞춘다 — 같은 한 단계 (ADR-0231)
    if (id == m_active) {
        m_activeEdited = false;
    }
    m_disk.erase(id);
    return {};
}

void IdeWorkspace::noteSaveRefusal(IdeDocuments::DocId id) {
    const DiskState s = m_docs.pollDisk(id, true);
    if (s == DiskState::Same) {
        return; // 검사 실패 · 쓰기 실패 — 바깥 변경이 아니다
    }
    m_disk[id] = s;
    if (!m_dock->menuOpen()) {
        offerDiskChoice(id, s);
    }
}

void IdeWorkspace::offerDiskChoice(IdeDocuments::DocId id, DiskState state) {
    const std::string name = fileName(m_docs.rel(id));
    const bool missing = state == DiskState::Missing;
    const bool edited = m_docs.dirty(id) || (id == m_active && m_activeEdited);
    std::vector<gui::MenuItem> items(5);
    items[0].label = missing ? std::format("{} — 바깥에서 지워졌다", name)
                             : std::format("{} — 바깥에서 바뀌었다{}", name, edited ? " (저장하지 않은 고침이 있다)" : "");
    items[0].enabled = false; // 제목 줄
    items[1].kind = gui::MenuItemKind::separator;
    items[2].command_id = static_cast<u32>(Command::DiskReload);
    items[2].label = "디스크의 것으로 다시 읽기 (내 고침은 Ctrl+Z 로)";
    items[2].enabled = !missing;
    items[3].command_id = static_cast<u32>(Command::DiskOverwrite);
    items[3].label = missing ? "내 것으로 다시 만들기 (강제 저장)" : "내 것으로 덮어쓰기 (강제 저장)";
    items[4].command_id = static_cast<u32>(Command::DiskKeep);
    items[4].label = "내 것 유지 (나중에 — 탭에 표시)";
    m_diskChoice = id;
    (void)m_dock->openContextMenu(std::move(items), menuPoint());
}

// ---- 끝내기 · 작업 복구 (IDE-P4-08, ADR-0225) ----

gui::LayoutPoint IdeWorkspace::menuPoint() const {
    if (const auto ed = m_dock->paneContent(kEditor)) {
        return {ed->x + ed->width / 2 - 140, ed->y + ed->height / 3};
    }
    return {200, 160};
}

void IdeWorkspace::requestQuit() {
    syncEditor();
    if (!anyDirty()) {
        m_quit = true;
        return;
    }
    usize dirtyDocs = 0;
    for (const IdeDocuments::DocId id : m_order) {
        dirtyDocs += dirty(id) ? 1 : 0;
    }
    std::vector<gui::MenuItem> items(5);
    items[0].label = std::format("저장하지 않은 문서 {} 개 — 끝내기 전에", dirtyDocs);
    items[0].enabled = false; // 제목 줄
    items[1].kind = gui::MenuItemKind::separator;
    items[2].command_id = static_cast<u32>(Command::QuitSaveAll);
    items[2].label = "모두 저장하고 끝내기";
    items[3].command_id = static_cast<u32>(Command::QuitDiscard);
    items[3].label = "저장하지 않고 끝내기 (고친 것을 버린다)";
    items[4].command_id = static_cast<u32>(Command::QuitCancel);
    items[4].label = "취소";
    m_quitAsked = true;
    log(std::format("끝내기 — 저장하지 않은 문서 {} 개: 모두 저장 · 버리기 · 취소 중에서 고른다", dirtyDocs));
    (void)m_dock->openContextMenu(std::move(items), menuPoint());
}

void IdeWorkspace::useRecovery(fs::path root) {
    m_autosave = root.empty() ? nullptr : std::make_unique<editor::services::AutosaveService>(std::move(root), 0.0);
    if (m_autosave && m_project) {
        m_autosave->begin(m_project->root(), m_now);
        offerRecovery();
    }
}

bool IdeWorkspace::recoveryPending() const {
    return m_autosave && m_autosave->pending() && !m_autosave->pending()->documents.empty();
}

void IdeWorkspace::offerRecovery() {
    if (!recoveryPending()) {
        if (m_autosave && m_autosave->pending()) {
            m_autosave->discard(m_now); // 문서 없는 복구본 (IDE 는 월드를 남기지 않는다) — 쓸 데가 없다
        }
        return;
    }
    const editor::services::RecoveryInfo& info = *m_autosave->pending();
    log(std::format("앞 실행이 깨끗이 끝나지 않았다 — 저장하지 않은 문서 {} 개의 복구본 ({}). 파일 › 복구 · 복구본 버리기",
                    info.documents.size(), info.savedAt));
    std::vector<gui::MenuItem> items(4);
    items[0].label = std::format("복구본 — 저장하지 않은 문서 {} 개 ({})", info.documents.size(), info.savedAt);
    items[0].enabled = false;
    items[1].kind = gui::MenuItemKind::separator;
    items[2].command_id = static_cast<u32>(Command::RecoverRestore);
    items[2].label = "복구 (고친 채 연다 — 디스크는 그대로)";
    items[3].command_id = static_cast<u32>(Command::RecoverDiscard);
    items[3].label = "버리기";
    (void)m_dock->openContextMenu(std::move(items), menuPoint());
}

Expected<usize> IdeWorkspace::restoreRecovery() {
    if (!recoveryPending() || !m_project) {
        return makeError(ErrorCode::NotFound, "복구할 문서가 없다");
    }
    const editor::services::RecoveryInfo info = *m_autosave->pending();
    usize opened = 0;
    for (const editor::services::RecoveredDocument& d : info.documents) {
        std::error_code ec;
        const fs::path rel = fs::relative(d.path, m_project->root(), ec);
        const std::string relText = utf8Path(rel);
        auto text = io::readFile(info.folder / d.file);
        if (ec || relText.empty() || relText.starts_with("..") || !text) {
            log("복구하지 못했다: " + utf8Path(d.path));
            continue;
        }
        auto id = m_docs.open(*m_project, relText);
        if (!id) {
            log(std::format("복구하지 못했다: {} — {}", relText, id.error().describe()));
            continue;
        }
        (void)m_docs.setText(*id, std::move(*text));
        if (std::ranges::find(m_order, *id) == m_order.end()) {
            m_order.push_back(*id);
        }
        m_active = *id;
        ++opened;
        log("복구: " + relText + " (고친 채 — 저장하면 디스크에)");
    }
    m_autosave->discard(m_now); // 복구본은 썼다 — 이제 이 글들이 다음 복구본이 된다
    m_recoverySig = 0;
    loadActive();
    return opened;
}

void IdeWorkspace::discardRecovery() {
    if (m_autosave && m_autosave->pending()) {
        m_autosave->discard(m_now);
        log("복구본을 버렸다");
    }
}

void IdeWorkspace::pumpRecovery() {
    if (!m_autosave || !m_autosave->enabled() || !m_settings.recovery() || !m_project || m_autosave->pending() ||
        m_now - m_lastRecovery < kRecoveryInterval) {
        return;
    }
    m_lastRecovery = m_now;
    syncEditor();
    // 지문 — 저장하지 않은 문서의 경로 · 글 (FNV-1a). 같으면 다시 쓰지 않는다 (디스크 쓰기를 줄인다)
    u64 sig = 1469598103934665603ULL;
    const auto mix = [&sig](std::string_view s) {
        for (const char c : s) {
            sig = (sig ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
        }
        sig = (sig ^ 0xFF) * 1099511628211ULL;
    };
    for (const IdeDocuments::DocId id : m_order) {
        if (m_docs.isOpen(id) && m_docs.dirty(id)) {
            mix(m_docs.rel(id));
            mix(m_docs.text(id));
        }
    }
    if (sig == m_recoverySig) {
        return;
    }
    m_recoverySig = sig;
    (void)m_autosave->saveDocuments(m_docs.service());
    for (const std::string& w : m_autosave->takeWarnings()) {
        log(w);
    }
}

void IdeWorkspace::finish() {
    if (!m_autosave || !m_project) {
        return;
    }
    if (m_quitDiscard) {
        m_autosave->discard(m_now); // 버리기를 골랐다 — 다음 시작에 제안하지 않는다
        return;
    }
    if (!m_settings.recovery()) {
        if (!m_autosave->pending()) {
            m_autosave->discard(m_now); // 작업 복구를 껐다 (ADR-0228) — 이 실행이 남긴 복구본도 지운다 (앞 실행의 제안은 그대로 둔다)
        }
        return;
    }
    syncEditor();
    if (anyDirty()) {
        m_recoverySig = 0;
        m_lastRecovery = -kRecoveryInterval;
        pumpRecovery(); // 남긴다 — 다음 시작이 제안한다
        return;
    }
    (void)m_autosave->saveDocuments(m_docs.service()); // 고친 것 없음 — 빈 목록
    m_autosave->finishClean();
}

// ---- 디버거 (IDE-P9-01, ADR-0223) ----

void IdeWorkspace::attachDebugger() {
    m_debug->close(); // 다른 프로젝트의 세션 · 기록은 놓는다 (중단점은 서비스에 남는다 — 팩 · 파일 · 줄)
    if (m_project && m_project->sandboxProject()) {
        // 기록 = 프로젝트의 worlds/ (서버 · 싱글플레이의 세이브 · 리플레이 기본 폴더 — projectSavesRoot), 팩 = 프로젝트의 content/
        m_debugger->setDebugger(m_debug.get(), m_project->root() / "worlds", m_project->root() / "content");
    } else {
        m_debugger->setDebugger(nullptr, {}, {});
    }
}

bool IdeWorkspace::toggleBreakpoint(usize line) {
    if (!m_active) {
        return false;
    }
    const auto own = m_scripts.scriptOf(m_docs.rel(*m_active));
    if (!own) {
        log("중단점 — 팩 스크립트 (pack.json 이 있는 폴더의 scripts/*.ts) 에서만");
        return false;
    }
    const bool on = m_debug->toggleBreakpoint(own->first->id, own->second, static_cast<u32>(line + 1));
    log(std::format("중단점 {}: {} {}:{}", on ? "놓음" : "뺌", own->first->id, own->second, line + 1));
    syncDebugMarks();
    return true;
}

void IdeWorkspace::syncDebugMarks() {
    std::vector<usize> lines;
    std::optional<usize> paused;
    if (m_active) {
        if (const auto own = m_scripts.scriptOf(m_docs.rel(*m_active))) {
            for (const u32 l : m_debug->breakpointLines(own->first->id, own->second)) {
                if (l > 0) {
                    lines.push_back(l - 1);
                }
            }
            if (const auto at = m_debug->pausedAt(); at && at->pack == own->first->id && at->file == own->second && at->line > 0) {
                paused = at->line - 1;
            }
        }
    }
    m_editor->editor().setBreakpoints(std::move(lines));
    m_editor->editor().setCurrentLine(paused);
}

void IdeWorkspace::showDebugLocation(const editor::services::DebugLocation& at) {
    for (const services::IdePack& p : m_scripts.packs()) {
        if (p.id == at.pack) {
            goToLine(p.folder.empty() ? at.file : p.folder + "/" + at.file, at.line, 1);
            return;
        }
    }
    log(std::format("편집기에서 보기 — 팩 '{}' 를 이 프로젝트에서 찾지 못했다", at.pack));
}

void IdeWorkspace::pumpRunner() {
    if (m_build) {
        if (auto r = m_build->poll()) {
            showBuildReport(*r);
        }
    }
    if (!m_runner) {
        return;
    }
    for (services::IdeRunner::Line& l : m_runner->tail()) {
        log(std::format("[{}] {}", l.label, l.text));
    }
    for (std::string& e : m_runner->poll()) {
        log(std::move(e));
    }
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

// ---- Git 상태 (IDE-P11-01, ADR-0237) ----

void IdeWorkspace::setGitRunner(services::IdeGitRun run) {
    m_gitRun = std::move(run);
    refreshGit();
}

void IdeWorkspace::refreshGit() {
    if (!m_gitRun || !m_project) {
        if (m_git != services::IdeGitStatus{}) {
            m_git = {};
            refreshExplorer();
        }
        refreshChanges();
        return;
    }
    if (m_gitJob.valid()) {
        m_gitAgain = true; // 읽는 중 — 끝나면 한 번 더 (그사이 저장 · 커밋)
        return;
    }
    m_gitRoot = m_project->root();
    // 다른 스레드에서 (git 두 번 — 큰 저장소는 수백 ms). 함수 · 경로는 값으로 넘긴다 (이 객체를 건드리지 않는다)
    m_gitJob = std::async(std::launch::async, [run = m_gitRun, root = m_gitRoot] { return services::readIdeGitStatus(root, run); });
}

void IdeWorkspace::pumpGit() {
    // 쓰기 (stage · commit) 가 끝났으면 — 결과를 출력에, 상태를 다시 읽는다
    if (m_gitOp.valid() && m_gitOp.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        auto [label, result] = m_gitOp.get();
        if (!result) {
            log(std::format("Git {} 실패: {}", label, result.error().describe()));
        } else {
            std::string out = result->output;
            while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) {
                out.pop_back();
            }
            log(result->exitCode == 0 ? std::format("Git {}: 됐다{}", label, out.empty() ? std::string() : " — " + out)
                                      : std::format("Git {} 실패 (종료 코드 {}): {}", label, result->exitCode, out));
        }
        refreshGit();
    }
    if (!m_gitJob.valid() || m_gitJob.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        return;
    }
    services::IdeGitStatus st = m_gitJob.get();
    if (m_project && m_project->root() == m_gitRoot) { // 그사이 프로젝트를 바꿨으면 버린다
        const bool marksChanged = st.entries != m_git.entries;
        if (!st.error.empty() && st.error != m_git.error) {
            log("Git: " + st.error);
        }
        m_git = std::move(st);
        refreshChanges();
        if (marksChanged) {
            refreshExplorer();
        }
    }
    if (std::exchange(m_gitAgain, false)) {
        refreshGit();
    }
}

void IdeWorkspace::waitGit() {
    while (m_gitJob.valid() || m_gitOp.valid()) {
        if (m_gitOp.valid()) {
            m_gitOp.wait();
        }
        if (m_gitJob.valid()) {
            m_gitJob.wait();
        }
        pumpGit();
    }
}

bool IdeWorkspace::startGitOp(std::string label, std::vector<std::string> argv) {
    if (!m_gitRun || !m_project || !m_git.repo) {
        log("Git " + label + ": Git 저장소의 프로젝트가 아니다");
        return false;
    }
    if (m_gitOp.valid()) {
        log("Git " + label + ": 앞 일이 아직 돈다");
        return false;
    }
    m_gitOp = std::async(std::launch::async, [run = m_gitRun, what = std::move(label), args = std::move(argv)] {
        return std::pair<std::string, Expected<services::IdeProcessOutput>>{what, run(args)};
    });
    return true;
}

bool IdeWorkspace::gitStage(std::vector<std::string> paths) {
    if (paths.empty() || !m_project) {
        return false;
    }
    const std::string label = paths.size() == 1 ? "스테이지 " + paths.front() : std::format("스테이지 ({} 개)", paths.size());
    return startGitOp(label, services::ideGitAddArgs(m_project->root(), paths));
}

bool IdeWorkspace::gitUnstage(std::vector<std::string> paths) {
    if (paths.empty() || !m_project) {
        return false;
    }
    const std::string label = paths.size() == 1 ? "스테이지 취소 " + paths.front() : std::format("스테이지 취소 ({} 개)", paths.size());
    return startGitOp(label, services::ideGitUnstageArgs(m_project->root(), paths));
}

bool IdeWorkspace::gitCommit(std::string message) {
    if (message.empty() || !m_project) {
        return false;
    }
    return startGitOp("commit", services::ideGitCommitArgs(m_project->root(), message));
}

void IdeWorkspace::openChangesContext(std::optional<usize> row) {
    m_changeTarget = row && *row < m_git.entries.size() ? row : std::nullopt;
    if (!m_git.repo || m_gitOp.valid()) {
        return;
    }
    const auto item = [](Command c, std::string label, bool enabled = true) {
        gui::MenuItem i;
        i.command_id = static_cast<u32>(c);
        i.label = std::move(label);
        i.enabled = enabled;
        return i;
    };
    gui::MenuItem sep;
    sep.kind = gui::MenuItemKind::separator;
    std::vector<gui::MenuItem> items;
    if (m_changeTarget) {
        const services::IdeGitEntry& e = m_git.entries[*m_changeTarget];
        const bool tracked = e.change != services::IdeGitChange::Untracked;
        items.push_back(item(Command::GitStage, "스테이지", e.worktree != '.' || !tracked));
        items.push_back(item(Command::GitUnstage, "스테이지 취소", tracked && e.index != '.'));
        items.push_back(sep);
    }
    items.push_back(item(Command::GitStageAll, "모두 스테이지", !m_git.entries.empty()));
    items.push_back(item(Command::GitCommit, "커밋…"));
    (void)m_dock->openContextMenu(std::move(items));
}

// ---- 터미널 (IDE-P11-01, ADR-0239) ----

bool IdeWorkspace::terminalRunning() const noexcept {
    return m_term && m_term->running();
}

void IdeWorkspace::termLine(std::string text, IdeTone tone) {
    constexpr usize kMaxRows = 2000; // 오래된 줄부터 버린다
    m_termRows.push_back({std::move(text), {}, 0, tone});
    if (m_termRows.size() > kMaxRows) {
        m_termRows.erase(m_termRows.begin(), m_termRows.begin() + static_cast<std::ptrdiff_t>(m_termRows.size() - kMaxRows));
    }
    m_terminal->setRows(m_termRows);
    m_terminal->select(m_termRows.size() - 1); // 마지막 줄이 보이게
}

void IdeWorkspace::promptTerminal() {
    if (!m_project || !m_term) {
        log(m_term ? "터미널: 프로젝트를 먼저 연다" : "터미널: 프로세스를 띄울 수 없다 (이 실행)");
        return;
    }
    (void)m_dock->focusPane(kTerminal);
    m_terminal->prompt("명령 — " + m_project->name() + " 폴더에서 (Esc = 그만)", {}, [this](std::optional<std::string> cmd) {
        if (cmd && !cmd->empty()) {
            (void)runTerminal(std::move(*cmd));
        }
    });
}

bool IdeWorkspace::runTerminal(std::string command) {
    if (!m_project || !m_term) {
        return false;
    }
    if (m_term->running()) {
        termLine("앞 명령이 아직 돈다 — 터미널: 중지 뒤에", IdeTone::Warning);
        return false;
    }
    std::error_code ec;
    if (m_termDir.empty()) {
        // IDE 창마다 따로 (PR #1 리뷰) — 같은 "terminal-1.log" 를 두 창이 비우고 섞어 쓰지 않게. create_directory 는 새로 만든 때만
        // true 라 다른 프로세스와도 겹치지 않는다
        const fs::path base = fs::temp_directory_path(ec) / "sandbox-ide";
        fs::create_directories(base, ec);
        std::random_device rd;
        for (int i = 0; i < 16 && m_termDir.empty(); ++i) {
            const fs::path candidate = base / std::format("term-{:08x}{:08x}", rd(), rd());
            if (fs::create_directory(candidate, ec) && !ec) {
                m_termDir = candidate;
            }
        }
        if (m_termDir.empty()) {
            termLine("터미널 로그 폴더를 만들지 못했다: " + io::displayPath(base), IdeTone::Error);
            return false;
        }
    }
    editor::services::TestLaunch launch;
    launch.label = "터미널";
    launch.argv = services::ideShellArgs(command);
    launch.log = m_termDir / std::format("terminal-{}.log", ++m_termRuns);
    launch.cwd = m_project->root();
    termLine("> " + command, IdeTone::Accent);
    if (auto r = m_term->start({launch}); !r) {
        termLine("띄우지 못했다: " + r.error().describe(), IdeTone::Error);
        return false;
    }
    return true;
}

void IdeWorkspace::stopTerminal() {
    if (terminalRunning()) {
        m_term->stopAll();
        termLine("중지했다", IdeTone::Warning);
    }
}

void IdeWorkspace::pumpTerminal() {
    if (!m_term) {
        return;
    }
    for (services::IdeRunner::Line& l : m_term->tail()) {
        termLine(std::move(l.text), IdeTone::Text);
    }
    for (std::string& e : m_term->poll()) {
        termLine(std::move(e), IdeTone::Muted);
        refreshGit(); // 명령이 파일 · 저장소를 바꿨을 수 있다
    }
}

void IdeWorkspace::refreshChanges() {
    std::vector<IdeRow> rows;
    for (const services::IdeGitEntry& e : m_git.entries) {
        IdeRow r;
        r.text = std::format("{}  {}", services::ideGitLetter(e.change), e.path);
        r.detail = std::string(services::ideGitChangeName(e.change));
        if (e.change != services::IdeGitChange::Untracked && e.change != services::IdeGitChange::Conflict && e.index != '.') {
            r.detail += e.worktree != '.' ? " · 일부 스테이지" : " · 스테이지";
        }
        if (!e.origPath.empty()) {
            r.detail += " ← " + e.origPath;
        }
        r.tone = e.change == services::IdeGitChange::Conflict ? IdeTone::Error
                 : e.change == services::IdeGitChange::Untracked ? IdeTone::Muted
                 : e.change == services::IdeGitChange::Deleted   ? IdeTone::Warning
                                                                 : IdeTone::Text;
        rows.push_back(std::move(r));
    }
    std::string header;
    if (!m_project) {
        header = "Git — 프로젝트를 열면 바뀐 파일";
    } else if (!m_gitRun) {
        header = "Git — 쓰지 않는다";
    } else if (!m_git.repo) {
        header = m_git.error.empty() ? (m_gitJob.valid() ? std::string("Git — 읽는 중") : std::string("Git 저장소가 아니다")) : "Git — " + m_git.error;
    } else {
        header = m_git.branch;
        if (!m_git.upstream.empty()) {
            header += std::format(" → {} (↑{} ↓{})", m_git.upstream, m_git.ahead, m_git.behind);
        }
        header += m_git.entries.empty() ? std::string(" — 바뀐 파일 없음") : std::format(" — 바뀐 파일 {}", m_git.entries.size());
    }
    m_changes->setHeader(std::move(header));
    m_changes->setRows(std::move(rows));
}

// ---- Studio ↔ IDE 연결 (IDE-P10-01, ADR-0235) ----

Expected<void> IdeWorkspace::useIdeLink(fs::path dir) {
    m_link.reset(); // 앞 기록을 먼저 지운다
    auto e = editor::services::IdeLinkEndpoint::open(std::move(dir), editor::services::nowUnixMs());
    if (!e) {
        return std::unexpected(e.error());
    }
    m_link.emplace(std::move(*e));
    (void)m_link->announce(m_project ? m_project->root() : fs::path(), editor::services::nowUnixMs(), true);
    m_lastLinkPoll = m_now;
    return {};
}

void IdeWorkspace::pollIdeLink() {
    if (!m_link) {
        return;
    }
    m_lastLinkPoll = m_now;
    // 기록 — 프로젝트가 바뀌었으면 곧, 아니면 heartbeat 마다 (벽시계 — 보내는 쪽이 살아 있는지 본다)
    (void)m_link->announce(m_project ? m_project->root() : fs::path(), editor::services::nowUnixMs());
    for (const editor::services::IdeLinkEndpoint::Received& r : m_link->receive()) {
        if (!r.request) {
            log("연결: 읽지 못한 요청 " + r.file + " — " + r.error);
            continue;
        }
        const editor::services::IdeOpenRequest& q = *r.request;
        const std::string from = q.from.empty() ? std::string("다른 프로그램") : q.from;
        if (!m_project || !editor::services::sameProjectPath(q.project, m_project->root())) {
            log(std::format("{} 의 요청을 받지 않았다 — 이 IDE 의 프로젝트가 아니다: {}", from, utf8Path(q.project)));
            continue;
        }
        // 프로젝트 안의 '/' 상대 경로만 (절대 · 드라이브 · \ · .. 는 거절 — 문서 서비스도 보지만 먼저 막는다)
        const std::string& rel = q.path;
        bool inside = !rel.empty() && rel.front() != '/' && rel.find(':') == std::string::npos && rel.find('\\') == std::string::npos;
        for (usize at = 0; inside && at <= rel.size();) {
            const usize slash = std::min(rel.find('/', at), rel.size());
            inside = rel.substr(at, slash - at) != "..";
            at = slash + 1;
        }
        if (!inside) {
            log(std::format("{} 의 요청을 받지 않았다 — 프로젝트 안 경로가 아니다: {}", from, rel));
            continue;
        }
        if (auto f = openFile(rel); !f) {
            log(std::format("{} 의 요청: 열지 못했다 — {}", from, f.error().describe()));
            continue;
        }
        if (q.line > 0) {
            goToLine(rel, q.line, std::max<u32>(q.column, 1));
        }
        log(q.line > 0 ? std::format("{} 의 요청으로 열었다: {}:{}", from, rel, q.line) : std::format("{} 의 요청으로 열었다: {}", from, rel));
    }
}

// ---- 서식 맞추기 (IDE-P7-03, ADR-0234) ----

bool IdeWorkspace::formatActive() {
    if (!m_active || !m_docs.isOpen(*m_active) || m_docs.type(*m_active) != IdeFileType::GenesyraScript) {
        log("서식 맞추기는 GenesyraScript (.ts) 문서만 된다");
        return false;
    }
    editor::gui::CodeEditor& ed = m_editor->editor();
    const std::string rel = m_docs.rel(*m_active);
    if (ed.readOnly()) {
        log("읽기만 하는 문서다 — 서식을 맞추지 않는다: " + rel);
        return false;
    }
    auto formatted = script::formatSource(ed.text(), rel);
    if (!formatted) {
        log("서식을 맞추지 못했다: " + rel + " — " + formatted.error().message);
        return false;
    }
    if (!ed.assignText(*formatted)) { // 바뀐 줄만 한 되돌리기 단계 (Changed — 고친 표시 · 진단)
        log("서식이 이미 맞다: " + rel);
        return true;
    }
    log("서식을 맞췄다: " + rel + " (Ctrl+Z 로 되돌린다)");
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
        m_diagProblems.push_back({rel, m.begin, IdeRow{rel + ":" + first, m.code, 0, m.error ? IdeTone::Error : IdeTone::Warning}, std::nullopt});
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
    } else if (command(m) && k.chord.key == 'O') {
        run(Command::OpenFolder);
    } else if (command(m) && k.chord.key == kComma) {
        run(Command::Settings);
    } else if ((commandShift(m) && k.chord.key == 'P') || (m == gui::KeyModifiers::none && k.chord.key == kF1)) {
        run(Command::ShowPalette);
    } else if (command(m) && k.chord.key == 'P') {
        run(Command::GoToFile);
    } else if (commandShift(m) && k.chord.key == 'F') {
        run(Command::FindInProject);
    } else if (commandShift(m) && k.chord.key == 'H') {
        run(Command::ReplaceInProject);
    } else if (m == gui::KeyModifiers::none && k.chord.key == kF7) {
        run(Command::Check);
    } else if (commandShift(m) && k.chord.key == 'B') {
        run(Command::Build);
    } else if (m == gui::KeyModifiers::none && k.chord.key == kF5) {
        run(Command::Run);
    } else if (command(m) && k.chord.key == kF5) {
        run(Command::RunSession);
    } else if (m == gui::KeyModifiers::shift && k.chord.key == kF5) {
        run(Command::StopRun);
    } else if (m == gui::KeyModifiers::none && k.chord.key == kF9) {
        run(Command::ToggleBreakpoint);
    } else if (m == (gui::KeyModifiers::shift | gui::KeyModifiers::alt) && k.chord.key == 'F') {
        run(Command::FormatDocument);
    } else if (command(m) && k.chord.key == kBacktick) {
        run(Command::TerminalRun);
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
        requestQuit();
        break;
    case Command::QuitSaveAll:
        if (auto n = saveAll(); n && !anyDirty()) {
            m_quit = true;
        } else {
            m_quitAsked = false;
            log("모두 저장하지 못했다 — 끝내지 않는다 (문제 패널)");
        }
        break;
    case Command::QuitDiscard:
        m_quitDiscard = true;
        m_quit = true;
        break;
    case Command::QuitCancel:
        m_quitAsked = false;
        break;
    case Command::RecoverRestore:
        if (auto n = restoreRecovery(); !n) {
            log("복구 실패: " + n.error().describe());
        }
        break;
    case Command::RecoverDiscard:
        discardRecovery();
        break;
    case Command::DiskReload: {
        // 고르기에서는 그 문서, 파일 메뉴에서는 지금 문서
        std::optional<IdeDocuments::DocId> id = std::exchange(m_diskChoice, std::nullopt);
        if (!id) {
            id = m_active;
        }
        if (id) {
            const std::string rel = m_docs.rel(*id);
            if (auto r = reloadFromDisk(*id); r) {
                log("디스크의 것으로 다시 읽었다: " + rel + (*id == m_loaded ? " (버린 고침은 Ctrl+Z)" : ""));
            } else {
                log(std::format("다시 읽지 못했다: {} — {}", rel, r.error().describe()));
            }
        }
        break;
    }
    case Command::DiskOverwrite:
        if (const auto id = std::exchange(m_diskChoice, std::nullopt); id && m_docs.isOpen(*id)) {
            if (*id == m_active) {
                (void)saveActive(true);
            } else if (auto r = m_docs.save(*id, true); r) {
                m_disk.erase(*id);
                log("저장 (덮어쓰기): " + m_docs.rel(*id));
            } else {
                log(std::format("저장 실패: {} — {}", m_docs.rel(*id), r.error().describe()));
            }
        }
        break;
    case Command::DiskKeep:
        if (const auto id = std::exchange(m_diskChoice, std::nullopt); id && m_docs.isOpen(*id)) {
            log("내 것 유지: " + m_docs.rel(*id) + " — 디스크와 다르다 (탭 표시). 저장하면 덮어쓸지 다시 묻는다");
        }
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
    case Command::FormatDocument:
        (void)formatActive();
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
    case Command::OpenEntry:
    case Command::NewFile:
    case Command::NewFolder:
    case Command::RenameEntry:
    case Command::MoveEntry:
    case Command::DuplicateEntry:
    case Command::TrashEntry:
        explorerCommand(c);
        break;
    case Command::OpenFolder:
    case Command::NewProject:
        startCommand(c);
        break;
    case Command::CloseProject:
        (void)closeProject();
        break;
    case Command::ForgetRecent:
        if (m_targetRecent && *m_targetRecent < m_settings.recent().size()) {
            const fs::path dir = m_settings.recent()[*m_targetRecent].dir;
            m_settings.forget(dir);
            (void)m_settings.save();
            log("최근 목록에서 뺐다: " + utf8Path(dir));
            refreshExplorer();
        }
        m_targetRecent.reset();
        break;
    case Command::Check:
        (void)checkProject();
        break;
    case Command::Build:
        (void)buildProject();
        break;
    case Command::Run:
        (void)runProject(services::IdeRunKind::Play);
        break;
    case Command::RunSession:
        (void)runProject(services::IdeRunKind::TestSession);
        break;
    case Command::StopRun:
        stopRun();
        break;
    case Command::ShowDebugger:
        (void)m_dock->focusPane(kDebugger);
        break;
    case Command::ShowChanges:
        (void)m_dock->focusPane(kChanges);
        refreshGit();
        break;
    case Command::GitRefresh:
        refreshGit();
        break;
    case Command::GitStage:
    case Command::GitUnstage:
        if (m_changeTarget && *m_changeTarget < m_git.entries.size()) {
            std::vector<std::string> one{m_git.entries[*m_changeTarget].path};
            (void)(c == Command::GitStage ? gitStage(std::move(one)) : gitUnstage(std::move(one)));
        }
        break;
    case Command::GitStageAll: {
        std::vector<std::string> all;
        for (const services::IdeGitEntry& e : m_git.entries) {
            all.push_back(e.path);
        }
        (void)gitStage(std::move(all));
        break;
    }
    case Command::GitCommit:
        (void)m_dock->focusPane(kChanges);
        m_changes->prompt("커밋 메시지 (스테이지한 변경)", {}, [this](std::optional<std::string> msg) {
            if (msg && !msg->empty()) {
                (void)gitCommit(std::move(*msg));
            }
        });
        break;
    case Command::ShowTerminal:
        (void)m_dock->focusPane(kTerminal);
        break;
    case Command::TerminalRun:
        promptTerminal();
        break;
    case Command::TerminalStop:
        stopTerminal();
        break;
    case Command::ToggleBreakpoint:
        if (m_active) {
            (void)toggleBreakpoint(m_editor->editor().buffer().selection().caret.line);
        }
        break;
    case Command::EditRunConfig:
        openSettings("테스트 세션"); // 설정 화면의 그 묶음 (ADR-0228 — 탐색기 칸에 묻던 글은 그만)
        break;
    case Command::Settings:
        openSettings();
        break;
    case Command::ToggleToolbar:
        m_settings.setToolbar(!m_settings.toolbar());
        (void)m_settings.save();
        break;
    case Command::GoToFile:
        openGoToFile();
        break;
    case Command::ClearRecentFiles:
        if (m_project) {
            m_settings.clearRecentFiles(m_project->root());
            (void)m_settings.save();
            log("최근 파일 목록을 비웠다 — " + m_project->name());
        }
        break;
    case Command::FindInProject:
        startProjectSearch(false);
        break;
    case Command::ReplaceInProject:
        startProjectSearch(true);
        break;
    case Command::SearchCase:
        m_search.caseSensitive = !m_search.caseSensitive;
        break;
    case Command::SearchWord:
        m_search.wholeWord = !m_search.wholeWord;
        break;
    case Command::ReplaceApply:
        applyReplace();
        break;
    case Command::ReplaceCancel:
        m_replacePlan.reset();
        log("바꾸기 취소");
        break;
    case Command::ShowPalette:
        openPalette();
        break;
    case Command::About:
        log("GenesyraIDE — 스크립트 · 코드 개발 환경 (ADR-0217). 렌더: 과도기 경로 (GraphicsUI → ImGui 그리기 — GUI-UP-01 뒤 직접 렌더)");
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
    const auto sep = [] {
        MenuItem s;
        s.kind = MenuItemKind::separator;
        return s;
    };
    const bool doc = m_active.has_value();
    const bool proj = m_project.has_value();
    const bool script = doc && m_editor->assist().enabled();
    const bool writable = script && !m_editor->editor().readOnly();
    const bool formattable = doc && m_docs.isOpen(*m_active) && m_docs.type(*m_active) == IdeFileType::GenesyraScript && !m_editor->editor().readOnly();
    std::vector<gui::MenuBarItem> menus;
    const auto menu = [&](std::string label, std::vector<MenuItem> items) {
        gui::MenuBarItem m;
        m.menu_id = static_cast<u32>(menus.size() + 1);
        m.label = std::move(label);
        m.enabled = true;
        m.items = std::move(items);
        menus.push_back(std::move(m));
    };
    MenuItem recent;
    recent.kind = MenuItemKind::submenu;
    recent.label = "최근 프로젝트";
    for (usize i = 0; i < m_settings.recent().size(); ++i) {
        const services::IdeRecent& r = m_settings.recent()[i];
        MenuItem e;
        e.command_id = kRecentCommand + static_cast<u32>(i);
        e.label = r.name + (r.missing ? "  (없음)" : "");
        e.enabled = !r.missing;
        recent.submenu.push_back(std::move(e));
    }
    recent.enabled = !recent.submenu.empty();
    // 최근 파일 (ADR-0230) — 이 프로젝트의 것, 연 것이 맨 위
    MenuItem recentFiles;
    recentFiles.kind = MenuItemKind::submenu;
    recentFiles.label = "최근 파일";
    if (const services::IdeRecent* r = proj ? m_settings.project(m_project->root()) : nullptr) {
        for (usize i = 0; i < r->files.size(); ++i) {
            MenuItem e;
            e.command_id = kRecentFileCommand + static_cast<u32>(i);
            e.label = r->files[i];
            recentFiles.submenu.push_back(std::move(e));
        }
    }
    if (!recentFiles.submenu.empty()) {
        recentFiles.submenu.push_back(sep());
        recentFiles.submenu.push_back(item(Command::ClearRecentFiles, "목록 비우기"));
    }
    recentFiles.enabled = !recentFiles.submenu.empty();
    const bool pending = recoveryPending();
    menu("파일", {item(Command::OpenFolder, "폴더 열기…    Ctrl+O"), item(Command::NewProject, "새 프로젝트…"), recent,
                  item(Command::CloseProject, "프로젝트 닫기", proj), sep(), recentFiles, item(Command::GoToFile, "파일로 가기…    Ctrl+P", proj), sep(),
                  item(Command::RecoverRestore, pending ? std::format("복구 — 저장하지 않은 문서 {} 개", m_autosave->pending()->documents.size())
                                                        : std::string("복구 (복구본 없음)"), pending),
                  item(Command::RecoverDiscard, "복구본 버리기", pending), sep(), item(Command::Refresh, "프로젝트 새로 고침", proj), sep(),
                  item(Command::NewFile, "새 파일…", proj), item(Command::NewFolder, "새 폴더…", proj), sep(),
                  item(Command::Save, "저장    Ctrl+S", doc), item(Command::SaveAll, "모두 저장    Ctrl+Shift+S", doc),
                  item(Command::Close, "닫기    Ctrl+W", doc), item(Command::DiskReload, "디스크에서 다시 읽기", doc), sep(),
                  item(Command::Settings, "설정…    Ctrl+,"), sep(),
                  item(Command::Quit, "끝내기    Ctrl+Q")});
    const auto check = [&item](Command c, std::string label, bool on, bool enabled) {
        MenuItem i = item(c, std::move(label), enabled);
        i.kind = MenuItemKind::checkbox;
        i.checked = on;
        return i;
    };
    menu("편집", {item(Command::Find, "찾기    Ctrl+F", doc), item(Command::Replace, "바꾸기    Ctrl+H", doc), sep(),
                  item(Command::FindInProject, "프로젝트에서 찾기    Ctrl+Shift+F", proj),
                  item(Command::ReplaceInProject, "프로젝트에서 바꾸기    Ctrl+Shift+H", proj),
                  check(Command::SearchCase, "대소문자 구분", m_search.caseSensitive, proj), check(Command::SearchWord, "낱말 단위", m_search.wholeWord, proj),
                  sep(),
                  item(Command::Complete, "완성    Ctrl+Space", writable), item(Command::QuickFix, "빠른 수정    Ctrl+.", writable),
                  item(Command::Rename, "이름 바꾸기    F2", writable), sep(),
                  item(Command::FormatDocument, "서식 맞추기    Shift+Alt+F", formattable)});
    menu("이동", {item(Command::GoToFile, "파일로 가기…    Ctrl+P", proj), sep(), item(Command::Definition, "정의로 이동    F12", script), item(Command::References, "참조 찾기    Shift+F12", script)});
    menu("보기", {item(Command::ShowExplorer, "프로젝트 탐색기"), item(Command::ShowEditor, "편집기"), item(Command::ShowOutput, "출력"),
                  item(Command::ShowProblems, "문제"), item(Command::ShowReferences, "찾기 결과"), item(Command::ShowDebugger, "디버거"),
                  item(Command::ShowChanges, "변경 (Git)"), item(Command::GitRefresh, "Git 상태 새로 고침", proj && m_gitRun != nullptr), sep(),
                  item(Command::ShowPalette, "명령 팔레트    Ctrl+Shift+P"), check(Command::ToggleToolbar, "툴바", m_settings.toolbar(), true), sep(),
                  item(Command::ThemeDark, "테마: 어둡게"),
                  item(Command::ThemeLight, "테마: 밝게"), item(Command::ThemeHighContrast, "테마: 고대비")});
    const bool build = canBuild();
    const bool idle = !building();
    const bool runnable = build && m_runner && !m_runner->running();
    menu("빌드", {item(Command::Check, "프로젝트 검사    F7", build && idle), item(Command::Build, "빌드 (패키지)    Ctrl+Shift+B", build && idle), sep(),
                  item(Command::Run, "게임 실행    F5", runnable && !m_runPaths.clientExe.empty()),
                  item(Command::RunSession, std::format("테스트 세션 (서버 + 클라이언트 {})    Ctrl+F5", services::formatIdeRunConfig(m_runConfig)),
                       runnable && !m_runPaths.clientExe.empty() && !m_runPaths.serverExe.empty()),
                  item(Command::StopRun, "실행 중지    Shift+F5", m_runner && m_runner->running()),
                  item(Command::EditRunConfig, "실행 구성…"), sep(),
                  item(Command::ToggleBreakpoint, "중단점 놓기 · 빼기    F9", doc && m_editor->assist().enabled()),
                  item(Command::ShowDebugger, "디버거 (기록 재생)", build)});
    const bool repo = proj && m_git.repo && m_gitRun != nullptr && !m_gitOp.valid();
    const bool staged = std::ranges::any_of(m_git.entries, [](const services::IdeGitEntry& e) {
        return e.index != '.' && e.change != services::IdeGitChange::Untracked && e.change != services::IdeGitChange::Conflict;
    });
    menu("Git", {item(Command::ShowChanges, "변경"), item(Command::GitRefresh, "Git 상태 새로 고침", proj && m_gitRun != nullptr), sep(),
                 item(Command::GitStageAll, "모두 스테이지", repo && !m_git.entries.empty()), item(Command::GitCommit, "커밋…", repo && staged), sep(),
                 item(Command::ShowTerminal, "터미널"), item(Command::TerminalRun, "터미널: 명령 실행…    Ctrl+`", proj && m_term != nullptr),
                 item(Command::TerminalStop, "터미널: 중지", terminalRunning())});
    menu("도움말", {item(Command::About, "정보")});
    if (menus != m_menus) {
        m_menus = menus;
        (void)m_dock->setMenuBar(std::move(menus));
    }
    // 툴바 (ADR-0229) — 메뉴와 같은 명령 · 같은 켜짐 (누르면 메뉴와 같은 길 — takeMenuCommand). 안내 = 메뉴 이름 · 단축키
    std::vector<editor::gui::ToolbarItem> tools;
    if (m_settings.toolbar()) {
        const auto tool = [](Command c, std::string label, std::string hint, bool enabled) {
            editor::gui::ToolbarItem t;
            t.command_id = static_cast<u32>(c);
            t.label = std::move(label);
            t.hint = std::move(hint);
            t.enabled = enabled;
            return t;
        };
        const editor::gui::ToolbarItem bar;
        const bool clientOk = runnable && !m_runPaths.clientExe.empty();
        tools = {tool(Command::OpenFolder, "열기", "폴더 열기 · Ctrl+O", true),
                 tool(Command::Save, "저장", "저장 · Ctrl+S", doc),
                 tool(Command::SaveAll, "모두 저장", "모두 저장 · Ctrl+Shift+S", doc),
                 bar,
                 tool(Command::Check, "검사", "프로젝트 검사 · F7", build && idle),
                 tool(Command::Build, "빌드", "빌드 (패키지) · Ctrl+Shift+B", build && idle),
                 tool(Command::Run, "실행", "게임 실행 · F5", clientOk),
                 tool(Command::RunSession, "테스트 세션", std::format("테스트 세션 (서버 + 클라이언트 {}) · Ctrl+F5", services::formatIdeRunConfig(m_runConfig)),
                      clientOk && !m_runPaths.serverExe.empty()),
                 tool(Command::StopRun, "중지", "실행 중지 · Shift+F5", m_runner && m_runner->running()),
                 bar,
                 tool(Command::FindInProject, "찾기", "프로젝트에서 찾기 · Ctrl+Shift+F", proj),
                 tool(Command::ShowPalette, "명령", "명령 팔레트 · Ctrl+Shift+P", true),
                 tool(Command::Settings, "설정", "설정 · Ctrl+,", true)};
    }
    (void)m_dock->setToolbar(std::move(tools));
}

void IdeWorkspace::refreshTabs() {
    std::vector<IdeEditorPanel::Tab> tabs;
    std::optional<usize> active;
    for (usize i = 0; i < m_order.size(); ++i) {
        // 바깥 변경 (ADR-0232) — 디스크와 다른 채 둔 문서 · 지워진 파일
        const DiskState disk = diskState(m_order[i]);
        tabs.push_back({fileName(m_docs.rel(m_order[i])) + (disk == DiskState::Changed ? " (바깥 변경)" : disk == DiskState::Missing ? " (지워짐)" : ""),
                        dirty(m_order[i])});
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
    if (m_git.repo) { // Git (ADR-0237) — 가지 · 앞뒤 · 바뀐 파일 수
        left += "  ·  " + m_git.branch;
        if (m_git.ahead > 0 || m_git.behind > 0) {
            left += std::format(" ↑{} ↓{}", m_git.ahead, m_git.behind);
        }
        if (!m_git.entries.empty()) {
            left += std::format(" · 변경 {}", m_git.entries.size());
        }
    }
    if (building()) {
        left += "  ·  빌드 중";
    }
    if (m_runner && m_runner->running()) {
        const auto n = std::ranges::count_if(m_runner->processes(),
                                             [](const editor::services::TestProcess& p) { return p.state == editor::services::TestProcessState::Running; });
        left += std::format("  ·  실행 중 {}", n);
    }
    if (m_active) {
        const editor::gui::CodePos caret = m_editor->editor().buffer().selection().caret;
        const std::string_view line = m_editor->editor().buffer().line(caret.line);
        const usize col = utf8::length(line.substr(0, std::min(caret.byte, line.size()))) + 1;
        right = std::format("UTF-8    줄 {}, 칸 {}    {}", caret.line + 1, col, services::ideFileTypeName(m_docs.type(*m_active)));
        left += dirty(*m_active) ? "  ·  고친 것 있음" : "  ·  준비";
        if (const DiskState disk = diskState(*m_active); disk != DiskState::Same) {
            left += disk == DiskState::Changed ? "  ·  바깥에서 바뀜 (파일 › 디스크에서 다시 읽기)" : "  ·  디스크에서 지워짐 (저장하면 다시 만든다)";
        }
    } else {
        left += "  ·  준비";
    }
    m_status->setText(std::move(left), std::move(right));
}

Expected<const editor::gui::WorkspaceDraw*> IdeWorkspace::frame(gui::LayoutSize logical) {
    if (const auto id = m_dock->takeMenuCommand()) {
        dispatch(*id);
    }
    if (const auto id = std::exchange(m_paletteCommand, std::nullopt)) {
        dispatch(*id); // 팔레트가 고른 명령 — 메뉴와 같은 길 (팔레트는 이미 닫혔다)
    }
    if (const auto rel = std::exchange(m_paletteFile, std::nullopt)) {
        if (auto r = openFile(*rel); !r) {
            log(std::format("열지 못했다: {} ({})", *rel, r.error().describe()));
        }
    }
    if (m_diskChoice && !m_dock->menuOpen()) {
        m_diskChoice.reset(); // 고르지 않고 닫았다 (Esc · 밖 누르기) = 내 것 유지
    }
    if (m_project && (m_diskFull || m_now - m_lastDiskPoll >= kDiskPollInterval)) {
        checkDisk(); // 바깥 변경 (ADR-0232)
    }
    pumpGit(); // Git 상태 · 쓰기가 끝났으면 (ADR-0237 · 0239)
    pumpTerminal();
    if (m_link && m_now - m_lastLinkPoll >= kIdeLinkPollInterval) {
        pollIdeLink(); // Studio 의 요청 (ADR-0235)
    }
    // 스크립트 편집 도움 — 완성 · hover · 색인의 답, 입력이 멈췄으면 분석 (새 진단이면 문제 패널)
    const bool focused = m_dock->focusedPane() == kEditor && m_editor->editorFocused();
    if (m_editor->assist().frame(m_now, focused)) {
        showDiagnostics();
    }
    pumpRunner();   // 빌드 보고 · 끝난 프로세스 · 새 로그 줄
    pumpRecovery(); // 바뀐 저장 안 한 글 → 복구본
    if (m_debug->isOpen()) {
        m_debug->update(); // 멈췄으면 미뤄 둔 중단점 바꾸기 (패널이 보이지 않아도)
    }
    syncDebugMarks();
    refreshTabs();
    refreshStatus();
    refreshMenu();
    return m_dock->frame(logical);
}

std::string IdeWorkspace::title() const {
    std::string t = "GenesyraIDE";
    if (m_project) {
        t += " — " + m_project->name();
    }
    if (m_active) {
        t += " — " + fileName(m_docs.rel(*m_active)) + (dirty(*m_active) ? " ●" : "");
    }
    return t;
}

} // namespace sbx::ide::gui
