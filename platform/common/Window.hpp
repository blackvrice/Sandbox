#pragma once
// 창. docs/07-PLATFORM.md 2~3장.
//
// 창은 렌더링하지 않는다 (clear/display 없음). 콜백을 받지 않고 이벤트 큐를 채운다.
// 창·이벤트는 만든 스레드(메인 스레드)에서만 다룬다.

#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "foundation/types/Error.hpp"
#include "foundation/types/Types.hpp"
#include "platform/common/PlatformEvent.hpp"

namespace sbx::platform {

// Linux 의 창 시스템 (--platform). Windows · macOS 는 무시한다. docs/07-PLATFORM.md 6.2, ADR-0034.
enum class WindowSystem : u8 {
    Auto = 0, // WAYLAND_DISPLAY 가 있으면 Wayland, 안 되면 X11
    X11,
    Wayland
};

struct WindowDesc {
    u32 width = 1600; // 논리 단위 (highDpi 면 contentScale 을 곱한 픽셀로 만든다)
    u32 height = 900;
    std::string title = "Genesyra";
    bool resizable = true;
    bool highDpi = true; // false 면 contentScale 을 1 로 고정한다 (논리 = 픽셀)
    WindowSystem system = WindowSystem::Auto;
};

enum class CursorShape : u8 {
    Arrow = 0,
    TextInput, // I-beam
    Hand,
    ResizeAll,
    ResizeEW,
    ResizeNS,
    ResizeNESW,
    ResizeNWSE,
    NotAllowed,
    Hidden,
    Count
};

// RHI 만 쓴다. 의미는 kind 에 따라 다르다 (07 3장).
struct NativeWindowHandle {
    enum class Kind : u8 { None, Win32, Xlib, Xcb, Wayland, Cocoa };
    Kind kind = Kind::None;
    void* window = nullptr;  // HWND | Window | xcb_window_t | wl_surface* | CAMetalLayer*
    void* display = nullptr; // HINSTANCE | Display* | xcb_connection_t* | wl_display* | nullptr
    // Xlib 창의 같은 연결의 xcb_connection_t* (XGetXCBConnection — window 는 그대로 X 창 id). Graphics SDK 는 Linux 에서
    // XCB 표면만 만든다 (ADR-0170). 다른 종류는 nullptr
    void* xcbConnection = nullptr;
};

class IWindow {
public:
    virtual ~IWindow() = default;

    // OS 메시지를 처리해 out 에 쌓기만 한다. out 을 비우지 않는다 (호출자가 비운다).
    virtual void pollEvents(PlatformEventQueue& out) = 0;
    // 이벤트가 오거나 timeout 이 지날 때까지 잔다 (최소화 중 CPU 절약). 이벤트를 꺼내지는 않는다.
    virtual void waitEvents(std::chrono::milliseconds timeout) = 0;

    [[nodiscard]] virtual Extent2D framebufferSize() const = 0; // 픽셀
    [[nodiscard]] virtual Extent2D windowSize() const = 0;      // 논리 단위
    [[nodiscard]] virtual f32 contentScale() const = 0;         // DPI 배율 (96 DPI = 1.0)
    // CloseRequested 를 낸 뒤 true. 창을 실제로 닫는 것은 소유자가 파괴할 때다.
    [[nodiscard]] virtual bool shouldClose() const = 0;
    [[nodiscard]] virtual bool minimized() const = 0;
    [[nodiscard]] virtual bool focused() const = 0;

    virtual void setTitle(std::string_view utf8) = 0;
    virtual void setCursor(CursorShape shape) = 0;
    // 커서를 숨기고 창 안에 가둔다. 이동은 MouseMove.delta 로 (Raw Input).
    virtual void setCursorCaptured(bool captured) = 0;
    [[nodiscard]] virtual bool cursorCaptured() const = 0;
    // 텍스트 입력(IME 포함)을 켜고 끈다. 끄면 TextInput 이 오지 않고 IME 가 키를 가로채지 않는다. 기본: 끔.
    virtual void setTextInputActive(bool active) = 0;
    [[nodiscard]] virtual bool textInputActive() const = 0;
    // 글자 칸의 커서 자리 (논리 단위 — 창 내용의 왼쪽 위 기준, 줄 높이) — IME 조합 · 후보 창을 그 자리에 (v0.9 NG-05).
    // 조합 중 글자는 OS 의 조합 창이 그리고 문서에는 확정된 글자 (TextInput) 만 온다. 기본: 아무것도 하지 않는다 (Win32
    // · macOS 가 구현, Wayland · X11 은 [계획])
    virtual void setTextInputArea(f32 x, f32 y, f32 lineHeight) {
        (void)x;
        (void)y;
        (void)lineHeight;
    }

    // 바깥 파일 놓기 (FilesDropped — UI-R3-10, ADR-0275) 를 켜고 끈다. 기본: 끔 (게임은 받지 않는다 — Studio 작업 공간이 켠다).
    // Win32 가 구현 (DragAcceptFiles · WM_DROPFILES), X11 · Wayland · Cocoa 는 [계획] — 켜도 이벤트가 오지 않는다
    virtual void setFileDropEnabled(bool enabled) { (void)enabled; }
    [[nodiscard]] virtual bool fileDropEnabled() const { return false; }

    [[nodiscard]] virtual std::string clipboardText() const = 0;
    virtual void setClipboardText(std::string_view utf8) = 0;

    [[nodiscard]] virtual NativeWindowHandle nativeHandle() const = 0;
    // 이 창의 구현: "Win32" | "X11" | "Wayland" | "Headless" (로그 · 제목 줄)
    [[nodiscard]] virtual std::string_view backendName() const = 0;
};

// 이 OS 의 창. platform/<os>/ 가 구현한다. 창이 없는 빌드(macOS — Phase 14, Linux 창 옵션을 끈 빌드)는 Unsupported.
[[nodiscard]] Expected<std::unique_ptr<IWindow>> createWindow(const WindowDesc& desc);

[[nodiscard]] std::string_view windowSystemName(WindowSystem s) noexcept; // "auto" | "x11" | "wayland"
[[nodiscard]] std::optional<WindowSystem> parseWindowSystem(std::string_view name) noexcept;

} // namespace sbx::platform
