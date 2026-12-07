#include <graphics-ui/core/application_host.hpp>

#include "owner_id.hpp"
#include "utf8.hpp"
#include <cmath>
#include <exception>
#include <limits>
#include <map>
#include <new>
#include <thread>
#include <utility>

namespace graphics_ui::core {
namespace {
bool validMetrics(const HostWindowMetrics& metrics) noexcept {
    return std::isfinite(metrics.dpi_scale) && metrics.dpi_scale > 0 &&
        (metrics.minimized || (metrics.physical_width && metrics.physical_height)) &&
        std::isfinite(metrics.physical_width / metrics.dpi_scale) &&
        std::isfinite(metrics.physical_height / metrics.dpi_scale);
}

bool validModifiers(KeyModifiers modifiers) noexcept {
    constexpr auto mask = KeyModifiers::shift | KeyModifiers::control | KeyModifiers::alt | KeyModifiers::meta;
    return (static_cast<unsigned>(modifiers) & ~static_cast<unsigned>(mask)) == 0;
}

bool validText(std::string_view text) noexcept {
    return !text.contains('\0') && detail::validUtf8(text);
}

bool validSelection(std::string_view text, TextSelection selection) noexcept {
    const auto boundary = [text](std::size_t offset) {
        return offset <= text.size() && (offset == text.size() ||
            (static_cast<unsigned char>(text[offset]) & 0xc0) != 0x80);
    };
    return boundary(selection.anchor) && boundary(selection.caret);
}

Result<LayoutPoint> convert(LayoutPoint physical, double dpi_scale) noexcept {
    LayoutPoint point{physical.x / dpi_scale, physical.y / dpi_scale};
    if (!std::isfinite(point.x) || !std::isfinite(point.y)) return std::unexpected(ErrorCode::invalid_argument);
    return point;
}

void rememberError(std::optional<ErrorCode>& error, Result<void> result) noexcept {
    if (!result && !error) error = result.error();
}
Result<void> outcome(std::optional<ErrorCode> error) noexcept {
    return error ? Result<void>{std::unexpected(*error)} : Result<void>{};
}
} // namespace

bool isLogicalKey(KeyCode key) noexcept {
    if ((key >= keyCode(LogicalKey::digit0) && key <= keyCode(LogicalKey::digit9)) ||
        (key >= keyCode(LogicalKey::a) && key <= keyCode(LogicalKey::z)) ||
        (key >= keyCode(LogicalKey::f1) && key <= keyCode(LogicalKey::f24)) ||
        (key >= keyCode(LogicalKey::minus) && key <= keyCode(LogicalKey::slash))) return true;
    switch (static_cast<LogicalKey>(key)) {
    case LogicalKey::backspace: case LogicalKey::tab: case LogicalKey::enter:
    case LogicalKey::shift: case LogicalKey::control: case LogicalKey::alt: case LogicalKey::meta:
    case LogicalKey::escape: case LogicalKey::space: case LogicalKey::page_up: case LogicalKey::page_down:
    case LogicalKey::end: case LogicalKey::home: case LogicalKey::left: case LogicalKey::up:
    case LogicalKey::right: case LogicalKey::down: case LogicalKey::insert: case LogicalKey::delete_key:
        return true;
    default: return false;
    }
}

struct ApplicationHost::Impl {
    struct Composition {
        HostCompositionHandle handle;
        ComponentHandle target;
        std::uint64_t focus_identity;
    };
    struct Window {
        HostWindowState state;
        HostWindowCallbacks callbacks;
        // Reverse destruction order releases dispatcher bindings before the tree.
        std::unique_ptr<ComponentTree> tree;
        std::unique_ptr<InputDispatcher> input;
        std::optional<Composition> composition;
    };
    struct Operation {
        explicit Operation(Impl& impl) : impl(impl) { impl.busy = true; }
        ~Operation() { impl.busy = false; }
        Impl& impl;
    };

    struct ClipboardOperation {
        explicit ClipboardOperation(Impl& impl) : impl(impl), was_busy(impl.busy) {
            impl.busy = impl.clipboard_busy = true;
        }
        ~ClipboardOperation() { impl.clipboard_busy = false; impl.busy = was_busy; }
        Impl& impl;
        bool was_busy;
    };

