#pragma once

#include <graphics-ui/core/application_host.hpp>
#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>
#include <graphics-ui/core/render.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace graphics_ui::core {

using OverlayId = std::uint64_t;

enum class OverlayKind : std::uint8_t {
    popup = 0,
    context_menu,
    menu_dropdown,
    submenu,
    modal,
    tooltip,
};

enum class MenuItemKind : std::uint8_t {
    action = 0,
    separator,
    submenu,
    checkbox,
};

struct MenuItem {
    std::uint32_t command_id{};
    std::string label;
    MenuItemKind kind{MenuItemKind::action};
    bool enabled{true};
    bool checked{false};
    std::optional<KeyChord> shortcut;
    std::vector<MenuItem> submenu;
    bool operator==(const MenuItem&) const = default;
};

struct MenuBarItem {
    std::uint32_t menu_id{};
    std::string label;
    std::vector<MenuItem> items;
    bool enabled{true};
    bool operator==(const MenuBarItem&) const = default;
};

struct MenuMetrics {
    double item_height = 28.0;
    double separator_height = 9.0;
    double min_width = 160.0;
    double padding = 4.0;
    double menu_bar_height = 28.0;
    double menu_bar_item_width = 80.0;
};

struct OverlayPlacement {
    LayoutRect anchor;
    LayoutSize preferred_size;
    LayoutSize viewport;
    bool prefer_right{}; // true: 서브메뉴처럼 우측 배치 우선, false: 드롭다운/컨텍스트처럼 하단 배치 우선.
};

struct OverlayLayerSnapshot {
    OverlayId id{};
    OverlayKind kind{};
    LayoutRect bounds;
    std::optional<std::size_t> highlighted_index;
    std::size_t item_count{};
    bool dismiss_on_outside_click{true};
    bool operator==(const OverlayLayerSnapshot&) const = default;
};

struct OverlayEventResult {
    bool consumed{};
    std::optional<std::uint32_t> activated_command_id;
    std::optional<ComponentHandle> restore_focus;
    bool stack_closed{};
    bool operator==(const OverlayEventResult&) const = default;
};

struct OverlayRenderStyle {
    RenderColor panel_background{0x24, 0x29, 0x33, 0xFF};
    RenderColor panel_border{0x47, 0x55, 0x69, 0xFF};
    RenderColor highlight_background{0x25, 0x63, 0xEB, 0xFF};
    RenderColor text_color{0xF8, 0xFA, 0xFC, 0xFF};
    RenderColor disabled_text_color{0x94, 0xA3, 0xB8, 0xFF};
    RenderColor separator_color{0x47, 0x55, 0x69, 0xFF};
    FontId font{1};
    double font_size = 13.0;
};

// 뷰포트 경계 내에서 오버레이가 잘리지 않도록 반전(flip)·클램프한 사각형을 계산한다.
[[nodiscard]] Result<LayoutRect> computeOverlayBounds(const OverlayPlacement& placement) noexcept;

// OS 독립 MenuBar / ContextMenu / Submenu / Popup 스택 관리자.
// 최상위(topmost) 라우팅 우선순위, 바깥 클릭 닫기, Esc 계층 닫기, 단축키, 포커스 복원을 보장한다.
class OverlayManager {
public:
    [[nodiscard]] static Result<std::unique_ptr<OverlayManager>> create(MenuMetrics metrics = {});

    OverlayManager(const OverlayManager&) = delete;
    OverlayManager& operator=(const OverlayManager&) = delete;
    ~OverlayManager() noexcept;

    [[nodiscard]] bool hasOpenOverlays() const noexcept;
    [[nodiscard]] std::size_t depth() const noexcept;
    [[nodiscard]] std::optional<OverlayId> topmost() const noexcept;
    [[nodiscard]] std::optional<ComponentHandle> savedFocus() const noexcept;
    [[nodiscard]] std::vector<OverlayLayerSnapshot> layers() const;

    // 상단 MenuBar 설정 및 열기.
    [[nodiscard]] Result<void> setMenuBar(std::span<const MenuBarItem> menus);
    [[nodiscard]] Result<OverlayId> openMenuBarMenu(
        std::size_t menu_index,
        LayoutSize viewport,
        std::optional<ComponentHandle> restore_focus = std::nullopt);

    // 컨텍스트 메뉴 및 일반 팝업 열기.
    [[nodiscard]] Result<OverlayId> openContextMenu(
        LayoutPoint position,
        LayoutSize viewport,
        std::span<const MenuItem> items,
        std::optional<ComponentHandle> restore_focus = std::nullopt);

    [[nodiscard]] Result<OverlayId> openPopup(
        OverlayKind kind,
        const OverlayPlacement& placement,
        bool dismiss_on_outside_click = true,
        std::optional<ComponentHandle> restore_focus = std::nullopt);

    // 닫기 (스택이 완전히 비면 restore_focus 반환)
    [[nodiscard]] Result<OverlayEventResult> closeOverlay(OverlayId id);
    [[nodiscard]] OverlayEventResult closeTopmost();
    [[nodiscard]] OverlayEventResult closeAll();

    // 입력 라우팅 (최상위 오버레이부터 우선 처리)
    [[nodiscard]] Result<OverlayEventResult> handlePointer(
        PointerAction action,
        LayoutPoint position,
        LayoutSize viewport);

    [[nodiscard]] Result<OverlayEventResult> handleKey(
        KeyAction action,
        KeyChord chord,
        LayoutSize viewport);

    // MenuBar 및 열린 메뉴 항목에서 활성 단축키 검색.
    [[nodiscard]] std::optional<std::uint32_t> matchShortcut(KeyChord chord) const noexcept;

    // 최하위 -> 최상위 painter 순서로 뷰포트 클립된 RenderCommand 목록 생성.
    [[nodiscard]] Result<std::vector<RenderCommand>> buildDisplayList(
        LayoutSize viewport,
        OverlayRenderStyle style = {}) const;

private:
    struct Impl;
    explicit OverlayManager(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
