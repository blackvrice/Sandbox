#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>
#include <graphics-ui/core/render.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace graphics_ui::core {

// ---------------------------------------------------------------------------
// 1. CodeEditor Minimap, Completion Popup, Diagnostic Overlay
// ---------------------------------------------------------------------------

enum class DiagnosticSeverity : std::uint8_t {
    hint = 0,
    info = 1,
    warning = 2,
    error = 3,
};

struct CodeDiagnosticMarker {
    std::uint32_t line{0};
    std::uint32_t start_col{0};
    std::uint32_t end_col{0};
    DiagnosticSeverity severity{DiagnosticSeverity::error};
    std::string message;
    std::string quick_fix_title;
    bool operator==(const CodeDiagnosticMarker&) const = default;
};

struct MinimapBand {
    double y{0.0};
    double height{1.0};
    double density{0.0};
    std::optional<DiagnosticSeverity> highest_severity;
};

struct MinimapFrame {
    std::vector<MinimapBand> bands;
    double viewport_y{0.0};
    double viewport_height{0.0};
};

// 대용량 문서용 CodeEditor 미니맵 다운샘플러다.
class CodeEditorMinimapModel {
public:
    [[nodiscard]] Result<MinimapFrame> build(
        std::uint32_t total_lines,
        std::uint32_t first_visible_line,
        std::uint32_t visible_line_count,
        std::span<const std::uint8_t> line_densities,
        std::span<const CodeDiagnosticMarker> diagnostics,
        double minimap_height,
        std::uint32_t max_bands = 256) const;

    [[nodiscard]] Result<std::uint32_t> lineFromY(
        std::uint32_t total_lines, double y, double minimap_height) const;
};

struct CompletionCandidate {
    std::string label;
    std::string insert_text;
    std::string detail;
    std::uint8_t kind{0};
    bool operator==(const CompletionCandidate&) const = default;
};

// CodeEditor LSP 자동완성 팝업 모델이다.
class CompletionPopupModel {
public:
    void open(std::vector<CompletionCandidate> candidates);
    void close() noexcept;
    [[nodiscard]] bool isOpen() const noexcept { return open_; }

    void setFilterPrefix(std::string_view prefix);
    void selectNext() noexcept;
    void selectPrev() noexcept;
    [[nodiscard]] std::size_t selectedIndex() const noexcept { return selected_; }
    [[nodiscard]] const std::vector<CompletionCandidate>& filtered() const noexcept { return filtered_; }
    [[nodiscard]] std::optional<CompletionCandidate> acceptSelected();

private:
    void rebuildFilter();

    bool open_{false};
    std::string prefix_;
    std::vector<CompletionCandidate> all_;
    std::vector<CompletionCandidate> filtered_;
    std::size_t selected_{0};
};

// ---------------------------------------------------------------------------
// 2. RichTextEditorModel
// ---------------------------------------------------------------------------

struct RichTextStyleSpan {
    std::size_t start{0};
    std::size_t end{0};
    bool bold{false};
    bool italic{false};
    bool underline{false};
    std::optional<RenderColor> color;
    double font_size{14.0};
    bool operator==(const RichTextStyleSpan&) const = default;
};

// 서식 스팬과 Undo/Redo를 지원하는 리치 텍스트 편집기 모델이다.
class RichTextEditorModel {
public:
    void setPlainText(std::string text);
    [[nodiscard]] const std::string& text() const noexcept { return text_; }
    [[nodiscard]] const std::vector<RichTextStyleSpan>& spans() const noexcept { return spans_; }

    [[nodiscard]] Result<void> insertText(std::size_t pos, std::string_view utf8);
    [[nodiscard]] Result<void> eraseText(std::size_t pos, std::size_t len);
    [[nodiscard]] Result<void> applyStyle(std::size_t start, std::size_t end, const RichTextStyleSpan& style);
    [[nodiscard]] bool undo();
    [[nodiscard]] bool redo();

private:
    struct Snapshot {
        std::string text;
        std::vector<RichTextStyleSpan> spans;
    };
    void pushUndo();

    std::string text_;
    std::vector<RichTextStyleSpan> spans_;
    std::vector<Snapshot> undo_stack_;
    std::vector<Snapshot> redo_stack_;
};

// ---------------------------------------------------------------------------
// 3. ImageViewerModel
// ---------------------------------------------------------------------------

// 고정점 줌·팬·90도 회전·좌표 변환을 지원하는 이미지 뷰어 모델이다.
class ImageViewerModel {
public:
    [[nodiscard]] Result<void> setImageSize(std::uint32_t width, std::uint32_t height);
    [[nodiscard]] Result<void> setViewportSize(double width, double height);
    [[nodiscard]] Result<void> zoomAt(double pivot_x, double pivot_y, double factor);
    void pan(double dx, double dy) noexcept;
    void fitToViewport() noexcept;
    void actualSize() noexcept;
    void rotate90(bool clockwise = true) noexcept;

