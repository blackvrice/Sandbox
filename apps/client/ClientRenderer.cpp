// GenesyraClient 렌더러 (IFrameRenderer). docs/06-RENDERING.md 8장, ADR-0020.
//   RenderWorld 가 오면(InWorld) render::Renderer 로 — AssetManager 아틀라스 스프라이트 (Phase 8A)
//   없으면(홈 · 메뉴 · 오류 화면) 고정 바탕색으로 지우고 UI 만 (ADR-0216)
//   UI = GraphicsUI GPU 층 (ImGui 없이 — ADR-0288): 월드 · 바탕 뒤에 그 텍스처를 덮는다 (TextureOverlayPass)
#include <chrono>
#include <format>

#include "apps/client/FrameRenderer.hpp"
#include "apps/shell/GraphicsUiGpuLayer.hpp"
#include "foundation/log/Log.hpp"
#include "render/asset/AssetManager.hpp"
#include "render/renderer/Renderer.hpp"
#include "render/renderer/TextureOverlayPass.hpp"
#include "render/rhi/RenderDevice.hpp"

namespace sbx::client {
namespace {

using Clock = std::chrono::steady_clock;

// 월드가 없는 화면 (홈 · 메뉴 · 오류) 의 바탕 — 창 클래스 바탕 (Win32Window) 과 같은 색 RGB 32,34,38. 데모 삼각형 · 도는 색은
// 지웠다 (ADR-0216 — 셰이더 · 파이프라인 검증은 sbx_render_tests 의 test_rhi_draw 가 한다)
constexpr rhi::ClearColor kMenuClear{32.f / 255.f, 34.f / 255.f, 38.f / 255.f, 1.f};

class ClientRenderer final : public IFrameRenderer {
public:
    ClientRenderer(std::unique_ptr<rhi::IRenderDevice> dev, std::unique_ptr<rhi::ISwapChain> sc,
                   std::unique_ptr<rhi::ICommandList> list, const RendererOptions& options)
        : m_dev(std::move(dev)), m_swapChain(std::move(sc)), m_list(std::move(list)),
          m_overlay(std::make_unique<render::TextureOverlayPass>(*m_dev)), m_fpsStart(Clock::now()) {
        render::AssetManagerDesc ad;
        ad.root = options.assetRoot;
        m_assets = std::make_unique<render::AssetManager>(*m_dev, options.jobs, ad);
        if (auto r = m_assets->init(); !r) {
            log::warn("render", "스프라이트 아틀라스 없이 계속합니다: {}", r.error().describe());
            return;
        }
        m_renderer = std::make_unique<render::Renderer>(*m_dev, *m_assets);
        if (auto r = m_renderer->init(m_swapChain->format()); !r) {
            log::warn("render", "월드를 지우기만 합니다: {}", r.error().describe());
            m_renderer.reset();
        }
    }

    ~ClientRenderer() override {
        m_dev->waitIdle();
        m_gui.reset();
        m_overlay.reset();
        m_renderer.reset();
        m_assets.reset();
        m_list.reset();
        m_swapChain.reset(); // 디바이스보다 먼저
        const rhi::DeviceStats s = m_dev->stats();
        if (s.debugLayerActive) {
            log::info("render", "Debug Layer 경고 {} · 오류 {}", s.debugWarnings, s.debugErrors);
        }
    }

    void resize(u32 width, u32 height) override { m_swapChain->resize(width, height); }

    [[nodiscard]] render::AssetManager* assets() noexcept override {
        return m_assets && m_assets->atlas().valid() ? m_assets.get() : nullptr;
    }

    appshell::GraphicsUiGpuLayer* graphicsUi() override {
        if (!m_guiTried) { // 처음 부를 때 (UI 가 있는 실행 — --no-ui 는 만들지 않는다)
            m_guiTried = true;
            auto made = appshell::GraphicsUiGpuLayer::create(*m_dev, nullptr);
            if (made) {
                m_gui = std::move(*made);
            } else {
                log::warn("render", "GraphicsUI GPU 층 없음 — UI 를 그리지 않는다: {}", made.error().describe());
            }
        }
        return m_gui.get();
    }

