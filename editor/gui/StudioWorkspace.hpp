#pragma once
// Studio GraphicsUI 작업 공간 (UI-R2-05) — DockWorkspace 에 패널 (정보 · 단축키 · 콘솔 · 빌드 · 테스트 · 통계 — UI-R3) 을 꽂은 화면 하나.
//
//   프리셋       ImGui 셸과 같은 이름 (UI-R2-07 — presetFor), 장면이 가운데 · 크게 (ADR-0179): scene (기본) = 장면 | 단축키 · 통계 ·
//                정보, 아래 콘솔 · 빌드 · 테스트 · scripting = 단축키 · 통계 · 정보 | 장면, 아래 출력 · play = 장면 | 콘솔 · 빌드 · 테스트 ·
//                단축키 · 통계 · 정보. 목록 (Hierarchy — UI-R3-02) 은 scene · play 에서 장면 왼쪽, scripting 에서 도구 그룹의 탭. 인스펙터
//                (UI-R3-03) 는 도구 그룹의 앞 탭 (ImGui 셸처럼 오른쪽 — scripting 은 왼쪽 도구 그룹, play 는 오른쪽 한 그룹), 편집 (툴 — ADR-0181)
//                은 그 바로 뒤 탭, 콘텐츠 (ADR-0182) 는 장면 옆 문서 탭 (앞은 장면),
//                시뮬레이션 · 접속자 (ADR-0183) 는 도구 그룹의 통계 뒤 탭, 스크립트 프로파일 (ADR-0184) 은 출력 그룹의 테스트 뒤 탭,
//                월드 (ADR-0185) · 게임 (ADR-0186) 은 도구 그룹의 편집 뒤 탭, 알림 (ADR-0189) 은 출력 그룹의 끝 탭, 키 (ADR-0194) 는
//                도구 그룹의 단축키 바로 뒤 탭, UI 디자이너 (ADR-0196) 는 장면 그룹의 콘텐츠 뒤 탭. 저장된 배치 (.guidock) 가
//                없을 때 · 배치 초기화 때. 패널 목록이 바뀌면 옛 .guidock 은 복원이 거절한다 → .broken + 프리셋 (ADR-0178)
//   의도         패널이 고른 일 (홈으로 · 배치 초기화 · 명령 실행) 을 takeIntent() 로 — 일은 Application 이 기존 처리로
//   상태 표시줄  도킹 밖 아래 띠 (DockWorkspace::setFooter — ADR-0189). 알림 단추 = 알림 패널을 보이게 (ShowPane — 작업 공간이 처리)
//   테마 · 간격 · 배율   작업 공간 크롬과 패널이 같은 값 (PanelContext)

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "editor/gui/CommandPalette.hpp"
#include "editor/gui/AssetBrowserPanel.hpp"
#include "editor/gui/ContentPanel.hpp"
#include "editor/gui/DockWorkspace.hpp"
#include "editor/gui/GamePanel.hpp"
#include "editor/gui/HierarchyPanel.hpp"
#include "editor/gui/GameUiDesignerPanel.hpp"
#include "editor/gui/InspectorPanel.hpp"
#include "editor/gui/KeyBindingsPanel.hpp"
#include "editor/gui/ProjectExplorerPanel.hpp"
#include "editor/gui/RunPanels.hpp"
#include "editor/gui/StatusBar.hpp"
#include "editor/gui/StudioPanels.hpp"
#include "editor/gui/ToolPanel.hpp"
#include "editor/gui/WorldPanel.hpp"
#include "editor/gui/DebuggerPanel.hpp"

