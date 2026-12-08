#include "apps/client/ui/GameUiFrame.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "apps/client/ui/GameUiGraphics.hpp"
#include "foundation/log/Log.hpp"

namespace sbx::client {

using namespace sbx::platform;

// 콘텐츠 표시 이름의 "@<키>" (v0.7 M4-T1 — 20 5장): 게임 모드 · 결과 팀 · 점수 줄 · 행동
void GameUiFrame::localize(GameInfo& game) const {
    game.modeName = m_layer.displayName(game.modeName);
    game.team = m_layer.displayName(game.team);
    for (ScoreRow& r : game.scores) {
        r.name = m_layer.displayName(r.name);
    }
}

void GameUiFrame::localize(ActionsInfo& actions) const {
    for (ActionRow& a : actions.actions) {
        a.name = m_layer.displayName(a.name);
    }
}

// 게임패드 → 게임 UI 키 (v0.7 NG-06 (4) — ADR-0107): 십자 · 왼 스틱 (0.5 를 넘을 때 한 번 — 0.3 아래로 돌아오면 다시) =
// 방향, South (A) = 누르기, East (B) = 놓기, LB · RB = 포커스 앞 · 뒤. 포커스가 없으면 방향 · 누르기는 첫 컨트롤에
// 포커스를 준다 (놓기는 아무것도 아니다). 패드는 아직 게임 키 (ActionMap) 에 없다 — 게임 UI 만 쓴다
void GameUiFrame::routeGamepads(const InputState& raw, std::vector<ui::UiAction>& events) {
    using platform::GamepadAxis;
    using platform::GamepadButton;
    for (usize p = 0; p < platform::kMaxGamepads; ++p) {
        const platform::GamepadState& g = raw.gamepads[p];
        if (!g.connected) {
            m_padStick[p] = 0;
            continue;
        }
        std::vector<ui::UiKey> keys;
        static constexpr std::pair<GamepadButton, ui::UiKey> kButtons[] = {
            {GamepadButton::DpadUp, ui::UiKey::Up},
            {GamepadButton::DpadDown, ui::UiKey::Down},
            {GamepadButton::DpadLeft, ui::UiKey::Left},
            {GamepadButton::DpadRight, ui::UiKey::Right},
            {GamepadButton::South, ui::UiKey::Activate},
            {GamepadButton::East, ui::UiKey::Release},
            {GamepadButton::LeftShoulder, ui::UiKey::Previous},
            {GamepadButton::RightShoulder, ui::UiKey::Next}};
        for (const auto& [b, k] : kButtons) {
            if (g.wasPressed(b)) {
                keys.push_back(k);
            }
        }
        // 왼 스틱 — 큰 축의 방향, 넘을 때 한 번 (히스테리시스 0.5 / 0.3)
        const f32 x = g.axis(GamepadAxis::LeftX);
        const f32 y = g.axis(GamepadAxis::LeftY);
        const f32 ax = x < 0 ? -x : x;
        const f32 ay = y < 0 ? -y : y;
        u8 dir = m_padStick[p];
        if (std::max(ax, ay) > 0.5f) {
            dir = ay >= ax ? (y > 0 ? 1 : 2) : (x < 0 ? 3 : 4);
        } else if (std::max(ax, ay) < 0.3f) {
            dir = 0;
        }
        if (dir != 0 && dir != m_padStick[p]) {
            static constexpr ui::UiKey kDirs[] = {ui::UiKey::Up, ui::UiKey::Down, ui::UiKey::Left, ui::UiKey::Right};
            keys.push_back(kDirs[dir - 1]);
        }
        m_padStick[p] = dir;
        for (const ui::UiKey k : keys) {
            if (!m_layer.hasFocus()) {
                if (k != ui::UiKey::Release && k != ui::UiKey::Previous) {
                    (void)m_layer.key(ui::UiKey::Next, events); // 첫 포커스
                } else if (k == ui::UiKey::Previous) {
                    (void)m_layer.key(k, events);
                }
                continue;
            }
            (void)m_layer.key(k, events);
        }
    }
}

// 게임 UI (v0.7 M3-T3, ADR-0079): 원문이 바뀌면 다시 읽고, 창 크기 (논리 단위) 로 배치, 포인터를 modal
// → menu → 도구 패널 → hud 차례로. 버튼 이벤트: signal = PlayerSignal 명령, action = PlayerAction (자리 = 선택한 개체 →
// 내 개체 → 화면 가운데 — v0.7 M3-T5), ui = 층 안에서 보이기 · 숨기기
bool GameUiFrame::route(IWorldSession& world, const InputState& raw, const GameUiFrameInput& in,
                        const uihost::FontTextMeasure& text) {
    m_layer.setSources(world.gameUi());
    m_layer.setData(world.uiData());
    world.setUiStrings(&m_layer.strings());           // client.uiText · uiFormat (v0.7 M4-T1)
    for (auto& [doc, visible] : world.takeUiShows()) { // client.showUi (v0.7 M3-T4)
        m_layer.apply(ui::UiAction{ui::UiAction::Kind::Ui, std::move(doc), std::nullopt, visible ? "show" : "hide"});
    }
    for (const std::string& w : m_layer.takeWarnings()) {
        log::warn("client", "{}", w);
    }
    if (m_layer.documentCount() == 0) {
        return false;
    }
    const platform::Extent2D logical = in.logical;
    if (!m_glyphs) {
        // 폰트 사슬의 글자 표 (v0.7 M4-T2 (2)) — 창의 글꼴 사슬 (글꼴 파일의 cmap — ADR-0288) 에서 한 번
        const auto inFont = [&text](char32_t c) { return text.hasGlyph(c); };
        m_glyphs.emplace(inFont, inFont(kMissingGlyph) ? kMissingGlyph : U'?');
    }
    m_layer.layout(static_cast<i32>(logical.width), static_cast<i32>(logical.height), in.scale,
                   GameUiTextMeasure{text, &*m_glyphs});
    for (const char32_t cp : m_glyphs->takeMissing()) {
        log::warn("client", "게임 UI 글자 {} 가 어느 폰트에도 없다 — {} 로 그린다 (client.json fonts 에 폰트를 더한다)",
                  describeCodepoint(cp), describeCodepoint(m_glyphs->replacement()));
    }
    std::vector<ui::UiAction> events;
    const ui::UiPointerRoute route = m_layer.route(
        static_cast<i32>(raw.mousePosition.x), static_cast<i32>(raw.mousePosition.y), in.uiWantsMouse,
        raw.pressed(platform::MouseButton::Left), raw.down(platform::MouseButton::Left), events);
    // 키보드 포커스 (v0.7 NG-06 (1) — ADR-0103 4 · 5): 도구 패널이 키보드를 원하지 않을 때 Tab 이 포커스를 주고,
    // 포커스가 있으면 방향 · Enter · Space · Esc 를 게임 UI 가 쓴다 (앱은 그 프레임 키보드를 게임에서 뺀다 — frame).
    // 글자 칸 (NG-06 (2) — ADR-0104): 확정된 글자를 먼저 넣고 (그 프레임의 Enter 보다 앞), Space 는 글자라 누르기가
    // 아니다. Backspace · Delete · Home · End 는 편집
    if (!in.uiWantsKeyboard) {
        const auto keyPress = [&](platform::Key k) { return raw.pressed(k) || raw.repeated(k); };
        (void)m_layer.text(raw.text);
        if (keyPress(platform::Key::Tab)) {
            (void)m_layer.key(raw.modifiers().shift() ? ui::UiKey::Previous : ui::UiKey::Next, events);
        }
        if (m_layer.hasFocus()) {
            const bool editing = m_layer.editingText();
            const std::pair<platform::Key, ui::UiKey> keys[] = {{platform::Key::Up, ui::UiKey::Up},
                                                                {platform::Key::Down, ui::UiKey::Down},
                                                                {platform::Key::Left, ui::UiKey::Left},
                                                                {platform::Key::Right, ui::UiKey::Right},
                                                                {platform::Key::Enter, ui::UiKey::Activate},
                                                                {platform::Key::KpEnter, ui::UiKey::Activate},
                                                                {platform::Key::Space, ui::UiKey::Activate},
                                                                {platform::Key::Escape, ui::UiKey::Release},
                                                                {platform::Key::Backspace, ui::UiKey::Backspace},
                                                                {platform::Key::Delete, ui::UiKey::Delete},
                                                                {platform::Key::Home, ui::UiKey::Home},
                                                                {platform::Key::End, ui::UiKey::End}};
            for (const auto& [k, u] : keys) {
                if (keyPress(k) && !(editing && k == platform::Key::Space)) {
                    (void)m_layer.key(u, events);
                }
            }
        }
        routeGamepads(raw, events);
    }
    for (const ui::UiAction& e : events) {
        if (e.kind == ui::UiAction::Kind::Signal) {
            world.playerSignal(e.target, e.value.value_or(0));
        } else if (e.kind == ui::UiAction::Kind::Action) {
            // 위치 없는 버튼 행동 (v0.7 M3-T5): 선택한 개체 → 내 개체 → 화면 가운데
            world.playerAction(e.target,
                                         world.uiActionPoint().value_or(in.fallbackPoint));
        } else if (e.kind == ui::UiAction::Kind::Game) {
            // 게임 진행 버튼 (v0.12 — "다시 하기"): 게임 패널의 시작 · 중단 · 재시작과 같은 명령 (권한은 서버)
            world.gameCommand(e.op == "start"   ? GameCommand::Start
                                        : e.op == "abort" ? GameCommand::Abort
                                                          : GameCommand::Restart);
        }
    }
    // 휠 (v0.7 NG-06 (3b)): 포인터 아래 scroll 이 쓰면 게임 (카메라 확대) 에 주지 않는다
    const bool wheelUsed =
        !in.uiWantsMouse &&
        m_layer.wheel(static_cast<i32>(raw.mousePosition.x), static_cast<i32>(raw.mousePosition.y), raw.wheel.y);
    return route.captured || wheelUsed;
}

void GameUiFrame::draw(std::vector<graphics_ui::core::RenderCommand>& out, double toUi, const uihost::FontTextMeasure& text) {
    if (m_layer.documentCount() == 0) {
        return;
    }
    const GameUiTextMeasure measure(text, m_glyphs ? &*m_glyphs : nullptr); // 글자 칸 캐럿 (v0.7 NG-06 (2))
    GameUiCommandRenderer renderer(out, toUi, measure, m_glyphs ? &*m_glyphs : nullptr);
    m_layer.draw(renderer, &measure);
}

} // namespace sbx::client
