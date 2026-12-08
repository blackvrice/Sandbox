#include <graphics-ui/sdk/external_context.hpp>

#include "glyph_atlas.hpp"
#include "vulkan_shaders.hpp"
#include "metal_shaders.hpp"
#include "../core/owner_id.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <exception>
#include <initializer_list>
#include <limits>
#include <new>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace graphics_ui::sdk {
namespace {
using core::LayoutRect;
using core::RenderColor;
using Clock = std::chrono::steady_clock;

// The provider metadata and the headers actually consumed by this target must agree.
static_assert(gfx::version == GRAPHICSUI_SDK_REQUIRED_VERSION, "GraphicsSDK header version is not supported by GraphicsUI");
#if !defined(GFX_VERSION_MAJOR) || !defined(GFX_VERSION_MINOR) || (GFX_VERSION_MAJOR == 0 && GFX_VERSION_MINOR < 5)
#error "GraphicsUI 0.1.0+ requires GraphicsSDK RHI milestone >= 0.5.0"
#endif

double milliseconds(Clock::duration elapsed) noexcept {
    return std::chrono::duration<double, std::milli>(elapsed).count();
}

ErrorCode translate(gfx::ErrorCode code) noexcept {
    switch (code) {
    case gfx::ErrorCode::InvalidArgument: return ErrorCode::invalid_argument;
    case gfx::ErrorCode::InvalidState: return ErrorCode::invalid_state;
    case gfx::ErrorCode::WrongDevice: return ErrorCode::wrong_device;
    case gfx::ErrorCode::Unsupported: return ErrorCode::unsupported_capability;
    case gfx::ErrorCode::OutOfMemory: return ErrorCode::out_of_memory;
    case gfx::ErrorCode::DeviceLost: return ErrorCode::device_lost;
    case gfx::ErrorCode::Timeout: return ErrorCode::timeout;
    case gfx::ErrorCode::BackendFailure: return ErrorCode::backend_failure;
    }
    return ErrorCode::backend_failure;
}

Error sdkError(std::string_view operation, const gfx::Error& error) {
    return {translate(error.code), std::string(operation) + ": " + error.message, error.nativeCode};
}

struct SdkFailure { Error error; };

template<class T, class Operation>
Result<T> adapterOperation(Operation&& operation) {
    try {
        return operation();
    } catch (SdkFailure& failure) {
        return std::unexpected(std::move(failure.error));
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::out_of_memory, {}});
    } catch (const std::length_error&) {
        return std::unexpected(Error{ErrorCode::limit_exceeded, {}});
    }
}

template<class T>
T checked(gfx::Result<T> result, std::string_view operation) {
    if (!result) throw SdkFailure{sdkError(operation, result.error())};
    if constexpr (!std::is_void_v<T>) return std::move(*result);
}

bool validBackend(Backend backend) noexcept {
    return backend == Backend::d3d12 || backend == Backend::vulkan || backend == Backend::metal;
}

bool productBackend(Backend backend) noexcept {
    return backend == Backend::d3d12 || backend == Backend::vulkan || backend == Backend::metal;
}

gfx::Backend sdkBackend(Backend backend) noexcept {
    switch (backend) {
    case Backend::d3d12: return gfx::Backend::D3D12;
    case Backend::vulkan: return gfx::Backend::Vulkan;
    case Backend::metal: return gfx::Backend::Metal;
    }
    return gfx::Backend::D3D12; // Callers validate the public backend first.
}

bool validOptions(const Options& options) noexcept {
    return validBackend(options.backend) && (!options.exact_adapter || options.exact_adapter->backend == options.backend) &&
        (options.adapter_class == AdapterClass::hardware || options.adapter_class == AdapterClass::software) &&
        (options.surface == SurfaceKind::offscreen || options.surface == SurfaceKind::presentation) &&
        (options.fallback == Fallback::none || options.fallback == Fallback::mock);
}

bool mayUseMock(const Options& options) noexcept {
    return options.fallback == Fallback::mock && !options.validation && options.surface == SurfaceKind::offscreen;
}

bool creationFallback(const Options& options, ErrorCode code) noexcept {
    return mayUseMock(options) && !options.exact_adapter && !options.enable_device_loss_testing &&
        (code == ErrorCode::unsupported_backend || code == ErrorCode::adapter_not_found || code == ErrorCode::unsupported_capability);
}

static_assert(sizeof(RenderColor) == 4 && sizeof(std::uint32_t) == 4 && sizeof(float) == 4);
static_assert(std::is_standard_layout_v<GeometryVertex> && std::is_trivially_copyable_v<GeometryVertex> &&
              offsetof(GeometryVertex, x) == 0 && offsetof(GeometryVertex, y) == 4 &&
              offsetof(GeometryVertex, u) == 8 && offsetof(GeometryVertex, v) == 12 &&
              offsetof(GeometryVertex, color) == 16 && sizeof(GeometryVertex) == 20 &&
              alignof(GeometryVertex) == alignof(float));
constexpr std::size_t max_buffer_view_bytes = std::numeric_limits<std::uint32_t>::max();

constexpr std::string_view shader = R"(
struct Vertex { float2 position : POSITION; float2 uv : TEXCOORD; float4 color : COLOR; };
struct VertexOutput { float4 position : SV_Position; float2 uv : TEXCOORD; float4 color : COLOR; };
struct Fragment {
#ifndef GRAPHICSUI_SPIRV
    float4 position : SV_Position;
#endif
    float2 uv : TEXCOORD;
    float4 color : COLOR;
};
Texture2D image : register(t0);
Texture2D opacity : register(t1);
Texture2D transmittance : register(t2);
SamplerState pointClamp : register(s0);
#ifdef GRAPHICSUI_SPIRV
// A fixed image extent is uploaded once at registration. The SDK's portable
// subset does not accept the ImageQuery capability or extended math imports.
cbuffer ImageExtent : register(b1) { float4 imageExtent; };
float clamp01(float value) { return value < 0.0 ? 0.0 : (value > 1.0 ? 1.0 : value); }
float smaller(float a, float b) { return a < b ? a : b; }
float positiveSqrt(float value) {
    if (value <= 0.0) return 0.0;
    // RGBA16Float inputs become normal float32 values. A bit-exponent seed
    // followed by four Newton steps converges to float32 rounding precision.
    float root = asfloat((asuint(value) >> 1) + 0x1fc00000u);
    [unroll] for (int i = 0; i < 4; ++i) root = 0.5 * (root + value / root);
    return root;
}
#else
float clamp01(float value) { return saturate(value); }
float smaller(float a, float b) { return min(a, b); }
float positiveSqrt(float value) { return sqrt(value); }
#endif
VertexOutput VS(Vertex input) {
    VertexOutput result;
    result.position = float4(input.position, 0.0, 1.0);
    result.uv = input.uv;
    result.color = input.color;
    return result;
}
float4 SolidPS(Fragment input) : SV_Target0 { return input.color; }
float4 TexturedPS(Fragment input) : SV_Target0 { return image.Sample(pointClamp, input.uv) * input.color; }
struct Accumulated { float4 color : SV_Target0; float4 opacity : SV_Target1; float4 transmission : SV_Target2; };
Accumulated accumulate(float4 color) {
    Accumulated result;
    result.color = color;
    result.opacity = float4(1.0, 0.0, 0.0, color.a);
    result.transmission = float4(0.0, 0.0, 0.0, color.a * (2.0 - color.a));
    return result;
}
float4 visualColor(Fragment input) {
    float4 color = input.color;
    // Shadow quads carry two separable feather ramps in a disjoint negative UV range.
    if (input.uv.x <= -6.0) color.a *= clamp01(smaller(input.uv.x + 8.0, input.uv.y));
    return color;
}
Accumulated AccumulatePS(Fragment input) { return accumulate(visualColor(input)); }
Accumulated GlyphPS(Fragment input) {
    float4 color = visualColor(input);
    if (input.uv.x >= 0.0) color.a *= image.Load(int3(int2(input.uv), 0)).a;
    return accumulate(color);
}
float4 OpaqueViewportPS(Fragment input) : SV_Target0 {
    return image.SampleLevel(pointClamp, float2(-3.0 - input.uv.x, input.uv.y), 0.0);
}
Accumulated ViewportPS(Fragment input) {
    if (input.uv.x <= -2.0 && input.uv.x > -6.0)
        return accumulate(image.SampleLevel(pointClamp, float2(-3.0 - input.uv.x, input.uv.y), 0.0));
    float4 color = visualColor(input);
    if (input.uv.x >= 0.0) color.a *= opacity.Load(int3(int2(input.uv), 0)).a;
    return accumulate(color);
}
// External images use ordinary normalized UVs, not the viewport sentinel.
// Select the half-open texel explicitly; point sampler boundary ties can differ
// between WARP and hardware after raster interpolation.
float selectTexel(float value) {
#ifdef GRAPHICSUI_SPIRV
    // Value is finite and nonnegative after UV clamp. Conversion truncates
    // toward zero, equivalent to floor in this domain.
    float boundary = float(int(value + 0.5));
    float tolerance = (value > 1.0 ? value : 1.0) * (4.0 * 1.1920928955078125e-7);
    float delta = value - boundary;
    return float(int((delta < 0.0 ? -delta : delta) <= tolerance ? boundary : value));
#else
    float boundary = round(value);
    float tolerance = max(1.0, abs(value)) * (4.0 * 1.1920928955078125e-7);
    return floor(abs(value - boundary) <= tolerance ? boundary : value);
#endif
}
Accumulated ImagePS(Fragment input) {
#ifdef GRAPHICSUI_SPIRV
    float2 extent = imageExtent.xy;
    float2 texel = float2(clamp01(input.uv.x), clamp01(input.uv.y)) * extent;
    int2 pixel = int2(smaller(selectTexel(texel.x), extent.x - 1.0),
                      smaller(selectTexel(texel.y), extent.y - 1.0));
#else
    uint width, height;
    image.GetDimensions(width, height);
    float2 texel = saturate(input.uv) * float2(width, height);
    int2 pixel = clamp(int2(selectTexel(texel.x), selectTexel(texel.y)), int2(0, 0), int2(width, height) - 1);
#endif
    return accumulate(image.Load(int3(pixel, 0)) * input.color);
}
float4 ResolvePS(Fragment input) : SV_Target0 {
#ifdef GRAPHICSUI_SPIRV
    // SDK Vulkan accepts float varyings, not fragment built-ins. The resolve
    // triangle carries the same top-left physical pixel coordinates in UV.
    int3 pixel = int3(int2(input.uv), 0);
#else
    int3 pixel = int3(int2(input.position.xy), 0);
#endif
    float coverage = opacity.Load(pixel).r;
    float alpha = coverage > 0.5 ? 1.0 - positiveSqrt(transmittance.Load(pixel).r) : coverage;
#ifdef GRAPHICSUI_SPIRV
    float3 unbounded = coverage > 0.0 ? image.Load(pixel).rgb / coverage : input.color.rgb;
    float3 rgb = float3(clamp01(unbounded.r), clamp01(unbounded.g), clamp01(unbounded.b));
#else
    float3 rgb = coverage > 0.0 ? saturate(image.Load(pixel).rgb / coverage) : input.color.rgb;
#endif
    return float4(rgb, alpha);
}
)";

gfx::Color clearColor(RenderColor color) noexcept {
    return {color.red / 255.0f, color.green / 255.0f, color.blue / 255.0f, color.alpha / 255.0f};
}

struct Pipelines { gfx::PipelinePtr solid, textured, opaque_viewport, accumulate, glyphs, viewport, resolve, image, modern_rhi_rect, stencil_mask, stencil_clipped_rect, material_surface; };
struct NativeSurfacePipelines { gfx::PipelinePtr solid, opaque_viewport, resolve; };

gfx::ShaderBinary shaderProgram(gfx::Device& device, std::string_view source, std::string_view entry,
    gfx::ShaderStage stage, std::span<const std::uint32_t> spirv, std::string_view msl, std::string_view operation) {
    if (device.caps().backend == gfx::Backend::D3D12)
        return checked(gfx::compileHlsl(source, entry, stage), operation);
    if (device.caps().backend == gfx::Backend::Metal) {
        if (msl.empty())
            throw SdkFailure{{ErrorCode::unsupported_backend, "No Metal MSL shader profile for the requested stage"}};
        const auto bytes = std::as_bytes(std::span<const char>(msl.data(), msl.size()));
        return {stage, {bytes.begin(), bytes.end()}, gfx::ShaderFormat::MSL};
    }
    if (device.caps().backend != gfx::Backend::Vulkan)
        throw SdkFailure{{ErrorCode::unsupported_backend, "No renderer shader profile for the selected backend"}};
    // SDK Vulkan accepts externally validated SPIR-V, with entry point main.
    // All supported product architectures are little-endian.
    static_assert(std::endian::native == std::endian::little);
    const auto bytes = std::as_bytes(spirv);
    return {stage, {bytes.begin(), bytes.end()}, gfx::ShaderFormat::SPIRV};
}

std::vector<gfx::BindingLayoutEntry> textureLayout(gfx::Backend backend, std::uint32_t count) {
    if (backend == gfx::Backend::D3D12)
        return {{gfx::BindingType::Texture2D, 0, count, 0, gfx::ShaderVisibility::Fragment}};
    // Vulkan SPIR-V uses separate t0/t1/t2 descriptors at set 0 bindings 0..2.
    std::vector<gfx::BindingLayoutEntry> entries;
    entries.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i)
        entries.push_back({gfx::BindingType::Texture2D, i, 1, 0, gfx::ShaderVisibility::Fragment});
    return entries;
}

gfx::ResourceBindings textureBindings(gfx::Backend backend, std::initializer_list<gfx::TexturePtr> textures) {
    gfx::ResourceBindings result;
    result.textures.reserve(textures.size());
    std::uint32_t i = 0;
    for (const auto& texture : textures) {
        if (backend == gfx::Backend::D3D12) result.textures.push_back({0, i, texture});
        else result.textures.push_back({i, 0, texture});
        ++i;
    }
    return result;
}

gfx::PipelinePtr createDepthViewportPipeline(gfx::Device& device) {
    constexpr std::string_view source = R"(
struct Vertex { float4 position : POSITION; float4 color : COLOR; };
struct VertexOutput { float4 position : SV_Position; float4 color : COLOR; };
struct Fragment {
#ifndef GRAPHICSUI_SPIRV
    float4 position : SV_Position;
#endif
    float4 color : COLOR;
};
VertexOutput VS(Vertex input) { VertexOutput output; output.position = input.position; output.color = input.color; return output; }
float4 PS(Fragment input) : SV_Target0 { return input.color; }
)";
    static_assert(std::is_trivially_copyable_v<ViewportVertex3D> && sizeof(ViewportVertex3D) == 20);
    gfx::GraphicsPipelineDesc desc;
    desc.vertex = shaderProgram(device, source, "VS", gfx::ShaderStage::Vertex, detail::spirv::depth_vs, detail::msl::depth_vs, "Compile depth viewport vertex shader");
    desc.fragment = shaderProgram(device, source, "PS", gfx::ShaderStage::Fragment, detail::spirv::depth_ps, detail::msl::depth_ps, "Compile depth viewport pixel shader");
    desc.vertexLayout.buffers = {{0, sizeof(ViewportVertex3D)}};
    desc.vertexLayout.attributes = {{"POSITION", 0, gfx::VertexFormat::Float4, 0, 0},
                                    {"COLOR", 0, gfx::VertexFormat::UNorm8x4, 0, offsetof(ViewportVertex3D, color)}};
    desc.renderTargets = gfx::RenderTargetLayout{{gfx::Format::RGBA8UNorm}, gfx::Format::D32Float};
    desc.depthState = {true, true, gfx::CompareOp::Less};
    return checked(device.createGraphicsPipeline(desc), "Create 3D depth viewport pipeline");
}

gfx::GraphicsPipelineDesc geometryPipelineDescription(gfx::Device& device) {
    gfx::GraphicsPipelineDesc desc;
    desc.colorFormat = gfx::Format::RGBA8UNorm;
    desc.vertex = shaderProgram(device, shader, "VS", gfx::ShaderStage::Vertex, detail::spirv::geometry_vs, detail::msl::geometry_vs, "Compile geometry vertex shader");
    desc.vertexLayout.buffers = {{0, sizeof(GeometryVertex)}};
    desc.vertexLayout.attributes = {{"POSITION", 0, gfx::VertexFormat::Float2, 0, offsetof(GeometryVertex, x)},
                                    {"TEXCOORD", 0, gfx::VertexFormat::Float2, 0, offsetof(GeometryVertex, u)},
                                    {"COLOR", 0, gfx::VertexFormat::UNorm8x4, 0, offsetof(GeometryVertex, color)}};
    return desc;
}

gfx::PipelinePtr createImagePipeline(gfx::Device& device) {
    auto desc = geometryPipelineDescription(device);
    desc.fragment = shaderProgram(device, shader, "ImagePS", gfx::ShaderStage::Fragment, detail::spirv::image_ps, detail::msl::image_ps, "Compile external image shader");
    desc.renderTargets = gfx::RenderTargetLayout{{gfx::Format::RGBA16Float, gfx::Format::RGBA16Float,
                                                 gfx::Format::RGBA16Float}, {}};
    desc.alphaBlend = true;
    desc.bindingLayout.entries = textureLayout(device.caps().backend, 1);
    if (device.caps().backend == gfx::Backend::Vulkan)
        desc.bindingLayout.entries.push_back({gfx::BindingType::ConstantBuffer, 1, 1, 0, gfx::ShaderVisibility::Fragment});
    return checked(device.createGraphicsPipeline(desc), "Create external image composition pipeline");
}

gfx::PipelinePtr createModernRhiRectPipeline(gfx::Device& device) {
    if (device.caps().backend != gfx::Backend::D3D12) return {};
    constexpr std::string_view modern_shader = R"(
cbuffer BatchRect : register(b0, space0) { float4 rectNdc; };
cbuffer BatchTint : register(b1, space0) { float4 tint; };
struct Vertex { float2 unitPos : POSITION; };
struct VertexOutput { float4 position : SV_Position; };
VertexOutput ModernVS(Vertex input) {
    VertexOutput output;
    float2 ndc = lerp(rectNdc.xy, rectNdc.zw, input.unitPos);
    output.position = float4(ndc, 0.0, 1.0);
    return output;
}
float4 ModernPS(VertexOutput input) : SV_Target0 { return tint; }
)";
    gfx::GraphicsPipelineDesc desc;
    desc.colorFormat = gfx::Format::RGBA8UNorm;
    desc.vertex = checked(gfx::compileHlsl(modern_shader, "ModernVS", gfx::ShaderStage::Vertex), "Compile modern RHI vertex shader");
    desc.fragment = checked(gfx::compileHlsl(modern_shader, "ModernPS", gfx::ShaderStage::Fragment), "Compile modern RHI pixel shader");
    desc.vertexLayout.buffers = {{0, static_cast<std::uint32_t>(sizeof(float) * 2)}};
    desc.vertexLayout.attributes = {{"POSITION", 0, gfx::VertexFormat::Float2, 0, 0}};
    desc.bindingLayout.entries = {{gfx::BindingType::ConstantBuffer, 0, 1, 0, gfx::ShaderVisibility::Vertex, true}};
    desc.bindingLayout.pushConstants = {16, 1, 0, gfx::ShaderVisibility::All};
    return checked(device.createGraphicsPipeline(desc), "Create modern RHI PushConstant+DynamicOffset pipeline");
}

std::pair<gfx::PipelinePtr, gfx::PipelinePtr> createStencilClipPipelines(gfx::Device& device) {
    if (device.caps().backend != gfx::Backend::D3D12) return {};
    constexpr std::string_view modern_shader = R"(
cbuffer BatchRect : register(b0, space0) { float4 rectNdc; };
cbuffer BatchTint : register(b1, space0) { float4 tint; };
struct Vertex { float2 unitPos : POSITION; };
struct VertexOutput { float4 position : SV_Position; };
VertexOutput ModernVS(Vertex input) {
    VertexOutput output;
    float2 ndc = lerp(rectNdc.xy, rectNdc.zw, input.unitPos);
    output.position = float4(ndc, 0.0, 1.0);
    return output;
}
float4 ModernPS(VertexOutput input) : SV_Target0 { return tint; }
)";
    // 1. Stencil mask-write pipeline (color writeMask=0, StencilOp::Replace with ref=1)
    auto mask_desc = geometryPipelineDescription(device);
    mask_desc.fragment = checked(gfx::compileHlsl(shader, "SolidPS", gfx::ShaderStage::Fragment), "Compile stencil mask PS");
    mask_desc.renderTargets = gfx::RenderTargetLayout{{gfx::Format::RGBA8UNorm}, gfx::Format::D24UNormS8UInt};
    gfx::ColorBlendAttachment no_color_write;
    no_color_write.writeMask = 0u;
    mask_desc.blendState.attachments = {no_color_write};
    mask_desc.depthState.testEnabled = false;
    mask_desc.depthState.writeEnabled = false;
    mask_desc.depthState.stencil.enabled = true;
    mask_desc.depthState.stencil.readMask = 0xFFu;
    mask_desc.depthState.stencil.writeMask = 0xFFu;
    mask_desc.depthState.stencil.front = {gfx::StencilOp::Keep, gfx::StencilOp::Keep, gfx::StencilOp::Replace, gfx::CompareOp::Always};
    mask_desc.depthState.stencil.back = mask_desc.depthState.stencil.front;
    auto mask_pipe = checked(device.createGraphicsPipeline(mask_desc), "Create D24S8 stencil mask pipeline");

    // 2. Stencil-tested modern RHI PushConstant+DynamicOffset pipeline (CompareOp::Equal)
    gfx::GraphicsPipelineDesc clip_desc;
    clip_desc.vertex = checked(gfx::compileHlsl(modern_shader, "ModernVS", gfx::ShaderStage::Vertex), "Compile stencil clipped VS");
    clip_desc.fragment = checked(gfx::compileHlsl(modern_shader, "ModernPS", gfx::ShaderStage::Fragment), "Compile stencil clipped PS");
    clip_desc.vertexLayout.buffers = {{0, static_cast<std::uint32_t>(sizeof(float) * 2)}};
    clip_desc.vertexLayout.attributes = {{"POSITION", 0, gfx::VertexFormat::Float2, 0, 0}};
    clip_desc.bindingLayout.entries = {{gfx::BindingType::ConstantBuffer, 0, 1, 0, gfx::ShaderVisibility::Vertex, true}};
    clip_desc.bindingLayout.pushConstants = {16, 1, 0, gfx::ShaderVisibility::All};
    clip_desc.renderTargets = gfx::RenderTargetLayout{{gfx::Format::RGBA8UNorm}, gfx::Format::D24UNormS8UInt};
    clip_desc.depthState.testEnabled = false;
    clip_desc.depthState.writeEnabled = false;
    clip_desc.depthState.stencil.enabled = true;
    clip_desc.depthState.stencil.readMask = 0xFFu;
    clip_desc.depthState.stencil.writeMask = 0x00u;
    clip_desc.depthState.stencil.front = {gfx::StencilOp::Keep, gfx::StencilOp::Keep, gfx::StencilOp::Keep, gfx::CompareOp::Equal};
    clip_desc.depthState.stencil.back = clip_desc.depthState.stencil.front;
    auto clip_pipe = checked(device.createGraphicsPipeline(clip_desc), "Create D24S8 stencil clipped batch pipeline");
    return {std::move(mask_pipe), std::move(clip_pipe)};
}

