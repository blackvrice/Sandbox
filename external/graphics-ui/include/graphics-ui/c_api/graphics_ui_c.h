#ifndef GRAPHICS_UI_C_API_H
#define GRAPHICS_UI_C_API_H

#include <stddef.h>
#include <stdint.h>

/* Symbol export macro for static and shared (DLL/SO/DYLIB) builds. */
#if defined(GUI_C_API_SHARED)
#  if defined(_WIN32) || defined(__CYGWIN__)
#    if defined(GUI_C_API_EXPORTS)
#      define GUI_C_API __declspec(dllexport)
#    else
#      define GUI_C_API __declspec(dllimport)
#    endif
#  elif defined(__GNUC__) || defined(__clang__)
#    define GUI_C_API __attribute__((visibility("default")))
#  else
#    define GUI_C_API
#  endif
#else
#  define GUI_C_API
#endif

/* Explicit C ABI calling convention. */
#if defined(_WIN32)
#  define GUI_C_CALL __cdecl
#else
#  define GUI_C_CALL
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define GUI_C_ABI_VERSION 1u

typedef enum gui_status_t {
    GUI_STATUS_OK = 0,
    GUI_STATUS_INVALID_ARGUMENT = 1,
    GUI_STATUS_NOT_FOUND = 2,
    GUI_STATUS_BUFFER_TOO_SMALL = 3,
    GUI_STATUS_WRONG_THREAD = 4,
    GUI_STATUS_OUT_OF_MEMORY = 5,
    GUI_STATUS_INTERNAL_ERROR = 6
} gui_status_t;

/* Opaque handles (all owner-thread bound). */
typedef struct gui_theme_manager_t gui_theme_manager_t;
typedef struct gui_app_t gui_app_t;
typedef struct gui_window_t gui_window_t;

/* Fixed-size POD enums and structs for general GUI C API (P34-02). */
typedef enum gui_control_kind_t {
    GUI_CONTROL_PANEL = 0,
    GUI_CONTROL_BUTTON = 1,
    GUI_CONTROL_CHECK_BOX = 2,
    GUI_CONTROL_TEXT_BOX = 3,
    GUI_CONTROL_PROGRESS_BAR = 4,
    GUI_CONTROL_SLIDER = 5,
    GUI_CONTROL_COMBO_BOX = 6,
    GUI_CONTROL_LIST_BOX = 7,
    GUI_CONTROL_DATA_GRID = 8,
    GUI_CONTROL_CODE_EDITOR = 9
} gui_control_kind_t;

typedef enum gui_layout_mode_t {
    GUI_LAYOUT_FLOW_COLUMN = 0,
    GUI_LAYOUT_FLOW_ROW = 1,
    GUI_LAYOUT_GRID = 2,
    GUI_LAYOUT_FLEX_ROW = 3,
    GUI_LAYOUT_FLEX_COLUMN = 4,
    GUI_LAYOUT_DOCK_PANEL = 5,
    GUI_LAYOUT_OVERLAY_PANEL = 6
} gui_layout_mode_t;

typedef enum gui_event_kind_t {
    GUI_EVENT_CLICK = 0,
    GUI_EVENT_HOVER_ENTER = 1,
    GUI_EVENT_HOVER_LEAVE = 2,
    GUI_EVENT_FOCUS_GAINED = 3,
    GUI_EVENT_FOCUS_LOST = 4,
    GUI_EVENT_VALUE_CHANGED = 5,
    GUI_EVENT_KEY_DOWN = 6,
    GUI_EVENT_TEXT_INPUT = 7
} gui_event_kind_t;

typedef enum gui_visual_state_t {
    GUI_STATE_NORMAL = 0,
    GUI_STATE_HOVER = 1,
    GUI_STATE_PRESSED = 2,
    GUI_STATE_FOCUSED = 3,
    GUI_STATE_DISABLED = 4
} gui_visual_state_t;

