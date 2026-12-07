#pragma once

#include <graphics-ui/core/specialized_controls.hpp>
#include <graphics-ui/core/ui_control_runtime.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace graphics_ui::core {

// 1) CodeEditorControl: 미니맵·진단 마커·자동완성 팝업·텍스트 입력 통합 컨트롤.
class CodeEditorControl {
public:
    [[nodiscard]] Result<ComponentHandle> mount(
        UiControlHost& host,
        std::string id,
        std::string parent_id,
        LayoutStyle layout_style);

    void setLines(std::vector<std::string> lines);
    void setDiagnostics(std::vector<CodeDiagnosticMarker> diagnostics);
    void openCompletion(std::vector<CompletionCandidate> candidates);
    void closeCompletion() noexcept;

    [[nodiscard]] std::uint32_t firstVisibleLine() const noexcept { return first_visible_line_; }
    [[nodiscard]] std::uint32_t cursorLine() const noexcept { return cursor_line_; }
    [[nodiscard]] const std::vector<std::string>& lines() const noexcept { return lines_; }
    [[nodiscard]] const CompletionPopupModel& completion() const noexcept { return completion_; }
    [[nodiscard]] const CodeEditorMinimapModel& minimap() const noexcept { return minimap_; }

private:
    void rebuildDensities();
    void render(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const;

    UiControlHost* host_{nullptr};
    std::string id_;
    std::vector<std::string> lines_;
    std::vector<std::uint8_t> densities_;
    std::vector<CodeDiagnosticMarker> diagnostics_;
    CodeEditorMinimapModel minimap_;
    CompletionPopupModel completion_;
    std::string completion_prefix_;
    std::uint32_t first_visible_line_{0};
    std::uint32_t visible_lines_{20};
    std::uint32_t cursor_line_{0};
    double minimap_width_{72.0};
};

// 2) RichTextEditorControl: 서식 스팬(Bold/Italic/Underline/Color/Size)·Undo/Redo·입력 통합 컨트롤.
class RichTextEditorControl {
public:
    [[nodiscard]] Result<ComponentHandle> mount(
        UiControlHost& host,
        std::string id,
        std::string parent_id,
        LayoutStyle layout_style);

    void setSelection(std::size_t start, std::size_t end) noexcept;
    [[nodiscard]] Result<void> applyStyleToSelection(const RichTextStyleSpan& style);
    [[nodiscard]] bool undo();
    [[nodiscard]] bool redo();

    [[nodiscard]] RichTextEditorModel& model() noexcept { return model_; }
    [[nodiscard]] const RichTextEditorModel& model() const noexcept { return model_; }

private:
    void render(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const;

    UiControlHost* host_{nullptr};
    std::string id_;
    RichTextEditorModel model_;
    std::size_t sel_start_{0};
    std::size_t sel_end_{0};
};

// 3) ImageViewerControl: GPU 텍스처/이미지·줌·팬·90도 회전·픽셀 프로브·ROI 통합 컨트롤.
class ImageViewerControl {
public:
    [[nodiscard]] Result<ComponentHandle> mount(
        UiControlHost& host,
        std::string id,
        std::string parent_id,
        LayoutStyle layout_style);

    [[nodiscard]] Result<void> setImage(std::uint32_t width, std::uint32_t height, ImageHandle handle = {});
    void setRoi(std::optional<LayoutRect> roi) noexcept { roi_ = roi; }
    [[nodiscard]] Result<void> zoomAt(double pivot_x, double pivot_y, double factor);
    void pan(double dx, double dy) noexcept;
    void rotate90(bool clockwise = true) noexcept;
    void fitToViewport() noexcept;

    [[nodiscard]] std::optional<std::pair<double, double>> lastProbedPixel() const noexcept { return last_pixel_; }
    [[nodiscard]] ImageViewerModel& model() noexcept { return model_; }
    [[nodiscard]] const ImageViewerModel& model() const noexcept { return model_; }

private:
    void syncViewportFromHost();
    void render(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const;

    UiControlHost* host_{nullptr};
    std::string id_;
    ImageViewerModel model_;
    ImageHandle image_handle_{};
    std::optional<LayoutRect> roi_;
    std::optional<std::pair<double, double>> last_pixel_;
};

// 4) TableEditorControl: 100k행 가상화·셀 선택·방향키 이동·인라인 편집·Undo/Redo·CSV 통합 컨트롤.
class TableEditorControl {
public:
    [[nodiscard]] Result<ComponentHandle> mount(
        UiControlHost& host,
        std::string id,
        std::string parent_id,
        LayoutStyle layout_style);

    [[nodiscard]] Result<void> resize(std::uint32_t rows, std::uint32_t cols);
    void setScrollY(double scroll_y) noexcept { scroll_y_ = scroll_y < 0.0 ? 0.0 : scroll_y; }
    void selectCell(TableCellCoord coord) noexcept;
    [[nodiscard]] TableCellCoord selectedCell() const noexcept { return selected_; }
    [[nodiscard]] bool undo();
    [[nodiscard]] bool redo();
    [[nodiscard]] std::string exportCsv(std::uint32_t max_rows = 1000) const;

    [[nodiscard]] TableEditorModel& model() noexcept { return model_; }
    [[nodiscard]] const TableEditorModel& model() const noexcept { return model_; }

private:
    void render(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const;

    UiControlHost* host_{nullptr};
    std::string id_;
    TableEditorModel model_;
    TableCellCoord selected_{0, 0};
    double scroll_y_{0.0};
    double row_height_{24.0};
    double col_width_{110.0};
};

// 5) PlotViewControl: 대용량 Min-Max 다운샘플링·축/그리드·범례·크로스헤어·줌 통합 컨트롤.
class PlotViewControl {
public:
    [[nodiscard]] Result<ComponentHandle> mount(
        UiControlHost& host,
        std::string id,
        std::string parent_id,
        LayoutStyle layout_style);

    void setTitle(std::string title) { title_ = std::move(title); }
    [[nodiscard]] Result<void> zoomX(double pivot_x, double factor);
    [[nodiscard]] std::optional<LayoutPoint> crosshairPosition() const noexcept { return crosshair_; }
    [[nodiscard]] PlotViewModel& model() noexcept { return model_; }
    [[nodiscard]] const PlotViewModel& model() const noexcept { return model_; }

private:
    void render(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const;

    UiControlHost* host_{nullptr};
    std::string id_;
    std::string title_{"Plot"};
    PlotViewModel model_;
    std::optional<LayoutPoint> crosshair_;
};

// 6) GraphViewControl: 노드/엣지 렌더링·노드 선택·드래그·Force 배치·뷰포트 컬링 통합 컨트롤.
class GraphViewControl {
public:
    [[nodiscard]] Result<ComponentHandle> mount(
        UiControlHost& host,
        std::string id,
        std::string parent_id,
        LayoutStyle layout_style);

    void stepForceLayout(std::uint32_t iterations = 1, double step_scale = 0.05);
    [[nodiscard]] std::optional<std::uint32_t> selectedNodeId() const noexcept { return selected_node_; }
    [[nodiscard]] GraphViewModel& model() noexcept { return model_; }
    [[nodiscard]] const GraphViewModel& model() const noexcept { return model_; }

private:
    void render(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const;

    UiControlHost* host_{nullptr};
    std::string id_;
    GraphViewModel model_;
    std::optional<std::uint32_t> selected_node_;
    bool dragging_{false};
};

} // namespace graphics_ui::core