gfx::PipelinePtr createMaterialSurfacePipeline(gfx::Device& device) {
    if (device.caps().backend != gfx::Backend::D3D12) return {};
    constexpr std::string_view material_shader = R"(
cbuffer MaterialParams : register(b1, space0) {
    float4 rectNdc;       // x0, y0, x1, y1 in NDC
    float4 rectPx;        // x, y, width, height in target px
    float4 tintRgba;      // r, g, b, tintOpacity
    float4 effectParams;  // cornerRadius, blurRadius, noiseOpacity, specularHighlight
    float4 texelAndMode;  // 1/targetW, 1/targetH, tapLevel (0=solid,1=9tap,2=13tap), glossyFlag
};
Texture2D backdropTex : register(t0, space0);
SamplerState linearClamp : register(s0, space0);

struct Vertex { float2 unitPos : POSITION; };
struct VertexOutput {
    float4 position : SV_Position;
    float2 localUnit : TEXCOORD0;
    float2 screenUv : TEXCOORD1;
};

VertexOutput MaterialVS(Vertex input) {
    VertexOutput output;
    float2 ndc = lerp(rectNdc.xy, rectNdc.zw, input.unitPos);
    output.position = float4(ndc, 0.0, 1.0);
    output.localUnit = input.unitPos;
    output.screenUv = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
    return output;
}

float sdRoundBox(float2 p, float2 halfExtents, float r) {
    float2 q = abs(p) - halfExtents + float2(r, r);
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

float hashNoise(float2 px) {
    float h = dot(px, float2(12.9898, 78.233));
    return frac(sin(h) * 43758.5453) - 0.5;
}

float4 MaterialPS(VertexOutput input) : SV_Target0 {
    float2 halfExt = rectPx.zw * 0.5;
    float2 localP = (input.localUnit - 0.5) * rectPx.zw;
    float radius = min(effectParams.x, min(halfExt.x, halfExt.y));
    float sdf = sdRoundBox(localP, halfExt, radius);
    float coverage = saturate(0.5 - sdf);
    if (coverage <= 0.001) discard;

    float3 rgb = tintRgba.rgb;
    float tapLevel = texelAndMode.z;
    float blurPx = effectParams.y;
    if (tapLevel > 0.5 && blurPx > 0.1) {
        float2 stepUv = texelAndMode.xy * (blurPx * 0.5);
        float3 acc = backdropTex.Sample(linearClamp, input.screenUv).rgb * 2.0;
        acc += backdropTex.Sample(linearClamp, input.screenUv + float2( stepUv.x,  stepUv.y)).rgb;
        acc += backdropTex.Sample(linearClamp, input.screenUv + float2(-stepUv.x,  stepUv.y)).rgb;
        acc += backdropTex.Sample(linearClamp, input.screenUv + float2( stepUv.x, -stepUv.y)).rgb;
        acc += backdropTex.Sample(linearClamp, input.screenUv + float2(-stepUv.x, -stepUv.y)).rgb;
        acc += backdropTex.Sample(linearClamp, input.screenUv + float2( stepUv.x * 1.5, 0.0)).rgb;
        acc += backdropTex.Sample(linearClamp, input.screenUv + float2(-stepUv.x * 1.5, 0.0)).rgb;
        acc += backdropTex.Sample(linearClamp, input.screenUv + float2(0.0,  stepUv.y * 1.5)).rgb;
        acc += backdropTex.Sample(linearClamp, input.screenUv + float2(0.0, -stepUv.y * 1.5)).rgb;
        float weightSum = 10.0;
        if (tapLevel > 1.5) {
            acc += backdropTex.Sample(linearClamp, input.screenUv + float2( stepUv.x * 2.2,  stepUv.y * 2.2)).rgb * 0.75;
            acc += backdropTex.Sample(linearClamp, input.screenUv + float2(-stepUv.x * 2.2,  stepUv.y * 2.2)).rgb * 0.75;
            acc += backdropTex.Sample(linearClamp, input.screenUv + float2( stepUv.x * 2.2, -stepUv.y * 2.2)).rgb * 0.75;
            acc += backdropTex.Sample(linearClamp, input.screenUv + float2(-stepUv.x * 2.2, -stepUv.y * 2.2)).rgb * 0.75;
            weightSum += 3.0;
        }
        float3 blurred = acc / weightSum;
        rgb = lerp(blurred, tintRgba.rgb, saturate(tintRgba.a));
    }

    if (texelAndMode.w > 0.5) {
        // Glossy / Aero 상단 광택 그라데이션.
        float gloss = saturate(1.0 - input.localUnit.y * 2.2) * effectParams.w;
        rgb = saturate(rgb + float3(gloss, gloss, gloss));
    } else if (effectParams.w > 0.001) {
        // 유리 림 하이라이트 (SDF -1.5..0 구간).
        float rim = saturate(1.0 - abs(sdf + 0.75) * 1.2) * effectParams.w;
        rgb = saturate(rgb + float3(rim, rim, rim));
    }

    if (effectParams.z > 0.001) {
        float n = hashNoise(input.position.xy) * effectParams.z;
        rgb = saturate(rgb + float3(n, n, n));
    }
    return float4(rgb, coverage);
}
)";
    gfx::GraphicsPipelineDesc desc;
    desc.colorFormat = gfx::Format::RGBA8UNorm;
    desc.alphaBlend = true;
    desc.vertex = checked(gfx::compileHlsl(material_shader, "MaterialVS", gfx::ShaderStage::Vertex), "Compile GPU material vertex shader");
    desc.fragment = checked(gfx::compileHlsl(material_shader, "MaterialPS", gfx::ShaderStage::Fragment), "Compile GPU material pixel shader");
    desc.vertexLayout.buffers = {{0, static_cast<std::uint32_t>(sizeof(float) * 2)}};
    desc.vertexLayout.attributes = {{"POSITION", 0, gfx::VertexFormat::Float2, 0, 0}};
    desc.bindingLayout.entries = {
        {gfx::BindingType::Texture2D, 0, 1, 0, gfx::ShaderVisibility::Fragment, false},
        {gfx::BindingType::ConstantBuffer, 1, 1, 0, gfx::ShaderVisibility::All, true},
    };
    desc.bindingLayout.samplers = {{0, 0, gfx::ShaderVisibility::Fragment, gfx::SamplerFilter::Linear, gfx::SamplerAddress::Clamp,
        gfx::SamplerMipFilter::Nearest, 1, gfx::SamplerCompareOp::None, gfx::SamplerBorderColor::TransparentBlack}};
    return checked(device.createGraphicsPipeline(desc), "Create GPU Material & Effect pipeline");
}

Pipelines createPipelines(gfx::Device& device, const gfx::DeviceCaps& caps, bool supports_text) {
    auto desc = geometryPipelineDescription(device);
    desc.fragment = shaderProgram(device, shader, "SolidPS", gfx::ShaderStage::Fragment, detail::spirv::solid_ps, detail::msl::solid_ps, "Compile solid pixel shader");
    Pipelines pipelines;
    pipelines.solid = checked(device.createGraphicsPipeline(desc), "Create RGBA8 solid pipeline");
    if (caps.bindingLayouts) {
        pipelines.modern_rhi_rect = createModernRhiRectPipeline(device);
        pipelines.material_surface = createMaterialSurfacePipeline(device);
        if (caps.depthAttachment) {
            auto [sm, sc] = createStencilClipPipelines(device);
            pipelines.stencil_mask = std::move(sm);
            pipelines.stencil_clipped_rect = std::move(sc);
        }
        desc.fragment = shaderProgram(device, shader, "TexturedPS", gfx::ShaderStage::Fragment, detail::spirv::textured_ps, detail::msl::textured_ps, "Compile textured pixel shader");
        desc.bindingLayout.entries = textureLayout(device.caps().backend, 1);
        desc.bindingLayout.samplers = {{0, 0, gfx::ShaderVisibility::Fragment, gfx::SamplerFilter::Point, gfx::SamplerAddress::Clamp,
            gfx::SamplerMipFilter::Nearest, 1, gfx::SamplerCompareOp::None, gfx::SamplerBorderColor::TransparentBlack}};
        pipelines.textured = checked(device.createGraphicsPipeline(desc), "Create RGBA8 textured pipeline");
        if (caps.multipleRenderTargets) {
            desc.fragment = shaderProgram(device, shader, "OpaqueViewportPS", gfx::ShaderStage::Fragment, detail::spirv::opaque_viewport_ps, detail::msl::opaque_viewport_ps, "Compile opaque viewport pixel shader");
            pipelines.opaque_viewport = checked(device.createGraphicsPipeline(desc), "Create opaque viewport pipeline");
            // The pinned SDK blends RGB with source-over factors and overwrites the alpha channel.
            // RGB attachments accumulate opacity and squared transmittance using their own source alpha.
            desc.bindingLayout = {};
            desc.renderTargets = gfx::RenderTargetLayout{{gfx::Format::RGBA16Float, gfx::Format::RGBA16Float,
                                                         gfx::Format::RGBA16Float}, {}};
            desc.alphaBlend = true;
            desc.fragment = shaderProgram(device, shader, "AccumulatePS", gfx::ShaderStage::Fragment, detail::spirv::accumulate_ps, detail::msl::accumulate_ps, "Compile source-over accumulation shader");
            pipelines.accumulate = checked(device.createGraphicsPipeline(desc), "Create source-over accumulation pipeline");
            if (supports_text) {
                desc.bindingLayout.entries = textureLayout(device.caps().backend, 1);
                desc.fragment = shaderProgram(device, shader, "GlyphPS", gfx::ShaderStage::Fragment, detail::spirv::glyph_ps, detail::msl::glyph_ps, "Compile glyph shader");
                pipelines.glyphs = checked(device.createGraphicsPipeline(desc), "Create glyph composition pipeline");
            }
            desc.bindingLayout.entries = textureLayout(device.caps().backend, 2);
            desc.bindingLayout.samplers = {{0, 0, gfx::ShaderVisibility::Fragment, gfx::SamplerFilter::Point, gfx::SamplerAddress::Clamp}};
            desc.fragment = shaderProgram(device, shader, "ViewportPS", gfx::ShaderStage::Fragment, detail::spirv::viewport_ps, detail::msl::viewport_ps, "Compile viewport composition shader");
            pipelines.viewport = checked(device.createGraphicsPipeline(desc), "Create viewport composition pipeline");
            desc.renderTargets.reset();
            desc.alphaBlend = false;
            desc.bindingLayout.samplers.clear();
            desc.bindingLayout.entries = textureLayout(device.caps().backend, 3);
            desc.fragment = shaderProgram(device, shader, "ResolvePS", gfx::ShaderStage::Fragment, detail::spirv::resolve_ps, detail::msl::resolve_ps, "Compile straight RGBA resolve shader");
            pipelines.resolve = checked(device.createGraphicsPipeline(desc), "Create RGBA8 resolve pipeline");
        }
    }
    return pipelines;
}

NativeSurfacePipelines createBgraSurfacePipelines(gfx::Device& device, const Pipelines& rgba) {
    // Only final color writes depend on the native surface format. All source
    // textures and the three RGBA16Float accumulation attachments stay unchanged.
    auto desc = geometryPipelineDescription(device);
    desc.colorFormat = gfx::Format::BGRA8UNorm;
    desc.fragment = shaderProgram(device, shader, "SolidPS", gfx::ShaderStage::Fragment, detail::spirv::solid_ps, detail::msl::solid_ps, "Compile BGRA8 solid shader");
    NativeSurfacePipelines result;
    result.solid = checked(device.createGraphicsPipeline(desc), "Create BGRA8 surface solid pipeline");
    if (rgba.opaque_viewport) {
        desc.fragment = shaderProgram(device, shader, "OpaqueViewportPS", gfx::ShaderStage::Fragment, detail::spirv::opaque_viewport_ps, detail::msl::opaque_viewport_ps, "Compile BGRA8 viewport shader");
        desc.bindingLayout.entries = textureLayout(device.caps().backend, 1);
        desc.bindingLayout.samplers = {{0, 0, gfx::ShaderVisibility::Fragment, gfx::SamplerFilter::Point, gfx::SamplerAddress::Clamp}};
        result.opaque_viewport = checked(device.createGraphicsPipeline(desc), "Create BGRA8 opaque viewport pipeline");
    }
    if (rgba.resolve) {
        desc.fragment = shaderProgram(device, shader, "ResolvePS", gfx::ShaderStage::Fragment, detail::spirv::resolve_ps, detail::msl::resolve_ps, "Compile BGRA8 resolve shader");
        desc.bindingLayout.entries = textureLayout(device.caps().backend, 3);
        desc.bindingLayout.samplers.clear();
        result.resolve = checked(device.createGraphicsPipeline(desc), "Create BGRA8 surface resolve pipeline");
    }
    return result;
}

std::pair<double, double> clipPosition(double x, double y, OffscreenTarget target) noexcept {
    return {2 * x / target.width - 1, 1 - 2 * y / target.height};
}

bool validFormat(Format format) noexcept {
    return format == Format::rgba8_unorm || format == Format::bgra8_unorm || format == Format::rgba16_float;
}

Result<void> validateTarget(OffscreenTarget target) {
    if (target.width == 0 || target.height == 0 || !validFormat(target.format))
        return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid offscreen target"});
    if (target.width > max_buffer_view_bytes / sizeof(RenderColor) ||
        std::uint64_t{target.width} * target.height > std::numeric_limits<std::size_t>::max() / sizeof(RenderColor))
        return std::unexpected(Error{ErrorCode::limit_exceeded, "Offscreen image dimensions exceed the readback size"});
    return {};
}

struct PixelRect {
    std::uint32_t left, top, right, bottom;
    bool operator==(const PixelRect&) const = default;
};

PixelRect intersect(PixelRect first, PixelRect second) noexcept {
    return {std::max(first.left, second.left), std::max(first.top, second.top),
            std::min(first.right, second.right), std::min(first.bottom, second.bottom)};
}

double snapEdge(double logical, double scale) noexcept {
    // A pixel is covered when its center is in the half-open logical rectangle.
    return std::ceil(logical * scale - 0.5);
}

std::uint32_t clippedEdge(double logical, double scale, std::uint32_t limit) noexcept {
    return static_cast<std::uint32_t>(std::clamp(snapEdge(logical, scale), 0.0, double(limit)));
}

PixelRect toPixels(LayoutRect bounds, OffscreenTarget target, double scale) noexcept {
    return {clippedEdge(bounds.x, scale, target.width), clippedEdge(bounds.y, scale, target.height),
            clippedEdge(bounds.x + bounds.width, scale, target.width), clippedEdge(bounds.y + bounds.height, scale, target.height)};
}

struct DrawBatch {
    PixelRect clip;
    std::uint32_t first_index, index_count;
    std::uint64_t image_id{}; // Zero selects the existing solid/glyph/viewport batch.
};

struct DisplayGeometry {
    std::vector<GeometryVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<DrawBatch> batches;
    bool source_over{};
    bool uses_glyphs{};
    bool uses_viewport{};
    bool uses_images{};
    std::uint32_t clipped_glyph_quads{};
};

struct PreparedGeometry {
    OffscreenTarget target;
    double dpi_scale;
    std::optional<LayoutRect> viewport_bounds;
    std::uint64_t atlas_revision;
    std::vector<core::RenderCommand> commands;
    DisplayGeometry geometry;
    std::size_t bytes;
};

struct CachedFrame {
    OffscreenTarget target;
    double dpi_scale;
    std::vector<core::RenderCommand> commands;
    std::vector<RenderColor> pixels;
};

struct PendingFrame {
    gfx::Fence fence;
    gfx::BufferPtr readback;
    gfx::TextureFootprint footprint;
    OffscreenTarget target;
    std::uint64_t revision, id{};
    FrameStatistics statistics;
    bool surface{};
    std::unique_ptr<gfx::CommandList> timestamp_commands;
    gfx::TexturePtr viewport;
    std::uint64_t surface_id{};
};

enum class FrameOutput { readback, present, viewport, external_target };

struct RegisteredImage {
    gfx::TexturePtr texture;
    gfx::BufferPtr extent; // Vulkan's immutable shader metadata; not a pixel upload.
};
using ImageTextures = std::unordered_map<std::uint64_t, RegisteredImage>;

struct FrameRecording {
    std::span<const DrawBatch> batches;
    bool source_over{}, uses_glyphs{};
    gfx::TexturePtr backbuffer;
    gfx::TexturePtr viewport;
    FrameOutput output = FrameOutput::readback;
    bool measure_gpu{};
    bool direct_viewport{};
    std::uint32_t clipped_glyph_quads{};
    bool prepared_geometry_reused{};
    const ImageTextures* images{};
    gfx::TexturePtr external_target;
    gfx::ResourceState external_final_state = gfx::ResourceState::ShaderRead;
    bool borrowed_surface{};
};

struct AttachedSurface {
    std::uint64_t id{};
    void* window{};
    gfx::Surface native;
    gfx::SwapChainDesc description;
    std::unique_ptr<gfx::SwapChain> swapchain;
    gfx::Fence presented_fence{};
    double dpi_scale = 1.0;
    std::uint64_t session_generation = 1;
    bool suspended{};
};

struct QuadUv {
    float left = -1.0f, top{}, right = -1.0f, bottom{};
};

Result<void> appendQuad(DisplayGeometry& geometry, LayoutRect bounds, PixelRect clip, OffscreenTarget target,
                        const std::array<RenderColor, 4>& colors, QuadUv uv, std::uint64_t image_id = 0) {
    if (geometry.vertices.size() > max_buffer_view_bytes / sizeof(GeometryVertex) - 4 ||
        geometry.indices.size() > max_buffer_view_bytes / sizeof(std::uint32_t) - 6)
        return std::unexpected(Error{ErrorCode::limit_exceeded, "Display geometry exceeds the SDK buffer view sizes"});
    const auto [clip_left, clip_top] = clipPosition(bounds.x, bounds.y, target);
    const auto [clip_right, clip_bottom] = clipPosition(bounds.x + bounds.width, bounds.y + bounds.height, target);
    const auto left = static_cast<float>(clip_left), right = static_cast<float>(clip_right);
    const auto top = static_cast<float>(clip_top), bottom = static_cast<float>(clip_bottom);
    const auto base = static_cast<std::uint32_t>(geometry.vertices.size());
    geometry.vertices.insert(geometry.vertices.end(), {
        {left, top, uv.left, uv.top, colors[0]}, {right, top, uv.right, uv.top, colors[1]},
        {right, bottom, uv.right, uv.bottom, colors[2]}, {left, bottom, uv.left, uv.bottom, colors[3]}});
    if (geometry.batches.empty() || geometry.batches.back().clip != clip || geometry.batches.back().image_id != image_id)
        geometry.batches.push_back({clip, static_cast<std::uint32_t>(geometry.indices.size()), 0, image_id});
    geometry.batches.back().index_count += 6;
    geometry.indices.insert(geometry.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    return {};
}

Result<void> appendQuad(DisplayGeometry& geometry, LayoutRect bounds, PixelRect clip, OffscreenTarget target,
                        RenderColor color, std::optional<PixelRect> atlas = {}) {
    QuadUv uv;
    if (atlas) uv = {float(atlas->left), float(atlas->top), float(atlas->right), float(atlas->bottom)};
    return appendQuad(geometry, bounds, clip, target, {color, color, color, color}, uv);
}

LayoutRect pixelBounds(PixelRect rect) noexcept {
    return {double(rect.left), double(rect.top), double(rect.right - rect.left), double(rect.bottom - rect.top)};
}

Result<void> requireComposition(DisplayGeometry& geometry, bool supported) {
    if (!supported)
        return std::unexpected(Error{ErrorCode::unsupported_command, "The device lacks the display-list composition path"});
    geometry.source_over = true;
    return {};
}

RenderColor mixColor(RenderColor from, RenderColor to, double fraction) noexcept {
    const auto mix = [fraction](auto a, auto b) { return std::uint8_t(std::lround(std::lerp(double(a), double(b), fraction))); };
    return {mix(from.red, to.red), mix(from.green, to.green), mix(from.blue, to.blue), mix(from.alpha, to.alpha)};
}

Result<void> appendGradient(DisplayGeometry& geometry, const core::LinearGradient& gradient, PixelRect visible,
                            PixelRect viewport, OffscreenTarget target, double dpi_scale, bool supports_source_over) {
    if (gradient.start.alpha != 255 || gradient.end.alpha != 255) {
        if (auto blend = requireComposition(geometry, supports_source_over); !blend) return blend;
    }
    const auto horizontal = gradient.axis == core::GradientAxis::horizontal;
    const auto origin = horizontal ? gradient.bounds.x : gradient.bounds.y;
    const auto extent = horizontal ? gradient.bounds.width : gradient.bounds.height;
    const auto first = horizontal ? visible.left : visible.top;
    const auto past = horizontal ? visible.right : visible.bottom;
    const auto start_edge = snapEdge(origin, dpi_scale);
    const auto pixel_span = snapEdge(origin + extent, dpi_scale) - start_edge;
    const auto sample = [&](double pixel) {
        // Interpolate over the original snapped span, so changing the clip does not restart the gradient.
        const auto fraction = std::isfinite(pixel_span) && pixel_span > 0
            ? (pixel - start_edge) / pixel_span
            : (pixel / dpi_scale - origin) / extent;
        return mixColor(gradient.start, gradient.end, std::clamp(fraction, 0.0, 1.0));
    };
    const auto left = sample(first + (past - first == 1 ? 0.5 : 0));
    const auto right = past - first == 1 ? left : sample(past);
    const auto colors = horizontal ? std::array{left, right, right, left} : std::array{left, left, right, right};
    return appendQuad(geometry, pixelBounds(visible), viewport, target, colors, {});
}

std::pair<float, float> shadowRamp(std::uint32_t first, std::uint32_t past, double low, double high,
                                   double dpi_scale, std::size_t band) noexcept {
    if (band == 1) return {1, 1};
    const auto sample = [&](double pixel) {
        // Extend the line to the quad edges. The covered pixel centers are inside the logical band.
        const auto fraction = std::clamp((pixel / dpi_scale - low) / (high - low), -0.5, 1.5);
        return float(band == 0 ? fraction : 1 - fraction);
    };
    if (past - first == 1) {
        const auto center = sample(first + 0.5);
        return {center, center};
    }
    return {sample(first), sample(past)};
}

Result<void> appendShadow(DisplayGeometry& geometry, const core::DropShadow& shadow, PixelRect clip,
                          PixelRect viewport, OffscreenTarget target, double dpi_scale, bool supports_source_over) {
    if (shadow.radius != 0 || shadow.color.alpha != 255) {
        if (auto blend = requireComposition(geometry, supports_source_over); !blend) return blend;
    }
    const auto& [x, y, width, height] = shadow.bounds;
    const std::array xs{x - shadow.radius, x, x + width, x + width + shadow.radius};
    const std::array ys{y - shadow.radius, y, y + height, y + height + shadow.radius};
    std::array<std::uint32_t, 4> px{}, py{};
    for (std::size_t edge = 0; edge < px.size(); ++edge) {
        px[edge] = clippedEdge(xs[edge], dpi_scale, target.width);
        py[edge] = clippedEdge(ys[edge], dpi_scale, target.height);
    }
    const std::array colors{shadow.color, shadow.color, shadow.color, shadow.color};
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            const auto visible = intersect(PixelRect{px[column], py[row], px[column + 1], py[row + 1]}, clip);
            if (visible.left >= visible.right || visible.top >= visible.bottom) continue;
            QuadUv uv;
            if (row != 1 || column != 1) {
                const auto [left, right] = shadowRamp(visible.left, visible.right, xs[column], xs[column + 1], dpi_scale, column);
                const auto [top, bottom] = shadowRamp(visible.top, visible.bottom, ys[row], ys[row + 1], dpi_scale, row);
                uv = {left - 8, top, right - 8, bottom};
            }
            if (auto drawn = appendQuad(geometry, pixelBounds(visible), viewport, target, colors, uv); !drawn) return drawn;
        }
    }
    return {};
}

std::pair<float, float> sampleEdges(std::uint32_t first, std::uint32_t past, double origin, double extent) noexcept {
    if (past - first == 1) {
        const auto center = float(std::clamp((first + 0.5 - origin) / extent, 0.0, 1.0));
        return {center, center};
    }
    return {float((first - origin) / extent), float((past - origin) / extent)};
}

Result<void> appendImage(DisplayGeometry& geometry, const core::DrawImage& image, PixelRect visible,
                         PixelRect viewport, OffscreenTarget target, double scale, bool supports_source_over) {
    if (auto blend = requireComposition(geometry, supports_source_over); !blend) return blend;
    const auto left = image.bounds.x * scale, top = image.bounds.y * scale;
    const auto width = image.bounds.width * scale, height = image.bounds.height * scale;
    if (!std::isfinite(left) || !std::isfinite(top) || !std::isfinite(left + width) ||
        !std::isfinite(top + height) || !(width > 0) || !(height > 0))
        return std::unexpected(Error{ErrorCode::invalid_argument, "Image bounds must have finite positive pixel extent"});
    const auto [x0, x1] = sampleEdges(visible.left, visible.right, left, width);
    const auto [y0, y1] = sampleEdges(visible.top, visible.bottom, top, height);
    // Image batches use ordinary normalized UVs. Avoid subtracting the
    // viewport sentinel in the shader, which loses precision at texel ties.
    auto u = [&](float ratio) { return float(image.uv.x + image.uv.width * ratio); };
    auto v = [&](float ratio) { return float(image.uv.y + image.uv.height * ratio); };
    geometry.uses_images = true;
    return appendQuad(geometry, pixelBounds(visible), viewport, target,
                      {image.tint, image.tint, image.tint, image.tint}, {u(x0), v(y0), u(x1), v(y1)}, image.image.value);
}

