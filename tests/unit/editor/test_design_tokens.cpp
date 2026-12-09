// 디자인 토큰 (v0.8 ST-06-2 — theme/DesignTokens, ADR-0122 · 0176): 테마 이름 왕복, 세 테마의 대비 (WCAG 상대 휘도 — 본문 7:1 ·
// 보조 · 강조 위 글자 4.5:1 이상). 예전 ImGui 명령 팔레트의 키 조합 시험은 지웠다 — 단축키는 shortcutFromKey (test_command_service)
// (UI-R10-01, ADR-0287)
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>

#include "theme/DesignTokens.hpp"

using namespace sbx;

namespace {

double channel(u8 v) {
    const double c = v / 255.0;
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

double luminance(theme::Rgba8 c) {
    return 0.2126 * channel(c.r) + 0.7152 * channel(c.g) + 0.0722 * channel(c.b);
}

double contrast(theme::Rgba8 a, theme::Rgba8 b) {
    const double la = luminance(a), lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

} // namespace

TEST_SUITE("editor") {
    TEST_CASE("theme (v0.8 ST-06-2): 이름 왕복 · 대비") {
        using theme::Theme;
        for (const Theme t : {Theme::Dark, Theme::Light, Theme::HighContrast}) {
            CHECK(theme::themeFromName(theme::themeName(t)) == t);
            const theme::StudioColors& k = theme::studioColors(t);
            CAPTURE(theme::themeName(t));
            CHECK(contrast(k.text, k.background) >= 7.0);
            CHECK(contrast(k.text, k.surface) >= 7.0);
            CHECK(contrast(k.muted, k.surface) >= 4.5);
            CHECK(contrast(k.accentText, k.accent) >= 4.5);
            CHECK(contrast(k.error, k.surface) >= 4.5);
            CHECK(contrast(k.warning, k.surface) >= 4.5);
            CHECK(contrast(k.success, k.surface) >= 4.5);
        }
        // 고대비는 본문 · 강조가 7:1 이상 (AAA)
        const theme::StudioColors& hc = theme::studioColors(Theme::HighContrast);
        CHECK(contrast(hc.muted, hc.surface) >= 7.0);
        CHECK(contrast(hc.accent, hc.background) >= 7.0);
        CHECK_FALSE(theme::themeFromName("solarized").has_value());
        CHECK_FALSE(theme::themeFromName("").has_value());
    }
}
