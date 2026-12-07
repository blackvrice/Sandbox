#include <graphics-ui/core/virtual_canvas.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace graphics_ui::core {
namespace {

bool isFinitePoint(LayoutPoint p) noexcept {
    return std::isfinite(p.x) && std::isfinite(p.y);
}

bool isValidSize(LayoutSize s) noexcept {
    return std::isfinite(s.width) && std::isfinite(s.height) && s.width >= 0.0 && s.height >= 0.0;
}

bool isValidRect(LayoutRect r) noexcept {
    return std::isfinite(r.x) && std::isfinite(r.y) &&
           std::isfinite(r.width) && std::isfinite(r.height) &&
           r.width >= 0.0 && r.height >= 0.0;
}

bool pointInRect(LayoutPoint p, LayoutRect r) noexcept {
    return p.x >= r.x && p.x <= r.x + r.width &&
           p.y >= r.y && p.y <= r.y + r.height;
}

bool rectsIntersect(LayoutRect a, LayoutRect b) noexcept {
    return a.x <= b.x + b.width && a.x + a.width >= b.x &&
           a.y <= b.y + b.height && a.y + a.height >= b.y;
}

bool isValidViewport(const CanvasViewport& vp) noexcept {
    return isFinitePoint(vp.scroll_offset) &&
           std::isfinite(vp.zoom) && std::isfinite(vp.min_zoom) && std::isfinite(vp.max_zoom) &&
           vp.min_zoom > 0.0 && vp.max_zoom >= vp.min_zoom &&
           vp.zoom >= vp.min_zoom && vp.zoom <= vp.max_zoom;
}

struct CellKey {
    std::int64_t x{};
    std::int64_t y{};
    bool operator==(const CellKey&) const = default;
};

struct CellKeyHash {
    std::size_t operator()(const CellKey& k) const noexcept {
        const auto hx = static_cast<std::uint64_t>(k.x) * 0x9E3779B97F4A7C15ull;
        const auto hy = static_cast<std::uint64_t>(k.y) * 0xBF58476D1CE4E5B9ull;
        return static_cast<std::size_t>(hx ^ (hy + 0x9E3779B97F4A7C15ull + (hx << 6) + (hx >> 2)));
    }
};

struct ItemEntry {
    CanvasItemSpec spec;
    std::uint64_t insertion_order{};
};

} // namespace

struct VirtualCanvasModel::Impl {
    double cell_size{256.0};
    CanvasViewport viewport{};
    std::uint64_t revision{1};
    std::uint64_t next_insertion{1};

    // Fenwick tree 기반 O(log N) 가변 높이 행 누적합 인덱스
    std::vector<double> row_heights;
    std::vector<double> bit;
    double total_height{0.0};

    // 2D 캔버스 아이템 및 공간 인덱스
    std::unordered_map<CanvasItemId, ItemEntry> items;
    std::unordered_map<CellKey, std::vector<CanvasItemId>, CellKeyHash> spatial_grid;

    [[nodiscard]] std::int64_t toCell(double coord) const noexcept {
        return static_cast<std::int64_t>(std::floor(coord / cell_size));
    }

    void indexItem(CanvasItemId id, LayoutRect bounds) {
        const auto min_x = toCell(bounds.x);
        const auto max_x = toCell(bounds.x + bounds.width);
        const auto min_y = toCell(bounds.y);
        const auto max_y = toCell(bounds.y + bounds.height);
        for (std::int64_t cy = min_y; cy <= max_y; ++cy) {
            for (std::int64_t cx = min_x; cx <= max_x; ++cx) {
                spatial_grid[CellKey{cx, cy}].push_back(id);
            }
        }
    }

    void unindexItem(CanvasItemId id, LayoutRect bounds) noexcept {
        const auto min_x = toCell(bounds.x);
        const auto max_x = toCell(bounds.x + bounds.width);
        const auto min_y = toCell(bounds.y);
        const auto max_y = toCell(bounds.y + bounds.height);
        for (std::int64_t cy = min_y; cy <= max_y; ++cy) {
            for (std::int64_t cx = min_x; cx <= max_x; ++cx) {
                auto it = spatial_grid.find(CellKey{cx, cy});
                if (it == spatial_grid.end()) {
                    continue;
                }
                auto& bucket = it->second;
                bucket.erase(std::remove(bucket.begin(), bucket.end(), id), bucket.end());
                if (bucket.empty()) {
                    spatial_grid.erase(it);
                }
            }
        }
    }