    [[nodiscard]] FrameRendererInfo info() const override {
        const rhi::DeviceCaps& c = m_dev->caps();
        FrameRendererInfo i;
        i.backend = std::string(rhi::backendName(c.backend));
        i.adapter = c.adapterName;
        i.software = c.softwareAdapter;
        i.vsync = m_swapChain->vsync();
        i.fps = m_fps;
        i.drewWorld = m_drewWorld;
        if (m_renderer) {
            i.world = m_renderer->stats();
        }
        i.ui = m_uiStats;
        i.device = m_dev->stats();
        return i;
    }

    void render(f64 /*timeSeconds*/, const render::RenderWorld* world, const appshell::GpuLayerFrame* ui) override {
        m_dev->beginFrame();
        const rhi::AcquireResult acq = m_swapChain->acquire();
        if (acq.skip) {
            m_dev->endFrame();
            return;
        }
        rhi::ICommandList& cl = *m_list;
        cl.begin();
        const rhi::ResourceBarrier toTarget{acq.backbuffer, rhi::ResourceState::Present,
                                            rhi::ResourceState::RenderTarget};
        cl.barrier({&toTarget, 1});
        m_drewWorld = world != nullptr && m_renderer != nullptr;
        m_uiStats = {};
        // GraphicsUI 층 (ADR-0288) — 월드 패스 뒤 자기 패스 (Load) 에서 덮는다. 층 텍스처는 SdkRenderer 가 ShaderRead 로 두었다
        const auto drawUi = [&](rhi::ICommandList& c) {
            if (ui == nullptr || !ui->target.valid() || !m_overlay) {
                return;
            }
            const rhi::Extent2D extent = m_swapChain->extent();
            Expected<void> ready = m_overlay->init(m_swapChain->format()); // 같은 형식이면 아무 일도 하지 않는다
            if (ready) {
                rhi::RenderPassDesc pass;
                pass.colorCount = 1;
                pass.colors[0] = {acq.backbuffer, rhi::LoadOp::Load, rhi::StoreOp::Store, {}};
                pass.debugLabel = "GraphicsUI";
                c.beginRenderPass(pass);
                ready = m_overlay->record(c, ui->target, extent.width, extent.height);
                c.endRenderPass();
            }
            if (!ready) {
                if (!m_overlayWarned) {
                    m_overlayWarned = true;
                    log::warn("render", "GraphicsUI 층을 창에 놓지 못했다: {}", ready.error().describe());
                }
                return;
            }
            m_uiStats = {true, ui->width, ui->height, ui->drawCalls};
        };
        if (m_drewWorld) {
            m_renderer->record(cl, acq.backbuffer, *world, drawUi);
        } else {
            if (m_assets && m_assets->atlas().valid()) {
                m_assets->update(cl); // 메뉴 중에도 디코드가 끝난 스프라이트를 올려 둔다 (패스 밖)
            }
            rhi::RenderPassDesc pass;
            pass.colorCount = 1;
            pass.colors[0] = {acq.backbuffer, rhi::LoadOp::Clear, rhi::StoreOp::Store,
                              world != nullptr ? world->clear : kMenuClear};
            pass.debugLabel = "Clear";
            cl.beginRenderPass(pass);
            cl.endRenderPass();
            drawUi(cl);
        }
        const rhi::ResourceBarrier toPresent{acq.backbuffer, rhi::ResourceState::RenderTarget,
                                             rhi::ResourceState::Present};
        cl.barrier({&toPresent, 1});
        cl.end();
        rhi::ICommandList* lists[] = {&cl};
        m_dev->queue(rhi::QueueType::Graphics).submit(lists);
        m_swapChain->present();
        m_dev->endFrame();

        ++m_fpsFrames;
        const auto now = Clock::now();
        const f64 elapsed = std::chrono::duration<f64>(now - m_fpsStart).count();
        if (elapsed >= 0.5) {
            m_fps = static_cast<f64>(m_fpsFrames) / elapsed;
            m_fpsFrames = 0;
            m_fpsStart = now;
        }
    }

