// 게임 앱의 UI (UI-R7-01, ADR-0288 — ImGui 대신 GraphicsUI 창 frame): 입력 가로채기 (I1 — 작업 공간 위 클릭은 월드에 가지 않는다) ·
// F1 · 프레임 시간 고리 · 그린 화면 이름, 게임 UI 의 GraphicsUI 명령 (clip 묶기 · 안쪽 테두리 · 배율 · 대체 글자 · 머티리얼 색).
// 창 · GPU 없이 (HeadlessWindow + 헤드리스 GuiWindowHost).
#include <doctest/doctest.h>

#include <string>
#include <variant>
#include <vector>

#include "apps/client/Application.hpp"
#include "apps/client/DefaultInput.hpp"
#include "apps/client/ui/GameUiGraphics.hpp"
#include "apps/client/ui/StudioPanelState.hpp"
#include "apps/shell/GuiWindowHost.hpp"
#include "platform/audio/NullAudioBackend.hpp"
#include "platform/common/HeadlessWindow.hpp"

using namespace sbx;
using namespace sbx::client;
using namespace sbx::platform;

namespace {

ActionMap defaults() {
    auto m = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
    REQUIRE(m.has_value());
    return std::move(*m);
}

struct WorldStub final : IWorldSession {
    int picks = 0, pauses = 0;
    void update(f64) override {}
    void extract(render::RenderWorld&) override {}
    [[nodiscard]] render::WorldRect bounds() const override { return {{0, 0}, {64, 64}}; }
    void togglePause() override { ++pauses; }
    void stepOnce() override {}
    void changeSpeed(int) override {}
    [[nodiscard]] std::string status() const override { return "stub"; }
    void selectAt(Vec2, bool) override { ++picks; }
    [[nodiscard]] WorldInfo info() const override {
        WorldInfo i;
        i.name = "stub";
        i.tick = 42;
        i.entities = 7;
        i.ticksPerSecond = 30;
        i.targetTicksPerSecond = 30;
        return i;
    }
};

template <class T>
usize countOf(const std::vector<gui::RenderCommand>& cmds) {
    usize n = 0;
    for (const gui::RenderCommand& c : cmds) {
        n += std::holds_alternative<T>(c) ? 1 : 0;
    }
    return n;
}

} // namespace

