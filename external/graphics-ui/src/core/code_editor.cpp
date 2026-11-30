#include <graphics-ui/core/code_editor.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace graphics_ui::core {
namespace {

bool isValidConfig(const CodeEditorConfig& cfg) noexcept {
    return std::isfinite(cfg.line_height) && cfg.line_height > 0.0 &&
           std::isfinite(cfg.glyph_advance) && cfg.glyph_advance > 0.0 &&
           std::isfinite(cfg.gutter_width) && cfg.gutter_width >= 0.0 &&
           cfg.tab_width >= 1;
}

bool isValidRect(LayoutRect r) noexcept {
    return std::isfinite(r.x) && std::isfinite(r.y) &&
           std::isfinite(r.width) && std::isfinite(r.height) &&
           r.width >= 0.0 && r.height >= 0.0;
}

bool isFinitePoint(LayoutPoint p) noexcept {
    return std::isfinite(p.x) && std::isfinite(p.y);
}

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
            if ((static_cast<unsigned char>(text[i + 1]) & 0xC0) != 0x80) {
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

} // namespace

struct CodeEditorModel::Impl {
    std::unique_ptr<TextDocument> doc;
    CodeEditorConfig config{};
    CodeEditorSelection selection{};
    std::optional<std::size_t> preferred_column;
    LayoutPoint scroll_offset{};
    bool focused{false};
    std::uint64_t revision{1};
    std::uint64_t next_comp_token{1};
    std::optional<CodeEditorCompositionState> composition;

