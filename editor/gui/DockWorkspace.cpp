#include "editor/gui/DockWorkspace.hpp"

#include <algorithm>
#include <cmath>
#include <type_traits>
#include <utility>

#include "uihost/InputRouting.hpp"

namespace sbx::editor::gui {

namespace {

constexpr double kDragThreshold = 6.0; // UI 단위 — 이만큼 움직여야 탭 끌기 (누르기만 = 고르기)
constexpr double kEdge = 0.25;         // 그룹 가장자리 비율 — 그 안에 놓으면 분할

gui::RenderColor rc(services::Rgba8 c, u8 alpha = 255) {
    return {c.r, c.g, c.b, alpha};
}

bool contains(const gui::LayoutRect& r, gui::LayoutPoint p) {
    return p.x >= r.x && p.y >= r.y && p.x < r.x + r.width && p.y < r.y + r.height;
}

double fit(double v) {
    return v > 0.0 ? v : 0.0;
}

// 마우스 이벤트의 자리 (논리 단위) 를 옮긴 사본 — 패널 호스트는 자기 내용 원점 기준
platform::PlatformEvent shifted(const platform::PlatformEvent& e, f32 dx, f32 dy) {
    platform::PlatformEvent out = e;
    std::visit(
        [&](auto& v) {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, platform::MouseMove> || std::is_same_v<T, platform::MouseButtonDown> ||
                          std::is_same_v<T, platform::MouseButtonUp>) {
                v.position.x -= dx;
                v.position.y -= dy;
            }
        },
        out);
    return out;
}

} // namespace

Expected<std::unique_ptr<DockWorkspace>> DockWorkspace::create(const uihost::ITextMeasure& text,
                                                               std::vector<DockPaneSpec> panes) {
    if (panes.empty()) {
        return makeError(ErrorCode::InvalidArgument, "Dock 작업 공간: 패널이 없다");
    }
    std::unique_ptr<DockWorkspace> ws(new DockWorkspace(text));
    std::vector<gui::DockPaneId> ids;
    for (DockPaneSpec& spec : panes) {
        if (!spec.screen || spec.id == 0) {
            return makeError(ErrorCode::InvalidArgument, "Dock 작업 공간: 패널 id 0 · 화면 없음");
        }
        auto host = uihost::UiHost::create(text);
        if (!host) {
            return std::unexpected(host.error());
        }
        Pane p;
        p.id = spec.id;
        p.title = std::move(spec.title);
        p.screen = std::move(spec.screen);
        p.host = std::move(*host);
        if (auto r = p.host->setScreen(p.screen.get()); !r) {
            return std::unexpected(r.error());
        }
        ids.push_back(p.id);
        ws->m_panes.push_back(std::move(p));
    }
    auto layout = gui::DockLayout::create(ids);
    if (!layout) {
        return std::unexpected(uihost::toError(layout.error(), "DockLayout::create"));
    }
    ws->m_layout = std::move(*layout);
    ws->m_focus = ids.front();
    return ws;
}

DockWorkspace::~DockWorkspace() {
    // 패널 화면보다 호스트를 먼저 닫는다 (호스트의 핸들러가 화면을 가리킨다)
    for (Pane& p : m_panes) {
        if (p.host) {
            (void)p.host->setScreen(nullptr);
        }
    }
    if (m_footer && m_footer->host) {
        (void)m_footer->host->setScreen(nullptr);
    }
    if (m_toolbar && m_toolbar->host) {
        (void)m_toolbar->host->setScreen(nullptr);
    }
    if (m_modal && m_modal->host) {
        (void)m_modal->host->setScreen(nullptr);
    }
}

Expected<void> DockWorkspace::setMenuBar(std::vector<gui::MenuBarItem> menus) {
    if (menus == m_menus) {
        return {};
    }
    if (!m_overlay && !menus.empty()) {
        gui::MenuMetrics metrics;
        metrics.menu_bar_height = kMenuBarHeight;
        metrics.menu_bar_item_width = kMenuItemWidth;
        auto made = gui::OverlayManager::create(metrics);
        if (!made) {
            return std::unexpected(uihost::toError(made.error(), "OverlayManager::create"));
        }
        m_overlay = std::move(*made);
    }
    m_menus = std::move(menus);
    if (m_overlay) {
        if (m_menus.empty()) {
            (void)m_overlay->closeAll();
        }
        if (auto r = m_overlay->setMenuBar(m_menus); !r) {
            return std::unexpected(uihost::toError(r.error(), "OverlayManager::setMenuBar"));
        }
    }
    return {};
}

bool DockWorkspace::openContextMenu(std::vector<gui::MenuItem> items, std::optional<gui::LayoutPoint> at) {
    if (items.empty()) {
        return false;
    }
    if (!m_overlay) {
        gui::MenuMetrics metrics;
        metrics.menu_bar_height = kMenuBarHeight;
        metrics.menu_bar_item_width = kMenuItemWidth;
        auto made = gui::OverlayManager::create(metrics);
        if (!made) {
            return false;
        }
        m_overlay = std::move(*made);
    }
    (void)m_overlay->closeAll(); // 메뉴 하나만 (펼친 메뉴 바 · 다른 맥락 메뉴는 닫는다)
    return m_overlay->openContextMenu(at.value_or(m_pointer), m_fullViewport, items).has_value();
}

std::optional<gui::LayoutRect> DockWorkspace::paneContent(gui::DockPaneId id) const {
    if (!m_frame) {
        return std::nullopt;
    }
    for (const gui::DockGroupBox& g : m_frame->groups) {
        if (g.active == id) {
            return g.content;
        }
    }
    return std::nullopt;
}

bool DockWorkspace::focusPane(gui::DockPaneId id) {
    if (pane(id) == nullptr || !m_layout->select(id)) {
        return false;
    }
    m_focus = id;
    return true;
}

std::string DockWorkspace::paneTitle(gui::DockPaneId id) const {
    const Pane* p = pane(id);
    return p != nullptr ? p->title : std::string();
}

bool DockWorkspace::menuOpen() const noexcept {
    return m_overlay && m_overlay->hasOpenOverlays();
}