    std::optional<ErrorCode> access(bool mutating) const noexcept {
        if (thread != std::this_thread::get_id()) return ErrorCode::wrong_thread;
        if (closed) return ErrorCode::closed;
        if (mutating && busy) return ErrorCode::busy;
        return {};
    }

    Result<Window*> find(HostWindowHandle handle, bool mutating = true) const noexcept {
        if (auto error = access(mutating)) return std::unexpected(*error);
        const auto found = windows.find(handle.serial_);
        if (found == windows.end()) return std::unexpected(ErrorCode::stale_handle);
        return found->second.get();
    }

    Result<Composition> focusedText(Window& window) const noexcept {
        if (!window.state.focused || window.state.metrics.minimized || !window.callbacks.text)
            return std::unexpected(ErrorCode::invalid_argument);
        const auto focus = window.input->focus();
        if (!focus) return std::unexpected(focus.error());
        if (!*focus) return std::unexpected(ErrorCode::stale_handle);
        const auto identity = window.input->focusIdentity(**focus);
        if (!identity) return std::unexpected(identity.error());
        if (!*identity) return std::unexpected(ErrorCode::stale_handle);
        return Composition{{}, **focus, *identity};
    }

    Result<void> cancel(Window& window) {
        if (!window.composition) return {};
        const auto composition = *window.composition;
        window.composition.reset();
        return window.callbacks.text({HostTextAction::cancel, composition.target, composition.handle, {}, {}});
    }

    Result<void> reconcile(Window& window) {
        if (!window.composition) return {};
        const auto current = focusedText(window);
        if (current && current->focus_identity == window.composition->focus_identity &&
            current->target == window.composition->target) return {};
        return cancel(window);
    }

    Result<Composition> matching(Window& window, HostCompositionHandle handle) {
        if (auto synced = reconcile(window); !synced) return std::unexpected(synced.error());
        if (!window.composition || window.composition->handle != handle)
            return std::unexpected(ErrorCode::stale_handle);
        return *window.composition;
    }

    Result<void> deactivate(Window& window) {
        if (window.state.focused) {
            window.state.focused = false;
            if (window.state.revision != std::numeric_limits<std::uint64_t>::max()) ++window.state.revision;
        }
        std::optional<ErrorCode> error;
        // Invalidate the native session before invoking application code.
        rememberError(error, cancel(window));
        rememberError(error, window.input->cancelPointers());
        rememberError(error, window.input->setFocus({}));
        return outcome(error);
    }

    Result<std::optional<ComponentHandle>> hit(Window& window, LayoutPoint point) const {
        if (!window.callbacks.hit_test) return std::optional<ComponentHandle>{};
        const auto target = window.callbacks.hit_test(point);
        if (!target) return target;
        const auto info = window.tree->resolve(*target);
        if (!info) return std::unexpected(info.error());
        return info->effectively_visible ? target : std::nullopt;
    }