    [[nodiscard]] std::uint32_t imageWidth() const noexcept { return img_w_; }
    [[nodiscard]] std::uint32_t imageHeight() const noexcept { return img_h_; }
    [[nodiscard]] double zoom() const noexcept { return zoom_; }
    [[nodiscard]] double panX() const noexcept { return pan_x_; }
    [[nodiscard]] double panY() const noexcept { return pan_y_; }
    [[nodiscard]] std::uint16_t rotationDegrees() const noexcept { return rotation_deg_; }
    [[nodiscard]] std::optional<std::pair<double, double>> viewportToImagePixel(double vx, double vy) const noexcept;

private:
    std::uint32_t img_w_{0};
    std::uint32_t img_h_{0};
    double vp_w_{0.0};
    double vp_h_{0.0};
    double zoom_{1.0};
    double pan_x_{0.0};
    double pan_y_{0.0};
    std::uint16_t rotation_deg_{0};
};

// ---------------------------------------------------------------------------
// 4. TableEditorModel
// ---------------------------------------------------------------------------

struct TableCellCoord {
    std::uint32_t row{0};
    std::uint32_t col{0};
    bool operator==(const TableCellCoord&) const = default;
};

// 희소 저장 및 가상화 행 범위를 지원하는 대용량 테이블 편집기 모델이다.
class TableEditorModel {
public:
    [[nodiscard]] Result<void> resize(std::uint32_t rows, std::uint32_t cols);
    [[nodiscard]] std::uint32_t rowCount() const noexcept { return rows_; }
    [[nodiscard]] std::uint32_t colCount() const noexcept { return cols_; }

    [[nodiscard]] Result<void> setCell(TableCellCoord coord, std::string value);
    [[nodiscard]] std::string cell(TableCellCoord coord) const;
    [[nodiscard]] std::size_t populatedCellCount() const noexcept { return cells_.size(); }

    [[nodiscard]] bool undo();
    [[nodiscard]] bool redo();
    [[nodiscard]] std::pair<std::uint32_t, std::uint32_t> visibleRowRange(
        double scroll_y, double viewport_height, double row_height) const noexcept;
    [[nodiscard]] std::string exportCsv(std::uint32_t max_rows = 1000) const;

private:
    struct EditOp {
        std::uint64_t key{0};
        std::string before;
        std::string after;
    };
    static std::uint64_t makeKey(TableCellCoord c) noexcept {
        return (static_cast<std::uint64_t>(c.row) << 32) | static_cast<std::uint64_t>(c.col);
    }

    std::uint32_t rows_{0};
    std::uint32_t cols_{0};
    std::unordered_map<std::uint64_t, std::string> cells_;
    std::vector<EditOp> undo_stack_;
    std::vector<EditOp> redo_stack_;
};

// ---------------------------------------------------------------------------
// 5. PlotViewModel
// ---------------------------------------------------------------------------

struct PlotPoint {
    double x{0.0};
    double y{0.0};
    bool operator==(const PlotPoint&) const = default;
};

struct PlotSeries {
    std::string name;
    RenderColor color{64, 156, 255, 255};
    std::vector<PlotPoint> points;
};

// 대용량 2D 시계열·과학 데이터를 위한 Min-Max 다운샘플링 플롯 뷰 모델이다.
class PlotViewModel {
public:
    void addSeries(PlotSeries series);
    void clearSeries() noexcept { series_.clear(); }
    [[nodiscard]] std::size_t seriesCount() const noexcept { return series_.size(); }
    [[nodiscard]] const std::vector<PlotSeries>& series() const noexcept { return series_; }

    [[nodiscard]] Result<void> setXRange(double x_min, double x_max);
    [[nodiscard]] Result<void> zoomX(double pivot_x, double factor);
    [[nodiscard]] std::pair<double, double> xRange() const noexcept { return {x_min_, x_max_}; }

    [[nodiscard]] Result<std::vector<PlotPoint>> downsampleForViewport(
        std::size_t series_index, std::uint32_t pixel_width) const;

private:
    std::vector<PlotSeries> series_;
    double x_min_{0.0};
    double x_max_{100.0};
};

// ---------------------------------------------------------------------------
// 6. GraphViewModel
// ---------------------------------------------------------------------------

struct GraphNode {
    std::uint32_t id{0};
    std::string label;
    double x{0.0};
    double y{0.0};
};

struct GraphEdge {
    std::uint32_t from{0};
    std::uint32_t to{0};
    double weight{1.0};
};

// 방향 그래프 레이아웃, 도달성 탐색, 뷰포트 컬링을 지원하는 그래프 뷰 모델이다.
class GraphViewModel {
public:
    [[nodiscard]] Result<void> addNode(GraphNode node);
    [[nodiscard]] Result<void> addEdge(GraphEdge edge);
    [[nodiscard]] std::size_t nodeCount() const noexcept { return nodes_.size(); }
    [[nodiscard]] std::size_t edgeCount() const noexcept { return edges_.size(); }
    [[nodiscard]] const std::vector<GraphNode>& nodes() const noexcept { return nodes_; }
    [[nodiscard]] const std::vector<GraphEdge>& edges() const noexcept { return edges_; }
    [[nodiscard]] Result<void> moveNode(std::uint32_t id, double x, double y);

    void stepForceLayout(std::uint32_t iterations = 1, double step_scale = 0.05);
    [[nodiscard]] std::vector<std::uint32_t> reachableFrom(std::uint32_t start_id) const;
    [[nodiscard]] std::vector<std::uint32_t> visibleNodes(LayoutRect viewport) const;

private:
    std::vector<GraphNode> nodes_;
    std::vector<GraphEdge> edges_;
    std::unordered_map<std::uint32_t, std::size_t> id_to_index_;
};

} // namespace graphics_ui::core
