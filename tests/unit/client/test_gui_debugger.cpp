// 작업 공간 "디버거" 패널 (UI-R5-03, ADR-0211) — ImGui "스크립트 디버거" 창과 같은 ScriptDebugService 위의 GraphicsUI 화면: 기록 찾기 ·
// 열기 · 시작 · 멈춘 자리 · 호출 스택 (프레임 고르기) · 지역 · 감시 (다른 프레임은 디버그 스레드에) · 계속 · 중단점 빼기 · 끝 결과 · 처음부터 ·
// [편집기에서 보기]. 기록은 서비스 시험과 같은 방법으로 만든다 (팩 + 시작 세이브 + 리플레이). 창 · GPU 없이.

#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <span>

#include "core/components/RegisterCoreComponents.hpp"
#include "core/content/ContentLoader.hpp"
#include "core/persist/WorldSave.hpp"
#include "core/replay/Replay.hpp"
#include "core/simulation/SimulationWorld.hpp"
#include "editor/gui/DebuggerPanel.hpp"
#include "platform/common/PlatformEvent.hpp"

using namespace sbx;
using namespace sbx::platform;
using editor::gui::DebuggerPanel;
using Part = DebuggerPanel::Part;
using Kind = DebuggerPanel::Row::Kind;
using script::DebugSessionState;
namespace fs = std::filesystem;
namespace gui = graphics_ui::core;
using namespace std::chrono_literals;

namespace {

const ecs::ComponentCatalog& engineCatalog() {
    static const ecs::ComponentCatalog cat = [] {
        ecs::ComponentCatalog c;
        (void)comp::registerCoreComponents(c);
        return c;
    }();
    return cat;
}

// 서비스 시험 (test_script_debug_service) 과 같은 스크립트 — gain 은 onTick 이 부른다 (5 줄 = gain 안)
constexpr std::string_view kRegen = R"(import { defineSystem, i32 } from "sandbox"
import { Mana } from "./mana"
function gain(current: number, ticks: i32): number {
  const bonus = ticks % 3 === 0 ? 2 : 1
  return current + bonus
}
export default defineSystem({
  id: "t.regen",
  onTick(ctx) {
    for (const e of ctx.query(Mana)) {
      const m = ctx.read(e, Mana)
      if (m !== null) {
        m.ticks = m.ticks + 1
        m.current = gain(m.current, m.ticks)
        ctx.write(e, Mana, m)
      }
    }
  },
})
)";
constexpr std::string_view kFile = "scripts/regen.ts";
constexpr u64 kCalls = 8;

// <root>/content/t (팩), <root>/saves/rec1 (start/ + replay.sbxr)
struct Recording {
    fs::path root;
    explicit Recording(std::string_view name) : root(fs::temp_directory_path() / "sbx-tests" / "gui-debugger" / name) {
        std::error_code ec;
        fs::remove_all(root, ec);
        const auto put = [&](const std::string& rel, std::string_view text) {
            fs::create_directories((root / rel).parent_path());
            std::ofstream(root / rel, std::ios::binary) << text;
        };
        put("content/t/pack.json", R"({"id": "t", "version": "1"})");
        put("content/t/scripts/mana.ts", R"(import { defineComponent, field } from "sandbox"
export const Mana = defineComponent({ id: "t.mana", fields: { current: field.f32(1), ticks: field.i32(0) } })
)");
        put("content/t/scripts/regen.ts", kRegen);
        put("content/t/prefabs/wisp.json", R"({"id": "t.wisp", "components": {"core.transform": {}, "t.mana": {}}})");
        content::ContentLoadResult r = content::ContentLoader::load(root / "content", std::vector<std::string>{"t"}, engineCatalog());
        REQUIRE(r.ok());
        sim::WorldDesc d;
        d.bounds = world::GridBounds{world::ChunkCoord{-1, -1}, world::ChunkCoord{0, 0}};
        d.fillMaterial = "core.grass";
        sim::SimulationWorld w(engineCatalog(), r.db, d);
        const fs::path rec = root / "saves" / "rec1";
        REQUIRE(persist::saveWorld(w, rec / "start").has_value());
        replay::ReplayHeader h;
        h.startWorld = "start";
        h.startWorldHash = *w.worldHash();
        h.hashInterval = 2;
        replay::ReplayRecorder recorder(w, h);
        for (u64 c = 0; c < kCalls; ++c) {
            if (c == 0) {
                w.enqueue(cmd::SimCommand{cmd::CommandHeader{w.currentTick() + 1, 1, 1}, cmd::CreateEntity{Vec2{0.5f, 0.5f}, {}, "t.wisp"}});
            }
            w.tick();
            REQUIRE(recorder.afterTick().has_value());
        }
        REQUIRE(recorder.finish().has_value());
        REQUIRE(replay::writeReplay(recorder.replay(), rec / "replay.sbxr").has_value());
    }
};