typedef struct gui_rect_t {
    double x;
    double y;
    double width;
    double height;
} gui_rect_t;

typedef struct gui_element_desc_t {
    const char* id;
    const char* parent_id;
    gui_control_kind_t kind;
    gui_layout_mode_t layout_mode;
    const char* text;
    double width;
    double height;
    double padding;
    double gap;
    int32_t enabled;
    int32_t checked;
} gui_element_desc_t;

typedef struct gui_event_t {
    gui_event_kind_t kind;
    const char* element_id;
    double pointer_x;
    double pointer_y;
    uint32_t key_code;
} gui_event_t;

typedef void (GUI_C_CALL *gui_event_callback_t)(const gui_event_t* event, void* user_data);

typedef struct gui_render_summary_t {
    size_t draw_command_count;
    size_t semantic_node_count;
    uint64_t layout_pass_count;
    uint32_t active_overlay_count;
} gui_render_summary_t;

/* Version and ABI identity. */
GUI_C_API uint32_t GUI_C_CALL gui_c_abi_version(void);
GUI_C_API const char* GUI_C_CALL gui_c_version_string(void);

/* ThemeManager v1 lifecycle (owner-thread bound, caller owns handle). */
GUI_C_API gui_status_t GUI_C_CALL gui_theme_manager_create(gui_theme_manager_t** out_handle);
GUI_C_API void GUI_C_CALL gui_theme_manager_destroy(gui_theme_manager_t* handle);
GUI_C_API gui_status_t GUI_C_CALL gui_theme_manager_destroy_checked(gui_theme_manager_t* handle);

/* Register official built-in themes and query/switch active theme. */
GUI_C_API gui_status_t GUI_C_CALL gui_theme_manager_register_official_themes(
    gui_theme_manager_t* handle,
    size_t* out_count);
GUI_C_API gui_status_t GUI_C_CALL gui_theme_manager_set_theme(
    gui_theme_manager_t* handle,
    const char* theme_id);
GUI_C_API gui_status_t GUI_C_CALL gui_theme_manager_active_theme_id(
    const gui_theme_manager_t* handle,
    char* out_buf,
    size_t buf_cap,
    size_t* out_len);

/* Compile active theme into binary AOT (.guit) bytes; free via gui_c_bytes_free. */
GUI_C_API gui_status_t GUI_C_CALL gui_theme_manager_export_active_aot(
    const gui_theme_manager_t* handle,
    uint8_t** out_bytes,
    size_t* out_size);
GUI_C_API void GUI_C_CALL gui_c_bytes_free(uint8_t* ptr);

/* Application & Theme lifecycle (P34-02). */
GUI_C_API gui_status_t GUI_C_CALL gui_app_create(gui_app_t** out_app);
GUI_C_API void GUI_C_CALL gui_app_destroy(gui_app_t* app);
GUI_C_API gui_status_t GUI_C_CALL gui_app_destroy_checked(gui_app_t* app);
GUI_C_API gui_status_t GUI_C_CALL gui_app_register_official_themes(gui_app_t* app, size_t* out_count);
GUI_C_API gui_status_t GUI_C_CALL gui_app_set_theme(gui_app_t* app, const char* theme_id);
GUI_C_API gui_status_t GUI_C_CALL gui_app_active_theme_id(
    const gui_app_t* app,
    char* out_buf,
    size_t buf_cap,
    size_t* out_len);

/* Window lifecycle & Viewport/DPI. */
GUI_C_API gui_status_t GUI_C_CALL gui_window_create(
    gui_app_t* app,
    const char* title,
    double width,
    double height,
    double dpi_scale,
    gui_window_t** out_win);
GUI_C_API void GUI_C_CALL gui_window_destroy(gui_window_t* win);
GUI_C_API gui_status_t GUI_C_CALL gui_window_destroy_checked(gui_window_t* win);
GUI_C_API gui_status_t GUI_C_CALL gui_window_set_viewport(
    gui_window_t* win,
    double width,
    double height,
    double dpi_scale);

