#include "apps/shell/GuiWindowHost.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "apps/shell/FontFallback.hpp"
#include "apps/shell/GraphicsUiGpuLayer.hpp"
#include "apps/shell/UiRenderer.hpp"
#include "foundation/log/Log.hpp"
#include "uihost/DisplayListComposer.hpp"

namespace sbx::appshell {

namespace gui = graphics_ui::core;

struct GuiWindowHost::Impl {
    Impl(platform::IWindow& w, UiRenderer* r, GuiWindowHostDesc d) : window(w), renderer(r), desc(std::move(d)) {}

    // 재기 사슬 (--font → 설정 폰트 → OS 묶음) 을 읽고, GPU 층이 있으면 그 바탕으로 그리게 한다. 층이 그 파일을 그리지 못하면 (설치된
    // 가족만 — GraphicsUiGpuLayer::useFont) 층이 실제로 그리는 글꼴의 파일로 다시 잰다 — 재는 글꼴 = 그리는 글꼴 (캐럿 · 선택 · 맞힘이
    // 글자와 어긋나지 않게)
    void loadFonts() {
        fonts = loadUiTextFonts(desc.font, desc.fallbackFonts);
        for (const std::string& w : fonts.warnings) {
            log::warn(desc.logTag, "{}", w);
        }
        if (gpu != nullptr) {
            const std::filesystem::path base = fonts.files.empty() ? std::filesystem::path{} : fonts.files.front();
            const GpuLayerFont drawn = gpu->useFont(base);
            if (!drawn.requested && !drawn.file.empty() && drawn.file != base) {
                fonts = loadUiTextFonts(drawn.file, {});
                for (const std::string& w : fonts.warnings) {
                    log::warn(desc.logTag, "{}", w);
                }
            }
        }
        const f32 dpi = window.contentScale() > 0.f ? window.contentScale() : 1.f;
        log::info(desc.logTag, "GraphicsUI 창 · 글꼴 {} · 배율 × {:.2f}", fonts.name, dpi * uiScale());
    }
    [[nodiscard]] f32 uiScale() const noexcept { return desc.uiScale > 0.f ? desc.uiScale : 1.f; }

