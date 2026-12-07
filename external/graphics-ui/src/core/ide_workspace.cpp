#include <graphics-ui/core/ide_workspace.hpp>

#include <algorithm>
#include <array>

namespace graphics_ui::core {

namespace {

constexpr DockPaneId pane_explorer = 1;
constexpr DockPaneId pane_editor = 2;
constexpr DockPaneId pane_inspector = 3;
constexpr DockPaneId pane_output = 4;

[[nodiscard]] bool isValidPath(std::string_view path) noexcept {
    if (path.empty() || path.size() > 1024) return false;
    for (const char ch : path) {
        if (static_cast<unsigned char>(ch) < 0x20) return false;
    }
    return true;
}

[[nodiscard]] std::string extractFileName(std::string_view path) {
    const auto slash = path.find_last_of("/\\");
    if (slash == std::string_view::npos || slash + 1 >= path.size()) return std::string(path);
    return std::string(path.substr(slash + 1));
}

[[nodiscard]] bool endsWithCaseInsensitive(std::string_view text, std::string_view suffix) noexcept {
    if (text.size() < suffix.size()) return false;
    const auto start = text.size() - suffix.size();
    for (std::size_t i = 0; i < suffix.size(); ++i) {
        char a = text[start + i];
        char b = suffix[i];
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

} // namespace

IdeDocumentLanguage IdeWorkspaceShell::inferLanguage(std::string_view path) noexcept {
    if (endsWithCaseInsensitive(path, ".cpp") || endsWithCaseInsensitive(path, ".hpp") ||
        endsWithCaseInsensitive(path, ".cc") || endsWithCaseInsensitive(path, ".h")) {
        return IdeDocumentLanguage::cpp;
    }
    if (endsWithCaseInsensitive(path, ".gxml")) return IdeDocumentLanguage::gxml;
    if (endsWithCaseInsensitive(path, ".gcss")) return IdeDocumentLanguage::gcss;
    if (endsWithCaseInsensitive(path, ".json")) return IdeDocumentLanguage::json;
    if (endsWithCaseInsensitive(path, "CMakeLists.txt") || endsWithCaseInsensitive(path, ".cmake")) {
        return IdeDocumentLanguage::cmake;
    }
    return IdeDocumentLanguage::plain_text;
}

IdeWorkspaceShell::IdeWorkspaceShell(
    std::thread::id owner,
    std::unique_ptr<DockLayout> dock,
    std::unique_ptr<TabControlModel> tabs,
    std::unique_ptr<CommandRegistry> commands,
    std::unique_ptr<StatusBarModel> status_bar) noexcept
    : owner_thread_(owner),
      dock_(std::move(dock)),
      tabs_(std::move(tabs)),
      commands_(std::move(commands)),
      status_bar_(std::move(status_bar)) {}

Result<std::unique_ptr<IdeWorkspaceShell>> IdeWorkspaceShell::create() {
    const std::array<DockPaneId, 4> pane_ids{pane_explorer, pane_editor, pane_inspector, pane_output};
    auto dock_res = DockLayout::create(pane_ids);
    if (!dock_res) return std::unexpected(dock_res.error());
    auto tabs_res = TabControlModel::create();
    if (!tabs_res) return std::unexpected(tabs_res.error());
    auto cmd_res = CommandRegistry::create();
    if (!cmd_res) return std::unexpected(cmd_res.error());

    const std::array<StatusSegmentSpec, 2> initial_segments{{
        {1, "Start Screen", StatusAlignment::left, 64.0, 140.0, 10},
        {2, "Docs: 0", StatusAlignment::right, 64.0, 120.0, 5},
    }};
    auto status_res = StatusBarModel::create(initial_segments);
    if (!status_res) return std::unexpected(status_res.error());

    // 기본 IDE 4-패널 도킹 레이아웃 초기화(explorer / editor / inspector / output)
    if (const auto r = (*dock_res)->dock(pane_explorer, pane_editor, DockSide::left); !r) return std::unexpected(r.error());
    if (const auto r = (*dock_res)->dock(pane_inspector, pane_editor, DockSide::right); !r) return std::unexpected(r.error());
    if (const auto r = (*dock_res)->dock(pane_output, pane_editor, DockSide::bottom); !r) return std::unexpected(r.error());

    // 기본 IDE 셸 커맨드 등록
    const std::array<CommandSpec, 4> default_commands{{
        {1, "Open Project", {}, true, false, false},
        {2, "Save", {}, false, false, false},
        {3, "Save All", {}, false, false, false},
        {4, "Close Project", {}, false, false, false},
    }};
    for (const auto& cmd : default_commands) {
        if (const auto r = (*cmd_res)->registerCommand(cmd); !r) return std::unexpected(r.error());
    }

    try {
        auto shell = std::unique_ptr<IdeWorkspaceShell>(new IdeWorkspaceShell(
            std::this_thread::get_id(),
            std::move(*dock_res),
            std::move(*tabs_res),
            std::move(*cmd_res),
            std::move(*status_res)));
        shell->refreshStatusBar();
        return shell;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> IdeWorkspaceShell::checkOwner() const noexcept {
    if (std::this_thread::get_id() != owner_thread_) return std::unexpected(ErrorCode::wrong_thread);
    return {};
}

std::vector<TabId> IdeWorkspaceShell::collectUnsavedTabs() const {
    std::vector<TabId> unsaved;
    for (const auto& doc : open_docs_) {
        if (doc.document->revision() != doc.saved_revision) {
            unsaved.push_back(doc.tab_id);
        }
    }
    return unsaved;
}

void IdeWorkspaceShell::recordRecentProject(const IdeRecentProject& project) {
    recent_projects_.erase(
        std::remove_if(recent_projects_.begin(), recent_projects_.end(),
            [&](const IdeRecentProject& existing) { return existing.root_path == project.root_path; }),
        recent_projects_.end());
    recent_projects_.insert(recent_projects_.begin(), project);
    if (recent_projects_.size() > max_recent_projects) {
        recent_projects_.resize(max_recent_projects);
    }
}

void IdeWorkspaceShell::refreshStatusBar() {
    const auto unsaved = collectUnsavedTabs();
    const bool has_project = active_project_.has_value();
    const bool has_dirty = !unsaved.empty();
    (void)commands_->setEnabled(2, !open_docs_.empty());
    (void)commands_->setEnabled(3, has_dirty);
    (void)commands_->setEnabled(4, has_project);

    std::string mode_label = has_project ? ("Project: " + active_project_->name) : "Start Screen";
    std::string docs_label = "Docs: " + std::to_string(open_docs_.size()) +
        (has_dirty ? (" (" + std::to_string(unsaved.size()) + " unsaved)") : "");
    const std::array<StatusSegmentSpec, 2> segments{{
        {1, std::move(mode_label), StatusAlignment::left, 64.0, 140.0, 10},
        {2, std::move(docs_label), StatusAlignment::right, 64.0, 120.0, 5},
    }};
    if (auto updated = StatusBarModel::create(segments); updated) {
        status_bar_ = std::move(*updated);
    }
}

void IdeWorkspaceShell::clearOpenDocuments() {
    for (const auto& doc : open_docs_) {
        (void)tabs_->requestCloseTab(doc.tab_id);
    }
    open_docs_.clear();
}

Result<IdeCloseDecision> IdeWorkspaceShell::openProject(IdeProjectSpec spec, bool force) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!isValidPath(spec.name) || !isValidPath(spec.root_path)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& file : spec.files) {
        if (!isValidPath(file.path)) return std::unexpected(ErrorCode::invalid_argument);
    }

    const auto unsaved = collectUnsavedTabs();
    if (!unsaved.empty() && !force) {
        return IdeCloseDecision{false, unsaved};
    }

    clearOpenDocuments();
    project_files_ = std::move(spec.files);
    active_project_ = IdeRecentProject{spec.name, spec.root_path};
    recordRecentProject(*active_project_);
    mode_ = IdeShellMode::workspace;
    refreshStatusBar();
    return IdeCloseDecision{true, {}};
}

Result<IdeCloseDecision> IdeWorkspaceShell::closeProject(bool force) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    const auto unsaved = collectUnsavedTabs();
    if (!unsaved.empty() && !force) {
        return IdeCloseDecision{false, unsaved};
    }
    clearOpenDocuments();
    project_files_.clear();
    active_project_.reset();
    mode_ = IdeShellMode::start_screen;
    refreshStatusBar();
    return IdeCloseDecision{true, {}};
}

Result<void> IdeWorkspaceShell::addProjectFile(IdeFileEntry entry) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (mode_ != IdeShellMode::workspace) return std::unexpected(ErrorCode::invalid_argument);
    if (!isValidPath(entry.path)) return std::unexpected(ErrorCode::invalid_argument);
    const auto dup = std::ranges::find(project_files_, entry.path, &IdeFileEntry::path);
    if (dup != project_files_.end()) return std::unexpected(ErrorCode::invalid_argument);
    if (!entry.is_directory && entry.language == IdeDocumentLanguage::plain_text) {
        entry.language = inferLanguage(entry.path);
    }
    project_files_.push_back(std::move(entry));
    return {};
}

Result<TabId> IdeWorkspaceShell::openDocument(std::string_view path, std::string_view utf8_content) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!isValidPath(path)) return std::unexpected(ErrorCode::invalid_argument);

    // 이미 열려 있는 문서면 중복 탭 없이 기존 탭을 활성화한다.
    for (const auto& existing : open_docs_) {
        if (existing.path == path) {
            if (const auto act = tabs_->selectTab(existing.tab_id); !act) return std::unexpected(act.error());
            return existing.tab_id;
        }
    }
    if (open_docs_.size() >= max_open_documents) return std::unexpected(ErrorCode::limit_exceeded);

    auto doc_res = TextDocument::create(utf8_content);
    if (!doc_res) return std::unexpected(doc_res.error());

    const TabId tab_id = next_tab_id_++;
    TabItem tab_item;
    tab_item.id = tab_id;
    tab_item.title = extractFileName(path);
    tab_item.closable = true;
    tab_item.dirty = false;
    tab_item.pinned = false;
    if (const auto added = tabs_->addTab(std::move(tab_item), true); !added) {
        return std::unexpected(added.error());
    }

    const auto rev = (*doc_res)->revision();
    open_docs_.push_back(OpenDocument{
        tab_id,
        std::string(path),
        inferLanguage(path),
        std::move(*doc_res),
        rev,
    });
    refreshStatusBar();
    return tab_id;
}