Result<DisplayGeometry> prepare(const core::RenderRecording& recording, OffscreenTarget target,
                                const DisplayListOptions& options, bool supports_source_over, detail::GlyphAtlas* glyph_atlas,
                                bool batch_clipped_glyphs) {
    if (target.format != Format::rgba8_unorm)
        return std::unexpected(Error{ErrorCode::unsupported_target, "The GPU route supports RGBA8 offscreen targets"});
    checked(gfx::validateTextureDescription({target.width, target.height, gfx::Format::RGBA8UNorm, true}),
            "Validate display target");
    const PixelRect viewport{0, 0, target.width, target.height};
    DisplayGeometry geometry;
    if (options.viewport) {
        const auto& bounds = options.viewport->bounds;
        const auto scale = options.dpi_scale;
        const auto left = bounds.x * scale, top = bounds.y * scale;
        const auto width = bounds.width * scale, height = bounds.height * scale;
        if (!std::isfinite(left) || !std::isfinite(top) || !std::isfinite(left + width) ||
            !std::isfinite(top + height) || !(width > 0) || !(height > 0))
            return std::unexpected(Error{ErrorCode::invalid_argument, "Viewport bounds must have finite positive pixel extent"});
        const auto visible = toPixels(bounds, target, scale);
        if (visible.left < visible.right && visible.top < visible.bottom) {
            const auto [x0, y0] = clipPosition(visible.left, visible.top, target);
            const auto [x1, y1] = clipPosition(visible.right, visible.bottom, target);
            const auto [u0, u1] = sampleEdges(visible.left, visible.right, left, width);
            const auto [v0, v1] = sampleEdges(visible.top, visible.bottom, top, height);
            // Negative coordinates below the solid sentinel identify viewport sampling in the mixed draw.
            geometry.vertices = {{float(x0), float(y0), -3 - u0, v0}, {float(x1), float(y0), -3 - u1, v0},
                                 {float(x1), float(y1), -3 - u1, v1}, {float(x0), float(y1), -3 - u0, v1}};
            geometry.indices = {0, 1, 2, 0, 2, 3};
            geometry.batches.push_back({viewport, 0, 6});
            geometry.source_over = geometry.uses_viewport = true;
        }
    }
    for (const auto& draw : recording.draws()) {
        const auto clip = draw.clip ? toPixels(*draw.clip, target, options.dpi_scale) : viewport;
        if (const auto* shadow = std::get_if<core::DropShadow>(&draw.command)) {
            const auto extent = toPixels(draw.visible_bounds, target, options.dpi_scale);
            if (extent.left >= extent.right || extent.top >= extent.bottom) continue;
            if (auto result = appendShadow(geometry, *shadow, clip, viewport, target, options.dpi_scale, supports_source_over); !result)
                return std::unexpected(std::move(result.error()));
            continue;
        }
        const auto bounds = std::visit([&](const auto& command) {
            return toPixels(command.bounds, target, options.dpi_scale);
        }, draw.command);
        const auto visible = intersect(bounds, clip);
        if (visible.left >= visible.right || visible.top >= visible.bottom) continue;
        if (const auto* fill = std::get_if<core::FillRect>(&draw.command)) {
            if (fill->color.alpha != 255) {
                if (auto blend = requireComposition(geometry, supports_source_over); !blend)
                    return std::unexpected(std::move(blend.error()));
            }
            // The solid has no varying texture coordinates, so clipping its pixel edges preserves coverage.
            if (auto result = appendQuad(geometry, pixelBounds(visible), viewport, target, fill->color); !result)
                return std::unexpected(std::move(result.error()));
        } else if (const auto* gradient = std::get_if<core::LinearGradient>(&draw.command)) {
            if (auto result = appendGradient(geometry, *gradient, visible, viewport, target, options.dpi_scale, supports_source_over); !result)
                return std::unexpected(std::move(result.error()));
        } else if (const auto* image = std::get_if<core::DrawImage>(&draw.command)) {
            if (auto result = appendImage(geometry, *image, visible, viewport, target, options.dpi_scale, supports_source_over); !result)
                return std::unexpected(std::move(result.error()));
        } else {
            if (!glyph_atlas)
                return std::unexpected(Error{ErrorCode::unsupported_command, "The device lacks a native glyph provider"});
            const auto glyphs = glyph_atlas->layout(std::get<core::DrawText>(draw.command), options.dpi_scale);
            if (!glyphs) return std::unexpected(glyphs.error());
            for (const auto& glyph : *glyphs) {
                const LayoutRect pixels{double(glyph.left), double(glyph.top), double(glyph.width), double(glyph.height)};
                if (pixels.x >= visible.right || pixels.y >= visible.bottom ||
                    pixels.x + pixels.width <= visible.left || pixels.y + pixels.height <= visible.top) continue;
                PixelRect texels{glyph.atlas_x, glyph.atlas_y, glyph.atlas_x + glyph.width, glyph.atlas_y + glyph.height};
                const bool needs_clip = pixels.x < visible.left || pixels.y < visible.top ||
                    pixels.x + pixels.width > visible.right || pixels.y + pixels.height > visible.bottom;
                auto quad = pixels;
                auto scissor = needs_clip ? visible : viewport;
                if (needs_clip && batch_clipped_glyphs) {
                    // Integer glyph/atlas edges have a 1:1 texel mapping. Trim both
                    // rectangles equally, preserving pixel centers and draw order.
                    const auto left = std::max(pixels.x, double(visible.left)), top = std::max(pixels.y, double(visible.top));
                    const auto right = std::min(pixels.x + pixels.width, double(visible.right));
                    const auto bottom = std::min(pixels.y + pixels.height, double(visible.bottom));
                    texels = {glyph.atlas_x + static_cast<std::uint32_t>(left - pixels.x),
                              glyph.atlas_y + static_cast<std::uint32_t>(top - pixels.y),
                              glyph.atlas_x + static_cast<std::uint32_t>(right - pixels.x),
                              glyph.atlas_y + static_cast<std::uint32_t>(bottom - pixels.y)};
                    quad = {left, top, right - left, bottom - top};
                    scissor = viewport;
                    ++geometry.clipped_glyph_quads;
                }
                if (auto result = appendQuad(geometry, quad, scissor, target, glyph.color, texels); !result)
                    return std::unexpected(std::move(result.error()));
                geometry.source_over = geometry.uses_glyphs = true;
            }
        }
    }
    if (geometry.source_over) {
        if (geometry.vertices.size() > max_buffer_view_bytes / sizeof(GeometryVertex) - 3)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "Display resolve exceeds the SDK vertex buffer size"});
        // Vulkan resolve consumes a pixel-coordinate varying instead of a
        // fragment-position builtin. The D3D12 resolve still uses SV_Position.
        const auto width = float(target.width), height = float(target.height);
        geometry.vertices.insert(geometry.vertices.end(), {
            {-1, -1, 0, height, target.clear}, {-1, 3, 0, -height, target.clear}, {3, -1, 2 * width, height, target.clear}});
    }
    return geometry;
}

Result<void> validateTextureView(TextureView texture) {
    if (!validFormat(texture.format) || !texture.width || !texture.height)
        return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid source texture description"});
    if (texture.format != Format::rgba8_unorm)
        return std::unexpected(Error{ErrorCode::unsupported_target, "Texture upload supports RGBA8 source data"});
    checked(gfx::validateTextureDescription({texture.width, texture.height, gfx::Format::RGBA8UNorm}),
            "Validate source texture");
    const auto row_bytes = std::size_t{texture.width} * sizeof(RenderColor);
    if (texture.row_stride_bytes < row_bytes || texture.row_stride_bytes % sizeof(RenderColor) != 0)
        return std::unexpected(Error{ErrorCode::invalid_argument, "Texture row stride must cover each row and align to a whole RGBA8 pixel"});
    // Compare before multiplying the caller's stride by the row count.
    if (texture.bytes.size() < row_bytes ||
        texture.height - 1 > (texture.bytes.size() - row_bytes) / texture.row_stride_bytes)
        return std::unexpected(Error{ErrorCode::invalid_argument, "Texture source does not contain all rows"});
    return {};
}

Result<void> validateGeometry(GeometryView geometry, OffscreenTarget target) {
    if (geometry.vertices.empty() != geometry.indices.empty() || geometry.indices.size() % 3 ||
        (geometry.indices.empty() && geometry.texture))
        return std::unexpected(Error{ErrorCode::invalid_argument, "Geometry requires vertices and complete indexed triangles"});
    if (geometry.vertices.size() > max_buffer_view_bytes / sizeof(GeometryVertex) ||
        geometry.indices.size() > max_buffer_view_bytes / sizeof(std::uint32_t))
        return std::unexpected(Error{ErrorCode::limit_exceeded, "Geometry exceeds the SDK buffer view sizes"});
    for (const auto index : geometry.indices) {
        if (index >= geometry.vertices.size())
            return std::unexpected(Error{ErrorCode::invalid_argument, "Geometry index is outside the vertex view"});
    }
    constexpr auto max_clip_coordinate = std::numeric_limits<float>::max();
    for (const auto& vertex : geometry.vertices) {
        const auto [x, y] = clipPosition(vertex.x, vertex.y, target);
        if (!std::isfinite(x) || std::abs(x) > max_clip_coordinate || !std::isfinite(y) || std::abs(y) > max_clip_coordinate ||
            !(vertex.u >= 0 && vertex.u <= 1 && vertex.v >= 0 && vertex.v <= 1))
            return std::unexpected(Error{ErrorCode::invalid_argument, "Geometry needs finite positions and UVs in [0, 1]"});
    }
    if (geometry.texture) return validateTextureView(*geometry.texture);
    return {};
}

gfx::TextureFootprint checkedFootprint(const gfx::Texture& texture, std::uint32_t width, std::uint32_t height) {
    const auto footprint = texture.footprint();
    const auto row_bytes = std::uint64_t{width} * sizeof(RenderColor);
    const auto required = std::uint64_t{footprint.rowPitch} * (height - 1) + row_bytes;
    if (footprint.height != height || footprint.rowBytes != row_bytes || footprint.rowPitch < row_bytes ||
        footprint.size < required || footprint.size > std::numeric_limits<std::size_t>::max())
        throw SdkFailure{{ErrorCode::backend_failure, "SDK returned an invalid RGBA8 texture footprint"}};
    return footprint;
}

class CommandListCache {
public:
    struct Lease { std::unique_ptr<gfx::CommandList> commands; bool reused{}; };

    // begin() both resets the allocator and releases recorded resource references.
    // A prepared list is already in its empty recording state; never begin it twice.
    bool prepareCompleted(gfx::Device& device) {
        if (!cached || prepared) return false;
        if (checked(device.queue().completedValue(), "Inspect command list fence") < fence.value) return false;
        auto commands = std::move(cached);
        fence = {};
        surface = false;
        checked(commands->begin(), "Reset completed command list");
        cached = std::move(commands);
        prepared = true;
        return true;
    }

    Lease acquire(gfx::Device& device, bool enabled) {
        if (enabled && prepared) {
            prepared = false;
            return {std::move(cached), true};
        }
        auto commands = checked(device.createCommandList(), "Create command list");
        checked(commands->begin(), "Begin command list");
        return {std::move(commands), false};
    }

    void submitted(bool reused, FrameStatistics* statistics = nullptr) noexcept {
        if (reused) ++reuses;
        else ++creations;
        if (statistics) {
            statistics->command_lists_created = reused ? 0 : 1;
            statistics->command_lists_reused = reused ? 1 : 0;
        }
    }

    void retain(std::unique_ptr<gfx::CommandList> commands, gfx::Fence submitted, bool uses_surface, bool enabled) noexcept {
        if (!enabled || !commands || cached) return;
        cached = std::move(commands);
        fence = submitted;
        surface = uses_surface;
    }

    void forgetSurface() noexcept {
        if (surface) { cached.reset(); fence = {}; surface = false; }
    }
    void clear() noexcept { cached.reset(); fence = {}; surface = prepared = false; creations = reuses = 0; }

    void statistics(RendererResourceStatistics& result) const noexcept {
        result.command_lists_created = creations;
        result.command_lists_reused = reuses;
        result.retained_command_lists = cached ? 1 : 0;
    }

private:
    std::unique_ptr<gfx::CommandList> cached;
    gfx::Fence fence{};
    bool surface{}, prepared{};
    std::uint64_t creations{}, reuses{};
};

class UploadBufferPool {
    static constexpr std::size_t capacity = 16;
    static constexpr std::uint64_t byte_limit = 16ULL * 1024 * 1024;
    struct Slot {
        gfx::BufferPtr buffer;
        std::uint64_t fence{};
        bool reserved{};
    };

public:
    // A batch owns reservations until a fence is successfully published. A failed
    // record or submit discards them, since a failed submission may have executed.
    class Batch {
    public:
        Batch(UploadBufferPool& pool, gfx::Device& device, bool enabled) : pool(pool), device(device), enabled(enabled) {}
        Batch(const Batch&) = delete;
        Batch& operator=(const Batch&) = delete;
        ~Batch() {
            for (std::size_t i = 0; i < reserved_count; ++i) pool.erase(reserved[i]);
        }

        gfx::BufferPtr stage(std::span<const std::byte> data) {
            gfx::BufferPtr buffer;
            bool reused = false;
            if (enabled && data.size() <= byte_limit) {
                if (!completed) completed = checked(device.queue().completedValue(), "Inspect upload buffer fence");
                const auto lease = pool.acquire(device, data.size(), *completed);
                buffer = lease.buffer;
                reused = lease.reused;
                if (lease.index < capacity) reserved[reserved_count++] = lease.index;
            } else {
                buffer = checked(device.createBuffer({data.size(), gfx::Memory::Upload}), "Create upload buffer");
            }
            checked(buffer->write(0, data), "Write upload buffer");
            if (reused) ++reuses;
            else ++creations;
            return buffer;
        }

        void submitted(gfx::Fence fence, FrameStatistics* statistics = nullptr) noexcept {
            for (std::size_t i = 0; i < reserved_count; ++i) {
                auto& slot = pool.slots[reserved[i]];
                slot.fence = fence.value;
                slot.reserved = false;
            }
            reserved_count = 0;
            pool.creations += creations;
            pool.reuses += reuses;
            if (statistics) {
                statistics->upload_buffers_created = creations;
                statistics->upload_buffers_reused = reuses;
            }
        }

    private:
        UploadBufferPool& pool;
        gfx::Device& device;
        bool enabled;
        std::optional<std::uint64_t> completed;
        std::array<std::size_t, capacity> reserved{};
        std::size_t reserved_count{};
        std::uint32_t creations{}, reuses{};
    };

    void clear() noexcept { slots = {}; retained_bytes = creations = reuses = 0; }

    void statistics(RendererResourceStatistics& result) const noexcept {
        result.upload_buffers_created = creations;
        result.upload_buffers_reused = reuses;
        result.retained_upload_bytes = retained_bytes;
        for (const auto& slot : slots) if (slot.buffer) ++result.retained_upload_buffers;
    }

private:
    struct Lease { gfx::BufferPtr buffer; std::size_t index = capacity; bool reused{}; };

    void erase(std::size_t index) noexcept {
        auto& slot = slots[index];
        if (slot.buffer) retained_bytes -= slot.buffer->description().size;
        slot = {};
    }

    Lease acquire(gfx::Device& device, std::uint64_t size, std::uint64_t completed) {
        // At most one retained buffer for each exact byte size. When that slot is
        // busy, use a transient buffer rather than growing the cache or waiting.
        for (std::size_t index = 0; index < capacity; ++index) {
            auto& slot = slots[index];
            if (!slot.buffer || slot.buffer->description().size != size) continue;
            if (!slot.reserved && slot.fence <= completed) {
                slot.reserved = true;
                return {slot.buffer, index, true};
            }
            return {checked(device.createBuffer({size, gfx::Memory::Upload}), "Create transient upload buffer")};
        }
        auto buffer = checked(device.createBuffer({size, gfx::Memory::Upload}), "Create upload buffer");
        std::size_t destination = capacity;
        auto remaining = retained_bytes;
        std::array<bool, capacity> evict{};
        for (std::size_t index = 0; index < capacity; ++index) {
            if (!slots[index].buffer) { destination = index; break; }
        }
        for (std::size_t index = 0; index < capacity && (destination == capacity || remaining + size > byte_limit); ++index) {
            const auto& slot = slots[index];
            if (!slot.buffer || slot.reserved || slot.fence > completed) continue;
            evict[index] = true;
            remaining -= slot.buffer->description().size;
            if (destination == capacity) destination = index;
        }
        if (destination == capacity || remaining + size > byte_limit) return {std::move(buffer)};
        for (std::size_t index = 0; index < capacity; ++index) if (evict[index]) erase(index);
        slots[destination] = Slot{buffer, 0, true};
        retained_bytes += size;
        return {std::move(buffer), destination, false};
    }

    std::array<Slot, capacity> slots{};
    std::uint64_t retained_bytes{}, creations{}, reuses{};
};

// Cache only immutable viewport outputs and private depth targets, not generic frames,
// uploaded UI textures or swapchain buffers. All access is on one renderer queue.
class ViewportTextureCache {
public:
    gfx::TexturePtr acquire(gfx::Device& device, gfx::TextureDesc description, const char* operation) {
        for (std::size_t index = 0; index < count; ++index) {
            const auto& entry = entries[index];
            if (entry.use_count() == 1 && same(entry->description(), description)) {
                auto texture = entry;
                std::rotate(entries.begin() + index, entries.begin() + index + 1, entries.begin() + count);
                // No published image holds this wrapper. Prior GPU reads are ordered before
                // the next copy/render by the same SDK queue, including pending frame tickets.
                return texture;
            }
        }
        auto texture = checked(device.createTexture(description), operation);
        const auto wanted = nominalBytes(description);
        if (wanted > byte_limit) return texture;
        auto remaining = count;
        auto remaining_bytes = bytes;
        std::array<bool, capacity> evict{};
        for (std::size_t index = 0; index < count && (remaining == capacity || remaining_bytes + wanted > byte_limit); ++index) {
            if (entries[index].use_count() != 1) continue;
            evict[index] = true;
            --remaining;
            remaining_bytes -= nominalBytes(entries[index]->description());
        }
        // Live image handles are never evicted or overwritten to satisfy the cache budget.
        // Allocation still succeeds outside the cache when all retained slots are occupied.
        if (remaining == capacity || remaining_bytes + wanted > byte_limit) return texture;
        std::size_t destination{};
        for (std::size_t index = 0; index < count; ++index) {
            if (evict[index]) {
                entries[index].reset();
                continue;
            }
            if (destination != index) entries[destination] = std::move(entries[index]);
            ++destination;
        }
        entries[remaining] = texture;
        count = remaining + 1;
        bytes = remaining_bytes + wanted;
        return texture;
    }

    void clear() noexcept {
        entries = {};
        count = 0;
        bytes = 0;
    }

private:
    static bool same(gfx::TextureDesc left, gfx::TextureDesc right) noexcept {
        return left.width == right.width && left.height == right.height && left.format == right.format &&
            left.renderTarget == right.renderTarget && left.depthStencil == right.depthStencil;
    }
    static std::uint64_t nominalBytes(gfx::TextureDesc desc) noexcept {
        // RGBA8 and D32 are the only admitted formats. Native alignment is reported separately.
        return std::uint64_t{desc.width} * desc.height * 4;
    }
    static constexpr std::size_t capacity = 12;
    static constexpr std::uint64_t byte_limit = 64ULL * 1024 * 1024;
    std::array<gfx::TexturePtr, capacity> entries{};
    std::size_t count{};
    std::uint64_t bytes{};
};

struct CompositionTargets {
    std::uint32_t width{}, height{};
    std::array<gfx::TexturePtr, 3> planes;
};

struct TextureUpload { gfx::TexturePtr texture; gfx::BufferPtr upload; std::uint64_t bytes{}; };

TextureUpload uploadTexture(gfx::Device& device, gfx::CommandList& commands, UploadBufferPool::Batch& uploads,
                            TextureView source, gfx::TexturePtr texture = {}) {
    if (!texture) texture = checked(device.createTexture({source.width, source.height, gfx::Format::RGBA8UNorm}), "Create sampled texture");
    const auto footprint = checkedFootprint(*texture, source.width, source.height);
    std::vector<std::byte> rows(static_cast<std::size_t>(footprint.size));
    for (std::size_t row = 0; row < source.height; ++row)
        std::memcpy(rows.data() + row * footprint.rowPitch, source.bytes.data() + row * source.row_stride_bytes,
                    footprint.rowBytes);
    auto upload = uploads.stage(rows);
    checked(commands.transition(texture, gfx::ResourceState::CopyDestination), "Transition texture to copy destination");
    checked(commands.copyBufferToTexture(upload, texture), "Upload RGBA8 texture");
    checked(commands.transition(texture, gfx::ResourceState::ShaderRead), "Transition texture to shader read");
    return {std::move(texture), std::move(upload), footprint.size};
}

void drawBatch(gfx::CommandList& commands, const DrawBatch& batch, PixelRect& active_scissor, FrameStatistics& statistics) {
    // A new pass begins with the full target scissor on the pinned D3D12 route.
    if (batch.clip != active_scissor) {
        const auto [left, top, right, bottom] = batch.clip;
        checked(commands.setScissor(left, top, right - left, bottom - top), "Set display-list scissor");
        active_scissor = batch.clip;
        ++statistics.scissor_calls;
    }
    checked(commands.drawIndexed(batch.index_count, 1, batch.first_index), "Draw ordered display-list batch");
    ++statistics.draw_calls;
}

void drawGeometry(gfx::CommandList& commands, std::uint32_t index_count, std::span<const DrawBatch> batches,
                  PixelRect active_scissor, FrameStatistics& statistics) {
    if (batches.empty()) {
        checked(commands.drawIndexed(index_count), "Draw indexed geometry");
        ++statistics.draw_calls;
        return;
    }
    for (const auto& batch : batches) drawBatch(commands, batch, active_scissor, statistics);
}

Error coreError(core::ErrorCode error) {
    if (error == core::ErrorCode::out_of_memory) return {ErrorCode::out_of_memory, {}};
    if (error == core::ErrorCode::limit_exceeded) return {ErrorCode::limit_exceeded, "Display recording exceeds Core limits"};
    return {ErrorCode::invalid_argument, "Core rejected the display commands"};
}

void validateGpuTarget(OffscreenTarget target) {
    checked(gfx::validateTextureDescription({target.width, target.height, gfx::Format::RGBA8UNorm, true}),
            "Validate RGBA8 target");
}

void validateDpi(const DisplayListOptions& options) {
    if (!std::isfinite(options.dpi_scale) || options.dpi_scale <= 0.0)
        throw SdkFailure{{ErrorCode::invalid_argument, "DPI scale must be finite and positive"}};
}

template<class Description>
bool simpleTexture(const Description& desc) noexcept {
    // The older verified SDK exposes only single-sample 2D textures. Newer
    // SDKs also expose dimensions/subresources; reject unsupported views.
    if constexpr (requires { desc.dimension; desc.depth; desc.mipLevels; desc.arrayLayers; desc.sampleCount; }) {
        using Dimension = decltype(desc.dimension);
        return desc.dimension == Dimension::Texture2D && desc.depth == 1 && desc.mipLevels == 1 &&
            desc.arrayLayers == 1 && desc.sampleCount == 1;
    }
    return true;
}

gfx::TextureDesc validateExternalTexture(const gfx::TexturePtr& texture, bool target, bool surface = false) {
    if (!texture || !texture.use_count())
        throw SdkFailure{{ErrorCode::invalid_argument, "External texture requires a strong reference"}};
    const auto desc = texture->description();
    checked(gfx::validateTextureDescription(desc), "Validate external texture description");
    const bool native_color = desc.format == gfx::Format::RGBA8UNorm || (surface && desc.format == gfx::Format::BGRA8UNorm);
    if (!native_color || desc.depthStencil || !simpleTexture(desc) || (target && !desc.renderTarget))
        throw SdkFailure{{ErrorCode::unsupported_target, "External images/targets require single-sample RGBA8 2D textures (BGRA8 only for borrowed swapchain buffers)"}};
    return desc;
}

bool validFinalState(gfx::ResourceState state) noexcept {
    return state == gfx::ResourceState::ShaderRead || state == gfx::ResourceState::RenderTarget ||
        state == gfx::ResourceState::CopySource || state == gfx::ResourceState::Common;
}

