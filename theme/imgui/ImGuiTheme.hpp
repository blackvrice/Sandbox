#pragma once
// ImGui 테마 — 디자인 토큰 → ImGuiStyle (v0.8 UI-1 — docs/29-STUDIO-UI.md 3장, ADR-0118). 색 · 간격 · 크기 · 밀도를 한 곳에서
// 정하고 ImGuiStyle 로 옮긴다. 패널은 색을 하드코딩하지 않고 여기 토큰 (status · tokens()) 을 쓴다 — 새 창도 같은
// 모양이 된다.
//
// 프로그램들이 같이 쓴다 (Studio 패널 · Client 의 Player 화면 — GenesyraImGuiTheme, APP-B-02 · ADR-0249).
// 색 값의 정본은 theme/design_tokens.json (UI-R2-03, ADR-0176 — ImGui 와 GraphicsUI 화면이 같은 표). 대비는 WCAG 공식으로
// 계산해 29 3장에 적었다. 간격은 4 단위 × 배율 (uiScale × DPI — 부르는 쪽이 넘긴다).

#include <optional>
#include <string_view>

#include <imgui.h>

#include "theme/DesignTokens.hpp"
#include "foundation/types/Types.hpp"

namespace sbx::theme {

enum class Density : u8 { Comfortable, Compact };
// 테마 (v0.8 ST-06-2): 어두움 (기본) · 밝음 · 고대비 — 대비는 WCAG 공식으로 계산 (29 3장). 정본은 디자인 토큰 표 (DesignTokens)
// (UI-R2-03, ADR-0176 — GraphicsUI 화면과 같은 값)
using Theme = StudioTheme;
[[nodiscard]] std::string_view themeName(Theme t) noexcept; // "dark" · "light" · "high-contrast"
[[nodiscard]] std::optional<Theme> themeFromName(std::string_view name) noexcept;
enum class Status : u8 { Info, Muted, Success, Warning, Error, Accent };

struct Tokens {
    ImVec4 background;  // 앱 바닥 · 도크 바닥
    ImVec4 surface;     // 창 · 패널
    ImVec4 elevated;    // 입력 · 카드 · 떠 있는 것
    ImVec4 border;      // 테두리 · 구분선
    ImVec4 text;        // 본문
    ImVec4 muted;       // 보조 · 끔
    ImVec4 accent;      // 고른 것 · 주 단추 · 포커스 (노랑)
    ImVec4 accentHover; // 강조 위 hover
    ImVec4 accentText;  // 강조 채움 위 글자
    ImVec4 warning;
    ImVec4 error;
    ImVec4 success;
};

// 지금 테마의 토큰 (applyStudioTheme 가 바꾼다 — UI 는 한 스레드)
[[nodiscard]] const Tokens& tokens() noexcept;
[[nodiscard]] const Tokens& tokensOf(Theme t) noexcept;
[[nodiscard]] ImVec4 statusColor(Status s) noexcept;
[[nodiscard]] ImU32 toU32(const ImVec4& c) noexcept;

// 간격 단계 (4 단위) — 배율을 곱한 픽셀
enum class Space : u8 { Xs = 1, Sm = 2, Md = 3, Lg = 4, Xl = 6 };
[[nodiscard]] float space(Space s, float scale, Density d = Density::Comfortable) noexcept;

// 패널 최소 크기 (29 3장 — 배율 곱)
inline constexpr float kPanelMinWidth = 220.f;
inline constexpr float kPanelMinHeight = 120.f;

// ImGuiStyle 를 토큰 · 밀도 · 배율로 (색 · 둥글기 · 안쪽 여백 · 간격). 배율은 style.FontScaleDpi 와 따로 —
// ScaleAllSizes 를 부르지 않고 값을 직접 정한다 (두 번 부르면 겹쳐 커지지 않게)
void applyStudioTheme(ImGuiStyle& style, Density density, float scale, Theme theme = Theme::Dark);

} // namespace sbx::theme
