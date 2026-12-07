#pragma once

#include <graphics-ui/core/component_tree.hpp>

namespace graphics_ui::core {

struct LayoutSize {
    double width{}, height{};
    bool operator==(const LayoutSize&) const = default;
};

struct LayoutPoint {
    double x{}, y{};
    bool operator==(const LayoutPoint&) const = default;
};

struct LayoutRect {
    double x{}, y{}, width{}, height{};
    bool operator==(const LayoutRect&) const = default;
};

struct LayoutLimits {
    double minimum{};
    std::optional<double> maximum;
    bool operator==(const LayoutLimits&) const = default;
};

struct LayoutConstraints {
    LayoutLimits width, height;
    bool operator==(const LayoutConstraints&) const = default;
};

struct LayoutInsets {
    double left{}, top{}, right{}, bottom{};
    bool operator==(const LayoutInsets&) const = default;
};

enum class LayoutKind { leaf, row, column, grid, flex_row, flex_column };

struct LayoutStyle {
    LayoutKind kind = LayoutKind::leaf;
    LayoutConstraints limits;
    std::optional<double> preferred_width, preferred_height;
    LayoutInsets padding;
    double gap{};
    std::uint32_t grid_columns = 1; // Equal-width columns. Visible children fill rows in order.
    // These values apply when this node is an item in a flex container.
    std::optional<double> flex_basis;
    double flex_grow{};
    double flex_shrink = 1;
    bool operator==(const LayoutStyle&) const = default;
};

struct LayoutNode {
    using Intrinsic = std::function<Result<LayoutSize>(const LayoutConstraints& content_offer)>;

    ComponentHandle component;
    LayoutStyle style;
    // Can report content larger than its offer.
    Intrinsic intrinsic;
    // Opt in to LayoutCache. Change this value when the intrinsic function or its inputs change.
    std::optional<std::uint64_t> intrinsic_revision;
};

enum class LayoutCacheDecision { uncached, cold, visibility_changed, revision_changed, offer_changed, hit, same_pass };

struct LayoutIntrinsicDiagnostic {
    ComponentHandle component;
    LayoutConstraints content_offer;
    LayoutCacheDecision decision;
};

struct LayoutNodeDiagnostic {
    ComponentHandle component;
    LayoutStyle style;
    LayoutConstraints parent_offer, box_limits, content_offer;
    LayoutSize natural, measured;
};

enum class LayoutFailureReason {
    invalid_viewport, descriptor_count, invalid_tree, stale_descriptor, duplicate_descriptor,
    invalid_style, intrinsic_on_container, leaf_with_children, intrinsic_measurement, measurement,
};

struct LayoutFailure {
    ErrorCode error;
    LayoutFailureReason reason;
    std::optional<ComponentHandle> component;
};

// A successful trace owns the final node measurements and intrinsic cache decisions in evaluation order.
// A failed trace contains the location and error, with both collections empty.
// A reentrant LayoutCache call rejected as busy leaves the trace untouched.
struct LayoutDiagnostics {
    std::uint64_t tree_revision{};
    LayoutConstraints viewport;
    std::vector<LayoutNodeDiagnostic> nodes;
    std::vector<LayoutIntrinsicDiagnostic> intrinsic;
    std::optional<LayoutFailure> failure;
};

// 증분 레이아웃(LayoutCache::measureIncremental) 실행 결과 통계.
struct LayoutIncrementalStats {
    bool full_recompute{true};
    std::size_t total_visible_nodes{};
    std::size_t remeasured_nodes{};
    std::size_t reused_nodes{};
    std::size_t intrinsic_calls{};
};

class LayoutMeasurement {
public:
    [[nodiscard]] std::uint64_t treeRevision() const noexcept { return tree_revision_; }
    [[nodiscard]] LayoutSize size() const noexcept { return nodes_.empty() ? LayoutSize{} : nodes_.front().size; }

private:
    friend struct detail::LayoutPass;
    friend class LayoutCache;
    struct Node {
        ComponentHandle component;
        std::size_t parent, first_child, next_sibling;
        LayoutKind kind;
        LayoutInsets padding;
        double gap;
        LayoutSize size, natural;
        LayoutPoint grid_offset;
    };

    std::uint64_t tree_revision_{};
    std::vector<Node> nodes_;
};

class LayoutCache {
public:
    LayoutCache() = default;
    LayoutCache(const LayoutCache&) = delete;
    LayoutCache& operator=(const LayoutCache&) = delete;

