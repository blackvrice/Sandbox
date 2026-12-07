#pragma once

#include <graphics-ui/core/control_templates.hpp>
#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/theme_engine.hpp>
#include <graphics-ui/core/theme_package.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// Theme Designer의 시맨틱 색상 편집 대상 슬롯이다.
enum class ThemeColorSlot : std::uint8_t {
    background = 0,
    surface,
    primary,
    on_primary,
    accent,
    text_primary,
    border,
};

// 기존 공식 테마 복제, 시각적 편집, GCSS 양방향 동기화, Undo/Redo, WCAG 미리보기,
// 외부 테마 패키지/AOT 내보내기를 제공하는 Theme Designer 코어 세션이다.
class ThemeDesignerSession {
public:
    [[nodiscard]] static Result<std::unique_ptr<ThemeDesignerSession>> createFromClone(
        const ThemeManager& manager,
        std::string_view source_theme_id,
        std::string new_theme_id,
        std::string new_display_name);

    ThemeDesignerSession(const ThemeDesignerSession&) = delete;
    ThemeDesignerSession& operator=(const ThemeDesignerSession&) = delete;
    ~ThemeDesignerSession() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] const ThemeProfile& currentProfile() const noexcept;
    [[nodiscard]] ThemeCompositionAudit accessibilityPreview() const;

    // 시각적 편집기 명령 (모두 Undo/Redo 스택에 기록된다).
    [[nodiscard]] Result<void> setColorSlot(ThemeColorSlot slot, RenderColor color);
    [[nodiscard]] Result<void> setTypography(ThemeTypography typography);
    [[nodiscard]] Result<void> setSpacing(ThemeSpacing spacing);
    [[nodiscard]] Result<void> setShape(ThemeShape shape);
    [[nodiscard]] Result<void> setMaterial(ThemeMaterialSpec material);
    [[nodiscard]] Result<void> setMotion(ThemeMotionSpec motion);
    [[nodiscard]] Result<void> setControlsGcss(std::string_view controls_gcss);
    [[nodiscard]] Result<void> setTemplatesGxml(std::string_view templates_gxml);
    [[nodiscard]] const std::string& controlsGcss() const noexcept;
    [[nodiscard]] const std::string& templatesGxml() const noexcept;

    // Undo / Redo 스택 제어다.
    [[nodiscard]] bool canUndo() const noexcept;
    [[nodiscard]] bool canRedo() const noexcept;
    [[nodiscard]] Result<void> undo();
    [[nodiscard]] Result<void> redo();

    // GCSS 소스 편집 <-> 시각적 편집 양방향 동기화다.
    [[nodiscard]] std::string exportTokensGcss() const;
    // 잘못된 GCSS가 입력되어도 직전 정상 테마와 리비전을 100% 보존하고 오류를 반환한다.
    [[nodiscard]] Result<void> applyTokensGcss(std::string_view gcss_source, const ThemeManager& base_manager);

    // Theme Package Builder: 배포 가능한 패키지 번들, GCSS/GXML 원본 디렉터리, .guit/.gurc AOT를 생성한다.
    [[nodiscard]] Result<ThemePackageBundle> buildPackageBundle(
        std::string version,
        std::string license_spdx,
        std::string license_text) const;
    [[nodiscard]] Result<std::vector<std::uint8_t>> buildBinaryAot() const;
    [[nodiscard]] Result<std::vector<std::uint8_t>> buildResourceBundleGurc(
        std::string version = "1.0.0",
        std::string license_spdx = "MIT") const;
    [[nodiscard]] Result<void> saveToDirectory(
        std::string_view output_directory,
        std::string version = "1.0.0",
        std::string license_spdx = "MIT",
        std::string license_text = "MIT") const;
    [[nodiscard]] Result<void> saveBinaryAotToFile(std::string_view guit_file_path) const;

private:
    struct Impl;
    explicit ThemeDesignerSession(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

// Theme Explorer 목록 항목이다.
struct ThemeExplorerEntry {
    std::string id;
    std::string display_name;
    std::string design_language;
    ThemeVariant variant{ThemeVariant::dark};
    bool built_in{false};
};

// Theme Explorer, 복제 마법사, DPI/소재/WCAG 라이브 미리보기를 제공하는 Theme Designer GUI 편집기다.
class ThemeDesignerGuiWorkspace {
public:
    ThemeDesignerGuiWorkspace() = default;

    // ThemeManager에 등록된 테마 목록을 Theme Explorer용으로 반환한다.
    [[nodiscard]] static std::vector<ThemeExplorerEntry> listAvailableThemes(const ThemeManager& manager);

    // 복제 마법사: 기존 공식 테마를 복제해 활성 편집 세션을 시작한다.
    [[nodiscard]] Result<void> cloneFromExplorer(
        const ThemeManager& manager,
        std::string_view source_theme_id,
        std::string new_theme_id,
        std::string new_display_name);

    [[nodiscard]] ThemeDesignerSession* session() noexcept { return session_.get(); }
    [[nodiscard]] const ThemeDesignerSession* session() const noexcept { return session_.get(); }

    void setPreviewDpiScale(double dpi_scale) noexcept;
    [[nodiscard]] double previewDpiScale() const noexcept { return preview_dpi_scale_; }
    void setPreviewEffectQuality(EffectQuality quality) noexcept { preview_quality_ = quality; }
    [[nodiscard]] EffectQuality previewEffectQuality() const noexcept { return preview_quality_; }

    // Theme Explorer + Live Preview(DPI/소재/WCAG 배지) + Inspector GUI를 DisplayList로 렌더링한다.
    [[nodiscard]] Result<DisplayList> renderThemeDesignerGui(
        const ThemeManager& manager,
        LayoutSize viewport,
        FontId font = FontId{1}) const;

private:
    std::unique_ptr<ThemeDesignerSession> session_;
    double preview_dpi_scale_{1.0};
    EffectQuality preview_quality_{EffectQuality::high};
};

} // namespace graphics_ui::core