std::optional<usize> DockWorkspace::openMenu() const noexcept {
    if (!menuOpen()) {
        return std::nullopt;
    }
    // 펼친 맨 위 메뉴는 그 칸 아래에 놓인다 (오른쪽 끝에서 밀리면 칸보다 왼쪽 — 그래도 가장 가까운 칸)
    const std::vector<gui::OverlayLayerSnapshot> layers = m_overlay->layers();
    if (layers.empty() || layers.front().kind != gui::OverlayKind::menu_dropdown) {
        return std::nullopt;
    }
    const double x = layers.front().bounds.x + 1.0;
    usize best = 0;
    double bestDist = 1e30;
    for (usize i = 0; i < m_menus.size(); ++i) {
        const double d = std::abs(static_cast<double>(i) * kMenuItemWidth - x);
        if (d < bestDist) {
            bestDist = d;
            best = i;
        }
    }
    return best;
}

gui::LayoutRect DockWorkspace::menuTitleBounds(usize index) const noexcept {
    return {static_cast<double>(index) * kMenuItemWidth, 0, kMenuItemWidth, kMenuBarHeight};
}

std::vector<gui::OverlayLayerSnapshot> DockWorkspace::menuLayers() const {
    return m_overlay ? m_overlay->layers() : std::vector<gui::OverlayLayerSnapshot>{};
}

std::optional<usize> DockWorkspace::menuAt(gui::LayoutPoint p) const noexcept {
    if (!inMenuBar(p) || p.x < 0) {
        return std::nullopt;
    }
    const auto i = static_cast<usize>(p.x / kMenuItemWidth);
    return i < m_menus.size() ? std::optional<usize>(i) : std::nullopt;
}

void DockWorkspace::shiftFrame(gui::DockFrame& f) const {
    const double dy = m_dockTop; // 메뉴 바 + 툴바 (frame 이 정한다)
    if (dy <= 0.0) {
        return;
    }
    for (gui::DockGroupBox& g : f.groups) {
        g.bounds.y += dy;
        g.content.y += dy;
    }
    for (gui::DockTabBox& t : f.tabs) {
        t.bounds.y += dy;
    }
    for (gui::DockDividerBox& d : f.dividers) {
        d.bounds.y += dy;
        d.track.y += dy;
    }
}

bool DockWorkspace::openMenuAt(usize index) {
    if (!m_overlay || index >= m_menus.size() || !m_menus[index].enabled) {
        return false;
    }
    return m_overlay->openMenuBarMenu(index, m_fullViewport).has_value();
}

bool DockWorkspace::menuEvent(const platform::PlatformEvent& e) {
    if (!m_overlay) {
        return false; // 메뉴 바도 맥락 메뉴도 연 적이 없다
    }
    const bool open = m_overlay->hasOpenOverlays();
    const auto take = [this](const gui::Result<gui::OverlayEventResult>& r) {
        if (r && r->activated_command_id) {
            m_menuCommand = r->activated_command_id;
        }
        return r && r->consumed;
    };
    if (const auto* mv = std::get_if<platform::MouseMove>(&e)) {
        const gui::LayoutPoint p{mv->position.x / m_scale, mv->position.y / m_scale};
        if (!open) {
            return false; // 띠 위 hover 는 frame 이 그린다 (m_pointer — 아래에서 고친다)
        }
        m_pointer = p;
        if (const auto i = menuAt(p)) {
            if (openMenu() != *i) {
                (void)openMenuAt(*i); // 열린 채 다른 칸으로 — 그 메뉴로
            }
            return true;
        }
        (void)take(m_overlay->handlePointer(gui::PointerAction::move, p, m_fullViewport));
        return true;
    }
    if (const auto* down = std::get_if<platform::MouseButtonDown>(&e)) {
        const gui::LayoutPoint p{down->position.x / m_scale, down->position.y / m_scale};
        m_pointer = p;
        if (inMenuBar(p)) {
            const std::optional<usize> i = menuAt(p);
            if (open && i == openMenu()) {
                (void)m_overlay->closeAll(); // 같은 칸을 다시 = 닫기
            } else if (i) {
                (void)openMenuAt(*i);
            } else if (open) {
                (void)m_overlay->closeAll();
            }
            return true; // 띠는 도킹 밖
        }
        if (open) {
            (void)take(m_overlay->handlePointer(gui::PointerAction::down, p, m_fullViewport));
            return true; // 열린 동안의 누르기는 메뉴가 (바깥이면 닫기만 — 아래 패널을 누르지 않는다)
        }
        return false;
    }
    if (std::holds_alternative<platform::MouseButtonUp>(e) || std::holds_alternative<platform::MouseWheel>(e) ||
        std::holds_alternative<platform::TextInput>(e)) {
        return open;
    }
    if (const auto* k = std::get_if<platform::KeyDown>(&e)) {
        if (!open) {
            if (k->key == platform::Key::F10 && k->mods.bits == 0) {
                for (usize i = 0; i < m_menus.size(); ++i) { // 키보드로 메뉴 열기 — 켜진 첫 메뉴
                    if (m_menus[i].enabled) {
                        return openMenuAt(i);
                    }
                }
                return false;
            }
            return false;
        }
        if (platform::modifierBitOf(k->key) != 0) {
            return false; // 수정자 키 자신은 패널들로 (호스트가 수정자를 기억한다)
        }
        const gui::KeyChord chord{uihost::toGuiKey(k->key), uihost::toGuiModifiers(k->mods)};
        (void)take(m_overlay->handleKey(gui::KeyAction::down, chord, m_fullViewport));
        return true;
    }
    if (const auto* u = std::get_if<platform::KeyUp>(&e)) {
        return open && platform::modifierBitOf(u->key) == 0;
    }
    if (std::holds_alternative<platform::FocusLost>(e) && open) {
        (void)m_overlay->closeAll();
    }
    return false;
}

