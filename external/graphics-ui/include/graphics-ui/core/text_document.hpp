#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/text.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <memory_resource>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// UTF-8 바이트 단위 반열림 구간 [begin, end).
struct TextDocumentRange {
    std::size_t begin{};
    std::size_t end{};
    bool operator==(const TextDocumentRange&) const = default;
};

// 한 행의 UTF-8 바이트 구간.
// start <= content_end <= end이며, [content_end, end)는 행 종결자(\r\n, \n, \r)이다.
struct TextDocumentLineRange {
    std::size_t start{};
    std::size_t content_end{};
    std::size_t end{};
    bool operator==(const TextDocumentLineRange&) const = default;
};

// 문서 내 특정 바이트 오프셋에 대응하는 행·열 좌표(모두 0-based).
struct TextDocumentPosition {
    std::size_t line{};
    std::size_t byte_column{};
    std::size_t scalar_column{};
    std::size_t grapheme_column{};
    bool operator==(const TextDocumentPosition&) const = default;
};

// 기존 문서 개정 좌표계의 [begin, end) 구간을 text로 치환하는 단일 편집 명세.
struct TextDocumentEdit {
    std::size_t begin{};
    std::size_t end{};
    std::string_view text;
};

// applyEdits / applyEdit 동작 옵션.
struct TextDocumentEditOptions {
    bool merge_with_previous{};
    bool require_grapheme_boundaries{};
};

// 편집/Undo/Redo 성공 시 반환되는 개정 및 변경 행 범위 정보.
struct TextDocumentEditResult {
    std::uint64_t revision{};
    std::size_t byte_length{};
    std::size_t line_count{};
    std::size_t first_changed_line{};
    std::size_t old_end_line{};
    std::size_t new_end_line{};
    bool operator==(const TextDocumentEditResult&) const = default;
};

// TextDocument 생성 옵션. memory는 TextDocument 및 파생 스냅샷보다 오래 생존해야 한다.
struct TextDocumentOptions {
    std::size_t max_undo_groups = 1024;
    std::size_t max_history_bytes = 16 * 1024 * 1024;
    std::pmr::memory_resource* memory = std::pmr::new_delete_resource();
};

// TextDocument 내부 저장소·인덱스·이력의 메모리 사용량 요약.
struct TextDocumentMemoryUsage {
    std::size_t document_bytes{};
    std::size_t original_bytes{};
    std::size_t added_bytes{};
    std::size_t added_capacity{};
    std::size_t piece_count{};
    std::size_t piece_bytes{};
    std::size_t line_index_bytes{};
    std::size_t undo_groups{};
    std::size_t redo_groups{};
    std::size_t history_bytes{};
    bool operator==(const TextDocumentMemoryUsage&) const = default;
};

// 특정 개정의 불변 읽기 전용 스냅샷.
// 내부 불변 청크를 공유하므로 이후 문서 편집·압축 후에도 안전하게 읽을 수 있다.
class TextDocumentSnapshot {
public:
    TextDocumentSnapshot() = default;

    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] std::size_t byteLength() const noexcept;
    [[nodiscard]] std::size_t lineCount() const noexcept;

    [[nodiscard]] Result<TextDocumentLineRange> lineRange(std::size_t line) const noexcept;
    [[nodiscard]] Result<std::size_t> lineAtByte(std::size_t byte_offset) const noexcept;
    [[nodiscard]] Result<std::string> readRange(std::size_t begin, std::size_t length) const;
    [[nodiscard]] Result<void> copyRange(std::size_t begin, std::span<char> output) const noexcept;
    [[nodiscard]] Result<std::string> lineText(std::size_t line, bool include_line_ending = false) const;
    [[nodiscard]] Result<std::string> fullText() const;

    // 지정 행의 UTF-8 스칼라·확장 그래핌 경계를 문서 기준 바이트 오프셋으로 반환한다.
    [[nodiscard]] Result<TextBoundaries> lineBoundaries(std::size_t line, bool include_line_ending = true) const;
    [[nodiscard]] Result<std::size_t> snapToGraphemeBoundary(std::size_t byte_offset) const;
    [[nodiscard]] Result<std::size_t> previousGraphemeBoundary(std::size_t byte_offset) const;
    [[nodiscard]] Result<std::size_t> nextGraphemeBoundary(std::size_t byte_offset) const;
    [[nodiscard]] Result<TextDocumentPosition> positionAtByte(std::size_t byte_offset) const;
    [[nodiscard]] Result<std::size_t> byteAtLineColumn(std::size_t line, std::size_t grapheme_column) const;