Result<TextDocumentEditResult> IdeWorkspaceShell::editDocument(
    TabId tab_id, std::uint64_t expected_revision, const TextDocumentEdit& edit) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    const auto it = std::ranges::find(open_docs_, tab_id, &OpenDocument::tab_id);
    if (it == open_docs_.end()) return std::unexpected(ErrorCode::stale_handle);

    const auto applied = it->document->applyEdit(expected_revision, edit);
    if (!applied) return std::unexpected(applied.error());

    const bool dirty = it->document->revision() != it->saved_revision;
    (void)tabs_->setDirty(tab_id, dirty);
    refreshStatusBar();
    return applied;
}

Result<void> IdeWorkspaceShell::saveDocument(TabId tab_id, const SaveWriter& writer) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!writer) return std::unexpected(ErrorCode::invalid_argument);
    const auto it = std::ranges::find(open_docs_, tab_id, &OpenDocument::tab_id);
    if (it == open_docs_.end()) return std::unexpected(ErrorCode::stale_handle);

    const auto text = it->document->fullText();
    if (!text) return std::unexpected(text.error());
    // 저장 콜백이 실패하면 dirty 상태와 saved_revision을 그대로 보존한다.
    if (const auto written = writer(it->path, *text); !written) {
        return std::unexpected(written.error());
    }
    it->saved_revision = it->document->revision();
    (void)tabs_->setDirty(tab_id, false);
    refreshStatusBar();
    return {};
}

