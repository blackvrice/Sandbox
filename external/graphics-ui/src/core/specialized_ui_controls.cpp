#include <graphics-ui/core/specialized_ui_controls.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

namespace graphics_ui::core {
namespace {

constexpr KeyCode kEnterKey = 13;
constexpr KeyCode kEscapeKey = 27;
constexpr KeyCode kLeftKey = 37;
constexpr KeyCode kUpKey = 38;
constexpr KeyCode kRightKey = 39;
constexpr KeyCode kDownKey = 40;

void pushRectSafe(std::vector<DrawCommand>& out, LayoutRect r, RenderColor color) {
    if (!std::isfinite(r.x) || !std::isfinite(r.y) || !std::isfinite(r.width) || !std::isfinite(r.height)) return;
    if (r.width <= 0.0 || r.height <= 0.0) return;
    out.push_back(FillRect{r, color});
}

void pushTextSafe(
    std::vector<DrawCommand>& out,
    LayoutRect r,
    FontId font,
    double em_size,
    std::string text,
    RenderColor color) {
    if (text.empty() || r.width <= 0.0 || r.height <= 0.0 || em_size <= 0.0) return;
    out.push_back(DrawText{r, font, em_size, std::move(text), color});
}

void drawBorder(std::vector<DrawCommand>& out, LayoutRect b, RenderColor color, double thickness = 1.0) {
    pushRectSafe(out, LayoutRect{b.x, b.y, b.width, thickness}, color);
    pushRectSafe(out, LayoutRect{b.x, b.y + std::max(0.0, b.height - thickness), b.width, thickness}, color);
    pushRectSafe(out, LayoutRect{b.x, b.y, thickness, b.height}, color);
    pushRectSafe(out, LayoutRect{b.x + std::max(0.0, b.width - thickness), b.y, thickness, b.height}, color);
}

} // namespace

// ---------------------------------------------------------------------------
// 1. CodeEditorControl
// ---------------------------------------------------------------------------

Result<ComponentHandle> CodeEditorControl::mount(
    UiControlHost& host,
    std::string id,
    std::string parent_id,
    LayoutStyle layout_style) {
    host_ = &host;
    id_ = std::move(id);
    if (lines_.empty()) {
        lines_.push_back("");
        rebuildDensities();
    }

    UiElementSpec spec{};
    spec.id = id_;
    spec.parent_id = std::move(parent_id);
    spec.control_kind = UiControlKind::code_editor;
    spec.layout_style = layout_style;
    spec.focusable = true;
    auto handle = host.createElement(std::move(spec));
    if (!handle) return std::unexpected(handle.error());

    host.setCustomDrawCallback(id_, [this](const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) {
        render(ctx, out);
    });

    host.onEvent(id_, UiEventKind::pointer_down, [this](const UiEvent& ev) {
        if (!host_) return;
        const auto bounds = host_->elementBounds(id_);
        if (!bounds || bounds->width <= 0.0 || bounds->height <= 0.0) return;
        const double lx = ev.pointer_x - bounds->x;
        const double ly = ev.pointer_y - bounds->y;
        if (lx >= std::max(0.0, bounds->width - minimap_width_) && !lines_.empty()) {
            // 미니맵 클릭 -> 대용량 문서 스크롤 점프.
            auto target = minimap_.lineFromY(
                static_cast<std::uint32_t>(lines_.size()),
                std::clamp(ly, 0.0, bounds->height),
                bounds->height);
            if (target) {
                first_visible_line_ = *target;
                cursor_line_ = *target;
            }
        } else {
            const double line_h = 18.0;
            const auto clicked_offset = static_cast<std::uint32_t>(std::max(0.0, ly) / line_h);
            const std::uint32_t target_line = first_visible_line_ + clicked_offset;
            if (!lines_.empty()) {
                cursor_line_ = std::min<std::uint32_t>(target_line, static_cast<std::uint32_t>(lines_.size() - 1u));
            }
        }
    });

    host.onEvent(id_, UiEventKind::text_input, [this](const UiEvent& ev) {
        if (!ev.value || !std::holds_alternative<std::string>(*ev.value)) return;
        const auto& txt = std::get<std::string>(*ev.value);
        if (lines_.empty()) lines_.push_back("");
        if (cursor_line_ >= lines_.size()) cursor_line_ = static_cast<std::uint32_t>(lines_.size() - 1u);
        lines_[cursor_line_].append(txt);
        rebuildDensities();
        if (completion_.isOpen()) {
            completion_prefix_.append(txt);
            completion_.setFilterPrefix(completion_prefix_);
        }
    });

    host.onEvent(id_, UiEventKind::key_down, [this](const UiEvent& ev) {
        if (completion_.isOpen()) {
            if (ev.key == kDownKey) {
                completion_.selectNext();
                return;
            }
            if (ev.key == kUpKey) {
                completion_.selectPrev();
                return;
            }
            if (ev.key == kEscapeKey) {
                completion_.close();
                completion_prefix_.clear();
                return;
            }
            if (ev.key == kEnterKey) {
                if (auto accepted = completion_.acceptSelected()) {
                    if (lines_.empty()) lines_.push_back("");
                    if (cursor_line_ >= lines_.size()) cursor_line_ = static_cast<std::uint32_t>(lines_.size() - 1u);
                    lines_[cursor_line_].append(accepted->insert_text);
                    rebuildDensities();
                }
                completion_prefix_.clear();
                return;
            }
        }
        if (ev.key == kDownKey && !lines_.empty() && cursor_line_ + 1u < lines_.size()) {
            ++cursor_line_;
            if (cursor_line_ >= first_visible_line_ + visible_lines_) {
                first_visible_line_ = cursor_line_ - visible_lines_ + 1u;
            }
        } else if (ev.key == kUpKey && cursor_line_ > 0u) {
            --cursor_line_;
            if (cursor_line_ < first_visible_line_) {
                first_visible_line_ = cursor_line_;
            }
        }
    });

    return *handle;
}

void CodeEditorControl::setLines(std::vector<std::string> lines) {
    lines_ = std::move(lines);
    if (lines_.empty()) lines_.push_back("");
    if (cursor_line_ >= lines_.size()) cursor_line_ = static_cast<std::uint32_t>(lines_.size() - 1u);
    if (first_visible_line_ >= lines_.size()) first_visible_line_ = 0;
    rebuildDensities();
}

void CodeEditorControl::setDiagnostics(std::vector<CodeDiagnosticMarker> diagnostics) {
    diagnostics_ = std::move(diagnostics);
}

void CodeEditorControl::openCompletion(std::vector<CompletionCandidate> candidates) {
    completion_prefix_.clear();
    completion_.open(std::move(candidates));
}

void CodeEditorControl::closeCompletion() noexcept {
    completion_prefix_.clear();
    completion_.close();
}

void CodeEditorControl::rebuildDensities() {
    densities_.resize(lines_.size());
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        const std::size_t capped = std::min<std::size_t>(lines_[i].size(), 100u);
        densities_[i] = static_cast<std::uint8_t>((capped * 255u) / 100u);
    }
}

