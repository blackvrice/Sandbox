#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace graphics_ui::core {

using GraphNodeId = std::uint64_t;
using GraphPortId = std::uint64_t;
using GraphEdgeId = std::uint64_t;

enum class GraphPortDirection : std::uint8_t {
    input = 0,
    output,
};

struct GraphPortSpec {
    GraphPortId id{};
    GraphPortDirection direction{GraphPortDirection::input};
    std::string type_tag;
    // 노드 로컬 좌표(bounds 기준)에서의 포트 중심 위치.
    LayoutPoint local_offset{};
    // 0이면 연결 수 제한 없음.
    std::uint32_t max_connections{};
    bool operator==(const GraphPortSpec&) const = default;
};

struct GraphNodeSpec {
    GraphNodeId id{};
    std::string title;
    LayoutRect bounds{};
    std::vector<GraphPortSpec> ports;
    bool operator==(const GraphNodeSpec&) const = default;
};

struct GraphEdgeSpec {
    GraphEdgeId id{};
    GraphNodeId from_node{};
    GraphPortId from_port{};
    GraphNodeId to_node{};
    GraphPortId to_port{};
    bool operator==(const GraphEdgeSpec&) const = default;
};

struct GraphViewport {
    LayoutPoint origin{};
    double zoom{1.0};
    double min_zoom{0.1};
    double max_zoom{8.0};
    bool operator==(const GraphViewport&) const = default;
};

struct GraphVisibleNode {
    GraphNodeId id{};
    LayoutRect screen_bounds;
    bool selected{};
    bool operator==(const GraphVisibleNode&) const = default;
};

struct GraphVisibleEdge {
    GraphEdgeId id{};
    GraphNodeId from_node{};
    GraphPortId from_port{};
    GraphNodeId to_node{};
    GraphPortId to_port{};
    LayoutPoint screen_start;
    LayoutPoint screen_end;
    bool operator==(const GraphVisibleEdge&) const = default;
};

struct GraphVisibleFrame {
    std::vector<GraphVisibleNode> nodes;
    std::vector<GraphVisibleEdge> edges;
    std::size_t visited_cells{};
    bool operator==(const GraphVisibleFrame&) const = default;
};

struct GraphPortHit {
    GraphNodeId node_id{};
    GraphPortId port_id{};
    GraphPortDirection direction{GraphPortDirection::input};
    LayoutPoint screen_position;
    bool operator==(const GraphPortHit&) const = default;
};

enum class GraphSelectionMode : std::uint8_t {
    replace = 0,
    add,
    toggle,
};

// 도메인·OS 독립 NodeGraph 모델: 포트/엣지 정합성 검증, 공간 인덱스 기반 10k+ 노드 뷰포트 컬링,
// 줌/팬 좌표 변환, 노드/포트 히트 테스트, 다중 선택·이동 및 버전형 직렬화를 제공한다.
class NodeGraphModel {
public:
    [[nodiscard]] static Result<std::unique_ptr<NodeGraphModel>> create(double spatial_cell_size = 256.0);

    NodeGraphModel(const NodeGraphModel&) = delete;
    NodeGraphModel& operator=(const NodeGraphModel&) = delete;
    ~NodeGraphModel() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] std::size_t nodeCount() const noexcept;
    [[nodiscard]] std::size_t edgeCount() const noexcept;
    [[nodiscard]] std::size_t selectedCount() const noexcept;
    [[nodiscard]] std::vector<GraphNodeId> selectedNodes() const;
    [[nodiscard]] std::optional<GraphNodeSpec> node(GraphNodeId id) const;
    [[nodiscard]] std::optional<GraphEdgeSpec> edge(GraphEdgeId id) const;

    // 노드·엣지 편집 (dangling port/self-loop/타입 불일치/방향 오류/연결 한도 초과 거부)
    [[nodiscard]] Result<void> addNode(GraphNodeSpec spec);
    [[nodiscard]] Result<void> removeNode(GraphNodeId id) noexcept;
    [[nodiscard]] Result<void> moveNode(GraphNodeId id, LayoutPoint new_origin) noexcept;
    [[nodiscard]] Result<void> addEdge(GraphEdgeSpec spec);
    [[nodiscard]] Result<void> removeEdge(GraphEdgeId id) noexcept;

    // 뷰포트 변환 (줌/팬)
    [[nodiscard]] GraphViewport viewport() const noexcept;
    [[nodiscard]] Result<void> setViewport(GraphViewport vp) noexcept;
    [[nodiscard]] Result<void> panBy(LayoutPoint screen_delta) noexcept;
    [[nodiscard]] Result<void> panTo(LayoutPoint world_origin) noexcept;
    [[nodiscard]] Result<void> zoomAt(LayoutRect region, LayoutPoint screen_point, double factor) noexcept;
    [[nodiscard]] Result<LayoutPoint> worldToScreen(LayoutRect region, LayoutPoint world) const noexcept;
    [[nodiscard]] Result<LayoutPoint> screenToWorld(LayoutRect region, LayoutPoint screen) const noexcept;

    // 공간 쿼리 및 히트 테스트.
    [[nodiscard]] Result<GraphVisibleFrame> visibleFrame(LayoutRect region) const;
    [[nodiscard]] Result<std::optional<GraphNodeId>> hitTestNode(LayoutRect region, LayoutPoint screen_point) const noexcept;
    [[nodiscard]] Result<std::optional<GraphPortHit>> hitTestPort(
        LayoutRect region,
        LayoutPoint screen_point,
        double hit_radius_px = 8.0) const noexcept;

    // 다중 선택 및 일괄 이동.
    [[nodiscard]] Result<void> selectNode(GraphNodeId id, GraphSelectionMode mode = GraphSelectionMode::replace);
    [[nodiscard]] Result<std::size_t> selectInRect(
        LayoutRect region,
        LayoutRect screen_rect,
        GraphSelectionMode mode = GraphSelectionMode::replace);
    void clearSelection() noexcept;
    [[nodiscard]] Result<std::size_t> moveSelectedNodes(LayoutPoint world_delta) noexcept;

    // 버전형 바이너리 스냅샷.
    [[nodiscard]] Result<std::vector<std::byte>> save() const;
    [[nodiscard]] Result<void> restore(std::span<const std::byte> bytes);

private:
    struct Impl;
    explicit NodeGraphModel(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