Expected<void> DockWorkspace::setFooter(std::unique_ptr<uihost::IUiScreen> screen, double height) {
    if (m_footer && m_footer->host) {
        (void)m_footer->host->setScreen(nullptr);
    }
    m_footer.reset();
    m_footerHeight = 0;
    m_footerBounds = {};
    if (!screen) {
        return {};
    }
    if (!(height > 0.0)) {
        return makeError(ErrorCode::InvalidArgument, "아래 띠 높이가 0 이하");
    }
    auto host = uihost::UiHost::create(m_text);
    if (!host) {
        return std::unexpected(host.error());
    }
    auto p = std::make_unique<Pane>();
    p->id = kFooterPane;
    p->screen = std::move(screen);
    p->host = std::move(*host);
    if (auto r = p->host->setScreen(p->screen.get()); !r) {
        return std::unexpected(r.error());
    }
    p->host->setClipboard(m_clipboard); // 다른 패널과 같은 것 (setClipboard 전에 붙여도 그때 다시)
    m_footer = std::move(p);
    m_footerHeight = height;
    return {};
}

Expected<void> DockWorkspace::setToolbar(std::vector<ToolbarItem> items) {
    if (items.empty()) {
        if (m_toolbar && m_toolbar->host) {
            (void)m_toolbar->host->setScreen(nullptr);
        }
        m_toolbar.reset();
        m_toolbarScreen = nullptr;
        m_toolbarBounds = {};
        return {};
    }
    if (m_toolbarScreen != nullptr) {
        if (items == m_toolbarScreen->items()) {
            return {};
        }
        if (m_toolbarScreen->setItems(std::move(items))) {
            if (m_capture == kToolbarPane) {
                m_capture = 0; // 누른 단추가 없어진다
            }
            return m_toolbar->host->setScreen(m_toolbarScreen); // 모양이 바뀌었다 — 다시 mount
        }
        return {};
    }
    auto host = uihost::UiHost::create(m_text);
    if (!host) {
        return std::unexpected(host.error());
    }
    auto screen = std::make_unique<Toolbar>(m_theme, [this](u32 id) { m_menuCommand = id; });
    (void)screen->setItems(std::move(items));
    auto p = std::make_unique<Pane>();
    p->id = kToolbarPane;
    m_toolbarScreen = screen.get();
    p->screen = std::move(screen);
    p->host = std::move(*host);
    if (auto r = p->host->setScreen(p->screen.get()); !r) {
        m_toolbarScreen = nullptr;
        return std::unexpected(r.error());
    }
    m_toolbar = std::move(p);
    return {};
}

Expected<void> DockWorkspace::openModal(std::unique_ptr<uihost::IUiScreen> screen, gui::LayoutSize size) {
    dropModal();
    if (m_modal && m_modal->host) {
        (void)m_modal->host->setScreen(nullptr);
    }
    m_modal.reset();
    m_modalClose = false;
    if (!screen) {
        return {};
    }
    auto host = uihost::UiHost::create(m_text);
    if (!host) {
        return std::unexpected(host.error());
    }
    auto p = std::make_unique<Pane>();
    p->id = kModalPane;
    p->screen = std::move(screen);
    p->host = std::move(*host);
    p->host->setScale(m_scale);
    if (auto r = p->host->setScreen(p->screen.get()); !r) {
        return std::unexpected(r.error());
    }
    p->host->setClipboard(m_clipboard);
    m_modal = std::move(p);
    m_modalSize = size;
    if (m_overlay) {
        (void)m_overlay->closeAll(); // 펼친 메뉴는 닫는다 (메뉴에서 팔레트를 열었다)
    }
    return {};
}

void DockWorkspace::dropModal() {
    if (!m_modalClose) {
        return;
    }
    m_modalClose = false;
    if (m_modal && m_modal->host) {
        (void)m_modal->host->setScreen(nullptr);
    }
    m_modal.reset();
    m_modalBounds = {};
    if (m_capture == kModalPane) {
        m_capture = 0;
    }
}

bool DockWorkspace::modalEvent(const platform::PlatformEvent& e) {
    if (!m_modal) {
        return false;
    }
    const auto at = [this](Vec2 pos) { return gui::LayoutPoint{pos.x / m_scale, pos.y / m_scale}; };
    if (const auto* mv = std::get_if<platform::MouseMove>(&e)) {
        m_pointer = at(mv->position);
        forward(kModalPane, e); // 밖이어도 (hover 를 지운다)
        return true;
    }
    if (const auto* down = std::get_if<platform::MouseButtonDown>(&e)) {
        m_pointer = at(down->position);
        if (contains(m_modalBounds, m_pointer)) {
            m_capture = kModalPane;
            forward(kModalPane, e);
        } else {
            closeModal(); // 창 밖 누르기 = 닫기 (아래 패널을 누르지 않는다)
        }
        return true;
    }
    if (std::holds_alternative<platform::MouseButtonUp>(e)) {
        if (m_capture == kModalPane) {
            forward(kModalPane, e);
            m_capture = 0;
        }
        return true;
    }
    if (std::holds_alternative<platform::MouseWheel>(e)) {
        if (contains(m_modalBounds, m_pointer)) {
            forward(kModalPane, e);
        }
        return true;
    }
    forward(kModalPane, e); // 키 · 글자 · 포커스
    return true;
}

bool DockWorkspace::inFooter(gui::LayoutPoint p) const {
    return m_footer != nullptr && contains(m_footerBounds, p);
}

bool DockWorkspace::inToolbar(gui::LayoutPoint p) const {
    return m_toolbar != nullptr && contains(m_toolbarBounds, p);
}

void DockWorkspace::setPassthrough(gui::DockPaneId id, bool passthrough) {
    if (Pane* p = pane(id)) {
        p->passthrough = passthrough;
    }
}

bool DockWorkspace::passthrough(gui::DockPaneId id) const {
    const Pane* p = pane(id);
    return p != nullptr && p->passthrough;
}

