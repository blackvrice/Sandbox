#include "apps/client/AppStates.hpp"

#include <algorithm>
#include <format>
#include <type_traits>

#include "foundation/log/Log.hpp"
#include "foundation/text/Utf8.hpp"

namespace sbx::client {

using namespace sbx::platform;

std::string_view appStateName(AppState s) noexcept {
    switch (s) {
    case AppState::Boot:
        return "Boot";
    case AppState::MainMenu:
        return "MainMenu";
    case AppState::Connecting:
        return "Connecting";
    case AppState::InWorld:
        return "InWorld";
    case AppState::Shutdown:
        return "Shutdown";
    }
    return "?";
}

bool transitionAllowed(AppState from, AppState to) noexcept {
    if (from == to || from == AppState::Shutdown) {
        return false;
    }
    if (to == AppState::Shutdown) {
        return true;
    }
    switch (from) {
    case AppState::Boot:
        return to == AppState::MainMenu;
    case AppState::MainMenu:
        return to == AppState::Connecting;
    case AppState::Connecting:
        return to == AppState::InWorld || to == AppState::MainMenu;
    case AppState::InWorld:
        return to == AppState::MainMenu;
    case AppState::Shutdown:
        return false;
    }
    return false;
}

Expected<void> AppStateMachine::request(AppState next) {
    if (!transitionAllowed(m_state, next)) {
        return makeError(ErrorCode::InvalidArgument,
                         std::format("허용되지 않은 앱 상태 전이 {} → {}", appStateName(m_state), appStateName(next)));
    }
    if (m_pending == AppState::Shutdown && next != AppState::Shutdown) {
        return makeError(ErrorCode::InvalidArgument, "이미 종료 중입니다");
    }
    m_pending = next;
    return {};
}

Expected<void> AppStateMachine::setWorldMode(WorldMode mode) {
    if (m_state != AppState::InWorld) {
        return makeError(ErrorCode::InvalidArgument,
                         std::format("Play/Edit 전환은 InWorld 에서만 (지금 {})", appStateName(m_state)));
    }
    m_mode = mode;
    return {};
}

std::optional<AppState> AppStateMachine::applyPending() {
    if (!m_pending) {
        return std::nullopt;
    }
    const AppState next = *m_pending;
    m_pending.reset();
    log::info("client", "앱 상태 {} → {}", appStateName(m_state), appStateName(next));
    m_state = next;
    return next;
}

void FrameTimingStats::add(f64 frameS, f64 worldS, f64 extractS, f64 renderS) {
    const auto add = [&](FrameTimings& t) {
        t.frameMs += frameS * 1000.0;
        t.worldMs += worldS * 1000.0;
        t.extractMs += extractS * 1000.0;
        t.renderMs += renderS * 1000.0;
        ++t.frames;
    };
    add(m_windowSum);
    add(m_total);
    constexpr usize kMaxFrameSamples = 60000;
    if (m_frameSamplesMs.size() < kMaxFrameSamples && frameS > 0.0) {
        m_frameSamplesMs.push_back(frameS * 1000.0);
    }
    m_windowSeconds += frameS;
    if (m_windowSeconds >= 0.5) {
        const f64 n = static_cast<f64>(m_windowSum.frames);
        m_recent = {m_windowSum.frameMs / n, m_windowSum.worldMs / n, m_windowSum.extractMs / n,
                     m_windowSum.renderMs / n, m_windowSum.frames};
        m_windowSum = {};
        m_windowSeconds = 0;
    }
}

FrameTimings FrameTimingStats::total() const noexcept {
    if (m_total.frames == 0) {
        return {};
    }
    const f64 n = static_cast<f64>(m_total.frames);
    f64 p99 = 0.0;
    f64 p999 = 0.0;
    if (!m_frameSamplesMs.empty()) {
        const usize count = m_frameSamplesMs.size();
        const usize idx99 = std::min(count - 1, static_cast<usize>(static_cast<f64>(count) * 0.99));
        const usize idx999 = std::min(count - 1, static_cast<usize>(static_cast<f64>(count) * 0.999));
        std::nth_element(m_frameSamplesMs.begin(), m_frameSamplesMs.begin() + static_cast<std::ptrdiff_t>(idx99),
                         m_frameSamplesMs.end());
        p99 = m_frameSamplesMs[idx99];
        std::nth_element(m_frameSamplesMs.begin() + static_cast<std::ptrdiff_t>(idx99),
                         m_frameSamplesMs.begin() + static_cast<std::ptrdiff_t>(idx999), m_frameSamplesMs.end());
        p999 = m_frameSamplesMs[idx999];
    }
    return {m_total.frameMs / n, m_total.worldMs / n, m_total.extractMs / n, m_total.renderMs / n, m_total.frames, p99,
            p999};
}

std::string describeEvent(const PlatformEvent& event) {
    return std::visit(
        [](const auto& e) -> std::string {
            using E = std::decay_t<decltype(e)>;
            if constexpr (std::is_same_v<E, KeyDown>) {
                return std::format("KeyDown {} (scancode 0x{:x}, mods 0x{:x}){}", keyName(e.key), e.scancode,
                                   e.mods.bits, e.repeat ? " repeat" : "");
            } else if constexpr (std::is_same_v<E, KeyUp>) {
                return std::format("KeyUp {} (scancode 0x{:x})", keyName(e.key), e.scancode);
            } else if constexpr (std::is_same_v<E, TextInput>) {
                std::string s;
                utf8::append(s, e.codepoint);
                return std::format("TextInput U+{:04X} '{}'", static_cast<u32>(e.codepoint), s);
            } else if constexpr (std::is_same_v<E, MouseMove>) {
                return std::format("MouseMove ({:.1f}, {:.1f}) Δ({:.1f}, {:.1f})", e.position.x, e.position.y,
                                   e.delta.x, e.delta.y);
            } else if constexpr (std::is_same_v<E, MouseButtonDown>) {
                return std::format("MouseButtonDown {} ×{} ({:.1f}, {:.1f})", mouseButtonBindingName(e.button), e.clicks,
                                   e.position.x, e.position.y);
            } else if constexpr (std::is_same_v<E, MouseButtonUp>) {
                return std::format("MouseButtonUp {} ({:.1f}, {:.1f})", mouseButtonBindingName(e.button), e.position.x,
                                   e.position.y);
            } else if constexpr (std::is_same_v<E, MouseWheel>) {
                return std::format("MouseWheel ({:+.2f}, {:+.2f})", e.delta.x, e.delta.y);
            } else if constexpr (std::is_same_v<E, FocusGained>) {
                return "FocusGained";
            } else if constexpr (std::is_same_v<E, FocusLost>) {
                return "FocusLost";
            } else if constexpr (std::is_same_v<E, Resized>) {
                return std::format("Resized {}×{} px / {}×{}", e.framebuffer.width, e.framebuffer.height,
                                   e.window.width, e.window.height);
            } else if constexpr (std::is_same_v<E, ContentScaleChanged>) {
                return std::format("ContentScaleChanged {:.2f}", e.scale);
            } else if constexpr (std::is_same_v<E, FilesDropped>) {
                return std::format("FilesDropped {} ({:.0f},{:.0f})", e.paths.size(), e.position.x, e.position.y);
            } else {
                static_assert(std::is_same_v<E, CloseRequested>);
                return "CloseRequested";
            }
        },
        event);
}

} // namespace sbx::client
