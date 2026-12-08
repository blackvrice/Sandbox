// 폰트 대체 (v0.7 M4-T2 (2) — apps/client/ui/FontFallback · 창 frame 의 글꼴 사슬): 사슬 고르기 (--font → client.json fonts → OS
// 묶음의 처음 있는 파일, 없는 파일 경고 · 같은 파일 한 번), 글자 덮기 (없는 글자 → □ · '?', 처음 보는 것만 경고 · 캐시
// · 제어 글자 그대로), 실제 사슬 (OS 폰트가 있으면 합친 이름 · 기본 라틴 · 한글 — 글꼴 파일의 cmap, ADR-0288), 창 frame (GuiWindowHost)
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <filesystem>
#include <set>
#include <span>
#include <system_error>
#include <string>
#include <vector>

#include <imgui.h>

#include "apps/client/ui/FontFallback.hpp"
#include "apps/shell/GraphicsUiImGuiBridge.hpp"
#include "apps/shell/GuiWindowHost.hpp"
#include "apps/client/ui/GameUiGraphics.hpp"
#include "apps/shell/ImGuiLayer.hpp" // ImGui 와 같은 값 시험 (UI-R10-02 에 지운다)
#include "platform/common/HeadlessWindow.hpp"

using namespace sbx;
using namespace sbx::client;
using namespace sbx::platform;
namespace fs = std::filesystem;

