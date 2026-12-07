#include <graphics-ui/core/rich_text.hpp>

#include <graphics-ui/core/text.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

namespace graphics_ui::core {
namespace {

std::string_view trimRightCr(std::string_view line) noexcept {
    if (!line.empty() && line.back() == '\r') {
        line.remove_suffix(1);
    }
    return line;
}

std::string_view trimSpaces(std::string_view s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}

bool isThematicBreak(std::string_view line) noexcept {
    const auto trimmed = trimSpaces(line);
    if (trimmed.size() < 3) return false;
    const char ch = trimmed.front();
    if (ch != '-' && ch != '*' && ch != '_') return false;
    std::size_t count = 0;
    for (const char c : trimmed) {
        if (c == ch) ++count;
        else if (c != ' ') return false;
    }
    return count >= 3;
}

std::vector<RichTextSpan> parseInlineSpans(std::string_view text) {
    std::vector<RichTextSpan> spans;
    std::string plain;
    auto flushPlain = [&]() {
        if (!plain.empty()) {
            spans.push_back(RichTextSpan{std::move(plain), RichTextStyleFlags::none, {}});
            plain.clear();
        }
    };

    std::size_t i = 0;
    while (i < text.size()) {
        // 인라인 코드 `...`
        if (text[i] == '`') {
            const std::size_t end = text.find('`', i + 1);
            if (end != std::string_view::npos && end > i + 1) {
                flushPlain();
                spans.push_back(RichTextSpan{
                    std::string(text.substr(i + 1, end - i - 1)), RichTextStyleFlags::code, {}});
                i = end + 1;
                continue;
            }
        }
        // 굵게 **...**
        if (i + 1 < text.size() && text[i] == '*' && text[i + 1] == '*') {
            const std::size_t end = text.find("**", i + 2);
            if (end != std::string_view::npos && end > i + 2) {
                flushPlain();
                spans.push_back(RichTextSpan{
                    std::string(text.substr(i + 2, end - i - 2)), RichTextStyleFlags::bold, {}});
                i = end + 2;
                continue;
            }
        }
        // 취소선 ~~...~~
        if (i + 1 < text.size() && text[i] == '~' && text[i + 1] == '~') {
            const std::size_t end = text.find("~~", i + 2);
            if (end != std::string_view::npos && end > i + 2) {
                flushPlain();
                spans.push_back(RichTextSpan{
                    std::string(text.substr(i + 2, end - i - 2)), RichTextStyleFlags::strikethrough, {}});
                i = end + 2;
                continue;
            }
        }
        // 링크 [label](url)
        if (text[i] == '[') {
            const std::size_t close_br = text.find(']', i + 1);
            if (close_br != std::string_view::npos && close_br + 1 < text.size() && text[close_br + 1] == '(') {
                const std::size_t close_paren = text.find(')', close_br + 2);
                if (close_paren != std::string_view::npos) {
                    flushPlain();
                    spans.push_back(RichTextSpan{
                        std::string(text.substr(i + 1, close_br - i - 1)),
                        RichTextStyleFlags::link,
                        std::string(text.substr(close_br + 2, close_paren - close_br - 2)),
                    });
                    i = close_paren + 1;
                    continue;
                }
            }
        }
        // 기울임 *...*
        if (text[i] == '*') {
            const std::size_t end = text.find('*', i + 1);
            if (end != std::string_view::npos && end > i + 1) {
                flushPlain();
                spans.push_back(RichTextSpan{
                    std::string(text.substr(i + 1, end - i - 1)), RichTextStyleFlags::italic, {}});
                i = end + 1;
                continue;
            }
        }
        plain.push_back(text[i]);
        ++i;
    }
    flushPlain();
    return spans;
}

double estimateSpanWidth(std::string_view text, double em_size) noexcept {
    // ASCII는 0.56em, 멀티바이트(한글/CJK 등)는 0.96em으로 추정한다.
    double width = 0.0;
    for (std::size_t i = 0; i < text.size();) {
        const auto b = static_cast<unsigned char>(text[i]);
        if (b < 0x80u) {
            width += (b == ' ') ? em_size * 0.32 : em_size * 0.56;
            i += 1;
        } else if ((b & 0xE0u) == 0xC0u) {
            width += em_size * 0.65;
            i += 2;
        } else if ((b & 0xF0u) == 0xE0u) {
            width += em_size * 0.96;
            i += 3;
        } else {
            width += em_size * 1.1;
            i += 4;
        }
    }
    return width;
}

} // namespace

Result<RichTextDocument> parseMarkdown(std::string_view markdown_utf8) {
    if (!textBoundaries(markdown_utf8)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    RichTextDocument doc{};
    std::size_t pos = 0;
    bool in_code_fence = false;
    std::string fence_lang;
    std::string fence_body;
    std::string pending_para;

    auto flushParagraph = [&]() {
        if (!pending_para.empty()) {
            MarkdownBlock blk{};
            blk.kind = MarkdownBlockKind::paragraph;
            blk.spans = parseInlineSpans(pending_para);
            doc.blocks.push_back(std::move(blk));
            pending_para.clear();
        }
    };

    while (pos <= markdown_utf8.size()) {
        const std::size_t nl = markdown_utf8.find('\n', pos);
        const std::string_view raw_line =
            (nl == std::string_view::npos) ? markdown_utf8.substr(pos) : markdown_utf8.substr(pos, nl - pos);
        const std::string_view line = trimRightCr(raw_line);
        const bool at_end = (nl == std::string_view::npos);
        pos = at_end ? (markdown_utf8.size() + 1) : (nl + 1);

        if (in_code_fence) {
            if (trimSpaces(line).starts_with("```")) {
                MarkdownBlock blk{};
                blk.kind = MarkdownBlockKind::code_block;
                blk.language = std::move(fence_lang);
                blk.spans.push_back(RichTextSpan{std::move(fence_body), RichTextStyleFlags::code, {}});
                doc.blocks.push_back(std::move(blk));
                fence_lang.clear();
                fence_body.clear();
                in_code_fence = false;
            } else {
                if (!fence_body.empty()) fence_body.push_back('\n');
                fence_body.append(line);
            }
            continue;
        }

        const std::string_view trimmed = trimSpaces(line);
        if (trimmed.empty()) {
            flushParagraph();
            continue;
        }

        if (trimmed.starts_with("```")) {
            flushParagraph();
            in_code_fence = true;
            fence_lang = std::string(trimSpaces(trimmed.substr(3)));
            fence_body.clear();
            continue;
        }

        if (isThematicBreak(trimmed)) {
            flushParagraph();
            MarkdownBlock blk{};
            blk.kind = MarkdownBlockKind::thematic_break;
            doc.blocks.push_back(std::move(blk));
            continue;
        }

        // Heading (# ~ ######)
        if (trimmed.front() == '#') {
            std::size_t hashes = 0;
            while (hashes < trimmed.size() && hashes < 6 && trimmed[hashes] == '#') {
                ++hashes;
            }
            if (hashes < trimmed.size() && trimmed[hashes] == ' ') {
                flushParagraph();
                MarkdownBlock blk{};
                blk.kind = MarkdownBlockKind::heading;
                blk.heading_level = static_cast<std::uint8_t>(hashes);
                blk.spans = parseInlineSpans(trimSpaces(trimmed.substr(hashes + 1)));
                doc.blocks.push_back(std::move(blk));
                continue;
            }
        }

        // Blockquote (> ...)
        if (trimmed.starts_with("> ")) {
            flushParagraph();
            MarkdownBlock blk{};
            blk.kind = MarkdownBlockKind::blockquote;
            blk.spans = parseInlineSpans(trimmed.substr(2));
            doc.blocks.push_back(std::move(blk));
            continue;
        }

        // Bullet list (- ... / * ...)
        if ((trimmed.starts_with("- ") || trimmed.starts_with("* ")) && trimmed.size() > 2) {
            flushParagraph();
            MarkdownBlock blk{};
            blk.kind = MarkdownBlockKind::bullet_item;
            blk.spans = parseInlineSpans(trimmed.substr(2));
            doc.blocks.push_back(std::move(blk));
            continue;
        }

        // Ordered list (1. ...)
        {
            std::size_t digits = 0;
            while (digits < trimmed.size() && std::isdigit(static_cast<unsigned char>(trimmed[digits]))) {
                ++digits;
            }
            if (digits > 0 && digits + 1 < trimmed.size() && trimmed[digits] == '.' && trimmed[digits + 1] == ' ') {
                flushParagraph();
                std::uint32_t num = 0;
                for (std::size_t k = 0; k < digits; ++k) {
                    num = num * 10u + static_cast<std::uint32_t>(trimmed[k] - '0');
                }
                MarkdownBlock blk{};
                blk.kind = MarkdownBlockKind::ordered_item;
                blk.ordered_index = num;
                blk.spans = parseInlineSpans(trimmed.substr(digits + 2));
                doc.blocks.push_back(std::move(blk));
                continue;
            }
        }

        if (!pending_para.empty()) {
            pending_para.push_back(' ');
        }
        pending_para.append(trimmed);
    }

    if (in_code_fence) {
        MarkdownBlock blk{};
        blk.kind = MarkdownBlockKind::code_block;
        blk.language = std::move(fence_lang);
        blk.spans.push_back(RichTextSpan{std::move(fence_body), RichTextStyleFlags::code, {}});
        doc.blocks.push_back(std::move(blk));
    }
    flushParagraph();
    return std::move(doc);
}

Result<RichTextLayout> layoutRichText(
    const RichTextDocument& document,
    const RichTextLayoutOptions& options) {
    if (!std::isfinite(options.max_width) || options.max_width <= 0.0 ||
        !std::isfinite(options.base_em_size) || options.base_em_size <= 0.0 ||
        !std::isfinite(options.block_spacing) || options.block_spacing < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    RichTextLayout out{};
    out.content_width = options.max_width;
    double y = 0.0;

    for (std::size_t bi = 0; bi < document.blocks.size(); ++bi) {
        const auto& blk = document.blocks[bi];
        if (bi > 0) {
            y += options.block_spacing;
        }

        if (blk.kind == MarkdownBlockKind::thematic_break) {
            out.draws.push_back(FillRect{LayoutRect{0.0, y + 4.0, options.max_width, 2.0}, options.rule_color});
            y += 10.0;
            continue;
        }

        double em = options.base_em_size;
        double indent = 0.0;
        if (blk.kind == MarkdownBlockKind::heading) {
            const double scale = std::max(1.05, 1.95 - 0.16 * static_cast<double>(blk.heading_level));
            em = options.base_em_size * scale;
        } else if (blk.kind == MarkdownBlockKind::bullet_item || blk.kind == MarkdownBlockKind::ordered_item) {
            indent = 20.0;
        } else if (blk.kind == MarkdownBlockKind::blockquote) {
            indent = 16.0;
        }

        const double line_h = em * 1.42;

        if (blk.kind == MarkdownBlockKind::code_block) {
            const std::string_view code = blk.spans.empty() ? std::string_view{} : std::string_view{blk.spans[0].text};
            std::size_t line_count = 1;
            for (const char c : code) {
                if (c == '\n') ++line_count;
            }
            const double pad = 10.0;
            const double box_h = pad * 2.0 + static_cast<double>(line_count) * line_h;
            out.draws.push_back(FillRect{LayoutRect{0.0, y, options.max_width, box_h}, options.code_background});
            out.draws.push_back(DrawText{
                LayoutRect{pad, y + pad, std::max(1.0, options.max_width - pad * 2.0), box_h - pad * 2.0},
                options.code_font,
                options.base_em_size * 0.92,
                std::string(code),
                options.text_color,
            });
            y += box_h;
            continue;
        }

        const double block_top = y;
        double x = indent;
        if (blk.kind == MarkdownBlockKind::bullet_item) {
            out.draws.push_back(DrawText{
                LayoutRect{4.0, y, 14.0, line_h}, options.body_font, em, "-", options.text_color});
        } else if (blk.kind == MarkdownBlockKind::ordered_item) {
            out.draws.push_back(DrawText{
                LayoutRect{0.0, y, 18.0, line_h},
                options.body_font,
                em,
                std::to_string(blk.ordered_index) + ".",
                options.text_color,
            });
        }

        for (const auto& span : blk.spans) {
            const double w = std::max(4.0, estimateSpanWidth(span.text, em));
            if (x > indent && x + w > options.max_width) {
                x = indent;
                y += line_h;
            }
            const LayoutRect rect{x, y, std::min(w, std::max(1.0, options.max_width - x)), line_h};
            const bool is_code = hasRichTextStyle(span.style, RichTextStyleFlags::code);
            const bool is_link = hasRichTextStyle(span.style, RichTextStyleFlags::link);
            if (is_code) {
                out.draws.push_back(FillRect{rect, options.code_background});
            }
            out.draws.push_back(DrawText{
                rect,
                is_code ? options.code_font : options.body_font,
                em,
                span.text,
                is_link ? options.link_color : options.text_color,
            });
            if (is_link) {
                out.draws.push_back(FillRect{
                    LayoutRect{rect.x, rect.y + rect.height - 1.5, rect.width, 1.5}, options.link_color});
                out.links.push_back(RichTextLinkRegion{rect, span.link_url, span.text});
            }
            x += rect.width + 2.0;
        }
        y += line_h;

        if (blk.kind == MarkdownBlockKind::blockquote) {
            out.draws.push_back(FillRect{
                LayoutRect{2.0, block_top, 4.0, std::max(line_h, y - block_top)}, options.quote_bar_color});
        }
    }

    out.content_height = y;
    return std::move(out);
}

std::optional<RichTextLinkRegion> hitTestRichTextLink(
    const RichTextLayout& layout,
    LayoutPoint point) noexcept {
    for (const auto& link : layout.links) {
        if (point.x >= link.bounds.x && point.x <= link.bounds.x + link.bounds.width &&
            point.y >= link.bounds.y && point.y <= link.bounds.y + link.bounds.height) {
            return link;
        }
    }
    return std::nullopt;
}

} // namespace graphics_ui::core
