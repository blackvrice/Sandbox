#pragma once
// Dock 작업 공간 (UI-R2-05) — GraphicsUI DockLayout (분할 · 탭 · 저장 바이트 — 그리기 없는 모델) 위의 Studio 작업 공간 한 OS 창.
//
//   패널         IUiScreen 하나 = UiHost 하나 (패널마다 자기 트리 · 입력 · 포커스 — Core 컨트롤을 그대로 쓴다). 그룹의 활성 탭만 배치 · 그린다
//   크롬         배경 · 탭 줄 · 탭 · 분할선 — 그리기 명령 묶음 (UI 단위)
//   입력         탭 누르기 = 고르기 · 끌기 = 옮기기 (놓을 자리: 탭 줄 = 그 탭 앞 · 뒤, 그룹 가장자리 25 % = 상 · 하 · 좌 · 우 분할, 가운데 = 그
//                그룹의 탭), 분할선 끌기 = 비율, Esc · 창 포커스 잃음 = 끌기 취소, Ctrl+PageUp · PageDown = 그룹 안 탭 순회.
//                내용 영역의 포인터 · 휠은 그 패널 호스트로 (좌표를 내용 원점 기준으로), 키 · 글자는 포커스된 패널로
//   분리 창      DockLayout 은 안다 (undock) — 다중 OS 창 (S-01) 이 없어 지금은 쓰지 않는다 (UI-R2-06)
//   아래 띠      setFooter — 도킹 밖, 창 아래 고정 높이의 화면 하나 (상태 표시줄 — ADR-0189). 포인터만 (키 포커스를 받지 않는다),
//                frame() 의 panes 에 kFooterPane 으로 (도킹은 그만큼 위에서 배치)
//   메뉴 바      setMenuBar (ADR-0215) — 창 맨 위 고정 높이 띠. 펼친 메뉴 · 하위 메뉴의 배치 · 입력 · 그리기는 GraphicsUI OverlayManager
//                (바깥 누르기 · Esc · ←→ 다음 메뉴 · ↑↓ · Enter), 띠 · 띠 위 누르기 · 메뉴가 열린 동안 띠 위로 옮기면 그 메뉴는 여기. F10 = 첫
//                메뉴. 도킹은 띠 아래에서 배치 (배치 결과를 띠 높이만큼 옮겨 둔다 — 입력 · 그리기 · 시험이 쓰는 좌표 그대로). 메뉴가 열린 동안
//                포인터 · 키 · 글자는 메뉴가 먼저 (패널로 가지 않는다). 고른 항목의 command_id 는 takeMenuCommand
//   툴바         setToolbar (ADR-0229) — 메뉴 바 아래 고정 높이 띠 (Toolbar 화면 — GraphicsUI Button). 포인터만 (아래 띠처럼), 누른 단추의
//                command_id 는 메뉴 바와 같은 takeMenuCommand. 빈 목록 = 띠 없음. 도킹은 그 아래에서 배치
//   맥락 메뉴    openContextMenu (ADR-0220) — 같은 OverlayManager 의 context_menu (메뉴 바가 없어도). 고른 항목은 같은 takeMenuCommand
//   떠 있는 창   openModal (ADR-0227) — 도킹 위 가운데 (위에서 15 %) 에 화면 하나 (명령 팔레트). 열린 동안 키 · 글자 · 포인터는 모두 그 창으로
//                (펼친 메뉴가 먼저), 창 밖 누르기 = 닫기. 닫기 (closeModal) 는 다음 feed · frame 에 — 창이 자기 이벤트 안에서 닫아도 된다
//   통과 패널    setPassthrough — 그 패널이 활성인 그룹의 내용 칸 (과 창 전체 바탕) 을 칠하지 않는다. 먼저 그린 월드가 보이고, 그 칸 위의
//                포인터 · 그 패널에 포커스가 있을 때의 키는 앱이 게임 · 편집으로 보낸다 (wantsPointer · wantsKeyboard — ADR-0179)
//
// ImGui · Render 를 모른다 — 그리기는 앱의 렌더 어댑터가 draw() 결과로 (크롬 → 패널 DisplayList (원점 이동) → 끌기 미리보기).

