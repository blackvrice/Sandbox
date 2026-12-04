// SandboxClient · SandboxStudio 진입점 (같은 파일 — SBX_APP_STUDIO, ADR-0241). Phase 6: 빈 창 + 앱 상태기계 (docs/16-ROADMAP.md 6.5).
// Phase 10B: --world · --connect 월드.
// Windows 에서는 GUI 서브시스템 실행 파일이다 (콘솔 창이 뜨지 않는다). 로그를 보려면 --console,
// 또는 CLion·리디렉션처럼 출력이 이미 연결된 곳에서 실행한다. WinMain 대신 main (07 6.1).
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <format>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "apps/client/Application.hpp"
#include "apps/client/ClientOptions.hpp"
#include "apps/client/DefaultInput.hpp"
#include "apps/client/NetworkSession.hpp"
#include "apps/client/ReleaseFeed.hpp"
#include "apps/client/UserSettings.hpp"
#include "appservices/PlayerLibrary.hpp"
#include "apps/client/studio/ProcessLauncher.hpp"
#include "apps/client/player/PlayerApplication.hpp"
#include "apps/client/ui/ImGuiLayer.hpp"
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
#include "foundation/diag/Report.hpp"
#include "foundation/io/AppPaths.hpp"
#include "foundation/io/Console.hpp"
#include "foundation/job/JobSystem.hpp"
#include "foundation/log/Log.hpp"
#include "network/transport/EnetTransport.hpp"
#include "network/transport/SimulatedTransport.hpp"
#include "platform/audio/MixerAudioBackend.hpp"
#include "platform/audio/NullAudioBackend.hpp"
#include "platform/common/HeadlessWindow.hpp"
#include "platform/common/Platform.hpp"
#include "platform/crash/CrashHandler.hpp"
#include "render/asset/MaterialLibrary.hpp"
#include "render/rhi/RenderDevice.hpp"

namespace {

// 종료 코드: 0 정상, 1 실행 오류(창·설정), 2 잘못된 인자
constexpr int kExitOk = 0;
constexpr int kExitError = 1;
constexpr int kExitBadArgs = 2;

void printText(const std::string& s) {
    std::fwrite(s.data(), 1, s.size(), stdout);
    std::fflush(stdout);
}

// 실행 파일 (IDE-P13-01, ADR-0241) — SandboxStudio 는 제작 도구 (같은 앱 코드 — SandboxClientApp), 게임 열기는 SandboxClient
#if defined(SBX_APP_STUDIO) && SBX_APP_STUDIO
constexpr bool kStudioApp = true;
constexpr const char* kAppName = "SandboxStudio";
#else
constexpr bool kStudioApp = false;
constexpr const char* kAppName = "SandboxClient";
#endif

} // namespace

