// GenesyraClient 진입점 (APP-C-02 조각 2, ADR-0263 — 게임, ADR-0242): 준비 · 끝 보고는 게임 층 GameLaunch, 앱은 Player 앱 PlayerApplication
// (ADR-0262). 제작 코드 (Editor · Studio 서비스 · 화면 · Studio 앱) 를 링크하지 않는다 (루트의 sbx_forbid_link). Studio 는 studio/main.cpp.
// Windows 에서는 GUI 서브시스템 실행 파일이다 (콘솔 창이 뜨지 않는다). 로그를 보려면 --console, 또는 CLion · 리디렉션처럼 출력이 이미
// 연결된 곳에서 실행한다. WinMain 대신 main (07 6.1).
#include <filesystem>
#include <string>

#include "apps/client/GameLaunch.hpp"
#include "apps/client/player/PlayerApplication.hpp"
#include "appservices/PlayerLibrary.hpp"
#include "foundation/log/Log.hpp"

int main(int argc, char** argv) {
    using namespace sbx;
    using namespace sbx::client;
    GameLaunch launch({"GenesyraClient", "Genesyra", false});
    if (const auto code = launch.parse(argc, argv)) {
        return *code;
    }
    if (const auto code = launch.start()) {
        return *code;
    }
    const ClientOptions& opts = launch.options();
    // 최근 게임 (v0.8 NG-03 — 설정 폴더 player.json, 안전 모드면 저장하지 않는다)
    apps::PlayerLibrary library(opts.safeMode ? std::filesystem::path() : launch.configRoot() / "player.json");
    for (const std::string& w : library.takeWarnings()) {
        log::warn("client", "{}", w);
        launch.notices().push_back(w);
    }
    if (opts.player && launch.world() != nullptr && opts.world) { // --play 로 연 게임을 최근 목록에 (--world · --connect 는 아니다)
        const std::string& p = *opts.world;
        library.remember(apps::recentGameOf(std::filesystem::path(std::u8string(p.begin(), p.end()))));
    }
    PlayerConfig cfg;
    cfg.library = &library;
    cfg.playError = launch.playError();
    cfg.openWorld = launch.openWorld();
    cfg.playerTitle = !opts.console; // --console (진단) 이면 진단 줄 제목 그대로
    launch.fill(cfg);
    PlayerApplication app(launch.window(), launch.takeActions(), launch.audio(), std::move(cfg));
    return launch.run(app);
}
