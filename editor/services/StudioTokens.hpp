#pragma once
// 디자인 토큰은 theme/DesignTokens.hpp (sbx::theme — 프로그램들이 같이, APP-B-02 · ADR-0249). Studio 서비스 · 화면의 옛 이름을 그대로 둔다.

#include "theme/DesignTokens.hpp"

namespace sbx::editor::services {

using ::sbx::theme::Rgba8;
using ::sbx::theme::StudioColors;
using ::sbx::theme::studioColors;
using ::sbx::theme::StudioTheme;
using ::sbx::theme::studioThemeFromName;
using ::sbx::theme::studioThemeName;

} // namespace sbx::editor::services
