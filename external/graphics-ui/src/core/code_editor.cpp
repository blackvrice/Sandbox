#include <graphics-ui/core/code_editor.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <limits>
#include <set>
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

bool isWordChar(unsigned char ch) noexcept {
    return std::isalnum(ch) != 0 || ch == '_';
}

unsigned char toLowerAscii(unsigned char ch) noexcept {
    return (ch >= 'A' && ch <= 'Z') ? static_cast<unsigned char>(ch - 'A' + 'a') : ch;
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

void normalizeSelections(std::vector<CodeEditorSelection>& list) {
    if (list.empty()) {
        list.push_back(CodeEditorSelection{0, 0});
        return;
    }
    std::sort(list.begin(), list.end(), [](const CodeEditorSelection& a, const CodeEditorSelection& b) {
        if (a.start() != b.start()) {
            return a.start() < b.start();
        }
        return a.end() < b.end();
    });

    std::vector<CodeEditorSelection> merged;
    merged.reserve(list.size());
    merged.push_back(list[0]);

    for (std::size_t i = 1; i < list.size(); ++i) {
        auto& prev = merged.back();
        const auto& cur = list[i];
        const bool overlap =
            cur.start() < prev.end() ||
            (prev.empty() && cur.empty() && prev.start() == cur.start()) ||
            (!prev.empty() && cur.empty() && cur.start() == prev.end()) ||
            (prev.empty() && !cur.empty() && prev.start() == cur.start());
        if (overlap) {
            const std::size_t s = std::min(prev.start(), cur.start());
            const std::size_t e = std::max(prev.end(), cur.end());
            const bool prev_backward = prev.anchor_byte > prev.active_byte;
            prev = prev_backward ? CodeEditorSelection{e, s} : CodeEditorSelection{s, e};
        } else {
            merged.push_back(cur);
        }
    }
    list = std::move(merged);
}

} // namespace

struct CodeEditorModel::Impl {
    std::unique_ptr<TextDocument> doc;
    CodeEditorConfig config{};
    std::vector<CodeEditorSelection> selections{CodeEditorSelection{0, 0}};
    std::optional<std::size_t> preferred_column;
    LayoutPoint scroll_offset{};
    bool focused{false};
    std::uint64_t revision{1};
    std::uint64_t next_comp_token{1};
    std::optional<CodeEditorCompositionState> composition;
    std::vector<CodeEditorFoldRange> folds;

