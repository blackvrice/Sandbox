#pragma once

#include <graphics-ui/core/render.hpp>
#include <graphics-ui/core/theme_engine.hpp>

#include <chrono>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>

namespace gfx { struct Fence; class Texture; }

namespace graphics_ui::sdk {

struct ExternalDeviceContext;
struct ExternalRenderTarget;
struct ExternalFrameReceipt;

enum class Backend { d3d12, vulkan, metal };
enum class AdapterClass { hardware, software };
enum class Fallback { none, mock };
enum class SurfaceKind { offscreen, presentation };
enum class Format { rgba8_unorm, bgra8_unorm, rgba16_float };
enum class Route { d3d12, mock, vulkan, metal };
enum class DeviceOwnership { none, renderer, host };
enum class SubmissionOwner { renderer, host };

enum class ErrorCode {
    invalid_argument, invalid_state, wrong_thread, wrong_device, unsupported_backend,
    adapter_not_found, unsupported_target, unsupported_capability, unsupported_command,
    out_of_memory, limit_exceeded, device_lost, timeout, backend_failure,
    stale_frame, queue_full, stale_viewport, submission_declined, stale_image,
    stale_surface,
};

struct Error {
    ErrorCode code;
    std::string message;
    std::int64_t native_code{};
};

template<class T>
using Result = std::expected<T, Error>;

struct AdapterId {
    Backend backend = Backend::d3d12;
    std::uint64_t value{};
    bool operator==(const AdapterId&) const = default;
};

struct AdapterInfo {
    AdapterId id;
    std::string name;
    AdapterClass kind;
};

struct Options {
    Backend backend = Backend::d3d12;
    AdapterClass adapter_class = AdapterClass::hardware;
    std::optional<AdapterId> exact_adapter;
    SurfaceKind surface = SurfaceKind::offscreen;
    Fallback fallback = Fallback::none;
    bool validation{};
    bool enable_device_loss_testing{};
    // Retain a bounded texture working set for repeated immutable viewport publication.
    bool reuse_viewport_textures{};
    // Retain one bounded extent of private source-over composition targets.
    bool reuse_composition_targets{};
    // Retain a fence-protected working set of private staging buffers.
    bool reuse_upload_buffers{};
    // Retain at most one private command list and reset only completed submissions.
    bool reuse_command_lists{};
    // Clip integer glyph quads on the CPU so adjacent ordered draws can merge.
    bool batch_clipped_glyphs{};
    // Retain a bounded exact-display geometry working set (no native image handles).
    bool reuse_prepared_geometry{};
    // Opt-in GraphicsSDK 0.4.0 thread-safe worker-thread resource creation.
    bool allow_concurrent_resource_creation{};
};

struct Capabilities {
    bool rgba8_offscreen{};
    bool opaque_integer_rectangles{};
    bool indexed_geometry{};
    bool rgba8_texture_upload{};
    bool display_list_source_over{};
    bool display_list_text{};
    bool surface_frames{};
    bool device_recovery{};
    bool device_loss_testing{};
    bool viewport_composition{};
    bool gpu_pass_timing{};
    bool depth_viewport{};
    bool external_images{};
    bool external_render_target{};
    bool external_surface_frames{};
    bool push_constants{};
    bool dynamic_buffer_offsets{};
    bool gpu_texture_copy{};
    bool stencil_clipping{};
    bool concurrent_resource_creation{};
    bool gpu_material_effects{};
};

struct Selection {
    Route route;
    std::optional<AdapterInfo> adapter;
    Capabilities capabilities;
    std::optional<Error> fallback_reason;
    std::string sdk_fingerprint;
    DeviceOwnership device_ownership = DeviceOwnership::none;
    SubmissionOwner submission_owner = SubmissionOwner::renderer;
};

struct OffscreenTarget {
    std::uint32_t width{}, height{};
    Format format = Format::rgba8_unorm;
    core::RenderColor clear{0, 0, 0, 0};
    bool operator==(const OffscreenTarget&) const = default;
};

struct ModernRhiBatchItem {
    core::LayoutRect rect{};
    core::RenderColor tint{255, 255, 255, 255};
    bool operator==(const ModernRhiBatchItem&) const = default;
};

struct MaterialPanelItem {
    core::LayoutRect rect{};
    double corner_radius{8.0};
    core::RenderColor tint{32, 36, 46, 255};
    core::ThemeMaterialSpec material{};
    bool operator==(const MaterialPanelItem&) const = default;
};

struct TextureRegionCopy {
    std::uint32_t src_x{}, src_y{};
    std::uint32_t dst_x{}, dst_y{};
    std::uint32_t width{}, height{};
    bool operator==(const TextureRegionCopy&) const = default;
};

class ViewportImage {
public:
    ViewportImage() = default;

private:
    friend class Renderer;
    struct State;
    std::shared_ptr<const State> state_;
};

struct ViewportLayer {
    ViewportImage image;
    core::LayoutRect bounds;
};

struct DisplayListOptions {
    double dpi_scale = 1.0; // Physical pixels per logical unit.
    std::optional<ViewportLayer> viewport; // RGBA8 background layer, below the UI.
};

struct GeometryVertex {
    float x{}, y{}; // Target pixel coordinates, from the upper left.
    float u{}, v{}; // Normalized texture coordinates.
    core::RenderColor color{255, 255, 255, 255};
};

struct TextureView {
    std::uint32_t width{}, height{};
    Format format = Format::rgba8_unorm;
    std::size_t row_stride_bytes{};
    std::span<const std::byte> bytes;
};

struct GeometryView {
    std::span<const GeometryVertex> vertices;
    std::span<const std::uint32_t> indices;
    std::optional<TextureView> texture;
};

struct ViewportVertex3D {
    // Homogeneous clip-space coordinates. The depth range is [0,w].
    float x{}, y{}, z{}, w{1};
    core::RenderColor color{255, 255, 255, 255};
};

struct FrameStatistics {
    std::uint64_t geometry_upload_bytes{}, texture_upload_bytes{}, readback_bytes{};
    std::uint32_t draw_calls{}, scissor_calls{}, submissions{};
    bool glyph_atlas_reused{}, offscreen_cache_hit{};
    std::uint32_t composition_targets_created{}, composition_targets_reused{};
    std::uint32_t upload_buffers_created{}, upload_buffers_reused{};
    std::uint32_t command_lists_created{}, command_lists_reused{};
    std::uint32_t clipped_glyph_quads{};
    bool prepared_geometry_reused{};
};

struct OffscreenImage {
    std::uint64_t tree_revision{};
    std::uint32_t width{}, height{};
    std::vector<core::RenderColor> pixels;
    std::optional<std::uint64_t> validation_errors;
    FrameStatistics statistics;
};

struct PresentReceipt {
    FrameStatistics statistics;
    double prepare_and_submit_cpu_ms{};
    double present_call_cpu_ms{};
    std::optional<double> gpu_pass_ms;
    std::optional<double> gpu_query_wait_cpu_ms;
};

struct GlyphAtlasStatistics {
    std::size_t pages{}, cached_glyphs{};
    std::uint64_t cache_hits{}, rasterizations{}, missing_glyphs{}, color_layers{}, texture_uploads{};
};

struct MockOutput {
    core::RenderRecording recording;
    Error reason;
};

using RenderOutput = std::variant<OffscreenImage, MockOutput>;

class FrameTicket {
public:
    FrameTicket() = default;
    bool operator==(const FrameTicket&) const = default;

private:
    friend class Renderer;
    FrameTicket(std::uint64_t owner, std::uint64_t generation, std::uint64_t id) noexcept
        : owner_(owner), generation_(generation), id_(id) {}
    std::uint64_t owner_{}, generation_{}, id_{};
};

struct ProfiledPresentReceipt {
    FrameStatistics statistics;
    double display_prepare_cpu_ms{}, upload_cpu_ms{}, record_cpu_ms{}, submit_cpu_ms{}, present_call_cpu_ms{};
    // Empty when timing is disabled, unsupported, or a previous sample occupies the slot.
    std::optional<FrameTicket> gpu_timing;
};

struct Win32Surface {
    void* window{}; // Borrowed HWND on the renderer's creating thread.
    std::uint32_t width{}, height{};
};

struct XcbSurface {
    void* connection{}; // Borrowed xcb_connection_t* on the renderer's creating thread.
    std::uint32_t window_id{};
    std::uint32_t width{}, height{};
};

struct MetalLayerSurface {
    void* metal_layer{}; // Borrowed CAMetalLayer* on the macOS main thread.
    std::uint32_t width{}, height{};
};

class SurfaceHandle {
public:
    SurfaceHandle() = default;
    [[nodiscard]] bool valid() const noexcept { return id_ != 0; }
    bool operator==(const SurfaceHandle&) const = default;

private:
    friend class Renderer;
    SurfaceHandle(std::uint64_t owner, std::uint64_t id) noexcept : owner_(owner), id_(id) {}
    std::uint64_t owner_{}, id_{};
};

struct SurfaceState {
    std::uint32_t width{}, height{};
    double dpi_scale = 1.0;
    std::uint64_t session_generation{};
    bool suspended{};
    std::size_t pending_frames{};
};

struct RendererResourceStatistics {
    std::uint64_t device_generation{};
    std::size_t pending_frames{}, pending_surface_frames{};
    std::uint64_t native_pending_submissions{}, native_resources{}, native_resource_bytes{};
    // Successful staging operations in this device generation, and retained working set.
    std::uint64_t upload_buffers_created{}, upload_buffers_reused{}, retained_upload_bytes{};
    std::uint32_t retained_upload_buffers{};
    std::uint64_t command_lists_created{}, command_lists_reused{};
    std::uint32_t retained_command_lists{};
    std::uint32_t retained_geometry_entries{};
    std::uint64_t retained_geometry_bytes{};
    std::size_t active_surfaces{};
};

// Identities are backend scoped and valid for the current adapter topology.
[[nodiscard]] Result<std::vector<AdapterInfo>> enumerateAdapters(Backend backend);

class Renderer {
public:
    // Creation, rendering and destruction belong to the same thread.
    [[nodiscard]] static Result<std::unique_ptr<Renderer>> create(Options options = {});
    // The typed context and native Fence are defined in sdk/external_context.hpp.
    // The host remains the device/queue owner; external recovery requires a new renderer.
    [[nodiscard]] static Result<std::unique_ptr<Renderer>> createExternal(ExternalDeviceContext context, Options options = {});
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    ~Renderer() noexcept;