    void rebuildBit() {
        const std::size_t n = row_heights.size();
        bit.assign(n + 1, 0.0);
        total_height = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            total_height += row_heights[i];
            bit[i + 1] += row_heights[i];
            const std::size_t parent = (i + 1) + ((i + 1) & (~(i + 1) + 1));
            if (parent <= n) {
                bit[parent] += bit[i + 1];
            }
        }
    }

    void bitAdd(std::size_t idx0, double delta) noexcept {
        const std::size_t n = row_heights.size();
        for (std::size_t i = idx0 + 1; i <= n; i += (i & (~i + 1))) {
            bit[i] += delta;
        }
        total_height += delta;
    }

    [[nodiscard]] double prefixSum(std::size_t count) const noexcept {
        double sum = 0.0;
        for (std::size_t i = count; i > 0; i -= (i & (~i + 1))) {
            sum += bit[i];
        }
        return sum;
    }

    // prefixSum(idx) <= y < prefixSum(idx + 1) 인 최초 행 인덱스 (y >= total_height면 row_heights.size())
    [[nodiscard]] std::size_t lowerBoundY(double y) const noexcept {
        const std::size_t n = row_heights.size();
        if (n == 0 || y <= 0.0) {
            return 0;
        }
        if (y >= total_height) {
            return n;
        }
        std::size_t pos = 0;
        double acc = 0.0;
        std::size_t step = 1;
        while ((step << 1) <= n) {
            step <<= 1;
        }
        for (; step > 0; step >>= 1) {
            const std::size_t next = pos + step;
            if (next <= n && acc + bit[next] <= y) {
                acc += bit[next];
                pos = next;
            }
        }
        return pos;
    }

    [[nodiscard]] LayoutPoint worldToScreenUnchecked(LayoutRect region, LayoutPoint world) const noexcept {
        return LayoutPoint{
            region.x + (world.x - viewport.scroll_offset.x) * viewport.zoom,
            region.y + (world.y - viewport.scroll_offset.y) * viewport.zoom,
        };
    }

    [[nodiscard]] LayoutPoint screenToWorldUnchecked(LayoutRect region, LayoutPoint screen) const noexcept {
        return LayoutPoint{
            viewport.scroll_offset.x + (screen.x - region.x) / viewport.zoom,
            viewport.scroll_offset.y + (screen.y - region.y) / viewport.zoom,
        };
    }
};

