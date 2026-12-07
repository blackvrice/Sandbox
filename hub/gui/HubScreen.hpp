#pragma once
// GenesyraHub 의 GraphicsUI 화면 (APP-E-01, ADR-0246). 데이터 · 행동은 hub::services::HubService — 화면은 보이고 고르고 부른다.
//
// 화면: 제목 · 판 | 갈래 탭 (프로그램 · 프로젝트 · 게임 · 서버 · 계정 · 스토어) | 목록 (ListView — 휠 · ↑↓ · Home · End · Enter = 첫 행동 ·
// F5 = 새로 고침 · 클릭 · 같은 행 두 번 = 첫 행동) | 갈래의 행동 단추 (최대 셋) · 새로 고침 · 종료 | 결과 줄 | 경고 줄.
// 갈래를 바꾸면 행동 단추의 글 · 쓸 수 있는지만 바뀐다 (트리는 그대로 — 다시 마운트하지 않는다).

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <graphics-ui/core/controls.hpp>
#include <graphics-ui/core/scroll.hpp>

#include "editor/services/StudioTokens.hpp"
#include "hub/services/HubService.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::hub::gui {

namespace gui = graphics_ui::core;
using services::HubSection;

class HubScreen final : public uihost::IUiScreen {
public:
    static constexpr double kRowHeight = 50.0;
    static constexpr usize kActionSlots = 3;

    // 시험 · 자동화가 컴포넌트를 찾는 이름
    enum class Part : u8 { Tab, List, Action, Refresh, Quit };

    // service 는 화면보다 오래 산다. version = 제목 옆 판 (Hub 자신)
    HubScreen(services::HubService& service, std::string version);

    void setTheme(editor::services::StudioTheme theme) noexcept { m_theme = theme; }
    // 새로 고침 단추 · F5 가 판도 묻는가 (창 모드 = 예, 헤드리스 시험은 아니어도 된다)
    void setProbeOnRefresh(bool probe) noexcept { m_probeOnRefresh = probe; }

    void selectSection(HubSection section);
    [[nodiscard]] HubSection section() const noexcept { return m_section; }
    // 지금 갈래의 목록 항목 수 · 고른 차례 (서비스 목록의 index)
    [[nodiscard]] usize rowCount() const noexcept;
    [[nodiscard]] std::optional<usize> selected() const noexcept;
    void select(usize row);
    // 갈래의 행동 단추 글 (빈 글 = 그 칸 없음) · 쓸 수 있는가
    [[nodiscard]] std::string actionLabel(usize slot) const;
    [[nodiscard]] bool actionEnabled(usize slot) const;
    // 행동 (단추 · Enter · 시험)
    void runAction(usize slot);
    void refresh();
    [[nodiscard]] const std::string& status() const noexcept { return m_status; }
    [[nodiscard]] bool statusFailed() const noexcept { return m_failed; }
    [[nodiscard]] bool quitRequested() const noexcept { return m_quit; }

    // index = Tab (갈래 차례) · Action (칸)
    [[nodiscard]] std::optional<gui::ComponentHandle> handleOf(Part part, usize index = 0) const;

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree,
                          std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

private:
    enum class Role : u8 { Root, Title, Version, Tabs, Tab, List, Bar, Action, Refresh, Quit, Message, Warning };
    struct Node {
        Role role = Role::Root;
        usize index = 0; // Tab: 갈래 차례, Action: 칸
        gui::ComponentHandle handle;
        std::unique_ptr<gui::Button> button;
        gui::LayoutRect bounds;
    };
    struct Row {
        std::string title;
        std::string detail;
        std::string badge;
        u8 badgeTone = 0; // 0 흐림 · 1 좋음 · 2 경고 · 3 오류
        bool dim = false;
    };

    [[nodiscard]] std::string textOf(const Node& n) const;
    [[nodiscard]] Row rowOf(usize index) const;
    [[nodiscard]] const Node* nodeOf(gui::ComponentHandle h) const;
    void rebuildRows(); // 갈래 · 데이터가 바뀌면 — 키 = 차례
    void moveSelection(std::ptrdiff_t delta, bool toEnd = false, bool toStart = false);
    void activate(const Node& n);
    void setStatus(services::HubResult r);
    gui::EventReply listEvent(const gui::RoutedEvent& ev);

    services::HubService& m_service;
    std::string m_version;
    editor::services::StudioTheme m_theme = editor::services::StudioTheme::Dark;
    bool m_probeOnRefresh = true;
    HubSection m_section = HubSection::Programs;
    std::string m_status;
    bool m_failed = false;
    bool m_quit = false;
    uihost::UiHost* m_host = nullptr;
    std::vector<Node> m_nodes;
    gui::ListView m_list;
    std::vector<gui::ListItemKey> m_keys;
    std::optional<gui::ListItemKey> m_pressKey;
    bool m_pressWasSelected = false; // 이미 고른 행을 다시 눌렀다 — 떼면 첫 행동 (첫 번째 누름은 고르기만)
};

} // namespace sbx::hub::gui