bool DockWorkspace::wantsPointer(gui::LayoutPoint logical) const {
    if (interacting()) {
        return true;
    }
    // 누른 채면 누른 자리의 주인이 놓을 때까지 (ADR-0187 — 장면에서 끄는 박스 · 이동이 패널 위로 가도 게임이, 패널에서 누른 것이 장면
    // 위로 가도 패널이). 누른 frame 은 아직 이벤트를 먹이기 전이라 지금 자리로 정한다 (그 자리 = 누른 자리)
    if (m_capture != 0) {
        return !passthrough(m_capture);
    }
    if (!m_frame) {
        return false;
    }
    const gui::LayoutPoint p{logical.x / m_scale, logical.y / m_scale};
    if (inFooter(p) || inToolbar(p) || inMenuBar(p) || menuOpen() || m_modal) {
        return true; // 띠 · 펼친 메뉴 (메뉴가 열린 동안은 바깥 누르기도 닫기) · 떠 있는 창 (밖 누르기 = 닫기)
    }
    for (const gui::DockDividerBox& d : m_frame->dividers) {
        if (contains(d.bounds, p)) {
            return true;
        }
    }
    const gui::DockGroupBox* g = groupAt(p);
    if (g == nullptr) {
        return false;
    }
    return !(passthrough(g->active) && contains(g->content, p)); // 통과 칸의 내용 = 월드
}

bool DockWorkspace::wantsKeyboard() const {
    return menuOpen() || m_modal != nullptr || (m_focus != 0 && !passthrough(m_focus));
}

void DockWorkspace::setClipboard(const uihost::Clipboard& clipboard) {
    m_clipboard = clipboard;
    for (Pane& p : m_panes) {
        p.host->setClipboard(clipboard);
    }
    if (m_footer) {
        m_footer->host->setClipboard(clipboard);
    }
    if (m_modal) {
        m_modal->host->setClipboard(clipboard);
    }
}

DockWorkspace::Pane* DockWorkspace::pane(gui::DockPaneId id) const {
    if (id == kFooterPane) {
        return m_footer.get();
    }
    if (id == kToolbarPane) {
        return m_toolbar.get();
    }
    if (id == kModalPane) {
        return m_modal.get();
    }
    for (const Pane& p : m_panes) {
        if (p.id == id) {
            return const_cast<Pane*>(&p);
        }
    }
    return nullptr;
}

uihost::UiHost* DockWorkspace::paneHost(gui::DockPaneId id) const {
    const Pane* p = pane(id);
    return p ? p->host.get() : nullptr;
}

uihost::IUiScreen* DockWorkspace::paneScreen(gui::DockPaneId id) const {
    const Pane* p = pane(id);
    return p ? p->screen.get() : nullptr;
}

gui::DockMetrics DockWorkspace::metrics() const noexcept {
    gui::DockMetrics m;
    m.tab_height = m_compact ? 26.0 : 30.0;
    m.divider_width = 6.0;
    return m;
}

const gui::DockGroupBox* DockWorkspace::groupAt(gui::LayoutPoint p) const {
    if (!m_frame) {
        return nullptr;
    }
    for (const gui::DockGroupBox& g : m_frame->groups) {
        if (contains(g.bounds, p)) {
            return &g;
        }
    }
    return nullptr;
}

const gui::DockTabBox* DockWorkspace::tabAt(gui::LayoutPoint p) const {
    if (!m_frame) {
        return nullptr;
    }
    for (const gui::DockTabBox& t : m_frame->tabs) {
        if (contains(t.bounds, p)) {
            return &t;
        }
    }
    return nullptr;
}

std::optional<DockDropTarget> DockWorkspace::dropAt(gui::LayoutPoint p) const {
    const gui::DockGroupBox* g = groupAt(p);
    if (g == nullptr || m_pressTab == 0) {
        return std::nullopt;
    }
    // 그 그룹의 탭 (같은 group_active) — 끌고 있는 것 하나뿐이면 자기 자신 위다
    std::vector<const gui::DockTabBox*> tabs;
    for (const gui::DockTabBox& t : m_frame->tabs) {
        if (t.group_active == g->active) {
            tabs.push_back(&t);
        }
    }
    const bool onlySelf = tabs.size() == 1 && tabs.front()->pane == m_pressTab;
    const double tabH = metrics().tab_height;
    DockDropTarget d;
    if (p.y < g->bounds.y + tabH) { // 탭 줄 — 그 탭 앞 · 뒤
        if (onlySelf) {
            return std::nullopt;
        }
        d.preview = {g->bounds.x, g->bounds.y, g->bounds.width, tabH};
        for (const gui::DockTabBox* t : tabs) {
            if (contains(t->bounds, p)) {
                if (t->pane == m_pressTab) {
                    return std::nullopt;
                }
                d.target = t->pane;
                d.side = p.x < t->bounds.x + t->bounds.width / 2 ? gui::DockSide::tab_before : gui::DockSide::tab_after;
                return d;
            }
        }
        const gui::DockTabBox* last = tabs.back();
        if (last->pane == m_pressTab) {
            return std::nullopt;
        }
        d.target = last->pane;
        d.side = gui::DockSide::tab_after;
        return d;
    }
    const gui::LayoutRect c = g->content;
    const double rx = c.width > 0 ? (p.x - c.x) / c.width : 0.5;
    const double ry = c.height > 0 ? (p.y - c.y) / c.height : 0.5;
    const double nearest = std::min({rx, 1.0 - rx, ry, 1.0 - ry});
    const gui::LayoutRect b = g->bounds;
    // 가장자리 → 분할 (그룹 기준). 대상은 그 그룹의 활성 탭 — 끌고 있는 것이면 다른 탭, 혼자면 분할할 수 없다
    gui::DockPaneId target = g->active;
    if (target == m_pressTab) {
        target = 0;
        for (const gui::DockTabBox* t : tabs) {
            if (t->pane != m_pressTab) {
                target = t->pane;
                break;
            }
        }
    }
    if (target == 0) {
        return std::nullopt;
    }
    d.target = target;
    if (nearest < kEdge) {
        if (nearest == rx) {
            d.side = gui::DockSide::left;
            d.preview = {b.x, b.y, b.width / 2, b.height};
        } else if (nearest == 1.0 - rx) {
            d.side = gui::DockSide::right;
            d.preview = {b.x + b.width / 2, b.y, b.width / 2, b.height};
        } else if (nearest == ry) {
            d.side = gui::DockSide::top;
            d.preview = {b.x, b.y, b.width, b.height / 2};
        } else {
            d.side = gui::DockSide::bottom;
            d.preview = {b.x, b.y + b.height / 2, b.width, b.height / 2};
        }
        return d;
    }
    if (g->active == m_pressTab || onlySelf) { // 가운데 = 그 그룹의 탭 — 이미 거기 있다
        return std::nullopt;
    }
    d.side = gui::DockSide::tab_after;
    d.preview = c;
    return d;
}

