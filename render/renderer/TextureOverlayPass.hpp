#pragma once
// 텍스처 하나를 타깃 전체에 덮어 그린다 (ADR-0285) — GraphicsUI GPU 층 (SdkRenderer 가 그린 창 크기 RGBA8) 을 ImGui 없이 창의 백버퍼에
// 놓는다. 셰이더는 basic_texture (shaders/basic_texture.hlsl — 위치 · UV 를 그대로, 텍스처 표본), 혼합은 곱하지 않은 알파 (BlendMode::Alpha —
// SdkRenderer 의 resolve 결과가 곱하지 않은 RGBA, ImGui 이미지로 놓을 때와 같은 합성). 표본은 가장 가까운 픽셀 (1:1 — 텍스처 크기 = 타깃
// 크기, 다르면 늘린다).
// 쓰는 법: init (타깃 형식마다 한 번) → 렌더 패스 안에서 record (텍스처는 ShaderRead). 텍스처가 바뀌면 바인드 그룹을 다시 만든다 (앞 것은
// 장치의 지연 해제). 스레드: 장치를 쓰는 스레드 하나.

#include "foundation/types/Error.hpp"
#include "render/rhi/RenderDevice.hpp"

namespace sbx::render {

class TextureOverlayPass {
public:
    explicit TextureOverlayPass(rhi::IRenderDevice& device) noexcept : m_dev(device) {}
    ~TextureOverlayPass();
    TextureOverlayPass(const TextureOverlayPass&) = delete;
    TextureOverlayPass& operator=(const TextureOverlayPass&) = delete;

    // 타깃 형식의 파이프라인. 같은 형식이면 아무 일도 하지 않는다
    [[nodiscard]] Expected<void> init(rhi::Format target);
    [[nodiscard]] bool ready() const noexcept { return m_pipeline.valid(); }

    // 열린 렌더 패스 (init 의 형식 · width × height) 에 texture 를 덮어 그린다
    [[nodiscard]] Expected<void> record(rhi::ICommandList& cl, rhi::RhiTexture texture, u32 width, u32 height);

private:
    void destroyAll();
    rhi::IRenderDevice& m_dev;
    rhi::Format m_format = rhi::Format::Unknown;
    rhi::RhiShader m_vs, m_ps;
    rhi::RhiBindGroupLayout m_layout;
    rhi::RhiPipeline m_pipeline;
    rhi::RhiSampler m_sampler;
    rhi::RhiBuffer m_quad;
    rhi::RhiBindGroup m_group;
    rhi::RhiTexture m_groupTexture; // m_group 이 가리키는 텍스처
};

} // namespace sbx::render