namespace sbx::editor::gui {

class StudioWorkspace {
public:
    static constexpr gui::DockPaneId kInfo = 1;
    static constexpr gui::DockPaneId kShortcuts = 2;
    static constexpr gui::DockPaneId kConsole = 3;
    static constexpr gui::DockPaneId kBuild = 4;
    static constexpr gui::DockPaneId kTest = 5;
    static constexpr gui::DockPaneId kStats = 6;
    static constexpr gui::DockPaneId kScene = 7;
    static constexpr gui::DockPaneId kHierarchy = 8;
    static constexpr gui::DockPaneId kInspector = 9;
    static constexpr gui::DockPaneId kTools = 10;
    static constexpr gui::DockPaneId kContent = 11;
    static constexpr gui::DockPaneId kSimulation = 12;
    static constexpr gui::DockPaneId kPlayers = 13;
    static constexpr gui::DockPaneId kProfile = 14;
    static constexpr gui::DockPaneId kWorld = 15;
    static constexpr gui::DockPaneId kGame = 16;
    static constexpr gui::DockPaneId kNotices = 17;
    static constexpr gui::DockPaneId kKeys = 18; // 키 다시 묶기 (ADR-0194) — 도구 그룹의 단축키 뒤
    static constexpr gui::DockPaneId kUiDesigner = 19; // 게임 UI 디자이너 (UI-R6-03, ADR-0196) — 장면 그룹의 콘텐츠 뒤
    static constexpr gui::DockPaneId kDebugger = 20;   // 스크립트 디버거 (UI-R5-03, ADR-0211) — 출력 그룹의 알림 뒤
    static constexpr gui::DockPaneId kExplorer = 21;   // 프로젝트 탐색기 (UI-R3-01, ADR-0271) — 목록 뒤 탭
    static constexpr gui::DockPaneId kAssets = 22;     // 에셋 (썸네일 — UI-R3-04, ADR-0283) — 프로젝트 뒤 탭

    [[nodiscard]] static Expected<std::unique_ptr<StudioWorkspace>> create(const uihost::ITextMeasure& text,
                                                                           const services::CommandService& commands,
                                                                           std::string engineVersion);

    [[nodiscard]] DockWorkspace& dock() noexcept { return *m_dock; }
    [[nodiscard]] const DockWorkspace& dock() const noexcept { return *m_dock; }

    void setTheme(services::StudioTheme theme) noexcept;
    void setCompact(bool compact) noexcept;
    void setScale(f32 scale) noexcept;
    // 프로젝트 안 — 장면 패널을 통과로, 정보의 단추를 "기존 UI 로" (ADR-0179)
    void setInWorld(bool inWorld) noexcept;
    [[nodiscard]] bool inWorld() const noexcept { return m_ctx->inWorld; }
    // 그 프리셋의 배치로 (scene · scripting · play — 그 밖의 이름은 scene). 패널 상태는 그대로
    Expected<void> applyPreset(std::string_view preset);
    [[nodiscard]] static bool isPreset(std::string_view preset) noexcept;

    // 이번까지 패널 · 메뉴 바가 고른 일 — 꺼내면 비운다. 작업 공간 안의 일 (ShowPane · 메뉴의 패널 · 배치 프리셋) 은 여기서 하고 돌려주지
    // 않는다. 메뉴의 명령 항목은 RunCommand (명령 id — 앱의 CommandService 가 실행, ImGui 셸의 메뉴와 같은 명령)
    [[nodiscard]] std::optional<WorkspaceIntent> takeIntent();
    // 바깥 (OS) 파일을 창에 놓았다 (platform::FilesDropped — UI-R3-10, ADR-0275). at = 창 논리 좌표. 탐색기면 그 자리의 폴더, 장면이면
    // assets/ 로 ImportExternalFiles 의도 (다음 takeIntent 가 먼저 돌려준다), 그 밖의 패널 · 프로젝트 밖은 탐색기 상태 줄
    void dropExternalFiles(gui::LayoutPoint at, std::vector<std::string> paths);

    // 떠 있는 명령 팔레트 (UI-R2-08 — studio.palette · Ctrl+Shift+P, IDE 와 같은 CommandPalette — ADR-0227). 명령 표 전체 (켜짐 = when),
    // 고르면 RunCommand (메뉴와 같은 길 — 앱의 CommandService 가 실행). 열린 것이 있으면 새로
    Expected<void> openPalette();
    [[nodiscard]] CommandPalette* palette() const noexcept; // 열려 있을 때만

