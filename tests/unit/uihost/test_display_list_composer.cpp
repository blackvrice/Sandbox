// UI-R1-10 (ADR-0282): 한 frame 의 여러 그리기 묶음 → DisplayList 하나 (SdkRenderer 가 한 번에 그린다). 합친 목록을 GraphicsUI 의
// MockRenderer 로 다시 그린 결과가, 묶음을 차례로 (원점만큼 옮겨, 뷰포트로 잘라) 그린 결과와 같아야 한다 — 같은 명령 · 같은 보이는 영역 ·
// 같은 순서 (과도기 ImGui 브리지가 묶음마다 ImDrawList 에 이어 그린 것과 같은 화면).
#include <doctest/doctest.h>

#include <array>
#include <variant>
#include <vector>

#include <graphics-ui/core/render.hpp>

#include "uihost/DisplayListComposer.hpp"

using namespace sbx;
using sbx::uihost::DisplayListComposer;

namespace {

namespace gui = graphics_ui::core;

constexpr gui::RenderColor kRed{220, 30, 30, 255};
constexpr gui::RenderColor kGreen{30, 200, 60, 255};
constexpr gui::RenderColor kBlue{40, 60, 220, 255};
constexpr gui::RenderColor kWhite{255, 255, 255, 255};

gui::DrawText text(gui::LayoutRect at, const char* s) {
    gui::DrawText t;
    t.bounds = at;
    t.font = 1;
    t.em_size = 14;
    t.utf8 = s;
    t.color = kWhite;
    return t;
}

// 묶음을 origin 만큼 옮긴 명령 — 비교의 "원래 그리기" 쪽
std::vector<gui::RenderCommand> moved(std::span<const gui::RenderCommand> in, gui::LayoutPoint o) {
    std::vector<gui::RenderCommand> out;
    for (gui::RenderCommand c : in) {
        std::visit(
            [o](auto& x) {
                if constexpr (requires { x.bounds; }) {
                    x.bounds.x += o.x;
                    x.bounds.y += o.y;
                }
            },
            c);
        out.push_back(std::move(c));
    }
    return out;
}

struct Seen {
    gui::DrawCommand command;
    gui::LayoutRect visible;
    bool operator==(const Seen&) const = default;
};

std::vector<Seen> replay(std::span<const gui::RenderCommand> commands) {
    gui::MockRenderer mock;
    REQUIRE(mock.replay(commands));
    std::vector<Seen> out;
    for (const gui::RecordedDraw& d : mock.recording()->draws()) {
        out.push_back({d.command, d.visible_bounds});
    }
    return out;
}

// 차례로 그린 결과: 뷰포트 자르기 안에서 묶음마다 옮겨 이어 그린다
std::vector<Seen> sequential(gui::LayoutSize viewport, std::span<const std::pair<std::vector<gui::RenderCommand>, gui::LayoutPoint>> layers) {
    std::vector<gui::RenderCommand> all{gui::PushClip{{0, 0, viewport.width, viewport.height}}};
    for (const auto& [cmds, origin] : layers) {
        const auto m = moved(cmds, origin);
        all.insert(all.end(), m.begin(), m.end());
    }
    all.push_back(gui::PopClip{});
    return replay(all);
}

} // namespace

