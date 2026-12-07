#include <graphics-ui/core/specialized_controls.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <queue>
#include <unordered_set>

namespace graphics_ui::core {
namespace {

std::string toLowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) out.push_back(static_cast<char>(std::tolower(c)));
    return out;
}

} // namespace

// ---------------------------------------------------------------------------
// 1. CodeEditorMinimapModel & CompletionPopupModel
// ---------------------------------------------------------------------------

Result<MinimapFrame> CodeEditorMinimapModel::build(
    std::uint32_t total_lines,
    std::uint32_t first_visible_line,
    std::uint32_t visible_line_count,
    std::span<const std::uint8_t> line_densities,
    std::span<const CodeDiagnosticMarker> diagnostics,
    double minimap_height,
    std::uint32_t max_bands) const {

    if (total_lines == 0 || !std::isfinite(minimap_height) || minimap_height <= 0.0 || max_bands == 0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const std::uint32_t band_count = std::min(total_lines, max_bands);
    MinimapFrame frame;
    frame.bands.resize(band_count);
    const double band_h = minimap_height / static_cast<double>(band_count);

    for (std::uint32_t b = 0; b < band_count; ++b) {
        const std::uint32_t line_start = static_cast<std::uint32_t>(
            (static_cast<std::uint64_t>(b) * total_lines) / band_count);
        const std::uint32_t line_end = std::max(
            line_start + 1u,
            static_cast<std::uint32_t>((static_cast<std::uint64_t>(b + 1u) * total_lines) / band_count));
        double sum = 0.0;
        std::uint32_t sampled = 0;
        // 대용량 문서에서도 O(1) 상한 샘플링으로 빠른 다운샘플링 보장.
        const std::uint32_t stride = std::max(1u, (line_end - line_start) / 8u);
        for (std::uint32_t ln = line_start; ln < line_end && ln < line_densities.size(); ln += stride) {
            sum += static_cast<double>(line_densities[ln]) / 255.0;
            ++sampled;
        }
        frame.bands[b].y = static_cast<double>(b) * band_h;
        frame.bands[b].height = band_h;
        frame.bands[b].density = sampled > 0 ? (sum / static_cast<double>(sampled)) : 0.0;
    }

    for (const auto& diag : diagnostics) {
        if (diag.line >= total_lines) continue;
        const auto b = std::min<std::uint32_t>(
            band_count - 1u,
            static_cast<std::uint32_t>((static_cast<std::uint64_t>(diag.line) * band_count) / total_lines));
        auto& slot = frame.bands[b].highest_severity;
        if (!slot || static_cast<std::uint8_t>(diag.severity) > static_cast<std::uint8_t>(*slot)) {
            slot = diag.severity;
        }
    }

    const double clamped_first = static_cast<double>(std::min(first_visible_line, total_lines));
    const double clamped_vis = static_cast<double>(std::min(visible_line_count, total_lines));
    frame.viewport_y = (clamped_first / static_cast<double>(total_lines)) * minimap_height;
    frame.viewport_height = std::max(4.0, (clamped_vis / static_cast<double>(total_lines)) * minimap_height);
    return frame;
}

Result<std::uint32_t> CodeEditorMinimapModel::lineFromY(
    std::uint32_t total_lines, double y, double minimap_height) const {
    if (total_lines == 0 || !std::isfinite(y) || !std::isfinite(minimap_height) || minimap_height <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const double ratio = std::clamp(y / minimap_height, 0.0, 1.0);
    return std::min(total_lines - 1u, static_cast<std::uint32_t>(ratio * static_cast<double>(total_lines)));
}

void CompletionPopupModel::open(std::vector<CompletionCandidate> candidates) {
    all_ = std::move(candidates);
    prefix_.clear();
    open_ = !all_.empty();
    selected_ = 0;
    rebuildFilter();
}

void CompletionPopupModel::close() noexcept {
    open_ = false;
    filtered_.clear();
    selected_ = 0;
}

void CompletionPopupModel::setFilterPrefix(std::string_view prefix) {
    prefix_.assign(prefix.begin(), prefix.end());
    rebuildFilter();
}

void CompletionPopupModel::rebuildFilter() {
    filtered_.clear();
    if (!open_) return;
    const std::string needle = toLowerAscii(prefix_);
    for (const auto& c : all_) {
        if (needle.empty() || toLowerAscii(c.label).find(needle) != std::string::npos) {
            filtered_.push_back(c);
        }
    }
    if (selected_ >= filtered_.size()) selected_ = 0;
}

void CompletionPopupModel::selectNext() noexcept {
    if (filtered_.empty()) return;
    selected_ = (selected_ + 1) % filtered_.size();
}

void CompletionPopupModel::selectPrev() noexcept {
    if (filtered_.empty()) return;
    selected_ = (selected_ == 0) ? (filtered_.size() - 1) : (selected_ - 1);
}

std::optional<CompletionCandidate> CompletionPopupModel::acceptSelected() {
    if (!open_ || filtered_.empty() || selected_ >= filtered_.size()) return std::nullopt;
    CompletionCandidate picked = filtered_[selected_];
    close();
    return picked;
}

// ---------------------------------------------------------------------------
// 2. RichTextEditorModel
// ---------------------------------------------------------------------------

void RichTextEditorModel::setPlainText(std::string text) {
    pushUndo();
    text_ = std::move(text);
    spans_.clear();
}

void RichTextEditorModel::pushUndo() {
    undo_stack_.push_back(Snapshot{text_, spans_});
    if (undo_stack_.size() > 128) undo_stack_.erase(undo_stack_.begin());
    redo_stack_.clear();
}

Result<void> RichTextEditorModel::insertText(std::size_t pos, std::string_view utf8) {
    if (pos > text_.size()) return std::unexpected(ErrorCode::invalid_argument);
    pushUndo();
    text_.insert(pos, utf8);
    const std::size_t delta = utf8.size();
    for (auto& sp : spans_) {
        if (sp.start >= pos) sp.start += delta;
        if (sp.end >= pos) sp.end += delta;
    }
    return {};
}

Result<void> RichTextEditorModel::eraseText(std::size_t pos, std::size_t len) {
    if (pos > text_.size() || len > text_.size() - pos) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    pushUndo();
    text_.erase(pos, len);
    const std::size_t erase_end = pos + len;
    for (auto& sp : spans_) {
        if (sp.start >= erase_end) sp.start -= len;
        else if (sp.start > pos) sp.start = pos;
        if (sp.end >= erase_end) sp.end -= len;
        else if (sp.end > pos) sp.end = pos;
    }
    std::erase_if(spans_, [](const RichTextStyleSpan& s) { return s.start >= s.end; });
    return {};
}

Result<void> RichTextEditorModel::applyStyle(std::size_t start, std::size_t end, const RichTextStyleSpan& style) {
    if (start >= end || end > text_.size()) return std::unexpected(ErrorCode::invalid_argument);
    pushUndo();
    RichTextStyleSpan s = style;
    s.start = start;
    s.end = end;
    spans_.push_back(s);
    return {};
}

bool RichTextEditorModel::undo() {
    if (undo_stack_.empty()) return false;
    redo_stack_.push_back(Snapshot{text_, spans_});
    auto prev = std::move(undo_stack_.back());
    undo_stack_.pop_back();
    text_ = std::move(prev.text);
    spans_ = std::move(prev.spans);
    return true;
}

bool RichTextEditorModel::redo() {
    if (redo_stack_.empty()) return false;
    undo_stack_.push_back(Snapshot{text_, spans_});
    auto next = std::move(redo_stack_.back());
    redo_stack_.pop_back();
    text_ = std::move(next.text);
    spans_ = std::move(next.spans);
    return true;
}

// ---------------------------------------------------------------------------
// 3. ImageViewerModel
// ---------------------------------------------------------------------------

Result<void> ImageViewerModel::setImageSize(std::uint32_t width, std::uint32_t height) {
    if (width == 0 || height == 0) return std::unexpected(ErrorCode::invalid_argument);
    img_w_ = width;
    img_h_ = height;
    return {};
}

Result<void> ImageViewerModel::setViewportSize(double width, double height) {
    if (!std::isfinite(width) || !std::isfinite(height) || width <= 0.0 || height <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    vp_w_ = width;
    vp_h_ = height;
    return {};
}

Result<void> ImageViewerModel::zoomAt(double pivot_x, double pivot_y, double factor) {
    if (!std::isfinite(pivot_x) || !std::isfinite(pivot_y) || !std::isfinite(factor) || factor <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const double old_zoom = zoom_;
    const double new_zoom = std::clamp(old_zoom * factor, 0.05, 64.0);
    // 피벗 위치의 이미지 좌표를 고정점으로 유지.
    const double img_x = (pivot_x - pan_x_) / old_zoom;
    const double img_y = (pivot_y - pan_y_) / old_zoom;
    zoom_ = new_zoom;
    pan_x_ = pivot_x - img_x * new_zoom;
    pan_y_ = pivot_y - img_y * new_zoom;
    return {};
}

void ImageViewerModel::pan(double dx, double dy) noexcept {
    if (std::isfinite(dx)) pan_x_ += dx;
    if (std::isfinite(dy)) pan_y_ += dy;
}

void ImageViewerModel::fitToViewport() noexcept {
    if (img_w_ == 0 || img_h_ == 0 || vp_w_ <= 0.0 || vp_h_ <= 0.0) return;
    const bool swapped = (rotation_deg_ == 90 || rotation_deg_ == 270);
    const double eff_w = static_cast<double>(swapped ? img_h_ : img_w_);
    const double eff_h = static_cast<double>(swapped ? img_w_ : img_h_);
    zoom_ = std::clamp(std::min(vp_w_ / eff_w, vp_h_ / eff_h), 0.05, 64.0);
    pan_x_ = (vp_w_ - eff_w * zoom_) * 0.5;
    pan_y_ = (vp_h_ - eff_h * zoom_) * 0.5;
}

void ImageViewerModel::actualSize() noexcept {
    zoom_ = 1.0;
    pan_x_ = 0.0;
    pan_y_ = 0.0;
}

void ImageViewerModel::rotate90(bool clockwise) noexcept {
    rotation_deg_ = static_cast<std::uint16_t>((rotation_deg_ + (clockwise ? 90u : 270u)) % 360u);
}

std::optional<std::pair<double, double>> ImageViewerModel::viewportToImagePixel(double vx, double vy) const noexcept {
    if (img_w_ == 0 || img_h_ == 0 || zoom_ <= 0.0) return std::nullopt;
    const double ix = (vx - pan_x_) / zoom_;
    const double iy = (vy - pan_y_) / zoom_;
    if (ix < 0.0 || iy < 0.0 || ix >= static_cast<double>(img_w_) || iy >= static_cast<double>(img_h_)) {
        return std::nullopt;
    }
    return std::pair{ix, iy};
}

// ---------------------------------------------------------------------------
// 4. TableEditorModel
// ---------------------------------------------------------------------------

Result<void> TableEditorModel::resize(std::uint32_t rows, std::uint32_t cols) {
    if (rows == 0 || cols == 0) return std::unexpected(ErrorCode::invalid_argument);
    rows_ = rows;
    cols_ = cols;
    std::erase_if(cells_, [rows, cols](const auto& kv) {
        const auto r = static_cast<std::uint32_t>(kv.first >> 32);
        const auto c = static_cast<std::uint32_t>(kv.first & 0xFFFFFFFFULL);
        return r >= rows || c >= cols;
    });
    return {};
}

Result<void> TableEditorModel::setCell(TableCellCoord coord, std::string value) {
    if (coord.row >= rows_ || coord.col >= cols_) return std::unexpected(ErrorCode::invalid_argument);
    const std::uint64_t key = makeKey(coord);
    std::string before;
    if (const auto it = cells_.find(key); it != cells_.end()) before = it->second;
    if (before == value) return {};
    undo_stack_.push_back(EditOp{key, before, value});
    redo_stack_.clear();
    if (value.empty()) cells_.erase(key);
    else cells_[key] = std::move(value);
    return {};
}

std::string TableEditorModel::cell(TableCellCoord coord) const {
    if (coord.row >= rows_ || coord.col >= cols_) return {};
    if (const auto it = cells_.find(makeKey(coord)); it != cells_.end()) return it->second;
    return {};
}

bool TableEditorModel::undo() {
    if (undo_stack_.empty()) return false;
    auto op = std::move(undo_stack_.back());
    undo_stack_.pop_back();
    if (op.before.empty()) cells_.erase(op.key);
    else cells_[op.key] = op.before;
    redo_stack_.push_back(std::move(op));
    return true;
}

bool TableEditorModel::redo() {
    if (redo_stack_.empty()) return false;
    auto op = std::move(redo_stack_.back());
    redo_stack_.pop_back();
    if (op.after.empty()) cells_.erase(op.key);
    else cells_[op.key] = op.after;
    undo_stack_.push_back(std::move(op));
    return true;
}

std::pair<std::uint32_t, std::uint32_t> TableEditorModel::visibleRowRange(
    double scroll_y, double viewport_height, double row_height) const noexcept {
    if (rows_ == 0 || row_height <= 0.0 || viewport_height <= 0.0) return {0u, 0u};
    const double clamped_y = std::max(0.0, scroll_y);
    const auto first = std::min(rows_, static_cast<std::uint32_t>(std::floor(clamped_y / row_height)));
    const auto count = static_cast<std::uint32_t>(std::ceil(viewport_height / row_height)) + 1u;
    const auto last = std::min(rows_, first + count);
    return {first, last};
}

std::string TableEditorModel::exportCsv(std::uint32_t max_rows) const {
    const std::uint32_t limit = std::min(rows_, max_rows);
    std::string out;
    for (std::uint32_t r = 0; r < limit; ++r) {
        for (std::uint32_t c = 0; c < cols_; ++c) {
            if (c > 0) out.push_back(',');
            out += cell({r, c});
        }
        out.push_back('\n');
    }
    return out;
}

// ---------------------------------------------------------------------------
// 5. PlotViewModel
// ---------------------------------------------------------------------------

void PlotViewModel::addSeries(PlotSeries series) {
    series_.push_back(std::move(series));
}

Result<void> PlotViewModel::setXRange(double x_min, double x_max) {
    if (!std::isfinite(x_min) || !std::isfinite(x_max) || x_min >= x_max) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    x_min_ = x_min;
    x_max_ = x_max;
    return {};
}

Result<void> PlotViewModel::zoomX(double pivot_x, double factor) {
    if (!std::isfinite(pivot_x) || !std::isfinite(factor) || factor <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const double left = (pivot_x - x_min_) / factor;
    const double right = (x_max_ - pivot_x) / factor;
    if (left + right <= 1e-12) return std::unexpected(ErrorCode::invalid_argument);
    x_min_ = pivot_x - left;
    x_max_ = pivot_x + right;
    return {};
}

Result<std::vector<PlotPoint>> PlotViewModel::downsampleForViewport(
    std::size_t series_index, std::uint32_t pixel_width) const {
    if (series_index >= series_.size() || pixel_width == 0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const auto& pts = series_[series_index].points;
    if (pts.empty()) return std::vector<PlotPoint>{};

    const double span = x_max_ - x_min_;
    if (span <= 0.0) return std::unexpected(ErrorCode::invalid_argument);

    // 픽셀 버킷별 min/max 보존 다운샘플링(대용량 100k+ 포인트 피크 손실 방지).
    struct Bucket {
        bool has{false};
        PlotPoint min_pt{};
        PlotPoint max_pt{};
    };
    std::vector<Bucket> buckets(pixel_width);
    for (const auto& pt : pts) {
        if (pt.x < x_min_ || pt.x > x_max_) continue;
        const double norm = (pt.x - x_min_) / span;
        const auto idx = std::min<std::uint32_t>(
            pixel_width - 1u, static_cast<std::uint32_t>(norm * static_cast<double>(pixel_width)));
        auto& b = buckets[idx];
        if (!b.has) {
            b.has = true;
            b.min_pt = pt;
            b.max_pt = pt;
        } else {
            if (pt.y < b.min_pt.y) b.min_pt = pt;
            if (pt.y > b.max_pt.y) b.max_pt = pt;
        }
    }

    std::vector<PlotPoint> out;
    out.reserve(static_cast<std::size_t>(pixel_width) * 2u);
    for (const auto& b : buckets) {
        if (!b.has) continue;
        if (b.min_pt.x <= b.max_pt.x) {
            out.push_back(b.min_pt);
            if (!(b.min_pt == b.max_pt)) out.push_back(b.max_pt);
        } else {
            out.push_back(b.max_pt);
            out.push_back(b.min_pt);
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// 6. GraphViewModel
// ---------------------------------------------------------------------------

Result<void> GraphViewModel::addNode(GraphNode node) {
    if (node.id == 0 || id_to_index_.contains(node.id)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    id_to_index_[node.id] = nodes_.size();
    nodes_.push_back(std::move(node));
    return {};
}

Result<void> GraphViewModel::addEdge(GraphEdge edge) {
    if (!id_to_index_.contains(edge.from) || !id_to_index_.contains(edge.to)) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    edges_.push_back(edge);
    return {};
}

void GraphViewModel::stepForceLayout(std::uint32_t iterations, double step_scale) {
    const std::size_t n = nodes_.size();
    if (n < 2) return;
    std::vector<double> dx(n, 0.0);
    std::vector<double> dy(n, 0.0);

    for (std::uint32_t iter = 0; iter < iterations; ++iter) {
        std::fill(dx.begin(), dx.end(), 0.0);
        std::fill(dy.begin(), dy.end(), 0.0);
        // 반발력.
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = i + 1; j < n; ++j) {
                const double vx = nodes_[i].x - nodes_[j].x;
                const double vy = nodes_[i].y - nodes_[j].y;
                const double dist2 = vx * vx + vy * vy + 1.0;
                const double inv = 100.0 / dist2;
                dx[i] += vx * inv;
                dy[i] += vy * inv;
                dx[j] -= vx * inv;
                dy[j] -= vy * inv;
            }
        }
        // 인력(엣지 스프링).
        for (const auto& e : edges_) {
            const std::size_t a = id_to_index_.at(e.from);
            const std::size_t b = id_to_index_.at(e.to);
            const double vx = nodes_[b].x - nodes_[a].x;
            const double vy = nodes_[b].y - nodes_[a].y;
            dx[a] += vx * 0.05 * e.weight;
            dy[a] += vy * 0.05 * e.weight;
            dx[b] -= vx * 0.05 * e.weight;
            dy[b] -= vy * 0.05 * e.weight;
        }
        for (std::size_t i = 0; i < n; ++i) {
            nodes_[i].x += std::clamp(dx[i] * step_scale, -25.0, 25.0);
            nodes_[i].y += std::clamp(dy[i] * step_scale, -25.0, 25.0);
        }
    }
}

std::vector<std::uint32_t> GraphViewModel::reachableFrom(std::uint32_t start_id) const {
    std::vector<std::uint32_t> visited_order;
    if (!id_to_index_.contains(start_id)) return visited_order;
    std::unordered_set<std::uint32_t> seen;
    std::queue<std::uint32_t> q;
    seen.insert(start_id);
    q.push(start_id);
    while (!q.empty()) {
        const auto cur = q.front();
        q.pop();
        visited_order.push_back(cur);
        for (const auto& e : edges_) {
            if (e.from == cur && !seen.contains(e.to)) {
                seen.insert(e.to);
                q.push(e.to);
            }
        }
    }
    return visited_order;
}

std::vector<std::uint32_t> GraphViewModel::visibleNodes(LayoutRect viewport) const {
    std::vector<std::uint32_t> out;
    for (const auto& n : nodes_) {
        if (n.x >= viewport.x && n.x <= viewport.x + viewport.width &&
            n.y >= viewport.y && n.y <= viewport.y + viewport.height) {
            out.push_back(n.id);
        }
    }
    return out;
}

Result<void> GraphViewModel::moveNode(std::uint32_t id, double x, double y) {
    if (!std::isfinite(x) || !std::isfinite(y)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto it = id_to_index_.find(id);
    if (it == id_to_index_.end()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    nodes_[it->second].x = x;
    nodes_[it->second].y = y;
    return {};
}

} // namespace graphics_ui::core