/* Tree / Control / Property / Layout. */
GUI_C_API gui_status_t GUI_C_CALL gui_window_create_element(
    gui_window_t* win,
    const gui_element_desc_t* desc);
GUI_C_API gui_status_t GUI_C_CALL gui_window_destroy_element(
    gui_window_t* win,
    const char* element_id);
GUI_C_API gui_status_t GUI_C_CALL gui_window_element_count(
    const gui_window_t* win,
    size_t* out_count);
GUI_C_API gui_status_t GUI_C_CALL gui_window_set_text(
    gui_window_t* win,
    const char* element_id,
    const char* utf8_text);
GUI_C_API gui_status_t GUI_C_CALL gui_window_get_text(
    const gui_window_t* win,
    const char* element_id,
    char* out_buf,
    size_t buf_cap,
    size_t* out_len);
GUI_C_API gui_status_t GUI_C_CALL gui_window_set_bool_property(
    gui_window_t* win,
    const char* element_id,
    const char* prop_name,
    int32_t value);
GUI_C_API gui_status_t GUI_C_CALL gui_window_set_number_property(
    gui_window_t* win,
    const char* element_id,
    const char* prop_name,
    double value);
GUI_C_API gui_status_t GUI_C_CALL gui_window_layout(gui_window_t* win);
GUI_C_API gui_status_t GUI_C_CALL gui_window_element_bounds(
    const gui_window_t* win,
    const char* element_id,
    gui_rect_t* out_rect);

/* Event / Input / Focus / Visual State. */
GUI_C_API gui_status_t GUI_C_CALL gui_window_on_event(
    gui_window_t* win,
    const char* element_id,
    gui_event_kind_t kind,
    gui_event_callback_t callback,
    void* user_data);
GUI_C_API gui_status_t GUI_C_CALL gui_window_dispatch_pointer_move(
    gui_window_t* win,
    double x,
    double y);
GUI_C_API gui_status_t GUI_C_CALL gui_window_dispatch_pointer_down(
    gui_window_t* win,
    double x,
    double y);
GUI_C_API gui_status_t GUI_C_CALL gui_window_dispatch_pointer_up(
    gui_window_t* win,
    double x,
    double y);
GUI_C_API gui_status_t GUI_C_CALL gui_window_dispatch_key_down(
    gui_window_t* win,
    uint32_t key_code,
    uint32_t modifiers);
GUI_C_API gui_status_t GUI_C_CALL gui_window_dispatch_text_input(
    gui_window_t* win,
    const char* utf8_text);
GUI_C_API gui_status_t GUI_C_CALL gui_window_set_focus(
    gui_window_t* win,
    const char* element_id);
GUI_C_API gui_status_t GUI_C_CALL gui_window_visual_state(
    const gui_window_t* win,
    const char* element_id,
    gui_visual_state_t* out_state);

/* GXML / GCSS declarative mounting. */
GUI_C_API gui_status_t GUI_C_CALL gui_window_mount_gxml(
    gui_window_t* win,
    const char* gxml_utf8,
    const char* gcss_utf8,
    size_t* out_mounted_count);

/* Dialog / Modal Overlay stack. */
GUI_C_API gui_status_t GUI_C_CALL gui_window_open_dialog_overlay(
    gui_window_t* win,
    const char* overlay_id,
    const gui_rect_t* anchor,
    int32_t modal,
    const char* const* items,
    size_t item_count);
GUI_C_API gui_status_t GUI_C_CALL gui_window_close_top_overlay(
    gui_window_t* win,
    int32_t* out_closed);

/* DisplayList rendering summary. */
GUI_C_API gui_status_t GUI_C_CALL gui_window_render_frame(
    gui_window_t* win,
    gui_render_summary_t* out_summary);

#ifdef __cplusplus
}
#endif

#endif /* GRAPHICS_UI_C_API_H */