#include <memory>
#include <utility>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <graphics-ui/core/docking.hpp>
#include <graphics-ui/core/overlay.hpp>

#include "editor/gui/Toolbar.hpp"
#include "editor/services/StudioTokens.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::editor::gui {

namespace gui = graphics_ui::core;

struct DockPaneSpec {
    gui::DockPaneId id = 0;
    std::string title;
    std::unique_ptr<uihost::IUiScreen> screen;
};

struct WorkspaceDraw {
    struct Pane {
        gui::DockPaneId id = 0;
        const gui::DisplayList* list = nullptr; // 패널 기준 UI 단위 — origin 만큼 옮겨 그린다
        gui::LayoutPoint origin;
    };
    std::vector<gui::RenderCommand> chrome;  // UI 단위
    std::vector<Pane> panes;
    std::vector<gui::RenderCommand> overlay; // 끌기 중 놓을 자리 (UI 단위)
};

struct DockDropTarget {
    gui::DockPaneId target = 0;
    gui::DockSide side = gui::DockSide::tab_after;
    gui::LayoutRect preview; // 놓으면 그 패널이 차지할 대략의 자리 (UI 단위)
};

class DockWorkspace {
public:
    static constexpr gui::DockPaneId kFooterPane = 0xFFFFFFFFu; // 아래 띠 (도킹 패널 id 와 겹치지 않는다)
    static constexpr gui::DockPaneId kModalPane = 0xFFFFFFFEu;  // 떠 있는 창 (명령 팔레트 — ADR-0227)
    static constexpr gui::DockPaneId kToolbarPane = 0xFFFFFFFDu; // 툴바 띠 (ADR-0229)
    static constexpr double kMenuBarHeight = 28.0;              // 메뉴 바 (GraphicsUI MenuMetrics 와 같다)
    static constexpr double kMenuItemWidth = 80.0;              // 메뉴 칸 폭 (같다 — OverlayManager 가 이 폭으로 펼친 메뉴를 놓는다)

    [[nodiscard]] static Expected<std::unique_ptr<DockWorkspace>> create(const uihost::ITextMeasure& text,
                                                                         std::vector<DockPaneSpec> panes);
    ~DockWorkspace();
    DockWorkspace(const DockWorkspace&) = delete;
    DockWorkspace& operator=(const DockWorkspace&) = delete;

