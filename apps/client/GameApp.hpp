#pragma once
// 게임 앱 — 게임 프레임 루프 (APP-B-02 조각 7 — Application 에서 꺼냄, ADR-0259). 게임 앱 층 (GenesyraClientGame): 제작 코드를 모른다.
//
//   창 이벤트 → 입력 (패드) → UI frame (GuiWindowHost — 논리 크기 · 배율) · 호스트 캡처 · 게임 UI 길 · 캡처 · 게임 UI 글자 입력 →
//   키 다시 묶기 · 엔진 키 → 종료 키 → 오디오 → 월드 (Connecting 진행 · InWorld: 뷰포트 · 월드 입력 · 듣는 자리 · 진행 · 오버레이) →
//   UI (쥔 행동 정리 · 게임 UI · 스크립트 글자 → 호스트 화면 — 먼저 넣은 것이 아래, GraphicsUI 층) → 렌더 (월드 + 층) · 구간 시간 →
//   세션 흐름 → 끝 조건 → 상태 전이 → 제목
// UI 는 GraphicsUI 하나 (ImGui 없음 — UI-R7-01, ADR-0288).
//
// Studio (StudioApplication) · Player (PlayerApplication — APP-C-02, ADR-0262) 는 IGameAppHost 로 그 사이에 끼어든다 (캡처 · 에디터 클릭 ·
// 오버레이 · 패널 · 홈 · 빌드 · 자동 저장 · 제목). 호스트가 아무것도 하지 않으면 (GameApp::NoHost) 게임만 돈다.
// 렌더 뒤 · 호스트 일 다음: 받은 WorldOp 결과 (호스트가 먼저 본다) → 리플레이 뷰어 (ReplayViewer — 런타임, ADR-0262).

#include <chrono>
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "apps/client/AppStates.hpp"
#include "apps/client/FrameRenderer.hpp"
#include "apps/client/GameWorldFrame.hpp"
#include "apps/client/ReleaseFeed.hpp"
#include "apps/client/ReplayViewer.hpp"
#include "apps/client/WorldSession.hpp"
#include "apps/client/ui/ActionPanel.hpp"
#include "apps/client/ui/GameUiFrame.hpp"
#include "apps/client/ui/KeysPanel.hpp"
#include "apps/shell/GuiWindowHost.hpp"
#include "foundation/types/Error.hpp"
#include "platform/common/ActionMap.hpp"
#include "platform/common/Audio.hpp"
#include "platform/common/Gamepad.hpp"
#include "platform/common/InputSystem.hpp"
#include "platform/common/Platform.hpp"
#include "platform/common/Window.hpp"

