#pragma once

#include <cstddef>
#include <cstdint>

namespace graphics_ui::core {

// Frame rendering scheduling policy for desktop, game, and hybrid applications.
enum class RenderPolicyMode : std::uint8_t {
    on_demand = 0,
    continuous = 1,
    hybrid = 2,
};

// Runtime counters for frame presentation and idle skipping.
struct RenderPolicyMetrics {
    std::uint64_t total_ticks{};
    std::uint64_t frames_rendered{};
    std::uint64_t idle_ticks_skipped{};
    std::uint64_t present_count{};
    bool currently_idle{true};
    bool operator==(const RenderPolicyMetrics&) const = default;
};

// OS/GPU-independent frame scheduling policy controller (On-Demand, Continuous, Hybrid).
class RenderPolicyController {
public:
    explicit RenderPolicyController(RenderPolicyMode initial_mode = RenderPolicyMode::on_demand) noexcept;

    void setMode(RenderPolicyMode mode) noexcept;
    [[nodiscard]] RenderPolicyMode mode() const noexcept { return mode_; }

    // Mark the UI dirty due to user input, layout invalidation, binding, or theme change.
    void markDirty() noexcept;
    [[nodiscard]] bool isDirty() const noexcept { return dirty_; }

    // Set the number of currently active animations (used by Hybrid mode).
    void setActiveAnimationCount(std::size_t count) noexcept;
    [[nodiscard]] std::size_t activeAnimationCount() const noexcept { return active_animations_; }

    // Query whether a frame should be rendered on the current tick without mutating counters.
    [[nodiscard]] bool shouldRenderFrame() const noexcept;

    // Evaluate one scheduler tick; returns true if the caller must render and present a frame.
    [[nodiscard]] bool beginTick() noexcept;

    // Record completion of a rendered and presented frame, clearing the dirty flag.
    void recordFramePresented() noexcept;

    [[nodiscard]] RenderPolicyMetrics metrics() const noexcept;
    void resetMetrics() noexcept;

private:
    RenderPolicyMode mode_{RenderPolicyMode::on_demand};
    bool dirty_{true};
    std::size_t active_animations_{0};
    std::uint64_t total_ticks_{0};
    std::uint64_t frames_rendered_{0};
    std::uint64_t idle_ticks_skipped_{0};
    std::uint64_t present_count_{0};
};

} // namespace graphics_ui::core
