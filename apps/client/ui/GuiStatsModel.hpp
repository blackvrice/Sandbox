#pragma once
// GraphicsUI 통계 패널의 값 모델 (UI-R3-09) — 예전 진단 창 ("통계" · "네트워크" — 지운 ImGui DebugPanels) 과 같은 원천 · 같은 글.
// 패널 (editor/gui StatsPanel) 은 apps/client 의 타입 (FrameTimings · FrameRendererInfo · WorldInfo) 을 모른다 — 여기서 줄로 바꾼다.

#include <optional>

#include "apps/client/ui/ActionPanel.hpp"
#include "apps/client/studio/StudioShell.hpp"
#include "apps/client/ui/StudioPanelState.hpp"
#include "editor/services/AutosaveService.hpp"
#include "editor/gui/GamePanel.hpp"
#include "editor/gui/KeyBindingsPanel.hpp"
#include "editor/gui/RunPanels.hpp"
#include "editor/gui/StatusBar.hpp"
#include "editor/gui/StudioPanels.hpp"
#include "editor/gui/WorldPanel.hpp"

namespace sbx::client {

[[nodiscard]] editor::gui::StatsModel makeGuiStatsModel(const PanelState& state, const PanelInputs& in);
// 실행 패널 (ADR-0183) — 진단 창 "시뮬레이션" 과 같은 입력 · 같은 글
[[nodiscard]] editor::gui::SimulationModel makeGuiSimulationModel(const PanelInputs& in);
// 접속자 패널 (ADR-0183) — "접속자" 창과 같은 원천 (PlayersInfo · roleLabel · canAssignRole — 서버와 같은 규칙)
[[nodiscard]] editor::gui::PlayersModel makeGuiPlayersModel(const std::optional<PlayersInfo>& info);
// 스크립트 프로파일 패널 (ADR-0184) — "스크립트 프로파일" 창과 같은 표 · 같은 글 (서버 · 함수 · 엔진 · 클라이언트)
[[nodiscard]] editor::gui::ScriptProfileModel makeGuiScriptProfileModel(const std::optional<ScriptProfileInfo>& info);
// 월드 패널 (ADR-0185) — "월드" 창과 같은 원천 (WorldOpsInfo · worldModeLine), name = 저장 · 기록 이름 (Ctrl+S 와 같은 값)
[[nodiscard]] editor::gui::WorldModel makeGuiWorldModel(const std::optional<WorldOpsInfo>& info, const std::string& name);
// 게임 패널 (ADR-0186) — "게임" · "행동" 창과 같은 원천 · 같은 글 (표시 이름은 부르는 쪽이 먼저 바꾼다 — localizeNames)
[[nodiscard]] editor::gui::GameModel makeGuiGameModel(const std::optional<GameInfo>& game, const std::optional<ActionsInfo>& actions,
                                                      const ActionPanelState& actionState);
// 상태 표시줄 (ADR-0189) — ImGui 셸의 statusBar · 모드 배지와 같은 원천 (ShellInputs · workspaceModeName). notices = 알림 줄 수
// testsRunning = 돌고 있는 테스트 프로세스 수. 패널 id 는 작업 공간의 것 (알림 · 빌드 · 테스트 단추가 보이게 할 탭)
struct GuiStatusPanes {
    u32 notices = 0, build = 0, test = 0;
};
[[nodiscard]] editor::gui::StatusBarModel makeGuiStatusModel(const ShellInputs& in, bool inWorld, usize notices, usize testsRunning,
                                                             GuiStatusPanes panes);

// 키 (ADR-0194) — ImGui "키" 창과 같은 보기 (buildKeysView — 엔진 · 게임 키 · 겹침) 와 패널 상태 (바꾸는 중 · 결과)
struct KeysView;
struct KeysPanelState;
[[nodiscard]] editor::gui::KeyBindingsModel makeGuiKeysModel(const KeysView& view, const KeysPanelState& state);

// 복구 제안 (UI-R8-06, ADR-0195) — ImGui "복구" 창 (drawRecoveryPrompt) 과 같은 원천 (AutosaveService::pending) · 같은 글
[[nodiscard]] editor::gui::RecoveryOffer makeGuiRecoveryOffer(const editor::services::RecoveryInfo& info);

} // namespace sbx::client
