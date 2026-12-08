#include "apps/shell/GuiWindowHost.hpp"

#include <cmath>
#include <utility>

#include <imgui.h>

#include "apps/shell/FontFallback.hpp"
#include "apps/shell/GraphicsUiGpuLayer.hpp"
#include "apps/shell/GraphicsUiPresenter.hpp"
#include "apps/shell/ImGuiLayer.hpp"
#include "apps/shell/UiRenderer.hpp"
#include "foundation/log/Log.hpp"
#include "uihost/DisplayListComposer.hpp"

namespace sbx::appshell {

namespace gui = graphics_ui::core;

struct GuiWindowHost::Impl {
    Impl(platform::IWindow& w, UiRenderer* r, GuiWindowHostDesc d) : window(w), renderer(r), desc(std::move(d)) {}

    platform::IWindow& window;
    UiRenderer* renderer;
    GuiWindowHostDesc desc;
    UiTextFonts fonts;
    const uihost::GuiImageStore* images = nullptr;
    std::string path;
    // ImGui 없는 길
    GraphicsUiGpuLayer* gpu = nullptr;
    uihost::DisplayListComposer composer;
    GuiWindowFrame frame;
    bool cursorSet = false;
    platform::CursorShape cursor = platform::CursorShape::Arrow;
    // ImGui 길 (대체)
    std::unique_ptr<ImGuiLayer> layer;
    bool uiRendered = false;
    std::unique_ptr<GraphicsUiPresenter> presenter;