    // Use on a single thread. The cache retains dimensions from the last successful measurement.
    [[nodiscard]] Result<LayoutMeasurement> measure(const ComponentSnapshot& tree,
        std::span<const LayoutNode> nodes, LayoutConstraints viewport = {});
    [[nodiscard]] Result<LayoutMeasurement> measure(const ComponentSnapshot& tree,
        std::span<const LayoutNode> nodes, LayoutConstraints viewport, LayoutDiagnostics& diagnostics);

    // 변경된 컴포넌트(dirty_components)와 그 조상 서브트리만 증분 재측정한다.
    // 트리 구조나 뷰포트가 바뀌면 자동으로 전체 재측정으로 폴백하며 결과는 measureLayout()과 동일하다.
    [[nodiscard]] Result<LayoutMeasurement> measureIncremental(
        const ComponentSnapshot& tree,
        std::span<const LayoutNode> nodes,
        LayoutConstraints viewport = {},
        std::span<const ComponentHandle> dirty_components = {},
        LayoutIncrementalStats* stats = nullptr);

    // 저장된 서브트리 증분 캐시 상태를 초기화한다.
    void clearSubtreeCache() noexcept;

private:
    friend struct detail::LayoutPass;
    [[nodiscard]] Result<LayoutMeasurement> measureImpl(const ComponentSnapshot& tree,
        std::span<const LayoutNode> nodes, LayoutConstraints viewport, LayoutDiagnostics* diagnostics);
    struct IntrinsicEntry {
        ComponentHandle component;
        std::uint64_t visibility_revision, revision;
        LayoutConstraints offer;
        LayoutSize size;
    };
    struct SubtreeCache {
        bool valid{};
        std::uint64_t tree_revision{};
        LayoutConstraints viewport{};
        bool has_flex{};
        bool has_unversioned_intrinsic{};
        std::vector<ComponentHandle> components;
        std::vector<std::pair<std::uint64_t, std::size_t>> generation_index;
        std::vector<std::size_t> work_parents;
        std::vector<std::size_t> work_outputs;
        std::vector<LayoutStyle> styles;
        std::vector<std::optional<std::uint64_t>> intrinsic_revisions;
        std::vector<LayoutConstraints> offers;
        std::vector<LayoutConstraints> boxes;
        std::vector<LayoutConstraints> contents;
        std::vector<LayoutSize> paddings;
        std::vector<double> grid_gaps;
        LayoutMeasurement measurement;
    };
    std::vector<IntrinsicEntry> entries_;
    SubtreeCache subtree_;
    bool measuring_{};
};

struct LayoutBox {
    ComponentHandle component;
    std::optional<std::size_t> parent_index;
    LayoutRect bounds;
    LayoutSize overflow;
    LayoutRect hit_bounds;
    bool operator==(const LayoutBox&) const = default;
};

class LayoutFrame {
public:
    [[nodiscard]] std::uint64_t treeRevision() const noexcept { return tree_revision_; }
    [[nodiscard]] std::span<const LayoutBox> boxes() const & noexcept { return boxes_; }
    std::span<const LayoutBox> boxes() const && = delete;
    [[nodiscard]] std::optional<ComponentHandle> hitTest(LayoutPoint point) const noexcept;

private:
    friend struct detail::LayoutPass;
    std::uint64_t tree_revision_{};
    std::vector<LayoutBox> boxes_;
};

// Supply one descriptor per mounted component. Descriptors can be in any order.
[[nodiscard]] Result<LayoutMeasurement> measureLayout(const ComponentSnapshot& tree, std::span<const LayoutNode> nodes,
                                                      LayoutConstraints viewport = {});
[[nodiscard]] Result<LayoutMeasurement> measureLayout(const ComponentSnapshot& tree, std::span<const LayoutNode> nodes,
                                                      LayoutConstraints viewport, LayoutDiagnostics& diagnostics);
// Arrange a measurement at a logical origin. Re-measure if size constraints change.
[[nodiscard]] Result<LayoutFrame> arrangeLayout(const LayoutMeasurement& measurement, LayoutPoint origin = {});

// A scroll container's content offset: the container keeps its box, and its descendants move by -offset.
struct LayoutScroll {
    ComponentHandle component;
    LayoutPoint offset;
    bool operator==(const LayoutScroll&) const = default;
};
// Arrange with scroll offsets. Moved descendants keep hit bounds clipped to their ancestors, and every box's overflow
// still describes the unscrolled content, so the same measurement yields the same scroll range at any offset.
// Fails with invalid_argument for a non-finite offset, a component outside the measurement, or a duplicate component.
[[nodiscard]] Result<LayoutFrame> arrangeLayout(const LayoutMeasurement& measurement, LayoutPoint origin,
                                                std::span<const LayoutScroll> scrolls);

} // namespace graphics_ui::core
