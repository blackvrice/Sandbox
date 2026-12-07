#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>
#include <graphics-ui/core/render.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace graphics_ui::core {

struct CanvasViewport {
    LayoutPoint scroll_offset{};
    double zoom{1.0};
    double min_zoom{0.25};
    double max_zoom{8.0};
    bool operator==(const CanvasViewport&) const = default;
};

struct RealizedRow {
    std::size_t row_index{};
    double world_y{};
    double height{};
    LayoutRect screen_bounds;
    bool clipped_visible{};
    bool operator==(const RealizedRow&) const = default;
};

struct VirtualRowFrame {
    std::size_t first_visible{};
    std::size_t last_visible_exclusive{};
    std::size_t first_realized{};
    std::size_t last_realized_exclusive{};
    double total_height{};
    std::vector<RealizedRow> rows;
    bool operator==(const VirtualRowFrame&) const = default;
};

struct RowHitResult {
    std::size_t row_index{};
    double local_y{};
    bool operator==(const RowHitResult&) const = default;
};

using CanvasItemId = std::uint64_t;

struct CanvasItemSpec {
    CanvasItemId id{};
    LayoutRect bounds{};
    std::int32_t z_order{};
    RenderColor fill{64, 128, 224, 255};
    bool visible{true};
    bool operator==(const CanvasItemSpec&) const = default;
};

struct RealizedCanvasItem {
    CanvasItemId id{};
    LayoutRect screen_bounds;
    std::int32_t z_order{};
    RenderColor fill;
    bool operator==(const RealizedCanvasItem&) const = default;
};

struct VirtualCanvasFrame {
    std::vector<RealizedCanvasItem> items;
    std::size_t visited_cells{};
    std::size_t skipped_hidden{};
    bool operator==(const VirtualCanvasFrame&) const = default;
};

// OS·GPU 독립 가상화·스크롤·2D 캔버스 모델:
// - 100k+ 가변 높이 행의 O(log N) prefix-sum 가상화 (bounded visible + overscan, 숨김 실체화 0)
// - 2D 캔버스 아이템 공간 인덱스, 줌/팬 좌표 변환, 클리핑 DisplayList 및 히트 오라클 제공.
class VirtualCanvasModel {
public:
    using RowMaterializer = std::function<void(const RealizedRow&)>;
    using ItemMaterializer = std::function<void(const RealizedCanvasItem&)>;

    [[nodiscard]] static Result<std::unique_ptr<VirtualCanvasModel>> create(double spatial_cell_size = 256.0);

    VirtualCanvasModel(const VirtualCanvasModel&) = delete;
    VirtualCanvasModel& operator=(const VirtualCanvasModel&) = delete;
    ~VirtualCanvasModel() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;

    // 뷰포트 변환 및 스크롤 경계 clamp
    [[nodiscard]] CanvasViewport viewport() const noexcept;
    [[nodiscard]] Result<void> setViewport(CanvasViewport vp) noexcept;
    [[nodiscard]] Result<void> scrollTo(LayoutRect region, LayoutPoint world_offset, LayoutSize content_size) noexcept;
    [[nodiscard]] Result<void> scrollBy(LayoutRect region, LayoutPoint screen_delta, LayoutSize content_size) noexcept;
    [[nodiscard]] Result<void> zoomAt(LayoutRect region, LayoutPoint screen_point, double factor) noexcept;
    [[nodiscard]] Result<LayoutPoint> worldToScreen(LayoutRect region, LayoutPoint world) const noexcept;
    [[nodiscard]] Result<LayoutPoint> screenToWorld(LayoutRect region, LayoutPoint screen) const noexcept;

    // 100k+ 행 가상화 (Fenwick tree 기반 O(log N) prefix-sum / lower_bound)
    [[nodiscard]] Result<void> setRowCount(std::size_t count, double default_height = 24.0);
    [[nodiscard]] Result<void> setRowHeight(std::size_t row_index, double height) noexcept;
    [[nodiscard]] std::size_t rowCount() const noexcept;
    [[nodiscard]] double totalRowHeight() const noexcept;
    [[nodiscard]] Result<VirtualRowFrame> realizeRows(
        LayoutRect region,
        std::size_t overscan_rows = 2,
        const RowMaterializer& on_materialize = {}) const;
    [[nodiscard]] Result<std::optional<RowHitResult>> hitTestRow(
        LayoutRect region,
        LayoutPoint screen_point) const noexcept;

    // 2D 캔버스 아이템 및 공간 인덱싱.
    [[nodiscard]] std::size_t itemCount() const noexcept;
    [[nodiscard]] Result<void> upsertItem(CanvasItemSpec spec);
    [[nodiscard]] Result<void> removeItem(CanvasItemId id) noexcept;
    [[nodiscard]] Result<VirtualCanvasFrame> realizeItems(
        LayoutRect region,
        double overscan_px = 0.0,
        const ItemMaterializer& on_materialize = {}) const;
    [[nodiscard]] Result<std::optional<CanvasItemId>> hitTestItem(
        LayoutRect region,
        LayoutPoint screen_point) const noexcept;

    // 클리핑된 DisplayList 생성 (MockRenderer 리플레이 검증용)
    [[nodiscard]] Result<std::vector<RenderCommand>> buildClippedCommands(
        LayoutRect region,
        double overscan_px = 0.0) const;

private:
    struct Impl;
    explicit VirtualCanvasModel(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
