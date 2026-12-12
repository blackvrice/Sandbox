#pragma once
// 키 · 마우스 버튼 · 수정자. docs/07-PLATFORM.md 4장, ADR-0017 · ADR-0297.
//
// Key 는 **물리 키 위치**다 (USB HID / SDL scancode 와 같은 생각). 이름은 미국 QWERTY 배열의 글자를 빌린다:
// 프랑스어 AZERTY 에서 'A' 자리를 눌러도 Key::Q 다. 그래서 바인딩(ActionMap)이 배열과 무관하다.
// 글자 입력은 Key 가 아니라 TextInput 이벤트로 받는다 (I4).
//
// 구현은 Afferoryta 입력 SDK (ADR-0297) — 열거 · 이름 표 · 수정자는 Afferoryta 의 것을 별칭으로 보여 준다.
// 값과 이름은 옛 Sandbox 표와 같다 (Unknown … Lang2). Afferoryta 0.1 이 그 뒤에 더한 키 (Lang3~5 · 일본어 배열 ·
// 미디어 키 …) 도 이름으로 바인딩할 수 있다. settings/input.json 의 키 이름은 그대로 읽힌다.
#include <array>
#include <optional>
#include <string_view>

#include <afferoryta/keyboard/Key.hpp>
#include <afferoryta/mouse/Mouse.hpp>

#include "foundation/types/Types.hpp"

namespace sbx::platform {

using afferoryta::Key;
using afferoryta::kKeyCount;
// "W", "Digit1", "LeftCtrl", "Kp0", "Lang1" … 설정 파일과 UI 가 쓰는 이름. Unknown 은 "Unknown".
using afferoryta::keyName;
// 대소문자 구분. 이름이 없으면 nullopt ("Unknown" 도 nullopt — 바인딩할 수 없다).
using afferoryta::keyFromName;

using afferoryta::MouseButton;
using afferoryta::kMouseButtonCount;
// "MouseLeft", "MouseRight", "MouseMiddle", "MouseX1", "MouseX2" — Sandbox 설정 파일의 이름 (Afferoryta 의 mouseButtonName 은 "Left" … 라
// 앞에 "Mouse" 를 붙인 Sandbox 표를 둔다 — 키 이름과 한 이름 공간이라 겹치지 않게. 이름이 다른 것은 ADL 로 Afferoryta 의 것과 겹치지 않게)
[[nodiscard]] constexpr std::string_view mouseButtonBindingName(MouseButton b) noexcept {
    constexpr std::array<std::string_view, kMouseButtonCount> kNames{"MouseLeft", "MouseRight", "MouseMiddle", "MouseX1",
                                                                      "MouseX2"};
    const auto i = static_cast<usize>(b);
    return i < kNames.size() ? kNames[i] : std::string_view{"MouseUnknown"};
}
[[nodiscard]] constexpr std::optional<MouseButton> mouseButtonFromBindingName(std::string_view name) noexcept {
    for (usize i = 0; i < kMouseButtonCount; ++i) {
        if (mouseButtonBindingName(static_cast<MouseButton>(i)) == name) {
            return static_cast<MouseButton>(i);
        }
    }
    return std::nullopt;
}

// 수정자 비트 집합. 좌우를 구분하지 않는다 (바인딩용).
using afferoryta::Modifiers;
// 수정자 키 자신이 만드는 비트 (LeftShift → kShift). 수정자가 아니면 0.
using afferoryta::modifierBitOf;

} // namespace sbx::platform