VirtualCanvasModel::VirtualCanvasModel(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
VirtualCanvasModel::~VirtualCanvasModel() noexcept = default;

Result<std::unique_ptr<VirtualCanvasModel>> VirtualCanvasModel::create(double spatial_cell_size) {
    if (!std::isfinite(spatial_cell_size) || spatial_cell_size <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto impl = std::make_unique<Impl>();
    impl->cell_size = spatial_cell_size;
    return std::unique_ptr<VirtualCanvasModel>(new VirtualCanvasModel(std::move(impl)));
}

std::uint64_t VirtualCanvasModel::revision() const noexcept { return impl_->revision; }
CanvasViewport VirtualCanvasModel::viewport() const noexcept { return impl_->viewport; }

Result<void> VirtualCanvasModel::setViewport(CanvasViewport vp) noexcept {
    if (!isValidViewport(vp)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (impl_->viewport != vp) {
        impl_->viewport = vp;
        ++impl_->revision;
    }
    return {};
}

Result<void> VirtualCanvasModel::scrollTo(LayoutRect region, LayoutPoint world_offset, LayoutSize content_size) noexcept {
    if (!isValidRect(region) || !isFinitePoint(world_offset) || !isValidSize(content_size)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const double view_w = region.width / impl_->viewport.zoom;
    const double view_h = region.height / impl_->viewport.zoom;
    const double max_x = std::max(0.0, content_size.width - view_w);
    const double max_y = std::max(0.0, content_size.height - view_h);
    const LayoutPoint clamped{
        std::clamp(world_offset.x, 0.0, max_x),
        std::clamp(world_offset.y, 0.0, max_y),
    };
    if (impl_->viewport.scroll_offset != clamped) {
        impl_->viewport.scroll_offset = clamped;
        ++impl_->revision;
    }
    return {};
}

Result<void> VirtualCanvasModel::scrollBy(LayoutRect region, LayoutPoint screen_delta, LayoutSize content_size) noexcept {
    if (!isFinitePoint(screen_delta)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const LayoutPoint target{
        impl_->viewport.scroll_offset.x + screen_delta.x / impl_->viewport.zoom,
        impl_->viewport.scroll_offset.y + screen_delta.y / impl_->viewport.zoom,
    };
    return scrollTo(region, target, content_size);
}

Result<void> VirtualCanvasModel::zoomAt(LayoutRect region, LayoutPoint screen_point, double factor) noexcept {
    if (!isValidRect(region) || !isFinitePoint(screen_point) || !std::isfinite(factor) || factor <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const LayoutPoint anchor = impl_->screenToWorldUnchecked(region, screen_point);
    const double next_zoom = std::clamp(impl_->viewport.zoom * factor, impl_->viewport.min_zoom, impl_->viewport.max_zoom);
    if (std::abs(next_zoom - impl_->viewport.zoom) <= 1e-12) {
        return {};
    }
    impl_->viewport.zoom = next_zoom;
    impl_->viewport.scroll_offset.x = anchor.x - (screen_point.x - region.x) / next_zoom;
    impl_->viewport.scroll_offset.y = anchor.y - (screen_point.y - region.y) / next_zoom;
    ++impl_->revision;
    return {};
}

Result<LayoutPoint> VirtualCanvasModel::worldToScreen(LayoutRect region, LayoutPoint world) const noexcept {
    if (!isValidRect(region) || !isFinitePoint(world)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return impl_->worldToScreenUnchecked(region, world);
}

Result<LayoutPoint> VirtualCanvasModel::screenToWorld(LayoutRect region, LayoutPoint screen) const noexcept {
    if (!isValidRect(region) || !isFinitePoint(screen)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return impl_->screenToWorldUnchecked(region, screen);
}

Result<void> VirtualCanvasModel::setRowCount(std::size_t count, double default_height) {
    if (!std::isfinite(default_height) || default_height <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    impl_->row_heights.assign(count, default_height);
    impl_->rebuildBit();
    ++impl_->revision;
    return {};
}

Result<void> VirtualCanvasModel::setRowHeight(std::size_t row_index, double height) noexcept {
    if (row_index >= impl_->row_heights.size() || !std::isfinite(height) || height <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const double delta = height - impl_->row_heights[row_index];
    if (std::abs(delta) > 1e-12) {
        impl_->row_heights[row_index] = height;
        impl_->bitAdd(row_index, delta);
        ++impl_->revision;
    }
    return {};
}

std::size_t VirtualCanvasModel::rowCount() const noexcept { return impl_->row_heights.size(); }
double VirtualCanvasModel::totalRowHeight() const noexcept { return impl_->total_height; }

Result<VirtualRowFrame> VirtualCanvasModel::realizeRows(
    LayoutRect region,
    std::size_t overscan_rows,
    const RowMaterializer& on_materialize) const {
    if (!isValidRect(region)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    VirtualRowFrame frame;
    frame.total_height = impl_->total_height;
    const std::size_t n = impl_->row_heights.size();
    if (n == 0 || region.height <= 0.0) {
        return frame;
    }

    const double world_top = impl_->viewport.scroll_offset.y;
    const double world_bottom = world_top + region.height / impl_->viewport.zoom;
    if (world_bottom <= 0.0 || world_top >= impl_->total_height) {
        return frame;
    }

    const std::size_t first_vis = impl_->lowerBoundY(std::max(0.0, world_top));
    std::size_t last_vis_excl = impl_->lowerBoundY(std::max(0.0, world_bottom));
    if (last_vis_excl < n && impl_->prefixSum(last_vis_excl) < world_bottom) {
        ++last_vis_excl;
    }
    last_vis_excl = std::clamp(last_vis_excl, first_vis, n);

    const std::size_t first_real = first_vis > overscan_rows ? first_vis - overscan_rows : 0;
    const std::size_t last_real_excl = std::min(n, last_vis_excl + overscan_rows);

    frame.first_visible = first_vis;
    frame.last_visible_exclusive = last_vis_excl;
    frame.first_realized = first_real;
    frame.last_realized_exclusive = last_real_excl;
    frame.rows.reserve(last_real_excl - first_real);

    double cur_y = impl_->prefixSum(first_real);
    for (std::size_t i = first_real; i < last_real_excl; ++i) {
        const double h = impl_->row_heights[i];
        const double screen_y = region.y + (cur_y - impl_->viewport.scroll_offset.y) * impl_->viewport.zoom;
        const double screen_h = h * impl_->viewport.zoom;
        RealizedRow row{
            i,
            cur_y,
            h,
            LayoutRect{region.x, screen_y, region.width, screen_h},
            (i >= first_vis && i < last_vis_excl),
        };
        if (on_materialize) {
            on_materialize(row);
        }
        frame.rows.push_back(row);
        cur_y += h;
    }

    return frame;
}

Result<std::optional<RowHitResult>> VirtualCanvasModel::hitTestRow(
    LayoutRect region,
    LayoutPoint screen_point) const noexcept {
    if (!isValidRect(region) || !isFinitePoint(screen_point)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!pointInRect(screen_point, region) || impl_->row_heights.empty()) {
        return std::optional<RowHitResult>{};
    }

    const LayoutPoint world = impl_->screenToWorldUnchecked(region, screen_point);
    if (world.y < 0.0 || world.y >= impl_->total_height) {
        return std::optional<RowHitResult>{};
    }
    const std::size_t idx = impl_->lowerBoundY(world.y);
    if (idx >= impl_->row_heights.size()) {
        return std::optional<RowHitResult>{};
    }
    const double row_top = impl_->prefixSum(idx);
    return RowHitResult{idx, world.y - row_top};
}

std::size_t VirtualCanvasModel::itemCount() const noexcept { return impl_->items.size(); }

Result<void> VirtualCanvasModel::upsertItem(CanvasItemSpec spec) {
    if (spec.id == 0 || !isValidRect(spec.bounds)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const auto it = impl_->items.find(spec.id);
    if (it != impl_->items.end()) {
        impl_->unindexItem(spec.id, it->second.spec.bounds);
        it->second.spec = spec;
        impl_->indexItem(spec.id, spec.bounds);
    } else {
        const CanvasItemId id = spec.id;
        const LayoutRect bounds = spec.bounds;
        impl_->items.emplace(id, ItemEntry{spec, impl_->next_insertion++});
        impl_->indexItem(id, bounds);
    }
    ++impl_->revision;
    return {};
}

Result<void> VirtualCanvasModel::removeItem(CanvasItemId id) noexcept {
    const auto it = impl_->items.find(id);
    if (it == impl_->items.end()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    impl_->unindexItem(id, it->second.spec.bounds);
    impl_->items.erase(it);
    ++impl_->revision;
    return {};
}

Result<VirtualCanvasFrame> VirtualCanvasModel::realizeItems(
    LayoutRect region,
    double overscan_px,
    const ItemMaterializer& on_materialize) const {
    if (!isValidRect(region) || !std::isfinite(overscan_px) || overscan_px < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const LayoutPoint wmin = impl_->screenToWorldUnchecked(
        region, {region.x - overscan_px, region.y - overscan_px});
    const LayoutPoint wmax = impl_->screenToWorldUnchecked(
        region, {region.x + region.width + overscan_px, region.y + region.height + overscan_px});
    const LayoutRect query_world{
        wmin.x, wmin.y, std::max(0.0, wmax.x - wmin.x), std::max(0.0, wmax.y - wmin.y),
    };

    const auto min_cx = impl_->toCell(query_world.x);
    const auto max_cx = impl_->toCell(query_world.x + query_world.width);
    const auto min_cy = impl_->toCell(query_world.y);
    const auto max_cy = impl_->toCell(query_world.y + query_world.height);

    VirtualCanvasFrame frame;
    std::unordered_set<CanvasItemId> seen;
    std::vector<const ItemEntry*> matched;

    for (std::int64_t cy = min_cy; cy <= max_cy; ++cy) {
        for (std::int64_t cx = min_cx; cx <= max_cx; ++cx) {
            ++frame.visited_cells;
            const auto bit = impl_->spatial_grid.find(CellKey{cx, cy});
            if (bit == impl_->spatial_grid.end()) {
                continue;
            }
            for (CanvasItemId id : bit->second) {
                if (!seen.insert(id).second) {
                    continue;
                }
                const auto it = impl_->items.find(id);
                if (it == impl_->items.end()) {
                    continue;
                }
                if (!rectsIntersect(it->second.spec.bounds, query_world)) {
                    continue;
                }
                if (!it->second.spec.visible) {
                    ++frame.skipped_hidden;
                    continue;
                }
                matched.push_back(&it->second);
            }
        }
    }

    std::sort(matched.begin(), matched.end(), [](const ItemEntry* a, const ItemEntry* b) {
        if (a->spec.z_order != b->spec.z_order) {
            return a->spec.z_order < b->spec.z_order;
        }
        return a->insertion_order < b->insertion_order;
    });

    frame.items.reserve(matched.size());
    for (const ItemEntry* entry : matched) {
        const auto& b = entry->spec.bounds;
        const LayoutPoint tl = impl_->worldToScreenUnchecked(region, {b.x, b.y});
        RealizedCanvasItem item{
            entry->spec.id,
            LayoutRect{tl.x, tl.y, b.width * impl_->viewport.zoom, b.height * impl_->viewport.zoom},
            entry->spec.z_order,
            entry->spec.fill,
        };
        if (on_materialize) {
            on_materialize(item);
        }
        frame.items.push_back(item);
    }

    return frame;
}

Result<std::optional<CanvasItemId>> VirtualCanvasModel::hitTestItem(
    LayoutRect region,
    LayoutPoint screen_point) const noexcept {
    if (!isValidRect(region) || !isFinitePoint(screen_point)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!pointInRect(screen_point, region)) {
        return std::optional<CanvasItemId>{};
    }

    const LayoutPoint world = impl_->screenToWorldUnchecked(region, screen_point);
    const auto bit = impl_->spatial_grid.find(CellKey{impl_->toCell(world.x), impl_->toCell(world.y)});
    if (bit == impl_->spatial_grid.end()) {
        return std::optional<CanvasItemId>{};
    }

    const ItemEntry* best = nullptr;
    for (CanvasItemId id : bit->second) {
        const auto it = impl_->items.find(id);
        if (it == impl_->items.end() || !it->second.spec.visible) {
            continue;
        }
        if (!pointInRect(world, it->second.spec.bounds)) {
            continue;
        }
        if (best == nullptr ||
            it->second.spec.z_order > best->spec.z_order ||
            (it->second.spec.z_order == best->spec.z_order && it->second.insertion_order > best->insertion_order)) {
            best = &it->second;
        }
    }
    if (best == nullptr) {
        return std::optional<CanvasItemId>{};
    }
    return best->spec.id;
}

Result<std::vector<RenderCommand>> VirtualCanvasModel::buildClippedCommands(
    LayoutRect region,
    double overscan_px) const {
    auto realized = realizeItems(region, overscan_px);
    if (!realized) {
        return std::unexpected(realized.error());
    }

    std::vector<RenderCommand> cmds;
    cmds.reserve(realized->items.size() + 2);
    cmds.push_back(PushClip{region});
    for (const auto& item : realized->items) {
        cmds.push_back(FillRect{item.screen_bounds, item.fill});
    }
    cmds.push_back(PopClip{});
    return cmds;
}

} // namespace graphics_ui::core
