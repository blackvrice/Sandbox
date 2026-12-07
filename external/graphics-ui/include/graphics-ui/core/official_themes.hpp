#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/theme_engine.hpp>

#include <vector>

namespace graphics_ui::core {

// 2단계 핵심 디자인 시스템 테마(독립 영감 구현, 외부 OS 컨트롤 비의존) 팩토리다.
[[nodiscard]] ThemeProfile makeMaterial3LightTheme();
[[nodiscard]] ThemeProfile makeMaterial3DarkTheme();
[[nodiscard]] ThemeProfile makeMaterial3DynamicTheme(RenderColor seed_accent, bool dark);

[[nodiscard]] ThemeProfile makeFluent2LightTheme();
[[nodiscard]] ThemeProfile makeFluent2DarkTheme();

[[nodiscard]] ThemeProfile makeMacOsModernLightTheme();
[[nodiscard]] ThemeProfile makeMacOsModernDarkTheme();

[[nodiscard]] ThemeProfile makeAdwaitaLightTheme();
[[nodiscard]] ThemeProfile makeAdwaitaDarkTheme();

[[nodiscard]] ThemeProfile makeBreezeLightTheme();
[[nodiscard]] ThemeProfile makeBreezeDarkTheme();

[[nodiscard]] std::vector<ThemeProfile> stage2OfficialThemes();
[[nodiscard]] Result<void> registerStage2OfficialThemes(ThemeManager& manager);

// 3단계 GPU 소재 및 추가 OS 스타일 테마(Aero, Aqua, macOS Glass, Metro, GTK Classic, Qt Fusion)다.
[[nodiscard]] std::vector<ThemeProfile> stage3OfficialThemes();
[[nodiscard]] Result<void> registerStage3OfficialThemes(ThemeManager& manager);

// 4단계 인기 디자인 시스템·전문 애플리케이션·접근성/경량 테마 패키지다.
[[nodiscard]] std::vector<ThemeProfile> stage4OfficialThemes();
[[nodiscard]] Result<void> registerStage4OfficialThemes(ThemeManager& manager);

// 2~4단계 공식 테마 전체를 선택적으로 일괄 등록한다.
[[nodiscard]] Result<void> registerAllOfficialThemes(ThemeManager& manager);

} // namespace graphics_ui::core