TEST_SUITE("client") {

    TEST_CASE("app with ui: workspace drawn, clicks over it do not reach the world (I1), F1 hides it") {
        // 예전 ImGui 개발자 창 대신 GraphicsUI 작업 공간 (UI-R10-01, ADR-0287) — 왼쪽 위 (메뉴 · 툴바) 는 작업 공간이 가져간다
        HeadlessWindow window;
        NullAudioBackend audio;
        audio.init({});
        appshell::GuiWindowHost layer(window, appshell::GameLayer{}); // 헤드리스 창 frame (ADR-0288)
        WorldStub world;
        AppConfig cfg;
        cfg.world = &world;
        cfg.ui = &layer;
        cfg.fixedDt = 1.0 / 60.0;
        Application app(window, defaults(), audio, cfg);
        for (int i = 0; i < 4; ++i) {
            REQUIRE(app.frame()); // Boot → … → InWorld
        }
        REQUIRE(app.state() == AppState::InWorld);
        CHECK(app.panels().visible);
        CHECK(app.panels().count >= 1);

        window.inject(MouseMove{{40, 12}, {0, 0}});
        REQUIRE(app.frame());
        window.inject(MouseButtonDown{MouseButton::Left, {40, 12}});
        REQUIRE(app.frame());
        window.inject(MouseButtonUp{MouseButton::Left, {40, 12}});
        REQUIRE(app.frame());
        CHECK(world.picks == 0);

        // F1: 작업 공간 숨기기 → 같은 자리 클릭이 월드로 간다. 누른 뒤 키는 작업 공간이 가진다 (ADR-0187) — Esc 로 장면에 돌려준다
        window.inject(KeyDown{Key::Escape, 0, {}, false});
        window.inject(KeyUp{Key::Escape, 0, {}});
        REQUIRE(app.frame());
        window.inject(KeyDown{Key::F1, 0, {}, false});
        window.inject(KeyUp{Key::F1, 0, {}});
        REQUIRE(app.frame());
        CHECK_FALSE(app.panels().visible);
        window.inject(MouseMove{{40, 12}, {0, 0}});
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        window.inject(MouseButtonDown{MouseButton::Left, {40, 12}});
        REQUIRE(app.frame());
        window.inject(MouseButtonUp{MouseButton::Left, {40, 12}});
        REQUIRE(app.frame());
        CHECK(world.picks == 1);
    }

    TEST_CASE("panels: frame-time ring keeps the last kHistory frames") {
        PanelState st;
        st.pushFrame(16.6);
        st.pushFrame(17.2);
        CHECK(st.count == 2);
        for (int i = 0; i < 200; ++i) {
            st.pushFrame(10);
        }
        CHECK(st.count == PanelState::kHistory);
    }

    TEST_CASE("app with ui: 그린 화면 이름 — 프로젝트 안이면 Studio 작업 공간 (끝 보고의 'UI 화면:', ADR-0288)") {
        HeadlessWindow window;
        NullAudioBackend audio;
        audio.init({});
        appshell::GuiWindowHost layer(window, appshell::GameLayer{});
        WorldStub world;
        AppConfig cfg;
        cfg.world = &world;
        cfg.ui = &layer;
        cfg.fixedDt = 1.0 / 60.0;
        Application app(window, defaults(), audio, cfg);
        for (int i = 0; i < 4; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(app.state() == AppState::InWorld);
        CHECK(layer.shown() == std::vector<std::string>{"Studio 작업 공간"});
        CHECK(layer.layerFrame() == nullptr); // 헤드리스 — 층 없음 (렌더러가 덮을 것이 없다)
    }

    TEST_CASE("game ui → GraphicsUI (ADR-0288): 같은 clip 은 PushClip 하나 · 안쪽 테두리 = 사각형 넷 · 배율 · 빈 clip 은 그리지 않는다") {
        std::vector<gui::RenderCommand> out;
        const uihost::ApproxTextMeasure text;
        const GameUiTextMeasure measure(text, nullptr);
        {
            GameUiCommandRenderer r(out, 0.5, measure, nullptr); // 논리 → UI 단위 (배율 2)
            const ui::UiRect clip{0, 0, 200, 100};
            r.fillRect({10, 20, 40, 30}, {255, 0, 0, 255}, clip);
            r.strokeRect({0, 0, 20, 10}, {0, 255, 0, 255}, 2.f, clip);
            r.text({4, 4, 100, 20}, "HP 10", 16.f, {255, 255, 255, 255}, clip);
            r.fillRect({0, 0, 5, 5}, {1, 2, 3, 4}, ui::UiRect{0, 0, 0, 0}); // 빈 clip — 없음
            r.image({50, 50, 10, 10}, "eco.grass", {0, 0, 100, 100}); // 다른 clip — 닫고 새로
        }
        CHECK(countOf<gui::PushClip>(out) == 2);
        CHECK(countOf<gui::PopClip>(out) == 2); // 소멸자가 닫는다
        CHECK(countOf<gui::FillRect>(out) == 1 + 4 + 1);
        REQUIRE(countOf<gui::DrawText>(out) == 1);
        const auto* first = std::get_if<gui::PushClip>(&out[0]);
        REQUIRE(first != nullptr);
        CHECK(first->bounds.width == doctest::Approx(100.0)); // 200 × 0.5
        const auto* fill = std::get_if<gui::FillRect>(&out[1]);
        REQUIRE(fill != nullptr);
        CHECK(fill->bounds.x == doctest::Approx(5.0));
        CHECK(fill->bounds.height == doctest::Approx(15.0));
        for (const gui::RenderCommand& c : out) {
            if (const auto* t = std::get_if<gui::DrawText>(&c)) {
                CHECK(t->em_size == doctest::Approx(8.0)); // 16 × 0.5
                CHECK(t->font == kGameUiFont);
            }
        }
        // 머티리얼 색 — 같은 이름은 같은 색 (텍스처는 [계획])
        std::vector<gui::RenderCommand> again;
        {
            GameUiCommandRenderer r(again, 1.0, measure, nullptr);
            r.image({0, 0, 4, 4}, "eco.grass", {0, 0, 10, 10});
        }
        const auto* a = std::get_if<gui::FillRect>(&again[1]);
        const auto* b = std::get_if<gui::FillRect>(&out[out.size() - 2]); // 그림 clip 안의 사각형 (끝은 PopClip)
        REQUIRE(a != nullptr);
        REQUIRE(b != nullptr);
        CHECK(a->color.red == b->color.red);
        CHECK(a->color.green == b->color.green);
    }

    TEST_CASE("game ui → GraphicsUI (ADR-0288): 사슬에 없는 글자는 대체 글자로 그리고 같은 글로 잰다") {
        std::vector<gui::RenderCommand> out;
        const uihost::ApproxTextMeasure text;
        appshell::GlyphCoverage glyphs([](char32_t c) { return c < 0x80; }, U'?');
        const GameUiTextMeasure measure(text, &glyphs);
        {
            GameUiCommandRenderer r(out, 1.0, measure, &glyphs);
            r.text({0, 0, 100, 20}, "A가", 16.f, {255, 255, 255, 255}, {0, 0, 100, 100});
        }
        const gui::DrawText* t = nullptr;
        for (const gui::RenderCommand& c : out) {
            t = t != nullptr ? t : std::get_if<gui::DrawText>(&c);
        }
        REQUIRE(t != nullptr);
        CHECK(t->utf8 == "A?");
        CHECK(measure.measure("A가", 16.f)[0] == doctest::Approx(measure.measure("A?", 16.f)[0]));
        CHECK(glyphs.takeMissing() == std::vector<char32_t>{U'가'});
    }
}
