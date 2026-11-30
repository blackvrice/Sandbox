// SandboxIDE (ADR-0217) — IDE 서비스 (파일 형식 · 프로젝트 · 경로 검사 · 문서 저장) 와 IDE 작업 공간 (헤드리스 — 창 · GPU 없이 어림 글자
// 측정으로 도킹 · 메뉴 · 탐색기 · 편집기 · 저장 · 단축키).

#include <doctest/doctest.h>

#include <filesystem>
#include <format>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "ide/gui/IdeWorkspace.hpp"
#include "ide/services/IdeProject.hpp"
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
        CHECK(ideFileType("a/b/regen.ts") == IdeFileType::SandboxScript);
        CHECK(ideFileType("pack.JSON") == IdeFileType::Json);
        CHECK(ideFileType("x.yml") == IdeFileType::Yaml);
        CHECK(ideFileType("README.md") == IdeFileType::Markdown);
        CHECK(ideFileType("hud.gxml") == IdeFileType::Gxml);
        CHECK(ideFileType("hud.gcss") == IdeFileType::Gcss);
        CHECK(ideFileType("LICENSE") == IdeFileType::Text);
        CHECK(ideFileType("icon.png") == IdeFileType::Binary);
        CHECK(ideFileTypeName(IdeFileType::SandboxScript) == "SandboxScript");
        const auto ts = ideSupport(IdeFileType::SandboxScript);
        CHECK(ts.edit);
        CHECK(ts.syntax);
        CHECK(ts.semantic); // 검사기의 진단 (팩 스크립트 — ADR-0218)
        CHECK_FALSE(ideSupport(IdeFileType::Json).semantic);
        CHECK(ideSupport(IdeFileType::Json).validate);
        CHECK_FALSE(ideSupport(IdeFileType::Yaml).syntax);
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
        CHECK(docs.type(*id) == IdeFileType::SandboxScript);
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
        CHECK(r.ws->title() == "SandboxIDE");
        const auto& menus = r.ws->menus();
        REQUIRE(menus.size() == 5);
        CHECK(menus[0].label == "파일");
        CHECK(menus[3].label == "빌드");
        CHECK(std::ranges::none_of(menus[3].items, [](const gui::MenuItem& m) { return m.enabled; })); // [계획] — 꺼짐
        CHECK(r.ws->statusBar().left().find("프로젝트 없음") != std::string::npos);
        REQUIRE(r.ws->editor().tabs().size() == 1);
        CHECK(r.ws->editor().tabs()[0].title == "시작");
        CHECK(r.ws->editor().editor().readOnly());
        CHECK(r.ws->editor().editor().text().find("--project") != std::string::npos);
        CHECK(r.ws->explorer().rows().empty());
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
        CHECK(r.ws->explorer().header().find("Sandbox 프로젝트") != std::string::npos);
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
        CHECK(r.ws->statusBar().right().find("SandboxScript") != std::string::npos);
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

} // TEST_SUITE
