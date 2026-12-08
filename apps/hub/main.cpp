// GenesyraHub 진입점 (APP-E-01, ADR-0246) — 플랫폼 런처. 설치된 프로그램 · 판, 최근 프로젝트 (Studio · IDE), 게임 라이브러리 (Player),
// 띄운 서버를 보이고, 고른 것을 다른 프로그램으로 따로 띄운다 (proc::spawnDetached — Hub 를 닫아도 돈다). 다른 프로그램을 링크하지 않는다:
// GenesyraNetwork · GenesyraEditor · GenesyraStudioGui · GenesyraIdeGui · GenesyraStudioApp · GenesyraClientGame 은 루트의 sbx_forbid_link 가 막는다.
//
// frame: 창 이벤트 → ImGui (글꼴 · IME — 앱 셸) → UiHost (HubScreen — GraphicsUI 배치 · 입력) → 그리기 명령을 ImDrawList 로 (과도기 경로,
// IDE 와 같다) → 렌더러 (바탕 + UI). --headless 는 창 · GPU 없이 같은 frame 을 돈다 — 띄우기는 명령을 로그에만 낸다.
//
// Windows 에서는 GUI 서브시스템 실행 파일이다 (콘솔 창이 뜨지 않는다). 로그를 보려면 --console.

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <imgui.h>

#include "appservices/ProgramCatalog.hpp"
#include "apps/hub/HubOptions.hpp"
#include "apps/shell/GraphicsUiImGuiBridge.hpp"
#include "apps/shell/GraphicsUiPresenter.hpp"
#include "apps/shell/ImGuiLayer.hpp"
#include "apps/shell/UiRenderer.hpp"
#include "core/version/ProgramVersion.hpp"
#include "editor/services/StudioTokens.hpp"
#include "foundation/BuildInfo.hpp"
#include "foundation/io/AppPaths.hpp"
#include "foundation/io/Console.hpp"
#include "foundation/log/Log.hpp"
#include "hub/gui/HubScreen.hpp"
#include "hub/services/HubService.hpp"
#include "platform/common/HeadlessWindow.hpp"
#include "platform/common/Platform.hpp"
#include "platform/process/Process.hpp"
#include "uihost/UiHost.hpp"

namespace {

constexpr int kExitOk = 0;
constexpr int kExitError = 1;
constexpr int kExitBadArgs = 2;

void printText(const std::string& s) {
    std::fwrite(s.data(), 1, s.size(), stdout);
    std::fflush(stdout);
}

std::string utf8Of(const std::filesystem::path& p) {
    const std::u8string u = p.u8string();
    return {u.begin(), u.end()};
}

} // namespace

