#include <graphics-ui/c_api/graphics_ui_c.h>

#include <graphics-ui/core/control_templates.hpp>
#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/gxml_advanced.hpp>
#include <graphics-ui/core/official_themes.hpp>
#include <graphics-ui/core/theme_engine.hpp>
#include <graphics-ui/core/theme_package.hpp>
#include <graphics-ui/core/ui_control_runtime.hpp>

#include <cmath>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <thread>
#include <vector>

struct gui_theme_manager_t {
    std::unique_ptr<graphics_ui::core::ThemeManager> manager;
    std::thread::id owner_thread;
};

struct gui_app_t {
    std::shared_ptr<graphics_ui::core::ThemeManager> theme_manager;
    std::shared_ptr<graphics_ui::core::ControlTemplateRegistry> templates;
    std::thread::id owner_thread;
};

struct gui_window_t {
    std::shared_ptr<graphics_ui::core::ThemeManager> theme_manager;
    std::shared_ptr<graphics_ui::core::ControlTemplateRegistry> templates;
    std::unique_ptr<graphics_ui::core::UiControlHost> host;
    std::string title;
    graphics_ui::core::LayoutSize viewport{800.0, 600.0};
    double dpi_scale{1.0};
    std::thread::id owner_thread;
};

namespace {

using namespace graphics_ui::core;

gui_status_t mapError(ErrorCode code) noexcept {
    switch (code) {
        case ErrorCode::invalid_argument: return GUI_STATUS_INVALID_ARGUMENT;
        case ErrorCode::stale_handle: return GUI_STATUS_NOT_FOUND;
        case ErrorCode::wrong_thread: return GUI_STATUS_WRONG_THREAD;
        case ErrorCode::out_of_memory: return GUI_STATUS_OUT_OF_MEMORY;
        default: return GUI_STATUS_INTERNAL_ERROR;
    }
}

gui_status_t checkOwner(const gui_theme_manager_t* handle) noexcept {
    if (!handle || !handle->manager) return GUI_STATUS_INVALID_ARGUMENT;
    if (std::this_thread::get_id() != handle->owner_thread) return GUI_STATUS_WRONG_THREAD;
    return GUI_STATUS_OK;
}

gui_status_t checkAppOwner(const gui_app_t* app) noexcept {
    if (!app || !app->theme_manager || !app->templates) return GUI_STATUS_INVALID_ARGUMENT;
    if (std::this_thread::get_id() != app->owner_thread) return GUI_STATUS_WRONG_THREAD;
    return GUI_STATUS_OK;
}

gui_status_t checkWinOwner(const gui_window_t* win) noexcept {
    if (!win || !win->host) return GUI_STATUS_INVALID_ARGUMENT;
    if (std::this_thread::get_id() != win->owner_thread) return GUI_STATUS_WRONG_THREAD;
    return GUI_STATUS_OK;
}

gui_status_t copyStringToBuffer(const std::string& src, char* out_buf, size_t buf_cap, size_t* out_len) noexcept {
    const size_t needed = src.size() + 1;
    if (out_len) *out_len = src.size();
    if (!out_buf || buf_cap < needed) return GUI_STATUS_BUFFER_TOO_SMALL;
    std::memcpy(out_buf, src.c_str(), needed);
    return GUI_STATUS_OK;
}

UiControlKind mapControlKind(gui_control_kind_t k) noexcept {
    switch (k) {
        case GUI_CONTROL_PANEL: return UiControlKind::panel;
        case GUI_CONTROL_BUTTON: return UiControlKind::button;
        case GUI_CONTROL_CHECK_BOX: return UiControlKind::check_box;
        case GUI_CONTROL_TEXT_BOX: return UiControlKind::text_box;
        case GUI_CONTROL_PROGRESS_BAR: return UiControlKind::progress_bar;
        case GUI_CONTROL_SLIDER: return UiControlKind::slider;
        case GUI_CONTROL_COMBO_BOX: return UiControlKind::combo_box;
        case GUI_CONTROL_LIST_BOX: return UiControlKind::list_box;
        case GUI_CONTROL_DATA_GRID: return UiControlKind::data_grid;
        case GUI_CONTROL_CODE_EDITOR: return UiControlKind::code_editor;
        default: return UiControlKind::panel;
    }
}

TemplateControlKind mapTemplateKind(gui_control_kind_t k) noexcept {
    switch (k) {
        case GUI_CONTROL_BUTTON: return TemplateControlKind::button;
        case GUI_CONTROL_CHECK_BOX: return TemplateControlKind::check_box;
        case GUI_CONTROL_TEXT_BOX: return TemplateControlKind::text_box;
        case GUI_CONTROL_PROGRESS_BAR: return TemplateControlKind::progress_bar;
        default: return TemplateControlKind::card_panel;
    }
}

UiLayoutMode mapLayoutMode(gui_layout_mode_t m) noexcept {
    switch (m) {
        case GUI_LAYOUT_FLOW_COLUMN: return UiLayoutMode::flow_column;
        case GUI_LAYOUT_FLOW_ROW: return UiLayoutMode::flow_row;
        case GUI_LAYOUT_GRID: return UiLayoutMode::grid;
        case GUI_LAYOUT_FLEX_ROW: return UiLayoutMode::flex_row;
        case GUI_LAYOUT_FLEX_COLUMN: return UiLayoutMode::flex_column;
        case GUI_LAYOUT_DOCK_PANEL: return UiLayoutMode::dock_panel;
        case GUI_LAYOUT_OVERLAY_PANEL: return UiLayoutMode::overlay_panel;
        default: return UiLayoutMode::flow_column;
    }
}

UiEventKind mapEventKind(gui_event_kind_t k) noexcept {
    switch (k) {
        case GUI_EVENT_CLICK: return UiEventKind::click;
        case GUI_EVENT_HOVER_ENTER: return UiEventKind::hover_enter;
        case GUI_EVENT_HOVER_LEAVE: return UiEventKind::hover_leave;
        case GUI_EVENT_FOCUS_GAINED: return UiEventKind::focus_gained;
        case GUI_EVENT_FOCUS_LOST: return UiEventKind::focus_lost;
        case GUI_EVENT_VALUE_CHANGED: return UiEventKind::value_changed;
        case GUI_EVENT_KEY_DOWN: return UiEventKind::key_down;
        case GUI_EVENT_TEXT_INPUT: return UiEventKind::text_input;
        default: return UiEventKind::click;
    }
}

gui_event_kind_t unmapEventKind(UiEventKind k) noexcept {
    switch (k) {
        case UiEventKind::click: return GUI_EVENT_CLICK;
        case UiEventKind::hover_enter: return GUI_EVENT_HOVER_ENTER;
        case UiEventKind::hover_leave: return GUI_EVENT_HOVER_LEAVE;
        case UiEventKind::focus_gained: return GUI_EVENT_FOCUS_GAINED;
        case UiEventKind::focus_lost: return GUI_EVENT_FOCUS_LOST;
        case UiEventKind::value_changed: return GUI_EVENT_VALUE_CHANGED;
        case UiEventKind::key_down: return GUI_EVENT_KEY_DOWN;
        case UiEventKind::text_input: return GUI_EVENT_TEXT_INPUT;
        default: return GUI_EVENT_CLICK;
    }
}

gui_visual_state_t mapVisualState(ThemeControlState s) noexcept {
    switch (s) {
        case ThemeControlState::hover: return GUI_STATE_HOVER;
        case ThemeControlState::pressed: return GUI_STATE_PRESSED;
        case ThemeControlState::focused: return GUI_STATE_FOCUSED;
        case ThemeControlState::disabled: return GUI_STATE_DISABLED;
        default: return GUI_STATE_NORMAL;
    }
}

} // namespace

