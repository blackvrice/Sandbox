#include "editor/gui/ProjectExplorerPanel.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

#include "core/asset/AssetDatabase.hpp"
#include "editor/gui/PanelKit.hpp"

namespace sbx::editor::gui {

namespace fs = std::filesystem;
using kit::fit;
using kit::kFont;
using kit::rc;
using services::ProjectFileEntry;
using services::ProjectFileKind;

namespace {

constexpr double kIndent = 14.0;
constexpr gui::KeyCode kF2 = 0x71;
constexpr gui::KeyCode kF10 = 0x79;

const char* kindTag(ProjectFileKind k) noexcept {
    switch (k) {
    case ProjectFileKind::Folder:
        return "";
    case ProjectFileKind::Script:
        return "TS";
    case ProjectFileKind::Image:
        return "IMG";
    case ProjectFileKind::Audio:
        return "SND";
    case ProjectFileKind::Json:
        return "{}";
    case ProjectFileKind::Other:
        return "·";
    }
    return "";
}

// "a/b/c.ts" → "a/b", 맨 위 항목 → 빈 글
std::string parentOf(std::string_view rel) {
    const usize slash = rel.rfind('/');
    return slash == std::string_view::npos ? std::string() : std::string(rel.substr(0, slash));
}

// 새 스크립트를 만들 수 있는 폴더 — content/<팩> · content/<팩>/scripts[/…] (ImGui 창의 canCreateScriptIn 과 같은 규칙)
bool scriptFolder(std::string_view rel) {
    if (!rel.starts_with("content/")) {
        return false;
    }
    const std::string_view rest = rel.substr(8);
    const usize slash = rest.find('/');
    if (slash == std::string_view::npos) {
        return !rest.empty();
    }
    const std::string_view inner = rest.substr(slash + 1);
    return inner == "scripts" || inner.starts_with("scripts/");
}

} // namespace

void ProjectExplorerPanel::setProject(const fs::path& dir) {
    if (dir == m_project) {
        return;
    }
    m_project = dir;
    m_stale = true;
    m_selected.clear();
    m_collapsed.clear();
    m_status.clear();
    m_statusError = false;
    if (m_askKind != Ask::None) {
        finishAsk(false);
    }
}

void ProjectExplorerPanel::setStatus(std::string text, bool error) {
    m_status = std::move(text);
    m_statusError = error;
}

void ProjectExplorerPanel::scanIfDue() {
    if (!m_stale && ++m_age < kRescanFrames) {
        return;
    }
    m_stale = false;
    m_age = 0;
    m_entries.clear();
    m_assetIds.clear();
    m_appliedFilter = "\x01"; // 줄을 다시 만든다 (옛 줄은 지운 m_entries 를 가리킨다 — 같은 layout 에서 rebuild)
    if (m_project.empty()) {
        return;
    }
    m_entries = services::listProjectFiles(m_project);
    const asset::AssetScan scan = asset::scanProjectAssets(m_project);
    for (const asset::AssetEntry& a : scan.assets) {
        m_assetIds[a.path] = a.id;
        for (const std::string& c : a.copies) {
            m_assetIds[c] = a.id;
        }
    }
}

void ProjectExplorerPanel::rebuild() {
    // 거르기 (서비스 — 맞는 것의 위 폴더도 남는다) → 접은 폴더 아래 빼기 (거르는 중에는 모두 편다)
    const std::string& query = m_filter.value();
    const std::vector<ProjectFileEntry> shown = services::filterProjectFiles(m_entries, query);
    std::vector<Line> lines;
    lines.reserve(shown.size());
    std::optional<u32> hideBelow; // 접은 폴더의 깊이 — 그보다 깊은 것은 숨긴다
    usize at = 0;
    for (const ProjectFileEntry& e : shown) {
        if (hideBelow && e.depth > *hideBelow) {
            continue;
        }
        hideBelow.reset();
        while (at < m_entries.size() && m_entries[at].rel != e.rel) { // shown 은 m_entries 의 차례를 지킨다
            ++at;
        }
        if (at >= m_entries.size()) {
            break;
        }
        Line l;
        l.entry = at;
        l.folder = e.kind == ProjectFileKind::Folder;
        l.collapsed = l.folder && query.empty() && m_collapsed.contains(e.rel);
        if (l.collapsed) {
            hideBelow = e.depth;
        }
        lines.push_back(l);
    }
    m_lines = std::move(lines);
    kit::setIndexKeys(m_list, m_keys, m_lines.size());
}

std::string ProjectExplorerPanel::lineText(usize line) const {
    if (line >= m_lines.size()) {
        return {};
    }
    const ProjectFileEntry& e = entryOf(line);
    if (m_lines[line].folder) {
        return std::format("{} {}", m_lines[line].collapsed ? "▸" : "▾", e.name);
    }
    return e.name;
}

std::optional<usize> ProjectExplorerPanel::lineOf(std::string_view rel) const {
    for (usize i = 0; i < m_lines.size(); ++i) {
        if (entryOf(i).rel == rel) {
            return i;
        }
    }
    return std::nullopt;
}

std::optional<gui::LayoutRect> ProjectExplorerPanel::rowBounds(usize line) const {
    if (line >= m_keys.size()) {
        return std::nullopt;
    }
    const gui::ListRange range = m_list.visibleRange();
    if (line < range.first || line >= range.past) {
        return std::nullopt;
    }
    const auto row = m_list.visibleRow(line);
    return row ? std::optional<gui::LayoutRect>(row->bounds) : std::nullopt;
}

bool ProjectExplorerPanel::insideList(double x, double y) const {
    return x >= m_listBounds.x && y >= m_listBounds.y && x < m_listBounds.x + m_listBounds.width && y < m_listBounds.y + m_listBounds.height;
}

std::optional<usize> ProjectExplorerPanel::rowAt(double x, double y) const {
    const auto row = m_list.hitTest({x - m_listBounds.x, y - m_listBounds.y});
    return row && row->index < m_lines.size() ? std::optional<usize>(row->index) : std::nullopt;
}

std::string ProjectExplorerPanel::dropFolderAt(double x, double y) const {
    if (const auto row = rowAt(x, y)) {
        const services::ProjectFileEntry& e = entryOf(*row);
        if (e.kind == services::ProjectFileKind::Folder) {
            return e.rel;
        }
        const usize slash = e.rel.rfind('/');
        return slash == std::string::npos ? std::string() : e.rel.substr(0, slash);
    }
    return "assets"; // 빈 곳 — 에셋 폴더 (장면에 놓기와 같은 곳)
}

bool ProjectExplorerPanel::editable(const std::string& rel) const {
    return !m_project.empty() && !services::checkProjectEdit(m_project, rel, true).has_value();
}

void ProjectExplorerPanel::filesChanged(const std::string& rel, const std::string& oldRel) {
    m_stale = true;
    WorkspaceIntent i = WorkspaceIntent::of(WorkspaceIntent::Kind::ProjectFilesChanged, rel);
    i.text = oldRel;
    if (const auto it = m_assetIds.find(oldRel.empty() ? rel : oldRel); it != m_assetIds.end()) {
        i.asset = it->second; // 에셋 하나를 옮겼다 — 앱이 스프라이트를 다시 올린다
    }
    m_ctx.intent = std::move(i);
}

void ProjectExplorerPanel::clickLine(usize line) {
    if (line >= m_lines.size()) {
        return;
    }
    m_selected = entryOf(line).rel;
    const u64 frame = m_host->stats().frames;
    if (m_lastClick == line && frame - m_lastClickFrame <= kDoubleClickFrames) {
        m_lastClick.reset();
        activate(line);
        return;
    }
    m_lastClick = line;
    m_lastClickFrame = frame;
}

void ProjectExplorerPanel::activate(usize line) {
    if (line >= m_lines.size()) {
        return;
    }
    const ProjectFileEntry& e = entryOf(line);
    m_selected = e.rel;
    if (m_lines[line].folder) {
        if (!m_filter.value().empty()) {
            return; // 거르는 중에는 모두 편다
        }
        if (!m_collapsed.erase(e.rel)) {
            m_collapsed.insert(e.rel);
        }
        rebuild();
        return;
    }
    // 파일 — 앱이 ImGui 창의 두 번 누르기와 같은 일 (.ts = 콘텐츠 패널의 스크립트, 그 밖은 알림)
    m_ctx.intent = WorkspaceIntent::of(WorkspaceIntent::Kind::OpenProjectFile, e.rel, static_cast<int>(e.kind));
}

void ProjectExplorerPanel::openContext(std::optional<usize> line) {
    if (m_project.empty()) {
        return;
    }
    std::vector<PanelMenuItem>& m = m_ctx.menu;
    m.clear();
    const auto item = [&m](std::string label, std::function<void()> run, bool enabled = true) {
        m.push_back(PanelMenuItem{std::move(label), std::move(run), enabled, false});
    };
    const auto separator = [&m] { m.push_back(PanelMenuItem{{}, {}, true, true}); };
    if (!line) { // 빈 곳 — 맨 위에 새 폴더
        item("새 폴더… (맨 위)", [this] { askNewFolder({}); });
        return;
    }
    const ProjectFileEntry e = entryOf(*line);
    m_selected = e.rel;
    const bool folder = e.kind == ProjectFileKind::Folder;
    const bool canEdit = editable(e.rel);
    if (folder) {
        item("새 폴더…", [this, rel = e.rel] { askNewFolder(rel); });
        if (scriptFolder(e.rel)) {
            item("새 스크립트…", [this, rel = e.rel] { askNewScript(rel); });
        }
    } else {
        item("열기", [this, l = *line] { activate(l); });
    }
    item("이름 바꾸기…    F2", [this, rel = e.rel] { askRename(rel); }, canEdit);
    item("복제", [this, rel = e.rel] { duplicate(rel); }, canEdit);
    item("휴지통으로…    Delete", [this, rel = e.rel] { confirmTrash(rel); }, canEdit);
    separator();
    item("경로 복사", [this, rel = e.rel] {
        const gui::TextEditCallbacks cb = m_host != nullptr ? m_host->editCallbacks({}) : gui::TextEditCallbacks{};
        if (cb.write_clipboard && cb.write_clipboard(rel)) {
            setStatus("경로를 복사했다: " + rel, false);
        } else {
            setStatus("클립보드를 쓸 수 없다", true);
        }
    });
}

void ProjectExplorerPanel::startAsk(Ask kind, std::string target, std::string label, std::string initial) {
    m_askKind = kind;
    m_askTarget = std::move(target);
    m_askLabel = std::move(label);
    m_status.clear();
    m_ask.setValue(std::move(initial));
    m_ask.setEnabled(true);
    m_ask.focusAll();
}

void ProjectExplorerPanel::askNewFolder(const std::string& parent) {
    startAsk(Ask::NewFolder, parent, std::format("새 폴더 이름 ({}) — Enter 만들기 · Esc 그만", parent.empty() ? "맨 위" : parent), "");
}

void ProjectExplorerPanel::askNewScript(const std::string& parent) {
    startAsk(Ask::NewScript, parent, std::format("새 스크립트 이름 ({} — 소문자 · 숫자 · _) — Enter 만들기 · Esc 그만", parent), "");
}

void ProjectExplorerPanel::askRename(const std::string& rel) {
    if (!editable(rel)) {
        setStatus(services::checkProjectEdit(m_project, rel, true).value_or("고칠 수 없는 경로"), true);
        return;
    }
    const usize slash = rel.rfind('/');
    startAsk(Ask::Rename, rel, std::format("새 이름 ({}) — Enter 바꾸기 · Esc 그만", rel),
             slash == std::string::npos ? rel : rel.substr(slash + 1));
}

void ProjectExplorerPanel::finishAsk(bool commit) {
    const Ask kind = std::exchange(m_askKind, Ask::None);
    const std::string target = std::exchange(m_askTarget, {});
    const std::string text = m_ask.value();
    m_askLabel.clear();
    m_ask.setValue({});
    if (m_host != nullptr) {
        (void)m_host->input().setFocus(m_listNode);
    }
    m_ask.setEnabled(false); // 숨은 칸 — Tab 이 닿지 않는다
    if (!commit || kind == Ask::None) {
        return;
    }
    switch (kind) {
    case Ask::NewFolder: {
        const auto r = services::createProjectFolder(m_project, target, text);
        if (!r) {
            setStatus(r.error().message, true);
            return;
        }
        setStatus("새 폴더: " + *r, false);
        m_selected = *r;
        m_collapsed.erase(target);
        filesChanged(*r, {});
        return;
    }
    case Ask::NewScript: {
        // 자리 · 이름 규칙은 서비스 (newScriptPath — 아직 만들지 않는다), 만들기 · 열기는 앱 (팩의 스크립트 id · 틀 — ImGui 창과 같다)
        const auto r = services::newScriptPath(m_project, target, text);
        if (!r) {
            setStatus(r.error().message, true);
            return;
        }
        m_selected = *r;
        m_stale = true;
        m_ctx.intent = WorkspaceIntent::of(WorkspaceIntent::Kind::NewScriptFile, *r);
        return;
    }
    case Ask::Rename: {
        const auto r = services::renameProjectEntry(m_project, target, text);
        if (!r) {
            setStatus(r.error().message, true);
            return;
        }
        setStatus(std::format("이름을 바꿨다: {} → {}", target, *r), false);
        m_selected = *r;
        filesChanged(*r, target);
        return;
    }
    case Ask::None:
        return;
    }
}

void ProjectExplorerPanel::duplicate(const std::string& rel) {
    const auto r = services::duplicateProjectEntry(m_project, rel);
    if (!r) {
        setStatus(r.error().message, true);
        return;
    }
    setStatus("복제했다: " + *r, false);
    m_selected = *r;
    filesChanged(*r, {});
}

void ProjectExplorerPanel::confirmTrash(const std::string& rel) {
    if (!editable(rel)) {
        setStatus(services::checkProjectEdit(m_project, rel, true).value_or("고칠 수 없는 경로"), true);
        return;
    }
    // 한 번 더 묻는다 (ImGui 창의 휴지통 창과 같은 고르기 — 참조가 있는 에셋은 서비스가 거절, 그래도면 [참조가 있어도])
    std::vector<PanelMenuItem>& m = m_ctx.menu;
    m.clear();
    m.push_back(PanelMenuItem{std::format("{} — 휴지통으로 (.sandbox/trash 에서 되살릴 수 있다)", rel), {}, false, false});
    m.push_back(PanelMenuItem{{}, {}, true, true});
    m.push_back(PanelMenuItem{"휴지통으로", [this, rel] { trash(rel, false); }, true, false});
    m.push_back(PanelMenuItem{"참조가 있어도 휴지통으로", [this, rel] { trash(rel, true); }, true, false});
    m.push_back(PanelMenuItem{"그만", [] {}, true, false});
}

void ProjectExplorerPanel::trash(const std::string& rel, bool force) {
    const auto r = services::trashProjectEntry(m_project, rel, force);
    if (!r) {
        setStatus(r.error().message, true);
        return;
    }
    setStatus(std::format("휴지통으로: {} → {}", rel, r->generic_string()), false);
    m_selected = parentOf(rel);
    filesChanged({}, rel);
}

void ProjectExplorerPanel::moveTo(const std::string& rel, const std::string& folder) {
    if (rel == folder || parentOf(rel) == folder) {
        return; // 그 자리 그대로
    }
    const auto r = services::moveProjectEntry(m_project, rel, folder);
    if (!r) {
        setStatus(r.error().message, true);
        m_stale = true;
        return;
    }
    setStatus(std::format("옮겼다: {} → {}", rel, *r), false);
    m_selected = *r;
    m_collapsed.erase(folder);
    filesChanged(*r, rel);
}

gui::EventReply ProjectExplorerPanel::listEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    if (const auto* p = std::get_if<gui::PointerEvent>(&ev.input)) {
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::secondary) {
            (void)m_host->input().setFocus(m_listNode);
            openContext(rowAt(p->x, p->y));
            return {true, true};
        }
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::primary) {
            (void)m_host->input().setFocus(m_listNode);
            m_press = rowAt(p->x, p->y);
            m_pressAt = {p->x, p->y};
            if (m_press) {
                // 줄을 누르면 놓을 때까지 이 목록이 포인터를 쥔다 — 목록 밖 (다른 패널) 에 놓는 끌기도 여기서 끝난다 (UI-R3-10)
                (void)m_host->input().capturePointer(p->pointer, m_listNode);
                clickLine(*m_press);
            }
            return {true, true};
        }
        if (p->action == gui::PointerAction::move && m_press && !m_dragging &&
            std::abs(p->x - m_pressAt.x) + std::abs(p->y - m_pressAt.y) > kDragThreshold && editable(entryOf(*m_press).rel)) {
            m_dragging = true; // 끌기 시작 (지킴 경로는 끌지 않는다)
            m_lastClick.reset();
        }
        if (p->action == gui::PointerAction::move && m_dragging) {
            m_outside = !insideList(p->x, p->y);
            const std::optional<usize> at = m_outside ? std::nullopt : rowAt(p->x, p->y);
            m_dropLine = at && m_lines[*at].folder ? at : std::nullopt; // 폴더 줄만 — 파일 줄 · 빈 곳 = 맨 위
            return {true, true};
        }
        if (p->action == gui::PointerAction::up && p->button == gui::PointerButton::primary) {
            (void)m_host->input().releasePointer(p->pointer);
            if (m_dragging && m_press) {
                const std::string from = entryOf(*m_press).rel;
                if (!insideList(p->x, p->y)) {
                    // 목록 밖 — 작업 공간이 놓은 패널을 찾는다 (장면 = 그림의 개체, UI 디자이너 = image 의 material)
                    WorkspaceIntent i = WorkspaceIntent::of(WorkspaceIntent::Kind::DropProjectFile, from);
                    if (const auto it = m_assetIds.find(from); it != m_assetIds.end()) {
                        i.asset = it->second;
                    }
                    i.at = {p->x, p->y};
                    m_ctx.intent = std::move(i);
                } else if (const std::optional<usize> at = rowAt(p->x, p->y); !at || m_lines[*at].folder) {
                    moveTo(from, at ? entryOf(*at).rel : std::string()); // 자기 아래 · 같은 자리는 서비스 · moveTo 가 거절
                }
            }
            m_dragging = false;
            m_outside = false;
            m_dropLine.reset();
            m_press.reset();
            return {true, true};
        }
        if (p->action == gui::PointerAction::cancel) { // 창을 떠났다 — 끌기를 버린다
            m_dragging = false;
            m_outside = false;
            m_dropLine.reset();
            m_press.reset();
            return {true, true};
        }
        return {};
    }
    const auto* k = std::get_if<gui::KeyEvent>(&ev.input);
    if (k == nullptr || k->action != gui::KeyAction::down) {
        return {};
    }
    const bool plain = k->chord.modifiers == gui::KeyModifiers::none;
    if (m_dragging && plain && k->chord.key == gui::escape_key) {
        (void)m_host->input().cancelPointers();
        m_dragging = false; // 끌기 그만
        m_outside = false;
        m_dropLine.reset();
        m_press.reset();
        return {true, true};
    }
    const std::optional<usize> cur = lineOf(m_selected);
    if (plain && (k->chord.key == gui::up_key || k->chord.key == gui::down_key) && !m_lines.empty()) {
        const bool up = k->chord.key == gui::up_key;
        usize at = cur.value_or(up ? m_lines.size() : static_cast<usize>(-1));
        at = up ? (at == 0 ? 0 : at - 1) : std::min(at + 1, m_lines.size() - 1);
        m_selected = entryOf(at).rel;
        (void)m_list.reveal(m_keys[at]);
        return {true, true};
    }
    if (plain && k->chord.key == gui::enter_key && cur) {
        activate(*cur);
        return {true, true};
    }
    if (plain && k->chord.key == kF2 && cur) {
        askRename(m_selected);
        return {true, true};
    }
    if (plain && k->chord.key == gui::delete_key && cur) {
        confirmTrash(m_selected);
        return {true, true};
    }
    if (k->chord.key == kF10 && k->chord.modifiers == gui::KeyModifiers::shift) {
        openContext(cur); // 키보드로 맥락 메뉴 (고른 줄)
        return {true, true};
    }
    return {};
}

