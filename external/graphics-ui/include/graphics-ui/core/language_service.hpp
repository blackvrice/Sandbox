#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/text_document.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace graphics_ui::core {

// LSP 표준 0-based 행 / UTF-16 코드 단위 열 위치.
struct LspPosition {
    std::uint32_t line{};
    std::uint32_t character{};
    bool operator==(const LspPosition&) const = default;
};

struct LspRange {
    LspPosition start;
    LspPosition end;
    bool operator==(const LspRange&) const = default;
};

enum class DiagnosticSeverity : std::uint8_t {
    error = 1,
    warning = 2,
    information = 3,
    hint = 4,
};

struct LanguageDiagnostic {
    LspRange range;
    DiagnosticSeverity severity{DiagnosticSeverity::error};
    std::string code;
    std::string source;
    std::string message;
    bool operator==(const LanguageDiagnostic&) const = default;
};

struct VersionedDiagnostics {
    std::string uri;
    std::uint64_t revision{};
    std::vector<LanguageDiagnostic> items;
    bool operator==(const VersionedDiagnostics&) const = default;
};

struct CompletionItem {
    std::string label;
    std::string detail;
    std::string insert_text;
    std::uint32_t kind{};
    bool operator==(const CompletionItem&) const = default;
};

struct VersionedCompletionList {
    std::uint64_t request_id{};
    std::string uri;
    std::uint64_t revision{};
    std::vector<CompletionItem> items;
    bool operator==(const VersionedCompletionList&) const = default;
};

struct LanguageLocation {
    std::string uri;
    LspRange range;
    bool operator==(const LanguageLocation&) const = default;
};

struct VersionedNavigationResult {
    std::uint64_t request_id{};
    std::string uri;
    std::uint64_t revision{};
    std::vector<LanguageLocation> locations;
    bool operator==(const VersionedNavigationResult&) const = default;
};

struct VersionedHoverResult {
    std::uint64_t request_id{};
    std::string uri;
    std::uint64_t revision{};
    std::string contents;
    std::optional<LspRange> range;
    bool operator==(const VersionedHoverResult&) const = default;
};

struct LspServerInitialized {
    std::string server_name;
    bool completion_supported{};
    bool hover_supported{};
    bool definition_supported{};
    bool operator==(const LspServerInitialized&) const = default;
};

struct LspRequestError {
    std::uint64_t request_id{};
    std::int32_t code{};
    std::string message;
    bool operator==(const LspRequestError&) const = default;
};

using LspEvent = std::variant<
    LspServerInitialized,
    VersionedDiagnostics,
    VersionedCompletionList,
    VersionedHoverResult,
    VersionedNavigationResult,
    LspRequestError>;

struct LspSessionStats {
    std::size_t requests_sent{};
    std::size_t cancellations_sent{};
    std::size_t stale_replies_ignored{};
    std::size_t cancelled_replies_ignored{};
    std::size_t stale_diagnostics_ignored{};
    std::size_t pending_requests{};
    bool operator==(const LspSessionStats&) const = default;
};

enum class LspSessionState : std::uint8_t {
    created = 0,
    initializing,
    running,
    shutting_down,
    exited,
};

inline constexpr std::size_t lsp_max_frame_bytes = 16 * 1024 * 1024;

// UTF-8 바이트 오프셋 <-> LSP UTF-16 코드 단위 위치 변환.
[[nodiscard]] Result<LspPosition> utf8ByteToLspPosition(
    const TextDocument& document,
    std::size_t byte_offset);

[[nodiscard]] Result<LspPosition> utf8ByteToLspPosition(
    const TextDocumentSnapshot& snapshot,
    std::size_t byte_offset);

[[nodiscard]] Result<std::size_t> lspPositionToUtf8Byte(
    const TextDocument& document,
    LspPosition position);

[[nodiscard]] Result<std::size_t> lspPositionToUtf8Byte(
    const TextDocumentSnapshot& snapshot,
    LspPosition position);

// 버전형 진단/자동완성/탐색 결과가 현재 문서 개정과 일치하는지 검증 (불일치 시 stale_handle).
[[nodiscard]] Result<void> validateDiagnostics(
    const TextDocument& document,
    const VersionedDiagnostics& diagnostics) noexcept;

[[nodiscard]] Result<void> validateCompletion(
    const TextDocument& document,
    const VersionedCompletionList& completion) noexcept;

[[nodiscard]] Result<void> validateNavigation(
    const TextDocument& document,
    const VersionedNavigationResult& navigation) noexcept;

// LSP Content-Length 프레이밍 인코더 / 스트리밍 디코더.
[[nodiscard]] Result<std::string> encodeLspFrame(std::string_view json_payload);

class LspFrameDecoder {
public:
    [[nodiscard]] Result<std::vector<std::string>> feed(std::span<const char> bytes);
    [[nodiscard]] std::size_t bufferedBytes() const noexcept { return buffer_.size(); }
    void reset() noexcept { buffer_.clear(); }

private:
    std::string buffer_;
};

// OS·프로세스·소켓과 독립적인 버전형 LSP 클라이언트 상태 머신.
// 외부 호스트(clangd, gxml_lsp.py 등)와 바이트 스트림으로 연결되며,
// 문서 개정 변경 시 구 개정 요청 자동 취소 및 stale/취소 응답 무시를 보장한다.
class LspClientSession {
public:
    [[nodiscard]] static Result<std::unique_ptr<LspClientSession>> create();

    LspClientSession(const LspClientSession&) = delete;
    LspClientSession& operator=(const LspClientSession&) = delete;
    ~LspClientSession() noexcept;

    [[nodiscard]] LspSessionState state() const noexcept;
    [[nodiscard]] LspSessionStats stats() const noexcept;

    // LSP 생명주기.
    [[nodiscard]] Result<std::uint64_t> initialize(std::string_view root_uri, std::string_view client_name = "GraphicsUI");
    [[nodiscard]] Result<std::uint64_t> shutdown();
    [[nodiscard]] Result<void> exit();

    // 문서 동기화 (changeDocument는 해당 문서의 구 개정 미완료 요청을 자동 취소)
    [[nodiscard]] Result<void> openDocument(std::string_view uri, std::string_view language_id, const TextDocument& document);
    [[nodiscard]] Result<void> changeDocument(std::string_view uri, const TextDocument& document);
    [[nodiscard]] Result<void> closeDocument(std::string_view uri);

    // 버전 검증 요청 (expected_revision 불일치 시 stale_handle 거부)
    [[nodiscard]] Result<std::uint64_t> requestCompletion(std::string_view uri, std::uint64_t expected_revision, LspPosition position);
    [[nodiscard]] Result<std::uint64_t> requestHover(std::string_view uri, std::uint64_t expected_revision, LspPosition position);
    [[nodiscard]] Result<std::uint64_t> requestDefinition(std::string_view uri, std::uint64_t expected_revision, LspPosition position);

    // 명시적 요청 취소 ($/cancelRequest 송신 및 후속 응답 무시)
    [[nodiscard]] Result<void> cancelRequest(std::uint64_t request_id);

    // 송신 대기 LSP 프레임 추출 및 수신 바이트 공급.
    [[nodiscard]] std::string takeOutgoing();
    [[nodiscard]] Result<std::vector<LspEvent>> feedIncoming(std::span<const char> bytes);

private:
    struct Impl;
    explicit LspClientSession(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
