#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/document_ir.hpp>
#include <graphics-ui/core/gxml_advanced.hpp>
#include <graphics-ui/core/theme_engine.hpp>
#include <graphics-ui/core/theme_package.hpp>
#include <graphics-ui/core/ui_control_runtime.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace graphics_ui::core {

// 통합 Resource Compiler가 처리하는 10종 리소스 분류다.
enum class ResourceAssetKind : std::uint8_t {
    gxml = 0,
    gcss = 1,
    manifest = 2,
    control_template = 3,
    font = 4,
    icon = 5,
    image = 6,
    material = 7,
    animation = 8,
    localization = 9,
};

// 리소스 로딩 및 배포 모드다.
enum class ResourceLoadMode : std::uint8_t {
    runtime = 0,
    aot = 1,
    embedded = 2,
    external = 3,
};

// 컴파일 입력 리소스 항목이다.
struct ResourceSourceEntry {
    std::string logical_path;
    ResourceAssetKind kind{ResourceAssetKind::gxml};
    std::vector<std::uint8_t> raw_bytes;
    std::string locale;
};

// 컴파일된 단일 리소스 항목이다.
struct CompiledResourceEntry {
    std::string logical_path;
    ResourceAssetKind kind{ResourceAssetKind::gxml};
    std::string locale;
    std::uint64_t content_hash_fnv64{0};
    std::vector<std::uint8_t> raw_bytes;
    std::vector<std::uint8_t> compiled_payload;

    [[nodiscard]] bool operator==(const CompiledResourceEntry&) const noexcept = default;
};

// ResourceCompiler 컴파일 옵션이다.
struct ResourceCompileOptions {
    std::string bundle_id{"default.bundle"};
    bool strict_validation{true};
    std::uint64_t max_entry_bytes{16ULL * 1024ULL * 1024ULL};
    std::uint64_t max_total_bytes{64ULL * 1024ULL * 1024ULL};
};

// 통합 컴파일된 리소스 번들이다.
struct CompiledResourceBundle {
    std::uint32_t format_version{1};
    std::string bundle_id;
    ResourceLoadMode loaded_mode{ResourceLoadMode::runtime};
    std::uint64_t revision{1};
    std::vector<CompiledResourceEntry> entries;
    std::unordered_map<std::string, std::size_t> index_by_path;
};

// External 모드 Hot Reload 감지 결과다.
struct ResourceHotReloadReport {
    bool reloaded{false};
    std::uint64_t new_revision{0};
    std::vector<std::string> added_paths;
    std::vector<std::string> changed_paths;
    std::vector<std::string> removed_paths;
};

// 10종 리소스를 Runtime/AOT/Embedded/External 모드로 컴파일·직렬화하는 통합 컴파일러다.
class ResourceCompiler {
public:
    // 논리 경로의 안전성(상대 경로, traversal/절대 경로/NUL 거부)을 검증한다.
    [[nodiscard]] static bool validateLogicalPath(std::string_view logical_path) noexcept;

    // 논리 경로의 확장자·디렉터리 이름에서 ResourceAssetKind를 추론한다.
    [[nodiscard]] static std::optional<ResourceAssetKind> inferAssetKind(std::string_view logical_path) noexcept;

    // 바이트 시퀀스의 결정적 64-bit FNV-1a 해시를 계산한다.
    [[nodiscard]] static std::uint64_t computeFnv1a64(std::span<const std::uint8_t> bytes) noexcept;

    // 메모리 내 원본 리소스 목록을 검증·컴파일하여 Runtime 번들을 생성한다.
    [[nodiscard]] static Result<CompiledResourceBundle> compileFromSources(
        const std::vector<ResourceSourceEntry>& entries,
        const ResourceCompileOptions& options = {});

    // 번들을 이식형 Little-Endian 필드 단위 GURC v1 AOT 바이너리로 직렬화한다.
    [[nodiscard]] static Result<std::vector<std::uint8_t>> serializeAot(const CompiledResourceBundle& bundle);

    // GURC v1 AOT 바이너리를 검증·역직렬화하여 번들을 복원한다.
    [[nodiscard]] static Result<CompiledResourceBundle> deserializeAot(
        std::span<const std::uint8_t> aot_bytes,
        ResourceLoadMode target_mode = ResourceLoadMode::aot);

    // AOT 바이너리를 C++23 constexpr 바이트 배열 헤더 코드로 생성한다.
    [[nodiscard]] static Result<std::string> emitEmbeddedCppHeader(
        const CompiledResourceBundle& bundle,
        std::string_view symbol_name);

    // 실제 파일시스템 디렉터리의 리소스들을 스캔·검증·컴파일하여 External 번들을 생성한다.
    [[nodiscard]] static Result<CompiledResourceBundle> loadFromDirectory(
        std::string_view root_directory,
        const ResourceCompileOptions& options = {});
};

// Runtime/AOT/Embedded/External 4가지 모드를 단일 인터페이스로 제공하는 리소스 파이프라인이다.
class ResourcePipeline {
public:
    ResourcePipeline() = default;

    // Runtime 모드: 원본 리소스 목록에서 즉시 컴파일하여 로드한다.
    [[nodiscard]] Result<void> loadRuntime(
        const std::vector<ResourceSourceEntry>& entries,
        const ResourceCompileOptions& options = {});

    // AOT 모드: GURC v1 바이너리에서 로드한다.
    [[nodiscard]] Result<void> loadAot(std::span<const std::uint8_t> aot_bytes);