    // 앱의 알림 줄 (ImGui 알림 창과 같은 원천) — 처음 생기면 한 번 알림 패널을 보이게 한다 (ImGui 창이 열린 채 시작하듯)
    void setNotices(std::vector<std::string> notices);
    // 복구 제안 (ADR-0195) — 처음 생기면 알림 탭을 앞으로 (사라지면 다음 제안에 다시). refreshShown 전에
    void setRecovery(std::optional<RecoveryOffer> offer);

    // 바뀐 영역만 (UI-R3-12, ADR-0191) — 지금 배치에서 보이는 패널을 다시 센다 (feed 뒤 · 모델 앞에). 숨은 탭은 그리지
    // 않으니 앱은 보이는 패널의 모델만 만든다 — 다시 보이는 frame 에 새로 만든다. 처음 (부르기 전) 은 모두 보인다
    void refreshShown();
    // 메뉴 바 (ADR-0215) — 명령 표의 이름 · 단축키 · 켜짐 (when) 과 패널 (보이는지) 으로 다시 만든다. refreshShown 이 부른다
    void refreshMenu();
    [[nodiscard]] const std::vector<gui::MenuBarItem>& menus() const noexcept { return m_menus; }
    [[nodiscard]] bool shown(gui::DockPaneId pane) const noexcept;

    [[nodiscard]] ConsolePanel& console() const noexcept { return *m_console; }
    [[nodiscard]] ShortcutPanel& shortcuts() const noexcept { return *m_shortcuts; }
    [[nodiscard]] InfoPanel& info() const noexcept { return *m_info; }
    [[nodiscard]] BuildPanel& build() const noexcept { return *m_build; }
    [[nodiscard]] TestPanel& test() const noexcept { return *m_test; }
    [[nodiscard]] StatsPanel& stats() const noexcept { return *m_stats; }
    [[nodiscard]] HierarchyPanel& hierarchy() const noexcept { return *m_hierarchy; }
    [[nodiscard]] InspectorPanel& inspector() const noexcept { return *m_inspector; }
    [[nodiscard]] ToolPanel& tools() const noexcept { return *m_tools; }
    [[nodiscard]] ContentPanel& content() const noexcept { return *m_content; }
    [[nodiscard]] SimulationPanel& simulation() const noexcept { return *m_simulation; }
    [[nodiscard]] PlayersPanel& players() const noexcept { return *m_players; }
    [[nodiscard]] ScriptProfilePanel& profile() const noexcept { return *m_profile; }
    [[nodiscard]] WorldPanel& world() const noexcept { return *m_world; }
    [[nodiscard]] GamePanel& game() const noexcept { return *m_game; }
    [[nodiscard]] NoticesPanel& notices() const noexcept { return *m_notices; }
    [[nodiscard]] StatusBar& statusBar() const noexcept { return *m_status; }
    [[nodiscard]] ScenePanel& scene() const noexcept { return *m_scene; }
    [[nodiscard]] KeyBindingsPanel& keys() const noexcept { return *m_keys; }
    [[nodiscard]] GameUiDesignerPanel& uiDesigner() const noexcept { return *m_uiDesigner; }
    [[nodiscard]] DebuggerPanel& debugger() const noexcept { return *m_debugger; }
    [[nodiscard]] ProjectExplorerPanel& explorer() const noexcept { return *m_explorer; }
    [[nodiscard]] AssetBrowserPanel& assets() const noexcept { return *m_assets; }
    // 패널의 그림 저장소 (ADR-0283 — 에셋 썸네일). 앱이 걸고 presenter 에도 같은 것을 준다. 저장소는 작업 공간보다 오래 산다
    void setImages(uihost::GuiImageStore* images) noexcept { m_ctx->images = images; }

private:
    StudioWorkspace() = default;