    [[nodiscard]] gui::DockLayout& layout() noexcept { return *m_layout; }
    void setTheme(services::StudioTheme theme) noexcept { m_theme = theme; }
    void setCompact(bool compact) noexcept { m_compact = compact; }
    void setScale(f32 scale) noexcept { m_scale = scale > 0.f ? scale : 1.f; }
    [[nodiscard]] f32 scale() const noexcept { return m_scale; }
    void setClipboard(const uihost::Clipboard& clipboard);
    void setPassthrough(gui::DockPaneId id, bool passthrough);
    // 아래 띠 (높이 = UI 단위). 다시 부르면 바꾼다, nullptr = 없앤다
    Expected<void> setFooter(std::unique_ptr<uihost::IUiScreen> screen, double height);
    // 마지막 frame 의 아래 띠 자리 (UI 단위 — 없으면 0 크기)
    [[nodiscard]] gui::LayoutRect footerBounds() const noexcept { return m_footerBounds; }
    // 떠 있는 창 (ADR-0227) — 크기는 논리 단위 (창보다 크면 줄인다). 열린 것이 있으면 바꾼다
    Expected<void> openModal(std::unique_ptr<uihost::IUiScreen> screen, gui::LayoutSize size);
    void closeModal() noexcept { m_modalClose = true; } // 다음 feed · frame 에 닫는다
    [[nodiscard]] bool modalOpen() const noexcept { return m_modal != nullptr && !m_modalClose; }
    [[nodiscard]] gui::LayoutRect modalBounds() const noexcept { return m_modalBounds; }
    // 메뉴 바 (ADR-0215) — 빈 목록 = 띠 없음. 같은 목록이면 아무 일도 하지 않는다 (frame 마다 불러도 된다 — 켜짐 · 체크가 바뀌면 다음에 펼칠
    // 때부터). 고른 항목의 command_id 는 takeMenuCommand 가 한 번 돌려준다
    Expected<void> setMenuBar(std::vector<gui::MenuBarItem> menus);
    // 툴바 (ADR-0229) — 빈 목록 = 띠 없음. 같은 목록이면 아무 일도 하지 않는다 (frame 마다 불러도 된다). 단추 · 구분선의 모양이 바뀔 때만
    // 다시 mount 한다 (켜짐 · 글만 바뀌면 그 자리 — hover 를 잃지 않는다). 누른 단추의 command_id 는 takeMenuCommand
    Expected<void> setToolbar(std::vector<ToolbarItem> items);
    [[nodiscard]] const Toolbar* toolbar() const noexcept { return m_toolbarScreen; }
    [[nodiscard]] gui::LayoutRect toolbarBounds() const noexcept { return m_toolbarBounds; } // 마지막 frame (UI 단위 — 없으면 0 크기)
    [[nodiscard]] std::optional<u32> takeMenuCommand() noexcept { return std::exchange(m_menuCommand, std::nullopt); }
    [[nodiscard]] bool menuOpen() const noexcept;
    [[nodiscard]] std::optional<usize> openMenu() const noexcept; // 펼친 맨 위 메뉴의 차례
    [[nodiscard]] gui::LayoutRect menuTitleBounds(usize index) const noexcept; // 띠 위 그 메뉴 칸 (UI 단위)
    [[nodiscard]] std::vector<gui::OverlayLayerSnapshot> menuLayers() const;   // 펼친 메뉴들 (시험)
    [[nodiscard]] bool passthrough(gui::DockPaneId id) const;
    // 이 포인터 (창 논리 좌표) 를 작업 공간이 가져가나 — 그룹 · 분할선 위이고 통과 칸 밖, 또는 끄는 중 (지난 frame 의 배치)
    // 누른 채면 누른 자리의 주인 (통과 패널 = 게임 · 그 밖 = 작업 공간) 이 놓을 때까지 (ADR-0187)
    [[nodiscard]] bool wantsPointer(gui::LayoutPoint logical) const;
    // 키를 작업 공간이 가져가나 — 포커스 패널이 통과 패널이 아니다
    [[nodiscard]] bool wantsKeyboard() const;

    void feed(std::span<const platform::PlatformEvent> events);
    // logical = 창의 논리 크기. 반환 포인터는 다음 frame 까지 유효
    Expected<const WorkspaceDraw*> frame(gui::LayoutSize logical);