extern "C" {

GUI_C_API uint32_t GUI_C_CALL gui_c_abi_version(void) {
    return GUI_C_ABI_VERSION;
}

GUI_C_API const char* GUI_C_CALL gui_c_version_string(void) {
    static const std::string kVersion =
        std::to_string(GUI_VERSION_MAJOR) + "." +
        std::to_string(GUI_VERSION_MINOR) + "." +
        std::to_string(GUI_VERSION_PATCH);
    return kVersion.c_str();
}

GUI_C_API gui_status_t GUI_C_CALL gui_theme_manager_create(gui_theme_manager_t** out_handle) {
    if (!out_handle) return GUI_STATUS_INVALID_ARGUMENT;
    *out_handle = nullptr;
    try {
        auto mgr = ThemeManager::create();
        if (!mgr) return mapError(mgr.error());
        auto* box = new (std::nothrow) gui_theme_manager_t{std::move(*mgr), std::this_thread::get_id()};
        if (!box) return GUI_STATUS_OUT_OF_MEMORY;
        *out_handle = box;
        return GUI_STATUS_OK;
    } catch (const std::bad_alloc&) {
        return GUI_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API void GUI_C_CALL gui_theme_manager_destroy(gui_theme_manager_t* handle) {
    if (!handle) return;
    if (std::this_thread::get_id() != handle->owner_thread) return;
    delete handle;
}

GUI_C_API gui_status_t GUI_C_CALL gui_theme_manager_destroy_checked(gui_theme_manager_t* handle) {
    if (!handle) return GUI_STATUS_INVALID_ARGUMENT;
    if (std::this_thread::get_id() != handle->owner_thread) return GUI_STATUS_WRONG_THREAD;
    delete handle;
    return GUI_STATUS_OK;
}

GUI_C_API gui_status_t GUI_C_CALL gui_theme_manager_register_official_themes(
    gui_theme_manager_t* handle,
    size_t* out_count) {
    if (const auto st = checkOwner(handle); st != GUI_STATUS_OK) return st;
    try {
        auto res = registerAllOfficialThemes(*handle->manager);
        if (!res) return mapError(res.error());
        if (out_count) *out_count = handle->manager->registeredThemeIds().size();
        return GUI_STATUS_OK;
    } catch (const std::bad_alloc&) {
        return GUI_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_theme_manager_set_theme(
    gui_theme_manager_t* handle,
    const char* theme_id) {
    if (const auto st = checkOwner(handle); st != GUI_STATUS_OK) return st;
    if (!theme_id || theme_id[0] == '\0') return GUI_STATUS_INVALID_ARGUMENT;
    try {
        auto res = handle->manager->setTheme(theme_id);
        if (!res) return mapError(res.error());
        return GUI_STATUS_OK;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_theme_manager_active_theme_id(
    const gui_theme_manager_t* handle,
    char* out_buf,
    size_t buf_cap,
    size_t* out_len) {
    if (const auto st = checkOwner(handle); st != GUI_STATUS_OK) return st;
    try {
        const auto active = handle->manager->activeTheme();
        return copyStringToBuffer(active.id, out_buf, buf_cap, out_len);
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_theme_manager_export_active_aot(
    const gui_theme_manager_t* handle,
    uint8_t** out_bytes,
    size_t* out_size) {
    if (out_bytes) *out_bytes = nullptr;
    if (out_size) *out_size = 0;
    if (const auto st = checkOwner(handle); st != GUI_STATUS_OK) return st;
    if (!out_bytes || !out_size) return GUI_STATUS_INVALID_ARGUMENT;
    try {
        const auto active = handle->manager->activeTheme();
        auto aot = compileThemeToBinaryAot(active);
        if (!aot) return mapError(aot.error());
        auto* raw = new (std::nothrow) uint8_t[aot->size()];
        if (!raw) return GUI_STATUS_OUT_OF_MEMORY;
        std::memcpy(raw, aot->data(), aot->size());
        *out_bytes = raw;
        *out_size = aot->size();
        return GUI_STATUS_OK;
    } catch (const std::bad_alloc&) {
        return GUI_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API void GUI_C_CALL gui_c_bytes_free(uint8_t* ptr) {
    delete[] ptr;
}

/* ---------------- P34-02: General GUI C API ---------------- */

GUI_C_API gui_status_t GUI_C_CALL gui_app_create(gui_app_t** out_app) {
    if (!out_app) return GUI_STATUS_INVALID_ARGUMENT;
    *out_app = nullptr;
    try {
        auto tm = ThemeManager::create();
        auto tpl = ControlTemplateRegistry::create();
        if (!tm) return mapError(tm.error());
        if (!tpl) return mapError(tpl.error());
        auto* app = new (std::nothrow) gui_app_t{
            std::shared_ptr<ThemeManager>(std::move(*tm)),
            std::shared_ptr<ControlTemplateRegistry>(std::move(*tpl)),
            std::this_thread::get_id()
        };
        if (!app) return GUI_STATUS_OUT_OF_MEMORY;
        *out_app = app;
        return GUI_STATUS_OK;
    } catch (const std::bad_alloc&) {
        return GUI_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API void GUI_C_CALL gui_app_destroy(gui_app_t* app) {
    if (!app) return;
    if (std::this_thread::get_id() != app->owner_thread) return;
    delete app;
}

GUI_C_API gui_status_t GUI_C_CALL gui_app_destroy_checked(gui_app_t* app) {
    if (!app) return GUI_STATUS_INVALID_ARGUMENT;
    if (std::this_thread::get_id() != app->owner_thread) return GUI_STATUS_WRONG_THREAD;
    delete app;
    return GUI_STATUS_OK;
}

GUI_C_API gui_status_t GUI_C_CALL gui_app_register_official_themes(gui_app_t* app, size_t* out_count) {
    if (const auto st = checkAppOwner(app); st != GUI_STATUS_OK) return st;
    try {
        auto res = registerAllOfficialThemes(*app->theme_manager);
        if (!res) return mapError(res.error());
        if (out_count) *out_count = app->theme_manager->registeredThemeIds().size();
        return GUI_STATUS_OK;
    } catch (const std::bad_alloc&) {
        return GUI_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_app_set_theme(gui_app_t* app, const char* theme_id) {
    if (const auto st = checkAppOwner(app); st != GUI_STATUS_OK) return st;
    if (!theme_id || theme_id[0] == '\0') return GUI_STATUS_INVALID_ARGUMENT;
    try {
        auto res = app->theme_manager->setTheme(theme_id);
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_app_active_theme_id(
    const gui_app_t* app,
    char* out_buf,
    size_t buf_cap,
    size_t* out_len) {
    if (const auto st = checkAppOwner(app); st != GUI_STATUS_OK) return st;
    try {
        return copyStringToBuffer(app->theme_manager->activeTheme().id, out_buf, buf_cap, out_len);
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_create(
    gui_app_t* app,
    const char* title,
    double width,
    double height,
    double dpi_scale,
    gui_window_t** out_win) {
    if (out_win) *out_win = nullptr;
    if (const auto st = checkAppOwner(app); st != GUI_STATUS_OK) return st;
    if (!out_win || !std::isfinite(width) || !std::isfinite(height) || !std::isfinite(dpi_scale) ||
        width <= 0.0 || height <= 0.0 || dpi_scale <= 0.0) {
        return GUI_STATUS_INVALID_ARGUMENT;
    }
    try {
        auto host = UiControlHost::create(app->theme_manager, app->templates);
        if (!host) return mapError(host.error());
        if (auto d = (*host)->setDpiScale(dpi_scale); !d) return mapError(d.error());
        auto* win = new (std::nothrow) gui_window_t{
            app->theme_manager,
            app->templates,
            std::move(*host),
            title ? std::string(title) : std::string("GraphicsUI"),
            LayoutSize{width, height},
            dpi_scale,
            std::this_thread::get_id()
        };
        if (!win) return GUI_STATUS_OUT_OF_MEMORY;
        *out_win = win;
        return GUI_STATUS_OK;
    } catch (const std::bad_alloc&) {
        return GUI_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API void GUI_C_CALL gui_window_destroy(gui_window_t* win) {
    if (!win) return;
    if (std::this_thread::get_id() != win->owner_thread) return;
    delete win;
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_destroy_checked(gui_window_t* win) {
    if (!win) return GUI_STATUS_INVALID_ARGUMENT;
    if (std::this_thread::get_id() != win->owner_thread) return GUI_STATUS_WRONG_THREAD;
    delete win;
    return GUI_STATUS_OK;
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_set_viewport(
    gui_window_t* win,
    double width,
    double height,
    double dpi_scale) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!std::isfinite(width) || !std::isfinite(height) || !std::isfinite(dpi_scale) ||
        width <= 0.0 || height <= 0.0 || dpi_scale <= 0.0) {
        return GUI_STATUS_INVALID_ARGUMENT;
    }
    try {
        if (auto d = win->host->setDpiScale(dpi_scale); !d) return mapError(d.error());
        win->viewport = {width, height};
        win->dpi_scale = dpi_scale;
        return GUI_STATUS_OK;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_create_element(
    gui_window_t* win,
    const gui_element_desc_t* desc) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!desc || !desc->id || desc->id[0] == '\0') return GUI_STATUS_INVALID_ARGUMENT;
    try {
        UiElementSpec spec{};
        spec.id = desc->id;
        if (desc->parent_id && desc->parent_id[0] != '\0') spec.parent_id = desc->parent_id;
        spec.kind = mapTemplateKind(desc->kind);
        spec.control_kind = mapControlKind(desc->kind);
        spec.layout_mode = mapLayoutMode(desc->layout_mode);
        if (desc->text) spec.text = desc->text;
        if (desc->width > 0.0 && std::isfinite(desc->width)) spec.layout_style.preferred_width = desc->width;
        if (desc->height > 0.0 && std::isfinite(desc->height)) spec.layout_style.preferred_height = desc->height;
        if (desc->padding > 0.0 && std::isfinite(desc->padding)) {
            spec.layout_style.padding = {desc->padding, desc->padding, desc->padding, desc->padding};
        }
        if (desc->gap > 0.0 && std::isfinite(desc->gap)) spec.layout_style.gap = desc->gap;
        spec.focusable = (desc->kind != GUI_CONTROL_PANEL);
        spec.enabled = (desc->enabled != 0);
        spec.checked = (desc->checked != 0);
        auto res = win->host->createElement(std::move(spec));
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (const std::bad_alloc&) {
        return GUI_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_destroy_element(
    gui_window_t* win,
    const char* element_id) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!element_id || element_id[0] == '\0') return GUI_STATUS_INVALID_ARGUMENT;
    try {
        auto res = win->host->destroyElement(element_id);
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_element_count(
    const gui_window_t* win,
    size_t* out_count) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!out_count) return GUI_STATUS_INVALID_ARGUMENT;
    *out_count = win->host->elementCount();
    return GUI_STATUS_OK;
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_set_text(
    gui_window_t* win,
    const char* element_id,
    const char* utf8_text) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!element_id || element_id[0] == '\0' || !utf8_text) return GUI_STATUS_INVALID_ARGUMENT;
    try {
        auto res = win->host->setProperty(element_id, "text", StateValue{std::string(utf8_text)});
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_get_text(
    const gui_window_t* win,
    const char* element_id,
    char* out_buf,
    size_t buf_cap,
    size_t* out_len) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!element_id || element_id[0] == '\0') return GUI_STATUS_INVALID_ARGUMENT;
    try {
        auto res = win->host->getProperty(element_id, "text");
        if (!res) return mapError(res.error());
        const auto* s = std::get_if<std::string>(&*res);
        if (!s) return GUI_STATUS_NOT_FOUND;
        return copyStringToBuffer(*s, out_buf, buf_cap, out_len);
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_set_bool_property(
    gui_window_t* win,
    const char* element_id,
    const char* prop_name,
    int32_t value) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!element_id || !prop_name || element_id[0] == '\0' || prop_name[0] == '\0') {
        return GUI_STATUS_INVALID_ARGUMENT;
    }
    try {
        auto res = win->host->setProperty(element_id, prop_name, StateValue{value != 0});
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_set_number_property(
    gui_window_t* win,
    const char* element_id,
    const char* prop_name,
    double value) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!element_id || !prop_name || element_id[0] == '\0' || prop_name[0] == '\0' || !std::isfinite(value)) {
        return GUI_STATUS_INVALID_ARGUMENT;
    }
    try {
        auto res = win->host->setProperty(element_id, prop_name, StateValue{value});
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_layout(gui_window_t* win) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    try {
        auto res = win->host->layout(win->viewport);
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_element_bounds(
    const gui_window_t* win,
    const char* element_id,
    gui_rect_t* out_rect) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!element_id || element_id[0] == '\0' || !out_rect) return GUI_STATUS_INVALID_ARGUMENT;
    try {
        const auto b = win->host->elementBounds(element_id);
        if (!b) return GUI_STATUS_NOT_FOUND;
        out_rect->x = b->x;
        out_rect->y = b->y;
        out_rect->width = b->width;
        out_rect->height = b->height;
        return GUI_STATUS_OK;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_on_event(
    gui_window_t* win,
    const char* element_id,
    gui_event_kind_t kind,
    gui_event_callback_t callback,
    void* user_data) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!element_id || element_id[0] == '\0' || !callback) return GUI_STATUS_INVALID_ARGUMENT;
    try {
        win->host->onEvent(element_id, mapEventKind(kind), [callback, user_data](const UiEvent& ev) {
            gui_event_t cev{};
            cev.kind = unmapEventKind(ev.kind);
            cev.element_id = ev.element_id.c_str();
            cev.pointer_x = ev.pointer_x;
            cev.pointer_y = ev.pointer_y;
            cev.key_code = ev.key;
            callback(&cev, user_data);
        });
        return GUI_STATUS_OK;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_dispatch_pointer_move(gui_window_t* win, double x, double y) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    try {
        auto res = win->host->dispatchPointerMove(x, y);
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_dispatch_pointer_down(gui_window_t* win, double x, double y) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    try {
        auto res = win->host->dispatchPointerDown(x, y);
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_dispatch_pointer_up(gui_window_t* win, double x, double y) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    try {
        auto res = win->host->dispatchPointerUp(x, y);
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_dispatch_key_down(
    gui_window_t* win,
    uint32_t key_code,
    uint32_t modifiers) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    try {
        auto res = win->host->dispatchKeyDown(key_code, static_cast<KeyModifiers>(modifiers));
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_dispatch_text_input(gui_window_t* win, const char* utf8_text) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!utf8_text) return GUI_STATUS_INVALID_ARGUMENT;
    try {
        auto res = win->host->dispatchTextInput(utf8_text);
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_set_focus(gui_window_t* win, const char* element_id) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!element_id || element_id[0] == '\0') return GUI_STATUS_INVALID_ARGUMENT;
    try {
        auto res = win->host->setFocus(element_id);
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_visual_state(
    const gui_window_t* win,
    const char* element_id,
    gui_visual_state_t* out_state) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!element_id || element_id[0] == '\0' || !out_state) return GUI_STATUS_INVALID_ARGUMENT;
    try {
        *out_state = mapVisualState(win->host->visualStateOf(element_id));
        return GUI_STATUS_OK;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_mount_gxml(
    gui_window_t* win,
    const char* gxml_utf8,
    const char* gcss_utf8,
    size_t* out_mounted_count) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!gxml_utf8 || gxml_utf8[0] == '\0') return GUI_STATUS_INVALID_ARGUMENT;
    try {
        auto pkg = parseGxmlGcssRuntime(gxml_utf8, gcss_utf8 ? gcss_utf8 : "");
        if (!pkg) return mapError(pkg.error());
        auto cnt = win->host->mountGxmlPackage(*pkg, {}, {});
        if (!cnt) return mapError(cnt.error());
        if (out_mounted_count) *out_mounted_count = *cnt;
        return GUI_STATUS_OK;
    } catch (const std::bad_alloc&) {
        return GUI_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_open_dialog_overlay(
    gui_window_t* win,
    const char* overlay_id,
    const gui_rect_t* anchor,
    int32_t modal,
    const char* const* items,
    size_t item_count) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!overlay_id || overlay_id[0] == '\0' || !anchor) return GUI_STATUS_INVALID_ARGUMENT;
    try {
        UiOverlaySurfaceSpec spec{};
        spec.id = overlay_id;
        spec.kind = UiControlKind::popup;
        spec.modal = (modal != 0);
        spec.anchor = {anchor->x, anchor->y, anchor->width, anchor->height};
        spec.preferred_size = {anchor->width > 0.0 ? anchor->width : 240.0, anchor->height > 0.0 ? anchor->height : 140.0};
        if (items && item_count > 0) {
            spec.items.reserve(item_count);
            for (size_t i = 0; i < item_count; ++i) {
                if (items[i]) spec.items.emplace_back(items[i]);
            }
        }
        auto res = win->host->openOverlay(std::move(spec));
        return res ? GUI_STATUS_OK : mapError(res.error());
    } catch (const std::bad_alloc&) {
        return GUI_STATUS_OUT_OF_MEMORY;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_close_top_overlay(
    gui_window_t* win,
    int32_t* out_closed) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    try {
        const bool closed = win->host->closeTopOverlay();
        if (out_closed) *out_closed = closed ? 1 : 0;
        return GUI_STATUS_OK;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

GUI_C_API gui_status_t GUI_C_CALL gui_window_render_frame(
    gui_window_t* win,
    gui_render_summary_t* out_summary) {
    if (const auto st = checkWinOwner(win); st != GUI_STATUS_OK) return st;
    if (!out_summary) return GUI_STATUS_INVALID_ARGUMENT;
    try {
        auto dl = win->host->buildDisplayListForViewport(win->viewport, 1);
        if (!dl) return mapError(dl.error());
        out_summary->draw_command_count = dl->commands().size();
        out_summary->semantic_node_count = win->host->semanticSnapshot().nodes.size();
        out_summary->layout_pass_count = win->host->layoutPassCount();
        out_summary->active_overlay_count = static_cast<uint32_t>(win->host->openOverlayIds().size());
        return GUI_STATUS_OK;
    } catch (...) {
        return GUI_STATUS_INTERNAL_ERROR;
    }
}

} // extern "C"