TEST_SUITE("client") {
    TEST_CASE("font fallback: 사슬 — --font → 설정 폰트 → OS 묶음 (처음 있는 것), 없는 파일 경고 · 같은 파일 한 번") {
        const std::set<fs::path> present{"user.ttf", "a.ttf", "ko2.ttf", "latin.ttf", "sym.ttf"};
        const auto exists = [&](const fs::path& p) { return present.contains(p); };
        const std::vector<fs::path> settings{"a.ttf", "gone.ttf", "latin.ttf"};
        const std::vector<FontGroup> groups{{"ko1.ttf", "ko2.ttf"}, {"latin.ttf"}, {"sym.ttf"}, {"none.ttf"}};
        const FontChain c = buildFontChain("user.ttf", settings, groups, exists);
        CHECK(c.files == std::vector<fs::path>{"user.ttf", "a.ttf", "latin.ttf", "ko2.ttf", "sym.ttf"});
        REQUIRE(c.warnings.size() == 1);
        CHECK(c.warnings[0].find("gone.ttf") != std::string::npos);

        const FontChain missing = buildFontChain("nope.ttf", {}, groups, exists);
        CHECK(missing.files == std::vector<fs::path>{"ko2.ttf", "latin.ttf", "sym.ttf"});
        REQUIRE(missing.warnings.size() == 1);
        CHECK(missing.warnings[0].find("nope.ttf") != std::string::npos);
        CHECK(buildFontChain({}, {}, {}, exists).files.empty());

        // 설정 폰트는 8 개까지
        std::vector<fs::path> many(12, "a.ttf");
        many[9] = "user.ttf";
        CHECK(buildFontChain({}, many, {}, exists).files == std::vector<fs::path>{"a.ttf"});
        CHECK_FALSE(defaultFontGroups().empty());
    }

    TEST_CASE(
        "font fallback: 글자 덮기 — 없는 글자는 □ (또는 '?'), 처음 보는 코드 포인트만 경고, 캐시, 제어 글자 그대로") {
        usize asked = 0;
        GlyphCoverage g(
            [&](char32_t c) {
                ++asked;
                return c < 0x3000; // 한글 · 한자는 없다
            },
            kMissingGlyph);
        CHECK(g.cover("abc") == "abc");
        CHECK(g.takeMissing().empty());
        CHECK(g.cover("a가b나") == "a□b□");
        CHECK(g.cover("가가") == "□□");
        const std::vector<char32_t> missing = g.takeMissing();
        CHECK(missing == std::vector<char32_t>{0xAC00, 0xB098});
        CHECK(g.takeMissing().empty());
        const usize before = asked;
        CHECK(g.cover("a가b나") == "a□b□");
        CHECK(asked == before); // 캐시
        CHECK(g.cover("x\ny\t") == "x\ny\t");
        CHECK(describeCodepoint(0xAC00) == "U+AC00 '가'");

        GlyphCoverage ascii([](char32_t c) { return c < 0x80; }, U'?');
        CHECK(ascii.cover("é?") == "??");
        CHECK(ascii.replacement() == U'?');
    }

    TEST_CASE("font fallback: 실제 사슬 — OS 폰트가 있으면 합친다 (이름 'a + b'), 라틴 · 한글 · □ 가 사슬에 (글꼴 파일 — ADR-0288)") {
        std::vector<FontGroup> groups = defaultFontGroups();
        std::vector<fs::path> found;
        for (const FontGroup& g : groups) {
            for (const fs::path& p : g) {
                std::error_code ec;
                if (fs::is_regular_file(p, ec)) {
                    found.push_back(p);
                    break;
                }
            }
        }
        HeadlessWindow window;
        appshell::GuiWindowHost host(window, appshell::GameLayer{});
        const uihost::FontTextMeasure& text = host.textMeasure();
        CHECK(text.hasGlyph(U'A'));
        if (found.size() >= 2) { // 이 기계에 OS 폰트가 둘 이상 — 합쳤다
            CHECK(host.fontName().find(" + ") != std::string::npos);
            CHECK(text.hasGlyph(0xAC00)); // 가
            MESSAGE("폰트 사슬: ", host.fontName());
        }
        // 그리기 · 재기가 같은 덮은 글자를 쓴다 — U+E000 (사용자 영역) 은 어느 OS 폰트에도 보통 없다
        GlyphCoverage g([&text](char32_t c) { return text.hasGlyph(c); }, text.hasGlyph(kMissingGlyph) ? kMissingGlyph : U'?');
        const GameUiTextMeasure plain(text, nullptr);
        const GameUiTextMeasure covered(text, &g);
        CHECK(covered.measure("AB", 16)[0] == plain.measure("AB", 16)[0]);
        CHECK(covered.measure("\xEE\x80\x80", 16)[0] > 0.0f); // 대체 글자의 너비
    }

    TEST_CASE("gui window host: 게임 창 (헤드리스 층) — 사용자 배율 · 층 없음 · 그린 화면 이름 (ADR-0288)") {
        WindowDesc wd;
        wd.width = 640;
        wd.height = 360;
        HeadlessWindow window(wd, 1.5f);
        appshell::GuiWindowHostDesc d;
        d.uiScale = 2.f;
        appshell::GuiWindowHost host(window, appshell::GameLayer{}, d);
        CHECK_FALSE(host.imgui());
        CHECK(host.path().find("헤드리스") != std::string::npos);
        const appshell::GuiWindowFrame f = host.beginFrame({}, 1.0 / 60.0);
        CHECK(f.scale == doctest::Approx(3.f)); // DPI 1.5 × 사용자 2
        CHECK(host.frame().logical.width == doctest::Approx(640.0));
        const std::array<graphics_ui::core::RenderCommand, 1> cmds{graphics_ui::core::FillRect{{0, 0, 10, 10}, {255, 0, 0, 255}}};
        host.add(cmds);
        const appshell::GuiWindowStats s = host.endFrame(CursorShape::Arrow);
        CHECK(s.draws == 1);
        CHECK_FALSE(s.drawn);
        CHECK(host.layerFrame() == nullptr); // 층 없음 — 게임 렌더러에 줄 것이 없다
        host.markShown("Genesyra Player");
        host.markShown("게임 UI");
        host.markShown("Genesyra Player");
        CHECK(host.shown() == std::vector<std::string>{"Genesyra Player", "게임 UI"});
    }

    TEST_CASE("gui window host: 헤드리스 — ImGui 없이 글꼴 재기 · 창의 논리 크기 · DPI 배율 · 합치기만 · 커서 (ADR-0285)") {
        WindowDesc wd;
        wd.width = 800;
        wd.height = 500;
        HeadlessWindow window(wd, 1.5f);
        appshell::GuiWindowHost host(window, nullptr);
        CHECK_FALSE(host.imgui());
        CHECK(host.path().find("헤드리스") != std::string::npos);
        CHECK_FALSE(host.fontName().empty());
        const appshell::UiTextFonts fonts = appshell::loadUiTextFonts({}, {});
        CHECK(host.textMeasure().measure("프로젝트 Abc", 16.0).width == doctest::Approx(fonts.measure.measure("프로젝트 Abc", 16.0).width));

        const appshell::GuiWindowFrame f = host.beginFrame({}, 1.0 / 60.0);
        CHECK(f.logical.width == doctest::Approx(window.windowSize().width));
        CHECK(f.logical.height == doctest::Approx(window.windowSize().height));
        CHECK(f.scale == doctest::Approx(1.5f));
        const std::array<graphics_ui::core::RenderCommand, 2> cmds{graphics_ui::core::FillRect{{0, 0, 10, 10}, {255, 0, 0, 255}},
                                                                   graphics_ui::core::FillRect{{20, 0, 10, 10}, {0, 255, 0, 255}}};
        host.add(cmds);
        host.add(cmds, {50, 50});
        const appshell::GuiWindowStats s = host.endFrame(CursorShape::TextInput);
        CHECK(s.segments == 2);
        CHECK(s.draws == 4);
        CHECK_FALSE(s.drawn); // 렌더러 없음 — 그리지 않는다
        CHECK_FALSE(s.imgui);
        CHECK(window.cursor() == CursorShape::TextInput);
    }

    TEST_CASE("font text measure: ImGui 없이 잰 값 = ImGui 의 값 — 같은 사슬 · 라틴 · 한글 · 기호 · 탭 · 줄 바꿈 (ADR-0285)") {
        HeadlessWindow window;
        ImGuiLayer layer(window);
        PlatformEventQueue q;
        window.pollEvents(q);
        layer.feed(q);
        layer.beginFrame(1.0 / 60.0);
        const appshell::GuiImGuiTextMeasure imgui;
        const appshell::UiTextFonts fonts = appshell::loadUiTextFonts({}, {});
        MESSAGE("ImGui: ", layer.fontName(), " · 글꼴 재기: ", fonts.name);
        CHECK(fonts.warnings.empty());
        if (fonts.measure.fonts() == 0) {
            MESSAGE("이 기계에 OS 글꼴이 없다 — 어림만 본다");
            CHECK(fonts.measure.measure("AB", 16.0).width > 0.0);
        } else {
            CHECK(fonts.name == layer.fontName()); // 같은 사슬 · 같은 차례
            const char* texts[] = {"Hello, World!", "프로젝트 열기 — 최근 4", "Ünïcödé ✓ ★ ←", "a\tb", "첫 줄\n둘째 줄이 더 길다\n", "",
                                   "WWW iii 0123456789"};
            for (const double size : {13.0, 16.0, 23.5}) {
                for (const char* t : texts) {
                    const graphics_ui::core::LayoutSize a = imgui.measure(t, size);
                    const graphics_ui::core::LayoutSize b = fonts.measure.measure(t, size);
                    CAPTURE(t);
                    CAPTURE(size);
                    CHECK(b.width == doctest::Approx(a.width).epsilon(1e-4));
                    CHECK(b.height == doctest::Approx(a.height));
                }
            }
        }
        (void)layer.endFrame(CursorShape::Arrow);
        layer.acknowledgeTextures();
    }

    TEST_CASE("font metrics: head · hhea 의 세로 단위 (TrueType · 모음 .ttc) → ImGui 크기 1 의 em (UI-R1-10, ADR-0282)") {
        // 표 목록 + head (unitsPerEm @18) + hhea (ascender @4 · descender @6) 만 있는 작은 글꼴 — 큰 끝
        const auto font = [](std::vector<u8>& b, usize at, u16 upem, i16 asc, i16 desc) {
            const auto put = [&b](usize i, u32 v, int n) {
                if (b.size() < i + static_cast<usize>(n)) {
                    b.resize(i + static_cast<usize>(n));
                }
                for (int k = 0; k < n; ++k) {
                    b[i + static_cast<usize>(k)] = static_cast<u8>(v >> (8 * (n - 1 - k)));
                }
            };
            const usize head = at + 12 + 2 * 16, hhea = head + 54;
            put(at, 0x00010000u, 4);
            put(at + 4, 2, 2);
            put(at + 12, 0x68656164u, 4); // 'head'
            put(at + 20, static_cast<u32>(head), 4);
            put(at + 28, 0x68686561u, 4); // 'hhea'
            put(at + 36, static_cast<u32>(hhea), 4);
            put(head + 18, upem, 2);
            put(hhea + 4, static_cast<u16>(asc), 2);
            put(hhea + 6, static_cast<u16>(desc), 2);
            put(hhea + 35, 0, 1); // hhea 끝까지 (36 바이트)
        };
        std::vector<u8> ttf;
        font(ttf, 0, 2048, 2210, -555);
        const auto m = readFontVerticalMetrics(std::as_bytes(std::span(ttf)));
        REQUIRE(m);
        CHECK(m->unitsPerEm == 2048);
        CHECK(m->ascender == 2210);
        CHECK(m->descender == -555);
        CHECK(pixelHeightToEm(*m) == doctest::Approx(2048.0 / 2765.0));

        // 모음 — 'ttcf' 머리 (첫 글꼴의 자리 @12) 뒤의 첫 글꼴
        std::vector<u8> ttc(16, 0);
        ttc[0] = 't';
        ttc[1] = 't';
        ttc[2] = 'c';
        ttc[3] = 'f';
        ttc[11] = 1;
        ttc[15] = 16;
        font(ttc, 16, 1000, 880, -120);
        const auto c = readFontVerticalMetrics(std::as_bytes(std::span(ttc)));
        REQUIRE(c);
        CHECK(pixelHeightToEm(*c) == doctest::Approx(1.0));

        // 잘린 파일 · 표가 없는 파일 · 이상한 값
        std::vector<u8> cut(ttf.begin(), ttf.begin() + 60);
        CHECK_FALSE(readFontVerticalMetrics(std::as_bytes(std::span(cut))));
        CHECK_FALSE(readFontVerticalMetrics(std::span<const std::byte>{}));
        CHECK_FALSE(readFontVerticalMetrics(fs::path("no/such/font.ttf")));
        CHECK(pixelHeightToEm({0, 10, -2}) == 1.0);
        CHECK(pixelHeightToEm({1000, -5, 0}) == 1.0);

        // 이 기계의 UI 글꼴 후보 — 첫 후보의 파일이 있으면 읽힌다 (CJK 글꼴은 em 이 줄 높이보다 작다)
        const std::vector<SystemUiFont> fonts = systemUiFonts();
        REQUIRE_FALSE(fonts.empty());
        CHECK_FALSE(fonts.front().family.empty());
        for (const fs::path& f : fonts.front().files) {
            std::error_code ec;
            if (fs::exists(f, ec)) {
                const auto real = readFontVerticalMetrics(f);
                REQUIRE(real);
                MESSAGE(f.string(), " — em / 크기 ", pixelHeightToEm(*real));
                CHECK(pixelHeightToEm(*real) > 0.5);
                CHECK(pixelHeightToEm(*real) <= 1.0);
                break;
            }
        }
    }
}
