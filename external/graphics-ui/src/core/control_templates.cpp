#include <graphics-ui/core/control_templates.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace graphics_ui::core {
namespace {

RenderColor adjustBrightness(RenderColor c, int delta) noexcept {
    auto clampByte = [delta](std::uint8_t v) noexcept -> std::uint8_t {
        return static_cast<std::uint8_t>(std::clamp(static_cast<int>(v) + delta, 0, 255));
    };
    return RenderColor{clampByte(c.red), clampByte(c.green), clampByte(c.blue), c.alpha};
}

ThemeIconPack makeDefaultIconPack() {
    ThemeIconPack pack{};
    pack.id = "graphics.icons.default";
    pack.display_name = "GraphicsUI Default Icons";
    pack.stroke_width = 1.5;
    pack.glyphs = {
        {"check", "v"},
        {"close", "x"},
        {"chevron_down", "v"},
        {"search", "?"},
        {"folder", "[]"},
        {"file", "="},
        {"warning", "!"},
        {"error", "X"},
    };
    return pack;
}

std::string lookupIcon(const ThemeIconPack& icons, const std::string& key) {
    if (key.empty()) return {};
    auto it = icons.glyphs.find(key);
    return (it != icons.glyphs.end()) ? it->second : key;
}

std::vector<DrawCommand> renderDefaultControl(
    const ThemeProfile& profile,
    const ThemeIconPack& icons,
    const ControlTemplateRenderContext& ctx,
    ThemeDensity density,
    EffectQuality quality) {
    std::vector<DrawCommand> draws;
    const auto vis = resolveControlVisual(profile, ctx.state, density);
    const auto mat = resolveEffectiveMaterial(profile.surface_material, quality);
    const bool allow_effects = (quality != EffectQuality::disabled);
    const LayoutRect& r = ctx.bounds;

    // 1) Elevated / Glossy / ClassicBevel / Translucent / Flat 스타일별 배경·입체 효과 분기.
    if (profile.shape.control_style == ControlShapeStyle::elevated && allow_effects &&
        profile.shape.elevation_shadow_radius > 0.0) {
        draws.push_back(DropShadow{
            LayoutRect{r.x, r.y + 2.0, r.width, r.height},
            RenderColor{0, 0, 0, 96},
            profile.shape.elevation_shadow_radius,
        });
    }

    if (profile.shape.control_style == ControlShapeStyle::glossy && allow_effects) {
        draws.push_back(LinearGradient{
            r,
            adjustBrightness(vis.background, +28),
            adjustBrightness(vis.background, -18),
            GradientAxis::vertical,
        });
        // 상단 광택 하이라이트 스트립.
        draws.push_back(FillRect{
            LayoutRect{r.x + 1.0, r.y + 1.0, std::max(0.0, r.width - 2.0), std::max(1.0, r.height * 0.42)},
            RenderColor{255, 255, 255, 42},
        });
    } else if (profile.shape.control_style == ControlShapeStyle::translucent && allow_effects &&
               mat.kind != MaterialKind::solid) {
        RenderColor trans = vis.background;
        trans.alpha = static_cast<std::uint8_t>(std::lround(std::clamp(mat.tint_opacity, 0.2, 1.0) * 255.0));
        draws.push_back(FillRect{r, trans});
    } else {
        draws.push_back(FillRect{r, vis.background});
    }

    // 2) 테두리 표현: Classic Bevel은 상좌 밝음 / 하우 어두움 3D 입체 테두리.
    if (profile.shape.control_style == ControlShapeStyle::classic_bevel) {
        const RenderColor light_edge = adjustBrightness(vis.background, +55);
        const RenderColor dark_edge = adjustBrightness(vis.background, -55);
        const double bw = std::max(1.0, vis.border_width);
        draws.push_back(FillRect{LayoutRect{r.x, r.y, r.width, bw}, light_edge});
        draws.push_back(FillRect{LayoutRect{r.x, r.y, bw, r.height}, light_edge});
        draws.push_back(FillRect{LayoutRect{r.x, r.y + r.height - bw, r.width, bw}, dark_edge});
        draws.push_back(FillRect{LayoutRect{r.x + r.width - bw, r.y, bw, r.height}, dark_edge});
    } else if (vis.border_width > 0.0) {
        const double bw = vis.border_width;
        draws.push_back(FillRect{LayoutRect{r.x, r.y, r.width, bw}, vis.border});
        draws.push_back(FillRect{LayoutRect{r.x, r.y + r.height - bw, r.width, bw}, vis.border});
        draws.push_back(FillRect{LayoutRect{r.x, r.y, bw, r.height}, vis.border});
        draws.push_back(FillRect{LayoutRect{r.x + r.width - bw, r.y, bw, r.height}, vis.border});
    }

    // 3) 컨트롤 역할별 내부 요소 렌더링.
    if (ctx.kind == TemplateControlKind::progress_bar) {
        const double clamped = std::clamp(ctx.progress_ratio, 0.0, 1.0);
        draws.push_back(FillRect{
            LayoutRect{r.x + 2.0, r.y + 2.0, std::max(0.0, (r.width - 4.0) * clamped), std::max(0.0, r.height - 4.0)},
            profile.colors.primary,
        });
    } else if (ctx.kind == TemplateControlKind::check_box) {
        const double box_s = std::min(18.0, std::max(10.0, r.height - 6.0));
        const LayoutRect box_rect{r.x + 4.0, r.y + (r.height - box_s) * 0.5, box_s, box_s};
        draws.push_back(FillRect{box_rect, ctx.checked ? profile.colors.primary : profile.colors.surface_variant});
        if (ctx.checked) {
            draws.push_back(DrawText{
                box_rect, ctx.font, profile.typography.caption_size, lookupIcon(icons, "check"), profile.colors.on_primary});
        }
        if (!ctx.label.empty()) {
            draws.push_back(DrawText{
                LayoutRect{box_rect.x + box_s + 8.0, r.y + 2.0, std::max(1.0, r.width - box_s - 16.0), r.height - 4.0},
                ctx.font, profile.typography.body_size, ctx.label, vis.foreground});
        }
    } else {
        std::string composed_text;
        const std::string icon_str = lookupIcon(icons, ctx.icon_key);
        if (!icon_str.empty()) {
            composed_text.append(icon_str);
            if (!ctx.label.empty()) composed_text.push_back(' ');
        }
        composed_text.append(ctx.label);
        if (!composed_text.empty()) {
            draws.push_back(DrawText{
                LayoutRect{r.x + 8.0, r.y + 4.0, std::max(1.0, r.width - 16.0), std::max(1.0, r.height - 8.0)},
                ctx.font,
                profile.typography.body_size,
                std::move(composed_text),
                vis.foreground,
            });
        }
    }

    return draws;
}

} // namespace

