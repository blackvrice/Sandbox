#include <graphics-ui/core/theme_designer.hpp>

#include <graphics-ui/core/extended_controls.hpp>
#include <graphics-ui/core/gxml_advanced.hpp>
#include <graphics-ui/core/resource_compiler.hpp>
#include <graphics-ui/core/theme_resource_loader.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <utility>

namespace graphics_ui::core {
namespace {

const char* variantName(ThemeVariant v) noexcept {
    switch (v) {
    case ThemeVariant::light: return "light";
    case ThemeVariant::dark: return "dark";
    case ThemeVariant::high_contrast_light: return "high_contrast_light";
    case ThemeVariant::high_contrast_dark: return "high_contrast_dark";
    }
    return "dark";
}

std::string buildManifestJson(const ThemeProfile& p, std::string_view pkg_version, std::string_view license_spdx) {
    std::ostringstream oss;
    oss << "{\n"
        << "  \"id\": \"" << p.id << "\",\n"
        << "  \"version\": \"" << pkg_version << "\",\n"
        << "  \"min_graphics_ui_version\": \"1.0.0\",\n"
        << "  \"license\": \"" << license_spdx << "\",\n"
        << "  \"display_name\": \"" << p.display_name << "\",\n"
        << "  \"design_language\": \"" << p.design_language << "\",\n"
        << "  \"variant\": \"" << variantName(p.variant) << "\",\n"
        << "  \"parent_theme_id\": \"" << p.parent_theme_id << "\",\n"
        << "  \"resource_files\": [\"tokens.gcss\", \"controls.gcss\", \"templates.gxml\", \"LICENSE\"]\n"
        << "}\n";
    return oss.str();
}

} // namespace

struct ThemeDesignerSession::Impl {
    ThemeProfile current;
    std::string preserved_tokens_gcss;
    std::string controls_gcss;
    std::string templates_gxml;
    std::vector<ThemeProfile> undo_stack;
    std::vector<ThemeProfile> redo_stack;
    std::uint64_t revision{1};

