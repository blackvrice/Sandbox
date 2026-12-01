#pragma once
// 툴바 (ADR-0229 — UI-R2-04 의 남은 것 · IDE-P3-06) — DockWorkspace 메뉴 바 아래 띠의 화면. 단추는 GraphicsUI Button (누르기 · hover · 누름 —
// 떼면 실행), 구분선, 오른쪽 끝에 hover 한 단추의 안내 (이름 · 단축키). 포인터만 받는다 (키 포커스 없음 — 같은 일은 메뉴 · 단축키 · 팔레트로).
// 고른 단추의 command_id 는 pick 으로 (DockWorkspace 는 메뉴 바와 같은 takeMenuCommand 로 넘긴다). 꺼진 단추는 흐리게 · 누르지 못한다.

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <graphics-ui/core/controls.hpp>

#include "editor/services/StudioTokens.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::editor::gui {

namespace gui = graphics_ui::core;

struct ToolbarItem {
    u32 command_id = 0; // 0 = 구분선
    std::string label;
    std::string hint;   // hover 안내 ("저장 · Ctrl+S")
    bool enabled = true;
    bool checked = false; // 켜진 토글 (눌린 모양)
    bool operator==(const ToolbarItem&) const = default;
};

class Toolbar final : public uihost::IUiScreen {
public:
    static constexpr double kHeight = 34.0;

    // theme 는 빌린다
    Toolbar(const services::StudioTheme& theme, std::function<void(u32 commandId)> pick);

    // 단추 · 구분선의 차례 · 수가 바뀌었으면 true (호스트에 다시 mount 해야 한다). 글 · 켜짐 · 토글만 바뀌면 그 자리에서
    bool setItems(std::vector<ToolbarItem> items);
    [[nodiscard]] const std::vector<ToolbarItem>& items() const noexcept { return m_items; }
    [[nodiscard]] std::optional<gui::LayoutRect> itemBounds(usize index) const; // 띠 기준 (그린 뒤)
    [[nodiscard]] std::optional<usize> hovered() const;                         // hover 한 단추 차례
    [[nodiscard]] std::string hint() const;                                    // 오른쪽 끝의 안내 (hover 없으면 빈 글)

    Expected<void> mount(uihost::UiHost& host) override;
    Expected<void> layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) override;
    Expected<void> paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) override;

private:
    struct Slot {
        gui::ComponentHandle node;
        std::unique_ptr<gui::Button> button; // 구분선은 없다
        gui::LayoutRect bounds;
    };
    [[nodiscard]] static bool sameShape(const std::vector<ToolbarItem>& a, const std::vector<ToolbarItem>& b);

    const services::StudioTheme& m_theme;
    std::function<void(u32)> m_pick;
    std::vector<ToolbarItem> m_items;
    std::vector<Slot> m_slots;
    uihost::UiHost* m_host = nullptr;
    gui::ComponentHandle m_root, m_hintNode;
};

} // namespace sbx::editor::gui