    void clampSelectionAfterHistory() {
        const std::size_t len = doc->byteLength();
        std::size_t active = std::min(selection.active_byte, len);
        if (auto snapped = doc->snapToGraphemeBoundary(active); snapped) {
            active = *snapped;
        }
        selection = CodeEditorSelection{active, active};
        preferred_column.reset();
    }
};

CodeEditorModel::CodeEditorModel(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
CodeEditorModel::~CodeEditorModel() noexcept = default;

Result<std::unique_ptr<CodeEditorModel>> CodeEditorModel::create(
    std::string_view initial_utf8,
    CodeEditorConfig config,
    TextDocumentOptions doc_options) {
    if (!isValidConfig(config)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto doc = TextDocument::create(initial_utf8, doc_options);
    if (!doc) {
        return std::unexpected(doc.error());
    }
    auto impl = std::make_unique<Impl>();
    impl->doc = std::move(*doc);
    impl->config = config;
    return std::unique_ptr<CodeEditorModel>(new CodeEditorModel(std::move(impl)));
}

const TextDocument& CodeEditorModel::document() const noexcept { return *impl_->doc; }
std::uint64_t CodeEditorModel::revision() const noexcept { return impl_->revision; }
CodeEditorConfig CodeEditorModel::config() const noexcept { return impl_->config; }
CodeEditorSelection CodeEditorModel::selection() const noexcept { return impl_->selection; }
bool CodeEditorModel::focused() const noexcept { return impl_->focused; }
LayoutPoint CodeEditorModel::scrollOffset() const noexcept { return impl_->scroll_offset; }
std::optional<CodeEditorCompositionState> CodeEditorModel::composition() const { return impl_->composition; }

void CodeEditorModel::setFocused(bool focused) noexcept {
    if (impl_->focused == focused) {
        return;
    }
    impl_->focused = focused;
    if (!focused && impl_->composition.has_value()) {
        // 포커스 상실 시 문서를 오염시키지 않고 활성 IME 조합을 취소한다.
        impl_->composition.reset();
    }
    ++impl_->revision;
}

Result<void> CodeEditorModel::setSelection(std::size_t anchor_byte, std::size_t active_byte) {
    const std::size_t len = impl_->doc->byteLength();
    if (anchor_byte > len || active_byte > len) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto snap_anchor = impl_->doc->snapToGraphemeBoundary(anchor_byte);
    auto snap_active = impl_->doc->snapToGraphemeBoundary(active_byte);
    if (!snap_anchor || !snap_active || *snap_anchor != anchor_byte || *snap_active != active_byte) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    impl_->selection = CodeEditorSelection{anchor_byte, active_byte};
    impl_->preferred_column.reset();
    ++impl_->revision;
    return {};
}

Result<void> CodeEditorModel::moveCaret(
    CodeEditorMove move,
    bool extend_selection,
    std::size_t page_lines) {
    const std::size_t active = impl_->selection.active_byte;
    const std::size_t line_count = impl_->doc->lineCount();
    std::size_t target = active;
    bool keep_preferred = false;

    switch (move) {
    case CodeEditorMove::left:
        if (!extend_selection && !impl_->selection.empty()) {
            target = impl_->selection.start();
        } else {
            auto prev = impl_->doc->previousGraphemeBoundary(active);
            if (!prev) {
                return std::unexpected(prev.error());
            }
            target = *prev;
        }
        break;
    case CodeEditorMove::right:
        if (!extend_selection && !impl_->selection.empty()) {
            target = impl_->selection.end();
        } else {
            auto next = impl_->doc->nextGraphemeBoundary(active);
            if (!next) {
                return std::unexpected(next.error());
            }
            target = *next;
        }
        break;
    case CodeEditorMove::up:
    case CodeEditorMove::down:
    case CodeEditorMove::page_up:
    case CodeEditorMove::page_down: {
        auto pos = impl_->doc->positionAtByte(active);
        if (!pos) {
            return std::unexpected(pos.error());
        }
        if (!impl_->preferred_column.has_value()) {
            impl_->preferred_column = pos->grapheme_column;
        }
        std::size_t next_line = pos->line;
        const std::size_t step = (move == CodeEditorMove::up || move == CodeEditorMove::down)
                                     ? 1
                                     : std::max<std::size_t>(1, page_lines);
        if (move == CodeEditorMove::up || move == CodeEditorMove::page_up) {
            next_line = pos->line > step ? pos->line - step : 0;
        } else {
            next_line = std::min(line_count - 1, pos->line + step);
        }
        auto bounds = impl_->doc->lineBoundaries(next_line, false);
        if (!bounds) {
            return std::unexpected(bounds.error());
        }
        const std::size_t max_col = bounds->graphemes.empty() ? 0 : bounds->graphemes.size() - 1;
        const std::size_t clamped_col = std::min(*impl_->preferred_column, max_col);
        auto byte_pos = impl_->doc->byteAtLineColumn(next_line, clamped_col);
        if (!byte_pos) {
            return std::unexpected(byte_pos.error());
        }
        target = *byte_pos;
        keep_preferred = true;
        break;
    }
    case CodeEditorMove::line_start: {
        auto pos = impl_->doc->positionAtByte(active);
        if (!pos) {
            return std::unexpected(pos.error());
        }
        auto lr = impl_->doc->lineRange(pos->line);
        if (!lr) {
            return std::unexpected(lr.error());
        }
        target = lr->start;
        break;
    }
    case CodeEditorMove::line_end: {
        auto pos = impl_->doc->positionAtByte(active);
        if (!pos) {
            return std::unexpected(pos.error());
        }
        auto lr = impl_->doc->lineRange(pos->line);
        if (!lr) {
            return std::unexpected(lr.error());
        }
        target = lr->content_end;
        break;
    }
    case CodeEditorMove::document_start:
        target = 0;
        break;
    case CodeEditorMove::document_end:
        target = impl_->doc->byteLength();
        break;
    default:
        return std::unexpected(ErrorCode::invalid_argument);
    }

    if (!keep_preferred) {
        impl_->preferred_column.reset();
    }
    if (extend_selection) {
        impl_->selection.active_byte = target;
    } else {
        impl_->selection = CodeEditorSelection{target, target};
    }
    ++impl_->revision;
    return {};
}

Result<void> CodeEditorModel::insertText(std::string_view utf8) {
    if (!isValidUtf8(utf8)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const std::size_t start = impl_->selection.start();
    const std::size_t end = impl_->selection.end();
    auto res = impl_->doc->applyEdit(
        impl_->doc->revision(), TextDocumentEdit{start, end, utf8}, TextDocumentEditOptions{false, true});
    if (!res) {
        return std::unexpected(res.error());
    }
    impl_->composition.reset();
    const std::size_t caret = start + utf8.size();
    impl_->selection = CodeEditorSelection{caret, caret};
    impl_->preferred_column.reset();
    ++impl_->revision;
    return {};
}

Result<void> CodeEditorModel::backspace() {
    std::size_t start = impl_->selection.start();
    std::size_t end = impl_->selection.end();
    if (start == end) {
        if (start == 0) {
            return {};
        }
        auto prev = impl_->doc->previousGraphemeBoundary(start);
        if (!prev) {
            return std::unexpected(prev.error());
        }
        start = *prev;
    }
    auto res = impl_->doc->applyEdit(
        impl_->doc->revision(), TextDocumentEdit{start, end, {}}, TextDocumentEditOptions{false, true});
    if (!res) {
        return std::unexpected(res.error());
    }
    impl_->composition.reset();
    impl_->selection = CodeEditorSelection{start, start};
    impl_->preferred_column.reset();
    ++impl_->revision;
    return {};
}

Result<void> CodeEditorModel::deleteForward() {
    std::size_t start = impl_->selection.start();
    std::size_t end = impl_->selection.end();
    if (start == end) {
        if (end >= impl_->doc->byteLength()) {
            return {};
        }
        auto next = impl_->doc->nextGraphemeBoundary(end);
        if (!next) {
            return std::unexpected(next.error());
        }
        end = *next;
    }
    auto res = impl_->doc->applyEdit(
        impl_->doc->revision(), TextDocumentEdit{start, end, {}}, TextDocumentEditOptions{false, true});
    if (!res) {
        return std::unexpected(res.error());
    }
    impl_->composition.reset();
    impl_->selection = CodeEditorSelection{start, start};
    impl_->preferred_column.reset();
    ++impl_->revision;
    return {};
}

Result<std::string> CodeEditorModel::copy() const {
    if (impl_->selection.empty()) {
        return std::string{};
    }
    const std::size_t start = impl_->selection.start();
    const std::size_t len = impl_->selection.end() - start;
    return impl_->doc->readRange(start, len);
}

Result<std::string> CodeEditorModel::cut() {
    if (impl_->selection.empty()) {
        return std::string{};
    }
    auto text = copy();
    if (!text) {
        return text;
    }
    if (auto del = backspace(); !del) {
        return std::unexpected(del.error());
    }
    return text;
}

Result<void> CodeEditorModel::paste(std::string_view utf8) {
    return insertText(utf8);
}

Result<bool> CodeEditorModel::undo() {
    if (!impl_->doc->canUndo()) {
        return false;
    }
    auto res = impl_->doc->undo(impl_->doc->revision());
    if (!res) {
        return std::unexpected(res.error());
    }
    impl_->composition.reset();
    impl_->clampSelectionAfterHistory();
    ++impl_->revision;
    return true;
}

Result<bool> CodeEditorModel::redo() {
    if (!impl_->doc->canRedo()) {
        return false;
    }
    auto res = impl_->doc->redo(impl_->doc->revision());
    if (!res) {
        return std::unexpected(res.error());
    }
    impl_->composition.reset();
    impl_->clampSelectionAfterHistory();
    ++impl_->revision;
    return true;
}

Result<std::uint64_t> CodeEditorModel::beginComposition() {
    if (!impl_->focused) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const std::uint64_t token = impl_->next_comp_token++;
    impl_->composition = CodeEditorCompositionState{
        token,
        impl_->selection.start(),
        {},
        TextSelection{0, 0},
        {},
    };
    ++impl_->revision;
    return token;
}

Result<void> CodeEditorModel::updateComposition(
    std::uint64_t token,
    std::string_view preview_utf8,
    TextSelection preview_selection,
    std::span<const TextFeedbackSpan> feedback) {
    if (!impl_->composition.has_value() || impl_->composition->token != token) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!isValidUtf8(preview_utf8) ||
        preview_selection.anchor > preview_utf8.size() ||
        preview_selection.caret > preview_utf8.size()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& span : feedback) {
        if (span.begin > span.end || span.end > preview_utf8.size()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    impl_->composition->preview_utf8.assign(preview_utf8);
    impl_->composition->preview_selection = preview_selection;
    impl_->composition->feedback.assign(feedback.begin(), feedback.end());
    ++impl_->revision;
    return {};
}

Result<void> CodeEditorModel::commitComposition(std::uint64_t token, std::string_view committed_utf8) {
    if (!impl_->composition.has_value() || impl_->composition->token != token) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!isValidUtf8(committed_utf8)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    // insertText가 문서를 원자적으로 갱신하고 조합 상태를 해제한다.
    return insertText(committed_utf8);
}

Result<void> CodeEditorModel::cancelComposition(std::uint64_t token) noexcept {
    if (!impl_->composition.has_value() || impl_->composition->token != token) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    impl_->composition.reset();
    ++impl_->revision;
    return {};
}

Result<void> CodeEditorModel::setScrollOffset(LayoutRect viewport, LayoutPoint offset) noexcept {
    if (!isValidRect(viewport) || !isFinitePoint(offset)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const double total_h = static_cast<double>(impl_->doc->lineCount()) * impl_->config.line_height;
    const double max_y = std::max(0.0, total_h - viewport.height);
    const LayoutPoint clamped{
        std::max(0.0, offset.x),
        std::clamp(offset.y, 0.0, max_y),
    };
    if (impl_->scroll_offset != clamped) {
        impl_->scroll_offset = clamped;
        ++impl_->revision;
    }
    return {};
}

Result<void> CodeEditorModel::ensureCaretVisible(LayoutRect viewport) {
    if (!isValidRect(viewport)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto pos = impl_->doc->positionAtByte(impl_->selection.active_byte);
    if (!pos) {
        return std::unexpected(pos.error());
    }
    const double caret_top = static_cast<double>(pos->line) * impl_->config.line_height;
    const double caret_bottom = caret_top + impl_->config.line_height;
    LayoutPoint next = impl_->scroll_offset;

    if (caret_top < next.y) {
        next.y = caret_top;
    } else if (caret_bottom > next.y + viewport.height) {
        next.y = std::max(0.0, caret_bottom - viewport.height);
    }

    const double text_w = std::max(0.0, viewport.width - impl_->config.gutter_width);
    const double caret_x = static_cast<double>(pos->grapheme_column) * impl_->config.glyph_advance;
    if (caret_x < next.x) {
        next.x = caret_x;
    } else if (text_w > 0.0 && caret_x + impl_->config.glyph_advance > next.x + text_w) {
        next.x = std::max(0.0, caret_x + impl_->config.glyph_advance - text_w);
    }

    return setScrollOffset(viewport, next);
}

Result<CodeEditorViewportFrame> CodeEditorModel::layoutViewport(LayoutRect viewport) const {
    if (!isValidRect(viewport)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const std::size_t total_lines = impl_->doc->lineCount();
    CodeEditorViewportFrame frame;
    frame.total_lines = total_lines;
    if (total_lines == 0 || viewport.height <= 0.0) {
        return frame;
    }

    const double lh = impl_->config.line_height;
    const std::size_t first_vis = std::min(
        total_lines, static_cast<std::size_t>(std::floor(std::max(0.0, impl_->scroll_offset.y) / lh)));
    const std::size_t last_vis_excl = std::min(
        total_lines,
        static_cast<std::size_t>(std::ceil(std::max(0.0, impl_->scroll_offset.y + viewport.height) / lh)));

    const std::size_t overscan = impl_->config.overscan_lines;
    const std::size_t first_real = first_vis > overscan ? first_vis - overscan : 0;
    const std::size_t last_real_excl = std::min(total_lines, last_vis_excl + overscan);

    frame.first_visible_line = first_vis;
    frame.last_visible_line_exclusive = last_vis_excl;
    frame.first_realized_line = first_real;
    frame.last_realized_line_exclusive = last_real_excl;
    frame.lines.reserve(last_real_excl - first_real);

    // IME 조합이 활성화된 경우 해당 행 번호만 조회
    std::optional<std::size_t> comp_line;
    std::size_t comp_col_byte = 0;
    if (impl_->composition.has_value()) {
        if (auto cpos = impl_->doc->positionAtByte(impl_->composition->anchor_byte); cpos) {
            comp_line = cpos->line;
            comp_col_byte = cpos->byte_column;
        }
    }

    const double text_x = viewport.x + impl_->config.gutter_width;
    const double text_w = std::max(0.0, viewport.width - impl_->config.gutter_width);

    for (std::size_t i = first_real; i < last_real_excl; ++i) {
        auto text = impl_->doc->lineText(i, false);
        if (!text) {
            return std::unexpected(text.error());
        }
        if (comp_line.has_value() && *comp_line == i && !impl_->composition->preview_utf8.empty()) {
            const std::size_t insert_pos = std::min(comp_col_byte, text->size());
            text->insert(insert_pos, impl_->composition->preview_utf8);
        }
        const double y = viewport.y + static_cast<double>(i) * lh - impl_->scroll_offset.y;
        frame.lines.push_back(CodeEditorVisibleLine{
            i,
            i + 1,
            std::move(*text),
            LayoutRect{viewport.x, y, impl_->config.gutter_width, lh},
            LayoutRect{text_x - impl_->scroll_offset.x, y, text_w + impl_->scroll_offset.x, lh},
            (i >= first_vis && i < last_vis_excl),
        });
    }

    // 캐럿 좌표 (실현된 행 범위에 포함될 때만)
    auto caret_pos = impl_->doc->positionAtByte(impl_->selection.active_byte);
    if (!caret_pos) {
        return std::unexpected(caret_pos.error());
    }
    if (caret_pos->line >= first_real && caret_pos->line < last_real_excl) {
        std::size_t extra_graphemes = 0;
        if (comp_line.has_value() && *comp_line == caret_pos->line && !impl_->composition->preview_utf8.empty()) {
            if (auto tb = textBoundaries(impl_->composition->preview_utf8); tb && !tb->graphemes.empty()) {
                extra_graphemes = tb->graphemes.size() - 1;
            }
        }
        const double cx = text_x + static_cast<double>(caret_pos->grapheme_column + extra_graphemes) * impl_->config.glyph_advance - impl_->scroll_offset.x;
        const double cy = viewport.y + static_cast<double>(caret_pos->line) * lh - impl_->scroll_offset.y;
        frame.caret_rect = LayoutRect{cx, cy, 2.0, lh};
    }

    // 선택 하이라이트 (실현된 행 범위에 걸친 구간만)
    if (!impl_->selection.empty()) {
        auto sel_start = impl_->doc->positionAtByte(impl_->selection.start());
        auto sel_end = impl_->doc->positionAtByte(impl_->selection.end());
        if (!sel_start || !sel_end) {
            return std::unexpected(!sel_start ? sel_start.error() : sel_end.error());
        }
        const std::size_t s_begin = std::max(sel_start->line, first_real);
        const std::size_t s_end = std::min(sel_end->line + 1, last_real_excl);
        for (std::size_t line = s_begin; line < s_end; ++line) {
            const std::size_t col_start = (line == sel_start->line) ? sel_start->grapheme_column : 0;
            std::size_t col_end = 0;
            if (line == sel_end->line) {
                col_end = sel_end->grapheme_column;
            } else {
                auto lr = impl_->doc->lineRange(line);
                if (!lr) {
                    return std::unexpected(lr.error());
                }
                auto end_pos = impl_->doc->positionAtByte(lr->content_end);
                if (!end_pos) {
                    return std::unexpected(end_pos.error());
                }
                col_end = end_pos->grapheme_column + 1;
            }
            if (col_end > col_start) {
                const double sx = text_x + static_cast<double>(col_start) * impl_->config.glyph_advance - impl_->scroll_offset.x;
                const double sw = static_cast<double>(col_end - col_start) * impl_->config.glyph_advance;
                const double sy = viewport.y + static_cast<double>(line) * lh - impl_->scroll_offset.y;
                frame.selection_rects.push_back(LayoutRect{sx, sy, sw, lh});
            }
        }
    }

    return frame;
}

Result<std::vector<RenderCommand>> CodeEditorModel::buildClippedCommands(LayoutRect viewport) const {
    auto frame = layoutViewport(viewport);
    if (!frame) {
        return std::unexpected(frame.error());
    }

    std::vector<RenderCommand> cmds;
    cmds.reserve(frame->lines.size() + frame->selection_rects.size() + 4);
    cmds.push_back(PushClip{viewport});

    // 줄 번호 거터 배경
    if (impl_->config.gutter_width > 0.0) {
        cmds.push_back(FillRect{
            LayoutRect{viewport.x, viewport.y, std::min(impl_->config.gutter_width, viewport.width), viewport.height},
            RenderColor{30, 32, 38, 255},
        });
    }

    // 선택 하이라이트
    for (const auto& srect : frame->selection_rects) {
        cmds.push_back(FillRect{srect, RenderColor{52, 92, 168, 160}});
    }

    // 가시 행 텍스트
    for (const auto& line : frame->lines) {
        if (!line.text.empty()) {
            cmds.push_back(DrawText{
                line.text_bounds,
                1,
                impl_->config.line_height * 0.75,
                line.text,
                RenderColor{230, 234, 240, 255},
            });
        }
    }

    // 캐럿
    if (frame->caret_rect.has_value()) {
        cmds.push_back(FillRect{*frame->caret_rect, RenderColor{255, 255, 255, 255}});
    }

    cmds.push_back(PopClip{});
    return cmds;
}

} // namespace graphics_ui::core