void verifyDevice(gfx::Device& device, const AdapterInfo& adapter) {
    const auto& caps = device.caps();
    const gfx::AdapterId exact{sdkBackend(adapter.id.backend), adapter.id.value};
    if (caps.backend != exact.backend || caps.adapterId != exact ||
        caps.softwareAdapter != (adapter.kind == AdapterClass::software))
        throw SdkFailure{{ErrorCode::backend_failure, "SDK returned a different adapter than requested"}};
    if (!caps.vertexInput || !caps.indexedDrawing)
        throw SdkFailure{{ErrorCode::unsupported_capability, "The device lacks indexed vertex input"}};
    // The SDK has no format query, so probe the color target before publishing support.
    (void)checked(device.createTexture({1, 1, gfx::Format::RGBA8UNorm, true}), "Probe RGBA8 offscreen color target");
}

Capabilities capabilitiesFor(const gfx::DeviceCaps& caps, const Pipelines& pipelines, const Options& options) noexcept {
    const bool modern_rhi = bool(pipelines.modern_rhi_rect);
    const bool gpu_copy = caps.backend == gfx::Backend::D3D12 || caps.backend == gfx::Backend::Vulkan || caps.backend == gfx::Backend::Metal;
    const bool stencil_clip = bool(pipelines.stencil_mask && pipelines.stencil_clipped_rect);
    const bool gpu_material = bool(pipelines.material_surface);
    return {true, true, true, bool(pipelines.textured), bool(pipelines.resolve), bool(pipelines.glyphs),
            caps.swapChain, caps.deviceRecovery, options.enable_device_loss_testing && caps.deviceLossInjection,
            bool(pipelines.viewport), caps.timestampQueries, bool(pipelines.viewport) && caps.depthAttachment,
            false, false, false, modern_rhi, modern_rhi, gpu_copy, stencil_clip, options.allow_concurrent_resource_creation,
            gpu_material};
}
} // namespace

HostSubmission::HostSubmission(gfx::CommandQueue& queue, gfx::CommandList& commands, std::string_view operation) noexcept
    : queue_(queue), commands_(commands), operation_(operation), owner_(std::this_thread::get_id()) {}

Result<gfx::Fence> HostSubmission::submit() noexcept {
    if (owner_ != std::this_thread::get_id())
        return std::unexpected(Error{ErrorCode::wrong_thread, {}});
    if (result_)
        return std::unexpected(Error{ErrorCode::invalid_state, {}});
    try {
        auto result = queue_.submit(commands_);
        if (result) result_.emplace(*result);
        else result_.emplace(std::unexpected(sdkError(operation_, result.error())));
    } catch (const std::bad_alloc&) {
        result_.emplace(std::unexpected(Error{ErrorCode::out_of_memory, {}}));
    } catch (const std::length_error&) {
        result_.emplace(std::unexpected(Error{ErrorCode::limit_exceeded, {}}));
    } catch (...) {
        result_.emplace(std::unexpected(Error{ErrorCode::backend_failure, {}}));
    }
    if (*result_) return **result_;
    // Keep the full diagnostic for the renderer without copying an allocating
    // error string into the host's noexcept callback.
    const auto& error = result_->error();
    return std::unexpected(Error{error.code, {}, error.native_code});
}

struct ViewportImage::State {
    std::uint64_t owner, generation;
    gfx::TexturePtr texture;
    bool opaque{};
};

Result<std::vector<AdapterInfo>> enumerateAdapters(Backend backend) {
    try {
        if (!validBackend(backend)) return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid backend"});
        if (!productBackend(backend) || !gfx::backendCompiled(sdkBackend(backend)))
            return std::unexpected(Error{ErrorCode::unsupported_backend, "The requested product GPU backend is unavailable"});
        auto listed = checked(gfx::enumerateAdapters(sdkBackend(backend)), "Enumerate graphics adapters");
        std::vector<AdapterInfo> result(std::size_t{0});
        result.reserve(listed.size());
        for (auto& adapter : listed) {
            result.push_back({{backend, adapter.id.value}, std::move(adapter.name),
                adapter.softwareAdapter ? AdapterClass::software : AdapterClass::hardware});
        }
        return result;
    } catch (SdkFailure& failure) {
        return std::unexpected(std::move(failure.error));
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::out_of_memory, {}});
    }
}

struct Renderer::Impl {
    explicit Impl(Options options)
        : options(options), selection{Route::mock, {}, {}, {}, std::string(gfx::buildFingerprint())} {}

    void requireDevice() const {
        if (owner != std::this_thread::get_id())
            throw SdkFailure{{ErrorCode::wrong_thread, "Use native renderer resources on the creating thread"}};
        if (in_host_submission)
            throw SdkFailure{{ErrorCode::invalid_state, "Cannot reenter the renderer during host submission"}};
        if (!device)
            throw SdkFailure{{ErrorCode::unsupported_capability, "The renderer has no GPU device"}};
    }

    detail::GlyphAtlas* activeAtlas() const noexcept {
        return selection.capabilities.display_list_text ? glyph_atlas.get() : nullptr;
    }

    gfx::TexturePtr viewportTexture(const DisplayListOptions& display) const {
        if (!display.viewport) return {};
        const auto& image = display.viewport->image.state_;
        if (!image)
            throw SdkFailure{{ErrorCode::invalid_argument, "Empty viewport image"}};
        if (image->owner != renderer_id)
            throw SdkFailure{{ErrorCode::wrong_device, "Viewport image belongs to another renderer"}};
        if (image->generation != device_generation)
            throw SdkFailure{{ErrorCode::stale_viewport, "Viewport image belongs to a retired device generation"}};
        return image->texture;
    }

    const RegisteredImage& imageTexture(core::ImageHandle image) const {
        if (!image)
            throw SdkFailure{{ErrorCode::invalid_argument, "Empty image handle"}};
        if (image.owner != renderer_id)
            throw SdkFailure{{ErrorCode::wrong_device, "Image belongs to another renderer"}};
        if (image.generation != device_generation)
            throw SdkFailure{{ErrorCode::stale_image, "Image belongs to a retired device generation"}};
        const auto found = image_registry.find(image.value);
        if (found == image_registry.end())
            throw SdkFailure{{ErrorCode::stale_image, "Image is no longer registered"}};
        return found->second;
    }

    ImageTextures resolveImages(const core::DisplayList& list) const {
        ImageTextures images;
        if (!list.containsImages()) return images;
        for (const auto& command : list.commands()) {
            if (const auto* image = std::get_if<core::DrawImage>(&command)) {
                // Resolve every command before any GPU resource allocation or cache mutation.
                const auto& texture = imageTexture(image->image);
                images.try_emplace(image->image.value, texture);
            }
        }
        return images;
    }

    gfx::TexturePtr allocateViewportTexture(gfx::TextureDesc description, const char* operation) {
        if (options.reuse_viewport_textures) return viewport_cache.acquire(*device, description, operation);
        return checked(device->createTexture(description), operation);
    }

    std::array<gfx::TexturePtr, 3> compositionTargets(OffscreenTarget target, FrameStatistics& statistics) {
        if (options.reuse_composition_targets && composition_cache && composition_cache->width == target.width &&
            composition_cache->height == target.height) {
            statistics.composition_targets_reused = 3;
            // The previous resolve precedes the next clear on our single queue. No image or
            // frame ticket exposes these private targets, so no CPU fence wait is needed.
            return composition_cache->planes;
        }
        const gfx::TextureDesc plane{target.width, target.height, gfx::Format::RGBA16Float, true};
        std::array planes{
            checked(device->createTexture(plane), "Create premultiplied color target"),
            checked(device->createTexture(plane), "Create opacity target"),
            checked(device->createTexture(plane), "Create transmittance target")};
        statistics.composition_targets_created = 3;
        // Allocate a complete set before changing the retained extent. The existing SDK
        // submission batches keep retired native resources alive until their fences finish.
        constexpr std::uint64_t nominal_limit = 64ULL * 1024 * 1024;
        const auto nominal_bytes = std::uint64_t{target.width} * target.height * 3 * 8;
        if (options.reuse_composition_targets && nominal_bytes <= nominal_limit)
            composition_cache = CompositionTargets{target.width, target.height, planes};
        return planes;
    }

    AttachedSurface& findSurface(std::uint64_t surface_owner, std::uint64_t id, bool require_ready) {
        requireDevice();
        if (!id)
            throw SdkFailure{{ErrorCode::invalid_argument, "Empty surface handle"}};
        if (surface_owner != renderer_id)
            throw SdkFailure{{ErrorCode::wrong_device, "Surface handle belongs to another renderer"}};
        const auto it = surfaces.find(id);
        if (it == surfaces.end())
            throw SdkFailure{{ErrorCode::stale_surface, "Surface handle was already destroyed or invalidated"}};
        if (require_ready && (it->second.suspended || !it->second.swapchain))
            throw SdkFailure{{ErrorCode::invalid_state, "A ready swapchain is required"}};
        return it->second;
    }

    const AttachedSurface& findSurface(std::uint64_t surface_owner, std::uint64_t id) const {
        requireDevice();
        if (!id)
            throw SdkFailure{{ErrorCode::invalid_argument, "Empty surface handle"}};
        if (surface_owner != renderer_id)
            throw SdkFailure{{ErrorCode::wrong_device, "Surface handle belongs to another renderer"}};
        const auto it = surfaces.find(id);
        if (it == surfaces.end())
            throw SdkFailure{{ErrorCode::stale_surface, "Surface handle was already destroyed or invalidated"}};
        return it->second;
    }

    AttachedSurface& requireLegacySurface(bool require_ready = true) {
        requireDevice();
        if (!legacy_surface_id)
            throw SdkFailure{{ErrorCode::invalid_state, require_ready ? "A ready swapchain is required" : "No surface is attached"}};
        const auto it = surfaces.find(legacy_surface_id);
        if (it == surfaces.end())
            throw SdkFailure{{ErrorCode::invalid_state, "A ready swapchain is required"}};
        if (require_ready && (it->second.suspended || !it->second.swapchain))
            throw SdkFailure{{ErrorCode::invalid_state, "A ready swapchain is required"}};
        return it->second;
    }

    static OffscreenTarget surfaceTarget(const AttachedSurface& target_surface, RenderColor clear) noexcept {
        return {target_surface.description.width, target_surface.description.height, Format::rgba8_unorm, clear};
    }

    static void validateDpiValue(double dpi_scale) {
        if (!std::isfinite(dpi_scale) || dpi_scale <= 0.0)
            throw SdkFailure{{ErrorCode::invalid_argument, "DPI scale must be finite and positive"}};
    }

    std::optional<OffscreenImage> cachedImage(const core::DisplayList& list, OffscreenTarget target, double dpi_scale) {
        // Scene revisions describe publication, so different paint can share a revision.
        if (!cached_frame || cached_frame->target != target || cached_frame->dpi_scale != dpi_scale ||
            !std::ranges::equal(cached_frame->commands, list.commands())) return std::nullopt;
        checked(device->checkStatus(), "Check graphics device before reusing the frame");
        OffscreenImage image{list.treeRevision(), target.width, target.height, cached_frame->pixels, {}, {}};
        image.statistics.offscreen_cache_hit = true;
        if (options.validation)
            image.validation_errors = checked(device->validationErrorCount(), "Read SDK validation count");
        return image;
    }

    void rememberImage(const core::DisplayList& list, OffscreenTarget target, double dpi_scale, const OffscreenImage& image) noexcept {
        constexpr std::size_t max_cached_pixels = 1024 * 1024;
        constexpr std::size_t max_cached_commands = 4096;
        std::size_t text_budget = 128 * 1024;
        const auto commands = list.commands();
        if (image.pixels.size() > max_cached_pixels || commands.size() > max_cached_commands) return;
        for (const auto& command : commands) {
            if (const auto* text = std::get_if<core::DrawText>(&command)) {
                if (text->utf8.size() > text_budget) return;
                text_budget -= text->utf8.size();
            }
        }
        try {
            CachedFrame next{target, dpi_scale, {commands.begin(), commands.end()}, image.pixels};
            cached_frame = std::move(next);
        } catch (const std::bad_alloc&) {
            // A cache allocation failure does not invalidate a completed frame or the previous entry.
        } catch (const std::length_error&) {
        }
    }

    std::optional<LayoutRect> geometryViewport(const DisplayListOptions& display) const noexcept {
        return display.viewport ? std::optional{display.viewport->bounds} : std::nullopt;
    }

    const DisplayGeometry* findGeometry(const core::DisplayList& list, OffscreenTarget target, const DisplayListOptions& display) noexcept {
        if (!options.reuse_prepared_geometry || list.containsImages()) return nullptr;
        const auto revision = glyph_atlas ? glyph_atlas->revision() : 0;
        for (std::size_t index = 0; index < geometry_cache.size(); ++index) {
            const auto& entry = geometry_cache[index];
            if (!entry || entry->target != target || entry->dpi_scale != display.dpi_scale || entry->atlas_revision != revision ||
                entry->viewport_bounds != geometryViewport(display) || !std::ranges::equal(entry->commands, list.commands())) continue;
            next_geometry_slot = 1 - index;
            return &entry->geometry;
        }
        return nullptr;
    }

    const DisplayGeometry* rememberGeometry(const core::DisplayList& list, OffscreenTarget target, const DisplayListOptions& display,
                                            DisplayGeometry& geometry) noexcept {
        if (!options.reuse_prepared_geometry || list.containsImages() || list.commands().size() > 4096) return &geometry;
        constexpr std::size_t entry_limit = 2 * 1024 * 1024;
        std::size_t remaining = entry_limit;
        const auto charge = [&](std::size_t count, std::size_t stride) {
            if (count > remaining / stride) return false;
            remaining -= count * stride;
            return true;
        };
        if (!charge(geometry.vertices.capacity(), sizeof(GeometryVertex)) || !charge(geometry.indices.capacity(), sizeof(std::uint32_t)) ||
            !charge(geometry.batches.capacity(), sizeof(DrawBatch)) || !charge(list.commands().size(), sizeof(core::RenderCommand))) return &geometry;
        for (const auto& command : list.commands())
            if (const auto* text = std::get_if<core::DrawText>(&command); text && !charge(text->utf8.size(), 1)) return &geometry;
        try {
            const auto index = next_geometry_slot;
            auto& entry = geometry_cache[index];
            PreparedGeometry next{target, display.dpi_scale, geometryViewport(display), glyph_atlas ? glyph_atlas->revision() : 0,
                {list.commands().begin(), list.commands().end()}, std::move(geometry), entry_limit - remaining};
            entry.emplace(std::move(next));
            next_geometry_slot = 1 - index;
            return &entry->geometry;
        } catch (const std::bad_alloc&) {
        } catch (const std::length_error&) {
        }
        return &geometry;
    }

    void clearGeometry() noexcept { geometry_cache = {}; next_geometry_slot = 0; }

    Result<void> prepareDevice(gfx::Device& candidate, AdapterInfo adapter, DeviceOwnership ownership) {
        const auto& caps = candidate.caps();
        verifyDevice(candidate, adapter);
        if (options.enable_device_loss_testing && !caps.deviceLossInjection)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "The device lacks opt-in removal testing"});
        std::unique_ptr<detail::GlyphAtlas> candidate_atlas;
        if (caps.bindingLayouts && caps.multipleRenderTargets) {
            auto created = detail::GlyphAtlas::create();
            if (created) candidate_atlas = std::move(*created);
            else if (created.error().code != ErrorCode::unsupported_capability)
                return std::unexpected(std::move(created.error()));
        }
        auto candidate_pipelines = createPipelines(candidate, caps, bool(candidate_atlas));
        auto capabilities = capabilitiesFor(caps, candidate_pipelines, options);
#ifndef _WIN32
        // Owned surface creation currently accepts only Win32 handles. External
        // acquired buffers remain available through the SDK's native host.
        capabilities.surface_frames = false;
