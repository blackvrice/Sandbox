#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>
#include <graphics-ui/core/render.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// Markdown 블록 요소의 종류를 정의한다.
enum class MarkdownBlockKind : std::uint8_t {
    paragraph = 0,
    heading,
    code_block,
    bullet_item,
    ordered_item,
    blockquote,
    thematic_break,
};

// 인라인 스팬의 서식 플래그를 나타낸다.
enum class RichTextStyleFlags : std::uint8_t {
    none = 0,
    bold = 1,
    italic = 2,
    code = 4,
    strikethrough = 8,
    link = 16,
};

constexpr RichTextStyleFlags operator|(RichTextStyleFlags lhs, RichTextStyleFlags rhs) noexcept {
    return static_cast<RichTextStyleFlags>(static_cast<unsigned>(lhs) | static_cast<unsigned>(rhs));
}

constexpr bool hasRichTextStyle(RichTextStyleFlags value, RichTextStyleFlags mask) noexcept {
    return (static_cast<unsigned>(value) & static_cast<unsigned>(mask)) != 0;
}

// 서식이 적용된 단일 인라인 텍스트 조각이다.
struct RichTextSpan {
    std::string text;
    RichTextStyleFlags style{RichTextStyleFlags::none};
    std::string link_url;
    bool operator==(const RichTextSpan&) const = default;
};

// 파싱된 단일 Markdown 블록을 표현한다.
struct MarkdownBlock {
    MarkdownBlockKind kind{MarkdownBlockKind::paragraph};
    std::uint8_t heading_level{}; // heading일 때 1~6.
    std::uint32_t ordered_index{}; // ordered_item일 때 1부터 시작하는 번호.
    std::string language;         // code_block일 때 펜스 언어 식별자.
    std::vector<RichTextSpan> spans;
    bool operator==(const MarkdownBlock&) const = default;
};

// 파싱된 Markdown 리치텍스트 문서다.
struct RichTextDocument {
    std::vector<MarkdownBlock> blocks;
    bool operator==(const RichTextDocument&) const = default;
};

// 리치텍스트 레이아웃 및 스타일 옵션이다.
struct RichTextLayoutOptions {
    double max_width{640.0};
    double base_em_size{15.0};
    double block_spacing{10.0};
    FontId body_font{1};
    FontId code_font{2};
    RenderColor text_color{235, 238, 245, 255};
    RenderColor link_color{88, 166, 255, 255};
    RenderColor code_background{36, 41, 51, 255};
    RenderColor quote_bar_color{110, 122, 145, 255};
    RenderColor rule_color{78, 86, 102, 255};
    bool operator==(const RichTextLayoutOptions&) const = default;
};

// 클릭 가능한 링크의 배치 사각형과 대상 URL 정보다.
struct RichTextLinkRegion {
    LayoutRect bounds;
    std::string url;
    std::string label;
    bool operator==(const RichTextLinkRegion&) const = default;
};

// 레이아웃된 리치텍스트 결과(총 높이, 그리기 명령, 링크 히트 영역)다.
struct RichTextLayout {
    double content_width{};
    double content_height{};
    std::vector<DrawCommand> draws;
    std::vector<RichTextLinkRegion> links;
    bool operator==(const RichTextLayout&) const = default;
};

// UTF-8 Markdown 문자열을 구조화된 RichTextDocument로 파싱한다.
[[nodiscard]] Result<RichTextDocument> parseMarkdown(std::string_view markdown_utf8);

// 파싱된 RichTextDocument를 주어진 폭에 맞춰 배치하고 DrawCommand 목록을 생성한다.
[[nodiscard]] Result<RichTextLayout> layoutRichText(
    const RichTextDocument& document,
    const RichTextLayoutOptions& options = {});

// 좌표에 해당하는 링크 영역이 있으면 반환한다.
[[nodiscard]] std::optional<RichTextLinkRegion> hitTestRichTextLink(
    const RichTextLayout& layout,
    LayoutPoint point) noexcept;

} // namespace graphics_ui::core
