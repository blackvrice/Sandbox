#pragma once
// GraphicsUI DisplayList → ImDrawList — 과도기 렌더 경로 (UI-R1-04, ADR-0174).
//
// 왜 과도기인가: GraphicsUI 의 GPU 렌더러 (GraphicsUI::SdkRenderer) 를 아직 가져오지 않았다. SDK 고정은 같아졌지만 (둘 다 681f0b33 —
// ADR-0254, EXTERNAL 모드로 한 프로세스 한 SDK) 렌더러는 D3D12 · DirectWrite 만 있다 (Vulkan · Metal 은 업스트림 v1.1 · 1.2). 가져와
// 바꿀 때까지 (UI-R1-10 · GUI-UP-01) GraphicsUI 의
// 그리기 명령을 이미 세 백엔드에서 도는 Genesyra 의 ImGui 렌더러 (render/imgui — 글꼴 아틀라스 · 한글 대체 글꼴 포함) 로 낸다.
// UI-R10 에서 지운다 (ImGui 와 함께). GPU 자원 · 펜스를 새로 만들지 않는다 — ImGui 렌더러의 것을 그대로 쓴다.
//
// 좌표: GraphicsUI · ImGui 모두 논리 단위 (ImGuiLayer — DisplaySize 논리, 프레임버퍼 배율은 렌더러). 색: RenderColor 는 곱하지
// 않은 RGBA8 = IM_COL32 그대로.

#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <graphics-ui/core/render.hpp>

#include "foundation/types/Types.hpp"
#include "uihost/UiHost.hpp"

struct ImDrawList;
struct ImFont;
struct ImTextureData;

namespace sbx::uihost {
class GuiImageStore;
}

namespace sbx::appshell {

namespace gui = graphics_ui::core;

struct GuiBridgeStats {
    usize rects = 0;
    usize texts = 0;
    usize gradients = 0;
    usize shadows = 0;
    usize clips = 0; // PushClip 수
    usize images = 0; // 그린 DrawImage (resolver 가 모르는 그림은 세지 않는다)
};

// DrawImage 의 핸들 → ImGui 텍스처 (없으면 nullptr — 그리지 않는다). ADR-0283
using GuiBridgeImageFn = std::function<ImTextureData*(const gui::ImageHandle&)>;

// list 를 dl 에 그린다. list 는 UI 단위 — scale 을 곱해 논리 좌표로 (UiHost::scale — UI-R1-09), origin = 논리 좌표 원점.
// font 가 없으면 ImGui 기본 글꼴. PushClip/PopClip 짝이 맞지 않으면 남은 clip 을
// 닫는다 (DisplayList 는 짝을 보장하지만 렌더러 쪽에서도 ImDrawList 의 clip 스택을 깨뜨리지 않는다)
GuiBridgeStats drawDisplayList(const gui::DisplayList& list, ImDrawList& dl, ImFont* font = nullptr,
                               f32 originX = 0.f, f32 originY = 0.f, f32 scale = 1.f, const GuiBridgeImageFn& images = {});
// 같은 것 — DisplayList 가 아닌 명령 묶음 (Dock 작업 공간의 탭 · 분할선 — UI-R2-05). 좌표는 UI 단위
GuiBridgeStats drawCommands(std::span<const gui::RenderCommand> commands, ImDrawList& dl, ImFont* font = nullptr,
                            f32 originX = 0.f, f32 originY = 0.f, f32 scale = 1.f, const GuiBridgeImageFn& images = {});

// 그림 저장소 (uihost::GuiImageStore) → ImGui 사용자 텍스처 (ADR-0283 — 과도기 브리지 길). ImGui 렌더러가 다음 Render 에서 올린다
// (헤드리스는 ImGuiLayer 가 받은 척). 없어진 그림은 지우기를 요청하고 지워진 뒤 등록을 푼다 (editor/ui 에셋 창의 썸네일과 같은 규칙).
// ImGui 프레임 안에서만 (sync · collect).
class GuiBridgeImages {
public:
    GuiBridgeImages();
    ~GuiBridgeImages();
    GuiBridgeImages(const GuiBridgeImages&) = delete;
    GuiBridgeImages& operator=(const GuiBridgeImages&) = delete;

    void sync(const uihost::GuiImageStore& store);
    [[nodiscard]] ImTextureData* find(const gui::ImageHandle& logical) const;
    [[nodiscard]] usize size() const noexcept { return m_live.size(); }

private:
    void retire(std::unique_ptr<ImTextureData> texture);
    void collect();

    std::unordered_map<u64, std::unique_ptr<ImTextureData>> m_live; // 논리 핸들 value →
    std::vector<std::unique_ptr<ImTextureData>> m_dying;
    u64 m_owner = 0;
    u64 m_revision = 0;
};

// ImGui 글꼴로 글자 크기 재기 — ImGui 프레임 안 (NewFrame ~ Render) 에서만 (1.92 의 동적 아틀라스가 그 크기를 굽는다)
class GuiImGuiTextMeasure final : public uihost::ITextMeasure {
public:
    explicit GuiImGuiTextMeasure(ImFont* font = nullptr) noexcept : m_font(font) {}
    [[nodiscard]] gui::LayoutSize measure(std::string_view utf8, double emSize) const override;

private:
    ImFont* m_font;
};

} // namespace sbx::appshell