struct Fixture {
    uihost::ApproxTextMeasure text;
    std::unique_ptr<uihost::UiHost> host;
    editor::services::StudioTheme theme = editor::services::StudioTheme::Dark;
    DebuggerPanel panel{theme};

    Fixture() {
        auto h = uihost::UiHost::create(text);
        REQUIRE(h);
        host = std::move(*h);
        REQUIRE(host->setScreen(&panel));
        REQUIRE(host->frame({900, 640}));
    }
    ~Fixture() { (void)host->setScreen(nullptr); }
    void frame() { REQUIRE(host->frame(host->viewport())); }
    void feed(std::span<const PlatformEvent> events) {
        host->feed(events);
        frame();
    }
    gui::LayoutRect boxOf(gui::ComponentHandle h) const {
        for (const gui::LayoutBox& b : host->lastLayout()->boxes()) {
            if (b.component == h) {
                return b.bounds;
            }
        }
        FAIL("상자가 없다");
        return {};
    }
    void clickAt(Vec2 p) {
        const std::array<PlatformEvent, 3> e{MouseMove{p, {}}, MouseButtonDown{MouseButton::Left, p, 1}, MouseButtonUp{MouseButton::Left, p}};
        feed(e);
    }
    void press(Part p) {
        const gui::LayoutRect r = boxOf(panel.handle(p));
        clickAt({static_cast<f32>(r.x + r.width / 2), static_cast<f32>(r.y + r.height / 2)});
    }
    void clickRow(usize row) {
        const gui::LayoutRect list = boxOf(panel.handle(Part::List));
        const auto r = panel.rowBounds(row);
        REQUIRE(r);
        clickAt({static_cast<f32>(list.x + r->x + r->width / 2), static_cast<f32>(list.y + r->y + r->height / 2)});
    }
    std::optional<usize> find(Kind kind, std::string_view needle = {}) const {
        for (usize i = 0; i < panel.rows().size(); ++i) {
            if (panel.rows()[i].kind == kind && panel.rows()[i].text.find(needle) != std::string::npos) {
                return i;
            }
        }
        return std::nullopt;
    }
    void type(std::u32string_view s) {
        std::vector<PlatformEvent> out;
        for (const char32_t c : s) {
            out.push_back(TextInput{c});
        }
        feed(out);
    }
};

} // namespace