TEST_SUITE("uihost") {

    TEST_CASE("display list composer: layers with origins and nested clips draw the same as drawing them one after another") {
        const gui::LayoutSize viewport{400, 300};
        // chrome — 탭 띠와 분할선 (자르기 없음)
        std::vector<gui::RenderCommand> chrome{gui::FillRect{{0, 0, 400, 24}, kBlue}, gui::FillRect{{199, 24, 2, 276}, kWhite}};
        // 패널 — 자기 좌표 (원점 (0, 24)), 바탕 → 자르는 목록 영역 (중첩) → 그 뒤 바탕 위 글자
        std::vector<gui::RenderCommand> panel{
            gui::PushClip{{0, 0, 199, 276}},
            gui::FillRect{{0, 0, 199, 276}, kRed},
            gui::PushClip{{10, 10, 150, 60}},
            gui::FillRect{{5, 5, 300, 20}, kGreen}, // 안쪽 자르기에 잘린다
            text({12, 40, 400, 20}, "목록"),
            gui::PopClip{},
            text({10, 100, 120, 20}, "바탕 위"),
            gui::PopClip{},
        };
        // overlay — 뷰포트 밖으로 넘치는 끌기 미리보기
        std::vector<gui::RenderCommand> overlay{gui::FillRect{{350, 250, 100, 100}, kGreen}};
        const std::array layers{std::pair{chrome, gui::LayoutPoint{0, 0}}, std::pair{panel, gui::LayoutPoint{0, 24}},
                                std::pair{overlay, gui::LayoutPoint{0, 0}}};

        DisplayListComposer composer;
        composer.begin(viewport);
        for (const auto& [cmds, origin] : layers) {
            composer.add(cmds, origin);
        }
        auto list = composer.finish();
        REQUIRE_MESSAGE(list, (list ? std::string() : list.error().describe()));
        CHECK(composer.stats().layers == 3);
        CHECK(composer.stats().draws == 7);
        CHECK(composer.stats().unbalancedClips == 0);
        // 조각: chrome · 패널 바탕 · 안쪽 목록 · 패널 바탕 (다시) · overlay
        CHECK(composer.stats().segments == 5);

        const auto composed = replay(list->commands());
        const auto expected = sequential(viewport, layers);
        REQUIRE(composed.size() == expected.size());
        for (usize i = 0; i < expected.size(); ++i) {
            CAPTURE(i);
            CHECK(composed[i] == expected[i]);
        }
        // 안쪽 자르기 (패널 원점 + (10, 10)) 로 잘린 초록 막대
        CHECK(composed[3].visible == gui::LayoutRect{10, 34, 150, 15}); // y 29..49 ∩ 34..94
    }

    TEST_CASE("display list composer: unbalanced clips stay inside their layer and empty clips drop their draws") {
        DisplayListComposer composer;
        composer.begin({100, 100});
        // 닫지 않은 자르기 — 다음 묶음에 새면 안 된다
        const std::array open{gui::RenderCommand{gui::PushClip{{0, 0, 10, 10}}}, gui::RenderCommand{gui::FillRect{{0, 0, 50, 50}, kRed}}};
        composer.add(open);
        // 짝 없는 PopClip 은 버리고, 빈 자르기 아래의 그리기는 보이지 않는다
        const std::array stray{gui::RenderCommand{gui::PopClip{}}, gui::RenderCommand{gui::PushClip{{200, 200, 10, 10}}},
                               gui::RenderCommand{gui::FillRect{{200, 200, 10, 10}, kGreen}}, gui::RenderCommand{gui::PopClip{}},
                               gui::RenderCommand{gui::FillRect{{0, 0, 100, 100}, kBlue}}};
        composer.add(stray);
        auto list = composer.finish();
        REQUIRE(list);
        CHECK(composer.stats().unbalancedClips == 2);
        CHECK(composer.stats().draws == 2);
        const auto seen = replay(list->commands());
        REQUIRE(seen.size() == 2);
        CHECK(seen[0].visible == gui::LayoutRect{0, 0, 10, 10});
        CHECK(seen[1].visible == gui::LayoutRect{0, 0, 100, 100}); // 앞 묶음의 10 × 10 자르기가 새지 않았다
    }

    TEST_CASE("display list composer: frames reuse the tree, a DisplayList layer keeps its clips, an empty frame is valid") {
        DisplayListComposer composer;
        // 빈 frame — 뿌리 자르기만
        composer.begin({64, 32});
        auto none = composer.finish();
        REQUIRE(none);
        CHECK(replay(none->commands()).empty());

        // 앞 frame 의 합친 목록을 다음 frame 의 한 묶음으로 (DisplayList 오버로드) — 조각 수가 바뀌어도 같은 트리로
        composer.begin({200, 100});
        const std::array first{gui::RenderCommand{gui::FillRect{{0, 0, 40, 40}, kRed}}, gui::RenderCommand{gui::PushClip{{0, 0, 20, 20}}},
                               gui::RenderCommand{gui::FillRect{{0, 0, 40, 40}, kGreen}}, gui::RenderCommand{gui::PopClip{}}};
        composer.add(first);
        auto a = composer.finish();
        REQUIRE(a);
        composer.begin({200, 100});
        composer.add(*a, {100, 50});
        auto b = composer.finish();
        REQUIRE(b);
        const auto seen = replay(b->commands());
        REQUIRE(seen.size() == 2);
        CHECK(seen[0].visible == gui::LayoutRect{100, 50, 40, 40});
        CHECK(seen[1].visible == gui::LayoutRect{100, 50, 20, 20});
    }

    TEST_CASE("display list composer: text em scale multiplies DrawText sizes only and persists across frames") {
        DisplayListComposer composer;
        CHECK(composer.textEmScale() == 1.0);
        composer.setTextEmScale(0.75); // ImGui 크기 → em (GPU 층)
        composer.setTextEmScale(-1.0); // 잘못된 값은 1
        CHECK(composer.textEmScale() == 1.0);
        composer.setTextEmScale(0.75);
        for (int frame = 0; frame < 2; ++frame) {
            composer.begin({200, 100});
            const std::array cmds{gui::RenderCommand{gui::FillRect{{0, 0, 10, 10}, kRed}}, gui::RenderCommand{text({10, 10, 100, 20}, "가")}};
            composer.add(cmds, {5, 5});
            auto list = composer.finish();
            REQUIRE(list);
            const auto seen = replay(list->commands());
            REQUIRE(seen.size() == 2);
            const auto* t = std::get_if<gui::DrawText>(&seen[1].command);
            REQUIRE(t != nullptr);
            CHECK(t->em_size == doctest::Approx(14 * 0.75));
            CHECK(t->bounds == gui::LayoutRect{15, 15, 100, 20}); // 자리 · 상자는 그대로
            CHECK(std::get_if<gui::FillRect>(&seen[0].command) != nullptr);
        }
    }
}
