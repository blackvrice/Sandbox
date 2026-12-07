#pragma once
// 창 UI 앱의 렌더러 (IDE-P2-04, ADR-0217 — APP-E-01 에 apps/ide 에서 앱 셸로 옮겼다: GenesyraIDE · GenesyraHub 가 같이, ADR-0246) — 바탕 지우기 + UI 한 패스. 월드 렌더러 (스프라이트 · 지형 · 에셋 아틀라스) 를 만들지 않는다.
// UI 는 과도기 경로: GraphicsUI 그리기 → ImDrawList (apps/shell) → render::ImGuiRenderer (D3D12 · Vulkan · Metal). GraphicsUI 의 GPU 렌더러가
// Genesyra 의 GraphicsSDK 를 쓰게 되면 (GUI-UP-01 · UI-R1-10) 이 클래스는 그 렌더러로 바뀐다 — 최종 IDE 는 ImGui 를 쓰지 않는다.

#include <memory>
#include <string>

#include "foundation/types/Error.hpp"
#include "platform/common/Window.hpp"

struct ImDrawData;
struct ImGuiIO;
struct ImGuiPlatformIO;

namespace sbx::appshell {

class UiRenderer {
public:
    virtual ~UiRenderer() = default;
    virtual void resize(u32 width, u32 height) = 0;
    virtual void render(ImDrawData* ui) = 0;
    virtual bool attachImGui(ImGuiIO& io, ImGuiPlatformIO& platformIo) = 0;
    virtual void detachImGui(ImGuiPlatformIO& platformIo) = 0;
    [[nodiscard]] virtual std::string status() const = 0; // "D3D12 · NVIDIA …"
};

// 이 빌드의 기본 렌더 백엔드로. 백엔드가 없으면 Unsupported
[[nodiscard]] Expected<std::unique_ptr<UiRenderer>> createUiRenderer(platform::IWindow& window, bool vsync);

} // namespace sbx::appshell
