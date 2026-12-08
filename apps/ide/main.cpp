// GenesyraIDE 진입점 (IDE-P2, ADR-0217) — 스크립트 · 코드 개발 환경. GenesyraClient 와 따로 실행한다: 게임 월드 · 시뮬레이션 · 네트워크
// 세션을 만들지 않는다 (GenesyraNetwork · GenesyraEditor (ImGui 패널) · 클라이언트 코드를 링크하지 않는다 — 루트의 sbx_forbid_link).
//
// frame: 창 이벤트 → ImGui (글꼴 · IME · 클립보드 — 앱 셸) → IdeWorkspace (GraphicsUI 도킹 · 패널) → 그리기 명령을 ImDrawList 로 (과도기 경로) →
// 렌더러 (바탕 + UI). --headless 는 창 · GPU 없이 같은 frame 을 돈다 (시험).
//
// Windows 에서는 GUI 서브시스템 실행 파일이다 (콘솔 창이 뜨지 않는다). 로그를 보려면 --console.

#include <chrono>
#include <cstdio>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <imgui.h>

#include "apps/ide/IdeOptions.hpp"
#include "apps/ide/IdeProcessLauncher.hpp"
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
#include "ide/gui/IdeWorkspace.hpp"
#include "platform/common/HeadlessWindow.hpp"
#include "platform/common/Platform.hpp"
#include "platform/process/Process.hpp"
#include "render/rhi/RenderDevice.hpp"

namespace {

constexpr int kExitOk = 0;
constexpr int kExitError = 1;
constexpr int kExitBadArgs = 2;

void printText(const std::string& s) {
    std::fwrite(s.data(), 1, s.size(), stdout);
    std::fflush(stdout);
}

} // namespace

