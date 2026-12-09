#pragma once
// 게임 UI · 스크립트 글자의 GraphicsUI 그리기 (UI-R7-01, ADR-0288) — 예전 ImGui 배경 그리기 목록 (GameUiImGui · ScriptOverlay) 대신.
// 게임 UI 의 배치 · 그리기 규칙 (ui/ — ADR-0079 · 0196) 은 그대로, 그 호출 (ui::IUiRenderer) 을 GraphicsUI 그리기 명령 (PushClip ·
// FillRect · DrawText · PopClip) 으로 바꾼다. 앱의 창 frame (GuiWindowHost) 이 그 묶음을 화면 (Studio 작업 공간 · Player 화면) 아래에 잇는다.
//
//   좌표   게임 UI 는 창의 논리 단위 · 카메라는 프레임버퍼 픽셀 — 묶음은 UI 단위 (논리 ÷ 창의 UI 배율 — toUi)
//   글자   크기 = 줄 높이 (ImGui 와 같은 기준 — FontTextMeasure). 그리는 쪽의 em 차이는 합성기가 맞춘다 (textEmScale)
//   글꼴   사슬에 없는 글자는 대체 글자로 (GlyphCoverage — 예전과 같다, 사슬 = 글꼴 파일의 cmap)
//   이미지 머티리얼 이름마다 같은 대체 색 (텍스처는 [계획] — 예전과 같다)

#include <array>
#include <optional>
#include <string_view>
#include <vector>

#include <graphics-ui/core/render.hpp>

#include "apps/client/WorldSession.hpp"
#include "apps/shell/FontFallback.hpp"
#include "render/renderer/Camera2D.hpp"
#include "ui/layout/UiLayout.hpp"
#include "ui/render/UiDraw.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::client {

namespace gui = graphics_ui::core;

inline constexpr gui::FontId kGameUiFont = 1; // GPU 층의 글꼴 (FontId 1 — 창의 UI 글꼴)

// 게임 UI 의 글자 측정 — 그리기와 같은 글자 (대체 글자를 넣은 것) 로 잰다. 논리 단위
class GameUiTextMeasure final : public ui::ITextMeasure {
public:
    GameUiTextMeasure(const uihost::ITextMeasure& text, appshell::GlyphCoverage* glyphs) : m_text(text), m_glyphs(glyphs) {}
    [[nodiscard]] std::array<f32, 2> measure(std::string_view text, f32 fontSize) const override;

private:
    const uihost::ITextMeasure& m_text;
    appshell::GlyphCoverage* m_glyphs;
};

// ui::IUiRenderer → GraphicsUI 명령 (out 에 잇는다). 같은 clip 이 이어지면 PushClip 하나로 묶는다 — finish 가 닫는다
class GameUiCommandRenderer final : public ui::IUiRenderer {
public:
    GameUiCommandRenderer(std::vector<gui::RenderCommand>& out, double toUi, const ui::ITextMeasure& measure,
                          appshell::GlyphCoverage* glyphs)
        : m_out(out), m_k(toUi > 0.0 ? toUi : 1.0), m_measure(measure), m_glyphs(glyphs) {}
    ~GameUiCommandRenderer() override { finish(); }
    GameUiCommandRenderer(const GameUiCommandRenderer&) = delete;
    GameUiCommandRenderer& operator=(const GameUiCommandRenderer&) = delete;

    void fillRect(const ui::UiRect& rect, ui::UiColor color, const ui::UiRect& clip) override;
    void strokeRect(const ui::UiRect& rect, ui::UiColor color, f32 width, const ui::UiRect& clip) override;
    void text(const ui::UiRect& rect, std::string_view text, f32 fontSize, ui::UiColor color, const ui::UiRect& clip) override;
    void image(const ui::UiRect& rect, std::string_view material, const ui::UiRect& clip) override;
    void finish();

private:
    [[nodiscard]] bool useClip(const ui::UiRect& clip); // false = 빈 clip (그리지 않는다)
    [[nodiscard]] gui::LayoutRect ui(const ui::UiRect& r) const;

    std::vector<gui::RenderCommand>& m_out;
    double m_k;
    const ui::ITextMeasure& m_measure;
    appshell::GlyphCoverage* m_glyphs;
    std::optional<ui::UiRect> m_clip; // 열린 PushClip
};

// 스크립트 글자 (v0.3 M5-T3 · v0.11 RT-06-9): ctx.label (개체 위 · 어두운 바탕) · onRender 의 drawText (월드 자리 가운데) · ctx.print 의
// 줄 ("스크립트" 카드 — 왼쪽 위). fbPerLogical = 프레임버퍼 픽셀 / 논리 단위 (카메라 좌표 → 논리). 글자 크기 16 (UI 단위).
// 명령은 out 에 잇는다 (UI 단위)
void scriptOverlayCommands(const ScriptOverlayInfo& info, const render::Camera2D& camera, double fbPerLogical, double toUi,
                           const uihost::ITextMeasure& text, std::vector<gui::RenderCommand>& out);

} // namespace sbx::client
