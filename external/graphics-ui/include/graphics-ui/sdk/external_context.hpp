#pragma once

#include <graphics/Graphics.hpp>
#include <graphics-ui/sdk/renderer.hpp>

#include <optional>
#include <thread>

namespace graphics_ui::sdk {

// A synchronous, single-use submission request. Only the validated graphics
// queue and renderer-owned closed list can be submitted. The request is valid
// inside the callback only; never retain it or call it after callback return.
class HostSubmission {
public:
    HostSubmission(const HostSubmission&) = delete;
    HostSubmission& operator=(const HostSubmission&) = delete;
    HostSubmission(HostSubmission&&) = delete;
    HostSubmission& operator=(HostSubmission&&) = delete;

    // Calling twice or on another thread is rejected before queue access.
    // Success is the real SDK fence. Errors expose the code/native code here;
    // the renderer's operation also reports the original diagnostic message.
    [[nodiscard]] Result<gfx::Fence> submit() noexcept;

private:
    friend class Renderer;
    HostSubmission(gfx::CommandQueue& queue, gfx::CommandList& commands, std::string_view operation) noexcept;

    gfx::CommandQueue& queue_;
    gfx::CommandList& commands_;
    std::string_view operation_;
    const std::thread::id owner_;
    std::optional<Result<gfx::Fence>> result_;
};

// Called synchronously on the creating thread. The host may decline by not
// invoking submit(), or interleave its own work on the same SDK queue.
// Never reenter or destroy this Renderer from the callback.
using HostSubmitCallback = void (*)(void* user_data, HostSubmission& request) noexcept;

struct ExternalDeviceContext {
    // The host supplies a strong reference to preserve the device while UI
    // resources/submissions exist. A host reference can outlive the renderer.
    std::shared_ptr<gfx::Device> device;
    gfx::CommandQueue* queue{}; // Must be exactly &device->queue().
    SubmissionOwner submission_owner = SubmissionOwner::host;
    HostSubmitCallback submit{};
    std::shared_ptr<void> user_data;
};

struct ExternalRenderTarget {
    gfx::TexturePtr texture;
    // A normal same-device RGBA8 render-target texture, not a swapchain buffer.
    // The UI initializes its entire contents; host uses the returned fence and state.
    gfx::ResourceState final_state = gfx::ResourceState::ShaderRead;
};

struct ExternalFrameReceipt {
    gfx::Fence fence;
    std::uint64_t tree_revision{};
    std::uint32_t width{}, height{};
    FrameStatistics statistics;
};

} // namespace graphics_ui::sdk