void CodeEditorControl::render(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const {
    const ThemeProfile& theme = *ctx.theme;
    const LayoutRect b = ctx.local_bounds;
    pushRectSafe(out, b, theme.colors.surface);

    const double gutter_w = 42.0;
    const double mm_w = std::min(minimap_width_, b.width * 0.25);
    const double code_w = std::max(1.0, b.width - gutter_w - mm_w);
    pushRectSafe(out, LayoutRect{0.0, 0.0, gutter_w, b.height}, theme.colors.surface_elevated);
    pushRectSafe(out, LayoutRect{b.width - mm_w, 0.0, mm_w, b.height}, theme.colors.background);

    const double line_h = 18.0;
    const std::uint32_t max_vis = std::max<std::uint32_t>(1u, static_cast<std::uint32_t>(b.height / line_h));
    for (std::uint32_t i = 0; i < max_vis; ++i) {
        const std::uint32_t ln = first_visible_line_ + i;
        if (ln >= lines_.size()) break;
        const double y = static_cast<double>(i) * line_h;
        if (ln == cursor_line_) {
            pushRectSafe(out, LayoutRect{gutter_w, y, code_w, line_h}, theme.colors.surface_variant);
        }
        pushTextSafe(out, LayoutRect{4.0, y + 1.0, gutter_w - 8.0, line_h - 2.0}, ctx.font, 11.0,
                     std::to_string(ln + 1u), theme.colors.text_secondary);
        pushTextSafe(out, LayoutRect{gutter_w + 6.0, y + 1.0, std::max(1.0, code_w - 12.0), line_h - 2.0},
                     ctx.font, 12.0, lines_[ln], theme.colors.text_primary);
    }

    // 진단 마커 언더라인 렌더링.
    for (const auto& d : diagnostics_) {
        if (d.line < first_visible_line_ || d.line >= first_visible_line_ + max_vis) continue;
        const double y = static_cast<double>(d.line - first_visible_line_) * line_h + line_h - 3.0;
        const RenderColor dc = (d.severity == DiagnosticSeverity::error)
            ? theme.colors.error
            : (d.severity == DiagnosticSeverity::warning ? theme.colors.warning : theme.colors.accent);
        const double dx = gutter_w + 6.0 + static_cast<double>(d.start_col) * 7.0;
        const double dw = std::max(14.0, static_cast<double>(d.end_col > d.start_col ? (d.end_col - d.start_col) : 2u) * 7.0);
        pushRectSafe(out, LayoutRect{std::min(dx, gutter_w + code_w - 8.0), y, std::min(dw, code_w), 2.5}, dc);
    }

    // 미니맵 밴드 + 뷰포트 인디케이터 렌더링.
    if (!lines_.empty() && mm_w >= 8.0) {
        auto mm_frame = minimap_.build(
            static_cast<std::uint32_t>(lines_.size()),
            first_visible_line_,
            max_vis,
            densities_,
            diagnostics_,
            b.height,
            96u);
        if (mm_frame) {
            const double mm_x = b.width - mm_w;
            pushRectSafe(out, LayoutRect{mm_x, mm_frame->viewport_y, mm_w, mm_frame->viewport_height},
                         RenderColor{theme.colors.accent.red, theme.colors.accent.green, theme.colors.accent.blue, 64});
            for (const auto& band : mm_frame->bands) {
                const double bw = std::max(2.0, band.density * (mm_w - 8.0));
                RenderColor bc = theme.colors.text_secondary;
                if (band.highest_severity) {
                    bc = (*band.highest_severity == DiagnosticSeverity::error) ? theme.colors.error : theme.colors.warning;
                }
                pushRectSafe(out, LayoutRect{mm_x + 4.0, band.y, bw, std::max(1.0, band.height * 0.7)}, bc);
            }
        }
    }

    // 자동완성 팝업 오버레이 렌더링.
    if (completion_.isOpen() && !completion_.filtered().empty()) {
        const auto& items = completion_.filtered();
        const std::size_t show_n = std::min<std::size_t>(items.size(), 5u);
        const double item_h = 20.0;
        const double pop_w = std::min(220.0, std::max(80.0, code_w - 12.0));
        const double pop_h = static_cast<double>(show_n) * item_h + 6.0;
        const double pop_x = gutter_w + 12.0;
        const double pop_y = std::min(std::max(0.0, b.height - pop_h - 4.0),
                                      static_cast<double>(cursor_line_ >= first_visible_line_ ? (cursor_line_ - first_visible_line_ + 1u) : 1u) * line_h);
        pushRectSafe(out, LayoutRect{pop_x, pop_y, pop_w, pop_h}, theme.colors.surface_elevated);
        drawBorder(out, LayoutRect{pop_x, pop_y, pop_w, pop_h}, theme.colors.accent, 1.5);
        for (std::size_t i = 0; i < show_n; ++i) {
            const double iy = pop_y + 3.0 + static_cast<double>(i) * item_h;
            if (i == completion_.selectedIndex()) {
                pushRectSafe(out, LayoutRect{pop_x + 2.0, iy, pop_w - 4.0, item_h}, theme.colors.accent);
            }
            pushTextSafe(out, LayoutRect{pop_x + 8.0, iy + 2.0, pop_w - 16.0, item_h - 4.0},
                         ctx.font, 11.5, items[i].label,
                         i == completion_.selectedIndex() ? theme.colors.on_primary : theme.colors.text_primary);
        }
    }

    drawBorder(out, b, ctx.state == ThemeControlState::focused ? theme.colors.focus_ring : theme.colors.border);
}

// ---------------------------------------------------------------------------
// 2. RichTextEditorControl
// ---------------------------------------------------------------------------

Result<ComponentHandle> RichTextEditorControl::mount(
    UiControlHost& host,
    std::string id,
    std::string parent_id,
    LayoutStyle layout_style) {
    host_ = &host;
    id_ = std::move(id);

    UiElementSpec spec{};
    spec.id = id_;
    spec.parent_id = std::move(parent_id);
    spec.control_kind = UiControlKind::rich_text_editor;
    spec.layout_style = layout_style;
    spec.focusable = true;
    auto handle = host.createElement(std::move(spec));
    if (!handle) return std::unexpected(handle.error());

    host.setCustomDrawCallback(id_, [this](const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) {
        render(ctx, out);
    });

    host.onEvent(id_, UiEventKind::text_input, [this](const UiEvent& ev) {
        if (!ev.value || !std::holds_alternative<std::string>(*ev.value)) return;
        const auto& txt = std::get<std::string>(*ev.value);
        const std::size_t pos = std::min(sel_end_, model_.text().size());
        if (model_.insertText(pos, txt)) {
            sel_start_ = pos + txt.size();
            sel_end_ = sel_start_;
        }
    });

    return *handle;
}

void RichTextEditorControl::setSelection(std::size_t start, std::size_t end) noexcept {
    const std::size_t n = model_.text().size();
    sel_start_ = std::min(start, n);
    sel_end_ = std::min(std::max(start, end), n);
}

Result<void> RichTextEditorControl::applyStyleToSelection(const RichTextStyleSpan& style) {
    return model_.applyStyle(sel_start_, sel_end_, style);
}

bool RichTextEditorControl::undo() { return model_.undo(); }
bool RichTextEditorControl::redo() { return model_.redo(); }

void RichTextEditorControl::render(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const {
    const ThemeProfile& theme = *ctx.theme;
    const LayoutRect b = ctx.local_bounds;
    pushRectSafe(out, b, theme.colors.surface);
    // 상단 서식 툴바 배지.
    pushRectSafe(out, LayoutRect{0.0, 0.0, b.width, 24.0}, theme.colors.surface_elevated);
    pushTextSafe(out, LayoutRect{8.0, 4.0, std::max(1.0, b.width - 16.0), 16.0},
                 ctx.font, 11.0, "RichText [B] [I] [U] spans=" + std::to_string(model_.spans().size()),
                 theme.colors.text_secondary);

    const std::string& full = model_.text();
    double y = 30.0;
    if (model_.spans().empty()) {
        pushTextSafe(out, LayoutRect{10.0, y, std::max(1.0, b.width - 20.0), std::max(1.0, b.height - y - 6.0)},
                     ctx.font, 14.0, full, theme.colors.text_primary);
    } else {
        double x = 10.0;
        for (const auto& sp : model_.spans()) {
            if (sp.start >= full.size()) continue;
            const std::size_t end = std::min(sp.end, full.size());
            const std::string seg = full.substr(sp.start, end - sp.start);
            const double seg_w = std::min(std::max(24.0, static_cast<double>(seg.size()) * (sp.font_size * 0.62)),
                                          std::max(1.0, b.width - x - 10.0));
            const RenderColor col = sp.color.value_or(sp.bold ? theme.colors.accent : theme.colors.text_primary);
            if (sp.bold) {
                pushRectSafe(out, LayoutRect{x - 2.0, y - 1.0, seg_w + 4.0, sp.font_size + 5.0}, theme.colors.surface_variant);
            }
            pushTextSafe(out, LayoutRect{x, y, seg_w, sp.font_size + 4.0}, ctx.font, sp.font_size, seg, col);
            if (sp.underline) {
                pushRectSafe(out, LayoutRect{x, y + sp.font_size + 2.0, seg_w, 2.0}, col);
            }
            x += seg_w + 6.0;
            if (x > b.width - 40.0) {
                x = 10.0;
                y += sp.font_size + 10.0;
            }
        }
    }
    drawBorder(out, b, ctx.state == ThemeControlState::focused ? theme.colors.focus_ring : theme.colors.border);
}

// ---------------------------------------------------------------------------
// 3. ImageViewerControl
// ---------------------------------------------------------------------------

Result<ComponentHandle> ImageViewerControl::mount(
    UiControlHost& host,
    std::string id,
    std::string parent_id,
    LayoutStyle layout_style) {
    host_ = &host;
    id_ = std::move(id);

    UiElementSpec spec{};
    spec.id = id_;
    spec.parent_id = std::move(parent_id);
    spec.control_kind = UiControlKind::image_viewer;
    spec.layout_style = layout_style;
    spec.focusable = true;
    auto handle = host.createElement(std::move(spec));
    if (!handle) return std::unexpected(handle.error());

    host.setCustomDrawCallback(id_, [this](const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) {
        render(ctx, out);
    });

    host.onEvent(id_, UiEventKind::pointer_down, [this](const UiEvent& ev) {
        syncViewportFromHost();
        const auto bounds = host_->elementBounds(id_);
        if (!bounds) return;
        const double lx = ev.pointer_x - bounds->x;
        const double ly = ev.pointer_y - bounds->y;
        last_pixel_ = model_.viewportToImagePixel(lx, ly);
    });

    return *handle;
}

void ImageViewerControl::syncViewportFromHost() {
    if (!host_) return;
    if (const auto bounds = host_->elementBounds(id_); bounds && bounds->width > 0.0 && bounds->height > 0.0) {
        (void)model_.setViewportSize(bounds->width, bounds->height);
    }
}

Result<void> ImageViewerControl::setImage(std::uint32_t width, std::uint32_t height, ImageHandle handle) {
    auto r = model_.setImageSize(width, height);
    if (!r) return r;
    image_handle_ = handle;
    syncViewportFromHost();
    return {};
}

Result<void> ImageViewerControl::zoomAt(double pivot_x, double pivot_y, double factor) {
    syncViewportFromHost();
    return model_.zoomAt(pivot_x, pivot_y, factor);
}

void ImageViewerControl::pan(double dx, double dy) noexcept {
    syncViewportFromHost();
    model_.pan(dx, dy);
}

void ImageViewerControl::rotate90(bool clockwise) noexcept {
    syncViewportFromHost();
    model_.rotate90(clockwise);
}

void ImageViewerControl::fitToViewport() noexcept {
    syncViewportFromHost();
    model_.fitToViewport();
}

void ImageViewerControl::render(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const {
    const ThemeProfile& theme = *ctx.theme;
    const LayoutRect b = ctx.local_bounds;
    pushRectSafe(out, b, theme.colors.background);

    const double status_h = 22.0;
    const double canvas_h = std::max(1.0, b.height - status_h);
    const bool swapped = (model_.rotationDegrees() % 180u) != 0u;
    const double iw = static_cast<double>(swapped ? model_.imageHeight() : model_.imageWidth()) * model_.zoom();
    const double ih = static_cast<double>(swapped ? model_.imageWidth() : model_.imageHeight()) * model_.zoom();
    if (iw > 0.0 && ih > 0.0) {
        const double ix = std::clamp(model_.panX(), 0.0, std::max(0.0, b.width - 4.0));
        const double iy = std::clamp(model_.panY(), 0.0, std::max(0.0, canvas_h - 4.0));
        const double draw_w = std::min(iw, std::max(1.0, b.width - ix));
        const double draw_h = std::min(ih, std::max(1.0, canvas_h - iy));
        const LayoutRect img_rect{ix, iy, draw_w, draw_h};
        if (static_cast<bool>(image_handle_)) {
            out.push_back(DrawImage{img_rect, image_handle_, LayoutRect{0.0, 0.0, 1.0, 1.0}, RenderColor{255, 255, 255, 255}});
        } else {
            pushRectSafe(out, img_rect, theme.colors.surface_elevated);
            pushRectSafe(out, LayoutRect{ix + draw_w * 0.15, iy + draw_h * 0.15, draw_w * 0.7, draw_h * 0.7}, theme.colors.accent);
        }
        drawBorder(out, img_rect, theme.colors.border);
    }

    if (roi_) {
        drawBorder(out, *roi_, theme.colors.warning, 2.0);
    }

    pushRectSafe(out, LayoutRect{0.0, canvas_h, b.width, status_h}, theme.colors.surface_elevated);
    std::string status = "Zoom " + std::to_string(static_cast<int>(std::llround(model_.zoom() * 100.0))) +
                         "% Rot " + std::to_string(model_.rotationDegrees()) + "deg";
    if (last_pixel_) {
        status += " Px(" + std::to_string(static_cast<int>(std::llround(last_pixel_->first))) + "," +
                  std::to_string(static_cast<int>(std::llround(last_pixel_->second))) + ")";
    }
    pushTextSafe(out, LayoutRect{8.0, canvas_h + 3.0, std::max(1.0, b.width - 16.0), 16.0},
                 ctx.font, 11.0, std::move(status), theme.colors.text_primary);
    drawBorder(out, b, ctx.state == ThemeControlState::focused ? theme.colors.focus_ring : theme.colors.border);
}

// ---------------------------------------------------------------------------
// 4. TableEditorControl
// ---------------------------------------------------------------------------

Result<ComponentHandle> TableEditorControl::mount(
    UiControlHost& host,
    std::string id,
    std::string parent_id,
    LayoutStyle layout_style) {
    host_ = &host;
    id_ = std::move(id);

    UiElementSpec spec{};
    spec.id = id_;
    spec.parent_id = std::move(parent_id);
    spec.control_kind = UiControlKind::table_editor;
    spec.layout_style = layout_style;
    spec.focusable = true;
    auto handle = host.createElement(std::move(spec));
    if (!handle) return std::unexpected(handle.error());

    host.setCustomDrawCallback(id_, [this](const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) {
        render(ctx, out);
    });

    host.onEvent(id_, UiEventKind::pointer_down, [this](const UiEvent& ev) {
        if (!host_ || model_.rowCount() == 0 || model_.colCount() == 0) return;
        const auto bounds = host_->elementBounds(id_);
        if (!bounds) return;
        const double lx = ev.pointer_x - bounds->x;
        const double ly = ev.pointer_y - bounds->y - row_height_; // 헤더 제외.
        if (ly < 0.0) return;
        const auto row = static_cast<std::uint32_t>((scroll_y_ + ly) / row_height_);
        const auto col = static_cast<std::uint32_t>(std::max(0.0, lx) / col_width_);
        selectCell(TableCellCoord{
            std::min(row, model_.rowCount() - 1u),
            std::min(col, model_.colCount() - 1u),
        });
    });

    host.onEvent(id_, UiEventKind::key_down, [this](const UiEvent& ev) {
        if (model_.rowCount() == 0 || model_.colCount() == 0) return;
        if (ev.key == kDownKey && selected_.row + 1u < model_.rowCount()) ++selected_.row;
        else if (ev.key == kUpKey && selected_.row > 0u) --selected_.row;
        else if (ev.key == kRightKey && selected_.col + 1u < model_.colCount()) ++selected_.col;
        else if (ev.key == kLeftKey && selected_.col > 0u) --selected_.col;
    });

    host.onEvent(id_, UiEventKind::text_input, [this](const UiEvent& ev) {
        if (!ev.value || !std::holds_alternative<std::string>(*ev.value)) return;
        if (model_.rowCount() == 0 || model_.colCount() == 0) return;
        std::string cur = model_.cell(selected_);
        cur.append(std::get<std::string>(*ev.value));
        (void)model_.setCell(selected_, std::move(cur));
    });

    return *handle;
}

Result<void> TableEditorControl::resize(std::uint32_t rows, std::uint32_t cols) {
    auto r = model_.resize(rows, cols);
    if (!r) return r;
    selected_ = {0, 0};
    scroll_y_ = 0.0;
    return {};
}

void TableEditorControl::selectCell(TableCellCoord coord) noexcept {
    if (model_.rowCount() == 0 || model_.colCount() == 0) return;
    selected_.row = std::min(coord.row, model_.rowCount() - 1u);
    selected_.col = std::min(coord.col, model_.colCount() - 1u);
}

bool TableEditorControl::undo() { return model_.undo(); }
bool TableEditorControl::redo() { return model_.redo(); }
std::string TableEditorControl::exportCsv(std::uint32_t max_rows) const { return model_.exportCsv(max_rows); }

void TableEditorControl::render(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const {
    const ThemeProfile& theme = *ctx.theme;
    const LayoutRect b = ctx.local_bounds;
    pushRectSafe(out, b, theme.colors.surface);

    const std::uint32_t vis_cols = std::min<std::uint32_t>(
        model_.colCount(),
        std::max<std::uint32_t>(1u, static_cast<std::uint32_t>(b.width / col_width_) + 1u));
    // 헤더 행.
    pushRectSafe(out, LayoutRect{0.0, 0.0, b.width, row_height_}, theme.colors.surface_elevated);
    for (std::uint32_t c = 0; c < vis_cols; ++c) {
        const double x = static_cast<double>(c) * col_width_;
        const double w = std::min(col_width_, std::max(0.0, b.width - x));
        if (w <= 2.0) break;
        pushTextSafe(out, LayoutRect{x + 6.0, 4.0, w - 8.0, row_height_ - 6.0},
                     ctx.font, 11.0, "Col " + std::to_string(c), theme.colors.text_secondary);
    }

    // 가상화 가시 행만 렌더링.
    const double body_h = std::max(0.0, b.height - row_height_);
    const auto [r_begin, r_end] = model_.visibleRowRange(scroll_y_, body_h, row_height_);
    for (std::uint32_t r = r_begin; r < r_end; ++r) {
        const double y = row_height_ + (static_cast<double>(r) * row_height_ - scroll_y_);
        if (y + row_height_ <= row_height_ || y >= b.height) continue;
        const double clamped_y = std::max(row_height_, y);
        const double clamped_h = std::min(row_height_, b.height - clamped_y);
        if ((r % 2u) == 1u) {
            pushRectSafe(out, LayoutRect{0.0, clamped_y, b.width, clamped_h}, theme.colors.background);
        }
        for (std::uint32_t c = 0; c < vis_cols; ++c) {
            const double x = static_cast<double>(c) * col_width_;
            const double w = std::min(col_width_, std::max(0.0, b.width - x));
            if (w <= 2.0) break;
            const bool is_sel = (r == selected_.row && c == selected_.col);
            if (is_sel) {
                pushRectSafe(out, LayoutRect{x, clamped_y, w, clamped_h}, theme.colors.accent);
            }
            const std::string val = model_.cell(TableCellCoord{r, c});
            if (!val.empty()) {
                pushTextSafe(out, LayoutRect{x + 6.0, clamped_y + 3.0, std::max(1.0, w - 8.0), std::max(1.0, clamped_h - 4.0)},
                             ctx.font, 11.5, val, is_sel ? theme.colors.on_primary : theme.colors.text_primary);
            }
        }
    }
    drawBorder(out, b, ctx.state == ThemeControlState::focused ? theme.colors.focus_ring : theme.colors.border);
}

// ---------------------------------------------------------------------------
// 5. PlotViewControl
// ---------------------------------------------------------------------------

Result<ComponentHandle> PlotViewControl::mount(
    UiControlHost& host,
    std::string id,
    std::string parent_id,
    LayoutStyle layout_style) {
    host_ = &host;
    id_ = std::move(id);

    UiElementSpec spec{};
    spec.id = id_;
    spec.parent_id = std::move(parent_id);
    spec.control_kind = UiControlKind::plot_view;
    spec.layout_style = layout_style;
    spec.focusable = true;
    auto handle = host.createElement(std::move(spec));
    if (!handle) return std::unexpected(handle.error());

    host.setCustomDrawCallback(id_, [this](const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) {
        render(ctx, out);
    });

    host.onEvent(id_, UiEventKind::pointer_move, [this](const UiEvent& ev) {
        if (!host_) return;
        const auto bounds = host_->elementBounds(id_);
        if (!bounds) return;
        crosshair_ = LayoutPoint{ev.pointer_x - bounds->x, ev.pointer_y - bounds->y};
    });

    return *handle;
}

Result<void> PlotViewControl::zoomX(double pivot_x, double factor) {
    return model_.zoomX(pivot_x, factor);
}

void PlotViewControl::render(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const {
    const ThemeProfile& theme = *ctx.theme;
    const LayoutRect b = ctx.local_bounds;
    pushRectSafe(out, b, theme.colors.surface);

    const double pad_l = 36.0;
    const double pad_t = 24.0;
    const double pad_r = 12.0;
    const double pad_b = 22.0;
    const double pw = std::max(1.0, b.width - pad_l - pad_r);
    const double ph = std::max(1.0, b.height - pad_t - pad_b);
    const LayoutRect plot_area{pad_l, pad_t, pw, ph};
    pushRectSafe(out, plot_area, theme.colors.background);
    pushTextSafe(out, LayoutRect{pad_l, 4.0, pw, 16.0}, ctx.font, 11.5, title_, theme.colors.text_primary);

    // 축·그리드 렌더링.
    for (int g = 1; g <= 3; ++g) {
        const double gy = pad_t + ph * (static_cast<double>(g) / 4.0);
        pushRectSafe(out, LayoutRect{pad_l, gy, pw, 1.0}, theme.colors.divider);
    }

    // 모든 시리즈의 Min-Max 다운샘플링 렌더링.
    const auto [x_min, x_max] = model_.xRange();
    const double x_span = std::max(1e-9, x_max - x_min);
    const std::uint32_t sample_px = std::max<std::uint32_t>(8u, std::min<std::uint32_t>(static_cast<std::uint32_t>(pw), 256u));

    double y_min = std::numeric_limits<double>::infinity();
    double y_max = -std::numeric_limits<double>::infinity();
    std::vector<std::vector<PlotPoint>> sampled;
    sampled.reserve(model_.seriesCount());
    for (std::size_t s = 0; s < model_.seriesCount(); ++s) {
        auto ds = model_.downsampleForViewport(s, sample_px);
        if (ds) {
            for (const auto& pt : *ds) {
                y_min = std::min(y_min, pt.y);
                y_max = std::max(y_max, pt.y);
            }
            sampled.push_back(std::move(*ds));
        } else {
            sampled.emplace_back();
        }
    }
    if (!std::isfinite(y_min) || !std::isfinite(y_max) || y_max <= y_min) {
        y_min = -1.0;
        y_max = 1.0;
    }
    const double y_span = y_max - y_min;

    for (std::size_t s = 0; s < sampled.size(); ++s) {
        const RenderColor col = model_.series()[s].color;
        const auto& pts = sampled[s];
        for (std::size_t i = 0; i < pts.size(); ++i) {
            const double nx = std::clamp((pts[i].x - x_min) / x_span, 0.0, 1.0);
            const double ny = std::clamp((pts[i].y - y_min) / y_span, 0.0, 1.0);
            const double px = pad_l + nx * pw;
            const double py = pad_t + (1.0 - ny) * ph;
            pushRectSafe(out, LayoutRect{std::max(pad_l, px - 1.5), std::max(pad_t, py - 1.5), 3.0, 3.0}, col);
        }
        // 범례 배지.
        const double lx = pad_l + static_cast<double>(s) * 90.0;
        if (lx + 10.0 < b.width) {
            pushRectSafe(out, LayoutRect{lx, b.height - 16.0, 10.0, 10.0}, col);
            pushTextSafe(out, LayoutRect{lx + 14.0, b.height - 18.0, 72.0, 14.0},
                         ctx.font, 10.5, model_.series()[s].name, theme.colors.text_secondary);
        }
    }

    // 크로스헤어 렌더링.
    if (crosshair_ && crosshair_->x >= pad_l && crosshair_->x <= pad_l + pw &&
        crosshair_->y >= pad_t && crosshair_->y <= pad_t + ph) {
        pushRectSafe(out, LayoutRect{crosshair_->x, pad_t, 1.0, ph}, theme.colors.warning);
        pushRectSafe(out, LayoutRect{pad_l, crosshair_->y, pw, 1.0}, theme.colors.warning);
    }

    drawBorder(out, b, ctx.state == ThemeControlState::focused ? theme.colors.focus_ring : theme.colors.border);
}

// ---------------------------------------------------------------------------
// 6. GraphViewControl
// ---------------------------------------------------------------------------

Result<ComponentHandle> GraphViewControl::mount(
    UiControlHost& host,
    std::string id,
    std::string parent_id,
    LayoutStyle layout_style) {
    host_ = &host;
    id_ = std::move(id);

    UiElementSpec spec{};
    spec.id = id_;
    spec.parent_id = std::move(parent_id);
    spec.control_kind = UiControlKind::graph_view;
    spec.layout_style = layout_style;
    spec.focusable = true;
    auto handle = host.createElement(std::move(spec));
    if (!handle) return std::unexpected(handle.error());

    host.setCustomDrawCallback(id_, [this](const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) {
        render(ctx, out);
    });

    host.onEvent(id_, UiEventKind::pointer_down, [this](const UiEvent& ev) {
        if (!host_) return;
        const auto bounds = host_->elementBounds(id_);
        if (!bounds) return;
        const double lx = ev.pointer_x - bounds->x;
        const double ly = ev.pointer_y - bounds->y;
        selected_node_.reset();
        dragging_ = false;
        for (const auto& n : model_.nodes()) {
            const double dx = lx - n.x;
            const double dy = ly - n.y;
            if (std::abs(dx) <= 44.0 && std::abs(dy) <= 18.0) {
                selected_node_ = n.id;
                dragging_ = true;
                break;
            }
        }
    });

    host.onEvent(id_, UiEventKind::pointer_move, [this](const UiEvent& ev) {
        if (!host_ || !dragging_ || !selected_node_) return;
        if (host_->capturedElementId() != id_) {
            dragging_ = false;
            return;
        }
        const auto bounds = host_->elementBounds(id_);
        if (!bounds) return;
        const double lx = std::clamp(ev.pointer_x - bounds->x, 24.0, std::max(24.0, bounds->width - 24.0));
        const double ly = std::clamp(ev.pointer_y - bounds->y, 16.0, std::max(16.0, bounds->height - 16.0));
        (void)model_.moveNode(*selected_node_, lx, ly);
    });

    return *handle;
}

void GraphViewControl::stepForceLayout(std::uint32_t iterations, double step_scale) {
    model_.stepForceLayout(iterations, step_scale);
}

void GraphViewControl::render(const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) const {
    const ThemeProfile& theme = *ctx.theme;
    const LayoutRect b = ctx.local_bounds;
    pushRectSafe(out, b, theme.colors.background);

    // 뷰포트 컬링된 노드만 수집.
    const auto vis_ids = model_.visibleNodes(LayoutRect{0.0, 0.0, b.width, b.height});
    std::unordered_map<std::uint32_t, const GraphNode*> vis_map;
    vis_map.reserve(vis_ids.size());
    for (const auto& n : model_.nodes()) {
        if (std::find(vis_ids.begin(), vis_ids.end(), n.id) != vis_ids.end()) {
            vis_map[n.id] = &n;
        }
    }

    // 엣지 연결선(수평+수직 스텝 세그먼트) 렌더링.
    for (const auto& e : model_.edges()) {
        const auto it_a = vis_map.find(e.from);
        const auto it_b = vis_map.find(e.to);
        if (it_a == vis_map.end() || it_b == vis_map.end()) continue;
        const double x1 = it_a->second->x;
        const double y1 = it_a->second->y;
        const double x2 = it_b->second->x;
        const double y2 = it_b->second->y;
        const double mid_x = (x1 + x2) * 0.5;
        pushRectSafe(out, LayoutRect{std::min(x1, mid_x), y1 - 1.0, std::abs(mid_x - x1), 2.0}, theme.colors.border);
        pushRectSafe(out, LayoutRect{mid_x - 1.0, std::min(y1, y2), 2.0, std::abs(y2 - y1)}, theme.colors.border);
        pushRectSafe(out, LayoutRect{std::min(mid_x, x2), y2 - 1.0, std::abs(x2 - mid_x), 2.0}, theme.colors.border);
    }

    // 노드 카드 및 선택 하이라이트 렌더링.
    const double nw = 84.0;
    const double nh = 30.0;
    for (const auto& [id, node] : vis_map) {
        const double nx = std::clamp(node->x - nw * 0.5, 2.0, std::max(2.0, b.width - nw - 2.0));
        const double ny = std::clamp(node->y - nh * 0.5, 2.0, std::max(2.0, b.height - nh - 2.0));
        const bool selected = (selected_node_ && *selected_node_ == id);
        pushRectSafe(out, LayoutRect{nx, ny, nw, nh}, selected ? theme.colors.accent : theme.colors.surface_elevated);
        drawBorder(out, LayoutRect{nx, ny, nw, nh}, selected ? theme.colors.focus_ring : theme.colors.border);
        pushTextSafe(out, LayoutRect{nx + 6.0, ny + 7.0, nw - 12.0, nh - 10.0},
                     ctx.font, 11.0, node->label,
                     selected ? theme.colors.on_primary : theme.colors.text_primary);
    }

    drawBorder(out, b, ctx.state == ThemeControlState::focused ? theme.colors.focus_ring : theme.colors.border);
}

} // namespace graphics_ui::core