int main(int argc, char** argv) {
    using namespace sbx;
    console::useUtf8Output();
    const std::vector<std::string> argStore = console::utf8Arguments(argc, argv);
    std::vector<std::string_view> args(argStore.begin() + (argStore.empty() ? 0 : 1), argStore.end());
    auto opts = ide::parseIdeOptions(args);
    if (!opts) {
        platform::attachConsole();
        log::error("ide", "{}", opts.error().message);
        printText(ide::ideUsage());
        return kExitBadArgs;
    }
    if (opts->console || opts->showHelp || opts->showVersion || opts->showVersionJson) {
        platform::attachConsole();
        console::useUtf8Output();
    }
    if (opts->showHelp) {
        printText(ide::ideUsage());
        return kExitOk;
    }
    if (opts->showVersionJson) { // APP-F-02 (ADR-0265)
        printText(version::programVersionJson("GenesyraIDE") + "\n");
        return kExitOk;
    }
    if (opts->showVersion) {
        const auto rb = rhi::defaultBackend();
        printText(std::format("GenesyraIDE {} (commit {}, {}, {})\nwindow {}, render {}\n", build::kVersionString, build::kGitCommit,
                              build::kSystemName, build::kCompilerId, platform::windowBackendName(),
                              rb == rhi::BackendType::Auto ? std::string_view("none") : rhi::backendName(rb)));
        return kExitOk;
    }
    if (opts->logLevel) {
        log::setLevel(*opts->logLevel);
    }

    platform::WindowDesc desc;
    desc.width = opts->width;
    desc.height = opts->height;
    desc.title = "GenesyraIDE";
    std::unique_ptr<platform::IWindow> window;
    if (opts->headless) {
        window = std::make_unique<platform::HeadlessWindow>(desc);
    } else {
        auto w = platform::createWindow(desc);
        if (!w) {
            log::error("ide", "창을 만들지 못했다: {}", w.error().describe());
            return kExitError;
        }
        window = std::move(*w);
    }
    std::unique_ptr<appshell::UiRenderer> renderer;
    if (!opts->headless) {
        auto r = appshell::createUiRenderer(*window, true);
        if (!r) {
            log::error("ide", "렌더러를 만들지 못했다: {}", r.error().describe());
            return kExitError;
        }
        renderer = std::move(*r);
    }

    appshell::ImGuiLayerDesc ud;
    ud.font = opts->font;
    auto layer = std::make_unique<appshell::ImGuiLayer>(*window, ud);
    const bool uiRendered = renderer != nullptr && renderer->attachImGui(layer->io(), layer->platformIo());
    log::info("ide", "GenesyraIDE {} — 창 {}, 렌더러 {}, 글꼴 {}", build::kVersionString, window->backendName(),
              renderer ? renderer->status() : std::string("없음"), layer->fontName());

    appshell::GuiImGuiTextMeasure text; // ImGui frame 안에서 잰다 (배치는 frame 안에서만)
    auto made = ide::gui::IdeWorkspace::create(text);
    if (!made) {
        log::error("ide", "IDE 작업 공간을 만들지 못했다: {}", made.error().describe());
        return kExitError;
    }
    ide::gui::IdeWorkspace& ws = **made;
    appshell::GraphicsUiPresenter presenter; // GPU 층 (SdkRenderer) 또는 과도기 브리지 (UI-R1-10, ADR-0282)
    ws.setTheme(editor::services::studioThemeFromName(opts->theme.value_or("dark")).value_or(editor::services::StudioTheme::Dark));
    // 사용자 설정 (ADR-0221) — 창이면 <사용자 설정 폴더>/ide.json, 헤드리스는 --settings 를 줄 때만 (시험이 사용자 설정을 건드리지 않게)
    std::filesystem::path settingsFile;
    if (opts->settings) {
        settingsFile = std::filesystem::path(std::u8string(opts->settings->begin(), opts->settings->end()));
    } else if (!opts->noSettings && !opts->headless) {
        settingsFile = io::userConfigDir() / "ide.json";
    }
    ws.useSettings(settingsFile, !opts->theme.has_value());
    // 작업 복구 (ADR-0225) — 설정과 같은 폴더의 ide-recovery/ (설정이 없으면 — 헤드리스 기본 · --no-settings — 꺼짐)
    ws.useRecovery(settingsFile.empty() ? std::filesystem::path() : settingsFile.parent_path() / "ide-recovery");
    // 검사 · 빌드 · 실행 (ADR-0222) — 엔진 에셋은 sbx check 와 같은 곳, 실행 파일은 IDE 옆 (같은 빌드 · 같은 배포 묶음)
    ws.setBuild(io::dataDir("assets", SBX_DEFAULT_ASSETS_DIR));
    ide::IdeProcessLauncher launcher;
    {
        const std::filesystem::path self = io::executablePath();
        const std::filesystem::path dir = self.parent_path();
        const std::filesystem::path ext = self.extension();
        std::error_code ec;
        const auto exe = [&](std::string_view name) {
            std::filesystem::path p = dir / (std::string(name) + ext.string());
            return std::filesystem::is_regular_file(p, ec) ? p : std::filesystem::path();
        };
        ide::services::IdeRunPaths paths{exe("GenesyraClient"), exe("GenesyraServer")};
        log::info("ide", "실행 파일: 클라이언트 {} · 서버 {}", paths.clientExe.empty() ? "없음" : paths.clientExe.generic_string(),
                  paths.serverExe.empty() ? "없음" : paths.serverExe.generic_string());
        ws.setRunner(&launcher, std::move(paths));
    }
    log::info("ide", "설정: {} · 최근 프로젝트 {}", settingsFile.empty() ? std::string("없음") : settingsFile.generic_string(),
              ws.settings().recent().size());
    // Git 상태 (ADR-0237) — 창 모드만 (헤드리스 · CI 는 git 을 띄우지 않는다). 다른 스레드에서 부른다 — runProcess 는 상태가 없다
    if (!opts->headless) {
        ws.setGitRunner([](const std::vector<std::string>& command) -> Expected<ide::services::IdeProcessOutput> {
            auto r = proc::runProcess(command, {}, 4u << 20);
            if (!r) {
                return std::unexpected(r.error());
            }
            return ide::services::IdeProcessOutput{r->exitCode, std::move(r->output)};
        });
    }
    // Studio 연결 (ADR-0235) — 창 모드만 (헤드리스 · 시험은 사용자 설정 폴더에 쓰지 않는다)
    if (!opts->headless && !opts->noIdeLink) {
        if (auto r = ws.useIdeLink(editor::services::defaultIdeLinkDir()); !r) {
            log::warn("ide", "Studio 연결을 열지 못했다 (혼자 돈다): {}", r.error().describe());
        } else {
            log::info("ide", "Studio 연결: {}", ws.ideLink()->record().generic_string());
        }
    }
    platform::IWindow* win = window.get();
    ws.setClipboard({[win] { return win->clipboardText(); }, [win](std::string_view t) { win->setClipboardText(t); }});
    int exitCode = kExitOk;
    if (opts->project) {
        if (auto r = ws.openProject(std::filesystem::path(std::u8string(opts->project->begin(), opts->project->end()))); !r) {
            log::error("ide", "프로젝트를 열지 못했다: {}", r.error().describe());
            ws.log("프로젝트를 열지 못했다: " + r.error().describe());
            exitCode = opts->headless ? kExitError : kExitOk; // 시험이 잡게 — 창이면 IDE 는 그대로 연다
        } else {
            log::info("ide", "프로젝트: {} (파일 · 폴더 {})", ws.project()->root().generic_string(), ws.project()->files().size());
            if (opts->open) {
                if (auto f = ws.openFile(*opts->open); !f) {
                    log::error("ide", "파일을 열지 못했다: {}", f.error().describe());
                    ws.log("열지 못했다: " + f.error().describe());
                    exitCode = opts->headless ? kExitError : kExitOk;
                } else {
                    if (opts->line) {
                        ws.goToLine(*opts->open, *opts->line, opts->column.value_or(1));
                    }
                    log::info("ide", "문서: {}{}", *opts->open, opts->line ? std::format(":{}", *opts->line) : std::string());
                }
            }
        }
    } else if (ws.reopenLastProject()) { // 설정 화면의 "시작할 때 마지막 프로젝트 열기" (ADR-0228)
        log::info("ide", "마지막 프로젝트: {}", ws.project()->root().generic_string());
    }

    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    double now = 0.0; // 앱 시각 (초) — 진단의 입력 멈춤 300 ms (헤드리스는 frame 마다 1/60 초)
    u64 frames = 0;
    bool textInputByUs = false;
    std::string lastTitle;
    platform::PlatformEventQueue events;
    while (true) {
        events.clear();
        window->pollEvents(events);
        for (const platform::PlatformEvent& e : events.events()) {
            if (const auto* r = std::get_if<platform::Resized>(&e); r != nullptr && renderer) {
                renderer->resize(r->framebuffer.width, r->framebuffer.height);
            }
            if (std::holds_alternative<platform::CloseRequested>(e)) {
                ws.requestQuit(); // 창 닫기 — 고친 문서가 있으면 고르기 (모두 저장 · 버리기 · 취소), 없으면 곧 끝
            }
        }
        if (ws.quitRequested()) {
            break;
        }
        if (window->minimized() && !opts->headless) {
            window->waitEvents(std::chrono::milliseconds(100)); // 최소화 중에는 그리지 않는다 (유휴 CPU · GPU)
            continue;
        }
        const double dt = opts->headless ? 1.0 / 60.0 : std::chrono::duration<double>(Clock::now() - last).count();
        last = Clock::now();
        now += dt;
        ws.setTime(now);
        layer->feed(events.events());
        layer->beginFrame(dt);
        const float scale = ImGui::GetStyle().FontScaleDpi > 0.f ? ImGui::GetStyle().FontScaleDpi : 1.f;
        ws.setScale(scale);
        ws.feed(events.events());
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        auto draw = ws.frame({static_cast<double>(size.x), static_cast<double>(size.y)});
        if (!draw) {
            log::error("ide", "작업 공간을 그리지 못했다: {}", draw.error().describe());
            exitCode = kExitError;
            (void)layer->endFrame(platform::CursorShape::Arrow);
            break;
        }
        // 크롬 (배경 · 탭 · 분할선) → 패널마다 그 내용 원점 (UI 단위) → 끌기 미리보기 — 하나로 합쳐 GPU 층 (없으면 브리지)
        presenter.setGpu(uiRendered ? renderer->graphicsUi() : nullptr);
        presenter.begin({static_cast<double>(size.x), static_cast<double>(size.y)}, scale);
        presenter.add((*draw)->chrome);
        for (const editor::gui::WorkspaceDraw::Pane& p : (*draw)->panes) {
            presenter.add(*p.list, p.origin);
        }
        presenter.add((*draw)->overlay);
        (void)presenter.present(*ImGui::GetBackgroundDrawList());
        // 글자 입력 (IME) — 편집기 · 글 칸에 포커스가 있는 동안만 켠다 (우리가 켠 것만 끈다)
        const uihost::TextInputState ti = ws.dock().textInput();
        if (ti.active && !window->textInputActive()) {
            window->setTextInputActive(true);
            textInputByUs = true;
        } else if (!ti.active && textInputByUs) {
            window->setTextInputActive(false);
            textInputByUs = false;
        }
        if (ti.active && ti.caret) {
            window->setTextInputArea(static_cast<float>(ti.caret->x), static_cast<float>(ti.caret->y),
                                     static_cast<float>(ti.caret->height));
        }
        if (std::string title = ws.title(); title != lastTitle) {
            window->setTitle(title);
            lastTitle = std::move(title);
        }
        ImDrawData* ui = layer->endFrame(platform::CursorShape::Arrow);
        if (uiRendered) {
            renderer->render(ui);
        } else {
            layer->acknowledgeTextures();
        }
        ++frames;
        if (opts->frames && frames >= *opts->frames) {
            break;
        }
        if (!renderer && !opts->headless) {
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    }
    if (auto saved = ws.saveSettings(); !saved) {
        log::warn("ide", "IDE 설정을 저장하지 못했다: {}", saved.error().describe());
    }
    if (ws.anyDirty()) {
        log::warn("ide", "저장하지 않은 문서가 있다 — {}",
                  ws.quitDiscarded()     ? "버리기를 골랐다"
                  : settingsFile.empty() ? "복구본 없이 끝낸다 (설정 · 복구 꺼짐)"
                                         : "복구본에 남겼다 — 다음에 열면 복구를 제안한다");
    }
    ws.finish(); // 고친 것이 없으면 깨끗이 (다음 시작에 제안하지 않는다)
    usize diagErrors = 0;
    for (const editor::ScriptMark& m : ws.diagnostics()) {
        diagErrors += m.error ? 1 : 0;
    }
    ws.stopRun();               // 띄운 게임 · 서버를 남기지 않는다
    ws.setRunner(nullptr, {});  // 작업 공간 (먼저 만들었다) 이 런처보다 오래 산다 — 런처가 없어지기 전에 떼어 둔다
    log::info("ide", "GenesyraIDE 끝: frames {} · 문서 {} · 제목 \"{}\" · 분석 {} · 진단 오류 {} · 경고 {}", frames,
              ws.documents().openDocuments().size(), lastTitle, ws.analyses(), diagErrors, ws.diagnostics().size() - diagErrors);
    if (renderer) {
        renderer->detachImGui(layer->platformIo());
    }
    layer.reset();
    renderer.reset();
    return exitCode;
}
