#include <graphics-ui/core/charts.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>
#include <iomanip>

namespace graphics_ui::core {
namespace {

std::string formatTick(double value) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision((std::fabs(value - std::round(value)) < 1e-6) ? 0 : 1) << value;
    return oss.str();
}

} // namespace

Result<ChartLayout> buildChartLayout(const ChartSpec& spec, LayoutRect bounds) {
    if (!std::isfinite(bounds.x) || !std::isfinite(bounds.y) ||
        !std::isfinite(bounds.width) || !std::isfinite(bounds.height) ||
        bounds.width < 40.0 || bounds.height < 40.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (spec.series.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    double min_v = std::numeric_limits<double>::infinity();
    double max_v = -std::numeric_limits<double>::infinity();
    std::size_t max_points = 0;

    for (const auto& s : spec.series) {
        if (s.points.empty()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        max_points = std::max(max_points, s.points.size());
        for (const auto& p : s.points) {
            if (!std::isfinite(p.value)) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            if (spec.kind == ChartKind::pie && p.value < 0.0) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            min_v = std::min(min_v, p.value);
            max_v = std::max(max_v, p.value);
        }
    }

    ChartLayout out{};
    out.bounds = bounds;
    out.draws.push_back(FillRect{bounds, spec.background_color});

    const double title_h = spec.title.empty() ? 8.0 : (spec.em_size * 1.8);
    if (!spec.title.empty()) {
        out.draws.push_back(DrawText{
            LayoutRect{bounds.x + 12.0, bounds.y + 6.0, bounds.width - 24.0, title_h},
            spec.font,
            spec.em_size * 1.15,
            spec.title,
            spec.label_color,
        });
    }

    const double pad_left = (spec.kind == ChartKind::pie) ? 16.0 : 48.0;
    const double pad_right = 16.0;
    const double pad_bottom = (spec.kind == ChartKind::pie) ? 16.0 : 28.0;
    const LayoutRect plot{
        bounds.x + pad_left,
        bounds.y + title_h + 6.0,
        std::max(10.0, bounds.width - pad_left - pad_right),
        std::max(10.0, bounds.height - title_h - pad_bottom - 6.0),
    };
    out.plot_bounds = plot;

    if (spec.kind == ChartKind::pie) {
        const auto& s = spec.series[0];
        double total = 0.0;
        for (const auto& p : s.points) total += p.value;
        if (total <= 0.0) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        out.min_value = 0.0;
        out.max_value = total;
        // 수평 분할 누적 막대/파이 레전드 표현으로 GPU/Core 호환 사각형 기반 시각화를 제공한다.
        double cur_x = plot.x;
        const double bar_h = std::min(48.0, plot.height * 0.45);
        const double bar_y = plot.y + (plot.height - bar_h) * 0.5;
        for (std::size_t pi = 0; pi < s.points.size(); ++pi) {
            const double frac = s.points[pi].value / total;
            const double seg_w = std::max(2.0, plot.width * frac);
            const RenderColor seg_color{
                static_cast<std::uint8_t>((static_cast<unsigned>(s.color.red) + pi * 53u) % 256u),
                static_cast<std::uint8_t>((static_cast<unsigned>(s.color.green) + pi * 97u) % 256u),
                static_cast<std::uint8_t>((static_cast<unsigned>(s.color.blue) + pi * 37u) % 256u),
                255u,
            };
            const LayoutRect rect{cur_x, bar_y, seg_w, bar_h};
            out.draws.push_back(FillRect{rect, seg_color});
            out.hit_entries.push_back(ChartHitEntry{
                0, pi, s.name, s.points[pi].label, s.points[pi].value, frac * 100.0, rect});
            cur_x += seg_w;
        }
        return std::move(out);
    }

    // 축 범위 정규화 (bar/area는 0 기준선 포함).
    if (spec.kind == ChartKind::bar || spec.kind == ChartKind::area) {
        min_v = std::min(0.0, min_v);
    }
    if (std::fabs(max_v - min_v) < 1e-9) {
        max_v = min_v + 1.0;
    }
    out.min_value = min_v;
    out.max_value = max_v;

    const std::uint32_t ticks = std::max<std::uint32_t>(2u, spec.y_tick_count);
    for (std::uint32_t t = 0; t <= ticks; ++t) {
        const double ratio = static_cast<double>(t) / static_cast<double>(ticks);
        const double val = min_v + (max_v - min_v) * ratio;
        out.y_ticks.push_back(val);
        const double y = plot.y + plot.height - ratio * plot.height;
        out.draws.push_back(FillRect{LayoutRect{plot.x, y, plot.width, 1.0}, spec.grid_color});
        out.draws.push_back(DrawText{
            LayoutRect{bounds.x + 4.0, y - spec.em_size * 0.6, pad_left - 8.0, spec.em_size * 1.2},
            spec.font,
            spec.em_size * 0.85,
            formatTick(val),
            spec.label_color,
        });
    }

    auto valueToY = [&](double v) noexcept {
        const double norm = (v - min_v) / (max_v - min_v);
        return plot.y + plot.height - norm * plot.height;
    };

    const double slot_w = plot.width / static_cast<double>(max_points);
    const std::size_t series_count = spec.series.size();

    for (std::size_t si = 0; si < series_count; ++si) {
        const auto& s = spec.series[si];
        for (std::size_t pi = 0; pi < s.points.size(); ++pi) {
            const auto& pt = s.points[pi];
            const double py = valueToY(pt.value);
            if (spec.kind == ChartKind::bar) {
                const double group_pad = slot_w * 0.14;
                const double bar_w = std::max(2.0, (slot_w - group_pad * 2.0) / static_cast<double>(series_count));
                const double bx = plot.x + static_cast<double>(pi) * slot_w + group_pad + static_cast<double>(si) * bar_w;
                const double zero_y = valueToY(0.0);
                const double top_y = std::min(py, zero_y);
                const double h = std::max(2.0, std::fabs(zero_y - py));
                const LayoutRect rect{bx, top_y, bar_w - 1.0, h};
                out.draws.push_back(FillRect{rect, s.color});
                out.hit_entries.push_back(ChartHitEntry{si, pi, s.name, pt.label, pt.value, 0.0, rect});
            } else {
                const double cx = plot.x + (static_cast<double>(pi) + 0.5) * slot_w;
                if (spec.kind == ChartKind::area) {
                    const double zero_y = valueToY(0.0);
                    const double top_y = std::min(py, zero_y);
                    const double h = std::max(2.0, std::fabs(zero_y - py));
                    RenderColor fill_c = s.color;
                    fill_c.alpha = 90u;
                    out.draws.push_back(FillRect{LayoutRect{cx - slot_w * 0.45, top_y, slot_w * 0.9, h}, fill_c});
                }
                const LayoutRect marker{cx - 4.0, py - 4.0, 8.0, 8.0};
                out.draws.push_back(FillRect{marker, s.color});
                out.hit_entries.push_back(ChartHitEntry{si, pi, s.name, pt.label, pt.value, 0.0, marker});
            }
        }
    }

    return std::move(out);
}

std::optional<ChartHitEntry> hitTestChart(const ChartLayout& layout, LayoutPoint point) noexcept {
    for (auto it = layout.hit_entries.rbegin(); it != layout.hit_entries.rend(); ++it) {
        const auto& r = it->hit_bounds;
        if (point.x >= r.x && point.x <= r.x + r.width &&
            point.y >= r.y && point.y <= r.y + r.height) {
            return *it;
        }
    }
    return std::nullopt;
}

} // namespace graphics_ui::core
