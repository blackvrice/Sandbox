#pragma once
// 게임 UI 그리기 (ui::IUiRenderer — ADR-0079 4) → GraphicsUI 그리기 명령 (UI-R6-03, ADR-0196). 게임 UI 의 배치 · 그리기 규칙은 ui/
// 그대로 두고, 그 호출을 패널 PaintList 에 넣을 FillRect · DrawText 로 바꾼다. 디자이너 미리보기가 쓰고, 게임 런타임이 GraphicsUI
// 렌더러를 쓰게 되면 (UI-R7-01) 같은 것을 쓴다.
//
//   좌표   게임 UI 좌표 (해상도 픽셀) × zoom + origin = 패널 상자 안 좌표
//   clip   GraphicsUI 의 패널 명령에는 명령마다 clip 이 없다 — 사각형은 clip 과 겹친 부분만, 글자는 clip 밖이면 버리고 상자를 clip 안으로
//          줄인다 (상자 전체 clip 은 PaintList 가 한다)
//   테두리 FillRect 넷 (안쪽으로 width) · image = 텍스처 경로 (UI-R1-10) 전까지 대체 색 사각형 (머티리얼 이름은 그리지 않는다)

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <graphics-ui/core/render.hpp>

#include "ui/render/UiDraw.hpp"

namespace sbx::editor::gui {

namespace gui = graphics_ui::core;

class UiPaintRenderer final : public ui::IUiRenderer {
public:
    static constexpr ui::UiColor kImageColor{90, 100, 120, 255}; // 이미지 대체 색

    UiPaintRenderer(double originX, double originY, double zoom, gui::FontId font)
        : m_x(originX), m_y(originY), m_zoom(zoom), m_font(font) {}

    void fillRect(const ui::UiRect& rect, ui::UiColor color, const ui::UiRect& clip) override {
        if (const auto r = clipped(rect, clip)) {
            m_out.push_back(gui::FillRect{*r, rgba(color)});
        }
    }
    void strokeRect(const ui::UiRect& rect, ui::UiColor color, f32 width, const ui::UiRect& clip) override {
        const i32 w = std::max(1, static_cast<i32>(width + 0.5f));
        const i32 iw = std::min(w, std::max(1, rect.w / 2));
        const i32 ih = std::min(w, std::max(1, rect.h / 2));
        fillRect({rect.x, rect.y, rect.w, ih}, color, clip);
        fillRect({rect.x, rect.y + rect.h - ih, rect.w, ih}, color, clip);
        fillRect({rect.x, rect.y + ih, iw, rect.h - 2 * ih}, color, clip);
        fillRect({rect.x + rect.w - iw, rect.y + ih, iw, rect.h - 2 * ih}, color, clip);
    }
    void text(const ui::UiRect& rect, std::string_view text, f32 fontSize, ui::UiColor color, const ui::UiRect& clip) override {
        const auto r = clipped(rect, clip);
        if (!r || text.empty()) {
            return;
        }
        // 글자의 위 · 왼쪽은 원래 자리 (clip 이 자른 만큼 밀지 않는다) — 너비 · 높이만 clip 안으로
        gui::LayoutRect b = place(rect);
        b.width = std::max(0.0, r->x + r->width - b.x);
        b.height = std::max(0.0, r->y + r->height - b.y);
        if (b.width <= 0 || b.height <= 0 || b.x >= r->x + r->width || b.y >= r->y + r->height) {
            return;
        }
        m_out.push_back(gui::DrawText{b, m_font, static_cast<double>(fontSize) * m_zoom, std::string(text), rgba(color)});
    }
    void image(const ui::UiRect& rect, std::string_view, const ui::UiRect& clip) override { fillRect(rect, kImageColor, clip); }

    [[nodiscard]] const std::vector<gui::DrawCommand>& commands() const noexcept { return m_out; }
    [[nodiscard]] std::vector<gui::DrawCommand> take() { return std::move(m_out); }

private:
    [[nodiscard]] static gui::RenderColor rgba(ui::UiColor c) { return {c[0], c[1], c[2], c[3]}; }
    [[nodiscard]] gui::LayoutRect place(const ui::UiRect& r) const {
        return {m_x + r.x * m_zoom, m_y + r.y * m_zoom, std::max(0, r.w) * m_zoom, std::max(0, r.h) * m_zoom};
    }
    // rect ∩ clip (패널 좌표) — 비면 없음
    [[nodiscard]] std::optional<gui::LayoutRect> clipped(const ui::UiRect& rect, const ui::UiRect& clip) const {
        const i32 x0 = std::max(rect.x, clip.x);
        const i32 y0 = std::max(rect.y, clip.y);
        const i32 x1 = std::min(rect.x + rect.w, clip.x + clip.w);
        const i32 y1 = std::min(rect.y + rect.h, clip.y + clip.h);
        if (x1 <= x0 || y1 <= y0) {
            return std::nullopt;
        }
        return place({x0, y0, x1 - x0, y1 - y0});
    }

    double m_x, m_y, m_zoom;
    gui::FontId m_font;
    std::vector<gui::DrawCommand> m_out;
};

} // namespace sbx::editor::gui
