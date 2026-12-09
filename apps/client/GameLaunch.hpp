#pragma once
// 실행 파일의 준비 · 끝 (APP-C-02 조각 2, ADR-0263 — 옛 main.cpp 의 공용 부분). 게임 앱 층 (GenesyraClientGame): 제작 코드를 모른다.
// GenesyraClient main (Player — PlayerApplication) · GenesyraStudio main (Studio — StudioApplication) 이 같은 차례로 쓴다:
//
//   parse   UTF-8 명령줄 → 옵션 · 앱마다의 거절 (Client: 제작 옵션, Studio: 게임 열기 — ADR-0241 · 0242) · 콘솔 · 도움말 · 판 · 로그 단계 ·
//           충돌 보고 (v0.5 M1-T1) · 시험 훅 --crash-test
//   start   사용자 설정 · 안전 모드 (M1-T3) · 새 버전 피드 (M1-T4 — URL 은 떼어 낸 스레드) · 키 바인딩 (기본 → input.json → --input) · 창 ·
//           렌더러 · 오디오 · 시작 세션 (--world · --connect · --script) · UI 창 frame (GraphicsUI) · 게임패드 · 페이싱
//   fill    GameConfig 의 칸 (알림은 옮긴다 — 그 전에 앱마다의 경고를 notices() 에)
//   run     앱을 끝까지 → 끝 보고 (월드 · 프레임 · client 스크립트 · 자동 플레이 결과 · 로컬 서버 · --report-on-exit · 에셋) → (앱의 끝 보고) →
//           UI · 렌더러 · 오디오를 닫는다 (창보다 먼저) → 끝 줄
//
// 종료 코드: 0 정상, 1 실행 오류 (창 · 설정 · 세션 끊김 · 자동 플레이 기대와 다름), 2 잘못된 인자 · 열지 못한 게임 (헤드리스)

#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "apps/client/ClientOptions.hpp"
#include "apps/client/FrameRenderer.hpp"
#include "apps/client/GameApp.hpp"
#include "apps/client/NetworkSession.hpp"
#include "apps/client/ReleaseFeed.hpp"
#include "apps/client/UserSettings.hpp"
#include "apps/shell/GuiWindowHost.hpp"
#include "appservices/PlayerLibrary.hpp"
#include "core/scenarios/PlayScript.hpp"
#include "foundation/job/JobSystem.hpp"
#include "platform/common/Audio.hpp"
#include "platform/common/Gamepad.hpp"
#include "platform/common/Platform.hpp"
#include "platform/common/Window.hpp"
#include "render/asset/MaterialLibrary.hpp"

namespace sbx::client {

inline constexpr int kExitOk = 0;
inline constexpr int kExitError = 1;
inline constexpr int kExitBadArgs = 2;

struct LaunchApp {
    const char* name = "GenesyraClient"; // 실행 파일 이름 (로그 · 충돌 보고 · 보고 묶음 · 끝 줄)
    const char* windowTitle = "Genesyra";
    bool studio = false; // 제작 도구 — 게임 열기 (--play · --player · .sbpkg) 를 거절. 아니면 제작 옵션을 거절
};

class GameLaunch {
public:
    explicit GameLaunch(LaunchApp app);
    ~GameLaunch();
    GameLaunch(const GameLaunch&) = delete;
    GameLaunch& operator=(const GameLaunch&) = delete;

    // 값이면 그 종료 코드로 끝낸다
    [[nodiscard]] std::optional<int> parse(int argc, char** argv);
    [[nodiscard]] std::optional<int> start();

