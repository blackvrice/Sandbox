// 스크립트 디버거 서비스 (v0.9 ST-06-7 조각 3 — editor/services/ScriptDebugService, ADR-0134): 기록 찾기, 열기 (팩을 콘텐츠 폴더에서 · 시작 세이브), 중단점이 세션 사이에 남는다,
// 멈춘 자리, 멈춘 동안 거두기 → 끝 (해시 같음), 끝난 뒤 바꾼 것은 처음부터에 넣는다, 열기 오류. 창 · 줄 번호 칸은
// GraphicsUI 디버거 패널 (test_gui_debugger) — 예전 ImGui 창 시험은 지웠다 (UI-R10-01, ADR-0287).
#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>

#include "core/components/RegisterCoreComponents.hpp"
#include "core/content/ContentLoader.hpp"
#include "core/persist/WorldSave.hpp"
#include "core/replay/Replay.hpp"
#include "core/simulation/SimulationWorld.hpp"
#include "editor/services/ScriptDebugService.hpp"

using namespace sbx;
using namespace sbx::editor;
using script::DebugSessionState;
using script::vm::StepAction;
namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {

const ecs::ComponentCatalog& engine() {
    static const ecs::ComponentCatalog cat = [] {
        ecs::ComponentCatalog c;
        (void)comp::registerCoreComponents(c);
        return c;
    }();
    return cat;
}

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

// <root>/content/t (팩), <root>/saves/rec1 (start/ + replay.sbxr), <root>/saves/plain (세이브만 — 기록 아님)
struct Project {
    fs::path root;
    content::ContentDatabase db;
    u64 finalHash = 0;

    explicit Project(std::string_view name)
        : root(fs::temp_directory_path() / "sbx-tests" / "script-debug-svc" / name) {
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
        content::ContentLoadResult r =
            content::ContentLoader::load(root / "content", std::vector<std::string>{"t"}, engine());
        REQUIRE(r.ok());
        db = std::move(r.db);

        sim::WorldDesc d;
        d.bounds = world::GridBounds{world::ChunkCoord{-1, -1}, world::ChunkCoord{0, 0}};
        d.fillMaterial = "core.grass";
        sim::SimulationWorld w(engine(), db, d);
        const fs::path rec = root / "saves" / "rec1";
        REQUIRE(persist::saveWorld(w, rec / "start").has_value());
        REQUIRE(persist::saveWorld(w, root / "saves" / "plain").has_value());
        replay::ReplayHeader h;
        h.startWorld = "start";
        h.startWorldHash = *w.worldHash();
        h.hashInterval = 2;
        replay::ReplayRecorder recorder(w, h);
        for (u64 c = 0; c < kCalls; ++c) {
            if (c == 0) {
                w.enqueue(cmd::SimCommand{cmd::CommandHeader{w.currentTick() + 1, 1, 1},
                                          cmd::CreateEntity{Vec2{0.5f, 0.5f}, {}, "t.wisp"}});
            }
            w.tick();
            REQUIRE(recorder.afterTick().has_value());
        }
        REQUIRE(recorder.finish().has_value());
        REQUIRE(replay::writeReplay(recorder.replay(), rec / "replay.sbxr").has_value());
        finalHash = *w.worldHash();
    }
};

} // namespace