int main(int argc, char** argv) {
    using namespace sbx;
    console::useUtf8Output();
    const std::vector<std::string> argStore = console::utf8Arguments(argc, argv);
    std::vector<std::string_view> args(argStore.begin() + (argStore.empty() ? 0 : 1), argStore.end());
    auto opts = hub::parseHubOptions(args);
    if (!opts) {
        platform::attachConsole();
        log::error("hub", "{}", opts.error().message);
        printText(hub::hubUsage());
        return kExitBadArgs;
    }
    if (opts->console || opts->showHelp || opts->showVersion || opts->showVersionJson) {
        platform::attachConsole();
        console::useUtf8Output();
    }
    if (opts->showHelp) {
        printText(hub::hubUsage());
        return kExitOk;
    }
    if (opts->showVersionJson) { // APP-F-02 (ADR-0265)
        printText(version::programVersionJson("GenesyraHub") + "\n");
        return kExitOk;
    }
    if (opts->showVersion) {
        printText(std::format("GenesyraHub {} (commit {}, {}, {})\nwindow {}\n", build::kVersionString, build::kGitCommit,
                              build::kSystemName, build::kCompilerId, platform::windowBackendName()));
        return kExitOk;
    }
    if (opts->logLevel) {
        log::setLevel(*opts->logLevel);
    }

    // 설정 폴더 — 창이면 사용자 설정 폴더, 헤드리스는 --config-dir 일 때만 (시험이 사용자 설정을 읽지 않게)
    hub::services::HubPaths paths;
    if (opts->configDir) {
        paths.configDir = std::filesystem::path(std::u8string(opts->configDir->begin(), opts->configDir->end()));
    } else if (!opts->headless) {
        paths.configDir = io::userConfigDir();
    }
    const std::filesystem::path self = io::executablePath();
    paths.programDir = self.parent_path();
    paths.exeExt = utf8Of(self.extension());
    // 띄우기 — 창이면 따로 (Hub 가 끝나도 돈다), 헤드리스는 명령만 로그에 (시험이 프로그램 창을 띄우지 않게)
    // --launch-append (시험): 헤드리스도 실제로 따로 띄운다 — 명령 끝에 그 인자들 (띄운 프로그램도 헤드리스로)
    const bool headless = opts->headless;
    hub::services::HubLauncher launcher = [headless, append = opts->launchAppend](const std::vector<std::string>& command) -> Expected<u64> {
        if (headless && append.empty()) {
            log::info("hub", "띄우기 (헤드리스 — 띄우지 않는다): {}", apps::displayCommand(command));
            return u64{0};
        }
        if (headless) {
            std::vector<std::string> full = command;
            full.insert(full.end(), append.begin(), append.end());
            log::info("hub", "띄우기 (헤드리스 — --launch-append): {}", apps::displayCommand(full));
            return proc::spawnDetached(full);
        }
        log::info("hub", "띄우기: {}", apps::displayCommand(command));
        return proc::spawnDetached(command);
    };
    hub::services::HubService service(paths, std::move(launcher));
    service.refresh(!opts->noProbe);
    log::info("hub", "GenesyraHub {} — 설정 {} · 프로그램 {} · 프로젝트 {} · 게임 {} · 서버 {}", build::kVersionString,
              paths.configDir.empty() ? std::string("없음") : paths.configDir.generic_string(), service.programs().size(),
              service.projects().size(), service.games().size(), service.servers().size());
    for (const apps::InstalledProgram& p : service.programs()) {
        log::info("hub", "  {} {}", p.name, p.present ? (p.version.empty() ? std::string("있음") : p.version) : std::string("없음"));
    }
    for (const std::string& w : service.warnings()) {
        log::warn("hub", "{}", w);
    }

    platform::WindowDesc desc;
    desc.width = opts->width;
    desc.height = opts->height;
    desc.title = "Genesyra Hub";
    std::unique_ptr<platform::IWindow> window;
    if (opts->headless) {
        window = std::make_unique<platform::HeadlessWindow>(desc);
    } else {
        auto w = platform::createWindow(desc);
        if (!w) {
            log::error("hub", "창을 만들지 못했다: {}", w.error().describe());
            return kExitError;
        }
        window = std::move(*w);
    }
    std::unique_ptr<appshell::UiRenderer> renderer;
    if (!opts->headless) {
        auto r = appshell::createUiRenderer(*window, true);
        if (!r) {
            log::error("hub", "렌더러를 만들지 못했다: {}", r.error().describe());
            return kExitError;
        }
        renderer = std::move(*r);
    }
    appshell::ImGuiLayerDesc ud;
    ud.font = opts->font;
    auto layer = std::make_unique<appshell::ImGuiLayer>(*window, ud);
    const bool uiRendered = renderer != nullptr && renderer->attachImGui(layer->io(), layer->platformIo());

    appshell::GuiImGuiTextMeasure text; // ImGui frame 안에서 잰다 (배치는 frame 안에서만)
    auto host = uihost::UiHost::create(text);
    if (!host) {
        log::error("hub", "UI 호스트를 만들지 못했다: {}", host.error().describe());
        return kExitError;
    }
    hub::gui::HubScreen screen(service, std::string(build::kVersionString));
    appshell::GraphicsUiPresenter presenter; // GPU 층 (SdkRenderer) 또는 과도기 브리지 (UI-R1-10, ADR-0282)
    screen.setTheme(editor::services::studioThemeFromName(opts->theme.value_or("dark")).value_or(editor::services::StudioTheme::Dark));
    screen.setProbeOnRefresh(!opts->noProbe);
    if (opts->section) {
        screen.selectSection(static_cast<hub::services::HubSection>(hub::sectionIndex(*opts->section).value_or(0)));
    }
    if (auto r = (*host)->setScreen(&screen); !r) {
        log::error("hub", "Hub 화면을 올리지 못했다: {}", r.error().describe());
        return kExitError;
    }
    if (opts->select) {
        if (*opts->select >= screen.rowCount()) {
            log::error("hub", "--select {} — 이 갈래에는 {} 개", *opts->select, screen.rowCount());
            if (opts->headless) {
                return kExitError;
            }
        } else {
            screen.select(static_cast<usize>(*opts->select));
        }
    }

    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    u64 frames = 0;
    int exitCode = kExitOk;
    platform::PlatformEventQueue events;
    while (!screen.quitRequested()) {
        events.clear();
        window->pollEvents(events);
        bool close = false;
        for (const platform::PlatformEvent& e : events.events()) {
            if (const auto* r = std::get_if<platform::Resized>(&e); r != nullptr && renderer) {
                renderer->resize(r->framebuffer.width, r->framebuffer.height);
            }
            close = close || std::holds_alternative<platform::CloseRequested>(e);
        }
        if (close) {
            break;
        }
        if (window->minimized() && !opts->headless) {
            window->waitEvents(std::chrono::milliseconds(100));
            continue;
        }
        const double dt = opts->headless ? 1.0 / 60.0 : std::chrono::duration<double>(Clock::now() - last).count();
        last = Clock::now();
        layer->feed(events.events());
        layer->beginFrame(dt);
        const float scale = ImGui::GetStyle().FontScaleDpi > 0.f ? ImGui::GetStyle().FontScaleDpi : 1.f;
        (*host)->setScale(scale);
        (*host)->feed(events.events());
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        auto list = (*host)->frame({static_cast<double>(size.x), static_cast<double>(size.y)});
        if (!list) {
            log::error("hub", "Hub 화면을 그리지 못했다: {}", list.error().describe());
            exitCode = kExitError;
            (void)layer->endFrame(platform::CursorShape::Arrow);
            break;
        }
        if (*list != nullptr) {
            presenter.setGpu(uiRendered ? renderer->graphicsUi() : nullptr);
            presenter.begin({static_cast<double>(size.x), static_cast<double>(size.y)}, scale);
            presenter.add(**list);
            (void)presenter.present(*ImGui::GetBackgroundDrawList());
        }
        ImDrawData* ui = layer->endFrame(platform::CursorShape::Arrow);
        if (uiRendered) {
            renderer->render(ui);
        } else {
            layer->acknowledgeTextures();
        }
        ++frames;
        if (frames == 1 && opts->action) {
            const usize slot = static_cast<usize>(*opts->action);
            if (!screen.actionEnabled(slot)) {
                log::error("hub", "--action {} — 이 갈래 · 고른 것에서 쓸 수 없다 ({})", slot,
                           screen.actionLabel(slot).empty() ? std::string("칸 없음") : screen.actionLabel(slot));
                exitCode = kExitError;
                break;
            }
            screen.runAction(slot);
            log::info("hub", "행동 '{}': {}", screen.actionLabel(slot), screen.status());
            if (screen.statusFailed()) {
                exitCode = kExitError;
                break;
            }
        }
        if (opts->frames && frames >= *opts->frames) {
            break;
        }
        if (!renderer && !opts->headless) {
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    }
    log::info("hub", "GenesyraHub 끝: frames {} · 갈래 {} · 결과 \"{}\"", frames, hub::services::sectionTitle(screen.section()),
              screen.status());
    (void)(*host)->setScreen(nullptr);
    if (renderer) {
        renderer->detachImGui(layer->platformIo());
    }
    layer.reset();
    renderer.reset();
    return exitCode;
}