    // GPU 층으로 그릴 수 없을 때 — 예전 길 (ImGuiLayer + 과도기 브리지 / ImGui 이미지)
    void useImGui(std::string_view why) {
        log::info(desc.logTag, "GraphicsUI 창을 ImGui 길로 그린다 — {}", why);
        gpu = nullptr;
        ImGuiLayerDesc ld;
        ld.font = desc.font;
        ld.fallbackFonts = desc.fallbackFonts;
        layer = std::make_unique<ImGuiLayer>(window, ld);
        uiRendered = renderer != nullptr && renderer->attachImGui(layer->io(), layer->platformIo());
        presenter = std::make_unique<GraphicsUiPresenter>();
        presenter->setImages(images);
        path.clear();
    }
};

GuiWindowHost::GuiWindowHost(platform::IWindow& window, UiRenderer* renderer, GuiWindowHostDesc desc)
    : m_impl(std::make_unique<Impl>(window, renderer, std::move(desc))) {
    Impl& m = *m_impl;
    m.fonts = loadUiTextFonts(m.desc.font, m.desc.fallbackFonts);
    for (const std::string& w : m.fonts.warnings) {
        log::warn(m.desc.logTag, "{}", w);
    }
    if (renderer == nullptr) {
        m.path = "헤드리스 — 합치기만 (그리지 않는다)";
        return;
    }
    m.gpu = renderer->graphicsUi(); // ImGui 를 붙이지 않았다 — ImGui 없는 층
    if (m.gpu == nullptr) {
        m.useImGui("GPU 층 없음 (위 로그)");
    }
}

GuiWindowHost::~GuiWindowHost() {
    Impl& m = *m_impl;
    m.presenter.reset();
    if (m.layer && m.renderer != nullptr && m.uiRendered) {
        m.renderer->detachImGui(m.layer->platformIo()); // 렌더러가 ImGui 텍스처를 먼저 놓는다 (ImGuiLayer 계약)
    }
    m.layer.reset();
}

const uihost::ITextMeasure& GuiWindowHost::textMeasure() const noexcept {
    return m_impl->fonts.measure;
}

const std::string& GuiWindowHost::fontName() const noexcept {
    return m_impl->fonts.name;
}

bool GuiWindowHost::imgui() const noexcept {
    return m_impl->layer != nullptr;
}

const std::string& GuiWindowHost::path() const noexcept {
    return m_impl->path;
}

void GuiWindowHost::setImages(const uihost::GuiImageStore* images) noexcept {
    m_impl->images = images;
    if (m_impl->presenter) {
        m_impl->presenter->setImages(images);
    }
}

GuiWindowFrame GuiWindowHost::beginFrame(std::span<const platform::PlatformEvent> events, f64 dtSeconds) {
    Impl& m = *m_impl;
    if (m.layer) {
        m.layer->feed(events);
        m.layer->beginFrame(dtSeconds);
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        const f32 scale = ImGui::GetStyle().FontScaleDpi > 0.f ? ImGui::GetStyle().FontScaleDpi : 1.f;
        m.frame = {{static_cast<double>(size.x), static_cast<double>(size.y)}, scale};
        m.presenter->setGpu(m.uiRendered ? m.renderer->graphicsUi() : nullptr);
        m.presenter->begin(m.frame.logical, m.frame.scale);
        return m.frame;
    }
    const platform::Extent2D logical = m.window.windowSize();
    const f32 dpi = m.window.contentScale();
    m.frame = {{static_cast<double>(logical.width), static_cast<double>(logical.height)}, dpi > 0.f ? dpi : 1.f};
    m.composer.setTextEmScale(m.gpu != nullptr ? m.gpu->textEmScale() : 1.0);
    if (m.gpu != nullptr) {
        if (m.images != nullptr) {
            m.gpu->syncImages(*m.images);
        }
        m.composer.setImageMap([gpu = m.gpu](const gui::ImageHandle& h) { return gpu->mapImage(h); });
    } else {
        m.composer.setImageMap({});
    }
    m.composer.begin({m.frame.logical.width / m.frame.scale, m.frame.logical.height / m.frame.scale});
    return m.frame;
}

void GuiWindowHost::add(std::span<const gui::RenderCommand> commands, gui::LayoutPoint origin) {
    if (m_impl->presenter) {
        m_impl->presenter->add(commands, origin);
    } else {
        m_impl->composer.add(commands, origin);
    }
}

void GuiWindowHost::add(const gui::DisplayList& list, gui::LayoutPoint origin) {
    add(list.commands(), origin);
}

GuiWindowStats GuiWindowHost::endFrame(platform::CursorShape cursor) {
    Impl& m = *m_impl;
    GuiWindowStats stats;
    if (m.layer) {
        const GuiPresentStats p = m.presenter->present(*ImGui::GetBackgroundDrawList());
        stats.imgui = true;
        stats.segments = p.segments;
        stats.draws = p.draws;
        stats.drawCalls = p.drawCalls;
        stats.droppedImages = p.droppedImages;
        if (m.path != m.presenter->path()) {
            m.path = m.presenter->path();
        }
        ImDrawData* ui = m.layer->endFrame(cursor);
        if (m.uiRendered) {
            m.renderer->render(ui);
            stats.drawn = true;
        } else {
            m.layer->acknowledgeTextures();
        }
        return stats;
    }
    if (!m.cursorSet || cursor != m.cursor) { // 바뀔 때만 (OS 커서 호출)
        m.window.setCursor(cursor);
        m.cursor = cursor;
        m.cursorSet = true;
    }
    auto list = m.composer.finish();
    if (!list) {
        log::warn(m.desc.logTag, "GraphicsUI 그리기 묶음을 합치지 못했다 — 이번 frame 을 그리지 않는다: {}", list.error().describe());
        return stats;
    }
    stats.segments = m.composer.stats().segments;
    stats.draws = m.composer.stats().draws;
    stats.droppedImages = m.composer.stats().droppedImages;
    if (m.renderer == nullptr || m.gpu == nullptr) {
        return stats; // 헤드리스
    }
    const platform::Extent2D fb = m.window.framebufferSize();
    if (fb.width == 0 || fb.height == 0) {
        return stats; // 최소화
    }
    // 픽셀 / UI 단위 = DPI 배율 × (프레임버퍼 / 논리) — 가로 · 세로 배율이 같다고 본다
    const f32 fbScale = m.frame.logical.width > 0.0 ? static_cast<f32>(fb.width / m.frame.logical.width) : 1.f;
    auto frame = m.gpu->render(*list, fb.width, fb.height, m.frame.scale * fbScale);
    if (!frame) {
        log::warn(m.desc.logTag, "GraphicsUI GPU 층이 그리지 못했다: {}", frame.error().describe());
        m.useImGui("GPU 층 실패");
        m.renderer->render(nullptr); // 이번 frame 은 바탕만
        return stats;
    }
    m.renderer->render(nullptr, &*frame);
    stats.drawn = true;
    stats.drawCalls = frame->drawCalls;
    if (m.path.empty()) {
        m.path = m.gpu->status() + " (ImGui 없이)";
        log::info(m.desc.logTag, "GraphicsUI 화면을 GPU 층으로 그린다 — {}", m.path);
    }
    return stats;
}

} // namespace sbx::appshell
