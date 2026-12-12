#include "platform/macos/MacKeyMap.hpp"

#include <afferoryta/platform/KeyMaps.hpp>

// 가상 키 코드 (kVK_*) → 물리 Key 표는 Afferoryta 입력 SDK (ADR-0297). 여기는 Cocoa 창이 쓰는 수정자 플래그 해석만 남는다.
namespace sbx::platform::mac {

namespace {
constexpr u32 kCodeCount = 128; // kVK_* 는 0x00~0x7F
} // namespace

Key keyFromKeyCode(u32 keyCode) noexcept {
    return afferoryta::macos::keyFromKeyCode(keyCode);
}

std::optional<u32> keyCodeFromKey(Key key) noexcept {
    if (key == Key::Unknown) {
        return std::nullopt;
    }
    for (u32 code = 0; code < kCodeCount; ++code) {
        if (afferoryta::macos::keyFromKeyCode(code) == key) {
            return code;
        }
    }
    return std::nullopt;
}

std::optional<bool> modifierKeyDown(u32 keyCode, u64 flags) noexcept {
    switch (keyCode) {
    case 0x38:
        return (flags & kDeviceLeftShift) != 0;
    case 0x3C:
        return (flags & kDeviceRightShift) != 0;
    case 0x3B:
        return (flags & kDeviceLeftControl) != 0;
    case 0x3E:
        return (flags & kDeviceRightControl) != 0;
    case 0x3A:
        return (flags & kDeviceLeftOption) != 0;
    case 0x3D:
        return (flags & kDeviceRightOption) != 0;
    case 0x37:
        return (flags & kDeviceLeftCommand) != 0;
    case 0x36:
        return (flags & kDeviceRightCommand) != 0;
    case 0x39:
        return (flags & kFlagCapsLock) != 0;
    default:
        return std::nullopt;
    }
}

Modifiers modifiersFromFlags(u64 flags) noexcept {
    Modifiers m;
    if ((flags & kFlagShift) != 0) {
        m.bits |= Modifiers::kShift;
    }
    if ((flags & kFlagControl) != 0) {
        m.bits |= Modifiers::kCtrl;
    }
    if ((flags & kFlagOption) != 0) {
        m.bits |= Modifiers::kAlt;
    }
    if ((flags & kFlagCommand) != 0) {
        m.bits |= Modifiers::kSuper;
    }
    return m;
}

} // namespace sbx::platform::mac