TEST_SUITE("client") {
    TEST_CASE("debugger panel (ADR-0211): 기록 열기 · 시작 · 멈춘 자리 · 프레임 · 지역 · 감시 · 계속 · 중단점 빼기 · 끝 · 처음부터 · 편집기에서 보기") {
        Recording rec("panel");
        Fixture f;
        // 디버거가 없으면 안내 · 단추는 꺼짐
        CHECK(f.panel.status().starts_with("디버거 없음"));
        CHECK_FALSE(f.panel.enabled(Part::Open));
        editor::services::ScriptDebugService svc;
        f.panel.setDebugger(&svc, rec.root / "saves", rec.root / "content");
        std::vector<editor::services::DebugLocation> shown;
        f.panel.setShowInEditor([&](const editor::services::DebugLocation& at) { shown.push_back(at); });
        f.frame();
        REQUIRE(f.panel.recordings().size() == 1);
        CHECK(f.panel.recordings()[0].name == "rec1");
        CHECK(f.panel.status().starts_with("기록을 열면"));
        CHECK_FALSE(f.panel.enabled(Part::Start));
        // 중단점은 열기 전에도 (gain 안 5 줄) — 목록에 "그 줄에 코드 없음" (아직 세션 없음)
        REQUIRE(svc.toggleBreakpoint("t", kFile, 5));
        f.frame();
        REQUIRE(f.find(Kind::Breakpoint, "t scripts/regen.ts:5"));
        // 감시 — 칸에 쓰고 Enter
        const gui::LayoutRect watch = f.boxOf(f.panel.handle(Part::Watch));
        f.clickAt({static_cast<f32>(watch.x + 20), static_cast<f32>(watch.y + watch.height / 2)});
        f.type(U"m.ticks");
        f.feed(std::array<PlatformEvent, 1>{KeyDown{Key::Enter, 0, {}, false}});
        CHECK(svc.watches() == std::vector<std::string>{"m.ticks"});

        f.press(Part::Open);
        REQUIRE(svc.isOpen());
        CHECK(f.panel.status() == "rec1 · call 8 · 준비");
        CHECK(f.panel.enabled(Part::Start));
        CHECK_FALSE(f.panel.enabled(Part::Continue));
        CHECK(svc.breakpoints()[0].sites == 1);
        f.press(Part::Start);
        REQUIRE(svc.session()->wait(10s) == DebugSessionState::Paused);
        f.frame();
        // 멈춘 자리 · 호출 스택 (gain → onTick) · 지역 (gain 의 current · ticks · bonus)
        REQUIRE(f.find(Kind::Paused, "중단점 scripts/regen.ts:5 (팩 t)"));
        CHECK(f.panel.enabled(Part::Continue));
        CHECK(f.panel.enabled(Part::Show));
        CHECK(f.panel.frame() == 0);
        const auto frame1 = f.find(Kind::Frame, "onTick");
        REQUIRE(frame1);
        CHECK(f.find(Kind::Local, "bonus:"));
        // 감시 m.ticks — 안쪽 프레임 (gain) 에는 m 이 없다 → 고른 프레임 onTick 에서는 값
        const auto w0 = f.find(Kind::Watch, "m.ticks");
        REQUIRE(w0);
        CHECK(f.panel.rows()[*w0].tone == 3);
        f.clickRow(*frame1);
        CHECK(f.panel.frame() == 1);
        CHECK(f.find(Kind::Local, "m:"));
        REQUIRE(f.find(Kind::Watch, "m.ticks = 1"));
        // 편집기에서 보기
        f.press(Part::Show);
        REQUIRE(shown.size() == 1);
        CHECK(shown[0].pack == "t");
        CHECK(shown[0].file == kFile);
        CHECK(shown[0].line == 5);

        // 계속 — 다음 틱의 같은 중단점 (새 멈춤이면 안쪽 프레임으로)
        f.press(Part::Continue);
        REQUIRE(svc.session()->wait(10s) == DebugSessionState::Paused);
        f.frame();
        CHECK(f.panel.frame() == 0);
        // 중단점을 고르고 빼기 → 계속 = 끝까지, 결과 (해시 일치)
        const auto bp = f.find(Kind::Breakpoint, "scripts/regen.ts:5");
        REQUIRE(bp);
        f.clickRow(*bp);
        REQUIRE(f.panel.enabled(Part::Remove));
        f.press(Part::Remove);
        CHECK(svc.breakpoints().empty());
        f.press(Part::Continue);
        REQUIRE(svc.session()->wait(10s) == DebugSessionState::Finished);
        f.frame();
        const auto result = f.find(Kind::Result, "끝 — call 8");
        REQUIRE(result);
        CHECK(f.panel.rows()[*result].text.find("일치") != std::string::npos);
        CHECK_FALSE(f.panel.enabled(Part::Continue));
        // 처음부터 — 같은 기록 · 감시로 새 세션 (준비)
        f.press(Part::Restart);
        REQUIRE(svc.session() != nullptr);
        CHECK(svc.session()->state() == DebugSessionState::Ready);
        CHECK(svc.watches() == std::vector<std::string>{"m.ticks"});
        // 감시 고르고 Delete — 빼기
        const auto wr = f.find(Kind::Watch, "m.ticks");
        REQUIRE(wr);
        f.clickRow(*wr);
        f.feed(std::array<PlatformEvent, 1>{KeyDown{Key::Delete, 0, {}, false}});
        CHECK(svc.watches().empty());
        // 틱 칸이 수가 아니면 시작하지 않고 알린다
        const gui::LayoutRect tick = f.boxOf(f.panel.handle(Part::Tick));
        f.clickAt({static_cast<f32>(tick.x + 20), static_cast<f32>(tick.y + tick.height / 2)});
        f.type(U"x");
        f.press(Part::Start);
        CHECK(svc.session()->state() == DebugSessionState::Ready);
        CHECK(f.panel.message().starts_with("틱은 수"));
        svc.close();
    }

    TEST_CASE("debugger panel (ADR-0212): 손 중단점 · logpoint — 칸으로 놓기 (Enter), 고르면 칸이 그것으로 · 글 고치기, logpoint 는 멈추지 않고 글을 남긴다") {
        Recording rec("logpoint");
        Fixture f;
        editor::services::ScriptDebugService svc;
        f.panel.setDebugger(&svc, rec.root / "saves", rec.root / "content");
        f.frame();
        const auto field = [&](Part p, std::u32string_view text) {
            const gui::LayoutRect r = f.boxOf(f.panel.handle(p));
            f.clickAt({static_cast<f32>(r.x + 10), static_cast<f32>(r.y + r.height / 2)});
            f.feed(std::array<PlatformEvent, 1>{KeyDown{Key::A, 0, Modifiers{Modifiers::kCtrl}, false}});
            f.type(text);
        };
        CHECK_FALSE(f.panel.enabled(Part::SetBreakpoint));
        field(Part::BpPack, U"t");
        field(Part::BpFile, U"scripts/regen.ts");
        field(Part::BpLine, U"x");
        CHECK_FALSE(f.panel.enabled(Part::SetBreakpoint)); // 줄은 수
        field(Part::BpLine, U"5");
        field(Part::BpLog, U"bonus={bonus}");
        REQUIRE(f.panel.enabled(Part::SetBreakpoint));
        f.feed(std::array<PlatformEvent, 1>{KeyDown{Key::Enter, 0, {}, false}}); // Enter = 놓기
        REQUIRE(svc.breakpoints().size() == 1);
        CHECK(svc.breakpoints()[0].line == 5);
        CHECK(svc.breakpoints()[0].log == "bonus={bonus}");
        REQUIRE(f.find(Kind::Breakpoint, "t scripts/regen.ts:5")); // 세션 전 — 아직 놓인 곳 (sites) 이 없다
        // 코드 없는 줄 (6 = "}") 도 놓인다 — 세션을 열면 sites 0
        field(Part::BpLine, U"6");
        field(Part::BpLog, U"");
        f.press(Part::SetBreakpoint);
        REQUIRE(svc.breakpoints().size() == 2);
        f.press(Part::Open);
        REQUIRE(svc.isOpen());
        f.frame();
        CHECK(f.find(Kind::Breakpoint, "scripts/regen.ts:6 — 그 줄에 코드 없음"));
        CHECK(f.find(Kind::Breakpoint, "scripts/regen.ts:5 — logpoint \"bonus={bonus}\""));
        // 고르면 칸이 그 중단점으로 — 글을 고쳐 다시 놓으면 같은 줄의 logpoint 가 바뀐다 (수는 그대로)
        const auto bp5 = f.find(Kind::Breakpoint, "regen.ts:5");
        REQUIRE(bp5);
        f.clickRow(*bp5);
        field(Part::BpLog, U"b={bonus}");
        f.press(Part::SetBreakpoint);
        REQUIRE(svc.breakpoints().size() == 2);
        CHECK(svc.breakpoints()[0].log == "b={bonus}");
        // logpoint 는 멈추지 않는다 — 끝까지, 남긴 글
        f.press(Part::Start);
        REQUIRE(svc.session()->wait(10s) == DebugSessionState::Finished);
        f.frame();
        CHECK(f.find(Kind::Result, "끝 — call 8"));
        const auto logHead = f.find(Kind::Header, "logpoint 글");
        REQUIRE(logHead);
        const auto log = f.find(Kind::Log, "b=");
        REQUIRE(log);
        CHECK(*log > *logHead);
        svc.close();
    }
}
