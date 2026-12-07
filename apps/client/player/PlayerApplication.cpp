#include "apps/client/player/PlayerApplication.hpp"

#include <format>
#include <utility>

#include <imgui.h>

#include "apps/client/ui/NoticesPanel.hpp"
#include "foundation/diag/Report.hpp"
#include "foundation/log/Log.hpp"
#include "theme/imgui/ImGuiTheme.hpp"

namespace sbx::client {

using namespace sbx::platform;

PlayerApplication::PlayerApplication(IWindow& window, ActionMap actions, IAudioBackend& audio, PlayerConfig config)
    : m_window(window), m_config(std::move(config)), m_app(window, std::move(actions), audio, m_config) {
    log::info("client", "Player 모드");
    if (m_config.ui != nullptr) { // Studio 와 같은 위젯 테마 (어두움 · 보통 간격 — 받는 사람은 테마를 고르지 않는다)
        ImGuiStyle& style = ImGui::GetStyle();
        theme::applyStudioTheme(style, theme::Density::Comfortable, style.FontScaleDpi > 0.f ? style.FontScaleDpi : 1.f,
                                theme::Theme::Dark);
    }
}

void PlayerApplication::afterKeys() {
    if (takeLateFeed(m_config.lateFeed, m_config.notices)) { // v0.5 M1-T4 — 새 버전이면 "알림" 창을 연다
        m_noticesOpen = true;
    }
}

void PlayerApplication::drawUi(const UiPass& /*pass*/) {
    drawNotices(m_config.notices, m_noticesOpen);
    if (m_app.state() == AppState::MainMenu && m_config.world == nullptr) {
        homeFrame();
    }
}

void PlayerApplication::homeFrame() {
    std::optional<PlayerAction> a;
    if (m_config.playError) {
        a = drawPlayError(m_home, *m_config.playError);
    } else if (m_config.library != nullptr) {
        a = drawPlayerHome(m_home, *m_config.library, m_config.engineVersion);
    }
    if (!a) {
        return;
    }
    switch (a->kind) {
    case PlayerAction::Kind::OpenGame:
        openGame(a->path);
        break;
    case PlayerAction::Kind::Forget:
        if (m_config.library != nullptr) {
            m_config.library->forget(a->path);
        }
        break;
    case PlayerAction::Kind::MakeReport:
        makeReport();
        break;
    case PlayerAction::Kind::Back:
        m_config.playError.reset();
        m_home.reportPath.clear();
        break;
    case PlayerAction::Kind::Quit:
        (void)request(AppState::Shutdown);
        break;
    }
}

void PlayerApplication::openGame(const std::filesystem::path& package) {
    if (!m_config.openWorld) {
        m_home.failed = true;
        m_home.message = "이 실행은 게임을 열 수 없다 (세션을 만들 길이 없다)";
        return;
    }
    Expected<OpenedWorld> w = m_config.openWorld(package);
    if (!w) {
        const apps::PlayError e = apps::describePlayError(w.error());
        log::error("client", "게임을 열 수 없다: {} — {}", e.title, e.detail);
        m_config.playError = e;
        m_home.reportPath.clear();
        return;
    }
    m_ownedWorld = std::move(w->session);
    m_config.world = m_ownedWorld.get(); // 다음 프레임 끝에 Connecting (GameApp 의 세션 흐름)
    if (m_config.library != nullptr) {
        m_config.library->remember(apps::recentGameOf(package));
    }
    m_home.message.clear();
    log::info("client", "게임을 연다: {}", package.generic_string());
}

void PlayerApplication::makeReport() {
    diag::ReportInfo info;
    info.app = m_config.appName;
    info.reason = m_config.playError ? std::format("Player — {}", m_config.playError->title) : std::string("Player 보고");
    if (m_config.playError) {
        info.context.emplace_back("error", m_config.playError->detail);
    }
    const Expected<std::filesystem::path> dir = diag::createReportDir(diag::defaultReportsRoot(), info.app);
    if (!dir) {
        m_home.reportPath = std::format("만들지 못했다 — {}", dir.error().describe());
        return;
    }
    if (const Expected<void> w = diag::writeReport(*dir, info, log::recentLines(), diag::defaultScrubRules()); !w) {
        m_home.reportPath = std::format("만들지 못했다 — {}", w.error().describe());
        return;
    }
    m_home.reportPath = dir->generic_string();
    log::info("client", "보고 묶음: {}", m_home.reportPath);
}

std::optional<std::string> PlayerApplication::title() {
    if (!m_config.playerTitle) {
        return std::nullopt; // 진단 줄 (--console)
    }
    return playerTitle();
}

std::string PlayerApplication::playerTitle() const {
    constexpr const char* kApp = "Genesyra Player";
    if (m_app.state() != AppState::InWorld || m_config.world == nullptr) {
        return kApp;
    }
    const WorldInfo w = m_config.world->info(); // 게임 이름 (패키지의 이름 — 프로젝트 폴더가 아니다)
    return std::format("{} — {}", w.game.empty() ? w.name : w.game, kApp);
}

} // namespace sbx::client
