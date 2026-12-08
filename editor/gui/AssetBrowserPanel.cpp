#include "editor/gui/AssetBrowserPanel.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

#include "core/asset/AssetDatabase.hpp"
#include "editor/gui/PanelKit.hpp"
#include "editor/services/AssetBrowse.hpp"
#include "uihost/GuiImageStore.hpp"

namespace sbx::editor::gui {

namespace fs = std::filesystem;
using kit::fit;
using kit::kFont;
using kit::rc;

namespace {

constexpr double kBar = 28.0;
constexpr double kStatus = 16.0;
constexpr double kDetailLines = 4.0; // 머리 · 쓰는 곳 3 줄
constexpr double kLine = 17.0;
constexpr usize kUsesShown = 3;

// 저장소 열쇠 — 경로 (내용이 바뀌면 sha 가 판)
std::string thumbKey(std::string_view path) {
    return std::format("asset:{}", path);
}

bool isPng(std::string_view path) {
    if (path.size() < 4) {
        return false;
    }
    std::string ext(path.substr(path.size() - 4));
    std::ranges::transform(ext, ext.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
    return ext == ".png";
}

std::string sizeText(u64 bytes) {
    return std::format("{:.1f} KB", static_cast<double>(bytes) / 1024.0);
}

} // namespace

void AssetBrowserPanel::setProject(const fs::path& dir) {
    if (dir == m_project) {
        return;
    }
    m_project = dir;
    m_stale = true;
    m_selected.clear();
    m_moveTo.setValue({});
    m_status.clear();
    m_statusError = false;
}

void AssetBrowserPanel::setStatus(std::string text, bool error) {
    m_status = std::move(text);
    m_statusError = error;
}

void AssetBrowserPanel::scanIfDue() {
    if (!m_stale && ++m_age < kRescanFrames) {
        return;
    }
    m_stale = false;
    m_age = 0;
    m_appliedFilter = "\x01"; // 줄을 다시 만든다 (옛 줄은 지운 m_scan 을 가리킨다)
    m_scan = {};
    m_refs.clear();
    if (!m_project.empty()) {
        m_scan = asset::scanProjectAssets(m_project);
        m_refs = asset::findAssetReferences(m_project, m_scan);
    }
    if (!m_selected.empty() && selectedEntry() == nullptr) {
        m_selected.clear(); // 밖에서 지웠다 · 옮겼다
    }
}

void AssetBrowserPanel::refilter() {
    m_shown = services::filterAssets(m_scan, m_filter.value());
    m_keys.clear(); // 줄 수가 같아도 다른 에셋일 수 있다 — 다시 건다
    kit::setIndexKeys(m_list, m_keys, m_shown.size());
}

const asset::AssetEntry* AssetBrowserPanel::selectedEntry() const {
    for (const asset::AssetEntry& e : m_scan.assets) {
        if (e.path == m_selected) {
            return &e;
        }
    }
    return nullptr;
}

usize AssetBrowserPanel::referencesOf(std::string_view path) const {
    return services::countReferences(m_refs, path);
}

graphics_ui::core::ImageHandle AssetBrowserPanel::thumbnailOf(std::string_view path) const {
    if (m_ctx.images == nullptr) {
        return {};
    }
    const uihost::GuiImage* img = m_ctx.images->find(thumbKey(path));
    return img != nullptr ? img->handle : graphics_ui::core::ImageHandle{};
}

std::optional<gui::LayoutRect> AssetBrowserPanel::rowBounds(usize line) const {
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

bool AssetBrowserPanel::insideList(double x, double y) const {
    return x >= m_listBounds.x && y >= m_listBounds.y && x < m_listBounds.x + m_listBounds.width && y < m_listBounds.y + m_listBounds.height;
}

std::optional<usize> AssetBrowserPanel::rowAt(double x, double y) const {
    const auto row = m_list.hitTest({x - m_listBounds.x, y - m_listBounds.y});
    return row && row->index < m_shown.size() ? std::optional<usize>(row->index) : std::nullopt;
}

void AssetBrowserPanel::select(const std::string& path) {
    if (path != m_selected) {
        m_selected = path;
        m_moveTo.setValue(path);
    }
}

void AssetBrowserPanel::changed(const std::string& path, const std::string& oldPath, const std::string& id) {
    m_stale = true;
    WorkspaceIntent i = WorkspaceIntent::of(WorkspaceIntent::Kind::ProjectFilesChanged, path);
    i.text = oldPath;
    i.asset = id;
    m_ctx.intent = std::move(i);
}

void AssetBrowserPanel::importMissing() {
    if (m_project.empty()) {
        return;
    }
    const auto r = asset::importAssets(m_project);
    if (r) {
        setStatus(std::format("{} 개에 id 를 붙였다 (.meta)", *r), false);
    } else {
        setStatus(r.error().describe(), true);
    }
    changed({}, {}, {});
}

void AssetBrowserPanel::moveSelected(const std::string& to) {
    const asset::AssetEntry* sel = selectedEntry();
    if (sel == nullptr || to.empty() || to == sel->path) {
        return;
    }
    const std::string id = sel->id;
    const auto r = asset::moveAsset(m_project, sel->path, to);
    if (!r) {
        setStatus(r.error().describe(), true);
        m_stale = true;
        return;
    }
    setStatus(std::format("옮겼다 — 경로 참조 {} 개를 고쳤다", r->rewritten), false);
    m_selected = r->to;
    m_moveTo.setValue(r->to);
    changed(r->to, r->from, id); // 앱이 그 에셋의 스프라이트를 다시 올린다 (ImGui 창의 AssetChange 와 같다)
}

void AssetBrowserPanel::reloadSelected() {
    const asset::AssetEntry* sel = selectedEntry();
    if (sel == nullptr) {
        return;
    }
    setStatus("다시 올린다", false);
    changed(sel->path, {}, sel->id); // Hot Reload — 원본을 밖에서 고친 뒤
}

void AssetBrowserPanel::deleteSelected(bool force) {
    const asset::AssetEntry* sel = selectedEntry();
    if (sel == nullptr) {
        return;
    }
    const std::string path = sel->path;
    const auto r = asset::deleteAsset(m_project, path, force);
    if (!r) {
        setStatus(r.error().describe(), true);
        return;
    }
    setStatus(std::format("휴지통으로 옮겼다 — {}", r->trashed.generic_string()), false);
    if (m_ctx.images != nullptr) {
        m_ctx.images->remove(thumbKey(path));
    }
    m_selected.clear();
    m_moveTo.setValue({});
    changed({}, path, {});
}

void AssetBrowserPanel::confirmDelete(usize uses) {
    // 쓰는 곳이 있으면 한 번 더 묻는다 (ImGui 창의 "쓰는 곳이 있어도 지운다" 와 같은 고르기 — 참조는 A6 오류가 된다)
    std::vector<PanelMenuItem>& m = m_ctx.menu;
    m.clear();
    m.push_back(PanelMenuItem{std::format("{} — 쓰는 곳 {} 개 (지우면 그 참조가 깨진다)", m_selected, uses), {}, false, false});
    m.push_back(PanelMenuItem{{}, {}, true, true});
    m.push_back(PanelMenuItem{"쓰는 곳이 있어도 휴지통으로", [this] { deleteSelected(true); }, true, false});
    m.push_back(PanelMenuItem{"그만", [] {}, true, false});
}

gui::EventReply AssetBrowserPanel::listEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    if (const auto* p = std::get_if<gui::PointerEvent>(&ev.input)) {
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::primary) {
            (void)m_host->input().setFocus(m_listNode);
            m_press = rowAt(p->x, p->y);
            m_pressAt = {p->x, p->y};
            if (m_press) {
                // 놓을 때까지 이 목록이 포인터를 쥔다 — 목록 밖 (장면 · UI 디자이너) 에 놓는 끌기도 여기서 끝난다
                (void)m_host->input().capturePointer(p->pointer, m_listNode);
                select(m_shown[*m_press]->path);
            }
            return {true, true};
        }
        if (p->action == gui::PointerAction::move && m_press && !m_dragging &&
            std::abs(p->x - m_pressAt.x) + std::abs(p->y - m_pressAt.y) > kDragThreshold) {
            m_dragging = true;
        }
        if (p->action == gui::PointerAction::move && m_dragging) {
            m_outside = !insideList(p->x, p->y);
            return {true, true};
        }
        if (p->action == gui::PointerAction::up && p->button == gui::PointerButton::primary) {
            (void)m_host->input().releasePointer(p->pointer);
            if (m_dragging && m_press && *m_press < m_shown.size() && !insideList(p->x, p->y)) {
                // 목록 밖 — 작업 공간이 놓은 패널을 찾는다 (탐색기의 끌기와 같은 의도 — value = 끈 패널)
                const asset::AssetEntry& e = *m_shown[*m_press];
                WorkspaceIntent i = WorkspaceIntent::of(WorkspaceIntent::Kind::DropProjectFile, e.path, kDragSource);
                i.asset = e.id;
                i.at = {p->x, p->y};
                m_ctx.intent = std::move(i);
            }
            m_dragging = false;
            m_outside = false;
            m_press.reset();
            return {true, true};
        }
        if (p->action == gui::PointerAction::cancel) {
            m_dragging = false;
            m_outside = false;
            m_press.reset();
            return {true, true};
        }
        return {};
    }
    const auto* k = std::get_if<gui::KeyEvent>(&ev.input);
    if (k == nullptr || k->action != gui::KeyAction::down || k->chord.modifiers != gui::KeyModifiers::none) {
        return {};
    }
    if (m_dragging && k->chord.key == gui::escape_key) {
        (void)m_host->input().cancelPointers();
        m_dragging = false;
        m_outside = false;
        m_press.reset();
        return {true, true};
    }
    if ((k->chord.key == gui::up_key || k->chord.key == gui::down_key) && !m_shown.empty()) {
        std::optional<usize> cur;
        for (usize i = 0; i < m_shown.size(); ++i) {
            if (m_shown[i]->path == m_selected) {
                cur = i;
            }
        }
        const bool up = k->chord.key == gui::up_key;
        usize at = cur.value_or(up ? m_shown.size() : static_cast<usize>(-1));
        at = up ? (at == 0 ? 0 : at - 1) : std::min(at + 1, m_shown.size() - 1);
        select(m_shown[at]->path);
        (void)m_list.reveal(m_keys[at]);
        return {true, true};
    }
    if (k->chord.key == gui::delete_key && selectedEntry() != nullptr) {
        const usize uses = referencesOf(m_selected);
        if (uses == 0) {
            deleteSelected(false);
        } else {
            confirmDelete(uses);
        }
        return {true, true};
    }
    return {};
}

Expected<void> AssetBrowserPanel::mount(uihost::UiHost& host) {
    m_host = &host;
    // 뿌리 · 막대 (다시 훑기 · 가져오기) · 거르기 · 상태 · 목록 · 고른 에셋 (글) · 옮기기 줄 (새 경로 · 옮기기) · 일 줄 (다시 읽기 · 지우기).
    // 거르기는 제 줄 — 목록 그룹 (왼쪽) 은 좁다
    const std::array<gui::ComponentSpec, 14> specs{{{std::nullopt, 1, 0, true},
                                                    {0, 2, 1, true},
                                                    {1, 4, 1, true},
                                                    {1, 4, 2, true},
                                                    {0, 3, 7, true},
                                                    {0, 3, 2, true},
                                                    {0, 6, 3, true},
                                                    {0, 3, 4, true},
                                                    {0, 2, 5, true},
                                                    {8, 3, 1, true},
                                                    {8, 4, 2, true},
                                                    {0, 2, 6, true},
                                                    {11, 4, 1, true},
                                                    {11, 4, 2, true}}};
    auto h = kit::commitTree(host, specs);
    if (!h) {
        return std::unexpected(h.error());
    }
    m_root = (*h)[0];
    m_bar = (*h)[1];
    m_rescanNode = (*h)[2];
    m_importNode = (*h)[3];
    m_statusNode = (*h)[5];
    m_listNode = (*h)[6];
    m_detailNode = (*h)[7];
    m_moveRow = (*h)[8];
    m_moveNode = (*h)[10];
    m_actRow = (*h)[11];
    m_reloadNode = (*h)[12];
    m_deleteNode = (*h)[13];
    if (auto r = m_filter.mount(host, (*h)[4]); !r) {
        return r;
    }
    const auto moveKeys = [this](const gui::KeyEvent& k) {
        if (k.action == gui::KeyAction::down && k.chord.modifiers == gui::KeyModifiers::none && k.chord.key == gui::enter_key) {
            moveSelected(m_moveTo.value());
            return true;
        }
        return false;
    };
    if (auto r = m_moveTo.mount(host, (*h)[9], {}, moveKeys); !r) {
        return r;
    }
    m_rescanButton = kit::bindButton(host, m_rescanNode, [this] { m_stale = true; });
    m_importButton = kit::bindButton(host, m_importNode, [this] {
        if (!m_scan.unidentified.empty()) {
            importMissing();
        }
    });
    m_moveButton = kit::bindButton(host, m_moveNode, [this] { moveSelected(m_moveTo.value()); });
    m_reloadButton = kit::bindButton(host, m_reloadNode, [this] { reloadSelected(); });
    m_deleteButton = kit::bindButton(host, m_deleteNode, [this] {
        if (selectedEntry() == nullptr) {
            return;
        }
        const usize uses = referencesOf(m_selected);
        if (uses == 0) {
            deleteSelected(false);
        } else {
            confirmDelete(uses);
        }
    });
    (void)host.input().setFocusable(m_listNode, true);
    (void)host.input().setHandler(m_listNode, [this](const gui::RoutedEvent& ev) { return listEvent(ev); });
    (void)host.setWheelHandler(m_listNode, [this](f32, f32 dy) {
        (void)m_list.scrollBy(-static_cast<double>(dy) * kRowHeight * 2.0);
        return true;
    });
    return {};
}

Expected<void> AssetBrowserPanel::layout(uihost::UiHost& host, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) {
    scanIfDue();
    if (m_filter.value() != m_appliedFilter) {
        m_appliedFilter = m_filter.value();
        refilter();
    }
    const gui::LayoutSize vp = host.viewport();
    const double inner = fit(vp.width - 16);
    const bool detail = selectedEntry() != nullptr;
    gui::LayoutNode root;
    root.component = m_root;
    root.style.kind = gui::LayoutKind::column;
    root.style.padding = {8, 8, 8, 8};
    root.style.gap = 6;
    out.push_back(root);
    gui::LayoutNode bar;
    bar.component = m_bar;
    bar.style.kind = gui::LayoutKind::row;
    bar.style.gap = 6;
    out.push_back(bar);
    constexpr std::array<double, 2> widths{84, 120};
    for (usize i = 0; i < widths.size(); ++i) {
        gui::LayoutNode b;
        b.component = i == 0 ? m_rescanNode : m_importNode;
        b.style.preferred_width = widths[i];
        b.style.preferred_height = kBar;
        out.push_back(b);
    }
    gui::LayoutNode filter;
    filter.component = m_filter.handle();
    filter.style.preferred_width = inner;
    filter.style.preferred_height = kBar;
    out.push_back(filter);
    gui::LayoutNode status;
    status.component = m_statusNode;
    status.style.preferred_width = inner;
    status.style.preferred_height = kStatus;
    out.push_back(status);
    // 아래 칸 (고른 에셋): 글 4 줄 + 옮기기 줄 + 일 줄
    const double detailH = detail ? kDetailLines * kLine : 0.0;
    const double rowsH = detail ? kBar : 0.0;
    gui::LayoutNode list;
    list.component = m_listNode;
    list.style.preferred_width = inner;
    list.style.preferred_height = fit(vp.height - 16 - 2 * kBar - kStatus - 24 - (detail ? detailH + 2 * rowsH + 18 : 0.0));
    out.push_back(list);
    gui::LayoutNode text;
    text.component = m_detailNode;
    text.style.preferred_width = inner;
    text.style.preferred_height = detailH;
    out.push_back(text);
    gui::LayoutNode moveRow;
    moveRow.component = m_moveRow;
    moveRow.style.kind = gui::LayoutKind::row;
    moveRow.style.gap = 6;
    out.push_back(moveRow);
    gui::LayoutNode moveTo;
    moveTo.component = m_moveTo.handle();
    moveTo.style.preferred_width = detail ? fit(inner - 84 - 6) : 0.0;
    moveTo.style.preferred_height = rowsH;
    out.push_back(moveTo);
    gui::LayoutNode move;
    move.component = m_moveNode;
    move.style.preferred_width = detail ? 84.0 : 0.0;
    move.style.preferred_height = rowsH;
    out.push_back(move);
    gui::LayoutNode actRow;
    actRow.component = m_actRow;
    actRow.style.kind = gui::LayoutKind::row;
    actRow.style.gap = 6;
    out.push_back(actRow);
    for (const gui::ComponentHandle node : {m_reloadNode, m_deleteNode}) {
        gui::LayoutNode b;
        b.component = node;
        b.style.preferred_width = detail ? 96.0 : 0.0;
        b.style.preferred_height = rowsH;
        out.push_back(b);
    }
    m_moveTo.setEnabled(detail);
    return {};
}

Expected<void> AssetBrowserPanel::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const services::StudioColors& c = services::studioColors(m_ctx.theme);
    const auto focusR = host.input().focus();
    const std::optional<gui::ComponentHandle> focus = focusR ? *focusR : std::nullopt;
    const asset::AssetEntry* sel = selectedEntry();
    const usize missing = m_scan.unidentified.size();
    for (const gui::LayoutBox& box : frame.boxes()) {
        const double w = box.bounds.width;
        const double h = box.bounds.height;
        if (w <= 0 || h <= 0) {
            continue;
        }
        if (box.component == m_root) {
            out.add(box.component, {gui::FillRect{{0, 0, w, h}, rc(c.surface)}});
        } else if (box.component == m_filter.handle()) {
            m_filter.paint(host, box, focus && *focus == box.component, c, out);
        } else if (box.component == m_moveTo.handle()) {
            m_moveTo.paint(host, box, focus && *focus == box.component, c, out);
        } else if (box.component == m_rescanNode) {
            out.add(box.component, kit::button(host, box, kit::visualOf(*m_rescanButton, host), "다시 훑기", 13.0, false, c));
        } else if (box.component == m_importNode) {
            const std::string label = std::format("가져오기 ({})", missing); // id 없는 원본 수 — 상태 줄에도
            out.add(box.component, missing == 0 ? kit::disabledButton(host, box, label, 13.0, c)
                                                : kit::button(host, box, kit::visualOf(*m_importButton, host), label, 13.0, true, c));
        } else if (box.component == m_moveNode) {
            const bool can = sel != nullptr && !m_moveTo.value().empty() && m_moveTo.value() != sel->path;
            out.add(box.component, can ? kit::button(host, box, kit::visualOf(*m_moveButton, host), "옮기기", 13.0, false, c)
                                       : kit::disabledButton(host, box, "옮기기", 13.0, c));
        } else if (box.component == m_reloadNode) {
            out.add(box.component, kit::button(host, box, kit::visualOf(*m_reloadButton, host), "다시 읽기", 13.0, false, c));
        } else if (box.component == m_deleteNode) {
            out.add(box.component, kit::button(host, box, kit::visualOf(*m_deleteButton, host), "지우기", 13.0, false, c));
        } else if (box.component == m_statusNode) {
            std::string text;
            bool error = m_statusError;
            if (m_dragging && m_outside) {
                text = "목록 밖 — 장면에 놓으면 그림의 개체, UI 디자이너에 놓으면 고른 image 의 그림";
                error = false;
            } else if (!m_status.empty()) {
                text = m_status;
            } else if (m_project.empty()) {
                text = "프로젝트가 열려 있지 않다";
            } else if (!m_scan.issues.empty()) {
                text = std::format("문제 {} — {}", m_scan.issues.size(), m_scan.issues.front().describe());
                error = m_scan.issues.front().severity == content::ContentIssue::Severity::Error;
            } else {
                text = std::format("에셋 {}{} — 끌어 장면 · UI 디자이너에 놓기", m_scan.assets.size(),
                                   missing > 0 ? std::format(" · id 없음 {}", missing) : std::string());
            }
            out.add(box.component, {gui::DrawText{{0, 0, w, h}, kFont, 12.5, text, error ? rc(c.error) : rc(c.muted)}}, true);
        } else if (box.component == m_detailNode && sel != nullptr) {
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::DrawText{{0, 0, w, kLine}, kFont, 13.0, sel->path, rc(c.text)});
            const std::vector<asset::AssetRef> uses = asset::referencesTo(m_refs, sel->path);
            d.push_back(gui::DrawText{{0, kLine, w, kLine}, kFont, 12.0,
                                      std::format("id {} · {} 바이트 · 쓰는 곳 {}", sel->id, sel->size, uses.size()), rc(c.muted)});
            for (usize i = 0; i < uses.size() && i < kUsesShown - 1; ++i) {
                const asset::AssetRef& r = uses[i];
                d.push_back(gui::DrawText{{8, kLine * static_cast<double>(2 + i), fit(w - 8), kLine}, kFont, 12.0,
                                          std::format("• {}{} ({})", r.file, r.pointer, r.byId ? "id" : "경로"), rc(c.text)});
            }
            if (uses.size() > kUsesShown - 1) {
                d.push_back(gui::DrawText{{8, kLine * 3, fit(w - 8), kLine}, kFont, 12.0,
                                          std::format("… {} 곳 더", uses.size() - (kUsesShown - 1)), rc(c.muted)});
            }
            out.add(box.component, std::move(d), true);
        } else if (box.component == m_listNode) {
            m_listBounds = box.bounds;
            (void)m_list.resize({w, h}, kRowHeight);
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
            const bool listFocused = focus && *focus == m_listNode;
            const gui::ListRange range = m_list.visibleRange();
            constexpr double thumbW = kThumb + 8.0;
            constexpr double sizeW = 70.0;
            constexpr double refsW = 40.0;
            for (usize i = range.first; i < range.past; ++i) {
                const auto row = m_list.visibleRow(i);
                if (!row || row->index >= m_shown.size()) {
                    continue;
                }
                const asset::AssetEntry& e = *m_shown[row->index];
                const gui::LayoutRect b = row->bounds;
                if (e.path == m_selected) {
                    d.push_back(gui::FillRect{b, listFocused ? rc(c.header) : rc(c.elevated)});
                }
                // 썸네일 — 보이는 줄만 읽는다 (저장소가 경로 · sha 로 기억 — 한 번만 디코드)
                graphics_ui::core::ImageHandle thumb;
                if (m_ctx.images != nullptr && isPng(e.path)) {
                    thumb = m_ctx.images->thumbnail(m_project / fs::path(e.path), thumbKey(e.path), e.sha256, kThumb);
                }
                const uihost::GuiImage* img = thumb && m_ctx.images != nullptr ? m_ctx.images->find(thumb) : nullptr;
                if (img != nullptr) {
                    const double tw = img->pixels.width;
                    const double th = img->pixels.height;
                    d.push_back(graphics_ui::core::DrawImage{
                        {b.x + 4 + (kThumb - tw) / 2, b.y + 3 + (kThumb - th) / 2, tw, th}, thumb, {0, 0, 1, 1}, {255, 255, 255, 255}});
                } else {
                    d.push_back(gui::DrawText{{b.x + 4 + kThumb / 2 - 6, b.y + 18, 16, 16}, kFont, 13.0, "—", rc(c.muted)});
                }
                const double x = b.x + thumbW;
                d.push_back(gui::DrawText{{x, b.y + 18, fit(b.width - thumbW - sizeW - refsW - 8), 18}, kFont, 12.5, e.path, rc(c.text)});
                d.push_back(gui::DrawText{{b.x + b.width - sizeW - refsW - 4, b.y + 19, sizeW, 16}, kFont, 12.0, sizeText(e.size),
                                          rc(c.muted)});
                d.push_back(gui::DrawText{{b.x + b.width - refsW, b.y + 19, refsW - 4, 16}, kFont, 12.0,
                                          std::format("{}", referencesOf(e.path)), rc(c.muted)});
            }
            if (m_shown.empty()) {
                d.push_back(gui::DrawText{{8, 8, fit(w - 16), 18}, kFont, 13.0,
                                          m_project.empty()          ? "프로젝트를 열면 에셋 목록"
                                          : m_scan.assets.empty()    ? "에셋이 없다 — assets/ 에 PNG 를 넣고 [가져오기] (id 가 붙는다)"
                                                                     : "거르기에 맞는 에셋이 없다",
                                          rc(c.muted)});
            }
            out.add(box.component, std::move(d), true);
        }
    }
    return {};
}

} // namespace sbx::editor::gui
