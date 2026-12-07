#include <graphics-ui/core/official_themes.hpp>

#include <graphics-ui/core/extended_controls.hpp>

#include <algorithm>
#include <cmath>

namespace graphics_ui::core {
namespace {

RenderColor mixRgb(RenderColor a, RenderColor b, double t) noexcept {
    const double u = std::clamp(t, 0.0, 1.0);
    auto lerpByte = [u](std::uint8_t x, std::uint8_t y) noexcept -> std::uint8_t {
        return static_cast<std::uint8_t>(std::lround(x * (1.0 - u) + y * u));
    };
    return RenderColor{lerpByte(a.red, b.red), lerpByte(a.green, b.green), lerpByte(a.blue, b.blue), 255};
}

RenderColor bestOnColor(RenderColor bg) noexcept {
    const RenderColor white{255, 255, 255, 255};
    const RenderColor dark{18, 20, 26, 255};
    return (computeContrastRatio(white, bg) >= computeContrastRatio(dark, bg)) ? white : dark;
}

} // namespace

ThemeProfile makeMaterial3LightTheme() {
    ThemeProfile p{};
    p.id = "material3.light";
    p.display_name = "Material 3 Light (Inspired)";
    p.design_language = "Material3";
    p.variant = ThemeVariant::light;
    p.colors.background = {254, 247, 255, 255};
    p.colors.surface = {247, 242, 250, 255};
    p.colors.surface_elevated = {243, 237, 247, 255};
    p.colors.surface_variant = {231, 224, 236, 255};
    p.colors.primary = {103, 80, 164, 255};
    p.colors.on_primary = {255, 255, 255, 255};
    p.colors.accent = {103, 80, 164, 255};
    p.colors.border = {121, 116, 126, 255};
    p.colors.divider = {202, 196, 208, 255};
    p.colors.text_primary = {29, 27, 32, 255};
    p.colors.text_secondary = {73, 69, 79, 255};
    p.colors.text_disabled = {147, 143, 153, 255};
    p.colors.focus_ring = {103, 80, 164, 255};
    p.typography = {"Roboto", "JetBrains Mono", 28.0, 20.0, 14.0, 12.0, 400, 600};
    p.spacing = {4.0, 16.0, 8.0, 8.0, 16.0};
    p.shape = {ControlShapeStyle::elevated, 8.0, 12.0, 20.0, 1.0, 2.0, 10.0};
    p.surface_material = {MaterialKind::matte, 0.0, 1.0, 0.0, 0.0, p.colors.surface};
    p.motion = {120, 240, 380, false};
    return p;
}

ThemeProfile makeMaterial3DarkTheme() {
    ThemeProfile p = makeMaterial3LightTheme();
    p.id = "material3.dark";
    p.display_name = "Material 3 Dark (Inspired)";
    p.variant = ThemeVariant::dark;
    p.colors.background = {20, 18, 24, 255};
    p.colors.surface = {29, 27, 32, 255};
    p.colors.surface_elevated = {38, 35, 44, 255};
    p.colors.surface_variant = {73, 69, 79, 255};
    p.colors.primary = {208, 188, 255, 255};
    p.colors.on_primary = {56, 30, 114, 255};
    p.colors.accent = {208, 188, 255, 255};
    p.colors.border = {147, 143, 153, 255};
    p.colors.divider = {73, 69, 79, 255};
    p.colors.text_primary = {230, 224, 233, 255};
    p.colors.text_secondary = {202, 196, 208, 255};
    p.colors.text_disabled = {121, 116, 126, 255};
    p.colors.focus_ring = {208, 188, 255, 255};
    p.surface_material.fallback_color = p.colors.surface;
    return p;
}

ThemeProfile makeMaterial3DynamicTheme(RenderColor seed_accent, bool dark) {
    ThemeProfile p = dark ? makeMaterial3DarkTheme() : makeMaterial3LightTheme();
    p.id = dark ? "material3.dynamic.dark" : "material3.dynamic.light";
    p.display_name = dark ? "Material 3 Dynamic Dark (Inspired)" : "Material 3 Dynamic Light (Inspired)";
    const auto hsv = rgbToHsv(seed_accent);
    // Tonal Surface: seed 색상의 색조(Hue)를 저채도로 배경/표면에 반영하고 Primary 대비를 보장한다.
    if (dark) {
        const RenderColor tonal_primary = hsvToRgb(HsvColor{hsv.hue, std::min(hsv.saturation, 0.52), 0.90, 255});
        p.colors.primary = tonal_primary;
        p.colors.accent = tonal_primary;
        p.colors.focus_ring = tonal_primary;
        p.colors.on_primary = bestOnColor(tonal_primary);
        p.colors.background = mixRgb(RenderColor{16, 16, 20, 255}, seed_accent, 0.06);
        p.colors.surface = mixRgb(RenderColor{26, 26, 32, 255}, seed_accent, 0.09);
        p.colors.surface_elevated = mixRgb(RenderColor{36, 36, 44, 255}, seed_accent, 0.12);
    } else {
        const RenderColor tonal_primary = hsvToRgb(HsvColor{hsv.hue, std::max(hsv.saturation, 0.45), 0.48, 255});
        p.colors.primary = tonal_primary;
        p.colors.accent = tonal_primary;
        p.colors.focus_ring = tonal_primary;
        p.colors.on_primary = bestOnColor(tonal_primary);
        p.colors.background = mixRgb(RenderColor{252, 252, 255, 255}, seed_accent, 0.04);
        p.colors.surface = mixRgb(RenderColor{245, 245, 250, 255}, seed_accent, 0.07);
        p.colors.surface_elevated = mixRgb(RenderColor{238, 238, 246, 255}, seed_accent, 0.10);
    }
    p.surface_material.fallback_color = p.colors.surface;
    return p;
}

ThemeProfile makeFluent2LightTheme() {
    ThemeProfile p{};
    p.id = "fluent2.light";
    p.display_name = "Fluent 2 Light (Inspired)";
    p.design_language = "Fluent2";
    p.variant = ThemeVariant::light;
    p.colors.background = {243, 243, 243, 255};
    p.colors.surface = {251, 251, 251, 255};
    p.colors.surface_elevated = {255, 255, 255, 255};
    p.colors.surface_variant = {237, 237, 237, 255};
    p.colors.primary = {0, 103, 192, 255};
    p.colors.on_primary = {255, 255, 255, 255};
    p.colors.accent = {0, 103, 192, 255};
    p.colors.border = {218, 218, 218, 255};
    p.colors.divider = {229, 229, 229, 255};
    p.colors.text_primary = {26, 26, 26, 255};
    p.colors.text_secondary = {92, 92, 92, 255};
    p.colors.text_disabled = {158, 158, 158, 255};
    p.colors.focus_ring = {0, 103, 192, 255};
    p.typography = {"Segoe UI Variable", "Cascadia Code", 28.0, 20.0, 14.0, 12.0, 400, 600};
    p.spacing = {4.0, 12.0, 6.0, 8.0, 16.0};
    p.shape = {ControlShapeStyle::translucent, 4.0, 6.0, 8.0, 1.0, 2.0, 8.0};
    p.surface_material = {MaterialKind::mica_inspired, 14.0, 0.78, 0.015, 0.14, p.colors.surface};
    p.motion = {90, 180, 280, false};
    return p;
}

ThemeProfile makeFluent2DarkTheme() {
    ThemeProfile p = makeFluent2LightTheme();
    p.id = "fluent2.dark";
    p.display_name = "Fluent 2 Dark (Inspired)";
    p.variant = ThemeVariant::dark;
    p.colors.background = {32, 32, 32, 255};
    p.colors.surface = {43, 43, 43, 255};
    p.colors.surface_elevated = {54, 54, 54, 255};
    p.colors.surface_variant = {62, 62, 62, 255};
    p.colors.primary = {96, 205, 255, 255};
    p.colors.on_primary = {18, 22, 28, 255};
    p.colors.accent = {96, 205, 255, 255};
    p.colors.border = {76, 76, 76, 255};
    p.colors.divider = {60, 60, 60, 255};
    p.colors.text_primary = {255, 255, 255, 255};
    p.colors.text_secondary = {196, 196, 196, 255};
    p.colors.text_disabled = {120, 120, 120, 255};
    p.colors.focus_ring = {96, 205, 255, 255};
    p.surface_material = {MaterialKind::acrylic_inspired, 16.0, 0.68, 0.025, 0.18, p.colors.surface};
    return p;
}

ThemeProfile makeMacOsModernLightTheme() {
    ThemeProfile p{};
    p.id = "macos.modern.light";
    p.display_name = "macOS Modern Light (Inspired)";
    p.design_language = "MacOSModern";
    p.variant = ThemeVariant::light;
    p.colors.background = {236, 236, 238, 255};
    p.colors.surface = {248, 248, 250, 255};
    p.colors.surface_elevated = {255, 255, 255, 255};
    p.colors.surface_variant = {226, 226, 232, 255};
    p.colors.primary = {0, 112, 224, 255};
    p.colors.on_primary = {255, 255, 255, 255};
    p.colors.accent = {0, 112, 224, 255};
    p.colors.border = {206, 206, 212, 255};
    p.colors.divider = {218, 218, 224, 255};
    p.colors.text_primary = {28, 28, 30, 255};
    p.colors.text_secondary = {99, 99, 102, 255};
    p.colors.text_disabled = {152, 152, 157, 255};
    p.colors.focus_ring = {0, 122, 255, 255};
    p.typography = {"SF Pro Text", "SF Mono", 26.0, 18.0, 13.0, 11.0, 400, 600};
    p.spacing = {4.0, 12.0, 5.0, 6.0, 14.0};
    p.shape = {ControlShapeStyle::translucent, 5.0, 8.0, 12.0, 1.0, 2.5, 10.0};
    p.surface_material = {MaterialKind::frosted_glass, 18.0, 0.70, 0.0, 0.22, p.colors.surface};
    p.motion = {100, 200, 320, false};
    return p;
}

ThemeProfile makeMacOsModernDarkTheme() {
    ThemeProfile p = makeMacOsModernLightTheme();
    p.id = "macos.modern.dark";
    p.display_name = "macOS Modern Dark (Inspired)";
    p.variant = ThemeVariant::dark;
    p.colors.background = {30, 30, 32, 255};
    p.colors.surface = {42, 42, 46, 255};
    p.colors.surface_elevated = {54, 54, 60, 255};
    p.colors.surface_variant = {62, 62, 68, 255};
    p.colors.primary = {10, 132, 255, 255};
    p.colors.on_primary = {255, 255, 255, 255};
    p.colors.accent = {10, 132, 255, 255};
    p.colors.border = {78, 78, 84, 255};
    p.colors.divider = {64, 64, 70, 255};
    p.colors.text_primary = {242, 242, 247, 255};
    p.colors.text_secondary = {174, 174, 178, 255};
    p.colors.text_disabled = {110, 110, 116, 255};
    p.colors.focus_ring = {10, 132, 255, 255};
    p.surface_material = {MaterialKind::frosted_glass, 18.0, 0.62, 0.0, 0.26, p.colors.surface};
    return p;
}

ThemeProfile makeAdwaitaLightTheme() {
    ThemeProfile p{};
    p.id = "adwaita.light";
    p.display_name = "GNOME Adwaita Light (Inspired)";
    p.design_language = "Adwaita";
    p.variant = ThemeVariant::light;
    p.colors.background = {250, 250, 250, 255};
    p.colors.surface = {255, 255, 255, 255};
    p.colors.surface_elevated = {246, 245, 244, 255};
    p.colors.surface_variant = {235, 235, 235, 255};
    p.colors.primary = {28, 113, 216, 255};
    p.colors.on_primary = {255, 255, 255, 255};
    p.colors.accent = {28, 113, 216, 255};
    p.colors.border = {205, 203, 200, 255};
    p.colors.divider = {222, 221, 218, 255};
    p.colors.text_primary = {36, 31, 49, 255};
    p.colors.text_secondary = {94, 92, 100, 255};
    p.colors.text_disabled = {154, 153, 150, 255};
    p.colors.focus_ring = {53, 132, 228, 255};
    p.typography = {"Cantarell", "Source Code Pro", 26.0, 19.0, 14.0, 12.0, 400, 700};
    p.spacing = {6.0, 14.0, 7.0, 8.0, 18.0};
    p.shape = {ControlShapeStyle::rounded, 6.0, 8.0, 12.0, 1.0, 2.0, 6.0};
    p.surface_material = {MaterialKind::solid, 0.0, 1.0, 0.0, 0.0, p.colors.surface};
    p.motion = {100, 200, 300, false};
    return p;
}

ThemeProfile makeAdwaitaDarkTheme() {
    ThemeProfile p = makeAdwaitaLightTheme();
    p.id = "adwaita.dark";
    p.display_name = "GNOME Adwaita Dark (Inspired)";
    p.variant = ThemeVariant::dark;
    p.colors.background = {30, 30, 30, 255};
    p.colors.surface = {42, 42, 42, 255};
    p.colors.surface_elevated = {54, 54, 54, 255};
    p.colors.surface_variant = {64, 64, 64, 255};
    p.colors.primary = {53, 132, 228, 255};
    p.colors.on_primary = {255, 255, 255, 255};
    p.colors.accent = {120, 174, 237, 255};
    p.colors.border = {78, 78, 78, 255};
    p.colors.divider = {62, 62, 62, 255};
    p.colors.text_primary = {255, 255, 255, 255};
    p.colors.text_secondary = {192, 191, 188, 255};
    p.colors.text_disabled = {119, 118, 123, 255};
    p.colors.focus_ring = {120, 174, 237, 255};
    p.surface_material.fallback_color = p.colors.surface;
    return p;
}

ThemeProfile makeBreezeLightTheme() {
    ThemeProfile p{};
    p.id = "breeze.light";
    p.display_name = "KDE Breeze Light (Inspired)";
    p.design_language = "Breeze";
    p.variant = ThemeVariant::light;
    p.colors.background = {239, 240, 241, 255};
    p.colors.surface = {252, 252, 252, 255};
    p.colors.surface_elevated = {255, 255, 255, 255};
    p.colors.surface_variant = {227, 229, 231, 255};
    p.colors.primary = {29, 122, 194, 255};
    p.colors.on_primary = {255, 255, 255, 255};
    p.colors.accent = {61, 174, 233, 255};
    p.colors.border = {188, 190, 191, 255};
    p.colors.divider = {211, 214, 216, 255};
    p.colors.text_primary = {35, 38, 41, 255};
    p.colors.text_secondary = {112, 125, 138, 255};
    p.colors.text_disabled = {161, 169, 177, 255};
    p.colors.focus_ring = {61, 174, 233, 255};
    p.typography = {"Noto Sans", "Hack", 24.0, 18.0, 13.0, 11.0, 400, 600};
    p.spacing = {4.0, 10.0, 5.0, 6.0, 12.0};
    p.shape = {ControlShapeStyle::flat, 3.0, 4.0, 6.0, 1.0, 2.0, 4.0};
    p.surface_material = {MaterialKind::solid, 0.0, 1.0, 0.0, 0.0, p.colors.surface};
    p.motion = {80, 150, 240, false};
    return p;
}

ThemeProfile makeBreezeDarkTheme() {
    ThemeProfile p = makeBreezeLightTheme();
    p.id = "breeze.dark";
    p.display_name = "KDE Breeze Dark (Inspired)";
    p.variant = ThemeVariant::dark;
    p.colors.background = {27, 30, 32, 255};
    p.colors.surface = {35, 38, 41, 255};
    p.colors.surface_elevated = {49, 54, 59, 255};
    p.colors.surface_variant = {58, 64, 70, 255};
    p.colors.primary = {61, 174, 233, 255};
    p.colors.on_primary = {20, 24, 28, 255};
    p.colors.accent = {61, 174, 233, 255};
    p.colors.border = {82, 90, 98, 255};
    p.colors.divider = {64, 70, 76, 255};
    p.colors.text_primary = {239, 240, 241, 255};
    p.colors.text_secondary = {161, 169, 177, 255};
    p.colors.text_disabled = {112, 125, 138, 255};
    p.colors.focus_ring = {61, 174, 233, 255};
    p.surface_material.fallback_color = p.colors.surface;
    return p;
}

std::vector<ThemeProfile> stage2OfficialThemes() {
    return {
        makeMaterial3LightTheme(),
        makeMaterial3DarkTheme(),
        makeFluent2LightTheme(),
        makeFluent2DarkTheme(),
        makeMacOsModernLightTheme(),
        makeMacOsModernDarkTheme(),
        makeAdwaitaLightTheme(),
        makeAdwaitaDarkTheme(),
        makeBreezeLightTheme(),
        makeBreezeDarkTheme(),
    };
}

Result<void> registerStage2OfficialThemes(ThemeManager& manager) {
    for (auto& theme : stage2OfficialThemes()) {
        auto r = manager.registerTheme(std::move(theme));
        if (!r) return r;
    }
    return {};
}

static ThemeProfile makeCustomPaletteTheme(
    std::string id,
    std::string display_name,
    std::string design_language,
    ThemeVariant variant,
    RenderColor bg,
    RenderColor surface,
    RenderColor primary,
    RenderColor text,
    RenderColor border,
    ControlShapeStyle shape_style,
    double radius_med,
    ThemeMaterialSpec material) {
    ThemeProfile p = (variant == ThemeVariant::light) ? makeMaterial3LightTheme() : makeMaterial3DarkTheme();
    p.id = std::move(id);
    p.display_name = std::move(display_name);
    p.design_language = std::move(design_language);
    p.variant = variant;
    p.colors.background = bg;
    p.colors.surface = surface;
    p.colors.surface_elevated = mixRgb(surface, text, 0.05);
    p.colors.surface_variant = mixRgb(surface, bg, 0.45);
    p.colors.primary = primary;
    p.colors.on_primary = bestOnColor(primary);
    p.colors.accent = primary;
    p.colors.focus_ring = primary;
    p.colors.text_primary = text;
    p.colors.text_secondary = mixRgb(text, bg, 0.30);
    p.colors.text_disabled = mixRgb(text, bg, 0.55);
    p.colors.border = border;
    p.colors.divider = mixRgb(border, bg, 0.35);
    p.shape.control_style = shape_style;
    p.shape.radius_small = std::max(0.0, radius_med - 2.0);
    p.shape.radius_medium = radius_med;
    p.shape.radius_large = radius_med + 4.0;
    p.surface_material = material;
    p.surface_material.fallback_color = surface;
    return p;
}

std::vector<ThemeProfile> stage3OfficialThemes() {
    std::vector<ThemeProfile> out;
    out.reserve(10);

    // Aero Glass / Aero Basic
    out.push_back(makeCustomPaletteTheme(
        "aero.glass", "Aero Glass (Inspired)", "Aero", ThemeVariant::light,
        {215, 229, 245, 255}, {238, 245, 252, 255}, {26, 108, 198, 255}, {18, 28, 42, 255}, {140, 174, 212, 255},
        ControlShapeStyle::glossy, 5.0,
        ThemeMaterialSpec{MaterialKind::aero_glass, 14.0, 0.62, 0.0, 0.32, {238, 245, 252, 255}}));
    out.push_back(makeCustomPaletteTheme(
        "aero.basic", "Aero Basic (Inspired)", "Aero", ThemeVariant::light,
        {222, 232, 244, 255}, {244, 248, 252, 255}, {30, 112, 196, 255}, {20, 28, 40, 255}, {154, 178, 206, 255},
        ControlShapeStyle::rounded, 4.0,
        ThemeMaterialSpec{MaterialKind::gradient, 0.0, 1.0, 0.0, 0.12, {244, 248, 252, 255}}));

    // Aqua Classic / Aqua Brushed Metal
    out.push_back(makeCustomPaletteTheme(
        "aqua.classic", "Aqua Classic (Inspired)", "Aqua", ThemeVariant::light,
        {232, 236, 242, 255}, {248, 250, 253, 255}, {18, 106, 216, 255}, {20, 24, 30, 255}, {166, 178, 196, 255},
        ControlShapeStyle::glossy, 10.0,
        ThemeMaterialSpec{MaterialKind::glossy, 0.0, 1.0, 0.0, 0.40, {248, 250, 253, 255}}));
    out.push_back(makeCustomPaletteTheme(
        "aqua.brushed_metal", "Aqua Brushed Metal (Inspired)", "Aqua", ThemeVariant::light,
        {198, 202, 208, 255}, {216, 220, 226, 255}, {22, 96, 186, 255}, {18, 20, 24, 255}, {132, 138, 148, 255},
        ControlShapeStyle::glossy, 6.0,
        ThemeMaterialSpec{MaterialKind::metallic, 0.0, 1.0, 0.03, 0.28, {216, 220, 226, 255}}));

    // macOS Glass Light / Dark
    out.push_back(makeCustomPaletteTheme(
        "macos.glass.light", "macOS Glass Light (Inspired)", "MacOSGlass", ThemeVariant::light,
        {236, 240, 248, 255}, {248, 250, 254, 255}, {0, 114, 230, 255}, {20, 22, 28, 255}, {210, 218, 232, 255},
        ControlShapeStyle::translucent, 12.0,
        ThemeMaterialSpec{MaterialKind::liquid_glass_inspired, 20.0, 0.54, 0.01, 0.34, {248, 250, 254, 255}}));
    out.push_back(makeCustomPaletteTheme(
        "macos.glass.dark", "macOS Glass Dark (Inspired)", "MacOSGlass", ThemeVariant::dark,
        {20, 24, 32, 255}, {34, 40, 52, 255}, {46, 152, 255, 255}, {244, 247, 252, 255}, {92, 106, 128, 255},
        ControlShapeStyle::translucent, 12.0,
        ThemeMaterialSpec{MaterialKind::liquid_glass_inspired, 20.0, 0.48, 0.01, 0.36, {34, 40, 52, 255}}));

    // Metro Light / Dark (0px sharp flat typography-driven)
    auto metro_l = makeCustomPaletteTheme(
        "metro.light", "Metro Light (Inspired)", "Metro", ThemeVariant::light,
        {255, 255, 255, 255}, {244, 244, 244, 255}, {0, 114, 198, 255}, {16, 16, 16, 255}, {180, 180, 180, 255},
        ControlShapeStyle::flat, 0.0,
        ThemeMaterialSpec{MaterialKind::solid, 0.0, 1.0, 0.0, 0.0, {244, 244, 244, 255}});
    metro_l.shape.elevation_shadow_radius = 0.0;
    metro_l.typography.display_size = 34.0;
    out.push_back(std::move(metro_l));

    auto metro_d = makeCustomPaletteTheme(
        "metro.dark", "Metro Dark (Inspired)", "Metro", ThemeVariant::dark,
        {16, 16, 16, 255}, {28, 28, 28, 255}, {0, 156, 238, 255}, {248, 248, 248, 255}, {84, 84, 84, 255},
        ControlShapeStyle::flat, 0.0,
        ThemeMaterialSpec{MaterialKind::solid, 0.0, 1.0, 0.0, 0.0, {28, 28, 28, 255}});
    metro_d.shape.elevation_shadow_radius = 0.0;
    metro_d.typography.display_size = 34.0;
    out.push_back(std::move(metro_d));

    // GTK Classic / Qt Fusion
    out.push_back(makeCustomPaletteTheme(
        "gtk.classic", "GTK Classic (Inspired)", "GtkClassic", ThemeVariant::light,
        {220, 218, 213, 255}, {238, 236, 232, 255}, {44, 102, 168, 255}, {22, 22, 22, 255}, {136, 134, 128, 255},
        ControlShapeStyle::classic_bevel, 2.0,
        ThemeMaterialSpec{MaterialKind::solid, 0.0, 1.0, 0.0, 0.0, {238, 236, 232, 255}}));
    out.push_back(makeCustomPaletteTheme(
        "qt.fusion", "Qt Fusion (Inspired)", "QtFusion", ThemeVariant::light,
        {236, 236, 236, 255}, {248, 248, 248, 255}, {42, 114, 198, 255}, {24, 24, 24, 255}, {178, 178, 178, 255},
        ControlShapeStyle::rounded, 3.0,
        ThemeMaterialSpec{MaterialKind::gradient, 0.0, 1.0, 0.0, 0.06, {248, 248, 248, 255}}));

    return out;
}

Result<void> registerStage3OfficialThemes(ThemeManager& manager) {
    for (auto& theme : stage3OfficialThemes()) {
        auto r = manager.registerTheme(std::move(theme));
        if (!r) return r;
    }
    return {};
}

std::vector<ThemeProfile> stage4OfficialThemes() {
    std::vector<ThemeProfile> out;
    out.reserve(24);
    const ThemeMaterialSpec solid_l{MaterialKind::solid, 0.0, 1.0, 0.0, 0.0, {255, 255, 255, 255}};
    const ThemeMaterialSpec solid_d{MaterialKind::solid, 0.0, 1.0, 0.0, 0.0, {30, 34, 42, 255}};

    // 인기 디자인 시스템 (14종)
    out.push_back(makeCustomPaletteTheme("material2.light", "Material 2 Light", "Material2", ThemeVariant::light,
        {250, 250, 250, 255}, {255, 255, 255, 255}, {98, 0, 238, 255}, {33, 33, 33, 255}, {210, 210, 210, 255},
        ControlShapeStyle::elevated, 4.0, solid_l));
    out.push_back(makeCustomPaletteTheme("material2.dark", "Material 2 Dark", "Material2", ThemeVariant::dark,
        {18, 18, 18, 255}, {30, 30, 30, 255}, {187, 134, 252, 255}, {240, 240, 240, 255}, {72, 72, 72, 255},
        ControlShapeStyle::elevated, 4.0, solid_d));

    out.push_back(makeCustomPaletteTheme("carbon.light", "IBM Carbon Light (Inspired)", "Carbon", ThemeVariant::light,
        {255, 255, 255, 255}, {244, 244, 244, 255}, {15, 98, 254, 255}, {22, 22, 22, 255}, {198, 198, 198, 255},
        ControlShapeStyle::flat, 0.0, solid_l));
    out.push_back(makeCustomPaletteTheme("carbon.dark", "IBM Carbon Dark (Inspired)", "Carbon", ThemeVariant::dark,
        {22, 22, 22, 255}, {38, 38, 38, 255}, {69, 137, 255, 255}, {244, 244, 244, 255}, {82, 82, 82, 255},
        ControlShapeStyle::flat, 0.0, solid_d));

    out.push_back(makeCustomPaletteTheme("ant_design.light", "Ant Design Light (Inspired)", "AntDesign", ThemeVariant::light,
        {245, 245, 245, 255}, {255, 255, 255, 255}, {22, 119, 255, 255}, {28, 28, 28, 255}, {217, 217, 217, 255},
        ControlShapeStyle::rounded, 6.0, solid_l));
    out.push_back(makeCustomPaletteTheme("ant_design.dark", "Ant Design Dark (Inspired)", "AntDesign", ThemeVariant::dark,
        {20, 20, 20, 255}, {31, 31, 31, 255}, {22, 104, 220, 255}, {235, 235, 235, 255}, {66, 66, 66, 255},
        ControlShapeStyle::rounded, 6.0, solid_d));

    out.push_back(makeCustomPaletteTheme("bootstrap.light", "Bootstrap Light (Inspired)", "Bootstrap", ThemeVariant::light,
        {248, 249, 250, 255}, {255, 255, 255, 255}, {13, 110, 253, 255}, {33, 37, 41, 255}, {206, 212, 218, 255},
        ControlShapeStyle::rounded, 6.0, solid_l));
    out.push_back(makeCustomPaletteTheme("primer.light", "GitHub Primer Light (Inspired)", "Primer", ThemeVariant::light,
        {255, 255, 255, 255}, {246, 248, 250, 255}, {9, 105, 218, 255}, {31, 35, 40, 255}, {208, 215, 222, 255},
        ControlShapeStyle::rounded, 6.0, solid_l));
    out.push_back(makeCustomPaletteTheme("primer.dark", "GitHub Primer Dark (Inspired)", "Primer", ThemeVariant::dark,
        {13, 17, 23, 255}, {22, 27, 34, 255}, {47, 129, 247, 255}, {230, 237, 243, 255}, {48, 54, 61, 255},
        ControlShapeStyle::rounded, 6.0, solid_d));

    out.push_back(makeCustomPaletteTheme("shadcn.light", "Shadcn Minimal Light (Inspired)", "Shadcn", ThemeVariant::light,
        {255, 255, 255, 255}, {250, 250, 250, 255}, {24, 24, 27, 255}, {9, 9, 11, 255}, {228, 228, 231, 255},
        ControlShapeStyle::rounded, 6.0, solid_l));
    out.push_back(makeCustomPaletteTheme("shadcn.dark", "Shadcn Minimal Dark (Inspired)", "Shadcn", ThemeVariant::dark,
        {9, 9, 11, 255}, {24, 24, 27, 255}, {250, 250, 250, 255}, {250, 250, 250, 255}, {39, 39, 42, 255},
        ControlShapeStyle::rounded, 6.0, solid_d));

    out.push_back(makeCustomPaletteTheme("nord.dark", "Nord (Inspired)", "Nord", ThemeVariant::dark,
        {46, 52, 64, 255}, {59, 66, 82, 255}, {136, 192, 208, 255}, {236, 239, 244, 255}, {76, 86, 106, 255},
        ControlShapeStyle::rounded, 6.0, solid_d));
    out.push_back(makeCustomPaletteTheme("catppuccin.mocha", "Catppuccin Mocha (Inspired)", "Catppuccin", ThemeVariant::dark,
        {30, 30, 46, 255}, {49, 50, 68, 255}, {137, 180, 250, 255}, {205, 214, 244, 255}, {88, 91, 112, 255},
        ControlShapeStyle::rounded, 8.0, solid_d));
    out.push_back(makeCustomPaletteTheme("dracula.dark", "Dracula (Inspired)", "Dracula", ThemeVariant::dark,
        {40, 42, 54, 255}, {54, 57, 74, 255}, {189, 147, 249, 255}, {248, 248, 242, 255}, {98, 114, 164, 255},
        ControlShapeStyle::rounded, 6.0, solid_d));

    // 전문 애플리케이션 테마 (7종)
    out.push_back(makeCustomPaletteTheme("professional.light", "Professional Light", "Professional", ThemeVariant::light,
        {242, 244, 247, 255}, {255, 255, 255, 255}, {25, 103, 210, 255}, {24, 28, 34, 255}, {198, 204, 214, 255},
        ControlShapeStyle::flat, 3.0, solid_l));
    out.push_back(makeCustomPaletteTheme("professional.dark", "Professional Dark", "Professional", ThemeVariant::dark,
        {24, 26, 30, 255}, {34, 37, 43, 255}, {68, 147, 248, 255}, {232, 236, 242, 255}, {62, 68, 78, 255},
        ControlShapeStyle::flat, 3.0, solid_d));
    out.push_back(makeCustomPaletteTheme("visual_studio.dark", "Visual Studio Inspired", "VisualStudio", ThemeVariant::dark,
        {30, 30, 30, 255}, {37, 37, 38, 255}, {0, 122, 204, 255}, {241, 241, 241, 255}, {63, 63, 70, 255},
        ControlShapeStyle::flat, 2.0, solid_d));
    out.push_back(makeCustomPaletteTheme("jetbrains.dark", "JetBrains Inspired", "JetBrains", ThemeVariant::dark,
        {30, 31, 34, 255}, {43, 45, 48, 255}, {53, 116, 240, 255}, {223, 225, 229, 255}, {67, 69, 74, 255},
        ControlShapeStyle::rounded, 4.0, solid_d));
    out.push_back(makeCustomPaletteTheme("game_editor.dark", "Game Editor Dark", "GameEditor", ThemeVariant::dark,
        {20, 22, 26, 255}, {31, 34, 40, 255}, {235, 130, 42, 255}, {236, 238, 242, 255}, {58, 62, 72, 255},
        ControlShapeStyle::flat, 3.0, solid_d));
    out.push_back(makeCustomPaletteTheme("industrial.control", "Industrial Control", "Industrial", ThemeVariant::dark,
        {18, 24, 28, 255}, {28, 36, 42, 255}, {0, 184, 148, 255}, {238, 246, 248, 255}, {64, 82, 94, 255},
        ControlShapeStyle::flat, 2.0, solid_d));
    out.push_back(makeCustomPaletteTheme("data_analytics.light", "Data Analytics", "DataAnalytics", ThemeVariant::light,
        {247, 249, 252, 255}, {255, 255, 255, 255}, {14, 116, 144, 255}, {15, 23, 42, 255}, {203, 213, 225, 255},
        ControlShapeStyle::rounded, 4.0, solid_l));

    // 접근성·경량 특화 테마 (3종)
    auto large_text = makeMaterial3LightTheme();
    large_text.id = "accessibility.large_text";
    large_text.display_name = "Accessibility Large Text";
    large_text.typography.body_size = 18.0;
    large_text.typography.heading_size = 24.0;
    large_text.typography.caption_size = 15.0;
    large_text.spacing.control_padding_x = 18.0;
    large_text.spacing.control_padding_y = 10.0;
    out.push_back(std::move(large_text));

    auto reduced_motion = makeMaterial3DarkTheme();
    reduced_motion.id = "accessibility.reduced_motion";
    reduced_motion.display_name = "Accessibility Reduced Motion";
    reduced_motion.motion = {0, 0, 0, true};
    out.push_back(std::move(reduced_motion));

    auto low_res = makeCustomPaletteTheme("performance.low_resource", "Low Resource Desktop", "LowResource", ThemeVariant::light,
        {240, 240, 240, 255}, {252, 252, 252, 255}, {24, 96, 192, 255}, {20, 20, 20, 255}, {150, 150, 150, 255},
        ControlShapeStyle::flat, 0.0, solid_l);
    low_res.shape.elevation_shadow_radius = 0.0;
    low_res.motion = {0, 0, 0, true};
    out.push_back(std::move(low_res));

    return out;
}

Result<void> registerStage4OfficialThemes(ThemeManager& manager) {
    for (auto& theme : stage4OfficialThemes()) {
        auto r = manager.registerTheme(std::move(theme));
        if (!r) return r;
    }
    return {};
}

Result<void> registerAllOfficialThemes(ThemeManager& manager) {
    if (auto r = registerStage2OfficialThemes(manager); !r) return r;
    if (auto r = registerStage3OfficialThemes(manager); !r) return r;
    if (auto r = registerStage4OfficialThemes(manager); !r) return r;
    return {};
}

} // namespace graphics_ui::core
