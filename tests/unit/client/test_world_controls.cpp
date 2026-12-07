// 월드 입력 부품 (APP-B-02 조각 4, ADR-0252 — Application 없이): CameraControl (처음 = 월드 전체 · camera_start 는 월드마다 한 번 ·
// Home · 키 이동 · 휠), BoxSelect (점 · 4 px 넘게 끌면 박스 · Shift 더하기 · Esc 해제 · 끄는 박스 그리기), PlayInput (행동 키 이름표 ·
// play.action.<id> → 커서 자리 · 역할이 없으면 보내지 않음 · 게임 키가 없어지면 빈 표 · 엔진 맵이 바뀌면 다시)
#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "apps/client/DefaultInput.hpp"
#include "apps/client/WorldControls.hpp"

using namespace sbx;
using namespace sbx::client;
using namespace sbx::platform;

namespace {

class FakeSession final : public IWorldSession {
public:
    std::optional<CameraStart> start;
    std::optional<ActionsInfo> acts;
    std::vector<std::pair<std::string, Vec2>> sent;
    std::vector<std::pair<Vec2, bool>> points;
    std::vector<std::pair<render::WorldRect, bool>> boxes;
    int cleared = 0;

    void update(f64) override {}
    void extract(render::RenderWorld&) override {}
    [[nodiscard]] render::WorldRect bounds() const override { return {{-64.f, -64.f}, {64.f, 64.f}}; }
    void togglePause() override {}
    void stepOnce() override {}
    void changeSpeed(int) override {}
    [[nodiscard]] std::string status() const override { return "fake"; }
    [[nodiscard]] std::optional<ActionsInfo> playerActions() const override { return acts; }
    void playerAction(std::string id, Vec2 world) override { sent.emplace_back(std::move(id), world); }
    [[nodiscard]] std::optional<CameraStart> cameraStart() const override { return start; }
    void selectAt(Vec2 world, bool additive) override { points.emplace_back(world, additive); }
    void selectBox(render::WorldRect area, bool additive) override { boxes.emplace_back(area, additive); }
    void clearSelection() override { ++cleared; }
};

render::Camera2D camera() {
    render::Camera2D cam;
    cam.viewportWidth = 800;
    cam.viewportHeight = 600;
    return cam;
}

ActionMap engineKeys() {
    auto m = ActionMap::parse(defaultInputJson(), "<시험>");
    REQUIRE(m.has_value());
    return std::move(*m);
}

} // namespace