#endif
        if (ownership == DeviceOwnership::host) {
            // Do not create, present, resize or recover host-owned surfaces/devices.
            capabilities.surface_frames = false;
            capabilities.device_recovery = false;
            capabilities.device_loss_testing = false;
            capabilities.gpu_pass_timing = false;
            capabilities.external_images = bool(candidate_pipelines.viewport);
            capabilities.external_render_target = capabilities.rgba8_offscreen;
            capabilities.external_surface_frames = caps.swapChain;
        }
        selection.adapter = std::move(adapter);
        selection.capabilities = capabilities;
        selection.route = caps.backend == gfx::Backend::Vulkan ? Route::vulkan
                        : (caps.backend == gfx::Backend::Metal ? Route::metal : Route::d3d12);
        selection.device_ownership = ownership;
        pipelines = std::move(candidate_pipelines);
        glyph_atlas = std::move(candidate_atlas);
        return {};
    }

    Result<void> select() {
        auto listed = enumerateAdapters(options.backend);
        if (!listed) return std::unexpected(std::move(listed.error()));
        const auto adapter = std::ranges::find_if(*listed, [&](const AdapterInfo& item) {
            return item.kind == options.adapter_class && (!options.exact_adapter || item.id == *options.exact_adapter);
        });
        if (adapter == listed->end())
            return std::unexpected(Error{ErrorCode::adapter_not_found, "Requested adapter identity or class was not enumerated"});

        const auto software = adapter->kind == AdapterClass::software;
        const gfx::AdapterId exact{sdkBackend(adapter->id.backend), adapter->id.value};
        gfx::DeviceDesc desc;
        desc.backend = exact.backend;
        desc.softwareAdapter = software;
        desc.validation = options.validation;
        desc.adapter = exact;
        desc.enableDeviceLossTesting = options.enable_device_loss_testing;
        desc.allowConcurrentResourceCreation = options.allow_concurrent_resource_creation;
        try {
            auto candidate = checked(gfx::createDevice(desc), "Create exact graphics device");
            auto prepared = prepareDevice(*candidate, std::move(*adapter), DeviceOwnership::renderer);
            if (!prepared) return prepared;
            owned_device = std::move(candidate);
            device = owned_device.get();
            return {};
        } catch (SdkFailure& failure) {
            return std::unexpected(std::move(failure.error));
        }
    }

    Result<void> selectExternal(ExternalDeviceContext context) {
        auto& candidate = *context.device;
        // The SDK owns device thread affinity; check before accessing queue/caps
        // or allocating any UI native resources.
        checked(candidate.checkStatus(), "Validate external GraphicsSDK device");
        if (&candidate.queue() != context.queue)
            return std::unexpected(Error{ErrorCode::wrong_device, "External queue does not belong to the supplied device"});
        const auto& caps = candidate.caps();
        const auto requested = sdkBackend(options.backend);
        if (caps.backend != requested || caps.adapterId.backend != requested)
            return std::unexpected(Error{ErrorCode::wrong_device, "External device backend does not match the requested renderer"});
        const auto kind = caps.softwareAdapter ? AdapterClass::software : AdapterClass::hardware;
        const AdapterId identity{options.backend, caps.adapterId.value};
        if (kind != options.adapter_class || (options.exact_adapter && *options.exact_adapter != identity))
            return std::unexpected(Error{ErrorCode::wrong_device, "External device does not match the requested adapter"});
        if (options.validation)
            (void)checked(candidate.validationErrorCount(), "External device validation must be enabled by its host");

        auto prepared = prepareDevice(candidate, {identity, caps.adapterName, kind}, DeviceOwnership::host);
        if (!prepared) return prepared;
        external_device = std::move(context.device);
        device = external_device.get();
        host_submit = context.submit;
        host_submit_data = std::move(context.user_data);
        selection.submission_owner = context.submission_owner;
        return {};
    }

    gfx::Fence submitCommands(gfx::CommandList& commands, std::string_view operation) {
        if (!host_submit)
            return checked(device->queue().submit(commands), operation);
        HostSubmission request(device->queue(), commands, operation);
        in_host_submission = true;
        host_submit(host_submit_data.get(), request);
        in_host_submission = false;
        if (!request.result_)
            throw SdkFailure{{ErrorCode::submission_declined, "Host declined the UI command submission"}};
        if (!*request.result_) throw SdkFailure{std::move(request.result_->error())};
        return **request.result_;
    }

    PendingFrame recordFrame(GeometryView geometry, OffscreenTarget target, std::uint64_t revision,
                             const FrameRecording& recording = {}, ProfiledPresentReceipt* profile = nullptr) {
        auto stage = profile ? Clock::now() : Clock::time_point{};
        checked(device->checkStatus(), "Check graphics device");
        if (options.reuse_command_lists) command_cache.prepareCompleted(*device);
        const bool renders_surface = bool(recording.backbuffer);
        const bool reads_pixels = recording.output == FrameOutput::readback;
        const bool source_over = recording.source_over, uses_glyphs = recording.uses_glyphs;
        const gfx::TextureDesc color_description{target.width, target.height, gfx::Format::RGBA8UNorm, true};
        auto color = recording.external_target ? recording.external_target : recording.backbuffer;
        if (!color) {
            color = recording.output == FrameOutput::viewport
                ? allocateViewportTexture(color_description, "Create viewport color target")
                : checked(device->createTexture(color_description), "Create offscreen color target");
        }
        gfx::TextureFootprint footprint{};
        gfx::BufferPtr readback;
        if (reads_pixels) {
            footprint = checkedFootprint(*color, target.width, target.height);
            readback = checked(device->createBuffer({footprint.size, gfx::Memory::Readback}), "Create readback buffer");
        }
        auto lease = command_cache.acquire(*device, options.reuse_command_lists);
        auto& commands = lease.commands;
        const bool bgra_surface = recording.borrowed_surface && color->description().format == gfx::Format::BGRA8UNorm;
        if (recording.borrowed_surface) {
            // Present is only valid for a current SDK backbuffer. The SDK
            // checks owner and acquisition/version again when submitting.
            checked(commands->transition(color, gfx::ResourceState::Present), "Validate borrowed swapchain buffer");
            if (bgra_surface && !bgra_surface_pipelines)
                bgra_surface_pipelines = createBgraSurfacePipelines(*device, pipelines);
        }
        if (recording.external_target) {
            // An ordinary texture must be sampleable. Reject foreign resources
            // and swapchain buffers before any UI upload/submit.
            checked(commands->transition(color, gfx::ResourceState::ShaderRead), "Validate external render target ownership");
        }
        if (recording.images) {
            std::unordered_set<std::uint64_t> transitioned;
            for (const auto& batch : recording.batches) {
                if (batch.image_id && transitioned.insert(batch.image_id).second) {
                    const auto& image = recording.images->at(batch.image_id);
                    checked(commands->transition(image.texture, gfx::ResourceState::ShaderRead), "Transition external image for sampling");
                    if (image.extent)
                        checked(commands->transition(image.extent, gfx::ResourceState::ConstantBuffer), "Transition image extent metadata");
                }
            }
        }
        if (profile) {
            const auto now = Clock::now();
            profile->record_cpu_ms = milliseconds(now - stage);
            stage = now;
        }
        FrameStatistics statistics;
        statistics.clipped_glyph_quads = recording.clipped_glyph_quads;
        statistics.prepared_geometry_reused = recording.prepared_geometry_reused;
        UploadBufferPool::Batch uploads(upload_pool, *device, options.reuse_upload_buffers);
        gfx::BufferPtr vertices, indices;
        if (!geometry.indices.empty()) {
            vertices = uploads.stage(std::as_bytes(geometry.vertices));
            indices = uploads.stage(std::as_bytes(geometry.indices));
            checked(commands->transition(vertices, gfx::ResourceState::VertexBuffer), "Transition geometry vertices");
            checked(commands->transition(indices, gfx::ResourceState::IndexBuffer), "Transition geometry indices");
            statistics.geometry_upload_bytes = std::uint64_t(geometry.vertices.size_bytes()) + geometry.indices.size_bytes();
        }
        TextureUpload sampled;
        if (geometry.texture) sampled = uploadTexture(*device, *commands, uploads, *geometry.texture);
        TextureUpload updated_atlas;
        if (uses_glyphs && uploaded_atlas_revision != glyph_atlas->revision())
            updated_atlas = uploadTexture(*device, *commands, uploads, glyph_atlas->texture());
        statistics.texture_upload_bytes = sampled.bytes + updated_atlas.bytes;
        statistics.glyph_atlas_reused = uses_glyphs && !updated_atlas.texture;
        if (profile) {
            const auto now = Clock::now();
            profile->upload_cpu_ms = milliseconds(now - stage);
            stage = now;
        }
        if (recording.measure_gpu)
            checked(commands->writeTimestamp(0), "Timestamp before rendering");
        const auto clear = clearColor(target.clear);
        gfx::TexturePtr accumulated_color, accumulated_opacity, squared_transmittance;
        if (source_over) {
            auto planes = compositionTargets(target, statistics);
            accumulated_color = std::move(planes[0]);
            accumulated_opacity = std::move(planes[1]);
            squared_transmittance = std::move(planes[2]);
            checked(commands->transition(accumulated_color, gfx::ResourceState::RenderTarget), "Transition premultiplied color");
            checked(commands->transition(accumulated_opacity, gfx::ResourceState::RenderTarget), "Transition opacity");
            checked(commands->transition(squared_transmittance, gfx::ResourceState::RenderTarget), "Transition transmittance");
            const gfx::Color premultiplied_clear{clear.r * clear.a, clear.g * clear.a, clear.b * clear.a, 0};
            const gfx::Color opacity_clear{clear.a, 0, 0, 0};
            // Squaring the transmission makes each decrement larger and halves its relative error on resolve.
            const auto transmission = 1.0f - clear.a;
            const gfx::Color transmission_clear{transmission * transmission, 0, 0, 0};
            const gfx::RenderPassDesc pass{{{accumulated_color, gfx::LoadOp::Clear, premultiplied_clear},
                                           {accumulated_opacity, gfx::LoadOp::Clear, opacity_clear},
                                           {squared_transmittance, gfx::LoadOp::Clear, transmission_clear}}, {}};
            checked(commands->beginRenderPass(pass), "Begin source-over accumulation");
        } else {
            checked(commands->transition(color, gfx::ResourceState::RenderTarget), "Transition offscreen color target");
            checked(commands->beginRenderPass(color, clear), "Begin geometry render pass");
        }
        if (indices) {
            const auto& solid = bgra_surface ? bgra_surface_pipelines->solid : pipelines.solid;
            const auto& opaque_viewport = bgra_surface ? bgra_surface_pipelines->opaque_viewport : pipelines.opaque_viewport;
            const auto& geometry_pipeline = recording.direct_viewport ? opaque_viewport :
                (sampled.texture ? pipelines.textured : solid);
            const auto& text_pipeline = uses_glyphs ? pipelines.glyphs : pipelines.accumulate;
            const auto& composition_pipeline = recording.viewport ? pipelines.viewport : text_pipeline;
            const auto& pipeline = source_over ? composition_pipeline : geometry_pipeline;
            const auto& atlas = updated_atlas.texture ? updated_atlas.texture : glyph_texture;
            const auto bindGeometry = [&](const gfx::PipelinePtr& current) {
                checked(commands->setPipeline(current), "Set geometry pipeline");
                checked(commands->bindVertexBuffer(0, vertices, sizeof(GeometryVertex)), "Bind geometry vertices");
                checked(commands->bindIndexBuffer(indices, gfx::IndexFormat::UInt32), "Bind geometry indices");
            };
            const auto bindNormal = [&] {
                bindGeometry(pipeline);
                if (sampled.texture)
                    checked(commands->bindResources({{{0, 0, sampled.texture}}, {}}), "Bind uploaded texture");
                if (recording.direct_viewport) {
                    checked(commands->bindResources({{{0, 0, recording.viewport}}, {}}), "Bind opaque viewport texture");
                } else if (recording.viewport) {
                    const auto& mask = uses_glyphs ? atlas : recording.viewport;
                    checked(commands->bindResources(textureBindings(device->caps().backend, {recording.viewport, mask})), "Bind viewport and glyph sources");
                } else if (uses_glyphs) {
                    checked(commands->bindResources({{{0, 0, atlas}}, {}}), "Bind glyph atlas");
                }
            };
            if (!recording.images) {
                bindNormal();
                drawGeometry(*commands, static_cast<std::uint32_t>(geometry.indices.size()), recording.batches,
                             {0, 0, target.width, target.height}, statistics);
            } else {
                PixelRect scissor{0, 0, target.width, target.height};
                std::optional<std::uint64_t> active_image;
                for (const auto& batch : recording.batches) {
                    if (active_image != batch.image_id) {
                        active_image = batch.image_id;
                        if (batch.image_id) {
                            const auto& image = recording.images->at(batch.image_id);
                            bindGeometry(pipelines.image);
                            gfx::ResourceBindings bindings{{{0, 0, image.texture}}, {}};
                            if (image.extent) bindings.constants.push_back({1, 0, image.extent, 0, 256});
                            checked(commands->bindResources(bindings), "Bind external image");
                        } else {
                            bindNormal();
                        }
                    }
                    drawBatch(*commands, batch, scissor, statistics);
                }
            }
        }
        checked(commands->endRenderPass(), "End geometry render pass");
        if (source_over) {
            checked(commands->transition(accumulated_color, gfx::ResourceState::ShaderRead), "Read premultiplied color");
            checked(commands->transition(accumulated_opacity, gfx::ResourceState::ShaderRead), "Read opacity");
            checked(commands->transition(squared_transmittance, gfx::ResourceState::ShaderRead), "Read transmittance");
            checked(commands->transition(color, gfx::ResourceState::RenderTarget), "Transition final RGBA8 target");
            checked(commands->beginRenderPass(color, clear), "Begin straight RGBA resolve");
            checked(commands->setPipeline(bgra_surface ? bgra_surface_pipelines->resolve : pipelines.resolve), "Set straight color resolve pipeline");
            checked(commands->bindVertexBuffer(0, vertices, sizeof(GeometryVertex)), "Bind resolve triangle");
            checked(commands->bindResources(textureBindings(device->caps().backend, {accumulated_color, accumulated_opacity, squared_transmittance})),
                    "Bind composition targets");
            const auto first_vertex = static_cast<std::uint32_t>(geometry.vertices.size() - 3);
            checked(commands->draw(3, 1, first_vertex), "Resolve straight RGBA8 pixels");
            ++statistics.draw_calls;
            checked(commands->endRenderPass(), "End straight RGBA resolve");
        }
        if (recording.measure_gpu) {
            checked(commands->writeTimestamp(1), "Timestamp after rendering");
            checked(commands->resolveTimestamps(), "Resolve render timestamps");
        }
        if (reads_pixels) {
            checked(commands->transition(color, gfx::ResourceState::CopySource), "Transition color target for readback");
            checked(commands->copyTextureToBuffer(color, readback), "Copy offscreen pixels");
        }
        if (renders_surface)
            checked(commands->transition(color, gfx::ResourceState::Present), "Restore current backbuffer to Present state");
        if (recording.output == FrameOutput::viewport)
            checked(commands->transition(color, gfx::ResourceState::ShaderRead), "Publish viewport for sampling on this queue");
        if (recording.external_target)
            checked(commands->transition(color, recording.external_final_state), "Publish external target to its requested state");
        checked(commands->end(), "Close geometry command list");
        if (profile) {
            const auto now = Clock::now();
            profile->record_cpu_ms += milliseconds(now - stage);
            stage = now;
        }
        const auto fence = submitCommands(*commands, "Submit geometry commands");
        uploads.submitted(fence, &statistics);
        command_cache.submitted(lease.reused, &statistics);
        if (profile) profile->submit_cpu_ms = milliseconds(Clock::now() - stage);
        statistics.submissions = 1;
        statistics.readback_bytes = footprint.size;
        // The same queue orders later reads after this upload. The submitted SDK batch retains
        // both staging and old atlas resources through their own fences.
        if (updated_atlas.texture) {
            glyph_texture = std::move(updated_atlas.texture);
            uploaded_atlas_revision = glyph_atlas->revision();
            ++atlas_uploads;
        }
        // Host resize/present owns the borrowed backbuffer lifecycle. A held
        // closed command list can retain its tracker even after GPU completion.
        if (!recording.measure_gpu)
            command_cache.retain(std::move(commands), fence, renders_surface, options.reuse_command_lists && !recording.borrowed_surface);
        return {fence, std::move(readback), footprint, target, revision, 0, statistics, renders_surface,
                recording.measure_gpu ? std::move(commands) : nullptr,
                recording.output == FrameOutput::viewport ? color : nullptr};
    }

    OffscreenImage complete(const PendingFrame& frame, std::chrono::milliseconds timeout = std::chrono::seconds(30)) {
        checked(device->queue().wait(frame.fence, timeout), "Wait for geometry fence");
        const auto& target = frame.target;
        const auto& footprint = frame.footprint;
        const auto bytes = checked(frame.readback->read(0, footprint.size), "Read offscreen pixels");
        if (bytes.size() != footprint.size)
            throw SdkFailure{{ErrorCode::backend_failure, "SDK readback size disagrees with its reported footprint"}};
        OffscreenImage image{frame.revision, target.width, target.height,
            std::vector<RenderColor>(static_cast<std::size_t>(target.width) * target.height), {}, frame.statistics};
        for (std::size_t row = 0; row < target.height; ++row)
            std::memcpy(image.pixels.data() + row * target.width, bytes.data() + row * footprint.rowPitch,
                        footprint.rowBytes);
        if (options.validation)
            image.validation_errors = checked(device->validationErrorCount(), "Read SDK validation count");
        return image;
    }

    PendingFrame recordDisplay(const core::DisplayList& list, OffscreenTarget target, const DisplayListOptions& display,
                               AttachedSurface* target_surface, FrameOutput output = FrameOutput::readback, bool measure_gpu = false,
                               ProfiledPresentReceipt* profile = nullptr, gfx::TexturePtr external_target = {},
                               gfx::ResourceState external_final_state = gfx::ResourceState::ShaderRead,
                               gfx::TexturePtr borrowed_backbuffer = {}) {
        const auto begin = profile ? Clock::now() : Clock::time_point{};
        auto viewport = viewportTexture(display);
        const auto images = resolveImages(list);
        const auto& borrowed_target = external_target ? external_target : borrowed_backbuffer;
        if (borrowed_target && (viewport == borrowed_target ||
            std::ranges::any_of(images, [&](const auto& item) { return item.second.texture == borrowed_target; })))
            throw SdkFailure{{ErrorCode::invalid_argument, "External target aliases an image or viewport source"}};
        std::optional<DisplayGeometry> fresh;
        const auto* geometry = findGeometry(list, target, display);
        const bool geometry_hit = geometry != nullptr;
        if (!geometry) {
            core::MockRenderer reference;
            if (auto replayed = reference.replay(list); !replayed) throw SdkFailure{coreError(replayed.error())};
            auto prepared = prepare(*reference.recording(), target, display, selection.capabilities.display_list_source_over,
                                    activeAtlas(), options.batch_clipped_glyphs);
            if (!prepared) throw SdkFailure{std::move(prepared.error())};
            fresh.emplace(std::move(*prepared));
            geometry = rememberGeometry(list, target, display, *fresh);
        }
        const bool borrowed_surface = bool(borrowed_backbuffer);
        auto backbuffer = std::move(borrowed_backbuffer);
        if (target_surface) {
            checked(device->checkSurfaceSupport(target_surface->native), "Check the host window");
            backbuffer = checked(target_surface->swapchain->acquire(), "Acquire current swapchain buffer");
        }
        if (profile) profile->display_prepare_cpu_ms = milliseconds(Clock::now() - begin);
        // An opaque, standalone viewport over an opaque clear does not need the three
        // accumulation targets. Use the exact same snapped geometry and UV expression as
        // the general path, including clipping and letterbox edges.
        PendingFrame frame = (geometry->uses_viewport && list.commands().empty() && display.dpi_scale == 1. &&
            display.viewport->image.state_->opaque && target.clear.alpha == 255)
            ? recordFrame({std::span(geometry->vertices).first(4), geometry->indices, {}}, target, list.treeRevision(),
                {geometry->batches, false, false, std::move(backbuffer), std::move(viewport), output, measure_gpu, true,
                 geometry->clipped_glyph_quads, geometry_hit, nullptr, std::move(external_target), external_final_state,
                 borrowed_surface}, profile)
            : recordFrame({geometry->vertices, geometry->indices, {}}, target, list.treeRevision(),
                {geometry->batches, geometry->source_over, geometry->uses_glyphs, std::move(backbuffer),
                 geometry->uses_viewport ? std::move(viewport) : nullptr, output, measure_gpu, false,
                 geometry->clipped_glyph_quads, geometry_hit, geometry->uses_images ? &images : nullptr,
                 std::move(external_target), external_final_state, borrowed_surface}, profile);
        if (target_surface) {
            frame.surface = true;
            frame.surface_id = target_surface->id;
        }
        return frame;
    }

    PendingFrame queuePresent(AttachedSurface& target_surface, const core::DisplayList& list, RenderColor clear,
                              const DisplayListOptions& display, bool measure_gpu, ProfiledPresentReceipt* profile = nullptr) {
        validateDpi(display);
        auto frame = recordDisplay(list, surfaceTarget(target_surface, clear), display, &target_surface, FrameOutput::present,
                                   measure_gpu && selection.capabilities.gpu_pass_timing, profile);
        target_surface.presented_fence = frame.fence;
        return frame;
    }

    PendingFrame recordGeometry(GeometryView geometry, OffscreenTarget target, FrameOutput output) {
        if (owner != std::this_thread::get_id())
            throw SdkFailure{{ErrorCode::wrong_thread, "Render on the creating thread"}};
        if (auto valid = validateTarget(target); !valid) throw SdkFailure{std::move(valid.error())};
        if (target.format != Format::rgba8_unorm)
            throw SdkFailure{{ErrorCode::unsupported_target, "The GPU route supports RGBA8 offscreen targets"}};
        validateGpuTarget(target);
        if (auto valid = validateGeometry(geometry, target); !valid) throw SdkFailure{std::move(valid.error())};
        if (!selection.capabilities.indexed_geometry)
            throw SdkFailure{{ErrorCode::unsupported_capability, "Geometry requires an indexed GPU route"}};
        if (geometry.texture && !selection.capabilities.rgba8_texture_upload)
            throw SdkFailure{{ErrorCode::unsupported_capability, "The device lacks RGBA8 texture bindings"}};

        std::vector<GeometryVertex> vertices(geometry.vertices.begin(), geometry.vertices.end());
        for (auto& vertex : vertices) {
            const auto [x, y] = clipPosition(vertex.x, vertex.y, target);
            vertex.x = static_cast<float>(x);
            vertex.y = static_cast<float>(y);
        }
        geometry.vertices = vertices;
        FrameRecording recording{};
        recording.output = output;
        return recordFrame(geometry, target, 0, recording);
    }

    Result<std::uint64_t> enqueue(const core::DisplayList& list, OffscreenTarget target, const DisplayListOptions& display,
                                  AttachedSurface* target_surface) {
        if (auto valid = validateTarget(target); !valid) return std::unexpected(std::move(valid.error()));
        validateDpi(display);
        checked(device->checkStatus(), "Check graphics device before queueing the frame");
        const auto slot = std::ranges::find_if(pending, [](const auto& frame) { return !frame; });
        if (slot == pending.end())
            return std::unexpected(Error{ErrorCode::queue_full, "Finish or discard a pending frame before submitting another"});
        if (last_frame_id == core::detail::serial_limit)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "Frame ticket identity exhausted"});

        auto frame = recordDisplay(list, target, display, target_surface);
        frame.id = ++last_frame_id;
        // Slots are allocated with the renderer, so publishing a ticket can't allocate after GPU submit.
        slot->emplace(std::move(frame));
        return last_frame_id;
    }

    std::optional<PendingFrame>& findFrame(std::uint64_t ticket_owner, std::uint64_t generation, std::uint64_t id) {
        validateFrameTicket(ticket_owner, generation, id);
        const auto slot = std::ranges::find_if(pending, [id](const auto& frame) { return frame && frame->id == id; });
        if (slot == pending.end())
            throw SdkFailure{{ErrorCode::stale_frame, "Frame was already consumed, discarded or invalidated"}};
        return *slot;
    }

    void validateFrameTicket(std::uint64_t ticket_owner, std::uint64_t generation, std::uint64_t id) const {
        requireDevice();
        if (!id)
            throw SdkFailure{{ErrorCode::invalid_argument, "Empty frame ticket"}};
        if (ticket_owner != renderer_id)
            throw SdkFailure{{ErrorCode::wrong_device, "Frame ticket belongs to another renderer"}};
        if (generation != device_generation)
            throw SdkFailure{{ErrorCode::stale_frame, "Frame ticket belongs to a retired device generation"}};
    }

    PendingFrame& findSurfaceTiming(std::uint64_t owner, std::uint64_t generation, std::uint64_t id) {
        validateFrameTicket(owner, generation, id);
        if (!surface_timing || surface_timing->id != id)
            throw SdkFailure{{ErrorCode::stale_frame, "Surface timing was already consumed, discarded or invalidated"}};
        return *surface_timing;
    }

    void waitSurfaceFrames(AttachedSurface& target_surface) {
        auto latest = target_surface.presented_fence;
        for (const auto& frame : pending)
            if (frame && frame->surface && frame->surface_id == target_surface.id && frame->fence.value > latest.value)
                latest = frame->fence;
        if (surface_timing && surface_timing->surface_id == target_surface.id && surface_timing->fence.value > latest.value)
            latest = surface_timing->fence;
        if (latest.value)
            checked(device->queue().wait(latest), "Wait for submitted swapchain buffers");
        target_surface.presented_fence = {};
    }

    void cancelSurfaceFrames(std::uint64_t surface_id) noexcept {
        for (auto& frame : pending)
            if (frame && frame->surface && frame->surface_id == surface_id) frame.reset();
        if (surface_timing && surface_timing->surface_id == surface_id)
            surface_timing.reset();
    }

    bool windowAlreadyAttached(void* window, std::uint64_t ignore_id = 0) const noexcept {
        for (const auto& [id, entry] : surfaces)
            if (id != ignore_id && entry.window == window) return true;
        return false;
    }

    std::size_t pendingFramesForSurface(std::uint64_t surface_id) const noexcept {
        std::size_t count = 0;
        for (const auto& frame : pending)
            if (frame && frame->surface && frame->surface_id == surface_id) ++count;
        return count;
    }

    void rebuildLostDevice() {
        if (!selection.capabilities.device_recovery)
            throw SdkFailure{{ErrorCode::unsupported_capability, "The selected GPU device does not support recovery"}};
        if (device_generation == core::detail::serial_limit)
            throw SdkFailure{{ErrorCode::limit_exceeded, "Device generation exhausted"}};
        if (!recovery_candidate) {
            recovery_candidate = checked(device->recover(), "Recover exact GraphicsSDK device");
        } else {
            auto status = recovery_candidate->checkStatus();
            if (!status && status.error().code == gfx::ErrorCode::DeviceLost)
                recovery_candidate = checked(recovery_candidate->recover(), "Recover replacement GraphicsSDK device");
            else
                checked(std::move(status), "Check replacement GraphicsSDK device");
        }
        // SDK recovery is single-use per retired device. Keep its replacement for a UI-level retry
        // if pipeline or host window reconstruction fails before publication.
        auto& candidate = *recovery_candidate;
        verifyDevice(candidate, *selection.adapter);
        auto replacement = createPipelines(candidate, candidate.caps(), bool(glyph_atlas));
        std::unordered_map<std::uint64_t, std::unique_ptr<gfx::SwapChain>> replacement_surfaces;
        replacement_surfaces.reserve(surfaces.size());
        for (const auto& [id, entry] : surfaces) {
            checked(candidate.checkSurfaceSupport(entry.native), "Check host window during recovery");
            if (!entry.suspended && entry.description.width > 0 && entry.description.height > 0) {
                replacement_surfaces.emplace(id, checked(candidate.createSwapChain(entry.native, entry.description),
                                                         "Rebuild swapchain for recovered device"));
            }
        }
        for (auto& frame : pending) frame.reset();
        surface_timing.reset();
        image_registry.clear();
        for (auto& [id, entry] : surfaces) {
            auto it = replacement_surfaces.find(id);
            entry.swapchain = (it != replacement_surfaces.end()) ? std::move(it->second) : nullptr;
            entry.presented_fence = {};
            if (entry.session_generation < core::detail::serial_limit) ++entry.session_generation;
        }
        glyph_texture.reset();
        viewport_cache.clear();
        composition_cache.reset();
        upload_pool.clear();
        command_cache.clear();
        clearGeometry();
        depth_viewport_pipeline.reset();
        bgra_surface_pipelines.reset();
        uploaded_atlas_revision = 0;
        cached_frame.reset();
        selection.capabilities = capabilitiesFor(candidate.caps(), replacement, options);
        pipelines = std::move(replacement);
        owned_device = std::move(recovery_candidate);
        device = owned_device.get();
        ++device_generation;
    }

    void replaceExternal(ExternalDeviceContext context) {
        if (selection.device_ownership != DeviceOwnership::host)
            throw SdkFailure{{ErrorCode::invalid_state, "External context replacement requires a host-owned renderer"}};
        if (!context.device || !context.device.use_count() || !context.queue ||
            (context.submission_owner != SubmissionOwner::host && context.submission_owner != SubmissionOwner::renderer))
            throw SdkFailure{{ErrorCode::invalid_argument, "Invalid external renderer context"}};
        if (context.user_data && !context.user_data.use_count())
            throw SdkFailure{{ErrorCode::invalid_argument, "Callback state requires shared ownership"}};
        if ((context.submission_owner == SubmissionOwner::host && !context.submit) ||
            (context.submission_owner == SubmissionOwner::renderer &&
             (context.submit || context.user_data || context.user_data.use_count())))
            throw SdkFailure{{ErrorCode::invalid_argument, "Submission callback must match the external submission owner"}};
        if (device_generation == core::detail::serial_limit)
            throw SdkFailure{{ErrorCode::limit_exceeded, "Device generation exhausted"}};

        auto& candidate = *context.device;
        checked(candidate.checkStatus(), "Validate replacement external GraphicsSDK device");
        if (&candidate.queue() != context.queue)
            throw SdkFailure{{ErrorCode::wrong_device, "External queue does not belong to the supplied device"}};
        const auto& caps = candidate.caps();
        const auto requested = sdkBackend(options.backend);
        if (caps.backend != requested || caps.adapterId.backend != requested)
            throw SdkFailure{{ErrorCode::wrong_device, "External device backend does not match the requested renderer"}};
        const auto kind = caps.softwareAdapter ? AdapterClass::software : AdapterClass::hardware;
        const AdapterId identity{options.backend, caps.adapterId.value};
        if (kind != options.adapter_class || (options.exact_adapter && *options.exact_adapter != identity))
            throw SdkFailure{{ErrorCode::wrong_device, "External device does not match the requested adapter"}};
        if (options.validation)
            (void)checked(candidate.validationErrorCount(), "External device validation must be enabled by its host");

        verifyDevice(candidate, {identity, caps.adapterName, kind});
        auto replacement = createPipelines(candidate, caps, bool(glyph_atlas));
        auto capabilities = capabilitiesFor(caps, replacement, options);
        capabilities.surface_frames = false;
        capabilities.device_recovery = false;
        capabilities.device_loss_testing = false;
        capabilities.gpu_pass_timing = false;
        capabilities.external_images = bool(replacement.viewport);
        capabilities.external_render_target = capabilities.rgba8_offscreen;
        capabilities.external_surface_frames = caps.swapChain;

        // Publish replacement atomically after all validation and pipeline creation succeed.
        for (auto& frame : pending) frame.reset();
        surface_timing.reset();
        image_registry.clear();
        glyph_texture.reset();
        viewport_cache.clear();
        composition_cache.reset();
        upload_pool.clear();
        command_cache.clear();
        clearGeometry();
        depth_viewport_pipeline.reset();
        bgra_surface_pipelines.reset();
        uploaded_atlas_revision = 0;
        cached_frame.reset();
        selection.adapter = AdapterInfo{identity, caps.adapterName, kind};
        selection.capabilities = capabilities;
        selection.route = caps.backend == gfx::Backend::Vulkan ? Route::vulkan
                        : (caps.backend == gfx::Backend::Metal ? Route::metal : Route::d3d12);
        selection.submission_owner = context.submission_owner;
        pipelines = std::move(replacement);
        external_device = std::move(context.device);
        device = external_device.get();
        host_submit = context.submit;
        host_submit_data = std::move(context.user_data);
        ++device_generation;
    }

    Options options;
    Selection selection;
    std::thread::id owner = std::this_thread::get_id();
    const std::uint64_t renderer_id = core::detail::allocateOwner();
    std::uint64_t device_generation = 1, last_frame_id{}, last_image_id{}, last_surface_id{};
    // Device owners are declared before native resources so they outlive the
    // renderer's lists, cache entries and in-flight ticket wrappers.
    std::unique_ptr<gfx::Device> owned_device;
    std::shared_ptr<gfx::Device> external_device;
    gfx::Device* device{};
    std::unique_ptr<gfx::Device> recovery_candidate;
    HostSubmitCallback host_submit{};
    std::shared_ptr<void> host_submit_data;
    bool in_host_submission{};
    ImageTextures image_registry;
    Pipelines pipelines;
    std::optional<NativeSurfacePipelines> bgra_surface_pipelines;
    gfx::PipelinePtr depth_viewport_pipeline;
    ViewportTextureCache viewport_cache;
    std::optional<CompositionTargets> composition_cache;
    UploadBufferPool upload_pool;
    CommandListCache command_cache;
    std::array<std::optional<PreparedGeometry>, 2> geometry_cache;
    std::size_t next_geometry_slot{};
    std::unique_ptr<detail::GlyphAtlas> glyph_atlas;
    gfx::TexturePtr glyph_texture;
    std::uint64_t uploaded_atlas_revision{}, atlas_uploads{};
    std::optional<CachedFrame> cached_frame;
    std::array<std::optional<PendingFrame>, 4> pending;
    std::optional<PendingFrame> surface_timing;
    std::unordered_map<std::uint64_t, AttachedSurface> surfaces;
    std::uint64_t legacy_surface_id{};
};

