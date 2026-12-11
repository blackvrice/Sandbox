// 게임패드 (docs/07-PLATFORM.md I5 — v0.7 NG-06 (4), ADR-0107 · ADR-0297): Afferoryta 패드 상태 → GamepadState (버튼 비트 ·
// 스틱 죽은 영역 · 트리거 문턱),
// InputSystem 의 setGamepads (새로 눌린 버튼 · 부르지 않은 프레임 · 포커스 없음 · 키보드 캡처는 패드도 뺀다), 소스
#include <doctest/doctest.h>

#include <array>

#include "platform/common/InputSystem.hpp"

using namespace sbx;
using namespace sbx::platform;

namespace {

u32 bit(GamepadButton b) {
    return 1u << static_cast<u32>(b);
}

std::array<GamepadState, kMaxGamepads> pads(u32 buttons, f32 leftX = 0) {
    std::array<GamepadState, kMaxGamepads> out{};
    out[0].connected = true;
    out[0].buttons = buttons;
    out[0].axes[static_cast<usize>(GamepadAxis::LeftX)] = leftX;
    return out;
}

} // namespace

TEST_SUITE("platform") {
    TEST_CASE("gamepad: Afferoryta 패드 → GamepadState — 버튼 비트, 스틱 죽은 영역 · 다시 늘리기 · 부호, 트리거 문턱") {
        // 패드 원값 (Afferoryta Win32Backend 가 XInput 을 −1..1 · 0..1 로 나눈 값) 을 XInput 정수로 적는다
        const auto stick = [](i32 v) { return v < 0 ? static_cast<f32>(v) / 32768.0f : static_cast<f32>(v) / 32767.0f; };
        const auto axis = [&](i32 lx, i32 ly) {
            afferoryta::GamepadState p;
            p.connected = true;
            p.axes[static_cast<usize>(GamepadAxis::LeftX)] = stick(lx);
            p.axes[static_cast<usize>(GamepadAxis::LeftY)] = stick(ly);
            return gamepadFromAfferoryta(p);
        };
        CHECK(axis(0, 0).axis(GamepadAxis::LeftX) == 0.0f);
        CHECK(axis(7849, 0).axis(GamepadAxis::LeftX) == 0.0f);
        CHECK(axis(-7849, 0).axis(GamepadAxis::LeftX) == 0.0f);
        CHECK(axis(32767, 0).axis(GamepadAxis::LeftX) == 1.0f);
        CHECK(axis(-32768, 0).axis(GamepadAxis::LeftX) == -1.0f); // 32768 은 1 로 자른다
        CHECK(axis(7849 + (32767 - 7849) / 2, 0).axis(GamepadAxis::LeftX) == doctest::Approx(0.5f).epsilon(0.001));
        // 축마다 따로 — 한 축이 죽은 영역 안이어도 다른 축은 그대로
        const GamepadState diag = axis(32767, 5000);
        CHECK(diag.axis(GamepadAxis::LeftX) == 1.0f);
        CHECK(diag.axis(GamepadAxis::LeftY) == 0.0f);

        afferoryta::GamepadState pad;
        pad.connected = true;
        for (u32 b = 0; b <= static_cast<u32>(GamepadButton::DpadRight); ++b) {
            if (static_cast<GamepadButton>(b) != GamepadButton::Guide) { // XInput 에 없다
                pad.buttons |= bit(static_cast<GamepadButton>(b));
            }
        }
        pad.axes[static_cast<usize>(GamepadAxis::LeftY)] = 1.0f; // y 위 양수 (XInput 과 같다)
        pad.axes[static_cast<usize>(GamepadAxis::RightX)] = -1.0f;
        pad.axes[static_cast<usize>(GamepadAxis::RightY)] = stick(-20000);
        pad.axes[static_cast<usize>(GamepadAxis::LeftTrigger)] = 30.0f / 255.0f;
        pad.axes[static_cast<usize>(GamepadAxis::RightTrigger)] = 1.0f;
        const GamepadState s = gamepadFromAfferoryta(pad);
        CHECK(s.connected);
        CHECK(s.buttons == pad.buttons);
        CHECK_FALSE(s.down(GamepadButton::Guide));
        CHECK(s.down(GamepadButton::South));
        CHECK(s.pressed == 0);
        CHECK(s.axis(GamepadAxis::LeftY) == 1.0f);
        CHECK(s.axis(GamepadAxis::RightX) == -1.0f);
        CHECK(s.axis(GamepadAxis::RightY) < 0.0f);
        CHECK(s.axis(GamepadAxis::LeftTrigger) == 0.0f);
        CHECK(s.axis(GamepadAxis::RightTrigger) == 1.0f);

        CHECK_FALSE(gamepadFromAfferoryta(afferoryta::GamepadState{}).connected); // 끊긴 칸
    }

    TEST_CASE("gamepad: InputSystem — 새로 눌린 버튼 (앞 프레임과 견줌), 부르지 않은 프레임은 pressed 0, 포커스 없음, "
              "키보드 캡처는 패드도 뺀다") {
        InputSystem in;
        in.beginFrame();
        in.setGamepads(pads(bit(GamepadButton::South)));
        CHECK(in.raw().gamepads[0].wasPressed(GamepadButton::South));
        CHECK(in.raw().gamepads[0].down(GamepadButton::South));
        CHECK_FALSE(in.raw().gamepads[1].connected);

        in.beginFrame();
        in.setGamepads(pads(bit(GamepadButton::South) | bit(GamepadButton::East)));
        CHECK_FALSE(in.raw().gamepads[0].wasPressed(GamepadButton::South)); // 누르고 있다 — 새로 눌린 것은 아니다
        CHECK(in.raw().gamepads[0].wasPressed(GamepadButton::East));

        in.beginFrame(); // setGamepads 를 부르지 않은 프레임
        CHECK(in.raw().gamepads[0].pressed == 0);
        CHECK(in.raw().gamepads[0].down(GamepadButton::East));

        // 키보드 캡처 (게임 UI 포커스 · ImGui 글자 칸) — downstream 의 패드는 비어 있다 (raw 는 그대로)
        in.beginFrame();
        in.setGamepads(pads(bit(GamepadButton::North), 0.8f));
        in.setCapture(false, true);
        CHECK(in.downstream().gamepads[0].buttons == 0);
        CHECK(in.downstream().gamepads[0].pressed == 0);
        CHECK(in.downstream().gamepads[0].axis(GamepadAxis::LeftX) == 0.0f);
        CHECK(in.downstream().gamepads[0].connected);
        CHECK(in.raw().gamepads[0].wasPressed(GamepadButton::North));
        in.setCapture(true, false); // 마우스만 — 패드는 남는다
        CHECK(in.downstream().gamepads[0].axis(GamepadAxis::LeftX) == 0.8f);

        // 포커스가 없으면 버튼 · 축이 0 (I3), 돌아오면 눌린 버튼이 새로 눌린 것
        in.beginFrame();
        in.consume(PlatformEvent{FocusLost{}});
        in.setGamepads(pads(bit(GamepadButton::West), 1.0f));
        CHECK(in.raw().gamepads[0].connected);
        CHECK(in.raw().gamepads[0].buttons == 0);
        CHECK(in.raw().gamepads[0].axis(GamepadAxis::LeftX) == 0.0f);
        in.beginFrame();
        in.consume(PlatformEvent{FocusGained{}});
        in.setGamepads(pads(bit(GamepadButton::West)));
        CHECK(in.raw().gamepads[0].wasPressed(GamepadButton::West));
    }

    TEST_CASE("gamepad: 소스 — NullGamepadSource 는 모두 끊김, createGamepadSource 는 늘 있다") {
        NullGamepadSource none;
        std::array<GamepadState, kMaxGamepads> out = pads(1);
        none.poll(out);
        for (const GamepadState& s : out) {
            CHECK_FALSE(s.connected);
            CHECK(s.buttons == 0);
        }
        const std::unique_ptr<IGamepadSource> made = createGamepadSource();
        REQUIRE(made != nullptr);
        made->poll(out); // 패드가 없는 기계에서도 부를 수 있다 (Windows: XInput 이 끊김을 알린다)
    }
}
