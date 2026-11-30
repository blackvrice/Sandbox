#pragma once

#include <graphics-ui/core/controls.hpp>
#include <graphics-ui/core/text.hpp>

#include <chrono>
#include <functional>
#include <string>
#include <string_view>

namespace graphics_ui::core {

// Stable logical values, independent of the window system. The existing control
// keys and ASCII shortcut identifiers keep their published numeric values.
enum class LogicalKey : KeyCode {
    backspace = 8, tab = 9, enter = 13, shift = 16, control = 17, alt = 18,
    escape = 27, space = 32, page_up = 33, page_down = 34, end = 35, home = 36,
    left = 37, up = 38, right = 39, down = 40, insert = 45, delete_key = 46,
    digit0 = 48, digit1, digit2, digit3, digit4, digit5, digit6, digit7, digit8, digit9,
    a = 65, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u, v, w, x, y, z,
    meta = 91,
    f1 = 112, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12,
    f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24,
    minus = 256, equal, left_bracket, right_bracket, backslash, semicolon, apostrophe,
    grave, comma, period, slash,
};
[[nodiscard]] constexpr KeyCode keyCode(LogicalKey key) noexcept { return static_cast<KeyCode>(key); }
[[nodiscard]] bool isLogicalKey(KeyCode key) noexcept;

class HostWindowHandle {
public:
    HostWindowHandle() = default;
    bool operator==(const HostWindowHandle&) const = default;
private:
    friend class ApplicationHost;
    explicit HostWindowHandle(std::uint64_t serial) noexcept : serial_(serial) {}
    std::uint64_t serial_{};
};

class HostCompositionHandle {
public:
    HostCompositionHandle() = default;
    bool operator==(const HostCompositionHandle&) const = default;
private:
    friend class ApplicationHost;
    explicit HostCompositionHandle(std::uint64_t serial) noexcept : serial_(serial) {}
    std::uint64_t serial_{};
};

struct HostWindowMetrics {
    std::uint32_t physical_width{}, physical_height{};
    double dpi_scale = 1;
    bool minimized{};
    bool operator==(const HostWindowMetrics&) const = default;
};

struct HostWindowState {
    HostWindowMetrics metrics;
    bool focused{};
    std::uint64_t revision{};
};

enum class HostScrollUnit { pixel, line, page };
struct HostScrollEvent {
    LayoutPoint position;
    double delta_x{}, delta_y{};
    HostScrollUnit unit = HostScrollUnit::line;
    KeyModifiers modifiers = KeyModifiers::none;
    std::optional<ComponentHandle> hit{};
};

enum class HostTextAction { start, update, commit, cancel };
struct HostTextEvent {
    HostTextAction action;
    ComponentHandle target;
    std::optional<HostCompositionHandle> composition;
    std::string_view utf8; // Borrowed during callback.
    // Selection in the preview, expressed as UTF-8 byte offsets.
    TextSelection selection;
    // Borrowed preview-relative feedback, populated only for update events.
    std::span<const TextFeedbackSpan> feedback{};
};

struct HostWindowCallbacks {
    // Coordinates are logical client coordinates. Callbacks execute on the
    // host's UI thread and must not throw or destroy the host.
    std::function<std::optional<ComponentHandle>(LayoutPoint)> hit_test;
    std::function<Result<bool>(const HostScrollEvent&)> scroll;
    std::function<Result<void>(const HostTextEvent&)> text;
    std::function<Result<std::string>()> read_clipboard;
    std::function<Result<void>(std::string_view)> write_clipboard;
};

struct HostWindowContext {
    // Borrowed until closeWindow/close/destruction; native window and GPU
    // resources remain the platform adapter's responsibility. Do not close
    // the borrowed tree or dispatcher directly; close the window instead.
    ComponentTree& tree;
    InputDispatcher& input;
};

class ApplicationHost {
public:
    [[nodiscard]] static Result<std::unique_ptr<ApplicationHost>> create();
    ApplicationHost(const ApplicationHost&) = delete;
    ApplicationHost& operator=(const ApplicationHost&) = delete;
    ~ApplicationHost() noexcept;

    [[nodiscard]] Result<HostWindowHandle> openWindow(HostWindowMetrics metrics, HostWindowCallbacks callbacks = {});
    [[nodiscard]] Result<HostWindowContext> context(HostWindowHandle window) noexcept;
    [[nodiscard]] Result<HostWindowState> state(HostWindowHandle window) const noexcept;
    [[nodiscard]] Result<void> setMetrics(HostWindowHandle window, HostWindowMetrics metrics);
    // Native focus loss/transfer is terminal for old input leases, even if
    // a cancellation callback reports an error.
    [[nodiscard]] Result<void> setFocused(HostWindowHandle window, bool focused);
    [[nodiscard]] Result<LayoutPoint> toLogical(HostWindowHandle window, LayoutPoint physical) const noexcept;

    // Pointer/scroll ingress has physical client coordinates. Pixel deltas
    // are converted to logical units; line/page deltas are left unchanged.
    [[nodiscard]] Result<DispatchResult> pointer(HostWindowHandle window, PointerEvent physical);
    [[nodiscard]] Result<bool> scroll(HostWindowHandle window, HostScrollEvent physical);
    [[nodiscard]] Result<DispatchResult> key(HostWindowHandle window, KeyEvent event);
    [[nodiscard]] Result<void> cancelPointers(HostWindowHandle window);
    // After direct tree/focus edits, reconcile any invalidated text preview
    // before publishing the next frame, even without a new native event.
    [[nodiscard]] Result<void> synchronizeInput(HostWindowHandle window);

    // IME preview never edits committed text. Native result/cancel messages
    // must present their exact composition token; focus changes invalidate it.
    [[nodiscard]] Result<HostCompositionHandle> beginComposition(HostWindowHandle window);
    [[nodiscard]] Result<void> updateComposition(HostWindowHandle window, HostCompositionHandle composition,
        std::string_view utf8, TextSelection selection);
    [[nodiscard]] Result<void> updateComposition(HostWindowHandle window, HostCompositionHandle composition,
        std::string_view utf8, TextSelection selection, std::span<const TextFeedbackSpan> feedback);
    [[nodiscard]] Result<void> commitComposition(HostWindowHandle window, HostCompositionHandle composition,
        std::string_view utf8);
    [[nodiscard]] Result<void> cancelComposition(HostWindowHandle window, HostCompositionHandle composition);
    [[nodiscard]] Result<void> commitText(HostWindowHandle window, std::string_view utf8);

    // Clipboard is host-owned, UTF-8 only; no platform global state in Core.
    // Synchronous control callbacks may use it; recursive clipboard calls fail.
    [[nodiscard]] Result<std::string> readClipboard(HostWindowHandle window);
    [[nodiscard]] Result<void> writeClipboard(HostWindowHandle window, std::string_view utf8);
    [[nodiscard]] Result<void> closeWindow(HostWindowHandle window);
    [[nodiscard]] Result<void> close();

    [[nodiscard]] static std::chrono::steady_clock::time_point now() noexcept {
        return std::chrono::steady_clock::now();
    }

private:
    struct Impl;
    explicit ApplicationHost(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
