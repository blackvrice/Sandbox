// Phase 12A: 에디터 툴이 로컬 서버(LocalServerHost, Inline)까지 — 배치 · 이동(EditPreview) · 지형 · 지우기가 서버
// 월드를 바꾸고 복제본으로 돌아온다. Application 의 숫자 키 · 클릭 · Delete 도 같은 길 (docs/10-EDITOR.md 10장,
// ADR-0028).
#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>

#include "apps/client/Application.hpp"
#include "apps/client/DefaultInput.hpp"
#include "apps/client/NetworkSession.hpp"
#include "apps/client/studio/EditChannel.hpp"
#include "core/components/core/Movement.hpp"
#include "core/content/PrefabDiff.hpp"
#include "core/ecs/ComponentCatalog.hpp"
#include "core/world/WorldGrid.hpp"
#include "editor/Editor.hpp"
#include "platform/audio/NullAudioBackend.hpp"
#include "platform/common/HeadlessWindow.hpp"

using namespace sbx;
using namespace sbx::client;
using namespace sbx::platform;
namespace fs = std::filesystem;

namespace {

constexpr f64 kDt = 1.0 / 30.0;

std::unique_ptr<NetworkSession> localSession(render::MaterialLibrary& mats) {
    NetworkSessionDesc d;
    d.world = "ecosystem_small";
    d.contentRoot = SBX_CONTENT_DIR;
    d.inlineServer = true;
    auto ns = NetworkSession::create(d, mats);
    REQUIRE_MESSAGE(ns.has_value(), (ns ? std::string() : ns.error().describe()));
    return std::move(*ns);
}

struct EditRig {
    render::MaterialLibrary mats;
    std::unique_ptr<NetworkSession> ns = localSession(mats);
    std::unique_ptr<editor::IEditorHost> host = attachEditChannel(*ns); // Studio 의 편집 통로 (ADR-0247)
    editor::Editor ed;
    f64 now = 0;

    editor::EditorInput input(Vec2 cursor) {
        editor::EditorInput in;
        in.now = (now += kDt);
        in.cursor = cursor;
        return in;
    }
    // 한 프레임: 세션 진행 → 그릴 거리(고르기 · preview 가 쓰는 스냅숏) → 에디터
    void frame(editor::EditorInput in) {
        ns->update(kDt);
        render::RenderWorld w;
        ns->extract(w);
        ed.update(in, *host);
    }
    void idle() { frame(input({1e4f, 1e4f})); }
    template <class Pred>
    void until(Pred pred, int frames = 120) {
        for (int i = 0; i < frames && !pred(); ++i) {
            idle();
        }
        REQUIRE(pred());
    }
    [[nodiscard]] std::optional<Vec2> drawnAt(NetEntityId id) const {
        for (const SnapshotSprite& s : ns->lastSnapshot().sprites) {
            if (s.id == id) {
                return s.position;
            }
        }
        return std::nullopt;
    }
};

ActionMap defaults() {
    auto m = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
    REQUIRE(m.has_value());
    return std::move(*m);
}

} // namespace