    const std::thread::id thread = std::this_thread::get_id();
    std::map<std::uint64_t, std::unique_ptr<Window>> windows;
    std::optional<HostWindowHandle> focused;
    bool busy{}, clipboard_busy{}, closed{};
};

ApplicationHost::ApplicationHost(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

Result<std::unique_ptr<ApplicationHost>> ApplicationHost::create() {
    try {
        return std::unique_ptr<ApplicationHost>(new ApplicationHost(std::make_unique<Impl>()));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

ApplicationHost::~ApplicationHost() noexcept {
    if (impl_->thread != std::this_thread::get_id() || impl_->busy) std::terminate();
    impl_->closed = true;
    // Explicit close routes cancellation while callbacks are still usable.
    // Destruction invalidates all leases without calling native callbacks.
    impl_->windows.clear();
}

Result<HostWindowHandle> ApplicationHost::openWindow(HostWindowMetrics metrics, HostWindowCallbacks callbacks) {
    if (auto error = impl_->access(true)) return std::unexpected(*error);
    if (!validMetrics(metrics)) return std::unexpected(ErrorCode::invalid_argument);
    const auto serial = detail::allocateOwner();
    if (!serial) return std::unexpected(ErrorCode::limit_exceeded);
    Impl::Operation operation(*impl_);
    try {
        auto tree = ComponentTree::create();
        if (!tree) return std::unexpected(tree.error());
        auto input = InputDispatcher::create(**tree);
        if (!input) return std::unexpected(input.error());
        auto window = std::make_unique<Impl::Window>();
        window->state = {metrics, false, 1};
        window->callbacks = std::move(callbacks);
        window->tree = std::move(*tree);
        window->input = std::move(*input);
        impl_->windows.emplace(serial, std::move(window));
        return HostWindowHandle{serial};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<HostWindowContext> ApplicationHost::context(HostWindowHandle handle) noexcept {
    auto window = impl_->find(handle, false);
    if (!window) return std::unexpected(window.error());
    return HostWindowContext{*(*window)->tree, *(*window)->input};
}

Result<HostWindowState> ApplicationHost::state(HostWindowHandle handle) const noexcept {
    auto window = impl_->find(handle, false);
    if (!window) return std::unexpected(window.error());
    return (*window)->state;
}

Result<LayoutPoint> ApplicationHost::toLogical(HostWindowHandle handle, LayoutPoint physical) const noexcept {
    auto window = impl_->find(handle, false);
    if (!window) return std::unexpected(window.error());
    return convert(physical, (*window)->state.metrics.dpi_scale);
}

Result<void> ApplicationHost::setMetrics(HostWindowHandle handle, HostWindowMetrics metrics) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    if (!validMetrics(metrics)) return std::unexpected(ErrorCode::invalid_argument);
    auto& window = **found;
    if (window.state.metrics == metrics) return {};
    if (window.state.revision >= std::numeric_limits<std::uint64_t>::max() - 1)
        return std::unexpected(ErrorCode::limit_exceeded);
    Impl::Operation operation(*impl_);
    window.state.metrics = metrics;
    ++window.state.revision;
    if (metrics.minimized) {
        if (impl_->focused == handle) impl_->focused.reset();
        return impl_->deactivate(window);
    }
    return {};
}

Result<void> ApplicationHost::setFocused(HostWindowHandle handle, bool focused) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    auto& window = **found;
    if (focused && window.state.metrics.minimized) return std::unexpected(ErrorCode::invalid_argument);
    if (focused && window.state.focused) return {};
    if (focused && window.state.revision == std::numeric_limits<std::uint64_t>::max())
        return std::unexpected(ErrorCode::limit_exceeded);
    Impl::Operation operation(*impl_);
    if (!focused) {
        if (impl_->focused == handle) impl_->focused.reset();
        return impl_->deactivate(window);
    }
    std::optional<ErrorCode> error;
    if (impl_->focused) {
        auto& previous = *impl_->windows.at(impl_->focused->serial_);
        impl_->focused.reset();
        rememberError(error, impl_->deactivate(previous));
    }
    // The OS has transferred focus. Cleanup failure must not leave a
    // different window (or no window) falsely receiving the next native key.
    window.state.focused = true;
    ++window.state.revision;
    impl_->focused = handle;
    return outcome(error);
}

Result<DispatchResult> ApplicationHost::pointer(HostWindowHandle handle, PointerEvent physical) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    auto& window = **found;
    if (window.state.metrics.minimized || physical.action < PointerAction::down || physical.action > PointerAction::cancel ||
        physical.button < PointerButton::none || physical.button > PointerButton::auxiliary2 || !validModifiers(physical.modifiers))
        return std::unexpected(ErrorCode::invalid_argument);
    const auto point = convert({physical.x, physical.y}, window.state.metrics.dpi_scale);
    if (!point) return std::unexpected(point.error());
    physical.x = point->x;
    physical.y = point->y;
    Impl::Operation operation(*impl_);
    if (auto synced = impl_->reconcile(window); !synced) return std::unexpected(synced.error());
    const auto target = physical.action == PointerAction::cancel ?
        Result<std::optional<ComponentHandle>>{std::optional<ComponentHandle>{}} : impl_->hit(window, *point);
    if (!target) return std::unexpected(target.error());
    auto routed = window.input->dispatchPointer(physical, *target);
    if (!routed) return routed;
    if (auto synced = impl_->reconcile(window); !synced) return std::unexpected(synced.error());
    return routed;
}

Result<bool> ApplicationHost::scroll(HostWindowHandle handle, HostScrollEvent physical) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    auto& window = **found;
    if (window.state.metrics.minimized || physical.hit || !validModifiers(physical.modifiers) ||
        physical.unit < HostScrollUnit::pixel || physical.unit > HostScrollUnit::page ||
        !std::isfinite(physical.delta_x) || !std::isfinite(physical.delta_y))
        return std::unexpected(ErrorCode::invalid_argument);
    const auto point = convert(physical.position, window.state.metrics.dpi_scale);
    if (!point) return std::unexpected(point.error());
    physical.position = *point;
    if (physical.unit == HostScrollUnit::pixel) {
        const auto delta = convert({physical.delta_x, physical.delta_y}, window.state.metrics.dpi_scale);
        if (!delta) return std::unexpected(delta.error());
        physical.delta_x = delta->x;
        physical.delta_y = delta->y;
    }
    Impl::Operation operation(*impl_);
    if (auto synced = impl_->reconcile(window); !synced) return std::unexpected(synced.error());
    const auto hit = impl_->hit(window, *point);
    if (!hit) return std::unexpected(hit.error());
    physical.hit = *hit;
    if (!window.callbacks.scroll) return false;
    auto result = window.callbacks.scroll(physical);
    if (!result) return result;
    if (auto synced = impl_->reconcile(window); !synced) return std::unexpected(synced.error());
    return result;
}

Result<DispatchResult> ApplicationHost::key(HostWindowHandle handle, KeyEvent event) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    auto& window = **found;
    if (!window.state.focused || window.state.metrics.minimized || !isLogicalKey(event.chord.key) ||
        !validModifiers(event.chord.modifiers) || (event.action != KeyAction::down && event.action != KeyAction::up) ||
        (event.action == KeyAction::up && event.repeat)) return std::unexpected(ErrorCode::invalid_argument);
    Impl::Operation operation(*impl_);
    if (auto synced = impl_->reconcile(window); !synced) return std::unexpected(synced.error());
    // Native adapters must let the IME consume keys first. Do not send
    // editing/shortcut keys to the model while preview owns the session.
    if (window.composition) return std::unexpected(ErrorCode::busy);
    auto routed = window.input->dispatchKey(event);
    if (!routed) return routed;
    if (!routed->handled && event.action == KeyAction::down && !event.repeat &&
        event.chord.key == keyCode(LogicalKey::tab) &&
        (event.chord.modifiers == KeyModifiers::none || event.chord.modifiers == KeyModifiers::shift)) {
        auto moved = window.input->moveFocus(event.chord.modifiers == KeyModifiers::shift ?
            FocusDirection::backward : FocusDirection::forward);
        if (!moved) return std::unexpected(moved.error());
        return DispatchResult{*moved, moved->has_value()};
    }
    return routed;
}

Result<void> ApplicationHost::cancelPointers(HostWindowHandle handle) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    Impl::Operation operation(*impl_);
    std::optional<ErrorCode> error;
    rememberError(error, (*found)->input->cancelPointers());
    rememberError(error, impl_->reconcile(**found));
    return outcome(error);
}