TEST_SUITE("editor") {
    TEST_CASE("script debug service (v0.9 ST-06-7): 기록 찾기 · 열기 · 중단점이 남는다 · 멈춘 자리 · 처음부터") {
        Project p("service");
        const auto recs = services::listRecordings(p.root / "saves");
        REQUIRE(recs.size() == 1); // plain 은 세이브만 — 기록이 아니다
        CHECK(recs[0].name == "rec1");
        CHECK(services::listRecordings(p.root / "missing").empty());
        // 한글 이름의 기록 — 이름은 UTF-8 (path::string() 은 코드 페이지라 던진다)
        fs::copy(p.root / "saves" / "rec1", p.root / "saves" / fs::path(u8"기록"), fs::copy_options::recursive);
        const auto withKorean = services::listRecordings(p.root / "saves");
        REQUIRE(withKorean.size() == 2);
        CHECK(withKorean[0].name == "rec1");
        CHECK(withKorean[1].name == "\xEA\xB8\xB0\xEB\xA1\x9D"); // "기록"

        services::ScriptDebugService svc;
        CHECK_FALSE(svc.isOpen());
        // 열기 전에 놓은 중단점은 남아 있다가 열면 들어간다
        CHECK(svc.toggleBreakpoint("t", kFile, 14));
        CHECK(svc.breakpointLines("t", kFile) == std::vector<u32>{14});
        CHECK(svc.breakpoints()[0].sites == 0);
        svc.setWatches({"m.ticks"});
        REQUIRE(svc.open(recs[0].dir, p.root / "content").has_value());
        CHECK(svc.isOpen());
        CHECK(svc.calls() == kCalls);
        CHECK(svc.breakpoints()[0].sites == 1);
        REQUIRE(svc.session() != nullptr);
        CHECK(svc.session()->state() == DebugSessionState::Ready);
        CHECK_FALSE(svc.pausedAt().has_value());

        svc.start();
        REQUIRE(svc.session()->wait(10s) == DebugSessionState::Paused);
        const auto at = svc.pausedAt();
        REQUIRE(at.has_value());
        CHECK(at->pack == "t");
        CHECK(at->file == kFile);
        CHECK(at->line == 14);
        const auto snap = svc.session()->snapshot();
        REQUIRE(snap.has_value());
        REQUIRE(snap->watches.size() == 1);
        CHECK(snap->watches[0].var.value == "1");
        // 멈춘 동안 거두기는 바로 → 끝까지, 해시는 기록과 같다
        CHECK_FALSE(svc.toggleBreakpoint("t", kFile, 14));
        CHECK(svc.breakpoints().empty());
        CHECK_FALSE(svc.pendingChanges());
        svc.session()->resume(StepAction::Continue);
        REQUIRE(svc.session()->wait(30s) == DebugSessionState::Finished);
        CHECK_FALSE(svc.session()->result().mismatch.has_value());
        CHECK(svc.session()->finalHash() == p.finalHash);

        // 끝난 뒤 바꾼 것은 처음부터에 넣는다
        svc.setBreakpoint("t", kFile, 4, "bonus 앞 ticks={ticks}");
        CHECK(svc.pendingChanges());
        CHECK(svc.breakpoints()[0].sites == 0);
        REQUIRE(svc.restart().has_value());
        CHECK_FALSE(svc.pendingChanges());
        CHECK(svc.breakpoints()[0].sites == 1);
        CHECK(svc.session()->state() == DebugSessionState::Ready);
        svc.start();
        REQUIRE(svc.session()->wait(30s) == DebugSessionState::Finished); // logpoint 만 — 멈추지 않는다
        const auto logs = svc.session()->logs();
        REQUIRE(logs.size() == kCalls);
        CHECK(logs[0] == "scripts/regen.ts:4: bonus 앞 ticks=1");

        // 틱에서 멈추기
        REQUIRE(svc.restart().has_value());
        svc.start(3);
        REQUIRE(svc.session()->wait(10s) == DebugSessionState::Paused);
        CHECK(svc.session()->snapshot()->tick == 3);
        svc.close();
        CHECK_FALSE(svc.isOpen());
        CHECK(svc.breakpoints().size() == 1); // 닫아도 중단점은 남는다

        // 열기 오류 — 기록 아님 · 팩 없는 콘텐츠 폴더
        CHECK_FALSE(svc.open(p.root / "saves" / "plain", p.root / "content").has_value());
        CHECK_FALSE(svc.open(recs[0].dir, p.root / "empty-content").has_value());
        CHECK_FALSE(svc.isOpen());
    }
}
