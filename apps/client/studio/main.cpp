// GenesyraStudio 진입점 (APP-C-02 조각 2, ADR-0263 — 제작 도구, ADR-0241). 준비 · 끝 보고는 게임 층 GameLaunch (GenesyraClient 와 같은 차례),
// 그 위에 Studio 서비스 (studio.json · 프로젝트 · 자동 저장 · 레이아웃 · 테스트 세션 · 빌드) 와 StudioApplication.
// Windows 에서는 GUI 서브시스템 실행 파일이다 (콘솔 창이 뜨지 않는다). 로그를 보려면 --console. WinMain 대신 main (07 6.1).
#include <cstdio>
#include <filesystem>
#include <format>
#include <string>

#include "apps/client/GameLaunch.hpp"
#include "apps/client/studio/ProcessLauncher.hpp"
#include "apps/client/studio/StudioApplication.hpp"
#include "core/components/RegisterCoreComponents.hpp"
#include "core/ecs/ComponentCatalog.hpp"
#include "core/project/GameProject.hpp"
#include "editor/services/AutosaveService.hpp"
#include "editor/services/BuildService.hpp"
#include "editor/services/LayoutService.hpp"
#include "editor/services/ProjectService.hpp"
#include "editor/services/StudioSettings.hpp"
#include "editor/services/TestService.hpp"
#include "foundation/BuildInfo.hpp"
#include "foundation/io/AppPaths.hpp"
#include "foundation/io/FileIo.hpp"
#include "foundation/log/Log.hpp"

namespace {

std::filesystem::path utf8Path(const std::string& s) {
    return std::filesystem::path(std::u8string(s.begin(), s.end()));
}

} // namespace

