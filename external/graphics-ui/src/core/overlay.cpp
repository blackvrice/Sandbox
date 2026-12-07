#include <graphics-ui/core/overlay.hpp>

#include <algorithm>
#include <cmath>
#include <new>

namespace graphics_ui::core {
namespace {

bool isFiniteNonNegative(double v) noexcept {
    return std::isfinite(v) && v >= 0.0;
}

bool containsPoint(const LayoutRect& r, LayoutPoint p) noexcept {
    return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y && p.y < r.y + r.height;
}

bool isSelectable(const MenuItem& item) noexcept {
    return item.enabled && item.kind != MenuItemKind::separator;
}

LayoutSize measureMenuSize(std::span<const MenuItem> items, const MenuMetrics& metrics) noexcept {
    double width = metrics.min_width;
    double height = metrics.padding * 2.0;
    for (const auto& item : items) {
        height += (item.kind == MenuItemKind::separator) ? metrics.separator_height : metrics.item_height;
        const double est = static_cast<double>(item.label.size()) * 8.0 + 40.0;
        width = std::max(width, est);
    }
    return LayoutSize{width, height};
}

LayoutRect itemRectInPanel(
    const LayoutRect& panel_bounds,
    std::span<const MenuItem> items,
    std::size_t index,
    const MenuMetrics& metrics) noexcept {
    double y = panel_bounds.y + metrics.padding;
    for (std::size_t i = 0; i < index; ++i) {
        y += (items[i].kind == MenuItemKind::separator) ? metrics.separator_height : metrics.item_height;
    }
    const double h = (items[index].kind == MenuItemKind::separator) ? metrics.separator_height : metrics.item_height;
    return LayoutRect{panel_bounds.x + metrics.padding, y, std::max(0.0, panel_bounds.width - metrics.padding * 2.0), h};
}

std::optional<std::size_t> hitTestItem(
    const LayoutRect& panel_bounds,
    std::span<const MenuItem> items,
    LayoutPoint pos,
    const MenuMetrics& metrics) noexcept {
    if (!containsPoint(panel_bounds, pos)) return std::nullopt;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (containsPoint(itemRectInPanel(panel_bounds, items, i, metrics), pos)) {
            return i;
        }
    }
    return std::nullopt;
}

std::optional<std::size_t> firstSelectableIndex(std::span<const MenuItem> items) noexcept {
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (isSelectable(items[i])) return i;
    }
    return std::nullopt;
}

std::optional<std::size_t> stepSelectableIndex(
    std::span<const MenuItem> items,
    std::optional<std::size_t> current,
    int direction) noexcept {
    if (items.empty()) return std::nullopt;
    const std::size_t n = items.size();
    std::size_t idx = current.has_value()
        ? *current
        : (direction > 0 ? n - 1 : 0);
    for (std::size_t step = 0; step < n; ++step) {
        idx = direction > 0 ? (idx + 1) % n : (idx + n - 1) % n;
        if (isSelectable(items[idx])) return idx;
    }
    return std::nullopt;
}

std::optional<std::uint32_t> matchShortcutRecursive(std::span<const MenuItem> items, KeyChord chord) noexcept {
    for (const auto& item : items) {
        if (!item.enabled) continue;
        if (item.kind != MenuItemKind::separator && item.shortcut && *item.shortcut == chord) {
            return item.command_id;
        }
        if (item.kind == MenuItemKind::submenu && !item.submenu.empty()) {
            if (auto found = matchShortcutRecursive(item.submenu, chord)) {
                return found;
            }
        }
    }
    return std::nullopt;
}

struct OverlayLayer {
    OverlayId id{};
    OverlayKind kind{};
    LayoutRect bounds;
    std::vector<MenuItem> items;
    std::optional<std::size_t> highlighted_index;
    std::optional<std::size_t> parent_menu_bar_index;
    std::optional<std::size_t> opened_submenu_from_item;
    bool dismiss_on_outside_click{true};
};

} // namespace