int main(int argc, char** argv) {
    sbx::console::useUtf8Output();
    // Windows: argv 는 시스템 코드 페이지라 한글 이름 · 경로가 깨진다 — UTF-16 명령줄에서 UTF-8 로 (10B)
    const std::vector<std::string> argStore = sbx::console::utf8Arguments(argc, argv);
    std::vector<std::string_view> args(argStore.begin() + (argStore.empty() ? 0 : 1), argStore.end());
    auto opts = sbx::client::parseClientOptions(args);
    if constexpr (kStudioApp) {
        if (opts && opts->player) {
            opts = sbx::makeError(sbx::ErrorCode::InvalidArgument,
                                  "SandboxStudio 는 제작 도구다 — 게임 열기 (--play · --player · .sbpkg) 는 SandboxClient 로");
        }
    } else if (opts && !opts->studioOnly.empty()) { // SandboxClient 는 게임 (IDE-P14-01, ADR-0242)
        std::string flags;
        for (const std::string& f : opts->studioOnly) {
            flags += (flags.empty() ? "" : " · ") + f;
        }
        opts = sbx::makeError(sbx::ErrorCode::InvalidArgument,
                              std::format("SandboxClient 는 게임이다 — 제작 옵션 ({}) 은 SandboxStudio 로", flags));
    }
    if (!opts) {
        sbx::platform::attachConsole();
        sbx::log::error("client", "{}", opts.error().message);
        printText(sbx::client::clientUsage(kAppName));
        return kExitBadArgs;
    }
    if (opts->console || opts->showHelp || opts->showVersion) {
        sbx::platform::attachConsole();
        sbx::console::useUtf8Output();
    }
    if (opts->showHelp) {
        printText(sbx::client::clientUsage(kAppName));
        return kExitOk;
    }
    if (opts->showVersion) {
        // render: 기본 백엔드 먼저, 이 빌드에 든 다른 백엔드는 괄호 (--rhi 로 고른다)
        const auto rb = sbx::rhi::defaultBackend();
        std::string render(rb == sbx::rhi::BackendType::Auto ? std::string_view("none") : sbx::rhi::backendName(rb));
        for (const auto b :
             {sbx::rhi::BackendType::D3D12, sbx::rhi::BackendType::Vulkan, sbx::rhi::BackendType::Metal}) {
            if (b != rb && sbx::rhi::backendCompiled(b)) {
                render += std::format(" (+{})", sbx::rhi::backendName(b));
            }
        }
        printText(std::format("{} {} (commit {}, {}, {})\nwindow {}, render {}, audio null\n", kAppName,
                              sbx::build::kVersionString, sbx::build::kGitCommit, sbx::build::kSystemName,
                              sbx::build::kCompilerId, sbx::platform::windowBackendName(), render));
        return kExitOk;
    }
    if (opts->logLevel) {
        sbx::log::setLevel(*opts->logLevel);
    }
    // 충돌 보고 (v0.5 M1-T1 — docs/20-CREATOR-ALPHA.md 7.1): 덤프 · 마지막 로그 · 빌드 정보, 소유자 열쇠 · 사용자
    // 폴더는 거른다
    sbx::crash::install({sbx::diag::defaultReportsRoot(),
                         kAppName,
                         argStore,
                         opts->ownerKey.empty() ? std::vector<std::string>{} : std::vector<std::string>{opts->ownerKey},
                         {{opts->connect ? "connect" : "world", opts->connect.value_or(opts->world.value_or(""))}}});
#if SBX_TEST_HOOKS
    if (opts->crashTest) { // 시험 훅 (ADR-0216)
        sbx::crash::crashForTest();
    }
#endif

    // 사용자 설정 · 안전 모드 (v0.5 M1-T3 — docs/20-CREATOR-ALPHA.md 7.5). 깨진 설정은 옆으로 옮기고 기본값으로
    // 시작한다
    std::vector<std::string> notices;
    sbx::client::UserSettings user;
    const std::filesystem::path configRoot = sbx::client::defaultConfigRoot();
    std::filesystem::path packageCache; // 비면 기본 (임시 폴더의 sbx-packages)
    if (opts->safeMode) {
        std::error_code ec;
        packageCache = std::filesystem::temp_directory_path(ec) / "sbx-packages-safe";
        std::filesystem::remove_all(packageCache, ec); // 안전 모드 전용 폴더 — 매번 빈 캐시로
        notices.push_back(
            std::format("안전 모드 — 사용자 설정 ({}) · 키 설정 ({}) · UI 배율 · 패키지 캐시를 쓰지 않는다 "
                        "(설정 폴더 {})",
                        sbx::client::kClientSettingsFile, sbx::client::kUserInputFile, configRoot.generic_string()));
    } else {
        user = sbx::client::loadUserSettings(configRoot);
        notices = user.notices;
    }
    // 새 버전 알림 (7.6) — --update-feed 가 이긴다, 설정의 피드는 updateCheck 가 켜져 있을 때만
    const std::string feed =
        !opts->updateFeed.empty() ? opts->updateFeed : (user.settings.updateCheck ? user.settings.updateFeed : "");
    std::shared_future<sbx::client::FeedCheck> lateFeed;
    if (!feed.empty()) {
        const sbx::SemVer current{
            sbx::build::kVersionMajor, sbx::build::kVersionMinor, sbx::build::kVersionPatch, {}, {}};
        if (sbx::client::isUrlFeed(feed)) {
            // URL (curl — 몇 초) 은 백그라운드에서. std::async 의 future 는 소멸에서 기다리므로 packaged_task + 떼어 낸
            // 스레드 — 끝나기 전에 클라이언트가 끝나면 결과를 버린다 (checkReleaseFeed 는 로그를 쓰지 않는다)
            std::packaged_task<sbx::client::FeedCheck()> task(
                [feed, current] { return sbx::client::checkReleaseFeed(feed, current); });
            lateFeed = task.get_future().share();
            std::thread(std::move(task)).detach();
        } else {
            sbx::client::FeedCheck c = sbx::client::checkReleaseFeed(feed, current);
            sbx::log::info("update", "{}", c.detail);
            if (c.notice) {
                notices.push_back(std::move(*c.notice));
            }
        }
    }
    for (const std::string& n : notices) {
        sbx::log::warn("client", "알림: {}", n);
    }

    // 키 바인딩: 기본값 위에 설정 폴더의 input.json, 그 위에 --input
    auto actions = sbx::platform::ActionMap::parse(sbx::client::defaultInputJson(), "<기본 바인딩>");
    if (!actions) {
        sbx::log::error("client", "{}", actions.error().describe());
        return kExitError;
    }
    const sbx::platform::ActionMap defaultActions = *actions; // "키" 패널의 기본값 (v0.7 M4-T3)
    if (user.input) {
        actions->merge(*user.input);
        sbx::log::info("client", "키 바인딩 {} 적용",
                       (configRoot / std::string(sbx::client::kUserInputFile)).generic_string());
    }
    if (!opts->inputFile.empty()) {
        auto fromFile = sbx::platform::ActionMap::loadFile(opts->inputFile);
        if (!fromFile) {
            sbx::log::error("client", "{}", fromFile.error().describe());
            return kExitError;
        }
        actions->merge(*fromFile);
        sbx::log::info("client", "키 바인딩 {} 적용", opts->inputFile);
    }
    if (const auto legacy = sbx::client::migrateLegacyBindings(*actions); !legacy.empty()) {
        sbx::log::info("client", "지운 시험 액션의 바인딩 {} 개를 뺐다 (다음 키 저장 때 파일에서도 빠진다 — ADR-0216)", legacy.size());
    }
    for (const auto& c : actions->conflicts()) {
        sbx::log::warn("client", "키 바인딩 겹침: {} 이(가) {} 와 {} 에 있습니다",
                       sbx::platform::bindingName(c.binding), c.first, c.second);
    }

    sbx::platform::WindowDesc desc;
    desc.width = opts->width;
    desc.height = opts->height;
    desc.title = kStudioApp ? "SandboxStudio" : "Sandbox";
    desc.system = opts->platform;
    std::unique_ptr<sbx::platform::IWindow> window;
    if (opts->headless) {
        window = std::make_unique<sbx::platform::HeadlessWindow>(desc);
    } else {
        auto w = sbx::platform::createWindow(desc);
        if (!w) {
            sbx::log::error("client", "{}", w.error().describe());
            return kExitError;
        }
        window = std::move(*w);
    }

#ifdef SBX_HAS_SHADERS
    constexpr const char* kRendererName = "스프라이트 · 지형 · UI (Phase 8C)";
#else
    constexpr const char* kRendererName = "Clear (셰이더 없는 빌드)";
#endif
    // 배포 묶음이면 실행 파일 옆 assets/ · content/ (v0.5 M1-T4), 개발 빌드면 저장소의 것
    const std::filesystem::path assetRoot = opts->assetRoot.empty() ? sbx::io::dataDir("assets", SBX_DEFAULT_ASSETS_DIR)
                                                                    : std::filesystem::path(opts->assetRoot);
    // 에셋 디코드 Worker (렌더러가 있을 때만 쓴다). 렌더러보다 먼저 만들고 나중에 사라진다
    sbx::JobSystem jobs(opts->headless ? 0u : 2u);
    // 렌더러 (Phase 7A~): 렌더 백엔드가 있는 OS 의 실제 창에서만. 실패하면 그리지 않고 계속한다 (Phase 6 동작).
    std::unique_ptr<sbx::client::IFrameRenderer> renderer;
    if (!opts->headless && !opts->noRender) {
        sbx::client::RendererOptions ro;
        ro.backend = opts->rhi;
        ro.debugLayer = opts->rhiDebug;
        ro.gpuValidation = opts->rhiGbv;
        ro.warp = opts->rhiWarp;
        ro.allowFeatureLevel11 = opts->rhiFl11;
        ro.vsync = opts->vsync;
        ro.framesInFlight = opts->framesInFlight;
        ro.assetRoot = assetRoot;
        ro.jobs = &jobs;
        auto r = sbx::client::createClientRenderer(*window, ro);
        if (r) {
            renderer = std::move(*r);
        } else {
            sbx::log::warn("client", "렌더러 없이 계속합니다: {}", r.error().describe());
        }
    }

    // 월드 (Phase 10B): --world = 같은 프로세스의 서버, --connect = 원격 서버. 머티리얼은 렌더러가 없어도(헤드리스)
    // 색으로 쓴다
    sbx::render::MaterialLibrary materials;
    std::unique_ptr<sbx::client::NetworkSession> world;
    std::optional<sbx::scenario::PlayScript> script;
    const sbx::client::WorldSaveDefaults saveDefaults = sbx::client::worldSaveDefaults(*opts);
    bool materialsLoaded = false;
    const auto loadMaterials = [&] {
        if (std::exchange(materialsLoaded, true)) {
            return;
        }
        if (auto n = materials.loadAll(assetRoot, renderer ? renderer->assets() : nullptr); !n) {
            sbx::log::warn("client", "머티리얼을 읽지 못했습니다 (색 사각형으로 그립니다): {}", n.error().describe());
        } else {
            sbx::log::info("client", "머티리얼 {}개 ({} 의 */materials.json {}개)", materials.size(),
                           assetRoot.generic_string(), *n);
        }
    };
    const std::filesystem::path contentRoot = opts->contentRoot.empty()
                                                  ? sbx::io::dataDir("content", SBX_DEFAULT_CONTENT_DIR)
                                                  : std::filesystem::path(opts->contentRoot);
    // 세션 하나 — 시작할 때 (--world · --connect) 와 Studio 홈에서 들어갈 때 (v0.8 M6-T1) 같은 길
    // 오디오 (v0.11 NG-17, ADR-0153): 헤드리스 · --no-audio 면 Null (소리 없음 — 이벤트는 센다), 아니면 OS 장치 위의
    // 믹서 — 장치가 없거나 열지 못하면 Null 로 (경고)
    std::unique_ptr<sbx::platform::IAudioBackend> audio;
    if (!opts->headless && !opts->noAudio) {
        if (auto device = sbx::platform::createSystemAudioDevice()) {
            auto mixer = std::make_unique<sbx::platform::MixerAudioBackend>(std::move(device));
            if (mixer->init({})) {
                sbx::log::info("client", "오디오: {} · {} Hz · {} 채널", mixer->deviceName(), mixer->desc().sampleRate,
                               mixer->desc().channels);
                audio = std::move(mixer);
            } else {
                sbx::log::warn("client", "오디오 장치를 열지 못했다 — 소리 없이 계속");
            }
        }
    }
    if (!audio) {
        auto null = std::make_unique<sbx::platform::NullAudioBackend>();
        null->init({});
        audio = std::move(null);
    }
    // 버스 볼륨 시작 값 — 사용자 client.json "audio" (v0.12 RT-06-15, 안전 모드면 기본 1)
    for (sbx::usize b = 0; b < sbx::platform::kAudioBusCount; ++b) {
        audio->setBusVolume(static_cast<sbx::platform::AudioBus>(b), user.settings.busVolume[b]);
    }
    const auto makeSession = [&](const sbx::client::ClientOptions& o, const sbx::client::WorldSaveDefaults& saves)
        -> sbx::Expected<std::unique_ptr<sbx::client::NetworkSession>> {
        loadMaterials();
        sbx::client::NetworkSessionDesc nd;
        nd.mode = o.world ? sbx::client::NetworkSessionMode::Local : sbx::client::NetworkSessionMode::Remote;
        nd.world = o.world.value_or("");
        nd.connect = o.connect.value_or("");
        nd.displayName = o.name;
        nd.ownerKey = o.ownerKey;
        nd.recordName = o.record;    // v0.8 M5-T3 — 첫 틱부터 기록
        if (o.netSim && o.connect) { // 지연 · 손실 흉내 (v0.8 ST-06-9) — 원격 접속의 보내는 쪽
            const sbx::net::SimulatedLinkDesc sim = *o.netSim;
            sbx::log::info("client", "네트워크 흉내: {}", sbx::net::describeSimulatedLink(sim));
            nd.transportFactory = [sim]() -> sbx::Expected<std::unique_ptr<sbx::net::INetworkTransport>> {
                auto e = sbx::net::EnetTransport::create();
                if (!e) {
                    return std::unexpected(e.error());
                }
                return sbx::net::wrapSimulated(std::move(*e), sim);
            };
        }
        // 싱글플레이 세이브 · 리플레이 (12D, 게임 프로젝트면 <프로젝트>/worlds — M1-T5)
        nd.savesRoot = saves.savesRoot;
        if (script) { // 자동 플레이 (v0.2 M6-T1) — 로컬 서버가 헤드리스 서버와 같은 단계에 같은 명령
            nd.script = *script;
        }
        nd.seed = o.seed;
        nd.packageCache = packageCache;
        nd.assets = renderer ? renderer->assets() : nullptr;
        nd.audio = audio.get(); // 팩 sounds.json · client.playSound (v0.11 NG-17)
        nd.contentRoot = contentRoot;
        // 창: 로컬 서버가 자기 스레드에서 (틱이 느려도 화면은 제 속도로 — ADR-0021 · 0026). 헤드리스: 프레임 안에서
        // (틱 수가 고정된다)
        nd.inlineServer = o.headless;
        // Worker: 메인 · Simulation · Net 스레드 몫을 남기고 1~4 (결과는 Worker 수와 무관 — D5). 헤드리스는 0
        const unsigned hc = std::thread::hardware_concurrency();
        nd.workers = o.simThreads.value_or(o.headless ? 0u : std::clamp(hc > 2 ? hc - 2 : 1u, 1u, 4u));
        return sbx::client::NetworkSession::create(nd, materials);
    };
    std::optional<sbx::apps::PlayError> playError; // --play 를 열지 못했다 (v0.8 NG-03)
    if (opts->world || opts->connect) {
        if (opts->script) {
            auto loaded = sbx::scenario::loadPlayScript(*opts->script);
            if (!loaded) {
                sbx::log::error("client", "{}", loaded.error().describe());
                return kExitBadArgs;
            }
            script = std::move(*loaded);
        }
        auto ns = makeSession(*opts, saveDefaults);
        if (!ns) {
            if (!opts->player) {
                sbx::log::error("client", "{}", ns.error().describe());
                return kExitBadArgs;
            }
            // Player 모드 (v0.8 NG-03): 열지 못한 이유를 사람의 말로 — 창이면 오류 화면, 헤드리스면 종료 코드 2
            playError = sbx::apps::describePlayError(ns.error());
            sbx::log::error("client", "게임을 열 수 없다: {} — {}", playError->title, playError->detail);
            if (opts->headless) {
                return kExitBadArgs;
            }
        } else {
            world = std::move(*ns);
        }
    }
    // UI (Phase 8C): ImGui 레이어 — 렌더러가 있으면 UIPass 를 붙인다. 헤드리스도 돈다 (텍스처 요청은 레이어가 받는다)
    std::unique_ptr<sbx::client::ImGuiLayer> ui;
    bool uiRendered = false;
    if (!opts->noUi) {
        sbx::client::ImGuiLayerDesc ud;
        ud.font = opts->font;
        ud.uiScale = user.settings.uiScale;                // 안전 모드면 기본값 1
        for (const std::string& f : user.settings.fonts) { // 대체 폰트 (v0.7 M4-T2 — 안전 모드면 없음)
            ud.fallbackFonts.emplace_back(f);
        }
        ui = std::make_unique<sbx::client::ImGuiLayer>(*window, ud);
        uiRendered = renderer != nullptr && renderer->attachImGui(ui->io(), ui->platformIo());
    }

    // 페이싱: 렌더러가 있으면 VSync(또는 무제한)가 정한다. 없으면 60 Hz. --fps 가 둘 다 이긴다
    const double fps = opts->fps.value_or(opts->headless || renderer ? 0.0 : 60.0);
    // 게임패드 (v0.7 NG-06 (4) — Windows XInput, 그 밖은 없음). 앱보다 오래 산다
    const std::unique_ptr<sbx::platform::IGamepadSource> gamepads = sbx::platform::createGamepadSource();
    // 게임 프레임의 칸 (GameConfig — Player · Studio 같은 값, ADR-0259 · 0262). 알림은 옮긴다 — 그 전에 앱마다의 경고를 더한다
    const auto fillGame = [&](sbx::client::GameConfig& g) {
        g.gamepads = gamepads.get();
        g.appName = kAppName;
        g.engineVersion =
            std::format("{}.{}.{}", sbx::build::kVersionMajor, sbx::build::kVersionMinor, sbx::build::kVersionPatch);
        g.replayName = opts->replayName; // 리플레이 뷰어 (v0.8 M5-T1) — 헤드리스면 끝에 끝낸다
        g.replayQuitAtEnd = opts->headless;
        g.replaySeek = opts->replaySeek;
        g.maxFrames = opts->frames.value_or(0);
        g.logInput = opts->logInput;
        g.fps = fps > 0 ? fps : 60.0; // 오디오·애니메이션의 명목 dt
        g.renderer = renderer.get();
        g.world = world.get();
        g.fixedDt = opts->headless ? 1.0 / 60.0 : 0.0; // 헤드리스는 프레임마다 1/60 초 — 같은 명령이면 같은 틱 수
        g.ui = ui.get();
        g.uiRendered = uiRendered;
        g.notices = std::move(notices);
        g.lateFeed = lateFeed;
        g.defaultActions = defaultActions;
        // 게임 UI 배율 (v0.7 M4-T4) — --game-ui-scale → client.json gameUiScale (안전 모드면 1)
        g.gameUiScale = opts->gameUiScale.value_or(user.settings.gameUiScale);
        if (!opts->safeMode) { // 안전 모드는 사용자 설정을 쓰지 않는다 — 키 패널은 이 실행에만
            g.userInputFile = configRoot / std::string(sbx::client::kUserInputFile);
        }
        // 문자열 표의 로케일 (v0.7 M4-T1) — --locale → client.json locale (안전 모드면 없음) → OS
        g.locale = !opts->locale.empty()           ? opts->locale
                   : !user.settings.locale.empty() ? user.settings.locale
                                                   : sbx::platform::userLocale();
        if (script && opts->headless) {
            // 자동 플레이: 로컬 서버가 멈추면 (게임 끝 · maxTicks) 끝낸다 — 창이 있으면 끝난 판을 보고 사람이 닫는다
            g.quitWhen = [&world] {
                sbx::net::LocalServerHost* local = world ? world->localServer() : nullptr;
                return local != nullptr && local->stats().reachedStopTick;
            };
        }
    };
    // 홈에서 여는 세션 (Studio 프로젝트 · Player 게임 파일) — --world <경로> 와 같은 길 (v0.8 M6-T1 · NG-03)
    const sbx::client::OpenWorldFn openWorld = [&](const std::filesystem::path& dir)
        -> sbx::Expected<sbx::client::OpenedWorld> {
        sbx::client::ClientOptions o = *opts;
        const std::u8string d = dir.generic_u8string();
        o.world = std::string(d.begin(), d.end());
        const sbx::client::WorldSaveDefaults saves = sbx::client::worldSaveDefaults(o);
        auto ns = makeSession(o, saves);
        if (!ns) {
            return std::unexpected(ns.error());
        }
        return sbx::client::OpenedWorld{std::move(*ns), saves.saveName};
    };

    // 앱을 돌리고 끝 보고 (월드 · 프레임 · 스크립트 · 서버 · 보고 묶음 · 에셋) — Player · Studio 같은 길
    const auto finish = [&](auto& app) -> int {
        std::unique_ptr<sbx::platform::FramePacer> pacer;
        if (fps > 0) {
            pacer = std::make_unique<sbx::platform::FramePacer>(fps);
            sbx::log::info("client", "프레임 페이싱 {} Hz ({})", fps,
                           pacer->highResolution() ? "고해상도 타이머" : "sleep_until");
        }
        sbx::log::info("client", "창 {}, 렌더러 {}, 오디오 null", window->backendName(), renderer ? kRendererName : "없음");

        const int code = app.run(pacer.get());
        bool scriptFailed = false;
        if (world) {
            const sbx::net::ClientWorld* cw = world->clientWorld();
            printText(std::format("world {} tick {} 개체 {} 스냅숏 {} (다시 맞춤 {}) · 받기 · 적용 {:.2f} ms\n",
                                  world->name(), world->serverTick(), cw != nullptr ? cw->entityCount() : 0,
                                  cw != nullptr ? cw->stats().snapshotsApplied : 0, cw != nullptr ? cw->stats().resets : 0,
                                  world->applyMs()));
            if (const std::string game = world->info().game; !game.empty()) {
                printText(std::format("game {}\n", game)); // 게임 정체성 (Welcome.game — v0.2 M1-T3)
            }
            const auto t = app.totalTimings();
            if (t.frames > 0) {
                printText(
                    std::format("프레임 평균 ({} 프레임, {:.1f} fps): 월드 {:.2f} ms · 추출 {:.2f} ms · 렌더 {:.2f} ms\n",
                                t.frames, 1000.0 / t.frameMs, t.worldMs, t.extractMs, t.renderMs));
                if (t.p99FrameMs > 0.0 && t.p999FrameMs > 0.0) {
                    printText(std::format("프레임 분포: 1% Low {:.1f} fps ({:.2f} ms) · 0.1% Low {:.1f} fps ({:.2f} ms)\n",
                                          1000.0 / t.p99FrameMs, t.p99FrameMs, 1000.0 / t.p999FrameMs, t.p999FrameMs));
                }
            }
            if (const sbx::script::ClientScriptSystems* cs = world->clientScripts()) {
                // client 시스템 (v0.3 M5-T3) — 시스템마다 누적 통계, 마지막 프레임의 표시
                for (const std::string& line : sbx::script::describeClientScriptSystems(*cs)) {
                    printText(line + "\n");
                }
                printText(std::format("클라이언트 스크립트 마지막 프레임 {}: 글자 {} · 줄 {}\n", cs->frames(),
                                      cs->host().labels().size(), cs->host().lines().size()));
                for (const sbx::script::ClientScriptLine& l : cs->host().lines()) {
                    printText(std::format("  [{}] {}\n", l.system, l.text));
                }
            }
            if (sbx::net::LocalServerHost* local = world->localServer(); local != nullptr && script) {
                // 서버 월드 (권위) 의 결과 — 헤드리스 서버의 "게임 결과:" 줄과 같은 형식 (같아야 한다)
                printText(std::format("게임 결과: {}\n", sbx::scenario::describePlayResult(local->serverWorld())));
                for (const auto& d : sbx::scenario::checkPlayExpectation(local->serverWorld(), script->expect)) {
                    sbx::log::error("client", "자동 플레이 기대와 다름 — {}", d);
                    scriptFailed = true;
                }
            }
            if (sbx::net::LocalServerHost* local = world->localServer()) {
                const auto ss = local->stats();
                std::optional<sbx::net::ServerStats> st;
                if (world->session() != nullptr) {
                    st = world->session()->lastStats();
                }
                printText(std::format("로컬 서버: 틱 {} 번 · 최근 틱 {:.2f} ms · 스냅숏 만들기 {:.2f} ms · 밀림 {}\n",
                                      ss.ticksRun, st ? static_cast<double>(st->tickMsAvg) : 0.0, ss.replicationMs,
                                      ss.overruns));
            }
        }
        world.reset();            // 로컬 서버가 멈추며 기록 중인 리플레이를 쓴다 (--record)
        if (opts->reportOnExit) { // 보고 묶음 (v0.8 M5-T3) — 로그 + 기록한 리플레이
            sbx::diag::ReportInfo info;
            info.app = kAppName;
            info.reason = "사용자 보고 (--report-on-exit)";
            info.args = argStore;
            if (opts->world) {
                info.context.emplace_back("world", *opts->world);
            }
            std::vector<std::string> extra;
            auto dir = sbx::diag::createReportDir(sbx::diag::defaultReportsRoot(), info.app);
            if (dir) {
                if (!opts->record.empty()) {
                    info.context.emplace_back("record", opts->record);
                    const std::filesystem::path rec = saveDefaults.savesRoot / opts->record;
                    if (const auto c = sbx::diag::copyIntoReport(*dir, rec, "replay"); c) {
                        extra.push_back("replay");
                    } else {
                        sbx::log::warn("client", "보고 묶음에 리플레이를 넣지 못했다: {}", c.error().describe());
                    }
                }
                const auto w =
                    sbx::diag::writeReport(*dir, info, sbx::log::recentLines(), sbx::diag::defaultScrubRules(), extra);
                if (w) {
                    printText(
                        std::format("보고 묶음: {}{}\n", dir->generic_string(), extra.empty() ? "" : " (리플레이 포함)"));
                } else {
                    sbx::log::error("client", "보고 묶음을 쓰지 못했다: {}", w.error().describe());
                }
            } else {
                sbx::log::error("client", "보고 묶음 폴더를 만들지 못했다: {}", dir.error().describe());
            }
        }
        // 에셋 (v0.6 M6-T9 — 프로젝트 · 패키지 파일이 실제로 올라갔나, 스모크 시험이 읽는다)
        if (renderer && renderer->assets() != nullptr) {
            const sbx::render::AssetStats& as = renderer->assets()->stats();
            printText(std::format("에셋: 스프라이트 {} · 준비 {} · 실패 {} · 프로젝트 파일 {} (준비 {} · 실패 {})\n",
                                  as.sprites, as.ready, as.failed, as.files, as.filesReady, as.filesFailed));
        }
        if constexpr (requires { app.graphicsUiStats(); }) { // Studio 만
            if (const sbx::uihost::UiFrameStats* g = app.graphicsUiStats(); g != nullptr && g->frames > 0) {
                // UI-R1 (ADR-0174): GraphicsUI 홈의 프레임 평균 (배치 · 그리기 명령 — 과도기 렌더 경로의 GPU 시간은 렌더러 몫)
                printText(std::format("GraphicsUI 평균 ({} 프레임): 배치 {:.3f} ms · 그리기 명령 {:.3f} ms · 가장 긴 배치 {:.3f} ms · "
                                      "버린 입력 {} · 작업자 오류 {}\n",
                                      g->frames, g->layoutMsTotal / static_cast<double>(g->frames),
                                      g->paintMsTotal / static_cast<double>(g->frames), g->layoutMsMax, g->inputRejected,
                                      g->workerErrors));
            }
        }
        if (renderer && ui) {
            renderer->detachImGui(ui->platformIo()); // ImGui 컨텍스트보다 먼저 UI 텍스처를 놓는다
        }
        renderer.reset(); // 창보다 먼저 (스왑체인이 HWND 를 쓴다)
        ui.reset();
        audio->shutdown();
        printText(std::format("{} 끝: frames {} state {}\n", kAppName, app.frameCount(),
                              sbx::client::appStateName(app.state())));
        return scriptFailed && code == 0 ? 1 : code;
    };

    if constexpr (!kStudioApp) {
        // SandboxClient 는 늘 게임 — Player 앱 (게임 층, ADR-0242 · 0262): 최근 게임 (설정 폴더 player.json — 안전 모드면 저장하지
        // 않는다), 편집 · 진단 · Studio 창 · Studio 설정 없음
        sbx::apps::PlayerLibrary library(opts->safeMode ? std::filesystem::path() : configRoot / "player.json");
        for (const std::string& w : library.takeWarnings()) {
            sbx::log::warn("client", "{}", w);
            notices.push_back(w);
        }
        if (opts->player && world && opts->world) { // --play 로 연 게임을 최근 목록에 (--world · --connect 는 아니다)
            const std::string& p = *opts->world;
            library.remember(sbx::apps::recentGameOf(std::filesystem::path(std::u8string(p.begin(), p.end()))));
        }
        sbx::client::PlayerConfig pc;
        fillGame(pc);
        pc.library = &library;
        pc.playError = playError;
        pc.openWorld = openWorld;
        pc.playerTitle = !opts->console; // --console (진단) 이면 진단 줄 제목 그대로
        sbx::client::PlayerApplication app(*window, std::move(*actions), *audio, std::move(pc));
        return finish(app);
    } else {
        // Studio 설정 (v0.8 M6-T6 — ADR-0114): 설정 폴더의 studio.json (최근 프로젝트 · 레이아웃 · 자동 저장 주기 — 게임
        // 클라이언트의 client.json 과 따로). 안전 모드는 읽지도 쓰지도 않는다. 깨진 파일은 여기서 먼저 옆으로 옮긴다
        const std::filesystem::path studioFile = opts->safeMode ? std::filesystem::path() : configRoot / "studio.json";
        const sbx::editor::services::StudioSettingsLoad studio = sbx::editor::services::loadStudioSettings(studioFile);
        for (const std::string& w : studio.warnings) {
            sbx::log::warn("studio", "{}", w);
            notices.push_back(w);
        }
        // 예제 (v0.8 UI-2): 배포 묶음 · 저장소의 samples/ (홈의 "예제" — 복사해서 연다)
        const std::filesystem::path samplesRoot = sbx::io::dataDir("samples", SBX_DEFAULT_SAMPLES_DIR);
        // Studio 홈 (v0.8 M6-T1 — ADR-0111): 프로젝트 서비스 — 최근 목록은 설정 폴더의 studio.json (안전 모드면 저장하지
        // 않는다)
        sbx::ecs::ComponentCatalog studioCatalog;
        if (auto r = sbx::comp::registerCoreComponents(studioCatalog); !r) {
            sbx::log::error("client", "{}", r.error().describe());
            return kExitError;
        }
        const sbx::SemVer engine{sbx::build::kVersionMajor, sbx::build::kVersionMinor, sbx::build::kVersionPatch, {}, {}};
        sbx::editor::services::ProjectService projects(studioCatalog, engine, contentRoot, studioFile, assetRoot,
                                                       samplesRoot);
        // 자동 저장 · 크래시 복구 (v0.8 M6-T7) — 복구본은 설정 폴더 recovery/ (안전 모드면 끔 — 사용자 폴더를 쓰지 않는다)
        sbx::editor::services::AutosaveService autosave(
            opts->safeMode ? std::filesystem::path() : configRoot / "recovery",
            opts->autosaveSeconds.value_or(
                studio.settings.autosaveSeconds.value_or(sbx::editor::services::AutosaveService::kDefaultInterval)));
        // 레이아웃 (v0.8 M6-T6) — 설정 폴더 studio/layouts/ (안전 모드면 이 실행만 기본 배치). 더 새 studio.json 이면 지금
        // 레이아웃을 기억하지 않는다 (그 파일을 바꾸지 않는다)
        sbx::editor::services::LayoutService layouts(
            opts->safeMode ? std::filesystem::path() : configRoot / "studio" / "layouts",
            studio.newerVersion ? std::filesystem::path() : studioFile, studio.settings.layout);
        // 테스트 세션 (v0.8 ST-06-9) — 런처가 서비스보다 오래 산다 (서비스가 없어지며 남은 자식을 끝낸다)
        sbx::client::ProcessLauncher testLauncher;
        sbx::editor::services::TestService tests(testLauncher);
        if (!opts->layout.empty()) {
            if (const auto r = layouts.select(opts->layout); !r) {
                sbx::log::error("client", "--layout: {}", r.error().describe());
                return kExitBadArgs;
            }
        }
        // 빌드 (v0.8 M6-T3 — sbx build 와 같은 길, 일꾼 스레드)
        sbx::editor::services::BuildService builds(studioCatalog, engine, assetRoot);

        sbx::client::AppConfig cfg;
        cfg.builds = &builds;
        cfg.autosave = &autosave;
        cfg.layouts = &layouts;
        // Studio 셸 (v0.8 UI-1): 개발자 창 · 간격 (studio.json — 안전 모드면 기본, 쓰지 않는다)
        cfg.developerPanels = studio.settings.developerPanels;
        cfg.compactDensity = studio.settings.compactDensity;
        cfg.theme = studio.settings.theme;     // v0.8 ST-06-2
        cfg.windows = studio.settings.windows; // v0.13 ST-08-2
        cfg.studioSettingsFile = studio.newerVersion ? std::filesystem::path() : studioFile;
        cfg.tests = &tests;
        cfg.savesRoot = saveDefaults.savesRoot; // 스크립트 디버거의 기록 (v0.9 ST-06-7)
        cfg.contentRoot = contentRoot;
        cfg.studioTitle = !opts->console; // --console (진단) 이면 진단 줄 제목 그대로
        {
            sbx::editor::services::TestPlan& tp = cfg.testPlan;
            // 테스트 세션의 클라이언트 — 옆의 SandboxClient (ADR-0241)
            const std::filesystem::path self = sbx::io::executablePath();
            tp.clientExe = self.parent_path() / ("SandboxClient" + self.extension().string());
            tp.serverExe = self.parent_path() / ("SandboxServer" + self.extension().string());
            std::error_code ec;
            tp.logDir = std::filesystem::temp_directory_path(ec) / std::format("sbx-test-{}", opts->testPort);
            tp.clients = opts->testClients;
            tp.port = opts->testPort;
            tp.headlessFrames = opts->testHeadlessFrames;
            if (opts->testNetSim) {
                tp.netSim = {opts->testNetSim->latencyMs, opts->testNetSim->jitterMs, opts->testNetSim->lossRate};
            }
        }
        cfg.recoverOnStart = opts->recover;
        cfg.abortAfterAutosaves = opts->abortAfterAutosaves;
        cfg.runCommands = opts->runCommands;
        cfg.quitAfterCommands = opts->quitAfterCommands;
        if (opts->world && sbx::project::isProjectFolder(std::filesystem::path(
                               std::u8string(opts->world->begin(), opts->world->end())))) { // 빌드할 프로젝트 (M6-T3)
            cfg.projectDir = std::filesystem::path(std::u8string(opts->world->begin(), opts->world->end()));
        }
        // Studio 홈 (v0.8 M6-T1): --world · --connect 가 없으면 홈 — 만들거나 연 프로젝트는 --world <프로젝트> 와 같은 세션으로
        if (!opts->world && !opts->connect) {
            cfg.projects = &projects;
            cfg.openWorld = openWorld;
            if (opts->newProject) {
                const std::string& d = *opts->newProject;
                cfg.newProject =
                    sbx::editor::services::NewProjectRequest{std::filesystem::path(std::u8string(d.begin(), d.end())),
                                                             opts->newGameId, opts->newName, opts->newTemplate};
            }
        }
        cfg.graphicsUiHome = opts->graphicsUi; // UI-R1 (ADR-0174)
        if (opts->world) {
            cfg.saveName = saveDefaults.saveName; // 게임 프로젝트면 시작 월드 — Ctrl+S 가 편집한 맵을 게임에 (M1-T5)
        }
        fillGame(cfg);
        sbx::client::Application app(*window, std::move(*actions), *audio, std::move(cfg));
        return finish(app);
    }
}