Expected<void> ProjectExplorerPanel::mount(uihost::UiHost& host) {
    m_host = &host;
    // 뿌리 · 거르기 · 상태 · 묻는 칸 · 목록
    const std::array<gui::ComponentSpec, 5> specs{
        {{std::nullopt, 1, 0, true}, {0, 2, 1, true}, {0, 3, 2, true}, {0, 2, 3, true}, {0, 6, 4, true}}};
    auto h = kit::commitTree(host, specs);
    if (!h) {
        return std::unexpected(h.error());
    }
    m_root = (*h)[0];
    m_statusNode = (*h)[2];
    m_askNode = (*h)[3];
    m_listNode = (*h)[4];
    if (auto r = m_filter.mount(host, (*h)[1]); !r) {
        return r;
    }
    const auto askKeys = [this](const gui::KeyEvent& k) {
        if (k.action != gui::KeyAction::down || k.chord.modifiers != gui::KeyModifiers::none) {
            return false;
        }
        if (k.chord.key == gui::enter_key) {
            finishAsk(true);
            return true;
        }
        if (k.chord.key == gui::escape_key) {
            finishAsk(false);
            return true;
        }
        return false;
    };
    if (auto r = m_ask.mount(host, m_askNode, {}, askKeys); !r) {
        return r;
    }
    m_ask.setEnabled(false);
    (void)host.input().setFocusable(m_listNode, true);
    (void)host.input().setHandler(m_listNode, [this](const gui::RoutedEvent& ev) { return listEvent(ev); });
    (void)host.setWheelHandler(m_listNode, [this](f32, f32 dy) {
        (void)m_list.scrollBy(-static_cast<double>(dy) * kRowHeight * 3.0);
        return true;
    });
    return {};
}