    [[nodiscard]] Result<void> validateGraphemeOffset(std::size_t byte_offset) const {
        if (byte_offset > doc->byteLength()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        auto snapped = doc->snapToGraphemeBoundary(byte_offset);
        if (!snapped || *snapped != byte_offset) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        return {};
    }

    void clampSelectionsAfterHistory() {
        const std::size_t len = doc->byteLength();
        for (auto& sel : selections) {
            std::size_t a = std::min(sel.anchor_byte, len);
            std::size_t b = std::min(sel.active_byte, len);
            if (auto sa = doc->snapToGraphemeBoundary(a); sa) {
                a = *sa;
            }
            if (auto sb = doc->snapToGraphemeBoundary(b); sb) {
                b = *sb;
            }
            sel = CodeEditorSelection{b, b};
            (void)a;
        }
        normalizeSelections(selections);
        preferred_column.reset();
    }

    void reconcileFolds(const TextDocumentEditResult& edit) {
        if (folds.empty()) {
            return;
        }
        const std::size_t line_count = doc->lineCount();
        const std::ptrdiff_t delta =
            static_cast<std::ptrdiff_t>(edit.new_end_line) - static_cast<std::ptrdiff_t>(edit.old_end_line);

        std::vector<CodeEditorFoldRange> next;
        next.reserve(folds.size());
        for (auto f : folds) {
            if (f.end_line < edit.first_changed_line) {
                // 변경 구간 이전
            } else if (f.start_line >= edit.old_end_line) {
                // 반열림 변경 구간 [first_changed_line, old_end_line) 이후
                const auto ns = static_cast<std::ptrdiff_t>(f.start_line) + delta;
                const auto ne = static_cast<std::ptrdiff_t>(f.end_line) + delta;
                if (ns < 0 || ne <= ns) {
                    continue;
                }
                f.start_line = static_cast<std::size_t>(ns);
                f.end_line = static_cast<std::size_t>(ne);
            } else if (f.start_line <= edit.first_changed_line && f.end_line + 1 >= edit.old_end_line) {
                const auto ne = static_cast<std::ptrdiff_t>(f.end_line) + delta;
                if (ne <= static_cast<std::ptrdiff_t>(f.start_line)) {
                    continue;
                }
                f.end_line = static_cast<std::size_t>(ne);
            } else {
                // 경계에 걸친 편집으로 fold 무효화
                continue;
            }
            if (f.start_line < f.end_line && f.end_line < line_count) {
                next.push_back(f);
            }
        }
        folds = std::move(next);
    }

    [[nodiscard]] std::size_t hiddenLineCount() const noexcept {
        std::size_t hidden = 0;
        for (const auto& f : folds) {
            hidden += (f.end_line - f.start_line);
        }
        return hidden;
    }

    [[nodiscard]] std::size_t visibleLineCount() const noexcept {
        const std::size_t total = doc->lineCount();
        const std::size_t hidden = hiddenLineCount();
        return total > hidden ? total - hidden : 0;
    }

    [[nodiscard]] std::optional<std::size_t> visualToDocumentLine(std::size_t visual_line) const noexcept {
        if (visual_line >= visibleLineCount()) {
            return std::nullopt;
        }
        std::size_t doc_line = visual_line;
        for (const auto& f : folds) {
            if (f.start_line < doc_line) {
                doc_line += (f.end_line - f.start_line);
            } else {
                break;
            }
        }
        return doc_line < doc->lineCount() ? std::optional<std::size_t>{doc_line} : std::nullopt;
    }

    [[nodiscard]] std::optional<std::size_t> documentToVisualLine(std::size_t doc_line) const noexcept {
        if (doc_line >= doc->lineCount()) {
            return std::nullopt;
        }
        std::size_t hidden_before = 0;
        for (const auto& f : folds) {
            if (doc_line > f.start_line && doc_line <= f.end_line) {
                return std::nullopt;
            }
            if (f.end_line < doc_line) {
                hidden_before += (f.end_line - f.start_line);
            } else {
                break;
            }
        }
        return doc_line - hidden_before;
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
CodeEditorSelection CodeEditorModel::selection() const noexcept { return impl_->selections.front(); }
std::vector<CodeEditorSelection> CodeEditorModel::selections() const { return impl_->selections; }
bool CodeEditorModel::focused() const noexcept { return impl_->focused; }
LayoutPoint CodeEditorModel::scrollOffset() const noexcept { return impl_->scroll_offset; }
std::optional<CodeEditorCompositionState> CodeEditorModel::composition() const { return impl_->composition; }

void CodeEditorModel::setFocused(bool focused) noexcept {
    if (impl_->focused == focused) {
        return;
    }
    impl_->focused = focused;
    if (!focused && impl_->composition.has_value()) {
        impl_->composition.reset();
    }
    ++impl_->revision;
}

Result<void> CodeEditorModel::setSelection(std::size_t anchor_byte, std::size_t active_byte) {
    const std::array<CodeEditorSelection, 1> single{{{anchor_byte, active_byte}}};
    return setSelections(single);
}

Result<void> CodeEditorModel::setSelections(std::span<const CodeEditorSelection> selections) {
    if (selections.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::vector<CodeEditorSelection> validated;
    validated.reserve(selections.size());
    for (const auto& sel : selections) {
        if (auto ok1 = impl_->validateGraphemeOffset(sel.anchor_byte); !ok1) {
            return ok1;
        }
        if (auto ok2 = impl_->validateGraphemeOffset(sel.active_byte); !ok2) {
            return ok2;
        }
        validated.push_back(sel);
    }
    normalizeSelections(validated);
    impl_->selections = std::move(validated);
    impl_->preferred_column.reset();
    ++impl_->revision;
    return {};
}

Result<void> CodeEditorModel::addCursor(std::size_t anchor_byte, std::size_t active_byte) {
    if (auto ok1 = impl_->validateGraphemeOffset(anchor_byte); !ok1) {
        return ok1;
    }
    if (auto ok2 = impl_->validateGraphemeOffset(active_byte); !ok2) {
        return ok2;
    }
    std::vector<CodeEditorSelection> next = impl_->selections;
    next.push_back(CodeEditorSelection{anchor_byte, active_byte});
    normalizeSelections(next);
    impl_->selections = std::move(next);
    impl_->preferred_column.reset();
    ++impl_->revision;
    return {};
}

void CodeEditorModel::clearSecondaryCursors() noexcept {
    if (impl_->selections.size() > 1) {
        impl_->selections.resize(1);
        ++impl_->revision;
    }
}

Result<void> CodeEditorModel::moveCaret(
    CodeEditorMove move,
    bool extend_selection,
    std::size_t page_lines) {
    const std::size_t line_count = impl_->doc->lineCount();
    std::vector<CodeEditorSelection> next_selections;
    next_selections.reserve(impl_->selections.size());
    bool keep_preferred = false;

    for (std::size_t idx = 0; idx < impl_->selections.size(); ++idx) {
        const auto& sel = impl_->selections[idx];
        const std::size_t active = sel.active_byte;
        std::size_t target = active;

        switch (move) {
        case CodeEditorMove::left:
            if (!extend_selection && !sel.empty()) {
                target = sel.start();
            } else {
                auto prev = impl_->doc->previousGraphemeBoundary(active);
                if (!prev) {
                    return std::unexpected(prev.error());
                }
                target = *prev;
            }
            break;
        case CodeEditorMove::right:
            if (!extend_selection && !sel.empty()) {
                target = sel.end();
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
            std::size_t desired_col = pos->grapheme_column;
            if (idx == 0) {
                if (!impl_->preferred_column.has_value()) {
                    impl_->preferred_column = pos->grapheme_column;
                }
                desired_col = *impl_->preferred_column;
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
            const std::size_t clamped_col = std::min(desired_col, max_col);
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

        if (extend_selection) {
            next_selections.push_back(CodeEditorSelection{sel.anchor_byte, target});
        } else {
            next_selections.push_back(CodeEditorSelection{target, target});
        }
    }

    if (!keep_preferred) {
        impl_->preferred_column.reset();
    }
    normalizeSelections(next_selections);
    impl_->selections = std::move(next_selections);
    ++impl_->revision;
    return {};
}

Result<void> CodeEditorModel::insertText(std::string_view utf8) {
    if (!isValidUtf8(utf8)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::vector<TextDocumentEdit> edits;
    edits.reserve(impl_->selections.size());
    for (const auto& sel : impl_->selections) {
        edits.push_back(TextDocumentEdit{sel.start(), sel.end(), utf8});
    }

    auto res = impl_->doc->applyEdits(
        impl_->doc->revision(), edits, TextDocumentEditOptions{false, true});
    if (!res) {
        return std::unexpected(res.error());
    }

    impl_->composition.reset();
    std::ptrdiff_t delta = 0;
    for (auto& sel : impl_->selections) {
        const std::size_t old_len = sel.end() - sel.start();
        const std::size_t new_caret = static_cast<std::size_t>(
            static_cast<std::ptrdiff_t>(sel.start()) + delta + static_cast<std::ptrdiff_t>(utf8.size()));
        delta += static_cast<std::ptrdiff_t>(utf8.size()) - static_cast<std::ptrdiff_t>(old_len);
        sel = CodeEditorSelection{new_caret, new_caret};
    }
    normalizeSelections(impl_->selections);
    impl_->reconcileFolds(*res);
    impl_->preferred_column.reset();
    ++impl_->revision;
    return {};
}

Result<void> CodeEditorModel::backspace() {
    std::vector<TextDocumentEdit> edits;
    edits.reserve(impl_->selections.size());

    for (const auto& sel : impl_->selections) {
        std::size_t s = sel.start();
        std::size_t e = sel.end();
        if (s == e) {
            if (s == 0) {
                continue;
            }
            auto prev = impl_->doc->previousGraphemeBoundary(s);
            if (!prev) {
                return std::unexpected(prev.error());
            }
            s = *prev;
        }
        // 앞선 삭제와 겹치면 병합
        if (!edits.empty() && s < edits.back().end) {
            edits.back().end = std::max(edits.back().end, e);
        } else {
            edits.push_back(TextDocumentEdit{s, e, {}});
        }
    }

    if (edits.empty()) {
        return {};
    }

    auto res = impl_->doc->applyEdits(
        impl_->doc->revision(), edits, TextDocumentEditOptions{false, true});
    if (!res) {
        return std::unexpected(res.error());
    }

    impl_->composition.reset();
    std::vector<CodeEditorSelection> next_sels;
    next_sels.reserve(edits.size());
    std::size_t removed_so_far = 0;
    for (const auto& ed : edits) {
        const std::size_t caret = ed.begin - removed_so_far;
        removed_so_far += (ed.end - ed.begin);
        next_sels.push_back(CodeEditorSelection{caret, caret});
    }
    normalizeSelections(next_sels);
    impl_->selections = std::move(next_sels);
    impl_->reconcileFolds(*res);
    impl_->preferred_column.reset();
    ++impl_->revision;
    return {};
}

Result<void> CodeEditorModel::deleteForward() {
    std::vector<TextDocumentEdit> edits;
    edits.reserve(impl_->selections.size());
    const std::size_t doc_len = impl_->doc->byteLength();

    for (const auto& sel : impl_->selections) {
        std::size_t s = sel.start();
        std::size_t e = sel.end();
        if (s == e) {
            if (e >= doc_len) {
                continue;
            }
            auto next = impl_->doc->nextGraphemeBoundary(e);
            if (!next) {
                return std::unexpected(next.error());
            }
            e = *next;
        }
        if (!edits.empty() && s < edits.back().end) {
            edits.back().end = std::max(edits.back().end, e);
        } else {
            edits.push_back(TextDocumentEdit{s, e, {}});
        }
    }

    if (edits.empty()) {
        return {};
    }

    auto res = impl_->doc->applyEdits(
        impl_->doc->revision(), edits, TextDocumentEditOptions{false, true});
    if (!res) {
        return std::unexpected(res.error());
    }

    impl_->composition.reset();
    std::vector<CodeEditorSelection> next_sels;
    next_sels.reserve(edits.size());
    std::size_t removed_so_far = 0;
    for (const auto& ed : edits) {
        const std::size_t caret = ed.begin - removed_so_far;
        removed_so_far += (ed.end - ed.begin);
        next_sels.push_back(CodeEditorSelection{caret, caret});
    }
    normalizeSelections(next_sels);
    impl_->selections = std::move(next_sels);
    impl_->reconcileFolds(*res);
    impl_->preferred_column.reset();
    ++impl_->revision;
    return {};
}

Result<std::vector<TextDocumentRange>> CodeEditorModel::findAll(
    std::string_view query,
    CodeEditorSearchOptions options) const {
    if (query.empty() || !isValidUtf8(query)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto text = impl_->doc->fullText();
    if (!text) {
        return std::unexpected(text.error());
    }

    std::vector<TextDocumentRange> matches;
    const std::string& hay = *text;
    if (query.size() > hay.size()) {
        return matches;
    }

    std::size_t pos = 0;
    while (pos + query.size() <= hay.size()) {
        bool matched = true;
        for (std::size_t j = 0; j < query.size(); ++j) {
            const auto a = static_cast<unsigned char>(hay[pos + j]);
            const auto b = static_cast<unsigned char>(query[j]);
            if (options.case_sensitive ? (a != b) : (toLowerAscii(a) != toLowerAscii(b))) {
                matched = false;
                break;
            }
        }
        if (matched && options.whole_word) {
            const bool left_ok = (pos == 0) || !isWordChar(static_cast<unsigned char>(hay[pos - 1]));
            const bool right_ok =
                (pos + query.size() == hay.size()) ||
                !isWordChar(static_cast<unsigned char>(hay[pos + query.size()]));
            matched = left_ok && right_ok;
        }
        if (matched) {
            matches.push_back(TextDocumentRange{pos, pos + query.size()});
            pos += query.size();
        } else {
            ++pos;
        }
    }
    return matches;
}

Result<std::size_t> CodeEditorModel::replaceAll(
    std::string_view query,
    std::string_view replacement,
    CodeEditorSearchOptions options) {
    if (!isValidUtf8(replacement)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto matches = findAll(query, options);
    if (!matches) {
        return std::unexpected(matches.error());
    }
    if (matches->empty()) {
        return std::size_t{0};
    }

    std::vector<TextDocumentEdit> edits;
    edits.reserve(matches->size());
    for (const auto& m : *matches) {
        edits.push_back(TextDocumentEdit{m.begin, m.end, replacement});
    }

    auto res = impl_->doc->applyEdits(
        impl_->doc->revision(), edits, TextDocumentEditOptions{false, true});
    if (!res) {
        return std::unexpected(res.error());
    }

    impl_->composition.reset();
    impl_->clampSelectionsAfterHistory();
    impl_->reconcileFolds(*res);
    ++impl_->revision;
    return matches->size();
}

Result<std::size_t> CodeEditorModel::indentSelectedLines(bool use_spaces) {
    std::set<std::size_t> target_lines;
    for (const auto& sel : impl_->selections) {
        auto p0 = impl_->doc->positionAtByte(sel.start());
        auto p1 = impl_->doc->positionAtByte(sel.end());
        if (!p0 || !p1) {
            return std::unexpected(!p0 ? p0.error() : p1.error());
        }
        for (std::size_t line = p0->line; line <= p1->line; ++line) {
            target_lines.insert(line);
        }
    }
    if (target_lines.empty()) {
        return std::size_t{0};
    }

    const std::string indent_str = use_spaces ? std::string(impl_->config.tab_width, ' ') : std::string("\t");
    std::vector<TextDocumentEdit> edits;
    edits.reserve(target_lines.size());
    for (std::size_t line : target_lines) {
        auto lr = impl_->doc->lineRange(line);
        if (!lr) {
            return std::unexpected(lr.error());
        }
        edits.push_back(TextDocumentEdit{lr->start, lr->start, indent_str});
    }

    auto res = impl_->doc->applyEdits(
        impl_->doc->revision(), edits, TextDocumentEditOptions{false, true});
    if (!res) {
        return std::unexpected(res.error());
    }

    // 선택 오프셋을 삽입된 indent만큼 보정
    for (auto& sel : impl_->selections) {
        std::size_t shift_a = 0;
        std::size_t shift_b = 0;
        for (const auto& ed : edits) {
            if (ed.begin <= sel.anchor_byte) {
                shift_a += indent_str.size();
            }
            if (ed.begin <= sel.active_byte) {
                shift_b += indent_str.size();
            }
        }
        sel.anchor_byte += shift_a;
        sel.active_byte += shift_b;
    }
    normalizeSelections(impl_->selections);
    impl_->reconcileFolds(*res);
    ++impl_->revision;
    return target_lines.size();
}

Result<std::size_t> CodeEditorModel::outdentSelectedLines() {
    std::set<std::size_t> target_lines;
    for (const auto& sel : impl_->selections) {
        auto p0 = impl_->doc->positionAtByte(sel.start());
        auto p1 = impl_->doc->positionAtByte(sel.end());
        if (!p0 || !p1) {
            return std::unexpected(!p0 ? p0.error() : p1.error());
        }
        for (std::size_t line = p0->line; line <= p1->line; ++line) {
            target_lines.insert(line);
        }
    }

    std::vector<TextDocumentEdit> edits;
    for (std::size_t line : target_lines) {
        auto lr = impl_->doc->lineRange(line);
        auto lt = impl_->doc->lineText(line, false);
        if (!lr || !lt) {
            return std::unexpected(!lr ? lr.error() : lt.error());
        }
        std::size_t remove_len = 0;
        if (!lt->empty() && (*lt)[0] == '\t') {
            remove_len = 1;
        } else {
            while (remove_len < lt->size() && remove_len < impl_->config.tab_width && (*lt)[remove_len] == ' ') {
                ++remove_len;
            }
        }
        if (remove_len > 0) {
            edits.push_back(TextDocumentEdit{lr->start, lr->start + remove_len, {}});
        }
    }

    if (edits.empty()) {
        return std::size_t{0};
    }

    auto res = impl_->doc->applyEdits(
        impl_->doc->revision(), edits, TextDocumentEditOptions{false, true});
    if (!res) {
        return std::unexpected(res.error());
    }

    impl_->clampSelectionsAfterHistory();
    impl_->reconcileFolds(*res);
    ++impl_->revision;
    return edits.size();
}

Result<std::string> CodeEditorModel::copy() const {
    std::string out;
    bool first = true;
    for (const auto& sel : impl_->selections) {
        if (sel.empty()) {
            continue;
        }
        auto part = impl_->doc->readRange(sel.start(), sel.end() - sel.start());
        if (!part) {
            return part;
        }
        if (!first) {
            out.push_back('\n');
        }
        out.append(*part);
        first = false;
    }
    return out;
}

Result<std::string> CodeEditorModel::cut() {
    auto text = copy();
    if (!text || text->empty()) {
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
    impl_->clampSelectionsAfterHistory();
    impl_->reconcileFolds(*res);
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
    impl_->clampSelectionsAfterHistory();
    impl_->reconcileFolds(*res);
    ++impl_->revision;
    return true;
}

Result<void> CodeEditorModel::foldRange(std::size_t start_line, std::size_t end_line) {
    if (start_line >= end_line || end_line >= impl_->doc->lineCount()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& existing : impl_->folds) {
        // 기존 접기 구간과 겹치면 거부하여 비겹침 불변식을 유지한다.
        if (start_line <= existing.end_line && end_line >= existing.start_line) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    impl_->folds.push_back(CodeEditorFoldRange{start_line, end_line});
    std::sort(impl_->folds.begin(), impl_->folds.end(), [](const CodeEditorFoldRange& a, const CodeEditorFoldRange& b) {
        return a.start_line < b.start_line;
    });
    ++impl_->revision;
    return {};
}

Result<bool> CodeEditorModel::unfoldAt(std::size_t start_line) noexcept {
    const auto it = std::find_if(impl_->folds.begin(), impl_->folds.end(), [start_line](const CodeEditorFoldRange& f) {
        return f.start_line == start_line;
    });
    if (it == impl_->folds.end()) {
        return false;
    }
    impl_->folds.erase(it);
    ++impl_->revision;
    return true;
}

void CodeEditorModel::unfoldAll() noexcept {
    if (!impl_->folds.empty()) {
        impl_->folds.clear();
        ++impl_->revision;
    }
}

std::vector<CodeEditorFoldRange> CodeEditorModel::foldedRanges() const { return impl_->folds; }

bool CodeEditorModel::isLineHidden(std::size_t doc_line) const noexcept {
    for (const auto& f : impl_->folds) {
        if (doc_line > f.start_line && doc_line <= f.end_line) {
            return true;
        }
    }
    return false;
}

std::size_t CodeEditorModel::visibleLineCount() const noexcept { return impl_->visibleLineCount(); }

std::optional<std::size_t> CodeEditorModel::visualToDocumentLine(std::size_t visual_line) const noexcept {
    return impl_->visualToDocumentLine(visual_line);
}

std::optional<std::size_t> CodeEditorModel::documentToVisualLine(std::size_t doc_line) const noexcept {
    return impl_->documentToVisualLine(doc_line);
}

Result<std::uint64_t> CodeEditorModel::beginComposition() {
    if (!impl_->focused) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const std::uint64_t token = impl_->next_comp_token++;
    impl_->composition = CodeEditorCompositionState{
        token,
        impl_->selections.front().start(),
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
    const double total_h = static_cast<double>(impl_->visibleLineCount()) * impl_->config.line_height;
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
    auto pos = impl_->doc->positionAtByte(impl_->selections.front().active_byte);
    if (!pos) {
        return std::unexpected(pos.error());
    }
    const std::size_t vis_line = impl_->documentToVisualLine(pos->line).value_or(pos->line);
    const double caret_top = static_cast<double>(vis_line) * impl_->config.line_height;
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

    const std::size_t total_vis_lines = impl_->visibleLineCount();
    CodeEditorViewportFrame frame;
    frame.total_lines = total_vis_lines;
    if (total_vis_lines == 0 || viewport.height <= 0.0) {
        return frame;
    }

    const double lh = impl_->config.line_height;
    const std::size_t first_vis = std::min(
        total_vis_lines, static_cast<std::size_t>(std::floor(std::max(0.0, impl_->scroll_offset.y) / lh)));
    const std::size_t last_vis_excl = std::min(
        total_vis_lines,
        static_cast<std::size_t>(std::ceil(std::max(0.0, impl_->scroll_offset.y + viewport.height) / lh)));

    const std::size_t overscan = impl_->config.overscan_lines;
    const std::size_t first_real = first_vis > overscan ? first_vis - overscan : 0;
    const std::size_t last_real_excl = std::min(total_vis_lines, last_vis_excl + overscan);

    frame.first_visible_line = first_vis;
    frame.last_visible_line_exclusive = last_vis_excl;
    frame.first_realized_line = first_real;
    frame.last_realized_line_exclusive = last_real_excl;
    frame.lines.reserve(last_real_excl - first_real);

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

    for (std::size_t v = first_real; v < last_real_excl; ++v) {
        const auto doc_line_opt = impl_->visualToDocumentLine(v);
        if (!doc_line_opt.has_value()) {
            continue;
        }
        const std::size_t doc_line = *doc_line_opt;
        auto text = impl_->doc->lineText(doc_line, false);
        if (!text) {
            return std::unexpected(text.error());
        }
        if (comp_line.has_value() && *comp_line == doc_line && !impl_->composition->preview_utf8.empty()) {
            const std::size_t insert_pos = std::min(comp_col_byte, text->size());
            text->insert(insert_pos, impl_->composition->preview_utf8);
        }
        const double y = viewport.y + static_cast<double>(v) * lh - impl_->scroll_offset.y;
        frame.lines.push_back(CodeEditorVisibleLine{
            doc_line,
            doc_line + 1,
            std::move(*text),
            LayoutRect{viewport.x, y, impl_->config.gutter_width, lh},
            LayoutRect{text_x - impl_->scroll_offset.x, y, text_w + impl_->scroll_offset.x, lh},
            (v >= first_vis && v < last_vis_excl),
        });
    }

    auto caret_pos = impl_->doc->positionAtByte(impl_->selections.front().active_byte);
    if (!caret_pos) {
        return std::unexpected(caret_pos.error());
    }
    if (const auto caret_vis = impl_->documentToVisualLine(caret_pos->line);
        caret_vis.has_value() && *caret_vis >= first_real && *caret_vis < last_real_excl) {
        std::size_t extra_graphemes = 0;
        if (comp_line.has_value() && *comp_line == caret_pos->line && !impl_->composition->preview_utf8.empty()) {
            if (auto tb = textBoundaries(impl_->composition->preview_utf8); tb && !tb->graphemes.empty()) {
                extra_graphemes = tb->graphemes.size() - 1;
            }
        }
        const double cx = text_x + static_cast<double>(caret_pos->grapheme_column + extra_graphemes) * impl_->config.glyph_advance - impl_->scroll_offset.x;
        const double cy = viewport.y + static_cast<double>(*caret_vis) * lh - impl_->scroll_offset.y;
        frame.caret_rect = LayoutRect{cx, cy, 2.0, lh};
    }

    for (const auto& sel : impl_->selections) {
        if (sel.empty()) {
            continue;
        }
        auto sel_start = impl_->doc->positionAtByte(sel.start());
        auto sel_end = impl_->doc->positionAtByte(sel.end());
        if (!sel_start || !sel_end) {
            return std::unexpected(!sel_start ? sel_start.error() : sel_end.error());
        }
        for (const auto& vline : frame.lines) {
            const std::size_t doc_line = vline.line_index;
            if (doc_line < sel_start->line || doc_line > sel_end->line) {
                continue;
            }
            const std::size_t col_start = (doc_line == sel_start->line) ? sel_start->grapheme_column : 0;
            std::size_t col_end = 0;
            if (doc_line == sel_end->line) {
                col_end = sel_end->grapheme_column;
            } else {
                auto lr = impl_->doc->lineRange(doc_line);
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
                frame.selection_rects.push_back(LayoutRect{sx, vline.gutter_bounds.y, sw, lh});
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

    if (impl_->config.gutter_width > 0.0) {
        cmds.push_back(FillRect{
            LayoutRect{viewport.x, viewport.y, std::min(impl_->config.gutter_width, viewport.width), viewport.height},
            RenderColor{30, 32, 38, 255},
        });
    }

    for (const auto& srect : frame->selection_rects) {
        cmds.push_back(FillRect{srect, RenderColor{52, 92, 168, 160}});
    }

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

    if (frame->caret_rect.has_value()) {
        cmds.push_back(FillRect{*frame->caret_rect, RenderColor{255, 255, 255, 255}});
    }

    cmds.push_back(PopClip{});
    return cmds;
}

} // namespace graphics_ui::core
