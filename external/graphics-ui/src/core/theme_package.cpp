#include <graphics-ui/core/theme_package.hpp>

#include <graphics-ui/core/extended_controls.hpp>
#include "utf8.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstring>
#include <string_view>

namespace graphics_ui::core {
namespace {

constexpr std::array<std::uint8_t, 4> kThemeAotMagicBytes{'G', 'U', 'I', 'T'};
constexpr std::uint32_t kThemeAotVersion = 2u;
constexpr std::uint32_t kThemeAotMaxFields = 1024u;
constexpr std::uint32_t kThemeAotMaxStringBytes = 4096u;

enum class ThemeTlvTag : std::uint16_t {
    id = 0x0001u,
    display_name = 0x0002u,
    design_language = 0x0003u,
    parent_theme_id = 0x0004u,
    variant = 0x0005u,
    colors = 0x0006u,
    typography = 0x0007u,
    spacing = 0x0008u,
    shape = 0x0009u,
    surface_material = 0x000Au,
    motion = 0x000Bu,
    built_in = 0x000Cu,
};

std::string_view trimWs(std::string_view s) noexcept {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

bool parseDouble(std::string_view s, double& out) noexcept {
    s = trimWs(s);
    if (s.ends_with("px") || s.ends_with("pt") || s.ends_with("ms")) {
        s.remove_suffix(2);
    }
    if (s.empty()) return false;
    double v = 0.0;
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || ptr != s.data() + s.size() || !std::isfinite(v)) return false;
    out = v;
    return true;
}

bool containsMaliciousShaderOrScript(std::string_view text) {
    std::string lower;
    lower.reserve(text.size());
    for (char ch : text) {
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    static constexpr std::string_view kBlockedPatterns[] = {
        "<script", "javascript:", "url(http://", "url(https://", "url(file://",
        "@shader", "shader-code", "hlsl:", "glsl:", "spirv:", "eval(", "expression(",
    };
    for (const auto pat : kBlockedPatterns) {
        if (lower.find(pat) != std::string::npos) return true;
    }
    return false;
}

std::string unquoteToken(std::string_view s) {
    s = trimWs(s);
    if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
        s = s.substr(1, s.size() - 2);
    }
    return std::string(s);
}

std::uint64_t fnv1a64(std::span<const std::uint8_t> bytes) noexcept {
    std::uint64_t h = 14695981039346656037ull;
    for (const std::uint8_t b : bytes) {
        h ^= b;
        h *= 1099511628211ull;
    }
    return h;
}

void appendU8(std::vector<std::uint8_t>& buf, std::uint8_t v) {
    buf.push_back(v);
}

void appendU16Le(std::vector<std::uint8_t>& buf, std::uint16_t v) {
    buf.push_back(static_cast<std::uint8_t>(v & 0xFFu));
    buf.push_back(static_cast<std::uint8_t>((v >> 8u) & 0xFFu));
}

void appendU32Le(std::vector<std::uint8_t>& buf, std::uint32_t v) {
    buf.push_back(static_cast<std::uint8_t>(v & 0xFFu));
    buf.push_back(static_cast<std::uint8_t>((v >> 8u) & 0xFFu));
    buf.push_back(static_cast<std::uint8_t>((v >> 16u) & 0xFFu));
    buf.push_back(static_cast<std::uint8_t>((v >> 24u) & 0xFFu));
}

void appendU64Le(std::vector<std::uint8_t>& buf, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        buf.push_back(static_cast<std::uint8_t>((v >> (i * 8)) & 0xFFu));
    }
}

void appendF64Le(std::vector<std::uint8_t>& buf, double v) {
    appendU64Le(buf, std::bit_cast<std::uint64_t>(v));
}

void appendColor(std::vector<std::uint8_t>& buf, const RenderColor& c) {
    buf.push_back(c.red);
    buf.push_back(c.green);
    buf.push_back(c.blue);
    buf.push_back(c.alpha);
}

void appendString(std::vector<std::uint8_t>& buf, std::string_view str) {
    appendU32Le(buf, static_cast<std::uint32_t>(str.size()));
    buf.insert(buf.end(), reinterpret_cast<const std::uint8_t*>(str.data()),
               reinterpret_cast<const std::uint8_t*>(str.data()) + str.size());
}

void appendTlvField(std::vector<std::uint8_t>& out, ThemeTlvTag tag, std::span<const std::uint8_t> val) {
    appendU16Le(out, static_cast<std::uint16_t>(tag));
    appendU32Le(out, static_cast<std::uint32_t>(val.size()));
    out.insert(out.end(), val.begin(), val.end());
}

void appendTlvString(std::vector<std::uint8_t>& out, ThemeTlvTag tag, std::string_view s) {
    appendU16Le(out, static_cast<std::uint16_t>(tag));
    appendU32Le(out, static_cast<std::uint32_t>(s.size()));
    out.insert(out.end(), reinterpret_cast<const std::uint8_t*>(s.data()),
               reinterpret_cast<const std::uint8_t*>(s.data()) + s.size());
}

bool readU8(std::span<const std::uint8_t> bytes, std::size_t& offset, std::uint8_t& out) noexcept {
    if (bytes.size() - offset < 1u) return false;
    out = bytes[offset++];
    return true;
}

bool readU16Le(std::span<const std::uint8_t> bytes, std::size_t& offset, std::uint16_t& out) noexcept {
    if (bytes.size() - offset < 2u) return false;
    out = static_cast<std::uint16_t>(bytes[offset]) |
          static_cast<std::uint16_t>(static_cast<std::uint16_t>(bytes[offset + 1]) << 8u);
    offset += 2u;
    return true;
}

bool readU32Le(std::span<const std::uint8_t> bytes, std::size_t& offset, std::uint32_t& out) noexcept {
    if (bytes.size() - offset < 4u) return false;
    out = static_cast<std::uint32_t>(bytes[offset]) |
          (static_cast<std::uint32_t>(bytes[offset + 1]) << 8u) |
          (static_cast<std::uint32_t>(bytes[offset + 2]) << 16u) |
          (static_cast<std::uint32_t>(bytes[offset + 3]) << 24u);
    offset += 4u;
    return true;
}

bool readU64Le(std::span<const std::uint8_t> bytes, std::size_t& offset, std::uint64_t& out) noexcept {
    if (bytes.size() - offset < 8u) return false;
    out = 0;
    for (int i = 0; i < 8; ++i) {
        out |= (static_cast<std::uint64_t>(bytes[offset + static_cast<std::size_t>(i)]) << (i * 8));
    }
    offset += 8u;
    return true;
}

bool readFiniteF64Le(std::span<const std::uint8_t> bytes, std::size_t& offset, double& out) noexcept {
    std::uint64_t bits = 0;
    if (!readU64Le(bytes, offset, bits)) return false;
    const double v = std::bit_cast<double>(bits);
    if (!std::isfinite(v)) return false;
    out = v;
    return true;
}

bool readColor(std::span<const std::uint8_t> bytes, std::size_t& offset, RenderColor& out) noexcept {
    if (bytes.size() - offset < 4u) return false;
    out.red = bytes[offset];
    out.green = bytes[offset + 1];
    out.blue = bytes[offset + 2];
    out.alpha = bytes[offset + 3];
    offset += 4u;
    return true;
}

bool readString(std::span<const std::uint8_t> bytes, std::size_t& offset, std::string& out) {
    std::uint32_t len = 0;
    if (!readU32Le(bytes, offset, len) || len > kThemeAotMaxStringBytes || len > bytes.size() - offset) {
        return false;
    }
    const std::string_view sv(reinterpret_cast<const char*>(bytes.data() + offset), len);
    if (!detail::validUtf8(sv)) return false;
    out.assign(sv);
    offset += len;
    return true;
}

bool isFiniteProfile(const ThemeProfile& p) noexcept {
    const double vals[] = {
        p.typography.display_size, p.typography.heading_size, p.typography.body_size, p.typography.caption_size,
        p.spacing.unit, p.spacing.control_padding_x, p.spacing.control_padding_y, p.spacing.item_gap, p.spacing.section_gap,
        p.shape.radius_small, p.shape.radius_medium, p.shape.radius_large,
        p.shape.border_width, p.shape.focus_ring_width, p.shape.elevation_shadow_radius,
        p.surface_material.blur_radius, p.surface_material.tint_opacity,
        p.surface_material.noise_opacity, p.surface_material.specular_highlight,
    };
    for (double v : vals) {
        if (!std::isfinite(v)) return false;
    }
    return true;
}

} // namespace

