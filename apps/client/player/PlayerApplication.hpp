#pragma once
// Player 앱 (APP-C-02 조각 1, ADR-0262 — v0.8 NG-03 · ADR-0121 · 0242 의 Player 모드를 Studio 앱에서 꺼냄): 게임 앱 GameApp 위의 받는
// 사람 화면. 게임 앱 층 (GenesyraClientGame) — 제작 코드 (Editor · Studio 서비스 · 화면) 를 모른다. GenesyraClient 가 쓴다.
//
//   월드 없음 (MainMenu)  최근 게임 (PlayerLibrary) · 게임 파일 열기 → openWorld (main 의 세션 길) · 오류 화면 (PlayError) · 보고 묶음
//   늘                    "알림" 창 (안전 모드 · 깨진 설정 · 새 버전 — 늦은 피드도)
//   월드 안               게임만 — 클릭은 게임의 박스 선택, 편집 · 진단 · Studio 창 · 명령 없음 (게임 UI · 스크립트 글자는 GameApp)
//   제목                  "Genesyra Player" · "<게임> — Genesyra Player" (playerTitle 이 아니면 진단 줄 — --console)
//
// ImGui 테마는 Studio 와 같은 위젯 테마 (theme/ — 어두움 · 보통 간격). Studio 설정 (studio.json) 은 읽지 않는다.

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "apps/client/GameApp.hpp"
#include "apps/client/player/PlayerScreens.hpp"
#include "appservices/PlayerLibrary.hpp"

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

    // 홈의 단추와 같은 길 (시험 · 파일 연결)
    void openGame(const std::filesystem::path& package);
    void makeReport();

private:
    // IGameAppHost (ADR-0259)
    void afterKeys() override;
    void drawUi(const UiPass& pass) override;
    std::optional<std::string> title() override;

    void homeFrame();
    [[nodiscard]] std::string playerTitle() const;

    platform::IWindow& m_window;
    PlayerConfig m_config; // GameApp 이 GameConfig 로 빌린다 (먼저 선언)
    // 홈에서 연 게임의 세션 — m_config.world 가 가리킨다. 게임 UI 층보다 오래 산다 (먼저 선언)
    std::unique_ptr<IWorldSession> m_ownedWorld;
    PlayerHomeState m_home;
    bool m_noticesOpen = true; // "알림" 창 (v0.5 M1-T3)
    // 게임 프레임 (ADR-0259) — 위 상태보다 늦게 만들고 먼저 부순다
    GameApp m_app;
};

} // namespace sbx::client
