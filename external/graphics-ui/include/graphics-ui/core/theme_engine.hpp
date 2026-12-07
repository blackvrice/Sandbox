#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>
#include <graphics-ui/core/render.hpp>
#include <graphics-ui/core/resources.hpp>
#include <graphics-ui/core/style.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace graphics_ui::core {

// 테마의 밝기·접근성 변형을 정의한다.
enum class ThemeVariant : std::uint8_t {
    light = 0,
    dark,
    high_contrast_light,
    high_contrast_dark,
};

// 컨트롤 밀도 단계를 정의한다.
enum class ThemeDensity : std::uint8_t {
    compact = 0,
    standard,
    comfortable,
};

// GPU 소재 및 시각 효과 품질 단계를 정의한다.
enum class EffectQuality : std::uint8_t {
    disabled = 0,
    low,
    medium,
    high,
    ultra,
    auto_detect,
};

// 지원하는 GPU 소재 유형을 정의한다.
enum class MaterialKind : std::uint8_t {
    solid = 0,
    gradient,
    acrylic_inspired,
    mica_inspired,
    frosted_glass,
    aero_glass,
    liquid_glass_inspired,
    glossy,
    metallic,
    matte,
    transparent,
};

// 컨트롤의 시각적 표현 형태를 정의한다.
enum class ControlShapeStyle : std::uint8_t {
    flat = 0,
    elevated,
    glossy,
    rounded,
    translucent,
    classic_bevel,
};

// 컨트롤의 11종 테마 시각적 상태를 정의한다.
enum class ThemeControlState : std::uint8_t {
    normal = 0,
    hover,
    pressed,
    focused,
    disabled,
    selected,
    checked,
    indeterminate,
    error,
    warning,
    success,
};

// 시맨틱 색상 팔레트 토큰이다.
struct ThemeColorPalette {
    RenderColor background{18, 20, 26, 255};
    RenderColor surface{26, 30, 38, 255};
    RenderColor surface_elevated{35, 40, 52, 255};
    RenderColor surface_variant{44, 50, 64, 255};
    RenderColor primary{76, 146, 255, 255};
    RenderColor on_primary{255, 255, 255, 255};
    RenderColor accent{76, 146, 255, 255};
    RenderColor border{66, 74, 92, 255};
    RenderColor divider{52, 58, 74, 255};
    RenderColor text_primary{238, 241, 248, 255};
    RenderColor text_secondary{168, 176, 194, 255};
    RenderColor text_disabled{106, 114, 130, 255};
    RenderColor focus_ring{120, 182, 255, 255};
    RenderColor error{235, 87, 87, 255};
    RenderColor warning{242, 184, 75, 255};
    RenderColor success{72, 199, 142, 255};
    bool operator==(const ThemeColorPalette&) const = default;
};

// 타이포그래피 토큰이다.
struct ThemeTypography {
    std::string ui_family{"Segoe UI"};
    std::string mono_family{"Cascadia Code"};
    double display_size{26.0};
    double heading_size{18.0};
    double body_size{14.0};
    double caption_size{12.0};
    std::uint16_t regular_weight{400};
    std::uint16_t bold_weight{600};
    bool operator==(const ThemeTypography&) const = default;
};

// 간격 및 밀도 토큰이다.
struct ThemeSpacing {
    double unit{4.0};
    double control_padding_x{12.0};
    double control_padding_y{6.0};
    double item_gap{8.0};
    double section_gap{16.0};
    bool operator==(const ThemeSpacing&) const = default;
};

// 형태·모서리·테두리·그림자 토큰이다.
struct ThemeShape {
    ControlShapeStyle control_style{ControlShapeStyle::rounded};
    double radius_small{4.0};
    double radius_medium{8.0};
    double radius_large{12.0};
    double border_width{1.0};
    double focus_ring_width{2.0};
    double elevation_shadow_radius{8.0};
    bool operator==(const ThemeShape&) const = default;
};

// GPU 소재 및 효과 파라미터와 저사양 Fallback 명세다.
struct ThemeMaterialSpec {
    MaterialKind kind{MaterialKind::solid};
    double blur_radius{0.0};
    double tint_opacity{1.0};
    double noise_opacity{0.0};
    double specular_highlight{0.0};
    RenderColor fallback_color{26, 30, 38, 255};
    bool operator==(const ThemeMaterialSpec&) const = default;
};

// 모션 및 전환 시간 토큰이다.
struct ThemeMotionSpec {
    std::uint32_t short_ms{100};
    std::uint32_t medium_ms{200};
    std::uint32_t long_ms{320};
    bool reduced_motion{false};
    bool operator==(const ThemeMotionSpec&) const = default;
};

// 컨트롤 상태별 최종 해석 스타일이다.
struct ResolvedControlVisual {
    RenderColor background;
    RenderColor foreground;
    RenderColor border;
    double border_width{1.0};
    double corner_radius{6.0};
    double opacity{1.0};
    bool show_focus_ring{false};
    bool operator==(const ResolvedControlVisual&) const = default;
};

// 단일 테마의 전체 디자인 토큰·소재·상속 메타데이터다.
struct ThemeProfile {
    std::string id;               // 예: "graphics.modern.dark".
    std::string display_name;
    std::string design_language;  // 예: "GraphicsModern", "GraphicsClassic", "HighContrast".
    std::string parent_theme_id;  // 상속 기반 테마 ID(선택).
    ThemeVariant variant{ThemeVariant::dark};
    ThemeColorPalette colors;
    ThemeTypography typography;
    ThemeSpacing spacing;
    ThemeShape shape;
    ThemeMaterialSpec surface_material;
    ThemeMotionSpec motion;
    bool built_in{false};
    bool operator==(const ThemeProfile&) const = default;
};

