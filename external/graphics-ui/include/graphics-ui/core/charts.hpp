#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>
#include <graphics-ui/core/render.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace graphics_ui::core {

// 차트 시각화 유형을 정의한다.
enum class ChartKind : std::uint8_t {
    line = 0,
    bar,
    area,
    pie,
};

// 차트의 단일 데이터 포인트다.
struct ChartPoint {
    std::string label;
    double value{};
    bool operator==(const ChartPoint&) const = default;
};

// 차트에 표시할 단일 데이터 시리즈다.
struct ChartSeries {
    std::string name;
    RenderColor color{88, 166, 255, 255};
    std::vector<ChartPoint> points;
    bool operator==(const ChartSeries&) const = default;
};

// 차트 렌더링 명세다.
struct ChartSpec {
    ChartKind kind{ChartKind::bar};
    std::string title;
    FontId font{1};
    double em_size{13.0};
    RenderColor background_color{22, 26, 34, 255};
    RenderColor grid_color{54, 62, 78, 255};
    RenderColor label_color{224, 230, 240, 255};
    std::uint32_t y_tick_count{4};
    std::vector<ChartSeries> series;
    bool operator==(const ChartSpec&) const = default;
};

// 툴팁 히트 테스트를 위한 개별 데이터 포인트 영역이다.
struct ChartHitEntry {
    std::size_t series_index{};
    std::size_t point_index{};
    std::string series_name;
    std::string label;
    double value{};
    double percentage{}; // pie 차트에서 0..100 비율.
    LayoutRect hit_bounds;
    bool operator==(const ChartHitEntry&) const = default;
};

// 계산된 차트 레이아웃 및 그리기 명령 결과다.
struct ChartLayout {
    LayoutRect bounds;
    LayoutRect plot_bounds;
    double min_value{};
    double max_value{};
    std::vector<double> y_ticks;
    std::vector<DrawCommand> draws;
    std::vector<ChartHitEntry> hit_entries;
    bool operator==(const ChartLayout&) const = default;
};

// 차트 데이터를 검증하고 자동 축 스케일·그리기 명령·히트 영역을 생성한다.
[[nodiscard]] Result<ChartLayout> buildChartLayout(const ChartSpec& spec, LayoutRect bounds);

// 포인터 좌표에 해당하는 데이터 포인트를 반환한다.
[[nodiscard]] std::optional<ChartHitEntry> hitTestChart(const ChartLayout& layout, LayoutPoint point) noexcept;

} // namespace graphics_ui::core
