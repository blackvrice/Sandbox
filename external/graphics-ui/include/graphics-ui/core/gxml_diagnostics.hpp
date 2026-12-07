#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/gxml_advanced.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// GXML/GCSS 진단 심각도다.
enum class GxmlDiagnosticSeverity : std::uint8_t {
    info = 0,
    warning = 1,
    error = 2,
};

// Compiler/Designer/LSP가 단일 공유하는 GXML/GCSS 진단 항목이다.
struct GxmlDiagnostic {
    std::string file_path;
    std::uint32_t line{1};
    std::uint32_t column{1};
    std::string code;
    GxmlDiagnosticSeverity severity{GxmlDiagnosticSeverity::error};
    std::string message;
    std::vector<std::string> fix_suggestions;
    bool operator==(const GxmlDiagnostic&) const = default;
};

// GXML/GCSS 통합 진단 분석 결과다.
struct GxmlDiagnosticReport {
    std::optional<CompiledGxmlPackage> package;
    std::vector<GxmlDiagnostic> diagnostics;

    [[nodiscard]] bool hasErrors() const noexcept;
    [[nodiscard]] std::size_t errorCount() const noexcept;
    [[nodiscard]] std::size_t warningCount() const noexcept;
    [[nodiscard]] std::string toCompilerText() const;
    [[nodiscard]] std::string toLspDiagnosticsJson() const;
};

// GXML/GCSS 소스를 분석해 파일·행·열·코드·심각도·수정 후보를 포함한 통합 진단 리포트를 생성한다.
[[nodiscard]] GxmlDiagnosticReport analyzeGxmlGcssWithDiagnostics(
    std::string_view gxml_path,
    std::string_view gxml_text,
    std::string_view gcss_path,
    std::string_view gcss_text);

// Compiler/Designer/LSP가 단일 원본으로 공유하는 GXML/GCSS 언어 메타데이터다.
class GxmlToolingMetadata {
public:
    [[nodiscard]] static const std::vector<std::string>& standardControlTags();
    [[nodiscard]] static const std::vector<std::string>& standardControlProperties();
    [[nodiscard]] static const std::vector<std::string>& standardGcssProperties();
    [[nodiscard]] static const std::vector<std::string>& standardPseudoClasses();
    [[nodiscard]] static const std::vector<std::string>& standardThemeTokens();
    [[nodiscard]] static const std::vector<std::string>& standardTemplateParts();
    [[nodiscard]] static std::string exportMetadataJson();
};

// LSP 자동완성 후보 항목이다.
struct GxmlCompletionItem {
    std::string label;
    std::string kind;
    std::string detail;
    std::string insert_text;
    bool operator==(const GxmlCompletionItem&) const = default;
};

// LSP Hover 문서 정보다.
struct GxmlHoverInfo {
    std::string symbol;
    std::string category;
    std::string documentation;
    bool operator==(const GxmlHoverInfo&) const = default;
};

// 소스 파일 내 정의/참조 위치 정보다.
struct GxmlSourceLocation {
    std::string file_path;
    std::uint32_t line{1};
    std::uint32_t column{1};
    std::size_t start_byte{0};
    std::size_t end_byte{0};
    bool operator==(const GxmlSourceLocation&) const = default;
};

// GXML/GCSS 교차 파일 심볼 이름 변경(Rename) 결과다.
struct GxmlRenameResult {
    std::string updated_gxml;
    std::string updated_gcss;
    std::size_t edit_count{0};
};

// 공통 메타데이터 기반 LSP 자동완성, Hover, Go to Definition, Find References, Rename, Formatter 엔진이다.
class GxmlDevToolsEngine {
public:
    // 커서 컨텍스트(태그/속성/GCSS 속성/Pseudo/theme()/::part())에 맞는 자동완성 후보를 반환한다.
    [[nodiscard]] static std::vector<GxmlCompletionItem> complete(
        std::string_view source,
        bool is_gcss,
        std::size_t cursor_offset);

    // 커서 위치 심볼의 Hover 문서 정보를 반환한다.
    [[nodiscard]] static std::optional<GxmlHoverInfo> hover(
        std::string_view source,
        bool is_gcss,
        std::size_t cursor_offset);

    // 지정 심볼(id, --var, PART_*)의 정의 위치를 GXML/GCSS에서 탐색한다.
    [[nodiscard]] static std::optional<GxmlSourceLocation> goToDefinition(
        std::string_view gxml_path,
        std::string_view gxml_text,
        std::string_view gcss_path,
        std::string_view gcss_text,
        std::string_view symbol);

    // 지정 심볼의 모든 정의·참조 위치를 GXML/GCSS 양쪽에서 탐색한다.
    [[nodiscard]] static std::vector<GxmlSourceLocation> findReferences(
        std::string_view gxml_path,
        std::string_view gxml_text,
        std::string_view gcss_path,
        std::string_view gcss_text,
        std::string_view symbol);

    // 지정 심볼(id, --var, PART_*)을 GXML/GCSS 전체에서 안전하게 일괄 Rename한다.
    [[nodiscard]] static Result<GxmlRenameResult> renameSymbol(
        std::string_view gxml_text,
        std::string_view gcss_text,
        std::string_view old_symbol,
        std::string_view new_symbol);

    // GXML 소스를 주석을 보존하며 표준 들여쓰기로 포맷팅한다(멱등성 보장).
    [[nodiscard]] static Result<std::string> formatGxml(std::string_view gxml_text, std::size_t indent_spaces = 2);

    // GCSS 소스를 주석을 보존하며 표준 블록/선언 형식으로 포맷팅한다(멱등성 보장).
    [[nodiscard]] static Result<std::string> formatGcss(std::string_view gcss_text, std::size_t indent_spaces = 2);
};

} // namespace graphics_ui::core
