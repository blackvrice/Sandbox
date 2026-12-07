#include <graphics-ui/core/extended_layouts.hpp>

#include <algorithm>
#include <cmath>

namespace graphics_ui::core {
namespace {

bool isValidRect(LayoutRect r) noexcept {
    return std::isfinite(r.x) && std::isfinite(r.y) &&
           std::isfinite(r.width) && std::isfinite(r.height) &&
           r.width >= 0.0 && r.height >= 0.0;
}

} // namespace

Result<ExtendedLayoutResult> computeWrapPanelLayout(
    LayoutRect container,
    std::span<const LayoutSize> item_sizes,
    const WrapPanelOptions& options) {
    if (!isValidRect(container) || options.item_gap < 0.0 || options.line_gap < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const double inner_x = container.x + options.padding.left;
    const double inner_y = container.y + options.padding.top;
    const double avail_w = std::max(0.0, container.width - options.padding.left - options.padding.right);
    const double avail_h = std::max(0.0, container.height - options.padding.top - options.padding.bottom);

    ExtendedLayoutResult out{};
    out.item_bounds.reserve(item_sizes.size());

    double cur_x = 0.0;
    double cur_y = 0.0;
    double line_extent = 0.0;
    double max_x = 0.0;
    double max_y = 0.0;

    for (const auto& sz : item_sizes) {
        if (!std::isfinite(sz.width) || !std::isfinite(sz.height) || sz.width < 0.0 || sz.height < 0.0) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (options.orientation == WrapOrientation::horizontal) {
            if (cur_x > 0.0 && cur_x + sz.width > avail_w) {
                cur_x = 0.0;
                cur_y += line_extent + options.line_gap;
                line_extent = 0.0;
            }
            out.item_bounds.push_back(LayoutRect{inner_x + cur_x, inner_y + cur_y, sz.width, sz.height});
            cur_x += sz.width + options.item_gap;
            line_extent = std::max(line_extent, sz.height);
            max_x = std::max(max_x, cur_x - options.item_gap);
            max_y = std::max(max_y, cur_y + line_extent);
        } else {
            if (cur_y > 0.0 && cur_y + sz.height > avail_h) {
                cur_y = 0.0;
                cur_x += line_extent + options.line_gap;
                line_extent = 0.0;
            }
            out.item_bounds.push_back(LayoutRect{inner_x + cur_x, inner_y + cur_y, sz.width, sz.height});
            cur_y += sz.height + options.item_gap;
            line_extent = std::max(line_extent, sz.width);
            max_x = std::max(max_x, cur_x + line_extent);
            max_y = std::max(max_y, cur_y - options.item_gap);
        }
    }

    out.content_size = LayoutSize{
        max_x + options.padding.left + options.padding.right,
        max_y + options.padding.top + options.padding.bottom,
    };
    return out;
}

Result<ExtendedLayoutResult> computeUniformGridLayout(
    LayoutRect container,
    std::size_t item_count,
    const UniformGridOptions& options) {
    if (!isValidRect(container) || options.columns == 0 || options.column_gap < 0.0 || options.row_gap < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const std::uint32_t cols = options.columns;
    const std::uint32_t rows = (options.rows > 0)
        ? options.rows
        : static_cast<std::uint32_t>((item_count + cols - 1) / cols);

    ExtendedLayoutResult out{};
    out.content_size = LayoutSize{container.width, container.height};
    if (item_count == 0 || rows == 0) {
        return out;
    }

    const double inner_w = std::max(0.0, container.width - options.padding.left - options.padding.right -
                                         options.column_gap * static_cast<double>(cols - 1));
    const double inner_h = std::max(0.0, container.height - options.padding.top - options.padding.bottom -
                                         options.row_gap * static_cast<double>(rows - 1));
    const double cell_w = inner_w / static_cast<double>(cols);
    const double cell_h = inner_h / static_cast<double>(rows);

    out.item_bounds.reserve(item_count);
    for (std::size_t i = 0; i < item_count; ++i) {
        const std::size_t r = i / cols;
        const std::size_t c = i % cols;
        const double x = container.x + options.padding.left + static_cast<double>(c) * (cell_w + options.column_gap);
        const double y = container.y + options.padding.top + static_cast<double>(r) * (cell_h + options.row_gap);
        out.item_bounds.push_back(LayoutRect{x, y, cell_w, cell_h});
    }
    return out;
}

Result<SplitViewLayoutResult> computeSplitViewLayout(
    LayoutRect container,
    const SplitViewOptions& options) {
    if (!isValidRect(container) || options.open_pane_width < 0.0 || options.compact_pane_width < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    SplitViewLayoutResult out{};
    double pane_w = 0.0;
    bool consumes_content = false;

    if (options.display_mode == SplitViewDisplayMode::inline_pane) {
        pane_w = options.pane_open ? std::min(options.open_pane_width, container.width) : 0.0;
        consumes_content = options.pane_open;
        out.pane_visible = options.pane_open;
    } else if (options.display_mode == SplitViewDisplayMode::compact_inline) {
        pane_w = std::min(options.pane_open ? options.open_pane_width : options.compact_pane_width, container.width);
        consumes_content = true;
        out.pane_visible = true;
    } else {
        // overlay 모드에서는 패널이 본문 위에 겹쳐지며 본문 폭을 줄이지 않는다.
        pane_w = options.pane_open ? std::min(options.open_pane_width, container.width) : 0.0;
        consumes_content = false;
        out.pane_visible = options.pane_open;
    }

    if (!options.pane_on_right) {
        out.pane_bounds = LayoutRect{container.x, container.y, pane_w, container.height};
        const double shift = consumes_content ? pane_w : 0.0;
        out.content_bounds = LayoutRect{container.x + shift, container.y, std::max(0.0, container.width - shift), container.height};
    } else {
        out.pane_bounds = LayoutRect{container.x + container.width - pane_w, container.y, pane_w, container.height};
        const double shrink = consumes_content ? pane_w : 0.0;
        out.content_bounds = LayoutRect{container.x, container.y, std::max(0.0, container.width - shrink), container.height};
    }
    return out;
}

Result<ExtendedLayoutResult> computeAbsoluteLayout(
    LayoutRect container,
    std::span<const AbsoluteLayoutItem> items) {
    if (!isValidRect(container)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    ExtendedLayoutResult out{};
    out.item_bounds.reserve(items.size());
    double max_x = container.width;
    double max_y = container.height;

    for (const auto& item : items) {
        if (!std::isfinite(item.x) || !std::isfinite(item.y) ||
            !std::isfinite(item.width) || !std::isfinite(item.height) ||
            !std::isfinite(item.aspect_ratio) || item.width < 0.0 || item.height < 0.0 || item.aspect_ratio < 0.0) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        double w = item.width;
        double h = item.height;
        if (item.aspect_ratio > 0.0) {
            if (w > 0.0 && h > 0.0) {
                const double fit_h = w / item.aspect_ratio;
                if (fit_h <= h) {
                    h = fit_h;
                } else {
                    w = h * item.aspect_ratio;
                }
            } else if (w > 0.0) {
                h = w / item.aspect_ratio;
            } else if (h > 0.0) {
                w = h * item.aspect_ratio;
            }
        }
        out.item_bounds.push_back(LayoutRect{container.x + item.x, container.y + item.y, w, h});
        max_x = std::max(max_x, item.x + w);
        max_y = std::max(max_y, item.y + h);
    }
    out.content_size = LayoutSize{max_x, max_y};
    return out;
}

} // namespace graphics_ui::core