ThemeCompositionAudit auditThemeComposition(const ThemeProfile& profile) {
    ThemeCompositionAudit audit{};
    audit.text_on_background_contrast = computeContrastRatio(profile.colors.text_primary, profile.colors.background);
    audit.text_on_surface_contrast = computeContrastRatio(profile.colors.text_primary, profile.colors.surface);
    audit.primary_button_contrast = computeContrastRatio(profile.colors.on_primary, profile.colors.primary);

    audit.meets_wcag_aa = (audit.text_on_background_contrast >= 4.5 &&
                           audit.text_on_surface_contrast >= 4.5 &&
                           audit.primary_button_contrast >= 3.0);
    audit.meets_wcag_aaa = (audit.text_on_background_contrast >= 7.0 &&
                            audit.text_on_surface_contrast >= 7.0 &&
                            audit.primary_button_contrast >= 4.5);

    if (audit.text_on_background_contrast < 4.5) {
        audit.warnings.push_back("text_primary on background contrast below WCAG AA (4.5:1)");
    }
    if (audit.text_on_surface_contrast < 4.5) {
        audit.warnings.push_back("text_primary on surface contrast below WCAG AA (4.5:1)");
    }
    if (audit.primary_button_contrast < 3.0) {
        audit.warnings.push_back("on_primary on primary contrast below minimum UI threshold (3.0:1)");
    }
    audit.compatible = audit.meets_wcag_aa;
    return audit;
}

