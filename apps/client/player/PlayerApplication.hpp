#pragma once
// Player 앱 (APP-C-02 조각 1, ADR-0262 — v0.8 NG-03 · ADR-0121 · 0242 의 Player 모드를 Studio 앱에서 꺼냄): 게임 앱 GameApp 위의 받는
// 사람 화면. 게임 앱 층 (GenesyraClientGame) — 제작 코드 (Editor · Studio 서비스 · 화면) 를 모른다. GenesyraClient 가 쓴다.
//
//   월드 없음 (MainMenu)  최근 게임 (PlayerLibrary) · 게임 파일 열기 → openWorld (main 의 세션 길) · 오류 화면 (PlayError) · 보고 묶음
//   늘                    "알림" 카드 (안전 모드 · 깨진 설정 · 새 버전 — 늦은 피드도)
//   월드 안               게임만 — 클릭은 게임의 박스 선택, 편집 · 진단 · Studio 창 · 명령 없음 (게임 UI · 스크립트 글자는 GameApp)
//   제목                  "Genesyra Player" · "<게임> — Genesyra Player" (playerTitle 이 아니면 진단 줄 — --console)
//
// 화면 = GraphicsUI (PlayerScreen — uihost 호스트, 창 frame 은 GameConfig::ui — ADR-0288). 색 = Studio 와 같은 디자인 토큰 (어두움 —
// 받는 사람은 테마를 고르지 않는다). Studio 설정 (studio.json) 은 읽지 않는다.

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "apps/client/GameApp.hpp"
#include "apps/client/player/PlayerScreen.hpp"
#include "apps/client/player/PlayerScreens.hpp"
#include "appservices/PlayerLibrary.hpp"
#include "uihost/UiHost.hpp"

namespace sbx::client {

struct PlayerConfig : GameConfig {
    // 최근 게임 (player.json — 앱보다 오래 산다, 없으면 최근 목록 없음) · 시작할 때 열지 못한 게임 (main 이 --play 를 열지 못함 —
    // 오류 화면) · 게임 파일 → 세션 (비면 열 수 없다)
    apps::PlayerLibrary* library = nullptr;
    std::optional<apps::PlayError> playError;
    OpenWorldFn openWorld;
    bool playerTitle = true; // false = 진단 줄 제목 (--console · 시험)
};

class PlayerApplication final : private IGameAppHost {
public:
    // window · audio 는 앱보다 오래 산다
    PlayerApplication(platform::IWindow& window, platform::ActionMap actions, platform::IAudioBackend& audio,
                      PlayerConfig config);

    bool frame() { return m_app.frame(*this); }
    int run(platform::FramePacer* pacer) { return m_app.run(*this, pacer); }
    Expected<void> request(AppState next) { return m_app.request(next); }

    [[nodiscard]] AppState state() const noexcept { return m_app.state(); }
    [[nodiscard]] u64 frameCount() const noexcept { return m_app.frameCount(); }
    [[nodiscard]] GameApp& gameApp() noexcept { return m_app; }
    [[nodiscard]] FrameTimings totalTimings() const noexcept { return m_app.world().stats().total(); }
    [[nodiscard]] IWorldSession* world() const noexcept { return m_config.world; } // 지금 세션 (홈에서 연 것 포함)
    [[nodiscard]] PlayerHomeState& home() noexcept { return m_home; }
    [[nodiscard]] const std::optional<apps::PlayError>& playError() const noexcept { return m_config.playError; }
    [[nodiscard]] const std::vector<std::string>& notices() const noexcept { return m_config.notices; }
    [[nodiscard]] bool noticesOpen() const noexcept { return m_noticesOpen; }
    // GraphicsUI 화면 (처음 그릴 때 만든다 — UI 가 없으면 없다). 시험 · 자동화가 부분을 찾는다
    [[nodiscard]] PlayerScreen* screen() noexcept { return m_screen.get(); }
    [[nodiscard]] uihost::UiHost* uiHost() noexcept { return m_uiHost.get(); }

    // 홈의 단추와 같은 길 (시험 · 파일 연결)
    void openGame(const std::filesystem::path& package);
    void makeReport();

private:
    // IGameAppHost (ADR-0259)
    Capture uiCapture(const platform::InputState& raw) override;
    void afterKeys() override;
    void drawUi(const UiPass& pass) override;
    std::optional<std::string> title() override;

    void apply(const PlayerAction& a);
    [[nodiscard]] PlayerScreenModel screenModel() const;
    void syncTextInput(const uihost::TextInputState& ti);
    [[nodiscard]] std::string playerTitle() const;

    platform::IWindow& m_window;
    PlayerConfig m_config; // GameApp 이 GameConfig 로 빌린다 (먼저 선언)
    // 홈에서 연 게임의 세션 — m_config.world 가 가리킨다. 게임 UI 층보다 오래 산다 (먼저 선언)
    std::unique_ptr<IWorldSession> m_ownedWorld;
    PlayerHomeState m_home;
    bool m_noticesOpen = true; // "알림" 카드 (v0.5 M1-T3)
    // GraphicsUI 화면 — 화면을 호스트 앞에 선언 (호스트가 먼저 부서진다 — 핸들러가 화면을 가리킨다)
    std::unique_ptr<PlayerScreen> m_screen;
    std::unique_ptr<uihost::UiHost> m_uiHost;
    bool m_mounted = false;   // 화면을 호스트에 걸었다 (월드 안 · 알림 없음이면 내린다)
    bool m_uiFailed = false;  // 화면을 그리지 못했다 (로그 — 이 실행은 UI 없이)
    bool m_textInput = false; // 경로 칸 때문에 창의 글자 입력 (IME) 을 우리가 켰다
    // 게임 프레임 (ADR-0259) — 위 상태보다 늦게 만들고 먼저 부순다
    GameApp m_app;
};

} // namespace sbx::client
