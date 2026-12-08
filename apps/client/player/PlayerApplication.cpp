#include "apps/client/player/PlayerApplication.hpp"

#include <format>
#include <utility>

#include "foundation/diag/Report.hpp"
#include "foundation/log/Log.hpp"

namespace sbx::client {

using namespace sbx::platform;

PlayerApplication::PlayerApplication(IWindow& window, ActionMap actions, IAudioBackend& audio, PlayerConfig config)
    : m_window(window), m_config(std::move(config)), m_app(window, std::move(actions), audio, m_config) {
    log::info("client", "Player 모드");
}

IGameAppHost::Capture PlayerApplication::uiCapture(const InputState& raw) {
    // 지난 frame 의 화면 — 홈 · 오류는 창 전체, 월드 안은 알림 카드 위만. 경로 칸에 쓰는 중이면 키도
    Capture c;
    if (!m_mounted || m_config.ui == nullptr) {
        return c;
    }
    const f32 s = m_config.ui->frame().scale;
    c.mouse = m_screen->covers(raw.mousePosition.x / s, raw.mousePosition.y / s);
    c.keys = m_uiHost->textFocused();
    return c;
}

void PlayerApplication::afterKeys() {
    if (takeLateFeed(m_config.lateFeed, m_config.notices)) { // v0.5 M1-T4 — 새 버전이면 "알림" 카드를 연다
        m_noticesOpen = true;
    }
}

PlayerScreenModel PlayerApplication::screenModel() const {
    PlayerScreenModel m;
    const bool home = m_app.state() == AppState::MainMenu && m_config.world == nullptr;
    m.mode = !home ? PlayerScreenMode::World : m_config.playError ? PlayerScreenMode::Error : PlayerScreenMode::Home;
    m.version = m_config.engineVersion;
    if (m.mode == PlayerScreenMode::Home && m_config.library != nullptr) {
        m.recent = m_config.library->recent();
    }
    if (m.mode == PlayerScreenMode::Error) {
        m.error = m_config.playError;
        m.reportPath = m_home.reportPath;
    }
    m.message = m_home.message;
    m.failed = m_home.failed;
    m.notices = m_config.notices;
    m.noticesOpen = m_noticesOpen;
    return m;
}

void PlayerApplication::drawUi(const UiPass& /*pass*/) {
    if (m_config.ui == nullptr || m_uiFailed) {
        return;
    }
    PlayerScreenModel model = screenModel();
    if (model.mode == PlayerScreenMode::World && (model.notices.empty() || !model.noticesOpen)) {
        // 게임 안 · 알림 없음 — 그릴 것이 없다 (게임 UI · 스크립트 글자는 GameApp)
        if (m_mounted) {
            (void)m_uiHost->setScreen(nullptr);
            m_mounted = false;
        }
        syncTextInput({});
        return;
    }
    if (!m_uiHost) {
        auto host = uihost::UiHost::create(m_config.ui->textMeasure());
        if (!host) {
            log::error("client", "Player 화면의 GraphicsUI 호스트를 만들지 못했다: {}", host.error().describe());
            m_uiFailed = true;
            return;
        }
        m_uiHost = std::move(*host);
        // 경로 칸의 복사 · 붙여넣기 = 창의 클립보드 (탐색기의 "경로로 복사")
        m_uiHost->setClipboard({[this] { return m_window.clipboardText(); },
                                [this](std::string_view t) { m_window.setClipboardText(t); }});
        m_screen = std::make_unique<PlayerScreen>();
    }
    const PlayerScreenMode mode = model.mode;
    if (m_screen->setModel(std::move(model)) || !m_mounted) {
        if (auto r = m_uiHost->setScreen(m_screen.get()); !r) {
            log::error("client", "Player 화면을 열지 못했다: {}", r.error().describe());
            m_uiFailed = true;
            return;
        }
        m_mounted = true;
    }
    const appshell::GuiWindowFrame& frame = m_config.ui->frame();
    m_uiHost->setScale(frame.scale);
    m_uiHost->feed(m_app.events().events());
    auto display = m_uiHost->frame(frame.logical);
    if (!display) {
        log::error("client", "Player 화면을 그리지 못했다 — 이 실행은 UI 없이: {}", display.error().describe());
        m_uiFailed = true;
        return;
    }
    m_config.ui->add(**display);
    m_config.ui->markShown(mode == PlayerScreenMode::World ? "알림" : "Genesyra Player");
    syncTextInput(m_uiHost->textInput());
    if (m_screen->takeCloseNotices()) {
        m_noticesOpen = false;
    }
    if (const std::optional<PlayerAction> a = m_screen->takeAction()) {
        apply(*a);
    }
}

// 글자 칸에 포커스가 있으면 창의 글자 입력 (IME) 을 켜고 후보 창을 캐럿에 — 우리가 켠 것만 끈다 (Studio · 게임 UI 와 같은 규칙)
void PlayerApplication::syncTextInput(const uihost::TextInputState& ti) {
    if (ti.active && !m_window.textInputActive()) {
        m_window.setTextInputActive(true);
        m_textInput = true;
    } else if (!ti.active && m_textInput) {
        m_window.setTextInputActive(false);
        m_textInput = false;
    }
    if (ti.active && ti.caret) {
        m_window.setTextInputArea(static_cast<f32>(ti.caret->x), static_cast<f32>(ti.caret->y),
                                  static_cast<f32>(ti.caret->height));
    }
}

void PlayerApplication::apply(const PlayerAction& a) {
    switch (a.kind) {
    case PlayerAction::Kind::OpenGame:
        openGame(a.path);
        break;
    case PlayerAction::Kind::Forget:
        if (m_config.library != nullptr) {
            m_config.library->forget(a.path);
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