Result<LayoutRect> computeOverlayBounds(const OverlayPlacement& placement) noexcept {
    if (!isFiniteNonNegative(placement.preferred_size.width) ||
        !isFiniteNonNegative(placement.preferred_size.height) ||
        !isFiniteNonNegative(placement.viewport.width) ||
        !isFiniteNonNegative(placement.viewport.height) ||
        !std::isfinite(placement.anchor.x) || !std::isfinite(placement.anchor.y) ||
        !isFiniteNonNegative(placement.anchor.width) || !isFiniteNonNegative(placement.anchor.height)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const double w = std::min(placement.preferred_size.width, placement.viewport.width);
    const double h = std::min(placement.preferred_size.height, placement.viewport.height);
    double x = 0.0;
    double y = 0.0;

    if (placement.prefer_right) {
        // 우측 우선 배치, 우측 공간 부족 시 좌측 반전
        x = placement.anchor.x + placement.anchor.width;
        if (x + w > placement.viewport.width && placement.anchor.x >= w) {
            x = placement.anchor.x - w;
        }
        y = placement.anchor.y;
    } else {
        // 하단 우선 배치, 하단 공간 부족 시 상단 반전
        x = placement.anchor.x;
        y = placement.anchor.y + placement.anchor.height;
        if (y + h > placement.viewport.height && placement.anchor.y >= h) {
            y = placement.anchor.y - h;
        }
    }

    x = std::clamp(x, 0.0, std::max(0.0, placement.viewport.width - w));
    y = std::clamp(y, 0.0, std::max(0.0, placement.viewport.height - h));
    return LayoutRect{x, y, w, h};
}

struct OverlayManager::Impl {
    MenuMetrics metrics;
    OverlayId next_id{1};
    std::vector<MenuBarItem> menu_bar;
    std::vector<OverlayLayer> stack;
    std::optional<ComponentHandle> saved_focus;

    explicit Impl(MenuMetrics m) noexcept : metrics(m) {}

    OverlayEventResult finishCloseIfEmpty() noexcept {
        OverlayEventResult res;
        res.consumed = true;
        if (stack.empty()) {
            res.stack_closed = true;
            res.restore_focus = saved_focus;
            saved_focus.reset();
        }
        return res;
    }

    Result<OverlayId> openSubmenuForLayer(std::size_t layer_index, std::size_t item_index, LayoutSize viewport) {
        if (layer_index >= stack.size() || item_index >= stack[layer_index].items.size()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const auto& item = stack[layer_index].items[item_index];
        if (!item.enabled || item.kind != MenuItemKind::submenu || item.submenu.empty()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        // 동일 깊이 이상의 기존 서브메뉴 닫기
        if (layer_index + 1 < stack.size()) {
            stack.resize(layer_index + 1);
        }

        const LayoutRect anchor = itemRectInPanel(stack[layer_index].bounds, stack[layer_index].items, item_index, metrics);
        const LayoutSize size = measureMenuSize(item.submenu, metrics);
        const auto bounds = computeOverlayBounds(OverlayPlacement{anchor, size, viewport, true});
        if (!bounds) return std::unexpected(bounds.error());

        try {
            OverlayLayer sub;
            sub.id = next_id++;
            sub.kind = OverlayKind::submenu;
            sub.bounds = *bounds;
            sub.items = item.submenu;
            sub.highlighted_index = firstSelectableIndex(sub.items);
            sub.dismiss_on_outside_click = true;
            stack[layer_index].opened_submenu_from_item = item_index;
            stack.push_back(std::move(sub));
            return stack.back().id;
        } catch (const std::bad_alloc&) {
            return std::unexpected(ErrorCode::out_of_memory);
        }
    }
};

OverlayManager::OverlayManager(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
OverlayManager::~OverlayManager() noexcept = default;

Result<std::unique_ptr<OverlayManager>> OverlayManager::create(MenuMetrics metrics) {
    if (!isFiniteNonNegative(metrics.item_height) || metrics.item_height <= 0.0 ||
        !isFiniteNonNegative(metrics.separator_height) || metrics.separator_height <= 0.0 ||
        !isFiniteNonNegative(metrics.min_width) || metrics.min_width <= 0.0 ||
        !isFiniteNonNegative(metrics.padding) ||
        !isFiniteNonNegative(metrics.menu_bar_height) || metrics.menu_bar_height <= 0.0 ||
        !isFiniteNonNegative(metrics.menu_bar_item_width) || metrics.menu_bar_item_width <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    try {
        return std::unique_ptr<OverlayManager>(new OverlayManager(std::make_unique<Impl>(metrics)));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

bool OverlayManager::hasOpenOverlays() const noexcept { return !impl_->stack.empty(); }
std::size_t OverlayManager::depth() const noexcept { return impl_->stack.size(); }

std::optional<OverlayId> OverlayManager::topmost() const noexcept {
    if (impl_->stack.empty()) return std::nullopt;
    return impl_->stack.back().id;
}

std::optional<ComponentHandle> OverlayManager::savedFocus() const noexcept {
    return impl_->saved_focus;
}

std::vector<OverlayLayerSnapshot> OverlayManager::layers() const {
    std::vector<OverlayLayerSnapshot> out;
    out.reserve(impl_->stack.size());
    for (const auto& layer : impl_->stack) {
        out.push_back(OverlayLayerSnapshot{
            layer.id,
            layer.kind,
            layer.bounds,
            layer.highlighted_index,
            layer.items.size(),
            layer.dismiss_on_outside_click,
        });
    }
    return out;
}

Result<void> OverlayManager::setMenuBar(std::span<const MenuBarItem> menus) {
    try {
        impl_->menu_bar.assign(menus.begin(), menus.end());
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<OverlayId> OverlayManager::openMenuBarMenu(
    std::size_t menu_index,
    LayoutSize viewport,
    std::optional<ComponentHandle> restore_focus) {
    if (menu_index >= impl_->menu_bar.size() || !impl_->menu_bar[menu_index].enabled) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const auto& menu = impl_->menu_bar[menu_index];
    const LayoutRect anchor{
        static_cast<double>(menu_index) * impl_->metrics.menu_bar_item_width,
        0.0,
        impl_->metrics.menu_bar_item_width,
        impl_->metrics.menu_bar_height,
    };
    const LayoutSize size = measureMenuSize(menu.items, impl_->metrics);
    const auto bounds = computeOverlayBounds(OverlayPlacement{anchor, size, viewport, false});
    if (!bounds) return std::unexpected(bounds.error());

    try {
        const auto preserved_focus = impl_->stack.empty() ? restore_focus : impl_->saved_focus;
        impl_->stack.clear();
        impl_->saved_focus = preserved_focus;

        OverlayLayer layer;
        layer.id = impl_->next_id++;
        layer.kind = OverlayKind::menu_dropdown;
        layer.bounds = *bounds;
        layer.items = menu.items;
        layer.highlighted_index = firstSelectableIndex(layer.items);
        layer.parent_menu_bar_index = menu_index;
        layer.dismiss_on_outside_click = true;
        impl_->stack.push_back(std::move(layer));
        return impl_->stack.back().id;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<OverlayId> OverlayManager::openContextMenu(
    LayoutPoint position,
    LayoutSize viewport,
    std::span<const MenuItem> items,
    std::optional<ComponentHandle> restore_focus) {
    if (items.empty()) return std::unexpected(ErrorCode::invalid_argument);
    const LayoutSize size = measureMenuSize(items, impl_->metrics);
    const auto bounds = computeOverlayBounds(OverlayPlacement{LayoutRect{position.x, position.y, 0.0, 0.0}, size, viewport, false});
    if (!bounds) return std::unexpected(bounds.error());

    try {
        const auto preserved_focus = impl_->stack.empty() ? restore_focus : impl_->saved_focus;
        impl_->stack.clear();
        impl_->saved_focus = preserved_focus;

        OverlayLayer layer;
        layer.id = impl_->next_id++;
        layer.kind = OverlayKind::context_menu;
        layer.bounds = *bounds;
        layer.items.assign(items.begin(), items.end());
        layer.highlighted_index = firstSelectableIndex(layer.items);
        layer.dismiss_on_outside_click = true;
        impl_->stack.push_back(std::move(layer));
        return impl_->stack.back().id;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<OverlayId> OverlayManager::openPopup(
    OverlayKind kind,
    const OverlayPlacement& placement,
    bool dismiss_on_outside_click,
    std::optional<ComponentHandle> restore_focus) {
    const auto bounds = computeOverlayBounds(placement);
    if (!bounds) return std::unexpected(bounds.error());

    try {
        if (impl_->stack.empty()) {
            impl_->saved_focus = restore_focus;
        }
        OverlayLayer layer;
        layer.id = impl_->next_id++;
        layer.kind = kind;
        layer.bounds = *bounds;
        layer.dismiss_on_outside_click = dismiss_on_outside_click;
        impl_->stack.push_back(std::move(layer));
        return impl_->stack.back().id;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<OverlayEventResult> OverlayManager::closeOverlay(OverlayId id) {
    auto it = std::find_if(impl_->stack.begin(), impl_->stack.end(), [id](const OverlayLayer& l) { return l.id == id; });
    if (it == impl_->stack.end()) return std::unexpected(ErrorCode::stale_handle);
    // 해당 오버레이와 그 위의 자식 오버레이(서브메뉴 등)까지 함께 닫기
    impl_->stack.erase(it, impl_->stack.end());
    if (!impl_->stack.empty()) {
        impl_->stack.back().opened_submenu_from_item.reset();
    }
    return impl_->finishCloseIfEmpty();
}

OverlayEventResult OverlayManager::closeTopmost() {
    if (impl_->stack.empty()) return {};
    impl_->stack.pop_back();
    if (!impl_->stack.empty()) {
        impl_->stack.back().opened_submenu_from_item.reset();
    }
    return impl_->finishCloseIfEmpty();
}

OverlayEventResult OverlayManager::closeAll() {
    if (impl_->stack.empty()) return {};
    impl_->stack.clear();
    return impl_->finishCloseIfEmpty();
}

Result<OverlayEventResult> OverlayManager::handlePointer(
    PointerAction action,
    LayoutPoint position,
    LayoutSize viewport) {
    if (impl_->stack.empty()) return OverlayEventResult{};

    // 최상위(topmost) 레이어부터 역순으로 히트 테스트
    std::optional<std::size_t> hit_layer;
    for (std::size_t i = impl_->stack.size(); i-- > 0;) {
        if (containsPoint(impl_->stack[i].bounds, position)) {
            hit_layer = i;
            break;
        }
    }

    if (!hit_layer.has_value()) {
        if (action == PointerAction::down) {
            if (impl_->stack.back().dismiss_on_outside_click) {
                return closeAll();
            }
            // modal 등 바깥 클릭 닫기 비활성 시 이벤트만 소비(차단)
            return OverlayEventResult{true, std::nullopt, std::nullopt, false};
        }
        return OverlayEventResult{false, std::nullopt, std::nullopt, false};
    }

    const std::size_t idx = *hit_layer;
    auto& layer = impl_->stack[idx];
    const auto hit_item = hitTestItem(layer.bounds, layer.items, position, impl_->metrics);

    if (action == PointerAction::move) {
        if (hit_item) {
            const auto& item = layer.items[*hit_item];
            if (isSelectable(item)) {
                layer.highlighted_index = *hit_item;
                if (item.kind == MenuItemKind::submenu && !item.submenu.empty()) {
                    if (layer.opened_submenu_from_item != *hit_item) {
                        auto opened = impl_->openSubmenuForLayer(idx, *hit_item, viewport);
                        if (!opened) return std::unexpected(opened.error());
                    }
                } else if (idx + 1 < impl_->stack.size()) {
                    impl_->stack.resize(idx + 1);
                    impl_->stack[idx].opened_submenu_from_item.reset();
                }
            }
        }
        return OverlayEventResult{true, std::nullopt, std::nullopt, false};
    }

    if (action == PointerAction::down) {
        if (!hit_item) {
            return OverlayEventResult{true, std::nullopt, std::nullopt, false};
        }
        const auto& item = layer.items[*hit_item];
        if (!isSelectable(item)) {
            // 비활성 항목/구분선 클릭은 소비하되 닫지 않음
            return OverlayEventResult{true, std::nullopt, std::nullopt, false};
        }
        if (item.kind == MenuItemKind::submenu && !item.submenu.empty()) {
            layer.highlighted_index = *hit_item;
            auto opened = impl_->openSubmenuForLayer(idx, *hit_item, viewport);
            if (!opened) return std::unexpected(opened.error());
            return OverlayEventResult{true, std::nullopt, std::nullopt, false};
        }
        // 실행 항목 활성화 -> 스택 전체 닫고 포커스 복원
        const std::uint32_t cmd = item.command_id;
        OverlayEventResult res = closeAll();
        res.activated_command_id = cmd;
        return res;
    }

    return OverlayEventResult{true, std::nullopt, std::nullopt, false};
}

Result<OverlayEventResult> OverlayManager::handleKey(
    KeyAction action,
    KeyChord chord,
    LayoutSize viewport) {
    if (action != KeyAction::down) {
        return OverlayEventResult{!impl_->stack.empty(), std::nullopt, std::nullopt, false};
    }

    // 1) 단축키 우선 확인 (오버레이 열림 여부와 무관하게 활성 단축키 실행)
    if (chord.modifiers != KeyModifiers::none) {
        if (const auto cmd = matchShortcut(chord)) {
            OverlayEventResult res = impl_->stack.empty() ? OverlayEventResult{true, std::nullopt, std::nullopt, false} : closeAll();
            res.activated_command_id = *cmd;
            return res;
        }
    }

    if (impl_->stack.empty()) return OverlayEventResult{};

    // 2) Esc: 최상위 레이어 한 단계만 닫기 (서브메뉴 -> 부모 메뉴 -> 전체 닫기 및 포커스 복원)
    if (chord.key == keyCode(LogicalKey::escape)) {
        return closeTopmost();
    }

    auto& top = impl_->stack.back();

    // 3) Up / Down: 활성 항목 순환 탐색
    if (chord.key == keyCode(LogicalKey::down)) {
        top.highlighted_index = stepSelectableIndex(top.items, top.highlighted_index, +1);
        return OverlayEventResult{true, std::nullopt, std::nullopt, false};
    }
    if (chord.key == keyCode(LogicalKey::up)) {
        top.highlighted_index = stepSelectableIndex(top.items, top.highlighted_index, -1);
        return OverlayEventResult{true, std::nullopt, std::nullopt, false};
    }

    // 4) Right: 서브메뉴 열기 또는 MenuBar 다음 메뉴 전환
    if (chord.key == keyCode(LogicalKey::right)) {
        if (top.highlighted_index && *top.highlighted_index < top.items.size()) {
            const auto& item = top.items[*top.highlighted_index];
            if (item.enabled && item.kind == MenuItemKind::submenu && !item.submenu.empty()) {
                auto opened = impl_->openSubmenuForLayer(impl_->stack.size() - 1, *top.highlighted_index, viewport);
                if (!opened) return std::unexpected(opened.error());
                return OverlayEventResult{true, std::nullopt, std::nullopt, false};
            }
        }
        if (!impl_->menu_bar.empty() && impl_->stack.front().parent_menu_bar_index) {
            const std::size_t n = impl_->menu_bar.size();
            std::size_t cur = *impl_->stack.front().parent_menu_bar_index;
            for (std::size_t step = 0; step < n; ++step) {
                cur = (cur + 1) % n;
                if (impl_->menu_bar[cur].enabled) {
                    auto opened = openMenuBarMenu(cur, viewport, impl_->saved_focus);
                    if (!opened) return std::unexpected(opened.error());
                    break;
                }
            }
        }
        return OverlayEventResult{true, std::nullopt, std::nullopt, false};
    }

    // 5) Left: 서브메뉴 닫기 또는 MenuBar 이전 메뉴 전환
    if (chord.key == keyCode(LogicalKey::left)) {
        if (impl_->stack.size() > 1) {
            return closeTopmost();
        }
        if (!impl_->menu_bar.empty() && impl_->stack.front().parent_menu_bar_index) {
            const std::size_t n = impl_->menu_bar.size();
            std::size_t cur = *impl_->stack.front().parent_menu_bar_index;
            for (std::size_t step = 0; step < n; ++step) {
                cur = (cur + n - 1) % n;
                if (impl_->menu_bar[cur].enabled) {
                    auto opened = openMenuBarMenu(cur, viewport, impl_->saved_focus);
                    if (!opened) return std::unexpected(opened.error());
                    break;
                }
            }
        }
        return OverlayEventResult{true, std::nullopt, std::nullopt, false};
    }

    // 6) Enter / Space: 서브메뉴 열기 또는 명령 실행
    if (chord.key == keyCode(LogicalKey::enter) || chord.key == keyCode(LogicalKey::space)) {
        if (top.highlighted_index && *top.highlighted_index < top.items.size()) {
            const auto& item = top.items[*top.highlighted_index];
            if (isSelectable(item)) {
                if (item.kind == MenuItemKind::submenu && !item.submenu.empty()) {
                    auto opened = impl_->openSubmenuForLayer(impl_->stack.size() - 1, *top.highlighted_index, viewport);
                    if (!opened) return std::unexpected(opened.error());
                    return OverlayEventResult{true, std::nullopt, std::nullopt, false};
                }
                const std::uint32_t cmd = item.command_id;
                OverlayEventResult res = closeAll();
                res.activated_command_id = cmd;
                return res;
            }
        }
        return OverlayEventResult{true, std::nullopt, std::nullopt, false};
    }

    return OverlayEventResult{true, std::nullopt, std::nullopt, false};
}

std::optional<std::uint32_t> OverlayManager::matchShortcut(KeyChord chord) const noexcept {
    // 최상위 열린 오버레이 우선
    for (std::size_t i = impl_->stack.size(); i-- > 0;) {
        if (auto cmd = matchShortcutRecursive(impl_->stack[i].items, chord)) {
            return cmd;
        }
    }
    // MenuBar 전체 검색
    for (const auto& menu : impl_->menu_bar) {
        if (!menu.enabled) continue;
        if (auto cmd = matchShortcutRecursive(menu.items, chord)) {
            return cmd;
        }
    }
    return std::nullopt;
}

Result<std::vector<RenderCommand>> OverlayManager::buildDisplayList(
    LayoutSize viewport,
    OverlayRenderStyle style) const {
    if (!isFiniteNonNegative(viewport.width) || !isFiniteNonNegative(viewport.height)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    try {
        std::vector<RenderCommand> cmds;
        if (impl_->stack.empty()) return cmds;

        cmds.push_back(PushClip{LayoutRect{0.0, 0.0, viewport.width, viewport.height}});
        for (const auto& layer : impl_->stack) {
            cmds.push_back(PushClip{layer.bounds});
            cmds.push_back(FillRect{layer.bounds, style.panel_background});
            for (std::size_t i = 0; i < layer.items.size(); ++i) {
                const auto& item = layer.items[i];
                const LayoutRect r = itemRectInPanel(layer.bounds, layer.items, i, impl_->metrics);
                if (item.kind == MenuItemKind::separator) {
                    cmds.push_back(FillRect{LayoutRect{r.x, r.y + r.height * 0.5, r.width, 1.0}, style.separator_color});
                    continue;
                }
                if (layer.highlighted_index && *layer.highlighted_index == i) {
                    cmds.push_back(FillRect{r, style.highlight_background});
                }
                if (!item.label.empty()) {
                    cmds.push_back(DrawText{
                        r,
                        style.font,
                        style.font_size,
                        item.label,
                        item.enabled ? style.text_color : style.disabled_text_color,
                    });
                }
            }
            cmds.push_back(PopClip{});
        }
        cmds.push_back(PopClip{});
        return cmds;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

} // namespace graphics_ui::core
