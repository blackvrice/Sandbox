#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace graphics_ui::core {

// WrapPanel 배치 방향을 정의한다.
enum class WrapOrientation : std::uint8_t {
    horizontal = 0,
    vertical,
};

struct WrapPanelOptions {
    WrapOrientation orientation{WrapOrientation::horizontal};
    double item_gap{8.0};
    double line_gap{8.0};
    LayoutInsets padding{};
    bool operator==(const WrapPanelOptions&) const = default;
};

struct ExtendedLayoutResult {
    LayoutSize content_size;
    std::vector<LayoutRect> item_bounds;
    bool operator==(const ExtendedLayoutResult&) const = default;
};

// WrapPanel: 사용 가능 폭/높이에 맞춰 항목을 자동 줄바꿈 배치한다.
[[nodiscard]] Result<ExtendedLayoutResult> computeWrapPanelLayout(
    LayoutRect container,
    std::span<const LayoutSize> item_sizes,
    const WrapPanelOptions& options = {});

// UniformGrid: 모든 셀이 동일한 크기를 갖는 행x열 격자로 항목을 배치한다.
struct UniformGridOptions {
    std::uint32_t columns{2};
    std::uint32_t rows{0}; // 0이면 항목 수에 맞춰 자동 계산한다.
    double column_gap{8.0};
    double row_gap{8.0};
    LayoutInsets padding{};
    bool operator==(const UniformGridOptions&) const = default;
};

[[nodiscard]] Result<ExtendedLayoutResult> computeUniformGridLayout(
    LayoutRect container,
    std::size_t item_count,
    const UniformGridOptions& options = {});

// SplitView: 사이드 패널(inline / compact_inline / overlay)과 본문 영역을 분할 배치한다.
enum class SplitViewDisplayMode : std::uint8_t {
    inline_pane = 0,
    compact_inline,
    overlay,
};

struct SplitViewOptions {
    SplitViewDisplayMode display_mode{SplitViewDisplayMode::inline_pane};
    bool pane_open{true};
    double open_pane_width{260.0};
    double compact_pane_width{48.0};
    bool pane_on_right{false};
    bool operator==(const SplitViewOptions&) const = default;
};

struct SplitViewLayoutResult {
    LayoutRect pane_bounds;
    LayoutRect content_bounds;
    bool pane_visible{};
    bool operator==(const SplitViewLayoutResult&) const = default;
};

[[nodiscard]] Result<SplitViewLayoutResult> computeSplitViewLayout(
    LayoutRect container,
    const SplitViewOptions& options = {});

// AbsoluteLayout + AspectRatio 제약 항목이다.
struct AbsoluteLayoutItem {
    double x{};
    double y{};
    double width{};
    double height{};
    double aspect_ratio{}; // > 0이면 폭 기준 또는 영역 내 종횡비를 보존한다.
    bool operator==(const AbsoluteLayoutItem&) const = default;
};

[[nodiscard]] Result<ExtendedLayoutResult> computeAbsoluteLayout(
    LayoutRect container,
    std::span<const AbsoluteLayoutItem> items);

} // namespace graphics_ui::core
