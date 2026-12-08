// Studio 셸 (v0.8 UI-1 — apps/client/studio/StudioShell, ADR-0118): 이름 · 프리셋 · 켜진 창 · 모드 줄 · 토큰, 홈의 규칙.
// 그리기 (도킹 · 메뉴) 는 GraphicsUI 작업 공간의 시험 (tests/unit/editor/test_gui_*) — 예전 ImGui 셸 시험은 지웠다 (UI-R10-01, ADR-0287)
#include <doctest/doctest.h>

#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <random>

#include "apps/client/studio/StudioHome.hpp"
#include "apps/client/studio/StudioShell.hpp"
#include "theme/DesignTokens.hpp"

using namespace sbx;
using namespace sbx::client;

namespace {

namespace fs = std::filesystem;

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
        const auto& t = theme::studioColors(theme::Theme::Dark);
        CHECK(t.accent != t.error);
        CHECK(theme::themeFromName(theme::themeName(theme::Theme::Light)) == theme::Theme::Light);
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
}
