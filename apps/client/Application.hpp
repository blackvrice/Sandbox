#pragma once
// 클라이언트 앱 상태기계와 프레임 루프. docs/01-ARCHITECTURE.md 3장 (Application), docs/07-PLATFORM.md.
//
//   Boot → MainMenu → Connecting → InWorld(Play|Edit) → Shutdown
//
// Phase 6: Boot → MainMenu → Shutdown 만 실제로 지난다. Phase 7A 부터 렌더러가 있으면 매 프레임 화면을 지운다(Clear).
// MainMenu 는 아직 그릴 UI 가 없어 창 제목 줄에 입력 상태를
// 보여 준다 (수동 QA — 키·마우스·휠·더블클릭·IME 글자·DPI·포커스).
// Phase 8A: 월드 세션(IWorldSession)이 있으면 MainMenu → Connecting → InWorld 로 바로 가서 월드를 진행하고
// RenderWorld 를 채워 그린다. 10B: Connecting 은 세션이 준비될 때까지 (접속 · 첫 스냅숏), 실패하면 끝낸다 (종료 코드
// 1). 카메라: WASD/화살표 · 휠(커서 기준 줌) · 가운데 끌기 · Home(맞춤). 시뮬레이션: Space 일시정지 · . 한 틱 · = / -
// 속도. 8B: 왼쪽 클릭 선택 · 왼쪽 끌기 박스 선택 (Shift = 더하기/빼기) · Esc 선택 해제 · G 격자 · V 선택한 개체의 감지
// 반경 · 경로 표시. 12A: 세션이 에디터 호스트면 왼쪽 · 오른쪽 클릭 · Delete · Esc 는 에디터 툴로 (1 선택 · 2 이동 ·
// 3 배치 · 4 지형 · 5 지우기, "편집" 패널 — ADR-0028). 12B: Ctrl+Z · Ctrl+Y 되돌리기 · 다시, F 선택으로 카메라,
// "인스펙터" · "목록" 패널 (ADR-0029). [계획] 메뉴 UI.
//
// 상태 전이는 요청만 받고 프레임 끝에서 적용한다 (프레임 중간에 상태가 바뀌어 반쯤 다른 상태로 도는 일이 없게).

#include <array>
#include <chrono>
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "apps/client/FrameRenderer.hpp"
#include "apps/client/PlayKeys.hpp"
#include "apps/client/ReleaseFeed.hpp"
#include "apps/client/WorldSession.hpp"
#include "apps/client/player/PlayerScreens.hpp"
#include "apps/client/presentation/GameUiLayer.hpp"
#include "editor/gui/StudioHomeScreen.hpp"
#include "editor/gui/StudioSettingsScreen.hpp"
#include "editor/gui/StudioWorkspace.hpp"
#include "apps/client/studio/StudioHome.hpp"
#include "apps/client/studio/StudioShell.hpp"
#include "apps/client/ui/ActionPanel.hpp"
#include "apps/client/ui/DebugPanels.hpp"
#include "apps/client/ui/FontFallback.hpp"
#include "apps/client/ui/GuiContentModel.hpp"
#include "apps/client/ui/GraphicsUiImGuiBridge.hpp"
#include "apps/client/ui/ImGuiLayer.hpp" // 앱 셸 (apps/shell — ADR-0217) 의 이름
#include "apps/client/ui/KeysPanel.hpp"
#include "apps/client/ui/WorldPanel.hpp"
#include "editor/Editor.hpp"
#include "editor/services/AutosaveService.hpp"
#include "editor/services/BuildService.hpp"
#include "editor/services/CommandService.hpp"
#include "editor/services/DocumentService.hpp"
#include "editor/services/LayoutService.hpp"
#include "editor/services/ProjectService.hpp"
#include "editor/services/ScriptDebugService.hpp"
#include "editor/services/TestService.hpp"
#include "editor/ui/AssetBrowserPanel.hpp"
#include "editor/ui/ProjectExplorerPanel.hpp"
#include "editor/ui/BuildPanel.hpp"
#include "editor/ui/CommandPalette.hpp"
#include "editor/ui/ConsolePanel.hpp"
#include "editor/ui/ContentPanel.hpp"
#include "editor/ui/EditorPanel.hpp"
#include "editor/ui/InspectorPanel.hpp"
#include "editor/ui/LayoutPanel.hpp"
#include "editor/ui/ScriptDebugPanel.hpp"
#include "editor/ui/TestPanel.hpp"
#include "editor/ui/UiDesignerPanel.hpp"
#include "foundation/types/Error.hpp"
#include "platform/common/ActionMap.hpp"
#include "platform/common/Audio.hpp"
#include "platform/common/InputSystem.hpp"
#include "platform/common/Platform.hpp"
#include "platform/common/Window.hpp"