    [[nodiscard]] uihost::TextInputState textInput() const;
    [[nodiscard]] bool textFocused() const;
    [[nodiscard]] gui::DockPaneId focusedPane() const noexcept { return m_focus; }
    // 그 패널을 그 그룹의 앞 탭으로 하고 키 · 글자를 그 패널로 (IDE 가 파일을 열면 편집기로 — ADR-0217). 모르는 패널이면 false
    bool focusPane(gui::DockPaneId id);
    [[nodiscard]] bool dragging() const noexcept { return m_dragging; }
    // 탭을 누르고 있거나 · 끌거나 · 분할선을 끄는 중 (배치 저장은 놓은 뒤에)
    [[nodiscard]] bool interacting() const noexcept { return m_dragging || m_divider.has_value() || m_pressTab != 0; }
    [[nodiscard]] const std::optional<DockDropTarget>& dropTarget() const noexcept { return m_drop; }
    [[nodiscard]] const gui::DockFrame* lastFrame() const noexcept { return m_frame ? &*m_frame : nullptr; }
    // 맥락 메뉴 (ADR-0220) — 메뉴 바와 같은 OverlayManager (바깥 누르기 · Esc 닫기 · ↑↓ Enter). at = 창 논리 좌표 (없으면 마지막 포인터
    // 자리). 고른 항목의 command_id 는 메뉴 바와 같이 takeMenuCommand 로 — 소비자는 두 쪽의 id 를 겹치지 않게 둔다
    bool openContextMenu(std::vector<gui::MenuItem> items, std::optional<gui::LayoutPoint> at = std::nullopt);
    [[nodiscard]] gui::LayoutPoint pointer() const noexcept { return m_pointer; } // 마지막 포인터 자리 (창 논리 좌표)
    // 툴팁 (UI-R3-11) — 포인터가 kTooltipFrames frame 머물면 그 자리 아래에 떠 있는 안내 (OverlayKind::tooltip 과 같은 겹침 — 메뉴 ·
    // 떠 있는 창 · 끌기 중에는 없다, 누르기 · 키 · 휠은 그 자리에서 다시 움직일 때까지 숨긴다). 글 = 이번 frame 의 setTooltip (패널이
    // 고른 안내 — frame 마다 다시), 없으면 툴바 단추의 안내 (Toolbar::hint). frame 차례로 세어 결정적이다
    static constexpr u32 kTooltipFrames = 30;
    void setTooltip(std::string text) { m_tooltipText = std::move(text); }
    [[nodiscard]] const std::string& tooltip() const noexcept { return m_tooltipShown; } // 마지막 frame 에 그린 글 (없으면 빈 글)
    [[nodiscard]] gui::LayoutRect tooltipBounds() const noexcept { return m_tooltipBounds; }
    // 그 패널의 내용 칸 (마지막 배치 — 창 논리 좌표). 보이지 않으면 nullopt
    [[nodiscard]] std::optional<gui::LayoutRect> paneContent(gui::DockPaneId id) const;
    // 지금 배치에서 보이는 패널 — 그룹마다 앞 탭 · 떠 있는 패널 · 띠 (kFooterPane). 마지막 frame 이 아니라 지금의 배치라
    // feed 가 탭을 바꾼 frame 에도 맞다 (UI-R3-12 — 앱은 보이는 패널의 모델만 만든다). 배치를 못 하면 모든 패널
    [[nodiscard]] std::vector<gui::DockPaneId> shownPanes() const;
    [[nodiscard]] uihost::UiHost* paneHost(gui::DockPaneId id) const;
    [[nodiscard]] uihost::IUiScreen* paneScreen(gui::DockPaneId id) const;
    [[nodiscard]] std::string paneTitle(gui::DockPaneId id) const; // 탭 이름 (없으면 빈 글)

    [[nodiscard]] Expected<std::vector<std::byte>> save() const;
    Expected<void> restore(std::span<const std::byte> bytes);

private:
    struct Pane {
        gui::DockPaneId id = 0;
        std::string title;
        std::unique_ptr<uihost::IUiScreen> screen;
        std::unique_ptr<uihost::UiHost> host;
        bool passthrough = false;
    };
    DockWorkspace(const uihost::ITextMeasure& text) noexcept : m_text(text) {}

