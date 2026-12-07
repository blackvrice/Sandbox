#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>
#include <graphics-ui/core/render.hpp>
#include <graphics-ui/core/theme_engine.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace graphics_ui::core {

// Control Template이 지원하는 표준 컨트롤 역할이다.
enum class TemplateControlKind : std::uint8_t {
    button = 0,
    text_box,
    check_box,
    progress_bar,
    card_panel,
    dialog_surface,
    menu_item,
    tab_item,
};

// 독립 교체 가능한 논리 아이콘 팩(Icon Pack) 정의다.
struct ThemeIconPack {
    std::string id;
    std::string display_name;
    double stroke_width{1.5};
    std::unordered_map<std::string, std::string> glyphs; // 예: "check" -> "v", "close" -> "x".
};

// 테마 구성 요소(Design Language, Color Scheme, Typography, Icon/Material/Motion Pack)의 독립 조합 명세다.
struct ThemeCompositionSpec {
    std::string composed_id;
    std::string shape_and_template_theme_id; // 형태/간격/컨트롤 템플릿 출처 테마 ID.
    std::string color_scheme_theme_id;       // 색상 팔레트 출처 테마 ID.
    std::optional<ThemeTypography> typography_override;
    std::optional<ThemeMaterialSpec> material_override;
    std::optional<ThemeMotionSpec> motion_override;
    std::string icon_pack_id{"graphics.icons.default"};
    ThemeDensity density{ThemeDensity::standard};
    EffectQuality effect_quality{EffectQuality::auto_detect};
};

// 조합된 테마의 호환성 및 WCAG 2.1 접근성 검증 결과다.
struct ThemeCompositionAudit {
    double text_on_background_contrast{};
    double text_on_surface_contrast{};
    double primary_button_contrast{};
    bool meets_wcag_aa{};
    bool meets_wcag_aaa{};
    bool compatible{};
    std::vector<std::string> warnings;
    bool operator==(const ThemeCompositionAudit&) const = default;
};

// 단일 컨트롤 템플릿 렌더링 입력 문맥이다.
struct ControlTemplateRenderContext {
    TemplateControlKind kind{TemplateControlKind::button};
    LayoutRect bounds;
    std::string label;
    std::string icon_key;
    ThemeControlState state{ThemeControlState::normal};
    bool checked{false};
    double progress_ratio{0.0}; // progress_bar일 때 0.0..1.0.
    FontId font{1};
};

// 커스텀 컨트롤 템플릿 렌더러 콜백 시그니처다.
using ControlTemplateRenderer = std::function<std::vector<DrawCommand>(
    const ThemeProfile& profile,
    const ThemeIconPack& icons,
    const ControlTemplateRenderContext& ctx,
    ThemeDensity density,
    EffectQuality quality)>;

// 조합된 테마의 색상 대비 및 호환성을 자동 검증한다.
[[nodiscard]] ThemeCompositionAudit auditThemeComposition(const ThemeProfile& profile);

// 서로 다른 테마의 형태/템플릿과 색상 팔레트·오버라이드를 독립 조합해 새 ThemeProfile을 합성한다.
[[nodiscard]] Result<ThemeProfile> composeThemeProfile(
    const ThemeManager& manager,
    const ThemeCompositionSpec& spec);

// 컨트롤 기능과 시각적 표현을 분리하는 Control Template 및 Icon Pack 레지스트리다.
class ControlTemplateRegistry {
public:
    [[nodiscard]] static Result<std::unique_ptr<ControlTemplateRegistry>> create();

    ControlTemplateRegistry(const ControlTemplateRegistry&) = delete;
    ControlTemplateRegistry& operator=(const ControlTemplateRegistry&) = delete;
    ~ControlTemplateRegistry() noexcept;

    [[nodiscard]] Result<void> registerIconPack(ThemeIconPack pack);
    [[nodiscard]] Result<ThemeIconPack> getIconPack(std::string_view pack_id) const;

    // 특정 디자인 언어 + 컨트롤 역할에 대해 커스텀 템플릿 렌더러를 오버라이드 등록한다.
    [[nodiscard]] Result<void> registerTemplateOverride(
        std::string design_language,
        TemplateControlKind kind,
        ControlTemplateRenderer renderer);

    // 현재 테마·아이콘 팩·품질 설정을 바탕으로 컨트롤의 DrawCommand 시퀀스를 생성한다.
    [[nodiscard]] Result<std::vector<DrawCommand>> renderControl(
        const ThemeProfile& profile,
        const ControlTemplateRenderContext& ctx,
        std::string_view icon_pack_id = "graphics.icons.default",
        ThemeDensity density = ThemeDensity::standard,
        EffectQuality quality = EffectQuality::auto_detect) const;

private:
    struct Impl;
    explicit ControlTemplateRegistry(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
