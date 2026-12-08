#pragma once

#include <string_view>

// P11-06: GraphicsSDK::Core Metal 백엔드(ShaderFormat::MSL)용 2D/3D UI 공통 셰이더다.
// D3D12(HLSL) 및 Vulkan(SPIR-V)와 동일한 픽셀 수식·UV 센티넬·알파 블렌딩 계약을 구현한다.
// GraphicsSDK 규약: vertex entry = gfx_vertex, fragment entry = gfx_fragment,
// vertex attributes = [[attribute(0..2)]], fragment textures = [[texture(0..2)]].

namespace graphics_ui::sdk::detail::msl {

inline constexpr std::string_view depth_vs = R"msl(
#include <metal_stdlib>
using namespace metal;
struct VertexIn {
    float4 position [[attribute(0)]];
    float4 color    [[attribute(1)]];
};
struct VertexOut {
    float4 position [[position]];
    float4 color;
};
vertex VertexOut gfx_vertex(VertexIn in [[stage_in]]) {
    VertexOut out;
    out.position = in.position;
    out.color = in.color;
    return out;
}
)msl";

inline constexpr std::string_view depth_ps = R"msl(
#include <metal_stdlib>
using namespace metal;
struct FragmentIn {
    float4 position [[position]];
    float4 color;
};
fragment float4 gfx_fragment(FragmentIn in [[stage_in]]) {
    return in.color;
}
)msl";

inline constexpr std::string_view geometry_vs = R"msl(
#include <metal_stdlib>
using namespace metal;
struct VertexIn {
    float2 position [[attribute(0)]];
    float2 uv       [[attribute(1)]];
    float4 color    [[attribute(2)]];
};
struct VertexOut {
    float4 position [[position]];
    float2 uv;
    float4 color;
};
vertex VertexOut gfx_vertex(VertexIn in [[stage_in]]) {
    VertexOut out;
    out.position = float4(in.position, 0.0, 1.0);
    out.uv = in.uv;
    out.color = in.color;
    return out;
}
)msl";

inline constexpr std::string_view solid_ps = R"msl(
#include <metal_stdlib>
using namespace metal;
struct FragmentIn {
    float4 position [[position]];
    float2 uv;
    float4 color;
};
fragment float4 gfx_fragment(FragmentIn in [[stage_in]]) {
    return in.color;
}
)msl";

inline constexpr std::string_view textured_ps = R"msl(
#include <metal_stdlib>
using namespace metal;
struct FragmentIn {
    float4 position [[position]];
    float2 uv;
    float4 color;
};
fragment float4 gfx_fragment(
    FragmentIn in [[stage_in]],
    texture2d<float> image [[texture(0)]]) {
    constexpr sampler pointClamp(mag_filter::nearest, min_filter::nearest, address::clamp_to_edge);
    return image.sample(pointClamp, in.uv) * in.color;
}
)msl";

inline constexpr std::string_view opaque_viewport_ps = R"msl(
#include <metal_stdlib>
using namespace metal;
struct FragmentIn {
    float4 position [[position]];
    float2 uv;
    float4 color;
};
fragment float4 gfx_fragment(
    FragmentIn in [[stage_in]],
    texture2d<float> image [[texture(0)]]) {
    constexpr sampler pointClamp(mag_filter::nearest, min_filter::nearest, address::clamp_to_edge);
    return image.sample(pointClamp, float2(-3.0 - in.uv.x, in.uv.y), level(0.0));
}
)msl";

inline constexpr std::string_view accumulate_ps = R"msl(
#include <metal_stdlib>
using namespace metal;
struct FragmentIn {
    float4 position [[position]];
    float2 uv;
    float4 color;
};
struct Accumulated {
    float4 color        [[color(0)]];
    float4 opacity      [[color(1)]];
    float4 transmission [[color(2)]];
};
fragment Accumulated gfx_fragment(FragmentIn in [[stage_in]]) {
    float4 color = in.color;
    if (in.uv.x <= -6.0) color.a *= saturate(min(in.uv.x + 8.0, in.uv.y));
    Accumulated out;
    out.color = color;
    out.opacity = float4(1.0, 0.0, 0.0, color.a);
    out.transmission = float4(0.0, 0.0, 0.0, color.a * (2.0 - color.a));
    return out;
}
)msl";

