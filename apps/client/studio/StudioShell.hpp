#pragma once
// Studio 셸의 상태 (v0.8 UI-1 — docs/29-STUDIO-UI.md 4 · 5장, ADR-0118): 켜진 창 (보기) · 테마 · 간격 · 개발자 창 · 배치 프리셋,
// 툴바 · 상태 표시줄의 입력 (ShellInputs) 과 명령 · 패널이 고른 일 (ShellActions). 그리기는 GraphicsUI 작업 공간 (editor/gui —
// StudioWorkspace) — 예전 ImGui 메뉴 · 툴바 · 도크 (DockBuilder) 는 지웠다 (UI-R10-01, ADR-0287). 일은 Studio 앱이 기존 길
// (명령 표 · Editor · PanelActions · WorldOp) 로 한다. 빌드 · 테스트 창의 고른 값 (BuildPanelState · TestPanelState) 도 여기.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "editor/Editor.hpp"
#include "editor/services/BuildService.hpp"
#include "editor/services/TestService.hpp"
#include "theme/DesignTokens.hpp"

namespace sbx::editor {
namespace theme = ::sbx::theme; // 옛 이름 (editor::theme::Theme · Density)
} // namespace sbx::editor

namespace sbx::client {

enum class WorkspaceMode : u8 { Edit, TestPlay, Replay, Recording };

// 보기 메뉴의 창 켜기 (Creator 창). 기본값 = scene 배치의 적은 창 (v0.13 ST-08-2 — ADR-0167): 목록 · 인스펙터 · 편집 ·
// 콘솔 · 프로젝트. 나머지는 보기 메뉴 · 배치로 켜고, 창의 X 가 끈다 (studio.json "windows" 에 남는다)
struct ShellView {
    bool hierarchy = true;   // 목록
    bool inspector = true;   // 인스펙터
    bool tools = true;       // 편집 (툴 설정)
    bool console = true;     // 콘솔
    bool build = false;      // 빌드
    bool test = false;       // 테스트
    bool world = false;      // 월드 (세이브 · 리플레이)
    bool game = false;       // 게임 · 행동
    bool content = false;    // 콘텐츠 (Prefab · Rule · 스크립트 — 편집 창의 단추와 같은 값)
    bool debugger = false;   // 스크립트 디버거 (v0.9 ST-06-7 — 기록을 디버그 재생)
    bool uiDesigner = false; // UI 디자이너 (v0.10 ST-06-4 — 팩의 presentation/ui 문서)
    bool assets = false;     // 에셋 (v0.10 ST-06-3 — 프로젝트 assets/ 의 썸네일 · 참조)
    bool project = true;     // 프로젝트 (v0.13 ST-08-3 — Project Explorer, 프로젝트 폴더 트리)