TEST_SUITE("client") {
    TEST_CASE("world controls: CameraControl — 처음은 월드 전체, camera_start 는 월드마다 한 번 · Home, 키 이동 · 휠") {
        FakeSession world;
        render::Camera2D cam = camera();
        CameraControl c;
        c.update(cam, world, {});
        CHECK(cam.center.x == doctest::Approx(0.f));
        CHECK(cam.pixelsPerUnit < 600.f / 128.f); // 월드 전체 (128 칸) 가 세로에 든다

        world.start = CameraStart{{10.f, 5.f}, 30.f, 1};
        c.update(cam, world, {});
        CHECK(cam.center.x == doctest::Approx(10.f));
        CHECK(cam.pixelsPerUnit == doctest::Approx(20.f)); // 600 px / 30 칸
        cam.center = {0.f, 0.f};
        c.update(cam, world, {}); // 같은 월드 — 다시 맞추지 않는다
        CHECK(cam.center.x == doctest::Approx(0.f));
        CameraInput home;
        home.reset = true;
        c.update(cam, world, home); // Home
        CHECK(cam.center.x == doctest::Approx(10.f));

        const Vec2 before = cam.center;
        CameraInput pan;
        pan.panRight = true;
        pan.dt = 0.5;
        c.update(cam, world, pan);
        CHECK(cam.center.x > before.x); // 오른쪽으로 간다
        const f32 ppu = cam.pixelsPerUnit;
        CameraControl::zoom(cam, {400.f, 300.f}, 1.f);
        CHECK(cam.pixelsPerUnit == doctest::Approx(ppu * 1.15f));
        CameraControl::zoom(cam, {400.f, 300.f}, 0.f);
        CHECK(cam.pixelsPerUnit == doctest::Approx(ppu * 1.15f));
    }

    TEST_CASE("world controls: BoxSelect — 점 · 박스 (4 px 넘게) · 더하기 · Esc · 끄는 박스 그리기") {
        FakeSession world;
        render::Camera2D cam = camera();
        cam.pixelsPerUnit = 10.f;
        BoxSelect b;
        CHECK_FALSE(b.update(world, cam, {400.f, 300.f}, true, false, true, false)); // 누름
        CHECK(b.update(world, cam, {402.f, 301.f}, false, false, false, false));     // 2 px 움직이고 뗌 = 점
        REQUIRE(world.points.size() == 1);
        CHECK(world.points[0].first.x == doctest::Approx(0.2f));
        CHECK_FALSE(world.points[0].second);

        CHECK_FALSE(b.update(world, cam, {400.f, 300.f}, false, true, true, false)); // Shift 누름
        CHECK_FALSE(b.update(world, cam, {450.f, 350.f}, false, false, true, false)); // 끄는 중
        render::RenderWorld rw;
        rw.camera = cam;
        b.drawOverlay(rw);
        CHECK_FALSE(rw.selection.empty());
        CHECK(b.update(world, cam, {450.f, 350.f}, false, false, false, false)); // 뗌 = 박스
        REQUIRE(world.boxes.size() == 1);
        CHECK(world.boxes[0].second); // 더하기
        render::RenderWorld after;
        after.camera = cam;
        b.drawOverlay(after);
        CHECK(after.selection.empty());

        CHECK(b.update(world, cam, {0.f, 0.f}, false, false, false, true)); // Esc
        CHECK(world.cleared == 1);
    }

    TEST_CASE("world controls: PlayInput — 이름표 · 커서 자리 행동 · 역할 · 없어지면 빈 표 · 엔진 맵이 바뀌면 다시") {
        FakeSession world;
        ActionsInfo acts;
        acts.actions = {{"eco.feed", "먹이 주기", 3, 2}, {"eco.trap", "덫", 1, 1}};
        acts.packInput = {{"eco", R"({"format": "sandbox.input", "version": 1,
                                     "actions": {"play.action.eco.feed": ["Q"]}})"}};
        acts.canAct = false;
        world.acts = acts;
        const ActionMap engine = engineKeys();
        render::Camera2D cam = camera();
        cam.pixelsPerUnit = 10.f;
        PlayInput play;
        InputState q;
        q.keyDown.set(static_cast<usize>(Key::Q));
        q.keyPressed.set(static_cast<usize>(Key::Q));

        auto labels = play.update(world, engine, q, false, 1.0 / 60, cam, {410.f, 300.f}, true);
        REQUIRE(labels.has_value());
        CHECK(labels->size() == 1);
        CHECK(labels->at("eco.feed") == "Q");
        CHECK(world.sent.empty()); // 역할 없음
        CHECK(play.map().find("play.action.eco.feed").has_value());

        world.acts->canAct = true;
        InputState none;
        CHECK_FALSE(play.update(world, engine, none, false, 1.0 / 60, cam, {410.f, 300.f}, true).has_value()); // 그대로
        CHECK_FALSE(play.update(world, engine, q, false, 1.0 / 60, cam, {410.f, 300.f}, true).has_value());
        REQUIRE(world.sent.size() == 1);
        CHECK(world.sent[0].first == "eco.feed");
        CHECK(world.sent[0].second.x == doctest::Approx(1.f)); // 커서 자리 (10 px / 10 ppu)

        play.invalidate(); // 엔진 맵이 바뀌었다 — 이름표를 다시
        CHECK(play.update(world, engine, none, false, 1.0 / 60, cam, {}, true).has_value());

        world.acts.reset(); // 게임 키가 없어졌다
        labels = play.update(world, engine, none, false, 1.0 / 60, cam, {}, true);
        REQUIRE(labels.has_value());
        CHECK(labels->empty());
        CHECK_FALSE(play.update(world, engine, none, false, 1.0 / 60, cam, {}, true).has_value());
    }
}