private:
    friend class TextDocument;
    struct State;
    explicit TextDocumentSnapshot(std::shared_ptr<const State> state) noexcept;
    std::shared_ptr<const State> state_;
};

// P13-01 선정 구조(병합 벡터 Piece Table) 기반 버전형 UTF-8 텍스트 문서.
// 단조 증가 개정 번호, stale revision 거부, 원자적 다중 편집·롤백, 행/그래핌 인덱스,
// 제한된 그룹 Undo/Redo 및 불변 스냅샷을 제공한다.
class TextDocument {
public:
    [[nodiscard]] static Result<std::unique_ptr<TextDocument>> create(
        std::string_view initial_utf8 = {},
        TextDocumentOptions options = {});

    TextDocument(const TextDocument&) = delete;
    TextDocument& operator=(const TextDocument&) = delete;
    ~TextDocument() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] std::size_t byteLength() const noexcept;
    [[nodiscard]] std::size_t lineCount() const noexcept;
    [[nodiscard]] bool canUndo() const noexcept;
    [[nodiscard]] bool canRedo() const noexcept;
    [[nodiscard]] std::size_t undoGroupDepth() const noexcept;
    [[nodiscard]] TextDocumentMemoryUsage memoryUsage() const noexcept;

    // 현재 개정의 불변 스냅샷을 반환한다. 동일 개정 내 재호출은 O(1)으로 공유된다.
    [[nodiscard]] Result<TextDocumentSnapshot> snapshot() const;

    [[nodiscard]] Result<TextDocumentLineRange> lineRange(std::size_t line) const noexcept;
    [[nodiscard]] Result<std::size_t> lineAtByte(std::size_t byte_offset) const noexcept;
    [[nodiscard]] Result<std::string> readRange(std::size_t begin, std::size_t length) const;
    [[nodiscard]] Result<void> copyRange(std::size_t begin, std::span<char> output) const noexcept;
    [[nodiscard]] Result<std::string> lineText(std::size_t line, bool include_line_ending = false) const;
    [[nodiscard]] Result<std::string> fullText() const;

    [[nodiscard]] Result<TextBoundaries> lineBoundaries(std::size_t line, bool include_line_ending = true) const;
    [[nodiscard]] Result<std::size_t> snapToGraphemeBoundary(std::size_t byte_offset) const;
    [[nodiscard]] Result<std::size_t> previousGraphemeBoundary(std::size_t byte_offset) const;
    [[nodiscard]] Result<std::size_t> nextGraphemeBoundary(std::size_t byte_offset) const;
    [[nodiscard]] Result<TextDocumentPosition> positionAtByte(std::size_t byte_offset) const;
    [[nodiscard]] Result<std::size_t> byteAtLineColumn(std::size_t line, std::size_t grapheme_column) const;

    // expected_revision이 현재 개정과 다르면 stale_handle을 반환한다.
    // 검증 실패나 메모리 부족 시 문서는 이전 상태로 완전히 보존(롤백)된다.
    [[nodiscard]] Result<TextDocumentEditResult> applyEdits(
        std::uint64_t expected_revision,
        std::span<const TextDocumentEdit> edits,
        TextDocumentEditOptions options = {});

    [[nodiscard]] Result<TextDocumentEditResult> applyEdit(
        std::uint64_t expected_revision,
        TextDocumentEdit edit,
        TextDocumentEditOptions options = {});

    // 명시적 Undo 그룹(중첩 가능). 열린 그룹 안의 편집은 한 번의 undo/redo로 묶인다.
    [[nodiscard]] Result<void> beginUndoGroup() noexcept;
    [[nodiscard]] Result<void> endUndoGroup() noexcept;
    void breakUndoGroup() noexcept;

    [[nodiscard]] Result<TextDocumentEditResult> undo(std::uint64_t expected_revision);
    [[nodiscard]] Result<TextDocumentEditResult> redo(std::uint64_t expected_revision);

    void clearHistory() noexcept;
    [[nodiscard]] Result<void> compact();

private:
    struct Impl;
    explicit TextDocument(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