    bool operator==(const ShellView&) const = default;
};

struct ShellState {
    ShellView view;
    bool developerPanels = false; // 시뮬레이션 · 통계 · 네트워크 · 스크립트 프로파일 · 접속자 · 키 · 레이아웃 창
    editor::theme::Density density = editor::theme::Density::Comfortable;
    editor::theme::Theme theme = editor::theme::Theme::Dark; // v0.8 ST-06-2
    std::optional<std::string> pendingPreset; // 다음 프레임에 쓸 배치 프리셋 (scene · scripting · play — 보기를 바꾼다)
    // 프리셋이 보기 (켜진 창) 도 바꾸나 (v0.13 ST-08-2). 시작 때 저장된 "windows" 가 있으면 첫 프리셋은 도킹만 — 한 번 쓰면 true
    bool presetSetsView = true;
};

struct ShellInputs {
    std::string project; // 프로젝트 이름 (비면 월드 이름)
    std::string world;   // 월드 이름
    std::string version; // 엔진 판
    WorkspaceMode mode = WorkspaceMode::Edit;
    bool paused = false;
    bool canControl = false; // 일시정지 · 속도 (admin 부터)
    f32 speed = 1.f;
    u64 tick = 0;
    f64 tps = 0;
    // 편집
    bool hasEditor = false;
    editor::Tool tool = editor::Tool::Select;
    unsigned toolMask = 0; // 쓸 수 있는 툴 (비트 = Tool 값)
    bool canUndo = false, canRedo = false;
    std::string undoLabel, redoLabel;
    usize selected = 0;
    // 월드 · 프로젝트
    bool canSave = false;  // 세이브 (월드 창의 이름 — Ctrl+S)
    bool canPlay = false;  // 테스트 플레이 시작 (admin · 편집 모드)
    bool canBuild = false; // 프로젝트 · 빌드 안 도는 중
    bool buildRunning = false;
    bool canTest = false; // 서버 + N
    bool testRunning = false;
    // 보기
    bool grid = false;
    bool details = true;
    bool notices = false; // 알림 창이 열려 있다
    std::string layout;   // 지금 레이아웃 이름
    std::vector<std::string> layouts;
    bool layoutsEnabled = true;
};

struct ShellActions {
    std::optional<editor::Tool> tool;
    bool undo = false, redo = false, clearSelection = false;
    bool play = false, stop = false; // 테스트 플레이 (WorldOp TestPlay · TestStop)
    bool togglePause = false, step = false;
    int speed = 0;                      // +1 · -1
    bool save = false;                  // Ctrl+S 와 같은 길
    std::optional<std::string> command; // 명령 표의 id (studio.check · studio.build · studio.test-start …)
    std::optional<std::string> layout;  // 이 배치로
    bool resetLayout = false;           // 지금 이름을 기본 배치 (프리셋) 로
    bool quit = false;
    std::optional<bool> grid, details; // 새 값
    bool fitCamera = false;
    bool toggleNotices = false;
    bool densityChanged = false;
    bool themeChanged = false;  // v0.8 ST-06-2 — state.theme 이 바뀌었다
    bool openPalette = false;   // 명령 팔레트 (Ctrl+Shift+P)
    bool openShortcuts = false; // 단축키 표
};

[[nodiscard]] std::string_view workspaceModeName(WorkspaceMode m) noexcept; // "Scene — 편집" …
// 프리셋 이름인가 (scene · scripting · play — default 는 scene 과 같다)
[[nodiscard]] bool isPresetLayout(std::string_view name) noexcept;
// 기본 (default) 이 쓰는 프리셋
[[nodiscard]] std::string_view presetFor(std::string_view layoutName) noexcept;

// 배치 프리셋이 켜는 창 (v0.13 ST-08-2): scene = 기본값, scripting = 프로젝트 · 인스펙터 · 편집 · 콘텐츠 · 콘솔 · 디버거,
// play = 게임 · 월드 · 콘솔 · 테스트. 프리셋을 적용하면 (pendingPreset) 보기도 이것으로
[[nodiscard]] ShellView presetView(std::string_view preset) noexcept;
// studio.json "windows" — 켜진 창의 이름 ("hierarchy" · "inspector" …, 정해진 차례). 적용은 모르는 이름을 무시하고 목록에
// 없는 창은 끈다
[[nodiscard]] std::vector<std::string> openWindowNames(const ShellView& view);
void applyWindowNames(ShellView& view, const std::vector<std::string>& names);

// 빌드 창 (v0.8 M6-T3) — 고른 export 프로필 · 마지막 보고
struct BuildPanelState {
    int profileIndex = 0; // 0 = 프로필 없이, 1 ~ = profiles[i - 1]
    std::optional<editor::services::BuildReport> last;
};
[[nodiscard]] std::string chosenProfile(const BuildPanelState& state, const std::vector<std::string>& profiles);

// 테스트 창 (v0.8 ST-06-9) — 클라이언트 수 · 망 흉내
struct TestPanelState {
    int clients = 2;
    float latencyMs = 0.f;
    float jitterMs = 0.f;
    float lossPercent = 0.f;
};
// 고른 값을 계획에 (범위를 자른다 — 클라이언트 1 ~ kMaxClients · 지연 0 ~ 2000 ms · 손실 0 ~ 50 %)
void applyTestPanel(const TestPanelState& state, editor::services::TestPlan& plan);

} // namespace sbx::client