namespace sbx::client {

// GraphicsUI Studio 화면 (UI-R2-01 — editor/gui, ADR-0175)
using editor::gui::StudioHomeIntent;
using editor::gui::StudioHomeModel;
using editor::gui::StudioHomeScreen;
using editor::gui::StudioSettingsScreen;
using editor::gui::StudioWorkspace;

enum class AppState : u8 { Boot = 0, MainMenu, Connecting, InWorld, Shutdown };
enum class WorldMode : u8 { Play = 0, Edit };

[[nodiscard]] std::string_view appStateName(AppState s) noexcept;
// 허용된 전이: Boot→MainMenu · MainMenu→Connecting · Connecting→InWorld|MainMenu · InWorld→MainMenu,
// 그리고 Shutdown 이 아닌 모든 상태 → Shutdown. 같은 상태로의 전이는 없다.
[[nodiscard]] bool transitionAllowed(AppState from, AppState to) noexcept;

// Studio 홈에서 들어간 프로젝트의 세션 (v0.8 M6-T1) — main 이 --world 와 같은 길로 만든다
struct OpenedWorld {
    std::unique_ptr<IWorldSession> session;
    std::string saveName; // "월드" 창 · Ctrl+S 의 처음 이름 (프로젝트의 시작 월드)
};

struct AppConfig {
    std::string appName = "SandboxClient"; // 실행 파일 이름 — 보고 묶음 (SandboxStudio — ADR-0241)
    u64 maxFrames = 0; // 0 = 창을 닫을 때까지
    bool logInput = false;
    f64 fps = 60;                       // 오디오 update 의 명목 dt 에만 쓴다 (페이싱은 run 에 넘기는 FramePacer)
    u32 titleEveryFrames = 6;           // 제목 줄 갱신 간격 (60 Hz 에서 100 ms). 상태가 바뀌면 바로
    IFrameRenderer* renderer = nullptr; // 없으면 그리지 않는다 (--headless, 렌더 백엔드가 없는 OS, --no-render)
    IWorldSession* world = nullptr;     // 있으면 InWorld 로 가서 진행 · 그린다 (10B NetworkSession)
    f64 fixedDt = 0;                    // > 0 이면 월드 진행에 실제 시간 대신 이 값 (헤드리스 시험 — 결과가 고정된다)
    ImGuiLayer* ui = nullptr;           // 8C: 있으면 패널을 그리고 입력을 먼저 본다 (I1)
    bool uiRendered = false;            // renderer->attachImGui 가 성공했다 (아니면 텍스처 요청을 레이어가 받는다)
    // Studio 홈을 GraphicsUI 로 (UI-R1 — --ui graphicsui, ADR-0174). 프로젝트 안 (셸 · 패널) · Player 는 그대로 ImGui.
    // 그리기는 과도기 경로 (GraphicsUiImGuiBridge — ImGui 렌더러) 라 ui 가 있어야 한다
    bool graphicsUiHome = false;
    std::string saveName; // "월드" 창 · Ctrl+S 의 처음 이름 (비면 quicksave — 게임 프로젝트는 시작 월드, M1-T5)
    // 프레임마다 묻는다 — true 면 끝낸다 (자동 플레이가 끝났다 — v0.2 M6-T1 --script 헤드리스)
    std::function<bool()> quitWhen;
    // 시작할 때의 알림 (v0.5 M1-T3 — 안전 모드 · 깨진 설정을 옮김 · 새 버전). UI 가 있으면 "알림" 창
    std::vector<std::string> notices;
    // 백그라운드 릴리스 피드 (URL — v0.5 M1-T4). 끝나면 프레임에서 받아 로그 · 알림 (새 버전이면)
    std::shared_future<FeedCheck> lateFeed;
    // 게임 UI 문자열 표의 사용자 로케일 (v0.7 M4-T1 — main 이 --locale → client.json → OS 로 정한다. 비면 팩의 기본 표)
    std::string locale;
    // 키 다시 묶기 (v0.7 M4-T3): 엔진 기본 바인딩 (없으면 받은 맵을 기본으로), "키" 패널이 저장할 파일
    // (<설정 폴더>/input.json — 비면 저장하지 않는다: 안전 모드)
    std::optional<platform::ActionMap> defaultActions;
    std::filesystem::path userInputFile;
    f32 gameUiScale = 1.f; // 게임 UI 배율 (v0.7 M4-T4 — 0.75 ~ 2, main 이 --game-ui-scale → client.json 으로 정한다)
    // 게임패드 (v0.7 NG-06 (4) — ADR-0107): 프레임마다 묻는다 (Application 보다 오래 산다). 없으면 패드 없음
    platform::IGamepadSource* gamepads = nullptr;
    // Studio 홈 (v0.8 M6-T1 — ADR-0111): 프로젝트 서비스 (Application 보다 오래 산다 — 없으면 홈 없음), 프로젝트 폴더 →
    // 세션, 시작하자마자 할 새 프로젝트 (--new-project — 명령 studio.new-project 로)
    editor::services::ProjectService* projects = nullptr;
    std::function<Expected<OpenedWorld>(const std::filesystem::path& dir)> openWorld;
    std::optional<editor::services::NewProjectRequest> newProject;
    // 빌드 (v0.8 M6-T3 — ADR-0112): 서비스 (Application 보다 오래 산다), 지금 프로젝트 (--world <프로젝트> — 홈에서
    // 들어가면 그 폴더), 들어간 뒤 할 명령 (--run-command) · 끝나면 끝내기
    editor::services::BuildService* builds = nullptr;
    std::filesystem::path projectDir;
    std::vector<std::string> runCommands;
    bool quitAfterCommands = false;
    // 자동 저장 · 크래시 복구 (v0.8 M6-T7 — ADR-0113): 서비스 (Application 보다 오래 산다 — 없으면 끔), 복구 제안을
    // 바로 받기
    editor::services::AutosaveService* autosave = nullptr;
    bool recoverOnStart = false;
    u32 abortAfterAutosaves = 0; // 시험 훅 (SBX_TEST_HOOKS, ADR-0216): n 번째 자동 저장 뒤 std::_Exit(3) — 충돌 흉내
    // 레이아웃 (v0.8 M6-T6 — ADR-0114): 서비스 (Application 보다 오래 산다 — 없으면 배치를 저장하지 않는다). 시작에
    // 지금 레이아웃을 적용하고, ImGui 가 바뀌었다고 하면 · 끝낼 때 저장한다
    editor::services::LayoutService* layouts = nullptr;
    // Studio 셸 (v0.8 UI-1 — ADR-0118): 개발자 창 · 촘촘한 간격의 처음 값 (studio.json), 바뀌면 쓸 파일 (비면 쓰지
    // 않는다 — 안전 모드), 엔진 판 (메뉴 · 도움말)
    bool developerPanels = false;
    bool compactDensity = false;
    std::string theme; // "dark" · "light" · "high-contrast" (v0.8 ST-06-2 — studio.json)
    // 켜진 창 (v0.13 ST-08-2 — studio.json "windows"). 없으면 ShellView 기본값 (scene 배치의 적은 창)
    std::optional<std::vector<std::string>> windows;
    std::filesystem::path studioSettingsFile;
    std::string engineVersion;
    // 창 제목 (v0.8 UI-3): true = "<프로젝트> — Sandbox Studio" (개발자 창이면 진단 줄 그대로), false = 진단 줄 (시험 ·
    // --console)
    bool studioTitle = false;
    // Player 모드 (v0.8 NG-03 — ADR-0121): Studio 창 · 셸 없음, 월드 없으면 최근 게임 화면 (library — Application 보다
    // 오래 산다) 또는 오류 화면 (playError — main 이 --play 를 열지 못했을 때). openWorld 로 게임 파일을 연다
    bool playerMode = false;
    apps::PlayerLibrary* library = nullptr;
    std::optional<apps::PlayError> playError;
    // 테스트 세션 (v0.8 ST-06-9 — ADR-0115): 서비스 (Application 보다 오래 산다 — 없으면 끔), 계획의 기본 (실행 파일 ·
    // 로그 폴더 · 포트 · 클라이언트 수 · 흉내 · 자동 시험 프레임 — main 이 --test-* 로). 프로젝트는 지금 프로젝트
    editor::services::TestService* tests = nullptr;
    editor::services::TestPlan testPlan;
    // 스크립트 디버거 (v0.9 ST-06-7 — ADR-0134): 기록을 찾을 세이브 폴더 · 팩을 읽을 콘텐츠 폴더 (main 이 --saves ·
    // 프로젝트 worlds/ 와 --content 로 정한다 — 로컬 서버와 같은 것)
    std::filesystem::path savesRoot;
    std::filesystem::path contentRoot;
    // 리플레이 뷰어 (v0.8 M5-T1 — 20 4장): 들어가면 이 이름을 재생 (WorldOp Play), quitAtEnd 면 끝에 끝낸다 (헤드리스 —
    // 기록과 다르거나 재생하지 못하면 종료 코드 1)
    std::string replayName;
    bool replayQuitAtEnd = false;
    // --replay-seek <call> (v0.8 M5-T2): 끝 앞 → 그 call (뒤로) → 끝 으로 탐색 — 시험 · 측정
    std::optional<u64> replaySeek;
};

// 프레임 구간별 CPU 시간 (ms, 최근 0.5 초 평균). 제목 줄 · --console 로그 · 헤드리스 끝 요약에 쓴다 (MANUAL-QA 8A)
struct FrameTimings {
    f64 frameMs = 0;    // 프레임 사이 실제 시간 (fps = 1000 / frameMs)
    f64 worldMs = 0;    // IWorldSession::update (받은 스냅숏 적용, 헤드리스 로컬 서버면 틱 실행 포함)
    f64 extractMs = 0;  // IWorldSession::extract
    f64 renderMs = 0;   // IFrameRenderer::render (기록 · 제출 · Present, GPU 대기 포함)
    u64 frames = 0;     // 이 평균에 들어간 프레임 수
    f64 p99FrameMs = 0; // 상위 1% 프레임 시간 (1% Low FPS = 1000 / p99FrameMs)
    f64 p999FrameMs = 0; // 상위 0.1% 프레임 시간 (0.1% Low FPS = 1000 / p999FrameMs)
};

class Application {
public:
    // window · audio 는 Application 보다 오래 산다
    Application(platform::IWindow& window, platform::ActionMap actions, platform::IAudioBackend& audio,
                AppConfig config);

