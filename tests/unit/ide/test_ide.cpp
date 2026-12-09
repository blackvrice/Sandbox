// GenesyraIDE (ADR-0217) — IDE 서비스 (파일 형식 · 프로젝트 · 경로 검사 · 문서 저장) 와 IDE 작업 공간 (헤드리스 — 창 · GPU 없이 어림 글자
// 측정으로 도킹 · 메뉴 · 탐색기 · 편집기 · 저장 · 단축키).

#include <doctest/doctest.h>

#include <filesystem>
#include <format>
#include <chrono>
#include <fstream>
#include <map>
#include <thread>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "core/components/RegisterCoreComponents.hpp"
#include "core/content/ContentLoader.hpp"
#include "core/persist/WorldSave.hpp"
#include "core/replay/Replay.hpp"
#include "core/simulation/SimulationWorld.hpp"
#include "ide/gui/IdeWorkspace.hpp"
#include "platform/process/Process.hpp"
#include "ide/services/IdeProject.hpp"
#include "ide/services/IdeRun.hpp"
#include "ide/services/IdeSearch.hpp"
#include "ide/services/IdeSettings.hpp"
#include "platform/common/PlatformEvent.hpp"

using namespace sbx;
using namespace sbx::platform;
using ide::services::IdeDocuments;
using ide::services::IdeFileType;
using ide::services::IdeProject;
using ide::services::ideFileType;
using ide::services::ideFileTypeName;
using ide::services::ideSupport;
using ide::gui::IdeWorkspace;
namespace fs = std::filesystem;
namespace gui = graphics_ui::core;

namespace {

struct TempProject {
    fs::path root;
    explicit TempProject(bool sandbox = true) {
        root = fs::temp_directory_path() / std::format("sbx_ide_{}", std::random_device{}());
        fs::create_directories(root / "content" / "regen" / "scripts");
        // 정규 경로로 — CI 러너의 TEMP 는 8.3 짧은 이름 (C:/Users/RUNNER~1/…) 이라 IDE 가 연 프로젝트의 정규 경로와 글이 달랐다
        root = fs::canonical(root);
        if (sandbox) {
            write("sandbox.project.json", R"({"format":"sandbox.project","version":1})");
        }
        write("content/regen/scripts/regen.ts", "export function onTick() {\n    return 1;\n}\n");
        write("content/regen/pack.json", "{\"id\": \"regen\"}\n");
        write("notes.md", "# 메모\n");
        write("icon.png", "\x89PNG");
    }
    ~TempProject() {
        std::error_code ec;
        fs::remove_all(root, ec);
    }
    void write(const std::string& rel, std::string_view text) const {
        std::ofstream(root / rel, std::ios::binary) << text;
    }
    [[nodiscard]] std::string read(const std::string& rel) const {
        std::ifstream in(root / rel, std::ios::binary);
        std::stringstream s;
        s << in.rdbuf();
        return s.str();
    }
};

struct Rig {
    uihost::ApproxTextMeasure text;
    std::unique_ptr<IdeWorkspace> ws;
    Rig() {
        auto made = IdeWorkspace::create(text);
        REQUIRE(made);
        ws = std::move(*made);
        frame();
    }
    void frame() { REQUIRE(ws->frame({1280, 800})); }
    void feed(std::vector<PlatformEvent> events) {
        ws->feed(events);
        frame();
    }
    void ctrl(Key k, bool shift = false) {
        const u8 bits = shift ? (Modifiers::kCtrl | Modifiers::kShift) : Modifiers::kCtrl;
        feed({KeyDown{k, 0, Modifiers{bits}, false}, KeyUp{k, 0, Modifiers{bits}}});
    }
    void click(Vec2 at) { feed({MouseMove{at, {}}, MouseButtonDown{MouseButton::Left, at, 1}, MouseButtonUp{MouseButton::Left, at}}); }
    void rightClick(Vec2 at) {
        feed({MouseMove{at, {}}, MouseButtonDown{MouseButton::Right, at, 1}, MouseButtonUp{MouseButton::Right, at}});
    }
    void key(Key k, u8 bits = 0) { feed({KeyDown{k, 0, Modifiers{bits}, false}, KeyUp{k, 0, Modifiers{bits}}}); }
    void type(std::u32string_view chars) {
        std::vector<PlatformEvent> events;
        for (const char32_t c : chars) {
            events.push_back(TextInput{c});
        }
        feed(std::move(events));
    }
    [[nodiscard]] std::string line(usize n) const { return std::string(ws->editor().editor().buffer().line(n)); }
    [[nodiscard]] gui::LayoutRect content(gui::DockPaneId id) const {
        REQUIRE(ws->dock().lastFrame() != nullptr);
        for (const gui::DockGroupBox& g : ws->dock().lastFrame()->groups) {
            if (g.active == id) {
                return g.content;
            }
        }
        FAIL("그 패널이 보이지 않는다");
        return {};
    }
};

Vec2 centerIn(const gui::LayoutRect& pane, const gui::LayoutRect& r) {
    return {static_cast<f32>(pane.x + r.x + r.width / 2), static_cast<f32>(pane.y + r.y + r.height / 2)};
}

// 두 팩 — game 이 lib 를 requires (진단 · 언어 기능 시험)
void writePacks(const TempProject& tp) {
    fs::create_directories(tp.root / "content" / "lib" / "scripts");
    fs::create_directories(tp.root / "content" / "game" / "scripts");
    tp.write("content/lib/pack.json", R"({"id": "lib", "version": "0.1.0", "requires": []})");
    tp.write("content/lib/scripts/util.ts",
             "import { i32 } from \"sandbox\"\n\nexport function twice(x: i32): i32 {\n  return x * 2\n}\n");
    tp.write("content/game/pack.json", R"({"id": "game", "version": "0.1.0", "requires": ["lib"]})");
    tp.write("content/game/scripts/helper.ts", "import { i32 } from \"sandbox\"\n\nexport function bump(x: i32): i32 {\n  return x + 1\n}\n");
    tp.write("content/game/scripts/main.ts", "import { i32 } from \"sandbox\"\nimport { twice } from \"@lib/util\"\nimport { bump } from \"./helper\"\n\n"
                                             "export function four(): i32 {\n  return twice(bump(1))\n}\n");
    tp.write("content/regen/pack.json", R"({"id": "regen", "version": "0.1.0", "requires": []})");
}

// 프로세스를 띄우지 않는 런처 — 띄운 인자를 적고, 시험이 로그 · 끝을 정한다
struct FakeLauncher final : editor::services::IProcessLauncher {
    std::vector<editor::services::TestLaunch> launched;
    std::map<u32, std::optional<int>> exits;
    std::vector<u32> stopped;
    Expected<u32> launch(const editor::services::TestLaunch& spec) override {
        launched.push_back(spec);
        const u32 h = static_cast<u32>(launched.size());
        exits[h] = std::nullopt;
        return h;
    }
    std::optional<int> exitCode(u32 handle) override { return exits[handle]; }
    void stop(u32 handle) override {
        stopped.push_back(handle);
        exits[handle] = 1;
    }
};

// 샘플 프로젝트를 임시 폴더로 (검사 · 빌드가 쓰는 build/ · .sandbox/ 가 샘플을 건드리지 않게)
fs::path copySample(const fs::path& to, std::string_view name) {
    const fs::path from = fs::path(SBX_SAMPLES_DIR) / name;
    fs::copy(from, to, fs::copy_options::recursive);
    return to;
}

// 디버거 시험의 프로젝트 — Studio 디버거 패널 시험 (test_gui_debugger) 과 같은 팩 · 기록. <root>/worlds/rec1 (start/ + replay.sbxr)
constexpr std::string_view kDebugRegen = R"(import { defineSystem, i32 } from "sandbox"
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

struct DebugProject {
    fs::path root;
    DebugProject() {
        root = fs::temp_directory_path() / std::format("sbx_ide_dbg_{}", std::random_device{}());
        const auto put = [&](const std::string& rel, std::string_view text) {
            fs::create_directories((root / rel).parent_path());
            std::ofstream(root / rel, std::ios::binary) << text;
        };
        put("sandbox.project.json", R"({"format":"sandbox.project","version":1})");
        put("content/t/pack.json", R"({"id": "t", "version": "1"})");
        put("content/t/scripts/mana.ts", R"(import { defineComponent, field } from "sandbox"
export const Mana = defineComponent({ id: "t.mana", fields: { current: field.f32(1), ticks: field.i32(0) } })
)");
        put("content/t/scripts/regen.ts", kDebugRegen);
        put("content/t/prefabs/wisp.json", R"({"id": "t.wisp", "components": {"core.transform": {}, "t.mana": {}}})");
        ecs::ComponentCatalog cat;
        REQUIRE(comp::registerCoreComponents(cat));
        content::ContentLoadResult r = content::ContentLoader::load(root / "content", std::vector<std::string>{"t"}, cat);
        REQUIRE(r.ok());
        sim::WorldDesc d;
        d.bounds = world::GridBounds{world::ChunkCoord{-1, -1}, world::ChunkCoord{0, 0}};
        d.fillMaterial = "core.grass";
        sim::SimulationWorld w(cat, r.db, d);
        const fs::path rec = root / "worlds" / "rec1";
        REQUIRE(persist::saveWorld(w, rec / "start").has_value());
        replay::ReplayHeader h;
        h.startWorld = "start";
        h.startWorldHash = *w.worldHash();
        h.hashInterval = 2;
        replay::ReplayRecorder recorder(w, h);
        for (u64 c = 0; c < 8; ++c) {
            if (c == 0) {
                w.enqueue(cmd::SimCommand{cmd::CommandHeader{w.currentTick() + 1, 1, 1}, cmd::CreateEntity{Vec2{0.5f, 0.5f}, {}, "t.wisp"}});
            }
            w.tick();
            REQUIRE(recorder.afterTick().has_value());
        }
        REQUIRE(recorder.finish().has_value());
        REQUIRE(replay::writeReplay(recorder.replay(), rec / "replay.sbxr").has_value());
    }
    ~DebugProject() {
        std::error_code ec;
        fs::remove_all(root, ec);
    }
};

std::u32string widen(std::string_view ascii) {
    return std::u32string(ascii.begin(), ascii.end());
}

std::string pathText(const fs::path& p) {
    const std::u8string u = p.generic_u8string();
    return std::string(u.begin(), u.end());
}

std::optional<usize> rowOf(IdeWorkspace& ws, std::string_view text) {
    const auto& rows = ws.explorer().rows();
    for (usize i = 0; i < rows.size(); ++i) {
        if (rows[i].text == text) {
            return i;
        }
    }
    return std::nullopt;
}

} // namespace

