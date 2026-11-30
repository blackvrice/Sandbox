#include <graphics-ui/core/splitter_tabs.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace graphics_ui::core {
namespace {

constexpr std::array<std::uint8_t, 4> kSplitterMagic{'G', 'S', 'P', 'L'};
constexpr std::array<std::uint8_t, 4> kTabMagic{'G', 'T', 'A', 'B'};
constexpr std::uint32_t kBinaryVersion = 1;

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
            const auto c1 = static_cast<unsigned char>(text[i + 1]);
            if ((c1 & 0xC0) != 0x80) {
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

void writeU8(std::vector<std::byte>& out, std::uint8_t value) {
    out.push_back(static_cast<std::byte>(value));
}

void writeU32(std::vector<std::byte>& out, std::uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) {
        out.push_back(static_cast<std::byte>((value >> shift) & 0xFFu));
    }
}

void writeU64(std::vector<std::byte>& out, std::uint64_t value) {
    for (int shift = 0; shift < 64; shift += 8) {
        out.push_back(static_cast<std::byte>((value >> shift) & 0xFFu));
    }
}

void writeDouble(std::vector<std::byte>& out, double value) {
    writeU64(out, std::bit_cast<std::uint64_t>(value));
}

struct ByteReader {
    std::span<const std::byte> data;
    std::size_t pos{};

    [[nodiscard]] bool readU8(std::uint8_t& out) noexcept {
        if (pos + 1 > data.size()) {
            return false;
        }
        out = static_cast<std::uint8_t>(data[pos++]);
        return true;
    }

    [[nodiscard]] bool readU32(std::uint32_t& out) noexcept {
        if (pos + 4 > data.size()) {
            return false;
        }
        std::uint32_t value = 0;
        for (int shift = 0; shift < 32; shift += 8) {
            value |= static_cast<std::uint32_t>(static_cast<std::uint8_t>(data[pos++])) << shift;
        }
        out = value;
        return true;
    }

    [[nodiscard]] bool readU64(std::uint64_t& out) noexcept {
        if (pos + 8 > data.size()) {
            return false;
        }
        std::uint64_t value = 0;
        for (int shift = 0; shift < 64; shift += 8) {
            value |= static_cast<std::uint64_t>(static_cast<std::uint8_t>(data[pos++])) << shift;
        }
        out = value;
        return true;
    }

    [[nodiscard]] bool readDouble(double& out) noexcept {
        std::uint64_t bits = 0;
        if (!readU64(bits)) {
            return false;
        }
        out = std::bit_cast<double>(bits);
        return true;
    }

    [[nodiscard]] bool readBytes(std::size_t count, std::string& out) {
        if (count > data.size() - pos) {
            return false;
        }
        out.resize(count);
        if (count > 0) {
            std::memcpy(out.data(), data.data() + pos, count);
            pos += count;
        }
        return true;
    }

