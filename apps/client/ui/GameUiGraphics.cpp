#include "apps/client/ui/GameUiGraphics.hpp"

#include <algorithm>
#include <string>

#include "foundation/hash/Fnv1a.hpp"

namespace sbx::client {

namespace {

gui::RenderColor rgba(ui::UiColor c) {
    return {c[0], c[1], c[2], c[3]};
}

double fit(double v) {
    return v > 0.0 ? v : 0.0;
}

} // namespace

std::array<f32, 2> GameUiTextMeasure::measure(std::string_view text, f32 fontSize) const {
    const std::string shown = m_glyphs != nullptr ? m_glyphs->cover(text) : std::string(text);
    const gui::LayoutSize s = m_text.measure(shown, fontSize);
    return {static_cast<f32>(s.width), static_cast<f32>(s.height)};
}

gui::LayoutRect GameUiCommandRenderer::ui(const ui::UiRect& r) const {
    return {r.x * m_k, r.y * m_k, fit(r.w * m_k), fit(r.h * m_k)};
}

bool GameUiCommandRenderer::useClip(const ui::UiRect& clip) {
    if (clip.w <= 0 || clip.h <= 0) {
        return false;
    }
    if (m_clip && *m_clip == clip) {
        return true;
    }
    finish();
    m_out.push_back(gui::PushClip{ui(clip)});
    m_clip = clip;
    return true;
}

void GameUiCommandRenderer::finish() {
    if (m_clip) {
        m_out.push_back(gui::PopClip{});
        m_clip.reset();
    }
}

void GameUiCommandRenderer::fillRect(const ui::UiRect& rect, ui::UiColor color, const ui::UiRect& clip) {
    if (rect.w <= 0 || rect.h <= 0 || !useClip(clip)) {
        return;
    }
    m_out.push_back(gui::FillRect{ui(rect), rgba(color)});
}

void GameUiCommandRenderer::strokeRect(const ui::UiRect& rect, ui::UiColor color, f32 width, const ui::UiRect& clip) {
    // 안쪽 테두리 — FillRect 넷 (ImGui AddRect 의 두께와 같은 자리 · 같은 굵기)
    const i32 w = std::max(1, static_cast<i32>(width + 0.5f));
    const i32 iw = std::min(w, std::max(1, rect.w / 2));
    const i32 ih = std::min(w, std::max(1, rect.h / 2));
    fillRect({rect.x, rect.y, rect.w, ih}, color, clip);
    fillRect({rect.x, rect.y + rect.h - ih, rect.w, ih}, color, clip);
    fillRect({rect.x, rect.y + ih, iw, rect.h - 2 * ih}, color, clip);
    fillRect({rect.x + rect.w - iw, rect.y + ih, iw, rect.h - 2 * ih}, color, clip);
}

void GameUiCommandRenderer::text(const ui::UiRect& rect, std::string_view text, f32 fontSize, ui::UiColor color,
                                 const ui::UiRect& clip) {
    if (text.empty() || !useClip(clip)) {
        return;
    }
    const std::string shown = m_glyphs != nullptr ? m_glyphs->cover(text) : std::string(text);
    // 글자는 왼쪽 위에서 — 상자는 잰 크기 (ImGui AddText 처럼 배치 상자에 묶이지 않는다, 자르기는 clip)
    const std::array<f32, 2> s = m_measure.measure(text, fontSize);
    m_out.push_back(gui::DrawText{{rect.x * m_k, rect.y * m_k, fit(s[0] * m_k) + 1.0, fit(s[1] * m_k)}, kGameUiFont,
                                  fontSize * m_k, shown, rgba(color)});
}

void GameUiCommandRenderer::image(const ui::UiRect& rect, std::string_view material, const ui::UiRect& clip) {
    // 텍스처 [계획] — material 이름마다 같은 색 (MaterialLibrary 의 대체 색처럼 이름 해시 — 예전 ImGui 그리기와 같은 값)
    const u64 h = fnv1a64(material);
    const ui::UiColor c{static_cast<u8>(80 + (h & 0x7F)), static_cast<u8>(80 + ((h >> 8) & 0x7F)),
                        static_cast<u8>(80 + ((h >> 16) & 0x7F)), 255};
    fillRect(rect, c, clip);
}

void scriptOverlayCommands(const ScriptOverlayInfo& info, const render::Camera2D& camera, double fbPerLogical, double toUi,
                           const uihost::ITextMeasure& text, std::vector<gui::RenderCommand>& out) {
    // 글자 크기 = 앱 글꼴 16 (UI 단위 — 예전 ImGui 기본 글꼴 16 px × UI 배율과 같은 크기). 자리는 카메라 (프레임버퍼 픽셀) → 논리 → UI 단위
    constexpr double kEm = 16.0;
    const double s = fbPerLogical > 0.0 ? fbPerLogical : 1.0;
    const double k = toUi > 0.0 ? toUi : 1.0;
    const auto put = [&](double x, double y, const std::string& t, gui::RenderColor color, gui::LayoutSize size) {
        out.push_back(gui::DrawText{{x, y, size.width + 1.0, size.height}, kGameUiFont, kEm, t, color});
    };
    for (const ScriptLabelView& l : info.labels) {
        const Vec2 p = camera.worldToScreen(l.world);
        const gui::LayoutSize size = text.measure(l.text, kEm);
        // 개체 가운데 위로 — 글자 아래 끝이 개체 위 반 칸쯤
        const double x = p.x / s * k - size.width * 0.5;
        const double y = p.y / s * k - size.height - 0.5 * camera.pixelsPerUnit / s * k;
        out.push_back(gui::FillRect{{x - 3, y - 1, size.width + 6, size.height + 2}, {0, 0, 0, 140}});
        put(x, y, l.text, {255, 255, 255, 255}, size);
    }
    // onRender 의 drawText (v0.11 RT-06-9) — 월드 자리에 가운데, 색 그대로 (RGBA8 — 낮은 바이트가 R)
    for (const ScriptTextLabel& t : info.texts) {
        const Vec2 p = camera.worldToScreen(t.world);
        const gui::LayoutSize size = text.measure(t.text, kEm);
        const gui::RenderColor c{static_cast<u8>(t.color & 0xFF), static_cast<u8>((t.color >> 8) & 0xFF),
                                 static_cast<u8>((t.color >> 16) & 0xFF), static_cast<u8>((t.color >> 24) & 0xFF)};
        put(p.x / s * k - size.width * 0.5, p.y / s * k - size.height * 0.5, t.text, c, size);
    }
    if (info.lines.empty()) {
        return;
    }
    // ctx.print 의 줄 — "스크립트" 카드 (왼쪽 위 — 예전 ImGui 창의 처음 자리 10, 60 · 너비 320, UI 단위)
    constexpr double kX = 10, kY = 60, kW = 320, kPad = 8;
    const double lineH = kEm * 1.25;
    const double h = kPad * 2 + lineH * static_cast<double>(info.lines.size() + 1);
    out.push_back(gui::PushClip{{kX, kY, kW, h}});
    out.push_back(gui::FillRect{{kX, kY, kW, h}, {24, 26, 30, 220}});
    put(kX + kPad, kY + kPad, "스크립트", {170, 176, 186, 255}, text.measure("스크립트", kEm));
    for (usize i = 0; i < info.lines.size(); ++i) {
        put(kX + kPad, kY + kPad + lineH * static_cast<double>(i + 1), info.lines[i], {235, 237, 240, 255},
            text.measure(info.lines[i], kEm));
    }
    out.push_back(gui::PopClip{});
}

} // namespace sbx::client
