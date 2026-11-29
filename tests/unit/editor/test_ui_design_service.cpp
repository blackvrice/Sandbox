// Game UI Designer 모델 (v0.10 ST-06-4 조각 1 — editor/services/UiDesignService, ADR-0145): UI 문서 (samples/tictactoe
// 의 hud.json 복사본) 를 DocumentService 로 열어 — 목록 (앞 순서 · 깊이 · 표시 이름), 편집하지 않은 저장은 바이트
// 그대로, 속성 고치기 · 되돌리기 · 다시, 요소 라이브러리의 기본값이 모두 검사를 통과, 자식을 못 받는 요소 · 모르는 요소
// 거절, 옮기기 · 지우기 (root 거절), 자리 (앵커 · 오프셋) → 미리보기 사각형, 오류 있는 문서는 저장 거절 (파일 그대로) ·
// 배치 없음, 깨진 JSON.
#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <random>
#include <string>
#include <vector>

#include "editor/services/DocumentService.hpp"
#include "editor/services/UiDesignService.hpp"
#include "editor/services/UndoService.hpp"
#include "foundation/io/FileIo.hpp"

using namespace sbx;
using namespace sbx::editor::services;
namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;

namespace {

struct TempDir {
    fs::path path;
    explicit TempDir(std::string_view name) {
        path = fs::temp_directory_path() / std::format("sbx_uidesign_{}_{:08x}", name, std::random_device{}());
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

fs::path copyHud(const TempDir& t) {
    const fs::path to = t.path / "presentation" / "ui" / "hud.json";
    fs::create_directories(to.parent_path());
    fs::copy_file(fs::path(SBX_SAMPLES_DIR) / "tictactoe" / "content" / "ttt" / "presentation" / "ui" / "hud.json", to);
    return to;
}

bool hasError(const std::vector<ui::UiIssue>& issues) {
    return std::ranges::any_of(issues, [](const ui::UiIssue& i) { return i.severity == ui::UiIssue::Severity::Error; });
}

} // namespace

TEST_SUITE("editor") {
    TEST_CASE("ui designer (v0.10 ST-06-4): 목록 · 편집하지 않은 저장은 바이트 그대로 · 고치기 · 되돌리기 · 다시") {
        TempDir t("edit");
        const fs::path file = copyHud(t);
        const std::string original = *io::readFile(file);
        UndoService undo;
        DocumentService docs(&undo);
        UiDesignService design(docs);
        REQUIRE(design.open(file).has_value());
        REQUIRE(design.isOpen());
        const auto& nodes = design.nodes();
        REQUIRE(nodes.size() == 14); // board · title · row 셋 · 버튼 아홉
        CHECK(nodes[0].path.empty());
        CHECK(nodes[0].kind == "panel");
        CHECK(nodes[0].id == "board");
        CHECK(nodes[1].label == "text #title '틱택토 — 칸을 눌러 X 를 둔다'");
        CHECK(nodes[2].path == UiNodePath{1});
        CHECK(nodes[3].path == UiNodePath{1, 0});
        CHECK(nodes[3].depth == 2);
        CHECK(nodes[3].label == "button #c0 '{0}'");
        CHECK(design.issues().empty());
        CHECK(design.parseError().empty());

        // 편집하지 않은 저장 — 손으로 맞춘 배치 그대로
        REQUIRE(design.save().has_value());
        CHECK(*io::readFile(file) == original);

        // 속성 하나 = 되돌리기 한 칸
        REQUIRE(design.setProperty({1, 0}, "text", "X?").has_value());
        CHECK((*design.node({1, 0}))["text"] == "X?");
        CHECK(docs.dirty(*design.document()));
        CHECK(design.nodes()[3].label == "button #c0 'X?'");
        REQUIRE(undo.undo());
        CHECK((*design.node({1, 0}))["text"] == "{0}");
        REQUIRE(undo.redo());
        CHECK((*design.node({1, 0}))["text"] == "X?");
        REQUIRE(design.removeProperty({1, 0}, "size").has_value());
        CHECK_FALSE(design.node({1, 0})->contains("size"));
        CHECK_FALSE(design.removeProperty({1, 0}, "kind").has_value());
        CHECK_FALSE(design.setProperty({1, 0}, "children", Json::array()).has_value());
        CHECK_FALSE(design.setProperty({9}, "text", "x").has_value()); // 없는 노드

        // 저장한 것을 다시 읽으면 같은 값 (키 차례 그대로 — 들여쓰기 2)
        REQUIRE(design.save().has_value());
        const Json saved = Json::parse(*io::readFile(file));
        CHECK(saved["root"]["children"][1]["children"][0]["text"] == "X?");
        CHECK(saved.begin().key() == "id");
        CHECK_FALSE(docs.dirty(*design.document()));
    }

    TEST_CASE("ui designer (v0.10 ST-06-4): 요소 라이브러리 기본값은 검사를 통과 · 자식 규칙 · 옮기기 · 지우기 · id 가 "
              "겹치지 않는다") {
        TempDir t("library");
        const fs::path file = copyHud(t);
        DocumentService docs;
        UiDesignService design(docs);
        REQUIRE(design.open(file).has_value());
        const auto panel = design.addChild({}, "panel");
        REQUIRE(panel.has_value());
        CHECK(*panel == UiNodePath{4});
        CHECK((*design.node(*panel))["id"] == "panel1");
        for (const std::string_view kind : kUiLibrary) {
            CAPTURE(kind);
            const auto made = design.addChild(*panel, kind);
            REQUIRE_MESSAGE(made.has_value(), made.error().describe());
            CHECK((*design.node(*made))["kind"] == std::string(kind));
            for (const ui::UiIssue& i : design.issues()) {
                CAPTURE(i.rule);
                CAPTURE(i.pointer);
                CAPTURE(i.message);
                CHECK(i.severity != ui::UiIssue::Severity::Error);
            }
        }
        CHECK((*design.node({4, 0}))["id"] == "panel2"); // panel1 이 있으니 다음
        // 자식을 못 받는 요소 · 모르는 요소
        CHECK_FALSE(design.addChild({1, 0}, "text").has_value()); // button
        CHECK_FALSE(design.addChild(*panel, "window").has_value());
        // 옮기기 — 끝을 넘으면 끝, root 는 옮기지 않는다
        const auto moved = design.move({1}, 10);
        REQUIRE(moved.has_value());
        CHECK(*moved == UiNodePath{4});
        CHECK((*design.node({4}))["id"] == "row0");
        CHECK((*design.node({3}))["id"] == "panel1");
        CHECK(*design.move({4}, 0) == UiNodePath{4});
        CHECK_FALSE(design.move({}, 1).has_value());
        // 지우기
        REQUIRE(design.remove({4}).has_value());
        // root · title · row 둘 · 버튼 여섯 · panel1 · 라이브러리 열셋 · list 의 항목 틀 하나 · tabs 의 판 둘
        CHECK(design.nodes().size() == 1 + 1 + 2 + 6 + 1 + 13 + 1 + 2);
        CHECK_FALSE(design.remove({}).has_value());
        // list 의 항목 틀 (item — 자식 0) 은 목록에 보이지만 지우거나 옮기지 않는다
        const auto list = std::ranges::find(design.nodes(), std::string("list"), &UiDesignNode::kind);
        REQUIRE(list != design.nodes().end());
        UiNodePath item = list->path;
        item.push_back(0);
        CHECK((*design.node(item))["text"] == "항목");
        REQUIRE(design.setProperty(item, "text", "줄").has_value());
        CHECK_FALSE(design.remove(item).has_value());
        CHECK_FALSE(design.move(item, 1).has_value());
        CHECK(design.save().has_value());
    }

    TEST_CASE(
        "ui designer (v0.10 ST-06-4): 자리 → 미리보기 사각형 · 배율, 오류 있는 문서는 저장 거절 · 배치 없음, 깨진 "
        "JSON") {
        TempDir t("layout");
        const fs::path file = copyHud(t);
        const std::string original = *io::readFile(file);
        UndoService undo;
        DocumentService docs(&undo);
        UiDesignService design(docs);
        REQUIRE(design.open(file).has_value());
        // 판 (root) 을 오른쪽 위 모서리에 — 오른쪽 끝에서 110 · 위에서 10, 크기 100 × 30 (쌓기 안의 자식은 앵커가
        // 아니라 쌓기를 따른다 — 자리는 root · 쌓지 않는 panel 의 자식에 쓴다)
        REQUIRE(design.setPlacement({}, {1, 0}, {1, 0}, {-110, 10, -10, 40}).has_value());
        const Json board = *design.node({});
        CHECK(board["anchor"]["min"] == Json::array({1, 0}));
        CHECK(board["offset"] == Json::array({-110, 10, -10, 40}));
        const auto rects = design.layout(800, 600, 1.0f);
        REQUIRE_FALSE(rects.empty());
        CHECK(rects[0].path.empty()); // root 먼저
        CHECK(rects[0].rect == ui::UiRect{690, 10, 100, 30});
        CHECK(rects[0].depth == 0);
        const auto big = design.layout(800, 600, 2.0f);
        REQUIRE_FALSE(big.empty());
        CHECK(big[0].rect == ui::UiRect{580, 20, 200, 60}); // 오프셋에 배율
        // 버튼 아홉 — 사각형마다 경로
        CHECK(std::ranges::count_if(rects, [](const UiDesignRect& r) { return r.path.size() == 2; }) == 9);

        // 모르는 요소 — 검사 오류, 저장 거절 (파일 그대로), 배치 없음
        REQUIRE(design.setProperty({0}, "kind", "window").has_value());
        CHECK(hasError(design.issues()));
        CHECK(design.layout(800, 600, 1.0f).empty());
        const auto refused = design.save();
        REQUIRE_FALSE(refused.has_value());
        CHECK(refused.error().code == ErrorCode::ValidationFailed);
        CHECK(refused.error().message.find("U3") != std::string::npos);
        CHECK(*io::readFile(file) == original);
        REQUIRE(undo.undo());
        CHECK_FALSE(hasError(design.issues()));

        // 깨진 JSON (글 편집기에서 고치다 만 것) — 목록이 비고 이유, 편집은 거절
        REQUIRE(docs.setText(*design.document(), "{ \"id\": ").has_value());
        CHECK(design.nodes().empty());
        CHECK_FALSE(design.parseError().empty());
        CHECK_FALSE(design.setProperty({}, "text", "x").has_value());
        CHECK(design.layout(800, 600, 1.0f).empty());
        REQUIRE(undo.undo());
        CHECK(design.nodes().size() == 14);
    }
    TEST_CASE("ui designer (UI-R6-02, ADR-0196): 예제 · 콘텐츠의 UI 문서 전부 — 다시 쓰고 · 옮겼다 되돌려도 같은 문서 (데이터를 잃지 않는다)") {
        // 형식을 바꾸지 않으므로 (ADR-0196) 변환기 대신 — 디자이너 (UiDesignService) 가 문서를 다시 쓴 글을 다시 읽으면 같은 문서
        std::vector<fs::path> files;
        for (const fs::path& base : {fs::path(SBX_SAMPLES_DIR), fs::path(SBX_CONTENT_DIR)}) {
            std::error_code ec;
            for (auto it = fs::recursive_directory_iterator(base, ec); !ec && it != fs::recursive_directory_iterator();
                 it.increment(ec)) {
                const fs::path& f = it->path();
                if (it->is_regular_file() && f.extension() == ".json" && f.stem() != "styles" &&
                    f.parent_path().filename() == "ui" && f.parent_path().parent_path().filename() == "presentation") {
                    files.push_back(f);
                }
            }
        }
        std::ranges::sort(files);
        REQUIRE(files.size() >= 4); // 예제 campfire · omok · rabbit_guard · tictactoe
        const auto summary = [](const ui::UiParseResult& r) {
            std::vector<std::string> out;
            for (const ui::UiIssue& i : r.issues) {
                out.push_back(std::format("{} {} {}", i.rule, i.pointer, i.message));
            }
            return out;
        };
        usize reformatted = 0; // 다시 쓴 글이 원래 바이트와 다른 문서 수 (시험이 실제로 다시 쓴 글을 읽었다)
        for (const fs::path& src : files) {
            CAPTURE(src.generic_string());
            TempDir t("roundtrip");
            const fs::path file = t.path / "presentation" / "ui" / src.filename();
            fs::create_directories(file.parent_path());
            fs::copy_file(src, file);
            const std::string original = *io::readFile(file);
            const std::string stem = src.stem().string();
            const ui::UiParseResult before = ui::parseUiDocument(stem, original, {});
            REQUIRE(before.document);
            CHECK(before.ok()); // 예제 문서는 형식 오류가 없다 (콘텐츠 표 없는 검사)

            UndoService undo;
            DocumentService docs(&undo);
            UiDesignService design(docs);
            REQUIRE(design.open(file));
            CHECK(design.nodes().size() == before.document->nodeCount);
            // 편집하지 않은 저장 = 바이트 그대로
            REQUIRE(design.save(true));
            CHECK(*io::readFile(file) == original);

            // 다시 쓰기 (뿌리를 같은 값으로 — 문서 전체가 디자이너의 글이 된다) · 첫 자식을 옮겼다 되돌리기
            const std::optional<Json> rootNode = design.node({});
            REQUIRE(rootNode);
            REQUIRE(design.setNode({}, *rootNode));
            if (rootNode->contains("children") && (*rootNode)["children"].size() >= 2) {
                const auto moved = design.move({0}, 1);
                REQUIRE(moved);
                CHECK(*moved == UiNodePath{1});
                REQUIRE(design.move(*moved, -1));
            }
            REQUIRE(design.save(true));
            const std::string rewritten = *io::readFile(file);
            // 같은 문서: JSON 값이 같고 (키 차례 · 공백만 다를 수 있다), 다시 읽은 모델 · 검사 결과가 같다
            CHECK(Json::parse(rewritten) == Json::parse(original));
            reformatted += rewritten != original ? 1 : 0;
            const ui::UiParseResult after = ui::parseUiDocument(stem, rewritten, {});
            REQUIRE(after.document);
            CHECK(after.document->id == before.document->id);
            CHECK(after.document->layer == before.document->layer);
            CHECK(after.document->visible == before.document->visible);
            CHECK(after.document->nodeCount == before.document->nodeCount);
            CHECK(summary(after) == summary(before));
            // 같은 배치 (미리보기 — ui/ 배치 엔진)
            const auto layoutOf = [](UiDesignService& d) {
                std::vector<std::string> out;
                for (const UiDesignRect& r : d.layout(1280, 720, 1.0f)) {
                    out.push_back(std::format("{} {} {} {} {}", r.path.size(), r.rect.x, r.rect.y, r.rect.w, r.rect.h));
                }
                return out;
            };
            const std::vector<std::string> rewrittenLayout = layoutOf(design);
            CHECK_FALSE(rewrittenLayout.empty());
            // 되돌리기 끝까지 = 원래 글
            while (undo.undo()) {
            }
            CHECK(docs.text(*design.document()) == original);
            CHECK(layoutOf(design) == rewrittenLayout);
        }
        CHECK(reformatted > 0);
    }

    TEST_CASE("ui designer (UI-R6-04): 이벤트 · 바인딩 편집 — 모양을 맞춰 쓰고, 틀린 것은 거절 (문서 그대로), 대상 후보") {
        TempDir t("events");
        const fs::path file = copyHud(t);
        UndoService undo;
        DocumentService docs(&undo);
        UiDesignService design(docs);
        REQUIRE(design.open(file).has_value());
        CHECK(uiEventName("button") == "click");
        CHECK(uiEventName("slider") == "change");
        CHECK(uiEventName("text").empty());

        // 버튼 c0 — signal ttt.place 값 0, 인자 하나 (var:ttt.c0)
        const UiNodePath c0{1, 0};
        UiEventSpec e = uiEventOf(*design.node(c0));
        CHECK(e.kind == UiEventSpec::Kind::Signal);
        CHECK(e.target == "ttt.place");
        CHECK(e.value == 0);
        std::vector<UiBindingSlot> slots = uiBindingSlots(*design.node(c0));
        REQUIRE(slots.size() == 3); // args/0 · 끝 다음 args/1 · disabled
        CHECK(slots[0].key == "args/0");
        CHECK(slots[0].present);
        CHECK(slots[0].current == R"({"bind":"var:ttt.c0"})");
        CHECK(slots[1].key == "args/1");
        CHECK_FALSE(slots[1].present);
        CHECK(slots[2].key == "disabled");
        CHECK(uiBindingOf(*design.node(c0), "args/0") == UiBindingSpec{UiBindSource::Var, "ttt.c0"});

        // 이벤트 — ui hide (대상 후보 = 이 문서의 노드) · game · 없음
        const std::vector<std::string> targets = design.targetCandidates();
        REQUIRE(targets.size() == 14);
        CHECK(targets[0] == "ttt.hud.board");
        CHECK(targets[1] == "ttt.hud.title");
        CHECK(design.themeCandidates() == std::vector<std::string>{"none"}); // styles.json 없음
        REQUIRE(design.setEvent(c0, {UiEventSpec::Kind::Ui, " ttt.hud.title ", "hide", std::nullopt}).has_value());
        CHECK((*design.node(c0))["on"] == Json{{"click", {{"ui", "hide"}, {"target", "ttt.hud.title"}}}});
        CHECK_FALSE(hasError(design.issues()));
        REQUIRE(design.setEvent(c0, {UiEventSpec::Kind::Game, "", "restart", std::nullopt}).has_value());
        CHECK((*design.node(c0))["on"] == Json{{"click", {{"game", "restart"}}}});
        CHECK(uiEventOf(*design.node(c0)).op == "restart");
        // 틀린 것 — 빈 대상 · 모르는 op · 이벤트 없는 요소: 문서 그대로
        const std::string before = docs.text(*design.document());
        CHECK_FALSE(design.setEvent(c0, {UiEventSpec::Kind::Action, "  ", "", std::nullopt}).has_value());
        CHECK_FALSE(design.setEvent(c0, {UiEventSpec::Kind::Ui, "ttt.hud.title", "blink", std::nullopt}).has_value());
        CHECK_FALSE(design.setEvent({0}, {UiEventSpec::Kind::Signal, "ttt.place", "", std::nullopt}).has_value());
        CHECK(docs.text(*design.document()) == before);
        REQUIRE(design.setEvent(c0, {}).has_value()); // 없음 = on 빼기
        CHECK_FALSE(design.node(c0)->contains("on"));
        const std::string noEvent = docs.text(*design.document());
        REQUIRE(design.setEvent(c0, {}).has_value()); // 이미 없음 — 바꾸지 않는다
        CHECK(docs.text(*design.document()) == noEvent);

        // 바인딩 — 인자 더하기 (끝 다음 칸) · 고정 수 · 틀린 식 거절 · disabled true · 빼기 (뒤가 당겨진다)
        REQUIRE(design.setBinding(c0, "args/1", {UiBindSource::Session, "tick"}).has_value());
        CHECK((*design.node(c0))["args"] == Json::array({Json{{"bind", "var:ttt.c0"}}, Json{{"bind", "session:tick"}}}));
        CHECK(uiBindingSlots(*design.node(c0)).size() == 4); // args/0 · 1 · 2 · disabled
        REQUIRE(design.setBinding(c0, "args/0", {UiBindSource::Fixed, "3"}).has_value());
        CHECK((*design.node(c0))["args"][0] == 3);
        CHECK(uiBindingOf(*design.node(c0), "args/0") == UiBindingSpec{UiBindSource::Fixed, "3"});
        const std::string bound = docs.text(*design.document());
        const auto badExpr = design.setBinding(c0, "args/0", {UiBindSource::Session, "weather"});
        REQUIRE_FALSE(badExpr.has_value());
        CHECK(badExpr.error().message.find("session:") != std::string::npos);
        CHECK_FALSE(design.setBinding(c0, "args/0", {UiBindSource::Fixed, "셋"}).has_value());
        CHECK_FALSE(design.setBinding(c0, "items", {UiBindSource::Var, "x"}).has_value()); // 버튼의 칸이 아니다
        CHECK(docs.text(*design.document()) == bound);
        REQUIRE(design.setBinding(c0, "disabled", {UiBindSource::Fixed, "true"}).has_value());
        CHECK((*design.node(c0))["disabled"] == true);
        CHECK_FALSE(hasError(design.issues()));
        REQUIRE(design.removeBinding(c0, "args/0").has_value());
        CHECK((*design.node(c0))["args"] == Json::array({Json{{"bind", "session:tick"}}}));
        REQUIRE(design.removeBinding(c0, "args/0").has_value());
        CHECK_FALSE(design.node(c0)->contains("args")); // 비면 args 를 뺀다
        REQUIRE(design.removeBinding(c0, "disabled").has_value());
        CHECK_FALSE(design.node(c0)->contains("disabled"));

        // 입력 컨트롤 — value 는 var: 만 (빼지 못함), change 는 signal 만 (값 없음)
        const auto box = design.addChild({}, "checkbox");
        REQUIRE(box.has_value());
        slots = uiBindingSlots(*design.node(*box));
        REQUIRE(slots.size() == 2);
        CHECK(slots[0].key == "value");
        CHECK((slots[0].required && slots[0].bindOnly && slots[0].varOnly));
        CHECK_FALSE(design.setBinding(*box, "value", {UiBindSource::Session, "tick"}).has_value());
        CHECK_FALSE(design.setBinding(*box, "value", {UiBindSource::Fixed, "1"}).has_value());
        CHECK_FALSE(design.removeBinding(*box, "value").has_value());
        REQUIRE(design.setBinding(*box, "value", {UiBindSource::Var, "ttt.sound"}).has_value());
        CHECK((*design.node(*box))["value"] == Json{{"bind", "var:ttt.sound"}});
        CHECK_FALSE(design.setEvent(*box, {UiEventSpec::Kind::Action, "ttt.go", "", std::nullopt}).has_value());
        CHECK_FALSE(design.setEvent(*box, {UiEventSpec::Kind::Signal, "ttt.place", "", 1}).has_value());
        REQUIRE(design.setEvent(*box, {UiEventSpec::Kind::Signal, "ttt.place", "", std::nullopt}).has_value());
        CHECK((*design.node(*box))["on"] == Json{{"change", {{"signal", "ttt.place"}}}});
        CHECK_FALSE(hasError(design.issues()));

        // progress — value (꼭) · max (component 바인딩)
        const auto bar = design.addChild({}, "progress");
        REQUIRE(bar.has_value());
        REQUIRE(design.setBinding(*bar, "max", {UiBindSource::Component, "life.energy.max@owned"}).has_value());
        CHECK((*design.node(*bar))["max"] == Json{{"bind", "component:life.energy.max@owned"}});
        CHECK(uiBindingOf(*design.node(*bar), "max") == UiBindingSpec{UiBindSource::Component, "life.energy.max@owned"});
        CHECK_FALSE(design.removeBinding(*bar, "value").has_value());
        CHECK_FALSE(hasError(design.issues()));
        REQUIRE(design.save().has_value());
    }

    TEST_CASE("ui designer (UI-R6-04): 테마 후보 — 문서 옆 styles.json 의 themes 와 none") {
        TempDir t("themes");
        const fs::path dir = t.path / "presentation" / "ui";
        fs::create_directories(dir);
        const fs::path src = fs::path(SBX_SAMPLES_DIR) / "rabbit_guard" / "content" / "ecosystem" / "presentation" / "ui";
        fs::copy_file(src / "hud.json", dir / "hud.json");
        fs::copy_file(src / "styles.json", dir / "styles.json");
        UndoService undo;
        DocumentService docs(&undo);
        UiDesignService design(docs);
        REQUIRE(design.open(dir / "hud.json").has_value());
        CHECK(design.themeCandidates() == std::vector<std::string>{"eco.night", "none"});
        // 버튼 help-toggle — ui toggle eco.hud.help
        const UiEventSpec e = uiEventOf(*design.node({5}));
        CHECK(e.kind == UiEventSpec::Kind::Ui);
        CHECK(e.op == "toggle");
        CHECK(e.target == "eco.hud.help");
        REQUIRE(design.setEvent({5}, {UiEventSpec::Kind::Ui, "eco.night", "theme", std::nullopt}).has_value());
        CHECK_FALSE(hasError(design.issues()));
    }

    TEST_CASE("ui designer (UI-R6-04): 스타일 편집 — 문서 옆 styles.json 을 같은 되돌리기로, 칸 하나씩 (틀리면 거절), 미리보기 표가 따라옴, 저장은 둘 다") {
        TempDir t("styles");
        const fs::path dir = t.path / "presentation" / "ui";
        fs::create_directories(dir);
        const fs::path src = fs::path(SBX_SAMPLES_DIR) / "rabbit_guard" / "content" / "ecosystem" / "presentation" / "ui";
        fs::copy_file(src / "hud.json", dir / "hud.json");
        fs::copy_file(src / "styles.json", dir / "styles.json");
        const std::string hudOriginal = *io::readFile(dir / "hud.json");
        UndoService undo;
        DocumentService docs(&undo);
        UiDesignService design(docs);
        REQUIRE(design.open(dir / "hud.json").has_value());
        REQUIRE(design.stylesDocument().has_value());
        CHECK(design.packId() == "eco");
        CHECK(design.styleNames() == std::vector<std::string>{"eco.bar", "eco.meter", "eco.button"});
        CHECK((*design.style("eco.bar"))["padding"] == 4);
        CHECK(design.styles().at("eco.bar").color == std::array<u8, 4>{20, 28, 22, 200});
        CHECK(design.styleIssues().empty());

        // 칸 고치기 — 미리보기 표가 지금 글을 따른다
        REQUIRE(design.setStyleField("eco.bar", "color", Json::array({1, 2, 3, 4})).has_value());
        CHECK(design.styles().at("eco.bar").color == std::array<u8, 4>{1, 2, 3, 4});
        REQUIRE(design.setStyleField("eco.bar", "border", Json{{"color", {255, 0, 0, 255}}, {"width", 2}}).has_value());
        CHECK(design.styles().at("eco.bar").borderWidth == doctest::Approx(2.f));
        // 틀린 것 — 문서 그대로
        const std::string before = docs.text(*design.stylesDocument());
        const auto badColor = design.setStyleField("eco.bar", "color", Json::array({1, 2, 3}));
        REQUIRE_FALSE(badColor.has_value());
        CHECK(badColor.error().message.find("U1") != std::string::npos);
        CHECK_FALSE(design.setStyleField("eco.bar", "fontSize", 0).has_value());
        CHECK_FALSE(design.setStyleField("eco.bar", "shadow", 1).has_value());
        CHECK(design.setStyleField("eco.nope", "padding", 1).error().code == ErrorCode::NotFound);
        CHECK(docs.text(*design.stylesDocument()) == before);
        REQUIRE(design.removeStyleField("eco.bar", "padding").has_value());
        CHECK_FALSE(design.style("eco.bar")->contains("padding"));

        // 새 스타일 — 팩 접두, 이미 있는 이름 · 틀린 이름 거절, 되돌리기 (같은 줄)
        const auto made = design.addStyle("title");
        REQUIRE(made.has_value());
        CHECK(*made == "eco.title");
        CHECK(design.styleNames().back() == "eco.title");
        CHECK_FALSE(design.addStyle("eco.title").has_value());
        CHECK_FALSE(design.addStyle("Bad Name").has_value());
        REQUIRE(undo.undo());
        CHECK(design.styleNames().size() == 3);
        REQUIRE(undo.redo());
        REQUIRE(design.setStyleField("eco.title", "fontSize", 20).has_value());

        // 저장 — UI 문서는 그대로 (고치지 않았다), styles.json 은 고친 글
        REQUIRE(design.save().has_value());
        CHECK(*io::readFile(dir / "hud.json") == hudOriginal);
        const Json savedStyles = Json::parse(*io::readFile(dir / "styles.json"));
        CHECK(savedStyles["styles"]["eco.title"]["fontSize"] == 20);
        CHECK(savedStyles["styles"]["eco.bar"]["border"]["width"] == 2);
        CHECK(savedStyles.contains("themes")); // 다른 것은 그대로
        // 스타일 문서에 오류 — 저장 거절 (둘 다 쓰지 않는다)
        REQUIRE(docs.setText(*design.stylesDocument(), R"({"styles": {"other.x": {}}})").has_value());
        CHECK_FALSE(design.styleIssues().empty());
        const auto refused = design.save();
        REQUIRE_FALSE(refused.has_value());
        CHECK(refused.error().message.find("styles.json") != std::string::npos);
        CHECK(Json::parse(*io::readFile(dir / "styles.json"))["styles"].contains("eco.title"));
    }

    TEST_CASE("ui designer (UI-R6-04): styles.json 이 없는 팩 — 스타일 편집은 거절, 새 스타일이 표를 만든다") {
        TempDir t("nostyles");
        const fs::path file = copyHud(t);
        UndoService undo;
        DocumentService docs(&undo);
        UiDesignService design(docs);
        REQUIRE(design.open(file).has_value());
        CHECK_FALSE(design.stylesDocument().has_value());
        CHECK(design.styleNames().empty());
        CHECK(design.setStyleField("ttt.cell", "padding", 2).error().code == ErrorCode::NotFound);
        const auto made = design.addStyle("cell");
        REQUIRE(made.has_value());
        CHECK(*made == "ttt.cell");
        CHECK(fs::is_regular_file(file.parent_path() / "styles.json"));
        CHECK(design.styleNames() == std::vector<std::string>{"ttt.cell"});
        REQUIRE(design.setStyleField("ttt.cell", "padding", 2).has_value());
        REQUIRE(design.setProperty({1, 0}, "style", "ttt.cell").has_value());
        CHECK_FALSE(hasError(design.issues()));
        REQUIRE(design.save().has_value());
        CHECK(Json::parse(*io::readFile(file.parent_path() / "styles.json"))["styles"]["ttt.cell"]["padding"] == 2);
    }
}