int main(int argc, char** argv) {
    using namespace sbx;
    using namespace sbx::client;
    GameLaunch launch({"GenesyraStudio", "GenesyraStudio", true});
    if (const auto code = launch.parse(argc, argv)) {
        return *code;
    }
    if (const auto code = launch.start()) {
        return *code;
    }
    const ClientOptions& opts = launch.options();
    const std::filesystem::path& configRoot = launch.configRoot();

    // Studio 설정 (v0.8 M6-T6 — ADR-0114): 설정 폴더의 studio.json (최근 프로젝트 · 레이아웃 · 자동 저장 주기 — 게임 클라이언트의
    // client.json 과 따로). 안전 모드는 읽지도 쓰지도 않는다. 깨진 파일은 여기서 먼저 옆으로 옮긴다
    const std::filesystem::path studioFile = opts.safeMode ? std::filesystem::path() : configRoot / "studio.json";
    const editor::services::StudioSettingsLoad studio = editor::services::loadStudioSettings(studioFile);
    for (const std::string& w : studio.warnings) {
        log::warn("studio", "{}", w);
        launch.notices().push_back(w);
    }
    // 예제 (v0.8 UI-2): 배포 묶음 · 저장소의 samples/ (홈의 "예제" — 복사해서 연다)
    const std::filesystem::path samplesRoot = io::dataDir("samples", SBX_DEFAULT_SAMPLES_DIR);
    // Studio 홈 (v0.8 M6-T1 — ADR-0111): 프로젝트 서비스 — 최근 목록은 설정 폴더의 studio.json (안전 모드면 저장하지 않는다)
    ecs::ComponentCatalog studioCatalog;
    if (auto r = comp::registerCoreComponents(studioCatalog); !r) {
        log::error("client", "{}", r.error().describe());
        return kExitError;
    }
    const SemVer engine{build::kVersionMajor, build::kVersionMinor, build::kVersionPatch, {}, {}};
    editor::services::ProjectService projects(studioCatalog, engine, launch.contentRoot(), studioFile, launch.assetRoot(),
                                              samplesRoot);
    // 자동 저장 · 크래시 복구 (v0.8 M6-T7) — 복구본은 설정 폴더 recovery/ (안전 모드면 끔 — 사용자 폴더를 쓰지 않는다)
    editor::services::AutosaveService autosave(
        opts.safeMode ? std::filesystem::path() : configRoot / "recovery",
        opts.autosaveSeconds.value_or(
            studio.settings.autosaveSeconds.value_or(editor::services::AutosaveService::kDefaultInterval)));
    // 레이아웃 (v0.8 M6-T6) — 설정 폴더 studio/layouts/ (안전 모드면 이 실행만 기본 배치). 더 새 studio.json 이면 지금 레이아웃을
    // 기억하지 않는다 (그 파일을 바꾸지 않는다)
    editor::services::LayoutService layouts(opts.safeMode ? std::filesystem::path() : configRoot / "studio" / "layouts",
                                            studio.newerVersion ? std::filesystem::path() : studioFile,
                                            studio.settings.layout);
    // 예전 ImGui 설정 옮기기 (UI-R10-04, ADR-0290) — 한 번: layouts/<이름>.ini → <이름>.ini.old (지우지 않는다 — GraphicsUI 배치
    // .guidock 으로 바꿀 수 없다, 그 이름은 프리셋에서 시작), studio.json 의 "windows" (ImGui 셸의 켜진 창) 키를 지운다.
    // 안전 모드 · 더 새 studio.json 이면 아무 것도 바꾸지 않는다
    for (const std::filesystem::path& old : layouts.retireLegacyLayouts()) {
        log::info("studio", "예전 ImGui 배치를 {} 로 옮겼다 — 읽지 않는다 (GraphicsUI 배치는 .guidock, 그 이름은 프리셋에서 시작)",
                  io::displayPath(old));
    }
    if (studio.settings.legacyWindows && !studio.newerVersion) {
        if (const auto r = editor::services::removeStudioSetting(studioFile, "windows"); r) {
            log::info("studio", "studio.json 의 예전 키 \"windows\" (ImGui 셸의 켜진 창) 를 지웠다 — 켜진 창은 작업 공간 배치가 든다");
        } else {
            log::warn("studio", "studio.json 의 예전 키 \"windows\" 를 지우지 못했다 — {}", r.error().describe());
        }
    }
    // 테스트 세션 (v0.8 ST-06-9) — 런처가 서비스보다 오래 산다 (서비스가 없어지며 남은 자식을 끝낸다)
    ProcessLauncher testLauncher;
    editor::services::TestService tests(testLauncher);
    if (!opts.layout.empty()) {
        if (const auto r = layouts.select(opts.layout); !r) {
            log::error("client", "--layout: {}", r.error().describe());
            return kExitBadArgs;
        }
    }
    // 빌드 (v0.8 M6-T3 — sbx build 와 같은 길, 일꾼 스레드)
    editor::services::BuildService builds(studioCatalog, engine, launch.assetRoot());

    AppConfig cfg;
    cfg.builds = &builds;
    cfg.autosave = &autosave;
    cfg.layouts = &layouts;
    // Studio 셸 (v0.8 UI-1): 개발자 창 · 간격 (studio.json — 안전 모드면 기본, 쓰지 않는다)
    cfg.developerPanels = studio.settings.developerPanels;
    cfg.compactDensity = studio.settings.compactDensity;
    cfg.theme = studio.settings.theme;     // v0.8 ST-06-2
    cfg.studioSettingsFile = studio.newerVersion ? std::filesystem::path() : studioFile;
    cfg.tests = &tests;
    cfg.savesRoot = launch.saveDefaults().savesRoot; // 스크립트 디버거의 기록 (v0.9 ST-06-7)
    cfg.contentRoot = launch.contentRoot();
    cfg.studioTitle = !opts.console; // --console (진단) 이면 진단 줄 제목 그대로
    {
        editor::services::TestPlan& tp = cfg.testPlan;
        // 테스트 세션의 클라이언트 — 옆의 GenesyraClient (ADR-0241)
        const std::filesystem::path self = io::executablePath();
        tp.clientExe = self.parent_path() / ("GenesyraClient" + self.extension().string());
        tp.serverExe = self.parent_path() / ("GenesyraServer" + self.extension().string());
        std::error_code ec;
        tp.logDir = std::filesystem::temp_directory_path(ec) / std::format("sbx-test-{}", opts.testPort);
        tp.clients = opts.testClients;
        tp.port = opts.testPort;
        tp.headlessFrames = opts.testHeadlessFrames;
        if (opts.testNetSim) {
            tp.netSim = {opts.testNetSim->latencyMs, opts.testNetSim->jitterMs, opts.testNetSim->lossRate};
        }
    }
    cfg.recoverOnStart = opts.recover;
    cfg.abortAfterAutosaves = opts.abortAfterAutosaves;
    cfg.runCommands = opts.runCommands;
    cfg.quitAfterCommands = opts.quitAfterCommands;
    if (opts.world && project::isProjectFolder(utf8Path(*opts.world))) { // 빌드할 프로젝트 (M6-T3)
        cfg.projectDir = utf8Path(*opts.world);
    }
    // Studio 홈 (v0.8 M6-T1): --world · --connect 가 없으면 홈 — 만들거나 연 프로젝트는 --world <프로젝트> 와 같은 세션으로
    if (!opts.world && !opts.connect) {
        cfg.projects = &projects;
        cfg.openWorld = launch.openWorld();
        if (opts.newProject) {
            cfg.newProject = editor::services::NewProjectRequest{utf8Path(*opts.newProject), opts.newGameId, opts.newName,
                                                                 opts.newTemplate};
        }
    }
    if (opts.world) {
        cfg.saveName = launch.saveDefaults().saveName; // 게임 프로젝트면 시작 월드 — Ctrl+S 가 편집한 맵을 게임에 (M1-T5)
    }
    launch.fill(cfg);
    StudioApplication app(launch.window(), launch.takeActions(), launch.audio(), std::move(cfg));
    return launch.run(app, [&app] {
        if (const uihost::UiFrameStats* g = app.graphicsUiStats(); g != nullptr && g->frames > 0) {
            // UI-R1 (ADR-0174): GraphicsUI 홈의 프레임 평균 (배치 · 그리기 명령 — 과도기 렌더 경로의 GPU 시간은 렌더러 몫)
            const std::string line = std::format(
                "GraphicsUI 평균 ({} 프레임): 배치 {:.3f} ms · 그리기 명령 {:.3f} ms · 가장 긴 배치 {:.3f} ms · 버린 입력 {} · 작업자 오류 {}\n",
                g->frames, g->layoutMsTotal / static_cast<double>(g->frames), g->paintMsTotal / static_cast<double>(g->frames),
                g->layoutMsMax, g->inputRejected, g->workerErrors);
            std::fwrite(line.data(), 1, line.size(), stdout);
            std::fflush(stdout);
        }
    });
}