    // 다음 프레임 경계에서 바꿀 상태. 허용되지 않은 전이는 오류. Shutdown 요청은 다른 요청보다 우선한다.
    Expected<void> request(AppState next);
    // InWorld 안에서만 (Play ↔ Edit)
    Expected<void> setWorldMode(WorldMode mode);

    // 한 프레임: 이벤트 → 입력 → 액션 → 디버그 동작 → 오디오 → 제목 → 상태 전이. 끝났으면(Shutdown) false.
    bool frame();
    // frame() 을 끝날 때까지. pacer 가 있으면 프레임 사이에 잔다. 최소화 중에는 이벤트를 기다린다. 종료 코드를
    // 돌려준다.
    int run(platform::FramePacer* pacer);

    [[nodiscard]] AppState state() const noexcept { return m_state; }
    [[nodiscard]] WorldMode worldMode() const noexcept { return m_mode; }
    [[nodiscard]] u64 frameCount() const noexcept { return m_frame; }
    // GraphicsUI 홈 (UI-R1) 의 누적 통계 — 한 번도 그리지 않았으면 nullptr
    [[nodiscard]] const uihost::UiFrameStats* graphicsUiStats() const noexcept {
        return m_guiHost ? &m_guiHost->stats() : nullptr;
    }
    // 시험 · 진단: GraphicsUI 홈 화면 · 호스트 (처음 그리기 전 · 기존 UI 로 바꾼 뒤에도 남는다 — active 로 구분)
    [[nodiscard]] const StudioHomeScreen* graphicsUiHome() const noexcept { return m_guiHome.get(); }
    [[nodiscard]] const uihost::UiHost* graphicsUiHost() const noexcept { return m_guiHost.get(); }
    [[nodiscard]] bool graphicsUiHomeActive() const noexcept { return m_guiHomeActive; }
    [[nodiscard]] StudioSettingsScreen* graphicsUiSettings() noexcept { return m_guiSettingsOpen ? m_guiSettings.get() : nullptr; }
    // GraphicsUI Dock 작업 공간 (UI-R2-05) — 열린 동안만
    [[nodiscard]] StudioWorkspace* graphicsUiWorkspace() noexcept {
        return m_guiWorkspaceOpen || guiWorldActive() ? m_guiWorkspace.get() : nullptr;
    }
    // 프로젝트 안에서 GraphicsUI 작업 공간을 ImGui 셸 대신 그리나 (ADR-0179 — --ui graphicsui 의 기본, "기존 UI 로" · 명령으로 끈다)
    [[nodiscard]] bool guiWorldActive() const noexcept;
    // 시험: 작업 공간 콘텐츠 패널에 보기를 만들어 준 수 (열쇠가 바뀔 때만 오른다 — ADR-0200)
    [[nodiscard]] u64 guiContentViewsBuilt() const noexcept { return m_guiContentViews; }
    [[nodiscard]] editor::theme::Theme studioTheme() const noexcept { return m_shell.theme; }
    [[nodiscard]] bool developerPanels() const noexcept { return m_shell.developerPanels; }
    [[nodiscard]] const platform::InputSystem& input() const noexcept { return m_input; }
    [[nodiscard]] const platform::ActionMap& actions() const noexcept { return m_actionMap; }
    // 개발자 진단 제목 (--console · 개발자 창 — 상태 · 마우스 · 키 · 렌더러)
    [[nodiscard]] std::string statusLine() const;
    [[nodiscard]] const render::Camera2D& camera() const noexcept { return m_renderWorld.camera; }
    [[nodiscard]] const render::RenderWorld& renderWorld() const noexcept { return m_renderWorld; }
    // 최근 평균 (0.5 초마다 갱신)과 InWorld 전체 평균
    [[nodiscard]] const FrameTimings& timings() const noexcept { return m_timings; }
    [[nodiscard]] const PanelState& panels() const noexcept { return m_panels; }
    [[nodiscard]] FrameTimings totalTimings() const noexcept;
    [[nodiscard]] const editor::Editor& editor() const noexcept { return m_editor; }
    [[nodiscard]] editor::Editor& editor() noexcept { return m_editor; }
    [[nodiscard]] editor::services::UndoService& undoLine() noexcept { return m_undoLine; }
    [[nodiscard]] const editor::services::CommandService& commands() const noexcept { return m_commands; }
    [[nodiscard]] StudioHomeState& studioHomeState() noexcept { return m_home; }
    [[nodiscard]] const std::filesystem::path& projectDir() const noexcept { return m_projectDir; }
    [[nodiscard]] const editor::BuildPanelState& buildPanel() const noexcept { return m_buildPanel; }
    // Studio 셸 (v0.8 UI-1) — 보기 · 개발자 창 · 다음 프리셋 (시험이 바꾼다)
    [[nodiscard]] ShellState& shell() noexcept { return m_shell; }
    [[nodiscard]] const editor::PaletteState& palette() const noexcept { return m_palette; } // v0.8 ST-06-2
    [[nodiscard]] bool shortcutsOpen() const noexcept { return m_shortcutsOpen; }
    [[nodiscard]] IWorldSession* world() const noexcept { return m_config.world; } // 지금 세션 (홈에서 들어간 것 포함)
    // "행동" 패널 상태 (시험 · 도구 — 패널에서 고른 것처럼 행동을 쥔다)
    [[nodiscard]] ActionPanelState& actionPanel() noexcept { return m_actionPanel; }
    [[nodiscard]] const KeyBindingEditor& keyBindings() const noexcept { return m_keys; } // v0.7 M4-T3 (시험)
    [[nodiscard]] KeysPanelState& keysPanel() noexcept { return m_keysPanel; }
    void keysRequest(const KeysPanelRequest& r) { applyKeysRequest(r); } // 패널과 같은 길 (시험)
    [[nodiscard]] const GameUiLayer& gameUi() const noexcept { return m_gameUi; }

private:
    void handleEvent(const platform::PlatformEvent& e);
    void handleAppActions(); // app.quit
    void pollLateFeed(); // v0.5 M1-T4
    [[nodiscard]] bool pressed(const std::optional<platform::ActionId>& id) const noexcept;
    void applyPendingTransition();
    void handleWorldInput(f64 dt);
    void handlePlayKeys(const render::Camera2D& cam, Vec2 mousePx); // v0.2 M3-T3
    void lookupActionIds();  // 엔진 키 이름 → ActionId (맵이 바뀌면 다시 — v0.7 M4-T3)
    void handleKeyCapture(); // "키" 패널의 바꾸기 — 다음에 누른 키 (v0.7 M4-T3)
    void applyKeysRequest(const KeysPanelRequest& r);
    void applyKeyBindings(); // 편집한 맵을 쓴다 (ActionId · 게임 키 다시)
    // Studio 홈 (v0.8 M6-T1)
    void registerStudioCommands();
    void studioHome(); // MainMenu · 월드 없음 — --new-project 를 한 번
    void studioCreate();
    void studioOpen(const std::filesystem::path& dir);
    void studioCopyExample(const std::filesystem::path& example, const std::filesystem::path& dest); // v0.8 UI-2
    void playerFrame(); // Player 모드 — 최근 게임 · 오류 화면 (v0.8 NG-03)
    // GraphicsUI Studio 홈 (UI-R1 — ADR-0174): 처음 부를 때 호스트를 만들고, 최근 목록이 바뀌면 다시 마운트한다.
    // 고른 일은 ImGui 홈과 같은 StudioHomeAction 으로 돌려준다 (같은 처리). 실패하면 기록하고 ImGui 홈으로 돌아간다
    std::optional<StudioHomeAction> guiHomeFrame();
    // GraphicsUI 설정 화면 (GXML — UI-R2-02): 홈 대신 그린다. 테마 · 개발자 창은 기존 명령, 간격은 홈과 같은 Density 행동
    std::optional<StudioHomeAction> guiSettingsFrame(f32 scale);
    // GraphicsUI Dock 작업 공간 (UI-R2-05): 홈 대신 그린다. 패널의 의도 — 홈으로 · 배치 초기화 · 명령 실행 (기존 명령 표)
    std::optional<StudioHomeAction> guiWorkspaceFrame(f32 scale);
    // 작업 공간 배치 (UI-R2-07): 지금 레이아웃 이름의 .guidock → 없거나 거절되면 그 이름의 프리셋. 저장은 바뀐 뒤 (놓은 다음)
    void loadGuiWorkspaceLayout();
    // 작업 공간을 처음 만든다 (측정 · 클립보드 · 배치 읽기) — 실패하면 기록하고 false
    bool ensureGuiWorkspace();
    // 프로젝트 안의 작업 공간 (ADR-0179) — guiWorkspaceFrame 과 같은 그리기 · 의도, 장면 패널은 통과
    void guiWorldFrame();
    void saveGuiWorkspaceLayout();
    // GraphicsUI 글자 칸의 포커스 → 창의 글자 입력 (IME) 켜기 · 후보 창 자리 (우리가 켠 것만 끈다)
    void syncGuiTextInput(const uihost::TextInputState& state);
    // 홈 폼 상태 (StudioHomeState — newDir · newGameId · newName · templateIndex) 를 요청으로 채운다. 템플릿이 없으면 결과 줄에
    // 적고 false (--new-project 자동화 · GraphicsUI 홈이 같은 길로 studio.new-project 를 부른다)
    bool fillHomeNewProject(const editor::services::NewProjectRequest& request);
    void playerOpen(const std::filesystem::path& package);
    void playerReport();
    bool enterProject(const std::filesystem::path& dir);
    void setProject(const std::filesystem::path& dir);
    void studioBuildFrame(); // 빌드 보고 받기 · --run-command · 끝내기
    void autosaveFrame();    // 자동 저장 · 복구 제안 (v0.8 M6-T7)
    void restoreRecovery();
    // 레이아웃 (v0.8 M6-T6): 바뀌었으면 저장 · 고른 일 처리 · 지금 배치 저장 (announce = 로그에 알린다)
    void layoutFrame();
    void applyLayoutAction(const editor::LayoutPanelAction& a);
    // 에셋 창의 바뀜 (v0.10 ST-06-3 — Hot Reload): 그 에셋을 부르는 스프라이트 키 (asset:<id> · 경로 · 옛 경로) 를 다시
    // 올린다
    void reloadAssetSprites(const editor::AssetChange& change);
    void applyProjectExplorerAction(const editor::ProjectExplorerAction& action); // v0.13 ST-08-3
    // 에셋 (PNG) 을 월드에 놓았다 — 머티리얼 · Prefab (오버레이) · 개체 (v0.13 ST-08-5). 실패면 이유 (빈 글자 = 보냈다)
    std::string dropSpriteOnWorld(const std::string& assetId, Vec2 world);

public:
    // 시험 · 자동화 (v0.13 ST-08-5) — 끌어 놓기와 같은 길
    std::string dropSpriteForTest(const std::string& assetId, Vec2 world) { return dropSpriteOnWorld(assetId, world); }

private:
    bool saveLayout(bool announce);
    void testStart(); // 테스트 세션 (v0.8 ST-06-9) — 지금 프로젝트 · 창의 값으로
    // "IDE 에서 열기" (IDE-P10-01, ADR-0235) — 고른 스크립트 (GraphicsUI 콘텐츠 패널 → ImGui 콘텐츠 창) 의 캐럿 자리를 이 프로젝트를 연
    // SandboxIDE 로 (살아 있으면 요청, 없으면 띄운다 — 스크립트가 없으면 프로젝트만)
    void openInIde();
    // Studio 셸 (v0.8 UI-1): 입력 모으기 · 고른 일 적용 · 테마 (밀도)
    [[nodiscard]] ShellInputs shellInputs(bool inWorld) const;
    void applyShellActions(const ShellActions& a, PanelActions& panel);
    void applyTheme();
    void saveOpenWindows(); // 켜진 창이 바뀌었으면 studio.json "windows" (v0.13 ST-08-2)
    void dispatchShortcuts();                      // 명령 표의 단축키 (v0.8 ST-06-2 — 글자 칸에 쓰는 중이 아닐 때)
    [[nodiscard]] std::string studioTitle() const; // "<프로젝트> — Sandbox Studio"
    void replayFrame();                            // 리플레이 뷰어 (v0.8 M5-T1) — 재생 요청 · 시작 · 끝
    [[nodiscard]] f64 appSeconds() const;
    void logBuildReport(const editor::services::BuildReport& r);
    bool routeGameUi(); // v0.7 M3-T3 — 게임 UI 배치 · 포인터 · 버튼 이벤트. 참 = 게임 UI 가 마우스를 잡았다
    void routeGamepads(std::vector<ui::UiAction>& events);           // v0.7 NG-06 (4) — 패드 → 게임 UI 키
    void localizeNames(GameInfo& game) const;                        // "@<키>" 표시 이름 (v0.7 M4-T1)
    void localizeNames(ActionsInfo& actions) const;                  // 행동 이름
    void handleSelection(const render::Camera2D& cam, Vec2 mousePx); // 에디터가 없을 때 (8B)
    void handleEditor(editor::IEditorHost& host, const render::Camera2D& cam, Vec2 mousePx, f64 dt);
    void applyPanelActions(const PanelActions& act);
    // 월드 요청 하나 — "월드" 창 · GraphicsUI 월드 패널이 같이 (테스트 플레이 전 자동 저장 — v0.8 M6-T7)
    void requestWorldOp(WorldOp op, std::string name, u64 target);
    void syncViewport();