    [[nodiscard]] std::string status() const override {
        const rhi::DeviceCaps& c = m_dev->caps();
        const rhi::DeviceStats s = m_dev->stats();
        std::string out =
            std::format("{}{} {:.0f} fps VSync {}", rhi::backendName(c.backend),
                        c.softwareAdapter ? " (소프트웨어)" : "", m_fps, m_swapChain->vsync() ? "켬" : "끔");
        if (m_drewWorld) {
            const render::RendererStats& r = m_renderer->stats();
            out += std::format(" · 스프라이트 {} · Draw {}", r.sprites.drawn, r.draws);
            if (r.terrain.chunksPending > 0) {
                out += std::format(" · 지형 대기 {}", r.terrain.chunksPending);
            }
            if (r.gpu.valid) {
                // 패스별 GPU 시간 (06 8.6 — framesInFlight 프레임 전 값). 선 = 선택 + 디버그
                out += std::format(" · GPU {:.2f} ms (지형 {:.2f} · 스프라이트 {:.2f} · 격자 {:.2f} · 선 {:.2f})",
                                   r.gpu.totalMs, r.gpu.terrainMs, r.gpu.spriteMs, r.gpu.gridMs,
                                   r.gpu.selectionMs + r.gpu.debugMs);
            }
        }
        if (m_assets && m_assets->stats().queued > 0) {
            out += std::format(" · 에셋 대기 {}", m_assets->stats().queued);
        }
        if (s.debugWarnings + s.debugErrors > 0) {
            out += std::format(" · {} 경고 {} 오류 {}", rhi::backendName(c.backend), s.debugWarnings, s.debugErrors);
        }
        return out;
    }

private:
    std::unique_ptr<rhi::IRenderDevice> m_dev; // 마지막에 파괴
    std::unique_ptr<rhi::ISwapChain> m_swapChain;
    std::unique_ptr<rhi::ICommandList> m_list;
    std::unique_ptr<render::AssetManager> m_assets;
    std::unique_ptr<appshell::GraphicsUiGpuLayer> m_gui; // GraphicsUI 화면 (UI-R1-10 · ADR-0282 · 0288) — 처음 graphicsUi() 에서
    bool m_guiTried = false;
    std::unique_ptr<render::TextureOverlayPass> m_overlay; // 층을 월드 위에 (ADR-0288)
    bool m_overlayWarned = false;
    FrameUiStats m_uiStats;
    std::unique_ptr<render::Renderer> m_renderer; // 셰이더가 없거나 만들지 못하면 없음 (지우기만)
    bool m_drewWorld = false;
    Clock::time_point m_fpsStart;
    u64 m_fpsFrames = 0;
    f64 m_fps = 0;
};

} // namespace

Expected<std::unique_ptr<IFrameRenderer>> createClientRenderer(platform::IWindow& window,
                                                               const RendererOptions& options) {
    rhi::DeviceDesc dd;
    dd.backend = options.backend;
    dd.debugLayer = options.debugLayer || options.gpuValidation;
    dd.gpuValidation = options.gpuValidation;
    dd.warp = options.warp;
    dd.allowFeatureLevel11 = options.allowFeatureLevel11;
    dd.framesInFlight = options.framesInFlight;
    auto dev = rhi::createRenderDevice(dd);
    if (!dev) {
        return std::unexpected(dev.error());
    }
    const platform::Extent2D fb = window.framebufferSize();
    rhi::SwapChainDesc sd;
    sd.width = fb.width;
    sd.height = fb.height;
    sd.vsync = options.vsync;
    auto sc = (*dev)->createSwapChain(window.nativeHandle(), sd);
    if (!sc) {
        return std::unexpected(sc.error());
    }
    auto list = (*dev)->createCommandList(rhi::QueueType::Graphics);
    if (!list) {
        return makeError(ErrorCode::Unsupported, "커맨드 리스트를 만들 수 없습니다");
    }
    return std::unique_ptr<IFrameRenderer>(
        std::make_unique<ClientRenderer>(std::move(*dev), std::move(*sc), std::move(list), options));
}

} // namespace sbx::client
