#pragma once
// 게임 UI 한 프레임 (APP-B-02 조각 3 — Application 에서 꺼냄, ADR-0251): 게임 UI 층 (HUD · 메뉴 · 버튼 — v0.7 M3-T3) · 폰트 사슬
// 글자 덮기 · 게임패드 스틱 방향. 세션 → 층 (원문 · 데이터 · 문자열 · 보이기), 배치, 포인터 · 키보드 · 패드 → 버튼 이벤트를 세션
// 명령으로, GraphicsUI 그리기 명령으로 (GameUiGraphics — 앱의 창 frame 이 Studio 작업 공간 · Player 화면 아래에 잇는다, ADR-0288).
// 게임 층 (GenesyraClientGame) — Studio 를 모른다.

#include <array>
#include <optional>
#include <vector>

#include <graphics-ui/core/render.hpp>

#include "apps/client/WorldSession.hpp"
#include "apps/client/presentation/GameUiLayer.hpp"
#include "apps/client/ui/FontFallback.hpp"
#include "platform/common/Gamepad.hpp"
#include "platform/common/InputSystem.hpp"
#include "platform/common/PlatformEvent.hpp"
#include "uihost/FontTextMeasure.hpp"

namespace sbx::client {

// 그 프레임의 호스트 UI (Studio 작업 공간 · Player 화면) 상태 · 창 — route 가 받는다
struct GameUiFrameInput {
    platform::Extent2D logical; // 창 크기 (논리 단위)
    f32 scale = 1.f;            // 게임 UI 배율 (v0.7 M4-T4)
    bool uiWantsMouse = false;  // 호스트 UI 가 마우스를 쓴다
    bool uiWantsKeyboard = false;
    Vec2 fallbackPoint; // 위치 없는 버튼 행동의 마지막 자리 (화면 가운데 — 카메라 중심)
};

class GameUiFrame {
public:
    [[nodiscard]] GameUiLayer& layer() noexcept { return m_layer; }
    [[nodiscard]] const GameUiLayer& layer() const noexcept { return m_layer; }
    // text = 창의 글자 재기 (글꼴 사슬 — 글자 덮기도 그 cmap). 참 = 게임 UI 가 마우스를 잡았다 (버튼 위 · 휠을 썼다)
    bool route(IWorldSession& world, const platform::InputState& raw, const GameUiFrameInput& in,
               const uihost::FontTextMeasure& text);
    // GraphicsUI 명령을 out 에 (UI 단위 — toUi = 1 / 창의 UI 배율). 문서가 없으면 아무것도. route 와 같은 text
    void draw(std::vector<graphics_ui::core::RenderCommand>& out, double toUi, const uihost::FontTextMeasure& text);
    // 콘텐츠 표시 이름의 "@<키>" (v0.7 M4-T1 — 20 5장): 게임 모드 · 결과 팀 · 점수 줄 · 행동
    void localize(GameInfo& game) const;
    void localize(ActionsInfo& actions) const;

private:
    void routeGamepads(const platform::InputState& raw, std::vector<ui::UiAction>& events);

    GameUiLayer m_layer;
    std::optional<GlyphCoverage> m_glyphs; // 게임 UI 글자의 폰트 사슬 덮기 (v0.7 M4-T2 (2) — 첫 배치에서)
    // 게임패드 왼 스틱의 지난 방향 (0 없음 · 1 위 · 2 아래 · 3 왼 · 4 오른 — 넘어갈 때 한 번만 UiKey, v0.7 NG-06 (4))
    std::array<u8, platform::kMaxGamepads> m_padStick{};
};

} // namespace sbx::client