Result<ThemeProfile> composeThemeProfile(
    const ThemeManager& manager,
    const ThemeCompositionSpec& spec) {
    if (spec.composed_id.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto shape_res = manager.getTheme(spec.shape_and_template_theme_id);
    if (!shape_res) return std::unexpected(shape_res.error());
    auto color_res = manager.getTheme(spec.color_scheme_theme_id);
    if (!color_res) return std::unexpected(color_res.error());

    ThemeProfile composed = shape_res.value();
    composed.id = spec.composed_id;
    composed.display_name = spec.composed_id;
    composed.built_in = false;
    composed.parent_theme_id = spec.shape_and_template_theme_id;
    composed.colors = color_res.value().colors;
    composed.variant = color_res.value().variant;
    if (spec.typography_override.has_value()) {
        composed.typography = *spec.typography_override;
    }
    if (spec.material_override.has_value()) {
        composed.surface_material = *spec.material_override;
    }
    if (spec.motion_override.has_value()) {
        composed.motion = *spec.motion_override;
    }
    composed.surface_material = resolveEffectiveMaterial(composed.surface_material, spec.effect_quality);
    return composed;
}

struct ControlTemplateRegistry::Impl {
    std::unordered_map<std::string, ThemeIconPack> icon_packs;
    std::unordered_map<std::string, ControlTemplateRenderer> overrides;

    static std::string overrideKey(std::string_view design_language, TemplateControlKind kind) {
        return std::string(design_language) + "#" + std::to_string(static_cast<unsigned>(kind));
    }
};

ControlTemplateRegistry::ControlTemplateRegistry(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
ControlTemplateRegistry::~ControlTemplateRegistry() noexcept = default;

Result<std::unique_ptr<ControlTemplateRegistry>> ControlTemplateRegistry::create() {
    auto impl = std::make_unique<Impl>();
    auto def = makeDefaultIconPack();
    impl->icon_packs.emplace(def.id, std::move(def));
    return std::unique_ptr<ControlTemplateRegistry>(new ControlTemplateRegistry(std::move(impl)));
}

Result<void> ControlTemplateRegistry::registerIconPack(ThemeIconPack pack) {
    if (pack.id.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::string id = pack.id;
    impl_->icon_packs[std::move(id)] = std::move(pack);
    return {};
}

Result<ThemeIconPack> ControlTemplateRegistry::getIconPack(std::string_view pack_id) const {
    auto it = impl_->icon_packs.find(std::string(pack_id));
    if (it == impl_->icon_packs.end()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return it->second;
}

Result<void> ControlTemplateRegistry::registerTemplateOverride(
    std::string design_language,
    TemplateControlKind kind,
    ControlTemplateRenderer renderer) {
    if (design_language.empty() || !renderer) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    impl_->overrides[Impl::overrideKey(design_language, kind)] = std::move(renderer);
    return {};
}

Result<std::vector<DrawCommand>> ControlTemplateRegistry::renderControl(
    const ThemeProfile& profile,
    const ControlTemplateRenderContext& ctx,
    std::string_view icon_pack_id,
    ThemeDensity density,
    EffectQuality quality) const {
    if (!std::isfinite(ctx.bounds.width) || !std::isfinite(ctx.bounds.height) ||
        ctx.bounds.width < 0.0 || ctx.bounds.height < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto icon_it = impl_->icon_packs.find(std::string(icon_pack_id));
    if (icon_it == impl_->icon_packs.end()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const auto ov_it = impl_->overrides.find(Impl::overrideKey(profile.design_language, ctx.kind));
    if (ov_it != impl_->overrides.end()) {
        return ov_it->second(profile, icon_it->second, ctx, density, quality);
    }
    return renderDefaultControl(profile, icon_it->second, ctx, density, quality);
}

} // namespace graphics_ui::core