    [[nodiscard]] Pane* pane(gui::DockPaneId id) const;
    [[nodiscard]] gui::DockMetrics metrics() const noexcept;
    [[nodiscard]] const gui::DockGroupBox* groupAt(gui::LayoutPoint p) const;
    [[nodiscard]] const gui::DockTabBox* tabAt(gui::LayoutPoint p) const;
    [[nodiscard]] std::optional<DockDropTarget> dropAt(gui::LayoutPoint p) const;
    void forward(gui::DockPaneId id, const platform::PlatformEvent& e);
    [[nodiscard]] bool inFooter(gui::LayoutPoint p) const;
    [[nodiscard]] bool inToolbar(gui::LayoutPoint p) const;
    void cycleTab(int step);
    [[nodiscard]] double menuBarHeight() const noexcept { return m_menus.empty() ? 0.0 : kMenuBarHeight; }
    [[nodiscard]] bool inMenuBar(gui::LayoutPoint p) const noexcept { return !m_menus.empty() && p.y >= 0 && p.y < kMenuBarHeight; }
    [[nodiscard]] std::optional<usize> menuAt(gui::LayoutPoint p) const noexcept;
    void shiftFrame(gui::DockFrame& f) const; // 도킹 배치를 띠 아래로
    bool openMenuAt(usize index);
    // 메뉴가 받은 이벤트면 true (패널 · 도킹으로 보내지 않는다)
    bool menuEvent(const platform::PlatformEvent& e);

    const uihost::ITextMeasure& m_text;
    uihost::Clipboard m_clipboard;
    std::unique_ptr<gui::DockLayout> m_layout;
    std::vector<Pane> m_panes;
    std::unique_ptr<Pane> m_footer; // 아래 띠 (도킹 밖 — DockLayout 은 모른다)
    std::unique_ptr<Pane> m_modal;  // 떠 있는 창 (ADR-0227)
    gui::LayoutSize m_modalSize;
    gui::LayoutRect m_modalBounds;
    bool m_modalClose = false;
    void dropModal();               // 닫기를 실행 (feed · frame 처음)
    bool modalEvent(const platform::PlatformEvent& e); // 열린 동안 — 받았으면 true
    double m_footerHeight = 0;
    gui::LayoutRect m_footerBounds;
    std::unique_ptr<Pane> m_toolbar; // 툴바 띠 (ADR-0229 — 도킹 밖)
    Toolbar* m_toolbarScreen = nullptr;
    gui::LayoutRect m_toolbarBounds;
    double m_dockTop = 0; // 도킹의 위 끝 = 메뉴 바 + 툴바 (마지막 frame)
    std::unique_ptr<gui::OverlayManager> m_overlay; // 메뉴 바의 펼친 메뉴 (ADR-0215)
    std::vector<gui::MenuBarItem> m_menus;
    std::optional<u32> m_menuCommand;
    gui::LayoutSize m_fullViewport; // 마지막 frame 의 창 전체 (UI 단위 — 펼친 메뉴의 자리)
    std::string m_tooltipText;      // 이번 frame 에 받은 안내 (frame 이 비운다)
    std::string m_tooltipShown;
    gui::LayoutRect m_tooltipBounds;
    gui::LayoutPoint m_restAt;      // 포인터가 머문 자리 (3 단위 넘게 움직이면 다시 센다)
    u32 m_restFrames = 0;
    bool m_tooltipHidden = false;   // 누르기 · 키 뒤 — 다시 움직일 때까지
    std::optional<gui::DockFrame> m_frame;
    gui::LayoutSize m_lastViewport; // 마지막 frame 의 크기 (UI 단위) — 분할선을 끄는 동안 다시 배치할 때
    WorkspaceDraw m_draw;
    services::StudioTheme m_theme = services::StudioTheme::Dark;
    bool m_compact = false;
    f32 m_scale = 1.f;
    gui::DockPaneId m_focus = 0;

    // 포인터 상태 (UI 단위)
    gui::LayoutPoint m_pointer;
    std::optional<gui::DockDividerBox> m_divider; // 끌고 있는 분할선
    gui::DockPaneId m_pressTab = 0;              // 누른 탭 (끌기 전)
    gui::LayoutPoint m_pressAt;
    bool m_dragging = false;
    std::optional<DockDropTarget> m_drop;
    gui::DockPaneId m_capture = 0; // 내용 영역에서 누른 패널 — 뗄 때까지 그 패널로
};

} // namespace sbx::editor::gui