    // 패널이 PanelContext 를 빌려 간다 — 작업 공간 (패널을 소유) 보다 먼저 만들고 나중에 부순다
    std::unique_ptr<PanelContext> m_ctx = std::make_unique<PanelContext>();
    std::unique_ptr<DockWorkspace> m_dock;
    ConsolePanel* m_console = nullptr;
    ShortcutPanel* m_shortcuts = nullptr;
    InfoPanel* m_info = nullptr;
    BuildPanel* m_build = nullptr;
    TestPanel* m_test = nullptr;
    StatsPanel* m_stats = nullptr;
    HierarchyPanel* m_hierarchy = nullptr;
    InspectorPanel* m_inspector = nullptr;
    ToolPanel* m_tools = nullptr;
    ContentPanel* m_content = nullptr;
    SimulationPanel* m_simulation = nullptr;
    PlayersPanel* m_players = nullptr;
    ScriptProfilePanel* m_profile = nullptr;
    WorldPanel* m_world = nullptr;
    GamePanel* m_game = nullptr;
    NoticesPanel* m_notices = nullptr;
    StatusBar* m_status = nullptr;
    ScenePanel* m_scene = nullptr;
    KeyBindingsPanel* m_keys = nullptr;
    GameUiDesignerPanel* m_uiDesigner = nullptr;
    DebuggerPanel* m_debugger = nullptr;
    ProjectExplorerPanel* m_explorer = nullptr;
    AssetBrowserPanel* m_assets = nullptr;
    // 메뉴 바 — 항목 command_id = m_menuActions 의 차례 + 1 (만들 때마다 같은 차례)
    struct MenuAction {
        enum class Kind : u8 { Command, Pane, Preset };
        Kind kind = Kind::Command;
        std::string text; // 명령 id · 프리셋 이름
        gui::DockPaneId pane = 0;
    };
    void openHierarchyContext(); // 목록 패널의 오른쪽 누르기 → 맥락 메뉴 (UI-R3-11)
    void openPanelMenu();        // 패널이 PanelContext::menu 에 남긴 메뉴 (UI-R3-01 — 프로젝트 탐색기)
    // 탐색기 줄을 목록 밖에 놓았다 (UI-R3-10) — UI 디자이너면 여기서, 장면이면 DropAssetOnScene (앱), 그 밖은 탐색기 상태 줄
    [[nodiscard]] std::optional<WorkspaceIntent> dropProjectFile(const WorkspaceIntent& drop);

    const services::CommandService* m_commands = nullptr;
    std::vector<MenuAction> m_menuActions;
    // 맥락 메뉴의 항목 → 의도 (UI-R3-11). id = kContextBase + 차례 — 메뉴 바의 id (m_menuActions 는 frame 마다 다시 만든다) 와 겹치지 않게
    static constexpr u32 kContextBase = 0x10000;
    std::vector<WorkspaceIntent> m_contextActions;
    // 패널 메뉴의 항목 → 그 패널의 일 (id = kPanelMenuBase + 차례)
    static constexpr u32 kPanelMenuBase = 0x20000;
    std::vector<std::function<void()>> m_panelMenuRuns;
    std::optional<WorkspaceIntent> m_externalDrop; // 바깥 파일 놓기 (ADR-0275) — 다음 takeIntent 가 먼저
    CommandPalette* m_palette = nullptr; // m_dock 의 떠 있는 창이 소유
    std::vector<gui::MenuBarItem> m_menus;
    bool m_noticesShown = false; // 알림이 처음 생겨 한 번 보이게 했다
    bool m_recoveryShown = false; // 복구 제안을 보이게 했다 (제안이 사라지면 거짓)
    u64 m_shown = ~u64{0};       // 보이는 패널 (비트 = 패널 id — 1 ~ 21)
    std::vector<std::byte> m_fresh; // 패널이 모두 한 그룹인 처음 배치 (프리셋은 여기서 시작한다)
};

} // namespace sbx::editor::gui