TEST_SUITE("client") {
    TEST_CASE("editor on a local server: place · move with preview · paint · erase come back through replication") {
        EditRig r;
        r.until([&] { return r.ns->ready(); });
        r.ns->togglePause(); // 움직이지 않게 (일시정지 편집 — 명령은 그대로 적용된다)
        r.until([&] { return r.ns->paused(); });
        REQUIRE(r.host != nullptr); // Studio 의 편집 통로가 세션에 붙는다 (ADR-0247)
        REQUIRE(r.ns->content() != nullptr);

        // 배치
        r.ed.setTool(editor::Tool::Place);
        r.ed.settings().prefab = "eco.rabbit";
        const Vec2 at{2.5f, 3.5f};
        auto in = r.input(at);
        in.primaryPressed = true;
        r.frame(in);
        r.until([&] { return !r.ed.lastCreated().empty(); });
        const NetEntityId id = r.ed.lastCreated().front();
        r.until([&] { return r.drawnAt(id).has_value(); });
        CHECK(r.drawnAt(id)->x == doctest::Approx(at.x));
        CHECK(r.drawnAt(id)->y == doctest::Approx(at.y));

        // 이동: 끄는 동안 preview 로 옮겨 그리고, 놓으면 서버가 옮긴다 → preview 를 걷어도 같은 자리
        r.ed.setTool(editor::Tool::Move);
        in = r.input(at);
        in.primaryPressed = in.primaryDown = true;
        r.frame(in);
        CHECK(r.ns->selection().size() == 1);
        in = r.input(at + Vec2{3, 0});
        in.primaryDown = true;
        r.frame(in);
        r.frame(r.input(at + Vec2{3, 0})); // 놓기
        REQUIRE(r.ed.preview().size() == 1);
        CHECK(r.drawnAt(id)->x == doctest::Approx(at.x + 3)); // 확정 전에도 옮긴 자리 (preview)
        r.until([&] { return r.ed.preview().empty(); });
        r.idle();
        CHECK(r.drawnAt(id)->x == doctest::Approx(at.x + 3)); // 서버 값
        CHECK(r.ed.stats().rejected == 0);

        // 지형: 바탕이 아닌 머티리얼로 한 칸
        r.ed.setTool(editor::Tool::TerrainBrush);
        r.ed.settings().material = "core.water";
        r.ed.settings().brushRadius = 0;
        const Vec2i tile{-5, -6};
        in = r.input({-4.5f, -5.5f});
        in.primaryPressed = true;
        r.frame(in);
        const auto water = *r.ns->content()->findMaterial("core.water");
        r.until([&] { return r.ns->grid()->materialAt(tile) == water; });

        // 지우기 (Delete 키 = 선택 전부)
        in = r.input({1e4f, 1e4f});
        in.deleteSelection = true;
        r.frame(in);
        r.until([&] { return !r.drawnAt(id).has_value(); });
        CHECK(r.ns->selection().empty());
        CHECK(r.ed.stats().sent == 4);
        CHECK(r.ed.stats().accepted == 4);
    }

    TEST_CASE(
        "inspector and undo on a local server: server-only value edit, undo restores, deleted entity comes back") {
        EditRig r;
        r.until([&] { return r.ns->ready(); });
        r.ns->togglePause();
        r.until([&] { return r.ns->paused(); });
        r.ed.setTool(editor::Tool::Place);
        r.ed.settings().prefab = "eco.rabbit";
        auto in = r.input({2.5f, 3.5f});
        in.primaryPressed = true;
        r.frame(in);
        r.until([&] { return !r.ed.lastCreated().empty() && r.ed.idle(); });
        const NetEntityId id = r.ed.lastCreated().front();
        REQUIRE(r.ed.undoDepth() == 1);

        const ecs::StableId movement = r.ns->catalog()->find("core.movement")->stableId;
        const auto serverSpeed = [&](NetEntityId netId) {
            const sim::SimulationWorld& sw = r.ns->localServer()->host().world();
            const ecs::EntityId e = sw.resolve(netId);
            const auto* m = e != ecs::kNullEntity ? sw.registry().tryRead<comp::Movement>(e) : nullptr;
            return m != nullptr ? m->maxSpeed : -1.f;
        };
        const auto shownSpeed = [&](NetEntityId netId) -> f64 {
            for (const editor::ComponentState& s : r.ns->components(netId)) {
                if (s.stableId == movement) {
                    CHECK_FALSE(s.replicated); // 서버 전용 — 선택 상세로 온다
                    return s.value["maxSpeed"].get<f64>();
                }
            }
            return -1;
        };
        r.ns->setSelection({id});
        r.until([&] { return shownSpeed(id) == doctest::Approx(2.5); });

        // Inspector 값 바꾸기 → 서버 값 → 선택 상세로 돌아온다
        r.ed.setField(*r.host, movement, "maxSpeed", 5.0);
        r.until([&] { return r.ed.idle() && r.ed.undoDepth() == 2; });
        CHECK(serverSpeed(id) == doctest::Approx(5.f));
        r.until([&] { return shownSpeed(id) == doctest::Approx(5.0); });
        CHECK(r.ed.undoLabel() == "core.movement.maxSpeed");

        // 되돌리기 → 옛 값
        r.ed.undo(*r.host);
        r.until([&] { return r.ed.idle() && r.ed.redoDepth() == 1; });
        CHECK(serverSpeed(id) == doctest::Approx(2.5f));

        // 지우기 → 되돌리기 = 같은 Prefab · 자리 · 값으로 새 개체 (새 netId)
        in = r.input({1e4f, 1e4f});
        in.deleteSelection = true;
        r.frame(in);
        r.until([&] { return r.ed.idle() && !r.drawnAt(id).has_value(); });
        r.ed.undo(*r.host);
        r.until([&] { return r.ed.idle() && r.ed.remap().resolve(id) != id; });
        const NetEntityId back = r.ed.remap().resolve(id);
        r.until([&] { return r.drawnAt(back).has_value(); });
        CHECK(r.drawnAt(back)->x == doctest::Approx(2.5f));
        CHECK(r.drawnAt(back)->y == doctest::Approx(3.5f));
        CHECK(serverSpeed(back) == doctest::Approx(2.5f));
        CHECK(r.ed.stats().rejected == 0);
    }

    TEST_CASE(
        "prefab propagate on a local server (v0.12 ST-06-5): Prefab 을 고치면 개체가 따라오고 오버라이드는 남는다 · "
        "Inspector 의 오버라이드 · Prefab 값으로 · 되돌리기") {
        EditRig r;
        r.until([&] { return r.ns->ready(); });
        r.ns->togglePause();
        r.until([&] { return r.ns->paused(); });
        r.ed.setTool(editor::Tool::Place);
        r.ed.settings().prefab = "eco.rabbit";
        std::vector<NetEntityId> ids;
        for (const Vec2 at : {Vec2{2.5f, 3.5f}, Vec2{4.5f, 3.5f}}) {
            auto in = r.input(at);
            in.primaryPressed = true;
            r.frame(in);
            r.until([&] { return !r.ed.lastCreated().empty() && r.ed.idle(); });
            ids.push_back(r.ed.lastCreated().front());
        }
        REQUIRE(ids[0] != ids[1]);
        const ecs::StableId movement = r.ns->catalog()->find("core.movement")->stableId;
        const auto serverSpeed = [&](NetEntityId netId) {
            const sim::SimulationWorld& sw = r.ns->localServer()->host().world();
            const ecs::EntityId e = sw.resolve(netId);
            const auto* m = e != ecs::kNullEntity ? sw.registry().tryRead<comp::Movement>(e) : nullptr;
            return m != nullptr ? m->maxSpeed : -1.f;
        };
        const auto shownSpeed = [&](NetEntityId netId) -> f64 {
            for (const editor::ComponentState& s : r.ns->components(netId)) {
                if (s.stableId == movement) {
                    return s.value["maxSpeed"].get<f64>();
                }
            }
            return -1;
        };
        // 둘째 토끼만 maxSpeed 오버라이드
        r.ns->setSelection({ids[1]});
        r.until([&] { return shownSpeed(ids[1]) == doctest::Approx(2.5); });
        r.ed.setField(*r.host, movement, "maxSpeed", 5.0);
        r.until([&] { return r.ed.idle() && shownSpeed(ids[1]) == doctest::Approx(5.0); });
        auto ov = editor::Editor::prefabOverrides(*r.host, ids[1]);
        const auto movementOverride = [&] {
            return std::ranges::find(ov, movement, &content::ComponentOverride::stableId);
        };
        REQUIRE(movementOverride() != ov.end());
        CHECK(movementOverride()->fields == std::vector<std::string>{"maxSpeed"});

        // Studio 의 Prefab 편집 (EditContent{Prefab, propagate}) — 첫째는 따라오고 둘째의 오버라이드는 남는다
        nlohmann::json rabbit = r.ns->content()->findPrefab("eco.rabbit")->raw;
        rabbit["components"]["core.movement"]["maxSpeed"] = 4.0;
        rabbit["components"]["core.movement"]["accel"] = 12.0;
        REQUIRE(r.ed.editContent(*r.host, content::ContentKind::Prefab, "eco.rabbit", rabbit));
        r.until([&] { return r.ed.idle() && serverSpeed(ids[0]) == doctest::Approx(4.f); });
        CHECK(serverSpeed(ids[1]) == doctest::Approx(5.f));
        const sim::SimulationWorld& sw = r.ns->localServer()->host().world();
        CHECK(sw.registry().read<comp::Movement>(sw.resolve(ids[1])).accel == doctest::Approx(12.f)); // 따라온 필드

        // Inspector "Prefab 값으로" — 새 Prefab 값 (4)
        r.until([&] { return r.ns->content()->findPrefab("eco.rabbit")->raw == rabbit; });
        r.ed.revertToPrefab(*r.host, movement);
        r.until([&] { return r.ed.idle() && serverSpeed(ids[1]) == doctest::Approx(4.f); });
        r.until([&] { return shownSpeed(ids[1]) == doctest::Approx(4.0); });
        ov = editor::Editor::prefabOverrides(*r.host, ids[1]);
        CHECK(movementOverride() == ov.end());

        // 되돌리기 두 번 — "Prefab 값으로" 를 되돌리고, Prefab 편집을 되돌리면 (전파) 따라간 값이 돌아온다
        r.ed.undo(*r.host);
        r.until([&] { return r.ed.idle() && serverSpeed(ids[1]) == doctest::Approx(5.f); });
        r.ed.undo(*r.host);
        r.until([&] { return r.ed.idle() && serverSpeed(ids[0]) == doctest::Approx(2.5f); });
        CHECK(serverSpeed(ids[1]) == doctest::Approx(5.f));
        CHECK(r.ed.stats().rejected == 0);
    }

    TEST_CASE("paused edit replicates (v0.13 — ADR-0167 의 발견): 일시정지 중 ChangeComponent 가 클라이언트에 온다 · 보이지 않는 컴포넌트는 오버라이드 아님") {
        EditRig r;
        r.until([&] { return r.ns->ready(); });
        r.ns->togglePause();
        r.until([&] { return r.ns->paused(); });
        REQUIRE(r.ed.placePrefab(*r.host, "eco.rabbit", {2.5f, 2.5f}));
        r.until([&] { return !r.ed.lastCreated().empty(); });
        const NetEntityId id = r.ed.lastCreated().front();
        r.ns->setSelection({id});
        const auto valueOf = [&](std::string_view comp, std::string_view field) -> ecs::Json {
            for (const editor::ComponentState& c : r.ns->components(id)) {
                if (c.name == comp && c.replicated && c.value.contains(field)) {
                    return c.value[std::string(field)];
                }
            }
            return {};
        };
        r.until([&] { return !valueOf("core.transform", "rotation").is_null(); });
        // 갓 놓은 Prefab 개체는 오버라이드가 없다 — Inspector 에 보이지 않는 컴포넌트 (core.velocity · ai.path) 를
        // "Prefab 에서 뺌" 으로 내지 않는다 (v0.13 ST-08-6 에서 찾음)
        r.until([&] { return editor::Editor::prefabOverrides(*r.host, id).empty(); });
        // 복제 컴포넌트 (core.transform) 를 두 번 — 시계 틱이 멈춰 있어도 둘 다 온다 (변경 스탬프로 표시)
        const ecs::StableId transform = r.ns->catalog()->find(std::string_view("core.transform"))->stableId;
        r.ed.setField(*r.host, transform, "rotation", ecs::Json(0.5));
        r.until([&] { return r.ed.idle() && valueOf("core.transform", "rotation") == 0.5; });
        r.ed.setField(*r.host, transform, "rotation", ecs::Json(1.0));
        r.until([&] { return r.ed.idle() && valueOf("core.transform", "rotation") == 1.0; });
        CHECK(r.ns->paused());
        CHECK(r.ed.stats().rejected == 0);
    }

    TEST_CASE("editor groups on a local server (v0.12 ST-06-6): 복제된 saveId · 선택을 그룹으로 · editor.json 왕복") {
        EditRig r;
        r.until([&] { return r.ns->ready(); });
        r.ns->togglePause();
        r.until([&] { return r.ns->paused(); });
        std::vector<editor::EntityRow> rows;
        r.ns->listEntities(rows);
        REQUIRE(!rows.empty());
        const sim::SimulationWorld& sw = r.ns->localServer()->host().world();
        for (const editor::EntityRow& row : rows) {
            CHECK(row.saveId == sw.saveIdOfNet(row.id)); // persist.persistence 가 복제된다
        }
        r.ns->setSelection({rows[0].id, rows[1].id});
        CHECK(r.ed.groupSelection(*r.host, "herd") == 2);
        CHECK(r.ed.groups().find("herd")->members.size() == 2);
        const fs::path dir = fs::temp_directory_path() / "sbx-tests" / "editor-groups";
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir);
        REQUIRE(r.ed.saveGroups(dir).has_value());
        CHECK(fs::exists(dir / "editor.json"));
        CHECK(r.ed.ungroupSelection(*r.host) == 2);
        CHECK(r.ed.groups().find("herd")->members.empty());
        REQUIRE(r.ed.loadGroups(dir).has_value());
        CHECK(r.ed.groups().find("herd")->members.size() == 2);
        r.ed.groups().clear();
        REQUIRE(r.ed.saveGroups(dir).has_value()); // 그룹이 없으면 파일도 없다
        CHECK_FALSE(fs::exists(dir / "editor.json"));
        REQUIRE(r.ed.loadGroups(dir).has_value()); // 없는 파일 = 빈 그룹
        CHECK(r.ed.groups().empty());
        CHECK(r.ns->savedWorldFolder("w") == std::nullopt); // 이 시험의 세션은 세이브 폴더가 없다
    }

    TEST_CASE("app: number keys pick the tool, a left click places, the title shows the tool") {
        render::MaterialLibrary mats;
        auto ns = localSession(mats);
        HeadlessWindow window;
        NullAudioBackend audio;
        audio.init({});
        AppConfig cfg;
        cfg.world = ns.get();
        cfg.fixedDt = kDt;
        cfg.titleEveryFrames = 1;
        Application app(window, defaults(), audio, cfg);
        for (int i = 0; i < 200 && app.state() != AppState::InWorld; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(app.state() == AppState::InWorld);
        CHECK(window.title().find("툴 선택") != std::string::npos);
        window.inject(KeyDown{Key::Digit3, 0, {}, false});
        window.inject(KeyUp{Key::Digit3, 0, {}});
        REQUIRE(app.frame());
        CHECK(app.editor().tool() == editor::Tool::Place);
        app.editor().settings().prefab = "eco.rabbit";
        REQUIRE(app.frame());
        CHECK(window.title().find("툴 배치 eco.rabbit") != std::string::npos);

        const usize before = ns->clientWorld()->entityCount();
        window.inject(MouseMove{{800, 450}, {0, 0}});
        window.inject(MouseButtonDown{MouseButton::Left, {800, 450}});
        REQUIRE(app.frame());
        window.inject(MouseButtonUp{MouseButton::Left, {800, 450}});
        for (int i = 0; i < 60 && app.editor().lastCreated().empty(); ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(app.editor().lastCreated().size() == 1);
        CHECK(app.editor().stats().sent == 1);
        CHECK(ns->clientWorld()->entityCount() >= before); // 생태계가 움직이니 수는 정확히 비교하지 않는다
        CHECK(ns->clientWorld()->find(app.editor().lastCreated().front()) != ecs::kNullEntity);

        // Ctrl+Z: 방금 놓은 것을 지운다 (12B)
        const NetEntityId placed = app.editor().lastCreated().front();
        for (int i = 0; i < 60 && !app.editor().canUndo(); ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(app.editor().canUndo());
        window.inject(KeyDown{Key::LeftCtrl, 0, {}, false});
        window.inject(KeyDown{Key::Z, 0, {}, false});
        window.inject(KeyUp{Key::Z, 0, {}});
        REQUIRE(app.frame());
        window.inject(KeyUp{Key::LeftCtrl, 0, {}});
        for (int i = 0; i < 60 && ns->clientWorld()->find(placed) != ecs::kNullEntity; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(ns->clientWorld()->find(placed) == ecs::kNullEntity);
        CHECK(app.editor().redoDepth() == 1);

        // 4 = 지형 툴, 1 = 다시 선택
        window.inject(KeyDown{Key::Digit4, 0, {}, false});
        window.inject(KeyUp{Key::Digit4, 0, {}});
        REQUIRE(app.frame());
        CHECK(app.editor().tool() == editor::Tool::TerrainBrush);
        CHECK(app.renderWorld().selection.lines().size() >= 3); // 브러시 원
        window.inject(KeyDown{Key::Digit1, 0, {}, false});
        window.inject(KeyUp{Key::Digit1, 0, {}});
        REQUIRE(app.frame());
        CHECK(app.editor().tool() == editor::Tool::Select);
    }
}