    void commitChange(ThemeProfile next) {
        undo_stack.push_back(current);
        if (undo_stack.size() > 128) {
            undo_stack.erase(undo_stack.begin());
        }
        redo_stack.clear();
        current = std::move(next);
        ++revision;
    }
};

ThemeDesignerSession::ThemeDesignerSession(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
ThemeDesignerSession::~ThemeDesignerSession() noexcept = default;

Result<std::unique_ptr<ThemeDesignerSession>> ThemeDesignerSession::createFromClone(
    const ThemeManager& manager,
    std::string_view source_theme_id,
    std::string new_theme_id,
    std::string new_display_name) {
    if (new_theme_id.empty() || new_display_name.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto src = manager.getTheme(source_theme_id);
    if (!src) {
        return std::unexpected(src.error());
    }
    auto impl = std::make_unique<Impl>();
    impl->current = src.value();
    impl->current.id = std::move(new_theme_id);
    impl->current.display_name = std::move(new_display_name);
    impl->current.parent_theme_id = std::string(source_theme_id);
    impl->current.built_in = false;
    impl->controls_gcss = defaultCommonControlsGcss();
    impl->templates_gxml = defaultCommonTemplatesGxml();
    return std::unique_ptr<ThemeDesignerSession>(new ThemeDesignerSession(std::move(impl)));
}

std::uint64_t ThemeDesignerSession::revision() const noexcept { return impl_->revision; }
const ThemeProfile& ThemeDesignerSession::currentProfile() const noexcept { return impl_->current; }

ThemeCompositionAudit ThemeDesignerSession::accessibilityPreview() const {
    return auditThemeComposition(impl_->current);
}

Result<void> ThemeDesignerSession::setColorSlot(ThemeColorSlot slot, RenderColor color) {
    ThemeProfile next = impl_->current;
    switch (slot) {
    case ThemeColorSlot::background: next.colors.background = color; break;
    case ThemeColorSlot::surface:
        next.colors.surface = color;
        next.surface_material.fallback_color = color;
        break;
    case ThemeColorSlot::primary: next.colors.primary = color; break;
    case ThemeColorSlot::on_primary: next.colors.on_primary = color; break;
    case ThemeColorSlot::accent:
        next.colors.accent = color;
        next.colors.focus_ring = color;
        break;
    case ThemeColorSlot::text_primary: next.colors.text_primary = color; break;
    case ThemeColorSlot::border: next.colors.border = color; break;
    }
    impl_->commitChange(std::move(next));
    return {};
}

Result<void> ThemeDesignerSession::setTypography(ThemeTypography typography) {
    if (typography.ui_family.empty() || !std::isfinite(typography.body_size) || typography.body_size <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    ThemeProfile next = impl_->current;
    next.typography = std::move(typography);
    impl_->commitChange(std::move(next));
    return {};
}

Result<void> ThemeDesignerSession::setSpacing(ThemeSpacing spacing) {
    if (!std::isfinite(spacing.unit) || spacing.unit <= 0.0 ||
        !std::isfinite(spacing.control_padding_x) || spacing.control_padding_x < 0.0 ||
        !std::isfinite(spacing.control_padding_y) || spacing.control_padding_y < 0.0 ||
        !std::isfinite(spacing.item_gap) || spacing.item_gap < 0.0 ||
        !std::isfinite(spacing.section_gap) || spacing.section_gap < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    ThemeProfile next = impl_->current;
    next.spacing = spacing;
    impl_->commitChange(std::move(next));
    return {};
}

Result<void> ThemeDesignerSession::setShape(ThemeShape shape) {
    if (!std::isfinite(shape.radius_medium) || shape.radius_medium < 0.0 ||
        !std::isfinite(shape.border_width) || shape.border_width < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    ThemeProfile next = impl_->current;
    next.shape = shape;
    impl_->commitChange(std::move(next));
    return {};
}

Result<void> ThemeDesignerSession::setMaterial(ThemeMaterialSpec material) {
    if (!std::isfinite(material.blur_radius) || material.blur_radius < 0.0 ||
        !std::isfinite(material.tint_opacity) || material.tint_opacity < 0.0 || material.tint_opacity > 1.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    ThemeProfile next = impl_->current;
    next.surface_material = material;
    impl_->commitChange(std::move(next));
    return {};
}

Result<void> ThemeDesignerSession::setMotion(ThemeMotionSpec motion) {
    ThemeProfile next = impl_->current;
    next.motion = motion;
    impl_->commitChange(std::move(next));
    return {};
}

Result<void> ThemeDesignerSession::setControlsGcss(std::string_view controls_gcss) {
    if (controls_gcss.empty()) return std::unexpected(ErrorCode::invalid_argument);
    if (!parseGxmlGcssRuntime("<Panel/>", controls_gcss)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    impl_->controls_gcss = std::string(controls_gcss);
    ++impl_->revision;
    return {};
}

Result<void> ThemeDesignerSession::setTemplatesGxml(std::string_view templates_gxml) {
    if (templates_gxml.empty()) return std::unexpected(ErrorCode::invalid_argument);
    if (!parseGxmlControlTemplates(templates_gxml)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    impl_->templates_gxml = std::string(templates_gxml);
    ++impl_->revision;
    return {};
}

const std::string& ThemeDesignerSession::controlsGcss() const noexcept { return impl_->controls_gcss; }
const std::string& ThemeDesignerSession::templatesGxml() const noexcept { return impl_->templates_gxml; }

bool ThemeDesignerSession::canUndo() const noexcept { return !impl_->undo_stack.empty(); }
bool ThemeDesignerSession::canRedo() const noexcept { return !impl_->redo_stack.empty(); }

Result<void> ThemeDesignerSession::undo() {
    if (impl_->undo_stack.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    impl_->redo_stack.push_back(impl_->current);
    impl_->current = std::move(impl_->undo_stack.back());
    impl_->undo_stack.pop_back();
    ++impl_->revision;
    return {};
}

Result<void> ThemeDesignerSession::redo() {
    if (impl_->redo_stack.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    impl_->undo_stack.push_back(impl_->current);
    impl_->current = std::move(impl_->redo_stack.back());
    impl_->redo_stack.pop_back();
    ++impl_->revision;
    return {};
}

std::string ThemeDesignerSession::exportTokensGcss() const {
    std::string canonical = exportThemeProfileToTokensGcss(impl_->current);
    // 기존 대문자 hex 계약(#0E121C) 호환을 위해 #RRGGBB 리터럴을 대문자로 정규화.
    for (std::size_t i = 0; i + 7 <= canonical.size(); ++i) {
        if (canonical[i] == '#') {
            bool hex6 = true;
            for (std::size_t j = 1; j <= 6; ++j) {
                if (!std::isxdigit(static_cast<unsigned char>(canonical[i + j]))) {
                    hex6 = false;
                    break;
                }
            }
            if (hex6) {
                for (std::size_t j = 1; j <= 6; ++j) {
                    canonical[i + j] = static_cast<char>(std::toupper(static_cast<unsigned char>(canonical[i + j])));
                }
            }
        }
    }

    // 사용자 주석(/* ... */)이 포함된 원본 tokens.gcss가 있으면 해당 토큰 값만 인플레이스 패치해 주석을 보존한다.
    if (impl_->preserved_tokens_gcss.empty()) {
        return canonical;
    }

    // canonical에서 "--key" -> "value" 맵 추출.
    std::unordered_map<std::string, std::string> latest_tokens;
    {
        std::size_t pos = 0;
        while (pos < canonical.size()) {
            const std::size_t ts = canonical.find("--", pos);
            if (ts == std::string::npos) break;
            const std::size_t col = canonical.find(':', ts);
            const std::size_t semi = (col == std::string::npos) ? std::string::npos : canonical.find(';', col);
            if (col == std::string::npos || semi == std::string::npos) break;
            std::string k = canonical.substr(ts, col - ts);
            while (!k.empty() && std::isspace(static_cast<unsigned char>(k.back()))) k.pop_back();
            std::size_t vs = col + 1;
            while (vs < semi && std::isspace(static_cast<unsigned char>(canonical[vs]))) ++vs;
            std::size_t ve = semi;
            while (ve > vs && std::isspace(static_cast<unsigned char>(canonical[ve - 1]))) --ve;
            latest_tokens[std::move(k)] = canonical.substr(vs, ve - vs);
            pos = semi + 1;
        }
    }

    std::string patched = impl_->preserved_tokens_gcss;
    std::size_t p = 0;
    while (p < patched.size()) {
        // 주석(/* ... */) 구간은 그대로 건너뛰어 절대 훼손하지 않는다.
        if (p + 1 < patched.size() && patched[p] == '/' && patched[p + 1] == '*') {
            const std::size_t end_c = patched.find("*/", p + 2);
            if (end_c == std::string::npos) break;
            p = end_c + 2;
            continue;
        }
        if (p + 1 < patched.size() && patched[p] == '-' && patched[p + 1] == '-') {
            const std::size_t col = patched.find(':', p);
            const std::size_t semi = (col == std::string::npos) ? std::string::npos : patched.find(';', col);
            if (col != std::string::npos && semi != std::string::npos) {
                std::string k = patched.substr(p, col - p);
                while (!k.empty() && std::isspace(static_cast<unsigned char>(k.back()))) k.pop_back();
                const auto it = latest_tokens.find(k);
                if (it != latest_tokens.end()) {
                    std::size_t vs = col + 1;
                    while (vs < semi && std::isspace(static_cast<unsigned char>(patched[vs]))) ++vs;
                    patched.replace(vs, semi - vs, it->second);
                    p = vs + it->second.size() + 1;
                    continue;
                }
                p = semi + 1;
                continue;
            }
        }
        ++p;
    }
    return patched;
}

Result<void> ThemeDesignerSession::applyTokensGcss(std::string_view gcss_source, const ThemeManager& base_manager) {
    ThemePackageBundle probe{};
    probe.manifest = ThemePackageManifest{
        impl_->current.id, "1.0.0", "1.0.0", "MIT", impl_->current.parent_theme_id,
        {"tokens.gcss"}, static_cast<std::uint64_t>(gcss_source.size()), false};
    probe.display_name = impl_->current.display_name;
    probe.design_language = impl_->current.design_language;
    probe.variant = impl_->current.variant;
    probe.tokens_gcss = std::string(gcss_source);
    probe.license_text = "Designer Live Session";

    // 사전 파싱 검증이 실패하면 직전 정상 상태와 리비전·주석 포함 원본을 전혀 건드리지 않고 오류를 반환한다.
    auto parsed = loadThemeFromPackageBundle(probe, base_manager);
    if (!parsed) {
        return std::unexpected(parsed.error());
    }
    impl_->preserved_tokens_gcss = std::string(gcss_source);
    impl_->commitChange(std::move(parsed.value()));
    return {};
}

Result<ThemePackageBundle> ThemeDesignerSession::buildPackageBundle(
    std::string pkg_version,
    std::string license_spdx,
    std::string license_text) const {
    if (pkg_version.empty() || license_spdx.empty() || license_text.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    ThemePackageBundle bundle{};
    bundle.tokens_gcss = exportTokensGcss();
    bundle.display_name = impl_->current.display_name;
    bundle.design_language = impl_->current.design_language;
    bundle.variant = impl_->current.variant;
    bundle.license_text = std::move(license_text);
    bundle.manifest = ThemePackageManifest{
        impl_->current.id,
        std::move(pkg_version),
        "1.0.0",
        std::move(license_spdx),
        impl_->current.parent_theme_id,
        {"tokens.gcss", "LICENSE"},
        static_cast<std::uint64_t>(bundle.tokens_gcss.size() + bundle.license_text.size()),
        false,
    };
    return bundle;
}

Result<std::vector<std::uint8_t>> ThemeDesignerSession::buildBinaryAot() const {
    return compileThemeToBinaryAot(impl_->current);
}

Result<std::vector<std::uint8_t>> ThemeDesignerSession::buildResourceBundleGurc(
    std::string pkg_version,
    std::string license_spdx) const {
    if (pkg_version.empty() || license_spdx.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const std::string manifest = buildManifestJson(impl_->current, pkg_version, license_spdx);
    const std::string tokens = exportTokensGcss();
    auto toVec = [](const std::string& s) {
        return std::vector<std::uint8_t>(s.begin(), s.end());
    };
    std::vector<ResourceSourceEntry> entries = {
        {"manifest.json", ResourceAssetKind::manifest, toVec(manifest), ""},
        {"tokens.gcss", ResourceAssetKind::gcss, toVec(tokens), ""},
        {"controls.gcss", ResourceAssetKind::gcss, toVec(impl_->controls_gcss), ""},
        {"templates.gxml", ResourceAssetKind::control_template, toVec(impl_->templates_gxml), ""},
    };
    ResourceCompileOptions opts{};
    opts.bundle_id = "theme." + impl_->current.id;
    auto compiled = ResourceCompiler::compileFromSources(entries, opts);
    if (!compiled) return std::unexpected(compiled.error());
    return ResourceCompiler::serializeAot(*compiled);
}

Result<void> ThemeDesignerSession::saveToDirectory(
    std::string_view output_directory,
    std::string pkg_version,
    std::string license_spdx,
    std::string license_text) const {
    namespace fs = std::filesystem;
    if (output_directory.empty() || pkg_version.empty() || license_spdx.empty() || license_text.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::error_code ec;
    const fs::path dir(output_directory);
    fs::create_directories(dir, ec);
    if (ec) return std::unexpected(ErrorCode::evaluation_failed);

    auto writeText = [](const fs::path& p, std::string_view text) -> bool {
        std::ofstream ofs(p, std::ios::binary);
        if (!ofs) return false;
        ofs.write(text.data(), static_cast<std::streamsize>(text.size()));
        return static_cast<bool>(ofs);
    };

    const std::string manifest = buildManifestJson(impl_->current, pkg_version, license_spdx);
    const std::string tokens = exportTokensGcss();
    if (!writeText(dir / "manifest.json", manifest) ||
        !writeText(dir / "tokens.gcss", tokens) ||
        !writeText(dir / "controls.gcss", impl_->controls_gcss) ||
        !writeText(dir / "templates.gxml", impl_->templates_gxml) ||
        !writeText(dir / "LICENSE", license_text)) {
        return std::unexpected(ErrorCode::evaluation_failed);
    }
    return {};
}

Result<void> ThemeDesignerSession::saveBinaryAotToFile(std::string_view guit_file_path) const {
    namespace fs = std::filesystem;
    if (guit_file_path.empty()) return std::unexpected(ErrorCode::invalid_argument);
    auto aot = buildBinaryAot();
    if (!aot) return std::unexpected(aot.error());
    std::error_code ec;
    const fs::path out_p(guit_file_path);
    if (out_p.has_parent_path()) fs::create_directories(out_p.parent_path(), ec);
    std::ofstream ofs(out_p, std::ios::binary);
    if (!ofs) return std::unexpected(ErrorCode::evaluation_failed);
    ofs.write(reinterpret_cast<const char*>(aot->data()), static_cast<std::streamsize>(aot->size()));
    if (!ofs) return std::unexpected(ErrorCode::evaluation_failed);
    return {};
}

std::vector<ThemeExplorerEntry> ThemeDesignerGuiWorkspace::listAvailableThemes(const ThemeManager& manager) {
    std::vector<ThemeExplorerEntry> out;
    auto ids = manager.registeredThemeIds();
    std::sort(ids.begin(), ids.end());
    out.reserve(ids.size());
    for (const auto& id : ids) {
        if (auto prof = manager.getTheme(id)) {
            out.push_back(ThemeExplorerEntry{
                prof->id, prof->display_name, prof->design_language, prof->variant, prof->built_in});
        }
    }
    return out;
}

Result<void> ThemeDesignerGuiWorkspace::cloneFromExplorer(
    const ThemeManager& manager,
    std::string_view source_theme_id,
    std::string new_theme_id,
    std::string new_display_name) {
    auto sess = ThemeDesignerSession::createFromClone(
        manager, source_theme_id, std::move(new_theme_id), std::move(new_display_name));
    if (!sess) return std::unexpected(sess.error());
    session_ = std::move(*sess);
    return {};
}

void ThemeDesignerGuiWorkspace::setPreviewDpiScale(double dpi_scale) noexcept {
    if (std::isfinite(dpi_scale) && dpi_scale >= 0.5 && dpi_scale <= 4.0) {
        preview_dpi_scale_ = dpi_scale;
    }
}

Result<DisplayList> ThemeDesignerGuiWorkspace::renderThemeDesignerGui(
    const ThemeManager& manager,
    LayoutSize viewport,
    FontId font) const {
    if (viewport.width <= 0.0 || viewport.height <= 0.0 || !session_) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const ThemeProfile& prof = session_->currentProfile();
    const ThemeCompositionAudit a11y = session_->accessibilityPreview();
    const auto explorer = listAvailableThemes(manager);

    std::vector<DrawCommand> cmds;
    cmds.reserve(96);

    // 배경.
    cmds.push_back(FillRect{LayoutRect{0, 0, viewport.width, viewport.height}, prof.colors.background});

    // 상단 헤더(테마명, DPI, WCAG 상태).
    constexpr double kHeaderH = 38.0;
    cmds.push_back(FillRect{LayoutRect{0, 0, viewport.width, kHeaderH}, prof.colors.surface_elevated});
    const std::string wcag_badge = a11y.meets_wcag_aaa ? "WCAG AAA" : (a11y.meets_wcag_aa ? "WCAG AA" : "WCAG FAIL");
    cmds.push_back(DrawText{LayoutRect{12, 8, viewport.width - 24, 22}, font, 14.0,
                            "Theme Designer: " + prof.display_name + " | " + wcag_badge, prof.colors.text_primary});

    const double body_y = kHeaderH;
    const double body_h = std::max(1.0, viewport.height - kHeaderH);
    const double left_w = std::min(200.0, viewport.width * 0.24);
    const double right_w = std::min(240.0, viewport.width * 0.26);
    const double center_x = left_w;
    const double center_w = std::max(1.0, viewport.width - left_w - right_w);

    // 좌측 Theme Explorer.
    cmds.push_back(FillRect{LayoutRect{0, body_y, left_w, body_h}, prof.colors.surface});
    cmds.push_back(DrawText{LayoutRect{8, body_y + 8, left_w - 16, 18}, font, 13.0,
                            "Theme Explorer (" + std::to_string(explorer.size()) + ")", prof.colors.accent});
    for (std::size_t i = 0; i < explorer.size() && body_y + 30.0 + static_cast<double>(i) * 22.0 < viewport.height - 16.0; ++i) {
        cmds.push_back(DrawText{LayoutRect{10, body_y + 30.0 + static_cast<double>(i) * 22.0, left_w - 20, 18},
                                font, 11.5, explorer[i].display_name, prof.colors.text_secondary});
    }

    // 중앙 Live Preview (DPI 및 소재 품질 반영).
    const double s = preview_dpi_scale_;
    const LayoutRect card{center_x + 20.0, body_y + 20.0, std::max(40.0, center_w - 40.0), std::max(80.0, body_h - 40.0)};
    const auto eff_mat = resolveEffectiveMaterial(prof.surface_material, preview_quality_);
    cmds.push_back(FillRect{card, eff_mat.fallback_color});
    cmds.push_back(FillRect{LayoutRect{card.x + 16.0 * s, card.y + 16.0 * s, 140.0 * s, 36.0 * s}, prof.colors.primary});
    cmds.push_back(DrawText{LayoutRect{card.x + 24.0 * s, card.y + 24.0 * s, 124.0 * s, 20.0 * s},
                            font, prof.typography.body_size * s, "Primary Button", prof.colors.on_primary});
    cmds.push_back(FillRect{LayoutRect{card.x + 16.0 * s, card.y + 64.0 * s, 200.0 * s, 32.0 * s}, prof.colors.surface_elevated});
    cmds.push_back(DrawText{LayoutRect{card.x + 24.0 * s, card.y + 70.0 * s, 184.0 * s, 20.0 * s},
                            font, prof.typography.body_size * s, "Sample TextBox", prof.colors.text_primary});

    // 우측 Palette/Spacing/Material/A11y Inspector.
    cmds.push_back(FillRect{LayoutRect{center_x + center_w, body_y, right_w, body_h}, prof.colors.surface});
    cmds.push_back(DrawText{LayoutRect{center_x + center_w + 10, body_y + 8, right_w - 20, 18},
                            font, 13.0, "Palette & Tokens", prof.colors.accent});
    const RenderColor swatches[] = {prof.colors.background, prof.colors.surface, prof.colors.primary, prof.colors.accent, prof.colors.border};
    for (std::size_t i = 0; i < 5; ++i) {
        cmds.push_back(FillRect{LayoutRect{center_x + center_w + 12.0 + static_cast<double>(i) * 36.0, body_y + 34.0, 28.0, 28.0}, swatches[i]});
    }

    auto tree_res = ComponentTree::create();
    if (!tree_res) return std::unexpected(tree_res.error());
    ComponentSpec root_spec{};
    root_spec.type = ComponentType{1};
    root_spec.key = ComponentKey{1};
    root_spec.visible = true;
    const ComponentSpec specs[] = {root_spec};
    if (auto c = (*tree_res)->commit(specs); !c) return std::unexpected(c.error());
    auto snap_res = (*tree_res)->snapshot();
    if (!snap_res || snap_res->components.empty()) return std::unexpected(ErrorCode::evaluation_failed);
    const ComponentHandle root_handle = snap_res->components[0].handle;

    LayoutNode ln{};
    ln.component = root_handle;
    ln.style.preferred_width = viewport.width;
    ln.style.preferred_height = viewport.height;
    const LayoutNode lnodes[] = {ln};
    auto measured = measureLayout(*snap_res, lnodes);
    if (!measured) return std::unexpected(measured.error());
    auto arranged = arrangeLayout(*measured);
    if (!arranged) return std::unexpected(arranged.error());
    const RenderNode rnodes[] = {RenderNode{root_handle, true, cmds, {}}};
    return buildDisplayList(*arranged, rnodes);
}

} // namespace graphics_ui::core