    platform::IWindow& m_window;
    platform::ActionMap m_actionMap;
    platform::ActionState m_actionState;
    platform::IAudioBackend& m_audio;
    AppConfig m_config;
    // Studio 홈에서 들어간 프로젝트의 세션 (v0.8 M6-T1) — m_config.world 가 가리킨다. 게임 UI 층 · 패널보다 오래 산다
    // (먼저 선언)
    std::unique_ptr<IWorldSession> m_ownedWorld;
    // 지금 세션의 편집 통로 (APP-B-01 · ADR-0247 — 세션은 에디터를 모른다, Studio 가 붙인다). 세션이 바뀌면 다시 붙인다
    mutable std::unique_ptr<editor::IEditorHost> m_editChannel;
    mutable const IWorldSession* m_editChannelFor = nullptr;
    // 편집 통로 (없으면 null — 세션 없음 · 편집 통로가 없는 세션). 프레임 안에서만 쥔다
    [[nodiscard]] editor::IEditorHost* editorHost() const;
    void dropEditChannel() const;
    editor::services::CommandService m_commands; // Studio 명령 표 (ADR-0108) — 지금은 홈의 명령
    StudioHomeState m_home;
    bool m_newProjectTried = false;
    // 빌드 (v0.8 M6-T3)
    std::filesystem::path m_projectDir;  // 지금 프로젝트 (비면 프로젝트가 아니다 — 시나리오 · 원격)
    std::vector<std::string> m_profiles; // <프로젝트>/export/*.json 이름
    editor::BuildPanelState m_buildPanel;
    bool m_commandsRun = false;
    bool m_commandFailed = false;
    bool m_recoveryAsked = false; // 복구 제안을 알렸다 (v0.8 M6-T7)
    // 레이아웃 (v0.8 M6-T6): 다음 프레임 앞 (ImGui 프레임 밖) 에 적용할 배치 텍스트 ("" = 기본 배치), 고르기 목록
    std::optional<std::string> m_pendingLayout;
    std::vector<std::string> m_layoutNames;
    editor::LayoutPanelState m_layoutPanel;
    editor::TestPanelState m_testPanel; // v0.8 ST-06-9 (main 의 계획 값으로 처음을 채운다)
    std::vector<std::string> m_savedWindows; // studio.json "windows" 에 마지막으로 쓴 것 (v0.13 ST-08-2)
    ShellState m_shell;                 // v0.8 UI-1 — 메뉴 · 툴바 · 도크 · 보기
    editor::ConsoleState m_console;     // v0.8 UI-3 "콘솔"
    PlayerHomeState m_playerHome;       // v0.8 NG-03
    // GraphicsUI 홈 (UI-R1): 측정 → 호스트 → 화면 차례로 만들고, 역순으로 지운다 (선언 역순 = 화면이 먼저 — 호스트의 핸들러가
    // 화면을 가리키므로 호스트 소멸자가 트리를 닫을 때 화면이 아직 살아 있게 화면을 호스트 앞에 선언)
    std::unique_ptr<GuiImGuiTextMeasure> m_guiText;
    std::unique_ptr<StudioHomeScreen> m_guiHome;
    std::unique_ptr<uihost::UiHost> m_guiHost;
    std::unique_ptr<StudioSettingsScreen> m_guiSettings; // 처음 열 때 만든다 (GXML 이 없는 빌드면 만들지 못한다)
    bool m_guiSettingsOpen = false;
    std::unique_ptr<StudioWorkspace> m_guiWorkspace; // 처음 열 때 만든다 (명령 표 m_commands 를 빌린다 — 그 뒤에 선언)
    bool m_guiWorkspaceOpen = false;
    bool m_guiWorldWorkspace = false; // 프로젝트 안에서 작업 공간 (--ui graphicsui 면 처음 켬 — ADR-0179)
    bool m_guiWorldLogged = false;    // 프로젝트 안 작업 공간의 첫 그리기를 남겼다
    std::optional<std::string> m_guiWorkspaceLayout; // 작업 공간에 읽어 둔 레이아웃 이름 (지금 이름과 다르면 열 때 다시 읽는다)
    // 마지막으로 저장한 (또는 읽은 뒤 처음 배치한) DockLayout 개정 — nullopt = 읽은 뒤 아직 배치 전 (그 개정을 기준으로 — 열기만
    // 해서는 파일을 만들지 않는다)
    std::optional<u64> m_guiWorkspaceSaved;
    std::vector<editor::EntityRow> m_guiEntities;           // 작업 공간 목록 패널의 줄 (IEditorHost::listEntities — UI-R3-02)
    std::vector<editor::HierarchyRow> m_guiHierarchyRows;  // 위를 서비스 줄로 (패널이 frame 동안 빌린다)
    std::optional<editor::gui::SimAction> m_guiSimAction; // 실행 패널이 고른 일 — 그 frame 의 PanelActions 에 합친다
    editor::gui::SimulationModel m_guiSimulation; // 실행 패널 (ADR-0183 — 같은 입력, 작업 공간이 열린 동안만)
    editor::gui::StatsModel m_guiStats; // 이번 프레임의 통계 (진단 창과 같은 입력 — 작업 공간이 열린 동안만 만든다)
    bool m_guiHomeActive = false;      // --ui graphicsui 이고 아직 기존 UI 로 바꾸지 않았다
    bool m_guiHomeLogged = false;      // 첫 프레임 요약을 남겼다
    bool m_guiHomeDrawn = false;       // 이번 프레임에 GraphicsUI 홈을 그렸다 (아니면 우리가 켠 글자 입력을 끈다)
    bool m_guiTextInput = false;       // GraphicsUI 글자 칸 때문에 창의 글자 입력 (IME) 을 우리가 켰다
    std::vector<std::filesystem::path> m_guiRecent; // 마운트한 최근 목록 (바뀌면 다시 마운트)
    // 명령 팔레트 · 단축키 표 (v0.8 ST-06-2), 명령이 고른 셸 일 (다음 셸 단계에서 적용 — 툴바 · 메뉴와 같은 길)
    editor::PaletteState m_palette;
    bool m_shortcutsOpen = false;
    ShellActions m_commandShell;
    // 리플레이 뷰어 (v0.8 M5-T1): 0 요청 전 · 1 요청함 · 2 재생 중 · 3 끝
    u8 m_replayStage = 0;
    u8 m_seekStep = 0;     // --replay-seek 의 단계 (0 아직 · 1 끝 앞 · 2 그 call · 3 끝)
    u64 m_replayCalls = 0; // 재생 중인 리플레이의 call 수 (서버 통계에서)