    [[nodiscard]] bool atEnd() const noexcept { return pos == data.size(); }
};

bool isValidOrientation(SplitterOrientation orientation) noexcept {
    return orientation == SplitterOrientation::horizontal || orientation == SplitterOrientation::vertical;
}

Result<void> validatePaneSpec(const SplitterPaneSpec& spec) noexcept {
    if (spec.pane_id == 0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!std::isfinite(spec.weight) || spec.weight <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!std::isfinite(spec.min_size) || spec.min_size < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (spec.max_size.has_value()) {
        if (!std::isfinite(*spec.max_size) || *spec.max_size < spec.min_size) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    if (spec.collapsed && !spec.collapsible) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return {};
}

Result<void> validatePaneList(std::span<const SplitterPaneSpec> panes) {
    if (panes.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::unordered_set<std::uint64_t> seen;
    seen.reserve(panes.size());
    for (const auto& pane : panes) {
        if (auto ok = validatePaneSpec(pane); !ok) {
            return ok;
        }
        if (!seen.insert(pane.pane_id).second) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    return {};
}

Result<void> validateViewport(LayoutRect viewport) noexcept {
    if (!std::isfinite(viewport.x) || !std::isfinite(viewport.y) ||
        !std::isfinite(viewport.width) || !std::isfinite(viewport.height) ||
        viewport.width < 0.0 || viewport.height < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return {};
}

bool hasModifier(KeyModifiers mods, KeyModifiers flag) noexcept {
    return (static_cast<std::uint32_t>(mods) & static_cast<std::uint32_t>(flag)) != 0u;
}

} // namespace

// ---------- SplitterModel ----------

struct SplitterModel::Impl {
    SplitterOrientation orientation{SplitterOrientation::horizontal};
    double handle_thickness{6.0};
    std::vector<SplitterPaneSpec> panes;
    std::uint64_t revision{1};
};

SplitterModel::SplitterModel(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
SplitterModel::~SplitterModel() noexcept = default;

Result<std::unique_ptr<SplitterModel>> SplitterModel::create(
    SplitterOrientation orientation,
    std::span<const SplitterPaneSpec> panes,
    double handle_thickness) {
    if (!isValidOrientation(orientation)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!std::isfinite(handle_thickness) || handle_thickness < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (auto ok = validatePaneList(panes); !ok) {
        return std::unexpected(ok.error());
    }

    auto impl = std::make_unique<Impl>();
    impl->orientation = orientation;
    impl->handle_thickness = handle_thickness;
    impl->panes.assign(panes.begin(), panes.end());
    return std::unique_ptr<SplitterModel>(new SplitterModel(std::move(impl)));
}

std::uint64_t SplitterModel::revision() const noexcept { return impl_->revision; }
SplitterOrientation SplitterModel::orientation() const noexcept { return impl_->orientation; }
std::size_t SplitterModel::paneCount() const noexcept { return impl_->panes.size(); }
std::vector<SplitterPaneSpec> SplitterModel::panes() const { return impl_->panes; }

Result<SplitterFrame> SplitterModel::arrange(LayoutRect viewport) const {
    if (auto ok = validateViewport(viewport); !ok) {
        return std::unexpected(ok.error());
    }

    const bool horizontal = impl_->orientation == SplitterOrientation::horizontal;
    const double main_len = horizontal ? viewport.width : viewport.height;
    const double cross_len = horizontal ? viewport.height : viewport.width;
    const std::size_t count = impl_->panes.size();
    const std::size_t handle_count = count > 1 ? count - 1 : 0;

    const double desired_handles = impl_->handle_thickness * static_cast<double>(handle_count);
    const double actual_handle_thickness =
        handle_count == 0 ? 0.0 : (desired_handles <= main_len ? impl_->handle_thickness : main_len / static_cast<double>(handle_count));
    const double available = std::max(0.0, main_len - actual_handle_thickness * static_cast<double>(handle_count));

    std::vector<double> sizes(count, 0.0);
    std::vector<bool> fixed(count, false);

    double total_min = 0.0;
    std::size_t open_count = 0;
    for (std::size_t i = 0; i < count; ++i) {
        if (impl_->panes[i].collapsed) {
            fixed[i] = true;
            sizes[i] = 0.0;
        } else {
            total_min += impl_->panes[i].min_size;
            ++open_count;
        }
    }

    if (open_count > 0) {
        if (total_min > available && total_min > 0.0) {
            // 가용 공간이 모든 min_size 합보다 작으면 비율에 따라 축소한다.
            const double scale = available / total_min;
            for (std::size_t i = 0; i < count; ++i) {
                if (!impl_->panes[i].collapsed) {
                    sizes[i] = impl_->panes[i].min_size * scale;
                }
            }
        } else {
            double remaining = available;
            for (std::size_t iter = 0; iter < count; ++iter) {
                double weight_sum = 0.0;
                for (std::size_t i = 0; i < count; ++i) {
                    if (!fixed[i]) {
                        weight_sum += impl_->panes[i].weight;
                    }
                }
                if (weight_sum <= 0.0) {
                    break;
                }

                bool clamped_any = false;
                for (std::size_t i = 0; i < count; ++i) {
                    if (fixed[i]) {
                        continue;
                    }
                    const double candidate = remaining * (impl_->panes[i].weight / weight_sum);
                    if (candidate < impl_->panes[i].min_size) {
                        sizes[i] = impl_->panes[i].min_size;
                        fixed[i] = true;
                        remaining = std::max(0.0, remaining - sizes[i]);
                        clamped_any = true;
                        break;
                    }
                    if (impl_->panes[i].max_size.has_value() && candidate > *impl_->panes[i].max_size) {
                        sizes[i] = *impl_->panes[i].max_size;
                        fixed[i] = true;
                        remaining = std::max(0.0, remaining - sizes[i]);
                        clamped_any = true;
                        break;
                    }
                }

                if (!clamped_any) {
                    for (std::size_t i = 0; i < count; ++i) {
                        if (!fixed[i]) {
                            sizes[i] = remaining * (impl_->panes[i].weight / weight_sum);
                            fixed[i] = true;
                        }
                    }
                    break;
                }
            }
        }
    }

    SplitterFrame frame;
    frame.panes.reserve(count);
    frame.handles.reserve(handle_count);

    double cursor = horizontal ? viewport.x : viewport.y;
    for (std::size_t i = 0; i < count; ++i) {
        if (horizontal) {
            frame.panes.push_back(LayoutRect{cursor, viewport.y, sizes[i], cross_len});
        } else {
            frame.panes.push_back(LayoutRect{viewport.x, cursor, cross_len, sizes[i]});
        }
        cursor += sizes[i];

        if (i + 1 < count) {
            if (horizontal) {
                frame.handles.push_back(LayoutRect{cursor, viewport.y, actual_handle_thickness, cross_len});
            } else {
                frame.handles.push_back(LayoutRect{viewport.x, cursor, cross_len, actual_handle_thickness});
            }
            cursor += actual_handle_thickness;
        }
    }

    return frame;
}

Result<void> SplitterModel::setCollapsed(std::uint64_t pane_id, bool collapsed) noexcept {
    for (auto& pane : impl_->panes) {
        if (pane.pane_id == pane_id) {
            if (!pane.collapsible) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            if (pane.collapsed != collapsed) {
                pane.collapsed = collapsed;
                ++impl_->revision;
            }
            return {};
        }
    }
    return std::unexpected(ErrorCode::stale_handle);
}

Result<void> SplitterModel::dragHandle(std::size_t handle_index, double delta_px, LayoutRect viewport) noexcept {
    if (handle_index + 1 >= impl_->panes.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!std::isfinite(delta_px)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto frame = arrange(viewport);
    if (!frame) {
        return std::unexpected(frame.error());
    }

    auto& left = impl_->panes[handle_index];
    auto& right = impl_->panes[handle_index + 1];
    if (left.collapsed || right.collapsed) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const bool horizontal = impl_->orientation == SplitterOrientation::horizontal;
    const double cur_left = horizontal ? frame->panes[handle_index].width : frame->panes[handle_index].height;
    const double cur_right = horizontal ? frame->panes[handle_index + 1].width : frame->panes[handle_index + 1].height;
    const double pair_total = cur_left + cur_right;
    if (pair_total <= 0.0 || delta_px == 0.0) {
        return {};
    }

    const double max_left = left.max_size.value_or(pair_total);
    const double max_right = right.max_size.value_or(pair_total);
    const double lo_left = std::max(left.min_size, pair_total - max_right);
    const double hi_left = std::min(max_left, pair_total - right.min_size);

    double new_left = cur_left;
    if (lo_left <= hi_left) {
        new_left = std::clamp(cur_left + delta_px, lo_left, hi_left);
    } else {
        // 공간 부족 상태에서는 0..pair_total 범위에서 clamp한다.
        new_left = std::clamp(cur_left + delta_px, 0.0, pair_total);
    }
    const double new_right = std::max(0.0, pair_total - new_left);

    if (std::abs(new_left - cur_left) <= 1e-9) {
        return {};
    }

    double other_size = 0.0;
    double other_weight = 0.0;
    for (std::size_t i = 0; i < impl_->panes.size(); ++i) {
        if (i == handle_index || i == handle_index + 1 || impl_->panes[i].collapsed) {
            continue;
        }
        other_size += horizontal ? frame->panes[i].width : frame->panes[i].height;
        other_weight += impl_->panes[i].weight;
    }

    const double weight_sum =
        (other_size > 1e-9 && other_weight > 0.0)
            ? other_weight * (pair_total / other_size)
            : (left.weight + right.weight);
    const double left_ratio = std::clamp(new_left / pair_total, 1e-6, 1.0 - 1e-6);
    const double right_ratio = std::clamp(new_right / pair_total, 1e-6, 1.0 - 1e-6);
    const double norm = left_ratio + right_ratio;
    left.weight = weight_sum * (left_ratio / norm);
    right.weight = weight_sum * (right_ratio / norm);
    ++impl_->revision;
    return {};
}

Result<bool> SplitterModel::handleKey(
    std::size_t handle_index,
    KeyAction action,
    KeyChord chord,
    LayoutRect viewport,
    double step_px) noexcept {
    if (handle_index + 1 >= impl_->panes.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!std::isfinite(step_px) || step_px <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (action != KeyAction::down) {
        return false;
    }

    double delta = 0.0;
    if (impl_->orientation == SplitterOrientation::horizontal) {
        if (chord.key == keyCode(LogicalKey::left)) {
            delta = -step_px;
        } else if (chord.key == keyCode(LogicalKey::right)) {
            delta = step_px;
        } else {
            return false;
        }
    } else {
        if (chord.key == keyCode(LogicalKey::up)) {
            delta = -step_px;
        } else if (chord.key == keyCode(LogicalKey::down)) {
            delta = step_px;
        } else {
            return false;
        }
    }

    if (auto dragged = dragHandle(handle_index, delta, viewport); !dragged) {
        return std::unexpected(dragged.error());
    }
    return true;
}

Result<std::vector<std::byte>> SplitterModel::save() const {
    std::vector<std::byte> out;
    out.reserve(32 + impl_->panes.size() * 34);
    for (std::uint8_t b : kSplitterMagic) {
        writeU8(out, b);
    }
    writeU32(out, kBinaryVersion);
    writeU8(out, static_cast<std::uint8_t>(impl_->orientation));
    writeDouble(out, impl_->handle_thickness);
    writeU32(out, static_cast<std::uint32_t>(impl_->panes.size()));

    for (const auto& pane : impl_->panes) {
        writeU64(out, pane.pane_id);
        writeDouble(out, pane.weight);
        writeDouble(out, pane.min_size);
        writeU8(out, pane.max_size.has_value() ? 1u : 0u);
        writeDouble(out, pane.max_size.value_or(0.0));
        const std::uint8_t flags =
            (pane.collapsible ? 1u : 0u) | (pane.collapsed ? 2u : 0u);
        writeU8(out, flags);
    }
    return out;
}

Result<void> SplitterModel::restore(std::span<const std::byte> bytes) {
    ByteReader reader{bytes, 0};
    for (std::uint8_t expected : kSplitterMagic) {
        std::uint8_t actual = 0;
        if (!reader.readU8(actual) || actual != expected) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    std::uint32_t snapshot_version = 0;
    if (!reader.readU32(snapshot_version) || snapshot_version != kBinaryVersion) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::uint8_t orientation_raw = 0;
    double handle_thickness = 0.0;
    std::uint32_t pane_count = 0;
    if (!reader.readU8(orientation_raw) || !reader.readDouble(handle_thickness) || !reader.readU32(pane_count)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const auto orientation = static_cast<SplitterOrientation>(orientation_raw);
    if (!isValidOrientation(orientation) || !std::isfinite(handle_thickness) || handle_thickness < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (pane_count == 0 || pane_count > 4096) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::vector<SplitterPaneSpec> restored;
    restored.reserve(pane_count);
    for (std::uint32_t i = 0; i < pane_count; ++i) {
        SplitterPaneSpec pane;
        std::uint8_t has_max = 0;
        double max_val = 0.0;
        std::uint8_t flags = 0;
        if (!reader.readU64(pane.pane_id) ||
            !reader.readDouble(pane.weight) ||
            !reader.readDouble(pane.min_size) ||
            !reader.readU8(has_max) ||
            !reader.readDouble(max_val) ||
            !reader.readU8(flags)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (has_max > 1u || (flags & ~3u) != 0u) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (has_max == 1u) {
            pane.max_size = max_val;
        }
        pane.collapsible = (flags & 1u) != 0u;
        pane.collapsed = (flags & 2u) != 0u;
        restored.push_back(pane);
    }

    if (!reader.atEnd()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (auto ok = validatePaneList(restored); !ok) {
        return ok;
    }

    impl_->orientation = orientation;
    impl_->handle_thickness = handle_thickness;
    impl_->panes = std::move(restored);
    ++impl_->revision;
    return {};
}

// ---------- TabControlModel ----------

struct TabControlModel::Impl {
    std::vector<TabItem> tabs;
    std::optional<TabId> active_tab;
    std::uint64_t revision{1};

    [[nodiscard]] std::optional<std::size_t> findIndex(TabId id) const noexcept {
        for (std::size_t i = 0; i < tabs.size(); ++i) {
            if (tabs[i].id == id) {
                return i;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] std::size_t pinnedCount() const noexcept {
        std::size_t count = 0;
        for (const auto& tab : tabs) {
            if (tab.pinned) {
                ++count;
            }
        }
        return count;
    }
};

TabControlModel::TabControlModel(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
TabControlModel::~TabControlModel() noexcept = default;

Result<std::unique_ptr<TabControlModel>> TabControlModel::create() {
    auto impl = std::make_unique<Impl>();
    return std::unique_ptr<TabControlModel>(new TabControlModel(std::move(impl)));
}

std::uint64_t TabControlModel::revision() const noexcept { return impl_->revision; }
std::size_t TabControlModel::tabCount() const noexcept { return impl_->tabs.size(); }
std::optional<TabId> TabControlModel::activeTab() const noexcept { return impl_->active_tab; }
std::vector<TabItem> TabControlModel::tabs() const { return impl_->tabs; }

Result<void> TabControlModel::addTab(TabItem item, bool activate) {
    if (item.id == 0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!isValidUtf8(item.title)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (impl_->findIndex(item.id).has_value()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const TabId added_id = item.id;
    if (item.pinned) {
        const std::size_t insert_at = impl_->pinnedCount();
        impl_->tabs.insert(impl_->tabs.begin() + static_cast<std::ptrdiff_t>(insert_at), std::move(item));
    } else {
        impl_->tabs.push_back(std::move(item));
    }

    if (activate || !impl_->active_tab.has_value()) {
        impl_->active_tab = added_id;
    }
    ++impl_->revision;
    return {};
}

Result<void> TabControlModel::selectTab(TabId id) noexcept {
    if (!impl_->findIndex(id).has_value()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (impl_->active_tab != id) {
        impl_->active_tab = id;
        ++impl_->revision;
    }
    return {};
}

Result<void> TabControlModel::setDirty(TabId id, bool dirty) noexcept {
    const auto idx = impl_->findIndex(id);
    if (!idx.has_value()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (impl_->tabs[*idx].dirty != dirty) {
        impl_->tabs[*idx].dirty = dirty;
        ++impl_->revision;
    }
    return {};
}

Result<void> TabControlModel::setPinned(TabId id, bool pinned) noexcept {
    const auto idx = impl_->findIndex(id);
    if (!idx.has_value()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (impl_->tabs[*idx].pinned == pinned) {
        return {};
    }

    TabItem moved = std::move(impl_->tabs[*idx]);
    impl_->tabs.erase(impl_->tabs.begin() + static_cast<std::ptrdiff_t>(*idx));
    moved.pinned = pinned;

    // pinned 탭은 항상 unpinned 탭 앞에 배치한다.
    const std::size_t insert_at = impl_->pinnedCount();
    impl_->tabs.insert(impl_->tabs.begin() + static_cast<std::ptrdiff_t>(insert_at), std::move(moved));
    ++impl_->revision;
    return {};
}

Result<void> TabControlModel::reorderTab(TabId id, std::size_t target_index) noexcept {
    const auto idx = impl_->findIndex(id);
    if (!idx.has_value()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (target_index >= impl_->tabs.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const std::size_t pinned_count = impl_->pinnedCount();
    std::size_t clamped_target = target_index;
    if (impl_->tabs[*idx].pinned) {
        clamped_target = std::min(target_index, pinned_count - 1);
    } else {
        clamped_target = std::max(target_index, pinned_count);
    }

    if (clamped_target == *idx) {
        return {};
    }

    TabItem moved = std::move(impl_->tabs[*idx]);
    impl_->tabs.erase(impl_->tabs.begin() + static_cast<std::ptrdiff_t>(*idx));
    impl_->tabs.insert(impl_->tabs.begin() + static_cast<std::ptrdiff_t>(clamped_target), std::move(moved));
    ++impl_->revision;
    return {};
}

Result<TabCloseResult> TabControlModel::requestCloseTab(TabId id, const CloseGuard& guard) noexcept {
    const auto idx = impl_->findIndex(id);
    if (!idx.has_value()) {
        return std::unexpected(ErrorCode::stale_handle);
    }

    const TabItem& tab = impl_->tabs[*idx];
    if (!tab.closable) {
        return TabCloseResult{TabCloseOutcome::refused_not_closable, impl_->active_tab};
    }
    if (guard && !guard(tab)) {
        return TabCloseResult{TabCloseOutcome::refused_by_guard, impl_->active_tab};
    }

    const bool was_active = impl_->active_tab.has_value() && *impl_->active_tab == id;
    impl_->tabs.erase(impl_->tabs.begin() + static_cast<std::ptrdiff_t>(*idx));

    if (was_active) {
        if (impl_->tabs.empty()) {
            impl_->active_tab.reset();
        } else if (*idx < impl_->tabs.size()) {
            impl_->active_tab = impl_->tabs[*idx].id;
        } else {
            impl_->active_tab = impl_->tabs.back().id;
        }
    }

    ++impl_->revision;
    return TabCloseResult{TabCloseOutcome::closed, impl_->active_tab};
}

Result<TabKeyResult> TabControlModel::handleKey(KeyAction action, KeyChord chord) noexcept {
    TabKeyResult result{};
    result.active_tab = impl_->active_tab;
    if (action != KeyAction::down || impl_->tabs.empty()) {
        return result;
    }

    const bool ctrl = hasModifier(chord.modifiers, KeyModifiers::control);
    const bool shift = hasModifier(chord.modifiers, KeyModifiers::shift);
    const bool alt = hasModifier(chord.modifiers, KeyModifiers::alt);
    const bool meta = hasModifier(chord.modifiers, KeyModifiers::meta);
    const bool no_mods = !ctrl && !shift && !alt && !meta;

    std::size_t current_idx = 0;
    if (impl_->active_tab.has_value()) {
        if (const auto found = impl_->findIndex(*impl_->active_tab); found.has_value()) {
            current_idx = *found;
        }
    }

    const std::size_t count = impl_->tabs.size();
    std::optional<std::size_t> next_idx;

    if (chord.key == keyCode(LogicalKey::tab) && ctrl && !alt && !meta) {
        next_idx = shift ? (current_idx + count - 1) % count : (current_idx + 1) % count;
    } else if (chord.key == keyCode(LogicalKey::right) && no_mods) {
        next_idx = (current_idx + 1) % count;
    } else if (chord.key == keyCode(LogicalKey::left) && no_mods) {
        next_idx = (current_idx + count - 1) % count;
    } else if (chord.key == keyCode(LogicalKey::home) && no_mods) {
        next_idx = 0;
    } else if (chord.key == keyCode(LogicalKey::end) && no_mods) {
        next_idx = count - 1;
    } else if (chord.key == keyCode(LogicalKey::w) && ctrl && !shift && !alt && !meta) {
        result.handled = true;
        result.close_requested_tab = impl_->active_tab;
        return result;
    }

    if (next_idx.has_value()) {
        result.handled = true;
        const TabId target_id = impl_->tabs[*next_idx].id;
        if (impl_->active_tab != target_id) {
            impl_->active_tab = target_id;
            ++impl_->revision;
        }
        result.active_tab = impl_->active_tab;
    }

    return result;
}

Result<std::vector<std::byte>> TabControlModel::save() const {
    std::vector<std::byte> out;
    out.reserve(24 + impl_->tabs.size() * 24);
    for (std::uint8_t b : kTabMagic) {
        writeU8(out, b);
    }
    writeU32(out, kBinaryVersion);
    writeU8(out, impl_->active_tab.has_value() ? 1u : 0u);
    writeU64(out, impl_->active_tab.value_or(0));
    writeU32(out, static_cast<std::uint32_t>(impl_->tabs.size()));

    for (const auto& tab : impl_->tabs) {
        writeU64(out, tab.id);
        const std::uint8_t flags =
            (tab.closable ? 1u : 0u) | (tab.dirty ? 2u : 0u) | (tab.pinned ? 4u : 0u);
        writeU8(out, flags);
        writeU32(out, static_cast<std::uint32_t>(tab.title.size()));
        for (char ch : tab.title) {
            out.push_back(static_cast<std::byte>(static_cast<unsigned char>(ch)));
        }
    }
    return out;
}

Result<void> TabControlModel::restore(std::span<const std::byte> bytes) {
    ByteReader reader{bytes, 0};
    for (std::uint8_t expected : kTabMagic) {
        std::uint8_t actual = 0;
        if (!reader.readU8(actual) || actual != expected) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    std::uint32_t snapshot_version = 0;
    if (!reader.readU32(snapshot_version) || snapshot_version != kBinaryVersion) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::uint8_t has_active = 0;
    std::uint64_t active_id = 0;
    std::uint32_t tab_count = 0;
    if (!reader.readU8(has_active) || !reader.readU64(active_id) || !reader.readU32(tab_count)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (has_active > 1u || tab_count > 16384u) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::vector<TabItem> restored;
    restored.reserve(tab_count);
    std::unordered_set<TabId> seen;
    seen.reserve(tab_count);
    bool seen_unpinned = false;

    for (std::uint32_t i = 0; i < tab_count; ++i) {
        TabItem item;
        std::uint8_t flags = 0;
        std::uint32_t title_len = 0;
        if (!reader.readU64(item.id) || !reader.readU8(flags) || !reader.readU32(title_len)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (item.id == 0 || (flags & ~7u) != 0u || title_len > 65536u) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!reader.readBytes(title_len, item.title) || !isValidUtf8(item.title)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!seen.insert(item.id).second) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        item.closable = (flags & 1u) != 0u;
        item.dirty = (flags & 2u) != 0u;
        item.pinned = (flags & 4u) != 0u;
        if (item.pinned && seen_unpinned) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!item.pinned) {
            seen_unpinned = true;
        }
        restored.push_back(std::move(item));
    }

    if (!reader.atEnd()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::optional<TabId> restored_active;
    if (has_active == 1u) {
        if (!seen.contains(active_id)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        restored_active = active_id;
    } else if (!restored.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    impl_->tabs = std::move(restored);
    impl_->active_tab = restored_active;
    ++impl_->revision;
    return {};
}

} // namespace graphics_ui::core