Result<void> ApplicationHost::synchronizeInput(HostWindowHandle handle) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    Impl::Operation operation(*impl_);
    return impl_->reconcile(**found);
}

Result<HostCompositionHandle> ApplicationHost::beginComposition(HostWindowHandle handle) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    auto& window = **found;
    Impl::Operation operation(*impl_);
    if (auto synced = impl_->reconcile(window); !synced) return std::unexpected(synced.error());
    if (window.composition) return std::unexpected(ErrorCode::busy);
    auto focus = impl_->focusedText(window);
    if (!focus) return std::unexpected(focus.error());
    const auto serial = detail::allocateOwner();
    if (!serial) return std::unexpected(ErrorCode::limit_exceeded);
    focus->handle = HostCompositionHandle{serial};
    const auto started = window.callbacks.text({HostTextAction::start, focus->target, focus->handle, {}, {}});
    if (!started) return std::unexpected(started.error());
    window.composition = *focus;
    if (auto synced = impl_->reconcile(window); !synced) return std::unexpected(synced.error());
    if (!window.composition) return std::unexpected(ErrorCode::stale_handle);
    return focus->handle;
}

Result<void> ApplicationHost::updateComposition(HostWindowHandle handle, HostCompositionHandle token,
    std::string_view utf8, TextSelection selection) {
    return updateComposition(handle, token, utf8, selection, {});
}

