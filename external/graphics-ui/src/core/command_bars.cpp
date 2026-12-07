#include <graphics-ui/core/command_bars.hpp>

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace graphics_ui::core {
namespace {

bool isValidRect(LayoutRect r) noexcept {
    return std::isfinite(r.x) && std::isfinite(r.y) &&
           std::isfinite(r.width) && std::isfinite(r.height) &&
           r.width >= 0.0 && r.height >= 0.0;
}

bool isValidUtf8(std::string_view text) noexcept {
    std::size_t i = 0;
    while (i < text.size()) {
        const auto c0 = static_cast<unsigned char>(text[i]);
        if (c0 <= 0x7F) {
            ++i;
            continue;
        }
        if (c0 >= 0xC2 && c0 <= 0xDF) {
            if (i + 1 >= text.size()) {
                return false;
            }
            if ((static_cast<unsigned char>(text[i + 1]) & 0xC0) != 0x80) {
                return false;
            }
            i += 2;
            continue;
        }
        if (c0 >= 0xE0 && c0 <= 0xEF) {
            if (i + 2 >= text.size()) {
                return false;
            }
            const auto c1 = static_cast<unsigned char>(text[i + 1]);
            const auto c2 = static_cast<unsigned char>(text[i + 2]);
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) {
                return false;
            }
            if ((c0 == 0xE0 && c1 < 0xA0) || (c0 == 0xED && c1 >= 0xA0)) {
                return false;
            }
            i += 3;
            continue;
        }
        if (c0 >= 0xF0 && c0 <= 0xF4) {
            if (i + 3 >= text.size()) {
                return false;
            }
            const auto c1 = static_cast<unsigned char>(text[i + 1]);
            const auto c2 = static_cast<unsigned char>(text[i + 2]);
            const auto c3 = static_cast<unsigned char>(text[i + 3]);
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) {
                return false;
            }
            if ((c0 == 0xF0 && c1 < 0x90) || (c0 == 0xF4 && c1 > 0x8F)) {
                return false;
            }
            i += 4;
            continue;
        }
        return false;
    }
    return true;
}

} // namespace

// ---------- CommandRegistry ----------

struct CommandRegistry::Impl {
    struct Entry {
        CommandSpec spec;
        ActionCallback callback;
    };
    std::unordered_map<CommandId, Entry> commands;
    std::vector<CommandId> order;
    std::uint64_t revision{1};
};

