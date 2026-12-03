// 게임의 월드 프레임 (APP-B-02 조각 6, ADR-0258 — Application 없이): 게임 키 찾기 · 뷰포트, 월드 입력 차례 (시뮬레이션 키 · 격자 ·
// 자세히 · 박스 선택 ↔ 에디터 훅 · 쥔 행동 클릭 · Esc 로 놓기), step (stepWorld + 끄는 박스 · 소리 수), 구간 시간 더하기
#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "apps/client/DefaultInput.hpp"
#include "apps/client/GameWorldFrame.hpp"

using namespace sbx;
using namespace sbx::client;
using namespace sbx::platform;

namespace {

class FrameSession final : public IWorldSession {
public:
    int pauses = 0, steps = 0, speed = 0, updates = 0, extracts = 0;
    std::vector<bool> details;
    std::vector<std::pair<std::string, Vec2>> acted;
    std::vector<std::pair<Vec2, bool>> points;
    std::vector<std::string> sounds;

    void update(f64) override { ++updates; }
    void extract(render::RenderWorld&) override { ++extracts; }
    [[nodiscard]] render::WorldRect bounds() const override { return {{-64.f, -64.f}, {64.f, 64.f}}; }
    void togglePause() override { ++pauses; }
    void stepOnce() override { ++steps; }
    void changeSpeed(int dir) override { speed += dir; }
    [[nodiscard]] std::string status() const override { return "frame"; }
    void setDetailOverlay(bool on) override { details.push_back(on); }
    void playerAction(std::string id, Vec2 world) override { acted.emplace_back(std::move(id), world); }
    void selectAt(Vec2 world, bool additive) override { points.emplace_back(world, additive); }
    [[nodiscard]] std::vector<std::string> takeScriptSounds() override { return std::exchange(sounds, {}); }
};

ActionMap engineKeys() {
    auto m = ActionMap::parse(defaultInputJson(), "<시험>");
    REQUIRE(m.has_value());
    return std::move(*m);
}

// 한 프레임: 키 · 왼쪽 버튼을 이 프레임에 누르고 (pressed + down) 엔진 키 상태를 맞춘다
struct Frame {
    InputState in;
    ActionState keys;
    void press(Key k) {
        in.keyDown.set(static_cast<usize>(k));
        in.keyPressed.set(static_cast<usize>(k));
    }
    void click() {
        in.buttonDown[static_cast<usize>(MouseButton::Left)] = true;
        in.buttonPressed[static_cast<usize>(MouseButton::Left)] = true;
    }
    void release() {
        in.buttonReleased[static_cast<usize>(MouseButton::Left)] = true;
    }
    GameWorldInput input(const ActionMap& map) {
        keys.update(map, in);
        GameWorldInput g;
        g.keys = &keys;
        g.engine = &map;
        g.downstream = &in;
        g.contentScale = 1.f;
        g.dt = 1.0 / 60.0;
        return g;
    }
    void next() { in = InputState{}; }
};

} // namespace

TEST_SUITE("client") {
    TEST_CASE("game world frame: game keys, viewport, sim keys · grid · details toggles") {
        const ActionMap map = engineKeys();
        GameWorldFrame g;
        g.lookupKeys(map);
        CHECK(g.keys().quit.has_value());
        CHECK(g.keys().escape.has_value());
        CHECK(g.keys().select.has_value());
        CHECK(g.keys().pause.has_value());
        CHECK(g.keys().toggleGrid.has_value());
        g.syncViewport({0, 0});
        CHECK(g.camera().viewportWidth == 1u); // 0 이면 1
        g.syncViewport({800, 600});
        CHECK(g.camera().viewportHeight == 600u);

        FrameSession world;
        std::string armed;
        Frame f;
        f.press(Key::Space);
        f.press(Key::G);
        f.press(Key::V);
        f.press(Key::Equal);
        const bool gridBefore = g.renderWorld().overlay.grid;
        GameWorldInputResult r = g.input(world, f.input(map), armed);
        CHECK(world.pauses == 1);
        CHECK(world.speed == 1);
        CHECK(r.titleDirty);
        CHECK(g.renderWorld().overlay.grid != gridBefore);
        REQUIRE(world.details.size() == 1);
        CHECK_FALSE(world.details[0]); // 처음은 켬 → V 로 끔
        CHECK_FALSE(g.detailOverlay());
        // 같은 값이면 세션에 다시 알리지 않는다 (패널 · 보기 메뉴)
        g.setDetailOverlay(world, false);
        CHECK(world.details.size() == 1);
        g.setDetailOverlay(world, true);
        CHECK(world.details.size() == 2);
    }

    TEST_CASE("game world frame: click = box select, editor hook takes it instead, armed action click · Esc") {
        const ActionMap map = engineKeys();
        GameWorldFrame g;
        g.lookupKeys(map);
        g.syncViewport({800, 600});
        g.camera().pixelsPerUnit = 10.f;
        FrameSession world;
        std::string armed;
        Frame f;
        f.in.mousePosition = {400.f, 300.f};
        f.click();
        (void)g.input(world, f.input(map), armed);
        f.next();
        f.in.mousePosition = {400.f, 300.f};
        f.release();
        const GameWorldInputResult up = g.input(world, f.input(map), armed);
        REQUIRE(world.points.size() == 1); // 점 선택
        CHECK(up.titleDirty);

        // 에디터 훅이 있으면 박스 선택은 클릭을 받지 않는다 — 훅이 카메라 · 커서 픽셀을 받는다
        int hooked = 0;
        Vec2 hookMouse;
        const WorldPointerHook hook = [&](render::Camera2D&, Vec2 mousePx) {
            ++hooked;
            hookMouse = mousePx;
            return true;
        };
        f.next();
        f.in.mousePosition = {100.f, 50.f};
        f.click();
        const GameWorldInputResult h = g.input(world, f.input(map), armed, hook);
        CHECK(hooked == 1);
        CHECK(hookMouse.x == doctest::Approx(100.f));
        CHECK(h.titleDirty);
        f.next();
        f.release();
        (void)g.input(world, f.input(map), armed, hook);
        CHECK(world.points.size() == 1);

        // 행동을 쥐면 클릭 = 그 자리의 PlayerAction (훅 · 선택 없음), Esc = 놓기
        armed = "dig";
        f.next();
        f.in.mousePosition = {400.f, 300.f};
        f.click();
        (void)g.input(world, f.input(map), armed, hook);
        REQUIRE(world.acted.size() == 1);
        CHECK(world.acted[0].first == "dig");
        CHECK(hooked == 2); // 앞의 두 프레임 (누름 · 뗌) 뿐 — 행동 클릭은 훅에 가지 않는다
        f.next();
        f.press(Key::Escape);
        (void)g.input(world, f.input(map), armed, hook);
        CHECK(armed.empty());
        CHECK(world.acted.size() == 1);
    }

    TEST_CASE("game world frame: step — stepWorld, script sounds total, timings") {
        GameWorldFrame g;
        g.syncViewport({800, 600});
        FrameSession world;
        world.sounds = {"a", "b", "c"};
        const WorldStepResult s = g.step(world, 1.0 / 60.0, true);
        CHECK(world.updates == 1);
        CHECK(world.extracts == 1);
        CHECK(s.scriptSounds == 3);
        CHECK(g.scriptSoundEvents() == 3);
        (void)g.step(world, 1.0 / 60.0, false);
        CHECK(g.scriptSoundEvents() == 3);
        for (int i = 0; i < 40; ++i) {
            g.addTimings(1.0 / 60.0, s, 0.001);
        }
        CHECK(g.stats().total().frames == 40);
    }
}
