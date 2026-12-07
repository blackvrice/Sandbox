// 트리거 폼 (v0.2 M4-T3, ADR-0052): 표의 기본값으로 만든 노드는 모두 검사를 통과한다, 노드 id · 지우기 · 머리 줄 · 실행
// 표현 줄, 트리거 EditContent (되돌리기 한 칸), 폼 · 콘텐츠 패널 그리기 (ImGui 헤드리스).
#include <doctest/doctest.h>

#include <variant>

#include <imgui.h>

#include "FakeEditorHost.hpp"
#include "apps/client/ui/ImGuiLayer.hpp"
#include "core/content/ContentLoader.hpp"
#include "editor/ui/ContentPanel.hpp"
#include "editor/ui/TriggerForm.hpp"
#include "platform/common/HeadlessWindow.hpp"

using namespace sbx;
using namespace sbx::editor;
using content::ContentKind;
using sbx::test::FakeHost;
using sbx::test::Hand;

namespace {

const content::ContentDatabase& eco(const ecs::ComponentCatalog& catalog) {
    static const content::ContentDatabase db = [&] {
        const std::vector<std::string> ids{"eco"};
        auto r = content::loadContent(SBX_CONTENT_DIR, ids, catalog);
        REQUIRE(r.has_value());
        return std::move(*r);
    }();
    return db;
}

std::string dump(const std::vector<ContentPanelState::Issue>& issues) {
    std::string s;
    for (const auto& i : issues) {
        s += i.text + "\n";
    }
    return s;
}

} // namespace