    // Embedded 모드: 바이너리에 내장된 GURC v1 바이트 스팬에서 로드한다.
    [[nodiscard]] Result<void> loadEmbedded(std::span<const std::uint8_t> embedded_bytes);

    // External 모드: 디스크 디렉터리에서 로드하고 Hot Reload 추적을 활성화한다.
    [[nodiscard]] Result<void> loadExternal(
        std::string_view root_directory,
        const ResourceCompileOptions& options = {});

    // External 모드에서 디스크 변경을 감지해 원자적으로 재컴파일한다(실패 시 기존 번들 보존).
    [[nodiscard]] Result<ResourceHotReloadReport> pollHotReload();

    // 현재 로드된 번들을 반환한다.
    [[nodiscard]] const CompiledResourceBundle& bundle() const noexcept { return bundle_; }

    // 현재 활성화된 로딩 모드를 반환한다.
    [[nodiscard]] ResourceLoadMode mode() const noexcept { return bundle_.loaded_mode; }

    // 논리 경로로 컴파일된 리소스 항목을 조회한다.
    [[nodiscard]] Result<const CompiledResourceEntry*> getEntry(std::string_view logical_path) const;

    // 텍스트 리소스 원본 문자열을 조회한다.
    [[nodiscard]] Result<std::string> getText(std::string_view logical_path) const;

    // 지정된 GXML과 선택적 GCSS 리소스를 4가지 모드 동일한 CompiledGxmlPackage로 인스턴스화한다.
    [[nodiscard]] Result<CompiledGxmlPackage> instantiateGxmlPackage(
        std::string_view gxml_logical_path,
        std::string_view gcss_logical_path = {}) const;

    // Localization 리소스에서 지정 로케일(미지정 시 기본 로케일)의 키 문자열을 조회한다.
    [[nodiscard]] Result<std::string> lookupLocalizedString(
        std::string_view key,
        std::string_view locale = {}) const;

private:
    CompiledResourceBundle bundle_{};
    std::string external_root_;
    ResourceCompileOptions external_options_{};
    std::unordered_map<std::string, std::uint64_t> external_hashes_;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> localization_tables_;

    void rebuildLocalizationIndex();
};

// 기존 및 신규 AOT 바이너리 포맷 분류다.
enum class AotFormatKind : std::uint8_t {
    unknown = 0,
    document_ir_binary = 1,
    document_ir_bytecode = 2,
    document_ir_hybrid = 3,
    gxml_guia_v1 = 4,
    theme_guit_v1 = 5,
    resource_bundle_gurc_v1 = 6,
};

// 바이트 헤더의 매직 시그니처로 AOT 바이너리 포맷을 자동 판별한다.
[[nodiscard]] AotFormatKind detectAotFormat(std::span<const std::uint8_t> bytes) noexcept;

// 기존 .guir/GUIA/.guit 포맷을 공통 AST/IR 및 통합 GURC v1으로 변환·호환하는 어댑터다.
class AotFormatMigrator {
public:
    // 기존 DocumentIr(.guir)을 공통 CompiledGxmlPackage AST/규칙으로 변환한다.
    [[nodiscard]] static Result<CompiledGxmlPackage> convertDocumentIrToGxmlPackage(const DocumentIr& ir);

    // 기존 .guir 또는 GUIBC 바이너리를 검증 후 통합 GURC v1 번들로 마이그레이션한다.
    [[nodiscard]] static Result<CompiledResourceBundle> migrateDocumentIrToGurc(
        std::span<const std::byte> guir_bytes,
        std::string_view bundle_id = "migrated.guir.bundle");

    // 기존 GUIA v1 바이너리를 검증 후 통합 GURC v1 번들로 마이그레이션한다.
    [[nodiscard]] static Result<CompiledResourceBundle> migrateGuiaToGurc(
        std::span<const std::byte> guia_bytes,
        std::string_view bundle_id = "migrated.guia.bundle");

    // 기존 .guit 테마 바이너리를 검증 후 GCSS/GXML 포함 GURC v1 번들로 마이그레이션한다.
    [[nodiscard]] static Result<CompiledResourceBundle> migrateThemeGuitToGurc(
        std::span<const std::uint8_t> guit_bytes,
        std::string_view bundle_id = "migrated.guit.bundle");
};

// Runtime 텍스트, .guir, GUIA, .guit, GURC를 단일 경로로 로드·마운트하는 통합 Factory다.
class UnifiedAotRuntimeFactory {
public:
    // Runtime GXML/GCSS, GUIA, GURC, .guir 어느 입력이든 단일 CompiledGxmlPackage로 로드한다.
    [[nodiscard]] static Result<CompiledGxmlPackage> loadPackageFromAnyAot(
        std::span<const std::uint8_t> aot_bytes,
        std::string_view gxml_logical_path = "views/main.gxml",
        std::string_view gcss_logical_path = {});

    // Runtime 텍스트와 AOT 복원 결과를 동일한 단일 Factory 경로로 UiControlHost에 마운트한다.
    [[nodiscard]] static Result<std::size_t> mountIntoHost(
        UiControlHost& host,
        const CompiledGxmlPackage& pkg);

    // .guit 또는 GURC v1 테마 바이너리를 자동 판별하여 동일한 ThemeProfile로 복원한다.
    [[nodiscard]] static Result<ThemeProfile> loadThemeFromAnyAot(
        std::span<const std::uint8_t> aot_bytes,
        const ThemeManager& base_manager);
};

} // namespace graphics_ui::core