    // start 뒤
    [[nodiscard]] const ClientOptions& options() const noexcept { return *m_opts; }
    [[nodiscard]] std::vector<std::string>& notices() noexcept { return m_notices; }
    [[nodiscard]] const std::filesystem::path& configRoot() const noexcept { return m_configRoot; }
    [[nodiscard]] const std::filesystem::path& assetRoot() const noexcept { return m_assetRoot; }
    [[nodiscard]] const std::filesystem::path& contentRoot() const noexcept { return m_contentRoot; }
    [[nodiscard]] const WorldSaveDefaults& saveDefaults() const noexcept { return m_saveDefaults; }
    [[nodiscard]] NetworkSession* world() const noexcept { return m_world.get(); }
    // --play 를 열지 못했다 (v0.8 NG-03 — 창이면 오류 화면)
    [[nodiscard]] const std::optional<apps::PlayError>& playError() const noexcept { return m_playError; }
    // 홈에서 여는 세션 (Studio 프로젝트 · Player 게임 파일) — --world <경로> 와 같은 길 (v0.8 M6-T1 · NG-03)
    [[nodiscard]] OpenWorldFn openWorld();
    // 게임 프레임의 칸 (Player · Studio 같은 값, ADR-0259 · 0262). 알림을 옮긴다
    void fill(GameConfig& g);
    // 앱이 가져가는 키 맵 (한 번)
    [[nodiscard]] platform::ActionMap takeActions();
    [[nodiscard]] platform::IWindow& window() noexcept { return *m_window; }
    [[nodiscard]] platform::IAudioBackend& audio() noexcept { return *m_audio; }

    // 앱 (PlayerApplication · StudioApplication) 을 끝까지 돌리고 끝 보고. beforeShutdown = 앱의 끝 보고 (렌더러를 닫기 전)
    template <class App>
    int run(App& app, const std::function<void()>& beforeShutdown = {}) {
        const int code = app.run(beginRun());
        return endRun(code, app.totalTimings(), app.frameCount(), app.state(), beforeShutdown);
    }

private:
    platform::FramePacer* beginRun();
    int endRun(int code, const FrameTimings& total, u64 frames, AppState state, const std::function<void()>& beforeShutdown);
    Expected<std::unique_ptr<NetworkSession>> makeSession(const ClientOptions& o, const WorldSaveDefaults& saves);
    void loadMaterials();

    LaunchApp m_app;
    std::vector<std::string> m_args; // UTF-8 (argv[0] 포함 — 충돌 보고 · 보고 묶음)
    std::optional<ClientOptions> m_opts;

    std::vector<std::string> m_notices;
    UserSettings m_user;
    std::filesystem::path m_configRoot;
    std::filesystem::path m_packageCache; // 비면 기본 (임시 폴더의 sbx-packages)
    std::shared_future<FeedCheck> m_lateFeed;
    std::optional<platform::ActionMap> m_actions;
    std::optional<platform::ActionMap> m_defaultActions;
    std::filesystem::path m_assetRoot;
    std::filesystem::path m_contentRoot;
    WorldSaveDefaults m_saveDefaults;
    std::optional<scenario::PlayScript> m_script;
    std::optional<apps::PlayError> m_playError;
    f64 m_fps = 0;

    // 부수는 차례 = 선언의 반대 — 페이싱 · 패드 · UI · 세션 · 오디오 · 렌더러 · Worker · 창 (스왑체인은 창을 쓴다 · Worker 는 렌더러보다 오래)
    std::unique_ptr<platform::IWindow> m_window;
    std::unique_ptr<JobSystem> m_jobs; // 에셋 디코드 Worker (렌더러가 있을 때만 쓴다)
    std::unique_ptr<IFrameRenderer> m_renderer;
    render::MaterialLibrary m_materials;
    bool m_materialsLoaded = false;
    std::unique_ptr<platform::IAudioBackend> m_audio;
    bool m_audioShut = false;
    std::unique_ptr<NetworkSession> m_world;
    std::unique_ptr<appshell::GuiWindowHost> m_ui; // 렌더러의 GPU 층을 빌린다 (렌더러보다 늦게 선언 — 먼저 부순다)
    std::unique_ptr<platform::IGamepadSource> m_gamepads;
    std::unique_ptr<platform::FramePacer> m_pacer;
};

} // namespace sbx::client