void DockWorkspace::forward(gui::DockPaneId id, const platform::PlatformEvent& e) {
    Pane* p = pane(id);
    if (p == nullptr || !m_frame) {
        return;
    }
    gui::LayoutPoint origin;
    if (id == kFooterPane) {
        origin = {m_footerBounds.x, m_footerBounds.y};
    }
    if (id == kToolbarPane) {
        origin = {m_toolbarBounds.x, m_toolbarBounds.y};
    }
    if (id == kModalPane) {
        origin = {m_modalBounds.x, m_modalBounds.y};
    }
    for (const gui::DockGroupBox& g : m_frame->groups) {
        if (g.active == id) {
            origin = {g.content.x, g.content.y};
            break;
        }
    }
    const platform::PlatformEvent local =
        shifted(e, static_cast<f32>(origin.x) * m_scale, static_cast<f32>(origin.y) * m_scale);
    p->host->feed(std::span<const platform::PlatformEvent>(&local, 1));
}

void DockWorkspace::cycleTab(int step) {
    if (!m_frame) {
        return;
    }
    gui::DockPaneId groupActive = 0;
    for (const gui::DockTabBox& t : m_frame->tabs) {
        if (t.pane == m_focus) {
            groupActive = t.group_active;
        }
    }
    std::vector<const gui::DockTabBox*> tabs;
    for (const gui::DockTabBox& t : m_frame->tabs) {
        if (t.group_active == groupActive) {
            tabs.push_back(&t);
        }
    }
    if (tabs.size() < 2) {
        return;
    }
    std::sort(tabs.begin(), tabs.end(), [](auto* a, auto* b) { return a->bounds.x < b->bounds.x; });
    const auto it = std::find_if(tabs.begin(), tabs.end(), [&](auto* t) { return t->pane == groupActive; });
    const auto n = static_cast<std::ptrdiff_t>(tabs.size());
    const std::ptrdiff_t at = ((it - tabs.begin()) + step % n + n) % n;
    const gui::DockPaneId next = tabs[static_cast<usize>(at)]->pane;
    if (m_layout->select(next)) {
        m_focus = next;
    }
}

