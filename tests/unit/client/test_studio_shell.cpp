// Studio 셸 (v0.8 UI-1 — apps/client/studio/StudioShell, ADR-0118): 헤드리스 앱 (로컬 서버 + ImGui) 에서 — 저장된
// 배치가 없으면 scene 프리셋으로 도킹 (목록 왼쪽 · 인스펙터 오른쪽 · 가운데 노드는 비어 통과), 개발자 창 (통계 ·
// 시뮬레이션) 은 기본 숨김 · 보기 메뉴 값으로 나타남, 프리셋 바꾸기 (play 는 목록을 도킹하지 않는다), F1 은 셸까지
// 숨긴다. 이름 · 모드 줄
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <random>

#include <imgui.h>
#include <imgui_internal.h>

#include "apps/client/Application.hpp"
#include "apps/client/DefaultInput.hpp"
#include "apps/client/NetworkSession.hpp"
#include "apps/client/studio/StudioHome.hpp"
#include "apps/client/studio/StudioShell.hpp"
#include "apps/client/ui/ImGuiLayer.hpp"
#include "core/components/RegisterCoreComponents.hpp"
#include "core/ecs/ComponentCatalog.hpp"
#include "editor/services/StudioSettings.hpp"
#include "editor/ui/StudioTheme.hpp"
#include "platform/audio/NullAudioBackend.hpp"
#include "platform/common/HeadlessWindow.hpp"
#include "render/asset/MaterialLibrary.hpp"

using namespace sbx;
using namespace sbx::client;
using namespace sbx::platform;

namespace {

namespace fs = std::filesystem;

constexpr f64 kDt = 1.0 / 30.0;

bool active(const char* name) {
    const ImGuiWindow* w = ImGui::FindWindowByName(name);
    return w != nullptr && w->WasActive;
}

ImGuiID dockOf(const char* name) {
    const ImGuiWindow* w = ImGui::FindWindowByName(name);
    return w != nullptr ? w->DockId : 0;
}

} // namespace

