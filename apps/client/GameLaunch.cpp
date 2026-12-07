#include "apps/client/GameLaunch.hpp"

#include <algorithm>
#include <cstdio>
#include <format>
#include <string_view>
#include <thread>
#include <utility>

#include "apps/client/DefaultInput.hpp"
#include "core/script/ClientScriptSystems.hpp"
#include "core/version/ProgramVersion.hpp"
#include "foundation/BuildInfo.hpp"
#include "foundation/diag/Report.hpp"
#include "foundation/io/AppPaths.hpp"
#include "foundation/io/Console.hpp"
#include "foundation/log/Log.hpp"
#include "network/protocol/Messages.hpp"
#include "network/transport/EnetTransport.hpp"
#include "network/transport/SimulatedTransport.hpp"
#include "platform/audio/MixerAudioBackend.hpp"
#include "platform/audio/NullAudioBackend.hpp"
#include "platform/common/HeadlessWindow.hpp"
#include "platform/crash/CrashHandler.hpp"
#include "render/rhi/RenderDevice.hpp"

namespace sbx::client {

namespace {

void printText(const std::string& s) {
    std::fwrite(s.data(), 1, s.size(), stdout);
    std::fflush(stdout);
}

#ifdef SBX_HAS_SHADERS
constexpr const char* kRendererName = "스프라이트 · 지형 · UI (Phase 8C)";
#else
constexpr const char* kRendererName = "Clear (셰이더 없는 빌드)";
#endif

SemVer engineVersion() {
    return SemVer{build::kVersionMajor, build::kVersionMinor, build::kVersionPatch, {}, {}};
}

} // namespace

GameLaunch::GameLaunch(LaunchApp app) : m_app(app) {}

GameLaunch::~GameLaunch() {
    // 끝까지 돌지 않고 (start 실패 · 일찍 끝냄) 사라질 때도 endRun 과 같은 차례로 닫는다
    m_pacer.reset();
    m_world.reset();
    if (m_renderer && m_ui) {
        m_renderer->detachImGui(m_ui->platformIo());
    }
    m_renderer.reset();
    m_ui.reset();
    if (m_audio && !m_audioShut) {
        m_audio->shutdown();
    }
}

std::optional<int> GameLaunch::parse(int argc, char** argv) {
    console::useUtf8Output();
    // Windows: argv 는 시스템 코드 페이지라 한글 이름 · 경로가 깨진다 — UTF-16 명령줄에서 UTF-8 로 (10B)
    m_args = console::utf8Arguments(argc, argv);
    std::vector<std::string_view> args(m_args.begin() + (m_args.empty() ? 0 : 1), m_args.end());
    auto opts = parseClientOptions(args);
    if (m_app.studio) {
        if (opts && opts->player) {
            opts = makeError(ErrorCode::InvalidArgument,
                             "GenesyraStudio 는 제작 도구다 — 게임 열기 (--play · --player · .sbpkg) 는 GenesyraClient 로");
        }
    } else if (opts && !opts->studioOnly.empty()) { // GenesyraClient 는 게임 (IDE-P14-01, ADR-0242)
        std::string flags;
        for (const std::string& f : opts->studioOnly) {
            flags += (flags.empty() ? "" : " · ") + f;
        }
        opts = makeError(ErrorCode::InvalidArgument,
                         std::format("GenesyraClient 는 게임이다 — 제작 옵션 ({}) 은 GenesyraStudio 로", flags));
    }
    if (!opts) {
        platform::attachConsole();
        log::error("client", "{}", opts.error().message);
        printText(clientUsage(m_app.name));
        return kExitBadArgs;
    }
    m_opts = std::move(*opts);
    const ClientOptions& o = *m_opts;
    if (o.console || o.showHelp || o.showVersion || o.showVersionJson) {
        platform::attachConsole();
        console::useUtf8Output();
    }
    if (o.showHelp) {
        printText(clientUsage(m_app.name));
        return kExitOk;
    }
    if (o.showVersionJson) { // APP-F-02 (ADR-0265) — 게임 · Studio 는 서버와 프로토콜로 이야기한다
        const version::FormatVersion protocol{"protocol", net::kProtocolVersion, net::kProtocolVersion};
        printText(version::programVersionJson(m_app.name, std::span(&protocol, 1)) + "\n");
        return kExitOk;
    }
    if (o.showVersion) {
        // render: 기본 백엔드 먼저, 이 빌드에 든 다른 백엔드는 괄호 (--rhi 로 고른다)
        const auto rb = rhi::defaultBackend();
        std::string render(rb == rhi::BackendType::Auto ? std::string_view("none") : rhi::backendName(rb));
        for (const auto b : {rhi::BackendType::D3D12, rhi::BackendType::Vulkan, rhi::BackendType::Metal}) {
            if (b != rb && rhi::backendCompiled(b)) {
                render += std::format(" (+{})", rhi::backendName(b));
            }
        }
        printText(std::format("{} {} (commit {}, {}, {})\nwindow {}, render {}, audio null\n", m_app.name,
                              build::kVersionString, build::kGitCommit, build::kSystemName, build::kCompilerId,
                              platform::windowBackendName(), render));
        return kExitOk;
    }
    if (o.logLevel) {
        log::setLevel(*o.logLevel);
    }
    // 충돌 보고 (v0.5 M1-T1 — docs/20-CREATOR-ALPHA.md 7.1): 덤프 · 마지막 로그 · 빌드 정보, 소유자 열쇠 · 사용자 폴더는 거른다
    crash::install({diag::defaultReportsRoot(),
                    m_app.name,
                    m_args,
                    o.ownerKey.empty() ? std::vector<std::string>{} : std::vector<std::string>{o.ownerKey},
                    {{o.connect ? "connect" : "world", o.connect.value_or(o.world.value_or(""))}}});
#if SBX_TEST_HOOKS
    if (o.crashTest) { // 시험 훅 (ADR-0216)
        crash::crashForTest();
    }
#endif
    return std::nullopt;
}

std::optional<int> GameLaunch::start() {
    const ClientOptions& opts = *m_opts;
    // 사용자 설정 · 안전 모드 (v0.5 M1-T3 — docs/20-CREATOR-ALPHA.md 7.5). 깨진 설정은 옆으로 옮기고 기본값으로 시작한다
    m_configRoot = defaultConfigRoot();
    if (opts.safeMode) {
        std::error_code ec;
        m_packageCache = std::filesystem::temp_directory_path(ec) / "sbx-packages-safe";
        std::filesystem::remove_all(m_packageCache, ec); // 안전 모드 전용 폴더 — 매번 빈 캐시로
        m_notices.push_back(std::format("안전 모드 — 사용자 설정 ({}) · 키 설정 ({}) · UI 배율 · 패키지 캐시를 쓰지 않는다 "
                                        "(설정 폴더 {})",
                                        kClientSettingsFile, kUserInputFile, m_configRoot.generic_string()));
    } else {
        m_user = loadUserSettings(m_configRoot);
        m_notices = m_user.notices;
    }
    // 새 버전 알림 (7.6) — --update-feed 가 이긴다, 설정의 피드는 updateCheck 가 켜져 있을 때만
    const std::string feed =
        !opts.updateFeed.empty() ? opts.updateFeed : (m_user.settings.updateCheck ? m_user.settings.updateFeed : "");
    if (!feed.empty()) {
        const SemVer current = engineVersion();
        if (isUrlFeed(feed)) {
            // URL (curl — 몇 초) 은 백그라운드에서. std::async 의 future 는 소멸에서 기다리므로 packaged_task + 떼어 낸 스레드 —
            // 끝나기 전에 클라이언트가 끝나면 결과를 버린다 (checkReleaseFeed 는 로그를 쓰지 않는다)
            std::packaged_task<FeedCheck()> task([feed, current] { return checkReleaseFeed(feed, current); });
            m_lateFeed = task.get_future().share();
            std::thread(std::move(task)).detach();
        } else {
            FeedCheck c = checkReleaseFeed(feed, current);
            log::info("update", "{}", c.detail);
            if (c.notice) {
                m_notices.push_back(std::move(*c.notice));
            }
        }
    }
    for (const std::string& n : m_notices) {
        log::warn("client", "알림: {}", n);
    }

    // 키 바인딩: 기본값 위에 설정 폴더의 input.json, 그 위에 --input
    auto actions = platform::ActionMap::parse(defaultInputJson(), "<기본 바인딩>");
    if (!actions) {
        log::error("client", "{}", actions.error().describe());
        return kExitError;
    }
    m_defaultActions = *actions; // "키" 패널의 기본값 (v0.7 M4-T3)
    if (m_user.input) {
        actions->merge(*m_user.input);
        log::info("client", "키 바인딩 {} 적용", (m_configRoot / std::string(kUserInputFile)).generic_string());
    }
    if (!opts.inputFile.empty()) {
        auto fromFile = platform::ActionMap::loadFile(opts.inputFile);
        if (!fromFile) {
            log::error("client", "{}", fromFile.error().describe());
            return kExitError;
        }
        actions->merge(*fromFile);
        log::info("client", "키 바인딩 {} 적용", opts.inputFile);
    }
    if (const auto legacy = migrateLegacyBindings(*actions); !legacy.empty()) {
        log::info("client", "지운 시험 액션의 바인딩 {} 개를 뺐다 (다음 키 저장 때 파일에서도 빠진다 — ADR-0216)", legacy.size());
    }
    for (const auto& c : actions->conflicts()) {
        log::warn("client", "키 바인딩 겹침: {} 이(가) {} 와 {} 에 있습니다", platform::bindingName(c.binding), c.first,
                  c.second);
    }
    m_actions = std::move(*actions);

    platform::WindowDesc desc;
    desc.width = opts.width;
    desc.height = opts.height;
    desc.title = m_app.windowTitle;
    desc.system = opts.platform;
    if (opts.headless) {
        m_window = std::make_unique<platform::HeadlessWindow>(desc);
    } else {
        auto w = platform::createWindow(desc);
        if (!w) {
            log::error("client", "{}", w.error().describe());
            return kExitError;
        }
        m_window = std::move(*w);
    }

    // 배포 묶음이면 실행 파일 옆 assets/ · content/ (v0.5 M1-T4), 개발 빌드면 저장소의 것
    m_assetRoot = opts.assetRoot.empty() ? io::dataDir("assets", SBX_DEFAULT_ASSETS_DIR) : std::filesystem::path(opts.assetRoot);
    // 에셋 디코드 Worker (렌더러가 있을 때만 쓴다). 렌더러보다 먼저 만들고 나중에 사라진다
    m_jobs = std::make_unique<JobSystem>(opts.headless ? 0u : 2u);
    // 렌더러 (Phase 7A~): 렌더 백엔드가 있는 OS 의 실제 창에서만. 실패하면 그리지 않고 계속한다 (Phase 6 동작)
    if (!opts.headless && !opts.noRender) {
        RendererOptions ro;
        ro.backend = opts.rhi;
        ro.debugLayer = opts.rhiDebug;
        ro.gpuValidation = opts.rhiGbv;
        ro.warp = opts.rhiWarp;
        ro.allowFeatureLevel11 = opts.rhiFl11;
        ro.vsync = opts.vsync;
        ro.framesInFlight = opts.framesInFlight;
        ro.assetRoot = m_assetRoot;
        ro.jobs = m_jobs.get();
        if (auto r = createClientRenderer(*m_window, ro)) {
            m_renderer = std::move(*r);
        } else {
            log::warn("client", "렌더러 없이 계속합니다: {}", r.error().describe());
        }
    }

    // 월드 (Phase 10B): --world = 같은 프로세스의 서버, --connect = 원격 서버. 머티리얼은 렌더러가 없어도 (헤드리스) 색으로 쓴다
    m_saveDefaults = worldSaveDefaults(opts);
    m_contentRoot = opts.contentRoot.empty() ? io::dataDir("content", SBX_DEFAULT_CONTENT_DIR)
                                             : std::filesystem::path(opts.contentRoot);
    // 오디오 (v0.11 NG-17, ADR-0153): 헤드리스 · --no-audio 면 Null (소리 없음 — 이벤트는 센다), 아니면 OS 장치 위의 믹서 — 장치가
    // 없거나 열지 못하면 Null 로 (경고)
    if (!opts.headless && !opts.noAudio) {
        if (auto device = platform::createSystemAudioDevice()) {
            auto mixer = std::make_unique<platform::MixerAudioBackend>(std::move(device));
            if (mixer->init({})) {
                log::info("client", "오디오: {} · {} Hz · {} 채널", mixer->deviceName(), mixer->desc().sampleRate,
                          mixer->desc().channels);
                m_audio = std::move(mixer);
            } else {
                log::warn("client", "오디오 장치를 열지 못했다 — 소리 없이 계속");
            }
        }
    }
    if (!m_audio) {
        auto null = std::make_unique<platform::NullAudioBackend>();
        null->init({});
        m_audio = std::move(null);
    }
    // 버스 볼륨 시작 값 — 사용자 client.json "audio" (v0.12 RT-06-15, 안전 모드면 기본 1)
    for (usize b = 0; b < platform::kAudioBusCount; ++b) {
        m_audio->setBusVolume(static_cast<platform::AudioBus>(b), m_user.settings.busVolume[b]);
    }
    if (opts.world || opts.connect) {
        if (opts.script) {
            auto loaded = scenario::loadPlayScript(*opts.script);
            if (!loaded) {
                log::error("client", "{}", loaded.error().describe());
                return kExitBadArgs;
            }
            m_script = std::move(*loaded);
        }
        auto ns = makeSession(opts, m_saveDefaults);
        if (!ns) {
            if (!opts.player) {
                log::error("client", "{}", ns.error().describe());
                return kExitBadArgs;
            }
            // Player 모드 (v0.8 NG-03): 열지 못한 이유를 사람의 말로 — 창이면 오류 화면, 헤드리스면 종료 코드 2
            m_playError = apps::describePlayError(ns.error());
            log::error("client", "게임을 열 수 없다: {} — {}", m_playError->title, m_playError->detail);
            if (opts.headless) {
                return kExitBadArgs;
            }
        } else {
            m_world = std::move(*ns);
        }
    }

    // UI (Phase 8C): ImGui 레이어 — 렌더러가 있으면 UIPass 를 붙인다. 헤드리스도 돈다 (텍스처 요청은 레이어가 받는다)
    if (!opts.noUi) {
        appshell::ImGuiLayerDesc ud;
        ud.font = opts.font;
        ud.uiScale = m_user.settings.uiScale;                // 안전 모드면 기본값 1
        for (const std::string& f : m_user.settings.fonts) { // 대체 폰트 (v0.7 M4-T2 — 안전 모드면 없음)
            ud.fallbackFonts.emplace_back(f);
        }
        m_ui = std::make_unique<appshell::ImGuiLayer>(*m_window, ud);
        m_uiRendered = m_renderer != nullptr && m_renderer->attachImGui(m_ui->io(), m_ui->platformIo());
    }
    // 페이싱: 렌더러가 있으면 VSync (또는 무제한) 가 정한다. 없으면 60 Hz. --fps 가 둘 다 이긴다
    m_fps = opts.fps.value_or(opts.headless || m_renderer ? 0.0 : 60.0);
    // 게임패드 (v0.7 NG-06 (4) — Windows XInput, 그 밖은 없음). 앱보다 오래 산다
    m_gamepads = platform::createGamepadSource();
    return std::nullopt;
}

void GameLaunch::loadMaterials() {
    if (std::exchange(m_materialsLoaded, true)) {
        return;
    }
    if (auto n = m_materials.loadAll(m_assetRoot, m_renderer ? m_renderer->assets() : nullptr); !n) {
        log::warn("client", "머티리얼을 읽지 못했습니다 (색 사각형으로 그립니다): {}", n.error().describe());
    } else {
        log::info("client", "머티리얼 {}개 ({} 의 */materials.json {}개)", m_materials.size(), m_assetRoot.generic_string(),
                  *n);
    }
}

Expected<std::unique_ptr<NetworkSession>> GameLaunch::makeSession(const ClientOptions& o, const WorldSaveDefaults& saves) {
    // 세션 하나 — 시작할 때 (--world · --connect) 와 홈에서 들어갈 때 (v0.8 M6-T1 · NG-03) 같은 길
    loadMaterials();
    NetworkSessionDesc nd;
    nd.mode = o.world ? NetworkSessionMode::Local : NetworkSessionMode::Remote;
    nd.world = o.world.value_or("");
    nd.connect = o.connect.value_or("");
    nd.displayName = o.name;
    nd.ownerKey = o.ownerKey;
    nd.recordName = o.record;    // v0.8 M5-T3 — 첫 틱부터 기록
    if (o.netSim && o.connect) { // 지연 · 손실 흉내 (v0.8 ST-06-9) — 원격 접속의 보내는 쪽
        const net::SimulatedLinkDesc sim = *o.netSim;
        log::info("client", "네트워크 흉내: {}", net::describeSimulatedLink(sim));
        nd.transportFactory = [sim]() -> Expected<std::unique_ptr<net::INetworkTransport>> {
            auto e = net::EnetTransport::create();
            if (!e) {
                return std::unexpected(e.error());
            }
            return net::wrapSimulated(std::move(*e), sim);
        };
    }
    // 싱글플레이 세이브 · 리플레이 (12D, 게임 프로젝트면 <프로젝트>/worlds — M1-T5)
    nd.savesRoot = saves.savesRoot;
    if (m_script) { // 자동 플레이 (v0.2 M6-T1) — 로컬 서버가 헤드리스 서버와 같은 단계에 같은 명령
        nd.script = *m_script;
    }
    nd.seed = o.seed;
    nd.packageCache = m_packageCache;
    nd.assets = m_renderer ? m_renderer->assets() : nullptr;
    nd.audio = m_audio.get(); // 팩 sounds.json · client.playSound (v0.11 NG-17)
    nd.contentRoot = m_contentRoot;
    // 창: 로컬 서버가 자기 스레드에서 (틱이 느려도 화면은 제 속도로 — ADR-0021 · 0026). 헤드리스: 프레임 안에서 (틱 수가 고정된다)
    nd.inlineServer = o.headless;
    // Worker: 메인 · Simulation · Net 스레드 몫을 남기고 1~4 (결과는 Worker 수와 무관 — D5). 헤드리스는 0
    const unsigned hc = std::thread::hardware_concurrency();
    nd.workers = o.simThreads.value_or(o.headless ? 0u : std::clamp(hc > 2 ? hc - 2 : 1u, 1u, 4u));
    return NetworkSession::create(nd, m_materials);
}

OpenWorldFn GameLaunch::openWorld() {
    return [this](const std::filesystem::path& dir) -> Expected<OpenedWorld> {
        ClientOptions o = *m_opts;
        const std::u8string d = dir.generic_u8string();
        o.world = std::string(d.begin(), d.end());
        const WorldSaveDefaults saves = worldSaveDefaults(o);
        auto ns = makeSession(o, saves);
        if (!ns) {
            return std::unexpected(ns.error());
        }
        return OpenedWorld{std::move(*ns), saves.saveName};
    };
}

void GameLaunch::fill(GameConfig& g) {
    const ClientOptions& opts = *m_opts;
    g.gamepads = m_gamepads.get();
    g.appName = m_app.name;
    g.engineVersion = std::format("{}.{}.{}", build::kVersionMajor, build::kVersionMinor, build::kVersionPatch);
    g.replayName = opts.replayName; // 리플레이 뷰어 (v0.8 M5-T1) — 헤드리스면 끝에 끝낸다
    g.replayQuitAtEnd = opts.headless;
    g.replaySeek = opts.replaySeek;
    g.maxFrames = opts.frames.value_or(0);
    g.logInput = opts.logInput;
    g.fps = m_fps > 0 ? m_fps : 60.0; // 오디오 · 애니메이션의 명목 dt
    g.renderer = m_renderer.get();
    g.world = m_world.get();
    g.fixedDt = opts.headless ? 1.0 / 60.0 : 0.0; // 헤드리스는 프레임마다 1/60 초 — 같은 명령이면 같은 틱 수
    g.ui = m_ui.get();
    g.uiRendered = m_uiRendered;
    g.notices = std::move(m_notices);
    m_notices.clear();
    g.lateFeed = m_lateFeed;
    g.defaultActions = m_defaultActions;
    // 게임 UI 배율 (v0.7 M4-T4) — --game-ui-scale → client.json gameUiScale (안전 모드면 1)
    g.gameUiScale = opts.gameUiScale.value_or(m_user.settings.gameUiScale);
    if (!opts.safeMode) { // 안전 모드는 사용자 설정을 쓰지 않는다 — 키 패널은 이 실행에만
        g.userInputFile = m_configRoot / std::string(kUserInputFile);
    }
    // 문자열 표의 로케일 (v0.7 M4-T1) — --locale → client.json locale (안전 모드면 없음) → OS
    g.locale = !opts.locale.empty()             ? opts.locale
               : !m_user.settings.locale.empty() ? m_user.settings.locale
                                                 : platform::userLocale();
    if (m_script && opts.headless) {
        // 자동 플레이: 로컬 서버가 멈추면 (게임 끝 · maxTicks) 끝낸다 — 창이 있으면 끝난 판을 보고 사람이 닫는다
        g.quitWhen = [this] {
            net::LocalServerHost* local = m_world ? m_world->localServer() : nullptr;
            return local != nullptr && local->stats().reachedStopTick;
        };
    }
}

platform::ActionMap GameLaunch::takeActions() {
    platform::ActionMap m = std::move(*m_actions);
    m_actions.reset();
    return m;
}

platform::FramePacer* GameLaunch::beginRun() {
    if (m_fps > 0) {
        m_pacer = std::make_unique<platform::FramePacer>(m_fps);
        log::info("client", "프레임 페이싱 {} Hz ({})", m_fps, m_pacer->highResolution() ? "고해상도 타이머" : "sleep_until");
    }
    log::info("client", "창 {}, 렌더러 {}, 오디오 null", m_window->backendName(), m_renderer ? kRendererName : "없음");
    return m_pacer.get();
}

int GameLaunch::endRun(int code, const FrameTimings& t, u64 frames, AppState state,
                       const std::function<void()>& beforeShutdown) {
    const ClientOptions& opts = *m_opts;
    bool scriptFailed = false;
    if (m_world) {
        const net::ClientWorld* cw = m_world->clientWorld();
        printText(std::format("world {} tick {} 개체 {} 스냅숏 {} (다시 맞춤 {}) · 받기 · 적용 {:.2f} ms\n", m_world->name(),
                              m_world->serverTick(), cw != nullptr ? cw->entityCount() : 0,
                              cw != nullptr ? cw->stats().snapshotsApplied : 0, cw != nullptr ? cw->stats().resets : 0,
                              m_world->applyMs()));
        if (const std::string game = m_world->info().game; !game.empty()) {
            printText(std::format("game {}\n", game)); // 게임 정체성 (Welcome.game — v0.2 M1-T3)
        }
        if (t.frames > 0) {
            printText(std::format("프레임 평균 ({} 프레임, {:.1f} fps): 월드 {:.2f} ms · 추출 {:.2f} ms · 렌더 {:.2f} ms\n",
                                  t.frames, 1000.0 / t.frameMs, t.worldMs, t.extractMs, t.renderMs));
            if (t.p99FrameMs > 0.0 && t.p999FrameMs > 0.0) {
                printText(std::format("프레임 분포: 1% Low {:.1f} fps ({:.2f} ms) · 0.1% Low {:.1f} fps ({:.2f} ms)\n",
                                      1000.0 / t.p99FrameMs, t.p99FrameMs, 1000.0 / t.p999FrameMs, t.p999FrameMs));
            }
        }
        if (const script::ClientScriptSystems* cs = m_world->clientScripts()) {
            // client 시스템 (v0.3 M5-T3) — 시스템마다 누적 통계, 마지막 프레임의 표시
            for (const std::string& line : script::describeClientScriptSystems(*cs)) {
                printText(line + "\n");
            }
            printText(std::format("클라이언트 스크립트 마지막 프레임 {}: 글자 {} · 줄 {}\n", cs->frames(),
                                  cs->host().labels().size(), cs->host().lines().size()));
            for (const script::ClientScriptLine& l : cs->host().lines()) {
                printText(std::format("  [{}] {}\n", l.system, l.text));
            }
        }
        if (net::LocalServerHost* local = m_world->localServer(); local != nullptr && m_script) {
            // 서버 월드 (권위) 의 결과 — 헤드리스 서버의 "게임 결과:" 줄과 같은 형식 (같아야 한다)
            printText(std::format("게임 결과: {}\n", scenario::describePlayResult(local->serverWorld())));
            for (const auto& d : scenario::checkPlayExpectation(local->serverWorld(), m_script->expect)) {
                log::error("client", "자동 플레이 기대와 다름 — {}", d);
                scriptFailed = true;
            }
        }
        if (net::LocalServerHost* local = m_world->localServer()) {
            const auto ss = local->stats();
            std::optional<net::ServerStats> st;
            if (m_world->session() != nullptr) {
                st = m_world->session()->lastStats();
            }
            printText(std::format("로컬 서버: 틱 {} 번 · 최근 틱 {:.2f} ms · 스냅숏 만들기 {:.2f} ms · 밀림 {}\n", ss.ticksRun,
                                  st ? static_cast<double>(st->tickMsAvg) : 0.0, ss.replicationMs, ss.overruns));
        }
    }
    m_world.reset();         // 로컬 서버가 멈추며 기록 중인 리플레이를 쓴다 (--record)
    if (opts.reportOnExit) { // 보고 묶음 (v0.8 M5-T3) — 로그 + 기록한 리플레이
        diag::ReportInfo info;
        info.app = m_app.name;
        info.reason = "사용자 보고 (--report-on-exit)";
        info.args = m_args;
        if (opts.world) {
            info.context.emplace_back("world", *opts.world);
        }
        std::vector<std::string> extra;
        auto dir = diag::createReportDir(diag::defaultReportsRoot(), info.app);
        if (dir) {
            if (!opts.record.empty()) {
                info.context.emplace_back("record", opts.record);
                const std::filesystem::path rec = m_saveDefaults.savesRoot / opts.record;
                if (const auto c = diag::copyIntoReport(*dir, rec, "replay"); c) {
                    extra.push_back("replay");
                } else {
                    log::warn("client", "보고 묶음에 리플레이를 넣지 못했다: {}", c.error().describe());
                }
            }
            const auto w = diag::writeReport(*dir, info, log::recentLines(), diag::defaultScrubRules(), extra);
            if (w) {
                printText(std::format("보고 묶음: {}{}\n", dir->generic_string(), extra.empty() ? "" : " (리플레이 포함)"));
            } else {
                log::error("client", "보고 묶음을 쓰지 못했다: {}", w.error().describe());
            }
        } else {
            log::error("client", "보고 묶음 폴더를 만들지 못했다: {}", dir.error().describe());
        }
    }
    // 에셋 (v0.6 M6-T9 — 프로젝트 · 패키지 파일이 실제로 올라갔나, 스모크 시험이 읽는다)
    if (m_renderer && m_renderer->assets() != nullptr) {
        const render::AssetStats& as = m_renderer->assets()->stats();
        printText(std::format("에셋: 스프라이트 {} · 준비 {} · 실패 {} · 프로젝트 파일 {} (준비 {} · 실패 {})\n", as.sprites,
                              as.ready, as.failed, as.files, as.filesReady, as.filesFailed));
    }
    if (beforeShutdown) {
        beforeShutdown(); // 앱의 끝 보고 (Studio — GraphicsUI 평균)
    }
    if (m_ui) { // 그린 ImGui 창 (APP-C-05 — 시험이 일반 Client 에 개발 창이 없는지 본다)
        std::string names;
        for (const std::string& n : m_ui->shownWindows()) {
            names += names.empty() ? n : " · " + n;
        }
        printText(std::format("ImGui 창: {}\n", names.empty() ? std::string("없음") : names));
    }
    if (m_renderer && m_ui) {
        m_renderer->detachImGui(m_ui->platformIo()); // ImGui 컨텍스트보다 먼저 UI 텍스처를 놓는다
    }
    m_renderer.reset(); // 창보다 먼저 (스왑체인이 HWND 를 쓴다)
    m_ui.reset();
    m_audio->shutdown();
    m_audioShut = true;
    printText(std::format("{} 끝: frames {} state {}\n", m_app.name, frames, appStateName(state)));
    return scriptFailed && code == 0 ? 1 : code;
}

} // namespace sbx::client