namespace sbx::client {

// 게임 프레임의 설정 (Studio 의 AppConfig · Player 의 PlayerConfig 가 이것을 잇는다 — 같은 칸 이름)
struct GameConfig {
    u64 maxFrames = 0; // 0 = 창을 닫을 때까지
    bool logInput = false;
    f64 fps = 60;                       // 오디오 update 의 명목 dt 에만 쓴다 (페이싱은 run 에 넘기는 FramePacer)
    u32 titleEveryFrames = 6;           // 제목 줄 갱신 간격 (60 Hz 에서 100 ms). 상태가 바뀌면 바로
    IFrameRenderer* renderer = nullptr; // 없으면 그리지 않는다 (--headless, 렌더 백엔드가 없는 OS, --no-render)
    IWorldSession* world = nullptr;     // 있으면 InWorld 로 가서 진행 · 그린다 (10B NetworkSession)
    f64 fixedDt = 0;                    // > 0 이면 월드 진행에 실제 시간 대신 이 값 (헤드리스 시험 — 결과가 고정된다)
    // UI 의 창 frame (ADR-0288 — GraphicsUI: 글자 재기 · 합성 · GPU 층). 있으면 호스트 화면 · 게임 UI 를 그리고 입력을 먼저 본다 (I1).
    // 렌더러가 있으면 그 층 (graphicsUi), 없으면 헤드리스 (합치기만)
    appshell::GuiWindowHost* ui = nullptr;
    // 프레임마다 묻는다 — true 면 끝낸다 (자동 플레이가 끝났다 — v0.2 M6-T1 --script 헤드리스)
    std::function<bool()> quitWhen;
    // 게임 UI 문자열 표의 사용자 로케일 (v0.7 M4-T1 — main 이 --locale → client.json → OS 로 정한다. 비면 팩의 기본 표)
    std::string locale;
    // 키 다시 묶기 (v0.7 M4-T3): 엔진 기본 바인딩 (없으면 받은 맵을 기본으로), "키" 창이 저장할 파일
    // (<설정 폴더>/input.json — 비면 저장하지 않는다: 안전 모드)
    std::optional<platform::ActionMap> defaultActions;
    std::filesystem::path userInputFile;
    f32 gameUiScale = 1.f; // 게임 UI 배율 (v0.7 M4-T4 — 0.75 ~ 2, main 이 --game-ui-scale → client.json 으로 정한다)
    // 게임패드 (v0.7 NG-06 (4) — ADR-0107): 프레임마다 묻는다 (앱보다 오래 산다). 없으면 패드 없음
    platform::IGamepadSource* gamepads = nullptr;
    // 실행 파일 이름 (보고 묶음 — GenesyraClient · GenesyraStudio, ADR-0241) · 엔진 판 (홈 · 도움말)
    std::string appName = "GenesyraClient";
    std::string engineVersion;
    // 시작할 때의 알림 (v0.5 M1-T3 — 안전 모드 · 깨진 설정을 옮김 · 새 버전). UI 가 있으면 호스트가 "알림" 창
    std::vector<std::string> notices;
    // 백그라운드 릴리스 피드 (URL — v0.5 M1-T4). 끝나면 호스트가 프레임에서 받는다 (takeLateFeed — 로그 · 알림)
    std::shared_future<FeedCheck> lateFeed;
    // 리플레이 뷰어 (v0.8 M5-T1 — 20 4장): 들어가면 이 이름을 재생 (WorldOp Play), quitAtEnd 면 끝에 끝낸다 (헤드리스 —
    // 기록과 다르거나 재생하지 못하면 종료 코드 1). --replay-seek <call> (M5-T2): 끝 앞 → 그 call (뒤로) → 끝 으로 탐색
    std::string replayName;
    bool replayQuitAtEnd = false;
    std::optional<u64> replaySeek;
};

// 홈 (Studio 프로젝트 · Player 게임 파일) 에서 연 세션 — main 이 --world 와 같은 길로 만든다 (v0.8 M6-T1 · NG-03)
struct OpenedWorld {
    std::unique_ptr<IWorldSession> session;
    std::string saveName; // "월드" 창 · Ctrl+S 의 처음 이름 (프로젝트의 시작 월드 — Studio)
};
using OpenWorldFn = std::function<Expected<OpenedWorld>(const std::filesystem::path& path)>;

// 게임 프레임에 끼어드는 쪽 (Studio). 기본은 아무것도 하지 않는다
class IGameAppHost {
public:
    struct Capture {
        bool mouse = false; // 이 프레임에 호스트 UI 가 마우스를 쓴다 (게임 · 엔진 키에 주지 않는다)
        bool keys = false;
    };
    struct UiPass {
        bool inWorld = false;
        f64 realDt = 0;
    };