Renderer::Renderer(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

Renderer::~Renderer() noexcept {
    if (impl_->owner != std::this_thread::get_id() || impl_->in_host_submission) std::terminate();
}

Result<std::unique_ptr<Renderer>> Renderer::create(Options options) {
    try {
        if (!validOptions(options)) return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid renderer options"});
        if (options.surface != SurfaceKind::offscreen)
            return std::unexpected(Error{ErrorCode::unsupported_target, "Presentation is not implemented by this adapter"});
        auto impl = std::make_unique<Impl>(options);
        if (!impl->renderer_id)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "Renderer identity exhausted"});
        auto selected = impl->select();
        if (!selected) {
            if (!creationFallback(options, selected.error().code)) return std::unexpected(std::move(selected.error()));
            impl->selection.fallback_reason = std::move(selected.error());
        }
        return std::unique_ptr<Renderer>(new Renderer(std::move(impl)));
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::out_of_memory, {}});
    } catch (const std::length_error&) {
        return std::unexpected(Error{ErrorCode::limit_exceeded, {}});
    }
}

Result<std::unique_ptr<Renderer>> Renderer::createExternal(ExternalDeviceContext context, Options options) {
    return adapterOperation<std::unique_ptr<Renderer>>([&]() -> Result<std::unique_ptr<Renderer>> {
        if (!validOptions(options) || !context.device || !context.device.use_count() || !context.queue ||
            (context.submission_owner != SubmissionOwner::host && context.submission_owner != SubmissionOwner::renderer))
            return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid external renderer context or options"});
        // An aliasing shared_ptr can contain a nonnull pointer without owning
        // a control block. Such a handle cannot uphold the context's lifetime.
        if (context.user_data && !context.user_data.use_count())
            return std::unexpected(Error{ErrorCode::invalid_argument, "Callback state requires shared ownership"});
        if ((context.submission_owner == SubmissionOwner::host && !context.submit) ||
            (context.submission_owner == SubmissionOwner::renderer &&
             (context.submit || context.user_data || context.user_data.use_count())))
            return std::unexpected(Error{ErrorCode::invalid_argument, "Submission callback must match the external submission owner"});
        if (!productBackend(options.backend) || !gfx::backendCompiled(sdkBackend(options.backend)))
            return std::unexpected(Error{ErrorCode::unsupported_backend, "The requested external GPU backend is unavailable"});
        if (options.surface != SurfaceKind::offscreen)
            return std::unexpected(Error{ErrorCode::unsupported_target, "External swapchain/target integration is not implemented"});
        if (options.fallback != Fallback::none || options.enable_device_loss_testing)
            return std::unexpected(Error{ErrorCode::invalid_argument, "External rendering cannot use Mock fallback or device removal testing"});
        auto impl = std::make_unique<Impl>(options);
        if (!impl->renderer_id)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "Renderer identity exhausted"});
        auto selected = impl->selectExternal(std::move(context));
        if (!selected) return std::unexpected(std::move(selected.error()));
        return std::unique_ptr<Renderer>(new Renderer(std::move(impl)));
    });
}

const Selection& Renderer::selection() const noexcept { return impl_->selection; }

Result<void> Renderer::registerFont(core::FontId id, std::string_view family) {
    try {
        if (impl_->owner != std::this_thread::get_id())
            return std::unexpected(Error{ErrorCode::wrong_thread, "Register fonts on the creating thread"});
        if (impl_->in_host_submission)
            return std::unexpected(Error{ErrorCode::invalid_state, "Cannot reenter the renderer during host submission"});
        if (!id || family.empty() || family.contains('\0'))
            return std::unexpected(Error{ErrorCode::invalid_argument, "Font ID and family must be nonempty"});
        if (!impl_->glyph_atlas)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "Font registration requires a native glyph provider"});
        auto result = impl_->glyph_atlas->registerFont(id, family);
        if (result) impl_->clearGeometry();
        return result;
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::out_of_memory, {}});
    } catch (const std::length_error&) {
        return std::unexpected(Error{ErrorCode::limit_exceeded, {}});
    }
}

Result<GlyphAtlasStatistics> Renderer::glyphAtlasStatistics() const {
    if (impl_->owner != std::this_thread::get_id())
        return std::unexpected(Error{ErrorCode::wrong_thread, "Inspect the atlas on the creating thread"});
    if (impl_->in_host_submission)
        return std::unexpected(Error{ErrorCode::invalid_state, "Cannot reenter the renderer during host submission"});
    if (!impl_->glyph_atlas)
        return std::unexpected(Error{ErrorCode::unsupported_capability, "The native glyph provider is unavailable"});
    auto stats = impl_->glyph_atlas->statistics();
    stats.texture_uploads = impl_->atlas_uploads;
    return stats;
}

Result<void> Renderer::resetGlyphAtlas() {
    if (impl_->owner != std::this_thread::get_id())
        return std::unexpected(Error{ErrorCode::wrong_thread, "Reset the atlas on the creating thread"});
    if (impl_->in_host_submission)
        return std::unexpected(Error{ErrorCode::invalid_state, "Cannot reenter the renderer during host submission"});
    if (!impl_->glyph_atlas)
        return std::unexpected(Error{ErrorCode::unsupported_capability, "The native glyph provider is unavailable"});
    impl_->glyph_atlas->reset();
    impl_->glyph_texture.reset();
    impl_->uploaded_atlas_revision = 0;
    impl_->cached_frame.reset();
    impl_->clearGeometry();
    return {};
}

Result<RenderOutput> Renderer::render(const core::DisplayList& list, OffscreenTarget target, DisplayListOptions options) {
    try {
        if (impl_->owner != std::this_thread::get_id())
            return std::unexpected(Error{ErrorCode::wrong_thread, "Render on the creating thread"});
        if (impl_->in_host_submission)
            return std::unexpected(Error{ErrorCode::invalid_state, "Cannot reenter the renderer during host submission"});
        if (auto valid = validateTarget(target); !valid) return std::unexpected(std::move(valid.error()));
        validateDpi(options);
        if (options.viewport || (list.containsImages() && impl_->selection.route != Route::mock)) {
            impl_->requireDevice();
            return impl_->complete(impl_->recordDisplay(list, target, options, nullptr));
        }
        if (auto cached = impl_->cachedImage(list, target, options.dpi_scale)) return std::move(*cached);

        core::MockRenderer reference;
        const auto replayed = reference.replay(list);
        if (!replayed) return std::unexpected(coreError(replayed.error()));
        const auto& recording = *reference.recording();
        if (impl_->selection.route == Route::mock)
            return MockOutput{recording, *impl_->selection.fallback_reason};

        checked(impl_->device->checkStatus(), "Check graphics device before preparing the frame");
        auto geometry = prepare(recording, target, options, impl_->selection.capabilities.display_list_source_over,
                                impl_->activeAtlas(), impl_->options.batch_clipped_glyphs);
        if (!geometry) {
            const auto code = geometry.error().code;
            if (mayUseMock(impl_->options) && (code == ErrorCode::unsupported_command || code == ErrorCode::unsupported_target))
                return MockOutput{recording, std::move(geometry.error())};
            return std::unexpected(std::move(geometry.error()));
        }
        auto image = impl_->complete(impl_->recordFrame({geometry->vertices, geometry->indices, {}}, target,
                                     list.treeRevision(), {geometry->batches, geometry->source_over, geometry->uses_glyphs, {}, {},
                                         FrameOutput::readback, false, false, geometry->clipped_glyph_quads}));
        impl_->rememberImage(list, target, options.dpi_scale, image);
        return image;
    } catch (SdkFailure& failure) {
        // Once native work starts, preserve its exact error rather than switching routes.
        return std::unexpected(std::move(failure.error));
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::out_of_memory, {}});
    } catch (const std::length_error&) {
        return std::unexpected(Error{ErrorCode::limit_exceeded, {}});
    }
}

Result<OffscreenImage> Renderer::renderGeometry(GeometryView geometry, OffscreenTarget target) {
    return adapterOperation<OffscreenImage>([&]() -> Result<OffscreenImage> {
        return impl_->complete(impl_->recordGeometry(geometry, target, FrameOutput::readback));
    });
}

Result<OffscreenImage> Renderer::renderModernRhiBatches(std::span<const ModernRhiBatchItem> batches, OffscreenTarget target) {
    return adapterOperation<OffscreenImage>([&]() -> Result<OffscreenImage> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.push_constants || !impl_->selection.capabilities.dynamic_buffer_offsets ||
            !impl_->pipelines.modern_rhi_rect) {
            return std::unexpected(Error{ErrorCode::unsupported_capability, "Modern RHI PushConstant+DynamicOffset path is unavailable"});
        }
        if (auto valid = validateTarget(target); !valid) return std::unexpected(std::move(valid.error()));
        if (target.format != Format::rgba8_unorm)
            return std::unexpected(Error{ErrorCode::unsupported_target, "Modern RHI batches target must be RGBA8"});
        validateGpuTarget(target);
        if (batches.size() > 4096)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "Modern RHI batch count exceeds limit (4096)"});
        for (const auto& item : batches) {
            if (!std::isfinite(item.rect.x) || !std::isfinite(item.rect.y) ||
                !std::isfinite(item.rect.width) || !std::isfinite(item.rect.height) ||
                item.rect.width < 0.0 || item.rect.height < 0.0) {
                return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid ModernRhiBatchItem rectangle"});
            }
        }
        auto& device = *impl_->device;
        checked(device.checkStatus(), "Check graphics device");
        if (impl_->options.reuse_command_lists) impl_->command_cache.prepareCompleted(device);

        auto color = checked(device.createTexture({target.width, target.height, gfx::Format::RGBA8UNorm, true}),
                             "Create modern RHI offscreen target");
        const auto footprint = checkedFootprint(*color, target.width, target.height);
        auto readback = checked(device.createBuffer({footprint.size, gfx::Memory::Readback}),
                                "Create modern RHI readback buffer");

        auto lease = impl_->command_cache.acquire(device, impl_->options.reuse_command_lists);
        auto& commands = lease.commands;
        UploadBufferPool::Batch uploads(impl_->upload_pool, device, impl_->options.reuse_upload_buffers);

        constexpr std::array<float, 12> unit_quad{
            0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f,
            0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f,
        };
        gfx::BufferPtr unit_vb;
        gfx::BufferPtr dynamic_cb;
        constexpr std::size_t cb_stride = 256;
        if (!batches.empty()) {
            unit_vb = uploads.stage(std::as_bytes(std::span{unit_quad}));
            std::vector<std::byte> cb_bytes(batches.size() * cb_stride, std::byte{0});
            for (std::size_t i = 0; i < batches.size(); ++i) {
                const auto& r = batches[i].rect;
                const auto [x0, y0] = clipPosition(r.x, r.y, target);
                const auto [x1, y1] = clipPosition(r.x + r.width, r.y + r.height, target);
                const std::array<float, 4> ndc{
                    static_cast<float>(x0), static_cast<float>(y0),
                    static_cast<float>(x1), static_cast<float>(y1),
                };
                std::memcpy(cb_bytes.data() + i * cb_stride, ndc.data(), sizeof(ndc));
            }
            dynamic_cb = uploads.stage(cb_bytes);
            checked(commands->transition(unit_vb, gfx::ResourceState::VertexBuffer), "Transition unit quad VB");
            checked(commands->transition(dynamic_cb, gfx::ResourceState::ConstantBuffer), "Transition dynamic batch CB");
        }

        checked(commands->transition(color, gfx::ResourceState::RenderTarget), "Transition modern RHI target");
        checked(commands->beginRenderPass(color, clearColor(target.clear)), "Begin modern RHI render pass");
        if (!batches.empty()) {
            checked(commands->setPipeline(impl_->pipelines.modern_rhi_rect), "Set modern RHI pipeline");
            checked(commands->bindVertexBuffer(0, unit_vb, static_cast<std::uint32_t>(sizeof(float) * 2)), "Bind unit quad VB");
            // Bind descriptor set ONCE for all batches; per-batch updates use only setDynamicOffsets + setPushConstants.
            gfx::ResourceBindings bindings;
            bindings.constants = {{0, 0, dynamic_cb, 0, cb_stride}};
            checked(commands->bindResources(bindings), "Bind dynamic batch constant buffer");
            for (std::size_t i = 0; i < batches.size(); ++i) {
                const std::array<std::uint32_t, 1> dyn_offset{static_cast<std::uint32_t>(i * cb_stride)};
                checked(commands->setDynamicOffsets(dyn_offset), "Set dynamic batch offset");
                const auto c = batches[i].tint;
                const std::array<float, 4> tint_rgba{c.red / 255.0f, c.green / 255.0f, c.blue / 255.0f, c.alpha / 255.0f};
                checked(commands->setPushConstants(0, std::as_bytes(std::span{tint_rgba})), "Set batch tint push constants");
                checked(commands->draw(6), "Draw modern RHI batch quad");
            }
        }
        checked(commands->endRenderPass(), "End modern RHI render pass");
        checked(commands->transition(color, gfx::ResourceState::CopySource), "Transition modern RHI target for readback");
        checked(commands->transition(readback, gfx::ResourceState::CopyDestination), "Transition readback buffer");
        checked(commands->copyTextureToBuffer(color, readback), "Copy modern RHI target to readback");
        checked(commands->end(), "Close modern RHI command list");

        FrameStatistics stats;
        stats.draw_calls = static_cast<std::uint32_t>(batches.size());
        stats.submissions = 1;
        stats.readback_bytes = footprint.size;
        const auto fence = impl_->submitCommands(*commands, "Submit modern RHI batches");
        uploads.submitted(fence, &stats);
        impl_->command_cache.submitted(lease.reused, &stats);
        impl_->command_cache.retain(std::move(commands), fence, false, impl_->options.reuse_command_lists);
        const PendingFrame frame{fence, std::move(readback), footprint, target, 0, 0, stats, false, nullptr, nullptr};
        return impl_->complete(frame);
    });
}

Result<OffscreenImage> Renderer::renderMaterialPanels(
    const ViewportImage& backdrop,
    std::span<const MaterialPanelItem> panels,
    OffscreenTarget target,
    core::EffectQuality quality) {
    return adapterOperation<OffscreenImage>([&]() -> Result<OffscreenImage> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.gpu_material_effects || !impl_->pipelines.material_surface ||
            !impl_->pipelines.textured) {
            return std::unexpected(Error{ErrorCode::unsupported_capability, "GPU Material & Effect pipeline is unavailable"});
        }
        if (auto valid = validateTarget(target); !valid) return std::unexpected(std::move(valid.error()));
        if (target.format != Format::rgba8_unorm)
            return std::unexpected(Error{ErrorCode::unsupported_target, "Material panels target must be RGBA8"});
        validateGpuTarget(target);
        if (!backdrop.state_ || !backdrop.state_->texture || backdrop.state_->owner != impl_->renderer_id ||
            backdrop.state_->generation != impl_->device_generation) {
            return std::unexpected(Error{ErrorCode::stale_viewport, "Backdrop ViewportImage is invalid or stale"});
        }
        if (panels.size() > 1024)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "Material panel count exceeds limit (1024)"});
        for (const auto& item : panels) {
            if (!std::isfinite(item.rect.x) || !std::isfinite(item.rect.y) ||
                !std::isfinite(item.rect.width) || !std::isfinite(item.rect.height) ||
                item.rect.width < 0.0 || item.rect.height < 0.0 ||
                !std::isfinite(item.corner_radius) || item.corner_radius < 0.0) {
                return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid MaterialPanelItem bounds or radius"});
            }
        }

        auto& device = *impl_->device;
        checked(device.checkStatus(), "Check graphics device");
        if (impl_->options.reuse_command_lists) impl_->command_cache.prepareCompleted(device);

        auto color = checked(device.createTexture({target.width, target.height, gfx::Format::RGBA8UNorm, true}),
                             "Create GPU material offscreen target");
        const auto footprint = checkedFootprint(*color, target.width, target.height);
        auto readback = checked(device.createBuffer({footprint.size, gfx::Memory::Readback}),
                                "Create GPU material readback buffer");

        auto lease = impl_->command_cache.acquire(device, impl_->options.reuse_command_lists);
        auto& commands = lease.commands;
        UploadBufferPool::Batch uploads(impl_->upload_pool, device, impl_->options.reuse_upload_buffers);

        // 풀스크린 backdrop quad (pipelines.textured의 VS는 NDC -1..1 좌표를 사용한다).
        const float fw = static_cast<float>(target.width);
        const float fh = static_cast<float>(target.height);
        const core::RenderColor white{255, 255, 255, 255};
        const std::array<GeometryVertex, 4> bg_verts{{
            {-1.0f,  1.0f, 0.0f, 0.0f, white},
            { 1.0f,  1.0f, 1.0f, 0.0f, white},
            { 1.0f, -1.0f, 1.0f, 1.0f, white},
            {-1.0f, -1.0f, 0.0f, 1.0f, white},
        }};
        const std::array<std::uint32_t, 6> bg_indices{0, 1, 2, 0, 2, 3};
        auto bg_vb = uploads.stage(std::as_bytes(std::span{bg_verts}));
        auto bg_ib = uploads.stage(std::as_bytes(std::span{bg_indices}));
        checked(commands->transition(bg_vb, gfx::ResourceState::VertexBuffer), "Transition backdrop VB");
        checked(commands->transition(bg_ib, gfx::ResourceState::IndexBuffer), "Transition backdrop IB");

        // 각 패널의 GPU Material CB (256B aligned dynamic offset).
        struct MaterialCb {
            std::array<float, 4> rect_ndc;
            std::array<float, 4> rect_px;
            std::array<float, 4> tint_rgba;
            std::array<float, 4> effect_params;
            std::array<float, 4> texel_and_mode;
        };
        constexpr std::size_t cb_stride = 256;
        constexpr std::array<float, 12> unit_quad{
            0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f,
            0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f,
        };
        gfx::BufferPtr unit_vb;
        gfx::BufferPtr dynamic_cb;
        const bool is_software_adapter = impl_->selection.adapter.has_value() &&
                                         impl_->selection.adapter->kind == AdapterClass::software;
        const core::EffectQuality resolved_quality = (quality == core::EffectQuality::auto_detect)
            ? (is_software_adapter ? core::EffectQuality::medium : core::EffectQuality::high)
            : quality;

        if (!panels.empty()) {
            unit_vb = uploads.stage(std::as_bytes(std::span{unit_quad}));
            std::vector<std::byte> cb_bytes(panels.size() * cb_stride, std::byte{0});
            for (std::size_t i = 0; i < panels.size(); ++i) {
                const auto& p = panels[i];
                const auto eff = core::resolveEffectiveMaterial(p.material, resolved_quality);
                const auto [x0, y0] = clipPosition(p.rect.x, p.rect.y, target);
                const auto [x1, y1] = clipPosition(p.rect.x + p.rect.width, p.rect.y + p.rect.height, target);

                const bool is_fallback_solid = (resolved_quality == core::EffectQuality::disabled ||
                                                eff.kind == core::MaterialKind::solid);
                const core::RenderColor chosen_tint = is_fallback_solid ? eff.fallback_color : p.tint;
                const float tap_level = (is_fallback_solid || eff.blur_radius <= 0.1)
                    ? 0.0f
                    : ((resolved_quality == core::EffectQuality::high || resolved_quality == core::EffectQuality::ultra)
                           ? 2.0f
                           : 1.0f);
                const float glossy_flag = (!is_fallback_solid &&
                                           (eff.kind == core::MaterialKind::glossy ||
                                            eff.kind == core::MaterialKind::aero_glass))
                                              ? 1.0f
                                              : 0.0f;

                MaterialCb cb{};
                cb.rect_ndc = {static_cast<float>(x0), static_cast<float>(y0),
                               static_cast<float>(x1), static_cast<float>(y1)};
                cb.rect_px = {static_cast<float>(p.rect.x), static_cast<float>(p.rect.y),
                              static_cast<float>(p.rect.width), static_cast<float>(p.rect.height)};
                cb.tint_rgba = {chosen_tint.red / 255.0f, chosen_tint.green / 255.0f,
                                chosen_tint.blue / 255.0f, static_cast<float>(eff.tint_opacity)};
                cb.effect_params = {static_cast<float>(p.corner_radius),
                                    static_cast<float>(eff.blur_radius),
                                    static_cast<float>(eff.noise_opacity),
                                    static_cast<float>(eff.specular_highlight)};
                cb.texel_and_mode = {1.0f / fw, 1.0f / fh, tap_level, glossy_flag};
                std::memcpy(cb_bytes.data() + i * cb_stride, &cb, sizeof(cb));
            }
            dynamic_cb = uploads.stage(cb_bytes);
            checked(commands->transition(unit_vb, gfx::ResourceState::VertexBuffer), "Transition material unit VB");
            checked(commands->transition(dynamic_cb, gfx::ResourceState::ConstantBuffer), "Transition material dynamic CB");
        }

        checked(commands->transition(backdrop.state_->texture, gfx::ResourceState::ShaderRead), "Transition backdrop SRV");
        checked(commands->transition(color, gfx::ResourceState::RenderTarget), "Transition material color target");
        checked(commands->beginRenderPass(color, clearColor(target.clear)), "Begin GPU material render pass");

        // 1) 배경 텍스처를 풀스크린으로 그린다.
        checked(commands->setPipeline(impl_->pipelines.textured), "Set backdrop textured pipeline");
        checked(commands->bindVertexBuffer(0, bg_vb, static_cast<std::uint32_t>(sizeof(GeometryVertex))), "Bind backdrop VB");
        checked(commands->bindIndexBuffer(bg_ib, gfx::IndexFormat::UInt32), "Bind backdrop IB");
        gfx::ResourceBindings bg_bindings;
        bg_bindings.textures = {{0, 0, backdrop.state_->texture}};
        checked(commands->bindResources(bg_bindings), "Bind backdrop SRV");
        checked(commands->drawIndexed(6), "Draw backdrop quad");

        // 2) GPU Material 패널들을 단일 descriptor binding + Dynamic Buffer Offset으로 배치 드로우.
        if (!panels.empty()) {
            checked(commands->setPipeline(impl_->pipelines.material_surface), "Set GPU material pipeline");
            checked(commands->bindVertexBuffer(0, unit_vb, static_cast<std::uint32_t>(sizeof(float) * 2)), "Bind material unit VB");
            gfx::ResourceBindings mat_bindings;
            mat_bindings.textures = {{0, 0, backdrop.state_->texture}};
            mat_bindings.constants = {{1, 0, dynamic_cb, 0, cb_stride}};
            checked(commands->bindResources(mat_bindings), "Bind GPU material CB and backdrop SRV");
            for (std::size_t i = 0; i < panels.size(); ++i) {
                const std::array<std::uint32_t, 1> dyn_offset{static_cast<std::uint32_t>(i * cb_stride)};
                checked(commands->setDynamicOffsets(dyn_offset), "Set material dynamic CB offset");
                checked(commands->draw(6), "Draw GPU material panel");
            }
        }

        checked(commands->endRenderPass(), "End GPU material render pass");
        checked(commands->transition(color, gfx::ResourceState::CopySource), "Transition material target for readback");
        checked(commands->transition(readback, gfx::ResourceState::CopyDestination), "Transition material readback");
        checked(commands->copyTextureToBuffer(color, readback), "Copy material target to readback");
        checked(commands->end(), "Close GPU material command list");

        FrameStatistics stats;
        stats.draw_calls = static_cast<std::uint32_t>(panels.size() + 1);
        stats.submissions = 1;
        stats.readback_bytes = footprint.size;
        const auto fence = impl_->submitCommands(*commands, "Submit GPU material panels");
        uploads.submitted(fence, &stats);
        impl_->command_cache.submitted(lease.reused, &stats);
        impl_->command_cache.retain(std::move(commands), fence, false, impl_->options.reuse_command_lists);
        const PendingFrame frame{fence, std::move(readback), footprint, target, 0, 0, stats, false, nullptr, nullptr};
        return impl_->complete(frame);
    });
}

