#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/text_document.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <memory_resource>
#include <vector>

namespace graphics_ui::core {

enum class SyntaxLanguage : std::uint8_t {
    plain_text = 0,
    cpp,
    gxml,
    gcss,
};

// 언어 중립 구문 강조 토큰 종류. 렌더러/테마는 이 열거형만 색상 토큰으로 매핑한다.
enum class SyntaxTokenKind : std::uint8_t {
    plain = 0,
    comment,
    string_literal,
    number_literal,
    keyword,
    type_name,
    identifier,
    property_name,
    tag_name,
    attribute_name,
    operator_token,
    punctuation,
    preprocessor,
    error,
};

// 행 시작 기준 UTF-8 바이트 반열림 구간 [begin, end).
// 행 상대 오프셋을 사용하므로 앞선 행 편집 시 변경되지 않은 뒷 행의 스팬을 재계산하지 않는다.
struct SyntaxSpan {
    std::size_t begin{};
    std::size_t end{};
    SyntaxTokenKind kind{};
    bool operator==(const SyntaxSpan&) const = default;
};

// 특정 개정의 단일 행 구문 강조 결과.
struct SyntaxLineSpans {
    std::uint64_t revision{};
    std::size_t line{};
    std::vector<SyntaxSpan> spans;
    bool operator==(const SyntaxLineSpans&) const = default;
};

// 전체 또는 증분 구문 동기화 결과.
struct SyntaxSyncResult {
    std::uint64_t revision{};
    std::size_t first_dirty_line{};
    std::size_t dirty_line_count{};
    std::size_t total_lines{};
    bool operator==(const SyntaxSyncResult&) const = default;
};

struct SyntaxHighlighterOptions {
    std::pmr::memory_resource* memory = std::pmr::new_delete_resource();
};

struct SyntaxMemoryUsage {
    std::uint64_t revision{};
    std::size_t line_count{};
    std::size_t total_spans{};
    std::size_t state_bytes{};
    std::size_t span_bytes{};
    bool operator==(const SyntaxMemoryUsage&) const = default;
};

// 스팬의 개정이 문서(또는 스냅샷)와 일치하고 정렬·비겹침·행 범위 내인지 검증한다.
// 개정이 불일치하면 ErrorCode::stale_handle을 반환한다.
[[nodiscard]] Result<void> validateSyntaxLineSpans(
    const TextDocument& document,
    const SyntaxLineSpans& line_spans) noexcept;

[[nodiscard]] Result<void> validateSyntaxLineSpans(
    const TextDocumentSnapshot& snapshot,
    const SyntaxLineSpans& line_spans) noexcept;

// 행 경계 상태 머신 기반 증분 구문 강조기 (C++ / GXML / GCSS / PlainText).
// TextDocument 개정에 동기화되며, stale revision 조회·갱신을 거부한다.
class SyntaxHighlighter {
public:
    [[nodiscard]] static Result<std::unique_ptr<SyntaxHighlighter>> create(
        SyntaxLanguage language,
        SyntaxHighlighterOptions options = {});

    SyntaxHighlighter(const SyntaxHighlighter&) = delete;
    SyntaxHighlighter& operator=(const SyntaxHighlighter&) = delete;
    ~SyntaxHighlighter() noexcept;

    [[nodiscard]] SyntaxLanguage language() const noexcept;
    [[nodiscard]] bool isSynced() const noexcept;
    [[nodiscard]] std::uint64_t syncedRevision() const noexcept;
    [[nodiscard]] std::size_t lineCount() const noexcept;
    [[nodiscard]] SyntaxMemoryUsage memoryUsage() const noexcept;

    // 전체 문서(또는 스냅샷)를 기준으로 구문 상태를 동기화한다.
    [[nodiscard]] Result<SyntaxSyncResult> sync(const TextDocument& document);
    [[nodiscard]] Result<SyntaxSyncResult> sync(const TextDocumentSnapshot& snapshot);

    // TextDocument 편집 결과를 받아 영향 행만 증분 재렉싱한다.
    // edit.revision != document.revision()이거나 미동기화·오래된 개정이면 stale_handle을 반환한다.
    [[nodiscard]] Result<SyntaxSyncResult> applyEdit(
        const TextDocument& document,
        const TextDocumentEditResult& edit);

    // expected_revision이 현재 동기화 개정과 다르면 stale_handle을 반환한다.
    [[nodiscard]] Result<SyntaxLineSpans> lineSpans(
        std::uint64_t expected_revision,
        std::size_t line) const;

    [[nodiscard]] Result<std::vector<SyntaxLineSpans>> rangeSpans(
        std::uint64_t expected_revision,
        std::size_t first_line,
        std::size_t count) const;

private:
    struct Impl;
    explicit SyntaxHighlighter(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
