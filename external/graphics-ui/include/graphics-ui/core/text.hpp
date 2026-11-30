#pragma once

#include <graphics-ui/core/core.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

inline constexpr std::string_view grapheme_unicode_version = "17.0.0";

struct TextBoundaries {
    std::vector<std::size_t> scalars;
    std::vector<std::size_t> graphemes;
};

// Offsets count bytes in the original UTF-8. Both lists include zero and the byte length.
// Uses default extended grapheme clusters and leaves normalization to the caller.
[[nodiscard]] Result<TextBoundaries> textBoundaries(std::string_view utf8);

// Presentation hints, not an edit or selection. The platform adapter maps
// native feedback attributes to these OS-independent flags.
enum class TextFeedbackStyle : std::uint8_t {
    none = 0, underline = 1, reverse = 2, highlight = 4,
    primary = 8, secondary = 16, tertiary = 32,
};
constexpr TextFeedbackStyle operator|(TextFeedbackStyle left, TextFeedbackStyle right) noexcept {
    return static_cast<TextFeedbackStyle>(static_cast<unsigned>(left) | static_cast<unsigned>(right));
}
constexpr bool hasTextFeedback(TextFeedbackStyle value, TextFeedbackStyle mask) noexcept {
    return (static_cast<unsigned>(value) & static_cast<unsigned>(mask)) != 0;
}
struct TextFeedbackSpan {
    std::size_t begin{}, end{}; // Half-open UTF-8 byte range.
    TextFeedbackStyle style{};
    bool operator==(const TextFeedbackSpan&) const = default;
};

// Sparse, ordered, non-overlapping nonempty ranges at UTF-8 scalar boundaries.
// Gaps have no specified feedback; unknown/zero flags are not valid spans.
[[nodiscard]] Result<void> validateTextFeedback(std::string_view utf8,
    std::span<const TextFeedbackSpan> feedback) noexcept;
// Shift preedit-relative spans into the complete projected text and expand
// them to grapheme boundaries for shaping/hit testing. Flags on a common
// grapheme combine; adjacent equal styles coalesce.
[[nodiscard]] Result<std::vector<TextFeedbackSpan>> projectTextFeedback(std::string_view projected,
    std::size_t preedit_start, std::size_t preedit_bytes, std::span<const TextFeedbackSpan> feedback);

} // namespace graphics_ui::core