    platform::IWindow& window;
    UiRenderer* renderer;
    GuiWindowHostDesc desc;
    UiTextFonts fonts;
    const uihost::GuiImageStore* images = nullptr;
    std::string path;
    GraphicsUiGpuLayer* gpu = nullptr; // 없으면 헤드리스 · 층을 만들 수 없는 곳 (UI 없이)
    uihost::DisplayListComposer composer;
    GuiWindowFrame frame;
    bool cursorSet = false;
    platform::CursorShape cursor = platform::CursorShape::Arrow;
    // 게임 창 (ADR-0288) — 층에 그리기까지, 창에 놓기는 게임 렌더러
    bool game = false;
    bool failed = false; // 층이 그리지 못했다 (경고는 한 번 — 이 실행은 UI 없이)
    std::optional<GpuLayerFrame> last;
    std::vector<std::string> shown;
};

GuiWindowHost::GuiWindowHost(platform::IWindow& window, UiRenderer* renderer, GuiWindowHostDesc desc)
    : m_impl(std::make_unique<Impl>(window, renderer, std::move(desc))) {
    Impl& m = *m_impl;
    m.gpu = renderer != nullptr ? renderer->graphicsUi() : nullptr;
    m.loadFonts(); // 층을 안 뒤 — 층이 그리는 글꼴로 잰다
    if (renderer == nullptr) {
        m.path = "헤드리스 — 합치기만 (그리지 않는다)";
        return;
    }
    if (m.gpu == nullptr) {
        m.path = "GPU 층 없음 — UI 없이 바탕만 (위 로그)"; // 대체 길이 없다 (ADR-0289)
    }
}

GuiWindowHost::GuiWindowHost(platform::IWindow& window, GameLayer layer, GuiWindowHostDesc desc)
    : m_impl(std::make_unique<Impl>(window, nullptr, std::move(desc))) {
    Impl& m = *m_impl;
    m.game = true;
    m.gpu = layer.gpu;
    m.loadFonts();
    if (m.gpu == nullptr) {
        m.path = "헤드리스 — 합치기만 (그리지 않는다)";
    }
}

GuiWindowHost::~GuiWindowHost() = default;

const uihost::FontTextMeasure& GuiWindowHost::textMeasure() const noexcept {
    return m_impl->fonts.measure;
}

const GuiWindowFrame& GuiWindowHost::frame() const noexcept {
    return m_impl->frame;
}

const GpuLayerFrame* GuiWindowHost::layerFrame() const noexcept {
    return m_impl->last ? &*m_impl->last : nullptr;
}

void GuiWindowHost::markShown(std::string_view name) {
    std::vector<std::string>& s = m_impl->shown;
    if (std::find(s.begin(), s.end(), name) == s.end()) {
        s.emplace_back(name);
    }
}

const std::vector<std::string>& GuiWindowHost::shown() const noexcept {
    return m_impl->shown;
}

const std::string& GuiWindowHost::fontName() const noexcept {
    return m_impl->fonts.name;
}

const std::string& GuiWindowHost::path() const noexcept {
    return m_impl->path;
}

void GuiWindowHost::setImages(const uihost::GuiImageStore* images) noexcept {
    m_impl->images = images;
}

// events · dt 는 쓰지 않는다 — 입력은 화면 (UiHost::feed) 이, 시간은 앱이 (ImGui 길이 쓰던 인자 — 부르는 쪽 모양을 그대로 둔다)
GuiWindowFrame GuiWindowHost::beginFrame(std::span<const platform::PlatformEvent> /*events*/, f64 /*dtSeconds*/) {
    Impl& m = *m_impl;
    m.last.reset();
    const platform::Extent2D logical = m.window.windowSize();
    const f32 dpi = m.window.contentScale() > 0.f ? m.window.contentScale() : 1.f;
    m.frame = {{static_cast<double>(logical.width), static_cast<double>(logical.height)}, dpi * m.uiScale()};
    m.composer.setTextEmScale(m.gpu != nullptr ? m.gpu->textEmScale() : 1.0);
    m.composer.setTextFont(m.gpu != nullptr ? m.gpu->font().id : gui::FontId{1});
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
    m_impl->composer.add(commands, origin);
}

void GuiWindowHost::add(const gui::DisplayList& list, gui::LayoutPoint origin) {
    add(list.commands(), origin);
}

GuiWindowStats GuiWindowHost::endFrame(platform::CursorShape cursor) {
    Impl& m = *m_impl;
    GuiWindowStats stats;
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
    if (m.renderer == nullptr && !m.game) {
        return stats; // 헤드리스
    }
    if (m.gpu == nullptr || m.failed) { // 층이 없거나 실패했다 — UI 없이 (창 프로그램은 바탕만)
        if (m.renderer != nullptr) {
            m.renderer->render(nullptr);
        }
        return stats;
    }
    const platform::Extent2D fb = m.window.framebufferSize();
    if (fb.width == 0 || fb.height == 0) {
        return stats; // 최소화
    }
    // 픽셀 / UI 단위 = DPI 배율 × (프레임버퍼 / 논리) — 가로 · 세로 배율이 같다고 본다
    const f32 fbScale = m.frame.logical.width > 0.0 ? static_cast<f32>(fb.width / m.frame.logical.width) : 1.f;
    auto frame = m.gpu->render(*list, fb.width, fb.height, m.frame.scale * fbScale);
    if (!frame) { // 대체 길이 없다 (ADR-0289) — 경고 한 번 뒤 이 실행은 UI 없이
        log::warn(m.desc.logTag, "GraphicsUI GPU 층이 그리지 못했다 — 이 실행은 UI 없이 그린다: {}", frame.error().describe());
        m.failed = true;
        m.path = "GPU 층 실패 — UI 없음";
        if (m.renderer != nullptr) {
            m.renderer->render(nullptr); // 이번 frame 은 바탕만
        }
        return stats;
    }
    if (m.game) {
        // 게임 창 — 층까지. 창에 놓기 (월드 위) 는 게임 렌더러가 layerFrame 으로
        m.last = *frame;
        stats.drawCalls = frame->drawCalls;
        if (m.path.empty()) {
            m.path = m.gpu->status() + " (게임 렌더러 위)";
            log::info(m.desc.logTag, "GraphicsUI 화면을 GPU 층으로 그린다 — {}", m.path);
        }
        return stats;
    }
    m.renderer->render(&*frame);
    stats.drawn = true;
    stats.drawCalls = frame->drawCalls;
    if (m.path.empty()) {
        m.path = m.gpu->status();
        log::info(m.desc.logTag, "GraphicsUI 화면을 GPU 층으로 그린다 — {}", m.path);
    }
    return stats;
}

} // namespace sbx::appshell