    virtual ~IGameAppHost() = default;
    // UI frame 을 연 뒤 · 캡처 앞 (레이아웃 바꾸기)
    virtual void beforeUiFrame() {}
    // 호스트 UI 가 쓰는 장치 (raw = 이 프레임의 입력 — 지난 frame 배치로 판단)
    virtual Capture uiCapture(const platform::InputState& /*raw*/) { return {}; }
    // 키를 다시 묶는 동안 마우스 버튼을 바인딩으로 받지 않는 자리 (호스트 UI 위)
    virtual bool rebindPointerBlocked(const platform::InputState& /*raw*/) { return false; }
    // 엔진 키 맵이 바뀌었다 — 호스트의 키를 다시 찾는다
    virtual void keysChanged(const platform::ActionMap& /*map*/) {}
    // 엔진 키 상태를 맞추고 종료 키를 본 뒤
    virtual void afterKeys() {}
    // 월드 클릭을 가져가는 쪽 (에디터) — 비면 박스 선택
    virtual WorldPointerHook worldPointer(f64 /*dt*/) { return {}; }
    // 월드 입력 뒤 (호스트의 월드 단축키 — 빠른 저장)
    virtual void afterWorldInput() {}
    // 호스트가 월드 오버레이를 그린다 (참이면 끄는 박스 대신 drawWorldOverlay)
    [[nodiscard]] virtual bool editsWorld() { return false; }
    virtual void drawWorldOverlay(render::RenderWorld& /*rw*/) {}
    // 호스트 화면 (게임 UI · 스크립트 글자 위 — GameConfig::ui 에 add)
    virtual void drawUi(const UiPass& /*pass*/) {}
    // 렌더 뒤 · 세션 흐름 앞의 호스트 일
    virtual void afterRender() {}
    // 이 프레임에 받은 WorldOp 결과 (afterRender 뒤 · 리플레이 뷰어 앞 — Studio 의 편집기 그룹)
    virtual void worldOpOutcomes(std::span<const WorldOpOutcome> /*outcomes*/) {}
    // 프레임 끝에 상태가 바뀌었다 (제목 줄 앞)
    virtual void stateApplied(AppState /*next*/) {}
    // 창 제목 (nullopt = 진단 줄), 진단 줄의 월드 칸 뒤에 붙일 글 (에디터 상태 — 비면 없음)
    [[nodiscard]] virtual std::optional<std::string> title() { return std::nullopt; }
    [[nodiscard]] virtual std::string worldStatus() const { return {}; }
};

class GameApp {
public:
    // window · audio · config 는 GameApp 보다 오래 산다 (config 는 Application 의 것 — 세션이 바뀌면 world 칸이 바뀐다)
    GameApp(platform::IWindow& window, platform::ActionMap actions, platform::IAudioBackend& audio, GameConfig& config);

    // 한 프레임 (위 차례). 끝났으면 (Shutdown) false
    bool frame(IGameAppHost& host);
    bool frame() { return frame(m_noHost); }
    // frame 을 끝날 때까지 (pacer 가 있으면 프레임 사이에 잔다, 최소화 중에는 이벤트를 기다린다). 종료 코드
    int run(IGameAppHost& host, platform::FramePacer* pacer);
    int run(platform::FramePacer* pacer) { return run(m_noHost, pacer); }

    // 다음 프레임 경계에서 바꿀 상태 (Shutdown 이 우선)
    Expected<void> request(AppState next) { return m_states.request(next); }
    Expected<void> setWorldMode(WorldMode mode);
    [[nodiscard]] AppState state() const noexcept { return m_states.state(); }
    [[nodiscard]] WorldMode worldMode() const noexcept { return m_states.mode(); }
    [[nodiscard]] u64 frameCount() const noexcept { return m_frame; }
    [[nodiscard]] int exitCode() const noexcept { return m_exitCode; }
    void setExitCode(int code) noexcept { m_exitCode = code; }
    void markTitleDirty() noexcept { m_titleDirty = true; }

    // 키 다시 묶기 요청 ("키" 창 · 시험) — 바뀌었으면 엔진 맵을 다시 쓴다
    void applyKeysRequest(const KeysPanelRequest& r, IGameAppHost& host);
    void applyKeysRequest(const KeysPanelRequest& r) { applyKeysRequest(r, m_noHost); }

    [[nodiscard]] bool pressed(const std::optional<platform::ActionId>& id) const noexcept {
        return id.has_value() && m_actionState.pressed(*id);
    }
    [[nodiscard]] bool down(const std::optional<platform::ActionId>& id) const noexcept {
        return id.has_value() && m_actionState.down(*id);
    }
    // 진단 제목 — 상태 · (월드면) 세션 · 선택 · worldStatus · 줌 · 구간 시간 · 렌더러, (아니면) 창 · 마우스 · 키 · 글자 입력
    [[nodiscard]] std::string statusLine(std::string_view worldStatus = {}) const;
    [[nodiscard]] f64 secondsSinceStart() const;

