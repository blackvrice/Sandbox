#include "platform/common/InputSystem.hpp"

#include <type_traits>

#include "foundation/text/Utf8.hpp"

// 키 · 마우스 상태는 Afferoryta 의 SnapshotBuilder 가 계산한다 (ADR-0297). 여기는 PlatformEvent → Afferoryta 이벤트 번역,
// 스냅샷 → InputState 복사, 그리고 Afferoryta 와 뜻이 다른 두 곳의 Sandbox 규칙만 둔다:
//   - 포커스를 얻기 전부터 눌려 있던 키의 자동 반복은 down 만 (pressed 아님) — Afferoryta 는 새 누름으로 본다
//   - 이미 눌린 버튼의 Down 도 클릭 수를 바꾼다 (더블클릭 메시지) · 버튼을 누른 순간의 수정자
namespace sbx::platform {

namespace {

afferoryta::Vec2 toAf(Vec2 v) noexcept { return {v.x, v.y}; }
Vec2 fromAf(afferoryta::Vec2 v) noexcept { return {v.x, v.y}; }

} // namespace

Modifiers InputState::modifiers() const noexcept {
    Modifiers m;
    for (const Key k : {Key::LeftShift, Key::RightShift, Key::LeftCtrl, Key::RightCtrl, Key::LeftAlt, Key::RightAlt,
                        Key::LeftSuper, Key::RightSuper}) {
        if (down(k)) {
            m.bits = static_cast<u8>(m.bits | modifierBitOf(k));
        }
    }
    return m;
}

void InputSystem::beginFrame() {
    m_builder.beginInterval(++m_frame, 0);
    m_repeatOnly.reset();
    m_buttonClicks.fill(0);
    m_state.text.clear();
    for (GamepadState& g : m_state.gamepads) {
        g.pressed = 0;
    }
    m_captureMouse = false;
    m_captureKeyboard = false;
    m_stateDirty = true;
    m_filteredDirty = true;
}

void InputSystem::apply(afferoryta::InputEvent e) {
    e.sequence = ++m_sequence;
    (void)m_builder.apply(e);
    m_stateDirty = true;
    m_filteredDirty = true;
}

void InputSystem::refocusForPress() {
    // 옛 Sandbox 뜻: 포커스를 잃은 뒤에 온 누름도 상태에 들어간다 (실제 창은 그때 누름을 보내지 않는다 — 헤드리스 · 시험 · 주입).
    // Afferoryta 는 포커스 없는 누름을 버리므로 그 앞에 빌더만 포커스를 되돌린다 (보이는 InputState::focused 는 그대로).
    if (!m_builder.snapshot().hasFocus) {
        apply(afferoryta::makeFocus(true, {}, 0));
    }
}

void InputSystem::consume(const PlatformEvent& event) {
    m_filteredDirty = true;
    const afferoryta::InputSnapshot& snap = m_builder.snapshot();
    std::visit(
        [&](const auto& e) {
            using E = std::decay_t<decltype(e)>;
            if constexpr (std::is_same_v<E, KeyDown>) {
                if (e.key == Key::Unknown) {
                    return;
                }
                const auto i = static_cast<usize>(e.key);
                const bool wasDown = snap.keyboard.down(e.key);
                if (e.repeat && !wasDown) {
                    m_repeatOnly.set(i); // 포커스를 얻기 전부터 눌려 있던 키: down 만 (pressed 아님)
                } else if (!e.repeat) {
                    m_repeatOnly.reset(i);
                }
                refocusForPress();
                apply(afferoryta::makeKeyEvent(true, e.key, 0, e.mods, e.repeat));
            } else if constexpr (std::is_same_v<E, KeyUp>) {
                if (e.key == Key::Unknown) {
                    return;
                }
                apply(afferoryta::makeKeyEvent(false, e.key, 0, e.mods));
            } else if constexpr (std::is_same_v<E, TextInput>) {
                utf8::append(m_state.text, e.codepoint);
            } else if constexpr (std::is_same_v<E, MouseMove>) {
                m_state.mousePosition = e.position;
                apply(afferoryta::makeMouseMove(toAf(e.position), toAf(e.delta), 0));
            } else if constexpr (std::is_same_v<E, MouseButtonDown>) {
                const auto i = static_cast<usize>(e.button);
                m_state.mousePosition = e.position;
                if (!snap.mouse.down(e.button)) {
                    m_buttonPressMods[i] = snap.keyboard.modifiers().bits;
                }
                m_buttonClicks[i] = e.clicks;
                refocusForPress();
                apply(afferoryta::makeMouseButton(true, e.button, toAf(e.position), 0, e.clicks));
            } else if constexpr (std::is_same_v<E, MouseButtonUp>) {
                m_state.mousePosition = e.position;
                apply(afferoryta::makeMouseButton(false, e.button, toAf(e.position), 0, 0));
            } else if constexpr (std::is_same_v<E, MouseWheel>) {
                refocusForPress();
                apply(afferoryta::makeWheel(toAf(e.delta), toAf(m_state.mousePosition), 0));
            } else if constexpr (std::is_same_v<E, FocusLost>) {
                apply(afferoryta::makeFocus(false, {}, 0)); // I3: 끈적이는 키 방지 — 키 · 버튼을 모두 뗀다
                m_repeatOnly.reset();
                m_state.focused = false;
            } else if constexpr (std::is_same_v<E, FocusGained>) {
                apply(afferoryta::makeFocus(true, {}, 0));
                m_state.focused = true;
            }
            // Resized · ContentScaleChanged · CloseRequested · FilesDropped 는 입력이 아니다 (앱이 직접 본다)
        },
        event);
}

void InputSystem::consume(const PlatformEventQueue& q) {
    for (const PlatformEvent& e : q) {
        consume(e);
    }
}

void InputSystem::sync() const {
    if (!m_stateDirty) {
        return;
    }
    const afferoryta::InputSnapshot& snap = m_builder.snapshot();
    const afferoryta::KeyboardState& kb = snap.keyboard;
    InputState& s = m_state;
    s.keyDown = kb.downSet();
    s.keyPressed = kb.pressedSet() & ~m_repeatOnly;
    s.keyReleased = kb.releasedSet();
    for (usize i = 1; i < kKeyCount; ++i) {
        const auto k = static_cast<Key>(i);
        s.keyRepeated[i] = kb.repeated(k) || m_repeatOnly.test(i);
        s.keyPressMods[i] = kb.pressModifiers(k).bits;
    }
    const afferoryta::MouseState& mouse = snap.mouse;
    s.mouseDelta = fromAf(mouse.delta);
    s.wheel = fromAf(mouse.wheel);
    for (usize i = 0; i < kMouseButtonCount; ++i) {
        const auto b = static_cast<MouseButton>(i);
        s.buttonDown[i] = mouse.down(b);
        s.buttonPressed[i] = mouse.pressed(b);
        s.buttonReleased[i] = mouse.released(b);
        s.buttonClicks[i] = m_buttonClicks[i];
        s.buttonPressMods[i] = m_buttonPressMods[i];
    }
    m_stateDirty = false;
}

const InputState& InputSystem::raw() const noexcept {
    sync();
    return m_state;
}

void InputSystem::setGamepads(std::span<const GamepadState, kMaxGamepads> pads) {
    m_filteredDirty = true;
    for (usize i = 0; i < kMaxGamepads; ++i) {
        GamepadState next = pads[i];
        if (!m_state.focused) {
            next.buttons = 0; // I3 — 포커스가 없으면 눌린 것이 없다 (연결은 그대로 알린다)
            next.axes = {};
        }
        next.pressed = next.buttons & ~m_state.gamepads[i].buttons;
        m_state.gamepads[i] = next;
    }
}

void InputSystem::setCapture(bool mouse, bool keyboard) noexcept {
    m_captureMouse = mouse;
    m_captureKeyboard = keyboard;
    m_filteredDirty = true;
}

const InputState& InputSystem::downstream() const noexcept {
    sync();
    if (!m_captureMouse && !m_captureKeyboard) {
        return m_state;
    }
    if (m_filteredDirty) {
        m_filtered = m_state;
        if (m_captureKeyboard) {
            m_filtered.keyDown.reset();
            m_filtered.keyPressed.reset();
            m_filtered.keyReleased.reset();
            m_filtered.keyRepeated.reset();
            m_filtered.text.clear();
            for (GamepadState& g : m_filtered.gamepads) {
                g.buttons = 0;
                g.pressed = 0;
                g.axes = {};
            }
            m_filtered.keyboardCaptured = true;
        }
        if (m_captureMouse) {
            m_filtered.buttonDown.fill(false);
            m_filtered.buttonPressed.fill(false);
            m_filtered.buttonReleased.fill(false);
            m_filtered.buttonClicks.fill(0);
            m_filtered.wheel = {};
            m_filtered.mouseDelta = {};
            m_filtered.mouseCaptured = true;
        }
        m_filteredDirty = false;
    }
    return m_filtered;
}

} // namespace sbx::platform
