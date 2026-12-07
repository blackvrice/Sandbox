#include <graphics-ui/core/multi_selection.hpp>

#include <algorithm>
#include <new>
#include <unordered_map>
#include <unordered_set>

namespace graphics_ui::core {
namespace {

bool hasModifier(KeyModifiers mods, KeyModifiers flag) noexcept {
    return (static_cast<unsigned>(mods) & static_cast<unsigned>(flag)) != 0;
}

} // namespace

struct MultiSelectionModel::Impl {
    MultiSelectionOptions options;
    std::unordered_set<ListItemKey> all_keys;
    std::vector<ListItemKey> visible_order;
    std::unordered_map<ListItemKey, std::size_t> visible_index;

    std::unordered_set<ListItemKey> selected;
    std::optional<ListItemKey> anchor;
    std::optional<ListItemKey> focused;
    std::uint64_t revision{};

    explicit Impl(MultiSelectionOptions opt) noexcept : options(opt) {}

    bool isVisible(ListItemKey key) const noexcept {
        return visible_index.find(key) != visible_index.end();
    }

    bool isKnown(ListItemKey key) const noexcept {
        return all_keys.find(key) != all_keys.end();
    }

    std::size_t countVisibleSelected() const noexcept {
        std::size_t count = 0;
        if (selected.size() <= visible_order.size()) {
            for (const auto key : selected) {
                if (visible_index.find(key) != visible_index.end()) ++count;
            }
        } else {
            for (const auto key : visible_order) {
                if (selected.find(key) != selected.end()) ++count;
            }
        }
        return count;
    }
};

MultiSelectionModel::MultiSelectionModel(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
MultiSelectionModel::~MultiSelectionModel() noexcept = default;

Result<std::unique_ptr<MultiSelectionModel>> MultiSelectionModel::create(MultiSelectionOptions options) {
    if (options.page_step == 0) return std::unexpected(ErrorCode::invalid_argument);
    try {
        return std::unique_ptr<MultiSelectionModel>(new MultiSelectionModel(std::make_unique<Impl>(options)));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

std::uint64_t MultiSelectionModel::revision() const noexcept { return impl_->revision; }
HiddenSelectionPolicy MultiSelectionModel::hiddenPolicy() const noexcept { return impl_->options.hidden_policy; }
std::size_t MultiSelectionModel::selectedCount() const noexcept { return impl_->selected.size(); }
std::size_t MultiSelectionModel::visibleSelectedCount() const noexcept { return impl_->countVisibleSelected(); }
std::size_t MultiSelectionModel::visibleCount() const noexcept { return impl_->visible_order.size(); }

bool MultiSelectionModel::isSelected(ListItemKey key) const noexcept {
    return impl_->selected.find(key) != impl_->selected.end();
}

std::optional<ListItemKey> MultiSelectionModel::anchor() const noexcept { return impl_->anchor; }
std::optional<ListItemKey> MultiSelectionModel::focused() const noexcept { return impl_->focused; }

Result<std::vector<ListItemKey>> MultiSelectionModel::selectedVisibleKeys() const {
    try {
        std::vector<ListItemKey> out;
        out.reserve(std::min(impl_->selected.size(), impl_->visible_order.size()));
        for (const auto key : impl_->visible_order) {
            if (impl_->selected.find(key) != impl_->selected.end()) {
                out.push_back(key);
            }
        }
        return out;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> MultiSelectionModel::syncProjection(
    std::span<const ListItemKey> all_model_keys,
    std::span<const ListItemKey> visible_ordered_keys) {
    try {
        // 사전 스테이징으로 강한 예외 안전성 보장
        std::unordered_set<ListItemKey> next_all;
        next_all.reserve(all_model_keys.size());
        for (const auto key : all_model_keys) {
            if (!next_all.insert(key).second) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
        }

        std::vector<ListItemKey> next_visible;
        next_visible.reserve(visible_ordered_keys.size());
        std::unordered_map<ListItemKey, std::size_t> next_vis_idx;
        next_vis_idx.reserve(visible_ordered_keys.size());
        for (std::size_t i = 0; i < visible_ordered_keys.size(); ++i) {
            const auto key = visible_ordered_keys[i];
            if (next_all.find(key) == next_all.end()) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            if (!next_vis_idx.emplace(key, i).second) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            next_visible.push_back(key);
        }

        // 선택 집합 필터링 (삭제 키 항상 제거, 숨겨진 키는 정책 적용)
        std::unordered_set<ListItemKey> next_selected;
        next_selected.reserve(impl_->selected.size());
        bool selection_pruned = false;
        for (const auto key : impl_->selected) {
            const bool alive = next_all.find(key) != next_all.end();
            const bool vis = next_vis_idx.find(key) != next_vis_idx.end();
            if (alive && (impl_->options.hidden_policy == HiddenSelectionPolicy::preserve_hidden || vis)) {
                next_selected.insert(key);
            } else {
                selection_pruned = true;
            }
        }

        // anchor / focused 정리
        std::optional<ListItemKey> next_anchor = impl_->anchor;
        if (next_anchor && (next_all.find(*next_anchor) == next_all.end() ||
                            (impl_->options.hidden_policy == HiddenSelectionPolicy::deselect_hidden &&
                             next_vis_idx.find(*next_anchor) == next_vis_idx.end()))) {
            next_anchor.reset();
        }

        std::optional<ListItemKey> next_focused = impl_->focused;
        if (next_focused && next_all.find(*next_focused) == next_all.end()) {
            // 삭제된 포커스는 이전 가시 위치의 인접 생존 항목으로 결정적 복구
            if (!next_visible.empty()) {
                const auto old_it = impl_->visible_index.find(*next_focused);
                if (old_it != impl_->visible_index.end()) {
                    const std::size_t clamped = std::min(old_it->second, next_visible.size() - 1);
                    next_focused = next_visible[clamped];
                } else {
                    next_focused = next_visible.front();
                }
            } else {
                next_focused.reset();
            }
        }

        // 커밋 단계 (noexcept)
        impl_->all_keys = std::move(next_all);
        impl_->visible_order = std::move(next_visible);
        impl_->visible_index = std::move(next_vis_idx);
        impl_->selected = std::move(next_selected);
        impl_->anchor = next_anchor;
        impl_->focused = next_focused;
        if (selection_pruned) {
            ++impl_->revision;
        }
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<std::uint64_t> MultiSelectionModel::selectSingle(ListItemKey key) {
    if (!impl_->isKnown(key)) return std::unexpected(ErrorCode::invalid_argument);
    try {
        std::unordered_set<ListItemKey> next;
        next.insert(key);
        impl_->selected = std::move(next);
        impl_->anchor = key;
        impl_->focused = key;
        return ++impl_->revision;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<std::uint64_t> MultiSelectionModel::toggle(ListItemKey key) {
    if (!impl_->isKnown(key)) return std::unexpected(ErrorCode::invalid_argument);
    try {
        if (auto it = impl_->selected.find(key); it != impl_->selected.end()) {
            impl_->selected.erase(it);
        } else {
            impl_->selected.insert(key);
        }
        impl_->anchor = key;
        impl_->focused = key;
        return ++impl_->revision;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<std::uint64_t> MultiSelectionModel::selectRangeTo(ListItemKey target, bool additive) {
    const auto target_it = impl_->visible_index.find(target);
    if (target_it == impl_->visible_index.end()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    // anchor가 유효한 가시 항목이면 사용, 아니면 focused 또는 target을 anchor로 채택
    std::size_t anchor_idx = target_it->second;
    ListItemKey effective_anchor = target;
    if (impl_->anchor) {
        if (const auto a_it = impl_->visible_index.find(*impl_->anchor); a_it != impl_->visible_index.end()) {
            anchor_idx = a_it->second;
            effective_anchor = *impl_->anchor;
        }
    } else if (impl_->focused) {
        if (const auto f_it = impl_->visible_index.find(*impl_->focused); f_it != impl_->visible_index.end()) {
            anchor_idx = f_it->second;
            effective_anchor = *impl_->focused;
        }
    }

    const std::size_t lo = std::min(anchor_idx, target_it->second);
    const std::size_t hi = std::max(anchor_idx, target_it->second);

    try {
        std::unordered_set<ListItemKey> next;
        if (additive) {
            next = impl_->selected;
        } else if (impl_->options.hidden_policy == HiddenSelectionPolicy::preserve_hidden) {
            // 비가산 범위 선택 시에도 숨겨진 키는 정책에 따라 보존
            for (const auto key : impl_->selected) {
                if (!impl_->isVisible(key)) next.insert(key);
            }
        }
        next.reserve(next.size() + (hi - lo + 1));
        for (std::size_t i = lo; i <= hi; ++i) {
            next.insert(impl_->visible_order[i]);
        }

        impl_->selected = std::move(next);
        impl_->anchor = effective_anchor;
        impl_->focused = target;
        return ++impl_->revision;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<std::uint64_t> MultiSelectionModel::selectAllVisible() {
    try {
        std::unordered_set<ListItemKey> next;
        if (impl_->options.hidden_policy == HiddenSelectionPolicy::preserve_hidden) {
            next = impl_->selected;
        }
        next.reserve(next.size() + impl_->visible_order.size());
        for (const auto key : impl_->visible_order) {
            next.insert(key);
        }
        impl_->selected = std::move(next);
        if (!impl_->visible_order.empty()) {
            if (!impl_->anchor) impl_->anchor = impl_->visible_order.front();
            if (!impl_->focused) impl_->focused = impl_->visible_order.back();
        }
        return ++impl_->revision;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

std::uint64_t MultiSelectionModel::clearSelection() noexcept {
    if (!impl_->selected.empty() || impl_->anchor.has_value()) {
        impl_->selected.clear();
        impl_->anchor.reset();
        ++impl_->revision;
    }
    return impl_->revision;
}

Result<std::uint64_t> MultiSelectionModel::setFocused(std::optional<ListItemKey> key) noexcept {
    if (key && !impl_->isKnown(*key)) return std::unexpected(ErrorCode::invalid_argument);
    if (impl_->focused != key) {
        impl_->focused = key;
        ++impl_->revision;
    }
    return impl_->revision;
}

Result<std::uint64_t> MultiSelectionModel::applyBatch(
    std::uint64_t expected_revision,
    std::span<const SelectionDelta> deltas) {
    if (expected_revision != impl_->revision) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (deltas.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& d : deltas) {
        if (!impl_->isKnown(d.key)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    try {
        std::unordered_set<ListItemKey> next = impl_->selected;
        for (const auto& d : deltas) {
            switch (d.op) {
            case SelectionDeltaOp::add:
                next.insert(d.key);
                break;
            case SelectionDeltaOp::remove:
                next.erase(d.key);
                break;
            case SelectionDeltaOp::toggle:
                if (auto it = next.find(d.key); it != next.end()) next.erase(it);
                else next.insert(d.key);
                break;
            }
        }
        impl_->selected = std::move(next);
        impl_->focused = deltas.back().key;
        impl_->anchor = deltas.back().key;
        return ++impl_->revision;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<SelectionKeyResult> MultiSelectionModel::handleKey(KeyAction action, KeyChord chord) {
    if (action != KeyAction::down) return SelectionKeyResult{false, false, false, std::nullopt, impl_->revision};

    const bool ctrl = hasModifier(chord.modifiers, KeyModifiers::control);
    const bool shift = hasModifier(chord.modifiers, KeyModifiers::shift);

    if (ctrl && !shift && chord.key == keyCode(LogicalKey::a)) {
        auto rev = selectAllVisible();
        if (!rev) return std::unexpected(rev.error());
        return SelectionKeyResult{true, true, false, impl_->focused, *rev};
    }

    if (chord.key == keyCode(LogicalKey::escape)) {
        const auto before = impl_->revision;
        const auto after = clearSelection();
        return SelectionKeyResult{true, after != before, false, std::nullopt, after};
    }

    if (impl_->visible_order.empty()) {
        return SelectionKeyResult{false, false, false, std::nullopt, impl_->revision};
    }

    // Space: Ctrl+Space는 포커스 항목 토글, 일반 Space는 포커스 항목 선택
    if (chord.key == keyCode(LogicalKey::space)) {
        const ListItemKey target = (impl_->focused && impl_->isVisible(*impl_->focused))
            ? *impl_->focused
            : impl_->visible_order.front();
        auto rev = ctrl ? toggle(target) : selectSingle(target);
        if (!rev) return std::unexpected(rev.error());
        return SelectionKeyResult{true, true, false, target, *rev};
    }

    // 방향/페이지 탐색 키
    std::size_t cur_idx = 0;
    bool has_cur = false;
    if (impl_->focused) {
        if (const auto it = impl_->visible_index.find(*impl_->focused); it != impl_->visible_index.end()) {
            cur_idx = it->second;
            has_cur = true;
        }
    }

    const std::size_t last_idx = impl_->visible_order.size() - 1;
    std::optional<std::size_t> next_idx;
    if (chord.key == keyCode(LogicalKey::down)) {
        next_idx = has_cur ? std::min(last_idx, cur_idx + 1) : std::size_t{0};
    } else if (chord.key == keyCode(LogicalKey::up)) {
        next_idx = has_cur ? (cur_idx > 0 ? cur_idx - 1 : std::size_t{0}) : last_idx;
    } else if (chord.key == keyCode(LogicalKey::home)) {
        next_idx = std::size_t{0};
    } else if (chord.key == keyCode(LogicalKey::end)) {
        next_idx = last_idx;
    } else if (chord.key == keyCode(LogicalKey::page_down)) {
        next_idx = has_cur ? std::min(last_idx, cur_idx + impl_->options.page_step) : std::size_t{0};
    } else if (chord.key == keyCode(LogicalKey::page_up)) {
        next_idx = has_cur ? (cur_idx > impl_->options.page_step ? cur_idx - impl_->options.page_step : std::size_t{0}) : std::size_t{0};
    }

    if (!next_idx.has_value()) {
        return SelectionKeyResult{false, false, false, std::nullopt, impl_->revision};
    }

    const ListItemKey target = impl_->visible_order[*next_idx];
    if (shift) {
        auto rev = selectRangeTo(target, ctrl);
        if (!rev) return std::unexpected(rev.error());
        return SelectionKeyResult{true, true, true, target, *rev};
    }
    if (ctrl) {
        // Ctrl+방향키: 선택은 유지하고 포커스만 이동
        const bool moved = impl_->focused != target;
        auto rev = setFocused(target);
        if (!rev) return std::unexpected(rev.error());
        return SelectionKeyResult{true, false, moved, target, *rev};
    }
    auto rev = selectSingle(target);
    if (!rev) return std::unexpected(rev.error());
    return SelectionKeyResult{true, true, true, target, *rev};
}

} // namespace graphics_ui::core