Result<void> ApplicationHost::updateComposition(HostWindowHandle handle, HostCompositionHandle token,
    std::string_view utf8, TextSelection selection, std::span<const TextFeedbackSpan> feedback) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    if (!validSelection(utf8, selection) || !validateTextFeedback(utf8, feedback))
        return std::unexpected(ErrorCode::invalid_argument);
    auto& window = **found;
    Impl::Operation operation(*impl_);
    auto current = impl_->matching(window, token);
    if (!current) return std::unexpected(current.error());
    auto result = window.callbacks.text({HostTextAction::update, current->target, token, utf8, selection, feedback});
    if (!result) return result;
    return impl_->reconcile(window);
}

Result<void> ApplicationHost::commitComposition(HostWindowHandle handle, HostCompositionHandle token, std::string_view utf8) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    if (!validText(utf8)) return std::unexpected(ErrorCode::invalid_argument);
    auto& window = **found;
    Impl::Operation operation(*impl_);
    auto current = impl_->matching(window, token);
    if (!current) return std::unexpected(current.error());
    auto result = window.callbacks.text({HostTextAction::commit, current->target, token, utf8, {}});
    if (result) window.composition.reset();
    return result;
}

Result<void> ApplicationHost::cancelComposition(HostWindowHandle handle, HostCompositionHandle token) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    auto& window = **found;
    Impl::Operation operation(*impl_);
    auto current = impl_->matching(window, token);
    if (!current) return std::unexpected(current.error());
    return impl_->cancel(window);
}

Result<void> ApplicationHost::commitText(HostWindowHandle handle, std::string_view utf8) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    if (!validText(utf8)) return std::unexpected(ErrorCode::invalid_argument);
    auto& window = **found;
    Impl::Operation operation(*impl_);
    if (auto synced = impl_->reconcile(window); !synced) return synced;
    if (window.composition) return std::unexpected(ErrorCode::busy);
    auto focus = impl_->focusedText(window);
    if (!focus) return std::unexpected(focus.error());
    return window.callbacks.text({HostTextAction::commit, focus->target, {}, utf8, {}});
}

Result<std::string> ApplicationHost::readClipboard(HostWindowHandle handle) {
    auto found = impl_->find(handle, false);
    if (!found) return std::unexpected(found.error());
    if (impl_->clipboard_busy) return std::unexpected(ErrorCode::busy);
    auto& window = **found;
    if (!window.state.focused || !window.callbacks.read_clipboard) return std::unexpected(ErrorCode::invalid_argument);
    Impl::ClipboardOperation operation(*impl_);
    auto text = window.callbacks.read_clipboard();
    if (text && !validText(*text)) return std::unexpected(ErrorCode::invalid_argument);
    return text;
}

Result<void> ApplicationHost::writeClipboard(HostWindowHandle handle, std::string_view utf8) {
    auto found = impl_->find(handle, false);
    if (!found) return std::unexpected(found.error());
    if (impl_->clipboard_busy) return std::unexpected(ErrorCode::busy);
    auto& window = **found;
    if (!window.state.focused || !window.callbacks.write_clipboard || !validText(utf8))
        return std::unexpected(ErrorCode::invalid_argument);
    Impl::ClipboardOperation operation(*impl_);
    return window.callbacks.write_clipboard(utf8);
}

Result<void> ApplicationHost::closeWindow(HostWindowHandle handle) {
    auto found = impl_->find(handle);
    if (!found) return std::unexpected(found.error());
    Impl::Operation operation(*impl_);
    if (impl_->focused == handle) impl_->focused.reset();
    auto result = impl_->deactivate(**found);
    impl_->windows.erase(handle.serial_);
    return result;
}

Result<void> ApplicationHost::close() {
    if (impl_->thread != std::this_thread::get_id()) return std::unexpected(ErrorCode::wrong_thread);
    if (impl_->busy) return std::unexpected(ErrorCode::busy);
    if (impl_->closed) return {};
    Impl::Operation operation(*impl_);
    std::optional<ErrorCode> error;
    impl_->focused.reset();
    for (auto& [serial, window] : impl_->windows) rememberError(error, impl_->deactivate(*window));
    impl_->closed = true;
    impl_->windows.clear();
    return outcome(error);
}

} // namespace graphics_ui::core