Result<OffscreenImage> Renderer::copyTextureRegionGpu(const ViewportImage& source, OffscreenTarget target, TextureRegionCopy region) {
    return adapterOperation<OffscreenImage>([&]() -> Result<OffscreenImage> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.gpu_texture_copy)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "GPU copyTextureToTexture is unavailable"});
        if (auto valid = validateTarget(target); !valid) return std::unexpected(std::move(valid.error()));
        if (target.format != Format::rgba8_unorm)
            return std::unexpected(Error{ErrorCode::unsupported_target, "GPU copy destination target must be RGBA8"});
        validateGpuTarget(target);
        if (!source.state_ || !source.state_->texture || source.state_->owner != impl_->renderer_id ||
            source.state_->generation != impl_->device_generation) {
            return std::unexpected(Error{ErrorCode::stale_viewport, "Source ViewportImage is stale or belongs to another renderer"});
        }
        const auto& src_desc = source.state_->texture->description();
        if (region.width == 0 || region.height == 0 ||
            std::uint64_t{region.src_x} + region.width > src_desc.width ||
            std::uint64_t{region.src_y} + region.height > src_desc.height ||
            std::uint64_t{region.dst_x} + region.width > target.width ||
            std::uint64_t{region.dst_y} + region.height > target.height) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "TextureRegionCopy is empty or out of bounds"});
        }

        auto& device = *impl_->device;
        checked(device.checkStatus(), "Check graphics device");
        if (impl_->options.reuse_command_lists) impl_->command_cache.prepareCompleted(device);

        auto color = checked(device.createTexture({target.width, target.height, gfx::Format::RGBA8UNorm, true}),
                             "Create GPU copy destination target");
        const auto footprint = checkedFootprint(*color, target.width, target.height);
        auto readback = checked(device.createBuffer({footprint.size, gfx::Memory::Readback}),
                                "Create GPU copy readback buffer");
        auto lease = impl_->command_cache.acquire(device, impl_->options.reuse_command_lists);
        auto& commands = lease.commands;

        // Clear destination via render pass, then execute GPU-to-GPU copyTextureToTexture outside the pass.
        checked(commands->transition(color, gfx::ResourceState::RenderTarget), "Transition copy dest to RenderTarget");
        checked(commands->beginRenderPass(color, clearColor(target.clear)), "Clear copy dest target");
        checked(commands->endRenderPass(), "End copy dest clear pass");

        checked(commands->transition(source.state_->texture, gfx::ResourceState::CopySource), "Transition source viewport to CopySource");
        checked(commands->transition(color, gfx::ResourceState::CopyDestination), "Transition copy dest to CopyDestination");
        gfx::TextureToTextureCopyRegion sdk_region;
        sdk_region.srcX = region.src_x;
        sdk_region.srcY = region.src_y;
        sdk_region.dstX = region.dst_x;
        sdk_region.dstY = region.dst_y;
        sdk_region.width = region.width;
        sdk_region.height = region.height;
        sdk_region.depth = 1;
        checked(commands->copyTextureToTexture(source.state_->texture, color, sdk_region), "GPU copyTextureToTexture");
        checked(commands->transition(source.state_->texture, gfx::ResourceState::ShaderRead), "Restore source viewport to ShaderRead");

        checked(commands->transition(color, gfx::ResourceState::CopySource), "Transition copy dest for readback");
        checked(commands->transition(readback, gfx::ResourceState::CopyDestination), "Transition copy readback buffer");
        checked(commands->copyTextureToBuffer(color, readback), "Copy destination texture to readback");
        checked(commands->end(), "Close GPU copy command list");

        FrameStatistics stats;
        stats.submissions = 1;
        stats.readback_bytes = footprint.size;
        const auto fence = impl_->submitCommands(*commands, "Submit GPU texture region copy");
        impl_->command_cache.submitted(lease.reused, &stats);
        impl_->command_cache.retain(std::move(commands), fence, false, impl_->options.reuse_command_lists);
        const PendingFrame frame{fence, std::move(readback), footprint, target, 0, 0, stats, false, nullptr, nullptr};
        return impl_->complete(frame);
    });
}


Result<OffscreenImage> Renderer::renderStencilClippedBatches(
    GeometryView mask_geometry, std::span<const ModernRhiBatchItem> batches, OffscreenTarget target) {
    return adapterOperation<OffscreenImage>([&]() -> Result<OffscreenImage> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.stencil_clipping || !impl_->pipelines.stencil_mask ||
            !impl_->pipelines.stencil_clipped_rect) {
            return std::unexpected(Error{ErrorCode::unsupported_capability, "D24S8 stencil clipping is unavailable"});
        }
        if (auto valid = validateTarget(target); !valid) return std::unexpected(std::move(valid.error()));
        if (target.format != Format::rgba8_unorm)
            return std::unexpected(Error{ErrorCode::unsupported_target, "Stencil clipped target must be RGBA8"});
        validateGpuTarget(target);
        if (mask_geometry.vertices.empty() || mask_geometry.indices.empty() || mask_geometry.indices.size() % 3 != 0)
            return std::unexpected(Error{ErrorCode::invalid_argument, "Stencil mask geometry must contain valid triangles"});
        if (std::ranges::any_of(mask_geometry.indices, [&](auto idx) { return idx >= mask_geometry.vertices.size(); }))
            return std::unexpected(Error{ErrorCode::invalid_argument, "Stencil mask triangle index out of range"});
        if (batches.size() > 4096)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "Stencil clipped batch count exceeds limit (4096)"});
        for (const auto& item : batches) {
            if (!std::isfinite(item.rect.x) || !std::isfinite(item.rect.y) ||
                !std::isfinite(item.rect.width) || !std::isfinite(item.rect.height) ||
                item.rect.width < 0.0 || item.rect.height < 0.0) {
                return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid ModernRhiBatchItem rectangle"});
            }
        }

        auto& device = *impl_->device;
        checked(device.checkStatus(), "Check graphics device");
        if (impl_->options.reuse_command_lists) impl_->command_cache.prepareCompleted(device);

        auto color = checked(device.createTexture({target.width, target.height, gfx::Format::RGBA8UNorm, true}),
                             "Create stencil clipped color target");
        auto depth_stencil = checked(device.createTexture({target.width, target.height, gfx::Format::D24UNormS8UInt, false, true}),
                                     "Create D24S8 stencil target");
        const auto footprint = checkedFootprint(*color, target.width, target.height);
        auto readback = checked(device.createBuffer({footprint.size, gfx::Memory::Readback}),
                                "Create stencil clipped readback buffer");

        auto lease = impl_->command_cache.acquire(device, impl_->options.reuse_command_lists);
        auto& commands = lease.commands;
        UploadBufferPool::Batch uploads(impl_->upload_pool, device, impl_->options.reuse_upload_buffers);

        // Convert mask vertices from pixel coordinates to NDC
        std::vector<GeometryVertex> mask_ndc;
        mask_ndc.reserve(mask_geometry.vertices.size());
        for (const auto& v : mask_geometry.vertices) {
            if (!std::isfinite(v.x) || !std::isfinite(v.y))
                return std::unexpected(Error{ErrorCode::invalid_argument, "Non-finite stencil mask vertex"});
            const auto [nx, ny] = clipPosition(v.x, v.y, target);
            mask_ndc.push_back({static_cast<float>(nx), static_cast<float>(ny), v.u, v.v, v.color});
        }
        auto mask_vb = uploads.stage(std::as_bytes(std::span{mask_ndc}));
        auto mask_ib = uploads.stage(std::as_bytes(mask_geometry.indices));
        checked(commands->transition(mask_vb, gfx::ResourceState::VertexBuffer), "Transition stencil mask VB");
        checked(commands->transition(mask_ib, gfx::ResourceState::IndexBuffer), "Transition stencil mask IB");

        constexpr std::array<float, 12> unit_quad{
            0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f,
            0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f,
        };
        gfx::BufferPtr unit_vb;
        gfx::BufferPtr dynamic_cb;
        constexpr std::size_t cb_stride = 256;
        if (!batches.empty()) {
            unit_vb = uploads.stage(std::as_bytes(std::span{unit_quad}));
            std::vector<std::byte> cb_bytes(batches.size() * cb_stride, std::byte{0});
            for (std::size_t i = 0; i < batches.size(); ++i) {
                const auto& r = batches[i].rect;
                const auto [x0, y0] = clipPosition(r.x, r.y, target);
                const auto [x1, y1] = clipPosition(r.x + r.width, r.y + r.height, target);
                const std::array<float, 4> ndc{
                    static_cast<float>(x0), static_cast<float>(y0),
                    static_cast<float>(x1), static_cast<float>(y1),
                };
                std::memcpy(cb_bytes.data() + i * cb_stride, ndc.data(), sizeof(ndc));
            }
            dynamic_cb = uploads.stage(cb_bytes);
            checked(commands->transition(unit_vb, gfx::ResourceState::VertexBuffer), "Transition unit quad VB");
            checked(commands->transition(dynamic_cb, gfx::ResourceState::ConstantBuffer), "Transition dynamic batch CB");
        }

        checked(commands->transition(color, gfx::ResourceState::RenderTarget), "Transition stencil color target");
        checked(commands->transition(depth_stencil, gfx::ResourceState::DepthWrite), "Transition D24S8 depth-stencil target");

        gfx::RenderPassDesc pass;
        gfx::ColorAttachment ca;
        ca.texture = color;
        ca.load = gfx::LoadOp::Clear;
        ca.store = gfx::StoreOp::Store;
        ca.clear = clearColor(target.clear);
        pass.colors = {ca};
        pass.depth.texture = depth_stencil;
        pass.depth.load = gfx::LoadOp::Clear;
        pass.depth.store = gfx::StoreOp::DontCare;
        pass.depth.clear = 1.0f;
        pass.depth.stencilLoad = gfx::LoadOp::Clear;
        pass.depth.stencilStore = gfx::StoreOp::DontCare;
        pass.depth.clearStencil = 0u;

        checked(commands->beginRenderPass(pass), "Begin D24S8 stencil clipped render pass");
        // Pass 1: Write stencil mask (ref = 1) with color writes disabled
        checked(commands->setPipeline(impl_->pipelines.stencil_mask), "Set stencil mask pipeline");
        checked(commands->setStencilReference(1u), "Set stencil mask reference");
        checked(commands->bindVertexBuffer(0, mask_vb, static_cast<std::uint32_t>(sizeof(GeometryVertex))), "Bind mask VB");
        checked(commands->bindIndexBuffer(mask_ib, gfx::IndexFormat::UInt32), "Bind mask IB");
        checked(commands->drawIndexed(static_cast<std::uint32_t>(mask_geometry.indices.size())), "Draw stencil mask polygon");

        // Pass 2: Draw modern RHI batches clipped by stencil == 1
        if (!batches.empty()) {
            checked(commands->setPipeline(impl_->pipelines.stencil_clipped_rect), "Set stencil clipped batch pipeline");
            checked(commands->setStencilReference(1u), "Set stencil test reference");
            checked(commands->bindVertexBuffer(0, unit_vb, static_cast<std::uint32_t>(sizeof(float) * 2)), "Bind unit quad VB");
            gfx::ResourceBindings bindings;
            bindings.constants = {{0, 0, dynamic_cb, 0, cb_stride}};
            checked(commands->bindResources(bindings), "Bind dynamic batch CB for stencil clip");
            for (std::size_t i = 0; i < batches.size(); ++i) {
                const std::array<std::uint32_t, 1> dyn_offset{static_cast<std::uint32_t>(i * cb_stride)};
                checked(commands->setDynamicOffsets(dyn_offset), "Set dynamic batch offset");
                const auto c = batches[i].tint;
                const std::array<float, 4> tint_rgba{c.red / 255.0f, c.green / 255.0f, c.blue / 255.0f, c.alpha / 255.0f};
                checked(commands->setPushConstants(0, std::as_bytes(std::span{tint_rgba})), "Set stencil batch push constants");
                checked(commands->draw(6), "Draw stencil clipped quad");
            }
        }
        checked(commands->endRenderPass(), "End D24S8 stencil clipped render pass");

        checked(commands->transition(color, gfx::ResourceState::CopySource), "Transition stencil color for readback");
        checked(commands->transition(readback, gfx::ResourceState::CopyDestination), "Transition stencil readback");
        checked(commands->copyTextureToBuffer(color, readback), "Copy stencil color to readback");
        checked(commands->end(), "Close stencil clipped command list");

        FrameStatistics stats;
        stats.draw_calls = static_cast<std::uint32_t>(batches.size() + 1);
        stats.submissions = 1;
        stats.readback_bytes = footprint.size;
        const auto fence = impl_->submitCommands(*commands, "Submit stencil clipped batches");
        uploads.submitted(fence, &stats);
        impl_->command_cache.submitted(lease.reused, &stats);
        impl_->command_cache.retain(std::move(commands), fence, false, impl_->options.reuse_command_lists);
        const PendingFrame frame{fence, std::move(readback), footprint, target, 0, 0, stats, false, nullptr, nullptr};
        return impl_->complete(frame);
    });
}


Result<std::vector<ViewportImage>> Renderer::uploadViewportBatchConcurrent(std::span<const TextureView> sources) {
    return adapterOperation<std::vector<ViewportImage>>([&]() -> Result<std::vector<ViewportImage>> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.concurrent_resource_creation) {
            return std::unexpected(Error{ErrorCode::unsupported_capability,
                "Concurrent resource creation requires Options::allow_concurrent_resource_creation=true"});
        }
        if (sources.empty()) return std::vector<ViewportImage>{};
        if (sources.size() > 64)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "Concurrent upload batch exceeds limit (64)"});
        for (const auto& src : sources) {
            if (auto valid = validateTextureView(src); !valid) return std::unexpected(std::move(valid.error()));
        }

        auto& device = *impl_->device;
        checked(device.checkStatus(), "Check graphics device");
        if (impl_->options.reuse_command_lists) impl_->command_cache.prepareCompleted(device);

        struct StagedTexture {
            gfx::TexturePtr texture;
            gfx::BufferPtr staging;
            std::vector<std::byte> packed;
            bool opaque{true};
            std::optional<Error> error;
        };
        std::vector<StagedTexture> staged(sources.size());

        // Worker threads concurrently allocate GPU textures + staging buffers via GraphicsSDK 0.4.0 thread-safe Device
        // and pack row-pitched pixel data in parallel; Buffer::write runs on the owning UI thread.
        const std::size_t worker_count = std::min<std::size_t>(sources.size(), 4u);
        std::vector<std::thread> workers;
        workers.reserve(worker_count);
        for (std::size_t w = 0; w < worker_count; ++w) {
            workers.emplace_back([&, w]() {
                for (std::size_t i = w; i < sources.size(); i += worker_count) {
                    const auto& src = sources[i];
                    auto tex_res = device.createTexture({src.width, src.height, gfx::Format::RGBA8UNorm});
                    if (!tex_res) {
                        staged[i].error = sdkError("Concurrent createTexture", tex_res.error());
                        continue;
                    }
                    const auto fp = (*tex_res)->footprint();
                    auto buf_res = device.createBuffer({fp.size, gfx::Memory::Upload});
                    if (!buf_res) {
                        staged[i].error = sdkError("Concurrent createBuffer", buf_res.error());
                        continue;
                    }
                    std::vector<std::byte> packed(fp.size, std::byte{0});
                    bool all_opaque = true;
                    const std::size_t row_bytes = std::size_t(src.width) * sizeof(RenderColor);
                    for (std::size_t y = 0; y < src.height; ++y) {
                        const auto row = src.bytes.subspan(y * src.row_stride_bytes, row_bytes);
                        std::memcpy(packed.data() + y * fp.rowPitch, row.data(), row_bytes);
                        if (all_opaque) {
                            for (std::size_t x = 3; x < row_bytes; x += sizeof(RenderColor)) {
                                if (row[x] != std::byte{255}) { all_opaque = false; break; }
                            }
                        }
                    }
                    staged[i].texture = std::move(*tex_res);
                    staged[i].staging = std::move(*buf_res);
                    staged[i].packed = std::move(packed);
                    staged[i].opaque = all_opaque;
                }
            });
        }
        for (auto& t : workers) t.join();
        for (const auto& s : staged) {
            if (s.error) return std::unexpected(*s.error);
        }

        // Write staging buffers and record/submit all copies on the owning UI thread in a single command list.
        auto lease = impl_->command_cache.acquire(device, impl_->options.reuse_command_lists);
        auto& commands = lease.commands;
        for (const auto& s : staged) {
            checked(s.staging->write(0, s.packed), "Write concurrent staging buffer");
            checked(commands->transition(s.staging, gfx::ResourceState::CopySource), "Transition concurrent staging");
            checked(commands->transition(s.texture, gfx::ResourceState::CopyDestination), "Transition concurrent dest");
            checked(commands->copyBufferToTexture(s.staging, s.texture), "Copy concurrent texture");
            checked(commands->transition(s.texture, gfx::ResourceState::ShaderRead), "Publish concurrent texture");
        }
        checked(commands->end(), "End concurrent batch upload");
        const auto fence = impl_->submitCommands(*commands, "Submit concurrent batch upload");
        impl_->command_cache.submitted(lease.reused);
        impl_->command_cache.retain(std::move(commands), fence, false, impl_->options.reuse_command_lists);

        std::vector<ViewportImage> result;
        result.reserve(staged.size());
        for (auto& s : staged) {
            auto state = std::make_shared<ViewportImage::State>();
            state->owner = impl_->renderer_id;
            state->generation = impl_->device_generation;
            state->texture = std::move(s.texture);
            state->opaque = s.opaque;
            ViewportImage img;
            img.state_ = std::move(state);
            result.push_back(std::move(img));
        }
        return result;
    });
}

Result<ViewportImage> Renderer::renderViewport(GeometryView geometry, OffscreenTarget target) {
    return adapterOperation<ViewportImage>([&]() -> Result<ViewportImage> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.viewport_composition)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "The device lacks viewport composition"});
        auto state = std::make_shared<ViewportImage::State>();
        auto frame = impl_->recordGeometry(geometry, target, FrameOutput::viewport);
        state->owner = impl_->renderer_id;
        state->generation = impl_->device_generation;
        state->texture = std::move(frame.viewport);
        ViewportImage image;
        image.state_ = std::move(state);
        return image;
    });
}

Result<ViewportImage> Renderer::uploadViewport(TextureView source) {
    return adapterOperation<ViewportImage>([&]() -> Result<ViewportImage> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.viewport_composition || !impl_->selection.capabilities.rgba8_texture_upload)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "The device lacks sampled viewport upload"});
        if (auto validated = validateTextureView(source); !validated) return std::unexpected(std::move(validated.error()));
        checked(impl_->device->checkStatus(), "Check graphics device");
        if (impl_->options.reuse_command_lists) impl_->command_cache.prepareCompleted(*impl_->device);
        auto state = std::make_shared<ViewportImage::State>();
        auto lease = impl_->command_cache.acquire(*impl_->device, impl_->options.reuse_command_lists);
        auto& commands = lease.commands;
        auto destination = impl_->allocateViewportTexture({source.width, source.height, gfx::Format::RGBA8UNorm}, "Create viewport upload texture");
        UploadBufferPool::Batch uploads(impl_->upload_pool, *impl_->device, impl_->options.reuse_upload_buffers);
        auto texture = uploadTexture(*impl_->device, *commands, uploads, source, std::move(destination));
        checked(commands->end(), "End viewport upload");
        // The SDK retains the upload buffer and the destination through the submission fence.
        const auto fence = impl_->submitCommands(*commands, "Submit viewport upload");
        uploads.submitted(fence);
        impl_->command_cache.submitted(lease.reused);
        impl_->command_cache.retain(std::move(commands), fence, false, impl_->options.reuse_command_lists);
        state->owner = impl_->renderer_id;
        state->generation = impl_->device_generation;
        state->texture = std::move(texture.texture);
        // Ignore caller row padding; every sampled pixel, not the borrowed byte extent,
        // must be opaque before selecting the replacement-only composition path.
        state->opaque = true;
        for (std::size_t y = 0; y < source.height && state->opaque; ++y) {
            const auto row = source.bytes.subspan(y * source.row_stride_bytes, std::size_t(source.width) * sizeof(RenderColor));
            for (std::size_t x = 3; x < row.size(); x += sizeof(RenderColor)) {
                if (row[x] != std::byte{255}) { state->opaque = false; break; }
            }
        }
        ViewportImage image;
        image.state_ = std::move(state);
        return image;
    });
}

Result<ViewportImage> Renderer::renderDepthViewport(std::span<const ViewportVertex3D> vertices,
    std::span<const std::uint32_t> indices, OffscreenTarget target) {
    return adapterOperation<ViewportImage>([&]() -> Result<ViewportImage> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.depth_viewport)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "The device lacks depth viewport composition"});
        if (auto valid = validateTarget(target); !valid) return std::unexpected(std::move(valid.error()));
        if (target.format != Format::rgba8_unorm)
            return std::unexpected(Error{ErrorCode::unsupported_target, "3D viewport color must be RGBA8"});
        validateGpuTarget(target);
        if (vertices.size_bytes() > max_buffer_view_bytes || indices.size_bytes() > max_buffer_view_bytes)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "3D viewport geometry exceeds buffer limits"});
        if (indices.size() % 3 || std::ranges::any_of(indices, [vertices](auto index) { return index >= vertices.size(); }))
            return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid 3D viewport triangle indices"});
        for (const auto& vertex : vertices) {
            if (!std::isfinite(vertex.x) || !std::isfinite(vertex.y) || !std::isfinite(vertex.z) || !std::isfinite(vertex.w) || vertex.color.alpha != 255)
                return std::unexpected(Error{ErrorCode::invalid_argument, "3D viewport vertices need finite positions and opaque colors"});
        }
        checked(impl_->device->checkStatus(), "Check 3D viewport device");
        auto state = std::make_shared<ViewportImage::State>();
        auto& device = *impl_->device;
        if (impl_->options.reuse_command_lists) impl_->command_cache.prepareCompleted(device);
        if (!impl_->depth_viewport_pipeline) impl_->depth_viewport_pipeline = createDepthViewportPipeline(device);
        auto color = impl_->allocateViewportTexture({target.width, target.height, gfx::Format::RGBA8UNorm, true}, "Create 3D color target");
        auto depth = impl_->allocateViewportTexture({target.width, target.height, gfx::Format::D32Float, false, true}, "Create 3D depth target");
        auto lease = impl_->command_cache.acquire(device, impl_->options.reuse_command_lists);
        auto& commands = lease.commands;
        UploadBufferPool::Batch uploads(impl_->upload_pool, device, impl_->options.reuse_upload_buffers);
        gfx::BufferPtr vertex_buffer, index_buffer;
        if (!indices.empty()) {
            vertex_buffer = uploads.stage(std::as_bytes(vertices));
            index_buffer = uploads.stage(std::as_bytes(indices));
            checked(commands->transition(vertex_buffer, gfx::ResourceState::VertexBuffer), "Transition 3D vertices");
            checked(commands->transition(index_buffer, gfx::ResourceState::IndexBuffer), "Transition 3D indices");
        }
        checked(commands->transition(color, gfx::ResourceState::RenderTarget), "Transition 3D color");
        checked(commands->transition(depth, gfx::ResourceState::DepthWrite), "Transition 3D depth");
        const gfx::RenderPassDesc pass{{{color, gfx::LoadOp::Clear, clearColor(target.clear)}}, {depth, gfx::LoadOp::Clear, 1.f, false}};
        checked(commands->beginRenderPass(pass), "Begin depth-tested viewport pass");
        if (vertex_buffer) {
            checked(commands->setPipeline(impl_->depth_viewport_pipeline), "Bind depth viewport pipeline");
            checked(commands->bindVertexBuffer(0, vertex_buffer, sizeof(ViewportVertex3D)), "Bind 3D vertices");
            checked(commands->bindIndexBuffer(index_buffer, gfx::IndexFormat::UInt32), "Bind 3D indices");
            checked(commands->drawIndexed(static_cast<std::uint32_t>(indices.size())), "Draw depth-tested scene");
        }
        checked(commands->endRenderPass(), "End 3D viewport pass");
        checked(commands->transition(color, gfx::ResourceState::ShaderRead), "Publish 3D viewport texture");
        checked(commands->end(), "Close 3D viewport commands");
        const auto fence = impl_->submitCommands(*commands, "Submit 3D viewport");
        uploads.submitted(fence);
        impl_->command_cache.submitted(lease.reused);
        impl_->command_cache.retain(std::move(commands), fence, false, impl_->options.reuse_command_lists);
        state->owner = impl_->renderer_id;
        state->generation = impl_->device_generation;
        state->texture = std::move(color);
        state->opaque = target.clear.alpha == 255;
        ViewportImage image;
        image.state_ = std::move(state);
        return image;
    });
}

