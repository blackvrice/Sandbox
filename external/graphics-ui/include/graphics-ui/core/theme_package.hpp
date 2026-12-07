#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/theme_engine.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace graphics_ui::core {

// 외부 테마 패키지 입력 번들(manifest + tokens.gcss + LICENSE)이다.
struct ThemePackageBundle {
    ThemePackageManifest manifest;
    std::string display_name;
    std::string design_language;
    ThemeVariant variant{ThemeVariant::dark};
    std::string tokens_gcss;
    std::string license_text;
};

// 보안 검증 및 tokens.gcss 파싱을 거쳐 외부 테마 패키지를 ThemeProfile로 로드한다.
[[nodiscard]] Result<ThemeProfile> loadThemeFromPackageBundle(
    const ThemePackageBundle& bundle,
    const ThemeManager& base_manager,
    std::uint64_t max_package_bytes = 32u * 1024u * 1024u);

// ThemeProfile을 파싱 비용이 없는 사전 컴파일 바이너리 AOT(.guit, FNV-1a 체크섬 포함)로 직렬화한다.
[[nodiscard]] Result<std::vector<std::uint8_t>> compileThemeToBinaryAot(const ThemeProfile& profile);

// 바이너리 AOT(.guit)의 매직·버전·체크섬을 검증하고 GCSS 파싱 없이 ThemeProfile을 즉시 복원한다.
[[nodiscard]] Result<ThemeProfile> loadThemeFromBinaryAot(std::span<const std::uint8_t> aot_bytes);

} // namespace graphics_ui::core