    [[nodiscard]] const Selection& selection() const noexcept;
    // Register a Windows system font family by UTF-8 name. An ID is immutable after registration.
    [[nodiscard]] Result<void> registerFont(core::FontId id, std::string_view family);
    [[nodiscard]] Result<GlyphAtlasStatistics> glyphAtlasStatistics() const;
    // Release cached masks and the GPU atlas. Registered font IDs and cumulative counters survive.
    [[nodiscard]] Result<void> resetGlyphAtlas();
    // GPU routes return complete row-major RGBA8 pixels after their fence. Mock returns a command recording.
    [[nodiscard]] Result<RenderOutput> render(const core::DisplayList& list, OffscreenTarget target,
                                               DisplayListOptions options = {});
    // Borrowed triangle-list data is only used during this call. Geometry has no tree revision or Mock output.
    [[nodiscard]] Result<OffscreenImage> renderGeometry(GeometryView geometry, OffscreenTarget target);
    // Render solid UI batches using GraphicsSDK 0.3.0 Push Constants + 0.5.0 Dynamic Buffer Offsets
    // with a single descriptor binding and a static unit quad vertex buffer (zero per-batch descriptor realloc).
    [[nodiscard]] Result<OffscreenImage> renderModernRhiBatches(std::span<const ModernRhiBatchItem> batches, OffscreenTarget target);
    // GPU-to-GPU sub-region texture copy using GraphicsSDK 0.3.0 copyTextureToTexture without CPU round-trip.
    [[nodiscard]] Result<OffscreenImage> copyTextureRegionGpu(const ViewportImage& source, OffscreenTarget target, TextureRegionCopy region);
    // Non-rectangular UI clipping via GraphicsSDK 0.2.0 D24S8 Stencil State + StoreOp::DontCare + PushConstants/DynamicOffsets.
    [[nodiscard]] Result<OffscreenImage> renderStencilClippedBatches(
        GeometryView mask_geometry, std::span<const ModernRhiBatchItem> batches, OffscreenTarget target);
    // P22-01: GPU Material & Effect pass (Rounded SDF, Multi-Tap Kawase Backdrop Blur, Acrylic/Mica/Frosted/Glossy,
    // and EffectQuality automatic fallback) over a GPU backdrop ViewportImage.
    [[nodiscard]] Result<OffscreenImage> renderMaterialPanels(
        const ViewportImage& backdrop,
        std::span<const MaterialPanelItem> panels,
        OffscreenTarget target,
        core::EffectQuality quality = core::EffectQuality::auto_detect);
    // Batch-upload multiple RGBA8 textures by creating GPU textures & staging buffers concurrently on worker threads
    // (requires Options::allow_concurrent_resource_creation == true) and submitting one command list on the UI thread.
    [[nodiscard]] Result<std::vector<ViewportImage>> uploadViewportBatchConcurrent(std::span<const TextureView> sources);
    // Render host-provided geometry to an immutable image on this renderer's graphics queue.
    // Later frames from this renderer can sample it without a CPU readback or upload.
    [[nodiscard]] Result<ViewportImage> renderViewport(GeometryView geometry, OffscreenTarget target);
    // Submit indexed, opaque 3D triangles with a cleared D32 depth attachment. The
    // host supplies camera-transformed vertices; the GPU clips and depth-tests them.
    [[nodiscard]] Result<ViewportImage> renderDepthViewport(std::span<const ViewportVertex3D> vertices,
        std::span<const std::uint32_t> indices, OffscreenTarget target);
    // Copy borrowed, straight RGBA8 pixels into an immutable image. Sampling on this renderer's
    // queue is ordered after the upload. The caller can release the bytes when this returns.
    [[nodiscard]] Result<ViewportImage> uploadViewport(TextureView source);
    // Register a same-device RGBA8 texture without uploading or copying it.
    // The handle becomes stale on unregister or renderer/device retirement.
    [[nodiscard]] Result<core::ImageHandle> registerExternalImage(std::shared_ptr<gfx::Texture> texture);
    [[nodiscard]] Result<void> unregisterExternalImage(core::ImageHandle image);
    // Replace the host-provided target using the display list. No readback or
    // presentation is performed; the real graphics queue fence is returned.
    [[nodiscard]] Result<ExternalFrameReceipt> submitExternalFrame(const core::DisplayList& list,
        const ExternalRenderTarget& target, core::RenderColor clear, DisplayListOptions options = {});
    // The host acquires the live RGBA8/BGRA8 swapchain buffer and retains its swapchain.
    // Record into that buffer, return it to Present and return the SDK fence.
    // The renderer neither presents nor retains a borrowed backbuffer/command list.
    [[nodiscard]] Result<ExternalFrameReceipt> submitExternalSurfaceFrame(const core::DisplayList& list,
        std::shared_ptr<gfx::Texture> acquired_backbuffer, core::RenderColor clear, DisplayListOptions options = {});
    // Queue a GPU frame without waiting. The immutable list can be destroyed after this call.
    [[nodiscard]] Result<FrameTicket> submitFrame(const core::DisplayList& list, OffscreenTarget target,
                                                 DisplayListOptions options = {});
    // Non-consuming fence snapshot for a live pending frame. It is a token of
    // the renderer's actual graphics queue, not an independently owned fence.
    [[nodiscard]] Result<gfx::Fence> frameFence(FrameTicket ticket) const;
    [[nodiscard]] Result<OffscreenImage> finishFrame(FrameTicket ticket, std::chrono::milliseconds timeout = std::chrono::seconds(30));
    [[nodiscard]] Result<void> discardFrame(FrameTicket ticket, std::chrono::milliseconds timeout = std::chrono::seconds(30));
    // The host keeps its window alive through detach or destruction of the renderer.
    [[nodiscard]] Result<void> attachSurface(Win32Surface surface);
    [[nodiscard]] Result<void> resizeSurface(std::uint32_t width, std::uint32_t height);
    // Drain and invalidate only surface tickets, keeping the swapchain and host window attached.
    [[nodiscard]] Result<void> retireSurfaceFrames();
    [[nodiscard]] Result<void> detachSurface();
    // Multi-surface API: independent per-window swapchain, DPI, zero-extent suspend and in-flight tickets.
    [[nodiscard]] Result<SurfaceHandle> createSurface(Win32Surface surface, double dpi_scale = 1.0);
    [[nodiscard]] Result<SurfaceHandle> createSurface(XcbSurface surface, double dpi_scale = 1.0);
    [[nodiscard]] Result<SurfaceHandle> createSurface(MetalLayerSurface surface, double dpi_scale = 1.0);
    [[nodiscard]] Result<SurfaceState> surfaceState(SurfaceHandle surface) const;
    [[nodiscard]] Result<void> resizeSurface(SurfaceHandle surface, std::uint32_t width, std::uint32_t height,
                                             std::optional<double> dpi_scale = std::nullopt);
    [[nodiscard]] Result<void> setSurfaceDpi(SurfaceHandle surface, double dpi_scale);
    [[nodiscard]] Result<void> retireSurfaceFrames(SurfaceHandle surface);
    [[nodiscard]] Result<void> destroySurface(SurfaceHandle surface);
    // Readback from the current swapchain buffer. Leaves the buffer in Present state.
    [[nodiscard]] Result<FrameTicket> submitSurfaceFrame(const core::DisplayList& list, core::RenderColor clear,
                                                        DisplayListOptions options = {});
    [[nodiscard]] Result<FrameTicket> submitSurfaceFrame(SurfaceHandle surface, const core::DisplayList& list,
                                                        core::RenderColor clear, DisplayListOptions options = {});
    // Queue drawing and request presentation without reading back pixels. GPU timing waits for
    // the frame fence when requested and supported. Presentation acceptance does not measure display latency.
    [[nodiscard]] Result<PresentReceipt> presentSurface(const core::DisplayList& list, core::RenderColor clear,
                                                       DisplayListOptions options = {}, bool measure_gpu = false);
    [[nodiscard]] Result<PresentReceipt> presentSurface(SurfaceHandle surface, const core::DisplayList& list,
                                                       core::RenderColor clear, DisplayListOptions options = {},
                                                       bool measure_gpu = false);
    // One GPU sample may be in flight. Profiling never waits for that sample during presentation.
    [[nodiscard]] Result<ProfiledPresentReceipt> presentProfiledSurface(const core::DisplayList& list, core::RenderColor clear,
                                                                      DisplayListOptions options = {}, bool measure_gpu = true);
    [[nodiscard]] Result<ProfiledPresentReceipt> presentProfiledSurface(SurfaceHandle surface, const core::DisplayList& list,
                                                                      core::RenderColor clear, DisplayListOptions options = {},
                                                                      bool measure_gpu = true);
    // An empty value means pending. Reading a completed sample consumes its ticket.
    [[nodiscard]] Result<std::optional<double>> pollSurfaceTiming(FrameTicket ticket);
    [[nodiscard]] Result<void> discardSurfaceTiming(FrameTicket ticket);
    [[nodiscard]] Result<RendererResourceStatistics> resourceStatistics() const;
    [[nodiscard]] Result<void> recoverDevice();
    // Replace a host-owned external device context after host-side device loss/recovery.
    // Releases UI references to the previous host device without destroying host ownership,
    // invalidates prior-generation tickets/images/viewports, and advances device_generation.
    [[nodiscard]] Result<void> replaceExternalContext(ExternalDeviceContext context);
    [[nodiscard]] Result<void> removeDeviceForTesting();

private:
    struct Impl;
    explicit Renderer(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::sdk
