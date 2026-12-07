#pragma once

#include <graphics-ui/core/control_templates.hpp>
#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/gxml_advanced.hpp>
#include <graphics-ui/core/theme_engine.hpp>
#include <graphics-ui/core/theme_package.hpp>

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace graphics_ui::core {

// GCSS/GXML 단일 원본 테마 리소스 입력 문서다.
struct ThemeResourceDocument {
    ThemePackageManifest manifest;
    std::string display_name;
    std::string design_language;
    ThemeVariant variant{ThemeVariant::dark};
    std::string tokens_gcss;
    std::string controls_gcss;
    std::string templates_gxml;
    std::string license_text{"MIT"};
};

// GCSS/GXML에서 로드된 테마 프로파일 및 컴파일된 컨트롤 규칙/템플릿 결과다.
struct LoadedThemeResource {
    ThemeProfile profile;
    CompiledGxmlPackage compiled_rules;
    bool loaded_from_gcss_gxml{true};
    bool used_safe_fallback{false};
};

// 리소스 누락·손상 시에도 안전하게 부팅되는 C++ 최소 안전 테마(WCAG 대비 보장)를 생성한다.
[[nodiscard]] ThemeProfile makeMinimalSafeFallbackTheme(bool dark = true);

// 기존 ThemeProfile을 GCSS :root 토큰 텍스트로 내보낸다.
[[nodiscard]] std::string exportThemeProfileToTokensGcss(const ThemeProfile& profile);

// 컨트롤별·상태별(:hover/:pressed/:focus-visible/:disabled/:checked) 기본 공통 GCSS 규칙을 반환한다.
[[nodiscard]] std::string defaultCommonControlsGcss();

// 표준 컨트롤용 GXML ControlTemplate(TemplateBinding/ContentPresenter/ItemsPresenter/PART_*) 기본 리소스를 반환한다.
[[nodiscard]] std::string defaultCommonTemplatesGxml();

// 파싱된 GXML ControlTemplate 인스턴스 명세다.
struct GxmlControlTemplateSpec {
    std::string target_control;
    std::unordered_map<std::string, std::string> named_parts;
    bool has_content_presenter{false};
    bool has_items_presenter{false};
    std::vector<GxmlTemplateNode> nodes;
};

// GXML 텍스트에서 <ControlTemplate target="..."> 정의와 PART_*/Presenter 메타데이터를 파싱한다.
[[nodiscard]] Result<std::vector<GxmlControlTemplateSpec>> parseGxmlControlTemplates(std::string_view templates_gxml);

// 파싱된 GXML ControlTemplate을 ControlTemplateRegistry의 지정 디자인 언어에 오버라이드 등록한다.
[[nodiscard]] Result<std::size_t> registerGxmlControlTemplates(
    ControlTemplateRegistry& registry,
    std::string design_language,
    std::string_view templates_gxml);

// GCSS/GXML 단일 원본 테마 로더 및 ThemeManager 연동 브리지다.
class ThemeResourceLoader {
public:
    // 메모리 내 ThemeResourceDocument(tokens.gcss + controls.gcss + templates.gxml)에서 테마를 로드한다.
    [[nodiscard]] static Result<LoadedThemeResource> loadFromDocument(
        const ThemeResourceDocument& doc,
        const ThemeManager& base_manager);

    // 실제 파일시스템 디렉터리(manifest.json, tokens.gcss, controls.gcss, templates.gxml, LICENSE)에서 테마를 로드한다.
    [[nodiscard]] static Result<LoadedThemeResource> loadFromDirectory(
        std::string_view theme_directory,
        const ThemeManager& base_manager);

    // 로드 실패 시 최소 안전 테마로 폴백하여 항상 렌더링 가능한 결과를 반환한다.
    [[nodiscard]] static LoadedThemeResource loadOrFallback(
        const ThemeResourceDocument& doc,
        const ThemeManager& base_manager,
        bool prefer_dark_fallback = true);

    // 로드된 GCSS/GXML 테마를 기존 ThemeManager에 등록한다.
    [[nodiscard]] static Result<void> registerIntoManager(
        ThemeManager& manager,
        const LoadedThemeResource& loaded);

    // 지정 디렉터리(예: themes/official) 아래의 모든 공식 테마 GCSS/GXML 패키지를 일괄 로드해 등록한다.
    [[nodiscard]] static Result<std::size_t> loadAndRegisterAllFromDirectory(
        std::string_view official_themes_root,
        ThemeManager& manager);

    // Material 3 Dynamic Color 알고리즘 결과를 GCSS :root 토큰으로 생성해 LoadedThemeResource로 주입한다.
    [[nodiscard]] static Result<LoadedThemeResource> buildDynamicAccentGcssTheme(
        RenderColor seed_accent,
        bool dark,
        const ThemeManager& base_manager);

    // 서로 다른 GCSS/GXML 테마의 형태/템플릿과 색상 팔레트·밀도·소재를 교차 조합한다.
    [[nodiscard]] static Result<LoadedThemeResource> composeGcssTheme(
        const ThemeManager& manager,
        const ThemeCompositionSpec& spec);

    // OS 시스템 테마 스냅샷 변경을 ThemeManager와 GcssStyleEngine에 실시간 주입한다.
    [[nodiscard]] static Result<std::string> applySystemThemeRealtime(
        ThemeManager& manager,
        const SystemThemeSnapshot& snapshot,
        GcssStyleEngine* style_engine = nullptr,
        bool respect_user_override = false);
};

} // namespace graphics_ui::core