Result<void> IdeWorkspaceShell::saveAll(const SaveWriter& writer) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    if (!writer) return std::unexpected(ErrorCode::invalid_argument);
    for (auto& doc : open_docs_) {
        if (doc.document->revision() == doc.saved_revision) continue;
        if (const auto saved = saveDocument(doc.tab_id, writer); !saved) {
            return std::unexpected(saved.error());
        }
    }
    return {};
}

Result<IdeCloseDecision> IdeWorkspaceShell::requestCloseDocument(TabId tab_id, bool force) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    const auto it = std::ranges::find(open_docs_, tab_id, &OpenDocument::tab_id);
    if (it == open_docs_.end()) return std::unexpected(ErrorCode::stale_handle);

    const bool dirty = it->document->revision() != it->saved_revision;
    if (dirty && !force) {
        return IdeCloseDecision{false, {tab_id}};
    }
    (void)tabs_->requestCloseTab(tab_id);
    open_docs_.erase(it);
    refreshStatusBar();
    return IdeCloseDecision{true, {}};
}

Result<IdeCloseDecision> IdeWorkspaceShell::requestExit(bool force) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    const auto unsaved = collectUnsavedTabs();
    if (!unsaved.empty() && !force) {
        return IdeCloseDecision{false, unsaved};
    }
    clearOpenDocuments();
    project_files_.clear();
    active_project_.reset();
    mode_ = IdeShellMode::start_screen;
    refreshStatusBar();
    return IdeCloseDecision{true, {}};
}

