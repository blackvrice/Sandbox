#pragma once

#include <graphics-ui/core/core.hpp>

#include <compare>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace graphics_ui::core {

/// 시맨틱 버전(major.minor.patch).
struct SemVer {
    std::uint32_t major{};
    std::uint32_t minor{};
    std::uint32_t patch{};

    auto operator<=>(const SemVer&) const = default;
};

/// "major.minor.patch" 형식 문자열을 SemVer로 파싱한다.
[[nodiscard]] Result<SemVer> parseSemVer(std::string_view text);

/// 패키지 분류.
enum class PackageKind : std::uint8_t {
    project_template,
    component_library,
    ide_extension,
};

/// 패키지 신뢰 상태.
enum class PackageTrustState : std::uint8_t {
    untrusted,
    trusted_offline,
    trusted_explicit,
};

/// 오프라인 프로젝트 템플릿의 단일 파일 사양.
struct TemplateFileSpec {
    std::string relative_path;
    std::string content;

    bool operator==(const TemplateFileSpec&) const = default;
};

/// 패키지 매니페스트 사양.
struct PackageManifest {
    std::string id;
    std::string name;
    SemVer version;
    PackageKind kind{PackageKind::project_template};
    SemVer min_core_version;
    std::optional<SemVer> max_core_version;
    bool contains_native_code{false};
    std::vector<std::string> dependencies;
    std::vector<TemplateFileSpec> template_files;

    bool operator==(const PackageManifest&) const = default;
};

/// 카탈로그에 등록된 패키지 상태 레코드.
struct PackageRecord {
    PackageManifest manifest;
    PackageTrustState trust{PackageTrustState::untrusted};
    bool compatible{false};
    bool activated{false};

    bool operator==(const PackageRecord&) const = default;
};

/// OS·파일시스템 비의존 패키지 매니페스트·호환성·신뢰/활성화·오프라인 템플릿 카탈로그 모델.
/// 패키지 발견 시 절대 자동 활성화하지 않으며, 네이티브 코드는 명시적 신뢰 없이는 활성화할 수 없다.
class PackageCatalogModel {
public:
    [[nodiscard]] static Result<std::unique_ptr<PackageCatalogModel>> create(
        SemVer host_core_version = SemVer{version.major, version.minor, version.patch});

    PackageCatalogModel(const PackageCatalogModel&) = delete;
    PackageCatalogModel& operator=(const PackageCatalogModel&) = delete;
    ~PackageCatalogModel() = default;

    /// 패키지를 카탈로그에 등록한다(자동 활성화 금지; contains_native_code는 항상 untrusted로 시작).
    [[nodiscard]] Result<void> discoverPackage(
        PackageManifest manifest,
        PackageTrustState initial_trust = PackageTrustState::untrusted);

    /// 패키지에 명시적 신뢰를 부여한다(네이티브 코드 포함 패키지는 allow_native_code==true 필수).
    [[nodiscard]] Result<void> grantTrust(std::string_view package_id, bool allow_native_code);

    /// 패키지를 명시적으로 활성화한다(호환성·신뢰·의존성·순환 검증).
    [[nodiscard]] Result<void> activatePackage(std::string_view package_id);

    /// 패키지를 비활성화한다(다른 활성 패키지가 의존 중이면 busy).
    [[nodiscard]] Result<void> deactivatePackage(std::string_view package_id);

    /// 오프라인 프로젝트 템플릿을 생성한다(경로 순회 차단 및 {{PROJECT_NAME}} 치환).
    [[nodiscard]] Result<std::vector<TemplateFileSpec>> instantiateOfflineTemplate(
        std::string_view package_id,
        std::string_view project_name) const;

    [[nodiscard]] SemVer hostCoreVersion() const noexcept { return host_core_version_; }
    [[nodiscard]] const std::vector<PackageRecord>& packages() const noexcept { return packages_; }
    [[nodiscard]] const PackageRecord* findPackage(std::string_view package_id) const noexcept;
    [[nodiscard]] const std::string& lastFailureReason() const noexcept { return last_failure_reason_; }

private:
    explicit PackageCatalogModel(std::thread::id owner, SemVer host_version) noexcept
        : owner_thread_(owner), host_core_version_(host_version) {}

    [[nodiscard]] Result<void> checkOwner() const noexcept;
    [[nodiscard]] bool isCompatible(const PackageManifest& manifest) const noexcept;
    [[nodiscard]] bool hasDependencyCycle(std::string_view start_id) const;
    [[nodiscard]] PackageRecord* findPackageMut(std::string_view package_id) noexcept;

    std::thread::id owner_thread_;
    SemVer host_core_version_;
    std::vector<PackageRecord> packages_;
    std::string last_failure_reason_;
};

} // namespace graphics_ui::core