// 운영체제·데스크톱 환경의 시스템 테마 감지 스냅샷이다.
enum class HostOsKind : std::uint8_t {
    unknown = 0,
    windows,
    linux_gnome,
    linux_kde,
    linux_other,
    macos,
};

struct SystemThemeSnapshot {
    HostOsKind os{HostOsKind::unknown};
    bool prefer_dark{true};
    bool high_contrast{false};
    bool reduced_motion{false};
    double dpi_scale{1.0};
    std::optional<RenderColor> system_accent;
    bool operator==(const SystemThemeSnapshot&) const = default;
};

// 외부 테마 패키지(manifest.json) 검증을 위한 메타데이터다.
struct ThemePackageManifest {
    std::string id;
    std::string version;
    std::string min_graphics_ui_version;
    std::string license;
    std::string parent_theme_id;
    std::vector<std::string> resource_files;
    std::uint64_t total_bytes{};
    bool requests_custom_shader{false};
    bool operator==(const ThemePackageManifest&) const = default;
};

// 테마 변경 알림 이벤트다.
struct ThemeChangeEvent {
    std::string theme_id;
    ThemeVariant variant{ThemeVariant::dark};
    ThemeDensity density{ThemeDensity::standard};
    EffectQuality effect_quality{EffectQuality::auto_detect};
    std::uint64_t revision{};
    bool operator==(const ThemeChangeEvent&) const = default;
};

// WCAG 2.1 기준 두 색상의 대비율(1.0 ~ 21.0)을 계산한다.
[[nodiscard]] double computeContrastRatio(RenderColor a, RenderColor b) noexcept;

// 품질 단계에 따라 저사양 Fallback이 적용된 최종 소재를 산출한다.
[[nodiscard]] ThemeMaterialSpec resolveEffectiveMaterial(
    const ThemeMaterialSpec& spec,
    EffectQuality quality) noexcept;

// 주어진 테마·밀도·상태에 따른 컨트롤의 시각적 속성을 계산한다.
[[nodiscard]] ResolvedControlVisual resolveControlVisual(
    const ThemeProfile& profile,
    ThemeControlState state,
    ThemeDensity density = ThemeDensity::standard) noexcept;

// 외부 테마 패키지의 경로 탈출·크기 상한·라이선스·보안 정책을 검증한다.
[[nodiscard]] Result<void> validateThemePackageManifest(
    const ThemePackageManifest& manifest,
    std::uint64_t max_package_bytes = 32u * 1024u * 1024u) noexcept;

// ThemeProfile을 기존 style.hpp ThemeDefinition 및 resources.hpp ThemeSpec으로 변환한다.
[[nodiscard]] ThemeDefinition exportToStyleThemeDefinition(
    const ThemeProfile& profile,
    ThemeDensity density = ThemeDensity::standard);
[[nodiscard]] ThemeSpec exportToResourceThemeSpec(
    const ThemeProfile& profile,
    ThemeDensity density = ThemeDensity::standard);

// 런타임 테마 전환·상속·창별 오버라이드·시스템 자동 적응을 담당하는 공통 ThemeManager다.
class ThemeManager {
public:
    using Listener = std::function<void(const ThemeChangeEvent&)>;

    [[nodiscard]] static Result<std::unique_ptr<ThemeManager>> create();

    ThemeManager(const ThemeManager&) = delete;
    ThemeManager& operator=(const ThemeManager&) = delete;
    ~ThemeManager() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] std::vector<std::string> registeredThemeIds() const;
    [[nodiscard]] bool hasTheme(std::string_view theme_id) const noexcept;
    [[nodiscard]] Result<ThemeProfile> getTheme(std::string_view theme_id) const;

    [[nodiscard]] Result<void> registerTheme(ThemeProfile profile);
    [[nodiscard]] Result<void> unregisterTheme(std::string_view theme_id);

    [[nodiscard]] Result<void> setTheme(std::string_view theme_id);
    [[nodiscard]] Result<void> setVariant(ThemeVariant variant);
    [[nodiscard]] Result<void> setAccentColor(RenderColor accent);
    [[nodiscard]] Result<void> setDensity(ThemeDensity density);
    [[nodiscard]] Result<void> setEffectQuality(EffectQuality quality);

    // 시스템 환경에 따라 적합한 테마를 선택한다(사용자 명시 테마가 있으면 우선 유지 가능).
    [[nodiscard]] Result<std::string> applySystemAdaptiveTheme(
        const SystemThemeSnapshot& snapshot,
        bool respect_user_override = true);

    // 창별 테마 오버라이드(창 ID -> 테마 ID)를 설정·해제·조회한다.
    [[nodiscard]] Result<void> setWindowThemeOverride(std::uint64_t window_id, std::string_view theme_id);
    void clearWindowThemeOverride(std::uint64_t window_id) noexcept;
    [[nodiscard]] ThemeProfile activeTheme() const;
    [[nodiscard]] ThemeProfile effectiveThemeForWindow(std::uint64_t window_id) const;
    [[nodiscard]] ThemeDensity density() const noexcept;
    [[nodiscard]] EffectQuality effectQuality() const noexcept;

    std::uint64_t addListener(Listener listener);
    void removeListener(std::uint64_t listener_id) noexcept;

private:
    struct Impl;
    explicit ThemeManager(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