    [[nodiscard]] platform::IWindow& window() const noexcept { return m_window; }
    [[nodiscard]] platform::IAudioBackend& audio() const noexcept { return m_audio; }
    [[nodiscard]] const platform::InputSystem& input() const noexcept { return m_input; }
    [[nodiscard]] const platform::ActionMap& actions() const noexcept { return m_actionMap; }
    [[nodiscard]] const platform::ActionState& keys() const noexcept { return m_actionState; }
    [[nodiscard]] const platform::PlatformEventQueue& events() const noexcept { return m_events; }
    [[nodiscard]] AppStateMachine& states() noexcept { return m_states; }
    [[nodiscard]] GameWorldFrame& world() noexcept { return m_world; }
    [[nodiscard]] const GameWorldFrame& world() const noexcept { return m_world; }
    [[nodiscard]] GameUiFrame& gameUi() noexcept { return m_gameUi; }
    [[nodiscard]] const GameUiFrame& gameUi() const noexcept { return m_gameUi; }
    [[nodiscard]] KeyRebinder& rebinder() noexcept { return m_rebinder; }
    [[nodiscard]] const KeyRebinder& rebinder() const noexcept { return m_rebinder; }
    [[nodiscard]] ActionPanelState& actionPanel() noexcept { return m_actionPanel; }

private:
    void handleEvent(const platform::PlatformEvent& e);
    void applyKeyBindings(IGameAppHost& host); // 편집한 맵을 쓴다 (게임 키 · 호스트 키 다시)
    void worldInput(IGameAppHost& host, f64 dt);
    void applyPendingTransition(IGameAppHost& host);

    platform::IWindow& m_window;
    platform::ActionMap m_actionMap;
    platform::ActionState m_actionState;
    platform::IAudioBackend& m_audio;
    GameConfig& m_config;
    IGameAppHost m_noHost;

    platform::PlatformEventQueue m_events;
    platform::InputSystem m_input;
    AppStateMachine m_states;
    int m_exitCode = 0; // run() 이 돌려준다 (월드 접속 실패 = 1)
    u64 m_frame = 0;
    u64 m_lastTitleFrame = 0;
    bool m_titleDirty = true;
    std::string m_lastTitle;

    bool m_gameUiTextInput = false; // 게임 UI 글자 칸이 창의 글자 입력을 켰다 (v0.7 NG-06 (2))
    bool m_uiPointer = false;       // 이 frame 에 호스트 UI 가 마우스를 쓴다 (커서가 게임 화면 위가 아니다)
    Vec2 m_wheelTotal;
    platform::MouseButton m_lastClickButton = platform::MouseButton::Left;
    u8 m_lastClicks = 0;
    platform::CursorShape m_cursor = platform::CursorShape::Arrow; // 앱 커서 (UI frame 이 창에 준다)
    std::vector<graphics_ui::core::RenderCommand> m_uiCommands;    // 게임 UI · 스크립트 글자 (frame 마다 다시 — 용량은 남긴다)
    std::chrono::steady_clock::time_point m_startTime = std::chrono::steady_clock::now();
    std::chrono::steady_clock::time_point m_lastFrameTime = std::chrono::steady_clock::now();

    GameWorldFrame m_world;      // RenderWorld · 카메라 · 박스 선택 · 게임 키 · 구간 시간 (ADR-0258)
    ActionPanelState m_actionPanel; // v0.2 M3-T1 "행동" — 쥐고 있으면 왼쪽 클릭 = 그 행동
    KeyRebinder m_rebinder;      // v0.7 M4-T3 키 다시 묶기 (기본 · 지금 맵 · "키" 창 상태 · input.json)
    GameUiFrame m_gameUi;        // v0.7 M3-T3 게임 UI (HUD · 메뉴 · 버튼 — 층 · 글자 덮기 · 패드)
    ReplayViewer m_replay;       // v0.8 M5-T1 · T2 --replay · --replay-seek (ADR-0262)
};

} // namespace sbx::client