TEST_SUITE("client") {
    TEST_CASE("studio shell (v0.8 UI-1): 이름 · 프리셋 · 모드 줄") {
        CHECK(isPresetLayout("default"));
        CHECK(isPresetLayout("scene"));
        CHECK(isPresetLayout("scripting"));
        CHECK(isPresetLayout("play"));
        CHECK_FALSE(isPresetLayout("mine"));
        CHECK(presetFor("default") == "scene");
        CHECK(presetFor("mine") == "scene");
        CHECK(presetFor("play") == "play");
        // 배치가 켜는 창 (v0.13 ST-08-2 — Creator 기본은 적은 창)
        const ShellView scene = presetView("scene");
        CHECK(scene == ShellView{});
        CHECK(scene.hierarchy);
        CHECK(scene.inspector);
        CHECK(scene.console);
        CHECK(scene.project); // v0.13 ST-08-3 — 프로젝트 창 (에셋 창은 보기 메뉴로)
        CHECK_FALSE(scene.assets);
        CHECK_FALSE(scene.build);
        CHECK_FALSE(scene.test);
        CHECK_FALSE(scene.world);
        CHECK_FALSE(scene.game);
        CHECK_FALSE(scene.content);
        CHECK(presetView("scripting").content);
        CHECK(presetView("scripting").debugger);
        CHECK(presetView("play").game);
        CHECK_FALSE(presetView("play").hierarchy);
        CHECK(presetView("mine") == scene);
        // studio.json "windows" 왕복 — 모르는 이름은 무시, 목록에 없는 창은 끈다
        CHECK(openWindowNames(scene) == std::vector<std::string>{"hierarchy", "inspector", "tools", "console", "project"});
        ShellView v = presetView("play");
        applyWindowNames(v, openWindowNames(scene));
        CHECK(v == scene);
        applyWindowNames(v, {"build", "nope"});
        CHECK(v.build);
        CHECK_FALSE(v.hierarchy);
        CHECK(openWindowNames(v) == std::vector<std::string>{"build"});
        applyWindowNames(v, {});
        CHECK(openWindowNames(v).empty());
        CHECK(workspaceModeName(WorkspaceMode::Edit).find("Scene") != std::string_view::npos);
        CHECK(workspaceModeName(WorkspaceMode::TestPlay).find("Game") != std::string_view::npos);
        // 토큰: 상태 색은 서로 다르다 (색만으로 뜻을 전하지 않지만 구분은 된다)
        const auto& t = editor::theme::tokens();
        CHECK(t.accent.x != t.error.x);
        CHECK(editor::theme::space(editor::theme::Space::Md, 2.f) == doctest::Approx(24.f));
        CHECK(editor::theme::space(editor::theme::Space::Md, 1.f, editor::theme::Density::Compact) ==
              doctest::Approx(9.f));
    }

    TEST_CASE("app (local server + ImGui 헤드리스, v0.8 UI-1): 셸 — scene 프리셋 도킹 · 가운데 통과 · 개발자 창 숨김 · "
              "프리셋 바꾸기 · F1") {
        render::MaterialLibrary mats;
        NetworkSessionDesc nd;
        nd.world = "ecosystem_small";
        nd.contentRoot = SBX_CONTENT_DIR;
        nd.inlineServer = true;
        auto session = NetworkSession::create(nd, mats);
        REQUIRE_MESSAGE(session.has_value(), session.error().describe());
        auto ns = std::move(*session);
        HeadlessWindow window;
        ImGuiLayer imgui(window);
        NullAudioBackend audio;
        audio.init({});
        AppConfig cfg;
        cfg.world = ns.get();
        cfg.fixedDt = kDt;
        cfg.ui = &imgui;
        cfg.engineVersion = "0.8.0";
        cfg.studioTitle = true; // v0.8 UI-3
        // 켜진 창 저장 (v0.13 ST-08-2) — studio.json "windows"
        const fs::path settingsDir = fs::temp_directory_path() / std::format("sbx_shell_{}", std::random_device{}());
        fs::create_directories(settingsDir);
        cfg.studioSettingsFile = settingsDir / "studio.json";
        auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
        REQUIRE(map.has_value());
        Application app(window, std::move(*map), audio, cfg);
        for (int i = 0; i < 200 && app.state() != AppState::InWorld; ++i) {
            REQUIRE(app.frame());
        }
        REQUIRE(app.state() == AppState::InWorld);
        REQUIRE(app.frame());
        REQUIRE(app.frame());

        // 기본: 저장된 배치가 없다 → scene 프리셋. 제작 창은 도크에, 가운데 노드는 비었다 (월드 그림 · 게임 입력)
        const ImGuiID dock = app.shell().dockId;
        REQUIRE(dock != 0);
        const ImGuiDockNode* central = ImGui::DockBuilderGetCentralNode(dock);
        REQUIRE(central != nullptr);
        CHECK(central->Windows.empty());
        CHECK(active("목록"));
        CHECK(active("인스펙터"));
        CHECK(dockOf("목록") != 0);
        CHECK(dockOf("인스펙터") != 0);
        CHECK(dockOf("목록") != dockOf("인스펙터"));
        CHECK_FALSE(app.shell().pendingPreset.has_value());
        // 콘솔 (v0.8 UI-3) — 아래 도크, 창 제목은 Studio (진단 줄이 아니다)
        CHECK(active("콘솔"));
        CHECK(dockOf("콘솔") != 0);
        for (int i = 0; i < 8; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(window.title().find("— Genesyra Studio") != std::string::npos);
        CHECK(window.title().find(" | ") == std::string::npos);
        // 개발자 창은 숨김 (지우지 않았다 — 보기 › 개발자 창)
        CHECK_FALSE(active("통계"));
        CHECK_FALSE(active("시뮬레이션"));
        CHECK_FALSE(active("네트워크"));
        app.shell().developerPanels = true;
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        CHECK(active("통계"));
        CHECK(active("시뮬레이션"));
        for (int i = 0; i < 8; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(window.title().starts_with("Genesyra — InWorld")); // 개발자 창이면 진단 줄
        app.shell().developerPanels = false;
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        CHECK_FALSE(active("통계"));

        // Creator 기본 창 (v0.13 ST-08-2) — 빌드 · 테스트 · 월드 · 게임은 닫혀 있다 (보기 메뉴 · 배치로)
        CHECK(app.shell().view.project); // 프로젝트 창은 프로젝트가 있을 때만 그린다 (이 월드는 프로젝트가 아니다)
        CHECK_FALSE(active("빌드"));
        CHECK_FALSE(active("테스트"));
        CHECK_FALSE(active("###world"));
        // 기본 그대로면 "windows" 를 쓰지 않는다 (개발자 창 켜기 · 끄기는 위에서 다른 키를 썼다)
        CHECK_FALSE(editor::services::loadStudioSettings(cfg.studioSettingsFile).settings.windows.has_value());

        // 보기 메뉴의 창 끄기 (창의 X 와 같은 칸) — studio.json 에 남는다
        app.shell().view.inspector = false;
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        CHECK_FALSE(active("인스펙터"));
        {
            const auto saved = editor::services::loadStudioSettings(cfg.studioSettingsFile);
            REQUIRE(saved.settings.windows.has_value());
            CHECK(std::ranges::find(*saved.settings.windows, "inspector") == saved.settings.windows->end());
            CHECK(std::ranges::find(*saved.settings.windows, "hierarchy") != saved.settings.windows->end());
        }
        app.shell().view.inspector = true;

        // play 프리셋: 게임 · 월드 창을 켜고 목록 · 인스펙터는 닫는다 (v0.13 ST-08-2)
        app.shell().pendingPreset = std::string("play");
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        CHECK_FALSE(app.shell().view.hierarchy);
        CHECK(app.shell().view.world);
        CHECK_FALSE(active("목록"));
        CHECK(active("###world"));
        // scene 으로 되돌리면 다시 기본 창 · 도킹
        app.shell().pendingPreset = std::string("scene");
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        CHECK(app.shell().view == presetView("scene"));
        CHECK(active("목록"));
        CHECK(dockOf("목록") != 0);

        // 명령 팔레트 · 테마 · 툴 명령 (v0.8 ST-06-2) — 표 하나, 충돌 없음, 명령은 툴바 · 메뉴와 같은 길
        CHECK(app.commands().conflicts().empty());
        for (const char* id : {"studio.palette", "studio.shortcuts", "world.save", "world.play", "edit.undo",
                               "tool.erase", "view.layout-play", "view.theme-light", "view.theme-high-contrast"}) {
            CAPTURE(id);
            CHECK(app.commands().find(id) != nullptr);
        }
        CHECK(app.commands().find("tool.move")->keyHint == "2");
        CHECK(app.commands().find("tool.move")->shortcut.empty()); // 행동 표의 키 — 보이기만
        REQUIRE(app.commands().run("studio.palette") == editor::services::RunResult::Ran);
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        CHECK(app.palette().open);
        CHECK(active("명령 팔레트"));
        REQUIRE(app.frame()); // 포커스 → 입력 칸 활성 → io.WantTextInput 은 프레임마다 한 걸음씩
        CHECK(app.palette().open);
        CHECK(ImGui::GetIO().WantTextInput); // 입력 칸에 포커스 — 단축키 · 게임 입력은 쉰다
        // Esc 로 닫는다
        window.inject(KeyDown{Key::Escape, 0, {}, false});
        REQUIRE(app.frame());
        window.inject(KeyUp{Key::Escape, 0, {}});
        REQUIRE(app.frame());
        CHECK_FALSE(app.palette().open);
        // 키로 — Ctrl+Shift+P (명령 표의 단축키를 ImGui 프레임 안에서 실행). macOS 는 ImGui (ConfigMacOSXBehaviors) 가 Cmd 를
        // Ctrl 로 바꿔 읽는다 — 팔레트는 Cmd+Shift+P (물리 Ctrl 은 Super)
#if defined(__APPLE__)
        constexpr Key kPrimary = Key::LeftSuper;
        constexpr u8 kPrimaryMod = Modifiers::kSuper;
#else
        constexpr Key kPrimary = Key::LeftCtrl;
        constexpr u8 kPrimaryMod = Modifiers::kCtrl;
#endif
        window.inject(KeyDown{kPrimary, 0, {}, false});
        window.inject(KeyDown{Key::LeftShift, 0, {}, false});
        REQUIRE(app.frame());
        window.inject(KeyDown{Key::P, 0, {static_cast<u8>(kPrimaryMod | Modifiers::kShift)}, false});
        REQUIRE(app.frame());
        window.inject(KeyUp{Key::P, 0, {}});
        window.inject(KeyUp{Key::LeftShift, 0, {}});
        window.inject(KeyUp{kPrimary, 0, {}});
        REQUIRE(app.frame());
        CHECK(app.palette().open);
        window.inject(KeyDown{Key::Escape, 0, {}, false});
        REQUIRE(app.frame());
        window.inject(KeyUp{Key::Escape, 0, {}});
        REQUIRE(app.frame());
        CHECK_FALSE(app.palette().open);
        REQUIRE(app.commands().run("tool.erase") == editor::services::RunResult::Ran);
        REQUIRE(app.frame());
        CHECK(app.editor().tool() == editor::Tool::Erase);
        REQUIRE(app.commands().run("tool.select") == editor::services::RunResult::Ran);
        REQUIRE(app.frame());
        CHECK(app.editor().tool() == editor::Tool::Select);
        REQUIRE(app.commands().run("view.theme-light") == editor::services::RunResult::Ran);
        REQUIRE(app.frame());
        CHECK(app.shell().theme == editor::theme::Theme::Light);
        CHECK(ImGui::GetStyle().Colors[ImGuiCol_Text].x ==
              doctest::Approx(editor::theme::tokensOf(editor::theme::Theme::Light).text.x));
        REQUIRE(app.commands().run("view.theme-dark") == editor::services::RunResult::Ran);
        REQUIRE(app.frame());
        CHECK(app.shell().theme == editor::theme::Theme::Dark);
        REQUIRE(app.commands().run("studio.shortcuts") == editor::services::RunResult::Ran);
        REQUIRE(app.frame());
        CHECK(app.shortcutsOpen());

        // F1 — 셸 · 창 모두 숨김 (게임 화면)
        window.inject(KeyDown{Key::F1, 0, {}, false});
        window.inject(KeyUp{Key::F1, 0, {}});
        REQUIRE(app.frame());
        REQUIRE(app.frame());
        CHECK_FALSE(active("목록"));
        CHECK_FALSE(active("##studio-toolbar"));
        std::error_code ec;
        fs::remove_all(settingsDir, ec);
    }

    TEST_CASE("studio home (v0.8 UI-2): 검색 · 위치 · gameId 제안 · 시각 · 만들기 조건") {
        using editor::services::RecentProject;
        const std::vector<RecentProject> recent{
            {fs::path("D:/Games/Omok"), "오목", "me.omok", false, "0.1.0", ""},
            {fs::path("D:/Work/Arena"), "Arena", "studio.arena", false, "1.2.0", ""}};
        CHECK(filterRecent(recent, "").size() == 2);
        CHECK(filterRecent(recent, "ARENA") == std::vector<usize>{1});
        CHECK(filterRecent(recent, "me.om") == std::vector<usize>{0});
        CHECK(filterRecent(recent, "오목") == std::vector<usize>{0});
        CHECK(filterRecent(recent, "Games") == std::vector<usize>{0}); // 경로
        CHECK(filterRecent(recent, "zzz").empty());

        CHECK(suggestGameId("My Game!") == "me.my_game");
        CHECK(suggestGameId("오목") == "me.game");
        CHECK(suggestGameId("") == "me.game");
        CHECK(displayTime("2026-11-10T09:12:03Z") == "2026-11-10 09:12 (UTC)");
        CHECK(displayTime("어제") == "어제");

        // 위치: 가장 최근의 부모 / 이름 (영숫자만), 비어 있지 않은 폴더면 -2
        const fs::path root = fs::temp_directory_path() / std::format("sbx_suggest_{}", std::random_device{}());
        fs::create_directories(root / "Last");
        const std::vector<RecentProject> mine{{root / "Last", "Last", "me.last", false, "", ""}};
        CHECK(suggestProjectDir(mine, "My Game!") == root / "MyGame");
        fs::create_directories(root / "MyGame");
        CHECK(suggestProjectDir(mine, "My Game!") == root / "MyGame"); // 빈 폴더는 그대로
        std::ofstream(root / "MyGame" / "x.txt") << "x";
        CHECK(suggestProjectDir(mine, "My Game!") == root / "MyGame-2");
        CHECK(suggestProjectDir(mine, "오목").filename() == "project");
        std::error_code ec;
        fs::remove_all(root, ec);

        StudioHomeState st;
        std::snprintf(st.newDir.data(), st.newDir.size(), "%s", "D:/Games/New");
        std::snprintf(st.newGameId.data(), st.newGameId.size(), "%s", "Bad Id");
        CHECK_FALSE(canCreate(st)); // gameId 꼴이 아니면 만들기 단추가 꺼진다
        std::snprintf(st.newGameId.data(), st.newGameId.size(), "%s", "me.new");
        CHECK(canCreate(st));
    }

    TEST_CASE("app (ImGui 헤드리스, v0.8 UI-2): 홈 — 창 전체 · 최근 카드 · 개발자 창 없음") {
        namespace fs = std::filesystem;
        const fs::path root = fs::temp_directory_path() / std::format("sbx_home_app_{}", std::random_device{}());
        ecs::ComponentCatalog catalog;
        REQUIRE(comp::registerCoreComponents(catalog).has_value());
        editor::services::ProjectService projects(catalog, SemVer{0, 8, 0, {}, {}}, SBX_CONTENT_DIR,
                                                  root / "studio.json", SBX_ASSETS_DIR, SBX_SAMPLES_DIR);
        REQUIRE(projects.create({root / "Home", "studio.home", "", "empty"}).has_value());
        HeadlessWindow window;
        ImGuiLayer imgui(window);
        NullAudioBackend audio;
        audio.init({});
        AppConfig cfg;
        cfg.fixedDt = kDt;
        cfg.ui = &imgui;
        cfg.projects = &projects;
        cfg.engineVersion = "0.8.0";
        auto map = ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
        REQUIRE(map.has_value());
        Application app(window, std::move(*map), audio, cfg);
        for (int i = 0; i < 4; ++i) {
            REQUIRE(app.frame());
        }
        CHECK(app.state() == AppState::MainMenu);
        const ImGuiWindow* home = ImGui::FindWindowByName("Genesyra Studio");
        REQUIRE(home != nullptr);
        CHECK(home->WasActive);
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        CHECK(home->Size.x == doctest::Approx(vp->WorkSize.x)); // 창 전체
        CHECK_FALSE(active("시뮬레이션"));                      // 진단 창은 개발자 창일 때만
        CHECK_FALSE(active("##studio-toolbar"));                // 셸은 월드 안에서만
        std::error_code ec;
        fs::remove_all(root, ec);
    }
}