    platform::PlatformEventQueue m_events;
    platform::InputSystem m_input;

    AppState m_state = AppState::Boot;
    int m_exitCode = 0; // run() 이 돌려준다 (월드 접속 실패 = 1)
    std::optional<AppState> m_pending;
    WorldMode m_mode = WorldMode::Play;
    u64 m_frame = 0;
    u64 m_lastTitleFrame = 0;
    bool m_titleDirty = true;
    std::string m_lastTitle;

    bool m_gameUiTextInput = false; // 게임 UI 글자 칸이 창의 글자 입력을 켰다 (v0.7 NG-06 (2))
    // 게임패드 왼 스틱의 지난 방향 (0 없음 · 1 위 · 2 아래 · 3 왼 · 4 오른 — 넘어갈 때 한 번만 UiKey, v0.7 NG-06 (4))
    std::array<u8, platform::kMaxGamepads> m_padStick{};
    Vec2 m_wheelTotal;
    platform::MouseButton m_lastClickButton = platform::MouseButton::Left;
    u8 m_lastClicks = 0;
    platform::CursorShape m_cursor = platform::CursorShape::Arrow; // ImGui 가 마우스를 쓰지 않을 때의 앱 커서
    std::chrono::steady_clock::time_point m_startTime = std::chrono::steady_clock::now();

