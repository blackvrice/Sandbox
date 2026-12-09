#include "apps/shell/GraphicsUiGpuLayer.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <format>
#include <optional>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

#include "apps/shell/FontFallback.hpp"
#include "apps/shell/GraphicsUiSdkRenderer.hpp"
#include "foundation/log/Log.hpp"
#include "render/rhi/RenderDevice.hpp"
#include "uihost/GuiImageStore.hpp"

namespace sbx::appshell {

namespace gui = graphics_ui::core;

namespace {

// 가족 이름 비교 (DirectWrite 는 대소문자를 가리지 않는다 — ASCII 만 낮춘다)
std::string lowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

} // namespace

struct GraphicsUiGpuLayer::Impl {
    rhi::IRenderDevice& device;
    std::unique_ptr<GraphicsUiSdkRenderer> sdk;
    GpuLayerFont fallback; // FontId 1 — 기본 글꼴
    GpuLayerFont active;   // 지금 그리는 글꼴 (useFont)
    std::vector<std::pair<std::string, gui::FontId>> registered; // 가족 (작은 글자) → FontId — 1 은 기본
    gui::FontId nextId = 2;
    rhi::RhiTexture target;
    u32 width = 0;
    u32 height = 0;
    // 그림 — 저장소의 논리 핸들 value → 렌더러 핸들 (ADR-0283)
    std::unordered_map<u64, gui::ImageHandle> images;
    u64 storeOwner = 0;
    u64 storeRevision = 0;
    bool imageWarned = false;
};

Expected<std::unique_ptr<GraphicsUiGpuLayer>> GraphicsUiGpuLayer::create(rhi::IRenderDevice& device) {
    auto sdk = GraphicsUiSdkRenderer::create(device);
    if (!sdk) {
        return std::unexpected(sdk.error());
    }
    // FontId 1 = 처음 등록되는 후보. 모두 실패하면 (Windows 밖 — 글리프 공급자 없음 · 글꼴 없음) 층을 쓰지 않는다 (글자 없는 화면은 없다)
    std::optional<SystemUiFont> font;
    Error lastError{ErrorCode::Unsupported, "GraphicsUI GPU 층: 글꼴 후보가 없다"};
    for (SystemUiFont& candidate : systemUiFonts()) {
        if (auto r = (*sdk)->registerFont(1, candidate.family); r) {
            font = std::move(candidate);
            break;
        } else {
            lastError = r.error();
        }
    }
    if (!font) {
        return std::unexpected(lastError);
    }
    GpuLayerFont fallback;
    fallback.family = std::move(font->family);
    for (const std::filesystem::path& file : font->files) {
        std::error_code ec;
        if (!std::filesystem::exists(file, ec)) {
            continue;
        }
        fallback.file = file;
        if (const auto metrics = readFontVerticalMetrics(file)) {
            fallback.emScale = pixelHeightToEm(*metrics);
        }
        break;
    }
    auto impl = std::unique_ptr<Impl>(new Impl{device, std::move(*sdk), fallback, fallback, {}, 2, {}, 0, 0, {}, 0, 0, false});
    impl->registered.emplace_back(lowerAscii(fallback.family), gui::FontId{1});
    return std::unique_ptr<GraphicsUiGpuLayer>(new GraphicsUiGpuLayer(std::move(impl)));
}

GpuLayerFont GraphicsUiGpuLayer::useFont(const std::filesystem::path& primary) {
    Impl& m = *m_impl;
    m.active = m.fallback;
    if (primary.empty()) {
        return m.active;
    }
    std::error_code ec;
    if (m.fallback.file == primary || std::filesystem::equivalent(m.fallback.file, primary, ec)) {
        m.active.requested = true; // 기본 글꼴의 파일 그대로
        return m.active;
    }
    const std::optional<std::string> family = readFontFamilyName(primary);
    if (!family) {
        log::warn("ui", "GraphicsUI GPU 층: 글꼴 '{}' 의 가족 이름을 읽지 못했다 — {} 로 그리고 잰다", primary.generic_string(),
                  m.fallback.family);
        return m.active;
    }
    const std::string key = lowerAscii(*family);
    auto it = std::find_if(m.registered.begin(), m.registered.end(), [&](const auto& e) { return e.first == key; });
    if (it == m.registered.end()) {
        if (auto r = m.sdk->registerFont(m.nextId, *family); !r) {
            log::warn("ui", "GraphicsUI GPU 층: 글꼴 '{}' (가족 {}) 을 그릴 수 없다 — 설치된 글꼴만 된다. {} 로 그리고 잰다 ({})",
                      primary.generic_string(), *family, m.fallback.family, r.error().describe());
            return m.active;
        }
        it = m.registered.insert(m.registered.end(), {key, m.nextId++});
    }
    m.active.id = it->second;
    m.active.family = *family;
    m.active.file = primary;
    m.active.emScale = 1.0;
    if (const auto metrics = readFontVerticalMetrics(primary)) {
        m.active.emScale = pixelHeightToEm(*metrics);
    }
    m.active.requested = true;
    return m.active;
}

const GpuLayerFont& GraphicsUiGpuLayer::font() const noexcept {
    return m_impl->active;
}

GraphicsUiGpuLayer::GraphicsUiGpuLayer(std::unique_ptr<Impl> impl) noexcept : m_impl(std::move(impl)) {}

GraphicsUiGpuLayer::~GraphicsUiGpuLayer() {
    release();
}

void GraphicsUiGpuLayer::release() {
    if (m_impl->target.valid()) {
        m_impl->device.destroy(m_impl->target); // 지연 해제 — 이 텍스처를 읽은 프레임이 끝난 뒤
        m_impl->target = {};
    }
    m_impl->width = 0;
    m_impl->height = 0;
}

Expected<GpuLayerFrame> GraphicsUiGpuLayer::render(const gui::DisplayList& list, u32 width, u32 height, f32 scale) {
    if (width == 0 || height == 0) {
        return makeError(ErrorCode::InvalidArgument, "GraphicsUI GPU 층: 크기 0");
    }
    Impl& m = *m_impl;
    if (width != m.width || height != m.height || !m.target.valid()) {
        release();
        rhi::TextureDesc td;
        td.width = width;
        td.height = height;
        td.format = rhi::Format::RGBA8Unorm; // 업스트림 외부 타깃 계약
        td.usage = rhi::TextureUsage::RenderTarget | rhi::TextureUsage::Sampled;
        td.debugName = "graphics-ui layer";
        m.target = m.device.createTexture(td);
        if (!m.target.valid()) {
            return makeError(ErrorCode::Unknown, std::format("GraphicsUI GPU 층: {} × {} 텍스처를 만들지 못했다", width, height));
        }
        m.width = width;
        m.height = height;
    }
    auto frame = m.sdk->render(list, m.target, gui::RenderColor{0, 0, 0, 0}, scale);
    if (!frame) {
        return std::unexpected(frame.error());
    }
    GpuLayerFrame out;
    out.target = m.target;
    out.width = frame->width;
    out.height = frame->height;
    out.drawCalls = frame->drawCalls;
    return out;
}

void GraphicsUiGpuLayer::syncImages(const uihost::GuiImageStore& store) {
    Impl& m = *m_impl;
    if (store.owner() == m.storeOwner && store.revision() == m.storeRevision) {
        return;
    }
    if (store.owner() != m.storeOwner) { // 다른 저장소 — 앞 것의 그림은 모두 내린다
        for (const auto& [value, handle] : m.images) {
            m.sdk->releaseImage(handle);
        }
        m.images.clear();
        m.storeOwner = store.owner();
    }
    m.storeRevision = store.revision();
    std::erase_if(m.images, [&](const auto& entry) {
        if (store.find(gui::ImageHandle{store.owner(), 1, entry.first}) != nullptr) {
            return false;
        }
        m.sdk->releaseImage(entry.second);
        return true;
    });
    store.forEach([&](const uihost::GuiImage& image) {
        if (m.images.contains(image.handle.value)) {
            return;
        }
        auto made = m.sdk->uploadImage(image.pixels.width, image.pixels.height, image.pixels.rgba);
        if (!made) {
            if (!m.imageWarned) {
                m.imageWarned = true;
                log::warn("ui", "GraphicsUI GPU 층: 그림을 올리지 못했다 ({}) — 그 그림은 그리지 않는다: {}", image.key,
                          made.error().describe());
            }
            return;
        }
        m.images.emplace(image.handle.value, *made);
    });
}

std::optional<gui::ImageHandle> GraphicsUiGpuLayer::mapImage(const gui::ImageHandle& logical) const {
    if (logical.owner != m_impl->storeOwner) {
        return std::nullopt;
    }
    const auto it = m_impl->images.find(logical.value);
    return it != m_impl->images.end() ? std::optional(it->second) : std::nullopt;
}

usize GraphicsUiGpuLayer::images() const noexcept {
    return m_impl->images.size();
}

double GraphicsUiGpuLayer::textEmScale() const noexcept {
    return m_impl->active.emScale;
}

std::string GraphicsUiGpuLayer::status() const {
    return std::format("{} · {} (글자 em × {:.3f})", m_impl->sdk->status(), m_impl->active.family, m_impl->active.emScale);
}

} // namespace sbx::appshell