Expected<void> ProjectExplorerPanel::layout(uihost::UiHost& host, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) {
    scanIfDue();
    if (m_filter.value() != m_appliedFilter) {
        m_appliedFilter = m_filter.value();
        rebuild();
    }
    const gui::LayoutSize vp = host.viewport();
    const double inner = fit(vp.width - 16);
    gui::LayoutNode root;
    root.component = m_root;
    root.style.kind = gui::LayoutKind::column;
    root.style.padding = {8, 8, 8, 8};
    root.style.gap = 6;
    out.push_back(root);
    const bool ask = m_askKind != Ask::None;
    const std::array<std::pair<gui::ComponentHandle, double>, 3> top{
        {{m_filter.handle(), 28}, {m_statusNode, 16}, {m_askNode, ask ? 26.0 : 0.0}}};
    for (const auto& [node, hgt] : top) {
        gui::LayoutNode n;
        n.component = node;
        n.style.preferred_width = inner;
        n.style.preferred_height = hgt;
        out.push_back(n);
    }
    gui::LayoutNode list;
    list.component = m_listNode;
    list.style.preferred_width = inner;
    list.style.preferred_height = fit(vp.height - 16 - 28 - 16 - (ask ? 26.0 + 6 : 0.0) - 18);
    out.push_back(list);
    return {};
}