void DockWorkspace::feed(std::span<const platform::PlatformEvent> events) {
    const auto cancelDrag = [this] {
        m_dragging = false;
        m_pressTab = 0;
        m_drop.reset();
        m_divider.reset();
    };
    for (const platform::PlatformEvent& e : events) {
        // 툴팁의 머묾 (UI-R3-11) — 받는 쪽과 상관없이 먼저 센다
        if (const auto* mv = std::get_if<platform::MouseMove>(&e)) {
            const gui::LayoutPoint p{mv->position.x / m_scale, mv->position.y / m_scale};
            if (std::abs(p.x - m_restAt.x) + std::abs(p.y - m_restAt.y) > 3.0) {
                m_restAt = p;
                m_restFrames = 0;
                m_tooltipHidden = false;
            }
        } else if (std::holds_alternative<platform::MouseButtonDown>(e) || std::holds_alternative<platform::KeyDown>(e) ||
                   std::holds_alternative<platform::MouseWheel>(e)) {
            m_restFrames = 0;
            m_tooltipHidden = true;
        }
        dropModal(); // 앞 이벤트에서 닫았으면 이제
        if (!m_dragging && !m_divider && (m_capture == 0 || m_capture == kModalPane) && menuEvent(e)) {
            continue; // 메뉴 바 · 펼친 메뉴가 받았다 (ADR-0215)
        }
        if (modalEvent(e)) {
            continue; // 떠 있는 창이 모두 받는다 (ADR-0227)
        }
        if (const auto* mv = std::get_if<platform::MouseMove>(&e)) {
            m_pointer = {mv->position.x / m_scale, mv->position.y / m_scale};
            if (m_divider) {
                const gui::DockDividerBox& d = *m_divider;
                const double f = d.axis == gui::DockAxis::horizontal
                                     ? (d.track.width > 0 ? (m_pointer.x - d.track.x) / d.track.width : d.fraction)
                                     : (d.track.height > 0 ? (m_pointer.y - d.track.y) / d.track.height : d.fraction);
                if (m_layout->resize(d.key, std::clamp(f, 0.05, 0.95))) {
                    // 분할 토큰은 개정에 묶인다 — 다시 배치해 같은 차례의 새 토큰으로 이어 끈다
                    if (m_frame) {
                        if (auto fr = m_layout->arrange(m_lastViewport, metrics())) {
                            shiftFrame(*fr);
                            m_frame = std::move(*fr);
                            for (const gui::DockDividerBox& nd : m_frame->dividers) {
                                if (nd.key.ordinal == d.key.ordinal) {
                                    m_divider = nd;
                                }
                            }
                        }
                    }
                }
                continue;
            }
            if (m_pressTab != 0 && !m_dragging &&
                std::hypot(m_pointer.x - m_pressAt.x, m_pointer.y - m_pressAt.y) > kDragThreshold) {
                m_dragging = true;
            }
            if (m_dragging) {
                m_drop = dropAt(m_pointer);
                continue;
            }
            if (m_capture != 0) {
                forward(m_capture, e);
            } else if (const gui::DockGroupBox* g = groupAt(m_pointer); g && contains(g->content, m_pointer)) {
                forward(g->active, e); // hover 표시 · 휠 자리
            } else if (inFooter(m_pointer)) {
                forward(kFooterPane, e);
            }
            if (m_toolbar && m_capture != kToolbarPane) {
                forward(kToolbarPane, e); // 툴바 밖이어도 (단추 hover 를 지운다)
            }
            continue;
        }
        if (const auto* down = std::get_if<platform::MouseButtonDown>(&e)) {
            m_pointer = {down->position.x / m_scale, down->position.y / m_scale};
            if (down->button == platform::MouseButton::Left && m_frame) {
                const auto div = std::find_if(m_frame->dividers.begin(), m_frame->dividers.end(),
                                              [&](const gui::DockDividerBox& d) { return contains(d.bounds, m_pointer); });
                if (div != m_frame->dividers.end()) {
                    m_divider = *div;
                    continue;
                }
                if (const gui::DockTabBox* t = tabAt(m_pointer)) {
                    (void)m_layout->select(t->pane);
                    m_focus = t->pane;
                    m_pressTab = t->pane;
                    m_pressAt = m_pointer;
                    continue;
                }
            }
            if (const gui::DockGroupBox* g = groupAt(m_pointer); g && contains(g->content, m_pointer)) {
                m_focus = g->active;
                m_capture = g->active;
                forward(g->active, e);
            } else if (inFooter(m_pointer)) {
                m_capture = kFooterPane; // 키 포커스는 그대로 (아래 띠는 포인터만)
                forward(kFooterPane, e);
            } else if (inToolbar(m_pointer)) {
                m_capture = kToolbarPane; // 툴바도 포인터만
                forward(kToolbarPane, e);
            }
            continue;
        }
        if (std::holds_alternative<platform::MouseButtonUp>(e)) {
            if (m_divider) {
                m_divider.reset();
                continue;
            }
            if (m_dragging) {
                if (m_drop && m_layout->dock(m_pressTab, m_drop->target, m_drop->side)) {
                    m_focus = m_pressTab;
                }
                cancelDrag();
                continue;
            }
            m_pressTab = 0;
            if (m_capture != 0) {
                forward(m_capture, e);
                m_capture = 0;
            }
            continue;
        }
        if (std::holds_alternative<platform::MouseWheel>(e)) {
            if (const gui::DockGroupBox* g = groupAt(m_pointer); g && contains(g->content, m_pointer)) {
                forward(g->active, e);
            }
            continue;
        }
        if (const auto* k = std::get_if<platform::KeyDown>(&e)) {
            if (k->key == platform::Key::Escape && (m_dragging || m_divider)) {
                cancelDrag(); // 끌기 취소 — 패널에 Esc 를 보내지 않는다
                continue;
            }
            // 글자 칸이 아닌 패널에서 Esc = 키를 장면 (통과 패널) 으로 돌려준다 (ADR-0187 — 패널을 누른 뒤 장면을 다시 누르지 않고 게임 키로).
            // 그 Esc 는 패널에 먼저 주고, 게임에는 주지 않는다 (이 frame 은 키를 가져간 채)
            if (k->key == platform::Key::Escape && k->mods.bits == 0 && m_focus != 0 && !passthrough(m_focus) && !textFocused() &&
                m_frame) {
                forward(m_focus, e);
                for (const gui::DockGroupBox& g : m_frame->groups) {
                    if (passthrough(g.active)) {
                        m_focus = g.active;
                        break;
                    }
                }
                continue;
            }
            if (k->mods.ctrl() && !k->mods.shift() && (k->key == platform::Key::PageDown || k->key == platform::Key::PageUp)) {
                cycleTab(k->key == platform::Key::PageDown ? +1 : -1);
                continue;
            }
        }
        // 수정자 키 (Ctrl · Shift · Alt · Super) 는 모든 패널로 — 호스트가 키 이벤트로 수정자를 기억하는데, 포커스가 없는
        // 패널을 Ctrl+누르기 할 때도 그 패널이 Ctrl 을 알아야 한다 (수정자 키 자신은 GraphicsUI 키 코드가 없어 다른 일은 없다)
        const auto* kd = std::get_if<platform::KeyDown>(&e);
        const auto* ku = std::get_if<platform::KeyUp>(&e);
        if ((kd != nullptr && platform::modifierBitOf(kd->key) != 0) || (ku != nullptr && platform::modifierBitOf(ku->key) != 0)) {
            for (Pane& p : m_panes) {
                p.host->feed(std::span<const platform::PlatformEvent>(&e, 1));
            }
            if (m_footer) {
                m_footer->host->feed(std::span<const platform::PlatformEvent>(&e, 1));
            }
            continue;
        }
        if (std::holds_alternative<platform::FocusLost>(e)) {
            cancelDrag();
            if (m_capture != 0 && m_capture != m_focus) {
                forward(m_capture, e);
            }
            m_capture = 0;
        }
        forward(m_focus, e); // 키 · 글자 · 포커스 — 포커스된 패널로
    }
}

std::vector<gui::DockPaneId> DockWorkspace::shownPanes() const {
    std::vector<gui::DockPaneId> out;
    // 앞 탭은 크기와 상관없다 — 처음 (frame 전) 이면 아무 크기로
    const bool sized = m_lastViewport.width > 0.0 && m_lastViewport.height > 0.0;
    const gui::LayoutSize vp = sized ? m_lastViewport : gui::LayoutSize{1280.0, 720.0};
    if (auto arranged = m_layout->arrange(vp, metrics())) {
        out.reserve(arranged->groups.size() + arranged->floating.size() + 1);
        for (const gui::DockGroupBox& g : arranged->groups) {
            out.push_back(g.active);
        }
        for (const gui::DockFloatingPane& f : arranged->floating) {
            out.push_back(f.pane);
        }
    } else {
        for (const Pane& p : m_panes) {
            out.push_back(p.id);
        }
    }
    if (m_footer) {
        out.push_back(kFooterPane);
    }
    if (m_toolbar) {
        out.push_back(kToolbarPane);
    }
    return out;
}

