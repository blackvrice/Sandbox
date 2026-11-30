#pragma once

#include <graphics-ui/core/controls.hpp>
#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>
#include <graphics-ui/core/render.hpp>
#include <graphics-ui/core/text.hpp>
#include <graphics-ui/core/text_document.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

struct CodeEditorConfig {
    double line_height{20.0};
    double glyph_advance{8.0};
    double gutter_width{56.0};
    std::size_t overscan_lines{4};
    std::size_t tab_width{4};
    bool operator==(const CodeEditorConfig&) const = default;
};

struct CodeEditorSelection {
    std::size_t anchor_byte{};
    std::size_t active_byte{};

    [[nodiscard]] std::size_t start() const noexcept { return anchor_byte < active_byte ? anchor_byte : active_byte; }
    [[nodiscard]] std::size_t end() const noexcept { return anchor_byte < active_byte ? active_byte : anchor_byte; }
    [[nodiscard]] bool empty() const noexcept { return anchor_byte == active_byte; }
    bool operator==(const CodeEditorSelection&) const = default;
};

enum class CodeEditorMove : std::uint8_t {
    left = 0,
    right,
    up,
    down,
    line_start,
    line_end,
    document_start,
    document_end,
    page_up,
    page_down,
};

struct CodeEditorCompositionState {
    std::uint64_t token{};
    std::size_t anchor_byte{};
    std::string preview_utf8;
    TextSelection preview_selection{};
    std::vector<TextFeedbackSpan> feedback;
    bool operator==(const CodeEditorCompositionState&) const = default;
};

struct CodeEditorVisibleLine {
    std::size_t line_index{};
    std::size_t line_number{}; // 1-based
    std::string text;
    LayoutRect gutter_bounds;
    LayoutRect text_bounds;
    bool in_viewport{};
    bool operator==(const CodeEditorVisibleLine&) const = default;
};

struct CodeEditorViewportFrame {
    std::size_t first_visible_line{};
    std::size_t last_visible_line_exclusive{};
    std::size_t first_realized_line{};
    std::size_t last_realized_line_exclusive{};
    std::size_t total_lines{};
    std::vector<CodeEditorVisibleLine> lines;
    std::optional<LayoutRect> caret_rect;
    std::vector<LayoutRect> selection_rects;
    bool operator==(const CodeEditorViewportFrame&) const = default;
};

// OS·GPU 독립 다중 줄 코드 에디터 모델:
// TextDocument 기반 그래핌 캐럿/선택, 가시 행+overscan 전용 뷰포트 레이아웃,
// 줄 번호·스크롤, 클립보드, Undo/Redo, 격리된 IME 조합 세션 및 클리핑 DisplayList를 제공한다.
class CodeEditorModel {
public:
    [[nodiscard]] static Result<std::unique_ptr<CodeEditorModel>> create(
        std::string_view initial_utf8 = {},
        CodeEditorConfig config = {},
        TextDocumentOptions doc_options = {});

    CodeEditorModel(const CodeEditorModel&) = delete;
    CodeEditorModel& operator=(const CodeEditorModel&) = delete;
    ~CodeEditorModel() noexcept;

    [[nodiscard]] const TextDocument& document() const noexcept;
    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] CodeEditorConfig config() const noexcept;
    [[nodiscard]] CodeEditorSelection selection() const noexcept;
    [[nodiscard]] bool focused() const noexcept;
    [[nodiscard]] LayoutPoint scrollOffset() const noexcept;
    [[nodiscard]] std::optional<CodeEditorCompositionState> composition() const;

    // 포커스 (포커스 상실 시 활성 IME 조합을 문서를 변경하지 않고 자동 취소한다)
    void setFocused(bool focused) noexcept;

    // 캐럿 및 선택
    [[nodiscard]] Result<void> setSelection(std::size_t anchor_byte, std::size_t active_byte);
    [[nodiscard]] Result<void> moveCaret(
        CodeEditorMove move,
        bool extend_selection = false,
        std::size_t page_lines = 20);

    // 텍스트 편집 · 클립보드 · Undo/Redo
    [[nodiscard]] Result<void> insertText(std::string_view utf8);
    [[nodiscard]] Result<void> backspace();
    [[nodiscard]] Result<void> deleteForward();
    [[nodiscard]] Result<std::string> copy() const;
    [[nodiscard]] Result<std::string> cut();
    [[nodiscard]] Result<void> paste(std::string_view utf8);
    [[nodiscard]] Result<bool> undo();
    [[nodiscard]] Result<bool> redo();

    // IME 조합 계약 (preedit 동안 TextDocument와 Undo 이력을 오염시키지 않는다)
    [[nodiscard]] Result<std::uint64_t> beginComposition();
    [[nodiscard]] Result<void> updateComposition(
        std::uint64_t token,
        std::string_view preview_utf8,
        TextSelection preview_selection,
        std::span<const TextFeedbackSpan> feedback = {});
    [[nodiscard]] Result<void> commitComposition(std::uint64_t token, std::string_view committed_utf8);
    [[nodiscard]] Result<void> cancelComposition(std::uint64_t token) noexcept;

    // 스크롤 및 가시 행 전용 레이아웃 / 클리핑 DisplayList
    [[nodiscard]] Result<void> setScrollOffset(LayoutRect viewport, LayoutPoint offset) noexcept;
    [[nodiscard]] Result<void> ensureCaretVisible(LayoutRect viewport);
    [[nodiscard]] Result<CodeEditorViewportFrame> layoutViewport(LayoutRect viewport) const;
    [[nodiscard]] Result<std::vector<RenderCommand>> buildClippedCommands(LayoutRect viewport) const;

private:
    struct Impl;
    explicit CodeEditorModel(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