TEST_SUITE("editor") {

    TEST_CASE("trigger form: 틀 · 모든 종류의 기본 노드가 검사를 통과한다") {
        FakeHost host;
        host.contentDb = &eco(host.cat);
        std::vector<ContentPanelState::Issue> issues;
        const ecs::Json t = triggerTemplate("eco.fresh");
        CHECK(t == contentTemplate(ContentKind::Trigger, "eco.fresh"));
        CHECK(checkContentEdit(host, ContentKind::Trigger, "eco.fresh", t.dump(2), issues));
        INFO(dump(issues));

        for (const trigger::NodeTypeSpec& spec : trigger::nodeTypes()) {
            CAPTURE(spec.type);
            ecs::Json g{{"id", "eco.probe"}, {"nodes", ecs::Json::array()}, {"links", ecs::Json::array()}};
            if (spec.category == trigger::NodeCategory::Event) {
                g["nodes"].push_back(defaultTriggerNode(spec, "e", host.contentDb, "eco"));
                g["nodes"].push_back(ecs::Json{{"id", "x"}, {"type", "effect.event"}, {"name", "eco.x"}});
                g["links"].push_back(ecs::Json{{"from", "e"}, {"to", "x"}});
            } else {
                // 대상을 주는 이벤트 아래 — 대상이 필요한 노드도 통과해야 한다
                g["nodes"].push_back(ecs::Json{{"id", "e"}, {"type", "event.death"}});
                g["nodes"].push_back(defaultTriggerNode(spec, "n", host.contentDb, "eco"));
                g["links"].push_back(ecs::Json{{"from", "e"}, {"to", "n"}});
                if (spec.category == trigger::NodeCategory::Condition) {
                    g["nodes"].push_back(ecs::Json{{"id", "x"}, {"type", "effect.event"}, {"name", "eco.x"}});
                    g["links"].push_back(ecs::Json{{"from", "n"}, {"to", "x"}});
                }
            }
            const bool ok = checkContentEdit(host, ContentKind::Trigger, "eco.probe", g.dump(), issues);
            INFO(dump(issues));
            CHECK(ok);
        }
    }

    TEST_CASE("trigger form: 노드 id · 지우기 (연결도) · 머리 줄 · 실행 표현") {
        ecs::Json t = triggerTemplate("eco.fresh");
        CHECK(freeNodeId(t, "timer") == "timer");
        CHECK(freeNodeId(t, "start") == "start_2");
        t["nodes"].push_back(ecs::Json{{"id", "start_2"}, {"type", "event.tick"}});
        CHECK(freeNodeId(t, "start") == "start_3");
        CHECK(describeTriggerNode(t["nodes"][0]) == "[이벤트] 게임 시작 (Running) · start");
        CHECK(describeTriggerNode(ecs::Json{{"id", "q"}, {"type", "event.nope"}}) == "[?] event.nope · q");

        CHECK(removeTriggerNode(t, "say"));
        CHECK(t["nodes"].size() == 2);
        CHECK(t["links"].empty()); // say 로 가는 연결도 지웠다
        CHECK_FALSE(removeTriggerNode(t, "say"));

        FakeHost host;
        const content::TriggerDef* lost = eco(host.cat).findTrigger("eco.rabbit_lost");
        REQUIRE(lost != nullptr);
        const std::vector<std::string> lines = describeProgram(*lost);
        REQUIRE(lines.size() == 2);
        CHECK(lines[0] == " 0  효과 #0 score.add");
        CHECK(lines[1] == " 1  효과 #1 event");
    }

    TEST_CASE("trigger nodes (ADR-0274): addTriggerNode — 종류 끝 이름 id · 팩 접두사 이벤트 이름 · 상한 · 깨진 nodes") {
        ecs::Json t = triggerTemplate("eco.fresh");
        const trigger::NodeTypeSpec* say = trigger::findNodeType("effect.event");
        REQUIRE(say != nullptr);
        auto id = addTriggerNode(t, *say, nullptr);
        REQUIRE(id);
        CHECK(*id == "event");
        CHECK(t["nodes"].size() == 3);
        CHECK(t["nodes"][2]["type"] == "effect.event");
        CHECK(t["nodes"][2]["name"] == "eco.event"); // 필수 키 — 트리거 id 의 팩
        id = addTriggerNode(t, *say, nullptr);
        REQUIRE(id);
        CHECK(*id == "event_2");
        CHECK(triggerCategoryLabel(trigger::NodeCategory::Condition) == "조건");

        while (t["nodes"].size() < content::kMaxTriggerNodes) {
            REQUIRE(addTriggerNode(t, *say, nullptr));
        }
        CHECK_FALSE(addTriggerNode(t, *say, nullptr)); // 상한
        CHECK(t["nodes"].size() == content::kMaxTriggerNodes);

        ecs::Json broken{{"id", "eco.b"}, {"nodes", 3}};
        CHECK_FALSE(addTriggerNode(broken, *say, nullptr));
        ecs::Json empty{{"id", "eco.e"}};
        REQUIRE(addTriggerNode(empty, *say, nullptr));
        CHECK(empty["nodes"].size() == 1);
    }

    TEST_CASE("trigger params (ADR-0277): 한 줄 글 ↔ 값 · 키 쓰기 / 빼기 · 연결 더하기 / 지우기") {
        const trigger::NodeTypeSpec* timer = trigger::findNodeType("event.timer");
        const trigger::NodeTypeSpec* area = trigger::findNodeType("event.area_enter");
        const trigger::NodeTypeSpec* scoreEv = trigger::findNodeType("event.score");
        const trigger::NodeTypeSpec* scoreAdd = trigger::findNodeType("effect.score.add");
        const trigger::NodeTypeSpec* chance = trigger::findNodeType("cond.chance");
        const trigger::NodeTypeSpec* spawn = trigger::findNodeType("effect.spawn");
        const trigger::NodeTypeSpec* tagAdd = trigger::findNodeType("effect.tag.add");
        const trigger::NodeTypeSpec* end = trigger::findNodeType("effect.game.end");
        const trigger::NodeTypeSpec* say = trigger::findNodeType("effect.event");
        REQUIRE((timer && area && scoreEv && scoreAdd && chance && spawn && tagAdd && end && say));

        // 수 — 짧은 글, 범위로 자르기, 정수는 반올림
        const trigger::ParamSpec& seconds = *trigger::findParam(*timer, "seconds");
        CHECK(triggerParamText(seconds, ecs::Json(1.5)) == "1.5");
        CHECK(triggerParamText(seconds, ecs::Json(2.0)) == "2");
        auto v = parseTriggerParam(seconds, " 2.25 ", nullptr);
        REQUIRE(v);
        CHECK(v->get<double>() == 2.25);
        v = parseTriggerParam(seconds, "1e9", nullptr);
        REQUIRE(v);
        CHECK(v->get<double>() == 86'400.0);
        CHECK_FALSE(parseTriggerParam(seconds, "abc", nullptr));
        CHECK_FALSE(parseTriggerParam(seconds, "", nullptr));
        CHECK_FALSE(parseTriggerParam(seconds, "3x", nullptr));
        CHECK(triggerParamHint(seconds).find("86400") != std::string::npos);
        const trigger::ParamSpec& delta = *trigger::findParam(*scoreAdd, "value");
        v = parseTriggerParam(delta, "2.6", nullptr);
        REQUIRE(v);
        CHECK(v->is_number_integer());
        CHECK(v->get<i64>() == 3);
        v = parseTriggerParam(delta, "-5000000", nullptr);
        REQUIRE(v);
        CHECK(v->get<i64>() == -1'000'000);
        CHECK(triggerParamText(delta, ecs::Json(-7)) == "-7");
        // Bool · Vec2 · Tags
        const trigger::ParamSpec& repeat = *trigger::findParam(*timer, "repeat");
        v = parseTriggerParam(repeat, "true", nullptr);
        REQUIRE(v);
        CHECK(*v == true);
        CHECK_FALSE(parseTriggerParam(repeat, "yes", nullptr));
        CHECK(triggerParamText(repeat, ecs::Json(false)) == "false");
        const trigger::ParamSpec& mn = *trigger::findParam(*area, "min");
        CHECK(triggerParamText(mn, ecs::Json::array({1.5, -2})) == "1.5, -2");
        v = parseTriggerParam(mn, "3, 4.5", nullptr);
        REQUIRE(v);
        CHECK(*v == ecs::Json::array({3.0, 4.5}));
        CHECK_FALSE(parseTriggerParam(mn, "3", nullptr));
        CHECK_FALSE(parseTriggerParam(mn, "3, y", nullptr));
        const trigger::ParamSpec& tags = *trigger::findParam(*area, "tags");
        v = parseTriggerParam(tags, "rabbit, fox ,", nullptr);
        REQUIRE(v);
        CHECK(*v == ecs::Json::parse(R"({"all":["rabbit","fox"]})"));
        CHECK(triggerParamText(tags, *v) == "all: rabbit, fox");
        v = parseTriggerParam(tags, "all: a; any: b, c; none: d", nullptr);
        REQUIRE(v);
        CHECK(*v == ecs::Json::parse(R"({"all":["a"],"any":["b","c"],"none":["d"]})"));
        CHECK(triggerParamText(tags, *v) == "all: a; any: b, c; none: d");
        CHECK(triggerParamText(tags, ecs::Json::parse(R"({"all":[],"any":[]})")) == "all: ");
        CHECK_FALSE(parseTriggerParam(tags, "some: a", nullptr));
        // 낱말 · 이름
        const trigger::ParamSpec& op = *trigger::findParam(*scoreEv, "op");
        CHECK(parseTriggerParam(op, " >= ", nullptr).value() == ">=");
        CHECK_FALSE(parseTriggerParam(op, "=>", nullptr));
        const trigger::ParamSpec& result = *trigger::findParam(*end, "result");
        CHECK(parseTriggerParam(result, "draw", nullptr).value() == "draw");
        CHECK_FALSE(parseTriggerParam(result, "tie", nullptr));
        const trigger::ParamSpec& name = *trigger::findParam(*say, "name");
        CHECK_FALSE(parseTriggerParam(name, "  ", nullptr));
        const trigger::ParamSpec& team = *trigger::findParam(*end, "team");
        CHECK(parseTriggerParam(team, "", nullptr).value() == "");
        // Prefab · 태그 — db 가 있으면 있는 것만
        FakeHost host;
        const content::ContentDatabase& db = eco(host.cat);
        REQUIRE_FALSE(db.prefabs().empty());
        REQUIRE_FALSE(db.tags().empty());
        const trigger::ParamSpec& prefab = *trigger::findParam(*spawn, "prefab");
        CHECK(parseTriggerParam(prefab, db.prefabs().front().id, &db));
        CHECK_FALSE(parseTriggerParam(prefab, "eco.nope", &db));
        CHECK(parseTriggerParam(prefab, "eco.nope", nullptr));
        const trigger::ParamSpec& tag = *trigger::findParam(*tagAdd, "tag");
        CHECK(parseTriggerParam(tag, db.tags().front(), &db));
        CHECK_FALSE(parseTriggerParam(tag, "no_such_tag", &db));

        // 키 쓰기 · 빼기 (선택 키만)
        ecs::Json t = triggerTemplate("eco.t");
        REQUIRE(setTriggerParam(t, "say", "name", ecs::Json("eco.hi")));
        CHECK(t["nodes"][1]["name"] == "eco.hi");
        CHECK_FALSE(setTriggerParam(t, "nope", "name", ecs::Json("x")));
        auto id = addTriggerNode(t, *timer, nullptr);
        REQUIRE(id);
        REQUIRE(setTriggerParam(t, *id, "repeat", ecs::Json(true)));
        CHECK(unsetTriggerParam(t, *id, repeat));
        CHECK_FALSE(t["nodes"][2].contains("repeat"));
        CHECK_FALSE(unsetTriggerParam(t, *id, repeat));  // 이미 없다
        CHECK_FALSE(unsetTriggerParam(t, *id, seconds)); // 필수
        CHECK(t["nodes"][2].contains("seconds"));

        // 연결 — else 는 조건 노드에서만, 같은 연결 · 자기 자신 · 없는 노드는 오류
        CHECK(describeTriggerLink(t["links"][0]) == "start → say");
        auto c = addTriggerNode(t, *chance, nullptr);
        REQUIRE(c);
        REQUIRE(addTriggerLink(t, "start", *c, false));
        REQUIRE(addTriggerLink(t, *c, "say", true));
        CHECK(t["links"][2] == ecs::Json::parse(R"({"from":"chance","to":"say","port":"else"})"));
        CHECK(describeTriggerLink(t["links"][2]) == "chance → say  (else)");
        CHECK_FALSE(addTriggerLink(t, "start", "say", true));
        CHECK_FALSE(addTriggerLink(t, "start", "say", false));
        CHECK_FALSE(addTriggerLink(t, "start", "start", false));
        CHECK_FALSE(addTriggerLink(t, "start", "nope", false));
        CHECK(removeTriggerLink(t, 0));
        CHECK(t["links"].size() == 2);
        CHECK(t["links"][0]["to"] == "chance");
        CHECK_FALSE(removeTriggerLink(t, 5));
    }

    TEST_CASE("trigger form: 적용 = EditContent{trigger} 하나, 되돌리기는 이전 오버레이 값") {
        FakeHost host;
        host.contentDb = &eco(host.cat);
        Editor ed;
        Hand h{ed, host};
        ecs::Json t = host.contentDb->findTrigger("eco.rabbit_lost")->raw;
        t["nodes"][1]["value"] = -3;
        REQUIRE(ed.editContent(host, ContentKind::Trigger, "eco.rabbit_lost", t));
        const auto& sent = host.last<cmd::EditContent>();
        CHECK(sent.kind == ContentKind::Trigger);
        CHECK(sent.id == "eco.rabbit_lost");
        CHECK(sent.value["nodes"][1]["value"] == -3);
        host.accept(host.nextSeq);
        h.idle();
        REQUIRE(ed.undoDepth() == 1);
        CHECK(ed.undoLabel() == "trigger eco.rabbit_lost");
        auto in = h.frame({0, 0});
        in.undo = true;
        ed.update(in, host);
        CHECK(host.last<cmd::EditContent>().kind == ContentKind::Trigger);
        CHECK(host.last<cmd::EditContent>().value.is_null()); // 오버레이에 없던 것 — 팩 값으로
    }

    TEST_CASE("trigger form: 폼 · 콘텐츠 패널의 트리거 탭을 그린다 (보기만 · 고치기)") {
        FakeHost host;
        host.contentDb = &eco(host.cat);
        platform::HeadlessWindow window;
        client::ImGuiLayer layer(window);
        Editor ed;
        ContentPanelState st;
        st.kind = ContentKind::Trigger;
        st.selected = "eco.rabbit_lost";
        st.text = st.loaded = host.contentDb->findTrigger("eco.rabbit_lost")->raw.dump(2);
        bool open = true;
        TriggerFormState form;
        ecs::Json all{{"id", "eco.all"}, {"nodes", ecs::Json::array()}, {"links", ecs::Json::array()}};
        for (const trigger::NodeTypeSpec& spec : trigger::nodeTypes()) { // 모든 위젯
            all["nodes"].push_back(defaultTriggerNode(spec, freeNodeId(all, "n"), host.contentDb, "eco"));
        }
        all["links"].push_back(ecs::Json{{"from", "n"}, {"to", "n_2"}});
        for (int i = 0; i < 3; ++i) {
            host.perms.content = i != 1;
            platform::PlatformEventQueue q;
            window.pollEvents(q);
            layer.feed(q);
            layer.beginFrame(1.0 / 60.0);
            drawContentPanel(ed, st, host, open);
            ImGui::Begin("all");
            ecs::Json copy = all;
            CHECK_FALSE(drawTriggerForm(copy, form, *host.contentDb, i == 1)); // 입력이 없으면 바뀌지 않는다
            CHECK(copy == all);
            ImGui::End();
            (void)layer.endFrame(platform::CursorShape::Arrow);
            layer.acknowledgeTextures();
        }
        CHECK(st.text == st.loaded);
    }
}
