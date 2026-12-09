#pragma once
// GraphicsUI 화면의 그림 (UI-R3-04 · UI-R6-03, ADR-0283) — CPU RGBA8 그림과 그 논리 핸들 (gui::ImageHandle).
//
// 패널은 핸들을 DrawImage 에 넣기만 한다. 그리는 쪽 (appshell — GPU 층: 이 장치의 텍스처 + SdkRenderer 등록 · 과도기 브리지: ImGui 사용자
// 텍스처) 이 revision 이 바뀔 때 저장소를 훑어 새 그림을 올리고 없어진 것을 내린다 — 논리 핸들 → 그 렌더러의 핸들로 바꿔 그린다
// (DisplayListComposer::setImageMap). 그래서 패널 · 저장소는 GPU · ImGui 를 모른다 (uihost — Foundation · GraphicsUI Core).
//
// 파일 그림 (PNG — 에셋 썸네일 · UI 디자이너의 image) 은 앱이 준 loader 로 읽는다 (uihost 는 render 의 디코더를 모른다 — 앱이
// render::loadPng 를 건다). 썸네일은 긴 변을 maxSide 로 줄인다 (가장 가까운 픽셀 — ImGui 에셋 창과 같은 규칙).
// 핸들: owner = 저장소마다 다른 수, generation = 1, value = put 마다 새 수 (같은 key 라도 내용이 바뀌면 새 핸들 — 옛 핸들은 무효).
// 스레드: UI 스레드 하나.

#include <array>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <graphics-ui/core/render.hpp>

#include "foundation/types/Error.hpp"
#include "foundation/types/Types.hpp"

namespace sbx::uihost {

namespace gui = graphics_ui::core;

// 곱하지 않은 RGBA8, 줄 = width × 4 바이트 (빈틈 없음)
struct GuiPixels {
    u32 width = 0;
    u32 height = 0;
    std::vector<u8> rgba;
    [[nodiscard]] bool valid() const noexcept {
        return width > 0 && height > 0 && rgba.size() == static_cast<usize>(width) * height * 4;
    }
};

using GuiImageLoader = std::function<Expected<GuiPixels>(const std::filesystem::path&)>;

struct GuiImage {
    gui::ImageHandle handle;
    std::string key;
    std::string version; // 내용을 가리는 값 (sha256 · 파일 시각 …) — 같으면 다시 읽지 않는다
    GuiPixels pixels;
};

// 긴 변이 maxSide 이하가 되게 (작으면 그대로) 비율을 지켜 줄인 크기 — 0 이 아니다
[[nodiscard]] std::array<u32, 2> fitImageSize(u32 width, u32 height, u32 maxSide) noexcept;
// 가장 가까운 픽셀로 줄이기 · 늘이기
[[nodiscard]] GuiPixels resizeNearest(const GuiPixels& src, u32 width, u32 height);

class GuiImageStore {
public:
    static constexpr usize kMaxImages = 1024; // 넘으면 put 이 빈 핸들 (오래 둔 것을 지우는 일은 쓰는 쪽 — remove)
    static constexpr u32 kMaxSide = 4096;     // 한 변 (GPU 텍스처 · 업로드 크기의 상한)

    GuiImageStore();

    void setLoader(GuiImageLoader loader) { m_loader = std::move(loader); }
    [[nodiscard]] bool canLoad() const noexcept { return static_cast<bool>(m_loader); }

    // key 의 그림을 pixels 로. version 이 지금 것과 같으면 그대로 (같은 핸들), 다르면 새 핸들. 잘못된 그림 · 상한이면 빈 핸들
    gui::ImageHandle put(std::string_view key, std::string_view version, GuiPixels pixels);
    // 파일 → 긴 변 maxSide 로 줄인 그림. loader 가 없거나 읽지 못하면 빈 핸들 — 실패도 (key, version) 으로 기억해 다시 읽지 않는다.
    // 가득 찼고 (kMaxImages) 새 열쇠면 읽지 않고 빈 핸들
    gui::ImageHandle thumbnail(const std::filesystem::path& file, std::string_view key, std::string_view version, u32 maxSide);
    void remove(std::string_view key);
    void clear();

    [[nodiscard]] const GuiImage* find(const gui::ImageHandle& handle) const;
    [[nodiscard]] const GuiImage* find(std::string_view key) const;
    // 그림이 생기거나 없어질 때마다 늘어난다 — 그리는 쪽이 같으면 훑지 않는다
    [[nodiscard]] u64 revision() const noexcept { return m_revision; }
    [[nodiscard]] u64 owner() const noexcept { return m_owner; }
    [[nodiscard]] usize size() const noexcept { return m_images.size(); }
    [[nodiscard]] usize loads() const noexcept { return m_loads; } // loader 를 부른 수 (시험 — 다시 읽지 않는지)

    template <class F>
    void forEach(F&& f) const {
        for (const auto& [key, image] : m_images) {
            f(image);
        }
    }

private:
    u64 m_owner = 0;
    u64 m_next = 0;
    u64 m_revision = 0;
    usize m_loads = 0;
    GuiImageLoader m_loader;
    std::map<std::string, GuiImage, std::less<>> m_images;
    std::unordered_map<u64, std::string> m_byValue;            // handle.value → key
    std::map<std::string, std::string, std::less<>> m_failed; // key → 읽지 못한 version
};

} // namespace sbx::uihost
