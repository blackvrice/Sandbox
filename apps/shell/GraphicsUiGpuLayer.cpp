#include "apps/shell/GraphicsUiGpuLayer.hpp"

#include <cstdlib>
#include <filesystem>
#include <format>
#include <optional>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>

#include "apps/shell/FontFallback.hpp"
#include "apps/shell/GraphicsUiSdkRenderer.hpp"
#include "render/imgui/ImGuiRenderer.hpp"
#include "foundation/log/Log.hpp"
#include "render/rhi/RenderDevice.hpp"
#include "uihost/GuiImageStore.hpp"

namespace sbx::appshell {

namespace gui = graphics_ui::core;

namespace {

// GENESYRA_GUI_BRIDGE=1 (0 · 빈 값이 아니면) — 늘 과도기 브리지 (사람 QA 의 비교)
bool bridgeForced() {
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996) // getenv — 읽기만
#endif
    const char* v = std::getenv("GENESYRA_GUI_BRIDGE");
#ifdef _MSC_VER
#pragma warning(pop)
#endif
    return v != nullptr && *v != '\0' && std::string_view(v) != "0";
}

} // namespace

struct GraphicsUiGpuLayer::Impl {
    rhi::IRenderDevice& device;
    render::ImGuiRenderer* imgui; // 없으면 ImGui 없는 창 (ADR-0285)
    std::unique_ptr<GraphicsUiSdkRenderer> sdk;
    std::string family;
    double textEmScale = 1.0;
    rhi::RhiTexture target;
    u64 texture = 0; // ImTextureID
    u32 width = 0;
    u32 height = 0;
    // 그림 — 저장소의 논리 핸들 value → 렌더러 핸들 (ADR-0283)
    std::unordered_map<u64, gui::ImageHandle> images;
    u64 storeOwner = 0;
    u64 storeRevision = 0;
    bool imageWarned = false;
};

Expected<std::unique_ptr<GraphicsUiGpuLayer>> GraphicsUiGpuLayer::create(rhi::IRenderDevice& device, render::ImGuiRenderer* imgui) {
    if (bridgeForced()) {
        return makeError(ErrorCode::Unsupported, "GENESYRA_GUI_BRIDGE — 과도기 ImGui 브리지로 그린다");
    }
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
    double em = 1.0;
    for (const std::filesystem::path& file : font->files) {
        std::error_code ec;
        if (!std::filesystem::exists(file, ec)) {
            continue;
        }
        if (const auto metrics = readFontVerticalMetrics(file)) {
            em = pixelHeightToEm(*metrics);
        }
        break;
    }
    auto impl = std::make_unique<Impl>(Impl{device, imgui, std::move(*sdk), std::move(font->family), em, {}, 0, 0, 0, {}, 0, 0, false});
    return std::unique_ptr<GraphicsUiGpuLayer>(new GraphicsUiGpuLayer(std::move(impl)));
}

GraphicsUiGpuLayer::GraphicsUiGpuLayer(std::unique_ptr<Impl> impl) noexcept : m_impl(std::move(impl)) {}

GraphicsUiGpuLayer::~GraphicsUiGpuLayer() {
    release();
}

void GraphicsUiGpuLayer::release() {
    if (m_impl->texture != 0 && m_impl->imgui != nullptr) {
        m_impl->imgui->unregisterExternal(m_impl->texture);
        m_impl->texture = 0;
    }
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
    if (m.texture == 0 && m.imgui != nullptr) {
        m.texture = m.imgui->registerExternal(m.target);
        if (m.texture == 0) {
            return makeError(ErrorCode::Unknown, "GraphicsUI GPU 층: ImGui 렌더러에 텍스처를 걸지 못했다");
        }
    }
    GpuLayerFrame out;
    out.texture = m.texture;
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
    return m_impl->textEmScale;
}

std::string GraphicsUiGpuLayer::status() const {
    return std::format("{} · {} (글자 em × {:.3f})", m_impl->sdk->status(), m_impl->family, m_impl->textEmScale);
}

} // namespace sbx::appshell
