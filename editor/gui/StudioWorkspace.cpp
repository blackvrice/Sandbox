#include "editor/gui/StudioWorkspace.hpp"

#include <algorithm>
#include <format>
#include <utility>
#include <vector>

#include "editor/services/LayoutService.hpp"

namespace sbx::editor::gui {

// 배치 바이트 상한 — 저장 서비스 (GraphicsUI 를 모른다) 와 같은 값
static_assert(services::LayoutService::kMaxDockBytes == gui::dock_layout_byte_limit);

Expected<std::unique_ptr<StudioWorkspace>> StudioWorkspace::create(const uihost::ITextMeasure& text,
                                                                   const services::CommandService& commands,
                                                                   std::string engineVersion) {
    std::unique_ptr<StudioWorkspace> ws(new StudioWorkspace());
    ws->m_commands = &commands;
    auto info = std::make_unique<InfoPanel>(*ws->m_ctx, std::move(engineVersion));
    auto shortcuts = std::make_unique<ShortcutPanel>(*ws->m_ctx, commands);
    auto console = std::make_unique<ConsolePanel>(*ws->m_ctx);
    auto build = std::make_unique<BuildPanel>(*ws->m_ctx);
    ws->m_build = build.get();
    auto test = std::make_unique<TestPanel>(*ws->m_ctx);
    ws->m_test = test.get();
    auto stats = std::make_unique<StatsPanel>(*ws->m_ctx);
    ws->m_stats = stats.get();
    auto scene = std::make_unique<ScenePanel>(*ws->m_ctx);
    ws->m_scene = scene.get();
    auto hierarchy = std::make_unique<HierarchyPanel>(*ws->m_ctx);
    ws->m_hierarchy = hierarchy.get();
    auto inspector = std::make_unique<InspectorPanel>(*ws->m_ctx);
    ws->m_inspector = inspector.get();
    auto tools = std::make_unique<ToolPanel>(*ws->m_ctx);
    ws->m_tools = tools.get();
    auto content = std::make_unique<ContentPanel>(*ws->m_ctx);
    ws->m_content = content.get();
    auto simulation = std::make_unique<SimulationPanel>(*ws->m_ctx);
    ws->m_simulation = simulation.get();
    auto players = std::make_unique<PlayersPanel>(*ws->m_ctx);
    ws->m_players = players.get();
    auto profile = std::make_unique<ScriptProfilePanel>(*ws->m_ctx);
    ws->m_profile = profile.get();
    auto world = std::make_unique<WorldPanel>(*ws->m_ctx);
    ws->m_world = world.get();
    auto game = std::make_unique<GamePanel>(*ws->m_ctx);
    ws->m_game = game.get();
    auto notices = std::make_unique<NoticesPanel>(*ws->m_ctx);
    ws->m_notices = notices.get();
    auto status = std::make_unique<StatusBar>(*ws->m_ctx);
    auto keys = std::make_unique<KeyBindingsPanel>(*ws->m_ctx);
    ws->m_keys = keys.get();
    auto uiDesigner = std::make_unique<GameUiDesignerPanel>(*ws->m_ctx);
    ws->m_uiDesigner = uiDesigner.get();
    auto debugger = std::make_unique<DebuggerPanel>(ws->m_ctx->theme);
    ws->m_debugger = debugger.get();
    auto explorer = std::make_unique<ProjectExplorerPanel>(*ws->m_ctx);
    ws->m_explorer = explorer.get();
    auto assets = std::make_unique<AssetBrowserPanel>(*ws->m_ctx);
    ws->m_assets = assets.get();
    static_assert(AssetBrowserPanel::kDragSource == static_cast<int>(kAssets)); // 에셋 패널의 끌기 = 그 패널에서
    // [편집기에서 보기] — 콘텐츠 패널을 그 스크립트 · 줄로, 콘텐츠 탭을 앞으로 (ImGui 셸의 showScriptLine 과 같은 일)
    debugger->setShowInEditor([raw = ws.get()](const services::DebugLocation& at) {
        if (const std::optional<std::string> id = content::scriptOverlayId(at.pack, at.file)) {
            raw->m_content->showScriptLine(*id, at.line);
            (void)raw->m_dock->layout().select(kContent);
        }
    });
    ws->m_status = status.get();
    ws->m_info = info.get();
    ws->m_shortcuts = shortcuts.get();
    ws->m_console = console.get();

    std::vector<DockPaneSpec> panes;
    panes.push_back({kInfo, "정보", std::move(info)});
    panes.push_back({kShortcuts, "단축키", std::move(shortcuts)});
    panes.push_back({kConsole, "콘솔", std::move(console)});
    panes.push_back({kBuild, "빌드", std::move(build)});
    panes.push_back({kTest, "테스트", std::move(test)});
    panes.push_back({kStats, "통계", std::move(stats)});
    panes.push_back({kScene, "장면", std::move(scene)});
    panes.push_back({kHierarchy, "목록", std::move(hierarchy)}); // ImGui 창 이름과 같다
    panes.push_back({kInspector, "인스펙터", std::move(inspector)});
    panes.push_back({kTools, "편집", std::move(tools)}); // ImGui 창 이름과 같다
    panes.push_back({kContent, "콘텐츠", std::move(content)});
    panes.push_back({kSimulation, "시뮬레이션", std::move(simulation)}); // ImGui 창 이름과 같다
    panes.push_back({kPlayers, "접속자", std::move(players)});
    panes.push_back({kProfile, "스크립트 프로파일", std::move(profile)}); // ImGui 창 이름과 같다
    panes.push_back({kWorld, "월드", std::move(world)});
    panes.push_back({kGame, "게임", std::move(game)}); // ImGui 창 이름과 같다
    panes.push_back({kNotices, "알림", std::move(notices)}); // ImGui 창 이름과 같다
    panes.push_back({kKeys, "키", std::move(keys)});          // ImGui 창 이름과 같다
    panes.push_back({kUiDesigner, "UI 디자이너", std::move(uiDesigner)}); // ImGui 창 이름과 같다
    panes.push_back({kDebugger, "디버거", std::move(debugger)});
    panes.push_back({kExplorer, "프로젝트", std::move(explorer)}); // ImGui 창 이름과 같다
    panes.push_back({kAssets, "에셋", std::move(assets)});          // ImGui 창 이름과 같다
    auto dock = DockWorkspace::create(text, std::move(panes));
    if (!dock) {
        return std::unexpected(dock.error());
    }
    ws->m_dock = std::move(*dock);
    if (auto r = ws->m_dock->setFooter(std::move(status), StatusBar::kHeight); !r) {
        return std::unexpected(r.error());
    }
    auto fresh = ws->m_dock->save();
    if (!fresh) {
        return std::unexpected(fresh.error());
    }
    ws->m_fresh = std::move(*fresh);
    if (auto r = ws->applyPreset("scene"); !r) {
        return std::unexpected(r.error());
    }
    ws->refreshMenu();
    return ws;
}

bool StudioWorkspace::isPreset(std::string_view preset) noexcept {
    return preset == "scene" || preset == "scripting" || preset == "play";
}

Expected<void> StudioWorkspace::applyPreset(std::string_view preset) {
    if (auto r = m_dock->restore(m_fresh); !r) {
        return r;
    }
    gui::DockLayout& layout = m_dock->layout();
    struct Move {
        gui::DockPaneId pane, target;
        gui::DockSide side;
    };
    // 처음 한 그룹 (패널 전부의 탭) 에서 옮긴다 — 장면이 혼자 남는다. 출력 (콘솔 · 빌드 · 테스트) 은 한 그룹, 도구 (단축키 · 통계 · 정보) 는 한 그룹
    std::vector<Move> moves;
    if (preset == "play") { // 출력 · 도구를 오른쪽 한 그룹에 (실행 중 장면을 넓게)
        moves = {{kConsole, kScene, gui::DockSide::right}, {kBuild, kConsole, gui::DockSide::tab_after},
                 {kTest, kBuild, gui::DockSide::tab_after},   {kShortcuts, kTest, gui::DockSide::tab_after},
                 {kStats, kShortcuts, gui::DockSide::tab_after}, {kInfo, kStats, gui::DockSide::tab_after},
                 {kSimulation, kStats, gui::DockSide::tab_after}, {kPlayers, kSimulation, gui::DockSide::tab_after},
                 {kProfile, kTest, gui::DockSide::tab_after},     {kWorld, kTools, gui::DockSide::tab_after},
                 {kGame, kWorld, gui::DockSide::tab_after},       {kNotices, kProfile, gui::DockSide::tab_after},
                 {kHierarchy, kScene, gui::DockSide::left},     {kInspector, kConsole, gui::DockSide::tab_before},
                 {kTools, kInspector, gui::DockSide::tab_after},  {kContent, kScene, gui::DockSide::tab_after},
                 {kKeys, kShortcuts, gui::DockSide::tab_after},   {kUiDesigner, kContent, gui::DockSide::tab_after},
                 {kDebugger, kNotices, gui::DockSide::tab_after}, {kExplorer, kHierarchy, gui::DockSide::tab_after},
                 {kAssets, kExplorer, gui::DockSide::tab_after}};
    } else {
        // scene (기본 · default · 모르는 이름) = 도구가 오른쪽, scripting = 도구가 왼쪽 (명령 표를 쓰며 찾기)
        const gui::DockSide tools = preset == "scripting" ? gui::DockSide::left : gui::DockSide::right;
        moves = {{kConsole, kScene, gui::DockSide::bottom}, {kBuild, kConsole, gui::DockSide::tab_after},
                 {kTest, kBuild, gui::DockSide::tab_after},    {kShortcuts, kScene, tools},
                 {kStats, kShortcuts, gui::DockSide::tab_after}, {kInfo, kStats, gui::DockSide::tab_after}};
        // 목록 — scene 은 장면 왼쪽 (ImGui 셸의 scene 프리셋처럼), scripting 은 왼쪽 도구 그룹의 탭
        moves.push_back(preset == "scripting" ? Move{kHierarchy, kInfo, gui::DockSide::tab_after}
                                              : Move{kHierarchy, kScene, gui::DockSide::left});
        moves.push_back({kInspector, kShortcuts, gui::DockSide::tab_before}); // 도구 그룹의 첫 탭
        moves.push_back({kTools, kInspector, gui::DockSide::tab_after});      // 그다음 = 편집 (툴)
        moves.push_back({kContent, kScene, gui::DockSide::tab_after});        // 장면 옆 문서 탭 = 콘텐츠 (넓은 칸)
        moves.push_back({kSimulation, kStats, gui::DockSide::tab_after});     // 통계 뒤 = 시뮬레이션 · 접속자 (진단)
        moves.push_back({kPlayers, kSimulation, gui::DockSide::tab_after});
        moves.push_back({kProfile, kTest, gui::DockSide::tab_after}); // 출력 그룹 끝 = 스크립트 프로파일 (넓은 표)
        moves.push_back({kWorld, kTools, gui::DockSide::tab_after});  // 편집 뒤 = 월드 (저장 · 테스트 플레이)
        moves.push_back({kGame, kWorld, gui::DockSide::tab_after});   // 그 뒤 = 게임 (상태 · 점수 · 행동)
        moves.push_back({kNotices, kProfile, gui::DockSide::tab_after}); // 출력 그룹 끝 = 알림 (시작 알림 — ADR-0189)
        moves.push_back({kKeys, kShortcuts, gui::DockSide::tab_after});  // 단축키 바로 뒤 = 키 (다시 묶기 — ADR-0194)
        moves.push_back({kUiDesigner, kContent, gui::DockSide::tab_after}); // 콘텐츠 뒤 = UI 디자이너 (ADR-0196)
        moves.push_back({kDebugger, kNotices, gui::DockSide::tab_after});   // 출력 그룹 끝 = 디버거 (ADR-0211)
        moves.push_back({kExplorer, kHierarchy, gui::DockSide::tab_after}); // 목록 뒤 = 프로젝트 (ADR-0271)
        moves.push_back({kAssets, kExplorer, gui::DockSide::tab_after});    // 그 뒤 = 에셋 (썸네일 — ADR-0283)
    }
    for (const Move& m : moves) {
        if (auto r = layout.dock(m.pane, m.target, m.side); !r) {
            return std::unexpected(uihost::toError(r.error(), "작업 공간 프리셋"));
        }
    }
    (void)layout.select(kHierarchy); // 목록 그룹의 앞 탭 = 목록 (프로젝트는 그 뒤 탭 — 옮기면 옮긴 탭이 앞이 된다)
    (void)layout.select(kScene); // 장면 그룹의 앞 탭 = 장면 (콘텐츠 문서 탭 앞 — 아래 크기 맞추기가 장면 그룹을 찾는다)
    // 장면 쪽을 크게 (ImGui 셸의 가운데 노드처럼) — 장면이 앞 (왼쪽 · 위) 이면 76 % · 72 %, 뒤면 그 나머지.
    // 분할 토큰은 개정에 묶인다 — 바꿀 때마다 다시 배치해 다음 차례를 찾는다 (크기는 비율이라 배치 크기와 무관)
    constexpr gui::LayoutSize kNominal{1600, 900};
    for (usize i = 0;; ++i) {
        auto fr = layout.arrange(kNominal);
        if (!fr || i >= fr->dividers.size()) {
            break;
        }
        const gui::DockDividerBox& dv = fr->dividers[i];
        const auto scene = std::find_if(fr->groups.begin(), fr->groups.end(),
                                        [](const gui::DockGroupBox& g) { return g.active == kScene; });
        if (scene == fr->groups.end()) {
            break;
        }
        const double cx = scene->bounds.x + scene->bounds.width / 2;
        const double cy = scene->bounds.y + scene->bounds.height / 2;
        const gui::LayoutRect t = dv.track;
        if (cx < t.x || cx > t.x + t.width || cy < t.y || cy > t.y + t.height) {
            continue; // 이 분할은 장면을 나누지 않는다
        }
        const bool horizontal = dv.axis == gui::DockAxis::horizontal;
        const bool sceneFirst = horizontal ? cx < dv.bounds.x : cy < dv.bounds.y;
        const double big = horizontal ? 0.80 : 0.72; // 양옆이 다 있으면 장면 ≈ 64 %
        (void)layout.resize(dv.key, sceneFirst ? big : 1.0 - big);
    }
    (void)layout.select(kInspector); // 도구 그룹의 앞 탭 = 인스펙터
    (void)layout.select(kConsole);   // 출력 그룹의 앞 탭 = 콘솔 (play 는 도구도 그 그룹 — 콘솔이 앞)
    (void)layout.select(kScene);     // 포커스 = 장면 (키가 게임 · 편집으로)
    return {};
}

void StudioWorkspace::setInWorld(bool inWorld) noexcept {
    m_ctx->inWorld = inWorld;
    m_dock->setPassthrough(kScene, inWorld);
}

void StudioWorkspace::setTheme(services::StudioTheme theme) noexcept {
    m_ctx->theme = theme;
    m_dock->setTheme(theme);
}

void StudioWorkspace::setCompact(bool compact) noexcept {
    m_ctx->compact = compact;
    m_dock->setCompact(compact);
}

void StudioWorkspace::setScale(f32 scale) noexcept {
    m_dock->setScale(scale);
    m_ctx->scale = m_dock->scale();
}

void StudioWorkspace::openHierarchyContext() {
    const std::optional<HierarchyPanel::Context> ctx = m_hierarchy->takeContext();
    if (!ctx) {
        return;
    }
    // ImGui "목록" 창의 맥락 메뉴와 같은 항목 (editor/ui/InspectorPanel — BeginPopupContextItem)
    m_contextActions.clear();
    std::vector<gui::MenuItem> items;
    const auto add = [&](std::string label, WorkspaceIntent intent, bool enabled = true) {
        m_contextActions.push_back(std::move(intent));
        gui::MenuItem item;
        item.command_id = kContextBase + static_cast<u32>(m_contextActions.size() - 1);
        item.label = std::move(label);
        item.enabled = enabled;
        items.push_back(std::move(item));
    };
    if (!ctx->group.empty()) {
        add(ctx->collapsed ? "그룹 펴기" : "그룹 접기", WorkspaceIntent::of(WorkspaceIntent::Kind::ToggleGroup, ctx->group));
        add("그룹 지우기 (개체는 그대로)", WorkspaceIntent::of(WorkspaceIntent::Kind::RemoveGroup, ctx->group));
    } else {
        WorkspaceIntent only = WorkspaceIntent::of(WorkspaceIntent::Kind::SelectEntities);
        only.entities = {ctx->id};
        add("이것만 선택", std::move(only));
        add("카메라 맞추기    F", WorkspaceIntent::of(WorkspaceIntent::Kind::FocusSelection));
        gui::MenuItem sep;
        sep.kind = gui::MenuItemKind::separator;
        items.push_back(std::move(sep));
        add("지우기    Delete", WorkspaceIntent::of(WorkspaceIntent::Kind::DeleteSelection), m_hierarchy->canDelete());
    }
    (void)m_dock->openContextMenu(std::move(items)); // 마지막 포인터 자리 (누른 곳)
}

void StudioWorkspace::openPanelMenu() {
    if (m_ctx->menu.empty()) {
        return;
    }
    const std::vector<PanelMenuItem> menu = std::exchange(m_ctx->menu, {});
    m_panelMenuRuns.clear();
    std::vector<gui::MenuItem> items;
    for (const PanelMenuItem& p : menu) {
        gui::MenuItem item;
        if (p.separator) {
            item.kind = gui::MenuItemKind::separator;
        } else {
            item.command_id = kPanelMenuBase + static_cast<u32>(m_panelMenuRuns.size());
            item.label = p.label;
            item.enabled = p.enabled && static_cast<bool>(p.run);
            m_panelMenuRuns.push_back(p.run);
        }
        items.push_back(std::move(item));
    }
    (void)m_dock->openContextMenu(std::move(items)); // 마지막 포인터 자리 (누른 곳 — Shift+F10 도 그 자리)
}

std::optional<WorkspaceIntent> StudioWorkspace::dropProjectFile(const WorkspaceIntent& drop) {
    const gui::DockFrame* frame = m_dock->lastFrame();
    if (frame == nullptr) {
        return std::nullopt;
    }
    // 끈 패널 (탐색기 · 에셋 — value) 의 UI 단위 → 작업 공간 UI 단위 (그 그룹의 내용 원점) → 놓은 그룹의 앞 탭
    const gui::DockPaneId source = drop.value == static_cast<int>(kAssets) ? kAssets : kExplorer;
    const auto status = [&](std::string text, bool error) {
        if (source == kAssets) {
            m_assets->setStatus(std::move(text), error);
        } else {
            m_explorer->setStatus(std::move(text), error);
        }
    };
    std::optional<gui::LayoutPoint> at;
    for (const gui::DockGroupBox& g : frame->groups) {
        if (g.active == source) {
            at = gui::LayoutPoint{g.content.x + drop.at.x, g.content.y + drop.at.y};
        }
    }
    if (!at) {
        return std::nullopt;
    }
    gui::DockPaneId target = 0;
    for (const gui::DockGroupBox& g : frame->groups) {
        const gui::LayoutRect& c = g.content;
        if (at->x >= c.x && at->y >= c.y && at->x < c.x + c.width && at->y < c.y + c.height) {
            target = g.active;
        }
    }
    if (target == source) {
        return std::nullopt; // 목록 아래 빈 곳 · 위 칸 — 패널 안 (옮기기는 목록 줄에서)
    }
    if (target != kScene && target != kUiDesigner) {
        status("여기에는 놓을 수 없다 — 장면 (그림의 개체) · UI 디자이너 (image) 에 놓는다", true);
        return std::nullopt;
    }
    if (drop.asset.empty()) {
        status(std::format("{} — id 가 있는 에셋 (assets/ 의 그림) 만 놓는다", drop.command), true);
        return std::nullopt;
    }
    if (target == kUiDesigner) {
        m_uiDesigner->dropAsset(drop.asset);
        status(std::format("UI 디자이너 — {}", m_uiDesigner->status()), false);
        return std::nullopt;
    }
    // 장면 — 앱이 카메라로 월드 자리 (ImGui 셸의 "월드에 끌어 놓기" 와 같은 dropSpriteOnWorld). 자리는 창 논리 좌표 (UI 단위 × 배율)
    WorkspaceIntent scene = WorkspaceIntent::of(WorkspaceIntent::Kind::DropAssetOnScene, drop.asset);
    scene.text = drop.command;
    scene.value = static_cast<int>(source); // 결과 줄을 끈 패널에 (앱)
    scene.at = {at->x * static_cast<double>(m_dock->scale()), at->y * static_cast<double>(m_dock->scale())};
    return scene;
}

void StudioWorkspace::dropExternalFiles(gui::LayoutPoint at, std::vector<std::string> paths) {
    const gui::DockFrame* frame = m_dock->lastFrame();
    if (frame == nullptr || paths.empty()) {
        return;
    }
    const double scale = static_cast<double>(m_dock->scale());
    const gui::LayoutPoint ui{at.x / scale, at.y / scale}; // 창 논리 좌표 → 작업 공간 UI 단위
    const gui::DockGroupBox* target = nullptr;
    for (const gui::DockGroupBox& g : frame->groups) {
        const gui::LayoutRect& c = g.content;
        if (ui.x >= c.x && ui.y >= c.y && ui.x < c.x + c.width && ui.y < c.y + c.height) {
            target = &g;
        }
    }
    if (!inWorld()) {
        m_explorer->setStatus("바깥 파일은 프로젝트 안에서 놓는다", true);
        return;
    }
    if (target == nullptr || (target->active != kExplorer && target->active != kScene)) {
        m_explorer->setStatus("바깥 파일은 프로젝트 탐색기 (그 폴더) · 장면 (assets/ 에 넣고 그림의 개체) 에 놓는다", true);
        return;
    }
    WorkspaceIntent i;
    i.kind = WorkspaceIntent::Kind::ImportExternalFiles;
    i.json = ecs::Json::array();
    for (std::string& p : paths) {
        i.json.push_back(std::move(p));
    }
    i.at = at;
    if (target->active == kExplorer) {
        i.command = m_explorer->dropFolderAt(ui.x - target->content.x, ui.y - target->content.y);
        i.value = 0;
    } else {
        i.command = "assets";
        i.value = 1;
    }
    m_externalDrop = std::move(i);
}

std::optional<WorkspaceIntent> StudioWorkspace::takeIntent() {
    if (m_externalDrop) {
        return std::exchange(m_externalDrop, std::nullopt);
    }
    openHierarchyContext();
    openPanelMenu();
    std::optional<WorkspaceIntent> i = std::exchange(m_ctx->intent, std::nullopt);
    if (i && i->kind == WorkspaceIntent::Kind::DropProjectFile) {
        return dropProjectFile(*i); // 패널 사이 끌어다 놓기 (UI-R3-10) — 놓은 패널을 찾는다
    }
    if (i && i->kind == WorkspaceIntent::Kind::ShowPane) {
        (void)m_dock->layout().select(static_cast<gui::DockPaneId>(i->value)); // 그 그룹의 앞 탭으로 (다음 frame 부터 보인다)
        return std::nullopt;
    }
    if (i) {
        return i; // 패널의 일이 먼저 — 메뉴의 일은 다음 차례 (작업 공간이 들고 있다)
    }
    // 메뉴 바 (ADR-0215) — 고른 항목
    const std::optional<u32> id = m_dock->takeMenuCommand();
    if (id && *id >= kPanelMenuBase) { // 패널 메뉴 (UI-R3-01) — 그 패널의 일 (의도 · 다음 메뉴를 남길 수 있다)
        const usize at = *id - kPanelMenuBase;
        if (at < m_panelMenuRuns.size() && m_panelMenuRuns[at]) {
            const std::function<void()> run = m_panelMenuRuns[at]; // 일이 다음 메뉴를 남겨도 (다음 takeIntent 가 연다) 이 함수는 산다
            run();
        }
        return std::exchange(m_ctx->intent, std::nullopt);
    }
    if (id && *id >= kContextBase) { // 맥락 메뉴 (UI-R3-11)
        const usize at = *id - kContextBase;
        return at < m_contextActions.size() ? std::optional<WorkspaceIntent>(m_contextActions[at]) : std::nullopt;
    }
    if (!id || *id == 0 || *id > m_menuActions.size()) {
        return std::nullopt;
    }
    const MenuAction& a = m_menuActions[*id - 1];
    switch (a.kind) {
    case MenuAction::Kind::Command:
        return WorkspaceIntent::of(WorkspaceIntent::Kind::RunCommand, a.text);
    case MenuAction::Kind::Pane:
        (void)m_dock->layout().select(a.pane);
        return std::nullopt;
    case MenuAction::Kind::Preset:
        (void)applyPreset(a.text);
        return std::nullopt;
    }
    return std::nullopt;
}

Expected<void> StudioWorkspace::openPalette() {
    if (m_commands == nullptr) {
        return makeError(ErrorCode::NotFound, "작업 공간: 명령 표가 없다");
    }
    m_palette = nullptr;
    auto palette = std::make_unique<CommandPalette>(
        m_ctx->theme, *m_commands,
        [this](const std::string& id) {
            m_ctx->intent = WorkspaceIntent::of(WorkspaceIntent::Kind::RunCommand, id); // 켜진 것만 온다 — 실행은 앱 (메뉴와 같다)
        },
        [this] {
            m_dock->closeModal();
            m_palette = nullptr;
        });
    CommandPalette* raw = palette.get();
    if (auto r = m_dock->openModal(std::move(palette), CommandPalette::kSize); !r) {
        return r;
    }
    m_palette = raw;
    return {};
}

CommandPalette* StudioWorkspace::palette() const noexcept {
    return m_dock->modalOpen() ? m_palette : nullptr;
}

void StudioWorkspace::refreshMenu() {
    if (m_commands == nullptr) {
        return;
    }
    m_menuActions.clear();
    const auto addAction = [this](MenuAction a) {
        m_menuActions.push_back(std::move(a));
        return static_cast<u32>(m_menuActions.size());
    };
    // 명령 항목 — 이름 (단축키는 글로 — 실행은 앱의 명령 표가, 메뉴가 같은 키를 또 듣지 않게), 켜짐 = when. 등록되지 않은 명령은 뺀다
    const auto command = [&](std::vector<gui::MenuItem>& items, std::string_view id) {
        const services::CommandSpec* c = m_commands->find(id);
        if (c == nullptr) {
            return;
        }
        const std::string& key = !c->shortcut.empty() ? c->shortcut : c->keyHint;
        gui::MenuItem item;
        item.command_id = addAction({MenuAction::Kind::Command, std::string(id), 0});
        item.label = key.empty() ? c->title : std::format("{}    {}", c->title, key);
        item.enabled = m_commands->enabled(id);
        if (m_commands->checkable(id)) { // 상태가 있는 명령 (지금 툴 · 격자 · 테마 …) 은 체크 칸 (ADR-0269)
            item.kind = gui::MenuItemKind::checkbox;
            item.checked = m_commands->checked(id);
        }
        items.push_back(std::move(item));
    };
    const auto separator = [](std::vector<gui::MenuItem>& items) {
        if (!items.empty() && items.back().kind != gui::MenuItemKind::separator) {
            gui::MenuItem s;
            s.kind = gui::MenuItemKind::separator;
            items.push_back(std::move(s));
        }
    };
    const auto pane = [&](std::vector<gui::MenuItem>& items, gui::DockPaneId id, std::string label = {}) {
        gui::MenuItem item;
        item.command_id = addAction({MenuAction::Kind::Pane, {}, id});
        item.label = label.empty() ? m_dock->paneTitle(id) : std::move(label);
        item.kind = gui::MenuItemKind::checkbox;
        item.checked = shown(id); // 보이는 패널 (그룹의 앞 탭)
        items.push_back(std::move(item));
    };
    std::vector<gui::MenuBarItem> menus;
    const auto menu = [&](std::string label, std::vector<gui::MenuItem> items) {
        while (!items.empty() && items.back().kind == gui::MenuItemKind::separator) {
            items.pop_back();
        }
        gui::MenuBarItem m;
        m.menu_id = static_cast<u32>(menus.size() + 1);
        m.label = std::move(label);
        m.enabled = !items.empty();
        m.items = std::move(items);
        menus.push_back(std::move(m));
    };
    // ImGui 셸의 메인 메뉴 (StudioShell::mainMenu) 와 같은 갈래 · 같은 명령
    std::vector<gui::MenuItem> file;
    command(file, "world.save");
    command(file, "studio.save-layout");
    menu("파일", std::move(file));
    std::vector<gui::MenuItem> editMenu;
    command(editMenu, "edit.undo");
    command(editMenu, "edit.redo");
    separator(editMenu);
    command(editMenu, "edit.clear-selection");
    menu("편집", std::move(editMenu));
    std::vector<gui::MenuItem> view;
    gui::MenuItem panes;
    panes.label = "패널";
    panes.kind = gui::MenuItemKind::submenu;
    for (const gui::DockPaneId id : {kScene, kHierarchy, kExplorer, kAssets, kInspector, kTools, kContent, kUiDesigner, kWorld, kGame, kConsole, kBuild, kTest,
                                     kProfile, kDebugger, kNotices, kStats, kSimulation, kPlayers, kShortcuts, kKeys, kInfo}) {
        pane(panes.submenu, id);
    }
    view.push_back(std::move(panes));
    separator(view);
    for (const char* preset : {"scene", "scripting", "play"}) {
        gui::MenuItem p;
        p.command_id = addAction({MenuAction::Kind::Preset, preset, 0});
        p.label = std::format("배치: {}", preset);
        view.push_back(std::move(p));
    }
    command(view, "studio.reset-layout");
    separator(view);
    command(view, "view.grid");
    command(view, "view.fit");
    separator(view);
    for (const char* theme : {"view.theme-dark", "view.theme-light", "view.theme-high-contrast"}) {
        command(view, theme);
    }
    menu("보기", std::move(view));
    std::vector<gui::MenuItem> run;
    command(run, "world.play");
    command(run, "world.stop");
    separator(run);
    command(run, "world.pause");
    command(run, "world.step");
    menu("실행", std::move(run));
    std::vector<gui::MenuItem> project;
    command(project, "studio.check");
    command(project, "studio.build");
    separator(project);
    command(project, "studio.test-start");
    command(project, "studio.test-stop");
    menu("프로젝트", std::move(project));
    std::vector<gui::MenuItem> help;
    pane(help, kShortcuts, "명령 · 단축키 표");
    pane(help, kKeys, "키 다시 묶기");
    pane(help, kInfo, "정보");
    menu("도움말", std::move(help));
    m_menus = menus;
    (void)m_dock->setMenuBar(std::move(menus));
    // 툴바 (ADR-0229 — UI-R2-04) — ImGui 셸의 툴바 (StudioShell::toolbar) 와 같은 갈래의 명령. 누르면 메뉴와 같은 길 (m_menuActions →
    // RunCommand), 켜짐 = when, 눌린 모양 = CommandService::checked (ADR-0269), 안내 = 이름 · 단축키. 등록되지 않은 명령은 뺀다.
    // 모드 배지는 아래 상태 표시줄 (ADR-0189 — 같은 원천) 에 둔다 — 툴바에 또 그리지 않는다
    std::vector<ToolbarItem> tools;
    const auto tool = [&](std::string_view id, std::string label) {
        const services::CommandSpec* c = m_commands->find(id);
        if (c == nullptr) {
            return;
        }
        const std::string& key = !c->shortcut.empty() ? c->shortcut : c->keyHint;
        ToolbarItem t;
        t.command_id = addAction({MenuAction::Kind::Command, std::string(id), 0});
        t.label = std::move(label);
        t.hint = key.empty() ? c->title : std::format("{} · {}", c->title, key);
        t.enabled = m_commands->enabled(id);
        t.checked = m_commands->checked(id); // 지금 툴 · 일시정지 · 빌드 중 (ADR-0269 — ImGui 툴바의 눌린 모양과 같은 원천)
        tools.push_back(std::move(t));
    };
    const auto bar = [&tools] {
        if (!tools.empty() && tools.back().command_id != 0) {
            tools.push_back(ToolbarItem{});
        }
    };
    tool("tool.select", "선택");
    tool("tool.move", "이동");
    tool("tool.place", "배치");
    tool("tool.terrain", "지형");
    tool("tool.erase", "지우기");
    bar();
    tool("edit.undo", "되돌리기");
    tool("edit.redo", "다시");
    bar();
    tool("world.play", "플레이");
    tool("world.stop", "멈춤");
    tool("world.pause", "일시정지");
    tool("world.step", "한 틱");
    bar();
    tool("world.save", "저장");
    tool("studio.build", "빌드");
    tool("studio.test-start", "서버 + 클라이언트");
    tool("studio.test-stop", "테스트 끝내기");
    if (!tools.empty() && tools.back().command_id == 0) {
        tools.pop_back();
    }
    (void)m_dock->setToolbar(std::move(tools));
}

void StudioWorkspace::setNotices(std::vector<std::string> notices) {
    const bool any = !notices.empty();
    m_notices->setNotices(std::move(notices));
    if (any && !m_noticesShown) {
        m_noticesShown = true;
        (void)m_dock->layout().select(kNotices);
    }
}

void StudioWorkspace::setRecovery(std::optional<RecoveryOffer> offer) {
    const bool any = offer.has_value();
    m_notices->setRecovery(std::move(offer));
    if (any && !m_recoveryShown) {
        (void)m_dock->layout().select(kNotices); // 놓치지 않게 — ImGui 는 떠 있는 창이었다
    }
    m_recoveryShown = any;
}

void StudioWorkspace::refreshShown() {
    m_shown = 0;
    for (const gui::DockPaneId id : m_dock->shownPanes()) {
        if (id < 64) { // 띠 (kFooterPane) 는 언제나 보인다 — shown() 이 따로
            m_shown |= u64{1} << id;
        }
    }
    refreshMenu(); // 켜짐 (when) · 보이는 패널이 바뀌었을 수 있다 — 같으면 작업 공간이 그대로 둔다
}

bool StudioWorkspace::shown(gui::DockPaneId pane) const noexcept {
    if (pane == DockWorkspace::kFooterPane) {
        return true;
    }
    return pane < 64 && (m_shown & (u64{1} << pane)) != 0;
}

} // namespace sbx::editor::gui
