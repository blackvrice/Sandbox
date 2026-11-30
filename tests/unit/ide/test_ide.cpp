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
        CHECK_FALSE(ts.semantic); // IDE-P7 전까지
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

} // TEST_SUITE