inline constexpr std::string_view glyph_ps = R"msl(
#include <metal_stdlib>
using namespace metal;
struct FragmentIn {
    float4 position [[position]];
    float2 uv;
    float4 color;
};
struct Accumulated {
    float4 color        [[color(0)]];
    float4 opacity      [[color(1)]];
    float4 transmission [[color(2)]];
};
fragment Accumulated gfx_fragment(
    FragmentIn in [[stage_in]],
    texture2d<float> image [[texture(0)]]) {
    float4 color = in.color;
    if (in.uv.x <= -6.0) color.a *= saturate(min(in.uv.x + 8.0, in.uv.y));
    if (in.uv.x >= 0.0) color.a *= image.read(uint2(int2(in.uv))).a;
    Accumulated out;
    out.color = color;
    out.opacity = float4(1.0, 0.0, 0.0, color.a);
    out.transmission = float4(0.0, 0.0, 0.0, color.a * (2.0 - color.a));
    return out;
}
)msl";

inline constexpr std::string_view viewport_ps = R"msl(
#include <metal_stdlib>
using namespace metal;
struct FragmentIn {
    float4 position [[position]];
    float2 uv;
    float4 color;
};
struct Accumulated {
    float4 color        [[color(0)]];
    float4 opacity      [[color(1)]];
    float4 transmission [[color(2)]];
};
static inline Accumulated pack_accumulated(float4 color) {
    Accumulated out;
    out.color = color;
    out.opacity = float4(1.0, 0.0, 0.0, color.a);
    out.transmission = float4(0.0, 0.0, 0.0, color.a * (2.0 - color.a));
    return out;
}
fragment Accumulated gfx_fragment(
    FragmentIn in [[stage_in]],
    texture2d<float> image [[texture(0)]],
    texture2d<float> opacity [[texture(1)]]) {
    constexpr sampler pointClamp(mag_filter::nearest, min_filter::nearest, address::clamp_to_edge);
    if (in.uv.x <= -2.0 && in.uv.x > -6.0) {
        return pack_accumulated(image.sample(pointClamp, float2(-3.0 - in.uv.x, in.uv.y), level(0.0)));
    }
    float4 color = in.color;
    if (in.uv.x <= -6.0) color.a *= saturate(min(in.uv.x + 8.0, in.uv.y));
    if (in.uv.x >= 0.0) color.a *= opacity.read(uint2(int2(in.uv))).a;
    return pack_accumulated(color);
}
)msl";

inline constexpr std::string_view image_ps = R"msl(
#include <metal_stdlib>
using namespace metal;
struct FragmentIn {
    float4 position [[position]];
    float2 uv;
    float4 color;
};
struct Accumulated {
    float4 color        [[color(0)]];
    float4 opacity      [[color(1)]];
    float4 transmission [[color(2)]];
};
static inline float selectTexel(float value) {
    float boundary = round(value);
    float tolerance = max(1.0f, abs(value)) * (4.0f * 1.1920928955078125e-7f);
    return floor(abs(value - boundary) <= tolerance ? boundary : value);
}
fragment Accumulated gfx_fragment(
    FragmentIn in [[stage_in]],
    texture2d<float> image [[texture(0)]]) {
    uint w = image.get_width();
    uint h = image.get_height();
    float2 texel = saturate(in.uv) * float2(float(w), float(h));
    int2 pixel = clamp(int2(selectTexel(texel.x), selectTexel(texel.y)), int2(0, 0), int2(int(w) - 1, int(h) - 1));
    float4 color = image.read(uint2(pixel)) * in.color;
    Accumulated out;
    out.color = color;
    out.opacity = float4(1.0, 0.0, 0.0, color.a);
    out.transmission = float4(0.0, 0.0, 0.0, color.a * (2.0 - color.a));
    return out;
}
)msl";

inline constexpr std::string_view resolve_ps = R"msl(
#include <metal_stdlib>
using namespace metal;
struct FragmentIn {
    float4 position [[position]];
    float2 uv;
    float4 color;
};
fragment float4 gfx_fragment(
    FragmentIn in [[stage_in]],
    texture2d<float> image [[texture(0)]],
    texture2d<float> opacity [[texture(1)]],
    texture2d<float> transmittance [[texture(2)]]) {
    uint2 pixel = uint2(int2(in.position.xy));
    float coverage = opacity.read(pixel).r;
    float alpha = coverage > 0.5 ? 1.0 - sqrt(max(transmittance.read(pixel).r, 0.0)) : coverage;
    float3 rgb = coverage > 0.0 ? saturate(image.read(pixel).rgb / coverage) : in.color.rgb;
    return float4(rgb, alpha);
}
)msl";

} // namespace graphics_ui::sdk::detail::msl
