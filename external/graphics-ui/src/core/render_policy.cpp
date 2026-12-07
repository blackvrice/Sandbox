#include <graphics-ui/core/render_policy.hpp>

namespace graphics_ui::core {

RenderPolicyController::RenderPolicyController(RenderPolicyMode initial_mode) noexcept
    : mode_(initial_mode), dirty_(true) {}

void RenderPolicyController::setMode(RenderPolicyMode mode) noexcept {
    mode_ = mode;
}

void RenderPolicyController::markDirty() noexcept {
    dirty_ = true;
}

void RenderPolicyController::setActiveAnimationCount(std::size_t count) noexcept {
    active_animations_ = count;
}

bool RenderPolicyController::shouldRenderFrame() const noexcept {
    switch (mode_) {
        case RenderPolicyMode::on_demand:
            return dirty_;
        case RenderPolicyMode::continuous:
            return true;
        case RenderPolicyMode::hybrid:
            return dirty_ || (active_animations_ > 0);
        default:
            return dirty_;
    }
}

bool RenderPolicyController::beginTick() noexcept {
    ++total_ticks_;
    if (shouldRenderFrame()) {
        return true;
    }
    ++idle_ticks_skipped_;
    return false;
}

void RenderPolicyController::recordFramePresented() noexcept {
    dirty_ = false;
    ++frames_rendered_;
    ++present_count_;
}

RenderPolicyMetrics RenderPolicyController::metrics() const noexcept {
    RenderPolicyMetrics m{};
    m.total_ticks = total_ticks_;
    m.frames_rendered = frames_rendered_;
    m.idle_ticks_skipped = idle_ticks_skipped_;
    m.present_count = present_count_;
    m.currently_idle = !shouldRenderFrame();
    return m;
}

void RenderPolicyController::resetMetrics() noexcept {
    total_ticks_ = 0;
    frames_rendered_ = 0;
    idle_ticks_skipped_ = 0;
    present_count_ = 0;
}

} // namespace graphics_ui::core
