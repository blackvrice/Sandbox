#pragma once
// Studio 패널의 상태 · 입력 (UI 없음 — UI-R10-01, ADR-0287). 예전 ImGui 진단 · 접속자 · 월드 창 (DebugPanels · PlayersPanel ·
// WorldPanel — 지웠다) 의 그리기 아닌 부분: 프레임 시간 기록 (F1 — 패널 켜고 끄기), 진단 입력 · 고른 일, 월드 창의 이름 (Ctrl+S 도
// 이 이름), 역할 이름 · 줄 수 있는 역할 (서버와 같은 규칙), 월드 상태 한 줄. GraphicsUI 작업 공간의 모델 (GuiStatsModel) 이 쓴다.

#include <array>
#include <optional>
#include <string>
#include <string_view>

#include "apps/client/FrameRenderer.hpp"
#include "apps/client/WorldSession.hpp"

namespace sbx::client {

struct FrameTimings;

// 진단 (F1 — 패널 켜고 끄기) · 프레임 시간 고리 버퍼 (통계 패널의 막대)
struct PanelState {
    bool visible = true; // F1
    static constexpr usize kHistory = 120;
    std::array<float, kHistory> frameMs{}; // 고리 버퍼
    usize head = 0;
    usize count = 0;
    void pushFrame(f64 ms) noexcept;
};

// 진단 패널의 입력 (통계 · 실행 — 같은 원천)
struct PanelInputs {
    const WorldInfo* world = nullptr; // 월드가 없으면 null (메뉴)
    std::string selection;            // 세션의 selectionStatus()
    const FrameTimings* timings = nullptr;
    const FrameRendererInfo* renderer = nullptr; // 렌더러가 없으면 null (헤드리스)
    bool grid = false;
    bool details = true;
    f32 zoom = 0; // px/칸
    std::string font;
};

// 실행 패널 · 명령이 고른 일 (앱이 세션에 적용한다)
struct PanelActions {
    bool togglePause = false;
    bool step = false;
    int speed = 0; // +1 · -1
    bool clearSelection = false;
    bool fitCamera = false;
    bool grid = false;   // 새 값
    bool details = true; // 새 값
};

// 월드 패널의 이름 (Ctrl+S 도 이 이름으로 저장)
struct WorldPanelState {
    std::string name = "quicksave";
};

// 역할 이름 ("owner (주인)") · 내가 그 사람에게 그 역할을 줄 수 있나 (서버 CommandValidator 와 같은 규칙)
[[nodiscard]] std::string_view roleLabel(u8 role) noexcept;
[[nodiscard]] bool canAssignRole(u8 me, u8 target, u8 role) noexcept;
// 월드 상태 한 줄 (보통 · 기록 중 · 재생 · 테스트 플레이)
[[nodiscard]] std::string worldModeLine(const WorldOpsInfo& info);

} // namespace sbx::client
