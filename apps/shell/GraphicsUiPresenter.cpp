#include "apps/shell/GraphicsUiPresenter.hpp"

#include <cmath>
#include <imgui.h>

#include "apps/shell/GraphicsUiGpuLayer.hpp"
#include "foundation/log/Log.hpp"
#include "uihost/GuiImageStore.hpp"

namespace sbx::appshell {

namespace gui = graphics_ui::core;

void GraphicsUiPresenter::setGpu(GraphicsUiGpuLayer* gpu) noexcept {
    if (gpu != m_gpu) {
        m_gpu = gpu;
        m_gpuFailed = false; // 새 층 (창 렌더러를 다시 만들었다) — 다시 해 본다
    }
}

void GraphicsUiPresenter::begin(gui::LayoutSize logical, f32 scale) {
    m_logical = logical;
    m_scale = scale > 0.f ? scale : 1.f;
    m_composer.setTextEmScale(gpu() ? m_gpu->textEmScale() : 1.0);
    // 그림: GPU 층이면 그 렌더러에 올리고 합칠 때 핸들을 바꾼다. 브리지면 논리 핸들 그대로 합치고 그릴 때 ImGui 텍스처로 (ADR-0283)
    if (gpu()) {
        if (m_images != nullptr) {
            m_gpu->syncImages(*m_images);
        }
        m_composer.setImageMap([gpu = m_gpu](const gui::ImageHandle& h) { return gpu->mapImage(h); });
    } else {
        m_composer.setImageMap({});
        if (m_images != nullptr) {
            m_bridgeImages.sync(*m_images);
        }
    }
    m_composer.begin({logical.width / m_scale, logical.height / m_scale});
}

void GraphicsUiPresenter::add(std::span<const gui::RenderCommand> commands, gui::LayoutPoint origin) {
    m_composer.add(commands, origin);
}

void GraphicsUiPresenter::add(const gui::DisplayList& list, gui::LayoutPoint origin) {
    m_composer.add(list, origin);
}

GuiPresentStats GraphicsUiPresenter::present(ImDrawList& bg) {
    GuiPresentStats stats;
    const bool scaledText = m_composer.textEmScale() != 1.0;
    auto list = m_composer.finish();
    if (!list) {
        log::warn("ui", "GraphicsUI 그리기 묶음을 합치지 못했다 — 이번 frame 을 그리지 않는다: {}", list.error().describe());
        return stats;
    }
    stats.segments = m_composer.stats().segments;
    stats.draws = m_composer.stats().draws;
    stats.droppedImages = m_composer.stats().droppedImages;
    if (gpu()) {
        const ImGuiIO& io = ImGui::GetIO();
        const f32 fx = io.DisplayFramebufferScale.x > 0.f ? io.DisplayFramebufferScale.x : 1.f;
        const f32 fy = io.DisplayFramebufferScale.y > 0.f ? io.DisplayFramebufferScale.y : 1.f;
        const auto w = static_cast<u32>(std::lround(m_logical.width * fx));
        const auto h = static_cast<u32>(std::lround(m_logical.height * fy));
        if (w == 0 || h == 0) {
            return stats; // 최소화 — 그릴 것이 없다
        }
        // 픽셀 / UI 단위. 가로 · 세로 배율이 다른 창은 없다고 본다 (ImGuiLayer 가 같은 값을 준다)
        auto frame = m_gpu->render(*list, w, h, m_scale * fx);
        if (frame) {
            bg.AddImage(ImTextureRef(static_cast<ImTextureID>(frame->texture)), ImVec2(0.f, 0.f),
                        ImVec2(static_cast<f32>(m_logical.width), static_cast<f32>(m_logical.height)));
            stats.gpu = true;
            stats.drawCalls = frame->drawCalls;
            if (m_path.empty() || m_path.starts_with("ImGui")) {
                m_path = m_gpu->status();
                log::info("ui", "GraphicsUI 화면을 GPU 층으로 그린다 — {}", m_path);
            }
            return stats;
        }
        m_gpuFailed = true;
        log::warn("ui", "GraphicsUI GPU 층이 그리지 못했다 — 과도기 ImGui 브리지로 바꾼다: {}", frame.error().describe());
        if (scaledText) {
            // 글자 크기를 GPU 층에 맞춰 합쳤다 — 브리지 (ImGui 크기) 로 다시 합칠 수 없으니 이번 frame 은 버린다 (다음 frame 부터 브리지)
            return stats;
        }
    }
    stats.bridge = drawDisplayList(*list, bg, nullptr, 0.f, 0.f, m_scale,
                                   [this](const gui::ImageHandle& h) { return m_bridgeImages.find(h); });
    if (!m_path.starts_with("ImGui")) {
        m_path = "ImGui 브리지 (GraphicsUiImGuiBridge — 과도기)";
    }
    return stats;
}

} // namespace sbx::appshell