CommandRegistry::CommandRegistry(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
CommandRegistry::~CommandRegistry() noexcept = default;

Result<std::unique_ptr<CommandRegistry>> CommandRegistry::create() {
    return std::unique_ptr<CommandRegistry>(new CommandRegistry(std::make_unique<Impl>()));
}

std::uint64_t CommandRegistry::revision() const noexcept { return impl_->revision; }
std::size_t CommandRegistry::commandCount() const noexcept { return impl_->commands.size(); }

std::optional<CommandSpec> CommandRegistry::find(CommandId id) const {
    const auto it = impl_->commands.find(id);
    if (it == impl_->commands.end()) {
        return std::nullopt;
    }
    return it->second.spec;
}

Result<void> CommandRegistry::registerCommand(CommandSpec spec, ActionCallback callback) {
    if (spec.id == 0 || !isValidUtf8(spec.label)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (spec.checked && !spec.checkable) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (impl_->commands.contains(spec.id)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const CommandId id = spec.id;
    impl_->commands.emplace(id, Impl::Entry{std::move(spec), std::move(callback)});
    impl_->order.push_back(id);
    ++impl_->revision;
    return {};
}

Result<void> CommandRegistry::setEnabled(CommandId id, bool enabled) noexcept {
    auto it = impl_->commands.find(id);
    if (it == impl_->commands.end()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (it->second.spec.enabled != enabled) {
        it->second.spec.enabled = enabled;
        ++impl_->revision;
    }
    return {};
}

Result<void> CommandRegistry::setChecked(CommandId id, bool checked) noexcept {
    auto it = impl_->commands.find(id);
    if (it == impl_->commands.end()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!it->second.spec.checkable) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (it->second.spec.checked != checked) {
        it->second.spec.checked = checked;
        ++impl_->revision;
    }
    return {};
}

Result<void> CommandRegistry::setLabel(CommandId id, std::string_view label) {
    if (!isValidUtf8(label)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto it = impl_->commands.find(id);
    if (it == impl_->commands.end()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (it->second.spec.label != label) {
        it->second.spec.label.assign(label);
        ++impl_->revision;
    }
    return {};
}

Result<bool> CommandRegistry::invoke(CommandId id) {
    auto it = impl_->commands.find(id);
    if (it == impl_->commands.end()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!it->second.spec.enabled) {
        return false;
    }
    if (it->second.spec.checkable) {
        it->second.spec.checked = !it->second.spec.checked;
        ++impl_->revision;
    }
    const bool checked = it->second.spec.checked;
    auto cb = it->second.callback;
    if (cb) {
        cb(id, checked);
    }
    return true;
}

Result<std::optional<CommandId>> CommandRegistry::dispatchShortcut(KeyAction action, KeyChord chord) {
    if (action != KeyAction::down) {
        return std::optional<CommandId>{};
    }
    for (CommandId id : impl_->order) {
        const auto it = impl_->commands.find(id);
        if (it == impl_->commands.end()) {
            continue;
        }
        const auto& spec = it->second.spec;
        if (spec.enabled && spec.shortcut.has_value() && *spec.shortcut == chord) {
            auto ok = invoke(id);
            if (!ok) {
                return std::unexpected(ok.error());
            }
            return std::optional<CommandId>{id};
        }
    }
    return std::optional<CommandId>{};
}

// ---------- ToolbarModel ----------

struct ToolbarModel::Impl {
    std::vector<ToolbarItemSpec> items;
    double item_gap{4.0};
    std::optional<CommandId> focused_command;
    std::uint64_t revision{1};

    [[nodiscard]] std::vector<CommandId> enabledCommands(const CommandRegistry& registry) const {
        std::vector<CommandId> out;
        for (const auto& item : items) {
            if (item.is_separator) {
                continue;
            }
            if (auto cmd = registry.find(item.command_id); cmd && cmd->enabled) {
                out.push_back(item.command_id);
            }
        }
        return out;
    }
};

ToolbarModel::ToolbarModel(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
ToolbarModel::~ToolbarModel() noexcept = default;

Result<std::unique_ptr<ToolbarModel>> ToolbarModel::create(
    std::span<const ToolbarItemSpec> items,
    double item_gap) {
    if (!std::isfinite(item_gap) || item_gap < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& item : items) {
        if (!std::isfinite(item.preferred_width) || item.preferred_width < 0.0) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!item.is_separator && item.command_id == 0) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    auto impl = std::make_unique<Impl>();
    impl->items.assign(items.begin(), items.end());
    impl->item_gap = item_gap;
    return std::unique_ptr<ToolbarModel>(new ToolbarModel(std::move(impl)));
}

std::uint64_t ToolbarModel::revision() const noexcept { return impl_->revision; }
std::optional<CommandId> ToolbarModel::focusedCommand() const noexcept { return impl_->focused_command; }

Result<ToolbarFrame> ToolbarModel::arrange(
    LayoutRect bar_bounds,
    const CommandRegistry& registry,
    double overflow_button_width) const {
    if (!isValidRect(bar_bounds) || !std::isfinite(overflow_button_width) || overflow_button_width < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    ToolbarFrame frame;
    if (impl_->items.empty()) {
        return frame;
    }

    // 전체 폭이 충분한지 먼저 확인
    double total_needed = 0.0;
    for (std::size_t i = 0; i < impl_->items.size(); ++i) {
        if (i > 0) {
            total_needed += impl_->item_gap;
        }
        total_needed += impl_->items[i].preferred_width;
    }

    const bool needs_overflow = total_needed > bar_bounds.width + 1e-6;
    const double usable_width = needs_overflow
                                    ? std::max(0.0, bar_bounds.width - overflow_button_width - impl_->item_gap)
                                    : bar_bounds.width;

    double cursor_x = bar_bounds.x;
    bool overflowing = false;

    for (std::size_t i = 0; i < impl_->items.size(); ++i) {
        const auto& spec = impl_->items[i];
        const double gap = frame.visible_items.empty() ? 0.0 : impl_->item_gap;
        if (!overflowing && (cursor_x - bar_bounds.x) + gap + spec.preferred_width <= usable_width + 1e-6) {
            cursor_x += gap;
            ToolbarVisibleItem vis;
            vis.item_index = i;
            vis.command_id = spec.command_id;
            vis.is_separator = spec.is_separator;
            vis.bounds = LayoutRect{cursor_x, bar_bounds.y, spec.preferred_width, bar_bounds.height};
            if (!spec.is_separator) {
                if (auto cmd = registry.find(spec.command_id); cmd) {
                    vis.enabled = cmd->enabled;
                    vis.checked = cmd->checked;
                    vis.label = cmd->label;
                } else {
                    vis.enabled = false;
                }
                vis.focused = impl_->focused_command.has_value() && *impl_->focused_command == spec.command_id;
            }
            frame.visible_items.push_back(std::move(vis));
            cursor_x += spec.preferred_width;
        } else {
            overflowing = true;
            if (!spec.is_separator) {
                frame.overflow_commands.push_back(spec.command_id);
            }
        }
    }

    // 끝이 separator로 끝나면 정리
    while (!frame.visible_items.empty() && frame.visible_items.back().is_separator) {
        frame.visible_items.pop_back();
    }

    if (!frame.overflow_commands.empty()) {
        const double btn_w = std::min(overflow_button_width, bar_bounds.width);
        frame.overflow_button_bounds = LayoutRect{
            bar_bounds.x + bar_bounds.width - btn_w,
            bar_bounds.y,
            btn_w,
            bar_bounds.height,
        };
    }

    return frame;
}

Result<CommandBarKeyResult> ToolbarModel::handleKey(
    KeyAction action,
    KeyChord chord,
    CommandRegistry& registry) {
    CommandBarKeyResult result{};
    result.focused_command = impl_->focused_command;
    if (action != KeyAction::down) {
        return result;
    }

    const auto enabled = impl_->enabledCommands(registry);
    if (enabled.empty()) {
        impl_->focused_command.reset();
        result.focused_command.reset();
        return result;
    }

    std::optional<std::size_t> cur_idx;
    if (impl_->focused_command.has_value()) {
        for (std::size_t i = 0; i < enabled.size(); ++i) {
            if (enabled[i] == *impl_->focused_command) {
                cur_idx = i;
                break;
            }
        }
    }

    if (chord.key == keyCode(LogicalKey::right)) {
        const std::size_t next = cur_idx.has_value() ? (*cur_idx + 1) % enabled.size() : 0;
        impl_->focused_command = enabled[next];
        ++impl_->revision;
        result.handled = true;
        result.focused_command = impl_->focused_command;
        return result;
    }
    if (chord.key == keyCode(LogicalKey::left)) {
        const std::size_t next = cur_idx.has_value() ? (*cur_idx + enabled.size() - 1) % enabled.size() : enabled.size() - 1;
        impl_->focused_command = enabled[next];
        ++impl_->revision;
        result.handled = true;
        result.focused_command = impl_->focused_command;
        return result;
    }
    if (chord.key == keyCode(LogicalKey::enter) || chord.key == keyCode(LogicalKey::space)) {
        const CommandId target = cur_idx.has_value() ? enabled[*cur_idx] : enabled.front();
        impl_->focused_command = target;
        auto invoked = registry.invoke(target);
        if (!invoked) {
            return std::unexpected(invoked.error());
        }
        result.handled = *invoked;
        result.focused_command = impl_->focused_command;
        if (*invoked) {
            result.invoked_command = target;
        }
        return result;
    }

    return result;
}

// ---------- StatusBarModel ----------

struct StatusBarModel::Impl {
    std::vector<StatusSegmentSpec> segments;
    double gap{8.0};
    std::uint64_t revision{1};
};

StatusBarModel::StatusBarModel(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
StatusBarModel::~StatusBarModel() noexcept = default;

Result<std::unique_ptr<StatusBarModel>> StatusBarModel::create(
    std::span<const StatusSegmentSpec> segments,
    double gap) {
    if (!std::isfinite(gap) || gap < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::unordered_set<std::uint32_t> seen;
    for (const auto& seg : segments) {
        if (seg.id == 0 || !isValidUtf8(seg.text) ||
            !std::isfinite(seg.min_width) || seg.min_width < 0.0 ||
            !std::isfinite(seg.preferred_width) || seg.preferred_width < seg.min_width) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!seen.insert(seg.id).second) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    auto impl = std::make_unique<Impl>();
    impl->segments.assign(segments.begin(), segments.end());
    impl->gap = gap;
    return std::unique_ptr<StatusBarModel>(new StatusBarModel(std::move(impl)));
}

std::uint64_t StatusBarModel::revision() const noexcept { return impl_->revision; }

Result<void> StatusBarModel::setSegmentText(std::uint32_t id, std::string_view utf8) {
    if (!isValidUtf8(utf8)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (auto& seg : impl_->segments) {
        if (seg.id == id) {
            if (seg.text != utf8) {
                seg.text.assign(utf8);
                ++impl_->revision;
            }
            return {};
        }
    }
    return std::unexpected(ErrorCode::stale_handle);
}

Result<StatusBarFrame> StatusBarModel::arrange(LayoutRect bar_bounds) const {
    if (!isValidRect(bar_bounds)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    StatusBarFrame frame;
    const std::size_t n = impl_->segments.size();
    if (n == 0) {
        return frame;
    }

    // 우선순위 내림차순으로 유지할 세그먼트 결정
    std::vector<std::size_t> by_priority(n);
    for (std::size_t i = 0; i < n; ++i) {
        by_priority[i] = i;
    }
    std::stable_sort(by_priority.begin(), by_priority.end(), [&](std::size_t a, std::size_t b) {
        return impl_->segments[a].priority > impl_->segments[b].priority;
    });

    std::vector<bool> keep(n, false);
    double used_min = 0.0;
    std::size_t kept_count = 0;
    for (std::size_t idx : by_priority) {
        const double add_gap = kept_count > 0 ? impl_->gap : 0.0;
        if (used_min + add_gap + impl_->segments[idx].min_width <= bar_bounds.width + 1e-6) {
            keep[idx] = true;
            used_min += add_gap + impl_->segments[idx].min_width;
            ++kept_count;
        } else {
            frame.hidden_segments.push_back(impl_->segments[idx].id);
        }
    }

    // 유지된 세그먼트에 preferred_width까지 여유 폭 분배
    double extra = std::max(0.0, bar_bounds.width - used_min);
    std::vector<double> widths(n, 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        if (keep[i]) {
            widths[i] = impl_->segments[i].min_width;
        }
    }
    for (std::size_t idx : by_priority) {
        if (!keep[idx] || extra <= 0.0) {
            continue;
        }
        const double grow = std::min(extra, impl_->segments[idx].preferred_width - widths[idx]);
        widths[idx] += grow;
        extra -= grow;
    }

    double left_cursor = bar_bounds.x;
    double right_cursor = bar_bounds.x + bar_bounds.width;

    for (std::size_t i = 0; i < n; ++i) {
        if (!keep[i] || impl_->segments[i].alignment != StatusAlignment::left) {
            continue;
        }
        frame.visible_segments.push_back(StatusSegmentLayout{
            impl_->segments[i].id,
            impl_->segments[i].text,
            LayoutRect{left_cursor, bar_bounds.y, widths[i], bar_bounds.height},
            widths[i] + 1e-6 < impl_->segments[i].preferred_width,
        });
        left_cursor += widths[i] + impl_->gap;
    }

    for (std::size_t i = n; i-- > 0;) {
        if (!keep[i] || impl_->segments[i].alignment != StatusAlignment::right) {
            continue;
        }
        right_cursor -= widths[i];
        frame.visible_segments.push_back(StatusSegmentLayout{
            impl_->segments[i].id,
            impl_->segments[i].text,
            LayoutRect{right_cursor, bar_bounds.y, widths[i], bar_bounds.height},
            widths[i] + 1e-6 < impl_->segments[i].preferred_width,
        });
        right_cursor -= impl_->gap;
    }

    return frame;
}

// ---------- RibbonModel ----------

struct RibbonModel::Impl {
    std::vector<RibbonTabSpec> tabs;
    double group_gap{8.0};
    std::uint32_t active_tab_id{};
    std::uint64_t revision{1};

    [[nodiscard]] const RibbonTabSpec* findTab(std::uint32_t id) const noexcept {
        for (const auto& tab : tabs) {
            if (tab.tab_id == id) {
                return &tab;
            }
        }
        return nullptr;
    }
};

RibbonModel::RibbonModel(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
RibbonModel::~RibbonModel() noexcept = default;

Result<std::unique_ptr<RibbonModel>> RibbonModel::create(
    std::span<const RibbonTabSpec> tabs,
    double group_gap) {
    if (tabs.empty() || !std::isfinite(group_gap) || group_gap < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::unordered_set<std::uint32_t> seen_tabs;
    for (const auto& tab : tabs) {
        if (tab.tab_id == 0 || !isValidUtf8(tab.title) || !seen_tabs.insert(tab.tab_id).second) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        std::unordered_set<std::uint32_t> seen_groups;
        for (const auto& g : tab.groups) {
            if (g.group_id == 0 || !isValidUtf8(g.title) ||
                !std::isfinite(g.item_width) || g.item_width <= 0.0 ||
                !std::isfinite(g.collapsed_width) || g.collapsed_width <= 0.0 ||
                !seen_groups.insert(g.group_id).second) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
        }
    }
    auto impl = std::make_unique<Impl>();
    impl->tabs.assign(tabs.begin(), tabs.end());
    impl->group_gap = group_gap;
    impl->active_tab_id = tabs.front().tab_id;
    return std::unique_ptr<RibbonModel>(new RibbonModel(std::move(impl)));
}

std::uint64_t RibbonModel::revision() const noexcept { return impl_->revision; }
std::uint32_t RibbonModel::activeTab() const noexcept { return impl_->active_tab_id; }

Result<void> RibbonModel::selectTab(std::uint32_t tab_id) noexcept {
    if (impl_->findTab(tab_id) == nullptr) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (impl_->active_tab_id != tab_id) {
        impl_->active_tab_id = tab_id;
        ++impl_->revision;
    }
    return {};
}

Result<RibbonFrame> RibbonModel::arrange(
    LayoutRect bar_bounds,
    const CommandRegistry& registry) const {
    if (!isValidRect(bar_bounds)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const RibbonTabSpec* tab = impl_->findTab(impl_->active_tab_id);
    RibbonFrame frame;
    frame.active_tab_id = impl_->active_tab_id;
    if (tab == nullptr || tab->groups.empty()) {
        return frame;
    }

    const std::size_t gcount = tab->groups.size();
    std::vector<double> expanded_w(gcount, 0.0);
    std::vector<bool> collapsed(gcount, false);
    double total_w = 0.0;
    for (std::size_t i = 0; i < gcount; ++i) {
        expanded_w[i] = std::max(
            tab->groups[i].collapsed_width,
            static_cast<double>(tab->groups[i].commands.size()) * tab->groups[i].item_width);
        total_w += expanded_w[i] + (i > 0 ? impl_->group_gap : 0.0);
    }

    // 폭이 부족하면 오른쪽 그룹부터 collapsed로 축소
    for (std::size_t i = gcount; i-- > 0 && total_w > bar_bounds.width + 1e-6;) {
        if (expanded_w[i] > tab->groups[i].collapsed_width) {
            total_w -= (expanded_w[i] - tab->groups[i].collapsed_width);
            collapsed[i] = true;
        }
    }

    double cursor_x = bar_bounds.x;
    for (std::size_t i = 0; i < gcount; ++i) {
        const auto& g = tab->groups[i];
        const double w = collapsed[i] ? g.collapsed_width : expanded_w[i];
        const double gap = frame.groups.empty() ? 0.0 : impl_->group_gap;
        if ((cursor_x - bar_bounds.x) + gap + w <= bar_bounds.width + 1e-6) {
            cursor_x += gap;
            RibbonGroupLayout layout;
            layout.group_id = g.group_id;
            layout.title = g.title;
            layout.bounds = LayoutRect{cursor_x, bar_bounds.y, w, bar_bounds.height};
            layout.collapsed = collapsed[i];
            if (!collapsed[i]) {
                for (CommandId cid : g.commands) {
                    if (registry.find(cid).has_value()) {
                        layout.visible_commands.push_back(cid);
                    }
                }
            }
            frame.groups.push_back(std::move(layout));
            cursor_x += w;
        } else {
            frame.overflow_groups.push_back(g.group_id);
        }
    }

    return frame;
}

Result<CommandBarKeyResult> RibbonModel::handleKey(
    KeyAction action,
    KeyChord chord,
    CommandRegistry& registry) {
    CommandBarKeyResult result{};
    if (action != KeyAction::down) {
        return result;
    }

    if (chord.key == keyCode(LogicalKey::right) || chord.key == keyCode(LogicalKey::left)) {
        std::size_t idx = 0;
        for (std::size_t i = 0; i < impl_->tabs.size(); ++i) {
            if (impl_->tabs[i].tab_id == impl_->active_tab_id) {
                idx = i;
                break;
            }
        }
        const std::size_t n = impl_->tabs.size();
        const std::size_t next = (chord.key == keyCode(LogicalKey::right)) ? (idx + 1) % n : (idx + n - 1) % n;
        if (impl_->tabs[next].tab_id != impl_->active_tab_id) {
            impl_->active_tab_id = impl_->tabs[next].tab_id;
            ++impl_->revision;
        }
        result.handled = true;
        return result;
    }

    // 단축키가 일치하면 공유 레지스트리를 통해 실행
    auto invoked = registry.dispatchShortcut(action, chord);
    if (!invoked) {
        return std::unexpected(invoked.error());
    }
    if (invoked->has_value()) {
        result.handled = true;
        result.invoked_command = *invoked;
    }
    return result;
}

} // namespace graphics_ui::core
