#include <graphics-ui/core/theme_engine.hpp>

#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <utility>

namespace graphics_ui::core {
namespace {

double linearizeChannel(std::uint8_t c) noexcept {
    const double s = static_cast<double>(c) / 255.0;
    return (s <= 0.03928) ? (s / 12.92) : std::pow((s + 0.055) / 1.055, 2.4);
}

double relativeLuminance(RenderColor c) noexcept {
    return 0.2126 * linearizeChannel(c.red) +
           0.7152 * linearizeChannel(c.green) +
           0.0722 * linearizeChannel(c.blue);
}

RenderColor blendColor(RenderColor base, RenderColor overlay, double t) noexcept {
    const double clamped = std::clamp(t, 0.0, 1.0);
    auto mix = [clamped](std::uint8_t a, std::uint8_t b) noexcept -> std::uint8_t {
        return static_cast<std::uint8_t>(std::lround(a * (1.0 - clamped) + b * clamped));
    };
    return RenderColor{
        mix(base.red, overlay.red),
        mix(base.green, overlay.green),
        mix(base.blue, overlay.blue),
        base.alpha,
    };
}

double densityFactor(ThemeDensity density) noexcept {
    switch (density) {
    case ThemeDensity::compact: return 0.75;
    case ThemeDensity::comfortable: return 1.25;
    case ThemeDensity::standard:
    default: return 1.0;
    }
}

ThemeProfile makeGraphicsModernDark() {
    ThemeProfile p{};
    p.id = "graphics.modern.dark";
    p.display_name = "Graphics Modern Dark";
    p.design_language = "GraphicsModern";
    p.variant = ThemeVariant::dark;
    p.built_in = true;
    p.shape.control_style = ControlShapeStyle::rounded;
    p.surface_material = ThemeMaterialSpec{MaterialKind::solid, 0.0, 1.0, 0.0, 0.0, p.colors.surface};
    return p;
}

ThemeProfile makeGraphicsModernLight() {
    ThemeProfile p{};
    p.id = "graphics.modern.light";
    p.display_name = "Graphics Modern Light";
    p.design_language = "GraphicsModern";
    p.variant = ThemeVariant::light;
    p.built_in = true;
    p.colors.background = {245, 247, 250, 255};
    p.colors.surface = {255, 255, 255, 255};
    p.colors.surface_elevated = {250, 251, 254, 255};
    p.colors.surface_variant = {234, 238, 245, 255};
    p.colors.primary = {24, 100, 212, 255};
    p.colors.on_primary = {255, 255, 255, 255};
    p.colors.accent = {24, 100, 212, 255};
    p.colors.border = {202, 210, 224, 255};
    p.colors.divider = {222, 228, 238, 255};
    p.colors.text_primary = {22, 26, 34, 255};
    p.colors.text_secondary = {82, 92, 110, 255};
    p.colors.text_disabled = {144, 152, 168, 255};
    p.colors.focus_ring = {24, 100, 212, 255};
    p.shape.control_style = ControlShapeStyle::rounded;
    p.surface_material = ThemeMaterialSpec{MaterialKind::solid, 0.0, 1.0, 0.0, 0.0, p.colors.surface};
    return p;
}

ThemeProfile makeGraphicsClassicLight() {
    ThemeProfile p = makeGraphicsModernLight();
    p.id = "graphics.classic.light";
    p.display_name = "Graphics Classic Light";
    p.design_language = "GraphicsClassic";
    p.colors.background = {224, 224, 224, 255};
    p.colors.surface = {240, 240, 240, 255};
    p.colors.surface_elevated = {248, 248, 248, 255};
    p.colors.border = {120, 120, 120, 255};
    p.shape.control_style = ControlShapeStyle::classic_bevel;
    p.shape.radius_small = 0.0;
    p.shape.radius_medium = 0.0;
    p.shape.radius_large = 2.0;
    p.shape.elevation_shadow_radius = 0.0;
    p.spacing.control_padding_x = 8.0;
    p.spacing.control_padding_y = 4.0;
    p.surface_material.fallback_color = p.colors.surface;
    return p;
}

ThemeProfile makeGraphicsClassicDark() {
    ThemeProfile p = makeGraphicsModernDark();
    p.id = "graphics.classic.dark";
    p.display_name = "Graphics Classic Dark";
    p.design_language = "GraphicsClassic";
    p.colors.background = {30, 30, 30, 255};
    p.colors.surface = {42, 42, 42, 255};
    p.colors.border = {110, 110, 110, 255};
    p.shape.control_style = ControlShapeStyle::classic_bevel;
    p.shape.radius_small = 0.0;
    p.shape.radius_medium = 0.0;
    p.shape.radius_large = 2.0;
    p.shape.elevation_shadow_radius = 0.0;
    p.spacing.control_padding_x = 8.0;
    p.spacing.control_padding_y = 4.0;
    p.surface_material.fallback_color = p.colors.surface;
    return p;
}

ThemeProfile makeHighContrastDark() {
    ThemeProfile p = makeGraphicsModernDark();
    p.id = "graphics.high_contrast.dark";
    p.display_name = "High Contrast Dark";
    p.design_language = "HighContrast";
    p.variant = ThemeVariant::high_contrast_dark;
    p.colors.background = {0, 0, 0, 255};
    p.colors.surface = {0, 0, 0, 255};
    p.colors.surface_elevated = {16, 16, 16, 255};
    p.colors.primary = {255, 232, 0, 255};
    p.colors.on_primary = {0, 0, 0, 255};
    p.colors.accent = {0, 240, 255, 255};
    p.colors.border = {255, 255, 255, 255};
    p.colors.text_primary = {255, 255, 255, 255};
    p.colors.text_secondary = {230, 230, 230, 255};
    p.colors.focus_ring = {255, 232, 0, 255};
    p.shape.control_style = ControlShapeStyle::flat;
    p.shape.border_width = 2.0;
    p.shape.focus_ring_width = 3.0;
    p.shape.elevation_shadow_radius = 0.0;
    p.motion.reduced_motion = true;
    p.surface_material = ThemeMaterialSpec{MaterialKind::solid, 0.0, 1.0, 0.0, 0.0, p.colors.surface};
    return p;
}

ThemeProfile makeHighContrastLight() {
    ThemeProfile p = makeGraphicsModernLight();
    p.id = "graphics.high_contrast.light";
    p.display_name = "High Contrast Light";
    p.design_language = "HighContrast";
    p.variant = ThemeVariant::high_contrast_light;
    p.colors.background = {255, 255, 255, 255};
    p.colors.surface = {255, 255, 255, 255};
    p.colors.surface_elevated = {245, 245, 245, 255};
    p.colors.primary = {0, 0, 180, 255};
    p.colors.on_primary = {255, 255, 255, 255};
    p.colors.accent = {0, 0, 180, 255};
    p.colors.border = {0, 0, 0, 255};
    p.colors.text_primary = {0, 0, 0, 255};
    p.colors.text_secondary = {24, 24, 24, 255};
    p.colors.focus_ring = {0, 0, 180, 255};
    p.shape.control_style = ControlShapeStyle::flat;
    p.shape.border_width = 2.0;
    p.shape.focus_ring_width = 3.0;
    p.shape.elevation_shadow_radius = 0.0;
    p.motion.reduced_motion = true;
    p.surface_material = ThemeMaterialSpec{MaterialKind::solid, 0.0, 1.0, 0.0, 0.0, p.colors.surface};
    return p;
}

bool isSafeRelativePath(std::string_view rel) noexcept {
    if (rel.empty() || rel.front() == '/' || rel.front() == '\\') {
        return false;
    }
    if (rel.find("..") != std::string_view::npos || rel.find(':') != std::string_view::npos) {
        return false;
    }
    return true;
}

} // namespace

double computeContrastRatio(RenderColor a, RenderColor b) noexcept {
    const double la = relativeLuminance(a);
    const double lb = relativeLuminance(b);
    const double lighter = std::max(la, lb);
    const double darker = std::min(la, lb);
    return (lighter + 0.05) / (darker + 0.05);
}

ThemeMaterialSpec resolveEffectiveMaterial(const ThemeMaterialSpec& spec, EffectQuality quality) noexcept {
    if (quality == EffectQuality::disabled) {
        ThemeMaterialSpec fallback = spec;
        fallback.kind = MaterialKind::solid;
        fallback.blur_radius = 0.0;
        fallback.tint_opacity = 1.0;
        fallback.noise_opacity = 0.0;
        fallback.specular_highlight = 0.0;
        return fallback;
    }
    if (quality == EffectQuality::low) {
        ThemeMaterialSpec low = spec;
        if (low.kind == MaterialKind::acrylic_inspired || low.kind == MaterialKind::mica_inspired ||
            low.kind == MaterialKind::frosted_glass || low.kind == MaterialKind::aero_glass ||
            low.kind == MaterialKind::liquid_glass_inspired) {
            low.kind = MaterialKind::solid;
            low.blur_radius = 0.0;
            low.noise_opacity = 0.0;
            low.specular_highlight = 0.0;
            low.tint_opacity = 1.0;
        }
        return low;
    }
    if (quality == EffectQuality::medium) {
        ThemeMaterialSpec med = spec;
        med.blur_radius = std::min(med.blur_radius, 12.0);
        med.noise_opacity = 0.0;
        return med;
    }
    return spec;
}

ResolvedControlVisual resolveControlVisual(
    const ThemeProfile& profile,
    ThemeControlState state,
    ThemeDensity density) noexcept {
    ResolvedControlVisual out{};
    out.background = profile.colors.surface;
    out.foreground = profile.colors.text_primary;
    out.border = profile.colors.border;
    out.border_width = profile.shape.border_width;
    out.corner_radius = profile.shape.radius_medium * densityFactor(density);
    out.opacity = 1.0;

    switch (state) {
    case ThemeControlState::hover:
        out.background = blendColor(profile.colors.surface, profile.colors.accent, 0.14);
        out.border = profile.colors.accent;
        break;
    case ThemeControlState::pressed:
        out.background = blendColor(profile.colors.surface, profile.colors.accent, 0.28);
        out.border = profile.colors.primary;
        break;
    case ThemeControlState::focused:
        out.border = profile.colors.focus_ring;
        out.border_width = profile.shape.focus_ring_width;
        out.show_focus_ring = true;
        break;
    case ThemeControlState::disabled:
        out.foreground = profile.colors.text_disabled;
        out.opacity = 0.52;
        break;
    case ThemeControlState::selected:
    case ThemeControlState::checked:
        out.background = profile.colors.primary;
        out.foreground = profile.colors.on_primary;
        out.border = profile.colors.primary;
        break;
    case ThemeControlState::indeterminate:
        out.background = blendColor(profile.colors.surface, profile.colors.primary, 0.5);
        out.border = profile.colors.primary;
        break;
    case ThemeControlState::error:
        out.border = profile.colors.error;
        out.foreground = profile.colors.error;
        break;
    case ThemeControlState::warning:
        out.border = profile.colors.warning;
        break;
    case ThemeControlState::success:
        out.border = profile.colors.success;
        break;
    case ThemeControlState::normal:
    default:
        break;
    }
    return out;
}

Result<void> validateThemePackageManifest(
    const ThemePackageManifest& manifest,
    std::uint64_t max_package_bytes) noexcept {
    if (manifest.id.empty() || manifest.version.empty() || manifest.license.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (manifest.total_bytes > max_package_bytes) {
        return std::unexpected(ErrorCode::limit_exceeded);
    }
    if (manifest.requests_custom_shader) {
        // 외부 비신뢰 테마 패키지의 임의 셰이더 실행은 보안상 기본 거부한다.
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& file : manifest.resource_files) {
        if (!isSafeRelativePath(file)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }
    return {};
}

ThemeDefinition exportToStyleThemeDefinition(const ThemeProfile& profile, ThemeDensity density) {
    const double df = densityFactor(density);
    ThemeDefinition def{};
    def.tokens = {
        ThemeToken{"color.background", profile.colors.background},
        ThemeToken{"color.surface", profile.colors.surface},
        ThemeToken{"color.primary", profile.colors.primary},
        ThemeToken{"color.accent", profile.colors.accent},
        ThemeToken{"color.text", profile.colors.text_primary},
        ThemeToken{"spacing.gap", profile.spacing.item_gap * df},
        ThemeToken{"spacing.padding", LayoutInsets{
            profile.spacing.control_padding_y * df,
            profile.spacing.control_padding_x * df,
            profile.spacing.control_padding_y * df,
            profile.spacing.control_padding_x * df}},
        ThemeToken{"font.body", StyleFont{1, profile.typography.body_size}},
    };
    return def;
}

ThemeSpec exportToResourceThemeSpec(const ThemeProfile& profile, ThemeDensity density) {
    const double df = densityFactor(density);
    ThemeSpec spec{};
    spec.name = profile.id;
    spec.overrides = {
        ResourceEntry{"theme.id", profile.id},
        ResourceEntry{"color.background", profile.colors.background},
        ResourceEntry{"color.surface", profile.colors.surface},
        ResourceEntry{"color.primary", profile.colors.primary},
        ResourceEntry{"color.accent", profile.colors.accent},
        ResourceEntry{"color.text.primary", profile.colors.text_primary},
        ResourceEntry{"color.border", profile.colors.border},
        ResourceEntry{"spacing.gap", profile.spacing.item_gap * df},
        ResourceEntry{"shape.radius.medium", profile.shape.radius_medium * df},
        ResourceEntry{"font.body", FontResource{
            profile.typography.ui_family, profile.typography.body_size, profile.typography.regular_weight, false}},
    };
    return spec;
}

struct ThemeManager::Impl {
    std::unordered_map<std::string, ThemeProfile> registry;
    std::string active_id{"graphics.modern.dark"};
    bool user_explicit_theme{false};
    ThemeDensity density{ThemeDensity::standard};
    EffectQuality effect_quality{EffectQuality::auto_detect};
    std::optional<RenderColor> accent_override;
    std::unordered_map<std::uint64_t, std::string> window_overrides;
    std::uint64_t revision{1};
    std::uint64_t next_listener_id{1};
    std::vector<std::pair<std::uint64_t, Listener>> listeners;

    void notify() {
        ++revision;
        const auto& prof = registry.at(active_id);
        ThemeChangeEvent ev{active_id, prof.variant, density, effect_quality, revision};
        auto snapshot = listeners;
        for (const auto& [_, fn] : snapshot) {
            if (fn) fn(ev);
        }
    }

    ThemeProfile buildResolved(std::string_view id) const {
        auto it = registry.find(std::string(id));
        ThemeProfile out = (it != registry.end()) ? it->second : registry.at(active_id);
        if (accent_override.has_value()) {
            out.colors.accent = *accent_override;
            out.colors.focus_ring = *accent_override;
        }
        out.surface_material = resolveEffectiveMaterial(out.surface_material, effect_quality);
        return out;
    }
};

ThemeManager::ThemeManager(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
ThemeManager::~ThemeManager() noexcept = default;

Result<std::unique_ptr<ThemeManager>> ThemeManager::create() {
    auto impl = std::make_unique<Impl>();
    for (ThemeProfile p : {
             makeGraphicsModernDark(),
             makeGraphicsModernLight(),
             makeGraphicsClassicLight(),
             makeGraphicsClassicDark(),
             makeHighContrastDark(),
             makeHighContrastLight()}) {
        std::string id = p.id;
        impl->registry.emplace(std::move(id), std::move(p));
    }
    return std::unique_ptr<ThemeManager>(new ThemeManager(std::move(impl)));
}

std::uint64_t ThemeManager::revision() const noexcept { return impl_->revision; }
ThemeDensity ThemeManager::density() const noexcept { return impl_->density; }
EffectQuality ThemeManager::effectQuality() const noexcept { return impl_->effect_quality; }

std::vector<std::string> ThemeManager::registeredThemeIds() const {
    std::vector<std::string> ids;
    ids.reserve(impl_->registry.size());
    for (const auto& [k, _] : impl_->registry) {
        ids.push_back(k);
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

bool ThemeManager::hasTheme(std::string_view theme_id) const noexcept {
    return impl_->registry.find(std::string(theme_id)) != impl_->registry.end();
}

Result<ThemeProfile> ThemeManager::getTheme(std::string_view theme_id) const {
    auto it = impl_->registry.find(std::string(theme_id));
    if (it == impl_->registry.end()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return it->second;
}

Result<void> ThemeManager::registerTheme(ThemeProfile profile) {
    if (profile.id.empty() || profile.display_name.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!profile.parent_theme_id.empty()) {
        if (profile.parent_theme_id == profile.id || !hasTheme(profile.parent_theme_id)) {
            return std::unexpected(ErrorCode::dependency_cycle);
        }
        // 순환 상속 검사.
        std::unordered_set<std::string> seen{profile.id};
        std::string cur = profile.parent_theme_id;
        while (!cur.empty()) {
            if (!seen.insert(cur).second) {
                return std::unexpected(ErrorCode::dependency_cycle);
            }
            auto it = impl_->registry.find(cur);
            if (it == impl_->registry.end()) break;
            cur = it->second.parent_theme_id;
        }
    }
    std::string id = profile.id;
    impl_->registry[std::move(id)] = std::move(profile);
    return {};
}

Result<void> ThemeManager::unregisterTheme(std::string_view theme_id) {
    auto it = impl_->registry.find(std::string(theme_id));
    if (it == impl_->registry.end()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (it->second.built_in || it->first == impl_->active_id) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    impl_->registry.erase(it);
    return {};
}

Result<void> ThemeManager::setTheme(std::string_view theme_id) {
    if (!hasTheme(theme_id)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    impl_->active_id = std::string(theme_id);
    impl_->user_explicit_theme = true;
    impl_->notify();
    return {};
}

Result<void> ThemeManager::setVariant(ThemeVariant variant) {
    const auto& cur = impl_->registry.at(impl_->active_id);
    // 동일 design_language에서 일치하는 variant를 우선 탐색한다.
    for (const auto& [id, prof] : impl_->registry) {
        if (prof.design_language == cur.design_language && prof.variant == variant) {
            impl_->active_id = id;
            impl_->notify();
            return {};
        }
    }
    // 고대비 전환 등 다른 design_language에서 일치하는 variant를 탐색한다.
    for (const auto& [id, prof] : impl_->registry) {
        if (prof.variant == variant) {
            impl_->active_id = id;
            impl_->notify();
            return {};
        }
    }
    return std::unexpected(ErrorCode::invalid_argument);
}

Result<void> ThemeManager::setAccentColor(RenderColor accent) {
    impl_->accent_override = accent;
    impl_->notify();
    return {};
}

Result<void> ThemeManager::setDensity(ThemeDensity density) {
    impl_->density = density;
    impl_->notify();
    return {};
}

Result<void> ThemeManager::setEffectQuality(EffectQuality quality) {
    impl_->effect_quality = quality;
    impl_->notify();
    return {};
}

Result<std::string> ThemeManager::applySystemAdaptiveTheme(
    const SystemThemeSnapshot& snapshot,
    bool respect_user_override) {
    if (respect_user_override && impl_->user_explicit_theme) {
        return impl_->active_id;
    }
    std::string candidate;
    if (snapshot.high_contrast) {
        candidate = snapshot.prefer_dark ? "graphics.high_contrast.dark" : "graphics.high_contrast.light";
    } else {
        const std::string suffix = snapshot.prefer_dark ? ".dark" : ".light";
        switch (snapshot.os) {
        case HostOsKind::windows: candidate = "fluent2" + suffix; break;
        case HostOsKind::macos: candidate = "macos.modern" + suffix; break;
        case HostOsKind::linux_gnome: candidate = "adwaita" + suffix; break;
        case HostOsKind::linux_kde: candidate = "breeze" + suffix; break;
        default: candidate = "graphics.modern" + suffix; break;
        }
        if (!hasTheme(candidate)) {
            candidate = "graphics.modern" + suffix;
        }
    }
    impl_->active_id = candidate;
    if (snapshot.system_accent.has_value()) {
        impl_->accent_override = snapshot.system_accent;
    }
    if (snapshot.reduced_motion && impl_->effect_quality == EffectQuality::auto_detect) {
        impl_->effect_quality = EffectQuality::low;
    }
    impl_->notify();
    return impl_->active_id;
}

Result<void> ThemeManager::setWindowThemeOverride(std::uint64_t window_id, std::string_view theme_id) {
    if (window_id == 0 || !hasTheme(theme_id)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    impl_->window_overrides[window_id] = std::string(theme_id);
    impl_->notify();
    return {};
}

void ThemeManager::clearWindowThemeOverride(std::uint64_t window_id) noexcept {
    if (impl_->window_overrides.erase(window_id) > 0) {
        impl_->notify();
    }
}

ThemeProfile ThemeManager::activeTheme() const {
    return impl_->buildResolved(impl_->active_id);
}

ThemeProfile ThemeManager::effectiveThemeForWindow(std::uint64_t window_id) const {
    auto it = impl_->window_overrides.find(window_id);
    if (it != impl_->window_overrides.end()) {
        return impl_->buildResolved(it->second);
    }
    return activeTheme();
}

std::uint64_t ThemeManager::addListener(Listener listener) {
    const std::uint64_t id = impl_->next_listener_id++;
    impl_->listeners.emplace_back(id, std::move(listener));
    return id;
}

void ThemeManager::removeListener(std::uint64_t listener_id) noexcept {
    impl_->listeners.erase(
        std::remove_if(impl_->listeners.begin(), impl_->listeners.end(),
                       [listener_id](const auto& item) { return item.first == listener_id; }),
        impl_->listeners.end());
}

} // namespace graphics_ui::core
