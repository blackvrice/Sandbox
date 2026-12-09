#pragma once
// Player 화면 (GraphicsUI — ImGui 대체 3 단계, ADR-0288): 받는 사람의 홈 (게임 파일 열기 · 최근 게임 — v0.8 NG-03, ADR-0121) · 열지
// 못했을 때의 오류 화면 (무엇이 · 무엇을 하면 · 자세히 · 보고 묶음) · "알림" 카드 (안전 모드 · 깨진 설정 · 새 버전 — 게임 안에서도).
// 예전 ImGui 화면 (PlayerScreens · NoticesPanel) 과 같은 데이터 · 같은 행동 (PlayerAction — PlayerApplication 이 같은 처리).
//
// 게임 앱 층 (GenesyraClientGame) — GraphicsUI Core · uihost · 디자인 토큰 (theme/) 만. 제작 코드 (editor/gui 의 공용 컨트롤) 는 모른다
// (ADR-0250) — 단추 · 글자 칸은 이 파일에서 Core 컨트롤로 그린다.
//
//   Home    제목 · 판 | 경로 칸 + [열기] | 결과 줄 | 최근 게임 (줄을 누르면 연다 · [빼기]) | [끝내기]
//   Error   제목 · 할 일 | 자세히 (줄 바꿈) | [보고 묶음 만들기] [다른 게임 열기] [끝내기] | 보고 묶음 경로
//   World   (게임 화면 위) 알림 카드만 — 바탕을 칠하지 않는다 (월드가 비친다)
// 알림이 있고 열려 있으면 세 모드 모두 오른쪽 위에 카드 ([닫기]).
// 홈 · 오류는 창보다 길면 세로로 스크롤한다 (휠 · 포커스가 옮겨 가면 그 부분이 보이게 — 예전 ImGui 화면의 BeginChild 와 같다).

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <graphics-ui/core/controls.hpp>

#include "appservices/PlayerLibrary.hpp"
#include "apps/client/player/PlayerScreens.hpp"
#include "theme/DesignTokens.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::client {

namespace gui = graphics_ui::core;

enum class PlayerScreenMode : u8 { Home, Error, World };

struct PlayerScreenModel {
    PlayerScreenMode mode = PlayerScreenMode::Home;
    std::string version;
    std::vector<apps::RecentGame> recent; // Home
    std::optional<apps::PlayError> error; // Error
    std::string message;                  // 결과 줄 (Home)
    bool failed = false;
    std::string reportPath;              // Error — 만든 보고 묶음 (비면 단추를 쓸 수 있다)
    std::vector<std::string> notices;    // 알림 (비거나 닫혔으면 카드 없음)
    bool noticesOpen = true;

    bool operator==(const PlayerScreenModel&) const = default;
};

class PlayerScreen final : public uihost::IUiScreen {
public:
    static constexpr gui::FontId kFont = 1;

    enum class Part : u8 { Path, Open, Quit, Report, Back, CloseNotices };

    // 같으면 아무것도. 모양 (모드 · 줄 수 · 알림) 이 바뀌면 true — 부르는 쪽이 setScreen 으로 다시 마운트한다 (쓰던 경로 글자는 남는다)
    [[nodiscard]] bool setModel(PlayerScreenModel model);
    [[nodiscard]] const PlayerScreenModel& model() const noexcept { return m_model; }
    [[nodiscard]] const std::string& pathText() const noexcept { return m_path; }
    // 이번 frame 에 고른 것 (한 번 읽으면 비운다). CloseNotices 는 PlayerAction 이 아니라 따로
    [[nodiscard]] std::optional<PlayerAction> takeAction();
    [[nodiscard]] bool takeCloseNotices();
    // 화면 위에 그린 상자 (월드 모드 — 이 자리의 포인터는 게임에 주지 않는다)
    [[nodiscard]] bool covers(double x, double y) const noexcept;
    // 홈 · 오류의 세로 스크롤 (UI 단위) — 내용이 창보다 길 때만 범위가 있다 (지난 frame 의 배치로)
    [[nodiscard]] double scrollOffset() const noexcept { return m_scroll; }
    [[nodiscard]] double scrollRange() const noexcept { return m_scrollRange; }

    // 시험 · 자동화: 부분의 컴포넌트 (최근 게임 줄 · 빼기는 index)
    [[nodiscard]] std::optional<gui::ComponentHandle> handleOf(Part part) const;
    [[nodiscard]] std::optional<gui::ComponentHandle> gameRow(usize index) const;
    [[nodiscard]] std::optional<gui::ComponentHandle> forgetRow(usize index) const;

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;
    [[nodiscard]] std::vector<gui::LayoutScroll> scrolls() const override;

private:
    enum class Role : u8 {
        Root, Column, Title, Subtitle, PathRow, Path, Open, Message, Heading, Empty, GameRow, Game, Forget, Detail, Buttons,
        Report, Back, Quit, ReportPath, Notices, NoticesHead, NoticesTitle, CloseNotices, Notice,
    };
    struct Node {
        Role role = Role::Root;
        usize index = 0;
        gui::ComponentHandle handle{};
        gui::LayoutRect bounds{};
        std::unique_ptr<gui::Button> button;
    };

    [[nodiscard]] std::string textOf(const Node& n) const;
    [[nodiscard]] double emOf(Role role) const noexcept;
    [[nodiscard]] double columnWidth() const noexcept;
    void activate(const Node& n);
    gui::EventReply pathEvent(const gui::RoutedEvent& ev);
    void editPath(std::string_view text);
    [[nodiscard]] std::vector<std::string> wrapped(const std::string& text, double em, double width) const;
    [[nodiscard]] std::optional<gui::ComponentHandle> columnHandle() const noexcept;
    [[nodiscard]] static bool insideColumn(Role role) noexcept;
    bool scrollBy(double delta);
    void updateScroll(const gui::LayoutFrame& frame, std::optional<gui::ComponentHandle> focus);

    PlayerScreenModel m_model;
    std::vector<Node> m_nodes;
    uihost::UiHost* m_host = nullptr;
    std::string m_path;
    std::unique_ptr<gui::TextInput> m_pathInput;
    std::optional<PlayerAction> m_action;
    bool m_closeNotices = false;
    gui::LayoutSize m_viewport{};
    double m_scroll = 0.0;      // 본문 열의 내용 오프셋 (홈 · 오류)
    double m_scrollRange = 0.0; // 열 안 내용의 아래 끝 - 열 상자의 아래 끝 (0 이상)
    std::optional<gui::ComponentHandle> m_revealed; // 마지막으로 보이게 한 포커스 — 바뀔 때만 따라간다 (휠로 옮긴 자리를 되돌리지 않게)
};

} // namespace sbx::client
