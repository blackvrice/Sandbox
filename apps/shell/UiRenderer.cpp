#include "apps/shell/UiRenderer.hpp"

#include "apps/shell/GraphicsUiGpuLayer.hpp"
#include <format>
#include <utility>

#include "foundation/log/Log.hpp"
#include "render/imgui/ImGuiRenderer.hpp"
#include "render/renderer/TextureOverlayPass.hpp"
#include "render/rhi/RenderDevice.hpp"

namespace sbx::appshell {
namespace {

// 바탕 — 클라이언트의 메뉴 바탕과 같은 색 (RGB 32,34,38 — ADR-0216). 작업 공간이 그 위를 덮는다
constexpr rhi::ClearColor kClear{32.f / 255.f, 34.f / 255.f, 38.f / 255.f, 1.f};

class RhiUiRenderer final : public UiRenderer {
public:
    RhiUiRenderer(std::unique_ptr<rhi::IRenderDevice> dev, std::unique_ptr<rhi::ISwapChain> sc, std::unique_ptr<rhi::ICommandList> list)
        : m_dev(std::move(dev)), m_swapChain(std::move(sc)), m_list(std::move(list)), m_overlay(std::make_unique<render::TextureOverlayPass>(*m_dev)) {}

    ~RhiUiRenderer() override {
        m_dev->waitIdle();
        m_gui.reset(); // ImGui 렌더러에 건 텍스처를 먼저 놓는다
        m_overlay.reset();
        m_ui.reset();
        m_list.reset();
        m_swapChain.reset(); // 장치보다 먼저
        const rhi::DeviceStats s = m_dev->stats();
        if (s.debugLayerActive) {
            log::info("render", "Debug Layer 경고 {} · 오류 {}", s.debugWarnings, s.debugErrors);
        }
    }

    void resize(u32 width, u32 height) override { m_swapChain->resize(width, height); }

    bool attachImGui(ImGuiIO& io, ImGuiPlatformIO& platformIo) override {
        m_gui.reset(); // ImGui 없이 만든 층이면 다시 (다음 graphicsUi 가 ImGui 에 거는 층을)
        m_guiTried = false;
        auto ui = std::make_unique<render::ImGuiRenderer>(*m_dev);
        if (auto r = ui->init(m_swapChain->format(), io, platformIo); !r) {
            log::warn("render", "UI 를 그리지 않는다: {}", r.error().describe());
            return false;
        }
        m_ui = std::move(ui);
        return true;
    }

    void detachImGui(ImGuiPlatformIO& platformIo) override {
        m_gui.reset();
        m_guiTried = false;
        if (m_ui) {
            m_ui->shutdown(platformIo);
            m_dev->waitIdle();
            m_ui.reset();
        }
    }

    void render(ImDrawData* ui, const GpuLayerFrame* layer) override {
        m_dev->beginFrame();
        const rhi::AcquireResult acq = m_swapChain->acquire();
        if (acq.skip) {
            m_dev->endFrame();
            return;
        }
        rhi::ICommandList& cl = *m_list;
        cl.begin();
        const rhi::ResourceBarrier toTarget{acq.backbuffer, rhi::ResourceState::Present, rhi::ResourceState::RenderTarget};
        cl.barrier({&toTarget, 1});
        rhi::RenderPassDesc pass;
        pass.colorCount = 1;
        pass.colors[0] = {acq.backbuffer, rhi::LoadOp::Clear, rhi::StoreOp::Store, kClear};
        pass.debugLabel = "UI Clear";
        cl.beginRenderPass(pass);
        if (layer != nullptr && layer->target.valid() && m_overlay) {
            // ImGui 없이 그린 GPU 층 (ADR-0285) — 지운 바탕 위에 곱하지 않은 알파로. 층 텍스처는 SdkRenderer 가 ShaderRead 로 두었다
            const rhi::Extent2D extent = m_swapChain->extent();
            Expected<void> ready = m_overlay->init(m_swapChain->format()); // 같은 형식이면 아무 일도 하지 않는다
            if (ready) {
                ready = m_overlay->record(cl, layer->target, extent.width, extent.height);
            }
            if (!ready && !m_overlayWarned) {
                m_overlayWarned = true;
                log::warn("render", "GraphicsUI 층을 창에 놓지 못했다: {}", ready.error().describe());
            }
        }
        cl.endRenderPass();
        if (m_ui && ui != nullptr) {
            m_ui->record(cl, acq.backbuffer, ui);
        }
        const rhi::ResourceBarrier toPresent{acq.backbuffer, rhi::ResourceState::RenderTarget, rhi::ResourceState::Present};
        cl.barrier({&toPresent, 1});
        cl.end();
        rhi::ICommandList* lists[] = {&cl};
        m_dev->queue(rhi::QueueType::Graphics).submit(lists);
        m_swapChain->present();
        m_dev->endFrame();
    }

    GraphicsUiGpuLayer* graphicsUi() override {
        if (!m_guiTried) {
            m_guiTried = true;
            auto made = GraphicsUiGpuLayer::create(*m_dev, m_ui.get());
            if (made) {
                m_gui = std::move(*made);
            } else {
                log::info("render", "GraphicsUI GPU 층 없음 — 과도기 ImGui 브리지로 그린다: {}", made.error().describe());
            }
        }
        return m_gui.get();
    }

    [[nodiscard]] std::string status() const override {
        const rhi::DeviceCaps& c = m_dev->caps();
        return std::format("{}{} · {}", rhi::backendName(c.backend), c.softwareAdapter ? " (소프트웨어)" : "", c.adapterName);
    }

private:
    std::unique_ptr<rhi::IRenderDevice> m_dev; // 마지막에 파괴
    std::unique_ptr<rhi::ISwapChain> m_swapChain;
    std::unique_ptr<rhi::ICommandList> m_list;
    std::unique_ptr<render::ImGuiRenderer> m_ui;
    std::unique_ptr<GraphicsUiGpuLayer> m_gui; // 처음 graphicsUi() 에서 (UI-R1-10, ADR-0282)
    bool m_guiTried = false;
    std::unique_ptr<render::TextureOverlayPass> m_overlay; // ImGui 없는 창의 층 놓기 (ADR-0285)
    bool m_overlayWarned = false;
};

} // namespace

Expected<std::unique_ptr<UiRenderer>> createUiRenderer(platform::IWindow& window, bool vsync) {
    rhi::DeviceDesc dd;
    auto dev = rhi::createRenderDevice(dd);
    if (!dev) {
        return std::unexpected(dev.error());
    }
    const platform::Extent2D fb = window.framebufferSize();
    rhi::SwapChainDesc sd;
    sd.width = fb.width;
    sd.height = fb.height;
    sd.vsync = vsync;
    auto sc = (*dev)->createSwapChain(window.nativeHandle(), sd);
    if (!sc) {
        return std::unexpected(sc.error());
    }
    auto list = (*dev)->createCommandList(rhi::QueueType::Graphics);
    if (!list) {
        return makeError(ErrorCode::Unsupported, "커맨드 리스트를 만들 수 없다");
    }
    return std::unique_ptr<UiRenderer>(std::make_unique<RhiUiRenderer>(std::move(*dev), std::move(*sc), std::move(list)));
}

} // namespace sbx::appshell
