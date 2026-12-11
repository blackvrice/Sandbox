// 게임패드 소스 (docs/07-PLATFORM.md I5 — ADR-0107 · ADR-0297).
//
// Windows: Afferoryta 입력 SDK 의 Win32Backend 를 게임패드만 켜고 (Raw Input · WM_POINTER · IME 끔) 창 없이 쓴다 — XInput
// DLL 동적 로드 (xinput1_4 → xinput9_1_0), 끊긴 칸을 띄엄띄엄 다시 묻기, 연결 · 해제는 Afferoryta 가 한다.
// 스틱 · 트리거는 원값 (−1..1 · 0..1) 으로 오므로 gamepadFromAfferoryta 가 XInput 권장 죽은 영역을 뺀다.
// 그 밖의 OS: Afferoryta 0.1 에 네이티브 패드 백엔드가 없다 → NullGamepadSource (Linux evdev · macOS GameController 는 [계획]).
#include "platform/common/Gamepad.hpp"

#include <afferoryta/gamepad/GamepadProcessing.hpp>

#if defined(_WIN32)
#include <afferoryta/input/InputSystem.hpp>
#include <afferoryta/platform/Win32Backend.hpp>

#include "foundation/log/Log.hpp"
#endif

namespace sbx::platform {

namespace {

constexpr f32 kLeftStickDeadZone = 7849.0f / 32767.0f;  // XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE
constexpr f32 kRightStickDeadZone = 8689.0f / 32767.0f; // XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE
constexpr f32 kTriggerDeadZone = 30.0f / 255.0f;        // XINPUT_GAMEPAD_TRIGGER_THRESHOLD

} // namespace

GamepadState gamepadFromAfferoryta(const afferoryta::GamepadState& pad) noexcept {
    GamepadState s;
    if (!pad.connected) {
        return s;
    }
    s.connected = true;
    s.buttons = pad.buttons; // 같은 비트 (1 << GamepadButton — 열거가 같다)
    // 축마다 (Axial) 죽은 영역을 빼고 남은 범위를 0..1 로 다시 늘린다 — 옛 XInputMap::normalizeThumb 와 같은 뜻
    const afferoryta::DeadZone left{kLeftStickDeadZone, 1.0f, afferoryta::DeadZoneMode::Axial};
    const afferoryta::DeadZone right{kRightStickDeadZone, 1.0f, afferoryta::DeadZoneMode::Axial};
    const afferoryta::DeadZone trigger{kTriggerDeadZone, 1.0f, afferoryta::DeadZoneMode::ScaledRadial};
    const afferoryta::Vec2 l = afferoryta::applyDeadZone(pad.stick(afferoryta::GamepadStick::Left), left);
    const afferoryta::Vec2 r = afferoryta::applyDeadZone(pad.stick(afferoryta::GamepadStick::Right), right);
    s.axes[static_cast<usize>(GamepadAxis::LeftX)] = l.x;
    s.axes[static_cast<usize>(GamepadAxis::LeftY)] = l.y;
    s.axes[static_cast<usize>(GamepadAxis::RightX)] = r.x;
    s.axes[static_cast<usize>(GamepadAxis::RightY)] = r.y;
    s.axes[static_cast<usize>(GamepadAxis::LeftTrigger)] =
        afferoryta::applyDeadZone(pad.axis(GamepadAxis::LeftTrigger), trigger);
    s.axes[static_cast<usize>(GamepadAxis::RightTrigger)] =
        afferoryta::applyDeadZone(pad.axis(GamepadAxis::RightTrigger), trigger);
    return s;
}

#if defined(_WIN32)
namespace {

class AfferorytaGamepadSource final : public IGamepadSource {
public:
    AfferorytaGamepadSource() {
        afferoryta::InputSystemConfig config;
        // 포커스 규칙 (I3) 은 InputSystem::setGamepads 가 창 포커스로 정한다 — 창이 없는 이 InputSystem 은 늘 그대로 준다
        config.snapshot.gamepadRequiresFocus = false;
        config.queue.capacity = 256;
        config.pendingReserve = 256;
        m_input = std::make_unique<afferoryta::InputSystem>(config);
        afferoryta::Win32BackendOptions options;
        options.rawMouse = false;
        options.deviceNotifications = false;
        options.pointerInput = false;
        options.imeInlineComposition = false;
        options.xinput = true;
        if (const auto status = m_input->setBackend(std::make_unique<afferoryta::Win32Backend>(options)); !status) {
            log::info("platform", "게임패드: Afferoryta 백엔드를 붙이지 못했다 — 패드 없음");
        }
    }

    void poll(std::span<GamepadState, kMaxGamepads> out) override {
        m_input->update();
        const afferoryta::InputSnapshot& frame = m_input->frame();
        for (usize i = 0; i < kMaxGamepads; ++i) {
            out[i] = gamepadFromAfferoryta(frame.gamepad(i));
        }
    }

private:
    std::unique_ptr<afferoryta::InputSystem> m_input;
};

} // namespace

std::unique_ptr<IGamepadSource> createGamepadSource() {
    return std::make_unique<AfferorytaGamepadSource>();
}
#else
std::unique_ptr<IGamepadSource> createGamepadSource() {
    return std::make_unique<NullGamepadSource>();
}
#endif

} // namespace sbx::platform