Result<void> IdeWorkspaceShell::activateDocument(TabId tab_id) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    const auto it = std::ranges::find(open_docs_, tab_id, &OpenDocument::tab_id);
    if (it == open_docs_.end()) return std::unexpected(ErrorCode::stale_handle);
    return tabs_->selectTab(tab_id);
}

Result<std::optional<TabId>> IdeWorkspaceShell::activeDocument() const noexcept {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    return tabs_->activeTab();
}

Result<IdeOpenDocumentInfo> IdeWorkspaceShell::documentInfo(TabId tab_id) const {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    const auto it = std::ranges::find(open_docs_, tab_id, &OpenDocument::tab_id);
    if (it == open_docs_.end()) return std::unexpected(ErrorCode::stale_handle);
    const auto rev = it->document->revision();
    return IdeOpenDocumentInfo{
        it->tab_id,
        it->path,
        it->language,
        rev,
        it->saved_revision,
        rev != it->saved_revision,
    };
}

Result<std::string> IdeWorkspaceShell::documentText(TabId tab_id) const {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    const auto it = std::ranges::find(open_docs_, tab_id, &OpenDocument::tab_id);
    if (it == open_docs_.end()) return std::unexpected(ErrorCode::stale_handle);
    return it->document->fullText();
}

Result<std::vector<IdeOpenDocumentInfo>> IdeWorkspaceShell::openDocuments() const {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    std::vector<IdeOpenDocumentInfo> out;
    out.reserve(open_docs_.size());
    for (const auto& doc : open_docs_) {
        const auto rev = doc.document->revision();
        out.push_back(IdeOpenDocumentInfo{
            doc.tab_id,
            doc.path,
            doc.language,
            rev,
            doc.saved_revision,
            rev != doc.saved_revision,
        });
    }
    return out;
}

Result<std::vector<std::byte>> IdeWorkspaceShell::saveDockState() const {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    return dock_->save();
}

Result<void> IdeWorkspaceShell::restoreDockState(std::span<const std::byte> bytes) {
    if (const auto ok = checkOwner(); !ok) return std::unexpected(ok.error());
    return dock_->restore(bytes);
}

} // namespace graphics_ui::core
