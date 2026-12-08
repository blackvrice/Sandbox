// UI-R2-05: GraphicsUI Dock 작업 공간 — DockLayout 위의 탭 · 분할 · 끌어 옮기기 · 분할선 · 저장 바이트, 패널 (정보 · 단축키 · 콘솔)
// 마다 UiHost 하나 (내용 좌표로 옮긴 포인터 · 포커스된 패널의 키 · 글자), 배율, Application 의 홈 → 작업 공간 → 홈.
// 창 · GPU 없이 (HeadlessWindow + 헤드리스 창 frame GuiWindowHost — 렌더러 없음, ADR-0288).
#include <doctest/doctest.h>

#include "../editor/FakeEditorHost.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <numbers>
#include <random>
#include <string>
#include <vector>

#include "apps/client/Application.hpp"
#include "apps/client/DefaultInput.hpp"
#include "apps/client/NetworkSession.hpp"
#include "apps/client/studio/EditChannel.hpp"
#include "apps/client/ui/GuiContentModel.hpp"
#include "apps/client/ui/GuiInspectorModel.hpp"
#include "apps/client/ui/GuiStatsModel.hpp"
#include "apps/client/ui/GuiToolModel.hpp"
#include "apps/shell/GuiWindowHost.hpp"
#include "apps/client/SessionFormat.hpp"
#include "core/asset/AssetDatabase.hpp"
#include "core/components/RegisterCoreComponents.hpp"
#include "core/content/ContentLoader.hpp"
#include "core/ecs/ComponentCatalog.hpp"
#include "editor/ContentItems.hpp"
#include "editor/services/TriggerNodes.hpp"
#include "editor/gui/StudioWorkspace.hpp"
#include "editor/gui/UiPaintRenderer.hpp"
#include "editor/services/AutosaveService.hpp"
#include "editor/services/DocumentService.hpp"
#include "editor/services/LayoutService.hpp"
#include "editor/services/ProjectHome.hpp"
#include "editor/services/UiDesignService.hpp"
#include "editor/services/UndoService.hpp"
#include "theme/DesignTokens.hpp"
#include "foundation/log/Log.hpp"
#include "platform/audio/NullAudioBackend.hpp"
#include "platform/common/HeadlessWindow.hpp"
#include "render/asset/Image.hpp"
#include "render/asset/MaterialLibrary.hpp"
#include "uihost/GuiImageStore.hpp"

using namespace sbx;
using namespace sbx::client;
using namespace sbx::platform;
using editor::gui::DockWorkspace;
using editor::gui::WorkspaceIntent;
namespace gui = graphics_ui::core;

namespace {

constexpr gui::DockPaneId kInfo = StudioWorkspace::kInfo;
constexpr gui::DockPaneId kShortcuts = StudioWorkspace::kShortcuts;
constexpr gui::DockPaneId kConsole = StudioWorkspace::kConsole;
constexpr gui::DockPaneId kBuild = StudioWorkspace::kBuild;
constexpr gui::DockPaneId kTest = StudioWorkspace::kTest;
constexpr gui::DockPaneId kStats = StudioWorkspace::kStats;
constexpr gui::DockPaneId kScene = StudioWorkspace::kScene;
constexpr gui::DockPaneId kHierarchy = StudioWorkspace::kHierarchy;
constexpr gui::DockPaneId kInspector = StudioWorkspace::kInspector;
constexpr gui::DockPaneId kTools = StudioWorkspace::kTools;
constexpr gui::DockPaneId kContent = StudioWorkspace::kContent;
constexpr gui::DockPaneId kSimulation = StudioWorkspace::kSimulation;
constexpr gui::DockPaneId kPlayers = StudioWorkspace::kPlayers;
constexpr gui::DockPaneId kProfile = StudioWorkspace::kProfile;
constexpr gui::DockPaneId kWorld = StudioWorkspace::kWorld;
constexpr gui::DockPaneId kGame = StudioWorkspace::kGame;
constexpr gui::DockPaneId kNotices = StudioWorkspace::kNotices;
constexpr gui::DockPaneId kKeys = StudioWorkspace::kKeys;
constexpr gui::DockPaneId kUiDesigner = StudioWorkspace::kUiDesigner;
constexpr gui::DockPaneId kDebuggerPane = StudioWorkspace::kDebugger;
constexpr gui::DockPaneId kExplorerPane = StudioWorkspace::kExplorer;

bool sameGroup(const DockWorkspace& d, gui::DockPaneId a, gui::DockPaneId b);

editor::services::CommandSpec command(std::string id, std::string title, std::string shortcut, int& counter) {
    editor::services::CommandSpec c;
    c.id = std::move(id);
    c.title = std::move(title);
    c.shortcut = std::move(shortcut);
    c.run = [&counter] { ++counter; };
    return c;
}

// 그 패널이 활성인 그룹 (없으면 실패)
gui::DockGroupBox groupOf(const DockWorkspace& d, gui::DockPaneId id) {
    REQUIRE(d.lastFrame() != nullptr);
    for (const gui::DockGroupBox& g : d.lastFrame()->groups) {
        if (g.active == id) {
            return g;
        }
    }
    FAIL("그 패널이 보이는 그룹이 없다");
    return {};
}

gui::DockTabBox tabOf(const DockWorkspace& d, gui::DockPaneId id) {
    REQUIRE(d.lastFrame() != nullptr);
    for (const gui::DockTabBox& t : d.lastFrame()->tabs) {
        if (t.pane == id) {
            return t;
        }
    }
    FAIL("탭이 없다");
    return {};
}

bool sameGroup(const DockWorkspace& d, gui::DockPaneId a, gui::DockPaneId b) {
    return tabOf(d, a).group_active == tabOf(d, b).group_active;
}

Vec2 center(const gui::LayoutRect& r, f32 s = 1.f) {
    return {static_cast<f32>((r.x + r.width / 2) * s), static_cast<f32>((r.y + r.height / 2) * s)};
}

// 패널 안 컴포넌트의 가운데 — 창 논리 좌표 (내용 원점 + 패널 배치 상자, × 배율)
Vec2 paneCenter(const DockWorkspace& d, gui::DockPaneId id, gui::ComponentHandle h) {
    const gui::DockGroupBox g = groupOf(d, id);
    const uihost::UiHost* host = d.paneHost(id);
    REQUIRE(host != nullptr);
    REQUIRE(host->lastLayout() != nullptr);
    for (const gui::LayoutBox& b : host->lastLayout()->boxes()) {
        if (b.component == h) {
            return center({g.content.x + b.bounds.x, g.content.y + b.bounds.y, b.bounds.width, b.bounds.height},
                          d.scale());
        }
    }
    FAIL("패널에 그 컴포넌트가 없다");
    return {};
}

std::vector<PlatformEvent> click(Vec2 p) {
    return {MouseMove{p, {}}, MouseButtonDown{MouseButton::Left, p, 1}, MouseButtonUp{MouseButton::Left, p}};
}

// 누르고 → 조금씩 → to 까지 끈다 (release = 놓기)
std::vector<PlatformEvent> drag(Vec2 from, Vec2 to, bool release = true) {
    std::vector<PlatformEvent> out{MouseMove{from, {}}, MouseButtonDown{MouseButton::Left, from, 1}};
    for (int i = 1; i <= 4; ++i) {
        const f32 t = static_cast<f32>(i) / 4.f;
        out.push_back(MouseMove{{from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t}, {}});
    }
    if (release) {
        out.push_back(MouseButtonUp{MouseButton::Left, to});
    }
    return out;
}

std::vector<PlatformEvent> typed(std::u32string_view s) {
    std::vector<PlatformEvent> out;
    for (const char32_t c : s) {
        out.push_back(TextInput{c});
    }
    return out;
}

PlatformEvent key(Key k, u8 mods = 0) {
    return KeyDown{k, 0, Modifiers{mods}, false};
}

struct Fixture {
    uihost::ApproxTextMeasure text;
    editor::services::CommandService commands;
    int saved = 0;
    int other = 0;
    std::string clipboard;
    std::unique_ptr<StudioWorkspace> ws;
    gui::LayoutSize size{1280, 720};

    Fixture() {
        REQUIRE(commands.add(command("file.save", "저장", "Ctrl+S", saved)));
        REQUIRE(commands.add(command("view.reset-zoom", "보기 배율 되돌리기", "", other)));
        REQUIRE(commands.add(command("help.about", "Genesyra 정보", "F1", other)));
        auto made = StudioWorkspace::create(text, commands, "0.9.0");
        REQUIRE(made);
        ws = std::move(*made);
        ws->dock().setClipboard({[this] { return clipboard; }, [this](std::string_view t) { clipboard = std::string(t); }});
        frame();
    }
    DockWorkspace& dock() { return ws->dock(); }
    const editor::gui::WorkspaceDraw& frame() {
        auto d = dock().frame(size);
        REQUIRE(d);
        REQUIRE(*d != nullptr);
        return **d;
    }
    void feed(const std::vector<PlatformEvent>& events) {
        dock().feed(events);
        frame();
    }
    void feed(PlatformEvent e) { feed(std::vector<PlatformEvent>{e}); }
    // 그 패널이 그룹의 앞 탭이 아니면 탭을 눌러 보이게
    void show(gui::DockPaneId id) {
        const gui::DockTabBox t = tabOf(dock(), id);
        if (t.group_active != id) {
            feed(click(center(t.bounds)));
        }
    }
};

} // namespace

TEST_SUITE("graphics ui dock workspace") {
    TEST_CASE("dock workspace: default layout, drag a tab into a group and to an edge, Esc cancels, divider, save and restore") {
        Fixture f;
        DockWorkspace& d = f.dock();
        // 기본 배치 (scene — ADR-0179): 목록 | 장면 (가운데 · 크게) | 도구 (인스펙터 · 단축키 · 통계 · 정보), 아래 출력 (콘솔 · 빌드 · 테스트)
        REQUIRE(d.lastFrame()->groups.size() == 4);
        CHECK(d.lastFrame()->dividers.size() == 3);
        CHECK(d.focusedPane() == kScene);
        CHECK(groupOf(d, kConsole).bounds.y > groupOf(d, kScene).bounds.y);
        CHECK(groupOf(d, kInspector).bounds.x > groupOf(d, kScene).bounds.x);
        CHECK(groupOf(d, kScene).bounds.width > 0.55 * f.size.width); // 양옆 (목록 · 도구) 80 % 씩
        CHECK(groupOf(d, kScene).bounds.height > 0.6 * f.size.height); // 장면 쪽 72 %
        CHECK(sameGroup(d, kBuild, kConsole)); // 출력끼리 (앞은 콘솔)
        CHECK(sameGroup(d, kTest, kConsole));
        CHECK(sameGroup(d, kStats, kShortcuts)); // 도구끼리 (앞은 인스펙터)
        CHECK(sameGroup(d, kInspector, kShortcuts));
        CHECK(tabOf(d, kInspector).bounds.x < tabOf(d, kShortcuts).bounds.x);
        CHECK(sameGroup(d, kInfo, kShortcuts));
        CHECK(tabOf(d, kBuild).bounds.x > tabOf(d, kConsole).bounds.x);
        {
            const editor::gui::WorkspaceDraw& draw = f.frame();
            CHECK(draw.panes.size() == 5); // 그룹마다 활성 패널 하나 + 아래 띠 (상태 표시줄 — ADR-0189)
            CHECK(!draw.chrome.empty());
            CHECK(draw.overlay.empty());
        }

        // 콘솔 탭을 정보 탭의 오른쪽 절반에 끌어 놓는다 → 도구 그룹의 탭 (정보 뒤)
        const gui::DockTabBox infoTab = tabOf(d, kInfo);
        const Vec2 onInfoTab{static_cast<f32>(infoTab.bounds.x + infoTab.bounds.width * 0.75),
                             static_cast<f32>(infoTab.bounds.y + infoTab.bounds.height / 2)};
        f.feed(drag(center(tabOf(d, kConsole).bounds), onInfoTab, false));
        CHECK(d.dragging());
        REQUIRE(d.dropTarget());
        CHECK(d.dropTarget()->target == kInfo);
        CHECK(d.dropTarget()->side == gui::DockSide::tab_after);
        CHECK(!f.frame().overlay.empty()); // 놓을 자리 미리보기
        f.feed(MouseButtonUp{MouseButton::Left, onInfoTab});
        CHECK_FALSE(d.dragging());
        CHECK(d.lastFrame()->groups.size() == 4); // 목록 · 장면 · 도구 + 콘솔 · 빌드 + 테스트
        CHECK(d.lastFrame()->tabs.size() == 22); // 에셋 (ADR-0283) 까지
        CHECK(sameGroup(d, kBuild, kTest));
        CHECK(d.focusedPane() == kConsole);
        CHECK(sameGroup(d, kConsole, kInfo));
        CHECK(tabOf(d, kConsole).bounds.x > tabOf(d, kInfo).bounds.x);

        // 탭 누르기 = 고르기 (끌지 않으면 옮기지 않는다)
        f.feed(click(center(tabOf(d, kInfo).bounds)));
        CHECK(d.focusedPane() == kInfo);
        CHECK(groupOf(d, kInfo).active == kInfo);
        CHECK(d.lastFrame()->groups.size() == 4);
        // Ctrl+PageDown · PageUp = 그룹 안 탭 순회 (단축키 · 통계 · 정보 · 콘솔)
        f.feed(key(Key::PageDown, Modifiers::kCtrl));
        CHECK(d.focusedPane() == kConsole);
        CHECK(groupOf(d, kConsole).active == kConsole);
        f.feed(key(Key::PageUp, Modifiers::kCtrl));
        CHECK(d.focusedPane() == kInfo);

        // 끄는 중 Esc = 취소 — 놓아도 배치가 그대로 (누른 탭은 골라진다)
        f.feed(drag(center(tabOf(d, kShortcuts).bounds), center(groupOf(d, kScene).content), false));
        CHECK(d.dragging());
        f.feed(key(Key::Escape));
        CHECK_FALSE(d.dragging());
        CHECK_FALSE(d.dropTarget());
        f.feed(MouseButtonUp{MouseButton::Left, center(groupOf(d, kScene).content)});
        CHECK(d.lastFrame()->groups.size() == 4);
        CHECK(sameGroup(d, kShortcuts, kInfo));
        CHECK_FALSE(sameGroup(d, kShortcuts, kScene));

        // 단축키 탭을 정보 그룹 내용의 아래 가장자리로 → 도구 그룹을 위 · 아래로 나누기
        f.feed(click(center(tabOf(d, kInfo).bounds)));
        const gui::LayoutRect c = groupOf(d, kInfo).content;
        const Vec2 bottomEdge{static_cast<f32>(c.x + c.width / 2), static_cast<f32>(c.y + c.height * 0.92)};
        f.feed(drag(center(tabOf(d, kShortcuts).bounds), bottomEdge, false));
        REQUIRE(d.dropTarget());
        CHECK(d.dropTarget()->side == gui::DockSide::bottom);
        CHECK(d.dropTarget()->target == kInfo);
        f.feed(MouseButtonUp{MouseButton::Left, bottomEdge});
        CHECK(d.lastFrame()->groups.size() == 5);
        f.show(kInfo); // 단축키를 누를 때 골라져 남은 그룹의 앞 탭이 바뀌었다
        CHECK(groupOf(d, kShortcuts).bounds.y > groupOf(d, kInfo).bounds.y);
        CHECK(groupOf(d, kShortcuts).bounds.x == doctest::Approx(groupOf(d, kInfo).bounds.x));

        // 분할선 끌기 = 비율. 끄는 동안 개정이 바뀌어도 (토큰은 개정에 묶인다) 이어서 끈다 — 정보 바로 아래 분할선
        REQUIRE(d.lastFrame()->dividers.size() == 4);
        const auto dividerUnderInfo = [&] {
            const gui::LayoutRect info = groupOf(d, kInfo).bounds;
            for (const gui::DockDividerBox& dv : d.lastFrame()->dividers) {
                if (std::abs(dv.bounds.y - (info.y + info.height)) < 1.0 && dv.bounds.x >= info.x - 1.0 &&
                    dv.bounds.x < info.x + info.width) {
                    return dv;
                }
            }
            FAIL("정보 아래 분할선이 없다");
            return gui::DockDividerBox{};
        };
        const gui::DockDividerBox div = dividerUnderInfo();
        CHECK(div.axis == gui::DockAxis::vertical);
        const double infoH = groupOf(d, kInfo).bounds.height;
        const Vec2 from = center(div.bounds);
        f.feed(drag(from, {from.x, from.y + 40.f}));
        CHECK(groupOf(d, kInfo).bounds.height == doctest::Approx(infoH + 40.0).epsilon(0.02));
        CHECK(dividerUnderInfo().fraction > div.fraction);

        // 저장 바이트 → 배치 초기화 (프리셋 — 콘솔은 아래 그룹) → 되살리기 (콘솔은 정보 그룹 · 같은 높이)
        const auto saved = d.save();
        REQUIRE(saved);
        REQUIRE(f.ws->applyPreset("scene"));
        f.frame();
        CHECK_FALSE(sameGroup(d, kConsole, kInfo));
        REQUIRE(d.restore(*saved));
        f.frame();
        CHECK(sameGroup(d, kConsole, kInfo));
        f.show(kInfo);
        CHECK(groupOf(d, kInfo).bounds.height == doctest::Approx(infoH + 40.0).epsilon(0.02));
        const std::vector<std::byte> junk{std::byte{1}, std::byte{2}, std::byte{3}};
        CHECK_FALSE(d.restore(junk)); // 틀린 바이트는 거절 — 배치는 그대로
        f.frame();
        CHECK(sameGroup(d, kConsole, kInfo));
    }

    TEST_CASE("scene pane (ADR-0179): passthrough in a project — no fill over the world, pointer and keys go to the game") {
        Fixture f;
        DockWorkspace& d = f.dock();
        const gui::LayoutRect scene = groupOf(d, kScene).content;
        const gui::LayoutPoint inScene{scene.x + scene.width / 2, scene.y + scene.height / 2};
        const gui::LayoutPoint inTools = [&] {
            const gui::LayoutRect t = groupOf(d, kInspector).content;
            return gui::LayoutPoint{t.x + t.width / 2, t.y + t.height / 2};
        }();
        const auto fillsOver = [&](const editor::gui::WorkspaceDraw& draw, gui::LayoutPoint p) {
            usize n = 0;
            for (const gui::RenderCommand& cmd : draw.chrome) {
                if (const auto* r = std::get_if<gui::FillRect>(&cmd)) {
                    if (p.x >= r->bounds.x && p.y >= r->bounds.y && p.x < r->bounds.x + r->bounds.width &&
                        p.y < r->bounds.y + r->bounds.height) {
                        ++n;
                    }
                }
            }
            return n;
        };
        // 홈 (프로젝트 없음) — 장면 칸도 작업 공간이 가져가고 칠한다 (안내 글)
        CHECK_FALSE(d.passthrough(kScene));
        CHECK(d.wantsPointer(inScene));
        CHECK(d.wantsKeyboard()); // 포커스 = 장면이지만 통과가 아니다
        CHECK(fillsOver(f.frame(), inScene) > 0);

        // 프로젝트 안 — 장면 칸은 통과: 크롬이 그 칸을 칠하지 않고 (창 전체 바탕도 없다), 포인터 · 키를 가져가지 않는다
        f.ws->setInWorld(true);
        CHECK(d.passthrough(kScene));
        const editor::gui::WorkspaceDraw& draw = f.frame();
        CHECK(fillsOver(draw, inScene) == 0);
        CHECK(fillsOver(draw, inTools) > 0);
        for (const editor::gui::WorkspaceDraw::Pane& p : draw.panes) {
            if (p.id == kScene) {
                for (const gui::RenderCommand& cmd : p.list->commands()) { // 장면 패널도 칠하지 않는다 (clip 짝만 있을 수 있다)
                    CHECK_FALSE(std::holds_alternative<gui::FillRect>(cmd));
                    CHECK_FALSE(std::holds_alternative<gui::DrawText>(cmd));
                }
            }
        }
        CHECK_FALSE(d.wantsPointer(inScene));
        CHECK(d.wantsPointer(inTools));
        CHECK_FALSE(d.wantsKeyboard()); // 포커스 = 장면 → 키는 게임 · 편집으로

        // 모드 띠 (UI-R4-03, ADR-0193) — 왼쪽 위 배지 (모드 이름), 편집이 아니면 테두리. 가운데는 여전히 비어 월드가 보인다
        const auto sceneDraws = [&](const editor::gui::WorkspaceDraw& w) {
            std::vector<gui::RenderCommand> out;
            for (const editor::gui::WorkspaceDraw::Pane& p : w.panes) {
                if (p.id == kScene) {
                    out.assign(p.list->commands().begin(), p.list->commands().end());
                }
            }
            return out;
        };
        const gui::LayoutPoint paneMid{scene.width / 2, scene.height / 2}; // 패널 좌표
        const auto covers = [](const std::vector<gui::RenderCommand>& cmds, gui::LayoutPoint q) {
            return std::ranges::any_of(cmds, [&](const gui::RenderCommand& cmd) {
                const auto* r = std::get_if<gui::FillRect>(&cmd);
                return r != nullptr && q.x >= r->bounds.x && q.y >= r->bounds.y && q.x < r->bounds.x + r->bounds.width &&
                       q.y < r->bounds.y + r->bounds.height;
            });
        };
        const auto fills = [](const std::vector<gui::RenderCommand>& cmds) {
            return std::ranges::count_if(cmds, [](const gui::RenderCommand& cmd) { return std::holds_alternative<gui::FillRect>(cmd); });
        };
        f.ws->scene().setMode("Scene — 편집", false);
        {
            const auto cmds = sceneDraws(f.frame());
            CHECK(fills(cmds) == 1); // 배지 바탕 하나
            CHECK(covers(cmds, {12, 12}));
            CHECK_FALSE(covers(cmds, paneMid));
            CHECK(std::ranges::any_of(cmds, [](const gui::RenderCommand& cmd) {
                const auto* t = std::get_if<gui::DrawText>(&cmd);
                return t != nullptr && t->utf8 == "Scene — 편집";
            }));
        }
        f.ws->scene().setMode("Game — 테스트 플레이", true);
        {
            const auto cmds = sceneDraws(f.frame());
            CHECK(fills(cmds) == 5); // 배지 + 테두리 넷
            CHECK(covers(cmds, {1, paneMid.y}));                    // 왼쪽 테두리
            CHECK(covers(cmds, {scene.width - 1, paneMid.y}));      // 오른쪽
            CHECK_FALSE(covers(cmds, paneMid));
        }
        CHECK_FALSE(d.wantsPointer(inScene)); // 띠는 포인터를 받지 않는다
        f.ws->scene().setMode({}, false);
        f.frame();
        // 패널을 누르면 키를 가져가고, 장면을 누르면 돌려준다
        f.feed(click(paneCenter(d, kInspector, f.ws->inspector().listHandle())));
        CHECK(d.wantsKeyboard());
        f.feed(click({static_cast<f32>(inScene.x), static_cast<f32>(inScene.y)}));
        CHECK(d.focusedPane() == kScene);
        CHECK_FALSE(d.wantsKeyboard());
        // 끄는 중에는 장면 위여도 가져간다 (놓을 자리 미리보기)
        f.feed(drag(center(tabOf(d, kConsole).bounds), {static_cast<f32>(inScene.x), static_cast<f32>(inScene.y)}, false));
        CHECK(d.wantsPointer(inScene));
        f.feed(key(Key::Escape));
        f.feed(MouseButtonUp{MouseButton::Left, {static_cast<f32>(inScene.x), static_cast<f32>(inScene.y)}});
        // 정보의 단추 = "기존 UI 로" (의도는 같은 Home — 앱이 뜻을 고른다)
        f.show(kInfo);
        f.feed(click(paneCenter(d, kInfo, f.ws->info().homeHandle())));
        const auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::Home);
        // 배율 2 — 창 논리 좌표로 묻는다
        f.ws->setScale(2.f);
        f.size = {2560, 1440};
        f.frame();
        CHECK_FALSE(d.wantsPointer({inScene.x * 2, inScene.y * 2}));
        CHECK(d.wantsPointer({inTools.x * 2, inTools.y * 2}));
    }

    TEST_CASE("dock workspace: content clicks reach the pane in its own coordinates, keys and text go to the focused pane") {
        Fixture f;
        DockWorkspace& d = f.dock();
        // 정보 패널의 단추 — 패널 호스트는 내용 원점 기준 좌표를 받는다 (도구 그룹의 앞 탭은 단축키 — 정보를 보이게)
        f.show(kInfo);
        f.feed(click(paneCenter(d, kInfo, f.ws->info().homeHandle())));
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::Home);
        CHECK_FALSE(f.ws->takeIntent()); // 꺼내면 비운다
        f.feed(click(paneCenter(d, kInfo, f.ws->info().resetHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::ResetLayout);

        // 단축키 검색 칸 — 누르면 그 패널이 포커스, 글자 입력 (IME) 자리는 창 좌표
        f.show(kShortcuts);
        f.feed(click(paneCenter(d, kShortcuts, f.ws->shortcuts().searchHandle())));
        CHECK(d.focusedPane() == kShortcuts);
        CHECK(d.textFocused());
        const uihost::TextInputState ti = d.textInput();
        CHECK(ti.active);
        REQUIRE(ti.caret);
        CHECK(ti.caret->x >= groupOf(d, kShortcuts).content.x);
        CHECK(ti.caret->y >= groupOf(d, kShortcuts).content.y);
        CHECK(f.ws->shortcuts().listedCount() == 3);
        f.feed(typed(U"저장"));
        CHECK(f.ws->shortcuts().listedCount() == 1);
        f.feed(key(Key::Enter)); // 검색 칸에서 Enter = 고른 명령 (팔레트와 같다)
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::RunCommand);
        CHECK(intent->command == "file.save");
        CHECK(f.saved == 0); // 실행은 Application 이 (기존 명령 표)

        // 콘솔 거르기 칸으로 — 키 · 글자는 이제 콘솔로 (단축키 검색은 그대로)
        f.feed(click(paneCenter(d, kConsole, f.ws->console().filterHandle())));
        CHECK(d.focusedPane() == kConsole);
        f.feed(typed(U"zz-없는-줄-zz"));
        CHECK(f.ws->console().listedCount() == 0);
        CHECK(f.ws->shortcuts().listedCount() == 1);

        // 배율 2 — 배치는 UI 단위로 같고, 창 좌표 클릭이 같은 단추에 닿는다
        f.show(kInfo);
        const gui::LayoutRect infoAt1 = groupOf(d, kInfo).bounds;
        f.ws->setScale(2.f);
        f.size = {2560, 1440};
        f.frame();
        CHECK(groupOf(d, kInfo).bounds.width == doctest::Approx(infoAt1.width));
        CHECK(groupOf(d, kInfo).bounds.height == doctest::Approx(infoAt1.height));
        f.feed(click(paneCenter(d, kInfo, f.ws->info().homeHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::Home);
    }

    TEST_CASE("console panel: recent log lines, filter, follow, arrow keys, copy the selected line") {
        Fixture f;
        DockWorkspace& d = f.dock();
        const std::string marker = std::format("dock-console-{}", std::random_device{}());
        for (int i = 0; i < 5; ++i) {
            log::warn("test", "{} 줄 {}", marker, i);
        }
        log::error("test", "{} 마지막", marker);
        f.frame(); // 새 줄은 다음 배치에 읽는다
        CHECK(f.ws->console().listedCount() >= 6);
        CHECK(f.ws->console().following());

        f.feed(click(paneCenter(d, kConsole, f.ws->console().filterHandle())));
        std::u32string m32;
        for (const char ch : marker) {
            m32.push_back(static_cast<char32_t>(ch));
        }
        f.feed(typed(m32));
        CHECK(f.ws->console().listedCount() == 6);

        // 목록을 눌러 포커스 · 고르기 → ↑ = 따라가기 끔, End = 맨 끝 (켬), Ctrl+C = 고른 줄 복사
        const Vec2 list = paneCenter(d, kConsole, f.ws->console().listHandle());
        f.feed(click(list));
        f.feed(key(Key::Up));
        CHECK_FALSE(f.ws->console().following());
        f.feed(key(Key::End));
        CHECK(f.ws->console().following());
        REQUIRE(f.ws->console().selectedLine());
        CHECK(f.ws->console().selectedLine()->find("[error]") != std::string::npos);
        f.feed(key(Key::C, Modifiers::kCtrl));
        CHECK(f.clipboard.find(marker) != std::string::npos);
        CHECK(f.clipboard.find("마지막") != std::string::npos);

        // 따라가기 단추 = 끄고 켜기
        f.feed(click(paneCenter(d, kConsole, f.ws->console().followHandle())));
        CHECK_FALSE(f.ws->console().following());
        f.feed(click(paneCenter(d, kConsole, f.ws->console().followHandle())));
        CHECK(f.ws->console().following());

        // 수준 (UI-R3-06) — 전부 → 경고 이상 → 오류만 → 전부 (ImGui 콘솔의 고르기와 같은 거르기)
        CHECK(editor::gui::ConsolePanel::lineLevel("[warn] [x] y") == 1);
        CHECK(editor::gui::ConsolePanel::lineLevel("[error] [x] y") == 2);
        CHECK(editor::gui::ConsolePanel::lineLevel("[info] [x] [error] 안") == 0); // 머리만 본다
        f.feed(click(paneCenter(d, kConsole, f.ws->console().levelHandle())));
        CHECK(f.ws->console().level() == 1);
        CHECK(f.ws->console().listedCount() == 6); // 경고 다섯 + 오류 하나
        f.feed(click(paneCenter(d, kConsole, f.ws->console().levelHandle())));
        CHECK(f.ws->console().level() == 2);
        CHECK(f.ws->console().listedCount() == 1);
        f.feed(click(paneCenter(d, kConsole, f.ws->console().levelHandle())));
        CHECK(f.ws->console().level() == 0);
        CHECK(f.ws->console().listedCount() == 6);

        // 복사 = 거른 줄 전부 (줄마다 개행)
        f.clipboard.clear();
        f.feed(click(paneCenter(d, kConsole, f.ws->console().copyHandle())));
        CHECK(std::count(f.clipboard.begin(), f.clipboard.end(), '\n') == 6);
        CHECK(f.clipboard.find("줄 0") != std::string::npos);

        // 지우기 = 지금까지의 줄을 숨긴다 (로그는 그대로) — 뒤에 온 줄은 보인다
        f.feed(click(paneCenter(d, kConsole, f.ws->console().clearHandle())));
        CHECK(f.ws->console().listedCount() == 0);
        log::warn("test", "{} 지운 뒤", marker);
        f.frame();
        CHECK(f.ws->console().listedCount() == 1);
    }

    TEST_CASE("build panel (UI-R3-07): report lines, profile picker, check and build intents, disabled without a project") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::BuildPanel& b = f.ws->build();
        // 콘솔 그룹의 둘째 탭 — 눌러 보이게
        f.feed(click(center(tabOf(d, kBuild).bounds)));
        REQUIRE(groupOf(d, kBuild).active == kBuild);

        // 프로젝트 없음 (홈) — 단추가 꺼져 있다
        CHECK_FALSE(b.model().available);
        f.feed(click(paneCenter(d, kBuild, b.checkHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        CHECK(b.lines().empty());

        editor::services::BuildReport report;
        report.checkOnly = true;
        report.ok = false;
        report.errors = {"content/x.json: 틀린 키"};
        report.warnings = {"부르지 않는 에셋 a.png"};
        report.groups = {"core — 3 개 · 120 바이트"};
        editor::gui::BuildPanelModel m;
        m.available = true;
        m.project = "D:/p/game";
        m.profiles = {"web", "desktop"};
        m.last = report;
        b.setModel(m);
        f.frame();
        REQUIRE(b.lines().size() == 4); // 요약 · 그룹 · 오류 · 경고 (ImGui 창과 같은 차례)
        CHECK(b.lines()[0].text == "검사 실패 — 오류 1 · 경고 1");
        CHECK(b.lines()[0].tone == editor::gui::BuildPanel::Tone::Error);
        CHECK(b.lines()[1].text == "에셋 그룹 core — 3 개 · 120 바이트");
        CHECK(b.lines()[2].tone == editor::gui::BuildPanel::Tone::Error);
        CHECK(b.lines()[3].tone == editor::gui::BuildPanel::Tone::Warning);

        // 검사 · 빌드 = 기존 명령
        f.feed(click(paneCenter(d, kBuild, b.checkHandle())));
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::RunCommand);
        CHECK(intent->command == "studio.check");
        f.feed(click(paneCenter(d, kBuild, b.buildHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->command == "studio.build");

        // 프로필 ‹ › — 0 (프로필 없이) → 1 web, 그리고 거꾸로 돌아 2 desktop
        CHECK(b.profileLabel() == "(프로필 없이)");
        f.feed(click(paneCenter(d, kBuild, b.nextHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::SelectProfile);
        CHECK(intent->value == 1);
        CHECK(b.profileLabel() == "web");
        f.feed(click(paneCenter(d, kBuild, b.prevHandle())));
        f.feed(click(paneCenter(d, kBuild, b.prevHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->value == 2);
        CHECK(b.profileLabel() == "desktop");

        // 빌드 중 — 단추가 꺼진다
        m.profileIndex = 2;
        m.running = true;
        b.setModel(m);
        f.frame();
        f.feed(click(paneCenter(d, kBuild, b.buildHandle())));
        CHECK_FALSE(f.ws->takeIntent());

        // 빌드 통과 보고 — 패키지 · digest 앞 16 자
        editor::services::BuildReport ok;
        ok.ok = true;
        ok.file = "D:/p/game/build/game.sbxpkg";
        ok.gameId = "me.game";
        ok.version = "1.2.0";
        ok.files = 7;
        ok.bytes = 4096;
        ok.digest = "0123456789abcdef0123456789abcdef";
        ok.seconds = 1.5;
        const auto lines = editor::gui::BuildPanel::reportLines(ok);
        REQUIRE(lines.size() == 3);
        CHECK(lines[0].text == "빌드 통과 — 오류 0 · 경고 0 (1.50 초)");
        CHECK(lines[0].tone == editor::gui::BuildPanel::Tone::Ok);
        CHECK(lines[1].text == "패키지 D:/p/game/build/game.sbxpkg");
        CHECK(lines[2].text == "me.game 1.2.0 · 파일 7 · 4096 바이트 · digest 0123456789abcdef…");
    }

    TEST_CASE("hierarchy panel (UI-R3-02): same service lines as the ImGui list — groups, search, select, Ctrl, double click, keys") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::HierarchyPanel& h = f.ws->hierarchy();
        REQUIRE(groupOf(d, kHierarchy).active == kHierarchy); // 장면 왼쪽 (혼자)

        // 프로젝트 없음 — 줄 없음 · 안내
        CHECK(h.lines().empty());
        CHECK(h.status().find("프로젝트가 열려 있지 않다") != std::string::npos);

        const std::string rabbit = "eco.rabbit";
        const std::string wolf = "eco.wolf";
        const std::vector<editor::HierarchyRow> rows{{1, 101, rabbit, {}}, {2, 102, rabbit, {}}, {3, 103, wolf, {}},
                                                     {4, kInvalidSaveId, {}, {}}};
        editor::EditorGroups groups;
        const std::array<SaveId, 1> wolves{103};
        REQUIRE(groups.create("wolves", wolves));
        const auto view = [&](std::vector<NetEntityId> selection) {
            editor::gui::HierarchyView v;
            v.available = true;
            v.rows = rows;
            v.groups = &groups;
            v.selection = std::move(selection);
            v.canDelete = true;
            h.setView(std::move(v));
            f.frame();
        };
        view({});
        // 서비스 줄 그대로 — 그룹 머리 · 그 안의 개체 · 그룹 없는 개체 (rows 차례)
        REQUIRE(h.lines().size() == 5);
        CHECK(h.lines()[0].group);
        CHECK(h.lineText(0) == "▾ wolves  (1)");
        CHECK(h.lineText(1) == "eco.wolf #3");
        CHECK(h.lines()[1].inGroup);
        CHECK(h.lineText(2) == "eco.rabbit #1");
        CHECK(h.lineText(4) == "개체 #4");
        CHECK(h.shownEntities() == 4);
        CHECK(h.status() == "개체 4 / 4 (관심 영역 안) · 선택 0");

        // 줄의 창 좌표 — 그룹 내용 원점 + 목록 상자 + 줄
        const auto rowAt = [&](usize line) {
            const gui::DockGroupBox g = groupOf(d, kHierarchy);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kHierarchy)->lastLayout()->boxes()) {
                if (b.component == h.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = h.rowBounds(line);
            REQUIRE(r);
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };
        // 누르기 = 그것만 고르기
        f.feed(click(rowAt(2)));
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::SelectEntities);
        CHECK(intent->entities == std::vector<u32>{1});
        view({1});
        CHECK(h.status() == "개체 4 / 4 (관심 영역 안) · 선택 1");
        // 같은 줄을 곧 다시 = 카메라 맞추기
        f.feed(click(rowAt(2)));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::FocusSelection);
        // Ctrl+누르기 = 더하기 (포커스가 다른 패널이어도 Ctrl 이 온다 — 수정자 키는 모든 패널로)
        f.feed(click(paneCenter(d, kConsole, f.ws->console().filterHandle()))); // 포커스를 콘솔로
        (void)f.ws->takeIntent();
        f.feed(KeyDown{Key::LeftCtrl, 0, Modifiers{Modifiers::kCtrl}, false});
        f.feed(click(rowAt(3)));
        f.feed(KeyUp{Key::LeftCtrl, 0, Modifiers{}});
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::SelectEntities);
        CHECK(intent->entities == std::vector<u32>{1, 2});
        view({1, 2});
        // 그룹 머리 = 접기 의도 (Editor 의 그룹은 앱이 바꾼다 — 여기서는 직접)
        f.feed(click(rowAt(0)));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::ToggleGroup);
        CHECK(intent->command == "wolves");
        REQUIRE(groups.setCollapsed("wolves", true));
        view({1, 2});
        REQUIRE(h.lines().size() == 4); // 접힌 그룹의 개체는 빠진다
        CHECK(h.lineText(0) == "▸ wolves  (1)");

        // 키 — ↓ = 다음 개체만, F = 맞추기, Delete = 지우기
        f.feed(click(rowAt(1)));
        (void)f.ws->takeIntent();
        f.feed(key(Key::Down));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->entities == std::vector<u32>{2});
        f.feed(key(Key::F));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::FocusSelection);
        f.feed(key(Key::Delete));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::DeleteSelection);

        // 묶기 — 이름을 쓰면 켜진다, 빼기
        f.feed(click(paneCenter(d, kHierarchy, h.groupHandle())));
        CHECK_FALSE(f.ws->takeIntent()); // 이름이 없다
        f.feed(click(paneCenter(d, kHierarchy, h.groupNameHandle())));
        f.feed(typed(U"rabbits"));
        f.feed(click(paneCenter(d, kHierarchy, h.groupHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::GroupSelection);
        CHECK(intent->command == "rabbits");
        f.feed(click(paneCenter(d, kHierarchy, h.ungroupHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::UngroupSelection);

        // 검색 — 서비스 규칙 (낱말 · #번호 · group:)
        f.feed(click(paneCenter(d, kHierarchy, h.searchHandle())));
        f.feed(typed(U"#2"));
        CHECK(h.shownEntities() == 1);
        f.feed(key(Key::A, Modifiers::kCtrl));
        f.feed(typed(U"rabbit"));
        CHECK(h.shownEntities() == 2);
    }

    TEST_CASE("hierarchy panel (UI-R3-11): 오른쪽 누르기 = 맥락 메뉴 — 개체 (이것만 · 맞추기 · 지우기), 그룹 (접기 · 지우기), 빈 곳 · Esc") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::HierarchyPanel& h = f.ws->hierarchy();
        const std::vector<editor::HierarchyRow> rows{{1, 101, "eco.rabbit", {}}, {2, 102, "eco.rabbit", {}}, {3, 103, "eco.wolf", {}}};
        editor::EditorGroups groups;
        const std::array<SaveId, 1> wolves{103};
        REQUIRE(groups.create("wolves", wolves));
        bool canDelete = true;
        const auto view = [&](std::vector<NetEntityId> selection) {
            editor::gui::HierarchyView v;
            v.available = true;
            v.rows = rows;
            v.groups = &groups;
            v.selection = std::move(selection);
            v.canDelete = canDelete;
            h.setView(std::move(v));
            f.frame();
        };
        view({1, 2});
        REQUIRE(h.lines().size() == 4); // wolves 머리 · wolf · rabbit 둘
        const auto rowAt = [&](usize line) {
            const gui::DockGroupBox g = groupOf(d, kHierarchy);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kHierarchy)->lastLayout()->boxes()) {
                if (b.component == h.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = h.rowBounds(line);
            REQUIRE(r);
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };
        const auto rightClick = [&](Vec2 p) {
            f.feed(std::vector<PlatformEvent>{MouseMove{p, {}}, MouseButtonDown{MouseButton::Right, p, 1}, MouseButtonUp{MouseButton::Right, p}});
        };
        const auto itemAt = [&](usize index) { // 맥락 메뉴의 줄 (separator 9 · 항목 28 — 메뉴 바와 같은 MenuMetrics)
            const auto layers = d.menuLayers();
            REQUIRE(layers.size() == 1);
            CHECK(layers[0].kind == gui::OverlayKind::context_menu);
            return Vec2{static_cast<f32>(layers[0].bounds.x + 20), static_cast<f32>(layers[0].bounds.y + 4 + 28.0 * static_cast<double>(index) + 14)};
        };
        // 고른 줄 (rabbit #2) — 선택은 그대로, 메뉴: 이것만 · 맞추기 · (구분선) · 지우기
        rightClick(rowAt(3));
        CHECK_FALSE(f.ws->takeIntent()); // 고른 줄이라 선택을 바꾸지 않는다 — 이번에 메뉴를 연다
        REQUIRE(d.menuOpen());
        REQUIRE(d.menuLayers()[0].item_count == 4);
        f.feed(click(itemAt(0)));
        CHECK_FALSE(d.menuOpen());
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::SelectEntities);
        CHECK(intent->entities == std::vector<u32>{2}); // 이것만
        view({2});
        // 고르지 않은 줄 (rabbit #1) — 그것만 고르고 연다, 맞추기
        rightClick(rowAt(2));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::SelectEntities);
        CHECK(intent->entities == std::vector<u32>{1});
        REQUIRE(d.menuOpen());
        view({1});
        f.feed(click(itemAt(1)));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::FocusSelection);
        // 지우기 — 구분선 뒤 (28 × 2 + 9)
        rightClick(rowAt(2));
        (void)f.ws->takeIntent();
        const auto layer = d.menuLayers().at(0);
        f.feed(click(Vec2{static_cast<f32>(layer.bounds.x + 20), static_cast<f32>(layer.bounds.y + 4 + 28.0 * 2 + 9 + 14)}));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::DeleteSelection);
        // 권한이 없으면 지우기는 꺼진다 — 눌러도 그대로
        canDelete = false;
        view({1});
        rightClick(rowAt(2));
        (void)f.ws->takeIntent();
        const auto layer2 = d.menuLayers().at(0);
        f.feed(click(Vec2{static_cast<f32>(layer2.bounds.x + 20), static_cast<f32>(layer2.bounds.y + 4 + 28.0 * 2 + 9 + 14)}));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(key(Key::Escape));
        CHECK_FALSE(d.menuOpen());
        // 그룹 머리 — 접기 · 그룹 지우기 (개체는 그대로)
        rightClick(rowAt(0));
        CHECK_FALSE(f.ws->takeIntent()); // 그룹 줄은 선택을 바꾸지 않는다
        REQUIRE(d.menuOpen());
        REQUIRE(d.menuLayers()[0].item_count == 2);
        f.feed(click(itemAt(1)));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::RemoveGroup);
        CHECK(intent->command == "wolves");
        rightClick(rowAt(0));
        (void)f.ws->takeIntent();
        f.feed(click(itemAt(0)));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::ToggleGroup);
        // 빈 곳 — 메뉴 없음
        const gui::DockGroupBox g = groupOf(d, kHierarchy);
        rightClick(Vec2{static_cast<f32>(g.content.x + 30), static_cast<f32>(g.content.y + g.content.height - 6)});
        CHECK_FALSE(f.ws->takeIntent());
        CHECK_FALSE(d.menuOpen());
    }

    TEST_CASE("project explorer (UI-R3-01): 트리 · 접기 · 거르기 · 맥락 메뉴 (새 폴더 · 새 스크립트 · 이름 바꾸기 · 복제 · 휴지통 · 경로 "
              "복사) · 지킴 경로 · 끌어다 놓기 · 열기 의도") {
        namespace fs = std::filesystem;
        const fs::path dir = fs::temp_directory_path() / "sbx-tests" / "gui-project-explorer";
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir / "content/eco/scripts");
        fs::create_directories(dir / "docs");
        std::ofstream(dir / "content/eco/scripts/rules.ts") << "export {}\n";
        std::ofstream(dir / "docs/notes.txt") << "n";
        std::ofstream(dir / "readme.txt") << "r";

        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ProjectExplorerPanel& x = f.ws->explorer();
        CHECK(sameGroup(d, kExplorerPane, kHierarchy)); // 목록 뒤 탭 — 앞은 목록 그대로
        CHECK(groupOf(d, kHierarchy).active == kHierarchy);
        (void)d.layout().select(kExplorerPane);
        f.frame();
        REQUIRE(groupOf(d, kExplorerPane).active == kExplorerPane);
        CHECK(x.lines().empty()); // 프로젝트가 없다
        x.setProject(dir);
        f.frame();
        const auto rels = [&] {
            std::vector<std::string> out;
            for (usize i = 0; i < x.lines().size(); ++i) {
                out.push_back(x.entryOf(i).rel);
            }
            return out;
        };
        // 폴더 먼저 · 이름 순 (listProjectFiles — ImGui 창과 같은 서비스)
        CHECK(rels() == std::vector<std::string>{"content", "content/eco", "content/eco/scripts", "content/eco/scripts/rules.ts", "docs",
                                                 "docs/notes.txt", "readme.txt"});
        CHECK(x.lineText(4) == "▾ docs");
        const auto rowAt = [&](std::string_view rel) {
            const std::optional<usize> line = x.lineOf(rel);
            REQUIRE(line);
            const gui::DockGroupBox g = groupOf(d, kExplorerPane);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kExplorerPane)->lastLayout()->boxes()) {
                if (b.component == x.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = x.rowBounds(*line);
            REQUIRE(r);
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };
        const auto rightClick = [&](Vec2 p) {
            f.feed(std::vector<PlatformEvent>{MouseMove{p, {}}, MouseButtonDown{MouseButton::Right, p, 1}, MouseButtonUp{MouseButton::Right, p}});
            (void)f.ws->takeIntent(); // 작업 공간이 패널의 메뉴를 연다
        };
        // 맥락 메뉴의 줄 — before = 그 앞 구분선 수 (separator 9 · 항목 28)
        const auto itemAt = [&](usize index, usize before = 0) {
            const auto layers = d.menuLayers();
            REQUIRE(layers.size() == 1);
            return Vec2{static_cast<f32>(layers[0].bounds.x + 20),
                        static_cast<f32>(layers[0].bounds.y + 4 + 28.0 * static_cast<double>(index - before) + 9.0 * static_cast<double>(before) + 14)};
        };

        // 누르기 = 고르기, 두 번 = 폴더 접기
        f.feed(click(rowAt("docs")));
        CHECK(x.selected() == "docs");
        f.feed(click(rowAt("docs")));
        CHECK(x.lineText(4) == "▸ docs");
        CHECK(x.lines().size() == 6);
        // 거르기 — 맞는 것의 위 폴더도 남고, 거르는 중에는 접은 폴더도 편다
        f.feed(click(paneCenter(d, kExplorerPane, x.filterHandle())));
        f.feed(typed(U"notes"));
        CHECK(rels() == std::vector<std::string>{"docs", "docs/notes.txt"});
        for (int i = 0; i < 5; ++i) {
            f.feed(key(Key::Backspace));
        }
        CHECK(x.lines().size() == 6);
        // Enter = 펴기 (목록에 포커스)
        f.feed(click(rowAt("docs")));
        f.feed(key(Key::Enter));
        CHECK(x.lines().size() == 7);

        // 맥락 메뉴 › 새 폴더 — 위의 한 줄 칸에 이름, Enter
        rightClick(rowAt("docs"));
        REQUIRE(d.menuOpen());
        CHECK(d.menuLayers()[0].item_count == 6); // 새 폴더 · 이름 바꾸기 · 복제 · 휴지통 · (구분선) · 경로 복사
        f.feed(click(itemAt(0)));
        CHECK_FALSE(f.ws->takeIntent()); // 일 = 묻기 (의도는 아직)
        REQUIRE(x.asking());
        f.frame();
        f.feed(typed(U"art"));
        f.feed(key(Key::Enter));
        CHECK_FALSE(x.asking());
        CHECK(fs::is_directory(dir / "docs/art"));
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::ProjectFilesChanged);
        CHECK(intent->command == "docs/art");
        CHECK(x.lineOf("docs/art").has_value()); // 다시 훑었다

        // F2 = 이름 바꾸기 (지금 이름이 칸에 — 모두 골라 있어 치면 바뀐다)
        f.feed(click(rowAt("readme.txt")));
        f.feed(key(Key::F2));
        REQUIRE(x.asking());
        f.feed(typed(U"guide.txt"));
        f.feed(key(Key::Enter));
        CHECK(fs::exists(dir / "guide.txt"));
        CHECK_FALSE(fs::exists(dir / "readme.txt"));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::ProjectFilesChanged);
        CHECK(intent->command == "guide.txt");
        CHECK(intent->text == "readme.txt");

        // 파일 메뉴 — 열기 · 이름 바꾸기 · 복제 · 휴지통 · (구분선) · 경로 복사
        rightClick(rowAt("guide.txt"));
        REQUIRE(d.menuLayers()[0].item_count == 6);
        f.feed(click(itemAt(5, 1)));
        (void)f.ws->takeIntent();
        CHECK(f.clipboard == "guide.txt");
        CHECK(x.status() == "경로를 복사했다: guide.txt");
        rightClick(rowAt("guide.txt"));
        f.feed(click(itemAt(2))); // 복제
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->command == "guide_copy.txt");
        CHECK(fs::exists(dir / "guide_copy.txt"));

        // Delete = 휴지통 — 한 번 더 묻는 메뉴 (머리 · (구분선) · 휴지통으로 · 참조가 있어도 · 그만)
        f.frame();
        f.feed(click(rowAt("guide_copy.txt")));
        f.feed(key(Key::Delete));
        (void)f.ws->takeIntent();
        REQUIRE(d.menuOpen());
        CHECK(d.menuLayers()[0].item_count == 5);
        f.feed(click(itemAt(2, 1)));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::ProjectFilesChanged);
        CHECK(intent->command.empty());
        CHECK(intent->text == "guide_copy.txt");
        CHECK_FALSE(fs::exists(dir / "guide_copy.txt"));
        f.frame();
        CHECK_FALSE(x.lineOf(".sandbox").has_value()); // 휴지통 (숨김 폴더) 은 트리에 없다

        // 지킴 경로 (content) — 이름 바꾸기 · 복제 · 휴지통은 꺼짐
        rightClick(rowAt("content"));
        REQUIRE(d.menuLayers()[0].item_count == 6);
        f.feed(click(itemAt(1)));
        (void)f.ws->takeIntent();
        CHECK_FALSE(x.asking());
        f.feed(key(Key::Escape));
        CHECK_FALSE(d.menuOpen());
        CHECK(fs::is_directory(dir / "content"));

        // 팩 폴더 — 새 스크립트 (자리만 — 앱이 틀로 만든다)
        rightClick(rowAt("content/eco"));
        REQUIRE(d.menuLayers()[0].item_count == 7);
        f.feed(click(itemAt(1)));
        (void)f.ws->takeIntent();
        REQUIRE(x.asking());
        f.feed(typed(U"spawn"));
        f.feed(key(Key::Enter));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::NewScriptFile);
        CHECK(intent->command == "content/eco/scripts/spawn.ts");
        CHECK_FALSE(fs::exists(dir / "content/eco/scripts/spawn.ts"));

        // Esc = 묻기 그만
        x.askRename("docs");
        f.frame();
        REQUIRE(x.asking());
        f.feed(key(Key::Escape));
        CHECK_FALSE(x.asking());
        CHECK(fs::is_directory(dir / "docs"));

        // 끌어다 놓기 — 파일을 폴더 줄에 (자기 아래 · 같은 자리는 거절은 서비스)
        f.frame();
        const Vec2 from = rowAt("docs/notes.txt");
        const Vec2 to = rowAt("content/eco");
        f.feed(std::vector<PlatformEvent>{MouseMove{from, {}}, MouseButtonDown{MouseButton::Left, from, 1}});
        f.feed(MouseMove{Vec2{from.x, from.y + 8}, {}});
        f.feed(MouseMove{to, {}});
        CHECK(x.dragging());
        CHECK(x.dropLine() == x.lineOf("content/eco"));
        f.feed(MouseButtonUp{MouseButton::Left, to});
        CHECK_FALSE(x.dragging());
        CHECK(fs::exists(dir / "content/eco/notes.txt"));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::ProjectFilesChanged);
        CHECK(intent->command == "content/eco/notes.txt");
        CHECK(intent->text == "docs/notes.txt");

        // 두 번 누르기 = 파일 열기 의도 (종류 = 스크립트)
        f.frame();
        f.feed(click(rowAt("content/eco/scripts/rules.ts")));
        f.feed(click(rowAt("content/eco/scripts/rules.ts")));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::OpenProjectFile);
        CHECK(intent->command == "content/eco/scripts/rules.ts");
        CHECK(intent->value == static_cast<int>(editor::services::ProjectFileKind::Script));

        x.setProject({});
        f.frame();
        CHECK(x.lines().empty());
        fs::remove_all(dir, ec);
    }

    TEST_CASE("project explorer (UI-R3-10): 목록 밖에 놓기 — UI 디자이너 = 고른 image 의 material, 장면 = DropAssetOnScene, 그 밖 · 에셋 "
              "아님 = 상태 줄, Esc = 그만") {
        namespace fs = std::filesystem;
        using editor::gui::GameUiDesignerPanel;
        using editor::services::UiNodePath;
        const fs::path root = fs::temp_directory_path() / std::format("sbx_gui_explorer_drop_{}", std::random_device{}());
        const fs::path uiDir = root / "content" / "ecosystem" / "presentation" / "ui";
        fs::create_directories(uiDir);
        const fs::path src = fs::path(SBX_SAMPLES_DIR) / "rabbit_guard" / "content" / "ecosystem" / "presentation" / "ui";
        fs::copy_file(src / "hud.json", uiDir / "hud.json"); // 첫 자식 = image
        fs::copy_file(src / "styles.json", uiDir / "styles.json");
        fs::create_directories(root / "assets");
        std::ofstream(root / "assets" / "hero.png", std::ios::binary) << "A";
        REQUIRE(asset::importAssets(root, [] { return std::string(32, 'c'); }).has_value());
        const std::string heroId(32, 'c');
        std::ofstream(root / "notes.txt") << "n";

        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ProjectExplorerPanel& x = f.ws->explorer();
        GameUiDesignerPanel& ui = f.ws->uiDesigner();
        editor::services::UndoService undo;
        editor::services::DocumentService docs(&undo);
        editor::services::UiDesignService design(docs);
        ui.setService(&design);
        ui.setFiles(editor::services::uiDocumentFiles(root));
        f.show(kUiDesigner);
        f.feed(click(paneCenter(d, kUiDesigner, ui.handleOf(GameUiDesignerPanel::Part::DocNext))));
        REQUIRE(design.isOpen());
        {
            const gui::DockGroupBox g = groupOf(d, kUiDesigner);
            gui::LayoutRect lb{};
            for (const gui::LayoutBox& b : d.paneHost(kUiDesigner)->lastLayout()->boxes()) {
                if (b.component == ui.handleOf(GameUiDesignerPanel::Part::Tree)) {
                    lb = b.bounds;
                }
            }
            const auto row = ui.treeRowBounds(1);
            REQUIRE(row);
            f.feed(click(center({g.content.x + lb.x + row->x, g.content.y + lb.y + row->y, row->width, row->height}, d.scale())));
        }
        REQUIRE(ui.selected() == UiNodePath{0});
        f.show(kExplorerPane);
        x.setProject(root);
        f.frame();
        REQUIRE(x.lineOf("assets/hero.png").has_value());

        const auto rowAt = [&](std::string_view rel) {
            const std::optional<usize> line = x.lineOf(rel);
            REQUIRE(line);
            const gui::DockGroupBox g = groupOf(d, kExplorerPane);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kExplorerPane)->lastLayout()->boxes()) {
                if (b.component == x.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = x.rowBounds(*line);
            REQUIRE(r);
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height}, d.scale());
        };
        const auto dragTo = [&](std::string_view rel, Vec2 to) {
            const Vec2 from = rowAt(rel);
            f.feed(std::vector<PlatformEvent>{MouseMove{from, {}}, MouseButtonDown{MouseButton::Left, from, 1}});
            f.feed(MouseMove{Vec2{from.x, from.y + 8}, {}});
            f.feed(MouseMove{to, {}});
            CHECK(x.draggingOutside()); // 다른 패널 위에서도 탐색기가 포인터를 쥔다
            f.feed(MouseButtonUp{MouseButton::Left, to});
            CHECK_FALSE(x.dragging());
            return f.ws->takeIntent();
        };

        // UI 디자이너 (장면 그룹의 앞 탭) — 고른 image 노드의 material (ImGui 창과 같은 services::dropAssetOnUiImage)
        const Vec2 designer = center(groupOf(d, kUiDesigner).content, d.scale());
        CHECK_FALSE(dragTo("assets/hero.png", designer)); // 작업 공간 안에서 끝난다
        CHECK(ui.status() == "머티리얼을 넣었다");
        const auto image = design.node(UiNodePath{0});
        REQUIRE(image);
        CHECK(image->value("material", std::string()) == "ecosystem/hero");
        CHECK(fs::exists(root / "content" / "ecosystem" / "presentation" / "materials.json"));
        CHECK(x.status() == "UI 디자이너 — 머티리얼을 넣었다");
        // 에셋이 아닌 파일 — 거절 (상태 줄)
        CHECK_FALSE(dragTo("notes.txt", designer));
        CHECK(x.statusError());
        CHECK(x.status() == "notes.txt — id 가 있는 에셋 (assets/ 의 그림) 만 놓는다");

        // 장면 — 앱에 가는 의도 (에셋 id · 창 논리 좌표)
        f.show(kScene);
        const Vec2 scene = center(groupOf(d, kScene).content, d.scale());
        auto intent = dragTo("assets/hero.png", scene);
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::DropAssetOnScene);
        CHECK(intent->command == heroId);
        CHECK(intent->text == "assets/hero.png");
        CHECK(intent->at.x == doctest::Approx(scene.x).epsilon(0.01));
        CHECK(intent->at.y == doctest::Approx(scene.y).epsilon(0.01));

        // 놓을 수 없는 패널 (콘솔) — 상태 줄
        const Vec2 console = center(groupOf(d, kConsole).content, d.scale());
        CHECK_FALSE(dragTo("assets/hero.png", console));
        CHECK(x.status() == "여기에는 놓을 수 없다 — 장면 (그림의 개체) · UI 디자이너 (image) 에 놓는다");

        // Esc = 끌기 그만 — 놓아도 아무 일 없다
        const Vec2 from = rowAt("assets/hero.png");
        f.feed(std::vector<PlatformEvent>{MouseMove{from, {}}, MouseButtonDown{MouseButton::Left, from, 1}});
        f.feed(MouseMove{Vec2{from.x, from.y + 8}, {}});
        f.feed(MouseMove{scene, {}});
        REQUIRE(x.draggingOutside());
        f.feed(key(Key::Escape));
        CHECK_FALSE(x.dragging());
        f.feed(MouseButtonUp{MouseButton::Left, scene});
        CHECK_FALSE(f.ws->takeIntent());
        CHECK(fs::exists(root / "assets" / "hero.png"));
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    TEST_CASE("asset panel (UI-R3-04, ADR-0283): 썸네일 (그림 저장소 · DrawImage) · 거르기 · 가져오기 · 옮기기 · 다시 읽기 · 지우기 (쓰는 곳이면 "
              "묻기) · 장면에 끌어 놓기") {
        namespace fs = std::filesystem;
        using editor::gui::AssetBrowserPanel;
        const fs::path root = fs::temp_directory_path() / std::format("sbx_gui_assets_{}", std::random_device{}());
        fs::create_directories(root / "assets" / "art");
        std::ofstream(root / "assets" / "art" / "hero.png", std::ios::binary) << "H";
        std::ofstream(root / "assets" / "art" / "tree.png", std::ios::binary) << "T";
        u32 n = 0;
        REQUIRE(asset::importAssets(root, [&] { return std::format("{:032x}", ++n); }).has_value());
        std::ofstream(root / "assets" / "art" / "rock.png", std::ios::binary) << "R"; // id 없음 (.meta 없음)
        fs::create_directories(root / "content" / "game" / "presentation");
        std::ofstream(root / "content" / "game" / "pack.json") << R"({"id": "game", "version": "0.1.0"})";
        std::ofstream(root / "content" / "game" / "presentation" / "materials.json")
            << R"({"materials": {"game/hero": {"sprite": "assets/art/hero.png"}}})";

        // 그림 저장소 — 시험의 디코더 (파일 첫 글자로 색, 64 × 32 — 긴 변 48 로 줄어든다)
        uihost::GuiImageStore store;
        store.setLoader([](const fs::path& file) -> Expected<uihost::GuiPixels> {
            std::ifstream in(file, std::ios::binary);
            const char c = static_cast<char>(in.get());
            uihost::GuiPixels px{64, 32, std::vector<u8>(64 * 32 * 4, 255)};
            for (usize i = 0; i < px.rgba.size(); i += 4) {
                px.rgba[i] = static_cast<u8>(c);
            }
            return px;
        });
        Fixture f;
        DockWorkspace& d = f.dock();
        f.ws->setImages(&store);
        AssetBrowserPanel& a = f.ws->assets();
        CHECK(sameGroup(d, StudioWorkspace::kAssets, kExplorerPane)); // 프로젝트 뒤 탭
        f.show(StudioWorkspace::kAssets);
        a.setProject(root);
        f.frame();
        REQUIRE(a.scan().assets.size() == 2);
        CHECK(a.scan().unidentified.size() == 1);
        REQUIRE(a.shown().size() == 2);
        CHECK(a.shown()[0]->path == "assets/art/hero.png"); // 경로 순 (services::filterAssets — ImGui 창과 같은 함수)
        CHECK(a.referencesOf("assets/art/hero.png") == 1);
        // 보이는 줄의 썸네일 — 저장소에 한 번씩 (긴 변 48)
        const graphics_ui::core::ImageHandle hero = a.thumbnailOf("assets/art/hero.png");
        REQUIRE(static_cast<bool>(hero));
        REQUIRE(store.find(hero) != nullptr);
        CHECK(store.find(hero)->pixels.width == 48);
        CHECK(store.find(hero)->pixels.height == 24);
        CHECK(store.find(hero)->pixels.rgba[0] == 'H');
        const usize loads = store.loads();
        CHECK(loads == 2);
        // 패널의 그리기에 DrawImage (그 핸들) 가 있다
        const auto& drawn = f.frame();
        usize images = 0;
        for (const auto& pane : drawn.panes) {
            if (pane.id == StudioWorkspace::kAssets && pane.list != nullptr) {
                for (const graphics_ui::core::RenderCommand& c : pane.list->commands()) {
                    if (const auto* img = std::get_if<graphics_ui::core::DrawImage>(&c)) {
                        images += img->image == hero || img->image == a.thumbnailOf("assets/art/tree.png") ? 1 : 0;
                    }
                }
            }
        }
        CHECK(images == 2);
        CHECK(store.loads() == loads); // frame 마다 다시 읽지 않는다

        // 거르기
        f.feed(click(paneCenter(d, StudioWorkspace::kAssets, a.filterHandle())));
        f.feed(typed(U"TREE"));
        REQUIRE(a.shown().size() == 1);
        CHECK(a.shown()[0]->path == "assets/art/tree.png");
        for (int i = 0; i < 4; ++i) {
            f.feed(key(Key::Backspace));
        }
        CHECK(a.shown().size() == 2);

        // 가져오기 (id 없음 1) — 단추
        f.feed(click(paneCenter(d, StudioWorkspace::kAssets, a.importHandle())));
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::ProjectFilesChanged);
        f.frame();
        CHECK(a.scan().assets.size() == 3);
        CHECK(a.scan().unidentified.empty());
        CHECK(a.status() == "1 개에 id 를 붙였다 (.meta)");

        const auto rowAt = [&](std::string_view path) {
            usize line = a.shown().size();
            for (usize i = 0; i < a.shown().size(); ++i) {
                if (a.shown()[i]->path == path) {
                    line = i;
                }
            }
            REQUIRE(line < a.shown().size());
            const gui::DockGroupBox g = groupOf(d, StudioWorkspace::kAssets);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(StudioWorkspace::kAssets)->lastLayout()->boxes()) {
                if (b.component == a.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = a.rowBounds(line);
            REQUIRE(r);
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height}, d.scale());
        };
        // 누르기 = 고르기 (새 경로 칸에 그 경로), ↓ = 다음
        f.feed(click(rowAt("assets/art/hero.png")));
        CHECK(a.selected() == "assets/art/hero.png");
        f.frame();
        f.feed(key(Key::Down));
        CHECK(a.selected() == "assets/art/rock.png");
        f.feed(key(Key::Up));
        CHECK(a.selected() == "assets/art/hero.png");
        f.frame();

        // 다시 읽기 — 앱이 스프라이트를 다시 올리는 의도 (경로 · id)
        const std::string heroId = std::format("{:032x}", 1);
        f.feed(click(paneCenter(d, StudioWorkspace::kAssets, a.reloadHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::ProjectFilesChanged);
        CHECK(intent->command == "assets/art/hero.png");
        CHECK(intent->asset == heroId);

        // 옮기기 — 경로 참조를 고쳐 쓴다 (asset::moveAsset), 의도 = 새 경로 · 옛 경로 · id
        a.moveSelected("assets/hero_moved.png");
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->command == "assets/hero_moved.png");
        CHECK(intent->text == "assets/art/hero.png");
        CHECK(intent->asset == heroId);
        CHECK(fs::exists(root / "assets" / "hero_moved.png"));
        CHECK(a.status() == "옮겼다 — 경로 참조 1 개를 고쳤다");
        f.frame();
        CHECK(a.selected() == "assets/hero_moved.png");
        CHECK(a.referencesOf("assets/hero_moved.png") == 1);

        // 지우기 — 쓰는 곳이 있으면 한 번 더 묻는 메뉴, 그 항목 = 휴지통으로 (force)
        f.feed(click(paneCenter(d, StudioWorkspace::kAssets, a.deleteHandle())));
        CHECK(fs::exists(root / "assets" / "hero_moved.png"));
        CHECK_FALSE(f.ws->takeIntent()); // 작업 공간이 패널 메뉴를 연다
        REQUIRE(d.menuLayers().size() == 1);
        (void)f.feed(key(Key::Escape));
        a.deleteSelected(true);
        CHECK_FALSE(fs::exists(root / "assets" / "hero_moved.png"));
        CHECK(a.status().starts_with("휴지통으로 옮겼다"));
        CHECK(a.selected().empty());
        CHECK_FALSE(store.find("asset:assets/hero_moved.png"));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::ProjectFilesChanged);
        f.frame();
        REQUIRE(a.scan().assets.size() == 2);

        // 장면에 끌어 놓기 — 탐색기와 같은 DropAssetOnScene (value = 끈 패널 — 결과 줄이 이 패널로)
        f.show(StudioWorkspace::kAssets);
        f.frame();
        const Vec2 from = rowAt("assets/art/tree.png");
        (void)d.layout().select(kScene);
        f.frame();
        (void)d.layout().select(StudioWorkspace::kAssets);
        f.frame();
        const Vec2 scene = center(groupOf(d, kScene).content, d.scale());
        f.feed(std::vector<PlatformEvent>{MouseMove{from, {}}, MouseButtonDown{MouseButton::Left, from, 1}});
        f.feed(MouseMove{Vec2{from.x, from.y + 8}, {}});
        f.feed(MouseMove{scene, {}});
        CHECK(a.dragging());
        f.feed(MouseButtonUp{MouseButton::Left, scene});
        CHECK_FALSE(a.dragging());
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::DropAssetOnScene);
        CHECK(intent->command == std::format("{:032x}", 2));
        CHECK(intent->text == "assets/art/tree.png");
        CHECK(intent->value == static_cast<int>(StudioWorkspace::kAssets));
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    TEST_CASE("workspace (UI-R3-10, ADR-0275): 바깥 (OS) 파일 놓기 — 탐색기 = 그 자리의 폴더, 장면 = assets (그림의 개체), 그 밖 · 프로젝트 "
              "밖 = 상태 줄") {
        namespace fs = std::filesystem;
        const fs::path root = fs::temp_directory_path() / std::format("sbx_gui_os_drop_{}", std::random_device{}());
        fs::create_directories(root / "assets" / "art");
        fs::create_directories(root / "content" / "mine");
        std::ofstream(root / "assets" / "art" / "a.png", std::ios::binary) << "A";
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ProjectExplorerPanel& x = f.ws->explorer();
        const std::vector<std::string> paths{"C:/outside/pic.png", "C:/outside/notes.txt"};
        const auto toPoint = [](Vec2 v) { return gui::LayoutPoint{v.x, v.y}; };
        f.show(kExplorerPane);
        x.setProject(root);
        f.frame();
        REQUIRE(x.lineOf("assets/art").has_value());

        // 프로젝트 밖 (홈) — 상태 줄만
        f.ws->dropExternalFiles(toPoint(center(groupOf(d, kExplorerPane).content, d.scale())), paths);
        CHECK_FALSE(f.ws->takeIntent());
        CHECK(x.statusError());
        CHECK(x.status() == "바깥 파일은 프로젝트 안에서 놓는다");

        f.ws->setInWorld(true);
        f.frame();
        const auto rowAt = [&](std::string_view rel) {
            const std::optional<usize> line = x.lineOf(rel);
            REQUIRE(line);
            const gui::DockGroupBox g = groupOf(d, kExplorerPane);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kExplorerPane)->lastLayout()->boxes()) {
                if (b.component == x.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = x.rowBounds(*line);
            REQUIRE(r);
            return toPoint(center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height}, d.scale()));
        };
        const auto take = [&] {
            auto i = f.ws->takeIntent();
            REQUIRE(i);
            CHECK(i->kind == WorkspaceIntent::Kind::ImportExternalFiles);
            return *i;
        };
        // 탐색기 — 폴더 줄 = 그 폴더, 파일 줄 = 그 위 폴더
        f.ws->dropExternalFiles(rowAt("assets/art"), paths);
        WorkspaceIntent i = take();
        CHECK(i.command == "assets/art");
        CHECK(i.value == 0);
        REQUIRE(i.json.is_array());
        CHECK(i.json.size() == 2);
        CHECK(i.json[0] == "C:/outside/pic.png");
        f.ws->dropExternalFiles(rowAt("assets/art/a.png"), paths);
        CHECK(take().command == "assets/art");
        f.ws->dropExternalFiles(rowAt("content"), paths);
        CHECK(take().command == "content");
        // 빈 곳 = assets
        {
            const gui::DockGroupBox g = groupOf(d, kExplorerPane);
            f.ws->dropExternalFiles(toPoint(Vec2{static_cast<f32>((g.content.x + g.content.width / 2) * d.scale()),
                                                 static_cast<f32>((g.content.y + g.content.height - 4) * d.scale())}),
                                    paths);
            CHECK(take().command == "assets");
        }
        // 장면 — assets 에 넣고 그 자리 (창 논리 좌표) 의 개체
        f.show(kScene);
        const gui::LayoutPoint scene = toPoint(center(groupOf(d, kScene).content, d.scale()));
        f.ws->dropExternalFiles(scene, paths);
        i = take();
        CHECK(i.command == "assets");
        CHECK(i.value == 1);
        CHECK(i.at.x == doctest::Approx(scene.x));
        CHECK(i.at.y == doctest::Approx(scene.y));
        // 그 밖의 패널 — 상태 줄, 의도 없음
        f.show(kConsole);
        f.ws->dropExternalFiles(toPoint(center(groupOf(d, kConsole).content, d.scale())), paths);
        CHECK_FALSE(f.ws->takeIntent());
        CHECK(x.statusError());
        CHECK(x.status().find("프로젝트 탐색기") != std::string::npos);
        // 빈 경로 목록은 아무 일 없다
        f.ws->dropExternalFiles(scene, {});
        CHECK_FALSE(f.ws->takeIntent());
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    TEST_CASE("hierarchy panel (UI-R9-03): a large list maps rows by list index after scrolling, text only for what it asks") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::HierarchyPanel& h = f.ws->hierarchy();
        const std::string rabbit = "eco.rabbit";
        std::vector<editor::HierarchyRow> rows(20'000);
        for (u32 i = 0; i < rows.size(); ++i) {
            rows[i] = {i + 1, i + 1, rabbit, {}};
        }
        editor::EditorGroups groups;
        const std::array<SaveId, 2> pair{5, 9};
        REQUIRE(groups.create("pair", pair));
        editor::gui::HierarchyView v;
        v.available = true;
        v.rows = rows;
        v.groups = &groups;
        h.setView(std::move(v));
        f.frame();
        REQUIRE(h.lines().size() == 20'001); // 그룹 머리 + 개체
        CHECK(h.lineText(0) == "▾ pair  (2)");
        CHECK(h.groupName(0) == "pair");
        CHECK(h.groupName(1).empty());
        CHECK(h.lineText(2) == "eco.rabbit #9");
        CHECK(h.lineText(20'000) == "eco.rabbit #20000");
        CHECK(h.lineText(20'001).empty()); // 밖

        // 아래로 한참 굴린 뒤 보이는 첫 줄을 누르면 그 줄의 개체 (목록 번호 = 줄 번호)
        const gui::DockGroupBox g = groupOf(d, kHierarchy);
        f.feed(MouseMove{paneCenter(d, kHierarchy, h.listHandle()), {}});
        f.feed(MouseWheel{{0.0f, -500.0f}});
        usize first = h.lines().size();
        for (usize i = 0; i < h.lines().size(); ++i) {
            if (h.rowBounds(i)) {
                first = i;
                break;
            }
        }
        REQUIRE(first > 1000); // 굴렸다
        REQUIRE(first + 2 < h.lines().size());
        gui::LayoutRect list{};
        for (const gui::LayoutBox& b : d.paneHost(kHierarchy)->lastLayout()->boxes()) {
            if (b.component == h.listHandle()) {
                list = b.bounds;
            }
        }
        const usize target = first + 2;
        const auto r = h.rowBounds(target);
        REQUIRE(r);
        f.feed(click(center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height})));
        const auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::SelectEntities);
        CHECK(intent->entities == std::vector<u32>{h.lines()[target].id});
        CHECK(h.lineText(target) == std::format("eco.rabbit #{}", h.lines()[target].id));
    }

    TEST_CASE("inspector panel (UI-R3-03): value text by kind — angle in degrees, x, y, bool words") {
        using editor::gui::InspectorPanel;
        editor::FormField angle;
        angle.name = "rotation";
        angle.kind = editor::FormFieldKind::Number;
        angle.hint = ecs::Hint::Angle;
        angle.value = std::numbers::pi / 2;
        CHECK(InspectorPanel::fieldText(angle) == "90.0\xC2\xB0");
        auto a = InspectorPanel::parseFieldText(angle, "45");
        REQUIRE(a);
        CHECK(a->get<f64>() == doctest::Approx(std::numbers::pi / 4));
        a = InspectorPanel::parseFieldText(angle, " 180\xC2\xB0 ");
        REQUIRE(a);
        CHECK(a->get<f64>() == doctest::Approx(std::numbers::pi));
        CHECK_FALSE(InspectorPanel::parseFieldText(angle, "half"));

        editor::FormField vec;
        vec.kind = editor::FormFieldKind::Vec2;
        vec.value = ecs::Json::array({1.5, -2.0});
        CHECK(InspectorPanel::fieldText(vec) == "1.50, -2.00");
        auto v = InspectorPanel::parseFieldText(vec, "3.25, 4");
        REQUIRE(v);
        CHECK(*v == ecs::Json::array({3.25, 4.0}));
        v = InspectorPanel::parseFieldText(vec, "[7 8]");
        REQUIRE(v);
        CHECK(*v == ecs::Json::array({7.0, 8.0}));
        CHECK_FALSE(InspectorPanel::parseFieldText(vec, "7"));
        CHECK_FALSE(InspectorPanel::parseFieldText(vec, "1, two"));

        editor::FormField flag;
        flag.kind = editor::FormFieldKind::Bool;
        flag.value = true;
        CHECK(InspectorPanel::fieldText(flag) == "true");
        CHECK(*InspectorPanel::parseFieldText(flag, "끄기") == ecs::Json(false));
        CHECK(*InspectorPanel::parseFieldText(flag, "ON") == ecs::Json(true));
        CHECK_FALSE(InspectorPanel::parseFieldText(flag, "maybe"));

        editor::FormField count;
        count.kind = editor::FormFieldKind::Int;
        count.value = 12;
        CHECK(InspectorPanel::fieldText(count) == "12");
        CHECK(InspectorPanel::parseFieldText(count, "7.6")->get<f64>() == doctest::Approx(7.6)); // 반올림은 setFormField
        editor::FormField ref;
        ref.kind = editor::FormFieldKind::EntityRef;
        ref.value = 42;
        CHECK(InspectorPanel::fieldText(ref) == "#42");
        CHECK_FALSE(InspectorPanel::parseFieldText(ref, "43")); // 읽기만
    }

    TEST_CASE("inspector panel (UI-R3-03): form rows, select, edit through DataForm, remove · revert · add, collapse, keys") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::InspectorPanel& in = f.ws->inspector();
        REQUIRE(groupOf(d, kInspector).active == kInspector); // 도구 그룹의 앞 탭
        CHECK(in.rows().empty());
        CHECK(in.status().find("프로젝트가 열려 있지 않다") != std::string::npos);

        ecs::ComponentCatalog catalog;
        REQUIRE(comp::registerCoreComponents(catalog));
        const ecs::ComponentInfo* movement = catalog.find(std::string_view("core.movement"));
        const ecs::ComponentInfo* transform = catalog.find(std::string_view("core.transform"));
        const ecs::ComponentInfo* path = catalog.find(std::string_view("ai.path"));
        const ecs::ComponentInfo* sensor = catalog.find(std::string_view("ai.sensor"));
        REQUIRE(movement != nullptr);
        REQUIRE(transform != nullptr);
        REQUIRE(path != nullptr);
        REQUIRE(sensor != nullptr);
        const auto view = [&](f32 maxSpeed, bool editable) {
            editor::gui::InspectorView v;
            v.available = true;
            v.entity = 42;
            v.selected = 2;
            v.title = "eco.rabbit #42";
            v.editable = editable;
            v.catalog = &catalog;
            editor::gui::InspectorSection m;
            m.form = *editor::componentForm(*movement, ecs::Json{{"maxSpeed", maxSpeed}, {"hasGoal", false}});
            m.mark = editor::gui::InspectorSection::Mark::Different;
            m.overridden = {"maxSpeed"};
            v.sections.push_back(std::move(m));
            editor::gui::InspectorSection t;
            t.form = *editor::componentForm(*transform, ecs::Json{{"position", {3.0, 4.0}}, {"rotation", 0.0}});
            v.sections.push_back(std::move(t));
            v.removed.push_back({path->stableId, "ai.path"});
            v.addable = {"ai.sensor", "life.age"};
            in.setView(std::move(v));
            f.frame();
        };
        view(2.5f, true);
        CHECK(in.status() == "eco.rabbit #42  외 1 — 바꾸면 그 컴포넌트가 있는 개체 전부");
        // 줄 — 뺀 컴포넌트 · 머리 · 필드 (reflect 차례) · 머리 · 필드
        const auto& rows = in.rows();
        REQUIRE(rows.size() == 1 + 1 + 5 + 1 + 2);
        using Kind = editor::gui::InspectorPanel::Row::Kind;
        CHECK(rows[0].kind == Kind::Removed);
        CHECK(rows[0].name == "Prefab 에서 뺌: ai.path");
        CHECK(rows[1].kind == Kind::Header);
        CHECK(rows[1].name == "▾ core.movement  ● Prefab 과 다름");
        CHECK(rows[2].name == "maxSpeed");
        CHECK(rows[2].value == "2.500");
        CHECK(rows[2].overridden);
        CHECK(rows[2].editable);
        CHECK(rows[5].name == "goal");
        CHECK(rows[5].value == "0.00, 0.00");
        CHECK(rows[6].name == "hasGoal");
        CHECK(rows[6].value == "false");
        CHECK(rows[7].name == "▾ core.transform");
        CHECK(rows[9].value == "0.0\xC2\xB0");

        const auto rowAt = [&](usize row) {
            const gui::DockGroupBox g = groupOf(d, kInspector);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kInspector)->lastLayout()->boxes()) {
                if (b.component == in.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = in.rowBounds(row);
            REQUIRE(r);
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };
        // 필드 고르기 → 편집 줄 (종류 · 범위 안내, 지금 값)
        f.feed(click(rowAt(2)));
        REQUIRE(in.selectedRow() == 2u);
        CHECK(in.message() == "core.movement.maxSpeed — 수 · 범위 0 ~ 64");
        CHECK(in.valueText() == "2.500");
        CHECK(in.revertLabel() == "Prefab 값으로");
        CHECK_FALSE(f.ws->takeIntent());

        // 값 쓰기 → Enter = SetField (DataForm 이 검사한 값)
        const auto write = [&](std::u32string_view text) {
            f.feed(click(paneCenter(d, kInspector, in.valueHandle())));
            f.feed(key(Key::A, Modifiers::kCtrl));
            f.feed(typed(text));
            f.feed(key(Key::Enter));
        };
        write(U"3.25");
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::SetField);
        CHECK(intent->component == movement->stableId);
        CHECK(intent->command == "maxSpeed");
        CHECK(intent->json.get<f64>() == doctest::Approx(3.25));
        // 범위 밖은 자른다 (FieldMeta 0 ~ 64 — 콘텐츠 창의 폼과 같은 규칙)
        write(U"100");
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->json.get<f64>() == doctest::Approx(64.0));
        // 못 읽는 글 = 오류 줄, 보내지 않는다 · Esc = 지금 값으로
        write(U"fast");
        CHECK_FALSE(f.ws->takeIntent());
        CHECK(in.messageIsError());
        CHECK(in.message().find("maxSpeed") != std::string::npos);
        f.feed(key(Key::Escape));
        CHECK_FALSE(in.messageIsError());
        CHECK(in.valueText() == "2.500");
        // 바꾸지 않고 Enter = 보내지 않는다 (보이는 자릿수로 원래 값을 덮지 않는다)
        f.feed(key(Key::Enter));
        CHECK_FALSE(f.ws->takeIntent());
        // 쓰는 중이 아니면 새 값을 따라간다 (서버가 바꾼 값) — 목록에 포커스 (같은 줄을 곧 다시 누르면 두 번 누르기 = 값 칸으로)
        f.feed(click(rowAt(3)));
        f.feed(key(Key::Up));
        REQUIRE(in.selectedRow() == 2u);
        view(3.25f, true);
        CHECK(in.valueText() == "3.250");

        // 좌표 · bool
        f.feed(click(rowAt(5)));
        write(U"1, 2");
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->command == "goal");
        CHECK(intent->json == ecs::Json::array({1.0, 2.0}));
        f.feed(click(rowAt(6)));
        f.feed(key(Key::Space)); // 목록에 포커스 — Space = 켜기 끄기
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->command == "hasGoal");
        CHECK(intent->json == ecs::Json(true));

        // 컴포넌트 단추 — 빼기 · Prefab 값으로
        f.feed(click(paneCenter(d, kInspector, in.removeHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::RemoveComponent);
        CHECK(intent->component == movement->stableId);
        f.feed(click(paneCenter(d, kInspector, in.revertHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::RevertToPrefab);
        CHECK(intent->component == movement->stableId);
        // 오버라이드가 없는 컴포넌트는 되돌릴 것이 없다
        f.feed(click(rowAt(8)));
        f.feed(click(paneCenter(d, kInspector, in.revertHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        // 뺀 컴포넌트 = 되살리기
        f.feed(click(rowAt(0)));
        CHECK(in.revertLabel() == "되살리기");
        f.feed(click(paneCenter(d, kInspector, in.revertHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::RevertToPrefab);
        CHECK(intent->component == path->stableId);

        // 머리 = 접기 · 펴기
        f.feed(click(rowAt(1)));
        CHECK(in.rows().size() == 1 + 1 + 1 + 2);
        CHECK(in.rows()[1].name == "▸ core.movement  ● Prefab 과 다름");
        f.feed(click(rowAt(1)));
        CHECK(in.rows().size() == 10);

        // 키 — ↓ = 다음 줄, Ctrl+Z · Ctrl+Y = 편집 되돌리기 · 다시 (명령)
        f.feed(key(Key::Down));
        CHECK(in.selectedRow() == 2u);
        f.feed(key(Key::Z, Modifiers::kCtrl));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::RunCommand);
        CHECK(intent->command == "edit.undo");
        f.feed(key(Key::Y, Modifiers::kCtrl));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->command == "edit.redo");

        // 더하기 — 이름 칸 (부분 이름 → 하나면 Enter)
        f.feed(click(paneCenter(d, kInspector, in.addNameHandle())));
        f.feed(typed(U"a"));
        CHECK(in.message().starts_with("후보 2"));
        f.feed(click(paneCenter(d, kInspector, in.addHandle())));
        CHECK_FALSE(f.ws->takeIntent()); // 둘이 맞으면 고르지 않는다
        f.feed(typed(U"i.sen"));
        CHECK(in.message() == "더하기: ai.sensor (Enter)");
        f.feed(key(Key::Enter));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::AddComponent);
        CHECK(intent->component == sensor->stableId);

        // 보기만 (역할) — 값 칸 · 단추가 꺼진다
        view(2.5f, false);
        CHECK(in.status().ends_with("보기만 (지금 역할로는 바꿀 수 없다)"));
        CHECK_FALSE(in.rows()[2].editable);
        f.feed(click(rowAt(2)));
        f.feed(click(paneCenter(d, kInspector, in.valueHandle())));
        f.feed(typed(U"9"));
        f.feed(key(Key::Enter));
        f.feed(click(paneCenter(d, kInspector, in.removeHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        CHECK(in.valueText() == "2.500");

        // 선택이 없으면 안내
        editor::gui::InspectorView none;
        none.available = true;
        in.setView(std::move(none));
        f.frame();
        CHECK(in.rows().empty());
        CHECK(in.status().starts_with("선택 없음"));
    }

    TEST_CASE("inspector panel (UI-R3-03, ADR-0273): 값 칸 끌기 — 범위가 작으면 슬라이더 · 아니면 끌기 · 놓을 때 한 번, Esc = 그만, Prefab 고르기 메뉴") {
        using editor::gui::InspectorPanel;
        // 값 계산 (ImGui 창의 DragScalar · SliderScalar 와 같은 속도 · 범위)
        editor::FormField speed;
        speed.kind = editor::FormFieldKind::Number;
        speed.meta = ecs::FieldMeta::range(0, 64);
        speed.value = 2.0;
        CHECK(InspectorPanel::dragValue(speed, 999, 0.25)->get<f64>() == doctest::Approx(16.0)); // 슬라이더 — 자리
        CHECK(InspectorPanel::dragValue(speed, 0, 1.7)->get<f64>() == doctest::Approx(64.0));    // 칸 밖은 끝
        editor::FormField far;
        far.kind = editor::FormFieldKind::Number;
        far.value = 1.0;
        CHECK(InspectorPanel::dragValue(far, 20, 0)->get<f64>() == doctest::Approx(2.0)); // 0.05 / 단위
        editor::FormField turn = far;
        turn.hint = ecs::Hint::Angle;
        turn.value = 0.0;
        CHECK(InspectorPanel::dragValue(turn, 90, 0)->get<f64>() == doctest::Approx(std::numbers::pi / 2)); // 1° / 단위
        editor::FormField count;
        count.kind = editor::FormFieldKind::Int;
        count.value = 5;
        CHECK(InspectorPanel::dragValue(count, -2.6, 0)->get<i64>() == 2);
        editor::FormField text;
        text.kind = editor::FormFieldKind::Text;
        text.value = "a";
        CHECK_FALSE(InspectorPanel::dragValue(text, 10, 0.5));

        Fixture f;
        DockWorkspace& d = f.dock();
        InspectorPanel& in = f.ws->inspector();
        ecs::ComponentCatalog catalog;
        REQUIRE(comp::registerCoreComponents(catalog));
        const ecs::ComponentInfo* movement = catalog.find(std::string_view("core.movement"));
        const ecs::ComponentInfo* spawn = catalog.find(std::string_view("game.spawn_point"));
        REQUIRE(movement != nullptr);
        REQUIRE(spawn != nullptr);
        editor::gui::InspectorView v;
        v.available = true;
        v.entity = 7;
        v.selected = 1;
        v.title = "eco.nest #7";
        v.editable = true;
        v.catalog = &catalog;
        v.prefabs = {"eco.fox", "eco.rabbit", "eco.wolf"};
        editor::gui::InspectorSection m;
        m.form = *editor::componentForm(*movement, ecs::Json{{"maxSpeed", 2.0}});
        v.sections.push_back(std::move(m));
        editor::gui::InspectorSection sp;
        sp.form = *editor::componentForm(*spawn, ecs::Json{{"prefab", "eco.rabbit"}, {"count", 3}});
        v.sections.push_back(std::move(sp));
        in.setView(std::move(v));
        f.frame();
        const auto rowOf = [&](std::string_view name) {
            for (usize i = 0; i < in.rows().size(); ++i) {
                if (in.rows()[i].name == name) {
                    return i;
                }
            }
            FAIL("줄이 없다");
            return usize{0};
        };
        const auto rowBox = [&](usize row) {
            const gui::DockGroupBox g = groupOf(d, kInspector);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kInspector)->lastLayout()->boxes()) {
                if (b.component == in.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = in.rowBounds(row);
            REQUIRE(r);
            return gui::LayoutRect{g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height};
        };
        // maxSpeed (0 ~ 64 — 슬라이더): 값 칸 가운데쯤을 눌러 끌면 그 자리의 값, 놓을 때 한 번 SetField
        const usize speedRow = rowOf("maxSpeed");
        const gui::LayoutRect box = rowBox(speedRow);
        const double split = std::floor(box.width * 0.42);
        const double cellX = box.x + split, cellW = box.width - split - 6;
        const auto at = [&](double fraction) {
            return Vec2{static_cast<f32>(cellX + cellW * fraction), static_cast<f32>(box.y + box.height / 2)};
        };
        f.feed(std::vector<PlatformEvent>{MouseMove{at(0.1), {}}, MouseButtonDown{MouseButton::Left, at(0.1), 1}});
        f.feed(MouseMove{at(0.3), {}});
        f.feed(MouseMove{at(0.5), {}});
        CHECK(in.draggingValue());
        CHECK_FALSE(f.ws->takeIntent()); // 끄는 동안은 보내지 않는다
        f.feed(MouseButtonUp{MouseButton::Left, at(0.5)});
        CHECK_FALSE(in.draggingValue());
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::SetField);
        CHECK(intent->command == "maxSpeed");
        CHECK(intent->json.get<f64>() == doctest::Approx(32.0).epsilon(0.02));
        // 조금만 움직이면 누르기 (보내지 않는다)
        f.feed(std::vector<PlatformEvent>{MouseMove{at(0.5), {}}, MouseButtonDown{MouseButton::Left, at(0.5), 1}});
        f.feed(MouseMove{Vec2{at(0.5).x + 1, at(0.5).y}, {}});
        f.feed(MouseButtonUp{MouseButton::Left, Vec2{at(0.5).x + 1, at(0.5).y}});
        CHECK_FALSE(f.ws->takeIntent());
        for (int i = 0; i < 25; ++i) { // 두 번 누르기 창 (kDoubleClickFrames) 을 지난다
            f.frame();
        }
        // Esc = 그만
        f.feed(std::vector<PlatformEvent>{MouseMove{at(0.2), {}}, MouseButtonDown{MouseButton::Left, at(0.2), 1}});
        f.feed(MouseMove{at(0.9), {}});
        REQUIRE(in.draggingValue());
        f.feed(key(Key::Escape));
        CHECK_FALSE(in.draggingValue());
        f.feed(MouseButtonUp{MouseButton::Left, at(0.9)});
        CHECK_FALSE(f.ws->takeIntent());
        for (int i = 0; i < 25; ++i) { // 두 번 누르기 창 (kDoubleClickFrames) 을 지난다
            f.frame();
        }
        // 이름 칸을 끌면 아무것도 (끌기는 값 칸만)
        const Vec2 name{static_cast<f32>(box.x + 20), static_cast<f32>(box.y + box.height / 2)};
        f.feed(std::vector<PlatformEvent>{MouseMove{name, {}}, MouseButtonDown{MouseButton::Left, name, 1}});
        f.feed(MouseMove{Vec2{name.x + 40, name.y}, {}});
        CHECK_FALSE(in.draggingValue());
        f.feed(MouseButtonUp{MouseButton::Left, Vec2{name.x + 40, name.y}});
        CHECK_FALSE(f.ws->takeIntent());

        for (int i = 0; i < 25; ++i) { // 두 번 누르기 창 (kDoubleClickFrames) 을 지난다
            f.frame();
        }
        // PrefabRef — 두 번 누르기 = 고르기 메뉴 (지금 값은 ● · 꺼짐), 고르면 SetField
        const usize prefabRow = rowOf("prefab");
        const Vec2 pc = center(rowBox(prefabRow));
        f.feed(click(pc));
        f.feed(click(pc));
        (void)f.ws->takeIntent(); // 작업 공간이 메뉴를 연다
        REQUIRE(d.menuOpen());
        CHECK(d.menuLayers()[0].item_count == 3);
        const auto layer = d.menuLayers()[0];
        f.feed(click(Vec2{static_cast<f32>(layer.bounds.x + 20), static_cast<f32>(layer.bounds.y + 4 + 28.0 * 2 + 14)})); // eco.wolf
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::SetField);
        CHECK(intent->component == spawn->stableId);
        CHECK(intent->command == "prefab");
        CHECK(intent->json == ecs::Json("eco.wolf"));
        // Enter 로도 연다 — 지금 값 (eco.rabbit) 은 눌러도 아무 일 없다
        f.feed(key(Key::Enter));
        (void)f.ws->takeIntent();
        REQUIRE(d.menuOpen());
        const auto layer2 = d.menuLayers()[0];
        f.feed(click(Vec2{static_cast<f32>(layer2.bounds.x + 20), static_cast<f32>(layer2.bounds.y + 4 + 28.0 * 1 + 14)}));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(key(Key::Escape));
        CHECK_FALSE(d.menuOpen());
    }

    TEST_CASE("inspector panel (ADR-0201): Prefab 으로 만들기 — 제안 id 를 따라가고, ImGui 창과 같은 검사, MakePrefab 의도") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::InspectorPanel& in = f.ws->inspector();
        REQUIRE(groupOf(d, kInspector).active == kInspector);
        ecs::ComponentCatalog catalog;
        REQUIRE(comp::registerCoreComponents(catalog));
        const auto view = [&](NetEntityId entity, std::string suggested, bool can, std::vector<std::string> prefabs) {
            editor::gui::InspectorView v;
            v.available = true;
            v.entity = entity;
            v.selected = entity != kInvalidNetEntityId ? 1 : 0;
            v.title = std::format("eco.rabbit #{}", entity);
            v.editable = true;
            v.catalog = &catalog;
            v.prefabs = std::move(prefabs);
            v.packs = {"core", "eco"};
            v.canMakePrefab = can;
            v.suggestedPrefab = std::move(suggested);
            in.setView(std::move(v));
            f.frame();
        };
        view(42, "eco.rabbit_variant", true, {"eco.rabbit"});
        // 개체를 고르면 제안 id — 바로 만들 수 있다
        CHECK(in.prefabText() == "eco.rabbit_variant");
        CHECK_FALSE(in.prefabIssue().has_value());
        f.feed(click(paneCenter(d, kInspector, in.makePrefabHandle())));
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::MakePrefab);
        CHECK(intent->command == "eco.rabbit_variant");
        CHECK(intent->entities == std::vector<u32>{42});
        // 오버레이가 오면 제안이 바뀐다 — 손대지 않은 칸은 따라간다
        view(42, "eco.rabbit_variant_2", true, {"eco.rabbit", "eco.rabbit_variant"});
        CHECK(in.prefabText() == "eco.rabbit_variant_2");

        // 칸에 쓰기 — 안내 줄은 ImGui 창과 같은 글 (checkNewPrefabId — 서비스)
        const auto write = [&](std::u32string_view text) {
            f.feed(click(paneCenter(d, kInspector, in.prefabNameHandle())));
            f.feed(key(Key::A, Modifiers::kCtrl));
            f.feed(typed(text));
        };
        write(U"Bad");
        CHECK(in.message().find("Prefab id 는 \"<팩>.<이름>\"") != std::string::npos);
        f.feed(key(Key::Enter));
        CHECK_FALSE(f.ws->takeIntent());
        write(U"zoo.cat");
        CHECK(in.message() == "팩 'zoo' 은 이 월드가 읽은 팩이 아니다");
        write(U"eco.rabbit");
        CHECK(in.message() == "Prefab 'eco.rabbit' 가 이미 있다");
        f.feed(click(paneCenter(d, kInspector, in.makePrefabHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        write(U"eco.fast_rabbit");
        f.feed(click(paneCenter(d, kInspector, in.prefabNameHandle()))); // 포커스를 칸에 (단추를 누르면 옮겨 간다)
        CHECK(in.message().starts_with("지금 값 (위치 빼고) 으로 Prefab 을 만들고"));
        f.feed(key(Key::Enter));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::MakePrefab);
        CHECK(intent->command == "eco.fast_rabbit");
        // 사람이 쓴 칸은 새 제안이 덮지 않는다 · 다른 개체를 고르면 그 개체의 제안
        view(42, "eco.rabbit_variant_3", true, {"eco.rabbit"});
        CHECK(in.prefabText() == "eco.fast_rabbit");
        view(7, "eco.wolf_variant", true, {"eco.rabbit"});
        CHECK(in.prefabText() == "eco.wolf_variant");

        // 역할 (콘텐츠 · 개체) 이 없으면 꺼진다
        view(7, "eco.wolf_variant", false, {"eco.rabbit"});
        CHECK(in.prefabIssue().has_value());
        f.feed(click(paneCenter(d, kInspector, in.makePrefabHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        // 선택 없음
        view(kInvalidNetEntityId, "", true, {"eco.rabbit"});
        CHECK(in.prefabIssue() == std::optional<std::string>("고른 개체가 없다"));
    }

    TEST_CASE("tool panel (ADR-0181): tool buttons by role, prefab groups and filter, steppers clamp, toggles, undo · redo intents") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ToolPanel& t = f.ws->tools();
        using editor::gui::ToolPanel;
        using Kind = ToolPanel::Line::Kind;
        // 자리 — 도구 그룹, 인스펙터 바로 뒤 탭 (앞은 인스펙터 그대로)
        CHECK(sameGroup(d, kTools, kInspector));
        CHECK(tabOf(d, kTools).bounds.x > tabOf(d, kInspector).bounds.x);
        CHECK(tabOf(d, kTools).bounds.x < tabOf(d, kShortcuts).bounds.x);
        CHECK(groupOf(d, kInspector).active == kInspector);
        f.show(kTools);
        REQUIRE(groupOf(d, kTools).active == kTools);

        // 프로젝트 밖 — 단추는 꺼져 있다
        CHECK(t.title() == "편집 — 프로젝트 안에서 쓴다");
        CHECK(t.lines().empty());
        f.feed(click(paneCenter(d, kTools, t.toolHandle(2))));
        CHECK_FALSE(f.ws->takeIntent());

        const auto view = [&](int tool, bool canEdit) {
            editor::gui::ToolPanelView v;
            v.available = true;
            v.canEdit = canEdit;
            v.tool = tool;
            v.toolNames = {"선택", "이동", "배치", "지형", "지우기"};
            v.toolMask = canEdit ? 0b11111u : 0b00001u;
            v.settings.prefab = "eco.rabbit";
            v.settings.material = "grass";
            v.prefabGroups = {{"eco · 프로젝트", {"eco.rabbit", "eco.wolf", "eco.Bush"}},
                              {"inv 1.0.0 · MIT · 설치한 패키지", {"inv.crate"}}};
            v.materials = {"grass", "sand", "water"};
            v.canUndo = canEdit;
            v.undoLabel = "배치";
            v.undoDepth = 2;
            v.sent = 3;
            v.accepted = 2;
            v.rejected = 1;
            v.message = "거절: 그 칸은 막혔다";
            t.setView(std::move(v));
            f.frame();
        };
        const auto takeKind = [&](WorkspaceIntent::Kind k) {
            auto i = f.ws->takeIntent();
            REQUIRE(i);
            CHECK(i->kind == k);
            return *i;
        };
        const auto lineAt = [&](usize line) {
            const gui::DockGroupBox g = groupOf(d, kTools);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kTools)->lastLayout()->boxes()) {
                if (b.component == t.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = t.rowBounds(line);
            REQUIRE(r);
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };

        // 선택 툴 — 목록 · 값 줄은 쓰지 않는다
        view(ToolPanel::kSelect, true);
        CHECK(t.title() == "툴: 선택 (1)");
        CHECK(t.hint().find("Delete") != std::string::npos);
        CHECK(t.lines().empty());
        CHECK_FALSE(t.stepEnabled());
        CHECK_FALSE(t.toggleEnabled());
        CHECK(t.toggleLabel() == "—");
        CHECK(t.countLine() == "명령 3 · 수락 2 · 거절 1 — 기록 2 · 0");
        f.feed(click(paneCenter(d, kTools, t.plusHandle())));
        CHECK_FALSE(f.ws->takeIntent());

        // 툴 단추 → SelectTool (앱이 Editor::setTool), 다음 보기 전에도 그 툴로
        f.feed(click(paneCenter(d, kTools, t.toolHandle(2))));
        CHECK(takeKind(WorkspaceIntent::Kind::SelectTool).value == 2);
        CHECK(t.view().tool == ToolPanel::kPlace);

        // 배치 — 팩별 묶음 (둘이면 머리), 지금 Prefab 이 고른 줄
        view(ToolPanel::kPlace, true);
        CHECK(t.title() == "툴: 배치 (3)");
        const auto& lines = t.lines();
        REQUIRE(lines.size() == 6);
        CHECK(lines[0].kind == Kind::Header);
        CHECK(lines[0].text == "eco · 프로젝트");
        CHECK(lines[1].text == "eco.rabbit");
        CHECK(lines[4].kind == Kind::Header);
        CHECK(lines[5].text == "inv.crate");
        CHECK(t.selectedLine() == 1u);
        f.feed(click(lineAt(2)));
        CHECK(takeKind(WorkspaceIntent::Kind::ToolSettings).tools.prefab == "eco.wolf");
        CHECK(t.selectedLine() == 2u);
        f.feed(click(lineAt(0))); // 머리 = 아무 일 없음
        CHECK_FALSE(f.ws->takeIntent());
        // ↓ ↑ — 머리는 건너뛴다
        f.feed(key(Key::Down));
        CHECK(t.selectedLine() == 3u);
        f.feed(key(Key::Down));
        CHECK(t.selectedLine() == 5u);
        CHECK(takeKind(WorkspaceIntent::Kind::ToolSettings).tools.prefab == "inv.crate");
        f.feed(key(Key::Down)); // 끝
        CHECK(t.selectedLine() == 5u);
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(key(Key::Up));
        CHECK(t.selectedLine() == 3u);
        CHECK(takeKind(WorkspaceIntent::Kind::ToolSettings).tools.prefab == "eco.Bush");
        // Ctrl+Z · Ctrl+Y = 툴바와 같은 명령
        f.feed(key(Key::Z, Modifiers::kCtrl));
        CHECK(takeKind(WorkspaceIntent::Kind::RunCommand).command == "edit.undo");
        f.feed(key(Key::Y, Modifiers::kCtrl));
        CHECK(takeKind(WorkspaceIntent::Kind::RunCommand).command == "edit.redo");

        // 거르기 — 대소문자 무시, 묶음이 하나만 남으면 머리 없이, Enter = 첫 Prefab
        f.feed(click(paneCenter(d, kTools, t.filterHandle())));
        f.feed(typed(U"CRATE"));
        REQUIRE(t.lines().size() == 1);
        CHECK(t.lines()[0].text == "inv.crate");
        f.feed(key(Key::Enter));
        CHECK(takeKind(WorkspaceIntent::Kind::ToolSettings).tools.prefab == "inv.crate");
        f.feed(key(Key::A, Modifiers::kCtrl));
        f.feed(typed(U"zzz"));
        CHECK(t.lines().empty());
        f.feed(key(Key::Enter));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(key(Key::A, Modifiers::kCtrl));
        f.feed(key(Key::Backspace));
        CHECK(t.lines().size() == 6);

        // 끌기 간격 — 0.5 칸 눈금, 0.5 ~ 8 로 자른다
        CHECK(t.stepLabel() == "끌기 간격 (칸)");
        CHECK(t.stepValue() == "2.0");
        f.feed(click(paneCenter(d, kTools, t.plusHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::ToolSettings).tools.placeSpacing == doctest::Approx(2.5));
        for (int i = 0; i < 10; ++i) {
            f.feed(click(paneCenter(d, kTools, t.minusHandle())));
        }
        CHECK(t.stepValue() == "0.5");
        CHECK(takeKind(WorkspaceIntent::Kind::ToolSettings).tools.placeSpacing == doctest::Approx(0.5));
        for (int i = 0; i < 20; ++i) {
            f.feed(click(paneCenter(d, kTools, t.plusHandle())));
        }
        CHECK(t.stepValue() == "8.0");
        (void)f.ws->takeIntent();
        // 격자 맞춤
        CHECK(t.toggleLabel() == "격자 맞춤: 끔");
        f.feed(click(paneCenter(d, kTools, t.toggleHandle())));
        const WorkspaceIntent snap = takeKind(WorkspaceIntent::Kind::ToolSettings);
        CHECK(snap.tools.snap);
        CHECK(snap.tools.placeSpacing == doctest::Approx(8.0)); // 고친 설정 전부를 싣는다
        CHECK(t.toggleLabel() == "격자 맞춤: 켬");
        // 되돌리기 (이름 = 무엇을) · 다시 (기록이 없으면 꺼짐)
        f.feed(click(paneCenter(d, kTools, t.undoHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::RunCommand).command == "edit.undo");
        f.feed(click(paneCenter(d, kTools, t.redoHandle())));
        CHECK_FALSE(f.ws->takeIntent());

        // 지형 — 머티리얼 목록 · 붓 반지름 (0 = 한 칸, 최대 maxRadius) · 모양
        view(ToolPanel::kTerrain, true);
        REQUIRE(t.lines().size() == 3);
        CHECK(t.lines()[0].kind == Kind::Material);
        CHECK(t.selectedLine() == 0u);
        f.feed(click(lineAt(2)));
        CHECK(takeKind(WorkspaceIntent::Kind::ToolSettings).tools.material == "water");
        CHECK(t.stepLabel() == "붓 반지름");
        CHECK(t.stepValue() == "1");
        f.feed(click(paneCenter(d, kTools, t.minusHandle())));
        CHECK(t.stepValue() == "0 (한 칸)");
        CHECK(takeKind(WorkspaceIntent::Kind::ToolSettings).tools.brushRadius == 0);
        f.feed(click(paneCenter(d, kTools, t.minusHandle())));
        CHECK_FALSE(f.ws->takeIntent()); // 그대로면 보내지 않는다
        for (int i = 0; i < 12; ++i) {
            f.feed(click(paneCenter(d, kTools, t.plusHandle())));
        }
        CHECK(t.stepValue() == "8");
        (void)f.ws->takeIntent();
        CHECK(t.toggleLabel() == "붓 모양: 원 (눌러서 사각형)");
        f.feed(click(paneCenter(d, kTools, t.toggleHandle())));
        CHECK_FALSE(takeKind(WorkspaceIntent::Kind::ToolSettings).tools.circle);
        CHECK(t.toggleLabel() == "붓 모양: 사각형 (눌러서 원)");

        // 보기만 (역할) — 선택 툴만, 되돌리기 꺼짐
        view(ToolPanel::kSelect, false);
        CHECK(t.title() == "툴: 선택 (1)  — 보기만");
        CHECK(t.hint().find("보기만") != std::string::npos);
        f.feed(click(paneCenter(d, kTools, t.toolHandle(2))));
        f.feed(click(paneCenter(d, kTools, t.undoHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(paneCenter(d, kTools, t.toolHandle(0))));
        CHECK(takeKind(WorkspaceIntent::Kind::SelectTool).value == 0);
    }

    TEST_CASE("content panel (ADR-0182): kinds, pack groups, Prefab form edits through DataForm, check · apply · revert · new intents, reload") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ContentPanel& cp = f.ws->content();
        using Row = editor::gui::ContentPanel::Row;
        // 자리 — 장면 옆 문서 탭 (앞은 장면)
        CHECK(sameGroup(d, kContent, kScene));
        CHECK(tabOf(d, kContent).bounds.x > tabOf(d, kScene).bounds.x);
        CHECK(groupOf(d, kScene).active == kScene);
        f.show(kContent);
        REQUIRE(groupOf(d, kContent).active == kContent);
        CHECK(cp.title() == "콘텐츠 — 프로젝트 안에서 쓴다");
        CHECK(cp.items().empty());

        ecs::ComponentCatalog catalog;
        REQUIRE(comp::registerCoreComponents(catalog));
        std::map<std::string, std::string, std::less<>> store;
        store["eco.rabbit"] = ecs::Json{{"id", "eco.rabbit"},
                                        {"name", "Rabbit"},
                                        {"tags", ecs::Json::array()},
                                        {"components", {{"core.movement", {{"maxSpeed", 2.5}}}, {"core.transform", ecs::Json::object()}}}}
                                  .dump(2);
        store["eco.wolf"] = ecs::Json{{"id", "eco.wolf"}, {"components", {{"core.transform", ecs::Json::object()}}}}.dump(2);
        store["eco.eat"] = ecs::Json{{"id", "eco.eat"}, {"action", "eat"}, {"range", 1.0}}.dump(2);
        bool editable = true;
        const auto view = [&] {
            editor::gui::ContentView v;
            v.available = true;
            v.editable = editable;
            v.kind = cp.kind();
            v.overlayCount = 1;
            if (v.kind == content::ContentKind::Prefab) {
                v.groups = {{"eco · 프로젝트", {{"eco.rabbit", true}, {"eco.wolf", false}}},
                            {"inv 1.0.0 · MIT · 설치한 패키지", {{"inv.crate", false}}}};
            } else {
                v.groups = {{"eco · 프로젝트", {{"eco.eat", false}}}};
            }
            v.selected = cp.selected();
            if (const auto it = store.find(v.selected); it != store.end()) {
                v.current = it->second;
                v.summary = {"요약 — " + v.selected};
            }
            v.inOverlay = v.selected == "eco.rabbit";
            v.catalog = &catalog;
            v.prefabs = {"eco.rabbit", "eco.wolf", "inv.crate"};
            v.addable = {"ai.sensor", "core.movement", "core.transform", "life.age"};
            cp.setView(std::move(v));
            f.frame();
        };
        const auto takeKind = [&](WorkspaceIntent::Kind k) {
            auto i = f.ws->takeIntent();
            REQUIRE(i);
            CHECK(i->kind == k);
            return *i;
        };
        const auto at = [&](gui::ComponentHandle listHandle, std::optional<gui::LayoutRect> r) {
            REQUIRE(r);
            const gui::DockGroupBox g = groupOf(d, kContent);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
                if (b.component == listHandle) {
                    list = b.bounds;
                }
            }
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };
        const auto findRow = [&](std::string_view component, std::string_view name) {
            for (usize i = 0; i < cp.rows().size(); ++i) {
                const Row& r = cp.rows()[i];
                if (r.component == component && (name.empty() ? r.kind == Row::Kind::Header : r.name == name)) {
                    return i;
                }
            }
            FAIL("그 줄이 없다");
            return usize{0};
        };
        const auto pickRow = [&](usize row) { f.feed(click(at(cp.rowListHandle(), cp.rowBounds(row)))); };
        const auto prefab = [&] { return ecs::Json::parse(cp.text()); };

        // Prefab 목록 — 팩 묶음 둘 = 머리 줄, "●" = 오버레이
        view();
        CHECK(cp.kind() == content::ContentKind::Prefab);
        REQUIRE(cp.items().size() == 5);
        CHECK(cp.items()[0].header);
        CHECK(cp.items()[1].text == "eco.rabbit");
        CHECK(cp.items()[1].overlay);
        CHECK(cp.title().find("왼쪽에서 항목을 고르십시오") != std::string::npos);
        // 고르기 → 다음 보기에서 지금 값 → 폼 줄 (요약 · 섹션 머리 · 필드)
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(1))));
        CHECK(cp.selected() == "eco.rabbit");
        view();
        CHECK(cp.text() == store["eco.rabbit"]);
        CHECK_FALSE(cp.dirty());
        CHECK(cp.formMode());
        CHECK(cp.title() == "eco.rabbit  — 월드 오버레이");
        REQUIRE(!cp.rows().empty());
        CHECK(cp.rows()[0].kind == Row::Kind::Summary);
        CHECK(cp.rows()[0].name == "요약 — eco.rabbit");
        const usize speed = findRow("core.movement", "maxSpeed");
        CHECK(cp.rows()[speed].value == "2.500");
        CHECK(cp.rows()[speed].set);
        CHECK_FALSE(cp.rows()[findRow("core.movement", "hasGoal")].set);

        // 필드 고치기 — DataForm 검사 · 범위로 자르기, 글이 바뀌면 "고침"
        pickRow(speed);
        CHECK(cp.message() == "core.movement.maxSpeed — 수 · 범위 0 ~ 64");
        f.feed(click(paneCenter(d, kContent, cp.valueHandle())));
        f.feed(key(Key::A, Modifiers::kCtrl));
        f.feed(typed(U"3.25"));
        f.feed(key(Key::Enter));
        CHECK(prefab()["components"]["core.movement"]["maxSpeed"].get<f64>() == doctest::Approx(3.25));
        CHECK(cp.dirty());
        CHECK(cp.title() == "eco.rabbit  — 월드 오버레이 · 고침");
        f.feed(key(Key::A, Modifiers::kCtrl));
        f.feed(typed(U"100"));
        f.feed(key(Key::Enter));
        CHECK(prefab()["components"]["core.movement"]["maxSpeed"].get<f64>() == doctest::Approx(64.0));
        f.feed(key(Key::A, Modifiers::kCtrl));
        f.feed(typed(U"fast"));
        f.feed(key(Key::Enter));
        CHECK(cp.message().starts_with("maxSpeed — "));
        f.feed(key(Key::Escape));
        CHECK(cp.message() == "core.movement.maxSpeed — 수 · 범위 0 ~ 64");
        // bool (기본값) — Space 로 켜고, "기본값으로" 로 원본에서 뺀다
        pickRow(findRow("core.movement", "hasGoal"));
        f.feed(key(Key::Space));
        CHECK(prefab()["components"]["core.movement"]["hasGoal"].get<bool>());
        CHECK(cp.rows()[findRow("core.movement", "hasGoal")].set);
        f.feed(click(paneCenter(d, kContent, cp.resetHandle())));
        CHECK_FALSE(prefab()["components"]["core.movement"].contains("hasGoal"));
        // 컴포넌트 빼기 · 더하기 (이름 칸 — 하나로 좁혀지면)
        pickRow(findRow("core.movement", ""));
        f.feed(click(paneCenter(d, kContent, cp.removeHandle())));
        CHECK_FALSE(prefab()["components"].contains("core.movement"));
        f.feed(click(paneCenter(d, kContent, cp.addNameHandle())));
        f.feed(typed(U"sens"));
        f.feed(key(Key::Enter));
        CHECK(prefab()["components"].contains("ai.sensor"));

        // 검사 · 적용 — 의도 (앱이 checkContentEdit · editContent), 결과 줄
        f.feed(click(paneCenter(d, kContent, cp.checkHandle())));
        {
            const WorkspaceIntent i = takeKind(WorkspaceIntent::Kind::ContentCheck);
            CHECK(i.command == "eco.rabbit");
            CHECK(i.value == static_cast<int>(content::ContentKind::Prefab));
            CHECK(i.text == cp.text());
        }
        cp.setResult({{true, "규칙 위반\n  고치는 법: 이렇게"}}, false);
        f.frame();
        REQUIRE(cp.issueLines().size() == 2); // 문제의 줄바꿈마다
        CHECK(cp.issueLines()[1].text == "  고치는 법: 이렇게");
        f.feed(click(paneCenter(d, kContent, cp.applyHandle())));
        const std::string sentText = takeKind(WorkspaceIntent::Kind::ContentApply).text;
        cp.setResult({{false, "보냈습니다"}}, true);
        view(); // 서버가 아직 — 고친 글 그대로
        CHECK(cp.dirty());
        store["eco.rabbit"] = sentText; // 받아들여졌다 → 새 값으로 다시 불러온다
        view();
        CHECK_FALSE(cp.dirty());
        CHECK(cp.text() == sentText);
        // 고치지 않은 채 남이 바꾸면 따라간다
        store["eco.rabbit"] = ecs::Json{{"id", "eco.rabbit"}, {"components", {{"core.transform", ecs::Json::object()}}}}.dump(2);
        view();
        CHECK(cp.text() == store["eco.rabbit"]);
        // 고친 것 버리기
        pickRow(findRow("core.transform", "rotation"));
        f.feed(click(paneCenter(d, kContent, cp.valueHandle())));
        f.feed(key(Key::A, Modifiers::kCtrl));
        f.feed(typed(U"90"));
        f.feed(key(Key::Enter));
        CHECK(cp.dirty());
        f.feed(click(paneCenter(d, kContent, cp.discardHandle())));
        CHECK_FALSE(cp.dirty());
        // 팩 값으로 (오버레이일 때)
        f.feed(click(paneCenter(d, kContent, cp.revertHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::ContentRevert).command == "eco.rabbit");

        // 새 항목 — 앱이 틀을 연다 (openItem)
        f.feed(click(paneCenter(d, kContent, cp.newIdHandle())));
        f.feed(typed(U"eco.fox"));
        f.feed(key(Key::Enter));
        CHECK(takeKind(WorkspaceIntent::Kind::ContentNew).command == "eco.fox");
        cp.openItem("eco.fox", ecs::Json{{"id", "eco.fox"}, {"components", {{"core.transform", ecs::Json::object()}}}}.dump(2), true);
        view();
        CHECK(cp.isNew());
        CHECK(cp.dirty());
        CHECK(cp.title().find("새 항목") != std::string::npos);
        (void)findRow("core.transform", "");
        f.feed(click(paneCenter(d, kContent, cp.discardHandle()))); // 새 항목 버리기 = 놓는다
        CHECK(cp.selected().empty());

        // 거르기 — 묶음 하나면 머리 없이, ↓ 로 고르기
        f.feed(click(paneCenter(d, kContent, cp.filterHandle())));
        f.feed(typed(U"WOLF"));
        REQUIRE(cp.items().size() == 1);
        CHECK(cp.items()[0].text == "eco.wolf");
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(0))));
        CHECK(cp.selected() == "eco.wolf");
        f.feed(key(Key::A, Modifiers::kCtrl));
        f.feed(click(paneCenter(d, kContent, cp.filterHandle())));
        f.feed(key(Key::A, Modifiers::kCtrl));
        f.feed(key(Key::Backspace));
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(2))));
        f.feed(key(Key::Down)); // 머리 건너뛰고 inv.crate
        CHECK(cp.selected() == "inv.crate");
        view();
        CHECK(cp.selected().empty()); // 콘텐츠에 없는 id = 놓는다

        // 규칙 — 코드 편집 컨트롤 (JSON 구문 색 — ADR-0203), 폼 편집 줄은 꺼짐
        f.feed(click(paneCenter(d, kContent, cp.kindHandle(0))));
        CHECK(cp.kind() == content::ContentKind::Rule);
        view();
        REQUIRE(cp.items().size() == 1); // 묶음 하나 — 머리 없이
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(0))));
        view();
        CHECK_FALSE(cp.formMode());
        REQUIRE(cp.codeMode());
        CHECK(cp.message().starts_with("JSON 를 고친다"));
        CHECK(cp.code().text() == cp.text());
        CHECK(cp.code().buffer().line(0) == "{");
        CHECK(cp.syntax().language() == editor::SyntaxLanguage::Json);
        CHECK(cp.syntax().validStates() >= 1); // 그렸다 — 구문 색
        CHECK(std::ranges::none_of(cp.rows(), [](const Row& r) { return r.kind == Row::Kind::Text; })); // 글 줄은 편집기로
        f.feed(click(paneCenter(d, kContent, cp.setHandle())));
        f.feed(click(paneCenter(d, kContent, cp.applyHandle())));
        CHECK_FALSE(f.ws->takeIntent()); // 고치지 않았다
        // 편집기에 쓰면 고침 — 적용 = 편집기의 글
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        f.feed(key(Key::End, Modifiers::kCtrl));
        f.feed(key(Key::Enter));
        f.feed(typed(U" "));
        CHECK(cp.dirty());
        CHECK(cp.title().find(" · 고침") != std::string::npos);
        f.feed(click(paneCenter(d, kContent, cp.applyHandle())));
        const WorkspaceIntent applied = takeKind(WorkspaceIntent::Kind::ContentApply);
        CHECK(applied.text == cp.code().text());
        CHECK(applied.text.ends_with("}\n "));
        // 버리기 — 편집기도 불러온 글로
        f.feed(click(paneCenter(d, kContent, cp.discardHandle())));
        CHECK_FALSE(cp.dirty());
        CHECK(cp.code().text() == cp.text());
        CHECK(cp.code().text().ends_with("}"));

        // 보기만 (역할) — 검사만, 편집기는 readOnly
        editable = false;
        view();
        CHECK(cp.title().ends_with(" · 보기만"));
        CHECK(cp.code().readOnly());
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        f.feed(typed(U"x"));
        CHECK_FALSE(cp.dirty());
        f.feed(click(paneCenter(d, kContent, cp.checkHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::ContentCheck).command == "eco.eat");
        f.feed(click(paneCenter(d, kContent, cp.newHandle()))); // 새 항목 · 적용은 꺼짐
        f.feed(click(paneCenter(d, kContent, cp.applyHandle())));
        CHECK_FALSE(f.ws->takeIntent());
    }

    TEST_CASE("content panel (UI-R3-05, ADR-0274 · 0277): 트리거 — 노드 · 키 · 연결 줄, 키 값 · 키 빼기, 노드 · 연결 메뉴, 보기만이면 꺼짐") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ContentPanel& cp = f.ws->content();
        f.show(kContent);
        std::string stored = editor::triggerTemplate("eco.t").dump(2); // start → say
        bool editable = true;
        const auto view = [&] {
            editor::gui::ContentView v;
            v.available = true;
            v.editable = editable;
            v.kind = cp.kind();
            v.groups = {{"eco · 프로젝트", {{"eco.t", false}}}};
            v.selected = cp.selected();
            if (v.selected == "eco.t") {
                v.current = stored;
            }
            cp.setView(std::move(v));
            f.frame();
        };
        const auto trigger = [&] { return ecs::Json::parse(cp.text()); };
        const auto menuClick = [&](double y) { // 메뉴 층 안의 y (위 여백 4 포함)
            const auto layer = d.menuLayers()[0];
            f.feed(click(Vec2{static_cast<f32>(layer.bounds.x + 20), static_cast<f32>(layer.bounds.y + y)}));
            (void)f.ws->takeIntent(); // 고른 일을 부른다
        };
        view();
        f.feed(click(paneCenter(d, kContent, cp.kindHandle(3))));
        view();
        REQUIRE(cp.kind() == content::ContentKind::Trigger);
        REQUIRE(cp.items().size() == 1); // 묶음 하나 — 머리 줄 없이
        const gui::DockGroupBox g = groupOf(d, kContent);
        gui::LayoutRect list{};
        for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
            if (b.component == cp.itemListHandle()) {
                list = b.bounds;
            }
        }
        const auto item = cp.itemBounds(0);
        REQUIRE(item);
        f.feed(click(center({g.content.x + list.x + item->x, g.content.y + list.y + item->y, item->width, item->height})));
        view();
        REQUIRE(cp.selected() == "eco.t");
        CHECK(cp.triggerMode());
        CHECK(cp.codeMode());
        CHECK(cp.message().find("키 줄") != std::string::npos);

        // 줄 (ADR-0277) — 노드 머리 · 그 종류의 키 · 연결 머리 · 연결
        using Row = editor::gui::ContentPanel::Row;
        const auto rowClick = [&](usize row) {
            const auto r = cp.rowBounds(row);
            REQUIRE(r);
            const gui::DockGroupBox gg = groupOf(d, kContent);
            gui::LayoutRect rows{};
            for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
                if (b.component == cp.rowListHandle()) {
                    rows = b.bounds;
                }
            }
            f.feed(click(center({gg.content.x + rows.x + r->x, gg.content.y + rows.y + r->y, r->width, r->height})));
            f.frame();
        };
        const auto setValue = [&](const std::u32string& s) {
            f.feed(click(paneCenter(d, kContent, cp.valueHandle())));
            f.feed(key(Key::A, Modifiers::kCtrl));
            f.feed(typed(s));
            f.feed(key(Key::Enter));
            f.frame();
        };
        REQUIRE(cp.rows().size() == 5);
        CHECK(cp.rows()[0].kind == Row::Kind::Header);
        CHECK(cp.rows()[0].component == "start");
        CHECK(cp.rows()[1].component == "say");
        CHECK(cp.rows()[2].kind == Row::Kind::Field);
        CHECK(cp.rows()[2].name == "name");
        CHECK(cp.rows()[2].value == "eco.started");
        CHECK(cp.rows()[3].component == std::string(editor::gui::ContentPanel::kLinksRow));
        CHECK(cp.rows()[3].name == "▾ 연결 1 개");
        CHECK(cp.rows()[4].name == "start → say");
        rowClick(2);
        REQUIRE(cp.selectedRow() == 2u);
        CHECK(cp.message().find("say.name") != std::string::npos);
        setValue(U"eco.hello");
        CHECK(trigger()["nodes"][1]["name"] == "eco.hello");
        CHECK(cp.rows()[2].value == "eco.hello");
        CHECK(cp.dirty());
        setValue(U"  "); // 이벤트 이름은 비면 안 된다 — 오류 줄, 값은 그대로
        CHECK(cp.message().find("비어 있다") != std::string::npos);
        CHECK(trigger()["nodes"][1]["name"] == "eco.hello");
        f.feed(click(paneCenter(d, kContent, cp.resetHandle()))); // 필수 키 — [키 빼기] 꺼짐
        CHECK(trigger()["nodes"][1].contains("name"));
        // 머리를 누르면 접힌다 (키 줄이 빠진다) — 다시 누르면 펴진다
        rowClick(1);
        CHECK(cp.rows().size() == 4);
        CHECK(cp.rows()[1].name.starts_with("▸"));
        rowClick(1);
        REQUIRE(cp.rows().size() == 5);

        // 지우기 — 노드 목록 + 구분선 · 연결 머리 · 연결 (ADR-0277), say 를 고르면 그 노드와 start → say 연결이 없어진다
        f.feed(click(paneCenter(d, kContent, cp.removeHandle())));
        (void)f.ws->takeIntent(); // 작업 공간이 메뉴를 연다
        REQUIRE(d.menuOpen());
        CHECK(d.menuLayers()[0].item_count == 5);
        menuClick(4 + 28.0 * 1 + 14);
        CHECK_FALSE(d.menuOpen());
        REQUIRE(trigger()["nodes"].size() == 1);
        CHECK(trigger()["nodes"][0]["id"] == "start");
        CHECK(trigger()["links"].empty());
        CHECK(cp.dirty());
        f.frame();
        CHECK(cp.code().buffer().text().find("\"say\"") == std::string::npos); // 편집기 글도 따라간다

        // 더하기 — 두 단 (ADR-0277): 범주 ▸ · 구분선 · 연결 더하기 ▸, 범주 메뉴는 머리 (꺼짐) + 그 종류, 첫 종류를 고르면 기본값 노드
        const auto types = trigger::nodeTypes();
        usize categories = 0;
        std::optional<trigger::NodeCategory> last;
        for (const trigger::NodeTypeSpec& s : types) {
            if (last != s.category) {
                ++categories;
                last = s.category;
            }
        }
        const auto openCategory = [&] { // 첫 범주 (이벤트) 의 메뉴
            f.feed(click(paneCenter(d, kContent, cp.addHandle())));
            (void)f.ws->takeIntent();
            REQUIRE(d.menuOpen());
            CHECK(d.menuLayers()[0].item_count == categories + 2);
            menuClick(4 + 14);
            (void)f.ws->takeIntent(); // 다음 메뉴를 연다
            REQUIRE(d.menuOpen());
        };
        usize firstCategory = 0;
        for (const trigger::NodeTypeSpec& s : types) {
            firstCategory += s.category == types[0].category ? 1 : 0;
        }
        openCategory();
        CHECK(d.menuLayers()[0].item_count == 1 + firstCategory);
        menuClick(4 + 14); // 머리 줄 — 아무 일 없다
        CHECK(trigger()["nodes"].size() == 1);
        if (d.menuOpen()) {
            f.feed(key(Key::Escape));
        }
        openCategory();
        menuClick(4 + 28.0 * 1 + 14);
        REQUIRE(trigger()["nodes"].size() == 2);
        CHECK(trigger()["nodes"][1]["type"] == std::string(types[0].type));
        CHECK(cp.formMode() == false);

        // 연결 더하기 (ADR-0277) — 시작 노드 메뉴 → 끝 노드 메뉴 (조건이 아니면 then 만), 고르면 links 에
        const std::string second = trigger()["nodes"][1]["id"].get<std::string>();
        const auto openLinkMenu = [&] {
            f.feed(click(paneCenter(d, kContent, cp.addHandle())));
            (void)f.ws->takeIntent();
            REQUIRE(d.menuOpen());
            menuClick(4 + 28.0 * categories + 9 + 14); // "연결 더하기 ▸" (범주 · 구분선 뒤)
            (void)f.ws->takeIntent(); // 다음 메뉴를 연다
            REQUIRE(d.menuOpen());
        };
        openLinkMenu();
        CHECK(d.menuLayers()[0].item_count == 3); // 머리 + 노드 둘
        menuClick(4 + 28.0 * 1 + 14);              // start
        (void)f.ws->takeIntent();
        REQUIRE(d.menuOpen());
        CHECK(d.menuLayers()[0].item_count == 2); // 머리 + 다른 노드 하나 (start 는 이벤트 — else 없음)
        menuClick(4 + 28.0 * 1 + 14);
        REQUIRE(trigger()["links"].size() == 1);
        CHECK(trigger()["links"][0]["from"] == "start");
        CHECK(trigger()["links"][0]["to"] == second);
        CHECK_FALSE(trigger()["links"][0].contains("port"));
        openLinkMenu(); // 같은 연결을 또 — 오류 줄
        menuClick(4 + 28.0 * 1 + 14);
        (void)f.ws->takeIntent();
        menuClick(4 + 28.0 * 1 + 14);
        CHECK(trigger()["links"].size() == 1);
        CHECK(cp.message().find("이미 있는 연결") != std::string::npos);
        f.frame();
        CHECK(cp.rows().back().name == "start → " + second);
        // 연결 지우기 — 지우기 메뉴의 끝 (노드 둘 · 구분선 · 머리 · 연결)
        f.feed(click(paneCenter(d, kContent, cp.removeHandle())));
        (void)f.ws->takeIntent();
        REQUIRE(d.menuOpen());
        CHECK(d.menuLayers()[0].item_count == 5);
        menuClick(4 + 28.0 * 3 + 9 + 14);
        CHECK(trigger()["links"].empty());
        CHECK(trigger()["nodes"].size() == 2);

        // 깨진 JSON — 메뉴 대신 오류 줄
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        f.feed(key(Key::A, Modifiers::kCtrl));
        f.feed(typed(U"{ nope"));
        f.frame();
        f.feed(click(paneCenter(d, kContent, cp.removeHandle())));
        (void)f.ws->takeIntent();
        CHECK_FALSE(d.menuOpen());
        CHECK(cp.message().find("JSON 이 깨져 있다") != std::string::npos);

        // 보기만 — 단추가 꺼진다
        editable = false;
        f.feed(click(paneCenter(d, kContent, cp.discardHandle()))); // 고친 것 버리기 (보기만이 되기 전)
        view();
        f.feed(click(paneCenter(d, kContent, cp.addHandle())));
        (void)f.ws->takeIntent();
        CHECK_FALSE(d.menuOpen());
    }

    TEST_CASE("content panel (ADR-0204): 스크립트 실시간 진단 — 곧 · 입력 300 ms 멈춤 뒤 묻고, 밑줄 · 진단 줄, 누르면 그 자리, 늦은 결과는 버림") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ContentPanel& cp = f.ws->content();
        f.show(kContent);
        REQUIRE(groupOf(d, kContent).active == kContent);
        const std::string source = "export function onTick() {\n  let a: number = \"x\";\n}\n";
        const auto view = [&] {
            editor::gui::ContentView v;
            v.available = true;
            v.editable = true;
            v.kind = cp.kind();
            v.groups = {{"eco · 프로젝트", {{"eco.brain", false}}}};
            v.selected = cp.selected();
            if (v.selected == "eco.brain") {
                v.current = source;
            }
            cp.setView(std::move(v));
            f.frame();
        };
        const auto at = [&](gui::ComponentHandle listHandle, std::optional<gui::LayoutRect> r) {
            REQUIRE(r);
            const gui::DockGroupBox g = groupOf(d, kContent);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
                if (b.component == listHandle) {
                    list = b.bounds;
                }
            }
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };
        // 규칙 (JSON) 은 진단하지 않는다 — 스크립트 종류로
        view(); // 보기가 있어야 종류 단추가 켜진다
        CHECK_FALSE(cp.scriptAnalysisDue(0.0));
        f.feed(click(paneCenter(d, kContent, cp.kindHandle(4))));
        REQUIRE(cp.kind() == content::ContentKind::Script);
        view();
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(0))));
        view();
        view();
        REQUIRE(cp.codeMode());
        REQUIRE(cp.code().text() == source);
        CHECK(cp.syntax().language() == editor::SyntaxLanguage::GenesyraScript);
        // 처음 — 기다리지 않고 묻는다
        auto req = cp.scriptAnalysisDue(10.0);
        REQUIRE(req);
        CHECK(req->id == "eco.brain");
        CHECK(req->text == source);
        // 앱의 답 — 둘째 줄의 "x" 에 오류
        const usize bad = source.find("\"x\"");
        cp.setScriptMarks(req->version, {editor::ScriptMark{bad, bad + 3, true, "S201", "2:19: 오류 S201 — 'string' 은 'number' 에 넣을 수 없다\n고치는 법: …"}});
        f.frame();
        REQUIRE(cp.code().marks().size() == 1);
        CHECK(cp.code().marks()[0].kind == editor::gui::CodeMark::Kind::Error);
        CHECK(cp.code().marks()[0].begin == editor::gui::CodePos{1, 18});
        CHECK(cp.code().marks()[0].end == editor::gui::CodePos{1, 21});
        REQUIRE(cp.issueLines().size() == 2);
        CHECK(cp.issueLines()[0].text == "실시간 진단 — 오류 1 · 경고 0 (누르면 그 자리로)");
        CHECK(cp.issueLines()[1].text == "2:19: 오류 S201 — 'string' 은 'number' 에 넣을 수 없다"); // 첫 줄만
        // 진단 줄을 누르면 그 자리로 캐럿 · 포커스
        f.feed(click(at(cp.issuesHandle(), cp.issueBounds(1))));
        CHECK(cp.code().buffer().selection().caret == editor::gui::CodePos{1, 18});
        const auto focus = d.paneHost(kContent)->input().focus();
        REQUIRE(focus);
        CHECK(*focus == cp.codeHandle());

        // 고치면 — 밑줄은 옛 것 (stale), 입력이 300 ms 멈춘 뒤에야 묻는다
        f.feed(typed(U"1"));
        CHECK(cp.dirty());
        CHECK(cp.scriptMarksStale());
        f.frame();
        CHECK(cp.issueLines()[0].text == "실시간 진단 — 입력이 멈추면 다시 검사합니다"); // 옛 진단은 그 아래 그대로 (ImGui 창과 같다)
        CHECK(cp.issueLines().size() == 2);
        CHECK_FALSE(cp.scriptAnalysisDue(10.1));
        // 그때 frame 의 시계로 편집 때를 잡는다 — 10.1 에 고쳤다고 보고 0.3 초 뒤
        f.feed(typed(U"2"));
        CHECK_FALSE(cp.scriptAnalysisDue(10.3));
        req = cp.scriptAnalysisDue(10.45);
        REQUIRE(req);
        CHECK(req->text == cp.code().text());
        const u64 version = req->version;
        // 그사이 또 고쳤다 — 늦은 답은 버린다
        f.feed(typed(U"3"));
        cp.setScriptMarks(version, {});
        CHECK(cp.scriptMarksStale());
        req = cp.scriptAnalysisDue(11.0);
        REQUIRE(req);
        cp.setScriptMarks(req->version, {});
        f.frame();
        CHECK_FALSE(cp.scriptMarksStale());
        CHECK(cp.code().marks().empty());
        CHECK(cp.issueLines().back().text == "실시간 진단 — 문제 없음");
        // 버리기 — 다른 글 → 진단을 지우고 곧 다시
        f.feed(click(paneCenter(d, kContent, cp.discardHandle())));
        f.frame();
        CHECK(cp.code().text() == source);
        CHECK(cp.scriptAnalysisDue(11.0));
    }

    TEST_CASE("content panel (ADR-0204): 앱의 runGuiScriptAnalysis — 팩 스크립트를 ImGui 편집기와 같은 검사기로, 고친 글의 오류가 밑줄") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ContentPanel& cp = f.ws->content();
        f.show(kContent);
        test::FakeHost host;
        // 팩 하나 · 스크립트 하나 (검사를 통과하는 글)
        const std::filesystem::path root = std::filesystem::temp_directory_path() / "sbx-tests" / "gui-script-analysis";
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        std::filesystem::create_directories(root / "rpg" / "scripts");
        std::ofstream(root / "rpg" / "pack.json", std::ios::binary) << R"({"id": "rpg", "version": "1.0.0"})";
        const std::string good = "export function twice(x: number): number { return x * 2 }\n";
        std::ofstream(root / "rpg" / "scripts" / "util.ts", std::ios::binary) << good;
        content::ContentLoadResult loaded = content::ContentLoader::load(root, std::vector<std::string>{"rpg"}, host.cat);
        REQUIRE_MESSAGE(loaded.ok(), loaded.errorCount());
        host.contentDb = &loaded.db;
        const auto view = [&] {
            editor::gui::ContentView v;
            v.available = true;
            v.editable = true;
            v.kind = cp.kind();
            v.groups = {{"rpg · 프로젝트", {{"rpg.util", false}}}};
            v.selected = cp.selected();
            if (v.selected == "rpg.util") {
                v.current = good;
            }
            cp.setView(std::move(v));
            f.frame();
        };
        view();
        f.feed(click(paneCenter(d, kContent, cp.kindHandle(4))));
        view();
        const gui::DockGroupBox g = groupOf(d, kContent);
        gui::LayoutRect list{};
        for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
            if (b.component == cp.itemListHandle()) {
                list = b.bounds;
            }
        }
        const auto r = cp.itemBounds(0);
        REQUIRE(r);
        f.feed(click(center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height})));
        view();
        view();
        REQUIRE(cp.codeMode());
        // 처음 — 곧 검사, 문제 없음
        client::runGuiScriptAnalysis(cp, host, 1.0);
        CHECK_FALSE(cp.scriptMarksStale());
        CHECK(cp.scriptMarks().empty());
        // 끝에 틀린 줄을 쓴다 — 입력이 멈춘 뒤 검사기가 그 줄에 오류
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        f.feed(key(Key::End, Modifiers::kCtrl));
        f.feed(typed(U"export const y: number = \"s\""));
        client::runGuiScriptAnalysis(cp, host, 1.1); // 아직 300 ms 가 안 됐다
        CHECK(cp.scriptMarksStale());
        client::runGuiScriptAnalysis(cp, host, 2.0);
        CHECK_FALSE(cp.scriptMarksStale());
        REQUIRE_FALSE(cp.scriptMarks().empty());
        CHECK(cp.scriptMarks().front().error);
        f.frame();
        REQUIRE_FALSE(cp.code().marks().empty());
        CHECK(cp.code().marks().front().begin.line == 1); // 고친 줄
        CHECK(cp.issueLines().front().text.starts_with("실시간 진단 — 오류 "));
        std::filesystem::remove_all(root, ec);
    }

    TEST_CASE("content panel (ADR-0205): 스크립트 완성 — '.' · Ctrl+Space 로 앱에 묻고, 떠 있는 목록 · 거르기 · ↑↓ · Enter · 누르기 · Esc") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ContentPanel& cp = f.ws->content();
        f.show(kContent);
        test::FakeHost host;
        const std::filesystem::path root = std::filesystem::temp_directory_path() / "sbx-tests" / "gui-script-completion";
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        std::filesystem::create_directories(root / "rpg" / "scripts");
        std::ofstream(root / "rpg" / "pack.json", std::ios::binary) << R"({"id": "rpg", "version": "1.0.0"})";
        const std::string source = "import { defineSystem } from \"sandbox\"\nexport default defineSystem({ id: \"rpg.tick\", "
                                   "onTick(ctx) {\n  const counter = 1\n} })\n";
        std::ofstream(root / "rpg" / "scripts" / "tick.ts", std::ios::binary) << source;
        content::ContentLoadResult loaded = content::ContentLoader::load(root, std::vector<std::string>{"rpg"}, host.cat);
        REQUIRE_MESSAGE(loaded.ok(), loaded.errorCount());
        host.contentDb = &loaded.db;
        const auto view = [&] {
            editor::gui::ContentView v;
            v.available = true;
            v.editable = true;
            v.kind = cp.kind();
            v.groups = {{"rpg · 프로젝트", {{"rpg.tick", false}}}};
            v.selected = cp.selected();
            if (v.selected == "rpg.tick") {
                v.current = source;
            }
            cp.setView(std::move(v));
            f.frame();
        };
        const auto boxOf = [&](gui::ComponentHandle h) {
            const gui::DockGroupBox g = groupOf(d, kContent);
            for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
                if (b.component == h) {
                    return gui::LayoutRect{g.content.x + b.bounds.x, g.content.y + b.bounds.y, b.bounds.width, b.bounds.height};
                }
            }
            FAIL("상자가 없다");
            return gui::LayoutRect{};
        };
        view();
        f.feed(click(paneCenter(d, kContent, cp.kindHandle(4))));
        view();
        const auto r = cp.itemBounds(0);
        REQUIRE(r);
        const gui::LayoutRect list = boxOf(cp.itemListHandle());
        f.feed(click(center({list.x + r->x, list.y + r->y, r->width, r->height})));
        view();
        view();
        REQUIRE(cp.codeMode());
        client::runGuiScriptAnalysis(cp, host, 1.0);
        // "  const counter = 1" 끝에서 새 줄 → "ctx."
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        f.feed(key(Key::Home, Modifiers::kCtrl));
        f.feed(key(Key::Down));
        f.feed(key(Key::Down));
        f.feed(key(Key::End));
        f.feed(key(Key::Enter));
        f.feed(typed(U"ctx."));
        CHECK_FALSE(cp.completionOpen()); // 아직 — 앱이 답하는 frame
        client::runGuiScriptAnalysis(cp, host, 1.05);
        REQUIRE(cp.completionOpen());
        f.frame();
        REQUIRE(cp.code().popup());
        const auto& labels = cp.code().popup()->labels;
        CHECK(std::ranges::find(labels, "read") != labels.end());
        CHECK(std::ranges::find(labels, "write") != labels.end());
        CHECK(cp.code().popup()->anchor == editor::gui::CodePos{3, 6}); // "  ctx." 뒤
        const usize all = labels.size();
        // 계속 친다 — 다시 묻지 않고 거른다
        f.feed(typed(U"re"));
        REQUIRE(cp.completionOpen());
        REQUIRE(cp.code().popup());
        CHECK(cp.code().popup()->labels.size() < all);
        for (const std::string& l : cp.code().popup()->labels) {
            CHECK((l[0] == 'r' || l[0] == 'R'));
        }
        // ↓ ↑ = 고르기 (캐럿은 그대로), Enter = 넣기
        f.feed(key(Key::Down));
        CHECK(cp.code().popup()->selected == 1 % cp.code().popup()->labels.size());
        f.feed(key(Key::Up));
        CHECK(cp.code().popup()->selected == 0);
        const std::string first = cp.code().popup()->labels[0];
        f.feed(key(Key::Enter));
        CHECK_FALSE(cp.completionOpen());
        CHECK_FALSE(cp.code().popup());
        CHECK(cp.code().buffer().line(3) == "  ctx." + first);
        CHECK(cp.text() == cp.code().text()); // 넣은 글도 보낼 글
        CHECK(cp.dirty());

        // Ctrl+Space — 이름 완성, 줄을 눌러 넣기
        f.feed(key(Key::Enter));
        f.feed(typed(U"cou"));
        f.feed(key(Key::Space, Modifiers::kCtrl));
        CHECK(cp.code().buffer().line(4) == "  cou"); // Ctrl+Space 는 빈칸을 넣지 않는다
        client::runGuiScriptAnalysis(cp, host, 1.1);
        REQUIRE(cp.completionOpen());
        f.frame();
        REQUIRE(cp.code().popup());
        const auto& names = cp.code().popup()->labels;
        const auto at = std::ranges::find(names, "counter");
        REQUIRE(at != names.end());
        const usize index = static_cast<usize>(at - names.begin());
        REQUIRE(index < editor::gui::CodeEditor::kPopupRows);
        const auto pr = cp.code().popupRect();
        REQUIRE(pr);
        const gui::LayoutRect code = boxOf(cp.codeHandle());
        const Vec2 rowPos{static_cast<f32>(code.x + pr->x + 20),
                          static_cast<f32>(code.y + pr->y + 2 + (static_cast<double>(index) + 0.5) * cp.code().lineHeight())};
        f.feed(std::vector<PlatformEvent>{MouseMove{rowPos, {}}, MouseButtonDown{MouseButton::Left, rowPos, 1},
                                          MouseButtonUp{MouseButton::Left, rowPos}});
        CHECK_FALSE(cp.completionOpen());
        CHECK(cp.code().buffer().line(4) == "  counter");

        // Esc = 목록만 닫는다 (글 · 고친 것은 그대로)
        f.feed(key(Key::Enter));
        f.feed(typed(U"ctx."));
        client::runGuiScriptAnalysis(cp, host, 1.2);
        REQUIRE(cp.completionOpen());
        const std::string kept = cp.code().text();
        f.feed(key(Key::Escape));
        CHECK_FALSE(cp.completionOpen());
        CHECK_FALSE(cp.code().popup());
        CHECK(cp.code().text() == kept);
        // 이름 밖 글자 → 닫는다
        client::runGuiScriptAnalysis(cp, host, 1.3);
        f.feed(key(Key::Backspace));
        f.feed(typed(U"."));
        client::runGuiScriptAnalysis(cp, host, 1.4);
        REQUIRE(cp.completionOpen());
        f.feed(typed(U"("));
        CHECK_FALSE(cp.completionOpen());
        std::filesystem::remove_all(root, ec);
    }

    TEST_CASE("content panel (ADR-0206): hover — 0.35 초 멈추면 진단 + script::hover, 서명 — '(' 뒤 그 줄 위, ')' · Esc · 다른 줄이면 닫힘") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ContentPanel& cp = f.ws->content();
        f.show(kContent);
        test::FakeHost host;
        const std::filesystem::path root = std::filesystem::temp_directory_path() / "sbx-tests" / "gui-script-hover";
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        std::filesystem::create_directories(root / "rpg" / "scripts");
        std::ofstream(root / "rpg" / "pack.json", std::ios::binary) << R"({"id": "rpg", "version": "1.0.0"})";
        const std::string source = "import { defineSystem } from \"sandbox\"\nexport default defineSystem({ id: \"rpg.tick\", "
                                   "onTick(ctx) {\n  const counter = 1\n} })\n";
        std::ofstream(root / "rpg" / "scripts" / "tick.ts", std::ios::binary) << source;
        content::ContentLoadResult loaded = content::ContentLoader::load(root, std::vector<std::string>{"rpg"}, host.cat);
        REQUIRE_MESSAGE(loaded.ok(), loaded.errorCount());
        host.contentDb = &loaded.db;
        const auto view = [&] {
            editor::gui::ContentView v;
            v.available = true;
            v.editable = true;
            v.kind = cp.kind();
            v.groups = {{"rpg · 프로젝트", {{"rpg.tick", false}}}};
            v.selected = cp.selected();
            if (v.selected == "rpg.tick") {
                v.current = source;
            }
            cp.setView(std::move(v));
            f.frame();
        };
        const auto boxOf = [&](gui::ComponentHandle h) {
            const gui::DockGroupBox g = groupOf(d, kContent);
            for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
                if (b.component == h) {
                    return gui::LayoutRect{g.content.x + b.bounds.x, g.content.y + b.bounds.y, b.bounds.width, b.bounds.height};
                }
            }
            FAIL("상자가 없다");
            return gui::LayoutRect{};
        };
        view();
        f.feed(click(paneCenter(d, kContent, cp.kindHandle(4))));
        view();
        const auto r = cp.itemBounds(0);
        REQUIRE(r);
        const gui::LayoutRect list = boxOf(cp.itemListHandle());
        f.feed(click(center({list.x + r->x, list.y + r->y, r->width, r->height})));
        view();
        view();
        REQUIRE(cp.codeMode());
        f64 now = 1.0;
        const auto tick = [&](f64 dt) { // 앱의 차례 — 시계 · 답, 그리고 frame
            now += dt;
            client::runGuiScriptAnalysis(cp, host, now);
            f.frame();
        };
        tick(0);
        // hover — "  const counter = 1" 의 counter 위 (2 줄, 9 바이트)
        const editor::gui::CodeEditor& ed = cp.code();
        const gui::LayoutRect code = boxOf(cp.codeHandle());
        const auto charAt = [&](usize line, usize col) {
            const double x = code.x + ed.gutterWidth() + 6.0 + static_cast<double>(col) * 13.0 * 0.55 + 2.0;
            const double y = code.y + (static_cast<double>(line) + 0.5) * ed.lineHeight() - ed.scrollY();
            return Vec2{static_cast<f32>(x), static_cast<f32>(y)};
        };
        f.feed(std::vector<PlatformEvent>{MouseMove{charAt(2, 9), {}}});
        REQUIRE(ed.hoverPos());
        CHECK(ed.hoverPos()->line == 2);
        tick(0.1);
        CHECK_FALSE(ed.tip()); // 아직 0.35 초가 안 됐다
        tick(0.3);             // 멈춘 지 0.4 — 묻는다
        tick(0.01);            // 앱이 답했다
        REQUIRE(ed.tip());
        CHECK_FALSE(ed.tip()->above);
        REQUIRE_FALSE(ed.tip()->lines.empty());
        CHECK(ed.tip()->lines.front().text.find("counter") != std::string::npos);
        CHECK(ed.tipRect());
        // 마우스가 옮기면 닫고 다시 센다
        f.feed(std::vector<PlatformEvent>{MouseMove{charAt(0, 2), {}}});
        tick(0.01);
        CHECK_FALSE(ed.tip());

        // 서명 — "ctx.read(" 를 치면 read 의 hover 를 그 줄 위에
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        f.feed(key(Key::Home, Modifiers::kCtrl));
        f.feed(key(Key::Down));
        f.feed(key(Key::Down));
        f.feed(key(Key::End));
        f.feed(key(Key::Enter));
        f.feed(typed(U"ctx.read("));
        CHECK(cp.signatureOpen());
        tick(0.01); // 앱이 답했다
        REQUIRE(ed.tip());
        CHECK(ed.tip()->above);
        CHECK(ed.tip()->lines.front().text.find("read(") != std::string::npos);
        // 인자를 치는 동안 그대로 · ')' 면 닫힘
        f.feed(typed(U"e"));
        tick(0.01);
        CHECK(cp.signatureOpen());
        f.feed(typed(U")"));
        tick(0.01);
        CHECK_FALSE(cp.signatureOpen());
        CHECK_FALSE(ed.tip());
        // Esc 로 닫기 · 다른 줄로 가면 닫기
        f.feed(typed(U";ctx.read("));
        tick(0.01);
        REQUIRE(cp.signatureOpen());
        f.feed(key(Key::Escape));
        CHECK_FALSE(cp.signatureOpen());
        f.feed(typed(U");ctx.read("));
        tick(0.01);
        REQUIRE(cp.signatureOpen());
        f.feed(key(Key::Up));
        tick(0.01);
        CHECK_FALSE(cp.signatureOpen());
        // 이름이 아닌 것 뒤의 '(' 는 서명이 없다
        f.feed(key(Key::Down));
        f.feed(key(Key::End));
        f.feed(typed(U" + ("));
        CHECK_FALSE(cp.signatureOpen());
        std::filesystem::remove_all(root, ec);
    }

    TEST_CASE("content panel (ADR-0207): F12 정의로 (이 파일 · 다른 스크립트 · 고친 것이 있으면 알림), Shift+F12 참조 · 누르기, Ctrl+. 빠른 수정") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ContentPanel& cp = f.ws->content();
        f.show(kContent);
        test::FakeHost host;
        const std::filesystem::path root = std::filesystem::temp_directory_path() / "sbx-tests" / "gui-script-nav";
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        std::filesystem::create_directories(root / "rpg" / "scripts");
        std::ofstream(root / "rpg" / "pack.json", std::ios::binary) << R"({"id": "rpg", "version": "1.0.0"})";
        std::map<std::string, std::string, std::less<>> store;
        store["rpg.util"] = "export function twice(x: number): number { return x * 2 }\n";
        store["rpg.tick"] = "import { defineSystem } from \"sandbox\"\nimport { twice } from \"./util\"\n"
                            "export default defineSystem({ id: \"rpg.tick\", onTick(ctx) {\n  const counter = twice(1)\n"
                            "  const other = counter + 1\n} })\n";
        std::ofstream(root / "rpg" / "scripts" / "util.ts", std::ios::binary) << store["rpg.util"];
        std::ofstream(root / "rpg" / "scripts" / "tick.ts", std::ios::binary) << store["rpg.tick"];
        content::ContentLoadResult loaded = content::ContentLoader::load(root, std::vector<std::string>{"rpg"}, host.cat);
        REQUIRE_MESSAGE(loaded.ok(), loaded.errorCount());
        host.contentDb = &loaded.db;
        const auto view = [&] {
            editor::gui::ContentView v;
            v.available = true;
            v.editable = true;
            v.kind = cp.kind();
            v.groups = {{"rpg · 프로젝트", {{"rpg.tick", false}, {"rpg.util", false}}}};
            v.selected = cp.selected();
            if (const auto it = store.find(v.selected); it != store.end()) {
                v.current = it->second;
            }
            cp.setView(std::move(v));
            f.frame();
        };
        const auto boxOf = [&](gui::ComponentHandle h) {
            const gui::DockGroupBox g = groupOf(d, kContent);
            for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
                if (b.component == h) {
                    return gui::LayoutRect{g.content.x + b.bounds.x, g.content.y + b.bounds.y, b.bounds.width, b.bounds.height};
                }
            }
            FAIL("상자가 없다");
            return gui::LayoutRect{};
        };
        const auto at = [&](gui::ComponentHandle listHandle, std::optional<gui::LayoutRect> r) {
            REQUIRE(r);
            const gui::LayoutRect list = boxOf(listHandle);
            return center({list.x + r->x, list.y + r->y, r->width, r->height});
        };
        f64 now = 1.0;
        const auto tick = [&] { // 앱의 차례 — 답하고 보기를 다시 (다른 항목을 열었으면 그 글)
            now += 0.01;
            client::runGuiScriptAnalysis(cp, host, now);
            view();
        };
        const auto caretTo = [&](usize line, usize byte) {
            f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
            f.feed(key(Key::Home, Modifiers::kCtrl));
            for (usize i = 0; i < line; ++i) {
                f.feed(key(Key::Down));
            }
            f.feed(key(Key::Home));
            if (cp.code().buffer().selection().caret.byte != 0) {
                f.feed(key(Key::Home)); // 빈칸 뒤 ↔ 처음
            }
            for (usize i = 0; i < byte; ++i) {
                f.feed(key(Key::Right));
            }
            REQUIRE(cp.code().buffer().selection().caret == editor::gui::CodePos{line, byte});
        };
        view();
        f.feed(click(paneCenter(d, kContent, cp.kindHandle(4))));
        view();
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(0))));
        view();
        view();
        REQUIRE(cp.selected() == "rpg.tick");
        REQUIRE(cp.codeMode());

        // F12 — "other = counter + 1" 의 counter → 같은 파일의 선언 (3 줄 8)
        caretTo(4, 17);
        f.feed(key(Key::F12));
        tick();
        CHECK(cp.code().buffer().selection().caret == editor::gui::CodePos{3, 8});
        // Shift+F12 — 참조 둘 (선언 · 쓰임), 문제 칸의 줄을 누르면 그 자리
        f.feed(key(Key::F12, Modifiers::kShift));
        tick();
        REQUIRE(cp.references().size() == 2);
        CHECK(cp.references()[0].line == 4);
        CHECK(cp.references()[1].line == 5);
        CHECK(cp.references()[1].preview == "const other = counter + 1");
        const auto& lines = cp.issueLines();
        const auto head = std::ranges::find_if(lines, [](const editor::gui::ContentIssueLine& l) { return l.text.starts_with("참조 'counter' — 2 곳"); });
        REQUIRE(head != lines.end());
        const usize headAt = static_cast<usize>(head - lines.begin());
        CHECK(lines[headAt + 2].text == "scripts/tick.ts:5  const other = counter + 1");
        f.feed(click(at(cp.issuesHandle(), cp.issueBounds(headAt + 2))));
        CHECK(cp.code().buffer().selection().caret == editor::gui::CodePos{4, 16});

        // F12 — twice (3 줄 18) → 다른 스크립트 rpg.util 을 그 자리로 연다
        caretTo(3, 18);
        f.feed(key(Key::F12));
        tick();
        tick();
        CHECK(cp.selected() == "rpg.util");
        REQUIRE(cp.codeMode());
        CHECK(cp.code().text() == store["rpg.util"]);
        CHECK(cp.code().buffer().selection().caret == editor::gui::CodePos{0, 16}); // export function twice
        // 참조 목록은 남는다 — 누르면 rpg.tick 으로
        REQUIRE(cp.references().size() == 2);

        // 고친 것이 있어도 간다 — 고친 글은 보관 (ADR-0208), 돌아오면 그 글 (고침)
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(0))));
        view();
        view();
        REQUIRE(cp.selected() == "rpg.tick");
        caretTo(3, 18);
        f.feed(typed(U"x"));
        f.feed(key(Key::Backspace)); // 글은 같지만 — 한 번 더 고쳐 다르게
        f.feed(key(Key::End));
        f.feed(typed(U" "));
        REQUIRE(cp.dirty());
        const std::string edited = cp.code().text();
        caretTo(3, 18);
        f.feed(key(Key::F12));
        tick();
        tick();
        CHECK(cp.selected() == "rpg.util");
        CHECK(cp.scriptDrafts().contains("rpg.tick"));
        CHECK(cp.items()[0].draft); // ✎
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(0))));
        view();
        view();
        REQUIRE(cp.selected() == "rpg.tick");
        CHECK(cp.code().text() == edited);
        CHECK(cp.dirty());
        CHECK_FALSE(cp.scriptDrafts().contains("rpg.tick")); // 열면 보관에서 편집기로
        caretTo(3, 18);

        // Ctrl+. — 없는 이름 "twcie" 의 빠른 수정 → 떠 있는 목록 · Enter 로 넣기
        f.feed(key(Key::Down));
        f.feed(key(Key::End));
        f.feed(key(Key::Enter));
        f.feed(typed(U"const z = twcie(2)"));
        f.feed(key(Key::Left));
        f.feed(key(Key::Left));
        f.feed(key(Key::Left));
        f.feed(key(Key::Left)); // twcie 안
        f.feed(key(Key::Period, Modifiers::kCtrl));
        tick();
        REQUIRE(cp.quickFixOpen());
        REQUIRE(cp.code().popup());
        const auto& fixes = cp.code().popup()->labels;
        const auto fix = std::ranges::find_if(fixes, [](const std::string& t) { return t.find("twice") != std::string::npos; });
        REQUIRE(fix != fixes.end());
        while (cp.code().popup()->labels[cp.code().popup()->selected].find("twice") == std::string::npos) {
            f.feed(key(Key::Down));
        }
        f.feed(key(Key::Enter));
        CHECK_FALSE(cp.quickFixOpen());
        CHECK(cp.code().buffer().line(5) == "  const z = twice(2)");
        CHECK(cp.text() == cp.code().text());
        // 빠른 수정이 없는 자리
        caretTo(0, 0);
        f.feed(key(Key::Period, Modifiers::kCtrl));
        tick();
        CHECK_FALSE(cp.quickFixOpen());
        CHECK(cp.message().starts_with("빠른 수정"));
        std::filesystem::remove_all(root, ec);
    }

    TEST_CASE("content panel (ADR-0208): F2 이름 바꾸기 — 떠 있는 입력 칸, 이 파일은 한 되돌리기 단계 · 다른 파일은 drafts (✎), 보관한 글이 작업 공간에") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ContentPanel& cp = f.ws->content();
        f.show(kContent);
        test::FakeHost host;
        const std::filesystem::path root = std::filesystem::temp_directory_path() / "sbx-tests" / "gui-script-rename";
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        std::filesystem::create_directories(root / "rpg" / "scripts");
        std::ofstream(root / "rpg" / "pack.json", std::ios::binary) << R"({"id": "rpg", "version": "1.0.0"})";
        std::map<std::string, std::string, std::less<>> store;
        store["rpg.util"] = "export function twice(x: number): number { return x * 2 }\n";
        store["rpg.tick"] = "import { defineSystem } from \"sandbox\"\nimport { twice } from \"./util\"\n"
                            "export default defineSystem({ id: \"rpg.tick\", onTick(ctx) {\n  const counter = twice(1)\n"
                            "  const other = twice(counter)\n} })\n";
        std::ofstream(root / "rpg" / "scripts" / "util.ts", std::ios::binary) << store["rpg.util"];
        std::ofstream(root / "rpg" / "scripts" / "tick.ts", std::ios::binary) << store["rpg.tick"];
        content::ContentLoadResult loaded = content::ContentLoader::load(root, std::vector<std::string>{"rpg"}, host.cat);
        REQUIRE_MESSAGE(loaded.ok(), loaded.errorCount());
        host.contentDb = &loaded.db;
        const auto view = [&] {
            editor::gui::ContentView v;
            v.available = true;
            v.editable = true;
            v.kind = cp.kind();
            v.groups = {{"rpg · 프로젝트", {{"rpg.tick", false}, {"rpg.util", false}}}};
            v.selected = cp.selected();
            if (const auto it = store.find(v.selected); it != store.end()) {
                v.current = it->second;
            }
            cp.setView(std::move(v));
            f.frame();
        };
        const auto at = [&](gui::ComponentHandle listHandle, std::optional<gui::LayoutRect> r) {
            REQUIRE(r);
            const gui::DockGroupBox g = groupOf(d, kContent);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
                if (b.component == listHandle) {
                    list = b.bounds;
                }
            }
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };
        f64 now = 1.0;
        const auto tick = [&] {
            now += 0.01;
            client::runGuiScriptAnalysis(cp, host, now);
            view();
        };
        view();
        f.feed(click(paneCenter(d, kContent, cp.kindHandle(4))));
        view();
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(0))));
        view();
        view();
        REQUIRE(cp.selected() == "rpg.tick");
        // 캐럿을 "  const counter = twice(1)" 의 twice 안 (3 줄 20) 으로
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        f.feed(key(Key::Home, Modifiers::kCtrl));
        for (int i = 0; i < 3; ++i) {
            f.feed(key(Key::Down));
        }
        f.feed(key(Key::Home));
        f.feed(key(Key::Home));
        for (int i = 0; i < 20; ++i) {
            f.feed(key(Key::Right));
        }
        REQUIRE(cp.code().buffer().selection().caret == editor::gui::CodePos{3, 20});
        // F2 — 입력 칸에 지금 이름 (골라짐), 새 이름을 쳐 Enter
        f.feed(key(Key::F2));
        REQUIRE(cp.code().inputOpen());
        CHECK(cp.code().inputText() == "twice");
        f.feed(typed(U"doubled"));
        f.feed(key(Key::Enter));
        CHECK_FALSE(cp.code().inputOpen());
        tick();
        const std::string renamed = cp.code().text();
        CHECK(renamed.find("twice") == std::string::npos);
        CHECK(cp.code().buffer().line(1) == "import { doubled } from \"./util\"");
        CHECK(cp.code().buffer().line(3) == "  const counter = doubled(1)");
        CHECK(cp.code().buffer().line(4) == "  const other = doubled(counter)");
        CHECK(cp.code().buffer().selection().caret == editor::gui::CodePos{3, 20}); // 새 이름 안의 같은 자리
        CHECK(cp.text() == renamed);
        // 다른 파일 — drafts (✎)
        REQUIRE(cp.scriptDrafts().contains("rpg.util"));
        CHECK(cp.scriptDrafts().at("rpg.util") == "export function doubled(x: number): number { return x * 2 }\n");
        CHECK(cp.items()[1].draft);
        const auto msg = std::ranges::find_if(cp.issueLines(), [](const editor::gui::ContentIssueLine& l) {
            return l.text.starts_with("'doubled' 로 바꿨다 — 이 파일 3 곳 · 다른 파일 1 개");
        });
        CHECK(msg != cp.issueLines().end());
        // 이 파일의 바꾸기는 한 되돌리기 단계
        f.feed(key(Key::Z, Modifiers::kCtrl));
        CHECK(cp.code().text() == store["rpg.tick"]);
        f.feed(key(Key::Y, Modifiers::kCtrl));
        CHECK(cp.code().text() == renamed);
        // 보관한 글이 작업 공간에 — 진단이 rpg.util 의 doubled 를 안다 (오류 없음)
        client::runGuiScriptAnalysis(cp, host, now + 1.0);
        CHECK_FALSE(cp.scriptMarksStale());
        CHECK(cp.scriptMarks().empty());
        // F12 — rpg.util 을 연다: 보관한 글로 (고침), tick 은 보관으로
        f.feed(key(Key::Home, Modifiers::kCtrl));
        for (int i = 0; i < 3; ++i) {
            f.feed(key(Key::Down));
        }
        f.feed(key(Key::Home));
        f.feed(key(Key::Home));
        for (int i = 0; i < 20; ++i) {
            f.feed(key(Key::Right));
        }
        f.feed(key(Key::F12));
        tick();
        tick();
        REQUIRE(cp.selected() == "rpg.util");
        CHECK(cp.code().text() == "export function doubled(x: number): number { return x * 2 }\n");
        CHECK(cp.dirty());
        CHECK(cp.scriptDrafts().contains("rpg.tick"));
        CHECK_FALSE(cp.scriptDrafts().contains("rpg.util"));
        CHECK(cp.items()[0].draft);
        // 버리기 — 팩 값으로, 다른 항목으로 옮겨도 보관하지 않는다
        f.feed(click(paneCenter(d, kContent, cp.discardHandle())));
        view();
        CHECK(cp.code().text() == store["rpg.util"]);
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(0))));
        view();
        view();
        CHECK_FALSE(cp.scriptDrafts().contains("rpg.util"));
        CHECK(cp.code().text() == renamed); // tick 은 보관한 글
        // F2 를 이름이 아닌 곳에서 · Esc 는 바꾸지 않는다
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        f.feed(key(Key::End, Modifiers::kCtrl));
        f.feed(key(Key::F2));
        CHECK_FALSE(cp.code().inputOpen());
        CHECK(cp.message().starts_with("F2 — 이름 위에서"));
        f.feed(key(Key::Up));
        f.feed(key(Key::Up));
        f.feed(key(Key::Home));
        f.feed(key(Key::Right)); // "  const other …" 의 const 안
        f.feed(key(Key::Right));
        f.feed(key(Key::Right));
        f.feed(key(Key::F2));
        REQUIRE(cp.code().inputOpen());
        f.feed(key(Key::Escape));
        tick();
        CHECK(cp.code().text() == renamed);
        std::filesystem::remove_all(root, ec);
    }

    TEST_CASE("content panel (UI-R5-02): Shift+Alt+F 서식 맞추기 — IDE 와 같은 서식기, 한 되돌리기 단계, 이미 맞음 · 문법 오류 · 보기만") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ContentPanel& cp = f.ws->content();
        f.show(kContent);
        std::string current = "export function twice(x: number): number {\nreturn x * 2\n}\n";
        bool editable = true;
        const auto view = [&] {
            editor::gui::ContentView v;
            v.available = true;
            v.editable = editable;
            v.kind = cp.kind();
            v.groups = {{"rpg · 프로젝트", {{"rpg.util", false}}}};
            v.selected = cp.selected();
            if (v.selected == "rpg.util") {
                v.current = current;
            }
            cp.setView(std::move(v));
            f.frame();
        };
        const auto at = [&](gui::ComponentHandle listHandle, std::optional<gui::LayoutRect> r) {
            REQUIRE(r);
            const gui::DockGroupBox g = groupOf(d, kContent);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
                if (b.component == listHandle) {
                    list = b.bounds;
                }
            }
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };
        view();
        f.feed(click(paneCenter(d, kContent, cp.kindHandle(4))));
        view();
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(0))));
        view();
        view();
        REQUIRE(cp.selected() == "rpg.util");
        const std::string original = cp.code().text();
        REQUIRE(original == current);
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        f.feed(key(Key::F, Modifiers::kShift | Modifiers::kAlt));
        const std::string formatted = "export function twice(x: number): number {\n  return x * 2\n}\n";
        CHECK(cp.code().text() == formatted);
        CHECK(cp.text() == formatted); // 고친 글 = 보낼 글
        CHECK(cp.dirty());
        CHECK(cp.message() == "서식을 맞췄다 (Ctrl+Z 로 되돌린다)");
        // 한 되돌리기 단계
        f.feed(key(Key::Z, Modifiers::kCtrl));
        CHECK(cp.code().text() == original);
        f.feed(key(Key::Y, Modifiers::kCtrl));
        CHECK(cp.code().text() == formatted);
        // 다시 — 이미 맞다
        f.feed(key(Key::F, Modifiers::kShift | Modifiers::kAlt));
        CHECK(cp.code().text() == formatted);
        CHECK(cp.message() == "서식이 이미 맞다");
        // 문법 오류 — 글을 그대로 두고 알린다
        f.feed(key(Key::End, Modifiers::kCtrl));
        f.feed(typed(U"function ("));
        const std::string broken = cp.code().text();
        f.feed(key(Key::F, Modifiers::kShift | Modifiers::kAlt));
        CHECK(cp.code().text() == broken);
        CHECK(cp.message().starts_with("서식을 맞추지 못했다 — "));
        // 보기만 — 맞추지 않는다
        f.feed(click(paneCenter(d, kContent, cp.discardHandle())));
        editable = false;
        view();
        view();
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        f.feed(key(Key::F, Modifiers::kShift | Modifiers::kAlt));
        CHECK(cp.code().text() == original);
        CHECK(cp.message() == "서식 맞추기 — 보기만 하는 스크립트다");
    }

    TEST_CASE("content panel (ADR-0211): 디버거 — 줄 번호 칸 왼쪽 끝 = 중단점 (ImGui 와 같은 서비스), 칠하기, showScriptLine, 디버거 탭 자리") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ContentPanel& cp = f.ws->content();
        // 디버거 탭 — 출력 그룹의 알림 뒤
        CHECK(sameGroup(d, kDebuggerPane, kNotices));
        CHECK(tabOf(d, kDebuggerPane).bounds.x > tabOf(d, kNotices).bounds.x);
        f.show(kContent);
        const std::map<std::string, std::string, std::less<>> store{
            {"rpg.tick", "export function tick() {\n  let a = 1\n  a = a + 1\n}\n"}, {"rpg.util", "export const u = 1\n"}};
        const auto view = [&] {
            editor::gui::ContentView v;
            v.available = true;
            v.editable = true;
            v.kind = cp.kind();
            v.groups = {{"rpg · 프로젝트", {{"rpg.tick", false}, {"rpg.util", false}}}};
            v.selected = cp.selected();
            if (const auto it = store.find(v.selected); it != store.end()) {
                v.current = it->second;
            }
            cp.setView(std::move(v));
            f.frame();
        };
        editor::services::ScriptDebugService svc; // 열지 않은 서비스 — 중단점은 세션 사이에 남는다
        cp.setDebugger(&svc);
        view();
        // [편집기에서 보기] 길 — 종류가 규칙이어도 스크립트로 바꿔 그 줄로
        REQUIRE(cp.kind() != content::ContentKind::Script);
        cp.showScriptLine("rpg.tick", 3);
        view();
        view();
        REQUIRE(cp.kind() == content::ContentKind::Script);
        REQUIRE(cp.selected() == "rpg.tick");
        REQUIRE(cp.codeMode());
        CHECK(cp.code().buffer().selection().caret == editor::gui::CodePos{2, 0});
        // 줄 번호 칸 왼쪽 끝을 누르면 그 줄 (1 부터) 의 중단점 — 다시 누르면 지운다
        const gui::DockGroupBox g = groupOf(d, kContent);
        gui::LayoutRect code{};
        for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
            if (b.component == cp.codeHandle()) {
                code = b.bounds;
            }
        }
        const auto gutterAt = [&](usize line) {
            return Vec2{static_cast<f32>(g.content.x + code.x + 6),
                        static_cast<f32>(g.content.y + code.y + (static_cast<double>(line) + 0.5) * cp.code().lineHeight() - cp.code().scrollY())};
        };
        const auto clickAt = [&](Vec2 p) {
            f.feed(std::vector<PlatformEvent>{MouseMove{p, {}}, MouseButtonDown{MouseButton::Left, p, 1}, MouseButtonUp{MouseButton::Left, p}});
        };
        clickAt(gutterAt(1));
        CHECK(svc.breakpointLines("rpg", "scripts/tick.ts") == std::vector<u32>{2});
        CHECK(cp.code().breakpoints() == std::vector<usize>{1}); // 편집기가 칠한다 (0 부터)
        CHECK(cp.code().text() == store.at("rpg.tick"));         // 글 · 선택은 그대로
        clickAt(gutterAt(1));
        CHECK(svc.breakpointLines("rpg", "scripts/tick.ts").empty());
        f.frame();
        CHECK(cp.code().breakpoints().empty());
        CHECK_FALSE(cp.code().currentLine()); // 멈춘 세션이 없다
        // 같은 항목이면 캐럿만 · 다른 스크립트면 연다
        cp.showScriptLine("rpg.tick", 1);
        CHECK(cp.code().buffer().selection().caret == editor::gui::CodePos{0, 0});
        cp.showScriptLine("rpg.util", 1);
        view();
        view();
        CHECK(cp.selected() == "rpg.util");
        // 디버거를 빼면 그 칸은 줄 고르기
        cp.setDebugger(nullptr);
        clickAt(gutterAt(0));
        CHECK(cp.code().buffer().selectedText() == "export const u = 1\n");
    }

    TEST_CASE("content panel (ADR-0213): Ctrl+Shift+F 여러 파일 찾기 — 작업 공간 (drafts 포함) · 대소문자 무시 · 파일 수 · 누르면 그 파일 · 없음") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ContentPanel& cp = f.ws->content();
        f.show(kContent);
        test::FakeHost host;
        const std::filesystem::path root = std::filesystem::temp_directory_path() / "sbx-tests" / "gui-script-search";
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        std::filesystem::create_directories(root / "rpg" / "scripts");
        std::ofstream(root / "rpg" / "pack.json", std::ios::binary) << R"({"id": "rpg", "version": "1.0.0"})";
        std::map<std::string, std::string, std::less<>> store;
        store["rpg.util"] = "export function twice(x: number): number { return x * 2 }\n";
        store["rpg.tick"] = "import { defineSystem } from \"sandbox\"\nimport { twice } from \"./util\"\n"
                            "export default defineSystem({ id: \"rpg.tick\", onTick(ctx) {\n  const counter = twice(1)\n"
                            "  const other = twice(counter)\n} })\n";
        std::ofstream(root / "rpg" / "scripts" / "util.ts", std::ios::binary) << store["rpg.util"];
        std::ofstream(root / "rpg" / "scripts" / "tick.ts", std::ios::binary) << store["rpg.tick"];
        content::ContentLoadResult loaded = content::ContentLoader::load(root, std::vector<std::string>{"rpg"}, host.cat);
        REQUIRE_MESSAGE(loaded.ok(), loaded.errorCount());
        host.contentDb = &loaded.db;
        const auto view = [&] {
            editor::gui::ContentView v;
            v.available = true;
            v.editable = true;
            v.kind = cp.kind();
            v.groups = {{"rpg · 프로젝트", {{"rpg.tick", false}, {"rpg.util", false}}}};
            v.selected = cp.selected();
            if (const auto it = store.find(v.selected); it != store.end()) {
                v.current = it->second;
            }
            cp.setView(std::move(v));
            f.frame();
        };
        const auto at = [&](gui::ComponentHandle listHandle, std::optional<gui::LayoutRect> r) {
            REQUIRE(r);
            const gui::DockGroupBox g = groupOf(d, kContent);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
                if (b.component == listHandle) {
                    list = b.bounds;
                }
            }
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };
        f64 now = 1.0;
        const auto tick = [&] {
            now += 0.01;
            client::runGuiScriptAnalysis(cp, host, now);
            view();
        };
        const auto search = [&](std::u32string_view q) { // Ctrl+Shift+F · 칸 글 바꾸기 · Enter → 앱
            f.feed(key(Key::F, Modifiers::kCtrl | Modifiers::kShift));
            REQUIRE(cp.code().inputOpen());
            f.feed(key(Key::A, Modifiers::kCtrl));
            f.feed(typed(q));
            f.feed(key(Key::Enter));
            tick();
        };
        const auto header = [&]() -> std::string {
            for (const auto& l : cp.issueLines()) {
                if (l.text.starts_with("찾기 '")) {
                    return l.text;
                }
            }
            return {};
        };
        view();
        f.feed(click(paneCenter(d, kContent, cp.kindHandle(4))));
        view();
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(0))));
        view();
        view();
        REQUIRE(cp.selected() == "rpg.tick");
        // Ctrl+F (Shift 없이) 는 그대로 파일 안 찾기 줄
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        f.feed(key(Key::F, Modifiers::kCtrl));
        CHECK(cp.code().findOpen());
        f.feed(key(Key::Escape));
        // 캐럿의 이름이 처음 글 — "twice" 위 (3 줄 20)
        f.feed(key(Key::Home, Modifiers::kCtrl));
        for (int i = 0; i < 3; ++i) {
            f.feed(key(Key::Down));
        }
        f.feed(key(Key::Home));
        f.feed(key(Key::Home));
        for (int i = 0; i < 20; ++i) {
            f.feed(key(Key::Right));
        }
        f.feed(key(Key::F, Modifiers::kCtrl | Modifiers::kShift));
        REQUIRE(cp.code().inputOpen());
        CHECK(cp.code().inputText() == "twice");
        f.feed(key(Key::Enter));
        tick();
        REQUIRE(cp.references().size() == 4); // tick 3 · util 1
        CHECK(header().starts_with("찾기 'twice' — 4 곳 · 파일 2 개"));
        CHECK(cp.code().text() == store["rpg.tick"]); // 글은 그대로
        // 대소문자 무시
        search(U"TWICE");
        CHECK(cp.references().size() == 4);
        // util 의 결과를 누르면 그 파일 · 그 자리
        const auto& lines = cp.issueLines();
        const auto hit = std::ranges::find_if(lines, [](const editor::gui::ContentIssueLine& l) { return l.text.starts_with("scripts/util.ts:1"); });
        REQUIRE(hit != lines.end());
        const usize hitAt = static_cast<usize>(hit - lines.begin());
        // 문제 칸은 작다 (60 px) — 그 줄이 보일 때까지 휠로 내린다 (사람처럼)
        const Vec2 issuesMid = paneCenter(d, kContent, cp.issuesHandle());
        for (int i = 0; i < 20 && !cp.issueBounds(hitAt); ++i) {
            f.feed(std::vector<PlatformEvent>{MouseMove{issuesMid, {}}, MouseWheel{{0.f, -1.f}}});
        }
        f.feed(click(at(cp.issuesHandle(), cp.issueBounds(hitAt))));
        tick();
        tick();
        REQUIRE(cp.selected() == "rpg.util");
        CHECK(cp.code().buffer().selection().caret == editor::gui::CodePos{0, 16});
        // util 을 고친 채 (drafts) tick 으로 — 찾기는 보관한 글에서도
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        f.feed(key(Key::End, Modifiers::kCtrl));
        f.feed(typed(U"// twice again"));
        REQUIRE(cp.dirty());
        f.feed(click(at(cp.itemListHandle(), cp.itemBounds(0))));
        view();
        view();
        REQUIRE(cp.selected() == "rpg.tick");
        REQUIRE(cp.scriptDrafts().contains("rpg.util"));
        f.feed(click(paneCenter(d, kContent, cp.codeHandle())));
        search(U"again");
        REQUIRE(cp.references().size() == 1);
        CHECK(cp.references()[0].id == "rpg.util");
        CHECK(cp.references()[0].line == 2);
        // 없으면 안내
        search(U"zzz_none");
        CHECK(cp.references().empty());
        CHECK(cp.message().starts_with("찾기 — 'zzz_none'"));
        std::filesystem::remove_all(root, ec);
    }

    TEST_CASE("workspace toolbar (ADR-0229): 메뉴 바 아래 띠 · 도킹은 그 아래 · hover 안내 · 꺼진 단추 · 누르면 명령 · 켜짐만 바뀌면 그 자리") {
        Fixture f;
        DockWorkspace& d = f.dock();
        bool stoppable = false;
        REQUIRE(f.commands.add({"world.play", "플레이", "F5", "global", {}, [] {}, {}}));
        REQUIRE(f.commands.add({"world.stop", "멈춤", "", "global", [&] { return stoppable; }, [] {}, {}}));
        REQUIRE(f.commands.add({"studio.build", "빌드", "Ctrl+B", "global", {}, [] {}, {}}));
        f.ws->refreshShown();
        f.frame();
        // ImGui 셸 툴바와 같은 갈래 — 등록된 명령만 (툴 · 되돌리기 · 저장 · 테스트는 이 명령 표에 없다), 갈래 사이 구분선
        const editor::gui::Toolbar* tb = d.toolbar();
        REQUIRE(tb != nullptr);
        REQUIRE(tb->items().size() == 4);
        CHECK(tb->items()[0].label == "플레이");
        CHECK(tb->items()[0].hint == "플레이 · F5");
        CHECK_FALSE(tb->items()[1].enabled);
        CHECK(tb->items()[2].command_id == 0);
        CHECK(tb->items()[3].label == "빌드");
        // 띠는 메뉴 바 아래, 도킹은 띠 아래
        const gui::LayoutRect band = d.toolbarBounds();
        CHECK(band.y == doctest::Approx(DockWorkspace::kMenuBarHeight));
        CHECK(band.height == doctest::Approx(editor::gui::Toolbar::kHeight));
        CHECK(groupOf(d, kScene).bounds.y >= band.y + band.height);
        const auto at = [&](usize i) {
            const auto b = tb->itemBounds(i);
            REQUIRE(b);
            return center({band.x + b->x, band.y + b->y, b->width, b->height});
        };
        CHECK(d.wantsPointer({at(0).x, at(0).y}));
        // hover = 오른쪽 끝 안내
        f.feed(MouseMove{at(3), {}});
        f.frame();
        CHECK(tb->hint() == "빌드 · Ctrl+B");
        // 툴팁 (UI-R3-11) — 머문 지 kTooltipFrames frame 뒤에 포인터 아래 떠 있는 안내, 누르면 숨고 움직이면 다시 센다
        CHECK(d.tooltip().empty());
        for (u32 i = 0; i < DockWorkspace::kTooltipFrames; ++i) {
            f.frame();
        }
        CHECK(d.tooltip() == "빌드 · Ctrl+B");
        CHECK(d.tooltipBounds().y > band.y + band.height - 20); // 포인터 아래 (띠를 가리지 않게)
        CHECK(d.tooltipBounds().width > 0);
        f.feed(MouseButtonDown{MouseButton::Left, at(3), 1});
        f.feed(MouseButtonUp{MouseButton::Left, at(3)});
        (void)f.ws->takeIntent();
        f.frame();
        CHECK(d.tooltip().empty());
        // 패널이 고른 안내 (setTooltip — frame 마다) 가 툴바보다 먼저, 창 오른쪽 끝에서는 왼쪽으로
        const gui::LayoutSize full = f.size; // 배율 1 — UI 단위 = 창
        f.feed(MouseMove{{static_cast<f32>(full.width - 5), 300}, {}});
        for (u32 i = 0; i < DockWorkspace::kTooltipFrames; ++i) {
            d.setTooltip("아주 긴 안내 글 — 창 오른쪽 끝에서 잘리지 않는다");
            f.frame();
        }
        CHECK(d.tooltip() == "아주 긴 안내 글 — 창 오른쪽 끝에서 잘리지 않는다");
        CHECK(d.tooltipBounds().x + d.tooltipBounds().width <= full.width);
        f.frame(); // 다시 부르지 않으면 없다
        CHECK(d.tooltip().empty());
        f.feed(MouseMove{at(1), {}});
        f.frame();
        CHECK(tb->hint() == "멈춤 (지금은 쓸 수 없다)");
        // 꺼진 단추는 눌러도 그대로, 켜진 단추 = 메뉴와 같은 명령 (포커스 패널은 그대로 — 툴바는 포인터만)
        const gui::DockPaneId focus = d.focusedPane();
        f.feed(click(at(1)));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(at(3)));
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::RunCommand);
        CHECK(intent->command == "studio.build");
        CHECK(d.focusedPane() == focus);
        // 켜짐만 바뀌면 다시 mount 하지 않는다 — hover 가 남는다
        f.feed(MouseMove{at(1), {}});
        f.frame();
        stoppable = true;
        f.ws->refreshShown();
        f.frame();
        CHECK(d.toolbar() == tb);
        CHECK(tb->items()[1].enabled);
        CHECK(tb->hint() == "멈춤");
        f.feed(click(at(1)));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->command == "world.stop");
        // 켜진 상태 (UI-R2-04, ADR-0269) — 빌드 중이면 눌린 모양 · 프로젝트 메뉴의 체크 칸, 그 자리 (다시 mount 하지 않는다)
        bool building = false;
        REQUIRE(f.commands.setChecked("studio.build", [&] { return building; }));
        f.ws->refreshShown();
        f.frame();
        CHECK_FALSE(tb->items()[3].checked);
        building = true;
        f.ws->refreshShown();
        f.frame();
        CHECK(d.toolbar() == tb);
        CHECK(tb->items()[3].checked);
        CHECK_FALSE(tb->items()[0].checked); // 상태가 없는 명령
        const auto project = std::ranges::find_if(f.ws->menus(), [](const gui::MenuBarItem& m) { return m.label == "프로젝트"; });
        REQUIRE(project != f.ws->menus().end());
        const auto buildItem = std::ranges::find_if(project->items, [](const gui::MenuItem& m) { return m.label.starts_with("빌드"); });
        REQUIRE(buildItem != project->items.end());
        CHECK(buildItem->kind == gui::MenuItemKind::checkbox);
        CHECK(buildItem->checked);
        // 빈 목록 = 띠 없음 — 도킹이 다시 메뉴 바 바로 아래
        REQUIRE(d.setToolbar({}));
        f.frame();
        CHECK(d.toolbar() == nullptr);
        CHECK(d.toolbarBounds().height == 0);
        CHECK(groupOf(d, kScene).bounds.y < DockWorkspace::kMenuBarHeight + editor::gui::Toolbar::kHeight);
    }

    TEST_CASE("workspace command palette (UI-R2-08): 떠 있는 팔레트 — 명령 표 전체 · 찾기 · 꺼진 명령은 실행하지 않음 · Enter = RunCommand · Esc") {
        Fixture f;
        DockWorkspace& d = f.dock();
        bool checkable = false;
        REQUIRE(f.commands.add({"studio.build", "빌드", "Ctrl+B", "global", {}, [] {}, {}}));
        REQUIRE(f.commands.add({"studio.check", "프로젝트 검사", "", "global", [&] { return checkable; }, [] {}, {}}));
        f.frame();
        REQUIRE(f.ws->palette() == nullptr);
        REQUIRE(f.ws->openPalette());
        f.frame();
        editor::gui::CommandPalette* pal = f.ws->palette();
        REQUIRE(pal != nullptr);
        CHECK(d.modalOpen());
        CHECK(pal->results().size() == f.commands.commands().size());
        // 꺼진 명령 — 골라도 실행 (intent) 하지 않는다
        f.feed(typed(U"프로젝트 검사"));
        REQUIRE(pal->results().size() == 1);
        f.feed(key(Key::Enter));
        CHECK_FALSE(f.ws->takeIntent());
        // 켜진 명령 — RunCommand · 닫힘
        pal->setQuery("빌드");
        f.frame();
        REQUIRE_FALSE(pal->results().empty());
        CHECK(pal->results()[0]->id == "studio.build");
        f.feed(key(Key::Enter));
        f.frame();
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::RunCommand);
        CHECK(intent->command == "studio.build");
        CHECK(f.ws->palette() == nullptr);
        CHECK_FALSE(d.modalOpen());
        // Esc — 닫기만
        REQUIRE(f.ws->openPalette());
        f.frame();
        REQUIRE(f.ws->palette() != nullptr);
        f.feed(key(Key::Escape));
        f.frame();
        CHECK(f.ws->palette() == nullptr);
        CHECK_FALSE(f.ws->takeIntent());
    }

    TEST_CASE("workspace menu bar (ADR-0215): GraphicsUI OverlayManager — 띠 · 펼치기 · 옮겨 바꾸기 · 누르면 명령 · 하위 메뉴의 패널 · 프리셋 · 키 · 바깥") {
        Fixture f;
        DockWorkspace& d = f.dock();
        int built = 0;
        bool checkable = false;
        REQUIRE(f.commands.add({"studio.build", "빌드", "Ctrl+B", "global", {}, [&] { ++built; }, {}}));
        REQUIRE(f.commands.add({"studio.check", "프로젝트 검사", "", "global", [&] { return checkable; }, [] {}, {}}));
        REQUIRE(f.commands.add({"edit.undo", "되돌리기", "", "global", {}, [] {}, "Ctrl+Z"}));
        f.ws->refreshShown();
        f.frame();
        const auto& menus = f.ws->menus();
        REQUIRE(menus.size() == 6);
        CHECK(menus[0].label == "파일");
        CHECK_FALSE(menus[0].enabled); // 이 명령 표에 파일 명령이 없다 — 빈 메뉴는 꺼진다
        CHECK(menus[4].label == "프로젝트");
        REQUIRE(menus[4].items.size() == 2); // 검사 · 빌드 (테스트 명령은 등록되지 않았다)
        CHECK_FALSE(menus[4].items[0].enabled);
        CHECK(menus[4].items[1].label == "빌드    Ctrl+B");
        CHECK(menus[1].items[0].label == "되돌리기    Ctrl+Z"); // keyHint 도 글로
        // 도킹은 띠 아래
        CHECK(groupOf(d, kScene).bounds.y >= DockWorkspace::kMenuBarHeight);
        CHECK(d.wantsPointer({10, 10}));
        const auto title = [&](usize i) { return center(d.menuTitleBounds(i)); };
        const auto itemAt = [&](usize layer, const std::vector<gui::MenuItem>& items, usize index) {
            const auto layers = d.menuLayers();
            REQUIRE(layers.size() > layer);
            double y = layers[layer].bounds.y + 4;
            for (usize i = 0; i < index; ++i) {
                y += items[i].kind == gui::MenuItemKind::separator ? 9.0 : 28.0;
            }
            return Vec2{static_cast<f32>(layers[layer].bounds.x + 20), static_cast<f32>(y + 14)};
        };
        // 프로젝트 칸을 누르면 펼친다 — 그리기는 맨 위 (overlay)
        f.feed(click(title(4)));
        REQUIRE(d.menuOpen());
        CHECK(d.openMenu() == std::optional<usize>(4));
        CHECK_FALSE(f.frame().overlay.empty());
        // 꺼진 항목 (검사) 은 눌러도 그대로 — 빌드를 누르면 명령 · 닫힘
        f.feed(click(itemAt(0, menus[4].items, 0)));
        CHECK(d.menuOpen());
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(itemAt(0, menus[4].items, 1)));
        CHECK_FALSE(d.menuOpen());
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::RunCommand);
        CHECK(intent->command == "studio.build");
        // 같은 칸을 다시 누르면 닫는다 · 열린 채 다른 칸 위로 옮기면 그 메뉴
        f.feed(click(title(1)));
        CHECK(d.openMenu() == std::optional<usize>(1));
        f.feed(MouseMove{title(2), {}});
        CHECK(d.openMenu() == std::optional<usize>(2));
        f.feed(click(title(2)));
        CHECK_FALSE(d.menuOpen());
        // 보기 › 패널 (하위 메뉴) › 콘텐츠 — 그 패널을 앞으로
        REQUIRE(tabOf(d, kContent).group_active != kContent);
        f.feed(click(title(2)));
        f.feed(MouseMove{itemAt(0, menus[2].items, 0), {}}); // "패널" 위 = 하위 메뉴
        REQUIRE(d.menuLayers().size() == 2);
        const auto& panes = menus[2].items[0].submenu;
        const auto content = std::ranges::find_if(panes, [](const gui::MenuItem& m) { return m.label == "콘텐츠"; });
        REQUIRE(content != panes.end());
        CHECK_FALSE(content->checked);
        f.feed(MouseMove{itemAt(1, panes, static_cast<usize>(content - panes.begin())), {}});
        f.feed(click(itemAt(1, panes, static_cast<usize>(content - panes.begin()))));
        CHECK_FALSE(d.menuOpen());
        CHECK_FALSE(f.ws->takeIntent()); // 작업 공간 안의 일
        f.frame();
        CHECK(groupOf(d, kContent).active == kContent);
        f.ws->refreshShown();
        const auto& panes2 = f.ws->menus()[2].items[0].submenu;
        CHECK(std::ranges::find_if(panes2, [](const gui::MenuItem& m) { return m.label == "콘텐츠"; })->checked); // 보이면 체크
        // 보기 › 배치: play — 출력 · 도구가 한 그룹 (scene 배치에서는 아니다)
        CHECK_FALSE(sameGroup(d, kConsole, kShortcuts));
        f.feed(click(title(2)));
        const auto play = std::ranges::find_if(menus[2].items, [](const gui::MenuItem& m) { return m.label == "배치: play"; });
        REQUIRE(play != menus[2].items.end());
        f.feed(click(itemAt(0, menus[2].items, static_cast<usize>(play - menus[2].items.begin()))));
        CHECK_FALSE(f.ws->takeIntent());
        f.frame();
        CHECK(sameGroup(d, kConsole, kShortcuts));
        // 키 — F10 = 켜진 첫 메뉴 (편집), → = 다음 메뉴, Esc = 닫기, Enter = 고른 항목
        f.feed(key(Key::F10));
        CHECK(d.openMenu() == std::optional<usize>(1));
        f.feed(key(Key::Right));
        CHECK(d.openMenu() == std::optional<usize>(2));
        f.feed(key(Key::Escape));
        CHECK_FALSE(d.menuOpen());
        checkable = true; // when 이 참이 되면 다음 refresh 부터 켜진다
        f.ws->refreshShown();
        f.feed(click(title(4)));
        f.feed(key(Key::Enter)); // 처음 고른 = 켜진 첫 항목 (검사)
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->command == "studio.check");
        // 바깥을 누르면 닫기만 — 아래 패널은 누르지 않는다
        f.feed(click(title(4)));
        const gui::DockPaneId before = d.focusedPane();
        f.feed(click(center(groupOf(d, kScene).content)));
        CHECK_FALSE(d.menuOpen());
        CHECK(d.focusedPane() == before);
        CHECK(built == 0); // 메뉴는 의도만 — 실행은 앱이 (RunCommand)
    }

    TEST_CASE("simulation · players panels (ADR-0183): run control like the developer window, role buttons by the server rule") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::SimulationPanel& sp = f.ws->simulation();
        editor::gui::PlayersPanel& pp = f.ws->players();
        using editor::gui::SimAction;
        // 자리 — 도구 그룹, 통계 뒤 (앞은 인스펙터 그대로)
        CHECK(sameGroup(d, kSimulation, kStats));
        CHECK(sameGroup(d, kPlayers, kStats));
        CHECK(tabOf(d, kSimulation).bounds.x > tabOf(d, kStats).bounds.x);
        CHECK(tabOf(d, kPlayers).bounds.x > tabOf(d, kSimulation).bounds.x);
        CHECK(groupOf(d, kInspector).active == kInspector);
        const auto takeKind = [&](WorkspaceIntent::Kind k) {
            auto i = f.ws->takeIntent();
            REQUIRE(i);
            CHECK(i->kind == k);
            return *i;
        };

        // 실행 — 월드가 없으면 꺼짐
        f.show(kSimulation);
        f.feed(click(paneCenter(d, kSimulation, sp.pauseHandle())));
        f.feed(click(paneCenter(d, kSimulation, sp.fitHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        // 진단 창과 같은 입력으로 만든 값
        WorldInfo w;
        w.name = "ecosystem_small";
        w.tick = 120;
        w.entities = 42;
        w.speed = 2;
        w.ticksPerSecond = 40;
        w.targetTicksPerSecond = 60; // 못 따라간다 → 오류색
        w.tickMs = 1.25;
        w.canControl = true;
        PanelInputs in;
        in.world = &w;
        in.grid = true;
        in.details = false;
        in.zoom = 32;
        const auto setSim = [&] {
            sp.setModel(makeGuiSimulationModel(in));
            f.frame();
        };
        setSim();
        const editor::gui::SimulationModel& m = sp.model();
        CHECK(m.headline == "ecosystem_small · tick 120");
        REQUIRE(m.lines.size() == 3);
        CHECK(m.lines[0].value == "42");
        CHECK(m.lines[1].value == "40.0 / 60 TPS");
        CHECK(m.lines[1].tone == editor::gui::StatTone::Error);
        CHECK(sp.pauseLabel() == "일시정지 (Space)");
        CHECK(sp.speedText() == "속도 ×2");
        // 단추 → 의도 (앱이 PanelActions), 한 틱은 일시정지 중에만, 선택 해제는 선택이 있을 때만
        f.feed(click(paneCenter(d, kSimulation, sp.pauseHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::Simulation).value == static_cast<int>(SimAction::TogglePause));
        f.feed(click(paneCenter(d, kSimulation, sp.stepHandle())));
        f.feed(click(paneCenter(d, kSimulation, sp.clearHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(paneCenter(d, kSimulation, sp.fasterHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::Simulation).value == static_cast<int>(SimAction::Faster));
        f.feed(click(paneCenter(d, kSimulation, sp.slowerHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::Simulation).value == static_cast<int>(SimAction::Slower));
        f.feed(click(paneCenter(d, kSimulation, sp.gridHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::Simulation).value == static_cast<int>(SimAction::ToggleGrid));
        f.feed(click(paneCenter(d, kSimulation, sp.detailsHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::Simulation).value == static_cast<int>(SimAction::ToggleDetails));
        w.paused = true;
        in.selection = "선택 1 — eco.rabbit #7";
        setSim();
        CHECK(sp.model().lines[1].value == "일시정지");
        CHECK(sp.pauseLabel() == "재개 (Space)");
        f.feed(click(paneCenter(d, kSimulation, sp.stepHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::Simulation).value == static_cast<int>(SimAction::Step));
        f.feed(click(paneCenter(d, kSimulation, sp.clearHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::Simulation).value == static_cast<int>(SimAction::ClearSelection));
        // 역할이 실행 제어를 못 하면 — 일시정지 · 속도 꺼짐, 보기 (맞춤) 는 그대로
        w.canControl = false;
        setSim();
        f.feed(click(paneCenter(d, kSimulation, sp.pauseHandle())));
        f.feed(click(paneCenter(d, kSimulation, sp.fasterHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(paneCenter(d, kSimulation, sp.fitHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::Simulation).value == static_cast<int>(SimAction::FitCamera));

        // 접속자 — 서버와 같은 규칙 (canAssignRole): admin 은 자기보다 낮은 사람을 admin 아래로만
        f.show(kPlayers);
        CHECK(pp.hint().starts_with("접속자 정보가 없다"));
        PlayersInfo info;
        info.myRole = 3; // admin
        info.players = {{1, 4, "host", false}, {2, 3, "me", true}, {3, 1, "guest", false}};
        info.message = "거절: 그 역할은 줄 수 없다";
        pp.setModel(makeGuiPlayersModel(info));
        f.frame();
        const editor::gui::PlayersModel& pm = pp.model();
        REQUIRE(pm.players.size() == 3);
        CHECK(pm.players[1].who == "me #2 (나)");
        CHECK(pm.players[0].assignable == 0); // owner 는 바꿀 수 없다
        CHECK(pm.players[1].assignable == 0); // 자기
        CHECK(pm.players[2].assignable != 0);
        CHECK((pm.players[2].assignable & (1u << 1)) == 0); // 지금 역할은 빼고
        CHECK(pm.roleNames[4] == "owner (주인)");
        const auto rowAt = [&](usize row) {
            const gui::DockGroupBox g = groupOf(d, kPlayers);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kPlayers)->lastLayout()->boxes()) {
                if (b.component == pp.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = pp.rowBounds(row);
            REQUIRE(r);
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };
        f.feed(click(rowAt(0)));
        CHECK(pp.selectedRow() == 0u);
        CHECK(pp.hint() == "host #1 — 지금 역할로는 바꿀 수 없다");
        f.feed(click(paneCenter(d, kPlayers, pp.roleHandle(0))));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(key(Key::Down));
        CHECK(pp.hint() == "자기 역할은 바꿀 수 없다");
        f.feed(key(Key::Down));
        CHECK(pp.hint() == "guest #3 의 역할");
        // 줄 수 있는 첫 역할 → SetRole (value = clientId)
        usize give = editor::gui::PlayersModel::kRoles;
        for (usize r = 0; r < editor::gui::PlayersModel::kRoles; ++r) {
            if ((pm.players[2].assignable & (1u << r)) != 0) {
                give = r;
                break;
            }
        }
        REQUIRE(give < editor::gui::PlayersModel::kRoles);
        f.feed(click(paneCenter(d, kPlayers, pp.roleHandle(give))));
        {
            const WorkspaceIntent i = takeKind(WorkspaceIntent::Kind::SetRole);
            CHECK(i.value == 3);
            CHECK(i.role == static_cast<int>(give));
        }
        f.feed(click(paneCenter(d, kPlayers, pp.roleHandle(1)))); // 지금 역할 = 꺼짐
        CHECK_FALSE(f.ws->takeIntent());
        // 그 사람이 나가면 고른 것을 놓는다
        info.players.pop_back();
        pp.setModel(makeGuiPlayersModel(info));
        f.frame();
        CHECK_FALSE(pp.selectedRow());
    }

    TEST_CASE("script profile panel (ADR-0184): same tables and digits as the profile window, column clipping, copy a line") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::ScriptProfilePanel& sp = f.ws->profile();
        using L = editor::gui::ProfileLine;
        // 자리 — 출력 그룹의 테스트 뒤 (앞은 콘솔)
        CHECK(sameGroup(d, kProfile, kConsole));
        CHECK(tabOf(d, kProfile).bounds.x > tabOf(d, kTest).bounds.x);
        CHECK(groupOf(d, kConsole).active == kConsole);
        CHECK(makeGuiScriptProfileModel(std::nullopt).lines.empty());
        CHECK_FALSE(makeGuiScriptProfileModel(std::nullopt).available);

        ScriptProfileInfo info;
        info.server.push_back(scriptProfileRow("eco.regen", 30, 3000, 1'500'000, 1.0, 120'000, 150, 0, 0, 0, false));
        info.server.push_back(scriptProfileRow("eco.broken", 0, 0, 0, 1.0, 0, 0, 2, 1, 0, true));
        info.serverOmitted = 3;
        info.serverFunctions.push_back({"eco/scripts/regen.ts:4:3 (onTick)", 30, 2400, 0.8});
        info.engine.push_back({"movement", "simulate", 0.25, 0.5, 0.4});
        const editor::gui::ScriptProfileModel m = makeGuiScriptProfileModel(info);
        CHECK(m.available);
        REQUIRE(m.lines.size() == 1 + 1 + 2 + 1 + 1 + 1 + 1 + 1 + 1 + 1);
        CHECK(m.lines[0].kind == L::Kind::Section);
        CHECK(m.lines[0].cells.front() == "서버 (최근 통계 창 — 서버 시계)");
        CHECK(m.lines[1].kind == L::Kind::Columns);
        CHECK(m.lines[1].cells.size() == 10);
        // 진단 창과 같은 자릿수 — 호출/초 %.1f · 연료/호출 %.0f · ms/초 %.3f · ms/호출 %.4f · 최대 ms %.3f
        const std::vector<std::string> regen{"eco.regen", "30.0", "100", "1.500", "0.0500", "0.120", "150", "0", "0 · 0", "켜짐"};
        CHECK(m.lines[2].cells == regen);
        CHECK(m.lines[2].tone == editor::gui::StatTone::Text);
        CHECK(m.lines[3].cells.back() == "꺼짐");
        CHECK(m.lines[3].tone == editor::gui::StatTone::Warning); // 꺼짐 · 트랩
        CHECK(m.lines[4].kind == L::Kind::Note);
        CHECK(m.lines[4].cells.front() == "… 표 상한으로 빠진 시스템 3");
        CHECK(m.lines[7].cells == std::vector<std::string>{"eco/scripts/regen.ts:4:3 (onTick)", "30", "2400", "80.0 %", "80.0"});
        CHECK(m.lines[8].cells.front() == "엔진 시스템 (단계 · 최근 통계 창 — 서버 시계)");
        CHECK(m.lines[10].cells == std::vector<std::string>{"movement", "simulate", "0.250", "0.500", "40.0 %"});

        f.show(kProfile);
        REQUIRE(groupOf(d, kProfile).active == kProfile);
        sp.setModel(m);
        f.frame();
        // 열 — 좁으면 오른쪽 열이 잘린다 (첫 열 120 + 고정 폭)
        CHECK(sp.visibleColumns(2000, 10) == 10);
        CHECK(sp.visibleColumns(120 + 12 + 3 * editor::gui::ScriptProfilePanel::kCellW, 10) == 4);
        CHECK(sp.visibleColumns(100, 10) == 1);
        // 줄 고르기 → Ctrl+C = 탭으로
        const auto rowAt = [&](usize line) {
            const gui::DockGroupBox g = groupOf(d, kProfile);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kProfile)->lastLayout()->boxes()) {
                if (b.component == sp.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = sp.rowBounds(line);
            REQUIRE(r);
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };
        f.feed(click(rowAt(2)));
        CHECK(sp.selectedLine() == 2u);
        f.feed(key(Key::C, Modifiers::kCtrl));
        CHECK(f.clipboard == "eco.regen\t30.0\t100\t1.500\t0.0500\t0.120\t150\t0\t0 · 0\t켜짐");
        f.feed(key(Key::Down));
        CHECK(sp.selectedLine() == 3u);
        // 같은 모양의 새 값 — 고른 줄은 남는다, 줄이 줄면 놓는다
        info.server[0] = scriptProfileRow("eco.regen", 60, 6000, 3'000'000, 1.0, 120'000, 150, 0, 0, 0, false);
        sp.setModel(makeGuiScriptProfileModel(info));
        f.frame();
        CHECK(sp.selectedLine() == 3u);
        CHECK(sp.model().lines[2].cells[1] == "60.0");
        sp.setModel(makeGuiScriptProfileModel(ScriptProfileInfo{}));
        f.frame();
        CHECK(sp.model().lines.empty());
        CHECK_FALSE(sp.selectedLine());
    }

    TEST_CASE("world panel (ADR-0185): save · record · test play · list · load · replay seek like the world window") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::WorldPanel& wp = f.ws->world();
        using M = editor::gui::WorldModel;
        // 자리 — 도구 그룹, 편집 뒤
        CHECK(sameGroup(d, kWorld, kTools));
        CHECK(tabOf(d, kWorld).bounds.x > tabOf(d, kTools).bounds.x);
        f.show(kWorld);
        REQUIRE(groupOf(d, kWorld).active == kWorld);
        CHECK(wp.status().starts_with("월드 — 프로젝트를 열면"));
        f.feed(click(paneCenter(d, kWorld, wp.testHandle())));
        f.feed(click(paneCenter(d, kWorld, wp.refreshHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        const auto takeKind = [&](WorkspaceIntent::Kind k) {
            auto i = f.ws->takeIntent();
            REQUIRE(i);
            CHECK(i->kind == k);
            return *i;
        };

        WorldOpsInfo info;
        info.canChange = true;
        info.listed = true;
        info.generation = 2;
        info.saved = {{"alpha", false, 120, 40}, {"run1", true, 0, 40}};
        std::string name = "quicksave";
        const auto set = [&] {
            wp.setModel(makeGuiWorldModel(info, name));
            f.frame();
        };
        set();
        CHECK(wp.status() == "보통 · 월드 #2");
        REQUIRE(wp.model().saved.size() == 2);
        CHECK(wp.model().saved[0].text == "alpha · tick 120 · 개체 40");
        CHECK(wp.model().saved[1].text == "[리플레이] run1 · tick 0 · 개체 40");
        CHECK(wp.model().nameOk);
        // 저장 · 기록 시작 (이름) · 새로고침 · 테스트 플레이
        f.feed(click(paneCenter(d, kWorld, wp.saveHandle())));
        {
            const WorkspaceIntent i = takeKind(WorkspaceIntent::Kind::WorldOp);
            CHECK(i.value == M::kSave);
            CHECK(i.command == "quicksave");
        }
        f.feed(click(paneCenter(d, kWorld, wp.recordHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::WorldOp).value == M::kRecordStart);
        f.feed(click(paneCenter(d, kWorld, wp.refreshHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::WorldOp).value == M::kList);
        f.feed(click(paneCenter(d, kWorld, wp.testHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::WorldOp).value == M::kTestPlay);
        // 이름 칸 → WorldName (Ctrl+S 와 같은 이름), 틀린 이름이면 저장 꺼짐 (앱의 검사)
        f.feed(click(paneCenter(d, kWorld, wp.nameHandle())));
        f.feed(key(Key::A, Modifiers::kCtrl));
        f.feed(typed(U"bad name!"));
        CHECK(takeKind(WorkspaceIntent::Kind::WorldName).command == "bad name!");
        name = "bad name!";
        set();
        CHECK_FALSE(wp.model().nameOk);
        f.feed(click(paneCenter(d, kWorld, wp.saveHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        // 목록 — 세이브를 고르면 이름 칸이 그 이름 (덮어 저장), 불러오기
        const auto rowAt = [&](usize row) {
            const gui::DockGroupBox g = groupOf(d, kWorld);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kWorld)->lastLayout()->boxes()) {
                if (b.component == wp.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = wp.rowBounds(row);
            REQUIRE(r);
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height});
        };
        f.feed(click(rowAt(0)));
        CHECK(wp.selectedRow() == 0u);
        CHECK(takeKind(WorkspaceIntent::Kind::WorldName).command == "alpha");
        name = "alpha";
        set();
        f.feed(click(paneCenter(d, kWorld, wp.openHandle())));
        {
            const WorkspaceIntent i = takeKind(WorkspaceIntent::Kind::WorldOp);
            CHECK(i.value == M::kLoad);
            CHECK(i.command == "alpha");
        }
        // 리플레이 — ↓ 로 고르고 Enter = 재생 (이름 칸은 그대로)
        f.feed(click(rowAt(0)));
        (void)f.ws->takeIntent();
        f.feed(key(Key::Down));
        CHECK(wp.selectedRow() == 1u);
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(key(Key::Enter));
        {
            const WorkspaceIntent i = takeKind(WorkspaceIntent::Kind::WorldOp);
            CHECK(i.value == M::kPlay);
            CHECK(i.command == "run1");
        }
        // 재생 중 — 탐색 (0 ~ 전체로 자른다), 기록 · 테스트 플레이 꺼짐
        info.mode = 2;
        info.modeName = "run1";
        info.replayCall = 100;
        info.replayCalls = 608;
        set();
        CHECK(wp.status().starts_with("재생 'run1' 100/608 call"));
        f.feed(click(paneCenter(d, kWorld, wp.seekFieldHandle())));
        f.feed(typed(U"9999"));
        f.feed(key(Key::Enter));
        {
            const WorkspaceIntent i = takeKind(WorkspaceIntent::Kind::WorldOp);
            CHECK(i.value == M::kSeek);
            CHECK(i.command == "run1");
            CHECK(i.component == 608u);
        }
        f.feed(key(Key::A, Modifiers::kCtrl));
        f.feed(typed(U"x"));
        f.feed(click(paneCenter(d, kWorld, wp.seekHandle())));
        CHECK_FALSE(f.ws->takeIntent()); // 정수가 아니면 보내지 않는다
        // 타임라인 (UI-R4-06, ADR-0276) — 누르고 끌면 미리 보기 (보내지 않음), 놓을 때 한 번 탐색, 끝 밖은 자름, Esc = 그만, ← → Home End
        {
            const gui::DockGroupBox g = groupOf(d, kWorld);
            gui::LayoutRect tl{};
            for (const gui::LayoutBox& b : d.paneHost(kWorld)->lastLayout()->boxes()) {
                if (b.component == wp.timelineHandle()) {
                    tl = b.bounds;
                }
            }
            REQUIRE(tl.width > 20);
            const f32 s = d.scale();
            const auto px = [&](double fraction, double beyond = 0) {
                return Vec2{static_cast<f32>((g.content.x + tl.x + 6 + (tl.width - 12) * fraction + beyond) * s),
                            static_cast<f32>((g.content.y + tl.y + tl.height / 2) * s)};
            };
            f.feed({MouseMove{px(0.25), {}}, MouseButtonDown{MouseButton::Left, px(0.25), 1}});
            REQUIRE(wp.scrub());
            CHECK(*wp.scrub() == 152u); // 608 × 0.25
            CHECK_FALSE(f.ws->takeIntent());
            f.feed(MouseMove{px(0.5), {}});
            CHECK(*wp.scrub() == 304u);
            f.feed(MouseMove{px(1.0, 300), {}}); // 막대 밖 (쥔 채) — 끝으로 자른다
            CHECK(*wp.scrub() == 608u);
            f.feed(MouseButtonUp{MouseButton::Left, px(1.0, 300)});
            {
                const WorkspaceIntent i = takeKind(WorkspaceIntent::Kind::WorldOp);
                CHECK(i.value == M::kSeek);
                CHECK(i.command == "run1");
                CHECK(i.component == 608u);
            }
            CHECK_FALSE(wp.scrub());
            f.feed({MouseMove{px(0.5), {}}, MouseButtonDown{MouseButton::Left, px(0.5), 1}});
            REQUIRE(wp.scrub());
            f.feed(key(Key::Escape));
            CHECK_FALSE(wp.scrub());
            f.feed(MouseButtonUp{MouseButton::Left, px(0.5)});
            CHECK_FALSE(f.ws->takeIntent());
            // 포커스 (누른 뒤) — 키는 곧 탐색 (지금 call 100 기준)
            f.feed(key(Key::Right));
            CHECK(takeKind(WorkspaceIntent::Kind::WorldOp).component == 101u);
            f.feed(key(Key::Left));
            CHECK(takeKind(WorkspaceIntent::Kind::WorldOp).component == 99u);
            f.feed(key(Key::Home));
            CHECK(takeKind(WorkspaceIntent::Kind::WorldOp).component == 0u);
            f.feed(key(Key::End));
            CHECK(takeKind(WorkspaceIntent::Kind::WorldOp).component == 608u);
        }
        f.feed(click(paneCenter(d, kWorld, wp.testHandle())));
        f.feed(click(paneCenter(d, kWorld, wp.recordHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        // 기록 중 — "기록 끝" (그 이름)
        info.mode = 1;
        info.modeName = "rec";
        set();
        f.feed(click(paneCenter(d, kWorld, wp.recordHandle())));
        {
            const WorkspaceIntent i = takeKind(WorkspaceIntent::Kind::WorldOp);
            CHECK(i.value == M::kRecordStop);
            CHECK(i.command == "rec");
        }
        f.feed(click(paneCenter(d, kWorld, wp.timelineHandle()))); // 재생이 아니면 타임라인은 아무 일 없다
        CHECK_FALSE(wp.scrub());
        CHECK_FALSE(f.ws->takeIntent());
        // 테스트 플레이 중 — 같은 단추가 멈추기 (되돌리기)
        info.mode = 3;
        set();
        CHECK(wp.status().starts_with("테스트 플레이"));
        f.feed(click(paneCenter(d, kWorld, wp.testHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::WorldOp).value == M::kTestStop);
        // 역할이 못 바꾸면 — 새로고침만
        info.mode = 0;
        info.canChange = false;
        set();
        f.feed(click(paneCenter(d, kWorld, wp.saveHandle())));
        f.feed(click(paneCenter(d, kWorld, wp.testHandle())));
        f.feed(click(paneCenter(d, kWorld, wp.openHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(paneCenter(d, kWorld, wp.refreshHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::WorldOp).value == M::kList);
        // 목록에서 사라지면 고른 것을 놓는다
        info.saved.clear();
        set();
        CHECK_FALSE(wp.selectedRow());
    }

    TEST_CASE("game panel (ADR-0186): state line · score · start / abort / restart by state and role, arm and release actions") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::GamePanel& gp = f.ws->game();
        using M = editor::gui::GameModel;
        // 자리 — 도구 그룹, 월드 뒤
        CHECK(sameGroup(d, kGame, kWorld));
        CHECK(tabOf(d, kGame).bounds.x > tabOf(d, kWorld).bounds.x);
        f.show(kGame);
        REQUIRE(groupOf(d, kGame).active == kGame);
        f.feed(click(paneCenter(d, kGame, gp.restartHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        const auto takeKind = [&](WorkspaceIntent::Kind k) {
            auto i = f.ws->takeIntent();
            REQUIRE(i);
            CHECK(i->kind == k);
            return *i;
        };

        GameInfo g;
        g.modeId = "eco.protect";
        g.modeName = "토끼 지키기";
        g.minPlayers = 1;
        g.maxPlayers = 4;
        g.autoRestart = true;
        g.restartDelayTicks = 5 * 30;
        g.canControl = true;
        g.scores = {{"빨강", 3}, {"파랑", 5}};
        ActionsInfo a;
        a.canAct = true;
        a.actions = {{"eco.feed", "먹이 주기", 3.f, 3}, {"eco.trap", "덫 놓기", 1.5f, 1}};
        ActionPanelState st;
        st.keys["eco.feed"] = "Q";
        const auto set = [&] {
            gp.setModel(makeGuiGameModel(g, a, st));
            f.frame();
        };
        set();
        const M& m = gp.model();
        CHECK(m.modeInfo == "eco.protect · 참가 1 ~ 4 · 자동 재시작");
        CHECK(m.stateLine == "Lobby — 시작을 기다립니다"); // "게임" 창과 같은 글 (gameStateLine)
        CHECK(m.scoreLine == "빨강 3 · 파랑 5");
        CHECK(m.restartLine.empty()); // 끝났을 때만
        REQUIRE(m.actions.size() == 2);
        CHECK(m.actions[0].text == "[Q] 먹이 주기  (반경 3.0 · 3개)");
        CHECK(m.actions[1].text == "덫 놓기  (반경 1.5 · 1개)");
        // Lobby — 시작만 · 재시작, 중단은 꺼짐
        f.feed(click(paneCenter(d, kGame, gp.abortHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(paneCenter(d, kGame, gp.startHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::GameCommand).value == M::kStart);
        // Running — 중단 · 재시작, 시작 꺼짐
        g.state = 2;
        g.tick = 30 * 65;
        set();
        CHECK(gp.model().stateLine == "Running — 1:05");
        f.feed(click(paneCenter(d, kGame, gp.startHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(paneCenter(d, kGame, gp.abortHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::GameCommand).value == M::kAbort);
        // 끝 — 결과 · 자동 재시작 안내
        g.state = 3;
        g.result = 1;
        g.team = "빨강";
        set();
        CHECK(gp.model().stateLine == "Finished — 승리 (빨강)");
        CHECK(gp.model().restartLine == "0:05 뒤 자동 재시작");
        f.feed(click(paneCenter(d, kGame, gp.restartHandle())));
        CHECK(takeKind(WorkspaceIntent::Kind::GameCommand).value == M::kRestart);
        // 역할이 못 하면 다 꺼짐
        g.canControl = false;
        set();
        f.feed(click(paneCenter(d, kGame, gp.restartHandle())));
        CHECK_FALSE(f.ws->takeIntent());

        // 행동 — 누르면 쥐고, 다시 누르면 놓는다 (ArmAction)
        const auto rowAt = [&](usize row) {
            const gui::DockGroupBox grp = groupOf(d, kGame);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kGame)->lastLayout()->boxes()) {
                if (b.component == gp.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = gp.rowBounds(row);
            REQUIRE(r);
            return center({grp.content.x + list.x + r->x, grp.content.y + list.y + r->y, r->width, r->height});
        };
        CHECK(gp.actionHint() == "행동을 고르고 장면을 클릭 · [키] = 커서 자리에");
        f.feed(click(rowAt(1)));
        CHECK(takeKind(WorkspaceIntent::Kind::ArmAction).command == "eco.trap");
        CHECK(gp.model().armed == "eco.trap");
        st.armed = "eco.trap";
        set();
        CHECK(gp.actionHint().starts_with("쥐고 있다: eco.trap"));
        f.feed(click(rowAt(1)));
        CHECK(takeKind(WorkspaceIntent::Kind::ArmAction).command.empty()); // 놓기
        st.armed.clear();
        set();
        // 키보드 — ↑ 로 고르고 Space = 쥐기
        f.feed(key(Key::Up));
        f.feed(key(Key::Space));
        CHECK(takeKind(WorkspaceIntent::Kind::ArmAction).command == "eco.feed");
        // 역할 player 아래 — 고를 수 없다
        a.canAct = false;
        st.armed.clear();
        set();
        CHECK(gp.actionHint() == "행동은 역할 player 부터");
        f.feed(click(rowAt(0)));
        CHECK_FALSE(f.ws->takeIntent());
        // 게임 · 행동이 없는 월드
        gp.setModel(makeGuiGameModel(std::nullopt, std::nullopt, st));
        f.frame();
        CHECK_FALSE(gp.model().available);
        CHECK(gp.actionHint().starts_with("행동이 없다"));
    }

    TEST_CASE("status bar · notices (ADR-0189): footer below the dock, same text as the ImGui status bar, notices button shows the pane") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::StatusBar& bar = f.ws->statusBar();
        // 아래 띠 — 도킹 밖, 창 아래 24 (도킹 그룹은 그 위)
        const gui::LayoutRect fb = d.footerBounds();
        CHECK(fb.height == doctest::Approx(editor::gui::StatusBar::kHeight));
        CHECK(fb.y + fb.height == doctest::Approx(f.size.height));
        CHECK(fb.width == doctest::Approx(f.size.width));
        for (const gui::DockGroupBox& g : d.lastFrame()->groups) {
            CHECK(g.bounds.y + g.bounds.height <= fb.y + 0.5);
        }
        CHECK(d.paneHost(DockWorkspace::kFooterPane) != nullptr);
        // 프로젝트 밖 — 배치 이름만
        editor::gui::StatusBarModel m;
        m.layout = "default";
        bar.setModel(m);
        f.frame();
        CHECK(bar.summary() == "프로젝트가 열려 있지 않다 · 배치 default");
        // 프로젝트 안 — ImGui 상태 표시줄과 같은 글 (프로젝트 · 배치 · 선택 · tick · TPS · 배속), 일시정지면 TPS 대신
        m.inWorld = true;
        m.place = "eco";
        m.selected = 2;
        m.tick = 120;
        m.tps = 59.6;
        m.speed = 2.f;
        m.mode = "Scene — 편집";
        m.noticesPane = kNotices;
        bar.setModel(m);
        f.frame();
        CHECK(bar.summary() == "eco · 배치 default · 선택 2 · tick 120 · 60 TPS · ×2");
        m.paused = true;
        bar.setModel(m);
        CHECK(bar.summary() == "eco · 배치 default · 선택 2 · tick 120 · 일시정지");
        m.paused = false;
        m.speed = 0.5f;
        bar.setModel(m);
        CHECK(bar.summary() == "eco · 배치 default · 선택 2 · tick 120 · 60 TPS · ×0.5");
        CHECK(bar.noticesLabel().empty()); // 알림이 없으면 단추 없음

        // 알림 — 처음 생기면 알림 패널을 한 번 보이게 (출력 그룹의 끝 탭), 감싼 줄
        CHECK(sameGroup(d, kNotices, kConsole));
        CHECK(groupOf(d, kConsole).active == kConsole);
        f.ws->setNotices({"설정 파일이 깨져 옮겼습니다 — user.json.broken", "더 새 판의 설정입니다"});
        f.frame();
        CHECK(groupOf(d, kNotices).active == kNotices);
        REQUIRE(f.ws->notices().wrapped().size() >= 2);
        CHECK(f.ws->notices().wrapped().front().starts_with("• 설정 파일이"));
        // 콘솔로 돌아간 뒤 · 같은 알림을 다시 넣어도 다시 빼앗지 않는다
        f.show(kConsole);
        f.ws->setNotices({"설정 파일이 깨져 옮겼습니다 — user.json.broken", "더 새 판의 설정입니다"});
        f.frame();
        CHECK(groupOf(d, kConsole).active == kConsole);
        // 상태 표시줄의 알림 단추 = 알림 패널을 보이게 (작업 공간이 처리 — 앱에 의도가 가지 않는다)
        m.notices = 2;
        bar.setModel(m);
        f.frame();
        CHECK(bar.noticesLabel() == "알림 2");
        const uihost::UiHost* fh = d.paneHost(DockWorkspace::kFooterPane);
        REQUIRE(fh->lastLayout() != nullptr);
        Vec2 at{};
        for (const gui::LayoutBox& b : fh->lastLayout()->boxes()) {
            if (b.component == bar.noticesHandle()) {
                REQUIRE(b.bounds.width > 0);
                at = center({fb.x + b.bounds.x, fb.y + b.bounds.y, b.bounds.width, b.bounds.height});
            }
        }
        REQUIRE(at.x > 0);
        CHECK(d.wantsPointer({at.x, at.y}));
        const gui::DockPaneId focus = d.focusedPane();
        f.feed(click(at));
        CHECK(d.focusedPane() == focus); // 아래 띠를 눌러도 키 포커스는 그대로
        CHECK_FALSE(f.ws->takeIntent()); // ShowPane 은 작업 공간 안의 일
        f.frame();
        CHECK(groupOf(d, kNotices).active == kNotices); // (포커스가 콘솔이었으면 같은 그룹의 보이는 탭 = 알림으로 — 탭 고르기와 같다)

        // 진행 표시 (UI-R2-10) — 빌드 · 테스트가 도는 동안. 누르면 그 패널 (빌드가 먼저), 다 끝나면 표시 없음
        const auto clickIn = [&](gui::ComponentHandle handle) {
            Vec2 c{};
            for (const gui::LayoutBox& b : fh->lastLayout()->boxes()) {
                if (b.component == handle) {
                    REQUIRE(b.bounds.width > 0);
                    c = center({fb.x + b.bounds.x, fb.y + b.bounds.y, b.bounds.width, b.bounds.height});
                }
            }
            REQUIRE(c.x > 0);
            f.feed(click(c));
            CHECK_FALSE(f.ws->takeIntent());
            f.frame();
        };
        CHECK(bar.busyLabel().empty());
        m.building = true;
        m.testsRunning = 2;
        m.buildPane = kBuild;
        m.testPane = kTest;
        bar.setModel(m);
        f.frame();
        CHECK(bar.busyLabel() == "빌드 중… · 테스트 2 실행 중");
        clickIn(bar.busyHandle());
        CHECK(groupOf(d, kBuild).active == kBuild);
        m.building = false;
        bar.setModel(m);
        f.frame();
        CHECK(bar.busyLabel() == "테스트 2 실행 중");
        clickIn(bar.busyHandle());
        CHECK(groupOf(d, kTest).active == kTest);
        m.testsRunning = 0;
        bar.setModel(m);
        f.frame();
        CHECK(bar.busyLabel().empty());
        for (const gui::LayoutBox& b : fh->lastLayout()->boxes()) {
            if (b.component == bar.busyHandle()) {
                CHECK(b.bounds.width == doctest::Approx(0.0));
            }
        }

        // 낱말 단위 감싸기 — 폭 안 · 넓은 낱말은 글자 단위
        const auto lines = editor::gui::NoticesPanel::wrap(f.text, "alpha beta gamma delta", 10.0, 60.0);
        REQUIRE(lines.size() >= 2);
        for (const std::string& l : lines) {
            CHECK(f.text.measure(l, 10.0).width <= 60.0 + 1e-9);
            CHECK_FALSE(l.starts_with(" "));
        }
        const auto longWord = editor::gui::NoticesPanel::wrap(f.text, "가나다라마바사아자차카타파하", 10.0, 35.0);
        CHECK(longWord.size() >= 4);
        std::string joined;
        for (const std::string& l : longWord) {
            joined += l;
        }
        CHECK(joined == "가나다라마바사아자차카타파하");
    }

    TEST_CASE("recovery card (UI-R8-06, ADR-0195): notices panel shows the same text as the recovery window, restore · discard intents") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::NoticesPanel& np = f.ws->notices();
        editor::gui::StatusBar& bar = f.ws->statusBar();
        CHECK(np.recoveryLines().empty());
        // 카드가 없으면 단추는 크기 0 · 꺼짐 (눌러도 의도 없음)
        f.show(kNotices);
        for (const gui::LayoutBox& b : d.paneHost(kNotices)->lastLayout()->boxes()) {
            if (b.component == np.restoreHandle() || b.component == np.discardHandle()) {
                CHECK(b.bounds.width == doctest::Approx(0.0));
            }
        }
        f.show(kConsole);

        // 제안이 생기면 알림 탭을 앞으로 (출력 그룹) — ImGui "복구" 창과 같은 글
        editor::gui::RecoveryOffer offer;
        offer.savedAt = "2026-11-28 10:15";
        offer.tick = 420;
        offer.hasWorld = true;
        offer.documents = {"scripts/a.ss — 글은 /cfg/recovery/x/documents/0.txt 에 남아 있다"};
        f.ws->setRecovery(offer);
        f.frame();
        CHECK(groupOf(d, kNotices).active == kNotices);
        const std::vector<std::string> lines = np.recoveryLines();
        REQUIRE(lines.size() == 3);
        CHECK(lines[0] == "앞 실행이 비정상으로 끝났다. 자동 저장 시각 2026-11-28 10:15.");
        CHECK(lines[1] == "월드 tick 420 — 복구하면 worlds/recovered-<n> 로 옮겨 연다 (프로젝트의 것은 그대로)");
        CHECK(lines[2].starts_with("저장하지 않은 문서 scripts/a.ss"));
        CHECK(lines[2].ends_with("(화면 복구는 아직 없다)"));
        // 같은 제안을 다시 넣어도 (매 frame) 탭을 다시 빼앗지 않는다
        f.show(kConsole);
        f.ws->setRecovery(offer);
        f.frame();
        CHECK(groupOf(d, kConsole).active == kConsole);
        f.show(kNotices);
        // 알림 줄은 카드 아래 목록 그대로
        f.ws->setNotices({"설정 파일이 깨져 옮겼습니다"});
        f.frame();
        REQUIRE_FALSE(np.wrapped().empty());
        gui::LayoutRect list{};
        for (const gui::LayoutBox& b : d.paneHost(kNotices)->lastLayout()->boxes()) {
            if (b.component == np.listHandle()) {
                list = b.bounds;
            }
        }
        CHECK(list.y > 60); // 카드 · 단추 아래

        // 복구 · 버리기 → 의도 (앱이 restoreRecovery · discard)
        f.feed(click(paneCenter(d, kNotices, np.restoreHandle())));
        auto i = f.ws->takeIntent();
        REQUIRE(i);
        CHECK(i->kind == WorkspaceIntent::Kind::Recovery);
        CHECK(i->value == 1);
        f.feed(click(paneCenter(d, kNotices, np.discardHandle())));
        i = f.ws->takeIntent();
        REQUIRE(i);
        CHECK(i->kind == WorkspaceIntent::Kind::Recovery);
        CHECK(i->value == 0);

        // 상태 표시줄 — 알림 단추가 "복구" 를 붙인다 (알림이 없어도 단추)
        editor::gui::StatusBarModel m;
        m.inWorld = true;
        m.noticesPane = kNotices;
        m.recovery = true;
        bar.setModel(m);
        CHECK(bar.noticesLabel() == "복구");
        m.notices = 2;
        bar.setModel(m);
        CHECK(bar.noticesLabel() == "복구 · 알림 2");

        // 월드 복구본이 없으면 — 경고 줄, 복구는 꺼짐 (버리기만)
        offer.hasWorld = false;
        offer.documents.clear();
        f.ws->setRecovery(offer);
        f.frame();
        REQUIRE(np.recoveryLines().size() == 2);
        CHECK(np.recoveryLines()[1] == "월드 복구본이 없다 — 복구할 수 없다");
        f.feed(click(paneCenter(d, kNotices, np.restoreHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(paneCenter(d, kNotices, np.discardHandle())));
        i = f.ws->takeIntent();
        REQUIRE(i);
        CHECK(i->value == 0);

        // 제안이 사라지면 카드도 — 다음 제안은 다시 탭을 앞으로
        f.ws->setRecovery(std::nullopt);
        f.frame();
        CHECK(np.recoveryLines().empty());
        f.show(kConsole);
        offer.hasWorld = true;
        f.ws->setRecovery(offer);
        f.frame();
        CHECK(groupOf(d, kNotices).active == kNotices);
    }

    TEST_CASE("ui paint renderer (ADR-0196): game UI draw calls become GraphicsUI rects and text — zoom, origin, clip") {
        using editor::gui::UiPaintRenderer;
        const ui::UiColor col{10, 20, 30, 255};
        UiPaintRenderer p(10, 20, 0.5, gui::FontId{});
        p.fillRect({0, 0, 100, 40}, col, {0, 0, 50, 100}); // clip 이 자른다
        p.fillRect({0, 0, 10, 10}, col, {20, 20, 5, 5});   // clip 밖 — 없음
        p.strokeRect({0, 0, 40, 20}, col, 2.f, {0, 0, 1000, 1000});
        p.text({0, 0, 100, 20}, "hi", 16.f, col, {0, 0, 60, 100});
        p.text({0, 0, 100, 20}, "x", 16.f, col, {200, 200, 10, 10}); // clip 밖
        p.image({0, 0, 20, 20}, "eco/rabbit", {0, 0, 1000, 1000});
        const auto& cmds = p.commands();
        REQUIRE(cmds.size() == 7); // 채움 1 · 테두리 4 · 글자 1 · 이미지 1
        const auto* f0 = std::get_if<gui::FillRect>(&cmds[0]);
        REQUIRE(f0 != nullptr);
        CHECK(f0->bounds == gui::LayoutRect{10, 20, 25, 20});
        CHECK(f0->color == gui::RenderColor{10, 20, 30, 255});
        const auto* top = std::get_if<gui::FillRect>(&cmds[1]);
        REQUIRE(top != nullptr);
        CHECK(top->bounds == gui::LayoutRect{10, 20, 20, 1}); // 위 테두리 — 두께 2 × 0.5
        const auto* t = std::get_if<gui::DrawText>(&cmds[5]);
        REQUIRE(t != nullptr);
        CHECK(t->utf8 == "hi");
        CHECK(t->em_size == doctest::Approx(8.0));
        CHECK(t->bounds == gui::LayoutRect{10, 20, 30, 10}); // 너비는 clip 까지
        const auto* img = std::get_if<gui::FillRect>(&cmds[6]);
        REQUIRE(img != nullptr);
        CHECK(img->color == gui::RenderColor{90, 100, 120, 255}); // 텍스처 경로 전 — 대체 색
    }

    TEST_CASE("ui designer panel (UI-R6-03, ADR-0196): open a game UI document, preview like the game, pick · drag · edit properties · add · move · remove · save") {
        namespace fs = std::filesystem;
        using editor::gui::GameUiDesignerPanel;
        using P = GameUiDesignerPanel::Part;
        using editor::services::UiNodePath;
        Fixture f;
        DockWorkspace& d = f.dock();
        GameUiDesignerPanel& ui = f.ws->uiDesigner();
        CHECK(sameGroup(d, kUiDesigner, kContent)); // 장면 그룹 — 콘텐츠 뒤 탭
        CHECK(tabOf(d, kUiDesigner).bounds.x > tabOf(d, kContent).bounds.x);

        // 프로젝트 하나 — 예제 rabbit_guard 의 hud · styles 를 복사
        const fs::path root = fs::temp_directory_path() / std::format("sbx_gui_uidesigner_{}", std::random_device{}());
        const fs::path dir = root / "content" / "ecosystem" / "presentation" / "ui";
        fs::create_directories(dir);
        const fs::path src = fs::path(SBX_SAMPLES_DIR) / "rabbit_guard" / "content" / "ecosystem" / "presentation" / "ui";
        fs::copy_file(src / "hud.json", dir / "hud.json");
        fs::copy_file(src / "styles.json", dir / "styles.json");
        editor::services::UndoService undo;
        editor::services::DocumentService docs(&undo);
        editor::services::UiDesignService design(docs);
        ui.setService(&design);
        ui.setFiles(editor::services::uiDocumentFiles(root));
        REQUIRE(ui.files().size() == 1); // styles.json 은 문서가 아니다
        f.show(kUiDesigner);
        CHECK(ui.file().empty());
        CHECK(ui.previewCommands() == 0);
        const auto press = [&](P part) { f.feed(click(paneCenter(d, kUiDesigner, ui.handleOf(part)))); };

        // 문서 › — 열고 게임과 같은 그리기 (스타일 포함), 뿌리를 고른 채
        press(P::DocNext);
        REQUIRE(ui.file() == dir / "hud.json");
        REQUIRE(design.isOpen());
        CHECK(ui.status() == "열었다");
        CHECK_FALSE(design.styles().empty());
        CHECK(ui.previewCommands() > 0);
        CHECK(ui.selected().empty());
        CHECK(ui.issueLines().empty());
        const auto hasProp = [&](std::string_view k) {
            return std::ranges::any_of(ui.properties(), [&](const auto& kv) { return kv.first == k; });
        };
        CHECK(hasProp("kind"));
        CHECK(hasProp("gap"));
        CHECK_FALSE(hasProp("children")); // 자식은 계층에서

        // 계층 — 둘째 줄 = 첫 자식, ↓ · ↑
        const auto rowIn = [&](P list, std::optional<gui::LayoutRect> row) {
            REQUIRE(row);
            const gui::DockGroupBox g = groupOf(d, kUiDesigner);
            gui::LayoutRect lb{};
            for (const gui::LayoutBox& b : d.paneHost(kUiDesigner)->lastLayout()->boxes()) {
                if (b.component == ui.handleOf(list)) {
                    lb = b.bounds;
                }
            }
            return center({g.content.x + lb.x + row->x, g.content.y + lb.y + row->y, row->width, row->height}, d.scale());
        };
        f.feed(click(rowIn(P::Tree, ui.treeRowBounds(1))));
        CHECK(ui.selected() == UiNodePath{0});
        f.feed(key(Key::Down));
        CHECK(ui.selected() == UiNodePath{1});
        f.feed(key(Key::Up));
        f.feed(key(Key::Up));
        CHECK(ui.selected().empty()); // 뿌리
        // 뿌리는 옮기거나 지우지 못한다
        press(P::Remove);
        CHECK(design.nodes().size() == 8);

        // 미리보기 — 해상도 점 ↔ 창 좌표 (마지막 맞춤), 막대의 오른쪽 끝 (자식 없음) 을 누르면 뿌리, 끌면 오프셋
        const gui::DockGroupBox g = groupOf(d, kUiDesigner);
        gui::LayoutRect cb{};
        for (const gui::LayoutBox& b : d.paneHost(kUiDesigner)->lastLayout()->boxes()) {
            if (b.component == ui.handleOf(P::Canvas)) {
                cb = b.bounds;
            }
        }
        const auto p0 = ui.canvasPoint(0, 0);
        const auto p1 = ui.canvasPoint(1, 0);
        const f32 zoom = 1.f / (p1[0] - p0[0]);
        const auto screenOf = [&](f32 x, f32 y) {
            return Vec2{static_cast<f32>((g.content.x + cb.x + (x - p0[0]) * zoom) * d.scale()),
                        static_cast<f32>((g.content.y + cb.y + (y - p0[1]) * zoom) * d.scale())};
        };
        // 첫 자식 (image 24 × 24) 의 가운데 — 패널과 같은 배치 (서비스의 layout)
        Vec2 imageAt{};
        for (const editor::services::UiDesignRect& r : design.layout(1280, 720, 1.f)) {
            if (r.path == UiNodePath{0}) {
                imageAt = screenOf(static_cast<f32>(r.rect.x + r.rect.w / 2), static_cast<f32>(r.rect.y + r.rect.h / 2));
            }
        }
        f.feed(click(imageAt));
        CHECK(ui.selected() == UiNodePath{0});
        f.feed(drag(screenOf(1262, 28), screenOf(1262 + 40, 28 + 20)));
        CHECK(ui.selected().empty());
        const auto rootNode = design.node({});
        REQUIRE(rootNode);
        // 끈 거리 (해상도 좌표) 를 반올림 — 미리보기가 줄여 그려 한 화면 픽셀이 해상도 몇 픽셀이다
        const f32 ox = (*rootNode)["offset"][0].get<f32>() - 8.f;
        const f32 oy = (*rootNode)["offset"][1].get<f32>() - 8.f;
        CHECK(ox == doctest::Approx(40).epsilon(0.1));
        CHECK(oy == doctest::Approx(20).epsilon(0.15));
        CHECK((*rootNode)["offset"][2].get<f32>() == doctest::Approx(-8.f + ox)); // 네 칸이 같이 (크기 그대로)
        CHECK(ui.status().starts_with("옮겼다"));

        // 속성 — gap 줄을 누르면 키 · 값 칸, 값을 고쳐 Enter = setProperty
        usize gapRow = 0;
        for (usize i = 0; i < ui.properties().size(); ++i) {
            if (ui.properties()[i].first == "gap") {
                gapRow = i;
            }
        }
        f.feed(click(rowIn(P::Props, ui.propRowBounds(gapRow))));
        CHECK(ui.propertyKey() == "gap");
        CHECK(ui.propertyValue() == "8");
        f.feed(click(paneCenter(d, kUiDesigner, ui.handleOf(P::Value))));
        f.feed(key(Key::End));
        f.feed(key(Key::Backspace));
        f.feed(typed(U"12"));
        f.feed(key(Key::Enter));
        CHECK((*design.node({}))["gap"] == 12);
        CHECK(ui.status() == "gap 를 고쳤다");
        // JSON 이 아닌 값은 거절 (문서 그대로)
        f.feed(typed(U"x"));
        f.feed(key(Key::Enter));
        CHECK(ui.status().starts_with("값이 JSON 이 아니다"));
        CHECK((*design.node({}))["gap"] == 12);
        // kind 는 지우지 못하고, align 은 지운다
        usize alignRow = 0, kindRow = 0;
        for (usize i = 0; i < ui.properties().size(); ++i) {
            alignRow = ui.properties()[i].first == "align" ? i : alignRow;
            kindRow = ui.properties()[i].first == "kind" ? i : kindRow;
        }
        f.feed(click(rowIn(P::Props, ui.propRowBounds(kindRow))));
        press(P::RemoveKey);
        CHECK(design.node({})->contains("kind"));
        f.feed(click(rowIn(P::Props, ui.propRowBounds(alignRow))));
        CHECK(ui.propertyKey() == "align");
        press(P::RemoveKey);
        CHECK_FALSE(design.node({})->contains("align"));
        CHECK(ui.propertyKey().empty());

        // 요소 더하기 — 뿌리 (panel) 안에 ‹ 종류 › 의 기본값, 위로 · 지우기
        CHECK(ui.kind() == "panel");
        press(P::KindNext);
        CHECK(ui.kind() == "text");
        press(P::Add);
        CHECK(ui.selected() == UiNodePath{7});
        CHECK((*design.node({7}))["kind"] == "text");
        CHECK(ui.status() == "text 를 더했다");
        press(P::Up);
        CHECK(ui.selected() == UiNodePath{6});
        // text 를 고르면 더하기는 꺼짐 (panel · scroll 만)
        press(P::Add);
        CHECK(design.nodes().size() == 9);
        press(P::Remove);
        CHECK(ui.selected().empty());
        CHECK(design.nodes().size() == 8);

        // 해상도 · 배율
        press(P::SizeNext);
        CHECK(ui.sizeIndex() == 1);
        press(P::ScaleUp);
        CHECK(ui.scale() == doctest::Approx(1.25f));
        CHECK(ui.previewCommands() > 0);

        // 저장 — 검사를 통과한 글 (gap 12 · align 없음 · 옮긴 오프셋)
        press(P::Save);
        CHECK(ui.status() == "저장했다");
        std::ifstream in(dir / "hud.json");
        const nlohmann::ordered_json saved = nlohmann::ordered_json::parse(in);
        CHECK(saved["root"]["gap"] == 12);
        CHECK_FALSE(saved["root"].contains("align"));
        // 되돌리기 (DocumentService — 한 줄) 를 패널이 본다
        REQUIRE(undo.undo()); // 지우기 되돌림 — 더한 text 가 돌아온다
        f.frame();
        CHECK(design.nodes().size() == 9);
        ui.setService(nullptr);
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    TEST_CASE("ui designer panel (UI-R6-04): events · bindings tabs, target · theme candidates, refusals keep the document, all aspect ratios at once") {
        namespace fs = std::filesystem;
        using editor::gui::GameUiDesignerPanel;
        using P = GameUiDesignerPanel::Part;
        using editor::services::UiNodePath;
        using Json = nlohmann::ordered_json;
        Fixture f;
        DockWorkspace& d = f.dock();
        GameUiDesignerPanel& ui = f.ws->uiDesigner();
        const fs::path root = fs::temp_directory_path() / std::format("sbx_gui_uidesigner4_{}", std::random_device{}());
        const fs::path dir = root / "content" / "ecosystem" / "presentation" / "ui";
        fs::create_directories(dir);
        const fs::path src = fs::path(SBX_SAMPLES_DIR) / "rabbit_guard" / "content" / "ecosystem" / "presentation" / "ui";
        fs::copy_file(src / "hud.json", dir / "hud.json");
        fs::copy_file(src / "styles.json", dir / "styles.json");
        editor::services::UndoService undo;
        editor::services::DocumentService docs(&undo);
        editor::services::UiDesignService design(docs);
        ui.setService(&design);
        ui.setFiles(editor::services::uiDocumentFiles(root));
        f.show(kUiDesigner);
        const auto press = [&](P part) { f.feed(click(paneCenter(d, kUiDesigner, ui.handleOf(part)))); };
        const auto boxOf = [&](P part) {
            gui::LayoutRect lb{};
            for (const gui::LayoutBox& b : d.paneHost(kUiDesigner)->lastLayout()->boxes()) {
                if (b.component == ui.handleOf(part)) {
                    lb = b.bounds;
                }
            }
            return lb;
        };
        const auto rowIn = [&](P list, std::optional<gui::LayoutRect> row) {
            REQUIRE(row);
            const gui::DockGroupBox g = groupOf(d, kUiDesigner);
            const gui::LayoutRect lb = boxOf(list);
            return center({g.content.x + lb.x + row->x, g.content.y + lb.y + row->y, row->width, row->height}, d.scale());
        };
        press(P::DocNext);
        REQUIRE(design.isOpen());
        CHECK(ui.edit() == GameUiDesignerPanel::Edit::Props);
        // 보이지 않는 모드의 칸은 크기 0 (누를 수 없다)
        CHECK(boxOf(P::EventApply).width == 0);
        CHECK(boxOf(P::Slots).height == 0);
        CHECK(boxOf(P::Props).height > 0);

        // ---- 이벤트 — 버튼 feed (action eco.feed) ----
        f.feed(click(rowIn(P::Tree, ui.treeRowBounds(4))));
        REQUIRE(ui.selected() == UiNodePath{3});
        press(P::TabEvent);
        CHECK(ui.edit() == GameUiDesignerPanel::Edit::Event);
        CHECK(boxOf(P::Props).height == 0);
        CHECK(boxOf(P::EventApply).width > 0);
        CHECK(ui.eventName() == "click");
        CHECK(ui.eventKind() == "action");
        CHECK(ui.eventTarget() == "eco.feed");
        // ui hide — 후보 › = 이 문서의 노드 (id 있는 것, 문서 차례)
        press(P::EventKindNext);
        CHECK(ui.eventKind() == "ui");
        CHECK(ui.eventOp() == "show");
        press(P::EventOpNext);
        CHECK(ui.eventOp() == "hide");
        press(P::EventPick);
        CHECK(ui.eventTarget() == "eco.hud.top");
        press(P::EventPick);
        CHECK(ui.eventTarget() == "eco.hud.score");
        press(P::EventApply);
        CHECK(ui.status() == "on.click 를 고쳤다");
        CHECK((*design.node({3}))["on"] == Json{{"click", {{"ui", "hide"}, {"target", "eco.hud.score"}}}});
        // theme — 후보 = styles.json 의 테마 · none
        press(P::EventOpNext);
        press(P::EventOpNext);
        CHECK(ui.eventOp() == "theme");
        press(P::EventPick);
        CHECK(ui.eventTarget() == "eco.night");
        press(P::EventApply);
        CHECK((*design.node({3}))["on"]["click"] == Json{{"ui", "theme"}, {"target", "eco.night"}});
        CHECK(ui.issueLines().empty());
        // game start (대상 칸 꺼짐) → 없음 (on 을 뺀다)
        press(P::EventKindNext);
        CHECK(ui.eventKind() == "game");
        CHECK(ui.eventOp() == "start");
        press(P::EventApply);
        CHECK((*design.node({3}))["on"]["click"] == Json{{"game", "start"}});
        press(P::EventKindNext);
        CHECK(ui.eventKind() == "없음");
        press(P::EventApply);
        CHECK(ui.status() == "이벤트를 뺐다");
        CHECK_FALSE(design.node({3})->contains("on"));
        // signal — 대상 · 값 칸 (정수가 아니면 거절 — 문서 그대로)
        press(P::EventKindNext);
        CHECK(ui.eventKind() == "signal");
        CHECK(ui.eventTarget().empty());
        f.feed(click(paneCenter(d, kUiDesigner, ui.handleOf(P::EventTarget))));
        f.feed(typed(U"eco.ping"));
        f.feed(click(paneCenter(d, kUiDesigner, ui.handleOf(P::EventValue))));
        f.feed(typed(U"x"));
        f.feed(key(Key::Enter));
        CHECK(ui.status().starts_with("신호의 값은 정수"));
        CHECK_FALSE(design.node({3})->contains("on"));
        f.feed(key(Key::Backspace));
        f.feed(typed(U"7"));
        f.feed(key(Key::Enter));
        CHECK((*design.node({3}))["on"]["click"] == Json{{"signal", "eco.ping"}, {"value", 7}});
        // 글 (text) — 이벤트가 없다: 적용 꺼짐
        f.feed(click(rowIn(P::Tree, ui.treeRowBounds(7))));
        CHECK(ui.eventName().empty());
        const std::string beforeText = docs.text(*design.document());
        press(P::EventApply);
        CHECK(docs.text(*design.document()) == beforeText);

        // ---- 바인딩 — 글 score (var · session 인자 둘) ----
        press(P::TabBinding);
        CHECK(ui.edit() == GameUiDesignerPanel::Edit::Binding);
        f.feed(click(rowIn(P::Tree, ui.treeRowBounds(2))));
        REQUIRE(ui.selected() == UiNodePath{1});
        REQUIRE(ui.bindingSlots().size() == 3); // args/0 · args/1 · 끝 다음 args/2
        CHECK(ui.bindingSlot() == 0u);
        CHECK(ui.bindingSource() == "var");
        CHECK(ui.bindingText() == "eco.rabbits");
        // 끝 다음 칸 — 고정 수 5 (Enter)
        f.feed(click(rowIn(P::Slots, ui.slotRowBounds(2))));
        CHECK(ui.bindingSlot() == 2u);
        CHECK(ui.bindingSource() == "고정");
        CHECK(ui.bindingText().empty());
        f.feed(click(paneCenter(d, kUiDesigner, ui.handleOf(P::BindText))));
        f.feed(typed(U"5"));
        f.feed(key(Key::Enter));
        CHECK(ui.status() == "args/2 를 고쳤다");
        CHECK((*design.node({1}))["args"].size() == 3);
        CHECK((*design.node({1}))["args"][2] == 5);
        CHECK(ui.bindingSlots().size() == 4);
        // session:score[0] → var 로 바꾸면 틀린 식 (var 키에 [ ] 없음) — 거절, 문서 그대로
        f.feed(click(rowIn(P::Slots, ui.slotRowBounds(1))));
        CHECK(ui.bindingSource() == "session");
        CHECK(ui.bindingText() == "score[0]");
        press(P::SourcePrev);
        CHECK(ui.bindingSource() == "var");
        const std::string beforeBad = docs.text(*design.document());
        press(P::BindApply);
        CHECK(ui.status().find("var:score[0]") != std::string::npos);
        CHECK(docs.text(*design.document()) == beforeBad);
        // 빼기 — 뒤 인자가 당겨진다
        press(P::BindRemove);
        CHECK(ui.status() == "args/1 를 뺐다");
        CHECK((*design.node({1}))["args"] == Json::array({Json{{"bind", "var:eco.rabbits"}}, 5}));
        // progress energy — value 는 꼭 (빼기 꺼짐), max 는 뺀다
        f.feed(click(rowIn(P::Tree, ui.treeRowBounds(3))));
        REQUIRE(ui.bindingSlots().size() == 2);
        CHECK(ui.bindingSlots()[0].required);
        CHECK(ui.bindingSource() == "component");
        CHECK(ui.bindingText() == "life.energy.value@selected");
        press(P::BindRemove);
        CHECK(design.node({2})->contains("value"));
        f.feed(click(rowIn(P::Slots, ui.slotRowBounds(1))));
        press(P::BindRemove);
        CHECK_FALSE(design.node({2})->contains("max"));
        CHECK(ui.issueLines().empty());

        // ---- 화면 비율 — 모두 (칸마다 미리보기), 칸을 누르면 그 해상도 하나로 ----
        REQUIRE(editor::services::kUiPreviewSizes.size() == 6);
        press(P::AllSizes);
        CHECK(ui.allSizes());
        REQUIRE(ui.sizeCells().size() == 6);
        CHECK(ui.previewCommands() > 0);
        f.feed(click(rowIn(P::Canvas, ui.sizeCells()[4])));
        CHECK_FALSE(ui.allSizes());
        CHECK(ui.sizeIndex() == 4);
        CHECK(ui.status() == "해상도 1024 × 768 (4:3)");
        CHECK(ui.previewCommands() > 0);

        // 저장 — 고친 이벤트 · 바인딩이 검사를 통과한 글로
        press(P::Save);
        CHECK(ui.status() == "저장했다");
        std::ifstream in(dir / "hud.json");
        const Json saved = Json::parse(in);
        CHECK(saved["root"]["children"][3]["on"]["click"]["signal"] == "eco.ping");
        CHECK_FALSE(saved["root"]["children"][2].contains("max"));
        in.close();
        ui.setService(nullptr);
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    TEST_CASE("ui designer panel (UI-R6-04): style tab — the node's style, edit one field (refusals keep the file), use · clear on the node, add a style, save both") {
        namespace fs = std::filesystem;
        using editor::gui::GameUiDesignerPanel;
        using P = GameUiDesignerPanel::Part;
        using Json = nlohmann::ordered_json;
        Fixture f;
        DockWorkspace& d = f.dock();
        GameUiDesignerPanel& ui = f.ws->uiDesigner();
        const fs::path root = fs::temp_directory_path() / std::format("sbx_gui_uidesigner5_{}", std::random_device{}());
        const fs::path dir = root / "content" / "ecosystem" / "presentation" / "ui";
        fs::create_directories(dir);
        const fs::path src = fs::path(SBX_SAMPLES_DIR) / "rabbit_guard" / "content" / "ecosystem" / "presentation" / "ui";
        fs::copy_file(src / "hud.json", dir / "hud.json");
        fs::copy_file(src / "styles.json", dir / "styles.json");
        editor::services::UndoService undo;
        editor::services::DocumentService docs(&undo);
        editor::services::UiDesignService design(docs);
        ui.setService(&design);
        ui.setFiles(editor::services::uiDocumentFiles(root));
        f.show(kUiDesigner);
        const auto press = [&](P part) { f.feed(click(paneCenter(d, kUiDesigner, ui.handleOf(part)))); };
        const auto rowIn = [&](P list, std::optional<gui::LayoutRect> row) {
            REQUIRE(row);
            const gui::DockGroupBox g = groupOf(d, kUiDesigner);
            gui::LayoutRect lb{};
            for (const gui::LayoutBox& b : d.paneHost(kUiDesigner)->lastLayout()->boxes()) {
                if (b.component == ui.handleOf(list)) {
                    lb = b.bounds;
                }
            }
            return center({g.content.x + lb.x + row->x, g.content.y + lb.y + row->y, row->width, row->height}, d.scale());
        };
        press(P::DocNext);
        REQUIRE(design.isOpen());
        press(P::TabStyle);
        CHECK(ui.edit() == GameUiDesignerPanel::Edit::Style);
        // 뿌리 (style eco.bar) — 그 줄 · color 칸의 값
        REQUIRE(ui.styleNames() == std::vector<std::string>{"eco.bar", "eco.meter", "eco.button"});
        CHECK(ui.styleRow() == 0u);
        CHECK(ui.styleField() == "color");
        CHECK(ui.styleValue() == "[20,28,22,200]");
        // border 고치기 (Enter)
        press(P::FieldNext);
        CHECK(ui.styleField() == "border");
        CHECK(ui.styleValue().empty());
        f.feed(click(paneCenter(d, kUiDesigner, ui.handleOf(P::StyleValue))));
        f.feed(typed(UR"({"color":[255,0,0,255],"width":2})"));
        f.feed(key(Key::Enter));
        CHECK(ui.status() == "eco.bar · border 를 고쳤다");
        CHECK((*design.style("eco.bar"))["border"]["width"] == 2);
        CHECK(design.styles().at("eco.bar").borderWidth == doctest::Approx(2.f));
        CHECK(ui.previewCommands() > 0);
        // fontSize 0 — 거절 (문서 그대로)
        press(P::FieldNext);
        CHECK(ui.styleField() == "fontSize");
        const std::string before = docs.text(*design.stylesDocument());
        f.feed(click(paneCenter(d, kUiDesigner, ui.handleOf(P::StyleValue))));
        f.feed(typed(U"0"));
        f.feed(key(Key::Enter));
        CHECK(ui.status().find("U1") != std::string::npos);
        CHECK(docs.text(*design.stylesDocument()) == before);
        // padding 빼기
        press(P::FieldNext);
        CHECK(ui.styleField() == "padding");
        CHECK(ui.styleValue() == "4");
        press(P::StyleRemoveField);
        CHECK_FALSE(design.style("eco.bar")->contains("padding"));
        // 노드에서 빼기 · 다른 스타일을 노드에 쓰기
        press(P::ClearStyle);
        CHECK_FALSE(design.node({})->contains("style"));
        f.feed(click(rowIn(P::Styles, ui.styleRowBounds(1))));
        CHECK(ui.styleRow() == 1u);
        press(P::UseStyle);
        CHECK((*design.node({}))["style"] == "eco.meter");
        CHECK(ui.status() == "스타일 eco.meter 를 썼다");
        // 새 스타일 — 이름 칸 + 더하기 → 그 줄
        f.feed(click(paneCenter(d, kUiDesigner, ui.handleOf(P::StyleName))));
        f.feed(typed(U"title"));
        press(P::StyleAdd);
        CHECK(ui.status() == "eco.title 를 더했다");
        REQUIRE(ui.styleNames().size() == 4);
        CHECK(ui.styleRow() == 3u);
        CHECK(ui.issueLines().empty());
        // 저장 — 둘 다
        press(P::Save);
        CHECK(ui.status() == "저장했다");
        std::ifstream sin(dir / "styles.json");
        const Json savedStyles = Json::parse(sin);
        sin.close();
        CHECK(savedStyles["styles"].contains("eco.title"));
        CHECK(savedStyles["styles"]["eco.bar"]["border"]["width"] == 2);
        std::ifstream hin(dir / "hud.json");
        const Json savedHud = Json::parse(hin);
        hin.close();
        CHECK(savedHud["root"]["style"] == "eco.meter");
        ui.setService(nullptr);
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    TEST_CASE("input split (ADR-0187): the pane under the press owns the pointer until release, Esc returns keys to the scene") {
        Fixture f;
        DockWorkspace& d = f.dock();
        f.ws->setInWorld(true); // 장면 = 통과
        f.frame();
        REQUIRE(d.passthrough(kScene));
        const gui::LayoutRect scene = groupOf(d, kScene).content;
        const gui::LayoutRect tools = groupOf(d, kInspector).content;
        const Vec2 inScene = center(scene);
        const Vec2 inTools = center(tools);
        const auto wants = [&](Vec2 p) { return d.wantsPointer({p.x, p.y}); };
        CHECK_FALSE(wants(inScene));
        CHECK(wants(inTools));

        // 장면에서 누르고 패널 위로 — 놓을 때까지 게임 (박스 선택 · 이동이 끊기지 않는다)
        f.feed(std::vector<PlatformEvent>{MouseMove{inScene, {}}, MouseButtonDown{MouseButton::Left, inScene, 1}});
        f.feed(MouseMove{inTools, {}});
        CHECK_FALSE(wants(inTools));
        f.feed(MouseButtonUp{MouseButton::Left, inTools});
        CHECK(wants(inTools)); // 놓으면 자리대로
        // 패널에서 누르고 장면 위로 — 놓을 때까지 작업 공간 (게임이 반쪽 누르기를 받지 않는다)
        f.feed(std::vector<PlatformEvent>{MouseMove{inTools, {}}, MouseButtonDown{MouseButton::Left, inTools, 1}});
        f.feed(MouseMove{inScene, {}});
        CHECK(wants(inScene));
        f.feed(MouseButtonUp{MouseButton::Left, inScene});
        CHECK_FALSE(wants(inScene));

        // 패널 (글자 칸 아님) 에 포커스 → 키는 작업 공간, Esc → 장면으로 (키는 다시 게임)
        f.feed(click(paneCenter(d, kInspector, f.ws->inspector().listHandle())));
        CHECK(d.focusedPane() == kInspector);
        CHECK(d.wantsKeyboard());
        f.feed(key(Key::Escape));
        CHECK(d.focusedPane() == kScene);
        CHECK_FALSE(d.wantsKeyboard());
        // 글자 칸이면 Esc 는 그 칸의 일 (포커스는 그대로)
        f.feed(click(paneCenter(d, kHierarchy, f.ws->hierarchy().searchHandle())));
        REQUIRE(d.textFocused());
        f.feed(key(Key::Escape));
        CHECK(d.focusedPane() == kHierarchy);
        CHECK(d.wantsKeyboard());
        // 수정자와 함께면 돌려주지 않는다 · 장면이 가려져 있으면 (콘텐츠 탭이 앞) 포커스 그대로
        f.feed(click(paneCenter(d, kInspector, f.ws->inspector().listHandle())));
        f.feed(key(Key::Escape, Modifiers::kShift));
        CHECK(d.focusedPane() == kInspector);
        f.show(kContent);
        f.feed(click(paneCenter(d, kInspector, f.ws->inspector().listHandle())));
        f.feed(key(Key::Escape));
        CHECK(d.focusedPane() == kInspector);
    }

    TEST_CASE("test panel (UI-R3-08): steppers clamp like the ImGui panel, start and stop intents, process lines") {
        Fixture f;
        DockWorkspace& d = f.dock();
        editor::gui::TestPanel& t = f.ws->test();
        using F = editor::gui::TestPanel::Field;
        f.feed(click(center(tabOf(d, kTest).bounds)));
        REQUIRE(groupOf(d, kTest).active == kTest);

        // 프로젝트 없음 — 값 · 시작이 꺼져 있다
        f.feed(click(paneCenter(d, kTest, t.startHandle())));
        f.feed(click(paneCenter(d, kTest, t.plusHandle(F::Clients))));
        CHECK_FALSE(f.ws->takeIntent());

        editor::gui::TestPanelModel m;
        m.available = true;
        t.setModel(m);
        f.frame();
        CHECK(t.valueText(F::Clients) == "2");
        // 클라이언트 + 세 번 → 4 에서 멈춘다 (TestService::kMaxClients)
        for (int i = 0; i < 3; ++i) {
            f.feed(click(paneCenter(d, kTest, t.plusHandle(F::Clients))));
        }
        auto intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::TestPlan);
        CHECK(intent->test.clients == 4);
        f.feed(click(paneCenter(d, kTest, t.plusHandle(F::Latency))));
        f.feed(click(paneCenter(d, kTest, t.minusHandle(F::Loss)))); // 0 아래로 가지 않는다
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->test.latencyMs == doctest::Approx(10.0));
        CHECK(intent->test.lossPercent == doctest::Approx(0.0));
        CHECK(t.valueText(F::Latency) == "10 ms");
        f.feed(click(paneCenter(d, kTest, t.plusHandle(F::Loss))));
        CHECK(t.valueText(F::Loss) == "0.5 %");
        (void)f.ws->takeIntent();

        // 시작 = 기존 명령. 끝내기는 도는 동안만
        f.feed(click(paneCenter(d, kTest, t.stopHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(paneCenter(d, kTest, t.startHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->kind == WorkspaceIntent::Kind::RunCommand);
        CHECK(intent->command == "studio.test-start");

        // 도는 중 — 프로세스 목록, 값 · 시작 꺼짐, 끝내기 켜짐
        editor::services::TestProcess server;
        server.label = "서버";
        server.log = "D:/p/logs/server.log";
        editor::services::TestProcess client;
        client.label = "클라이언트 1";
        client.state = editor::services::TestProcessState::Exited;
        client.exitCode = 3;
        m.running = true;
        m.plan.clients = 4;
        m.processes = {server, client};
        t.setModel(m);
        f.frame();
        CHECK(t.listedCount() == 2);
        CHECK(editor::gui::TestPanel::processLine(server) == "서버 — 도는 중");
        CHECK(editor::gui::TestPanel::processLine(client) == "클라이언트 1 — 끝남 (종료 코드 3)");
        f.feed(click(paneCenter(d, kTest, t.plusHandle(F::Jitter))));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(paneCenter(d, kTest, t.stopHandle())));
        intent = f.ws->takeIntent();
        REQUIRE(intent);
        CHECK(intent->command == "studio.test-stop");
    }

    TEST_CASE("stats panel (UI-R3-09): frame bars and lines from the same inputs as the developer stats window") {
        // 앱의 진단 입력 → 값 모델 (진단 창과 같은 글)
        PanelState state;
        for (int i = 0; i < 10; ++i) {
            state.pushFrame(16.0 + i);
        }
        FrameTimings timings;
        timings.frameMs = 1000.0 / 60.0;
        timings.worldMs = 1.25;
        timings.extractMs = 0.5;
        timings.renderMs = 2.0;
        timings.frames = 30;
        PanelInputs in;
        in.timings = &timings;
        in.font = "NanumGothic";
        const editor::gui::StatsModel m = makeGuiStatsModel(state, in);
        CHECK(m.headline == "60 fps · 프레임 16.67 ms");
        REQUIRE(m.frameMs.size() == 10);
        CHECK(m.frameMs.front() == doctest::Approx(16.f));
        CHECK(m.frameMs.back() == doctest::Approx(25.f));
        REQUIRE(m.lines.size() == 5); // CPU · 월드 · 추출 · 렌더 · 폰트 (렌더러 · 네트워크 없음)
        CHECK(m.lines[0].tone == editor::gui::StatTone::Section);
        CHECK(m.lines[1].label == "월드");
        CHECK(m.lines[1].value == "1.25 ms");
        CHECK(m.lines[4].value == "NanumGothic");

        Fixture f;
        DockWorkspace& d = f.dock();
        f.feed(click(center(tabOf(d, kStats).bounds)));
        REQUIRE(groupOf(d, kStats).active == kStats);
        f.ws->stats().setModel(m);
        f.frame();
        CHECK(f.ws->stats().listedCount() == 5);
        CHECK(f.ws->stats().barsDrawn() == 10);
    }

    TEST_CASE("studio workspace presets (UI-R2-07): scene · scripting · play, unknown names fall back to scene") {
        Fixture f;
        DockWorkspace& d = f.dock();
        CHECK(StudioWorkspace::isPreset("scene"));
        CHECK(StudioWorkspace::isPreset("play"));
        CHECK_FALSE(StudioWorkspace::isPreset("default"));
        const auto scene = d.save();
        REQUIRE(scene);

        REQUIRE(f.ws->applyPreset("scripting"));
        f.frame();
        REQUIRE(d.lastFrame()->groups.size() == 3);
        CHECK(groupOf(d, kInspector).bounds.x < groupOf(d, kScene).bounds.x); // 도구가 왼쪽
        CHECK(groupOf(d, kConsole).bounds.y > groupOf(d, kScene).bounds.y);
        CHECK(groupOf(d, kScene).bounds.width > 0.7 * f.size.width);
        CHECK(d.focusedPane() == kScene);

        REQUIRE(f.ws->applyPreset("play"));
        f.frame();
        REQUIRE(d.lastFrame()->groups.size() == 3); // 목록 | 장면 | 나머지 전부
        CHECK(groupOf(d, kConsole).bounds.x > groupOf(d, kScene).bounds.x);
        CHECK(sameGroup(d, kShortcuts, kConsole));
        CHECK(sameGroup(d, kInfo, kConsole));
        CHECK(sameGroup(d, kInspector, kConsole));
        CHECK(sameGroup(d, kTools, kConsole));
        CHECK(groupOf(d, kConsole).active == kConsole); // 앞은 콘솔
        CHECK(groupOf(d, kScene).bounds.width > 0.55 * f.size.width);
        CHECK(d.focusedPane() == kScene);

        REQUIRE(f.ws->applyPreset("my-layout")); // 프리셋이 아닌 이름 = scene
        const auto again = d.save();
        REQUIRE(again);
        CHECK(*again == *scene);
    }

    TEST_CASE("partial update (UI-R3-12, ADR-0191): shown panes are the front tab of each group and the footer, a tab click counts before the next frame") {
        Fixture f;
        DockWorkspace& d = f.dock();
        StudioWorkspace& ws = *f.ws;
        CHECK(ws.shown(kTools)); // 세기 전에는 모두 보인다 (처음 모델은 다 만든다)
        ws.refreshShown();
        // scene 프리셋 — 장면 (콘텐츠는 뒤) · 목록 · 인스펙터 (편집 · 월드 · 게임 · 단축키 … 는 뒤) · 콘솔 (빌드 · 테스트 … 는 뒤)
        CHECK(ws.shown(kScene));
        CHECK(ws.shown(kHierarchy));
        CHECK(ws.shown(kInspector));
        CHECK(ws.shown(kConsole));
        CHECK(ws.shown(DockWorkspace::kFooterPane));
        for (const gui::DockPaneId hidden : {kContent, kTools, kWorld, kGame, kBuild, kTest, kProfile, kNotices}) {
            CAPTURE(hidden);
            CHECK_FALSE(ws.shown(hidden));
        }
        const std::vector<gui::DockPaneId> panes = d.shownPanes();
        CHECK(panes.size() == d.lastFrame()->groups.size() + 1); // 그룹마다 하나 + 띠
        for (const gui::DockGroupBox& g : d.lastFrame()->groups) {
            CHECK(ws.shown(g.active));
        }

        // 탭을 누른 feed 뒤 · frame 전 — 앱은 이때 센다 (그 frame 에 그릴 패널의 모델을 만든다)
        d.feed(click(center(tabOf(d, kTools).bounds, d.scale())));
        ws.refreshShown();
        CHECK(ws.shown(kTools));
        CHECK_FALSE(ws.shown(kInspector));
        f.frame();
        CHECK(groupOf(d, kTools).active == kTools);

        // 알림이 처음 생기면 앞 탭이 바뀐다 — 앱은 setNotices 다음에 센다
        ws.setNotices({"설정을 옮겼다"});
        ws.refreshShown();
        CHECK(ws.shown(kNotices));
        CHECK_FALSE(ws.shown(kConsole));
        // 배치를 바꾸면 (프리셋) 그대로 따른다
        REQUIRE(ws.applyPreset("play"));
        ws.refreshShown();
        CHECK(ws.shown(kConsole));
        CHECK_FALSE(ws.shown(kInspector)); // play — 출력 · 도구가 한 그룹 (앞은 콘솔)
    }

    TEST_CASE("keys panel (UI-R2-08, ADR-0194): same rows and overlaps as the keys window, capture · reset · reset all · save intents") {
        using editor::gui::KeyBindingsPanel;
        using M = editor::gui::KeyBindingsModel;
        Fixture f;
        DockWorkspace& d = f.dock();
        KeyBindingsPanel& kp = f.ws->keys();
        CHECK(sameGroup(d, kKeys, kShortcuts)); // 도구 그룹 — 단축키 바로 뒤
        CHECK(tabOf(d, kKeys).bounds.x > tabOf(d, kShortcuts).bounds.x);
        f.show(kKeys);
        REQUIRE(groupOf(d, kKeys).active == kKeys);
        const auto takeKey = [&](int kind) {
            auto i = f.ws->takeIntent();
            REQUIRE(i);
            CHECK(i->kind == WorkspaceIntent::Kind::KeyBinding);
            CHECK(i->value == kind);
            return i->command;
        };

        // ImGui "키" 창과 같은 보기 (buildKeysView) → 모델
        KeysView view;
        view.rows = {{"camera.left", "A / Left", false, false},
                     {"editor.undo", "Ctrl+Z", false, true},
                     {"play.jump", "Space", true, false}};
        view.conflicts = {"Q — a · b"};
        view.dirty = true;
        view.canSave = true;
        KeysPanelState state;
        state.status = "editor.undo = Ctrl+Z";
        kp.setModel(makeGuiKeysModel(view, state));
        f.frame();
        REQUIRE(kp.model().rows.size() == 3);
        CHECK(kp.model().rows[1].changed);
        CHECK(kp.model().status == "editor.undo = Ctrl+Z");
        // 줄: 겹침 · 엔진 머리 · 엔진 둘 · 게임 머리 · 게임 하나
        REQUIRE(kp.lines().size() == 6);
        CHECK(kp.lineText(0) == "겹침 Q — a · b");
        CHECK(kp.lineText(1) == "엔진 키");
        CHECK(kp.lineText(2) == "camera.left  —  A / Left");
        CHECK(kp.lineText(4) == "게임 키 (팩)");
        CHECK(kp.lineText(5) == "play.jump  —  Space");
        CHECK(kp.title().starts_with("키 (저장 안 함)"));

        // 고른 줄이 없으면 바꾸기 · 기본 꺼짐
        f.feed(click(paneCenter(d, kKeys, kp.captureHandle())));
        f.feed(click(paneCenter(d, kKeys, kp.resetHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        const auto lineAt = [&](usize line) {
            const gui::DockGroupBox grp = groupOf(d, kKeys);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kKeys)->lastLayout()->boxes()) {
                if (b.component == kp.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = kp.lineBounds(line);
            REQUIRE(r);
            return center({grp.content.x + list.x + r->x, grp.content.y + list.y + r->y, r->width, r->height}, d.scale());
        };
        // 겹침 · 머리 줄은 고르지 않는다
        f.feed(click(lineAt(0)));
        f.feed(click(lineAt(1)));
        CHECK(kp.selected().empty());
        // editor.undo — 바뀐 것: 바꾸기 · 기본 둘 다
        f.feed(click(lineAt(3)));
        CHECK(kp.selected() == "editor.undo");
        f.feed(click(paneCenter(d, kKeys, kp.captureHandle())));
        CHECK(takeKey(M::kCapture) == "editor.undo");
        f.feed(click(paneCenter(d, kKeys, kp.resetHandle())));
        CHECK(takeKey(M::kReset) == "editor.undo");
        // ↑ = camera.left (머리는 건너뛴다) — 바뀌지 않아 기본은 꺼짐, Enter = 바꾸기
        f.feed(click(lineAt(3)));
        f.feed(key(Key::Up));
        CHECK(kp.selected() == "camera.left");
        f.feed(key(Key::Up));
        CHECK(kp.selected() == "camera.left"); // 위는 머리 · 겹침뿐
        f.feed(click(paneCenter(d, kKeys, kp.resetHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(lineAt(2)));
        f.feed(key(Key::Down));
        f.feed(key(Key::Down));
        CHECK(kp.selected() == "play.jump"); // 게임 머리를 건너뛴다
        f.feed(key(Key::Up));
        f.feed(key(Key::Up));
        CHECK(kp.selected() == "camera.left");
        f.feed(key(Key::Enter));
        CHECK(takeKey(M::kCapture) == "camera.left");

        // 바꾸는 중 — 안내 · 같은 자리가 "취소", 패널은 키를 쓰지 않는다 (앱이 잡는다), 다른 단추는 꺼짐
        state.capturing = "camera.left";
        kp.setModel(makeGuiKeysModel(view, state));
        f.frame();
        CHECK(kp.title() == "camera.left — 새 키를 누르세요 (Esc 취소)");
        f.feed(key(Key::Down));
        CHECK(kp.selected() == "camera.left");
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(paneCenter(d, kKeys, kp.saveHandle())));
        f.feed(click(paneCenter(d, kKeys, kp.resetAllHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        f.feed(click(paneCenter(d, kKeys, kp.captureHandle())));
        takeKey(M::kCancel);

        // 모두 기본값 · 저장 (저장 안 한 것이 있고 설정 폴더가 있을 때만)
        state.capturing.clear();
        kp.setModel(makeGuiKeysModel(view, state));
        f.frame();
        f.feed(click(paneCenter(d, kKeys, kp.resetAllHandle())));
        takeKey(M::kResetAll);
        f.feed(click(paneCenter(d, kKeys, kp.saveHandle())));
        takeKey(M::kSave);
        view.canSave = false; // 안전 모드
        kp.setModel(makeGuiKeysModel(view, state));
        f.frame();
        f.feed(click(paneCenter(d, kKeys, kp.saveHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        view.canSave = true;
        view.dirty = false; // 저장했다
        kp.setModel(makeGuiKeysModel(view, state));
        f.frame();
        CHECK(kp.title().starts_with("키 —"));
        f.feed(click(paneCenter(d, kKeys, kp.saveHandle())));
        CHECK_FALSE(f.ws->takeIntent());
        // 표에서 사라진 액션은 고른 것도 사라진다
        view.rows.erase(view.rows.begin());
        kp.setModel(makeGuiKeysModel(view, state));
        CHECK(kp.selected().empty());
    }

    TEST_CASE("app (local server, --ui graphicsui): 비정상 종료 뒤 복구 제안이 알림 패널의 카드로 — 복구 · 버리기 (UI-R8-06, ADR-0195)") {
        namespace fs = std::filesystem;
        const fs::path root = fs::temp_directory_path() / std::format("sbx_gui_ws_recovery_{}", std::random_device{}());
        const fs::path project = root / "Proj";
        const fs::path recovery = root / "recovery";
        fs::create_directories(project);
        const auto utf8 = [](const fs::path& p) {
            const std::u8string u = p.generic_u8string();
            return std::string(u.begin(), u.end());
        };
        // 앞 실행이 자동 저장 뒤 죽었다 — 깨끗하지 않은 복구본 (세이브 world.json 의 tick · 문서 하나)
        const auto crashed = [&] {
            const fs::path folder = editor::services::AutosaveService::folderFor(recovery, project);
            fs::create_directories(folder / "world");
            fs::create_directories(folder / "documents");
            std::ofstream(folder / "world" / "world.json", std::ios::trunc) << R"({"tick": 420, "worldHash": "0x00000000000000ab"})";
            std::ofstream(folder / "documents" / "0.txt", std::ios::trunc) << "fn main() {}";
            std::ofstream(folder / "recovery.json", std::ios::trunc)
                << std::format(R"({{"project": "{}", "savedAt": "2026-11-28T01:02:03Z", "clean": false, "documents": [{{"path": "scripts/a.ss", "file": "documents/0.txt"}}]}})",
                               utf8(project));
        };
        crashed();
        editor::services::AutosaveService autosave(recovery, 0.0);
        render::MaterialLibrary mats;
        NetworkSessionDesc nd;
        nd.world = "ecosystem_small";
        nd.contentRoot = SBX_CONTENT_DIR;
        nd.inlineServer = true;
        auto session = NetworkSession::create(nd, mats);
        REQUIRE_MESSAGE(session.has_value(), session.error().describe());
        auto ns = std::move(*session);
        HeadlessWindow window(WindowDesc{.width = 1280, .height = 720});
        appshell::GuiWindowHost gui(window, appshell::GameLayer{}); // 헤드리스 창 frame (ADR-0288)
        NullAudioBackend audio;
        audio.init({});
        AppConfig cfg;
        cfg.world = ns.get();
        cfg.fixedDt = 1.0 / 60.0;
        cfg.ui = &gui;
        cfg.engineVersion = "0.8.0";
        cfg.projectDir = project;
        cfg.autosave = &autosave;
        auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
        REQUIRE(map.has_value());
        Application app(window, std::move(*map), audio, cfg);
        for (int i = 0; i < 200 && app.state() != AppState::InWorld; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(app.state() == AppState::InWorld);
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        REQUIRE(app.guiWorldActive());
        StudioWorkspace* ws = app.graphicsUiWorkspace();
        REQUIRE(ws != nullptr);
        const auto inject = [&](const std::vector<PlatformEvent>& events) {
            for (const PlatformEvent& e : events) {
                window.inject(e);
            }
            REQUIRE(app.frame());
            REQUIRE(app.frame());
        };

        // 제안 — 알림 탭이 앞으로, ImGui "복구" 창과 같은 원천 (AutosaveService::pending) · 같은 글, 상태 표시줄 단추 = "복구"
        REQUIRE(autosave.pending());
        editor::gui::NoticesPanel& np = ws->notices();
        REQUIRE(np.recovery());
        CHECK(groupOf(ws->dock(), kNotices).active == kNotices);
        CHECK(np.recovery()->tick == 420);
        CHECK(np.recovery()->hasWorld);
        CHECK(np.recovery()->savedAt == editor::services::displayTime("2026-11-28T01:02:03Z"));
        REQUIRE(np.recovery()->documents.size() == 1);
        CHECK(np.recovery()->documents[0].starts_with("scripts/a.ss — 글은 "));
        CHECK(ws->statusBar().model().recovery);
        CHECK(ws->statusBar().noticesLabel().starts_with("복구"));

        // 복구 → 복구본 세이브를 프로젝트의 worlds/recovered-1 로 (ImGui 창과 같은 restoreRecovery), 제안 · 카드가 사라진다
        inject(click(paneCenter(ws->dock(), kNotices, np.restoreHandle())));
        CHECK_FALSE(autosave.pending());
        CHECK(fs::exists(project / "worlds" / "recovered-1" / "world.json"));
        CHECK_FALSE(np.recovery());
        CHECK_FALSE(ws->statusBar().model().recovery);

        // 다시 죽었다고 치고 (다음 시작 = begin) — 버리기 → 복구본 폴더를 지운다, 새 세이브는 만들지 않는다
        crashed();
        autosave.begin(project, 0.0);
        REQUIRE(autosave.pending());
        REQUIRE(ws->dock().layout().select(kConsole));
        REQUIRE(app.frame());
        REQUIRE(np.recovery());
        CHECK(groupOf(ws->dock(), kNotices).active == kNotices); // 새 제안 — 다시 앞으로
        inject(click(paneCenter(ws->dock(), kNotices, np.discardHandle())));
        CHECK_FALSE(autosave.pending());
        CHECK_FALSE(np.recovery());
        CHECK_FALSE(fs::exists(project / "worlds" / "recovered-2"));
        const auto left = autosave.read();
        CHECK((!left || left->clean || !left->hasWorld)); // 지웠다 (못 지웠으면 깨끗하다고 적었다)
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    TEST_CASE("app (local server, --ui graphicsui): UI 디자이너 패널 — 프로젝트의 게임 UI 문서를 ImGui 창과 같은 서비스로 연다 (UI-R6-03, ADR-0196)") {
        namespace fs = std::filesystem;
        const fs::path project = fs::temp_directory_path() / std::format("sbx_gui_ws_uidesigner_{}", std::random_device{}());
        const fs::path dir = project / "content" / "ttt" / "presentation" / "ui";
        fs::create_directories(dir);
        fs::copy_file(fs::path(SBX_SAMPLES_DIR) / "tictactoe" / "content" / "ttt" / "presentation" / "ui" / "hud.json", dir / "hud.json");
        render::MaterialLibrary mats;
        NetworkSessionDesc nd;
        nd.world = "ecosystem_small";
        nd.contentRoot = SBX_CONTENT_DIR;
        nd.inlineServer = true;
        auto session = NetworkSession::create(nd, mats);
        REQUIRE_MESSAGE(session.has_value(), session.error().describe());
        auto ns = std::move(*session);
        HeadlessWindow window(WindowDesc{.width = 1280, .height = 720});
        appshell::GuiWindowHost gui(window, appshell::GameLayer{}); // 헤드리스 창 frame (ADR-0288)
        NullAudioBackend audio;
        audio.init({});
        AppConfig cfg;
        cfg.world = ns.get();
        cfg.fixedDt = 1.0 / 60.0;
        cfg.ui = &gui;
        cfg.engineVersion = "0.8.0";
        cfg.projectDir = project;
        auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
        REQUIRE(map.has_value());
        Application app(window, std::move(*map), audio, cfg);
        for (int i = 0; i < 200 && app.state() != AppState::InWorld; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(app.state() == AppState::InWorld);
        REQUIRE(app.frame());
        REQUIRE(app.guiWorldActive());
        StudioWorkspace* ws = app.graphicsUiWorkspace();
        REQUIRE(ws != nullptr);
        const auto inject = [&](const std::vector<PlatformEvent>& events) {
            for (const PlatformEvent& e : events) {
                window.inject(e);
            }
            REQUIRE(app.frame());
            REQUIRE(app.frame());
        };
        editor::gui::GameUiDesignerPanel& ui = ws->uiDesigner();
        CHECK(ui.files().empty()); // 숨은 탭은 모델을 만들지 않는다 (ADR-0191)
        inject(click(center(tabOf(ws->dock(), kUiDesigner).bounds, ws->dock().scale())));
        REQUIRE(groupOf(ws->dock(), kUiDesigner).active == kUiDesigner);
        REQUIRE(ui.files().size() == 1);
        inject(click(paneCenter(ws->dock(), kUiDesigner, ui.handleOf(editor::gui::GameUiDesignerPanel::Part::DocNext))));
        CHECK(ui.file() == dir / "hud.json");
        CHECK(ui.status() == "열었다");
        CHECK(ui.previewCommands() > 0);
        CHECK(ui.issueLines().empty());
        std::error_code ec;
        fs::remove_all(project, ec);
    }

    TEST_CASE("app (local server, --ui graphicsui): 프로젝트 탐색기 — 앱이 프로젝트 폴더를 주고, 열기 의도를 콘텐츠 패널 · 알림으로 (UI-R3-01, ADR-0271)") {
        namespace fs = std::filesystem;
        const fs::path project = fs::temp_directory_path() / std::format("sbx_gui_ws_explorer_{}", std::random_device{}());
        fs::create_directories(project / "content" / "mine" / "scripts");
        std::ofstream(project / "content" / "mine" / "scripts" / "rules.ts") << "export {}\n";
        std::ofstream(project / "notes.txt") << "n";
        fs::create_directories(project / "assets");
        std::ofstream(project / "assets" / "hero.png", std::ios::binary) << "A";
        REQUIRE(asset::importAssets(project, [] { return std::string(32, 'd'); }).has_value());
        render::MaterialLibrary mats;
        NetworkSessionDesc nd;
        nd.world = "ecosystem_small";
        nd.contentRoot = SBX_CONTENT_DIR;
        nd.inlineServer = true;
        auto session = NetworkSession::create(nd, mats);
        REQUIRE_MESSAGE(session.has_value(), session.error().describe());
        auto ns = std::move(*session);
        HeadlessWindow window(WindowDesc{.width = 1280, .height = 720});
        appshell::GuiWindowHost gui(window, appshell::GameLayer{}); // 헤드리스 창 frame (ADR-0288)
        NullAudioBackend audio;
        audio.init({});
        AppConfig cfg;
        cfg.world = ns.get();
        cfg.fixedDt = 1.0 / 60.0;
        cfg.ui = &gui;
        cfg.engineVersion = "0.8.0";
        cfg.projectDir = project;
        auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
        REQUIRE(map.has_value());
        Application app(window, std::move(*map), audio, cfg);
        for (int i = 0; i < 200 && app.state() != AppState::InWorld; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(app.state() == AppState::InWorld);
        REQUIRE(app.frame());
        REQUIRE(app.guiWorldActive());
        StudioWorkspace* ws = app.graphicsUiWorkspace();
        REQUIRE(ws != nullptr);
        const auto inject = [&](const std::vector<PlatformEvent>& events) {
            for (const PlatformEvent& e : events) {
                window.inject(e);
            }
            REQUIRE(app.frame());
            REQUIRE(app.frame());
        };
        editor::gui::ProjectExplorerPanel& x = ws->explorer();
        inject(click(center(tabOf(ws->dock(), kExplorerPane).bounds, ws->dock().scale())));
        REQUIRE(groupOf(ws->dock(), kExplorerPane).active == kExplorerPane);
        REQUIRE(x.lineOf("content/mine/scripts/rules.ts").has_value()); // 앱이 준 프로젝트 폴더를 훑었다
        const auto rowAt = [&](std::string_view rel) {
            const std::optional<usize> line = x.lineOf(rel);
            REQUIRE(line);
            const gui::DockGroupBox g = groupOf(ws->dock(), kExplorerPane);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : ws->dock().paneHost(kExplorerPane)->lastLayout()->boxes()) {
                if (b.component == x.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = x.rowBounds(*line);
            REQUIRE(r);
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height}, ws->dock().scale());
        };
        // 스크립트가 아닌 파일 — 알림 (상태 줄)
        inject(click(rowAt("notes.txt")));
        inject(click(rowAt("notes.txt")));
        CHECK(x.status() == "notes.txt — 여기서는 스크립트 (.ts) 만 연다 (그림은 에셋 창)");
        CHECK_FALSE(x.statusError());
        // 이 월드가 읽은 팩 밖의 .ts — ImGui openScriptFile 과 같은 규칙으로 거절 (콘텐츠 패널은 그대로)
        const std::string before = ws->content().selected();
        inject(click(rowAt("content/mine/scripts/rules.ts")));
        inject(click(rowAt("content/mine/scripts/rules.ts")));
        CHECK(x.statusError());
        CHECK(x.status().find("팩의 scripts/ 아래 스크립트가 아니거나") != std::string::npos);
        CHECK(ws->content().selected() == before);
        // 파일을 바꾸면 앱이 받는다 (에셋 · UI 문서 목록 — ImGui 탐색기와 같은 FilesChanged)
        x.duplicate("notes.txt");
        REQUIRE(app.frame());
        CHECK(fs::exists(project / "notes_copy.txt"));
        CHECK_FALSE(ws->takeIntent()); // 앱이 이미 꺼냈다
        // 에셋을 장면 칸에 끌어 놓기 (UI-R3-10) — 앱이 dropSpriteOnWorld (이 월드는 프로젝트 팩이 아니라 거절 — 이유가 상태 줄에)
        x.setStatus({}, false);
        inject(click(center(tabOf(ws->dock(), kScene).bounds, ws->dock().scale())));
        REQUIRE(groupOf(ws->dock(), kScene).active == kScene);
        const Vec2 from = rowAt("assets/hero.png");
        const Vec2 to = center(groupOf(ws->dock(), kScene).content, ws->dock().scale());
        inject({MouseMove{from, {}}, MouseButtonDown{MouseButton::Left, from, 1}});
        inject({MouseMove{Vec2{from.x, from.y + 8}, {}}});
        inject({MouseMove{to, {}}});
        CHECK(x.draggingOutside());
        inject({MouseButtonUp{MouseButton::Left, to}});
        CHECK_FALSE(x.dragging());
        CHECK(x.statusError());
        CHECK_FALSE(x.status().empty());

        // 바깥 (OS) 파일 놓기 (UI-R3-10, ADR-0275) — 작업 공간이 보이는 동안 창이 받는다
        CHECK(window.fileDropEnabled());
        const fs::path outside = project.parent_path() / (project.filename().string() + "_outside");
        fs::create_directories(outside);
        std::ofstream(outside / "pic.png", std::ios::binary) << "B";
        std::ofstream(outside / "readme.txt") << "r";
        const auto u8 = [](const fs::path& p) {
            const std::u8string s = p.u8string();
            return std::string(s.begin(), s.end());
        };
        // 장면 — assets/ 에 넣고 새 id, 첫 그림으로 개체 (이 월드는 프로젝트 팩이 아니라 거절 — 이유가 상태 줄에)
        x.setStatus({}, false);
        inject({FilesDropped{to, {u8(outside / "pic.png"), u8(outside / "readme.txt")}}});
        CHECK(fs::exists(project / "assets" / "pic.png"));
        CHECK(fs::exists(project / "assets" / "pic.png.meta"));
        CHECK(x.status().starts_with("2 개를 assets 에 가져왔다"));
        CHECK(x.statusError()); // dropSpriteOnWorld 의 거절
        // 탐색기 — 그 자리의 폴더 (content/mine)
        inject(click(center(tabOf(ws->dock(), kExplorerPane).bounds, ws->dock().scale())));
        REQUIRE(groupOf(ws->dock(), kExplorerPane).active == kExplorerPane);
        inject({FilesDropped{rowAt("content/mine"), {u8(outside / "readme.txt")}}});
        CHECK(fs::exists(project / "content" / "mine" / "readme.txt"));
        CHECK(x.status() == "1 개를 content/mine 에 가져왔다");
        CHECK_FALSE(x.statusError());
        REQUIRE(app.frame());
        CHECK(x.lineOf("content/mine/readme.txt").has_value()); // 다시 훑었다

        // 에셋 패널 (UI-R3-04, ADR-0283) — 앱이 같은 프로젝트를 주고 그림 저장소에 PNG 디코더 (render::loadPng) 를 건다
        REQUIRE(render::savePng(project / "assets" / "real.png", render::Image::filled(80, 40, 255, 0, 0)));
        REQUIRE(asset::importAssets(project).has_value());
        inject(click(center(tabOf(ws->dock(), StudioWorkspace::kAssets).bounds, ws->dock().scale())));
        REQUIRE(groupOf(ws->dock(), StudioWorkspace::kAssets).active == StudioWorkspace::kAssets);
        editor::gui::AssetBrowserPanel& assets = ws->assets();
        assets.rescan();
        inject({});
        CHECK(assets.shown().size() >= 3); // hero · pic · real
        const graphics_ui::core::ImageHandle real = assets.thumbnailOf("assets/real.png");
        REQUIRE(static_cast<bool>(real));
        CHECK_FALSE(static_cast<bool>(assets.thumbnailOf("assets/hero.png"))); // PNG 가 아니다 ("A") — 그림 대신 "—"
        std::error_code ec;
        fs::remove_all(project, ec);
        fs::remove_all(outside, ec);
    }

    TEST_CASE("app (local server, --ui graphicsui): 콘텐츠 패널의 보기는 열쇠가 바뀔 때만 만든다 — 판 번호 · 종류 (UI-R9-03, ADR-0200)") {
        render::MaterialLibrary mats;
        NetworkSessionDesc nd;
        nd.world = "ecosystem_small";
        nd.contentRoot = SBX_CONTENT_DIR;
        nd.inlineServer = true;
        auto session = NetworkSession::create(nd, mats);
        REQUIRE_MESSAGE(session.has_value(), session.error().describe());
        auto ns = std::move(*session);
        HeadlessWindow window(WindowDesc{.width = 1280, .height = 720});
        appshell::GuiWindowHost gui(window, appshell::GameLayer{}); // 헤드리스 창 frame (ADR-0288)
        NullAudioBackend audio;
        audio.init({});
        AppConfig cfg;
        cfg.world = ns.get();
        cfg.fixedDt = 1.0 / 60.0;
        cfg.ui = &gui;
        cfg.engineVersion = "0.8.0";
        auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
        REQUIRE(map.has_value());
        Application app(window, std::move(*map), audio, cfg);
        for (int i = 0; i < 200 && app.state() != AppState::InWorld; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(app.state() == AppState::InWorld);
        REQUIRE(app.frame());
        StudioWorkspace* ws = app.graphicsUiWorkspace();
        REQUIRE(ws != nullptr);
        CHECK(ns->contentRevision() > 0);
        // 메뉴 바 (ADR-0215) — 앱의 명령 표로 채워진다 (파일 › 월드 저장 · 편집 › 되돌리기 · 프로젝트 › 빌드 …)
        REQUIRE(ws->menus().size() == 6);
        CHECK(ws->menus()[0].enabled);
        CHECK(ws->menus()[0].items.front().label.starts_with("월드 저장"));
        CHECK(std::ranges::any_of(ws->menus()[4].items, [](const gui::MenuItem& m) { return m.label.starts_with("빌드"); }));
        CHECK(groupOf(ws->dock(), kScene).bounds.y >= DockWorkspace::kMenuBarHeight);
        const auto inject = [&](const std::vector<PlatformEvent>& events) {
            for (const PlatformEvent& e : events) {
                window.inject(e);
            }
            REQUIRE(app.frame());
            REQUIRE(app.frame());
        };
        CHECK(app.guiContentViewsBuilt() == 0); // 숨은 탭 (ADR-0191)
        inject(click(center(tabOf(ws->dock(), kContent).bounds, ws->dock().scale())));
        REQUIRE(groupOf(ws->dock(), kContent).active == kContent);
        const u64 shown = app.guiContentViewsBuilt();
        CHECK(shown == 1);
        CHECK(ws->content().view().available);
        CHECK_FALSE(ws->content().view().groups.empty());
        // 아무것도 바뀌지 않는 frame — 다시 만들지 않는다
        for (int i = 0; i < 10; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(app.guiContentViewsBuilt() == shown);
        // 다른 종류 — 한 번
        inject(click(paneCenter(ws->dock(), kContent, ws->content().kindHandle(1))));
        CHECK(ws->content().kind() == content::ContentKind::Behavior);
        CHECK(ws->content().view().kind == content::ContentKind::Behavior);
        CHECK(app.guiContentViewsBuilt() == shown + 1);
        // 서버가 받아들인 오버레이 — 판 번호가 오르고 보기를 다시 (오버레이 1)
        const content::ContentDatabase* db = ns->content();
        REQUIRE(db != nullptr);
        REQUIRE_FALSE(db->rules().empty());
        const std::string ruleId = db->rules().front().id;
        const std::optional<std::string> text = editor::currentContentText(*db, content::ContentKind::Rule, ruleId);
        REQUIRE(text);
        ecs::Json value = ecs::Json::parse(*text);
        value["priority"] = value.value("priority", 0) + 1;
        const u64 before = ns->contentRevision();
        REQUIRE(app.editor().editContent(*attachEditChannel(*ns), content::ContentKind::Rule, ruleId, value));
        for (int i = 0; i < 300 && ns->contentRevision() == before; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(ns->contentRevision() != before);
        REQUIRE(app.frame());
        CHECK(app.guiContentViewsBuilt() == shown + 2);
        CHECK(ws->content().view().overlayCount == 1);
        for (int i = 0; i < 10; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(app.guiContentViewsBuilt() == shown + 2);
    }

    TEST_CASE("app (--ui graphicsui, 헤드리스): 작업 공간 배치를 지금 레이아웃 이름으로 저장하고 다음 실행에 되살린다 (UI-R2-07)") {
        namespace fs = std::filesystem;
        const fs::path root = fs::temp_directory_path() / std::format("sbx_gui_ws_layout_{}", std::random_device{}());
        const fs::path folder = root / "studio" / "layouts";
        ecs::ComponentCatalog catalog;
        REQUIRE(comp::registerCoreComponents(catalog).has_value());
        editor::services::ProjectService projects(catalog, SemVer{0, 8, 0, {}, {}}, SBX_CONTENT_DIR,
                                                  root / "studio.json", SBX_ASSETS_DIR, SBX_SAMPLES_DIR);
        // 한 번 실행 — 열기 → (열기만으로는 파일 없음) → 콘솔 탭을 정보 그룹으로 → 저장 → 홈 → 끝
        const auto run = [&](const std::function<void(Application&, HeadlessWindow&, StudioWorkspace&)>& body) {
            editor::services::LayoutService layouts(folder, root / "studio.json", "");
            HeadlessWindow window(WindowDesc{.width = 1280, .height = 720});
            appshell::GuiWindowHost gui(window, appshell::GameLayer{}); // 헤드리스 창 frame (ADR-0288)
            NullAudioBackend audio;
            audio.init({});
            AppConfig cfg;
            cfg.fixedDt = 1.0 / 60.0;
            cfg.ui = &gui;
            cfg.projects = &projects;
            cfg.layouts = &layouts;
            auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
            REQUIRE(map.has_value());
            Application app(window, std::move(*map), audio, cfg);
            REQUIRE(app.frame());
            REQUIRE(app.frame());
            const uihost::UiHost& home = *app.graphicsUiHost();
            const auto wsButton = app.graphicsUiHome()->handleOf(StudioHomeScreen::Part::Workspace);
            REQUIRE(wsButton);
            gui::LayoutRect r{};
            for (const gui::LayoutBox& b : home.lastLayout()->boxes()) {
                if (b.component == *wsButton) {
                    r = b.bounds;
                }
            }
            for (const PlatformEvent& e : click(center(r, home.scale()))) {
                window.inject(e);
            }
            REQUIRE(app.frame());
            REQUIRE(app.frame());
            StudioWorkspace* ws = app.graphicsUiWorkspace();
            REQUIRE(ws != nullptr);
            REQUIRE(ws->dock().lastFrame() != nullptr);
            body(app, window, *ws);
        };
        const auto inject = [](Application& app, HeadlessWindow& window, const std::vector<PlatformEvent>& events) {
            for (const PlatformEvent& e : events) {
                window.inject(e);
            }
            REQUIRE(app.frame());
            REQUIRE(app.frame());
        };

        run([&](Application& app, HeadlessWindow& window, StudioWorkspace& ws) {
            const DockWorkspace& d = ws.dock();
            CHECK(d.lastFrame()->groups.size() == 4); // 저장된 것 없음 = default 의 프리셋 (scene)
            CHECK_FALSE(fs::exists(folder / "default.guidock")); // 열기만 해서는 쓰지 않는다
            const gui::DockTabBox infoTab = tabOf(d, kInfo);
            const Vec2 onInfoTab{static_cast<f32>(infoTab.bounds.x + infoTab.bounds.width * 0.75),
                                 static_cast<f32>(infoTab.bounds.y + infoTab.bounds.height / 2)};
            std::vector<PlatformEvent> ev = drag(center(tabOf(d, kConsole).bounds, d.scale()),
                                                 {onInfoTab.x * d.scale(), onInfoTab.y * d.scale()}, false);
            inject(app, window, ev);
            CHECK(d.interacting());
            CHECK_FALSE(fs::exists(folder / "default.guidock")); // 끄는 동안은 쓰지 않는다
            inject(app, window, {MouseButtonUp{MouseButton::Left, {onInfoTab.x * d.scale(), onInfoTab.y * d.scale()}}});
            CHECK(sameGroup(d, kConsole, kInfo));
            CHECK(fs::exists(folder / "default.guidock")); // 놓은 뒤 저장
            // 비정상 종료 흉내 (UI-R8-06) — 지금 (끝내기 전) 의 파일을 떠 둔다 → 아래 다음 실행 전에 되돌려 놓는다
            fs::copy_file(folder / "default.guidock", root / "crash.guidock", fs::copy_options::overwrite_existing);
            inject(app, window, click(center(tabOf(d, kInfo).bounds, d.scale()))); // 그 그룹의 앞 탭 = 콘솔 → 정보로
            inject(app, window, click(paneCenter(d, kInfo, ws.info().homeHandle())));
            CHECK(app.graphicsUiWorkspace() == nullptr);
        });
        // 끝낼 때 쓴 것이 아니라 작업 중에 쓴 파일로 (비정상 종료 — 끝내기 저장 없음, UI-R8-06 · ADR-0195)
        fs::copy_file(root / "crash.guidock", folder / "default.guidock", fs::copy_options::overwrite_existing);
        run([&](Application&, HeadlessWindow&, StudioWorkspace& ws) {
            CHECK(sameGroup(ws.dock(), kConsole, kInfo)); // 다음 실행 — 되살렸다
        });
        // 다른 판의 바이트 (복원 거절) — 옆에 옮기고 프리셋으로
        {
            std::ofstream(folder / "default.guidock", std::ios::binary | std::ios::trunc) << "GUIDOCK-but-not-really";
        }
        run([&](Application&, HeadlessWindow&, StudioWorkspace& ws) {
            CHECK_FALSE(sameGroup(ws.dock(), kConsole, kInfo)); // 프리셋
            CHECK(fs::exists(folder / "default.guidock.broken"));
        });
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    TEST_CASE("app (local server, --ui graphicsui): 프로젝트 안에서 작업 공간이 셸 — 장면 칸 입력은 게임으로, 정보의 홈은 작업 공간을 남긴다 (ADR-0179 · 0287)") {
        render::MaterialLibrary mats;
        NetworkSessionDesc nd;
        nd.world = "ecosystem_small";
        nd.contentRoot = SBX_CONTENT_DIR;
        nd.inlineServer = true;
        auto session = NetworkSession::create(nd, mats);
        REQUIRE_MESSAGE(session.has_value(), session.error().describe());
        auto ns = std::move(*session);
        HeadlessWindow window(WindowDesc{.width = 1280, .height = 800}); // 800 — 툴바 띠 (ADR-0229) 아래에서도 인스펙터의 필드 줄이 보이게
        appshell::GuiWindowHost gui(window, appshell::GameLayer{}); // 헤드리스 창 frame (ADR-0288)
        NullAudioBackend audio;
        audio.init({});
        AppConfig cfg;
        cfg.world = ns.get();
        cfg.fixedDt = 1.0 / 60.0;
        cfg.ui = &gui;
        cfg.engineVersion = "0.8.0";
        auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
        REQUIRE(map.has_value());
        Application app(window, std::move(*map), audio, cfg);
        for (int i = 0; i < 200 && app.state() != AppState::InWorld; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(app.state() == AppState::InWorld);
        REQUIRE(app.frame());
        REQUIRE(app.frame());

        // 작업 공간이 셸 — 장면 패널은 통과
        CHECK(app.guiWorldActive());
        StudioWorkspace* ws = app.graphicsUiWorkspace();
        REQUIRE(ws != nullptr);
        CHECK(ws->inWorld());
        CHECK(ws->dock().passthrough(kScene));
        // 진단 입력이 온다 (프레임 시간) — 통계는 인스펙터 뒤 탭이라 보일 때 (UI-R3-12 — 숨은 탭은 모델을 만들지 않는다)
        CHECK_FALSE(ws->shown(kStats));
        REQUIRE(ws->dock().layout().select(kStats));
        REQUIRE(app.frame());
        CHECK_FALSE(ws->stats().model().frameMs.empty());
        REQUIRE(ws->dock().layout().select(kInspector)); // 도구 그룹의 앞은 다시 인스펙터
        REQUIRE(app.frame());
        // 상태 표시줄 (ADR-0189) — ImGui 셸의 상태 표시줄과 같은 원천 (월드 · tick · 모드)
        CHECK(ws->statusBar().model().inWorld);
        CHECK(ws->statusBar().summary().find(" · tick ") != std::string::npos);
        CHECK(ws->statusBar().model().mode == "Scene — 편집");
        CHECK(ws->dock().footerBounds().height > 0);

        // 입력 — 장면 칸 위는 게임으로, 도구 패널 위는 작업 공간이 가져간다
        const DockWorkspace& d = ws->dock();
        const auto moveTo = [&](gui::LayoutRect r) {
            window.inject(MouseMove{center(r, d.scale()), {}});
            REQUIRE(app.frame());
            REQUIRE(app.frame());
        };
        moveTo(groupOf(d, kScene).content);
        CHECK_FALSE(app.input().downstream().mouseCaptured);
        CHECK_FALSE(app.input().downstream().keyboardCaptured); // 포커스 = 장면
        moveTo(groupOf(d, kInspector).content);
        CHECK(app.input().downstream().mouseCaptured);

        // 목록 (UI-R3-02) — 같은 편집 호스트의 개체 · 누르면 그 개체가 선택된다 (ImGui 창과 같은 setSelection)
        editor::gui::HierarchyPanel& h = ws->hierarchy();
        REQUIRE(attachEditChannel(*ns) != nullptr); // 편집 통로가 붙는 세션 (ADR-0247)
        REQUIRE(h.shownEntities() > 0);
        CHECK(h.status().find("선택 0") != std::string::npos);
        usize firstEntity = 0;
        while (firstEntity < h.lines().size() && h.lines()[firstEntity].group) {
            ++firstEntity;
        }
        REQUIRE(firstEntity < h.lines().size());
        const auto rb = h.rowBounds(firstEntity);
        REQUIRE(rb);
        gui::LayoutRect list{};
        for (const gui::LayoutBox& b : d.paneHost(kHierarchy)->lastLayout()->boxes()) {
            if (b.component == h.listHandle()) {
                list = b.bounds;
            }
        }
        const gui::DockGroupBox hg = groupOf(d, kHierarchy);
        for (const PlatformEvent& e : click(center({hg.content.x + list.x + rb->x, hg.content.y + list.y + rb->y, rb->width,
                                                    rb->height},
                                                   d.scale()))) {
            window.inject(e);
        }
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        REQUIRE(ns->selection().size() == 1);
        CHECK(ns->selection().front() == h.lines()[firstEntity].id);

        // 인스펙터 (UI-R3-03) — 토끼 하나를 골라 core.movement.maxSpeed 를 패널로 바꾸고 (Editor::setField → 서버), Ctrl+Z 로 되돌린다
        const auto channel = attachEditChannel(*ns);
        editor::IEditorHost& eh = *channel;
        NetEntityId rabbit = kInvalidNetEntityId;
        for (usize i = 0; i < h.lines().size(); ++i) {
            if (!h.lines()[i].group && h.lineText(i).starts_with("eco.rabbit")) {
                rabbit = h.lines()[i].id;
                break;
            }
        }
        REQUIRE(rabbit != kInvalidNetEntityId);
        eh.setSelection({rabbit});
        REQUIRE(app.frame());
        editor::gui::InspectorPanel& in = ws->inspector();
        CHECK(in.status() == std::format("eco.rabbit #{}", rabbit));
        const auto maxSpeed = [&] {
            for (const editor::ComponentState& c : eh.components(rabbit)) {
                if (c.name == "core.movement") {
                    return c.value["maxSpeed"].get<f64>();
                }
            }
            return -1.0;
        };
        // core.movement 는 복제되지 않는다 — 서버의 선택 상세 (Inspect) 가 올 때까지
        for (int i = 0; i < 60 && maxSpeed() < 0; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(app.frame());
        const f64 before = maxSpeed();
        REQUIRE(before > 0);
        const auto injectAll = [&](const std::vector<PlatformEvent>& events) {
            for (const PlatformEvent& e : events) {
                window.inject(e);
            }
            REQUIRE(app.frame());
        };
        const auto findRow = [&](std::string_view component, std::string_view field) {
            bool inside = false;
            for (usize i = 0; i < in.rows().size(); ++i) {
                const auto& r = in.rows()[i];
                if (r.kind == editor::gui::InspectorPanel::Row::Kind::Header) {
                    inside = r.name.find(component) != std::string::npos;
                } else if (inside && r.name == field) {
                    return i;
                }
            }
            FAIL("인스펙터에 그 필드 줄이 없다");
            return usize{0};
        };
        // 목록의 첫 필드 줄을 눌러 포커스 (머리를 누르면 접힌다) → ↑↓ 로 그 줄까지 (고르면 보이게 스크롤)
        const auto focusList = [&] {
            // 같은 줄을 곧 다시 누르면 두 번 누르기 (값 칸으로 포커스) — 그 창 (20 frame) 을 넘긴다
            for (u64 i = 0; i <= editor::gui::InspectorPanel::kDoubleClickFrames; ++i) {
                REQUIRE(app.frame());
            }
            usize first = 0;
            while (first < in.rows().size() && in.rows()[first].kind != editor::gui::InspectorPanel::Row::Kind::Field) {
                ++first;
            }
            const gui::DockGroupBox ig = groupOf(d, kInspector);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kInspector)->lastLayout()->boxes()) {
                if (b.component == in.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = in.rowBounds(first);
            REQUIRE(r);
            injectAll(click(center({ig.content.x + list.x + r->x, ig.content.y + list.y + r->y, r->width, r->height},
                                   d.scale())));
            REQUIRE(in.selectedRow() == first);
        };
        focusList();
        const usize speedRow = findRow("core.movement", "maxSpeed");
        while (in.selectedRow() != speedRow) {
            injectAll({key(in.selectedRow() < speedRow ? Key::Down : Key::Up)});
        }
        CHECK(in.message() == "core.movement.maxSpeed — 수 · 범위 0 ~ 64");
        injectAll(click(paneCenter(d, kInspector, in.valueHandle())));
        injectAll({key(Key::A, Modifiers::kCtrl)});
        injectAll(typed(U"3.75"));
        injectAll({key(Key::Enter)});
        for (int i = 0; i < 60 && std::abs(maxSpeed() - 3.75) > 1e-4; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(maxSpeed() == doctest::Approx(3.75));
        CHECK(in.rows()[speedRow].value == "3.750");
        // 목록에 포커스 → Ctrl+Z = edit.undo (Editor 의 기록 — 툴바와 같은 명령)
        focusList();
        injectAll({key(Key::Z, Modifiers::kCtrl)});
        for (int i = 0; i < 60 && std::abs(maxSpeed() - before) > 1e-4; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(maxSpeed() == doctest::Approx(before));

        // Prefab 으로 만들기 (ADR-0201) — 제안 id 그대로 만들기 → 서버 오버레이에 새 Prefab · 토끼가 그것에 이어진다 (Editor::prefabFromEntity
        // — ImGui 창과 같은 함수), 제안은 새 바탕을 따라간다, Ctrl+Z = 한 되돌리기 단위 (Prefab · 잇기 둘 다)
        const content::ContentDatabase* pdb = eh.content();
        REQUIRE(pdb != nullptr);
        REQUIRE(in.prefabText() == "eco.rabbit_variant");
        REQUIRE(pdb->findPrefab("eco.rabbit_variant") == nullptr);
        const auto prefabOf = [&] {
            for (const editor::ComponentState& c : eh.components(rabbit)) {
                if (c.name == "core.prefab" && c.value.contains("id")) {
                    return c.value["id"].get<std::string>();
                }
            }
            return std::string();
        };
        injectAll(click(paneCenter(d, kInspector, in.makePrefabHandle())));
        for (int i = 0; i < 120 && (eh.content()->findPrefab("eco.rabbit_variant") == nullptr || prefabOf() != "eco.rabbit_variant");
             ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(eh.content()->findPrefab("eco.rabbit_variant") != nullptr);
        CHECK(prefabOf() == "eco.rabbit_variant");
        REQUIRE(app.frame());
        CHECK(in.status() == std::format("eco.rabbit_variant #{}", rabbit));
        CHECK(in.prefabText() == "eco.rabbit_variant_variant");
        for (int i = 0; i < 60 && !app.editor().idle(); ++i) {
            REQUIRE(app.frame());
        }
        focusList();
        injectAll({key(Key::Z, Modifiers::kCtrl)});
        for (int i = 0; i < 120 && (eh.content()->findPrefab("eco.rabbit_variant") != nullptr || prefabOf() != "eco.rabbit"); ++i) {
            REQUIRE(app.frame());
        }
        CHECK(eh.content()->findPrefab("eco.rabbit_variant") == nullptr);
        CHECK(prefabOf() == "eco.rabbit");

        // 편집 (툴 — ADR-0181) — 툴 단추 → Editor::setTool, Prefab 줄 → settings().prefab, 간격 + → placeSpacing (ImGui 창과 같은 상태)
        editor::gui::ToolPanel& tp = ws->tools();
        // 바뀐 영역만 (UI-R3-12) — 인스펙터 뒤에 숨은 동안은 모델을 만들지 않았다, 탭을 누른 frame 에 만든다
        CHECK_FALSE(ws->shown(kTools));
        CHECK_FALSE(tp.view().available);
        injectAll(click(center(tabOf(d, kTools).bounds, d.scale())));
        REQUIRE(groupOf(d, kTools).active == kTools);
        CHECK(tp.view().available);
        CHECK(tp.view().canEdit);
        CHECK(tp.view().toolNames[2] == "배치");
        injectAll(click(paneCenter(d, kTools, tp.toolHandle(2))));
        REQUIRE(app.frame());
        CHECK(app.editor().tool() == editor::Tool::Place);
        usize target = tp.lines().size();
        for (usize i = 0; i < tp.lines().size(); ++i) {
            if (tp.lines()[i].kind == editor::gui::ToolPanel::Line::Kind::Prefab &&
                tp.lines()[i].text != app.editor().settings().prefab) {
                target = i;
                break;
            }
        }
        REQUIRE(target < tp.lines().size());
        {
            const gui::DockGroupBox tg = groupOf(d, kTools);
            gui::LayoutRect tl{};
            for (const gui::LayoutBox& b : d.paneHost(kTools)->lastLayout()->boxes()) {
                if (b.component == tp.listHandle()) {
                    tl = b.bounds;
                }
            }
            const auto r = tp.rowBounds(target);
            REQUIRE(r);
            injectAll(click(center({tg.content.x + tl.x + r->x, tg.content.y + tl.y + r->y, r->width, r->height}, d.scale())));
        }
        CHECK(app.editor().settings().prefab == tp.lines()[target].text);
        const f32 spacing = app.editor().settings().placeSpacing;
        injectAll(click(paneCenter(d, kTools, tp.plusHandle())));
        CHECK(app.editor().settings().placeSpacing == doctest::Approx(std::min(8.f, spacing + 0.5f)));
        injectAll(click(paneCenter(d, kTools, tp.toggleHandle())));
        CHECK(app.editor().settings().snap);
        // 장면 칸 = 기존 편집 도구 (UI-R4-03) — 배치 툴로 장면을 누르면 그 Prefab 이 서버에 생기고 (Editor · IEditorHost 그대로),
        // Ctrl+Z (포커스 = 장면 — 전역 단축키 · 같은 되돌리기 줄) 로 사라진다
        // 생태계는 도는 중 (태어나고 죽는다) — 개체 수가 아니라 그 Prefab 의 새 id 와 되돌리기 줄로 본다
        const std::string placed = app.editor().settings().prefab;
        const auto idsOf = [&] {
            std::vector<editor::EntityRow> rows;
            eh.listEntities(rows);
            std::vector<NetEntityId> ids;
            for (const editor::EntityRow& r : rows) {
                if (r.prefab == placed) {
                    ids.push_back(r.id);
                }
            }
            std::ranges::sort(ids);
            return ids;
        };
        const std::vector<NetEntityId> placedBefore = idsOf();
        const auto fresh = [&] { // 누르기 전에 없던 그 Prefab 의 id
            std::vector<NetEntityId> out;
            std::ranges::set_difference(idsOf(), placedBefore, std::back_inserter(out));
            return out;
        };
        injectAll(click(center(groupOf(d, kScene).content, d.scale())));
        CHECK(d.focusedPane() == kScene);
        // 되돌리기 칸은 서버가 배치를 받아들였다고 알린 뒤에 생긴다 (편집 결과를 기다림 — ADR-0110)
        for (int i = 0; i < 180 && (fresh().empty() || !app.undoLine().canUndo()); ++i) {
            REQUIRE(app.frame());
        }
        const std::vector<NetEntityId> made = fresh();
        REQUIRE_FALSE(made.empty()); // 그 Prefab 이 장면 칸을 누른 자리에 생겼다
        REQUIRE(app.undoLine().canUndo());
        const std::string placeLabel = app.undoLine().nextUndo()->label;
        // 사람처럼 Ctrl 을 누른 채 Z — 누르기 · 떼기는 다른 frame (게임 입력의 editor.undo 는 눌린 Ctrl 키를 본다)
        injectAll({KeyDown{Key::LeftCtrl, 0, Modifiers{}, false}});
        injectAll({key(Key::Z, Modifiers::kCtrl)});
        injectAll({KeyUp{Key::Z, 0, Modifiers{Modifiers::kCtrl}}, KeyUp{Key::LeftCtrl, 0, Modifiers{}}});
        const auto stillThere = [&] {
            const std::vector<NetEntityId> now = idsOf();
            return std::ranges::count_if(made, [&](NetEntityId id) { return std::ranges::binary_search(now, id); });
        };
        for (int i = 0; i < 180 && (stillThere() > 0 || app.undoLine().pending()); ++i) {
            REQUIRE(app.frame()); // 되돌리기도 서버의 결과를 기다린다
        }
        CHECK(stillThere() == 0);
        REQUIRE(app.undoLine().canRedo()); // 되돌린 것 — 배치는 다시 하기 줄로
        CHECK(app.undoLine().nextRedo()->label == placeLabel);
        injectAll(click(paneCenter(d, kTools, tp.toolHandle(0))));
        REQUIRE(app.frame());
        CHECK(app.editor().tool() == editor::Tool::Select);
        CHECK(tp.title() == "툴: 선택 (1)");

        // 콘텐츠 (ADR-0182) — 장면 옆 탭, Prefab 폼으로 eco.rabbit 을 고쳐 적용 (검사 → Editor::editContent → 서버 오버레이) · 팩 값으로
        editor::gui::ContentPanel& cp = ws->content();
        const content::ContentDatabase* cdb = eh.content();
        REQUIRE(cdb != nullptr);
        const auto rabbitPrefab = [&]() -> const content::Prefab* { return eh.content()->findPrefab("eco.rabbit"); };
        REQUIRE(rabbitPrefab() != nullptr);
        const bool overlayBefore = rabbitPrefab()->overlay;
        REQUIRE_FALSE(overlayBefore);
        injectAll(click(center(tabOf(d, kContent).bounds, d.scale())));
        REQUIRE(groupOf(d, kContent).active == kContent);
        CHECK(cp.view().available);
        CHECK(cp.view().editable);
        CHECK(cp.kind() == content::ContentKind::Prefab);
        injectAll(click(paneCenter(d, kContent, cp.filterHandle())));
        injectAll(typed(U"eco.rabbit"));
        usize rabbitItem = cp.items().size();
        for (usize i = 0; i < cp.items().size(); ++i) {
            if (!cp.items()[i].header && cp.items()[i].text == "eco.rabbit") {
                rabbitItem = i;
            }
        }
        REQUIRE(rabbitItem < cp.items().size());
        const auto contentAt = [&](gui::ComponentHandle listHandle, std::optional<gui::LayoutRect> r) {
            REQUIRE(r);
            const gui::DockGroupBox g = groupOf(d, kContent);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kContent)->lastLayout()->boxes()) {
                if (b.component == listHandle) {
                    list = b.bounds;
                }
            }
            return center({g.content.x + list.x + r->x, g.content.y + list.y + r->y, r->width, r->height}, d.scale());
        };
        injectAll(click(contentAt(cp.itemListHandle(), cp.itemBounds(rabbitItem))));
        REQUIRE(app.frame());
        REQUIRE(cp.selected() == "eco.rabbit");
        REQUIRE(cp.formMode());
        REQUIRE_FALSE(cp.text().empty());
        // 고칠 필드 — 첫 섹션의 첫 수 필드 (줄을 누르고 ↓ 로 — 고르면 보이게 스크롤)
        usize fieldRow = cp.rows().size();
        for (usize i = 0; i < cp.rows().size(); ++i) {
            const auto& r = cp.rows()[i];
            if (r.kind == editor::gui::ContentPanel::Row::Kind::Field && r.editable && r.component == "core.movement" &&
                r.name == "maxSpeed") {
                fieldRow = i;
            }
        }
        REQUIRE(fieldRow < cp.rows().size());
        injectAll(click(contentAt(cp.rowListHandle(), cp.rowBounds(0))));
        while (cp.selectedRow() != fieldRow) {
            injectAll({key(Key::Down)});
        }
        injectAll(click(paneCenter(d, kContent, cp.valueHandle())));
        injectAll({key(Key::A, Modifiers::kCtrl)});
        injectAll(typed(U"7.25"));
        injectAll({key(Key::Enter)});
        REQUIRE(cp.dirty());
        injectAll(click(paneCenter(d, kContent, cp.applyHandle())));
        for (int i = 0; i < 120 && (!rabbitPrefab()->overlay || cp.dirty()); ++i) {
            REQUIRE(app.frame());
        }
        CHECK(rabbitPrefab()->overlay);
        CHECK_FALSE(cp.dirty());
        CHECK(rabbitPrefab()->raw["components"]["core.movement"]["maxSpeed"].get<f64>() == doctest::Approx(7.25));
        CHECK(std::ranges::any_of(cp.issues(), [](const auto& i) { return i.text.starts_with("보냈습니다"); }));
        // 팩 값으로 — 오버레이에서 뺀다
        injectAll(click(paneCenter(d, kContent, cp.revertHandle())));
        for (int i = 0; i < 120 && rabbitPrefab()->overlay; ++i) {
            REQUIRE(app.frame());
        }
        CHECK_FALSE(rabbitPrefab()->overlay);
        injectAll(click(center(tabOf(d, kScene).bounds, d.scale())));
        REQUIRE(groupOf(d, kScene).active == kScene);

        // 실행 · 접속자 (ADR-0183) — 패널의 일시정지 · 격자가 진단 창과 같은 길로 (세션 · 오버레이), 접속자에 나
        editor::gui::SimulationPanel& sim = ws->simulation();
        injectAll(click(center(tabOf(d, kSimulation).bounds, d.scale())));
        REQUIRE(groupOf(d, kSimulation).active == kSimulation);
        CHECK(sim.model().available);
        CHECK(sim.model().headline.starts_with(ns->info().name));
        const bool pausedBefore = ns->info().paused;
        injectAll(click(paneCenter(d, kSimulation, sim.pauseHandle())));
        for (int i = 0; i < 60 && ns->info().paused == pausedBefore; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(ns->info().paused != pausedBefore);
        REQUIRE(app.frame());
        CHECK(sim.model().paused == ns->info().paused);
        injectAll(click(paneCenter(d, kSimulation, sim.pauseHandle()))); // 되돌린다
        for (int i = 0; i < 60 && ns->info().paused != pausedBefore; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(ns->info().paused == pausedBefore);
        const bool gridBefore = sim.model().grid;
        injectAll(click(paneCenter(d, kSimulation, sim.gridHandle())));
        REQUIRE(app.frame());
        CHECK(sim.model().grid != gridBefore);
        editor::gui::PlayersPanel& pl = ws->players();
        injectAll(click(center(tabOf(d, kPlayers).bounds, d.scale())));
        REQUIRE(groupOf(d, kPlayers).active == kPlayers);
        CHECK(pl.model().available);
        REQUIRE(pl.model().players.size() == 1);
        CHECK(pl.model().players[0].self);
        CHECK(pl.model().players[0].who.ends_with("(나)"));
        CHECK(pl.model().myRole == 4); // 로컬 서버 기본 역할 owner

        // 스크립트 프로파일 (ADR-0184) — "스크립트 프로파일" 창과 같은 원천 (엔진 시스템 표는 스크립트가 없어도 서버가 보낸다)
        editor::gui::ScriptProfilePanel& prof = ws->profile();
        injectAll(click(center(tabOf(d, kProfile).bounds, d.scale())));
        REQUIRE(groupOf(d, kProfile).active == kProfile);
        CHECK(prof.model().available == ns->scriptProfile().has_value());
        const auto profileHasEngine = [&] {
            return std::ranges::any_of(prof.model().lines, [](const editor::gui::ProfileLine& l) {
                return l.kind == editor::gui::ProfileLine::Kind::Section && !l.cells.empty() && l.cells.front().starts_with("엔진 시스템");
            });
        };
        for (int i = 0; i < 180 && !profileHasEngine(); ++i) {
            REQUIRE(app.frame());
        }
        const auto sessionProfile = ns->scriptProfile();
        REQUIRE(sessionProfile.has_value());
        REQUIRE_FALSE(sessionProfile->engine.empty());
        CHECK(profileHasEngine());

        // 월드 (ADR-0185) — 패널로 테스트 플레이 → 서버가 테스트 플레이 상태 → 멈추기 (되돌리기) → 보통 (R4-06)
        editor::gui::WorldPanel& wpanel = ws->world();
        injectAll(click(center(tabOf(d, kWorld).bounds, d.scale())));
        REQUIRE(groupOf(d, kWorld).active == kWorld);
        REQUIRE(wpanel.model().available);
        CHECK(wpanel.model().canChange);
        CHECK(wpanel.model().mode == 0);
        const auto worldMode = [&] { return ns->worldOps() ? ns->worldOps()->mode : u8{255}; };
        injectAll(click(paneCenter(d, kWorld, wpanel.testHandle())));
        for (int i = 0; i < 3000 && worldMode() != 3; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(worldMode() == 3);
        REQUIRE(app.frame());
        CHECK(wpanel.status().starts_with("테스트 플레이"));
        // 장면 칸의 모드 띠 (ADR-0193) — ImGui 셸의 modeBand 와 같은 글 · 테스트 플레이는 강조 (테두리)
        CHECK(ws->scene().mode() == "Game — 테스트 플레이");
        CHECK(ws->scene().live());
        injectAll(click(paneCenter(d, kWorld, wpanel.testHandle())));
        for (int i = 0; i < 3000 && worldMode() != 0; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(worldMode() == 0);
        REQUIRE(app.frame());
        CHECK(ws->scene().mode() == "Scene — 편집");
        CHECK_FALSE(ws->scene().live());

        // 게임 (ADR-0186) — 세션의 행동 (ecosystem 팩 — eco.feed · eco.trap) 을 패널로 쥐고 놓는다 (장면 클릭이 쓰는 같은 상태)
        editor::gui::GamePanel& gpanel = ws->game();
        injectAll(click(center(tabOf(d, kGame).bounds, d.scale())));
        REQUIRE(groupOf(d, kGame).active == kGame);
        CHECK(gpanel.model().available == ns->game().has_value());
        REQUIRE(gpanel.model().actionsAvailable);
        REQUIRE_FALSE(gpanel.model().actions.empty());
        CHECK(gpanel.model().canAct);
        const std::string firstAction = gpanel.model().actions.front().id;
        const auto gameRowAt = [&](usize row) {
            const gui::DockGroupBox grp = groupOf(d, kGame);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : d.paneHost(kGame)->lastLayout()->boxes()) {
                if (b.component == gpanel.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto r = gpanel.rowBounds(row);
            REQUIRE(r);
            return center({grp.content.x + list.x + r->x, grp.content.y + list.y + r->y, r->width, r->height}, d.scale());
        };
        injectAll(click(gameRowAt(0)));
        CHECK(app.actionPanel().armed == firstAction);
        REQUIRE(app.frame());
        CHECK(gpanel.model().armed == firstAction);
        injectAll(click(gameRowAt(0)));
        CHECK(app.actionPanel().armed.empty());

        // 입력 나누기 (ADR-0187) — 장면에서 누른 채 패널 위로 끌어도 게임이 마우스를 잃지 않는다, 놓으면 자리대로
        const Vec2 sceneAt = center(groupOf(d, kScene).content, d.scale());
        const Vec2 panelAt = center(groupOf(d, kGame).content, d.scale());
        injectAll({MouseMove{sceneAt, {}}, MouseButtonDown{MouseButton::Left, sceneAt, 1}});
        REQUIRE(app.frame());
        injectAll({MouseMove{panelAt, {}}});
        REQUIRE(app.frame());
        CHECK_FALSE(app.input().downstream().mouseCaptured); // 누른 자리 (장면) 의 주인 = 게임
        injectAll({MouseButtonUp{MouseButton::Left, panelAt}});
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        CHECK(app.input().downstream().mouseCaptured); // 놓은 뒤 패널 위 = 작업 공간
        // 패널을 누르면 키는 작업 공간, Esc 로 장면에 돌려주면 게임 키
        injectAll(click(gameRowAt(0)));
        injectAll(click(gameRowAt(0))); // 쥐고 놓기 (그대로)
        REQUIRE(app.frame());
        CHECK(app.input().downstream().keyboardCaptured);
        injectAll({key(Key::Escape)});
        REQUIRE(app.frame());
        CHECK(ws->dock().focusedPane() == kScene);
        CHECK_FALSE(app.input().downstream().keyboardCaptured);

        // 정보의 "홈" — 예전 ImGui 셸 (기존 UI 로) 은 지웠다 (UI-R10-01, ADR-0287): 작업 공간이 남는다
        for (const PlatformEvent& e : click(center(tabOf(d, kInfo).bounds, d.scale()))) {
            window.inject(e);
        }
        REQUIRE(app.frame());
        for (const PlatformEvent& e : click(paneCenter(d, kInfo, ws->info().homeHandle()))) {
            window.inject(e);
        }
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        CHECK(app.guiWorldActive());
        CHECK(app.graphicsUiWorkspace() == ws);
        // 작업 공간 켜고 끄기 명령도 없다 — 작업 공간이 유일한 셸
        CHECK(app.commands().run("view.graphicsui-workspace") != editor::services::RunResult::Ran);
    }

    TEST_CASE("app (--ui graphicsui, 헤드리스): 홈 → 작업 공간 → 단축키 패널이 기존 명령을 실행 → 홈으로") {
        namespace fs = std::filesystem;
        const fs::path root = fs::temp_directory_path() / std::format("sbx_gui_workspace_{}", std::random_device{}());
        ecs::ComponentCatalog catalog;
        REQUIRE(comp::registerCoreComponents(catalog).has_value());
        editor::services::ProjectService projects(catalog, SemVer{0, 8, 0, {}, {}}, SBX_CONTENT_DIR,
                                                  root / "studio.json", SBX_ASSETS_DIR, SBX_SAMPLES_DIR);
        HeadlessWindow window(WindowDesc{.width = 1280, .height = 720});
        appshell::GuiWindowHost gui(window, appshell::GameLayer{}); // 헤드리스 창 frame (ADR-0288)
        NullAudioBackend audio;
        audio.init({});
        AppConfig cfg;
        cfg.fixedDt = 1.0 / 60.0;
        cfg.ui = &gui;
        cfg.projects = &projects;
        auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
        REQUIRE(map.has_value());
        Application app(window, std::move(*map), audio, cfg);
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        const auto inject = [&](const std::vector<PlatformEvent>& events) {
            for (const PlatformEvent& e : events) {
                window.inject(e);
            }
            REQUIRE(app.frame());
        };
        CHECK(app.graphicsUiWorkspace() == nullptr);
        // 홈의 "작업 공간" 단추
        const uihost::UiHost& home = *app.graphicsUiHost();
        const auto wsButton = app.graphicsUiHome()->handleOf(StudioHomeScreen::Part::Workspace);
        REQUIRE(wsButton);
        gui::LayoutRect r{};
        for (const gui::LayoutBox& b : home.lastLayout()->boxes()) {
            if (b.component == *wsButton) {
                r = b.bounds;
            }
        }
        inject(click(center(r, home.scale())));
        REQUIRE(app.frame());
        StudioWorkspace* ws = app.graphicsUiWorkspace();
        REQUIRE(ws != nullptr);
        REQUIRE(ws->dock().lastFrame() != nullptr);
        CHECK(ws->dock().lastFrame()->groups.size() == 4);
        CHECK(ws->shortcuts().listedCount() == app.commands().commands().size()); // 같은 명령 표
        CHECK_FALSE(ws->build().model().available); // 홈 — 프로젝트가 없어 검사 · 빌드를 끈다
        CHECK_FALSE(ws->test().model().available);
        REQUIRE(ws->dock().layout().select(kStats)); // 통계 탭이 보이면 (UI-R3-12)
        REQUIRE(app.frame());
        CHECK_FALSE(ws->stats().model().frameMs.empty()); // 통계는 홈에서도 (프레임 시간 · 디바이스)

        // 단축키 패널에서 테마 명령을 찾아 Enter — 보기 › 테마 와 같은 명령 (다음 셸 단계가 적용)
        CHECK(app.studioTheme() == editor::theme::Theme::Dark);
        inject(click(center(tabOf(ws->dock(), kShortcuts).bounds, ws->dock().scale())));
        inject(click(paneCenter(ws->dock(), kShortcuts, ws->shortcuts().searchHandle())));
        CHECK(ws->dock().textFocused());
        REQUIRE(app.commands().find("view.theme-light") != nullptr);
        inject(typed(U"view.theme-light"));
        CHECK(ws->shortcuts().listedCount() == 1);
        inject({key(Key::Enter)});
        REQUIRE(app.frame());
        CHECK(app.studioTheme() == editor::theme::Theme::Light);
        REQUIRE(app.frame());
        CHECK(ws->info().homeHandle() != gui::ComponentHandle{}); // 테마가 바뀌어도 작업 공간은 그대로 (색만)

        // 명령 팔레트 (UI-R2-08) — studio.palette (Ctrl+Shift+P) 는 작업 공간이 열려 있으면 그 떠 있는 팔레트 (같은 명령 표)
        REQUIRE(ws->palette() == nullptr);
        REQUIRE(app.commands().run("studio.palette") == editor::services::RunResult::Ran);
        REQUIRE(app.frame());
        editor::gui::CommandPalette* pal = ws->palette();
        REQUIRE(pal != nullptr);
        CHECK(pal->results().size() == app.commands().commands().size());
        CHECK(ws->dock().textFocused()); // 찾기 칸 — 단축키는 쉰다
        inject(typed(U"view.theme-dark"));
        REQUIRE(pal->results().size() == 1);
        inject({key(Key::Enter)});
        inject({KeyUp{Key::Enter, 0, Modifiers{}}});
        REQUIRE(app.frame());
        CHECK(ws->palette() == nullptr); // 고르면 닫힌다
        CHECK(app.studioTheme() == editor::theme::Theme::Dark);
        REQUIRE(app.commands().run("studio.palette") == editor::services::RunResult::Ran);
        REQUIRE(app.frame());
        REQUIRE(ws->palette() != nullptr);
        inject({key(Key::Escape)});
        inject({KeyUp{Key::Escape, 0, Modifiers{}}}); // 뗀다 — 남으면 아래 키 잡기가 Esc 를 누른 채로 본다
        REQUIRE(app.frame());
        CHECK(ws->palette() == nullptr);
        CHECK(app.studioTheme() == editor::theme::Theme::Dark);

        // 키 (ADR-0194) — 패널로 엔진 키 하나를 F8 로 다시 묶는다 (ImGui "키" 창과 같은 KeyBindingEditor · 같은 잡기)
        editor::gui::KeyBindingsPanel& kp = ws->keys();
        inject(click(center(tabOf(ws->dock(), kKeys).bounds, ws->dock().scale())));
        REQUIRE(groupOf(ws->dock(), kKeys).active == kKeys);
        REQUIRE_FALSE(kp.model().rows.empty());
        CHECK_FALSE(kp.model().canSave); // 이 시험은 설정 폴더 (input.json) 가 없다
        usize firstRow = kp.lines().size();
        for (usize i = 0; i < kp.lines().size(); ++i) {
            if (kp.lines()[i].kind == editor::gui::KeyBindingsPanel::Line::Kind::Row) {
                firstRow = i;
                break;
            }
        }
        REQUIRE(firstRow < kp.lines().size());
        const std::string target = kp.model().rows[kp.lines()[firstRow].index].action;
        const auto keyLineAt = [&](usize line) {
            const DockWorkspace& wd = ws->dock();
            const gui::DockGroupBox grp = groupOf(wd, kKeys);
            gui::LayoutRect list{};
            for (const gui::LayoutBox& b : wd.paneHost(kKeys)->lastLayout()->boxes()) {
                if (b.component == kp.listHandle()) {
                    list = b.bounds;
                }
            }
            const auto rb = kp.lineBounds(line);
            REQUIRE(rb);
            return center({grp.content.x + list.x + rb->x, grp.content.y + list.y + rb->y, rb->width, rb->height}, wd.scale());
        };
        const auto rowOf = [&](const std::string& action) {
            for (const editor::gui::KeyBindingRow& row : kp.model().rows) {
                if (row.action == action) {
                    return row;
                }
            }
            return editor::gui::KeyBindingRow{};
        };
        inject(click(keyLineAt(firstRow)));
        REQUIRE(kp.selected() == target);
        inject(click(paneCenter(ws->dock(), kKeys, kp.captureHandle())));
        CHECK(app.keysPanel().capturing == target);
        REQUIRE(app.frame());
        CHECK(kp.model().capturing == target);
        // 바꾸는 중 패널 (작업 공간) 위를 누른 것은 바인딩이 아니다 — ImGui 창의 wantMouse 와 같은 규칙
        inject(click(keyLineAt(firstRow)));
        CHECK(app.keysPanel().capturing == target);
        // 사람처럼 F8 누르고 (다른 frame 에) 떼기 → 그 액션 = F8
        inject({KeyDown{Key::F8, 0, Modifiers{}, false}});
        inject({KeyUp{Key::F8, 0, Modifiers{}}});
        CHECK(app.keysPanel().capturing.empty());
        CHECK(app.keysPanel().status == std::format("{} = F8", target));
        REQUIRE(app.frame());
        CHECK(rowOf(target).keys == "F8");
        CHECK(rowOf(target).changed);
        CHECK(kp.model().dirty);
        // 기본으로 — 패널의 기본 단추
        inject(click(paneCenter(ws->dock(), kKeys, kp.resetHandle())));
        REQUIRE(app.frame());
        CHECK_FALSE(rowOf(target).changed);
        CHECK(rowOf(target).keys != "F8");
        // 바꾸기 → Esc = 취소 (바꾸지 않았다)
        inject(click(paneCenter(ws->dock(), kKeys, kp.captureHandle())));
        REQUIRE(app.keysPanel().capturing == target);
        inject({key(Key::Escape)});
        inject({KeyUp{Key::Escape, 0, Modifiers{}}});
        CHECK(app.keysPanel().capturing.empty());
        CHECK(app.keysPanel().status == std::format("{} — 바꾸지 않았다", target));

        // 홈으로 — 작업 공간은 닫히고 (상태는 남는다) 홈이 다시 그린다
        inject(click(center(tabOf(ws->dock(), kInfo).bounds, ws->dock().scale())));
        inject(click(paneCenter(ws->dock(), kInfo, ws->info().homeHandle())));
        REQUIRE(app.frame());
        CHECK(app.graphicsUiWorkspace() == nullptr);
        CHECK(app.graphicsUiHomeActive());
        std::error_code ec;
        fs::remove_all(root, ec);
    }
}
