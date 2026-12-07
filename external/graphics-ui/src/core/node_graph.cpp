#include <graphics-ui/core/node_graph.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace graphics_ui::core {
namespace {

constexpr std::array<std::uint8_t, 4> kGraphMagic{'G', 'N', 'G', 'R'};
constexpr std::uint32_t kGraphBinaryVersion = 1;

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

bool isFinitePoint(LayoutPoint p) noexcept {
    return std::isfinite(p.x) && std::isfinite(p.y);
}

bool isValidRect(LayoutRect r) noexcept {
    return std::isfinite(r.x) && std::isfinite(r.y) &&
           std::isfinite(r.width) && std::isfinite(r.height) &&
           r.width >= 0.0 && r.height >= 0.0;
}

bool rectsIntersect(LayoutRect a, LayoutRect b) noexcept {
    return a.x <= b.x + b.width && a.x + a.width >= b.x &&
           a.y <= b.y + b.height && a.y + a.height >= b.y;
}

bool pointInRect(LayoutPoint p, LayoutRect r) noexcept {
    return p.x >= r.x && p.x <= r.x + r.width &&
           p.y >= r.y && p.y <= r.y + r.height;
}

bool isValidDirection(GraphPortDirection dir) noexcept {
    return dir == GraphPortDirection::input || dir == GraphPortDirection::output;
}

bool isValidViewport(const GraphViewport& vp) noexcept {
    return isFinitePoint(vp.origin) &&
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

void writeString(std::vector<std::byte>& out, const std::string& text) {
    writeU32(out, static_cast<std::uint32_t>(text.size()));
    for (char ch : text) {
        out.push_back(static_cast<std::byte>(static_cast<unsigned char>(ch)));
    }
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

    [[nodiscard]] bool readString(std::string& out, std::size_t max_len = 65536u) {
        std::uint32_t len = 0;
        if (!readU32(len) || len > max_len || len > data.size() - pos) {
            return false;
        }
        out.resize(len);
        if (len > 0) {
            std::memcpy(out.data(), data.data() + pos, len);
            pos += len;
        }
        return true;
    }

    [[nodiscard]] bool atEnd() const noexcept { return pos == data.size(); }
};

struct NodeEntry {
    GraphNodeSpec spec;
    std::uint64_t z_order{};
    std::vector<GraphEdgeId> incident_edges;
};

} // namespace

struct NodeGraphModel::Impl {
    double cell_size{256.0};
    GraphViewport viewport{};
    std::uint64_t revision{1};
    std::uint64_t next_z_order{1};
    std::unordered_map<GraphNodeId, NodeEntry> nodes;
    std::unordered_map<GraphEdgeId, GraphEdgeSpec> edges;
    std::unordered_set<GraphNodeId> selected;
    std::unordered_map<CellKey, std::vector<GraphNodeId>, CellKeyHash> spatial_grid;

    [[nodiscard]] std::int64_t toCell(double coord) const noexcept {
        return static_cast<std::int64_t>(std::floor(coord / cell_size));
    }

