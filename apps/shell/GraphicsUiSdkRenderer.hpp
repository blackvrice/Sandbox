#pragma once
// GraphicsUI 의 GPU 렌더러 (GraphicsUI::SdkRenderer) 를 Genesyra 의 렌더 장치 위에서 (GUI-UP-01, ADR-0256).
//
// 업스트림 EXTERNAL 모드: 렌더러가 새 장치 · 큐 · 스왑체인을 만들지 않고 Genesyra 의 GraphicsSDK 장치 (강한 참조 — GraphicsSdkUiBridge) 와
// 그 그래픽 큐를 빌린다. 한 프레임 = DisplayList (UI 단위) 를 Genesyra 가 만든 RGBA8 렌더 타깃 텍스처에 통째로 그린다 (clear 로 지우고) —
// 렌더러가 자기 명령 목록을 같은 큐에 제출하고, 끝나면 텍스처는 셰이더 읽기 상태다 (Genesyra 의 상태 추적도 맞춘다). 같은 큐라 뒤에
// 제출하는 Genesyra 프레임 (합성 — 그 텍스처를 읽는 패스) 은 순서가 보장된다.
//
// 백엔드 = 장치의 것 (ADR-0282 · 0286): D3D12 · Vulkan · Metal (업스트림 외부 장치 경로). 업스트림이 거절하면 create 가 Unsupported —
// 그 창은 UI 없이 (ADR-0289 — 대체 길 없음). 글자 (registerFont) 는 업스트림의 글리프 공급자가 있는 곳만 — Windows (DirectWrite) ·
// macOS (CoreText). D3D12 밖은 미검증 (사용자 결정 — 업스트림 검증 뒤). 창 합성은 GraphicsUiGpuLayer (UI-R1-10).
// 스레드: 만든 스레드에서만 (업스트림 계약 — UI 스레드).

#include <memory>
#include <span>
#include <string>
#include <string_view>

#include <graphics-ui/core/render.hpp>

#include "foundation/types/Error.hpp"
#include "render/rhi/RenderDevice.hpp"

namespace sbx::appshell {

struct SdkUiFrame {
    u32 width = 0;
    u32 height = 0;
    u64 treeRevision = 0;
    u32 drawCalls = 0;
    u32 submissions = 0;
};

class GraphicsUiSdkRenderer {
public:
    // device 가 GraphicsSDK 어댑터가 아니거나, 업스트림이 그 백엔드의 외부 장치를 받지 않거나 (Metal), 이 빌드에 SDK 렌더러가 없으면 Unsupported
    [[nodiscard]] static Expected<std::unique_ptr<GraphicsUiSdkRenderer>> create(rhi::IRenderDevice& device);
    ~GraphicsUiSdkRenderer();
    GraphicsUiSdkRenderer(const GraphicsUiSdkRenderer&) = delete;
    GraphicsUiSdkRenderer& operator=(const GraphicsUiSdkRenderer&) = delete;

    // DrawText 의 FontId → 시스템 글꼴 이름 (DirectWrite). 등록하지 않은 글꼴의 글자는 렌더러가 거절한다
    Expected<void> registerFont(graphics_ui::core::FontId id, std::string_view family);

    // list (UI 단위) 를 target 에 그린다 — scale = 픽셀 / UI 단위. target = 이 장치의 RGBA8 텍스처 (RenderTarget | ShaderResource),
    // 내용 전체를 clear 로 지우고 그린다. 성공하면 target 은 ShaderRead
    Expected<SdkUiFrame> render(const graphics_ui::core::DisplayList& list, rhi::RhiTexture target,
                                graphics_ui::core::RenderColor clear, f32 scale);

    // DrawImage 가 쓸 그림 (ADR-0283) — 곱하지 않은 RGBA8 (줄 = width × 4) 을 이 장치의 텍스처로 올려 건다 (업스트림
    // registerExternalImage). GraphicsSDK 로 직접 올린다 (SdkRenderer 의 프레임처럼 RHI 밖 — RHI 의 프레임 · 업로드 링 bookkeeping 을
    // 건드리지 않는다), 같은 그래픽 큐라 뒤의 그리기가 업로드 뒤. 반환 핸들은 이 렌더러에서만 뜻이 있다
    [[nodiscard]] Expected<graphics_ui::core::ImageHandle> uploadImage(u32 width, u32 height, std::span<const u8> rgba);
    // 등록을 풀고 텍스처를 놓는다 (GPU 가 쓰는 동안은 큐가 참조를 쥔다 — 업스트림 레코딩 계약)
    void releaseImage(const graphics_ui::core::ImageHandle& image);
    [[nodiscard]] usize images() const noexcept;

    [[nodiscard]] std::string status() const; // "GraphicsUI SdkRenderer · D3D12 · <어댑터>"

private:
    struct Impl;
    explicit GraphicsUiSdkRenderer(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> m_impl;
};

} // namespace sbx::appshell
