#include "render/renderer/TextureOverlayPass.hpp"

#include <cstring>

#include "render/generated/BasicTextureShader.hpp"

namespace sbx::render {
namespace {

namespace textured = shaders::basic_texture;

struct Vertex {
    f32 x, y;
    f32 u, v;
};

// 타깃 전체: NDC 좌상단 (-1, 1) = uv (0, 0) — 두 삼각형
constexpr Vertex kQuad[] = {{-1, -1, 0, 1}, {1, -1, 1, 1}, {1, 1, 1, 0}, {-1, -1, 0, 1}, {1, 1, 1, 0}, {-1, 1, 0, 0}};

} // namespace

TextureOverlayPass::~TextureOverlayPass() {
    destroyAll();
}

void TextureOverlayPass::destroyAll() {
    m_dev.destroy(m_group); // 무효 핸들은 아무 일도 하지 않는다 · 쓰는 중인 것은 장치가 프레임 뒤에 놓는다
    m_dev.destroy(m_quad);
    m_dev.destroy(m_sampler);
    m_dev.destroy(m_pipeline);
    m_dev.destroy(m_layout);
    m_dev.destroy(m_vs);
    m_dev.destroy(m_ps);
    m_group = {};
    m_groupTexture = {};
    m_quad = {};
    m_sampler = {};
    m_pipeline = {};
    m_layout = {};
    m_vs = {};
    m_ps = {};
    m_format = rhi::Format::Unknown;
}

Expected<void> TextureOverlayPass::init(rhi::Format target) {
    if (m_pipeline.valid() && m_format == target) {
        return {};
    }
    destroyAll();
    m_vs = m_dev.createShader({textured::vs(), &textured::reflection()});
    m_ps = m_dev.createShader({textured::ps(), &textured::reflection()});
    const rhi::ShaderReflection* refl[] = {&textured::reflection()};
    rhi::BindGroupLayoutDesc ld = rhi::layoutFromReflection(refl, textured::kColorTextureGroup);
    ld.debugName = "texture overlay";
    m_layout = m_dev.createBindGroupLayout(ld);
    if (!m_vs.valid() || !m_ps.valid() || !m_layout.valid()) {
        destroyAll();
        return makeError(ErrorCode::Unknown, "텍스처 덮기: 셰이더 · 레이아웃을 만들지 못했다");
    }
    rhi::GraphicsPipelineDesc pd;
    pd.vertexShader = m_vs;
    pd.pixelShader = m_ps;
    pd.vertexBuffers = {{sizeof(Vertex)}};
    pd.attributes = {{"POSITION", 0, 0, rhi::Format::RG32Float, 0, 0}, {"TEXCOORD", 0, 1, rhi::Format::RG32Float, 8, 0}};
    pd.colorFormats[0] = target;
    pd.blend = rhi::BlendMode::Alpha; // 곱하지 않은 알파 — 투명한 곳은 아래 (지운 바탕) 가 비친다
    pd.bindGroupLayouts[textured::kColorTextureGroup] = m_layout;
    pd.debugName = "texture overlay";
    m_pipeline = m_dev.createGraphicsPipeline(pd);
    rhi::SamplerDesc sd;
    sd.filter = rhi::Filter::Nearest;
    sd.mipFilter = rhi::Filter::Nearest;
    sd.address = rhi::AddressMode::Clamp;
    sd.debugName = "texture overlay";
    m_sampler = m_dev.createSampler(sd);
    rhi::BufferDesc bd;
    bd.size = sizeof(kQuad);
    bd.usage = rhi::BufferUsage::Vertex;
    bd.memory = rhi::MemoryType::Upload;
    bd.debugName = "texture overlay quad";
    m_quad = m_dev.createBuffer(bd);
    std::byte* cpu = m_quad.valid() ? m_dev.map(m_quad) : nullptr;
    if (!m_pipeline.valid() || !m_sampler.valid() || cpu == nullptr) {
        destroyAll();
        return makeError(ErrorCode::Unknown, "텍스처 덮기: 파이프라인 · 표본기 · 정점 버퍼를 만들지 못했다");
    }
    std::memcpy(cpu, kQuad, sizeof(kQuad));
    m_format = target;
    return {};
}

Expected<void> TextureOverlayPass::record(rhi::ICommandList& cl, rhi::RhiTexture texture, u32 width, u32 height) {
    if (!m_pipeline.valid()) {
        return makeError(ErrorCode::InvalidArgument, "텍스처 덮기: init 전");
    }
    if (!texture.valid() || width == 0 || height == 0) {
        return makeError(ErrorCode::InvalidArgument, "텍스처 덮기: 텍스처 · 크기가 없다");
    }
    if (!m_group.valid() || m_groupTexture != texture) {
        m_dev.destroy(m_group);
        rhi::BindGroupDesc gd;
        gd.layout = m_layout;
        gd.entries = {{textured::kColorTextureBinding, {}, 0, 0, 0, texture, {}},
                      {textured::kColorSamplerBinding, {}, 0, 0, 0, {}, m_sampler}};
        gd.debugName = "texture overlay";
        m_group = m_dev.createBindGroup(gd);
        m_groupTexture = texture;
        if (!m_group.valid()) {
            m_groupTexture = {};
            return makeError(ErrorCode::Unknown, "텍스처 덮기: 바인드 그룹을 만들지 못했다");
        }
    }
    cl.setViewport({0.f, 0.f, static_cast<f32>(width), static_cast<f32>(height), 0.f, 1.f});
    cl.setScissor({0, 0, width, height});
    cl.setPipeline(m_pipeline);
    cl.setBindGroup(textured::kColorTextureGroup, m_group);
    cl.setVertexBuffer(0, m_quad);
    cl.draw(6);
    return {};
}

} // namespace sbx::render