    void indexNode(GraphNodeId id, LayoutRect bounds) {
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

    void unindexNode(GraphNodeId id, LayoutRect bounds) noexcept {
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

    [[nodiscard]] static const GraphPortSpec* findPort(const GraphNodeSpec& node, GraphPortId port_id) noexcept {
        for (const auto& port : node.ports) {
            if (port.id == port_id) {
                return &port;
            }
        }
        return nullptr;
    }

    [[nodiscard]] std::size_t countPortConnections(GraphNodeId node_id, GraphPortId port_id) const noexcept {
        const auto it = nodes.find(node_id);
        if (it == nodes.end()) {
            return 0;
        }
        std::size_t count = 0;
        for (GraphEdgeId edge_id : it->second.incident_edges) {
            const auto eit = edges.find(edge_id);
            if (eit == edges.end()) {
                continue;
            }
            const auto& e = eit->second;
            if ((e.from_node == node_id && e.from_port == port_id) ||
                (e.to_node == node_id && e.to_port == port_id)) {
                ++count;
            }
        }
        return count;
    }

    [[nodiscard]] LayoutPoint worldToScreenUnchecked(LayoutRect region, LayoutPoint world) const noexcept {
        return LayoutPoint{
            region.x + (world.x - viewport.origin.x) * viewport.zoom,
            region.y + (world.y - viewport.origin.y) * viewport.zoom,
        };
    }

    [[nodiscard]] LayoutPoint screenToWorldUnchecked(LayoutRect region, LayoutPoint screen) const noexcept {
        return LayoutPoint{
            viewport.origin.x + (screen.x - region.x) / viewport.zoom,
            viewport.origin.y + (screen.y - region.y) / viewport.zoom,
        };
    }

    [[nodiscard]] Result<void> addNodeInternal(GraphNodeSpec spec) {
        if (spec.id == 0 || !isValidUtf8(spec.title) || !isValidRect(spec.bounds)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (nodes.contains(spec.id)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        std::unordered_set<GraphPortId> seen_ports;
        seen_ports.reserve(spec.ports.size());
        for (const auto& port : spec.ports) {
            if (port.id == 0 || !isValidDirection(port.direction) ||
                !isValidUtf8(port.type_tag) || !isFinitePoint(port.local_offset)) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            if (!seen_ports.insert(port.id).second) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
        }

        const GraphNodeId id = spec.id;
        const LayoutRect bounds = spec.bounds;
        NodeEntry entry;
        entry.spec = std::move(spec);
        entry.z_order = next_z_order++;
        nodes.emplace(id, std::move(entry));
        indexNode(id, bounds);
        return {};
    }

    [[nodiscard]] Result<void> addEdgeInternal(GraphEdgeSpec spec) {
        if (spec.id == 0 || spec.from_node == 0 || spec.to_node == 0 ||
            spec.from_port == 0 || spec.to_port == 0) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (spec.from_node == spec.to_node) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (edges.contains(spec.id)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        auto from_it = nodes.find(spec.from_node);
        auto to_it = nodes.find(spec.to_node);
        if (from_it == nodes.end() || to_it == nodes.end()) {
            return std::unexpected(ErrorCode::stale_handle);
        }

        const GraphPortSpec* from_port = findPort(from_it->second.spec, spec.from_port);
        const GraphPortSpec* to_port = findPort(to_it->second.spec, spec.to_port);
        if (from_port == nullptr || to_port == nullptr) {
            return std::unexpected(ErrorCode::stale_handle);
        }
        if (from_port->direction != GraphPortDirection::output ||
            to_port->direction != GraphPortDirection::input) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!from_port->type_tag.empty() && !to_port->type_tag.empty() &&
            from_port->type_tag != to_port->type_tag) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        for (GraphEdgeId existing_id : from_it->second.incident_edges) {
            const auto eit = edges.find(existing_id);
            if (eit != edges.end() &&
                eit->second.from_node == spec.from_node &&
                eit->second.from_port == spec.from_port &&
                eit->second.to_node == spec.to_node &&
                eit->second.to_port == spec.to_port) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
        }

        if (from_port->max_connections > 0 &&
            countPortConnections(spec.from_node, spec.from_port) >= from_port->max_connections) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (to_port->max_connections > 0 &&
            countPortConnections(spec.to_node, spec.to_port) >= to_port->max_connections) {
            return std::unexpected(ErrorCode::invalid_argument);
        }

        const GraphEdgeId edge_id = spec.id;
        edges.emplace(edge_id, spec);
        from_it->second.incident_edges.push_back(edge_id);
        to_it->second.incident_edges.push_back(edge_id);
        return {};
    }
};

NodeGraphModel::NodeGraphModel(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
NodeGraphModel::~NodeGraphModel() noexcept = default;

Result<std::unique_ptr<NodeGraphModel>> NodeGraphModel::create(double spatial_cell_size) {
    if (!std::isfinite(spatial_cell_size) || spatial_cell_size <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto impl = std::make_unique<Impl>();
    impl->cell_size = spatial_cell_size;
    return std::unique_ptr<NodeGraphModel>(new NodeGraphModel(std::move(impl)));
}

std::uint64_t NodeGraphModel::revision() const noexcept { return impl_->revision; }
std::size_t NodeGraphModel::nodeCount() const noexcept { return impl_->nodes.size(); }
std::size_t NodeGraphModel::edgeCount() const noexcept { return impl_->edges.size(); }
std::size_t NodeGraphModel::selectedCount() const noexcept { return impl_->selected.size(); }

std::vector<GraphNodeId> NodeGraphModel::selectedNodes() const {
    std::vector<GraphNodeId> out(impl_->selected.begin(), impl_->selected.end());
    std::sort(out.begin(), out.end());
    return out;
}

std::optional<GraphNodeSpec> NodeGraphModel::node(GraphNodeId id) const {
    const auto it = impl_->nodes.find(id);
    if (it == impl_->nodes.end()) {
        return std::nullopt;
    }
    return it->second.spec;
}

std::optional<GraphEdgeSpec> NodeGraphModel::edge(GraphEdgeId id) const {
    const auto it = impl_->edges.find(id);
    if (it == impl_->edges.end()) {
        return std::nullopt;
    }
    return it->second;
}

Result<void> NodeGraphModel::addNode(GraphNodeSpec spec) {
    if (auto ok = impl_->addNodeInternal(std::move(spec)); !ok) {
        return ok;
    }
    ++impl_->revision;
    return {};
}

Result<void> NodeGraphModel::removeNode(GraphNodeId id) noexcept {
    auto it = impl_->nodes.find(id);
    if (it == impl_->nodes.end()) {
        return std::unexpected(ErrorCode::stale_handle);
    }

    const LayoutRect old_bounds = it->second.spec.bounds;
    const std::vector<GraphEdgeId> to_remove = it->second.incident_edges;
    for (GraphEdgeId edge_id : to_remove) {
        auto eit = impl_->edges.find(edge_id);
        if (eit == impl_->edges.end()) {
            continue;
        }
        const GraphNodeId other_id =
            (eit->second.from_node == id) ? eit->second.to_node : eit->second.from_node;
        if (auto oit = impl_->nodes.find(other_id); oit != impl_->nodes.end()) {
            auto& inc = oit->second.incident_edges;
            inc.erase(std::remove(inc.begin(), inc.end(), edge_id), inc.end());
        }
        impl_->edges.erase(eit);
    }

    impl_->unindexNode(id, old_bounds);
    impl_->selected.erase(id);
    impl_->nodes.erase(it);
    ++impl_->revision;
    return {};
}

Result<void> NodeGraphModel::moveNode(GraphNodeId id, LayoutPoint new_origin) noexcept {
    if (!isFinitePoint(new_origin)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto it = impl_->nodes.find(id);
    if (it == impl_->nodes.end()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    const LayoutRect old_bounds = it->second.spec.bounds;
    if (old_bounds.x == new_origin.x && old_bounds.y == new_origin.y) {
        return {};
    }

    impl_->unindexNode(id, old_bounds);
    it->second.spec.bounds.x = new_origin.x;
    it->second.spec.bounds.y = new_origin.y;
    impl_->indexNode(id, it->second.spec.bounds);
    ++impl_->revision;
    return {};
}

Result<void> NodeGraphModel::addEdge(GraphEdgeSpec spec) {
    if (auto ok = impl_->addEdgeInternal(spec); !ok) {
        return ok;
    }
    ++impl_->revision;
    return {};
}

Result<void> NodeGraphModel::removeEdge(GraphEdgeId id) noexcept {
    auto eit = impl_->edges.find(id);
    if (eit == impl_->edges.end()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    const GraphEdgeSpec spec = eit->second;
    if (auto fit = impl_->nodes.find(spec.from_node); fit != impl_->nodes.end()) {
        auto& inc = fit->second.incident_edges;
        inc.erase(std::remove(inc.begin(), inc.end(), id), inc.end());
    }
    if (auto tit = impl_->nodes.find(spec.to_node); tit != impl_->nodes.end()) {
        auto& inc = tit->second.incident_edges;
        inc.erase(std::remove(inc.begin(), inc.end(), id), inc.end());
    }
    impl_->edges.erase(eit);
    ++impl_->revision;
    return {};
}

GraphViewport NodeGraphModel::viewport() const noexcept { return impl_->viewport; }

Result<void> NodeGraphModel::setViewport(GraphViewport vp) noexcept {
    if (!isValidViewport(vp)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (impl_->viewport != vp) {
        impl_->viewport = vp;
        ++impl_->revision;
    }
    return {};
}

Result<void> NodeGraphModel::panBy(LayoutPoint screen_delta) noexcept {
    if (!isFinitePoint(screen_delta)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (screen_delta.x == 0.0 && screen_delta.y == 0.0) {
        return {};
    }
    impl_->viewport.origin.x -= screen_delta.x / impl_->viewport.zoom;
    impl_->viewport.origin.y -= screen_delta.y / impl_->viewport.zoom;
    ++impl_->revision;
    return {};
}

Result<void> NodeGraphModel::panTo(LayoutPoint world_origin) noexcept {
    if (!isFinitePoint(world_origin)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (impl_->viewport.origin != world_origin) {
        impl_->viewport.origin = world_origin;
        ++impl_->revision;
    }
    return {};
}

Result<void> NodeGraphModel::zoomAt(LayoutRect region, LayoutPoint screen_point, double factor) noexcept {
    if (!isValidRect(region) || !isFinitePoint(screen_point) || !std::isfinite(factor) || factor <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const LayoutPoint anchor_world = impl_->screenToWorldUnchecked(region, screen_point);
    const double new_zoom = std::clamp(impl_->viewport.zoom * factor, impl_->viewport.min_zoom, impl_->viewport.max_zoom);
    if (std::abs(new_zoom - impl_->viewport.zoom) <= 1e-12) {
        return {};
    }
    impl_->viewport.zoom = new_zoom;
    impl_->viewport.origin.x = anchor_world.x - (screen_point.x - region.x) / new_zoom;
    impl_->viewport.origin.y = anchor_world.y - (screen_point.y - region.y) / new_zoom;
    ++impl_->revision;
    return {};
}

Result<LayoutPoint> NodeGraphModel::worldToScreen(LayoutRect region, LayoutPoint world) const noexcept {
    if (!isValidRect(region) || !isFinitePoint(world)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return impl_->worldToScreenUnchecked(region, world);
}

Result<LayoutPoint> NodeGraphModel::screenToWorld(LayoutRect region, LayoutPoint screen) const noexcept {
    if (!isValidRect(region) || !isFinitePoint(screen)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return impl_->screenToWorldUnchecked(region, screen);
}

Result<GraphVisibleFrame> NodeGraphModel::visibleFrame(LayoutRect region) const {
    if (!isValidRect(region)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const LayoutPoint wmin = impl_->screenToWorldUnchecked(region, {region.x, region.y});
    const LayoutPoint wmax = impl_->screenToWorldUnchecked(region, {region.x + region.width, region.y + region.height});
    const LayoutRect world_view{wmin.x, wmin.y, std::max(0.0, wmax.x - wmin.x), std::max(0.0, wmax.y - wmin.y)};

    const auto min_cx = impl_->toCell(world_view.x);
    const auto max_cx = impl_->toCell(world_view.x + world_view.width);
    const auto min_cy = impl_->toCell(world_view.y);
    const auto max_cy = impl_->toCell(world_view.y + world_view.height);

    GraphVisibleFrame frame;
    std::unordered_set<GraphNodeId> seen_nodes;
    std::vector<const NodeEntry*> visible_entries;

    for (std::int64_t cy = min_cy; cy <= max_cy; ++cy) {
        for (std::int64_t cx = min_cx; cx <= max_cx; ++cx) {
            ++frame.visited_cells;
            const auto bit = impl_->spatial_grid.find(CellKey{cx, cy});
            if (bit == impl_->spatial_grid.end()) {
                continue;
            }
            for (GraphNodeId id : bit->second) {
                if (!seen_nodes.insert(id).second) {
                    continue;
                }
                const auto nit = impl_->nodes.find(id);
                if (nit == impl_->nodes.end()) {
                    continue;
                }
                if (rectsIntersect(nit->second.spec.bounds, world_view)) {
                    visible_entries.push_back(&nit->second);
                }
            }
        }
    }

    std::sort(visible_entries.begin(), visible_entries.end(), [](const NodeEntry* a, const NodeEntry* b) {
        return a->z_order < b->z_order;
    });

    frame.nodes.reserve(visible_entries.size());
    std::unordered_set<GraphEdgeId> seen_edges;
    std::vector<const GraphEdgeSpec*> visible_edges;

    for (const NodeEntry* entry : visible_entries) {
        const auto& b = entry->spec.bounds;
        const LayoutPoint tl = impl_->worldToScreenUnchecked(region, {b.x, b.y});
        frame.nodes.push_back(GraphVisibleNode{
            entry->spec.id,
            LayoutRect{tl.x, tl.y, b.width * impl_->viewport.zoom, b.height * impl_->viewport.zoom},
            impl_->selected.contains(entry->spec.id),
        });
        for (GraphEdgeId edge_id : entry->incident_edges) {
            if (!seen_edges.insert(edge_id).second) {
                continue;
            }
            if (const auto eit = impl_->edges.find(edge_id); eit != impl_->edges.end()) {
                visible_edges.push_back(&eit->second);
            }
        }
    }

    std::sort(visible_edges.begin(), visible_edges.end(), [](const GraphEdgeSpec* a, const GraphEdgeSpec* b) {
        return a->id < b->id;
    });

    frame.edges.reserve(visible_edges.size());
    for (const GraphEdgeSpec* e : visible_edges) {
        const auto fit = impl_->nodes.find(e->from_node);
        const auto tit = impl_->nodes.find(e->to_node);
        if (fit == impl_->nodes.end() || tit == impl_->nodes.end()) {
            continue;
        }
        const GraphPortSpec* fp = Impl::findPort(fit->second.spec, e->from_port);
        const GraphPortSpec* tp = Impl::findPort(tit->second.spec, e->to_port);
        if (fp == nullptr || tp == nullptr) {
            continue;
        }
        const LayoutPoint wstart{
            fit->second.spec.bounds.x + fp->local_offset.x,
            fit->second.spec.bounds.y + fp->local_offset.y,
        };
        const LayoutPoint wend{
            tit->second.spec.bounds.x + tp->local_offset.x,
            tit->second.spec.bounds.y + tp->local_offset.y,
        };
        frame.edges.push_back(GraphVisibleEdge{
            e->id,
            e->from_node,
            e->from_port,
            e->to_node,
            e->to_port,
            impl_->worldToScreenUnchecked(region, wstart),
            impl_->worldToScreenUnchecked(region, wend),
        });
    }

    return frame;
}

Result<std::optional<GraphNodeId>> NodeGraphModel::hitTestNode(LayoutRect region, LayoutPoint screen_point) const noexcept {
    if (!isValidRect(region) || !isFinitePoint(screen_point)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!pointInRect(screen_point, region)) {
        return std::optional<GraphNodeId>{};
    }

    const LayoutPoint world = impl_->screenToWorldUnchecked(region, screen_point);
    const CellKey key{impl_->toCell(world.x), impl_->toCell(world.y)};
    const auto bit = impl_->spatial_grid.find(key);
    if (bit == impl_->spatial_grid.end()) {
        return std::optional<GraphNodeId>{};
    }

    std::optional<GraphNodeId> best_id;
    std::uint64_t best_z = 0;
    for (GraphNodeId id : bit->second) {
        const auto nit = impl_->nodes.find(id);
        if (nit == impl_->nodes.end()) {
            continue;
        }
        if (pointInRect(world, nit->second.spec.bounds) && nit->second.z_order >= best_z) {
            best_z = nit->second.z_order;
            best_id = id;
        }
    }
    return best_id;
}

Result<std::optional<GraphPortHit>> NodeGraphModel::hitTestPort(
    LayoutRect region,
    LayoutPoint screen_point,
    double hit_radius_px) const noexcept {
    if (!isValidRect(region) || !isFinitePoint(screen_point) || !std::isfinite(hit_radius_px) || hit_radius_px < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const LayoutPoint world = impl_->screenToWorldUnchecked(region, screen_point);
    const double world_radius = hit_radius_px / impl_->viewport.zoom;
    const auto min_cx = impl_->toCell(world.x - world_radius);
    const auto max_cx = impl_->toCell(world.x + world_radius);
    const auto min_cy = impl_->toCell(world.y - world_radius);
    const auto max_cy = impl_->toCell(world.y + world_radius);

    const double max_dist_sq = hit_radius_px * hit_radius_px;
    std::optional<GraphPortHit> best;
    double best_dist_sq = max_dist_sq + 1.0;
    std::uint64_t best_z = 0;

    for (std::int64_t cy = min_cy; cy <= max_cy; ++cy) {
        for (std::int64_t cx = min_cx; cx <= max_cx; ++cx) {
            const auto bit = impl_->spatial_grid.find(CellKey{cx, cy});
            if (bit == impl_->spatial_grid.end()) {
                continue;
            }
            for (GraphNodeId id : bit->second) {
                const auto nit = impl_->nodes.find(id);
                if (nit == impl_->nodes.end()) {
                    continue;
                }
                const auto& entry = nit->second;
                for (const auto& port : entry.spec.ports) {
                    const LayoutPoint pworld{
                        entry.spec.bounds.x + port.local_offset.x,
                        entry.spec.bounds.y + port.local_offset.y,
                    };
                    const LayoutPoint pscreen = impl_->worldToScreenUnchecked(region, pworld);
                    const double dx = pscreen.x - screen_point.x;
                    const double dy = pscreen.y - screen_point.y;
                    const double dist_sq = dx * dx + dy * dy;
                    if (dist_sq <= max_dist_sq &&
                        (dist_sq < best_dist_sq - 1e-9 ||
                         (std::abs(dist_sq - best_dist_sq) <= 1e-9 && entry.z_order >= best_z))) {
                        best_dist_sq = dist_sq;
                        best_z = entry.z_order;
                        best = GraphPortHit{id, port.id, port.direction, pscreen};
                    }
                }
            }
        }
    }
    return best;
}

Result<void> NodeGraphModel::selectNode(GraphNodeId id, GraphSelectionMode mode) {
    if (!impl_->nodes.contains(id)) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    bool changed = false;
    if (mode == GraphSelectionMode::replace) {
        if (impl_->selected.size() != 1 || !impl_->selected.contains(id)) {
            impl_->selected.clear();
            impl_->selected.insert(id);
            changed = true;
        }
    } else if (mode == GraphSelectionMode::add) {
        changed = impl_->selected.insert(id).second;
    } else if (mode == GraphSelectionMode::toggle) {
        if (impl_->selected.contains(id)) {
            impl_->selected.erase(id);
        } else {
            impl_->selected.insert(id);
        }
        changed = true;
    } else {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (changed) {
        ++impl_->revision;
    }
    return {};
}

Result<std::size_t> NodeGraphModel::selectInRect(
    LayoutRect region,
    LayoutRect screen_rect,
    GraphSelectionMode mode) {
    if (!isValidRect(region) || !isValidRect(screen_rect)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (mode != GraphSelectionMode::replace && mode != GraphSelectionMode::add && mode != GraphSelectionMode::toggle) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const LayoutPoint wmin = impl_->screenToWorldUnchecked(region, {screen_rect.x, screen_rect.y});
    const LayoutPoint wmax = impl_->screenToWorldUnchecked(
        region, {screen_rect.x + screen_rect.width, screen_rect.y + screen_rect.height});
    const LayoutRect world_box{wmin.x, wmin.y, std::max(0.0, wmax.x - wmin.x), std::max(0.0, wmax.y - wmin.y)};

    const auto min_cx = impl_->toCell(world_box.x);
    const auto max_cx = impl_->toCell(world_box.x + world_box.width);
    const auto min_cy = impl_->toCell(world_box.y);
    const auto max_cy = impl_->toCell(world_box.y + world_box.height);

    std::unordered_set<GraphNodeId> matched;
    for (std::int64_t cy = min_cy; cy <= max_cy; ++cy) {
        for (std::int64_t cx = min_cx; cx <= max_cx; ++cx) {
            const auto bit = impl_->spatial_grid.find(CellKey{cx, cy});
            if (bit == impl_->spatial_grid.end()) {
                continue;
            }
            for (GraphNodeId id : bit->second) {
                const auto nit = impl_->nodes.find(id);
                if (nit != impl_->nodes.end() && rectsIntersect(nit->second.spec.bounds, world_box)) {
                    matched.insert(id);
                }
            }
        }
    }

    if (mode == GraphSelectionMode::replace) {
        impl_->selected = matched;
    } else if (mode == GraphSelectionMode::add) {
        for (GraphNodeId id : matched) {
            impl_->selected.insert(id);
        }
    } else {
        for (GraphNodeId id : matched) {
            if (impl_->selected.contains(id)) {
                impl_->selected.erase(id);
            } else {
                impl_->selected.insert(id);
            }
        }
    }
    ++impl_->revision;
    return impl_->selected.size();
}

void NodeGraphModel::clearSelection() noexcept {
    if (!impl_->selected.empty()) {
        impl_->selected.clear();
        ++impl_->revision;
    }
}

Result<std::size_t> NodeGraphModel::moveSelectedNodes(LayoutPoint world_delta) noexcept {
    if (!isFinitePoint(world_delta)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (impl_->selected.empty() || (world_delta.x == 0.0 && world_delta.y == 0.0)) {
        return impl_->selected.size();
    }
    for (GraphNodeId id : impl_->selected) {
        auto nit = impl_->nodes.find(id);
        if (nit == impl_->nodes.end()) {
            continue;
        }
        impl_->unindexNode(id, nit->second.spec.bounds);
        nit->second.spec.bounds.x += world_delta.x;
        nit->second.spec.bounds.y += world_delta.y;
        impl_->indexNode(id, nit->second.spec.bounds);
    }
    ++impl_->revision;
    return impl_->selected.size();
}

Result<std::vector<std::byte>> NodeGraphModel::save() const {
    std::vector<const NodeEntry*> sorted_nodes;
    sorted_nodes.reserve(impl_->nodes.size());
    for (const auto& [_, entry] : impl_->nodes) {
        sorted_nodes.push_back(&entry);
    }
    std::sort(sorted_nodes.begin(), sorted_nodes.end(), [](const NodeEntry* a, const NodeEntry* b) {
        return a->z_order < b->z_order;
    });

    std::vector<const GraphEdgeSpec*> sorted_edges;
    sorted_edges.reserve(impl_->edges.size());
    for (const auto& [_, edge] : impl_->edges) {
        sorted_edges.push_back(&edge);
    }
    std::sort(sorted_edges.begin(), sorted_edges.end(), [](const GraphEdgeSpec* a, const GraphEdgeSpec* b) {
        return a->id < b->id;
    });

    std::vector<GraphNodeId> sorted_selected = selectedNodes();

    std::vector<std::byte> out;
    out.reserve(64 + sorted_nodes.size() * 64 + sorted_edges.size() * 40 + sorted_selected.size() * 8);
    for (std::uint8_t b : kGraphMagic) {
        writeU8(out, b);
    }
    writeU32(out, kGraphBinaryVersion);
    writeDouble(out, impl_->cell_size);
    writeDouble(out, impl_->viewport.origin.x);
    writeDouble(out, impl_->viewport.origin.y);
    writeDouble(out, impl_->viewport.zoom);
    writeDouble(out, impl_->viewport.min_zoom);
    writeDouble(out, impl_->viewport.max_zoom);

    writeU32(out, static_cast<std::uint32_t>(sorted_nodes.size()));
    for (const NodeEntry* entry : sorted_nodes) {
        const auto& n = entry->spec;
        writeU64(out, n.id);
        writeString(out, n.title);
        writeDouble(out, n.bounds.x);
        writeDouble(out, n.bounds.y);
        writeDouble(out, n.bounds.width);
        writeDouble(out, n.bounds.height);
        writeU32(out, static_cast<std::uint32_t>(n.ports.size()));
        for (const auto& p : n.ports) {
            writeU64(out, p.id);
            writeU8(out, static_cast<std::uint8_t>(p.direction));
            writeString(out, p.type_tag);
            writeDouble(out, p.local_offset.x);
            writeDouble(out, p.local_offset.y);
            writeU32(out, p.max_connections);
        }
    }

    writeU32(out, static_cast<std::uint32_t>(sorted_edges.size()));
    for (const GraphEdgeSpec* e : sorted_edges) {
        writeU64(out, e->id);
        writeU64(out, e->from_node);
        writeU64(out, e->from_port);
        writeU64(out, e->to_node);
        writeU64(out, e->to_port);
    }

    writeU32(out, static_cast<std::uint32_t>(sorted_selected.size()));
    for (GraphNodeId sid : sorted_selected) {
        writeU64(out, sid);
    }

    return out;
}

Result<void> NodeGraphModel::restore(std::span<const std::byte> bytes) {
    ByteReader reader{bytes, 0};
    for (std::uint8_t expected : kGraphMagic) {
        std::uint8_t actual = 0;
        if (!reader.readU8(actual) || actual != expected) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    std::uint32_t snapshot_version = 0;
    if (!reader.readU32(snapshot_version) || snapshot_version != kGraphBinaryVersion) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    double cell_size = 0.0;
    GraphViewport vp{};
    if (!reader.readDouble(cell_size) ||
        !reader.readDouble(vp.origin.x) ||
        !reader.readDouble(vp.origin.y) ||
        !reader.readDouble(vp.zoom) ||
        !reader.readDouble(vp.min_zoom) ||
        !reader.readDouble(vp.max_zoom)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!std::isfinite(cell_size) || cell_size <= 0.0 || !isValidViewport(vp)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    auto next_impl = std::make_unique<Impl>();
    next_impl->cell_size = cell_size;
    next_impl->viewport = vp;

    std::uint32_t node_count = 0;
    if (!reader.readU32(node_count) || node_count > 1000000u) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (std::uint32_t i = 0; i < node_count; ++i) {
        GraphNodeSpec n;
        std::uint32_t port_count = 0;
        if (!reader.readU64(n.id) ||
            !reader.readString(n.title) ||
            !reader.readDouble(n.bounds.x) ||
            !reader.readDouble(n.bounds.y) ||
            !reader.readDouble(n.bounds.width) ||
            !reader.readDouble(n.bounds.height) ||
            !reader.readU32(port_count) ||
            port_count > 1024u) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        n.ports.reserve(port_count);
        for (std::uint32_t j = 0; j < port_count; ++j) {
            GraphPortSpec p;
            std::uint8_t dir_raw = 0;
            if (!reader.readU64(p.id) ||
                !reader.readU8(dir_raw) ||
                !reader.readString(p.type_tag) ||
                !reader.readDouble(p.local_offset.x) ||
                !reader.readDouble(p.local_offset.y) ||
                !reader.readU32(p.max_connections)) {
                return std::unexpected(ErrorCode::invalid_argument);
            }
            p.direction = static_cast<GraphPortDirection>(dir_raw);
            n.ports.push_back(std::move(p));
        }
        if (auto ok = next_impl->addNodeInternal(std::move(n)); !ok) {
            return ok;
        }
    }

    std::uint32_t edge_count = 0;
    if (!reader.readU32(edge_count) || edge_count > 4000000u) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (std::uint32_t i = 0; i < edge_count; ++i) {
        GraphEdgeSpec e;
        if (!reader.readU64(e.id) ||
            !reader.readU64(e.from_node) ||
            !reader.readU64(e.from_port) ||
            !reader.readU64(e.to_node) ||
            !reader.readU64(e.to_port)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (auto ok = next_impl->addEdgeInternal(e); !ok) {
            return ok;
        }
    }

    std::uint32_t sel_count = 0;
    if (!reader.readU32(sel_count) || sel_count > node_count) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (std::uint32_t i = 0; i < sel_count; ++i) {
        GraphNodeId sid = 0;
        if (!reader.readU64(sid) || !next_impl->nodes.contains(sid)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        next_impl->selected.insert(sid);
    }

    if (!reader.atEnd()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    next_impl->revision = impl_->revision + 1;
    impl_ = std::move(next_impl);
    return {};
}

} // namespace graphics_ui::core