Result<ThemeProfile> loadThemeFromPackageBundle(
    const ThemePackageBundle& bundle,
    const ThemeManager& base_manager,
    std::uint64_t max_package_bytes) {
    auto valid = validateThemePackageManifest(bundle.manifest, max_package_bytes);
    if (!valid) {
        return std::unexpected(valid.error());
    }
    if (bundle.license_text.empty() || bundle.display_name.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!detail::validUtf8(bundle.manifest.id) ||
        !detail::validUtf8(bundle.display_name) ||
        !detail::validUtf8(bundle.design_language) ||
        !detail::validUtf8(bundle.tokens_gcss) ||
        !detail::validUtf8(bundle.license_text)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (containsMaliciousShaderOrScript(bundle.tokens_gcss)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    ThemeProfile profile{};
    const std::string base_id = bundle.manifest.parent_theme_id.empty()
        ? (bundle.variant == ThemeVariant::light ? "graphics.modern.light" : "graphics.modern.dark")
        : bundle.manifest.parent_theme_id;
    auto base_res = base_manager.getTheme(base_id);
    if (!base_res) {
        return std::unexpected(base_res.error());
    }
    profile = base_res.value();
    profile.id = bundle.manifest.id;
    profile.display_name = bundle.display_name;
    profile.design_language = bundle.design_language.empty() ? profile.design_language : bundle.design_language;
    profile.parent_theme_id = bundle.manifest.parent_theme_id.empty()
        ? (base_id == profile.id ? std::string{} : base_id)
        : bundle.manifest.parent_theme_id;
    profile.variant = bundle.variant;
    profile.built_in = false;

    // tokens.gcss 내 "--token-name: value;" 선언을 파싱한다.
    std::size_t pos = 0;
    const std::string_view src = bundle.tokens_gcss;
    while (pos < src.size()) {
        const std::size_t tok_start = src.find("--", pos);
        if (tok_start == std::string_view::npos) break;
        const std::size_t colon = src.find(':', tok_start);
        if (colon == std::string_view::npos) break;
        const std::size_t semi = src.find(';', colon);
        if (semi == std::string_view::npos) break;

        const std::string_view key = trimWs(src.substr(tok_start, colon - tok_start));
        const std::string_view val = trimWs(src.substr(colon + 1, semi - colon - 1));
        pos = semi + 1;

        auto applyColor = [&](RenderColor& target) -> Result<void> {
            auto parsed = parseHexColor(val);
            if (!parsed) return std::unexpected(ErrorCode::invalid_argument);
            target = parsed.value();
            return {};
        };

        auto applyDouble = [&](double& target, double min_v, double max_v = 1e9) -> Result<void> {
            double v = 0.0;
            if (!parseDouble(val, v) || v < min_v || v > max_v) return std::unexpected(ErrorCode::invalid_argument);
            target = v;
            return {};
        };

        // 1) 색상 16종.
        if (key == "--color-background") {
            if (auto r = applyColor(profile.colors.background); !r) return std::unexpected(r.error());
        } else if (key == "--color-surface") {
            if (auto r = applyColor(profile.colors.surface); !r) return std::unexpected(r.error());
            profile.surface_material.fallback_color = profile.colors.surface;
        } else if (key == "--color-surface-elevated") {
            if (auto r = applyColor(profile.colors.surface_elevated); !r) return std::unexpected(r.error());
        } else if (key == "--color-surface-variant") {
            if (auto r = applyColor(profile.colors.surface_variant); !r) return std::unexpected(r.error());
        } else if (key == "--color-primary") {
            if (auto r = applyColor(profile.colors.primary); !r) return std::unexpected(r.error());
        } else if (key == "--color-on-primary") {
            if (auto r = applyColor(profile.colors.on_primary); !r) return std::unexpected(r.error());
        } else if (key == "--color-accent") {
            if (auto r = applyColor(profile.colors.accent); !r) return std::unexpected(r.error());
            profile.colors.focus_ring = profile.colors.accent;
        } else if (key == "--color-border") {
            if (auto r = applyColor(profile.colors.border); !r) return std::unexpected(r.error());
        } else if (key == "--color-divider") {
            if (auto r = applyColor(profile.colors.divider); !r) return std::unexpected(r.error());
        } else if (key == "--color-text-primary") {
            if (auto r = applyColor(profile.colors.text_primary); !r) return std::unexpected(r.error());
        } else if (key == "--color-text-secondary") {
            if (auto r = applyColor(profile.colors.text_secondary); !r) return std::unexpected(r.error());
        } else if (key == "--color-text-disabled") {
            if (auto r = applyColor(profile.colors.text_disabled); !r) return std::unexpected(r.error());
        } else if (key == "--color-focus-ring") {
            if (auto r = applyColor(profile.colors.focus_ring); !r) return std::unexpected(r.error());
        } else if (key == "--color-error") {
            if (auto r = applyColor(profile.colors.error); !r) return std::unexpected(r.error());
        } else if (key == "--color-warning") {
            if (auto r = applyColor(profile.colors.warning); !r) return std::unexpected(r.error());
        } else if (key == "--color-success") {
            if (auto r = applyColor(profile.colors.success); !r) return std::unexpected(r.error());
        // 2) 타이포그래피 8종.
        } else if (key == "--font-ui-family") {
            profile.typography.ui_family = unquoteToken(val);
            if (profile.typography.ui_family.empty()) return std::unexpected(ErrorCode::invalid_argument);
        } else if (key == "--font-mono-family") {
            profile.typography.mono_family = unquoteToken(val);
            if (profile.typography.mono_family.empty()) return std::unexpected(ErrorCode::invalid_argument);
        } else if (key == "--font-display-size") {
            if (auto r = applyDouble(profile.typography.display_size, 1.0); !r) return std::unexpected(r.error());
        } else if (key == "--font-heading-size") {
            if (auto r = applyDouble(profile.typography.heading_size, 1.0); !r) return std::unexpected(r.error());
        } else if (key == "--font-body-size") {
            if (auto r = applyDouble(profile.typography.body_size, 1.0); !r) return std::unexpected(r.error());
        } else if (key == "--font-caption-size") {
            if (auto r = applyDouble(profile.typography.caption_size, 1.0); !r) return std::unexpected(r.error());
        } else if (key == "--font-regular-weight") {
            double v = 0.0;
            if (!parseDouble(val, v) || v < 100.0 || v > 900.0) return std::unexpected(ErrorCode::invalid_argument);
            profile.typography.regular_weight = static_cast<std::uint16_t>(v);
        } else if (key == "--font-bold-weight") {
            double v = 0.0;
            if (!parseDouble(val, v) || v < 100.0 || v > 900.0) return std::unexpected(ErrorCode::invalid_argument);
            profile.typography.bold_weight = static_cast<std::uint16_t>(v);
        // 3) 간격 5종.
        } else if (key == "--spacing-unit") {
            if (auto r = applyDouble(profile.spacing.unit, 0.0); !r) return std::unexpected(r.error());
        } else if (key == "--spacing-control-padding-x") {
            if (auto r = applyDouble(profile.spacing.control_padding_x, 0.0); !r) return std::unexpected(r.error());
        } else if (key == "--spacing-control-padding-y") {
            if (auto r = applyDouble(profile.spacing.control_padding_y, 0.0); !r) return std::unexpected(r.error());
        } else if (key == "--spacing-item-gap") {
            if (auto r = applyDouble(profile.spacing.item_gap, 0.0); !r) return std::unexpected(r.error());
        } else if (key == "--spacing-section-gap") {
            if (auto r = applyDouble(profile.spacing.section_gap, 0.0); !r) return std::unexpected(r.error());
        // 4) 형태·반경·테두리·그림자 7종.
        } else if (key == "--shape-style") {
            if (val == "flat") profile.shape.control_style = ControlShapeStyle::flat;
            else if (val == "elevated") profile.shape.control_style = ControlShapeStyle::elevated;
            else if (val == "glossy") profile.shape.control_style = ControlShapeStyle::glossy;
            else if (val == "rounded") profile.shape.control_style = ControlShapeStyle::rounded;
            else if (val == "translucent") profile.shape.control_style = ControlShapeStyle::translucent;
            else if (val == "classic_bevel") profile.shape.control_style = ControlShapeStyle::classic_bevel;
            else return std::unexpected(ErrorCode::invalid_argument);
        } else if (key == "--radius-small") {
            if (auto r = applyDouble(profile.shape.radius_small, 0.0); !r) return std::unexpected(r.error());
        } else if (key == "--radius-medium") {
            if (auto r = applyDouble(profile.shape.radius_medium, 0.0); !r) return std::unexpected(r.error());
        } else if (key == "--radius-large") {
            if (auto r = applyDouble(profile.shape.radius_large, 0.0); !r) return std::unexpected(r.error());
        } else if (key == "--border-width") {
            if (auto r = applyDouble(profile.shape.border_width, 0.0); !r) return std::unexpected(r.error());
        } else if (key == "--focus-ring-width") {
            if (auto r = applyDouble(profile.shape.focus_ring_width, 0.0); !r) return std::unexpected(r.error());
        } else if (key == "--elevation-shadow-radius") {
            if (auto r = applyDouble(profile.shape.elevation_shadow_radius, 0.0); !r) return std::unexpected(r.error());
        // 5) GPU 소재 6종(11종 MaterialKind 전체 지원).
        } else if (key == "--material-kind") {
            if (val == "solid") profile.surface_material.kind = MaterialKind::solid;
            else if (val == "gradient") profile.surface_material.kind = MaterialKind::gradient;
            else if (val == "acrylic" || val == "acrylic_inspired") profile.surface_material.kind = MaterialKind::acrylic_inspired;
            else if (val == "mica" || val == "mica_inspired") profile.surface_material.kind = MaterialKind::mica_inspired;
            else if (val == "frosted_glass") profile.surface_material.kind = MaterialKind::frosted_glass;
            else if (val == "aero_glass") profile.surface_material.kind = MaterialKind::aero_glass;
            else if (val == "liquid_glass" || val == "liquid_glass_inspired") profile.surface_material.kind = MaterialKind::liquid_glass_inspired;
            else if (val == "glossy") profile.surface_material.kind = MaterialKind::glossy;
            else if (val == "metallic") profile.surface_material.kind = MaterialKind::metallic;
            else if (val == "matte") profile.surface_material.kind = MaterialKind::matte;
            else if (val == "transparent") profile.surface_material.kind = MaterialKind::transparent;
            else return std::unexpected(ErrorCode::invalid_argument);
        } else if (key == "--material-blur") {
            if (auto r = applyDouble(profile.surface_material.blur_radius, 0.0); !r) return std::unexpected(r.error());
        } else if (key == "--material-tint-opacity") {
            if (auto r = applyDouble(profile.surface_material.tint_opacity, 0.0, 1.0); !r) return std::unexpected(r.error());
        } else if (key == "--material-noise-opacity") {
            if (auto r = applyDouble(profile.surface_material.noise_opacity, 0.0, 1.0); !r) return std::unexpected(r.error());
        } else if (key == "--material-specular-highlight") {
            if (auto r = applyDouble(profile.surface_material.specular_highlight, 0.0, 1.0); !r) return std::unexpected(r.error());
        } else if (key == "--material-fallback-color") {
            if (auto r = applyColor(profile.surface_material.fallback_color); !r) return std::unexpected(r.error());
        // 6) 모션 4종.
        } else if (key == "--motion-short-ms") {
            double v = 0.0;
            if (!parseDouble(val, v) || v < 0.0) return std::unexpected(ErrorCode::invalid_argument);
            profile.motion.short_ms = static_cast<std::uint32_t>(v);
        } else if (key == "--motion-medium-ms") {
            double v = 0.0;
            if (!parseDouble(val, v) || v < 0.0) return std::unexpected(ErrorCode::invalid_argument);
            profile.motion.medium_ms = static_cast<std::uint32_t>(v);
        } else if (key == "--motion-long-ms") {
            double v = 0.0;
            if (!parseDouble(val, v) || v < 0.0) return std::unexpected(ErrorCode::invalid_argument);
            profile.motion.long_ms = static_cast<std::uint32_t>(v);
        } else if (key == "--motion-reduced") {
            if (val == "true" || val == "1") profile.motion.reduced_motion = true;
            else if (val == "false" || val == "0") profile.motion.reduced_motion = false;
            else return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    return profile;
}

Result<std::vector<std::uint8_t>> compileThemeToBinaryAot(const ThemeProfile& profile) {
    if (profile.id.empty() || profile.display_name.empty() || !isFiniteProfile(profile)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::vector<std::uint8_t> payload;
    payload.reserve(512);

    // 12개 표준 TLV 필드(구조체 패딩 0, 명시적 Little-Endian, 고정 크기 정수/IEEE-754).
    appendU32Le(payload, 12u);

    appendTlvString(payload, ThemeTlvTag::id, profile.id);
    appendTlvString(payload, ThemeTlvTag::display_name, profile.display_name);
    appendTlvString(payload, ThemeTlvTag::design_language, profile.design_language);
    appendTlvString(payload, ThemeTlvTag::parent_theme_id, profile.parent_theme_id);

    {
        const std::array<std::uint8_t, 1> v{static_cast<std::uint8_t>(profile.variant)};
        appendTlvField(payload, ThemeTlvTag::variant, v);
    }
    {
        std::vector<std::uint8_t> cbuf;
        cbuf.reserve(64);
        appendColor(cbuf, profile.colors.background);
        appendColor(cbuf, profile.colors.surface);
        appendColor(cbuf, profile.colors.surface_elevated);
        appendColor(cbuf, profile.colors.surface_variant);
        appendColor(cbuf, profile.colors.primary);
        appendColor(cbuf, profile.colors.on_primary);
        appendColor(cbuf, profile.colors.accent);
        appendColor(cbuf, profile.colors.border);
        appendColor(cbuf, profile.colors.divider);
        appendColor(cbuf, profile.colors.text_primary);
        appendColor(cbuf, profile.colors.text_secondary);
        appendColor(cbuf, profile.colors.text_disabled);
        appendColor(cbuf, profile.colors.focus_ring);
        appendColor(cbuf, profile.colors.error);
        appendColor(cbuf, profile.colors.warning);
        appendColor(cbuf, profile.colors.success);
        appendTlvField(payload, ThemeTlvTag::colors, cbuf);
    }
    {
        std::vector<std::uint8_t> tbuf;
        tbuf.reserve(96);
        appendString(tbuf, profile.typography.ui_family);
        appendString(tbuf, profile.typography.mono_family);
        appendF64Le(tbuf, profile.typography.display_size);
        appendF64Le(tbuf, profile.typography.heading_size);
        appendF64Le(tbuf, profile.typography.body_size);
        appendF64Le(tbuf, profile.typography.caption_size);
        appendU16Le(tbuf, profile.typography.regular_weight);
        appendU16Le(tbuf, profile.typography.bold_weight);
        appendTlvField(payload, ThemeTlvTag::typography, tbuf);
    }
    {
        std::vector<std::uint8_t> sbuf;
        sbuf.reserve(40);
        appendF64Le(sbuf, profile.spacing.unit);
        appendF64Le(sbuf, profile.spacing.control_padding_x);
        appendF64Le(sbuf, profile.spacing.control_padding_y);
        appendF64Le(sbuf, profile.spacing.item_gap);
        appendF64Le(sbuf, profile.spacing.section_gap);
        appendTlvField(payload, ThemeTlvTag::spacing, sbuf);
    }
    {
        std::vector<std::uint8_t> shbuf;
        shbuf.reserve(49);
        appendU8(shbuf, static_cast<std::uint8_t>(profile.shape.control_style));
        appendF64Le(shbuf, profile.shape.radius_small);
        appendF64Le(shbuf, profile.shape.radius_medium);
        appendF64Le(shbuf, profile.shape.radius_large);
        appendF64Le(shbuf, profile.shape.border_width);
        appendF64Le(shbuf, profile.shape.focus_ring_width);
        appendF64Le(shbuf, profile.shape.elevation_shadow_radius);
        appendTlvField(payload, ThemeTlvTag::shape, shbuf);
    }
    {
        std::vector<std::uint8_t> mbuf;
        mbuf.reserve(37);
        appendU8(mbuf, static_cast<std::uint8_t>(profile.surface_material.kind));
        appendF64Le(mbuf, profile.surface_material.blur_radius);
        appendF64Le(mbuf, profile.surface_material.tint_opacity);
        appendF64Le(mbuf, profile.surface_material.noise_opacity);
        appendF64Le(mbuf, profile.surface_material.specular_highlight);
        appendColor(mbuf, profile.surface_material.fallback_color);
        appendTlvField(payload, ThemeTlvTag::surface_material, mbuf);
    }
    {
        std::vector<std::uint8_t> mobuf;
        mobuf.reserve(13);
        appendU32Le(mobuf, profile.motion.short_ms);
        appendU32Le(mobuf, profile.motion.medium_ms);
        appendU32Le(mobuf, profile.motion.long_ms);
        appendU8(mobuf, profile.motion.reduced_motion ? 1u : 0u);
        appendTlvField(payload, ThemeTlvTag::motion, mobuf);
    }
    {
        const std::array<std::uint8_t, 1> bi{profile.built_in ? 1u : 0u};
        appendTlvField(payload, ThemeTlvTag::built_in, bi);
    }

    const std::uint64_t checksum = fnv1a64(payload);
    std::vector<std::uint8_t> out;
    out.reserve(16 + payload.size());
    out.insert(out.end(), kThemeAotMagicBytes.begin(), kThemeAotMagicBytes.end());
    appendU32Le(out, kThemeAotVersion);
    appendU64Le(out, checksum);
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

Result<ThemeProfile> loadThemeFromBinaryAot(std::span<const std::uint8_t> aot_bytes) {
    if (aot_bytes.size() < 16u) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!std::equal(kThemeAotMagicBytes.begin(), kThemeAotMagicBytes.end(), aot_bytes.begin())) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::size_t off = 4u;
    std::uint32_t fmt_version = 0;
    std::uint64_t expected_checksum = 0;
    if (!readU32Le(aot_bytes, off, fmt_version) || !readU64Le(aot_bytes, off, expected_checksum)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (fmt_version != kThemeAotVersion) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const auto payload = aot_bytes.subspan(off);
    if (fnv1a64(payload) != expected_checksum) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    std::size_t poff = 0;
    std::uint32_t field_count = 0;
    if (!readU32Le(payload, poff, field_count) || field_count == 0u || field_count > kThemeAotMaxFields) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    ThemeProfile p{};
    for (std::uint32_t fi = 0; fi < field_count; ++fi) {
        std::uint16_t raw_tag = 0;
        std::uint32_t field_len = 0;
        if (!readU16Le(payload, poff, raw_tag) || !readU32Le(payload, poff, field_len)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (field_len > payload.size() - poff) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        const std::span<const std::uint8_t> fval = payload.subspan(poff, field_len);
        poff += field_len;

        std::size_t foff = 0;
        switch (static_cast<ThemeTlvTag>(raw_tag)) {
            case ThemeTlvTag::id: {
                if (field_len > kThemeAotMaxStringBytes) return std::unexpected(ErrorCode::invalid_argument);
                const std::string_view sv(reinterpret_cast<const char*>(fval.data()), fval.size());
                if (!detail::validUtf8(sv)) return std::unexpected(ErrorCode::invalid_argument);
                p.id.assign(sv);
                break;
            }
            case ThemeTlvTag::display_name: {
                if (field_len > kThemeAotMaxStringBytes) return std::unexpected(ErrorCode::invalid_argument);
                const std::string_view sv(reinterpret_cast<const char*>(fval.data()), fval.size());
                if (!detail::validUtf8(sv)) return std::unexpected(ErrorCode::invalid_argument);
                p.display_name.assign(sv);
                break;
            }
            case ThemeTlvTag::design_language: {
                if (field_len > kThemeAotMaxStringBytes) return std::unexpected(ErrorCode::invalid_argument);
                const std::string_view sv(reinterpret_cast<const char*>(fval.data()), fval.size());
                if (!detail::validUtf8(sv)) return std::unexpected(ErrorCode::invalid_argument);
                p.design_language.assign(sv);
                break;
            }
            case ThemeTlvTag::parent_theme_id: {
                if (field_len > kThemeAotMaxStringBytes) return std::unexpected(ErrorCode::invalid_argument);
                const std::string_view sv(reinterpret_cast<const char*>(fval.data()), fval.size());
                if (!detail::validUtf8(sv)) return std::unexpected(ErrorCode::invalid_argument);
                p.parent_theme_id.assign(sv);
                break;
            }
            case ThemeTlvTag::variant: {
                std::uint8_t v = 0;
                if (fval.size() != 1u || !readU8(fval, foff, v) ||
                    v > static_cast<std::uint8_t>(ThemeVariant::high_contrast_dark)) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                p.variant = static_cast<ThemeVariant>(v);
                break;
            }
            case ThemeTlvTag::colors: {
                if (fval.size() != 64u ||
                    !readColor(fval, foff, p.colors.background) ||
                    !readColor(fval, foff, p.colors.surface) ||
                    !readColor(fval, foff, p.colors.surface_elevated) ||
                    !readColor(fval, foff, p.colors.surface_variant) ||
                    !readColor(fval, foff, p.colors.primary) ||
                    !readColor(fval, foff, p.colors.on_primary) ||
                    !readColor(fval, foff, p.colors.accent) ||
                    !readColor(fval, foff, p.colors.border) ||
                    !readColor(fval, foff, p.colors.divider) ||
                    !readColor(fval, foff, p.colors.text_primary) ||
                    !readColor(fval, foff, p.colors.text_secondary) ||
                    !readColor(fval, foff, p.colors.text_disabled) ||
                    !readColor(fval, foff, p.colors.focus_ring) ||
                    !readColor(fval, foff, p.colors.error) ||
                    !readColor(fval, foff, p.colors.warning) ||
                    !readColor(fval, foff, p.colors.success)) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                break;
            }
            case ThemeTlvTag::typography: {
                if (!readString(fval, foff, p.typography.ui_family) ||
                    !readString(fval, foff, p.typography.mono_family) ||
                    !readFiniteF64Le(fval, foff, p.typography.display_size) ||
                    !readFiniteF64Le(fval, foff, p.typography.heading_size) ||
                    !readFiniteF64Le(fval, foff, p.typography.body_size) ||
                    !readFiniteF64Le(fval, foff, p.typography.caption_size) ||
                    !readU16Le(fval, foff, p.typography.regular_weight) ||
                    !readU16Le(fval, foff, p.typography.bold_weight) ||
                    foff != fval.size()) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                break;
            }
            case ThemeTlvTag::spacing: {
                if (fval.size() != 40u ||
                    !readFiniteF64Le(fval, foff, p.spacing.unit) ||
                    !readFiniteF64Le(fval, foff, p.spacing.control_padding_x) ||
                    !readFiniteF64Le(fval, foff, p.spacing.control_padding_y) ||
                    !readFiniteF64Le(fval, foff, p.spacing.item_gap) ||
                    !readFiniteF64Le(fval, foff, p.spacing.section_gap)) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                break;
            }
            case ThemeTlvTag::shape: {
                std::uint8_t st = 0;
                if (fval.size() != 49u ||
                    !readU8(fval, foff, st) ||
                    st > static_cast<std::uint8_t>(ControlShapeStyle::classic_bevel) ||
                    !readFiniteF64Le(fval, foff, p.shape.radius_small) ||
                    !readFiniteF64Le(fval, foff, p.shape.radius_medium) ||
                    !readFiniteF64Le(fval, foff, p.shape.radius_large) ||
                    !readFiniteF64Le(fval, foff, p.shape.border_width) ||
                    !readFiniteF64Le(fval, foff, p.shape.focus_ring_width) ||
                    !readFiniteF64Le(fval, foff, p.shape.elevation_shadow_radius)) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                p.shape.control_style = static_cast<ControlShapeStyle>(st);
                break;
            }
            case ThemeTlvTag::surface_material: {
                std::uint8_t mk = 0;
                if (fval.size() != 37u ||
                    !readU8(fval, foff, mk) ||
                    mk > static_cast<std::uint8_t>(MaterialKind::transparent) ||
                    !readFiniteF64Le(fval, foff, p.surface_material.blur_radius) ||
                    !readFiniteF64Le(fval, foff, p.surface_material.tint_opacity) ||
                    !readFiniteF64Le(fval, foff, p.surface_material.noise_opacity) ||
                    !readFiniteF64Le(fval, foff, p.surface_material.specular_highlight) ||
                    !readColor(fval, foff, p.surface_material.fallback_color)) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                p.surface_material.kind = static_cast<MaterialKind>(mk);
                break;
            }
            case ThemeTlvTag::motion: {
                std::uint8_t red = 0;
                if (fval.size() != 13u ||
                    !readU32Le(fval, foff, p.motion.short_ms) ||
                    !readU32Le(fval, foff, p.motion.medium_ms) ||
                    !readU32Le(fval, foff, p.motion.long_ms) ||
                    !readU8(fval, foff, red) || red > 1u) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                p.motion.reduced_motion = (red != 0u);
                break;
            }
            case ThemeTlvTag::built_in: {
                std::uint8_t bi = 0;
                if (fval.size() != 1u || !readU8(fval, foff, bi) || bi > 1u) {
                    return std::unexpected(ErrorCode::invalid_argument);
                }
                p.built_in = (bi != 0u);
                break;
            }
            default:
                // 알 수 없는 미래 확장 필드는 길이 검증 완료 상태에서 안전하게 스킵(forward compatibility).
                break;
        }
    }

    if (poff != payload.size() || p.id.empty() || p.display_name.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    return p;
}

} // namespace graphics_ui::core