TEST_SUITE("ide") {

    TEST_CASE("ide file types: 형식 · 지금 하는 일 (의미 분석이 없는 형식을 지원한다고 하지 않는다)") {
        CHECK(ideFileType("a/b/regen.ts") == IdeFileType::GenesyraScript);
        CHECK(ideFileType("pack.JSON") == IdeFileType::Json);
        CHECK(ideFileType("x.yml") == IdeFileType::Yaml);
        CHECK(ideFileType("README.md") == IdeFileType::Markdown);
        CHECK(ideFileType("hud.gxml") == IdeFileType::Gxml);
        CHECK(ideFileType("hud.gcss") == IdeFileType::Gcss);
        CHECK(ideFileType("LICENSE") == IdeFileType::Text);
        CHECK(ideFileType("icon.png") == IdeFileType::Binary);
        CHECK(ideFileTypeName(IdeFileType::GenesyraScript) == "GenesyraScript");
        const auto ts = ideSupport(IdeFileType::GenesyraScript);
        CHECK(ts.edit);
        CHECK(ts.syntax);
        CHECK(ts.semantic); // 검사기의 진단 (팩 스크립트 — ADR-0218)
        CHECK_FALSE(ideSupport(IdeFileType::Json).semantic);
        CHECK(ideSupport(IdeFileType::Json).validate);
        CHECK_FALSE(ideSupport(IdeFileType::Yaml).syntax);
        CHECK(ideSupport(IdeFileType::Gxml).syntax); // GraphicsUI 강조기 (ADR-0236)
        CHECK(ideSupport(IdeFileType::Gcss).syntax);
        CHECK_FALSE(ideSupport(IdeFileType::Markdown).validate);
        CHECK_FALSE(ideSupport(IdeFileType::Binary).edit);
    }

    TEST_CASE("ide project: 폴더 열기 · 트리 · 경로 검사 (프로젝트 밖 · 절대 경로 거절)") {
        TempProject tp;
        auto p = IdeProject::open(tp.root);
        REQUIRE(p);
        CHECK(p->sandboxProject());
        CHECK_FALSE(p->name().empty());
        const auto& files = p->files();
        CHECK(std::ranges::any_of(files, [](const auto& e) { return e.rel == "content/regen/scripts/regen.ts"; }));
        CHECK(p->resolve("content/regen/pack.json"));
        CHECK_FALSE(p->resolve("../outside.txt"));
        CHECK_FALSE(p->resolve("content/../../outside.txt"));
        CHECK_FALSE(p->resolve(""));
        CHECK_FALSE(p->resolve((tp.root / "notes.md").string()));
        CHECK_FALSE(IdeProject::open(tp.root / "missing"));
        TempProject plain(false);
        auto f = IdeProject::open(plain.root);
        REQUIRE(f);
        CHECK_FALSE(f->sandboxProject()); // 아무 폴더도 연다
    }

    TEST_CASE("ide documents: 열기 · 고치기 · 원자적 저장 · 바깥 변경은 덮어쓰지 않는다 · 이진 거절 · JSON 검사") {
        TempProject tp;
        auto p = IdeProject::open(tp.root);
        REQUIRE(p);
        IdeDocuments docs;
        CHECK_FALSE(docs.open(*p, "icon.png"));
        CHECK_FALSE(docs.open(*p, "nope.ts"));
        auto id = docs.open(*p, "content/regen/scripts/regen.ts");
        REQUIRE(id);
        CHECK(docs.open(*p, "content/regen/scripts/regen.ts").value() == *id); // 같은 문서
        CHECK(docs.type(*id) == IdeFileType::GenesyraScript);
        CHECK_FALSE(docs.dirty(*id));
        REQUIRE(docs.setText(*id, "export function onTick() { return 2; }\n"));
        CHECK(docs.dirty(*id));
        REQUIRE(docs.save(*id));
        CHECK_FALSE(docs.dirty(*id));
        CHECK(tp.read("content/regen/scripts/regen.ts") == "export function onTick() { return 2; }\n");
        // 바깥에서 고쳤다 — 덮어쓰지 않는다 (force 면 쓴다)
        tp.write("content/regen/scripts/regen.ts", "// outside\n");
        REQUIRE(docs.setText(*id, "// mine\n"));
        CHECK_FALSE(docs.save(*id));
        CHECK(tp.read("content/regen/scripts/regen.ts") == "// outside\n");
        REQUIRE(docs.save(*id, true));
        CHECK(tp.read("content/regen/scripts/regen.ts") == "// mine\n");
        // JSON 은 저장 전 검사
        auto j = docs.open(*p, "content/regen/pack.json");
        REQUIRE(j);
        REQUIRE(docs.setText(*j, "{ broken"));
        CHECK_FALSE(docs.save(*j));
        CHECK(tp.read("content/regen/pack.json") == "{\"id\": \"regen\"}\n");
        CHECK_FALSE(docs.close(*j)); // 고친 채로 닫기 거절
        REQUIRE(docs.close(*j, true));
        CHECK_FALSE(docs.isOpen(*j));
    }

    TEST_CASE("ide workspace: 프로젝트 없이 시작 · 메뉴 · 상태 표시줄 · 시작 글 (읽기 전용)") {
        Rig r;
        CHECK(r.ws->project() == nullptr);
        CHECK(r.ws->title() == "GenesyraIDE");
        const auto& menus = r.ws->menus();
        REQUIRE(menus.size() == 7);
        CHECK(menus[0].label == "파일");
        CHECK(menus[5].label == "Git"); // ADR-0239
        CHECK(menus[2].label == "이동");
        CHECK(std::ranges::none_of(menus[2].items, [](const gui::MenuItem& m) { return m.enabled && m.kind != gui::MenuItemKind::separator; })); // 문서가 없다
        CHECK(menus[4].label == "빌드");
        CHECK(std::ranges::none_of(menus[4].items, [](const gui::MenuItem& m) { // 프로젝트가 없다 — 검사 · 빌드 · 실행 꺼짐
            return m.enabled && m.kind != gui::MenuItemKind::separator && !m.label.starts_with("실행 구성"); // 구성은 사용자 설정 — 늘 켜짐
        }));
        CHECK(r.ws->statusBar().left().find("프로젝트 없음") != std::string::npos);
        REQUIRE(r.ws->editor().tabs().size() == 1);
        CHECK(r.ws->editor().tabs()[0].title == "시작");
        CHECK(r.ws->editor().editor().readOnly());
        CHECK(r.ws->editor().editor().text().find("--project") != std::string::npos);
        REQUIRE(r.ws->explorer().rows().size() == 3); // 시작 화면 (ADR-0221) — 폴더 열기 · 새 프로젝트 · 최근 없음
        CHECK(r.ws->explorer().rows()[0].text == "폴더 열기…");
        CHECK_FALSE(r.ws->openFile("x.ts")); // 프로젝트가 없다
        // 도킹: 탐색기 왼쪽 · 출력 아래
        CHECK(r.content(IdeWorkspace::kExplorer).x < r.content(IdeWorkspace::kEditor).x);
        CHECK(r.content(IdeWorkspace::kOutput).y > r.content(IdeWorkspace::kEditor).y);
        CHECK(r.content(IdeWorkspace::kEditor).y >= editor::gui::DockWorkspace::kMenuBarHeight);
    }

    TEST_CASE("ide workspace: 탐색기 누르기로 열기 · 치기 · 고친 표시 · Ctrl+S 저장 · Ctrl+W 닫기 · Ctrl+Q") {
        TempProject tp;
        Rig r;
        REQUIRE(r.ws->openProject(tp.root));
        r.frame();
        CHECK(r.ws->explorer().header().find("Genesyra 프로젝트") != std::string::npos);
        const auto row = rowOf(*r.ws, "regen.ts");
        REQUIRE(row);
        r.ws->explorer().reveal(*row);
        r.frame();
        const auto bounds = r.ws->explorer().rowBounds(*row);
        REQUIRE(bounds);
        r.click(centerIn(r.content(IdeWorkspace::kExplorer), *bounds));
        REQUIRE(r.ws->activeDocument());
        CHECK(r.ws->editor().editor().text() == "export function onTick() {\n    return 1;\n}\n");
        CHECK_FALSE(r.ws->editor().editor().readOnly());
        CHECK(r.ws->title().find("regen.ts") != std::string::npos);
        CHECK(r.ws->statusBar().right().find("GenesyraScript") != std::string::npos);
        CHECK(r.ws->statusBar().right().find("줄 1, 칸 1") != std::string::npos);
        // 글자를 친다 (편집기에 포커스 — 열면 옮긴다)
        r.feed({TextInput{U'/'}, TextInput{U'/'}, TextInput{U'한'}});
        CHECK(r.ws->editor().editor().text().starts_with("//한export"));
        CHECK(r.ws->dirty(*r.ws->activeDocument()));
        CHECK(r.ws->title().ends_with("●"));
        CHECK(r.ws->editor().tabs()[0].dirty);
        CHECK(r.ws->statusBar().right().find("칸 4") != std::string::npos); // 한글 한 글자 = 한 칸
        CHECK(tp.read("content/regen/scripts/regen.ts").starts_with("export")); // 아직 저장 전
        r.ctrl(Key::S);
        CHECK(tp.read("content/regen/scripts/regen.ts").starts_with("//한export"));
        CHECK_FALSE(r.ws->dirty(*r.ws->activeDocument()));
        CHECK_FALSE(r.ws->title().ends_with("●"));
        // 두 번째 문서 · Ctrl+Tab · 고친 채 닫기 거절
        REQUIRE(r.ws->openFile("notes.md"));
        r.frame();
        CHECK(r.ws->editor().tabs().size() == 2);
        CHECK(r.ws->statusBar().right().find("Markdown") != std::string::npos);
        r.feed({TextInput{U'x'}});
        r.ctrl(Key::W);
        CHECK(r.ws->editor().tabs().size() == 2); // 고친 문서는 닫지 않는다
        r.ctrl(Key::S, true);                     // 모두 저장
        CHECK(tp.read("notes.md") == "x# 메모\n");
        r.ctrl(Key::W);
        CHECK(r.ws->editor().tabs().size() == 1);
        CHECK(r.ws->title().find("regen.ts") != std::string::npos);
        r.ctrl(Key::Q);
        CHECK(r.ws->quitRequested());
        // 출력에 기록
        const auto& out = r.ws->output().rows();
        CHECK(std::ranges::any_of(out, [](const ide::gui::IdeRow& row) { return row.text == "저장: notes.md"; }));
    }

    TEST_CASE("ide workspace: 저장 실패는 문제 패널 · 바깥 변경 · 고친 문서가 있으면 다른 프로젝트를 열지 않는다") {
        TempProject tp;
        Rig r;
        REQUIRE(r.ws->openProject(tp.root));
        REQUIRE(r.ws->openFile("content/regen/pack.json"));
        r.frame();
        r.feed({TextInput{U'{'}});
        CHECK_FALSE(r.ws->saveActive()); // "{{" — JSON 이 아니다
        REQUIRE(r.ws->problems().rows().size() == 1);
        CHECK(r.ws->problems().rows()[0].text.starts_with("content/regen/pack.json: "));
        CHECK(tp.read("content/regen/pack.json") == "{\"id\": \"regen\"}\n");
        TempProject other;
        CHECK_FALSE(r.ws->openProject(other.root));
        CHECK(r.ws->project()->root() == fs::weakly_canonical(tp.root));
    }

    TEST_CASE("ide diagnostics (ADR-0218): 월드 없이 팩 스크립트 검사 · 의존 팩 · 입력 멈춤 300 ms · 밑줄 · 문제 패널 · 저장 안 한 글") {
        TempProject tp;
        fs::create_directories(tp.root / "content" / "lib" / "scripts");
        fs::create_directories(tp.root / "content" / "game" / "scripts");
        tp.write("content/lib/pack.json", R"({"id": "lib", "version": "0.1.0", "requires": []})");
        tp.write("content/lib/scripts/util.ts",
                 "import { i32 } from \"sandbox\"\n\nexport function twice(x: i32): i32 {\n  return x * 2\n}\n");
        tp.write("content/game/pack.json", R"({"id": "game", "version": "0.1.0", "requires": ["lib"]})");
        tp.write("content/game/scripts/main.ts",
                 "import { i32 } from \"sandbox\"\nimport { twice } from \"@lib/util\"\n\nexport function four(): i32 {\n  return twice(2)\n}\n");
        tp.write("content/regen/pack.json", R"({"id": "regen", "version": "0.1.0", "requires": []})");
        Rig r;
        REQUIRE(r.ws->openProject(tp.root));
        const auto& packs = r.ws->scripts().packs();
        CHECK(packs.size() == 3);
        CHECK(r.ws->scripts().scriptOf("content/game/scripts/main.ts").has_value());
        CHECK_FALSE(r.ws->scripts().scriptOf("content/game/pack.json").has_value());
        CHECK_FALSE(r.ws->scripts().scriptOf("notes.md").has_value());
        const auto errors = [&r] {
            return std::ranges::count_if(r.ws->diagnostics(), [](const editor::ScriptMark& m) { return m.error; });
        };
        // 열면 곧 분석 — 의존 팩의 함수를 import 해도 오류 없음
        REQUIRE(r.ws->openFile("content/game/scripts/main.ts"));
        r.ws->setTime(1.0);
        r.frame();
        CHECK(r.ws->analyses() == 1);
        CHECK(errors() == 0);
        CHECK(r.ws->statusBar().left().find("오류 0") != std::string::npos);
        // 모르는 이름 — 입력이 멈추고 300 ms 뒤에 분석
        r.ws->editor().editor().buffer().moveTo({4, 9}, false); // "  return " 뒤
        r.ws->setTime(2.0);
        r.feed({TextInput{U'z'}, TextInput{U'z'}});
        CHECK(r.ws->editor().editor().text().find("return zztwice(2)") != std::string::npos);
        r.ws->setTime(2.1);
        r.frame();
        CHECK(r.ws->analyses() == 1); // 아직 (100 ms)
        CHECK(r.ws->statusBar().left().find("검사 중") != std::string::npos);
        r.ws->setTime(2.4);
        r.frame();
        CHECK(r.ws->analyses() == 2);
        REQUIRE(errors() >= 1);
        const editor::ScriptMark& m = r.ws->diagnostics().front();
        CHECK_FALSE(m.code.empty());
        CHECK(m.begin >= r.ws->editor().editor().text().find("zztwice"));
        const auto& rows = r.ws->problems().rows();
        REQUIRE_FALSE(rows.empty());
        CHECK(rows[0].text.starts_with("content/game/scripts/main.ts:5:"));
        CHECK(r.ws->problems().header().starts_with("오류 "));
        CHECK(r.ws->statusBar().left().find("오류 0") == std::string::npos);
        // 문제 줄 누르기 = 그 자리로 (캐럿)
        r.ws->editor().editor().buffer().moveTo({0, 0}, false);
        REQUIRE(r.ws->dock().focusPane(IdeWorkspace::kProblems));
        r.frame();
        const auto row0 = r.ws->problems().rowBounds(0);
        REQUIRE(row0);
        r.click(centerIn(r.content(IdeWorkspace::kProblems), *row0));
        CHECK(r.ws->editor().editor().buffer().selection().caret.line == 4);
        // 되돌리면 (Ctrl+Z) 오류가 사라진다
        r.ctrl(Key::Z);
        r.ws->setTime(5.0);
        r.frame();
        CHECK(errors() == 0);
        // 의존 팩 파일을 저장하지 않고 고치면 그 글로 — 함수 이름을 바꾸면 main 의 import 가 오류
        REQUIRE(r.ws->openFile("content/lib/scripts/util.ts"));
        const std::string util = r.ws->editor().editor().text();
        r.ws->editor().editor().buffer().moveTo({2, 16}, false); // "twice" 뒤
        r.feed({TextInput{U'X'}});
        REQUIRE(r.ws->openFile("content/game/scripts/main.ts")); // 문서 바꾸기 = 편집기 글을 문서로
        r.ws->setTime(6.0);
        r.frame();
        CHECK(errors() >= 1);
        CHECK(tp.read("content/lib/scripts/util.ts") == util); // 디스크는 그대로
        // 팩 스크립트가 아니면 진단 없음
        REQUIRE(r.ws->openFile("notes.md"));
        r.ws->setTime(7.0);
        r.frame();
        CHECK(r.ws->diagnostics().empty());
        CHECK(r.ws->statusBar().left().find("오류") == std::string::npos);
    }

    TEST_CASE("ide language (ADR-0219): F12 정의로 · Shift+F12 참조 · hover · 완성 · 서명 · F2 이름 바꾸기 (다른 파일은 저장 안 한 문서로)") {
        TempProject tp;
        writePacks(tp);
        Rig r;
        REQUIRE(r.ws->openProject(tp.root));
        REQUIRE(r.ws->openFile("content/game/scripts/main.ts"));
        f64 now = 1.0;
        const auto tick = [&](f64 dt) {
            now += dt;
            r.ws->setTime(now);
            r.frame();
        };
        tick(0);
        auto& ed = r.ws->editor().editor();
        const auto activeRel = [&r] { return r.ws->documents().rel(*r.ws->activeDocument()); };
        // 메뉴 — 팩 스크립트면 켜짐
        const auto menuItem = [&r](std::string_view menu, std::string_view label) -> const gui::MenuItem* {
            for (const gui::MenuBarItem& m : r.ws->menus()) {
                for (const gui::MenuItem& i : m.items) {
                    if (m.label == menu && i.label.starts_with(label)) {
                        return &i;
                    }
                }
            }
            return nullptr;
        };
        REQUIRE(menuItem("이동", "정의로 이동") != nullptr);
        CHECK(menuItem("이동", "정의로 이동")->enabled);
        CHECK(menuItem("편집", "이름 바꾸기")->enabled);

        // F12 — "return twice(bump(1))" 의 twice → 의존 팩 lib 의 util.ts 를 열고 선언 줄로
        ed.buffer().moveTo({5, 10}, false);
        r.key(Key::F12);
        CHECK(activeRel() == "content/lib/scripts/util.ts");
        CHECK(ed.buffer().selection().caret.line == 2);
        CHECK(r.ws->dock().focusedPane() == IdeWorkspace::kEditor);

        // Shift+F12 — 참조는 찾기 결과 패널에 (선언 · import · 호출), 누르면 그 자리로
        REQUIRE(r.ws->openFile("content/game/scripts/main.ts"));
        ed.buffer().moveTo({5, 10}, false);
        r.key(Key::F12, Modifiers::kShift);
        CHECK(r.ws->references().header().starts_with("참조 'twice'"));
        const auto& refs = r.ws->references().rows();
        REQUIRE(refs.size() >= 3);
        CHECK(std::ranges::any_of(refs, [](const ide::gui::IdeRow& row) { return row.text.starts_with("content/lib/scripts/util.ts:3"); }));
        CHECK(std::ranges::any_of(refs, [](const ide::gui::IdeRow& row) { return row.text.starts_with("content/game/scripts/main.ts:6"); }));
        REQUIRE(r.ws->locations().size() == refs.size());
        usize utilRow = 0;
        for (usize i = 0; i < refs.size(); ++i) {
            if (refs[i].text.starts_with("content/lib/scripts/util.ts")) {
                utilRow = i;
            }
        }
        REQUIRE(r.ws->dock().focusPane(IdeWorkspace::kReferences));
        r.frame();
        const auto rb = r.ws->references().rowBounds(utilRow);
        REQUIRE(rb);
        r.click(centerIn(r.content(IdeWorkspace::kReferences), *rb));
        CHECK(activeRel() == "content/lib/scripts/util.ts");
        CHECK(ed.buffer().selection().caret.line == 2);

        // hover — 마우스가 twice 위에 0.35 초 멈추면 서명 (어림 글자 폭 = 0.55 em)
        REQUIRE(r.ws->openFile("content/game/scripts/main.ts"));
        tick(0.5);
        const gui::LayoutRect pane = r.content(IdeWorkspace::kEditor);
        const auto charAt = [&](usize line, usize col) {
            const double x = pane.x + ed.gutterWidth() + 6.0 + static_cast<double>(col) * 13.0 * 0.55 + 2.0;
            const double y = pane.y + ide::gui::IdeEditorPanel::kTabsHeight + (static_cast<double>(line) + 0.5) * ed.lineHeight() - ed.scrollY();
            return Vec2{static_cast<f32>(x), static_cast<f32>(y)};
        };
        r.feed({MouseMove{charAt(5, 10), {}}});
        REQUIRE(ed.hoverPos());
        CHECK(ed.hoverPos()->line == 5);
        tick(0.1);
        CHECK_FALSE(ed.tip()); // 아직 0.35 초가 안 됐다
        tick(0.3);
        REQUIRE(ed.tip());
        CHECK_FALSE(ed.tip()->above);
        REQUIRE_FALSE(ed.tip()->lines.empty());
        CHECK(ed.tip()->lines.front().text.find("twice") != std::string::npos);
        r.feed({MouseMove{charAt(0, 2), {}}}); // 옮기면 닫고 다시 센다
        tick(0.01);
        CHECK_FALSE(ed.tip());

        // 완성 — 새 줄에 "const a = tw" + Ctrl+Space → 후보 twice, Esc 로 닫기
        REQUIRE(r.ws->dock().focusPane(IdeWorkspace::kEditor));
        r.ws->editor().focusEditor();
        ed.buffer().moveTo({5, 23}, false); // "  return twice(bump(1))" 끝
        r.key(Key::Enter);
        r.type(U"const a = tw");
        r.ctrl(Key::Space);
        REQUIRE(r.ws->editor().assist().completionOpen());
        const auto items = r.ws->editor().assist().completionItems();
        CHECK(std::ranges::any_of(items, [](const script::CompletionItem& c) { return c.label == "twice"; }));
        REQUIRE(ed.popup());
        r.key(Key::Escape);
        CHECK_FALSE(r.ws->editor().assist().completionOpen());
        CHECK_FALSE(ed.popup());
        // 서명 — '(' 를 치면 앞 이름의 서명을 그 줄 위에, ')' 면 닫는다
        r.type(U"ice(");
        CHECK(r.line(6) == "  const a = twice()"); // ')' 는 자동으로 닫았다 (ADR-0233)
        REQUIRE(r.ws->editor().assist().signatureOpen());
        REQUIRE(ed.tip());
        CHECK(ed.tip()->above);
        CHECK(ed.tip()->lines.front().text.find("twice") != std::string::npos);
        r.type(U"1)");
        CHECK(r.line(6) == "  const a = twice(1)"); // 닫은 ')' 위를 덮어 쳤다
        CHECK_FALSE(r.ws->editor().assist().signatureOpen());
        // 완성 넣기 — '.' 없이 Ctrl+Space 후 Enter
        r.key(Key::Enter);
        r.type(U"const b = twi");
        r.ctrl(Key::Space);
        REQUIRE(r.ws->editor().assist().completionOpen());
        r.key(Key::Enter);
        CHECK_FALSE(r.ws->editor().assist().completionOpen());
        CHECK(r.line(7).starts_with("  const b = twice"));
        REQUIRE(r.ws->closeActive(true)); // 버린다 — 디스크 글로

        // F2 — 의존 팩 (lib) 의 이름은 그 팩에서 바꾼다 (언어 서비스의 규칙 — Studio 와 같다): 거절, 글은 그대로
        REQUIRE(r.ws->openFile("content/game/scripts/main.ts"));
        tick(0.5);
        const std::string mainText = ed.text();
        ed.buffer().moveTo({5, 11}, false); // "tw|ice"
        r.key(Key::F2);
        REQUIRE(ed.inputOpen());
        CHECK(ed.inputText() == "twice");
        r.type(U"double");
        r.key(Key::Enter);
        CHECK(ed.text() == mainText);
        CHECK(std::ranges::any_of(r.ws->output().rows(), [](const ide::gui::IdeRow& row) { return row.text.find("그 팩에서 바꾼다") != std::string::npos; }));
        // F2 — 같은 팩의 helper.ts 에 선언된 bump 를 step 으로: 이 파일은 한 되돌리기 단계, helper.ts 는 고친 채 (저장 안 한) 문서로
        const std::string helperDisk = tp.read("content/game/scripts/helper.ts");
        ed.buffer().moveTo({5, 16}, false); // "b|ump"
        r.key(Key::F2);
        REQUIRE(ed.inputOpen());
        CHECK(ed.inputText() == "bump");
        r.type(U"step");
        r.key(Key::Enter);
        CHECK_FALSE(ed.inputOpen());
        CHECK(r.line(2) == "import { step } from \"./helper\"");
        CHECK(r.line(5) == "  return twice(step(1))");
        CHECK(ed.buffer().selection().caret == editor::gui::CodePos{5, 16}); // 바꾼 이름 안의 같은 자리
        CHECK(activeRel() == "content/game/scripts/main.ts");
        const std::vector<IdeDocuments::DocId> docs = r.ws->documents().openDocuments();
        const auto helper = std::ranges::find_if(docs, [&r](IdeDocuments::DocId id) {
            return r.ws->documents().rel(id) == "content/game/scripts/helper.ts";
        });
        REQUIRE(helper != docs.end());
        CHECK(r.ws->documents().dirty(*helper));
        CHECK(r.ws->documents().text(*helper).find("export function step(x: i32)") != std::string::npos);
        CHECK(tp.read("content/game/scripts/helper.ts") == helperDisk); // 저장은 사용자가
        CHECK(std::ranges::any_of(r.ws->editor().tabs(), [](const ide::gui::IdeEditorPanel::Tab& t) { return t.title == "helper.ts" && t.dirty; }));
        CHECK(std::ranges::any_of(r.ws->output().rows(), [](const ide::gui::IdeRow& row) { return row.text.starts_with("'step' 로 바꿨다 — 이 파일 2 곳 · 다른 파일 1 개"); }));
        // 바꾼 뒤에도 오류 없음 (저장 안 한 helper.ts 의 글로 검사)
        tick(0.5);
        CHECK(r.ws->analyses() >= 1);
        CHECK(std::ranges::count_if(r.ws->diagnostics(), [](const editor::ScriptMark& m) { return m.error; }) == 0);
        // 한 단계 되돌리기 — 이 파일은 원래대로
        r.ctrl(Key::Z);
        CHECK(r.line(5) == "  return twice(bump(1))");

        // 팩 스크립트가 아니면 꺼짐 — 키는 편집기 · 작업 공간으로, 메뉴는 꺼짐
        REQUIRE(r.ws->openFile("notes.md"));
        r.frame();
        CHECK_FALSE(r.ws->editor().assist().enabled());
        CHECK_FALSE(menuItem("이동", "정의로 이동")->enabled);
    }

    TEST_CASE("ide language: 설치 패키지는 읽기 전용 — F12 로 열면 읽기 전용, F2 는 그 파일을 고치지 않고 거절 · 빠른 수정") {
        TempProject tp;
        writePacks(tp);
        fs::create_directories(tp.root / ".sandbox" / "packages" / "inv" / "scripts");
        tp.write(".sandbox/packages/inv/pack.json", R"({"id": "inv", "version": "1.0.0", "requires": []})");
        tp.write(".sandbox/packages/inv/scripts/bag.ts", "import { i32 } from \"sandbox\"\n\nexport function size(): i32 {\n  return 3\n}\n");
        tp.write("content/game/pack.json", R"({"id": "game", "version": "0.1.0", "requires": ["lib", "inv"]})");
        tp.write("content/game/scripts/use.ts",
                 "import { i32 } from \"sandbox\"\nimport { size } from \"@inv/bag\"\n\nexport function all(): i32 {\n  return size()\n}\n");
        Rig r;
        REQUIRE(r.ws->openProject(tp.root));
        REQUIRE(r.ws->openFile("content/game/scripts/use.ts"));
        r.ws->setTime(1.0);
        r.frame();
        CHECK(std::ranges::count_if(r.ws->diagnostics(), [](const editor::ScriptMark& m) { return m.error; }) == 0);
        auto& ed = r.ws->editor().editor();
        const std::string use = ed.text();
        // F2 — 설치 패키지에 선언된 이름 → 거절 (그 팩에서 바꾼다), 이 파일도 그대로
        ed.buffer().moveTo({4, 10}, false);
        r.key(Key::F2);
        REQUIRE(ed.inputOpen());
        r.type(U"count");
        r.key(Key::Enter);
        CHECK(ed.text() == use);
        CHECK(std::ranges::any_of(r.ws->output().rows(), [](const ide::gui::IdeRow& row) { return row.text.starts_with("F2 — "); }));
        // F12 — 설치 패키지의 파일을 읽기 전용으로 연다
        ed.buffer().moveTo({4, 10}, false);
        r.key(Key::F12);
        CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == ".sandbox/packages/inv/scripts/bag.ts");
        CHECK(ed.readOnly());
        CHECK(r.ws->statusBar().left().find("읽기 전용") != std::string::npos);
        const std::string bag = ed.text();
        r.type(U"x");
        CHECK(ed.text() == bag); // 글은 그대로
        CHECK_FALSE(r.ws->dirty(*r.ws->activeDocument()));
        // 빠른 수정 — 틀린 이름 "twise" 에 Ctrl+. → 'twice' 로 바꾸기
        REQUIRE(r.ws->openFile("content/game/scripts/main.ts"));
        ed.replace({5, 9}, {5, 14}, "twise");
        r.ws->setTime(5.0);
        r.frame();
        ed.buffer().moveTo({5, 10}, false);
        r.key(Key::Period, Modifiers::kCtrl);
        REQUIRE(r.ws->editor().assist().quickFixOpen());
        const auto& fixes = r.ws->editor().assist().quickFixList();
        REQUIRE_FALSE(fixes.empty());
        CHECK(fixes.front().title == "'twice' 로 바꾸기");
        r.key(Key::Enter);
        CHECK_FALSE(r.ws->editor().assist().quickFixOpen());
        CHECK(r.line(5) == "  return twice(bump(1))");
    }

    TEST_CASE("ide explorer (ADR-0220): 맥락 메뉴 · 이름 묻기 · 새 파일 · 새 폴더 · 이름 바꾸기 · 옮기기 · 복제 · 휴지통 · 열린 문서 따라가기") {
        TempProject tp;
        Rig r;
        REQUIRE(r.ws->openProject(tp.root));
        r.frame();
        const auto exists = [&tp](const std::string& rel) { return fs::exists(tp.root / rel); };
        const auto logged = [&r](std::string_view part) {
            return std::ranges::any_of(r.ws->output().rows(), [part](const ide::gui::IdeRow& row) { return row.text.find(part) != std::string::npos; });
        };
        const auto activeRel = [&r] { return r.ws->activeDocument() ? r.ws->documents().rel(*r.ws->activeDocument()) : std::string(); };

        // 오른쪽 누르기 = 맥락 메뉴 (GraphicsUI OverlayManager — 메뉴 바와 같은 것), 그 줄을 고른다 (열지 않는다)
        const auto notes = r.ws->explorerRowOf("notes.md");
        REQUIRE(notes);
        const auto rb = r.ws->explorer().rowBounds(*notes);
        REQUIRE(rb);
        r.rightClick(centerIn(r.content(IdeWorkspace::kExplorer), *rb));
        REQUIRE(r.ws->dock().menuOpen());
        const auto layers = r.ws->dock().menuLayers();
        REQUIRE(layers.size() == 1);
        CHECK(layers[0].kind == gui::OverlayKind::context_menu);
        CHECK(layers[0].item_count == 10); // 열기 · ─ · 새 파일 · 새 폴더 · ─ · 이름 바꾸기 · 옮기기 · 복제 · ─ · 휴지통
        CHECK(r.ws->explorer().selected() == notes);
        CHECK_FALSE(r.ws->activeDocument());
        // "이름 바꾸기…" (다섯째 — 줄 28 · 가름 9 · 여백 4)
        const gui::LayoutRect m = layers[0].bounds;
        r.click({static_cast<f32>(m.x + 40), static_cast<f32>(m.y + 4 + 28 + 9 + 28 + 28 + 9 + 14)});
        CHECK_FALSE(r.ws->dock().menuOpen());
        REQUIRE(r.ws->explorer().prompting());
        CHECK(r.ws->explorer().promptText() == "notes.md");
        CHECK(r.ws->explorer().promptLabel().starts_with("새 이름 (notes.md)"));
        r.type(U"guide.md"); // 처음 글은 골라져 있다 — 치면 바뀐다
        r.key(Key::Enter);
        CHECK_FALSE(r.ws->explorer().prompting());
        CHECK_FALSE(exists("notes.md"));
        CHECK(exists("guide.md"));
        CHECK(r.ws->explorerRowOf("guide.md") == r.ws->explorer().selected());
        CHECK(logged("이름 바꾸기: notes.md → guide.md"));

        // F2 · Esc = 그만 (아무것도 바꾸지 않는다)
        REQUIRE(r.ws->dock().focusPane(IdeWorkspace::kExplorer));
        r.ws->explorer().focusList();
        r.key(Key::F2);
        REQUIRE(r.ws->explorer().prompting());
        r.type(U"zzz.md");
        r.key(Key::Escape);
        CHECK_FALSE(r.ws->explorer().prompting());
        CHECK(exists("guide.md"));

        // 새 파일 · 새 폴더 (이미 있으면 거절 — 덮어쓰지 않는다), 새 파일은 열린다
        REQUIRE(r.ws->createFile("content/regen/scripts", "extra.ts"));
        CHECK(exists("content/regen/scripts/extra.ts"));
        CHECK(activeRel() == "content/regen/scripts/extra.ts");
        CHECK(r.ws->editor().assist().enabled()); // 팩 스크립트
        CHECK_FALSE(r.ws->createFile("content/regen/scripts", "extra.ts"));
        CHECK_FALSE(r.ws->createFile("", "../out.txt"));
        REQUIRE(r.ws->createFolder("", "docs"));
        CHECK(fs::is_directory(tp.root / "docs"));
        // 빈 곳 오른쪽 누르기 = 맨 위의 새 파일 · 새 폴더 · 새로 고침
        const gui::LayoutRect ex = r.content(IdeWorkspace::kExplorer);
        r.rightClick({static_cast<f32>(ex.x + 40), static_cast<f32>(ex.y + ex.height - 10)});
        REQUIRE(r.ws->dock().menuOpen());
        CHECK(r.ws->dock().menuLayers()[0].item_count == 4);
        r.click({static_cast<f32>(r.ws->dock().menuLayers()[0].bounds.x + 40), static_cast<f32>(r.ws->dock().menuLayers()[0].bounds.y + 4 + 14)});
        REQUIRE(r.ws->explorer().prompting());
        CHECK(r.ws->explorer().promptLabel().starts_with("새 파일 이름 (맨 위)"));
        r.type(U"todo.md");
        r.key(Key::Enter);
        CHECK(exists("todo.md"));
        CHECK(activeRel() == "todo.md");

        // 열린 (고치지 않은) 문서의 이름을 바꾸면 그 문서가 따라간다 — 같은 탭 · 지금 문서
        REQUIRE(r.ws->openFile("content/regen/scripts/regen.ts"));
        REQUIRE(r.ws->renameEntry("content/regen/scripts/regen.ts", "tick.ts"));
        CHECK(activeRel() == "content/regen/scripts/tick.ts");
        CHECK(r.ws->editor().editor().text().find("onTick") != std::string::npos);
        // 고친 문서가 걸리면 거절 — 파일 · 글 그대로
        r.type(U"// x\n");
        CHECK_FALSE(r.ws->trashEntry("content/regen/scripts/tick.ts"));
        CHECK_FALSE(r.ws->moveEntry("content/regen/scripts", ""));
        CHECK(exists("content/regen/scripts/tick.ts"));
        CHECK(logged("고친 문서"));
        REQUIRE(r.ws->saveActive());
        // 폴더 옮기기 — 안의 열린 문서도 새 자리로
        REQUIRE(r.ws->createFolder("content/regen", "lib"));
        REQUIRE(r.ws->moveEntry("content/regen/scripts/extra.ts", "content/regen/lib"));
        CHECK(exists("content/regen/lib/extra.ts"));
        CHECK(std::ranges::any_of(r.ws->documents().openDocuments(),
                                  [&r](IdeDocuments::DocId id) { return r.ws->documents().rel(id) == "content/regen/lib/extra.ts"; }));
        // 복제
        const auto copy = r.ws->duplicateEntry("guide.md");
        REQUIRE(copy);
        CHECK(*copy == "guide_copy.md");
        CHECK(exists("guide_copy.md"));

        // 지킴 — sandbox.project.json · 맨 위 content 는 이름 바꾸기 · 옮기기 · 휴지통 거절 (맥락 메뉴에서도 꺼짐)
        CHECK_FALSE(r.ws->trashEntry("sandbox.project.json"));
        CHECK_FALSE(r.ws->renameEntry("content", "stuff"));
        CHECK(exists("sandbox.project.json"));
        const auto content = r.ws->explorerRowOf("content");
        REQUIRE(content);
        r.ws->explorer().reveal(*content);
        r.frame();
        const auto crb = r.ws->explorer().rowBounds(*content);
        REQUIRE(crb);
        r.rightClick(centerIn(r.content(IdeWorkspace::kExplorer), *crb));
        REQUIRE(r.ws->dock().menuOpen());
        CHECK(r.ws->dock().menuLayers()[0].item_count == 8); // 폴더 — 열기 없음
        r.key(Key::Escape);
        CHECK_FALSE(r.ws->dock().menuOpen());

        // Delete = 휴지통 (.sandbox/trash — 되살릴 수 있다), 열린 문서는 닫는다
        REQUIRE(r.ws->openFile("content/regen/scripts/tick.ts"));
        const auto tick = r.ws->explorerRowOf("content/regen/scripts/tick.ts");
        REQUIRE(tick);
        REQUIRE(r.ws->dock().focusPane(IdeWorkspace::kExplorer));
        r.ws->explorer().select(*tick);
        r.ws->explorer().focusList();
        r.key(Key::Delete);
        CHECK_FALSE(exists("content/regen/scripts/tick.ts"));
        CHECK(fs::exists(tp.root / ".sandbox" / "trash"));
        CHECK(activeRel() != "content/regen/scripts/tick.ts");
        CHECK(std::ranges::none_of(r.ws->documents().openDocuments(),
                                   [&r](IdeDocuments::DocId id) { return r.ws->documents().rel(id) == "content/regen/scripts/tick.ts"; }));
        CHECK(logged("휴지통으로: content/regen/scripts/tick.ts"));
        CHECK_FALSE(r.ws->explorerRowOf("content/regen/scripts/tick.ts"));
    }

    TEST_CASE("ide settings (ADR-0221): 최근 프로젝트 · 테마 · 배치 왕복, 없어진 폴더, 10 개, 깨진 파일 · 더 새 판") {
        TempProject a;
        TempProject b(false);
        const fs::path file = a.root / "cfg" / "ide.json";
        using ide::services::IdeSettings;
        IdeSettings s1(file);
        s1.load(); // 없음 — 기본값, 경고 없음
        CHECK(s1.recent().empty());
        CHECK(s1.takeWarnings().empty());
        s1.remember(a.root, "a", true);
        s1.remember(b.root, "b", false);
        s1.remember(a.root, "a", true); // 같은 폴더 — 맨 앞으로, 하나만
        s1.setTheme("light");
        s1.setLayout({std::byte{0x01}, std::byte{0xAB}, std::byte{0xFF}}, 7);
        REQUIRE(s1.save());
        IdeSettings s2(file);
        s2.load();
        REQUIRE(s2.recent().size() == 2);
        CHECK(s2.recent()[0].name == "a");
        CHECK(s2.recent()[0].sandbox);
        CHECK_FALSE(s2.recent()[1].sandbox);
        CHECK_FALSE(s2.recent()[0].openedAt.empty());
        CHECK(s2.theme() == "light");
        CHECK(s2.layout() == std::vector<std::byte>{std::byte{0x01}, std::byte{0xAB}, std::byte{0xFF}});
        CHECK(s2.layoutVersion() == 7);
        // 없어진 폴더는 missing (지우지 않는다)
        {
            TempProject gone(false);
            s2.remember(gone.root, "gone", false);
            REQUIRE(s2.save());
        }
        IdeSettings s3(file);
        s3.load();
        REQUIRE(s3.recent().size() == 3);
        CHECK(s3.recent()[0].missing);
        CHECK_FALSE(s3.recent()[1].missing);
        s3.forget(s3.recent()[0].dir);
        CHECK(s3.recent().size() == 2);
        for (int i = 0; i < 12; ++i) {
            s3.remember(a.root / std::format("p{}", i), "p", false);
        }
        CHECK(s3.recent().size() == IdeSettings::kMaxRecent);
        // 깨진 파일 — 옆으로 옮기고 기본값
        a.write("cfg/ide.json", "{ not json");
        IdeSettings s4(file);
        s4.load();
        CHECK(s4.recent().empty());
        CHECK(s4.takeWarnings().size() == 1);
        CHECK(fs::exists(a.root / "cfg" / "ide.json.broken"));
        // 더 새 판 — 읽기만, 저장해도 덮어쓰지 않는다
        const std::string newer = R"({"format": "sandbox.ide.settings", "version": 9, "recentProjects": [], "theme": "dark"})";
        a.write("cfg/ide.json", newer);
        IdeSettings s5(file);
        s5.load();
        CHECK(s5.takeWarnings().size() == 1);
        s5.setTheme("light");
        REQUIRE(s5.save());
        CHECK(a.read("cfg/ide.json") == newer);
        // 타입이 틀린 키 (PR #1 리뷰) — 던지지 않는다. format 이 수면 깨진 파일 (옆으로), 다른 키는 기본값
        a.write("cfg/ide.json", R"({"format": 1})");
        IdeSettings s6(file);
        CHECK_NOTHROW(s6.load());
        CHECK(s6.takeWarnings().size() == 1);
        CHECK(fs::exists(a.root / "cfg" / "ide.json.broken"));
        a.write("cfg/ide.json", R"({"format": "sandbox.ide.settings", "version": "x", "theme": 3, "runConfig": [], "toolbar": "no",
                                    "layoutVersion": -2, "layout": 5,
                                    "recentProjects": [{"path": ".", "name": 1, "sandbox": "y", "openedAt": {}, "active": 2}]})");
        IdeSettings s7(file);
        CHECK_NOTHROW(s7.loadReadOnly());
        CHECK(s7.theme().empty());
        CHECK(s7.layoutVersion() == 0);
        CHECK(s7.toolbar());
        REQUIRE(s7.recent().size() == 1);
        CHECK_FALSE(s7.recent()[0].sandbox);
        CHECK(s7.recent()[0].active.empty());
        // 파일이 없으면 읽지도 쓰지도 않는다
        IdeSettings none;
        none.remember(a.root, "a", true);
        CHECK(none.save());
    }

    TEST_CASE("ide start (ADR-0221): 시작 화면 · 최근 열기 · 프로젝트 닫기 · 새 프로젝트 (이름 칸 둘) · Ctrl+O · 목록에서 빼기 · 배치 · 테마 저장") {
        TempProject tp;
        TempProject other(false);
        TempProject cfg(false);
        const fs::path file = cfg.root / "ide.json";
        {
            Rig r;
            r.ws->useSettings(file, true);
            r.frame();
            // 시작 화면 — 폴더 열기 · 새 프로젝트 · "최근 프로젝트 없음"
            REQUIRE(r.ws->startRows().size() == 3);
            CHECK(r.ws->startRows()[0].action == IdeWorkspace::StartAction::OpenFolder);
            CHECK(r.ws->explorer().rows()[2].text == "최근 프로젝트 없음");
            CHECK(r.ws->menus()[0].items[0].enabled); // 파일 › 폴더 열기… (켜짐)
            REQUIRE(r.ws->openProject(tp.root));
            REQUIRE(r.ws->settings().recent().size() == 1);
            // 고친 문서가 있으면 닫지 않는다
            REQUIRE(r.ws->openFile("notes.md"));
            r.type(U"x");
            CHECK_FALSE(r.ws->closeProject());
            REQUIRE(r.ws->saveActive());
            REQUIRE(r.ws->closeProject());
            CHECK(r.ws->project() == nullptr);
            CHECK_FALSE(r.ws->activeDocument());
            r.frame();
            // 최근 줄 누르기 = 열기
            REQUIRE(r.ws->startRows().size() == 4);
            CHECK(r.ws->startRows()[3].action == IdeWorkspace::StartAction::Recent);
            const auto row = r.ws->explorer().rowBounds(3);
            REQUIRE(row);
            r.click(centerIn(r.content(IdeWorkspace::kExplorer), *row));
            REQUIRE(r.ws->project() != nullptr);
            CHECK(r.ws->project()->root() == fs::weakly_canonical(tp.root));
            // 파일 › 최근 프로젝트 (하위 메뉴)
            const gui::MenuItem& recent = r.ws->menus()[0].items[2];
            CHECK(recent.kind == gui::MenuItemKind::submenu);
            REQUIRE(recent.submenu.size() == 1);
            // Ctrl+O — 탐색기 칸에 경로 → 다른 폴더
            r.ctrl(Key::O);
            REQUIRE(r.ws->explorer().prompting());
            CHECK(r.ws->explorer().promptLabel().starts_with("열 폴더"));
            r.type(widen(pathText(other.root)));
            r.key(Key::Enter);
            REQUIRE(r.ws->project() != nullptr);
            CHECK(r.ws->project()->root() == fs::weakly_canonical(other.root));
            CHECK(r.ws->settings().recent().size() == 2);
            // 배치 · 테마 — 문제 탭을 앞으로, 밝게
            REQUIRE(r.ws->dock().layout().select(IdeWorkspace::kProblems));
            r.ws->setTheme(editor::services::StudioTheme::Light);
            r.frame();
            REQUIRE(r.ws->saveSettings());
        }
        {
            Rig r;
            r.ws->useSettings(file, true);
            r.frame();
            CHECK(r.ws->settings().theme() == "light");
            const auto shown = r.ws->dock().shownPanes();
            CHECK(std::ranges::find(shown, IdeWorkspace::kProblems) != shown.end()); // 저장한 배치
            CHECK(std::ranges::find(shown, IdeWorkspace::kOutput) == shown.end());
            REQUIRE(r.ws->startRows().size() == 5); // 최근 2
            CHECK(r.ws->explorer().rows()[3].text == pathText(other.root.filename())); // 마지막으로 연 것이 맨 위
            // 오른쪽 누르기 › 목록에서 빼기
            const auto row = r.ws->explorer().rowBounds(3);
            REQUIRE(row);
            r.rightClick(centerIn(r.content(IdeWorkspace::kExplorer), *row));
            REQUIRE(r.ws->dock().menuOpen());
            const gui::LayoutRect m = r.ws->dock().menuLayers()[0].bounds;
            CHECK(r.ws->dock().menuLayers()[0].item_count == 2);
            r.click({static_cast<f32>(m.x + 40), static_cast<f32>(m.y + 4 + 28 + 14)});
            CHECK(r.ws->settings().recent().size() == 1);
            CHECK(r.ws->startRows().size() == 4);
            // 다른 판의 배치는 쓰지 않는다
        }
        {
            ide::services::IdeSettings s(file);
            s.load();
            CHECK(s.recent().size() == 1);
            s.setLayout(s.layout(), IdeWorkspace::kLayoutVersion + 1);
            REQUIRE(s.save());
            Rig r;
            r.ws->useSettings(file, false);
            r.frame();
            const auto shown = r.ws->dock().shownPanes();
            CHECK(std::ranges::find(shown, IdeWorkspace::kOutput) != shown.end()); // 기본 배치
            CHECK(std::ranges::any_of(r.ws->output().rows(), [](const ide::gui::IdeRow& row) { return row.text.starts_with("저장한 배치는 다른 판"); }));
        }
        {
            // 새 프로젝트 — "새 프로젝트…" 줄 → 폴더 칸 → 게임 id 칸 → 만들고 연다 (sbx new 와 같은 빈 월드)
            Rig r;
            r.ws->useSettings(file, true);
            r.frame();
            const auto row = r.ws->explorer().rowBounds(1);
            REQUIRE(row);
            r.click(centerIn(r.content(IdeWorkspace::kExplorer), *row));
            REQUIRE(r.ws->explorer().prompting());
            CHECK(r.ws->explorer().promptLabel().starts_with("새 프로젝트 폴더"));
            const fs::path dir = cfg.root / "made";
            r.type(widen(pathText(dir)));
            r.key(Key::Enter);
            REQUIRE(r.ws->explorer().prompting());
            CHECK(r.ws->explorer().promptLabel().starts_with("게임 id"));
            CHECK(r.ws->explorer().promptText() == "me.made");
            r.key(Key::Enter);
            REQUIRE(r.ws->project() != nullptr);
            CHECK(r.ws->project()->sandboxProject());
            CHECK(fs::exists(dir / "sandbox.project.json"));
            CHECK(r.ws->settings().recent().front().name == r.ws->project()->name());
            // 이미 있는 (비지 않은) 폴더에는 만들지 않는다
            REQUIRE(r.ws->closeProject());
            CHECK_FALSE(r.ws->newProject(dir, "me.again"));
        }
    }

    TEST_CASE("ide run plan (ADR-0222): 게임 실행 = GenesyraClient --world, 테스트 세션 = 서버 + 클라이언트 2, 로그는 .sandbox/run") {
        using ide::services::IdeRunKind;
        const ide::services::IdeRunPaths paths{"C:/bin/GenesyraClient.exe", "C:/bin/GenesyraServer.exe"};
        const auto play = ide::services::planIdeRun(IdeRunKind::Play, "C:/proj", paths);
        REQUIRE(play);
        REQUIRE(play->size() == 1);
        CHECK((*play)[0].argv == std::vector<std::string>{"C:/bin/GenesyraClient.exe", "--world", "C:/proj"});
        CHECK((*play)[0].log == fs::path("C:/proj") / ".sandbox" / "run" / "play.log");
        const auto session = ide::services::planIdeRun(IdeRunKind::TestSession, "C:/proj", paths);
        REQUIRE(session);
        REQUIRE(session->size() == 3);
        CHECK((*session)[0].label == "서버");
        CHECK((*session)[0].argv[0] == "C:/bin/GenesyraServer.exe");
        CHECK((*session)[2].label == "player-2");
        CHECK_FALSE(ide::services::planIdeRun(IdeRunKind::Play, "C:/proj", {}));
        CHECK_FALSE(ide::services::planIdeRun(IdeRunKind::TestSession, "C:/proj", {"C:/bin/GenesyraClient.exe", {}}));
        CHECK_FALSE(ide::services::planIdeRun(IdeRunKind::Play, {}, paths));
    }

    TEST_CASE("ide build (ADR-0222): F7 검사 · 문제 패널 (스크립트 줄:칸 → 그 자리) · 빌드 (일꾼 스레드) · 실행 · 로그 꼬리 · 중지") {
        TempProject tmp(false);
        const fs::path proj = copySample(tmp.root / "mana", "mana_regen");
        Rig r;
        REQUIRE(r.ws->openProject(proj));
        r.frame();
        const auto menuItem = [&r](std::string_view label) -> const gui::MenuItem* {
            for (const gui::MenuItem& i : r.ws->menus()[4].items) {
                if (i.label.starts_with(label)) {
                    return &i;
                }
            }
            return nullptr;
        };
        REQUIRE(r.ws->menus()[4].label == "빌드");
        CHECK(menuItem("프로젝트 검사")->enabled);
        CHECK_FALSE(menuItem("게임 실행")->enabled); // 런처가 없다
        const auto logged = [&r](std::string_view part) {
            return std::ranges::any_of(r.ws->output().rows(), [part](const ide::gui::IdeRow& row) { return row.text.find(part) != std::string::npos; });
        };

        // F7 — 성한 샘플: 오류 0
        r.key(Key::F7);
        REQUIRE(r.ws->lastBuild());
        CHECK(r.ws->lastBuild()->checkOnly);
        CHECK(r.ws->lastBuild()->errors.empty());
        CHECK(logged("검사 통과: 오류 0"));

        // 스크립트에 모르는 이름 — 검사 실패, 문제 줄 (검사) 을 누르면 그 파일 · 줄로
        const std::string rel = "content/ecosystem/scripts/mana.ts";
        const std::string good = tmp.read("mana/" + rel);
        const std::string src = good + "\nexport function broken(): void {\n  nosuchname()\n}\n";
        tmp.write("mana/" + rel, src);
        const usize bad = src.find("nosuchname");
        const u32 badLine = static_cast<u32>(std::count(src.begin(), src.begin() + static_cast<std::ptrdiff_t>(bad), '\n')) + 1;
        r.key(Key::F7);
        REQUIRE(r.ws->lastBuild());
        CHECK_FALSE(r.ws->lastBuild()->ok);
        REQUIRE_FALSE(r.ws->lastBuild()->issues.empty());
        const auto& rows = r.ws->problems().rows();
        usize at = rows.size();
        for (usize i = 0; i < rows.size(); ++i) {
            if (rows[i].detail == "검사" && rows[i].text.starts_with(rel + ":" + std::to_string(badLine) + ":")) {
                at = i;
            }
        }
        REQUIRE_MESSAGE(at < rows.size(), "검사 문제 줄 (" << rel << ":" << badLine << ") — " << (rows.empty() ? std::string() : rows[0].text));
        CHECK(logged("검사 실패"));
        REQUIRE(r.ws->dock().focusPane(IdeWorkspace::kProblems));
        r.frame();
        const auto rb = r.ws->problems().rowBounds(at);
        REQUIRE(rb);
        r.click(centerIn(r.content(IdeWorkspace::kProblems), *rb));
        REQUIRE(r.ws->activeDocument());
        CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == rel);
        CHECK(r.ws->editor().editor().buffer().selection().caret.line == badLine - 1);

        // 고쳐서 빌드 — 일꾼 스레드, frame 이 보고를 받는다 (패키지는 프로젝트의 build/)
        tmp.write("mana/" + rel, good);
        REQUIRE(r.ws->buildProject());
        CHECK_FALSE(r.ws->buildProject()); // 한 번에 하나
        for (int i = 0; i < 600 && r.ws->building(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        r.frame();
        REQUIRE(r.ws->lastBuild());
        CHECK_FALSE(r.ws->lastBuild()->checkOnly);
        REQUIRE_MESSAGE(r.ws->lastBuild()->ok, (r.ws->lastBuild()->errors.empty() ? std::string() : r.ws->lastBuild()->errors[0]));
        CHECK(fs::exists(r.ws->lastBuild()->file));
        CHECK(logged("빌드 완료"));

        // 실행 — 가짜 런처: 띄운 인자, 로그 꼬리 (끝난 줄만), 끝, 중지
        FakeLauncher fake;
        r.ws->setRunner(&fake, {"C:/bin/GenesyraClient.exe", "C:/bin/GenesyraServer.exe"});
        r.frame();
        CHECK(menuItem("게임 실행")->enabled);
        r.key(Key::F5);
        REQUIRE(fake.launched.size() == 1);
        CHECK(fake.launched[0].argv == std::vector<std::string>{"C:/bin/GenesyraClient.exe", "--world", pathText(r.ws->project()->root())});
        CHECK(r.ws->statusBar().left().find("실행 중 1") != std::string::npos);
        CHECK_FALSE(menuItem("게임 실행")->enabled); // 돌고 있다
        fs::create_directories(fake.launched[0].log.parent_path());
        std::ofstream(fake.launched[0].log, std::ios::binary) << "첫 줄\r\n둘째 줄\n쓰는 중";
        r.frame();
        CHECK(logged("[게임] 첫 줄"));
        CHECK(logged("[게임] 둘째 줄"));
        CHECK_FALSE(logged("쓰는 중"));
        fake.exits[1] = 0;
        r.frame();
        CHECK(logged("게임 끝남 (종료 코드 0)"));
        CHECK(r.ws->statusBar().left().find("실행 중") == std::string::npos);
        // 테스트 세션 (Ctrl+F5) → Shift+F5 중지
        r.ctrl(Key::F5);
        REQUIRE(fake.launched.size() == 4);
        CHECK(fake.launched[1].label == "서버");
        r.key(Key::F5, Modifiers::kShift);
        CHECK(fake.stopped.size() == 3);
        CHECK(logged("실행 중지"));
        r.ws->setRunner(nullptr, {}); // 가짜 런처보다 먼저 뗀다
    }

    TEST_CASE("ide debugger (ADR-0223): F9 중단점 (편집기 줄 번호 칸) · 디버거 패널 기록 열기 · 시작 · 멈춘 줄 칠하기 · 편집기에서 보기 · 프로젝트 닫기") {
        using namespace std::chrono_literals;
        using editor::gui::DebuggerPanel;
        DebugProject dp;
        Rig r;
        REQUIRE(r.ws->openProject(dp.root));
        REQUIRE(r.ws->openFile("content/t/scripts/regen.ts"));
        r.frame();
        auto& ed = r.ws->editor().editor();
        auto& svc = r.ws->debugService();
        // F9 — 캐럿 줄 (gain 안 "return current + bonus" = 5 줄) 에 중단점: 서비스 (팩 t · scripts/regen.ts · 5) 와 줄 번호 칸 (4)
        ed.buffer().moveTo({4, 2}, false);
        r.key(Key::F9);
        REQUIRE(svc.breakpoints().size() == 1);
        CHECK(svc.breakpoints()[0].pack == "t");
        CHECK(svc.breakpoints()[0].file == "scripts/regen.ts");
        CHECK(svc.breakpoints()[0].line == 5);
        CHECK(ed.breakpoints() == std::vector<usize>{4});
        // 팩 스크립트가 아니면 중단점을 놓지 않는다
        REQUIRE(r.ws->openFile("sandbox.project.json"));
        CHECK_FALSE(r.ws->toggleBreakpoint(0));
        CHECK(ed.breakpoints().empty()); // json 문서 — 칠하지 않는다
        REQUIRE(r.ws->openFile("content/t/scripts/regen.ts"));
        r.frame();
        CHECK(ed.breakpoints() == std::vector<usize>{4});

        // 디버거 패널 — 프로젝트의 worlds/ 기록
        REQUIRE(r.ws->dock().focusPane(IdeWorkspace::kDebugger));
        r.frame();
        DebuggerPanel& panel = r.ws->debugger();
        REQUIRE(panel.recordings().size() == 1);
        CHECK(panel.recordings()[0].name == "rec1");
        const auto press = [&](DebuggerPanel::Part part) {
            const gui::LayoutRect pane = r.content(IdeWorkspace::kDebugger);
            for (const gui::LayoutBox& b : r.ws->dock().paneHost(IdeWorkspace::kDebugger)->lastLayout()->boxes()) {
                if (b.component == panel.handle(part)) {
                    r.click({static_cast<f32>(pane.x + b.bounds.x + b.bounds.width / 2), static_cast<f32>(pane.y + b.bounds.y + b.bounds.height / 2)});
                    return;
                }
            }
            FAIL("단추가 보이지 않는다");
        };
        press(DebuggerPanel::Part::Open);
        REQUIRE(svc.isOpen());
        CHECK(svc.breakpoints()[0].sites == 1); // 그 줄에 코드가 있다
        press(DebuggerPanel::Part::Start);
        REQUIRE(svc.session()->wait(10s) == script::DebugSessionState::Paused);
        r.frame();
        // 멈춘 줄 — 편집기가 칠한다 (지금 문서가 그 스크립트)
        REQUIRE(svc.pausedAt());
        CHECK(svc.pausedAt()->line == 5);
        CHECK(ed.currentLine() == std::optional<usize>{4});
        // 다른 문서로 갔다가 [편집기에서 보기] — 그 스크립트 · 줄로
        REQUIRE(r.ws->openFile("content/t/scripts/mana.ts"));
        r.frame();
        CHECK_FALSE(ed.currentLine()); // 그 스크립트가 아니다
        REQUIRE(r.ws->dock().focusPane(IdeWorkspace::kDebugger));
        r.frame();
        press(DebuggerPanel::Part::Show);
        REQUIRE(r.ws->activeDocument());
        CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == "content/t/scripts/regen.ts");
        CHECK(ed.buffer().selection().caret.line == 4);
        CHECK(ed.currentLine() == std::optional<usize>{4});
        // 프로젝트를 닫으면 세션을 닫고 패널은 "디버거 없음"
        REQUIRE(r.ws->closeProject());
        CHECK_FALSE(svc.isOpen());
        r.frame();
        CHECK(panel.status().starts_with("디버거 없음"));
    }

    TEST_CASE("ide explorer drag (ADR-0224): 파일을 폴더로 끌어다 놓기 · 같은 폴더 · 자기 안 · 지킴은 끌 수 없음 · Esc 그만 · 끌지 않고 떼면 열기") {
        TempProject tp;
        Rig r;
        REQUIRE(r.ws->openProject(tp.root));
        REQUIRE(r.ws->createFolder("", "docs"));
        r.frame();
        const gui::LayoutRect pane = r.content(IdeWorkspace::kExplorer);
        const auto center = [&](std::string_view rel) {
            const auto row = r.ws->explorerRowOf(rel);
            REQUIRE(row);
            r.ws->explorer().reveal(*row);
            r.frame();
            const auto rb = r.ws->explorer().rowBounds(*row);
            REQUIRE(rb);
            return centerIn(pane, *rb);
        };
        const auto drag = [&](Vec2 from, Vec2 to, bool release = true) {
            const Vec2 mid{(from.x + to.x) / 2, (from.y + to.y) / 2};
            std::vector<PlatformEvent> ev{MouseMove{from, {}}, MouseButtonDown{MouseButton::Left, from, 1}, MouseMove{mid, {}}, MouseMove{to, {}}};
            r.feed(std::move(ev));
            if (release) {
                r.feed({MouseButtonUp{MouseButton::Left, to}});
            }
        };
        // notes.md → docs (폴더 줄)
        drag(center("notes.md"), center("docs"));
        CHECK(fs::exists(tp.root / "docs" / "notes.md"));
        CHECK_FALSE(fs::exists(tp.root / "notes.md"));
        CHECK_FALSE(r.ws->activeDocument()); // 끌었다 — 열지 않는다
        CHECK(r.ws->explorerRowOf("docs/notes.md") == r.ws->explorer().selected());
        // docs/notes.md → 빈 곳 (맨 위)
        drag(center("docs/notes.md"), {static_cast<f32>(pane.x + 40), static_cast<f32>(pane.y + pane.height - 8)});
        CHECK(fs::exists(tp.root / "notes.md"));
        // 끄는 동안 — 미리 보기 · 놓을 줄, 같은 폴더 (맨 위 파일 줄 위) 는 놓지 않는다
        drag(center("notes.md"), center("icon.png"), false);
        REQUIRE(r.ws->explorer().dragging());
        CHECK(r.ws->explorer().dropRow() == r.ws->explorerRowOf("icon.png"));
        r.feed({MouseButtonUp{MouseButton::Left, center("icon.png")}});
        CHECK_FALSE(r.ws->explorer().dragging());
        CHECK(fs::exists(tp.root / "notes.md"));
        // Esc = 그만
        drag(center("notes.md"), center("docs"), false);
        REQUIRE(r.ws->explorer().dragging());
        r.key(Key::Escape);
        CHECK_FALSE(r.ws->explorer().dragging());
        r.feed({MouseButtonUp{MouseButton::Left, center("docs")}});
        CHECK(fs::exists(tp.root / "notes.md"));
        // 폴더를 자기 안으로는 놓지 않는다 · 지킴 (content) 은 끌 수 없다
        REQUIRE(r.ws->createFolder("docs", "inner"));
        r.frame();
        drag(center("docs"), center("docs/inner"));
        CHECK(fs::is_directory(tp.root / "docs" / "inner"));
        drag(center("content"), center("docs"));
        CHECK(fs::is_directory(tp.root / "content"));
        CHECK_FALSE(fs::exists(tp.root / "docs" / "content"));
        // 끌지 않고 떼면 열기 (누르기)
        r.click(center("notes.md"));
        REQUIRE(r.ws->activeDocument());
        CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == "notes.md");
    }

    TEST_CASE("ide run config (ADR-0224): 글 읽기 · 범위 · 테스트 세션 계획 · 설정에 저장 · 메뉴 이름") {
        using ide::services::parseIdeRunConfig;
        const auto c1 = parseIdeRunConfig("3 latency=80,jitter=10,loss=0.05");
        REQUIRE(c1);
        CHECK(c1->clients == 3);
        CHECK(c1->netSim.latencyMs == 80);
        CHECK(c1->netSim.jitterMs == 10);
        CHECK(c1->netSim.lossRate == doctest::Approx(0.05));
        CHECK(ide::services::formatIdeRunConfig(*c1) == "3 latency=80,jitter=10,loss=0.05");
        CHECK(parseIdeRunConfig(" 1 ")->clients == 1);
        CHECK(ide::services::formatIdeRunConfig(*parseIdeRunConfig("2")) == "2");
        CHECK_FALSE(parseIdeRunConfig(""));
        CHECK_FALSE(parseIdeRunConfig("0"));
        CHECK_FALSE(parseIdeRunConfig("5"));
        CHECK_FALSE(parseIdeRunConfig("two"));
        CHECK_FALSE(parseIdeRunConfig("2 loss=0.9"));
        CHECK_FALSE(parseIdeRunConfig("2 latency=abc"));
        CHECK_FALSE(parseIdeRunConfig("2 speed=3"));
        // 계획 — 클라이언트 수 · 흉내가 서버 · 클라이언트 인자로
        const auto plan = ide::services::planIdeRun(ide::services::IdeRunKind::TestSession, "C:/proj",
                                                    {"C:/bin/GenesyraClient.exe", "C:/bin/GenesyraServer.exe"}, *c1);
        REQUIRE(plan);
        CHECK(plan->size() == 4);
        CHECK(std::ranges::find((*plan)[0].argv, std::string("latency=80,jitter=10,loss=0.05")) != (*plan)[0].argv.end());
        // 작업 공간 — 실행 구성… (탐색기 칸) → 설정에 저장 → 다음 실행이 읽는다
        TempProject cfg(false);
        const fs::path file = cfg.root / "ide.json";
        {
            Rig r;
            r.ws->useSettings(file, true);
            r.frame();
            CHECK(r.ws->runConfig().clients == 2);
            const auto menuLabel = [&r](std::string_view prefix) {
                for (const gui::MenuItem& i : r.ws->menus()[4].items) {
                    if (i.label.starts_with(prefix)) {
                        return i.label;
                    }
                }
                return std::string();
            };
            CHECK(menuLabel("테스트 세션").starts_with("테스트 세션 (서버 + 클라이언트 2)"));
            const auto& items = r.ws->menus()[4].items;
            const auto it = std::ranges::find_if(items, [](const gui::MenuItem& i) { return i.label.starts_with("실행 구성"); });
            REQUIRE(it != items.end());
            CHECK(it->enabled);
            CHECK_FALSE(r.ws->setRunConfig("9"));
            CHECK(r.ws->runConfig().clients == 2);
            REQUIRE(r.ws->setRunConfig("4 latency=120"));
            r.frame();
            CHECK(menuLabel("테스트 세션").starts_with("테스트 세션 (서버 + 클라이언트 4 latency=120,jitter=0,loss=0)"));
        }
        {
            Rig r;
            r.ws->useSettings(file, true);
            CHECK(r.ws->runConfig().clients == 4);
            CHECK(r.ws->runConfig().netSim.latencyMs == 120);
        }
    }

    TEST_CASE("ide quit (ADR-0225): 고친 문서가 있으면 고르기 — 취소 · 모두 저장하고 끝내기 · 저장하지 않고 끝내기, 없으면 곧 끝") {
        const auto pick = [](Rig& r, std::string_view label) {
            REQUIRE(r.ws->dock().menuOpen());
            const auto layers = r.ws->dock().menuLayers();
            REQUIRE(layers.size() == 1);
            CHECK(layers[0].item_count == 5); // 제목 · ─ · 모두 저장 · 버리기 · 취소
            const gui::LayoutRect m = layers[0].bounds;
            const double y = label == "save" ? 4 + 28 + 9 + 14 : label == "discard" ? 4 + 28 + 9 + 28 + 14 : 4 + 28 + 9 + 56 + 14;
            r.click({static_cast<f32>(m.x + 40), static_cast<f32>(m.y + y)});
        };
        {
            TempProject tp;
            Rig r;
            REQUIRE(r.ws->openProject(tp.root));
            r.ctrl(Key::Q); // 고친 것 없음 — 곧
            CHECK(r.ws->quitRequested());
        }
        {
            TempProject tp;
            Rig r;
            REQUIRE(r.ws->openProject(tp.root));
            REQUIRE(r.ws->openFile("notes.md"));
            r.type(U"가");
            r.ctrl(Key::Q);
            CHECK_FALSE(r.ws->quitRequested());
            CHECK(r.ws->quitConfirmOpen());
            pick(r, "cancel");
            CHECK_FALSE(r.ws->quitRequested());
            CHECK_FALSE(r.ws->quitConfirmOpen());
            // 창 닫기와 같은 길 (앱이 CloseRequested 에 부른다) → 모두 저장하고 끝내기
            r.ws->requestQuit();
            r.frame();
            pick(r, "save");
            CHECK(r.ws->quitRequested());
            CHECK(tp.read("notes.md").starts_with("가"));
            CHECK_FALSE(r.ws->anyDirty());
        }
        {
            TempProject tp;
            Rig r;
            REQUIRE(r.ws->openProject(tp.root));
            REQUIRE(r.ws->openFile("notes.md"));
            r.type(U"x");
            r.ctrl(Key::Q);
            pick(r, "discard");
            CHECK(r.ws->quitRequested());
            CHECK(r.ws->quitDiscarded());
            CHECK(tp.read("notes.md") == "# 메모\n"); // 디스크는 그대로
        }
    }

    TEST_CASE("ide recovery (ADR-0225): 저장 안 한 글을 복구본에 (바뀌었을 때만) · 비정상 종료 뒤 제안 · 복구 = 고친 채 · 버리기 · 깨끗이 끝나면 제안 없음") {
        TempProject tp;
        TempProject cfg(false);
        const fs::path root = cfg.root / "ide-recovery";
        {
            // 첫 실행 — 고치고 3 초 뒤 복구본, 그리고 "충돌" (finish 없이 없어진다)
            Rig r;
            r.ws->useRecovery(root);
            REQUIRE(r.ws->openProject(tp.root));
            CHECK_FALSE(r.ws->recoveryPending());
            REQUIRE(r.ws->openFile("notes.md"));
            r.ws->setTime(1.0);
            r.type(U"고친 글 ");
            r.ws->setTime(1.0 + IdeWorkspace::kRecoveryInterval + 0.1);
            r.frame();
            const fs::path folder = editor::services::AutosaveService::folderFor(root, fs::weakly_canonical(tp.root));
            REQUIRE(fs::exists(folder / "recovery.json"));
            REQUIRE(fs::exists(folder / "documents" / "0.txt"));
            CHECK(tp.read("notes.md") == "# 메모\n"); // 디스크는 그대로
        }
        {
            // 다시 시작 — 열면 제안 (맥락 메뉴 · 파일 메뉴), 복구 = 그 글로 고친 채 열림
            Rig r;
            r.ws->useRecovery(root);
            REQUIRE(r.ws->openProject(tp.root));
            REQUIRE(r.ws->recoveryPending());
            CHECK(r.ws->dock().menuOpen());
            r.frame();
            const auto& file = r.ws->menus()[0].items;
            const auto it = std::ranges::find_if(file, [](const gui::MenuItem& i) { return i.label.starts_with("복구 — 저장하지 않은 문서 1 개"); });
            REQUIRE(it != file.end());
            CHECK(it->enabled);
            const auto n = r.ws->restoreRecovery();
            REQUIRE(n);
            CHECK(*n == 1);
            CHECK_FALSE(r.ws->recoveryPending());
            REQUIRE(r.ws->activeDocument());
            CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == "notes.md");
            CHECK(r.ws->editor().editor().text().starts_with("고친 글 "));
            CHECK(r.ws->dirty(*r.ws->activeDocument()));
            CHECK(tp.read("notes.md") == "# 메모\n");
            // 저장하고 깨끗이 끝낸다
            REQUIRE(r.ws->saveActive());
            r.ws->finish();
        }
        {
            Rig r;
            r.ws->useRecovery(root);
            REQUIRE(r.ws->openProject(tp.root));
            CHECK_FALSE(r.ws->recoveryPending()); // 깨끗이 끝났다
            // 고치고 버리기 (끝내기) 를 고르면 복구본도 지운다
            REQUIRE(r.ws->openFile("notes.md"));
            r.type(U"z");
            r.ws->setTime(10.0);
            r.frame();
            r.ws->setTime(10.0 + IdeWorkspace::kRecoveryInterval + 0.1);
            r.frame();
            r.ctrl(Key::Q);
            REQUIRE(r.ws->quitConfirmOpen());
            const gui::LayoutRect m = r.ws->dock().menuLayers()[0].bounds;
            r.click({static_cast<f32>(m.x + 40), static_cast<f32>(m.y + 4 + 28 + 9 + 28 + 14)});
            REQUIRE(r.ws->quitDiscarded());
            r.ws->finish();
        }
        {
            Rig r;
            r.ws->useRecovery(root);
            REQUIRE(r.ws->openProject(tp.root));
            CHECK_FALSE(r.ws->recoveryPending());
        }
        {
            // 남긴 채 끝 (헤드리스 frame 끝처럼 — finish 가 남긴다) → 다음에 제안 → 버리기
            Rig r;
            r.ws->useRecovery(root);
            REQUIRE(r.ws->openProject(tp.root));
            REQUIRE(r.ws->openFile("notes.md"));
            r.type(U"w");
            r.ws->finish();
        }
        {
            Rig r;
            r.ws->useRecovery(root);
            REQUIRE(r.ws->openProject(tp.root));
            REQUIRE(r.ws->recoveryPending());
            r.ws->discardRecovery();
            CHECK_FALSE(r.ws->recoveryPending());
        }
        {
            Rig r;
            r.ws->useRecovery(root);
            REQUIRE(r.ws->openProject(tp.root));
            CHECK_FALSE(r.ws->recoveryPending());
        }
    }

    TEST_CASE("ide search service (ADR-0226): 대소문자 · 낱말 · 저장 안 한 글 먼저 · 이진 빼기 · 상한 · 바꾸기 계획") {
        using namespace ide::services;
        IdeSearchOptions o;
        o.query = "tick";
        CHECK(findMatches("onTick tick ticks TICK", o) == std::vector<usize>{2, 7, 12, 18});
        o.caseSensitive = true;
        CHECK(findMatches("onTick tick ticks TICK", o) == std::vector<usize>{7, 12});
        o.wholeWord = true;
        CHECK(findMatches("onTick tick ticks TICK", o) == std::vector<usize>{7});
        o.query = "a\nb";
        CHECK(findMatches("a\nb", o).empty()); // 줄을 넘는 말은 찾지 않는다
        TempProject tp;
        tp.write("a.md", "tick tick\n");
        tp.write("icon.png", "tick"); // 이진 — 보지 않는다
        auto proj = IdeProject::open(tp.root);
        REQUIRE(proj);
        IdeSearchOptions q;
        q.query = "Tick";
        IdeUnsaved unsaved{{"notes.md", "  no tick here\nTICK\n"}};
        const IdeSearchResult r = searchProject(*proj, q, unsaved);
        CHECK(r.files == 3); // a.md · notes.md (저장 안 한 글) · regen.ts (onTick)
        CHECK(std::ranges::none_of(r.hits, [](const IdeSearchHit& h) { return h.rel == "icon.png"; }));
        const auto notes = std::ranges::find_if(r.hits, [](const IdeSearchHit& h) { return h.rel == "notes.md"; });
        REQUIRE(notes != r.hits.end());
        CHECK(notes->line == 1);
        CHECK(notes->preview == "no tick here");
        q.limit = 2;
        CHECK(searchProject(*proj, q, unsaved).capped);
        q.limit = 2000;
        q.caseSensitive = true;
        q.query = "tick";
        const IdeReplacePlan plan = planReplace(*proj, q, "beat", unsaved);
        CHECK(plan.count == 3); // a.md 둘 · notes.md 하나 (TICK 은 아니다 · onTick 의 T 대문자)
        CHECK(plan.texts.at("a.md") == "beat beat\n");
        CHECK(plan.texts.at("notes.md") == "  no beat here\nTICK\n");
        CHECK(tp.read("a.md") == "tick tick\n"); // 쓰지 않는다
    }

    TEST_CASE("ide search (ADR-0226): Ctrl+Shift+F (캐럿 이름) → 찾기 결과 · 누르기 · Ctrl+Shift+H 바꾸기 확인 → 고친 채 · 디스크 그대로") {
        TempProject tp;
        tp.write("docs.md", "regen 은 onTick 에서 돈다\n");
        Rig r;
        REQUIRE(r.ws->openProject(tp.root));
        REQUIRE(r.ws->openFile("content/regen/scripts/regen.ts"));
        auto& ed = r.ws->editor().editor();
        ed.buffer().moveTo({0, 18}, false); // "export function onT|ick"
        r.ctrl(Key::F, true);
        REQUIRE(r.ws->references().prompting());
        CHECK(r.ws->references().promptText() == "onTick");
        r.key(Key::Enter);
        CHECK(r.ws->references().header().starts_with("찾기 'onTick' — 2 곳 · 파일 2 개"));
        REQUIRE(r.ws->references().rows().size() == 2);
        REQUIRE(r.ws->locations().size() == 2);
        usize docsRow = 0;
        for (usize i = 0; i < r.ws->locations().size(); ++i) {
            if (r.ws->locations()[i].rel == "docs.md") {
                docsRow = i;
            }
        }
        REQUIRE(r.ws->dock().focusPane(IdeWorkspace::kReferences));
        r.frame();
        const auto rb = r.ws->references().rowBounds(docsRow);
        REQUIRE(rb);
        r.click(centerIn(r.content(IdeWorkspace::kReferences), *rb));
        CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == "docs.md");
        CHECK(ed.buffer().selection().caret == editor::gui::CodePos{0, std::string("regen 은 ").size()});
        // 낱말 단위 — "Tick" 은 onTick 안에서는 아니다
        r.ws->searchOptions().wholeWord = true;
        CHECK(r.ws->findInProject("Tick").hits.empty());
        r.ws->searchOptions().wholeWord = false;

        // 바꾸기 — onTick → onUpdate: 찾을 말 → 바꿀 말 → 확인 메뉴 → 고친 채
        REQUIRE(r.ws->openFile("content/regen/scripts/regen.ts"));
        r.ctrl(Key::H, true);
        REQUIRE(r.ws->references().prompting());
        r.type(U"onTick");
        r.key(Key::Enter);
        REQUIRE(r.ws->references().prompting());
        CHECK(r.ws->references().promptLabel().starts_with("'onTick' 을 바꿀 말"));
        r.type(U"onUpdate");
        r.key(Key::Enter);
        REQUIRE(r.ws->dock().menuOpen());
        const auto layers = r.ws->dock().menuLayers();
        CHECK(layers[0].item_count == 4);
        const gui::LayoutRect m = layers[0].bounds;
        r.click({static_cast<f32>(m.x + 40), static_cast<f32>(m.y + 4 + 28 + 9 + 14)});
        CHECK(ed.text().find("onUpdate") != std::string::npos); // 지금 문서 — 편집기에 다시 실었다
        CHECK(r.ws->dirty(*r.ws->activeDocument()));
        CHECK(tp.read("content/regen/scripts/regen.ts").find("onTick") != std::string::npos); // 디스크 그대로
        CHECK(tp.read("docs.md").find("onTick") != std::string::npos);
        CHECK(std::ranges::any_of(r.ws->editor().tabs(), [](const ide::gui::IdeEditorPanel::Tab& t) { return t.title == "docs.md" && t.dirty; }));
        CHECK(std::ranges::any_of(r.ws->output().rows(), [](const ide::gui::IdeRow& row) { return row.text.starts_with("바꾸기 'onTick' → 'onUpdate': 2 곳 · 파일 2 개"); }));
        // 다시 찾으면 저장 안 한 글로 — 없다
        CHECK(r.ws->findInProject("onTick").hits.empty());
        CHECK(r.ws->findInProject("onUpdate").hits.size() == 2);
    }

    TEST_CASE("ide palette (ADR-0227): Ctrl+Shift+P · 메뉴를 펼친 명령 · 거르기 · ↑↓ Enter 실행 · 꺼진 명령 · Esc · 밖 누르기 · 줄 누르기 · 글자는 팔레트로") {
        TempProject tp;
        Rig r;
        REQUIRE(r.ws->openProject(tp.root));
        REQUIRE(r.ws->openFile("notes.md"));
        const std::string notes = r.ws->editor().editor().text();
        r.ctrl(Key::P, true);
        REQUIRE(r.ws->palette() != nullptr);
        REQUIRE(r.ws->dock().modalOpen());
        const gui::LayoutRect mb = r.ws->dock().modalBounds();
        CHECK(mb.width == doctest::Approx(editor::gui::CommandPalette::kSize.width));
        // 메뉴를 펼친 것 — 이름 · 단축키 (보이기만) · 하위 메뉴 경로
        const auto& cmds = r.ws->paletteCommands().commands();
        const auto save = std::ranges::find_if(cmds, [](const editor::services::CommandSpec& c) { return c.title == "파일 › 저장"; });
        REQUIRE(save != cmds.end());
        CHECK(save->keyHint == "Ctrl+S");
        CHECK(std::ranges::any_of(cmds, [](const editor::services::CommandSpec& c) { return c.title.starts_with("파일 › 최근 프로젝트 › "); }));
        // 글자는 팔레트로 (편집기는 그대로) — "밝게" → 테마 하나
        r.type(U"밝게");
        CHECK(r.ws->editor().editor().text() == notes);
        editor::gui::CommandPalette& pal = *r.ws->palette();
        CHECK(pal.query() == "밝게");
        REQUIRE(pal.results().size() == 1);
        CHECK(pal.results()[0]->title == "보기 › 테마: 밝게");
        r.key(Key::Enter);
        CHECK_FALSE(r.ws->dock().modalOpen());
        r.frame();
        CHECK(r.ws->settings().theme() == "light");

        // 꺼진 명령은 실행하지 않고 그대로 (프로젝트 닫기 전 — 고친 것 없음이라 켜짐, 대신 "실행 중지" 는 꺼짐)
        r.ctrl(Key::P, true);
        r.type(U"실행 중지");
        REQUIRE(r.ws->palette() != nullptr);
        REQUIRE_FALSE(r.ws->palette()->results().empty());
        CHECK_FALSE(r.ws->paletteCommands().enabled(r.ws->palette()->results()[0]->id));
        r.key(Key::Enter);
        CHECK(r.ws->dock().modalOpen());
        // Esc = 닫기
        r.key(Key::Escape);
        CHECK_FALSE(r.ws->dock().modalOpen());
        r.frame();
        // F1 · ↓ 로 고르기 · 밖 누르기 = 닫기 (아래 패널은 누르지 않는다)
        r.key(Key::F1);
        REQUIRE(r.ws->palette() != nullptr);
        r.key(Key::Down);
        CHECK(r.ws->palette()->selected() == 1);
        r.key(Key::Up);
        r.key(Key::Up);
        CHECK(r.ws->palette()->selected() == r.ws->palette()->results().size() - 1); // 끝에서 돌아간다
        const gui::LayoutRect ex = r.content(IdeWorkspace::kExplorer);
        r.click({static_cast<f32>(ex.x + 10), static_cast<f32>(ex.y + ex.height - 10)});
        CHECK_FALSE(r.ws->dock().modalOpen());
        r.frame();
        CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == "notes.md");
        // 줄 누르기 = 그 명령 — "찾기 결과" 패널 보기
        r.ctrl(Key::P, true);
        r.type(U"보기 › 찾기 결과");
        REQUIRE(r.ws->palette() != nullptr);
        REQUIRE(r.ws->palette()->results().size() == 1);
        r.frame();
        const auto row = r.ws->palette()->rowBounds(0);
        REQUIRE(row);
        const gui::LayoutRect m = r.ws->dock().modalBounds();
        r.click({static_cast<f32>(m.x + row->x + row->width / 2), static_cast<f32>(m.y + row->y + row->height / 2)});
        CHECK_FALSE(r.ws->dock().modalOpen());
        r.frame();
        CHECK(r.ws->dock().focusedPane() == IdeWorkspace::kReferences);
    }

    TEST_CASE("ide settings screen (ADR-0228): Ctrl+, · 거르기 · 고르기 띠 · 켜짐 · 글 칸 검사 · 확인만 적용 · 저장 · 취소 · 실행 구성… · 최근 비우기 · 마지막 프로젝트 · 복구 끄기") {
        using editor::gui::SettingsForm;
        TempProject tp;
        TempProject cfg(false);
        const fs::path file = cfg.root / "ide.json";
        const auto center = [](const gui::LayoutRect& m, const gui::LayoutRect& b, double fx = 0.5) {
            return Vec2{static_cast<f32>(m.x + b.x + b.width * fx), static_cast<f32>(m.y + b.y + b.height / 2)};
        };
        {
            Rig r;
            r.ws->useSettings(file, true);
            REQUIRE(r.ws->openProject(tp.root)); // 최근 = tp
            r.ctrl(Key::Comma);
            SettingsForm* form = r.ws->settingsForm();
            REQUIRE(form != nullptr);
            CHECK(r.ws->dock().modalBounds().width == doctest::Approx(SettingsForm::kSize.width));
            CHECK(form->visibleFields() ==
                  std::vector<std::string>{"theme", "toolbar", "autoClose", "reopenLast", "reopenFiles", "autoReload", "recovery", "clients", "latency",
                                           "jitter", "loss"});
            // 찾기 칸 (열면 포커스) — 이름 · 묶음으로 거른다
            r.type(U"손실");
            CHECK(form->visibleFields() == std::vector<std::string>{"loss"});
            CHECK_FALSE(form->controlBounds("theme"));
            form->setQuery({});
            r.frame();
            // 테마 — 고르기 띠의 가운데 (밝게) 를 누른다. 확인 전에는 적용하지 않는다
            const gui::LayoutRect m = r.ws->dock().modalBounds();
            const auto themeBox = form->controlBounds("theme");
            REQUIRE(themeBox);
            r.click(center(m, *themeBox));
            CHECK(form->value("theme") == gui::PropertyValue{std::string("light")});
            CHECK(r.ws->settings().theme() != "light");
            CHECK(form->focusedField() == std::optional<std::string>("theme"));
            // 키: ↓↓↓ 켜짐 칸 · Space · ↓↓↓↓ 클라이언트 · → · End
            r.key(Key::Down);
            CHECK(form->focusedField() == std::optional<std::string>("toolbar"));
            r.key(Key::Down);
            CHECK(form->focusedField() == std::optional<std::string>("autoClose"));
            r.key(Key::Down);
            CHECK(form->focusedField() == std::optional<std::string>("reopenLast"));
            r.key(Key::Space);
            CHECK(form->value("reopenLast") == gui::PropertyValue{true});
            r.key(Key::Down);
            r.key(Key::Down);
            r.key(Key::Down);
            r.key(Key::Down);
            CHECK(form->focusedField() == std::optional<std::string>("clients"));
            r.key(Key::Right);
            CHECK(form->value("clients") == gui::PropertyValue{std::int64_t{3}});
            r.key(Key::End);
            CHECK(form->value("clients") == gui::PropertyValue{std::int64_t{4}});
            // 글 칸 — 칸에 들어오면 글 전부 고름 → 덮어 쓰기. 수가 아니면 그 줄의 이유, 확인 거절
            r.key(Key::Down);
            CHECK(form->focusedField() == std::optional<std::string>("latency"));
            r.type(U"8o");
            CHECK(form->fieldText("latency") == "8o");
            CHECK(form->fieldError("latency") == "수가 아니다");
            r.key(Key::Enter);
            REQUIRE(r.ws->settingsForm() != nullptr); // 열린 채
            CHECK(form->error().starts_with("지연 (ms): 수가 아니다"));
            CHECK(form->focusedField() == std::optional<std::string>("latency")); // 틀린 칸으로 (글 전부 고름)
            r.type(U"80");
            CHECK(form->fieldError("latency").empty());
            CHECK(form->value("latency") == gui::PropertyValue{80.0});
            // 범위 밖 — 모델은 마지막 옳은 값
            r.key(Key::Down);
            r.type(U"2500");
            CHECK(form->fieldError("jitter") == "범위 밖 — 0 ~ 2000");
            CHECK(form->value("jitter") == gui::PropertyValue{250.0}); // 마지막 옳은 값 ("250")
            r.key(Key::Up);
            r.key(Key::Down);
            r.type(U"10");
            CHECK(form->fieldError("jitter").empty());
            CHECK(form->changed());
            // 확인 단추 — 적용 · 저장 · 닫기
            r.frame();
            const auto ok = form->buttonBounds("apply");
            REQUIRE(ok);
            r.click(center(r.ws->dock().modalBounds(), *ok));
            CHECK_FALSE(r.ws->dock().modalOpen());
            r.frame();
            CHECK(r.ws->settingsForm() == nullptr);
            CHECK(r.ws->settings().theme() == "light");
            CHECK(r.ws->settings().reopenLast());
            CHECK(r.ws->settings().recovery());
            CHECK(r.ws->runConfig().clients == 4);
            CHECK(r.ws->runConfig().netSim.latencyMs == 80);
            CHECK(r.ws->runConfig().netSim.jitterMs == 10);
            // 취소 — Esc 는 버린다 (테마 Home = 어둡게)
            r.ctrl(Key::Comma);
            form = r.ws->settingsForm();
            REQUIRE(form != nullptr);
            CHECK(form->value("theme") == gui::PropertyValue{std::string("light")});
            r.key(Key::Down);
            r.key(Key::Home);
            CHECK(form->value("theme") == gui::PropertyValue{std::string("dark")});
            r.key(Key::Escape);
            CHECK_FALSE(r.ws->dock().modalOpen());
            r.frame();
            CHECK(r.ws->settings().theme() == "light");
            // 빌드 › 실행 구성… (팔레트로) = 설정 화면의 테스트 세션 묶음
            r.ctrl(Key::P, true);
            r.type(U"실행 구성");
            REQUIRE(r.ws->palette() != nullptr);
            REQUIRE(r.ws->palette()->results().size() == 1);
            r.key(Key::Enter);
            r.frame();
            form = r.ws->settingsForm();
            REQUIRE(form != nullptr);
            CHECK(form->query() == "테스트 세션");
            CHECK(form->visibleFields() == std::vector<std::string>{"clients", "latency", "jitter", "loss"});
            r.key(Key::Escape);
            r.frame();
            REQUIRE(r.ws->closeProject());
        }
        {
            // 다음 실행 — 저장한 값, 시작할 때 마지막 프로젝트 · 최근 목록 비우기 (곧 — 취소해도 그대로)
            Rig r;
            r.ws->useSettings(file, true);
            CHECK(r.ws->settings().theme() == "light");
            CHECK(r.ws->runConfig().clients == 4);
            CHECK(r.ws->runConfig().netSim.latencyMs == 80);
            REQUIRE(r.ws->reopenLastProject());
            REQUIRE(r.ws->project() != nullptr);
            CHECK(fs::equivalent(r.ws->project()->root(), tp.root));
            CHECK_FALSE(r.ws->reopenLastProject()); // 이미 열렸다
            r.ws->openSettings();
            r.frame();
            SettingsForm* form = r.ws->settingsForm();
            REQUIRE(form != nullptr);
            const auto clear = form->buttonBounds("clearRecent");
            REQUIRE(clear);
            r.click(center(r.ws->dock().modalBounds(), *clear));
            CHECK(r.ws->settings().recent().empty());
            CHECK(form->message().starts_with("최근 프로젝트 목록을 비웠다"));
            REQUIRE(r.ws->settingsForm() != nullptr);
            // 작업 복구 끄기 (코드 길 — 화면 입력과 같은 검사)
            CHECK(form->setValue("recovery", gui::PropertyValue{false}));
            CHECK_FALSE(form->setValue("clients", gui::PropertyValue{std::int64_t{9}}));
            CHECK(form->fieldError("clients").starts_with("범위 밖"));
            CHECK(form->setValue("clients", gui::PropertyValue{std::int64_t{1}}));
            CHECK(form->apply());
            r.frame();
            CHECK_FALSE(r.ws->settings().recovery());
            CHECK(r.ws->runConfig().clients == 1);
        }
        {
            Rig r;
            r.ws->useSettings(file, true);
            CHECK(r.ws->settings().recent().empty());
            CHECK_FALSE(r.ws->settings().recovery());
            CHECK_FALSE(r.ws->reopenLastProject()); // 최근이 없다 — 시작 화면
            // 작업 복구를 껐다 — 고쳐도 복구본을 쓰지 않고, 끝낼 때 남기지 않는다
            const fs::path root = cfg.root / "ide-recovery";
            r.ws->useRecovery(root);
            REQUIRE(r.ws->openProject(tp.root));
            REQUIRE(r.ws->openFile("notes.md"));
            r.ws->setTime(1.0);
            r.type(U"고친 글 ");
            r.ws->setTime(1.0 + IdeWorkspace::kRecoveryInterval + 0.1);
            r.frame();
            const fs::path folder = editor::services::AutosaveService::folderFor(root, fs::weakly_canonical(tp.root));
            CHECK_FALSE(fs::exists(folder / "documents" / "0.txt")); // 글은 남기지 않는다 (begin 의 "열림" 표시만)
            r.ws->finish();
            CHECK_FALSE(fs::exists(folder)); // 이 실행의 복구본 폴더도 지운다
        }
    }

    TEST_CASE("ide toolbar (ADR-0229): 메뉴 바 아래 · 메뉴와 같은 켜짐 · hover 안내 · 누르면 그 명령 (저장 · 설정 · 팔레트) · 보기 › 툴바 끄기 · 설정에 저장") {
        TempProject tp;
        TempProject cfg(false);
        const fs::path file = cfg.root / "ide.json";
        Rig r;
        r.ws->useSettings(file, true);
        r.frame();
        const editor::gui::Toolbar* tb = r.ws->dock().toolbar();
        REQUIRE(tb != nullptr);
        std::vector<std::string> labels;
        for (const editor::gui::ToolbarItem& i : tb->items()) {
            labels.push_back(i.command_id == 0 ? std::string("|") : i.label);
        }
        CHECK(labels == std::vector<std::string>{"열기", "저장", "모두 저장", "|", "검사", "빌드", "실행", "테스트 세션", "중지", "|", "찾기", "명령", "설정"});
        const gui::LayoutRect band = r.ws->dock().toolbarBounds();
        CHECK(band.y == doctest::Approx(editor::gui::DockWorkspace::kMenuBarHeight));
        CHECK(r.content(IdeWorkspace::kExplorer).y >= band.y + band.height);
        const auto at = [&](usize i) {
            const auto b = tb->itemBounds(i);
            REQUIRE(b);
            return Vec2{static_cast<f32>(band.x + b->x + b->width / 2), static_cast<f32>(band.y + b->y + b->height / 2)};
        };
        // 프로젝트 · 문서 없음 — 저장 · 검사 · 찾기는 꺼짐 (메뉴와 같다)
        CHECK_FALSE(tb->items()[1].enabled);
        CHECK_FALSE(tb->items()[4].enabled);
        CHECK_FALSE(tb->items()[10].enabled);
        CHECK(tb->items()[0].enabled);
        r.feed({MouseMove{at(1), {}}});
        CHECK(tb->hint() == "저장 · Ctrl+S (지금은 쓸 수 없다)");
        // 문서를 고치면 저장이 켜진다 — 누르면 저장 (편집기 포커스는 그대로)
        REQUIRE(r.ws->openProject(tp.root));
        REQUIRE(r.ws->openFile("notes.md"));
        r.frame();
        r.type(U"툴바 ");
        r.frame();
        REQUIRE(r.ws->anyDirty());
        tb = r.ws->dock().toolbar();
        REQUIRE(tb != nullptr);
        CHECK(tb->items()[1].enabled);
        CHECK(tb->items()[4].enabled); // Genesyra 프로젝트 — 검사
        r.click(at(1));
        r.frame();
        CHECK_FALSE(r.ws->anyDirty());
        CHECK(tp.read("notes.md").starts_with("툴바 "));
        CHECK(r.ws->dock().focusedPane() == IdeWorkspace::kEditor);
        // 설정 · 명령 팔레트 단추
        r.click(at(12));
        r.frame();
        REQUIRE(r.ws->settingsForm() != nullptr);
        r.key(Key::Escape);
        r.frame();
        r.click(at(11));
        r.frame();
        REQUIRE(r.ws->palette() != nullptr);
        // 팔레트로 보기 › 툴바 (끄기) — 띠가 없어지고 도킹이 올라간다, 설정에 저장
        r.type(U"보기 › 툴바");
        REQUIRE(r.ws->palette()->results().size() == 1);
        r.key(Key::Enter);
        r.frame();
        r.frame();
        CHECK(r.ws->dock().toolbar() == nullptr);
        CHECK_FALSE(r.ws->settings().toolbar());
        CHECK(r.content(IdeWorkspace::kExplorer).y < band.y + band.height);
        Rig again;
        again.ws->useSettings(file, true);
        again.frame();
        CHECK(again.ws->dock().toolbar() == nullptr);
    }

    TEST_CASE("ide recent files service (ADR-0230): 프로젝트마다 · 맨 앞 · 15 개 · 옮기기 · 빼기 · 탭 · 나쁜 경로 · 저장 왕복") {
        using ide::services::IdeSettings;
        TempProject a;
        TempProject b(false);
        TempProject cfg(false);
        const fs::path file = cfg.root / "ide.json";
        IdeSettings s(file);
        s.load();
        s.rememberFile(a.root, "notes.md"); // 최근 목록에 없는 프로젝트 — 아무 일 없음
        CHECK(s.project(a.root) == nullptr);
        s.remember(a.root, "a", true);
        s.remember(b.root, "b", false);
        for (int i = 0; i < 17; ++i) {
            s.rememberFile(a.root, std::format("f{}.md", i));
        }
        s.rememberFile(a.root, "f10.md"); // 같은 것은 맨 앞으로 하나
        s.rememberFile(b.root, "other.txt");
        for (const char* bad : {"", "../x.md", "/abs.md", "C:/x.md", "a\\b.md", "a//b.md", "a/./b.md", "dir/"}) {
            s.rememberFile(a.root, bad);
        }
        const auto* pa = s.project(a.root);
        REQUIRE(pa != nullptr);
        REQUIRE(pa->files.size() == IdeSettings::kMaxRecentFiles);
        CHECK(pa->files[0] == "f10.md");
        CHECK(pa->files[1] == "f16.md");
        CHECK(pa->files.back() == "f2.md");
        CHECK(std::ranges::count(pa->files, std::string("f10.md")) == 1);
        CHECK(s.project(b.root)->files == std::vector<std::string>{"other.txt"});
        // 탭 — 지금 문서는 그 안에 있어야, 나쁜 경로는 뺀다
        s.setOpenFiles(a.root, {"scripts/x.sbs", "../bad", "f16.md"}, "f16.md");
        CHECK(pa->open == std::vector<std::string>{"scripts/x.sbs", "f16.md"});
        CHECK(pa->active == "f16.md");
        s.setOpenFiles(b.root, {"other.txt"}, "gone.txt");
        CHECK(s.project(b.root)->active.empty());
        // 폴더 이름 바꾸기 — 그 아래가 따라간다 (같은 이름이 되면 하나로), 비슷한 앞글자 (scriptsX) 는 그대로
        s.rememberFile(a.root, "scriptsX/y.sbs");
        s.rememberFile(a.root, "scripts/x.sbs");
        s.moveFile(a.root, "scripts", "code");
        CHECK(pa->files[0] == "code/x.sbs");
        CHECK(pa->files[1] == "scriptsX/y.sbs");
        CHECK(pa->open[0] == "code/x.sbs");
        s.moveFile(a.root, "f16.md", "f10.md"); // f10 이 이미 있다 — 앞의 것 하나
        CHECK(std::ranges::count(pa->files, std::string("f10.md")) == 1);
        CHECK(pa->active == "f10.md");
        // 빼기 — 그 아래 모두 · 탭도
        s.forgetFile(a.root, "code");
        CHECK(std::ranges::none_of(pa->files, [](const std::string& f) { return f.starts_with("code/"); }));
        CHECK(pa->open == std::vector<std::string>{"f10.md"});
        // 프로젝트를 다시 열어도 (remember — 맨 앞으로) 최근 파일 · 탭은 그대로
        const std::vector<std::string> before = pa->files;
        s.remember(a.root, "a2", true);
        REQUIRE(s.project(a.root) != nullptr);
        CHECK(s.recent().size() == 2); // 같은 폴더는 하나
        CHECK(s.recent().front().name == "a2");
        CHECK(s.project(a.root)->files == before);
        CHECK(s.project(a.root)->active == "f10.md");
        s.setReopenFiles(false);
        REQUIRE(s.save());
        IdeSettings again(file);
        again.load();
        CHECK(again.takeWarnings().empty());
        REQUIRE(again.project(a.root) != nullptr);
        CHECK(again.project(a.root)->files == before);
        CHECK(again.project(a.root)->open == std::vector<std::string>{"f10.md"});
        CHECK(again.project(a.root)->active == "f10.md");
        CHECK(again.project(b.root)->files == std::vector<std::string>{"other.txt"});
        CHECK_FALSE(again.reopenFiles());
        again.clearRecentFiles(a.root);
        CHECK(again.project(a.root)->files.empty());
        CHECK(again.project(a.root)->open == std::vector<std::string>{"f10.md"}); // 탭은 그대로
        // 손으로 고친 파일의 나쁜 경로 · 지금 문서 — 읽지 않는다
        std::ofstream(file, std::ios::binary) << std::format(
            R"({{"format": "sandbox.ide.settings", "version": 1, "recentProjects": [{{"path": "{}", "name": "a",
               "files": ["ok.md", "../up.md", 3, "ok.md", "/abs"], "open": ["ok.md", "C:/x"], "active": "C:/x"}}]}})",
            a.root.generic_string());
        IdeSettings hand(file);
        hand.load();
        REQUIRE(hand.project(a.root) != nullptr);
        CHECK(hand.project(a.root)->files == std::vector<std::string>{"ok.md"});
        CHECK(hand.project(a.root)->open == std::vector<std::string>{"ok.md"});
        CHECK(hand.project(a.root)->active.empty());
        CHECK(hand.reopenFiles()); // 없으면 기본 켜짐
    }

    TEST_CASE("ide recent files (ADR-0230): 파일 › 최근 파일 · 다시 열면 그 탭 · Ctrl+P 파일로 가기 · 이름 바꾸기 · 휴지통 · 없어진 파일") {
        TempProject tp;
        tp.write("content/regen/readme.md", "# regen\n");
        TempProject cfg(false);
        const fs::path file = cfg.root / "ide.json";
        const std::string regen = "content/regen/scripts/regen.ts";
        const auto recentMenu = [](const IdeWorkspace& ws) {
            std::vector<std::string> labels;
            for (const gui::MenuBarItem& m : ws.menus()) {
                for (const gui::MenuItem& i : m.items) {
                    if (m.label == "파일" && i.label == "최근 파일") {
                        for (const gui::MenuItem& e : i.submenu) {
                            labels.push_back(e.kind == gui::MenuItemKind::separator ? std::string("|") : e.label);
                        }
                    }
                }
            }
            return labels;
        };
        {
            Rig r;
            r.ws->useSettings(file, true);
            REQUIRE(r.ws->openProject(tp.root));
            CHECK(recentMenu(*r.ws).empty());
            REQUIRE(r.ws->openFile("notes.md"));
            REQUIRE(r.ws->openFile(regen));
            REQUIRE(r.ws->openFile("content/regen/readme.md"));
            r.frame();
            // 연 것이 맨 위 · 목록 비우기
            CHECK(recentMenu(*r.ws) == std::vector<std::string>{"content/regen/readme.md", regen, "notes.md", "|", "목록 비우기"});
            r.ws->activate(1); // regen 을 지금 문서로
            REQUIRE(r.ws->closeActive());
            REQUIRE(r.ws->openFile(regen)); // 닫았다 다시 — 탭 끝 · 지금 문서
            const auto* p = r.ws->settings().project(tp.root);
            REQUIRE(p != nullptr);
            CHECK(p->open == std::vector<std::string>{"notes.md", "content/regen/readme.md", regen});
            CHECK(p->active == regen);
            // 끝낼 때 (saveSettings) 의 탭 — 지금 문서를 notes 로
            r.ws->activate(0);
            REQUIRE(r.ws->saveSettings());
        }
        {
            // 다시 열면 그 탭 · 지금 문서 그대로 (없어진 파일은 빼고 알린다)
            fs::remove(tp.root / "content/regen/readme.md");
            Rig r;
            r.ws->useSettings(file, true);
            REQUIRE(r.ws->openProject(tp.root));
            r.frame();
            REQUIRE(r.ws->activeDocument());
            CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == "notes.md");
            CHECK(r.ws->documents().openDocuments().size() == 2);
            CHECK(r.ws->editor().editor().text() == tp.read("notes.md"));
            const auto* p = r.ws->settings().project(tp.root);
            REQUIRE(p != nullptr);
            CHECK(p->open == std::vector<std::string>{"notes.md", regen});
            CHECK(std::ranges::find(p->files, std::string("content/regen/readme.md")) == p->files.end());
            CHECK(recentMenu(*r.ws) == std::vector<std::string>{regen, "notes.md", "|", "목록 비우기"});

            // Ctrl+P — 열린 파일 (탭 차례, "열림") → 최근 → 나머지 프로젝트 파일 (이진 icon.png 빼고)
            r.ctrl(Key::P);
            editor::gui::CommandPalette* pal = r.ws->palette();
            REQUIRE(pal != nullptr);
            std::vector<std::string> titles;
            for (const editor::services::CommandSpec* c : pal->results()) {
                titles.push_back(c->title + (c->keyHint.empty() ? "" : " [" + c->keyHint + "]"));
            }
            CHECK(titles == std::vector<std::string>{"notes.md [열림]", regen + " [열림]", "content/regen/pack.json", "sandbox.project.json"});
            // 경로로 거른다 — id 로는 찾지 않는다 ("ide" 는 어느 경로에도 없다)
            r.type(U"ide");
            CHECK(pal->results().empty());
            pal->setQuery("pack");
            r.frame();
            REQUIRE(pal->results().size() == 1);
            r.key(Key::Enter);
            r.frame();
            CHECK_FALSE(r.ws->dock().modalOpen());
            REQUIRE(r.ws->activeDocument());
            CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == "content/regen/pack.json");
            CHECK(r.ws->dock().focusedPane() == IdeWorkspace::kEditor);
            CHECK(p->files.front() == "content/regen/pack.json");
            // 이동 › 파일로 가기 (팔레트에도) — 프로젝트가 있을 때만
            CHECK(std::ranges::any_of(r.ws->menus(), [](const gui::MenuBarItem& m) {
                return m.label == "이동" && !m.items.empty() && m.items[0].label == "파일로 가기…    Ctrl+P" && m.items[0].enabled;
            }));

            // 이름 바꾸기 — 최근 · 탭이 따라간다. 휴지통 — 뺀다
            REQUIRE(r.ws->renameEntry("content/regen/pack.json", "pack2.json"));
            p = r.ws->settings().project(tp.root);
            CHECK(p->files.front() == "content/regen/pack2.json");
            CHECK(std::ranges::find(p->open, std::string("content/regen/pack2.json")) != p->open.end());
            REQUIRE(r.ws->renameEntry("content/regen", "regen2")); // 폴더 — 그 아래 모두
            p = r.ws->settings().project(tp.root);
            CHECK(std::ranges::find(p->files, std::string("content/regen2/scripts/regen.ts")) != p->files.end());
            CHECK(std::ranges::none_of(p->files, [](const std::string& f) { return f.starts_with("content/regen/"); }));
            REQUIRE(r.ws->closeActive()); // pack2 (고치지 않았다)
            REQUIRE(r.ws->trashEntry("content/regen2/pack2.json"));
            p = r.ws->settings().project(tp.root);
            CHECK(std::ranges::find(p->files, std::string("content/regen2/pack2.json")) == p->files.end());

            // 바깥에서 지운 최근 파일 — 열려다 목록에서 뺀다
            const std::vector<std::string> files = p->files;
            const auto notesAt = std::ranges::find(files, std::string("notes.md"));
            REQUIRE(notesAt != files.end());
            for (usize i = 0; i < r.ws->documents().openDocuments().size() + 2; ++i) {
                (void)r.ws->closeActive();
            }
            fs::remove(tp.root / "notes.md");
            CHECK_FALSE(r.ws->openRecentFile(static_cast<usize>(notesAt - files.begin())));
            p = r.ws->settings().project(tp.root);
            CHECK(std::ranges::find(p->files, std::string("notes.md")) == p->files.end());
            CHECK_FALSE(r.ws->openRecentFile(99));
            // 목록 비우기
            REQUIRE_FALSE(p->files.empty());
            REQUIRE(r.ws->openRecentFile(0));
            r.frame();
            REQUIRE(r.ws->closeProject());
            REQUIRE(r.ws->openProject(tp.root)); // 같은 실행 안에서도 다시 연다
            CHECK(r.ws->documents().openDocuments().size() == 1);
            r.frame();
            r.ctrl(Key::P);
            REQUIRE(r.ws->palette() != nullptr);
            r.key(Key::Escape);
            r.frame();
        }
        {
            // 설정을 끄면 (reopenFiles) 다시 열지 않는다
            Rig r;
            r.ws->useSettings(file, true);
            REQUIRE(r.ws->openProject(tp.root));
            REQUIRE(r.ws->openFile("content/regen2/scripts/regen.ts"));
            REQUIRE(r.ws->closeProject());
            r.ws->openSettings();
            editor::gui::SettingsForm* form = r.ws->settingsForm();
            REQUIRE(form != nullptr);
            CHECK(form->value("reopenFiles") == gui::PropertyValue{true});
            REQUIRE(form->setValue("reopenFiles", gui::PropertyValue{false}));
            REQUIRE(form->apply());
            CHECK_FALSE(r.ws->settings().reopenFiles());
            REQUIRE(r.ws->openProject(tp.root));
            CHECK(r.ws->documents().openDocuments().empty());
            CHECK_FALSE(r.ws->activeDocument());
        }
    }

    TEST_CASE("ide editor state (ADR-0231): 탭을 바꿔도 문서마다 되돌리기 · 캐럿 · 스크롤 · 프로젝트 바꾸기는 한 단계 · 이름 바꾸기 따라감 · 닫으면 잊는다") {
        TempProject tp;
        std::string many;
        for (int i = 0; i < 300; ++i) {
            many += std::format("line {}\n", i);
        }
        tp.write("long.md", many);
        Rig r;
        REQUIRE(r.ws->openProject(tp.root));
        REQUIRE(r.ws->openFile("notes.md"));
        r.frame();
        editor::gui::CodeEditor& ed = r.ws->editor().editor();
        r.type(U"ab");
        CHECK(ed.text() == "ab# 메모\n");
        const editor::gui::CodeSelection notesSel = ed.buffer().selection();
        CHECK(notesSel.caret == editor::gui::CodePos{0, 2});
        // 다른 문서 — 캐럿 · 스크롤을 옮겨 둔다
        REQUIRE(r.ws->openFile("long.md"));
        r.frame();
        CHECK_FALSE(ed.buffer().canUndo());
        ed.buffer().moveTo({250, 3}, false);
        ed.revealCaret();
        r.frame();
        const double scroll = ed.scrollY();
        REQUIRE(scroll > 0.0);

        // 돌아오면 그 문서의 캐럿 · 되돌리기 (예전: 처음 자리 · 기록 없음)
        r.ws->activate(0);
        r.frame();
        CHECK(ed.text() == "ab# 메모\n");
        CHECK(ed.buffer().selection() == notesSel);
        CHECK(r.ws->statusBar().right().find("줄 1, 칸 3") != std::string::npos);
        r.ctrl(Key::Z);
        CHECK(ed.text() == "# 메모\n");
        r.ctrl(Key::Y);
        CHECK(ed.text() == "ab# 메모\n");
        r.ws->activate(1);
        r.frame();
        CHECK(ed.buffer().selection().caret == editor::gui::CodePos{250, 3});
        CHECK(ed.scrollY() == doctest::Approx(scroll));
        CHECK_FALSE(ed.buffer().canUndo()); // long.md 는 고치지 않았다 — 다른 문서의 기록이 섞이지 않는다
        CHECK(r.ws->statusBar().right().find("줄 251, 칸 4") != std::string::npos);

        // 프로젝트 바꾸기 — 지금 문서는 바뀐 줄만 한 되돌리기 단계 (캐럿 그대로), 다른 탭은 돌아갔을 때 한 단계
        r.ws->activate(0);
        r.frame();
        REQUIRE(r.ws->replaceInProject("메모", "MEMO"));
        CHECK(ed.text() == "ab# MEMO\n");
        CHECK(ed.buffer().selection().caret == editor::gui::CodePos{0, 2});
        r.ctrl(Key::Z);
        CHECK(ed.text() == "ab# 메모\n");
        CHECK(r.ws->dirty(*r.ws->activeDocument()));
        r.ctrl(Key::Y);
        REQUIRE(r.ws->replaceInProject("line 299", "last line"));
        r.ws->activate(1);
        r.frame();
        CHECK(ed.text().ends_with("line 298\nlast line\n"));
        CHECK(ed.buffer().selection().caret == editor::gui::CodePos{250, 3}); // 바뀐 줄 (299) 은 캐럿 뒤
        REQUIRE(ed.buffer().canUndo());
        r.ctrl(Key::Z);
        CHECK(ed.text() == many);
        r.ctrl(Key::S);

        // 이름 바꾸기 (닫았다 다시 연다) — 그 문서의 상태를 따라간다
        r.ws->activate(0);
        r.frame();
        r.ctrl(Key::S);
        REQUIRE_FALSE(r.ws->dirty(*r.ws->activeDocument()));
        REQUIRE(r.ws->renameEntry("notes.md", "memo.md"));
        r.frame();
        REQUIRE(r.ws->activeDocument());
        CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == "memo.md");
        CHECK(ed.buffer().selection().caret == editor::gui::CodePos{0, 2});
        r.ctrl(Key::Z); // 바꾸기를 되돌린다 (이름 바꾸기 앞의 기록)
        CHECK(ed.text() == "ab# 메모\n");
        r.ctrl(Key::Z);
        CHECK(ed.text() == "# 메모\n");
        r.ctrl(Key::S);

        // 닫으면 잊는다 — 다시 열면 처음 자리 · 기록 없음
        REQUIRE(r.ws->closeActive());
        REQUIRE(r.ws->openFile("memo.md"));
        r.frame();
        CHECK_FALSE(ed.buffer().canUndo());
        CHECK(ed.buffer().selection().caret == editor::gui::CodePos{0, 0});
        // 프로젝트를 닫으면 남은 탭의 상태도 잊는다
        REQUIRE(r.ws->closeProject());
        CHECK_FALSE(ed.buffer().canUndo());
    }

    TEST_CASE("ide disk changes (ADR-0232): 고치지 않은 문서는 곧 다시 읽기 (한 되돌리기 단계) · 고친 문서는 고르기 · 저장 거절도 고르기 · "
              "다른 탭 · 지워짐 · 창 포커스는 바이트까지 · 설정으로 끄기") {
        using editor::services::DiskState;
        // 고르기 — 제목 · ─ · 다시 읽기 (0) · 덮어쓰기 (1) · 유지 (2)
        const auto pick = [](Rig& r, int row) {
            REQUIRE(r.ws->diskChoiceOpen());
            const auto layers = r.ws->dock().menuLayers();
            REQUIRE(layers.size() == 1);
            CHECK(layers[0].item_count == 5);
            const gui::LayoutRect m = layers[0].bounds;
            r.click({static_cast<f32>(m.x + 40), static_cast<f32>(m.y + 4 + 28 + 9 + 28 * row + 14)});
        };
        TempProject tp;
        Rig r;
        f64 now = 0;
        const auto tick = [&] {
            now += IdeWorkspace::kDiskPollInterval + 0.01;
            r.ws->setTime(now);
            r.frame();
        };
        REQUIRE(r.ws->openProject(tp.root));
        REQUIRE(r.ws->openFile("notes.md"));
        r.frame();
        editor::gui::CodeEditor& ed = r.ws->editor().editor();
        const IdeDocuments::DocId id = *r.ws->activeDocument();
        const auto lastLog = [&r] { return r.ws->output().rows().back().text; };

        // 1. 고치지 않은 문서 — 곧 다시 읽는다 (묻지 않는다), Ctrl+Z 로 앞 글
        tp.write("notes.md", "# 메모\n바깥 줄\n");
        r.frame(); // 1 초 전 — 아직 살피지 않는다
        CHECK(ed.text() == "# 메모\n");
        tick();
        CHECK(ed.text() == "# 메모\n바깥 줄\n");
        CHECK_FALSE(r.ws->dirty(id));
        CHECK_FALSE(r.ws->dock().menuOpen());
        CHECK(lastLog().starts_with("바깥에서 바뀌어 다시 읽었다: notes.md"));
        r.ctrl(Key::Z);
        CHECK(ed.text() == "# 메모\n");
        CHECK(r.ws->dirty(id));
        r.ctrl(Key::Y);
        CHECK(ed.text() == "# 메모\n바깥 줄\n");
        r.ctrl(Key::S);
        REQUIRE_FALSE(r.ws->dirty(id));

        // 2. 고친 문서 — 고르기. 유지 → 탭 · 상태 표시, 다시 알리지 않는다. 저장 → 거절 → 같은 고르기 → 덮어쓰기
        r.type(U"내 ");
        const std::string mine = ed.text();
        tp.write("notes.md", "다른 도구\n");
        tick();
        CHECK(ed.text() == mine);
        CHECK(r.ws->diskState(id) == DiskState::Changed);
        CHECK(r.ws->dock().menuLayers().size() == 1);
        pick(r, 2);
        CHECK_FALSE(r.ws->dock().menuOpen());
        CHECK(lastLog().starts_with("내 것 유지: notes.md"));
        CHECK(r.ws->editor().tabs()[0].title == "notes.md (바깥 변경)");
        CHECK(r.ws->statusBar().left().find("바깥에서 바뀜") != std::string::npos);
        tick();
        CHECK_FALSE(r.ws->dock().menuOpen()); // 같은 바뀜은 다시 묻지 않는다
        r.ctrl(Key::S);
        CHECK(tp.read("notes.md") == "다른 도구\n");
        pick(r, 1);
        CHECK(tp.read("notes.md") == mine);
        CHECK(r.ws->diskState(id) == DiskState::Same);
        CHECK_FALSE(r.ws->dirty(id));
        CHECK(r.ws->editor().tabs()[0].title == "notes.md");

        // 3. 고친 문서 — 디스크의 것으로 다시 읽기, 버린 고침은 Ctrl+Z
        r.type(U"x");
        const std::string mine2 = ed.text();
        tp.write("notes.md", "셋째\n");
        tick();
        pick(r, 0);
        CHECK(ed.text() == "셋째\n");
        CHECK_FALSE(r.ws->dirty(id));
        CHECK(r.ws->diskState(id) == DiskState::Same);
        r.ctrl(Key::Z);
        CHECK(ed.text() == mine2);
        CHECK(r.ws->dirty(id));
        r.ctrl(Key::Y);
        r.ctrl(Key::S);
        REQUIRE(tp.read("notes.md") == "셋째\n");

        // 4. 다른 탭 (편집기에 실리지 않은 문서) — 곧 다시 읽고, 돌아오면 한 되돌리기 단계
        REQUIRE(r.ws->openFile("content/regen/pack.json"));
        r.frame();
        tp.write("notes.md", "넷째 줄\n");
        tick();
        CHECK_FALSE(r.ws->dock().menuOpen());
        CHECK(r.ws->documents().text(id) == "넷째 줄\n");
        r.ws->activate(0);
        r.frame();
        CHECK(ed.text() == "넷째 줄\n");
        r.ctrl(Key::Z);
        CHECK(ed.text() == "셋째\n");
        r.ctrl(Key::Y);
        CHECK(ed.text() == "넷째 줄\n");

        // 5. 지워짐 — 글은 그대로 (묻지 않는다), 탭 표시. 저장 → 거절 → 다시 만들기
        fs::remove(tp.root / "notes.md");
        tick();
        CHECK(r.ws->diskState(id) == DiskState::Missing);
        CHECK(ed.text() == "넷째 줄\n");
        CHECK_FALSE(r.ws->dock().menuOpen());
        CHECK(r.ws->editor().tabs()[0].title == "notes.md (지워짐)");
        r.ctrl(Key::S);
        REQUIRE(r.ws->diskChoiceOpen());
        CHECK_FALSE(r.ws->dock().menuLayers().empty());
        pick(r, 1);
        CHECK(tp.read("notes.md") == "넷째 줄\n");
        CHECK(r.ws->diskState(id) == DiskState::Same);

        // 6. 같은 크기 · 같은 수정 시각의 고침은 1 초 살피기가 보지 않고, 창이 포커스를 얻으면 바이트까지 본다
        const fs::file_time_type stamp = fs::last_write_time(tp.root / "notes.md");
        tp.write("notes.md", "다섯 줄\n"); // "넷째 줄\n" 과 같은 11 바이트
        fs::last_write_time(tp.root / "notes.md", stamp);
        tick();
        CHECK(ed.text() == "넷째 줄\n");
        r.feed({FocusGained{}});
        CHECK(ed.text() == "다섯 줄\n");

        // 7. 설정으로 끄면 고치지 않은 문서도 묻는다. Esc = 유지, 파일 › 디스크에서 다시 읽기
        r.ws->openSettings();
        r.frame();
        editor::gui::SettingsForm* form = r.ws->settingsForm();
        REQUIRE(form != nullptr);
        CHECK(form->value("autoReload") == gui::PropertyValue{true});
        REQUIRE(form->setValue("autoReload", gui::PropertyValue{false}));
        REQUIRE(form->apply());
        r.frame();
        REQUIRE_FALSE(r.ws->settings().autoReload());
        tp.write("notes.md", "여섯째 줄\n");
        tick();
        CHECK(ed.text() == "다섯 줄\n");
        REQUIRE(r.ws->diskChoiceOpen());
        r.key(Key::Escape);
        CHECK_FALSE(r.ws->diskChoiceOpen());
        CHECK(r.ws->diskState(id) == DiskState::Changed);
        const auto& file = r.ws->menus()[0].items;
        const auto reload = std::ranges::find_if(file, [](const gui::MenuItem& i) { return i.label == "디스크에서 다시 읽기"; });
        REQUIRE(reload != file.end());
        CHECK(reload->enabled);
        REQUIRE(r.ws->reloadFromDisk(id));
        r.frame();
        CHECK(ed.text() == "여섯째 줄\n");
        CHECK(r.ws->diskState(id) == DiskState::Same);
        CHECK(r.ws->editor().tabs()[0].title == "notes.md");
    }

    TEST_CASE("ide editing help (ADR-0233): 스크립트 = 줄 주석 · 짝, JSON = 짝, 글 = 없음 · 설정 autoClose 로 끄기 · ide.json") {
        TempProject tp;
        TempProject cfg(false);
        const fs::path file = cfg.root / "ide.json";
        {
            Rig r;
            r.ws->useSettings(file, false);
            REQUIRE(r.ws->openProject(tp.root));
            editor::gui::CodeEditor& ed = r.ws->editor().editor();
            REQUIRE(r.ws->openFile("content/regen/scripts/regen.ts"));
            r.frame();
            CHECK(ed.editing() == editor::gui::codeEditingFor(editor::SyntaxLanguage::GenesyraScript));
            // Ctrl+/ — 캐럿 줄 주석 (한 되돌리기 단계), Alt+↓ — 줄 옮기기
            r.ctrl(Key::Slash);
            CHECK(r.line(0) == "// export function onTick() {");
            CHECK(r.ws->dirty(*r.ws->activeDocument()));
            r.ctrl(Key::Z);
            CHECK(r.line(0) == "export function onTick() {");
            ed.buffer().moveTo({1, 0}, false);
            r.key(Key::Down, Modifiers::kAlt);
            CHECK(r.line(2) == "    return 1;");
            r.ctrl(Key::Z);
            CHECK(r.line(1) == "    return 1;");
            ed.buffer().moveTo({1, 13}, false);
            r.type(U"(");
            CHECK(r.line(1) == "    return 1;()");
            r.ctrl(Key::Z);
            CHECK(r.line(1) == "    return 1;");
            // JSON · 글
            REQUIRE(r.ws->openFile("content/regen/pack.json"));
            r.frame();
            CHECK(ed.editing() == editor::gui::codeEditingFor(editor::SyntaxLanguage::Json));
            REQUIRE(r.ws->openFile("notes.md"));
            r.frame();
            CHECK(ed.editing() == editor::gui::CodeEditing{});
            // 설정에서 끄면 짝만 끈다 (줄 주석은 그대로) — 저장
            r.ws->openSettings();
            r.frame();
            editor::gui::SettingsForm* form = r.ws->settingsForm();
            REQUIRE(form != nullptr);
            CHECK(form->value("autoClose") == gui::PropertyValue{true});
            REQUIRE(form->setValue("autoClose", gui::PropertyValue{false}));
            REQUIRE(form->apply());
            r.frame();
            CHECK_FALSE(r.ws->settings().autoClose());
            r.ws->activate(0);
            r.frame();
            CHECK(ed.editing().lineComment == "//");
            CHECK(ed.editing().pairs.empty());
        }
        ide::services::IdeSettings again(file);
        again.load();
        CHECK_FALSE(again.autoClose());
        {
            Rig r;
            r.ws->useSettings(file, false);
            REQUIRE(r.ws->openProject(tp.root));
            REQUIRE(r.ws->openFile("content/regen/scripts/regen.ts"));
            r.frame();
            CHECK(r.ws->editor().editor().editing().pairs.empty());
        }
    }

    TEST_CASE("ide format (ADR-0234): Shift+Alt+F · 편집 › 서식 맞추기 — 바뀐 줄만 한 되돌리기 단계, 이미 맞음, 문법 오류는 그대로, 스크립트만") {
        TempProject tp;
        Rig r;
        REQUIRE(r.ws->openProject(tp.root));
        REQUIRE(r.ws->openFile("content/regen/scripts/regen.ts"));
        r.frame();
        editor::gui::CodeEditor& ed = r.ws->editor().editor();
        const IdeDocuments::DocId id = *r.ws->activeDocument();
        const auto lastLog = [&r] { return r.ws->output().rows().back().text; };
        const auto formatItem = [&r]() -> const gui::MenuItem* {
            for (const auto& m : r.ws->menus()) {
                for (const gui::MenuItem& i : m.items) {
                    if (i.label == "서식 맞추기    Shift+Alt+F") {
                        return &i;
                    }
                }
            }
            return nullptr;
        };
        REQUIRE(formatItem() != nullptr);
        CHECK(formatItem()->enabled);
        const std::string original = ed.text();
        REQUIRE(original == "export function onTick() {\n    return 1;\n}\n");
        r.key(Key::F, Modifiers::kShift | Modifiers::kAlt);
        CHECK(ed.text() == "export function onTick() {\n  return 1;\n}\n");
        CHECK(lastLog().starts_with("서식을 맞췄다: content/regen/scripts/regen.ts"));
        CHECK(r.ws->dirty(id));
        r.key(Key::F, Modifiers::kShift | Modifiers::kAlt);
        CHECK(lastLog().starts_with("서식이 이미 맞다: content/regen/scripts/regen.ts"));
        r.ctrl(Key::Z); // 한 단계
        CHECK(ed.text() == original);
        // 문법 오류 — 글은 그대로, 까닭은 출력에
        ed.buffer().moveDocEnd(false);
        r.type(U"const = ");
        const std::string broken = ed.text();
        CHECK_FALSE(r.ws->formatActive());
        CHECK(ed.text() == broken);
        CHECK(lastLog().starts_with("서식을 맞추지 못했다: content/regen/scripts/regen.ts — 문법 오류가 있어 맞추지 않는다"));
        // 스크립트가 아니면 메뉴는 꺼지고 하지 않는다
        REQUIRE(r.ws->openFile("notes.md"));
        r.frame();
        REQUIRE(formatItem() != nullptr);
        CHECK_FALSE(formatItem()->enabled);
        CHECK_FALSE(r.ws->formatActive());
        CHECK(lastLog() == "서식 맞추기는 GenesyraScript (.ts) 문서만 된다");
    }

    TEST_CASE("ide link (ADR-0235): 기록 · 받은 \"파일 열기\" — 그 줄 · 칸으로, 다른 프로젝트 · 프로젝트 밖 경로 · 없는 파일은 거절") {
        namespace svc = editor::services;
        TempProject tp;
        TempProject link(false);
        Rig r;
        f64 now = 0;
        const auto tick = [&] {
            now += IdeWorkspace::kIdeLinkPollInterval + 0.01;
            r.ws->setTime(now);
            r.frame();
        };
        REQUIRE(r.ws->useIdeLink(link.root));
        REQUIRE(r.ws->ideLink() != nullptr);
        CHECK(fs::exists(r.ws->ideLink()->record()));
        CHECK_FALSE(svc::findIdeFor(link.root, tp.root, svc::nowUnixMs()).has_value()); // 아직 프로젝트 없음
        REQUIRE(r.ws->openProject(tp.root));
        tick();
        const auto ide = svc::findIdeFor(link.root, tp.root, svc::nowUnixMs());
        REQUIRE(ide.has_value());
        CHECK(ide->id == r.ws->ideLink()->id());
        const auto lastLog = [&r] { return r.ws->output().rows().back().text; };
        const auto send = [&](std::string path, u32 line, u32 column, fs::path project) {
            svc::IdeOpenRequest q;
            q.project = std::move(project);
            q.path = std::move(path);
            q.line = line;
            q.column = column;
            q.from = "GenesyraStudio";
            REQUIRE(svc::sendOpenRequest(link.root, *ide, q, svc::nowUnixMs()).has_value());
            tick();
        };
        // 그 파일 · 줄 · 칸 (칸은 글자 차례 — 들여쓰기 넷 뒤 'r' 다음)
        send("content/regen/scripts/regen.ts", 2, 6, tp.root);
        REQUIRE(r.ws->activeDocument().has_value());
        CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == "content/regen/scripts/regen.ts");
        CHECK(r.ws->editor().editor().buffer().selection().caret == editor::gui::CodePos{1, 5});
        CHECK(lastLog() == "GenesyraStudio 의 요청으로 열었다: content/regen/scripts/regen.ts:2");
        // 줄 없이
        send("notes.md", 0, 0, tp.root);
        CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == "notes.md");
        CHECK(lastLog() == "GenesyraStudio 의 요청으로 열었다: notes.md");
        // 거절 — 다른 프로젝트 · 프로젝트 밖 경로 · 없는 파일 (지금 문서 그대로)
        send("notes.md", 1, 1, link.root);
        CHECK(lastLog().starts_with("GenesyraStudio 의 요청을 받지 않았다 — 이 IDE 의 프로젝트가 아니다"));
        for (const char* bad : {"../outside.md", "content/../../x.md", "/etc/passwd", "C:/Windows/win.ini", "content\\regen\\pack.json"}) {
            send(bad, 1, 1, tp.root);
            CHECK(lastLog().starts_with("GenesyraStudio 의 요청을 받지 않았다 — 프로젝트 안 경로가 아니다"));
        }
        send("content/nope.ts", 1, 1, tp.root);
        CHECK(lastLog().starts_with("GenesyraStudio 의 요청: 열지 못했다"));
        CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == "notes.md");
        // 틀린 요청 파일
        std::ofstream(r.ws->ideLink()->inbox() / "0-bad.json", std::ios::binary) << "{";
        tick();
        CHECK(lastLog().starts_with("연결: 읽지 못한 요청 0-bad.json"));
        // IDE 가 없어지면 기록도 없다
        const fs::path record = r.ws->ideLink()->record();
        r.ws.reset();
        CHECK_FALSE(fs::exists(record));
    }

    TEST_CASE("ide gxml · gcss (ADR-0236): GraphicsUI 강조기로 칠한다 — 스크립트 · JSON 은 Genesyra 강조기, 글은 한 색") {
        TempProject tp;
        tp.write("hud.gxml", "<Window id=\"hud\">\n  <!-- 주석 -->\n  <Button text=\"확인\"/>\n</Window>\n");
        tp.write("hud.gcss", ".title { color: #ffffff; }\n");
        Rig r;
        REQUIRE(r.ws->openProject(tp.root));
        editor::gui::CodeEditor& ed = r.ws->editor().editor();
        const auto kinds = [&ed](usize line) {
            std::vector<editor::gui::CodeSpan> spans;
            REQUIRE(ed.highlighter() != nullptr);
            ed.highlighter()->spans(ed.buffer(), line, spans);
            std::vector<editor::gui::CodeTokenKind> out;
            for (const auto& s : spans) {
                out.push_back(s.kind);
            }
            return out;
        };
        const auto has = [](const std::vector<editor::gui::CodeTokenKind>& v, editor::gui::CodeTokenKind k) { return std::ranges::find(v, k) != v.end(); };
        REQUIRE(r.ws->openFile("hud.gxml"));
        r.frame();
        REQUIRE(dynamic_cast<editor::gui::GuiSyntaxHighlighter*>(ed.highlighter()) != nullptr);
        CHECK(has(kinds(0), editor::gui::CodeTokenKind::Keyword)); // 태그
        CHECK(has(kinds(0), editor::gui::CodeTokenKind::String));
        CHECK(has(kinds(1), editor::gui::CodeTokenKind::Comment));
        REQUIRE(r.ws->openFile("hud.gcss"));
        r.frame();
        REQUIRE(dynamic_cast<editor::gui::GuiSyntaxHighlighter*>(ed.highlighter()) != nullptr);
        CHECK_FALSE(kinds(0).empty());
        REQUIRE(r.ws->openFile("content/regen/scripts/regen.ts"));
        r.frame();
        CHECK(dynamic_cast<editor::gui::SyntaxHighlighter*>(ed.highlighter()) != nullptr);
        REQUIRE(r.ws->openFile("notes.md"));
        r.frame();
        CHECK(ed.highlighter() == nullptr);
    }

    TEST_CASE("ide git (ADR-0237): porcelain v2 읽기 — 가지 · 앞뒤 · 고침 · 더함 · 지움 · 이름 바꿈 · 추적 안 함 · 충돌 · 저장소 밖 경로 · 경고 줄") {
        using namespace ide::services;
        using namespace std::string_literals;
        const std::string out =
            "warning: 경고 한 줄\n# branch.oid 0123456789abcdef\0"s
            "# branch.head main\0"s
            "# branch.upstream origin/main\0"s
            "# branch.ab +2 -1\0"s
            "1 .M N... 100644 100644 100644 aaaa bbbb proj/content/a.ts\0"s
            "1 A. N... 000000 100644 100644 0000 cccc proj/new file.md\0"s
            "1 D. N... 100644 000000 000000 dddd 0000 proj/gone.json\0"s
            "2 R. N... 100644 100644 100644 eeee eeee R100 proj/b.ts\0proj/old.ts\0"s
            "u UU N... 100644 100644 100644 100644 1111 2222 3333 proj/clash.ts\0"s
            "? proj/notes.md\0"s
            "? other/outside.md\0"s
            "! proj/ignored.tmp\0"s;
        const IdeGitStatus st = parseIdeGitStatus(out, "proj/");
        CHECK(st.repo);
        CHECK(st.branch == "main");
        CHECK(st.upstream == "origin/main");
        CHECK(st.ahead == 2);
        CHECK(st.behind == 1);
        REQUIRE(st.entries.size() == 6); // 저장소 밖 · 무시한 파일은 뺀다
        const auto at = [&st](std::string_view p) -> const IdeGitEntry& {
            const auto it = std::ranges::find_if(st.entries, [p](const IdeGitEntry& e) { return e.path == p; });
            REQUIRE(it != st.entries.end());
            return *it;
        };
        CHECK(at("content/a.ts").change == IdeGitChange::Modified);
        CHECK(at("content/a.ts").index == '.');
        CHECK(at("content/a.ts").worktree == 'M');
        CHECK(at("new file.md").change == IdeGitChange::Added); // 공백이 든 경로
        CHECK(at("gone.json").change == IdeGitChange::Deleted);
        CHECK(at("b.ts").change == IdeGitChange::Renamed);
        CHECK(at("b.ts").origPath == "old.ts");
        CHECK(at("clash.ts").change == IdeGitChange::Conflict);
        CHECK(at("notes.md").change == IdeGitChange::Untracked);
        CHECK(st.entries.front().path == "b.ts"); // 경로 차례
        CHECK(ideGitLetter(IdeGitChange::Untracked) == '?');
        CHECK(ideGitChangeName(IdeGitChange::Conflict) == "충돌");
        // 뿌리가 곧 프로젝트 (prefix 빈) · 첫 커밋 전 · 떨어진 HEAD
        const IdeGitStatus root = parseIdeGitStatus("# branch.oid (initial)\0# branch.head (detached)\0? a.md\0"s, "");
        CHECK(root.branch == "(detached)");
        REQUIRE(root.entries.size() == 1);
        CHECK(root.entries[0].path == "a.md");
        // 두 명령 — 인자 · 저장소 아님 · git 없음
        CHECK(ideGitPrefixArgs("D:/p") == std::vector<std::string>{"git", "-C", "D:/p", "rev-parse", "--show-prefix"});
        CHECK(ideGitStatusArgs("D:/p")[3] == "status");
        std::vector<std::vector<std::string>> calls;
        const IdeGitRun notRepo = [&calls](const std::vector<std::string>& argv) -> Expected<IdeProcessOutput> {
            calls.push_back(argv);
            return IdeProcessOutput{128, "fatal: not a git repository\n"};
        };
        IdeGitStatus none = readIdeGitStatus("D:/p", notRepo);
        CHECK_FALSE(none.repo);
        CHECK(none.error.empty());
        CHECK(calls.size() == 1);
        const IdeGitRun missing = [](const std::vector<std::string>&) -> Expected<IdeProcessOutput> {
            return makeError(ErrorCode::NotFound, "없다");
        };
        none = readIdeGitStatus("D:/p", missing);
        CHECK_FALSE(none.repo);
        CHECK(none.error == "git 을 찾을 수 없다 (PATH)");
        const IdeGitRun ok = [](const std::vector<std::string>& argv) -> Expected<IdeProcessOutput> {
            if (argv[3] == "rev-parse") {
                return IdeProcessOutput{0, "hint: x\nproj/\n"};
            }
            return IdeProcessOutput{0, "# branch.head dev\0? proj/x.md\0"s};
        };
        const IdeGitStatus good = readIdeGitStatus("D:/p", ok);
        CHECK(good.repo);
        CHECK(good.branch == "dev");
        REQUIRE(good.entries.size() == 1);
        CHECK(good.entries[0].path == "x.md");
    }

    TEST_CASE("ide git (ADR-0237): 변경 패널 · 탐색기 표시 · 상태 표시줄 — 열 때 · 저장 뒤 다시 읽기, 누르면 그 파일, 다른 스레드") {
        using namespace ide::services;
        using namespace std::string_literals;
        TempProject tp;
        Rig r;
        std::atomic<int> statusCalls{0};
        std::string answer = "# branch.head main\0# branch.ab +1 -0\0"s "1 .M N... 100644 100644 100644 a b content/regen/scripts/regen.ts\0? notes.md\0"s;
        std::mutex mutex;
        r.ws->setGitRunner([&](const std::vector<std::string>& argv) -> Expected<IdeProcessOutput> {
            if (argv[3] == "rev-parse") {
                return IdeProcessOutput{0, "\n"};
            }
            ++statusCalls;
            const std::lock_guard lock(mutex);
            return IdeProcessOutput{0, answer};
        });
        r.ws->waitGit();
        CHECK_FALSE(r.ws->git().repo); // 프로젝트가 없으면 부르지 않는다
        CHECK(statusCalls == 0);
        REQUIRE(r.ws->openProject(tp.root));
        r.ws->waitGit();
        r.frame();
        CHECK(statusCalls == 1);
        REQUIRE(r.ws->git().repo);
        CHECK(r.ws->git().entries.size() == 2);
        CHECK(r.ws->statusBar().left().find("main ↑1 ↓0 · 변경 2") != std::string::npos);
        // 탐색기 — 바뀐 파일 줄에 글자
        const auto explorerDetail = [&r](std::string_view name) {
            for (const ide::gui::IdeRow& row : r.ws->explorer().rows()) {
                if (row.text == name) {
                    return row.detail;
                }
            }
            return std::string("(없음)");
        };
        CHECK(explorerDetail("regen.ts") == "M · GenesyraScript");
        CHECK(explorerDetail("notes.md") == "? · Markdown");
        CHECK(explorerDetail("pack.json") == "JSON");
        // 변경 패널 — 머리글 · 줄 · 누르면 그 파일
        ide::gui::IdeListPanel& changes = r.ws->changes();
        CHECK(changes.header() == "main — 바뀐 파일 2");
        REQUIRE(changes.rows().size() == 2);
        CHECK(changes.rows()[0].text == "M  content/regen/scripts/regen.ts");
        CHECK(changes.rows()[1].text == "?  notes.md");
        CHECK(changes.rows()[1].detail == "추적 안 함");
        changes.activateRow(0);
        REQUIRE(r.ws->activeDocument().has_value());
        CHECK(r.ws->documents().rel(*r.ws->activeDocument()) == "content/regen/scripts/regen.ts");
        // 저장하면 다시 읽는다 — 이번에는 바뀐 것 없음
        {
            const std::lock_guard lock(mutex);
            answer = "# branch.head main\0"s;
        }
        r.type(U"x");
        r.ctrl(Key::S);
        r.ws->waitGit();
        r.frame();
        CHECK(statusCalls == 2);
        CHECK(r.ws->git().entries.empty());
        CHECK(changes.header() == "main — 바뀐 파일 없음");
        CHECK(explorerDetail("regen.ts") == "GenesyraScript");
        // 보기 › 변경 (Git) · Git 상태 새로 고침
        const auto& view = r.ws->menus()[3].items;
        CHECK(std::ranges::any_of(view, [](const gui::MenuItem& i) { return i.label == "변경 (Git)" && i.enabled; }));
        CHECK(std::ranges::any_of(view, [](const gui::MenuItem& i) { return i.label == "Git 상태 새로 고침" && i.enabled; }));
        r.ws->refreshGit();
        r.ws->waitGit();
        CHECK(statusCalls == 3);
        // 프로젝트를 닫으면 비운다
        REQUIRE(r.ws->closeProject());
        CHECK_FALSE(r.ws->git().repo);
        CHECK(changes.rows().empty());
    }

    TEST_CASE("ide git (ADR-0237): 진짜 git — 임시 저장소의 고침 · 추적 안 함 · 하위 폴더 프로젝트 (git 이 없으면 건너뛴다)") {
        using namespace ide::services;
        const IdeGitRun run = [](const std::vector<std::string>& argv) -> Expected<IdeProcessOutput> {
            auto res = proc::runProcess(argv, {});
            if (!res) {
                return std::unexpected(res.error());
            }
            return IdeProcessOutput{res->exitCode, std::move(res->output)};
        };
        const auto version = run({"git", "--version"});
        if (!version || version->exitCode != 0) {
            MESSAGE("git 이 없다 — 건너뛴다");
            return;
        }
        TempProject repo(false);
        const std::string root = repo.root.generic_string();
        const auto git = [&](std::vector<std::string> args) {
            std::vector<std::string> argv{"git", "-C", root};
            argv.insert(argv.end(), args.begin(), args.end());
            const auto res = run(argv);
            REQUIRE(res.has_value());
            REQUIRE_MESSAGE(res->exitCode == 0, res->output);
        };
        git({"init", "-q"});
        git({"config", "user.email", "test@example.invalid"});
        git({"config", "user.name", "Genesyra Test"});
        git({"config", "core.autocrlf", "false"});
        git({"add", "content/regen/scripts/regen.ts", "content/regen/pack.json"});
        git({"commit", "-q", "-m", "first"});
        repo.write("content/regen/scripts/regen.ts", "export function onTick() {\n    return 2;\n}\n");
        // 뿌리 = 프로젝트
        IdeGitStatus st = readIdeGitStatus(repo.root, run);
        REQUIRE(st.repo);
        CHECK_FALSE(st.branch.empty());
        const auto has = [&st](std::string_view p, IdeGitChange c) {
            return std::ranges::any_of(st.entries, [&](const IdeGitEntry& e) { return e.path == p && e.change == c; });
        };
        CHECK(has("content/regen/scripts/regen.ts", IdeGitChange::Modified));
        CHECK(has("notes.md", IdeGitChange::Untracked));
        CHECK(has("icon.png", IdeGitChange::Untracked));
        // 하위 폴더를 프로젝트로 — 경로는 그 폴더 기준, 밖의 파일은 없다
        st = readIdeGitStatus(repo.root / "content" / "regen", run);
        REQUIRE(st.repo);
        CHECK(has("scripts/regen.ts", IdeGitChange::Modified));
        CHECK_FALSE(std::ranges::any_of(st.entries, [](const IdeGitEntry& e) { return e.path == "notes.md"; }));
        // 저장소 밖
        TempProject plain(false);
        CHECK_FALSE(readIdeGitStatus(plain.root, run).repo);
    }

    TEST_CASE("ide git write (ADR-0239): stage · stage 취소 · commit 인자, 다른 스레드에서 → 출력 · 다시 읽기, Git 메뉴 켜짐") {
        using namespace ide::services;
        using namespace std::string_literals;
        CHECK(ideGitAddArgs("D:/p", {"a.ts", "-x.md"}) == std::vector<std::string>{"git", "-C", "D:/p", "add", "--", "a.ts", "-x.md"});
        CHECK(ideGitUnstageArgs("D:/p", {"a.ts"}) == std::vector<std::string>{"git", "-C", "D:/p", "restore", "--staged", "--", "a.ts"});
        CHECK(ideGitCommitArgs("D:/p", "고침 \"따옴표\"") == std::vector<std::string>{"git", "-C", "D:/p", "commit", "-m", "고침 \"따옴표\""});
        TempProject tp;
        Rig r;
        std::mutex mutex;
        std::vector<std::vector<std::string>> writes;
        std::string answer = "# branch.head main\0"s "1 .M N... 100644 100644 100644 a b notes.md\0? icon.png\0"s;
        r.ws->setGitRunner([&](const std::vector<std::string>& argv) -> Expected<IdeProcessOutput> {
            const std::lock_guard lock(mutex);
            if (argv[3] == "rev-parse") {
                return IdeProcessOutput{0, "\n"};
            }
            if (argv[3] == "status") {
                return IdeProcessOutput{0, answer};
            }
            writes.push_back(argv);
            if (argv[3] == "commit") {
                return IdeProcessOutput{0, "[main abc1234] 첫 커밋\n 1 file changed\n"};
            }
            return IdeProcessOutput{0, ""};
        });
        REQUIRE(r.ws->openProject(tp.root));
        r.ws->waitGit();
        r.frame();
        const auto gitItem = [&r](std::string_view label) -> std::optional<bool> {
            for (const auto& m : r.ws->menus()) {
                if (m.label != "Git") {
                    continue;
                }
                for (const gui::MenuItem& i : m.items) {
                    if (i.label == label) {
                        return i.enabled;
                    }
                }
            }
            return std::nullopt;
        };
        CHECK(gitItem("모두 스테이지") == std::optional<bool>(true));
        CHECK(gitItem("커밋…") == std::optional<bool>(false)); // 스테이지한 것이 없다
        // stage — 다른 스레드, 끝나면 다시 읽는다
        REQUIRE(r.ws->gitStage({"notes.md"}));
        CHECK_FALSE(r.ws->gitStage({"icon.png"})); // 앞 일이 돈다 — 거절
        {
            const std::lock_guard lock(mutex);
            answer = "# branch.head main\0"s "1 M. N... 100644 100644 100644 a b notes.md\0? icon.png\0"s;
        }
        r.ws->waitGit();
        r.frame();
        REQUIRE(writes.size() == 1);
        CHECK(writes[0] == ideGitAddArgs(tp.root, {"notes.md"}));
        CHECK(r.ws->git().entries[1].index == 'M');
        CHECK(r.ws->changes().rows()[1].detail == "고침 · 스테이지");
        CHECK(gitItem("커밋…") == std::optional<bool>(true));
        // commit — 출력에 결과
        REQUIRE(r.ws->gitCommit("첫 커밋"));
        r.ws->waitGit();
        REQUIRE(writes.size() == 2);
        CHECK(writes[1] == ideGitCommitArgs(tp.root, "첫 커밋"));
        CHECK(std::ranges::any_of(r.ws->output().rows(), [](const ide::gui::IdeRow& row) { return row.text.starts_with("Git commit: 됐다 — [main abc1234]"); }));
        // stage 취소
        REQUIRE(r.ws->gitUnstage({"notes.md"}));
        r.ws->waitGit();
        CHECK(writes.back() == ideGitUnstageArgs(tp.root, {"notes.md"}));
        // 저장소가 아니면 하지 않는다
        TempProject plain(false);
        Rig q;
        q.ws->setGitRunner([](const std::vector<std::string>&) -> Expected<IdeProcessOutput> { return IdeProcessOutput{128, "fatal"}; });
        REQUIRE(q.ws->openProject(plain.root));
        q.ws->waitGit();
        CHECK_FALSE(q.ws->gitStage({"notes.md"}));
    }

    TEST_CASE("ide terminal (ADR-0239): 프로젝트 폴더에서 셸 명령 — 출력 줄 · 끝 · 돌면 거절 · 중지 · Enter 로 명령 칸 · Ctrl+`") {
        using namespace ide::services;
        TempProject tp;
        FakeLauncher fake; // 작업 공간보다 오래 (끝날 때 남은 프로세스를 이 런처로 끝낸다)
        Rig r;
        r.ws->setRunner(&fake, {});
        CHECK_FALSE(r.ws->runTerminal("dir")); // 프로젝트 없음
        REQUIRE(r.ws->openProject(tp.root));
        REQUIRE(r.ws->runTerminal("git status"));
        REQUIRE(fake.launched.size() == 1);
        const auto& spec = fake.launched[0];
        CHECK(spec.argv == ideShellArgs("git status"));
        CHECK(spec.cwd == tp.root);
        CHECK(spec.label == "터미널");
        CHECK(r.ws->terminalRunning());
        CHECK_FALSE(r.ws->runTerminal("dir")); // 돌고 있다
        // 출력 — 로그 파일의 끝난 줄
        std::ofstream(spec.log, std::ios::binary) << "첫 줄\n둘째 줄\n";
        r.frame();
        const auto texts = [&r] {
            std::vector<std::string> out;
            for (const ide::gui::IdeRow& row : r.ws->terminal().rows()) {
                out.push_back(row.text);
            }
            return out;
        };
        auto rows = texts();
        REQUIRE(rows.size() >= 4);
        CHECK(rows[0] == "> git status");
        CHECK(rows[1] == "앞 명령이 아직 돈다 — 터미널: 중지 뒤에");
        CHECK(rows[2] == "첫 줄");
        CHECK(rows[3] == "둘째 줄");
        // 끝
        fake.exits[1] = 0;
        r.frame();
        rows = texts();
        CHECK(rows.back().starts_with("터미널 끝남 (종료 코드 0)"));
        CHECK_FALSE(r.ws->terminalRunning());
        // 다시 · 중지
        REQUIRE(r.ws->runTerminal("ping -t localhost"));
        r.ws->stopTerminal();
        CHECK(fake.stopped == std::vector<u32>{2});
        CHECK(texts().back() == "중지했다");
        // Ctrl+` — 터미널 패널의 명령 칸 → 치고 Enter
        r.frame();
        r.ctrl(Key::Grave);
        CHECK(r.ws->dock().focusedPane() == IdeWorkspace::kTerminal);
        r.type(U"echo hi");
        r.key(Key::Enter);
        REQUIRE(fake.launched.size() == 3);
        CHECK(fake.launched[2].argv == ideShellArgs("echo hi"));
        // 같은 창의 로그는 한 폴더, 다른 IDE 창 (작업 공간) 은 다른 폴더 (PR #1 리뷰 — terminal-1.log 를 서로 비우지 않게)
        CHECK(fake.launched[2].log.parent_path() == fake.launched[0].log.parent_path()); // spec 은 쓰지 않는다 — 더한 뒤 벡터가 옮겼을 수 있다
        FakeLauncher fake2;
        Rig r2;
        r2.ws->setRunner(&fake2, {});
        REQUIRE(r2.ws->openProject(tp.root));
        REQUIRE(r2.ws->runTerminal("echo other"));
        REQUIRE(fake2.launched.size() == 1);
        CHECK(fake2.launched[0].log.filename() == fake.launched[0].log.filename()); // 둘 다 terminal-1.log
        CHECK(fake2.launched[0].log.parent_path() != fake.launched[0].log.parent_path());
    }

    TEST_CASE("ide terminal (ADR-0239): 진짜 셸 — 프로젝트 폴더 · 한글 출력 (UTF-8) · 종료 코드") {
        struct RealLauncher final : editor::services::IProcessLauncher {
            std::vector<std::unique_ptr<proc::ChildProcess>> children;
            Expected<u32> launch(const editor::services::TestLaunch& spec) override {
                auto c = proc::spawnProcess(spec.argv, {spec.cwd, spec.log});
                if (!c) {
                    return std::unexpected(c.error());
                }
                children.push_back(std::move(*c));
                return static_cast<u32>(children.size());
            }
            std::optional<int> exitCode(u32 h) override { return children[h - 1]->poll(); }
            void stop(u32 h) override { children[h - 1]->terminate(); }
        };
        TempProject tp;
        std::ofstream(tp.root / fs::path(u8"marker-한글.txt"), std::ios::binary) << "x"; // 한글 이름 (UTF-8 → 넓은 글자)
        RealLauncher real;
        Rig r;
        r.ws->setRunner(&real, {});
        REQUIRE(r.ws->openProject(tp.root));
#if defined(_WIN32)
        REQUIRE(r.ws->runTerminal("Get-ChildItem -Name marker*; Write-Output '안녕'; exit 3"));
#else
        REQUIRE(r.ws->runTerminal("ls marker*; echo 안녕; exit 3"));
#endif
        for (int i = 0; i < 600 && r.ws->terminalRunning(); ++i) { // 6 초까지 (PowerShell 시작)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            r.frame();
        }
        r.frame();
        std::vector<std::string> rows;
        for (const ide::gui::IdeRow& row : r.ws->terminal().rows()) {
            rows.push_back(row.text);
        }
        CAPTURE(rows.size());
        CHECK(std::ranges::find(rows, "marker-한글.txt") != rows.end()); // 프로젝트 폴더에서 · 한글 파일 이름
        CHECK(std::ranges::find(rows, "안녕") != rows.end());
        CHECK(std::ranges::any_of(rows, [](const std::string& t) { return t.starts_with("터미널 끝남 (종료 코드 3)"); }));
    }

} // TEST_SUITE

