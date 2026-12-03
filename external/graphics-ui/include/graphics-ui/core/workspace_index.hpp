#pragma once

#include <graphics-ui/core/core.hpp>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

namespace graphics_ui::core {

/// 검색·심볼·치환 작업의 협력적 취소를 위한 스레드 안전 토큰.
class WorkspaceCancelToken {
public:
    WorkspaceCancelToken() = default;
    WorkspaceCancelToken(const WorkspaceCancelToken&) = delete;
    WorkspaceCancelToken& operator=(const WorkspaceCancelToken&) = delete;

    void cancel() noexcept { cancelled_.store(true, std::memory_order_release); }
    void reset() noexcept { cancelled_.store(false, std::memory_order_release); }
    [[nodiscard]] bool isCancelled() const noexcept { return cancelled_.load(std::memory_order_acquire); }

private:
    std::atomic<bool> cancelled_{false};
};

/// 전체 프로젝트 검색 질의 옵션.
struct WorkspaceSearchQuery {
    std::string needle;
    bool case_sensitive{true};
    bool whole_word{false};
    std::size_t max_hits{10000};
};

/// 개별 텍스트 검색 일치 위치.
struct WorkspaceSearchHit {
    std::string path;
    std::size_t line{};
    std::size_t column_utf8{};
    std::size_t byte_offset{};
    std::size_t byte_length{};
    std::string line_preview;

    bool operator==(const WorkspaceSearchHit&) const = default;
};

/// 버전 태깅된 전체 프로젝트 검색 결과.
struct WorkspaceSearchResult {
    std::uint64_t index_version{};
    bool cancelled{false};
    bool truncated{false};
    std::vector<WorkspaceSearchHit> hits;
};

/// 원자적 프로젝트 치환 결과.
struct WorkspaceReplaceResult {
    std::uint64_t new_index_version{};
    std::size_t files_modified{};
    std::size_t replacements_applied{};
    bool cancelled{false};
    std::vector<std::string> modified_paths;
};

/// 인덱싱된 프로젝트 심볼 종류.
enum class WorkspaceSymbolKind : std::uint8_t {
    type_decl,
    function_decl,
    gxml_id,
    gxml_component,
    gxml_resource,
    gcss_token,
};

/// 프로젝트 내 심볼 정의 항목.
struct WorkspaceSymbol {
    std::string name;
    WorkspaceSymbolKind kind{WorkspaceSymbolKind::type_decl};
    std::string path;
    std::size_t line{};
    std::size_t column_utf8{};

    bool operator==(const WorkspaceSymbol&) const = default;
};

/// 버전 태깅된 심볼 검색/정의 조회 결과.
struct WorkspaceSymbolResult {
    std::uint64_t index_version{};
    bool cancelled{false};
    std::vector<WorkspaceSymbol> symbols;
};

/// OS·GPU 독립 버전형 프로젝트 검색·치환·심볼 인덱스(제외 경로·취소·변경 경합 가드 포함).
class WorkspaceIndex {
public:
    static constexpr std::size_t max_indexed_files = 16384;
    static constexpr std::size_t max_file_bytes = 8 * 1024 * 1024;

    [[nodiscard]] static Result<std::unique_ptr<WorkspaceIndex>> create();

    WorkspaceIndex(const WorkspaceIndex&) = delete;
    WorkspaceIndex& operator=(const WorkspaceIndex&) = delete;
    ~WorkspaceIndex() = default;

    [[nodiscard]] std::uint64_t indexVersion() const noexcept { return index_version_; }
    [[nodiscard]] std::size_t fileCount() const noexcept { return files_.size(); }
    [[nodiscard]] const std::vector<std::string>& excludedPrefixes() const noexcept { return excluded_prefixes_; }

    /// 생성물/제외 경로 접두사를 설정한다(기존 인덱스에 속한 제외 파일도 함께 제거).
    [[nodiscard]] Result<void> setExcludedPrefixes(std::vector<std::string> prefixes);

    /// 지정 경로가 제외 경로에 해당하는지 확인한다.
    [[nodiscard]] bool isExcluded(std::string_view path) const noexcept;

    /// 파일을 인덱스에 등록하거나 갱신한다. 제외 경로이면 인덱싱하지 않고 false를 반환한다.
    [[nodiscard]] Result<bool> upsertFile(std::string_view path, std::string_view utf8_content);

    /// 파일을 인덱스에서 제거한다.
    [[nodiscard]] Result<bool> removeFile(std::string_view path);

    /// 인덱싱된 파일 내용을 조회한다.
    [[nodiscard]] Result<std::string> fileContent(std::string_view path) const;

    /// 전체 프로젝트 검색(버전 태깅 + 취소 토큰 지원).
    [[nodiscard]] Result<WorkspaceSearchResult> search(
        const WorkspaceSearchQuery& query,
        const WorkspaceCancelToken* cancel = nullptr) const;

    /// 버전 검증 + 원자적 스테이징 기반 전체 프로젝트 치환.
    /// expected_version 불일치 시 stale_handle 반환, 취소 시 인덱스 무변경.
    [[nodiscard]] Result<WorkspaceReplaceResult> applyReplace(
        std::uint64_t expected_version,
        const WorkspaceSearchQuery& query,
        std::string_view replacement,
        const WorkspaceCancelToken* cancel = nullptr);

    /// 부분 문자열 기반 프로젝트 심볼 검색(C++/GXML/GCSS).
    [[nodiscard]] Result<WorkspaceSymbolResult> findSymbols(
        std::string_view query_substring,
        const WorkspaceCancelToken* cancel = nullptr) const;

    /// 정확한 심볼 이름 기반 정의 위치 조회(Go to Definition).
    [[nodiscard]] Result<WorkspaceSymbolResult> findDefinitions(
        std::string_view symbol_name,
        const WorkspaceCancelToken* cancel = nullptr) const;

private:
    struct IndexedFile {
        std::string path;
        std::string content;
        std::vector<std::size_t> line_starts;
        std::vector<WorkspaceSymbol> symbols;
    };

    explicit WorkspaceIndex(std::thread::id owner) noexcept;

    [[nodiscard]] Result<void> checkOwner() const noexcept;
    [[nodiscard]] static std::string normalizePath(std::string_view path);
    [[nodiscard]] static std::vector<std::size_t> buildLineStarts(std::string_view text);
    [[nodiscard]] static std::vector<WorkspaceSymbol> extractSymbols(std::string_view path, std::string_view text);

    std::thread::id owner_thread_;
    std::uint64_t index_version_{0};
    std::vector<std::string> excluded_prefixes_;
    std::unordered_map<std::string, IndexedFile> files_;
};

} // namespace graphics_ui::core
