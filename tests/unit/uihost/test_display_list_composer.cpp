// UI-R1-10 (ADR-0282): 한 frame 의 여러 그리기 묶음 → DisplayList 하나 (SdkRenderer 가 한 번에 그린다). 합친 목록을 GraphicsUI 의
// MockRenderer 로 다시 그린 결과가, 묶음을 차례로 (원점만큼 옮겨, 뷰포트로 잘라) 그린 결과와 같아야 한다 — 같은 명령 · 같은 보이는 영역 ·
// 같은 순서 (과도기 ImGui 브리지가 묶음마다 ImDrawList 에 이어 그린 것과 같은 화면).
#include <doctest/doctest.h>

#include <array>
#include <format>
#include <variant>
#include <vector>

#include <graphics-ui/core/render.hpp>

#include "uihost/DisplayListComposer.hpp"
#include "uihost/GuiImageStore.hpp"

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

    TEST_CASE("display list composer (PR #6 리뷰): text font swaps font 1 only and persists across frames") {
        DisplayListComposer composer;
        composer.setTextFont(3); // GPU 층이 설정 폰트를 3 으로 등록했다
        for (int frame = 0; frame < 2; ++frame) {
            composer.begin({200, 100});
            gui::DrawText other = text({0, 30, 100, 20}, "b");
            other.font = 2; // 화면이 일부러 고른 다른 글꼴 — 그대로
            const std::array cmds{gui::RenderCommand{text({0, 0, 100, 20}, "a")}, gui::RenderCommand{other}};
            composer.add(cmds);
            auto list = composer.finish();
            REQUIRE(list);
            const auto seen = replay(list->commands());
            REQUIRE(seen.size() == 2);
            CHECK(std::get<gui::DrawText>(seen[0].command).font == gui::FontId{3});
            CHECK(std::get<gui::DrawText>(seen[1].command).font == gui::FontId{2});
        }
        composer.setTextFont(1);
        composer.begin({200, 100});
        const std::array one{gui::RenderCommand{text({0, 0, 100, 20}, "a")}};
        composer.add(one);
        auto list = composer.finish();
        REQUIRE(list);
        CHECK(std::get<gui::DrawText>(replay(list->commands()).at(0).command).font == gui::FontId{1});
    }

    TEST_CASE("display list composer: image map swaps DrawImage handles and drops images it does not know (ADR-0283)") {
        const gui::ImageHandle known{7, 1, 1};
        const gui::ImageHandle unknown{7, 1, 2};
        const gui::ImageHandle mapped{99, 3, 41};
        const std::array cmds{gui::RenderCommand{gui::DrawImage{{10, 10, 32, 32}, known, {0, 0, 1, 1}, kWhite}},
                              gui::RenderCommand{gui::DrawImage{{50, 10, 32, 32}, unknown, {0, 0, 1, 1}, kWhite}},
                              gui::RenderCommand{gui::FillRect{{0, 0, 5, 5}, kRed}}};
        DisplayListComposer composer;
        // 지도 없음 — 논리 핸들 그대로 (브리지가 그릴 때 바꾼다)
        composer.begin({200, 100});
        composer.add(cmds);
        auto plain = composer.finish();
        REQUIRE(plain);
        CHECK(composer.stats().droppedImages == 0);
        auto seen = replay(plain->commands());
        REQUIRE(seen.size() == 3);
        CHECK(std::get<gui::DrawImage>(seen[1].command).image == unknown);

        composer.setImageMap([&](const gui::ImageHandle& h) -> std::optional<gui::ImageHandle> {
            if (h == known) {
                return mapped;
            }
            return std::nullopt;
        });
        composer.begin({200, 100});
        composer.add(cmds, {0, 20});
        auto list = composer.finish();
        REQUIRE(list);
        CHECK(composer.stats().droppedImages == 1);
        CHECK(composer.stats().draws == 2);
        seen = replay(list->commands());
        REQUIRE(seen.size() == 2);
        const auto* img = std::get_if<gui::DrawImage>(&seen[0].command);
        REQUIRE(img != nullptr);
        CHECK(img->image == mapped);
        CHECK(img->bounds == gui::LayoutRect{10, 30, 32, 32});
    }

    TEST_CASE("gui image store: handles follow key + version, thumbnails load once and shrink, failures are remembered") {
        using uihost::GuiImageStore;
        using uihost::GuiPixels;
        CHECK(uihost::fitImageSize(100, 50, 48) == std::array<u32, 2>{48, 24});
        CHECK(uihost::fitImageSize(10, 400, 48) == std::array<u32, 2>{1, 48});
        CHECK(uihost::fitImageSize(16, 16, 48) == std::array<u32, 2>{16, 16});

        const auto solid = [](u32 w, u32 h, u8 r) {
            GuiPixels p{w, h, std::vector<u8>(static_cast<usize>(w) * h * 4, 255)};
            for (usize i = 0; i < p.rgba.size(); i += 4) {
                p.rgba[i] = r;
            }
            return p;
        };
        GuiImageStore store;
        GuiImageStore other;
        CHECK(store.owner() != other.owner());
        const u64 r0 = store.revision();
        const gui::ImageHandle a = store.put("assets/a.png", "v1", solid(4, 4, 10));
        CHECK(static_cast<bool>(a));
        CHECK(store.revision() > r0);
        const u64 r1 = store.revision();
        CHECK(store.put("assets/a.png", "v1", solid(4, 4, 99)) == a); // 같은 판 — 그대로 (다시 올리지 않는다)
        CHECK(store.revision() == r1);
        const gui::ImageHandle a2 = store.put("assets/a.png", "v2", solid(2, 2, 20));
        CHECK(a2 != a);
        CHECK(store.find(a) == nullptr); // 옛 핸들은 무효
        REQUIRE(store.find(a2) != nullptr);
        CHECK(store.find(a2)->pixels.width == 2);
        CHECK(other.find(a2) == nullptr); // 다른 저장소의 핸들
        CHECK_FALSE(static_cast<bool>(store.put("bad", "v", GuiPixels{3, 3, {}}))); // 바이트 수가 맞지 않다

        // 썸네일 — loader 가 없으면 빈 핸들, 있으면 한 번 읽어 긴 변 48 로
        CHECK_FALSE(static_cast<bool>(store.thumbnail("x.png", "x", "s1", 48)));
        store.setLoader([&](const std::filesystem::path& file) -> Expected<GuiPixels> {
            if (file.filename() == "broken.png") {
                return makeError(ErrorCode::InvalidArgument, "깨진 PNG");
            }
            return solid(200, 100, 50);
        });
        const gui::ImageHandle t = store.thumbnail("x.png", "x", "s1", 48);
        REQUIRE(static_cast<bool>(t));
        CHECK(store.find(t)->pixels.width == 48);
        CHECK(store.find(t)->pixels.height == 24);
        CHECK(store.find(t)->pixels.rgba[0] == 50);
        CHECK(store.thumbnail("x.png", "x", "s1", 48) == t);
        CHECK(store.loads() == 1);
        CHECK_FALSE(static_cast<bool>(store.thumbnail("broken.png", "broken", "s1", 48)));
        CHECK_FALSE(static_cast<bool>(store.thumbnail("broken.png", "broken", "s1", 48)));
        CHECK(store.loads() == 2); // 실패도 기억한다 — frame 마다 다시 읽지 않는다
        CHECK(static_cast<bool>(store.thumbnail("x.png", "x", "s2", 48))); // 내용이 바뀌면 다시
        CHECK(store.loads() == 3);

        const u64 r2 = store.revision();
        store.remove("x");
        CHECK(store.find("x") == nullptr);
        CHECK(store.revision() > r2);
        store.clear();
        CHECK(store.size() == 0);

        // 가득 찼다 (PR #6 리뷰) — 새 열쇠의 썸네일은 읽지 않는다 (frame 마다 PNG 를 풀지 않게), 실패로 기억하지 않는다 (자리가 나면 읽는다),
        // 이미 있는 열쇠는 그대로 · 판이 바뀌면 다시 읽는다
        for (usize i = 0; i < GuiImageStore::kMaxImages; ++i) {
            REQUIRE(static_cast<bool>(store.put(std::format("k{}", i), "v", solid(1, 1, 1))));
        }
        CHECK(store.size() == GuiImageStore::kMaxImages);
        const usize before = store.loads();
        for (int frame = 0; frame < 3; ++frame) {
            CHECK_FALSE(static_cast<bool>(store.thumbnail("new.png", "new", "s1", 48)));
        }
        CHECK(store.loads() == before);
        CHECK(static_cast<bool>(store.thumbnail("k0.png", "k0", "v", 48))); // 있는 것 — 읽지 않고 그 핸들
        CHECK(store.loads() == before);
        CHECK(static_cast<bool>(store.thumbnail("k1.png", "k1", "v2", 48))); // 같은 열쇠의 새 판 — 자리를 바꿔 쓴다
        CHECK(store.loads() == before + 1);
        store.remove("k2");
        CHECK(static_cast<bool>(store.thumbnail("new.png", "new", "s1", 48))); // 자리가 났다 — 이제 읽는다
        CHECK(store.loads() == before + 2);
    }
}