Expected<void> ProjectExplorerPanel::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const services::StudioColors& c = services::studioColors(m_ctx.theme);
    const auto focusR = host.input().focus();
    const std::optional<gui::ComponentHandle> focus = focusR ? *focusR : std::nullopt;
    for (const gui::LayoutBox& box : frame.boxes()) {
        const double w = box.bounds.width;
        const double h = box.bounds.height;
        if (box.component == m_root) {
            out.add(box.component, {gui::FillRect{{0, 0, w, h}, rc(c.surface)}});
        } else if (box.component == m_filter.handle()) {
            m_filter.paint(host, box, focus && *focus == box.component, c, out);
        } else if (box.component == m_statusNode) {
            const bool asking = m_askKind != Ask::None;
            const std::string text = m_dragging && m_outside
                                         ? std::string("목록 밖 — 장면에 놓으면 그림의 개체, UI 디자이너에 놓으면 고른 image 의 그림")
                                     : asking            ? m_askLabel
                                     : !m_status.empty() ? m_status
                                     : m_project.empty() ? std::string("프로젝트가 열려 있지 않다")
                                                         : std::format("파일 · 폴더 {} — 오른쪽 누르기 = 메뉴, 폴더에 끌어 놓기 = 옮기기",
                                                                       m_entries.size());
            out.add(box.component,
                    {gui::DrawText{{0, 0, w, h}, kFont, 12.5, text, !asking && m_statusError ? rc(c.error) : rc(c.muted)}}, true);
        } else if (box.component == m_askNode) {
            if (m_askKind != Ask::None && h > 0) {
                m_ask.paint(host, box, focus && *focus == box.component, c, out);
            }
        } else if (box.component == m_listNode) {
            m_listBounds = box.bounds;
            (void)m_list.resize({w, h}, kRowHeight);
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
            const bool listFocused = focus && *focus == m_listNode;
            const gui::ListRange range = m_list.visibleRange();
            for (usize i = range.first; i < range.past; ++i) {
                const auto row = m_list.visibleRow(i);
                if (!row || row->index >= m_lines.size()) {
                    continue;
                }
                const usize index = row->index;
                const ProjectFileEntry& e = entryOf(index);
                const gui::LayoutRect b = row->bounds;
                if (m_dragging && m_dropLine == index) {
                    d.push_back(gui::FillRect{b, rc(c.accent, 70)}); // 놓을 폴더
                } else if (e.rel == m_selected) {
                    d.push_back(gui::FillRect{b, listFocused ? rc(c.header) : rc(c.elevated)});
                }
                const double x = b.x + 6 + kIndent * e.depth;
                const char* tag = kindTag(e.kind);
                const double tagW = *tag != '\0' ? 30.0 : 0.0;
                d.push_back(gui::DrawText{{x, b.y + 2, fit(b.x + b.width - x - 6 - tagW), 16}, kFont, 12.5, lineText(index),
                                          m_lines[index].folder ? rc(c.accent) : rc(c.text)});
                if (tagW > 0) {
                    d.push_back(gui::DrawText{{b.x + b.width - tagW - 4, b.y + 3, tagW, 14}, kFont, 11.0, tag, rc(c.muted)});
                }
            }
            if (m_dragging && !m_dropLine) {
                d.push_back(gui::FillRect{{0, 0, w, 2}, rc(c.accent)}); // 빈 곳 = 맨 위로
            }
            if (m_lines.empty()) {
                d.push_back(gui::DrawText{{8, 8, fit(w - 16), 18}, kFont, 13.0,
                                          m_project.empty() ? "프로젝트를 열면 파일 트리" : "맞는 파일이 없다", rc(c.muted)});
            }
            out.add(box.component, std::move(d), true);
        }
    }
    return {};
}

} // namespace sbx::editor::gui
