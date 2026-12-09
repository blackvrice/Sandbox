#include "uihost/GuiImageStore.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>

namespace sbx::uihost {

namespace {

std::atomic<u64> g_nextOwner{1};

} // namespace

std::array<u32, 2> fitImageSize(u32 width, u32 height, u32 maxSide) noexcept {
    const u32 w = std::max<u32>(width, 1);
    const u32 h = std::max<u32>(height, 1);
    const u32 m = std::max<u32>(maxSide, 1);
    if (w <= m && h <= m) {
        return {w, h};
    }
    if (w >= h) {
        return {m, std::max<u32>(1, static_cast<u32>(static_cast<u64>(h) * m / w))};
    }
    return {std::max<u32>(1, static_cast<u32>(static_cast<u64>(w) * m / h)), m};
}

GuiPixels resizeNearest(const GuiPixels& src, u32 width, u32 height) {
    GuiPixels out;
    if (!src.valid() || width == 0 || height == 0) {
        return out;
    }
    out.width = width;
    out.height = height;
    out.rgba.resize(static_cast<usize>(width) * height * 4);
    for (u32 y = 0; y < height; ++y) {
        const u32 sy = static_cast<u32>(static_cast<u64>(y) * src.height / height);
        for (u32 x = 0; x < width; ++x) {
            const u32 sx = static_cast<u32>(static_cast<u64>(x) * src.width / width);
            std::memcpy(out.rgba.data() + (static_cast<usize>(y) * width + x) * 4,
                        src.rgba.data() + (static_cast<usize>(sy) * src.width + sx) * 4, 4);
        }
    }
    return out;
}

GuiImageStore::GuiImageStore() : m_owner(g_nextOwner.fetch_add(1)) {}

gui::ImageHandle GuiImageStore::put(std::string_view key, std::string_view version, GuiPixels pixels) {
    if (const auto it = m_images.find(key); it != m_images.end()) {
        if (it->second.version == version) {
            return it->second.handle;
        }
        m_byValue.erase(it->second.handle.value);
        m_images.erase(it);
        ++m_revision;
    }
    if (!pixels.valid() || pixels.width > kMaxSide || pixels.height > kMaxSide || m_images.size() >= kMaxImages) {
        return {};
    }
    GuiImage image;
    image.handle = gui::ImageHandle{m_owner, 1, ++m_next};
    image.key = std::string(key);
    image.version = std::string(version);
    image.pixels = std::move(pixels);
    const gui::ImageHandle handle = image.handle;
    m_failed.erase(image.key);
    m_byValue.emplace(handle.value, image.key);
    m_images.emplace(image.key, std::move(image));
    ++m_revision;
    return handle;
}

gui::ImageHandle GuiImageStore::thumbnail(const std::filesystem::path& file, std::string_view key, std::string_view version,
                                          u32 maxSide) {
    if (const auto it = m_images.find(key); it != m_images.end() && it->second.version == version) {
        return it->second.handle;
    }
    if (const auto it = m_failed.find(key); it != m_failed.end() && it->second == version) {
        return {};
    }
    if (!m_loader) {
        return {};
    }
    // 가득 찼고 새 열쇠면 put 이 받지 않는다 — 읽고 줄이기 전에 멈춘다 (실패로 기억하지 않는다 — 자리가 나면 다음에 읽는다). 보기가
    // 줄마다 frame 마다 부르므로, 이것이 없으면 상한을 넘은 그림마다 frame 마다 PNG 를 읽고 풀었다 (PR #6 리뷰)
    if (m_images.size() >= kMaxImages && !m_images.contains(key)) {
        return {};
    }
    ++m_loads;
    auto loaded = m_loader(file);
    if (!loaded || !loaded->valid()) {
        remove(key);
        m_failed.insert_or_assign(std::string(key), std::string(version));
        return {};
    }
    const auto [w, h] = fitImageSize(loaded->width, loaded->height, std::min(maxSide, kMaxSide));
    GuiPixels pixels = (w == loaded->width && h == loaded->height) ? std::move(*loaded) : resizeNearest(*loaded, w, h);
    return put(key, version, std::move(pixels));
}

void GuiImageStore::remove(std::string_view key) {
    if (const auto it = m_images.find(key); it != m_images.end()) {
        m_byValue.erase(it->second.handle.value);
        m_images.erase(it);
        ++m_revision;
    }
}

void GuiImageStore::clear() {
    if (!m_images.empty()) {
        m_images.clear();
        m_byValue.clear();
        ++m_revision;
    }
    m_failed.clear();
}

const GuiImage* GuiImageStore::find(const gui::ImageHandle& handle) const {
    if (handle.owner != m_owner) {
        return nullptr;
    }
    const auto at = m_byValue.find(handle.value);
    if (at == m_byValue.end()) {
        return nullptr;
    }
    const auto it = m_images.find(at->second);
    return it != m_images.end() && it->second.handle == handle ? &it->second : nullptr;
}

const GuiImage* GuiImageStore::find(std::string_view key) const {
    const auto it = m_images.find(key);
    return it != m_images.end() ? &it->second : nullptr;
}

} // namespace sbx::uihost