Expected<const WorkspaceDraw*> DockWorkspace::frame(gui::LayoutSize logical) {
    if (!(logical.width >= 0.0) || !(logical.height >= 0.0)) {
        return makeError(ErrorCode::InvalidArgument, "작업 공간 크기가 음수 · NaN");
    }
    dropModal();
    const gui::LayoutSize full{logical.width / m_scale, logical.height / m_scale};
    m_fullViewport = full;
    if (m_modal) {
        // 가운데 · 위에서 15 % (창보다 크면 줄인다)
        const double w = std::min(m_modalSize.width, std::max(0.0, full.width - 32));
        const double h = std::min(m_modalSize.height, std::max(0.0, full.height - 32));
        m_modalBounds = {std::floor((full.width - w) / 2), std::floor(full.height * 0.15), w, h};
    }
    // 위 메뉴 바 · 아래 띠는 도킹 밖 — 도킹은 그 사이에서 배치한다 (창이 띠보다 낮으면 띠가 창을 다 쓴다)
    const double barH = std::min(menuBarHeight(), full.height);
    const double toolH = m_toolbar ? std::min(Toolbar::kHeight, full.height - barH) : 0.0;
    const double footerH = m_footer ? std::min(m_footerHeight, full.height - barH - toolH) : 0.0;
    const gui::LayoutSize vp{full.width, full.height - barH - toolH - footerH};
    m_toolbarBounds = m_toolbar ? gui::LayoutRect{0, barH, full.width, toolH} : gui::LayoutRect{};
    m_dockTop = barH + toolH;
    m_footerBounds = m_footer ? gui::LayoutRect{0, m_dockTop + vp.height, full.width, footerH} : gui::LayoutRect{};
    m_lastViewport = vp;
    auto arranged = m_layout->arrange(vp, metrics());
    if (!arranged) {
        return std::unexpected(uihost::toError(arranged.error(), "DockLayout::arrange"));
    }
    shiftFrame(*arranged);
    m_frame = std::move(*arranged);
    // 포커스가 보이는 패널이 아니면 (옮긴 뒤 · 처음) 그 패널이 활성인 그룹이 없다 — DockLayout 의 포커스로
    const bool visible = std::any_of(m_frame->groups.begin(), m_frame->groups.end(),
                                     [&](const gui::DockGroupBox& g) { return g.active == m_focus; });
    if (!visible) {
        m_focus = m_frame->focused != 0 ? m_frame->focused
                                        : (m_frame->groups.empty() ? 0 : m_frame->groups.front().active);
    }

    const services::StudioColors& c = services::studioColors(m_theme);
    const double tabH = metrics().tab_height;
    WorkspaceDraw& d = m_draw;
    d.chrome.clear();
    d.panes.clear();
    d.overlay.clear();
    // 통과 그룹이 보이면 창 전체 바탕을 칠하지 않는다 (그룹 · 분할선이 창을 덮는다 — 통과 칸만 비운다)
    const bool anyPassthrough = std::any_of(m_frame->groups.begin(), m_frame->groups.end(),
                                            [&](const gui::DockGroupBox& g) { return passthrough(g.active); });
    if (!anyPassthrough) {
        d.chrome.push_back(gui::FillRect{{0, m_dockTop, vp.width, vp.height}, rc(c.background)});
    }
    if (barH > 0.0) {
        // 메뉴 바 — 띠 · 칸 (펼친 칸은 강조, 닫힌 채 hover 는 옅게, 꺼진 칸은 흐리게)
        d.chrome.push_back(gui::FillRect{{0, 0, full.width, barH}, rc(c.surface)});
        d.chrome.push_back(gui::FillRect{{0, fit(barH - 1), full.width, 1}, rc(c.border)});
        const std::optional<usize> open = openMenu();
        for (usize i = 0; i < m_menus.size(); ++i) {
            const gui::LayoutRect b = menuTitleBounds(i);
            if (open == i) {
                d.chrome.push_back(gui::FillRect{b, rc(c.header)});
            } else if (!open && m_pressTab == 0 && contains(b, m_pointer)) {
                d.chrome.push_back(gui::FillRect{b, rc(c.controlHover)});
            }
            const double em = m_compact ? 13.0 : 14.0;
            const double tw = m_text.measure(m_menus[i].label, em).width;
            d.chrome.push_back(gui::DrawText{{b.x + fit((b.width - tw) / 2), b.y + fit((b.height - em * 1.25) / 2), fit(tw + 2), em * 1.25}, 1,
                                             em, m_menus[i].label, m_menus[i].enabled ? rc(c.text) : rc(c.muted)});
        }
    }
    for (const gui::DockGroupBox& g : m_frame->groups) {
        if (!passthrough(g.active)) {
            d.chrome.push_back(gui::FillRect{g.bounds, rc(c.surface)});
        }
        d.chrome.push_back(gui::FillRect{{g.bounds.x, g.bounds.y, g.bounds.width, tabH}, rc(c.background)});
    }
    for (const gui::DockTabBox& t : m_frame->tabs) {
        const bool active = t.pane == t.group_active;
        const bool focused = t.pane == m_focus;
        const gui::LayoutRect b = t.bounds;
        if (active) {
            d.chrome.push_back(gui::FillRect{b, rc(c.surface)});
            d.chrome.push_back(gui::FillRect{{b.x, b.y, b.width, 2}, focused ? rc(c.accent) : rc(c.border)});
        } else if (m_pressTab == 0 && contains(b, m_pointer)) {
            d.chrome.push_back(gui::FillRect{b, rc(c.controlHover)});
        }
        const Pane* p = pane(t.pane);
        const double em = m_compact ? 13.0 : 14.0;
        d.chrome.push_back(gui::DrawText{{b.x + 10, b.y + fit((b.height - em * 1.25) / 2), fit(b.width - 20), em * 1.25}, 1,
                                         em, p ? p->title : std::string("?"), active ? rc(c.text) : rc(c.muted)});
    }
    for (const gui::DockDividerBox& dv : m_frame->dividers) {
        const bool hot = (m_divider && m_divider->key.ordinal == dv.key.ordinal) ||
                         (!m_divider && m_pressTab == 0 && contains(dv.bounds, m_pointer));
        d.chrome.push_back(gui::FillRect{dv.bounds, hot ? rc(c.accent) : rc(c.border)});
    }
    for (const gui::DockGroupBox& g : m_frame->groups) {
        Pane* p = pane(g.active);
        if (p == nullptr) {
            continue;
        }
        p->host->setScale(m_scale);
        auto list = p->host->frame({g.content.width * m_scale, g.content.height * m_scale});
        if (!list) {
            return std::unexpected(list.error());
        }
        if (*list != nullptr) {
            d.panes.push_back({p->id, *list, {g.content.x, g.content.y}});
        }
    }
    if (m_footer) {
        m_footer->host->setScale(m_scale);
        auto list = m_footer->host->frame({m_footerBounds.width * m_scale, m_footerBounds.height * m_scale});
        if (!list) {
            return std::unexpected(list.error());
        }
        if (*list != nullptr) {
            d.panes.push_back({kFooterPane, *list, {m_footerBounds.x, m_footerBounds.y}});
        }
    }
    if (m_toolbar && m_toolbarBounds.height > 0) {
        m_toolbar->host->setScale(m_scale);
        auto list = m_toolbar->host->frame({m_toolbarBounds.width * m_scale, m_toolbarBounds.height * m_scale});
        if (!list) {
            return std::unexpected(list.error());
        }
        if (*list != nullptr) {
            d.panes.push_back({kToolbarPane, *list, {m_toolbarBounds.x, m_toolbarBounds.y}});
        }
    }
    if (m_modal && m_modalBounds.width > 0 && m_modalBounds.height > 0) {
        // 떠 있는 창 — 패널 · 띠 위 (펼친 메뉴는 그 위 — overlay)
        m_modal->host->setScale(m_scale);
        auto list = m_modal->host->frame({m_modalBounds.width * m_scale, m_modalBounds.height * m_scale});
        if (!list) {
            return std::unexpected(list.error());
        }
        if (*list != nullptr) {
            d.panes.push_back({kModalPane, *list, {m_modalBounds.x, m_modalBounds.y}});
        }
    }
    if (menuOpen()) {
        // 펼친 메뉴 — OverlayManager 의 그리기 (테마 색으로), 패널 · 크롬 위에
        gui::OverlayRenderStyle style;
        style.panel_background = rc(c.elevated);
        style.panel_border = rc(c.border);
        style.highlight_background = rc(c.header);
        style.text_color = rc(c.text);
        style.disabled_text_color = rc(c.muted);
        style.separator_color = rc(c.border);
        style.font = 1;
        style.font_size = m_compact ? 13.0 : 14.0;
        if (auto list = m_overlay->buildDisplayList(full, style)) {
            d.overlay.insert(d.overlay.end(), list->begin(), list->end());
        }
    }
    // 툴팁 (UI-R3-11) — 맨 위 (펼친 메뉴 · 떠 있는 창 · 끌기 중에는 없다)
    std::string tip = std::exchange(m_tooltipText, {});
    if (tip.empty() && m_toolbarScreen != nullptr && contains(m_toolbarBounds, m_pointer)) {
        tip = m_toolbarScreen->hint();
    }
    m_restFrames = m_restFrames < kTooltipFrames ? m_restFrames + 1 : m_restFrames;
    m_tooltipShown.clear();
    m_tooltipBounds = {};
    if (!tip.empty() && m_restFrames >= kTooltipFrames && !m_tooltipHidden && !menuOpen() && !m_modal && !m_dragging && !m_divider) {
        const double em = m_compact ? 12.0 : 13.0;
        const double w = std::min(m_text.measure(tip, em).width + 16.0, std::max(0.0, full.width - 8.0));
        const double h = em + 12.0;
        // 포인터 오른쪽 아래 — 창 밖으로 나가면 왼쪽 · 위로 (펼친 메뉴의 computeOverlayBounds 와 같은 뜻)
        double x = m_pointer.x + 12.0, y = m_pointer.y + 20.0;
        if (x + w > full.width - 4.0) {
            x = std::max(4.0, full.width - 4.0 - w);
        }
        if (y + h > full.height - 4.0) {
            y = std::max(4.0, m_pointer.y - 6.0 - h);
        }
        m_tooltipBounds = {std::floor(x), std::floor(y), w, h};
        const gui::LayoutRect& b = m_tooltipBounds;
        d.overlay.push_back(gui::FillRect{{b.x - 1, b.y - 1, b.width + 2, b.height + 2}, rc(c.border)});
        d.overlay.push_back(gui::FillRect{b, rc(c.elevated)});
        d.overlay.push_back(gui::DrawText{{b.x + 8, b.y + 5, b.width - 16, em + 2}, 1, em, tip, rc(c.text)});
        m_tooltipShown = std::move(tip);
    }
    if (m_dragging && m_drop) {
        const gui::LayoutRect r = m_drop->preview;
        d.overlay.push_back(gui::FillRect{r, rc(c.accent, 60)});
        d.overlay.push_back(gui::FillRect{{r.x, r.y, r.width, 2}, rc(c.accent)});
        d.overlay.push_back(gui::FillRect{{r.x, r.y + fit(r.height - 2), r.width, 2}, rc(c.accent)});
    }
    return &m_draw;
}