Result<core::ImageHandle> Renderer::registerExternalImage(std::shared_ptr<gfx::Texture> texture) {
    return adapterOperation<core::ImageHandle>([&]() -> Result<core::ImageHandle> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.external_images)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "External images require a shared graphics device and composition"});
        if (impl_->last_image_id == core::detail::serial_limit)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "Image identity exhausted"});
        const auto description = validateExternalTexture(texture, false);
        checked(impl_->device->checkStatus(), "Check external image device");
        // The SDK owns resource identity; an unsubmitted recording verifies ownership
        // and ShaderRead capability without changing the queue timeline or resource state.
        {
            auto probe = checked(impl_->device->createCommandList(), "Create external image validation list");
            checked(probe->begin(), "Begin external image validation");
            checked(probe->transition(texture, gfx::ResourceState::ShaderRead), "Validate external image ownership");
            checked(probe->end(), "End external image validation");
        }
        // Only external image users pay for the separate point-selection pipeline.
        if (!impl_->pipelines.image) impl_->pipelines.image = createImagePipeline(*impl_->device);
        gfx::BufferPtr extent;
        if (impl_->device->caps().backend == gfx::Backend::Vulkan) {
            std::array<float, 64> metadata{};
            metadata[0] = float(description.width); metadata[1] = float(description.height);
            extent = checked(impl_->device->createBuffer({sizeof(metadata), gfx::Memory::Upload}), "Create immutable image extent buffer");
            checked(extent->write(0, std::as_bytes(std::span(metadata))), "Write external image extent");
        }
        const auto id = impl_->last_image_id + 1;
        impl_->image_registry.emplace(id, RegisteredImage{std::move(texture), std::move(extent)});
        impl_->last_image_id = id;
        return core::ImageHandle{impl_->renderer_id, impl_->device_generation, id};
    });
}

Result<void> Renderer::unregisterExternalImage(core::ImageHandle image) {
    return adapterOperation<void>([&]() -> Result<void> {
        impl_->requireDevice();
        (void)impl_->imageTexture(image);
        impl_->image_registry.erase(image.value);
        return {};
    });
}

Result<ExternalFrameReceipt> Renderer::submitExternalFrame(const core::DisplayList& list,
    const ExternalRenderTarget& target, core::RenderColor clear, DisplayListOptions options) {
    return adapterOperation<ExternalFrameReceipt>([&]() -> Result<ExternalFrameReceipt> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.external_render_target)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "External rendering requires a shared graphics device"});
        if (!validFinalState(target.final_state))
            return std::unexpected(Error{ErrorCode::invalid_argument, "Unsupported external target final state"});
        const auto desc = validateExternalTexture(target.texture, true);
        validateDpi(options);
        const OffscreenTarget extent{desc.width, desc.height, Format::rgba8_unorm, clear};
        auto frame = impl_->recordDisplay(list, extent, options, nullptr, FrameOutput::external_target, false,
                                          nullptr, target.texture, target.final_state);
        return ExternalFrameReceipt{frame.fence, frame.revision, extent.width, extent.height, frame.statistics};
    });
}

Result<ExternalFrameReceipt> Renderer::submitExternalSurfaceFrame(const core::DisplayList& list,
    std::shared_ptr<gfx::Texture> acquired_backbuffer, core::RenderColor clear, DisplayListOptions options) {
    return adapterOperation<ExternalFrameReceipt>([&]() -> Result<ExternalFrameReceipt> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.external_surface_frames)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "External surface rendering requires a shared presentation-capable device"});
        const auto desc = validateExternalTexture(acquired_backbuffer, true, true);
        validateDpi(options);
        const OffscreenTarget extent{desc.width, desc.height, Format::rgba8_unorm, clear};
        auto frame = impl_->recordDisplay(list, extent, options, nullptr, FrameOutput::present, false, nullptr,
                                          {}, gfx::ResourceState::Present, std::move(acquired_backbuffer));
        return ExternalFrameReceipt{frame.fence, frame.revision, extent.width, extent.height, frame.statistics};
    });
}

Result<FrameTicket> Renderer::submitFrame(const core::DisplayList& list, OffscreenTarget target, DisplayListOptions options) {
    return adapterOperation<FrameTicket>([&]() -> Result<FrameTicket> {
        impl_->requireDevice();
        auto id = impl_->enqueue(list, target, options, nullptr);
        if (!id) return std::unexpected(std::move(id.error()));
        return FrameTicket{impl_->renderer_id, impl_->device_generation, *id};
    });
}

Result<gfx::Fence> Renderer::frameFence(FrameTicket ticket) const {
    return adapterOperation<gfx::Fence>([&]() -> Result<gfx::Fence> {
        const auto& frame = impl_->findFrame(ticket.owner_, ticket.generation_, ticket.id_);
        checked(impl_->device->checkStatus(), "Inspect frame fence device");
        return frame->fence;
    });
}

Result<OffscreenImage> Renderer::finishFrame(FrameTicket ticket, std::chrono::milliseconds timeout) {
    return adapterOperation<OffscreenImage>([&]() -> Result<OffscreenImage> {
        auto& slot = impl_->findFrame(ticket.owner_, ticket.generation_, ticket.id_);
        auto image = impl_->complete(*slot, timeout);
        slot.reset();
        return image;
    });
}

Result<void> Renderer::discardFrame(FrameTicket ticket, std::chrono::milliseconds timeout) {
    return adapterOperation<void>([&] {
        auto& slot = impl_->findFrame(ticket.owner_, ticket.generation_, ticket.id_);
        checked(impl_->device->queue().wait(slot->fence, timeout), "Wait before discarding the frame");
        slot.reset();
        return Result<void>{};
    });
}

Result<SurfaceHandle> Renderer::createSurface(Win32Surface surface, double dpi_scale) {
    return adapterOperation<SurfaceHandle>([&]() -> Result<SurfaceHandle> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.surface_frames)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "Swapchain buffers are unavailable"});
        impl_->validateDpiValue(dpi_scale);
        if (!surface.window)
            return std::unexpected(Error{ErrorCode::invalid_argument, "A valid Win32 window handle is required"});
        if (impl_->windowAlreadyAttached(surface.window))
            return std::unexpected(Error{ErrorCode::invalid_state, "Window is already attached to another surface"});
        if (impl_->last_surface_id == core::detail::serial_limit)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "Surface handle identity exhausted"});
        const gfx::Surface native{gfx::SurfaceKind::Win32, surface.window};
        checked(impl_->device->checkSurfaceSupport(native), "Check the supplied Win32 window");
        const bool suspended = (surface.width == 0 || surface.height == 0);
        const gfx::SwapChainDesc description{surface.width, surface.height, 2, false};
        std::unique_ptr<gfx::SwapChain> chain;
        if (!suspended) {
            validateGpuTarget({surface.width, surface.height});
            chain = checked(impl_->device->createSwapChain(native, description), "Create swapchain for the supplied window");
        }
        const auto id = ++impl_->last_surface_id;
        impl_->surfaces.emplace(id, AttachedSurface{id, surface.window, native, description, std::move(chain), {}, dpi_scale, 1, suspended});
        return SurfaceHandle{impl_->renderer_id, id};
    });
}

Result<SurfaceHandle> Renderer::createSurface(XcbSurface surface, double dpi_scale) {
    return adapterOperation<SurfaceHandle>([&]() -> Result<SurfaceHandle> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.surface_frames)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "Swapchain buffers are unavailable"});
        impl_->validateDpiValue(dpi_scale);
        if (!surface.connection || surface.window_id == 0)
            return std::unexpected(Error{ErrorCode::invalid_argument, "A valid XCB connection and window ID are required"});
        void* const identity_key = reinterpret_cast<void*>(static_cast<std::uintptr_t>(surface.window_id));
        if (impl_->windowAlreadyAttached(identity_key))
            return std::unexpected(Error{ErrorCode::invalid_state, "Window is already attached to another surface"});
        if (impl_->last_surface_id == core::detail::serial_limit)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "Surface handle identity exhausted"});
        const gfx::Surface native{gfx::SurfaceKind::Xcb, nullptr, surface.connection, surface.window_id};
        checked(impl_->device->checkSurfaceSupport(native), "Check the supplied XCB window");
        const bool suspended = (surface.width == 0 || surface.height == 0);
        const gfx::SwapChainDesc description{surface.width, surface.height, 2, false};
        std::unique_ptr<gfx::SwapChain> chain;
        if (!suspended) {
            validateGpuTarget({surface.width, surface.height});
            chain = checked(impl_->device->createSwapChain(native, description), "Create swapchain for the supplied XCB window");
        }
        const auto id = ++impl_->last_surface_id;
        impl_->surfaces.emplace(id, AttachedSurface{id, identity_key, native, description, std::move(chain), {}, dpi_scale, 1, suspended});
        return SurfaceHandle{impl_->renderer_id, id};
    });
}

Result<SurfaceHandle> Renderer::createSurface(MetalLayerSurface surface, double dpi_scale) {
    return adapterOperation<SurfaceHandle>([&]() -> Result<SurfaceHandle> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.surface_frames)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "Swapchain buffers are unavailable"});
        impl_->validateDpiValue(dpi_scale);
        if (!surface.metal_layer)
            return std::unexpected(Error{ErrorCode::invalid_argument, "A valid CAMetalLayer handle is required"});
        if (impl_->windowAlreadyAttached(surface.metal_layer))
            return std::unexpected(Error{ErrorCode::invalid_state, "CAMetalLayer is already attached to another surface"});
        if (impl_->last_surface_id == core::detail::serial_limit)
            return std::unexpected(Error{ErrorCode::limit_exceeded, "Surface handle identity exhausted"});
        const gfx::Surface native{gfx::SurfaceKind::MetalLayer, surface.metal_layer};
        checked(impl_->device->checkSurfaceSupport(native), "Check the supplied CAMetalLayer");
        const bool suspended = (surface.width == 0 || surface.height == 0);
        const gfx::SwapChainDesc description{surface.width, surface.height, 2, false};
        std::unique_ptr<gfx::SwapChain> chain;
        if (!suspended) {
            validateGpuTarget({surface.width, surface.height});
            chain = checked(impl_->device->createSwapChain(native, description), "Create swapchain for the supplied CAMetalLayer");
        }
        const auto id = ++impl_->last_surface_id;
        impl_->surfaces.emplace(id, AttachedSurface{id, surface.metal_layer, native, description, std::move(chain), {}, dpi_scale, 1, suspended});
        return SurfaceHandle{impl_->renderer_id, id};
    });
}

Result<SurfaceState> Renderer::surfaceState(SurfaceHandle surface) const {
    return adapterOperation<SurfaceState>([&]() -> Result<SurfaceState> {
        const auto& entry = impl_->findSurface(surface.owner_, surface.id_);
        return SurfaceState{
            entry.description.width,
            entry.description.height,
            entry.dpi_scale,
            entry.session_generation,
            entry.suspended,
            impl_->pendingFramesForSurface(entry.id),
        };
    });
}

Result<void> Renderer::resizeSurface(SurfaceHandle handle, std::uint32_t width, std::uint32_t height,
                                     std::optional<double> dpi_scale) {
    return adapterOperation<void>([&]() -> Result<void> {
        auto& surface = impl_->findSurface(handle.owner_, handle.id_, false);
        if (dpi_scale) impl_->validateDpiValue(*dpi_scale);
        checked(impl_->device->checkSurfaceSupport(surface.native), "Check the host window before resize");
        const bool next_suspended = (width == 0 || height == 0);
        if (!next_suspended) validateGpuTarget({width, height});

        if (next_suspended) {
            if (dpi_scale) surface.dpi_scale = *dpi_scale;
            if (surface.suspended && !surface.swapchain && surface.description.width == width &&
                surface.description.height == height)
                return {};
            impl_->waitSurfaceFrames(surface);
            impl_->command_cache.forgetSurface();
            surface.swapchain.reset();
            surface.description.width = width;
            surface.description.height = height;
            surface.suspended = true;
            if (surface.session_generation < core::detail::serial_limit) ++surface.session_generation;
            impl_->cancelSurfaceFrames(surface.id);
            return {};
        }

        if (!surface.suspended && surface.swapchain && surface.description.width == width &&
            surface.description.height == height) {
            if (dpi_scale) surface.dpi_scale = *dpi_scale;
            return {};
        }
        impl_->waitSurfaceFrames(surface);
        // The timing command list for this surface can still hold a reference to the old backbuffer.
        if (impl_->surface_timing && impl_->surface_timing->surface_id == surface.id)
            impl_->surface_timing.reset();
        impl_->command_cache.forgetSurface();
        auto requested = surface.description;
        requested.width = width;
        requested.height = height;
        if (surface.swapchain) {
            auto resized = surface.swapchain->resize(width, height);
            if (!resized) {
                if (resized.error().code != gfx::ErrorCode::DeviceLost && resized.error().code != gfx::ErrorCode::Timeout) {
                    auto retained = surface.swapchain->acquire();
                    const bool preserved = retained && (*retained)->description().width == surface.description.width &&
                        (*retained)->description().height == surface.description.height;
                    if (retained) retained->reset();
                    if (!preserved) {
                        surface.swapchain.reset();
                        impl_->cancelSurfaceFrames(surface.id);
                    }
                }
                return std::unexpected(sdkError("Resize swapchain buffers", resized.error()));
            }
        } else {
            surface.swapchain = checked(impl_->device->createSwapChain(surface.native, requested),
                                        "Recreate swapchain after suspend or failed resize");
        }
        surface.description = requested;
        surface.suspended = false;
        if (dpi_scale) surface.dpi_scale = *dpi_scale;
        if (surface.session_generation < core::detail::serial_limit) ++surface.session_generation;
        impl_->cancelSurfaceFrames(surface.id);
        return {};
    });
}

Result<void> Renderer::setSurfaceDpi(SurfaceHandle handle, double dpi_scale) {
    return adapterOperation<void>([&]() -> Result<void> {
        auto& surface = impl_->findSurface(handle.owner_, handle.id_, false);
        impl_->validateDpiValue(dpi_scale);
        surface.dpi_scale = dpi_scale;
        return {};
    });
}

Result<void> Renderer::retireSurfaceFrames(SurfaceHandle handle) {
    return adapterOperation<void>([&]() -> Result<void> {
        auto& surface = impl_->findSurface(handle.owner_, handle.id_, true);
        impl_->waitSurfaceFrames(surface);
        // The timing command list for this surface can still hold a reference to the old backbuffer.
        if (impl_->surface_timing && impl_->surface_timing->surface_id == surface.id)
            impl_->surface_timing.reset();
        impl_->command_cache.forgetSurface();
        impl_->cancelSurfaceFrames(surface.id);
        if (surface.session_generation < core::detail::serial_limit) ++surface.session_generation;
        return {};
    });
}

Result<void> Renderer::destroySurface(SurfaceHandle handle) {
    return adapterOperation<void>([&]() -> Result<void> {
        auto& surface = impl_->findSurface(handle.owner_, handle.id_, false);
        const auto id = surface.id;
        try {
            impl_->waitSurfaceFrames(surface);
        } catch (const SdkFailure& failure) {
            if (failure.error.code != ErrorCode::device_lost) throw;
        }
        impl_->command_cache.forgetSurface();
        impl_->cancelSurfaceFrames(id);
        impl_->surfaces.erase(id);
        if (impl_->legacy_surface_id == id) impl_->legacy_surface_id = 0;
        return {};
    });
}

Result<void> Renderer::attachSurface(Win32Surface surface) {
    return adapterOperation<void>([&]() -> Result<void> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.surface_frames)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "Swapchain buffers are unavailable"});
        if (impl_->legacy_surface_id)
            return std::unexpected(Error{ErrorCode::invalid_state, "Detach the current surface first"});
        validateGpuTarget({surface.width, surface.height});
        auto created = createSurface(surface, 1.0);
        if (!created) return std::unexpected(std::move(created.error()));
        impl_->legacy_surface_id = created->id_;
        return {};
    });
}

Result<void> Renderer::resizeSurface(std::uint32_t width, std::uint32_t height) {
    return adapterOperation<void>([&]() -> Result<void> {
        impl_->requireDevice();
        if (!impl_->legacy_surface_id)
            return std::unexpected(Error{ErrorCode::invalid_state, "Attach a surface before resizing"});
        validateGpuTarget({width, height});
        return resizeSurface(SurfaceHandle{impl_->renderer_id, impl_->legacy_surface_id}, width, height);
    });
}

Result<void> Renderer::retireSurfaceFrames() {
    return adapterOperation<void>([&]() -> Result<void> {
        auto& surface = impl_->requireLegacySurface(true);
        return retireSurfaceFrames(SurfaceHandle{impl_->renderer_id, surface.id});
    });
}

Result<void> Renderer::detachSurface() {
    return adapterOperation<void>([&]() -> Result<void> {
        impl_->requireDevice();
        if (!impl_->legacy_surface_id)
            return std::unexpected(Error{ErrorCode::invalid_state, "No surface is attached"});
        return destroySurface(SurfaceHandle{impl_->renderer_id, impl_->legacy_surface_id});
    });
}

Result<FrameTicket> Renderer::submitSurfaceFrame(SurfaceHandle handle, const core::DisplayList& list,
                                                 core::RenderColor clear, DisplayListOptions options) {
    return adapterOperation<FrameTicket>([&]() -> Result<FrameTicket> {
        auto& surface = impl_->findSurface(handle.owner_, handle.id_, true);
        auto id = impl_->enqueue(list, Impl::surfaceTarget(surface, clear), options, &surface);
        if (!id) return std::unexpected(std::move(id.error()));
        return FrameTicket{impl_->renderer_id, impl_->device_generation, *id};
    });
}

Result<FrameTicket> Renderer::submitSurfaceFrame(const core::DisplayList& list, core::RenderColor clear, DisplayListOptions options) {
    return adapterOperation<FrameTicket>([&]() -> Result<FrameTicket> {
        auto& surface = impl_->requireLegacySurface(true);
        return submitSurfaceFrame(SurfaceHandle{impl_->renderer_id, surface.id}, list, clear, options);
    });
}

Result<PresentReceipt> Renderer::presentSurface(SurfaceHandle handle, const core::DisplayList& list, core::RenderColor clear,
                                                DisplayListOptions options, bool measure_gpu) {
    return adapterOperation<PresentReceipt>([&]() -> Result<PresentReceipt> {
        const auto prepare_begin = Clock::now();
        auto& surface = impl_->findSurface(handle.owner_, handle.id_, true);
        auto frame = impl_->queuePresent(surface, list, clear, options, measure_gpu);
        const auto present_begin = Clock::now();
        checked(surface.swapchain->present(), "Present GraphicsUI backbuffer");
        const auto present_end = Clock::now();
        PresentReceipt receipt{frame.statistics, milliseconds(present_begin - prepare_begin),
                               milliseconds(present_end - present_begin), {}, {}};
        if (frame.timestamp_commands) {
            checked(impl_->device->queue().wait(frame.fence), "Wait for render timestamps");
            receipt.gpu_query_wait_cpu_ms = milliseconds(Clock::now() - present_end);
            receipt.gpu_pass_ms = checked(frame.timestamp_commands->elapsedGpuMilliseconds(), "Read render GPU duration");
            impl_->command_cache.retain(std::move(frame.timestamp_commands), frame.fence, true, impl_->options.reuse_command_lists);
        }
        return receipt;
    });
}

Result<PresentReceipt> Renderer::presentSurface(const core::DisplayList& list, core::RenderColor clear,
                                                DisplayListOptions options, bool measure_gpu) {
    return adapterOperation<PresentReceipt>([&]() -> Result<PresentReceipt> {
        auto& surface = impl_->requireLegacySurface(true);
        return presentSurface(SurfaceHandle{impl_->renderer_id, surface.id}, list, clear, options, measure_gpu);
    });
}

Result<ProfiledPresentReceipt> Renderer::presentProfiledSurface(SurfaceHandle handle, const core::DisplayList& list,
                                                               core::RenderColor clear, DisplayListOptions options, bool measure_gpu) {
    return adapterOperation<ProfiledPresentReceipt>([&]() -> Result<ProfiledPresentReceipt> {
        auto& surface = impl_->findSurface(handle.owner_, handle.id_, true);
        ProfiledPresentReceipt receipt{};
        const bool sample = measure_gpu && !impl_->surface_timing && impl_->last_frame_id < core::detail::serial_limit;
        auto frame = impl_->queuePresent(surface, list, clear, options, sample, &receipt);
        const auto begin = Clock::now();
        checked(surface.swapchain->present(), "Present GraphicsUI backbuffer");
        receipt.present_call_cpu_ms = milliseconds(Clock::now() - begin);
        receipt.statistics = frame.statistics;
        if (frame.timestamp_commands) {
            frame.id = ++impl_->last_frame_id;
            receipt.gpu_timing = FrameTicket{impl_->renderer_id, impl_->device_generation, frame.id};
            impl_->surface_timing.emplace(std::move(frame));
        }
        return receipt;
    });
}

Result<ProfiledPresentReceipt> Renderer::presentProfiledSurface(const core::DisplayList& list, core::RenderColor clear,
                                                               DisplayListOptions options, bool measure_gpu) {
    return adapterOperation<ProfiledPresentReceipt>([&]() -> Result<ProfiledPresentReceipt> {
        auto& surface = impl_->requireLegacySurface(true);
        return presentProfiledSurface(SurfaceHandle{impl_->renderer_id, surface.id}, list, clear, options, measure_gpu);
    });
}

Result<std::optional<double>> Renderer::pollSurfaceTiming(FrameTicket ticket) {
    return adapterOperation<std::optional<double>>([&]() -> Result<std::optional<double>> {
        auto& frame = impl_->findSurfaceTiming(ticket.owner_, ticket.generation_, ticket.id_);
        const auto complete = checked(impl_->device->queue().completedValue(), "Poll surface timing fence");
        if (complete < frame.fence.value) return std::nullopt;
        const auto elapsed = checked(frame.timestamp_commands->elapsedGpuMilliseconds(), "Read render GPU duration");
        impl_->command_cache.retain(std::move(frame.timestamp_commands), frame.fence, true, impl_->options.reuse_command_lists);
        impl_->surface_timing.reset();
        return elapsed;
    });
}

Result<void> Renderer::discardSurfaceTiming(FrameTicket ticket) {
    return adapterOperation<void>([&]() -> Result<void> {
        impl_->findSurfaceTiming(ticket.owner_, ticket.generation_, ticket.id_);
        // Submitted SDK batches retain the query heap and readback buffer through the fence.
        impl_->surface_timing.reset();
        return {};
    });
}

Result<RendererResourceStatistics> Renderer::resourceStatistics() const {
    return adapterOperation<RendererResourceStatistics>([&]() -> Result<RendererResourceStatistics> {
        impl_->requireDevice();
        auto native = checked(impl_->device->resourceStatistics(), "Inspect native renderer resources");
        // At a drained checkpoint retire the cached recording's external references,
        // leaving only the empty list and its private allocator/descriptor/query objects.
        if (impl_->options.reuse_command_lists && !native.pendingSubmissions && impl_->command_cache.prepareCompleted(*impl_->device))
            native = checked(impl_->device->resourceStatistics(), "Inspect native renderer resources after command reset");
        RendererResourceStatistics result{impl_->device_generation, 0, 0, native.pendingSubmissions,
                                         native.uniqueResources, native.resourceAllocationBytes};
        for (const auto& frame : impl_->pending) {
            if (!frame) continue;
            ++result.pending_frames;
            if (frame->surface) ++result.pending_surface_frames;
        }
        impl_->upload_pool.statistics(result);
        impl_->command_cache.statistics(result);
        for (const auto& entry : impl_->geometry_cache) if (entry) {
            ++result.retained_geometry_entries;
            result.retained_geometry_bytes += entry->bytes;
        }
        result.active_surfaces = impl_->surfaces.size();
        return result;
    });
}

Result<void> Renderer::recoverDevice() {
    return adapterOperation<void>([&] {
        impl_->requireDevice();
        impl_->rebuildLostDevice();
        return Result<void>{};
    });
}

Result<void> Renderer::replaceExternalContext(ExternalDeviceContext context) {
    return adapterOperation<void>([&] {
        impl_->requireDevice();
        impl_->replaceExternal(std::move(context));
        return Result<void>{};
    });
}

Result<void> Renderer::removeDeviceForTesting() {
    return adapterOperation<void>([&]() -> Result<void> {
        impl_->requireDevice();
        if (!impl_->selection.capabilities.device_loss_testing)
            return std::unexpected(Error{ErrorCode::unsupported_capability, "Explicit native removal testing is unavailable"});
        checked(impl_->device->removeForTesting(), "Remove the current test device");
        return {};
    });
}

} // namespace graphics_ui::sdk
