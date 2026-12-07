// 게임 앱 부품 (APP-B-02 조각 3, ADR-0251 — Application 에서 꺼낸 것을 따로): AppStateMachine (요청은 프레임 경계에서 · Shutdown 우선 ·
// Play/Edit 는 InWorld 에서만), FrameTimingStats (0.5 초 평균 · 전체 · 상위 %), KeyRebinder (잡기 · Esc 취소 · UI 위 마우스 무시 ·
// 되돌리기 · 안전 모드 저장)
#include <doctest/doctest.h>

#include <string>

#include "apps/client/AppStates.hpp"
#include "apps/client/DefaultInput.hpp"
#include "apps/client/ui/KeysPanel.hpp"

using namespace sbx;
using namespace sbx::client;
using namespace sbx::platform;

namespace {

ActionMap engineDefaults() {
    auto m = ActionMap::parse(defaultInputJson(), "<시험>");
    REQUIRE(m.has_value());
    return std::move(*m);
}

std::string keysOf(const ActionMap& map, std::string_view action) {
    const auto id = map.find(action);
    REQUIRE(id.has_value());
    std::string out;
    for (const Binding& b : map.bindings(*id)) {
        out += (out.empty() ? "" : " / ") + bindingName(b);
    }
    return out;
}

} // namespace

TEST_SUITE("client") {
    TEST_CASE("app states: 요청은 applyPending 에서 · Shutdown 이 이긴다 · Play/Edit 는 InWorld 에서만") {
        AppStateMachine m;
        CHECK(m.state() == AppState::Boot);
        CHECK_FALSE(m.pending());
        CHECK_FALSE(m.request(AppState::InWorld).has_value()); // Boot → InWorld 는 없다
        REQUIRE(m.request(AppState::MainMenu).has_value());
        CHECK(m.state() == AppState::Boot); // 아직 적용 전
        CHECK(m.pending());
        CHECK(m.applyPending() == AppState::MainMenu);
        CHECK_FALSE(m.applyPending().has_value());
        CHECK_FALSE(m.setWorldMode(WorldMode::Edit).has_value()); // InWorld 가 아니다
        REQUIRE(m.request(AppState::Connecting).has_value());
        (void)m.applyPending();
        REQUIRE(m.request(AppState::InWorld).has_value());
        (void)m.applyPending();
        REQUIRE(m.setWorldMode(WorldMode::Edit).has_value());
        CHECK(m.mode() == WorldMode::Edit);
        REQUIRE(m.request(AppState::Shutdown).has_value());
        CHECK_FALSE(m.request(AppState::MainMenu).has_value()); // 이미 종료 중
        CHECK(m.applyPending() == AppState::Shutdown);
        CHECK_FALSE(m.request(AppState::MainMenu).has_value());
    }

    TEST_CASE("app states: FrameTimingStats — 0.5 초마다 평균, 전체 평균과 상위 0.1 %") {
        FrameTimingStats t;
        CHECK(t.total().frames == 0);
        for (int i = 0; i < 99; ++i) {
            t.add(0.004, 0.001, 0.0005, 0.002); // 4 ms 프레임 99 개 (0.396 초 — 아직 창 안)
        }
        CHECK(t.recent().frames == 0);
        t.add(0.2, 0.001, 0.0005, 0.002); // 느린 프레임 하나로 0.5 초를 넘는다 (0.596 초)
        CHECK(t.recent().frames == 100);
        CHECK(t.recent().frameMs == doctest::Approx(5.96));
        CHECK(t.recent().worldMs == doctest::Approx(1.0));
        const FrameTimings total = t.total();
        CHECK(total.frames == 100);
        CHECK(total.renderMs == doctest::Approx(2.0));
        CHECK(total.p999FrameMs == doctest::Approx(200.0)); // 100 개의 0.1 % = 가장 느린 것
        CHECK(total.p99FrameMs >= 4.0);
        t.add(0.004, 0.001, 0.0005, 0.002);
        CHECK(t.recent().frames == 100); // 다음 창은 아직
        CHECK(t.total().frames == 101);
    }

    TEST_CASE("app states: KeyRebinder — 잡기 · Esc 취소 · UI 위 마우스 무시 · 되돌리기 · 안전 모드는 저장하지 않는다") {
        const ActionMap defs = engineDefaults();
        KeyRebinder r(defs, defs, {}); // 저장 파일 없음 = 안전 모드
        CHECK_FALSE(r.canSave());
        InputState q;
        q.keyPressed.set(static_cast<usize>(Key::Q));
        CHECK_FALSE(r.capture(q, false)); // 바꾸는 중이 아니면 아무것도
        CHECK_FALSE(r.apply({KeysPanelRequest::Kind::Capture, "camera.reset"}));
        CHECK(r.capturing());
        InputState mouse;
        mouse.buttonPressed[static_cast<usize>(MouseButton::Middle)] = true;
        CHECK_FALSE(r.capture(mouse, true)); // 패널 위를 누른 것 — 바인딩이 아니다
        CHECK(r.capturing());
        InputState esc;
        esc.keyPressed.set(static_cast<usize>(Key::Escape));
        CHECK_FALSE(r.capture(esc, false));
        CHECK_FALSE(r.capturing());
        CHECK(r.panel().status == "camera.reset — 바꾸지 않았다");
        CHECK_FALSE(r.apply({KeysPanelRequest::Kind::Capture, "camera.reset"}));
        CHECK(r.capture(q, false)); // 바뀌었다 — 앱이 맵을 다시 쓴다
        CHECK_FALSE(r.capturing());
        CHECK(keysOf(r.editor().current(), "camera.reset") == "Q");
        CHECK(r.panel().status == "camera.reset = Q");
        CHECK(r.editor().dirty());
        CHECK_FALSE(r.apply({KeysPanelRequest::Kind::Save, {}}));
        CHECK(r.panel().status == "안전 모드 — 저장하지 않는다");
        CHECK(r.editor().dirty());
        CHECK(r.apply({KeysPanelRequest::Kind::Reset, "camera.reset"}));
        CHECK(keysOf(r.editor().current(), "camera.reset") == keysOf(defs, "camera.reset"));
    }
}