    struct Ids {
        std::optional<platform::ActionId> quit, escape; // app.quit · app.cancel (Esc — 선택 해제 · 편집기 취소 · 쥔 행동 놓기)
        std::optional<platform::ActionId> panUp, panDown, panLeft, panRight, drag, cameraReset, select, selectAdd;
        std::optional<platform::ActionId> pause, step, faster, slower, toggleGrid, toggleDetails, togglePanels;
        std::optional<platform::ActionId> context, deleteSelection, undo, redo, focus, save;
        std::array<std::optional<platform::ActionId>, editor::kToolCount> tools; // editor.tool.* (1 ~ 5)
    } m_ids;

    // 월드 (InWorld)
    render::RenderWorld m_renderWorld;
    bool m_cameraFitted = false;
    // 8B 선택: 왼쪽(Shift = 더하기)을 누른 자리. 4 px 넘게 끌면 박스 선택
    bool m_selecting = false;
    bool m_selectAdditive = false;
    bool m_boxing = false;
    Vec2 m_selectStart{}; // 프레임버퍼 픽셀
    Vec2 m_selectNow{};
    bool m_detailOverlay = true;
    PanelState m_panels;       // 8C (F1)
    bool m_noticesOpen = true; // "알림" 창 (v0.5 M1-T3)
    // 12A 에디터 (세션이 editorHost 를 줄 때만 쓴다)
    // 하나의 되돌리기 줄 (v0.8 ST-06-1 (3) — 월드 편집 + 파일 문서). 에디터보다 먼저 만들고 나중에 부순다 (에디터가
    // 붙어 있다)
    editor::services::UndoService m_undoLine;
    // 파일 문서 (v0.9 M6-T8 — 스크립트 편집기의 [저장 (팩 파일)]). 되돌리기 줄에 넣지 않는다: 편집기 칸이 제 되돌리기를
    // 갖고, 저장은 되돌리기 칸이 아니다 (ADR-0131)
    editor::services::DocumentService m_documents{nullptr};
    // Game UI Designer (v0.10 ST-06-4 — ADR-0145): 같은 문서 서비스 위의 모델 · 창 상태 · 프로젝트의 UI 문서 목록 (가끔
    // 다시)
    editor::services::UiDesignService m_uiDesign{m_documents};
    editor::UiDesignerPanelState m_uiDesigner;
    std::vector<std::filesystem::path> m_uiDocs;
    GuiContentKey m_guiContentKey; // 콘텐츠 패널에 준 보기의 열쇠 (UI-R9-03, ADR-0200)
    u64 m_guiContentViews = 0;     // 만든 콘텐츠 보기 수 (시험)
    std::filesystem::path m_uiDocsProject;
    u32 m_uiDocsAge = 0;
    editor::AssetBrowserState m_assetBrowser; // v0.10 ST-06-3 "에셋"
    editor::ProjectExplorerState m_projectExplorer; // v0.13 ST-08-3 "프로젝트"
    // 스크립트 디버거 (v0.9 ST-06-7) — 기록의 디버그 재생 (자기 월드 · 콘텐츠 — 라이브 월드와 따로)
    editor::services::ScriptDebugService m_scriptDebug;
    editor::ScriptDebugPanelState m_debugPanel;
    editor::Editor m_editor;
    editor::EditorPanelState m_editorPanel;
    editor::InspectorState m_inspector;       // 12B "인스펙터" · "목록"
    editor::ContentPanelState m_contentPanel; // 12C "콘텐츠"
    WorldPanelState m_worldPanel;             // 12D "월드" (Ctrl+S 도 이 이름으로 저장)
    ActionPanelState m_actionPanel;           // v0.2 M3-T1 "행동" — 쥐고 있으면 왼쪽 클릭 = 그 행동
    KeyBindingEditor m_keys;                  // v0.7 M4-T3 키 다시 묶기 (기본 · 지금 맵)
    KeysPanelState m_keysPanel;
    GameUiLayer m_gameUi;                  // v0.7 M3-T3 게임 UI (HUD · 메뉴 · 버튼)
    std::optional<GlyphCoverage> m_glyphs; // 게임 UI 글자의 폰트 사슬 덮기 (v0.7 M4-T2 (2) — 첫 배치에서)
    // v0.2 M3-T3 게임 키 (팩 presentation/input.json 의 play.action.*) — 엔진 키와 따로 (PlayKeys.hpp)
    PlayKeys m_playKeys;
    platform::ActionState m_playState;
    PlayGate m_playGate;                        // 입력 Context 로 거른 게임 키 (v0.10 RT-06-8 조각 2)
    f64 m_inputClock = 0.0;                     // 월드 입력 프레임 시계 (초 — 트리거, v0.12 RT-06-13)
    u64 m_scriptSoundEvents = 0;                // client 스크립트의 소리 이벤트 수 (v0.5 M2-T6 — 출력은 v0.6)
    std::string m_playSignature;                // 팩 바인딩 · 행동 목록이 바뀌면 다시 만든다
    std::optional<u32> m_cameraStartGeneration; // game.camera_start 를 맞춘 월드 (generation)
    f64 m_editorClock = 0;                      // 월드 진행 시간 합 (preview 시간 초과 — fixedDt 시험에서도 결정적)
    std::chrono::steady_clock::time_point m_lastFrameTime = std::chrono::steady_clock::now();

    // 구간 시간: 창(0.5 초)마다 평균을 m_timings 로, 전체 합은 m_total 에 (프레임 수는 frames)
    void accumulateTimings(f64 frameS, f64 worldS, f64 extractS, f64 renderS);
    FrameTimings m_windowSum;
    f64 m_windowSeconds = 0;
    FrameTimings m_timings;
    FrameTimings m_total;
    mutable std::vector<f64> m_frameSamplesMs;
};

// 이벤트 한 줄 설명 (--log-input)
[[nodiscard]] std::string describeEvent(const platform::PlatformEvent& e);

} // namespace sbx::client
