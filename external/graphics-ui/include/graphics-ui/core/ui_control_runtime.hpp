#pragma once

#include <graphics-ui/core/component_tree.hpp>
#include <graphics-ui/core/control_templates.hpp>
#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/gxml_advanced.hpp>
#include <graphics-ui/core/input_dispatcher.hpp>
#include <graphics-ui/core/layout.hpp>
#include <graphics-ui/core/render.hpp>
#include <graphics-ui/core/semantic_tree.hpp>
#include <graphics-ui/core/state_store.hpp>
#include <graphics-ui/core/theme_engine.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace graphics_ui::core {

// 공통 UI 이벤트 종류다.
enum class UiEventKind : std::uint8_t {
    click = 0,
    hover_enter = 1,
    hover_leave = 2,
    focus_gained = 3,
    focus_lost = 4,
    value_changed = 5,
    key_down = 6,
    pointer_down = 7,
    pointer_move = 8,
    text_input = 9,
};

// 공통 UI 이벤트 페이로드다.
struct UiEvent {
    UiEventKind kind{UiEventKind::click};
    std::string element_id;
    double pointer_x{0.0};
    double pointer_y{0.0};
    KeyCode key{0};
    KeyModifiers modifiers{KeyModifiers::none};
    std::optional<StateValue> value;
};

using UiEventHandler = std::function<void(const UiEvent&)>;

// 속성 메타데이터 정의(레이아웃/렌더 무효화 및 상속 여부 포함)다.
struct PropertyMetadata {
    std::string name;
    StateType type{StateType::text};
    StateValue default_value{std::string{}};
    bool affects_layout{false};
    bool affects_render{true};
    bool inheritable{false};
};

// 공통 속성 메타데이터 레지스트리다.
class PropertyMetadataRegistry {
public:
    PropertyMetadataRegistry();

    [[nodiscard]] Result<void> registerProperty(PropertyMetadata meta);
    [[nodiscard]] std::optional<PropertyMetadata> find(std::string_view name) const;
    [[nodiscard]] std::size_t count() const noexcept { return props_.size(); }

private:
    std::unordered_map<std::string, PropertyMetadata> props_;
};

// 공통 런타임 UI 컨트롤 종류(기본·선택·데이터·레이아웃 컨테이너 통합)다.
enum class UiControlKind : std::uint8_t {
    panel = 0,
    button,
    toggle_button,
    repeat_button,
    check_box,
    radio_button,
    text_box,
    password_box,
    numeric_up_down,
    slider,
    range_slider,
    progress_bar,
    spinner,
    separator,
    image,
    icon,
    hyperlink,
    expander,
    combo_box,
    list_box,
    tree_view,
    data_grid,
    property_grid,
    tab_control,
    date_picker,
    time_picker,
    calendar,
    color_picker,
    font_picker,
    search_box,
    breadcrumb,
    menu_bar,
    context_menu,
    toolbar,
    status_bar,
    ribbon,
    command_palette,
    tooltip,
    popup,
    flyout,
    toast,
    notification_panel,
    drawer,
    accordion,
    wizard,
    docking_panel,
    code_editor,
    rich_text_editor,
    image_viewer,
    table_editor,
    plot_view,
    graph_view,
};

// 커스텀·전문 컨트롤 렌더링 컨텍스트다.
struct UiCustomDrawContext {
    std::string_view element_id;
    LayoutRect local_bounds{};
    const ThemeProfile* theme{nullptr};
    ThemeControlState state{ThemeControlState::normal};
    FontId font{1};
};

using UiCustomDrawCallback = std::function<void(const UiCustomDrawContext&, std::vector<DrawCommand>&)>;

// 최상위 Z-Order 오버레이(메뉴·팝업·플라이아웃·커맨드 팔레트·토스트·드로어) 스펙이다.
struct UiOverlaySurfaceSpec {
    std::string id;
    UiControlKind kind{UiControlKind::popup};
    LayoutRect anchor{};
    LayoutSize preferred_size{200.0, 140.0};
    std::vector<std::string> items;
    bool modal{false};
    bool dismiss_on_outside_click{true};
    bool dismiss_on_escape{true};
    bool non_interactive{false};
};

// 공통 12종 레이아웃 배치 모드다.
enum class UiLayoutMode : std::uint8_t {
    flow_column = 0,
    flow_row,
    grid,
    flex_row,
    flex_column,
    wrap_panel,
    uniform_grid,
    dock_panel,
    split_view,
    absolute_canvas,
    scroll_view,
    overlay_panel,
};

// 공통 컨트롤 생성 스펙(C++ 및 GXML 공용)이다.
struct UiElementSpec {
    std::string id;
    std::string parent_id;
    TemplateControlKind kind{TemplateControlKind::button};
    std::optional<UiControlKind> control_kind;
    UiLayoutMode layout_mode{UiLayoutMode::flow_column};
    std::string class_name;
    std::string text;
    std::string icon_name;
    std::string radio_group;
    std::vector<std::string> items;
    std::size_t selected_index{0};
    LayoutStyle layout_style{};
    double min_value{0.0};
    double max_value{100.0};
    double step{1.0};
    double numeric_value{0.0};
    bool focusable{true};
    bool enabled{true};
    bool checked{false};
    bool expanded{false};
    double progress{0.0};
};