uihost::TextInputState DockWorkspace::textInput() const {
    if (m_modal) {
        uihost::TextInputState s = m_modal->host->textInput(); // 떠 있는 창이 글자를 받는다
        if (s.caret) {
            s.caret->x += m_modalBounds.x * m_scale;
            s.caret->y += m_modalBounds.y * m_scale;
        }
        return s;
    }
    const Pane* p = pane(m_focus);
    if (p == nullptr || !m_frame) {
        return {};
    }
    uihost::TextInputState s = p->host->textInput();
    if (s.caret) {
        for (const gui::DockGroupBox& g : m_frame->groups) {
            if (g.active == m_focus) {
                s.caret->x += g.content.x * m_scale;
                s.caret->y += g.content.y * m_scale;
            }
        }
    }
    return s;
}

bool DockWorkspace::textFocused() const {
    if (m_modal) {
        return m_modal->host->textFocused();
    }
    const Pane* p = pane(m_focus);
    return p != nullptr && p->host->textFocused();
}

Expected<std::vector<std::byte>> DockWorkspace::save() const {
    auto bytes = m_layout->save();
    if (!bytes) {
        return std::unexpected(uihost::toError(bytes.error(), "DockLayout::save"));
    }
    return std::move(*bytes);
}

Expected<void> DockWorkspace::restore(std::span<const std::byte> bytes) {
    if (auto r = m_layout->restore(bytes); !r) {
        return std::unexpected(uihost::toError(r.error(), "DockLayout::restore"));
    }
    return {};
}

} // namespace sbx::editor::gui