// 공통 런타임 UI 파이프라인(ComponentTree/Property/Binding/Style/Theme/Template/Layout/Input/Render/A11y)이다.
class UiControlHost {
public:
    [[nodiscard]] static Result<std::unique_ptr<UiControlHost>> create(
        std::shared_ptr<ThemeManager> theme_manager,
        std::shared_ptr<ControlTemplateRegistry> templates);

    UiControlHost(const UiControlHost&) = delete;
    UiControlHost& operator=(const UiControlHost&) = delete;
    ~UiControlHost() noexcept;

    // 1) Property Metadata & Lifecycle.
    [[nodiscard]] PropertyMetadataRegistry& propertyRegistry() noexcept;
    [[nodiscard]] Result<ComponentHandle> createElement(UiElementSpec spec);
    [[nodiscard]] Result<void> destroyElement(std::string_view id);
    [[nodiscard]] std::size_t elementCount() const noexcept;
    [[nodiscard]] std::optional<ComponentHandle> componentHandleOf(std::string_view id) const;

    // 2) Property System & Data Binding.
    [[nodiscard]] Result<void> setProperty(std::string_view id, std::string_view prop_name, StateValue value);
    [[nodiscard]] Result<StateValue> getProperty(std::string_view id, std::string_view prop_name) const;
    [[nodiscard]] Result<void> bindProperty(
        std::string_view element_id,
        std::string_view prop_name,
        std::string_view field_name,
        BindingMode mode = BindingMode::one_way);
    [[nodiscard]] Result<std::size_t> notifyFieldChanged(std::string_view field_name, const StateValue& value);

    // 3) GXML/GCSS 마운트(C++ UI와 동일한 Runtime Control 파이프라인 공유).
    [[nodiscard]] Result<std::size_t> mountGxmlPackage(
        const CompiledGxmlPackage& pkg,
        const std::unordered_map<std::string, bool>& bool_flags,
        const std::unordered_map<std::string, std::vector<std::string>>& repeat_lists);
    void setActiveStylePackage(CompiledGxmlPackage pkg);
    void clearActiveStylePackage() noexcept;

    // 4) Layout Invalidation, DPI, Measure/Arrange & DisplayList Render.
    [[nodiscard]] Result<void> setDpiScale(double dpi_scale);
    [[nodiscard]] double dpiScale() const noexcept;
    [[nodiscard]] Result<LayoutFrame> layout(LayoutSize viewport);
    [[nodiscard]] std::uint64_t layoutPassCount() const noexcept;
    [[nodiscard]] std::optional<LayoutRect> elementBounds(std::string_view id) const;
    void setCustomDrawCallback(std::string_view element_id, UiCustomDrawCallback callback);
    [[nodiscard]] Result<DisplayList> buildDisplayListForViewport(LayoutSize viewport, FontId font_id = 1);

    // 5) Hit Testing, Input Routing, Pointer Capture, Focus, Keyboard/Text Input & Events.
    [[nodiscard]] std::optional<std::string> hitTest(double x, double y) const;
    void onEvent(std::string_view element_id, UiEventKind kind, UiEventHandler handler);
    [[nodiscard]] Result<void> dispatchPointerMove(double x, double y);
    [[nodiscard]] Result<void> dispatchPointerDown(double x, double y);
    [[nodiscard]] Result<void> dispatchPointerUp(double x, double y);
    [[nodiscard]] Result<void> dispatchKeyDown(KeyCode key, KeyModifiers modifiers = KeyModifiers::none);
    [[nodiscard]] Result<void> dispatchTextInput(std::string_view utf8_text);
    [[nodiscard]] Result<void> setFocus(std::string_view id);
    [[nodiscard]] std::string focusedElementId() const;
    [[nodiscard]] std::string capturedElementId() const;
    [[nodiscard]] ThemeControlState visualStateOf(std::string_view id) const;

    // 6) Overlay, Menu, Popup, Toast, CommandPalette Z-Order Stack.
    [[nodiscard]] Result<LayoutRect> openOverlay(UiOverlaySurfaceSpec spec);
    [[nodiscard]] Result<void> closeOverlay(std::string_view id);
    [[nodiscard]] bool closeTopOverlay();
    [[nodiscard]] std::vector<std::string> openOverlayIds() const;
    [[nodiscard]] std::optional<LayoutRect> overlayBounds(std::string_view id) const;
    [[nodiscard]] std::optional<std::size_t> overlaySelectedIndex(std::string_view id) const;

    // 7) Accessibility SemanticTree Snapshot.
    [[nodiscard]] SemanticSnapshot semanticSnapshot() const;

private:
    struct Impl;
    explicit UiControlHost(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
