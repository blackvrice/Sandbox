#include "apps/client/ClientOptions.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdlib>
#include <format>

#include "core/package/GamePackage.hpp"
#include "core/project/GameProject.hpp"
#include "foundation/io/FileIo.hpp"
#include "network/protocol/Messages.hpp"
#include "render/rhi/RenderDevice.hpp"
#include "ui/strings/UiStrings.hpp"

namespace sbx::client {
namespace {

std::optional<log::Level> parseLevel(std::string_view s) {
    constexpr std::array levels{log::Level::Trace, log::Level::Debug, log::Level::Info,
                                log::Level::Warn,  log::Level::Error, log::Level::Off};
    for (const auto l : levels) {
        if (log::levelName(l) == s) {
            return l;
        }
    }
    return std::nullopt;
}

Expected<u64> parseU64(std::string_view option, std::string_view text) {
    u64 v = 0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), v);
    if (text.empty() || ec != std::errc{} || ptr != text.data() + text.size()) {
        return makeError(ErrorCode::InvalidArgument,
                         std::format("{} 에는 0 이상의 정수가 필요합니다: '{}'", option, text));
    }
    return v;
}

} // namespace

Expected<ClientOptions> parseClientOptions(std::span<const std::string_view> args) {
    ClientOptions opts;
    std::string replayDir; // --replay (고리 뒤에 월드로 바꾼다)
    // 제작 옵션 (ADR-0242) — 새 프로젝트 · 복구 · 명령 자동화 · 테스트 세션 · 배치 · GraphicsUI Studio 화면
    static constexpr std::array<std::string_view, 15> kStudioOnly{
        "--new-project", "--template",   "--project-name",        "--game-id",    "--recover",
        "--autosave-seconds", "--abort-after-autosaves", "--run-command", "--quit-after-commands", "--test-clients",
        "--test-port", "--test-net-sim", "--test-headless-frames", "--layout",    "--ui"};
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view a = args[i];
        if (std::ranges::find(kStudioOnly, a) != kStudioOnly.end()) {
            opts.studioOnly.emplace_back(a);
        }
        const auto value = [&]() -> Expected<std::string_view> {
            if (i + 1 >= args.size()) {
                return makeError(ErrorCode::InvalidArgument, std::format("{} 에 값이 필요합니다", a));
            }
            return args[++i];
        };
        if (a == "--help" || a == "-h") {
            opts.showHelp = true;
        } else if (a == "--version") {
            opts.showVersion = true;
        } else if (a == "--version-json") {
            opts.showVersionJson = true;
        } else if (a == "--console") {
            opts.console = true;
        } else if (a == "--headless") {
            opts.headless = true;
#if SBX_TEST_HOOKS
        } else if (a == "--crash-test") { // 시험 훅 (ADR-0216) — 배포 구성에는 없다
            opts.crashTest = true;
#endif
        } else if (a == "--log-input") {
            opts.logInput = true;
        } else if (a == "--no-render") {
            opts.noRender = true;
        } else if (a == "--platform") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            const auto s = platform::parseWindowSystem(*v);
            if (!s) {
                return makeError(ErrorCode::InvalidArgument, std::format("--platform 은 auto|x11|wayland: '{}'", *v));
            }
            opts.platform = *s;
        } else if (a == "--rhi") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            const auto b = rhi::parseBackend(*v);
            if (!b) {
                return makeError(ErrorCode::InvalidArgument, std::format("--rhi 는 auto|dx12|vulkan|metal: '{}'", *v));
            }
            if (*b != rhi::BackendType::Auto && !rhi::backendCompiled(*b)) {
                return makeError(ErrorCode::InvalidArgument,
                                 std::format("--rhi {}: 이 빌드에 없는 백엔드입니다", rhi::backendName(*b)));
            }
            opts.rhi = *b;
        } else if (a == "--rhi-debug") {
            opts.rhiDebug = true;
        } else if (a == "--rhi-gbv") {
            opts.rhiGbv = true;
        } else if (a == "--rhi-warp") {
            opts.rhiWarp = true;
        } else if (a == "--rhi-fl11") {
            opts.rhiFl11 = true;
        } else if (a == "--vsync") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            if (*v != "on" && *v != "off") {
                return makeError(ErrorCode::InvalidArgument, std::format("--vsync 는 on|off: '{}'", *v));
            }
            opts.vsync = *v == "on";
        } else if (a == "--frames-in-flight") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            if (*v != "2" && *v != "3") {
                return makeError(ErrorCode::InvalidArgument, std::format("--frames-in-flight 는 2|3: '{}'", *v));
            }
            opts.framesInFlight = *v == "2" ? 2u : 3u;
        } else if (a == "--log-level") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            const auto level = parseLevel(*v);
            if (!level) {
                return makeError(ErrorCode::InvalidArgument,
                                 std::format("알 수 없는 로그 레벨 '{}' (trace|debug|info|warn|error|off)", *v));
            }
            opts.logLevel = level;
        } else if (a == "--frames") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            auto n = parseU64(a, *v);
            if (!n) {
                return std::unexpected(n.error());
            }
            if (*n == 0) {
                return makeError(ErrorCode::InvalidArgument, "--frames 는 1 이상");
            }
            opts.frames = *n;
        } else if (a == "--fps") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            auto n = parseU64(a, *v);
            if (!n || *n > 1000) {
                return makeError(ErrorCode::InvalidArgument,
                                 std::format("--fps 는 0(페이싱 없음)~1000 사이의 정수: '{}'", *v));
            }
            opts.fps = static_cast<double>(*n);
        } else if (a == "--width" || a == "--height") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            auto n = parseU64(a, *v);
            if (!n || *n < 64 || *n > 16384) {
                return makeError(ErrorCode::InvalidArgument, std::format("{} 는 64~16384: '{}'", a, *v));
            }
            (a == "--width" ? opts.width : opts.height) = static_cast<u32>(*n);
        } else if (a == "--world" || a == "--connect" || a == "--name" || a == "--owner-key" || a == "--saves" ||
                   a == "--script") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            if (v->empty()) {
                return makeError(ErrorCode::InvalidArgument, std::format("{} 에 빈 값", a));
            }
            if (a == "--world") {
                opts.world = std::string(*v);
            } else if (a == "--connect") {
                opts.connect = std::string(*v);
            } else if (a == "--saves") {
                opts.saves = std::string(*v);
            } else if (a == "--script") {
                opts.script = std::string(*v);
            } else if (a == "--owner-key") {
                if (v->size() > 64) {
                    return makeError(ErrorCode::InvalidArgument, "--owner-key 는 64 바이트까지");
                }
                opts.ownerKey = std::string(*v);
            } else {
                opts.name = std::string(*v);
            }
        } else if (a == "--seed") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            auto n = parseU64(a, *v);
            if (!n) {
                return std::unexpected(n.error());
            }
            opts.seed = *n;
        } else if (a == "--threads") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            auto n = parseU64(a, *v);
            if (!n || *n > 64) {
                return makeError(ErrorCode::InvalidArgument, std::format("--threads 는 0~64: '{}'", *v));
            }
            opts.simThreads = static_cast<u32>(*n);
        } else if (a == "--content" || a == "--assets") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            (a == "--content" ? opts.contentRoot : opts.assetRoot) = std::string(*v);
        } else if (a == "--font") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            opts.font = std::string(*v);
        } else if (a == "--no-ui") {
            opts.noUi = true;
        } else if (a == "--ui") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            // GraphicsUI 만 남았다 (UI-R10-01, ADR-0287) — graphicsui 는 예전 명령줄 호환으로 받는다, imgui 는 없다
            if (*v == "imgui") {
                return makeError(ErrorCode::InvalidArgument, "--ui imgui: 예전 ImGui UI 는 지웠다 (UI-R10, ADR-0287) — 옵션을 뺀다");
            }
            if (*v != "graphicsui") {
                return makeError(ErrorCode::InvalidArgument, std::format("--ui 는 graphicsui 만: '{}'", *v));
            }
        } else if (a == "--no-audio") {
            opts.noAudio = true;
        } else if (a == "--safe-mode") {
            opts.safeMode = true;
        } else if (a == "--update-feed") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            opts.updateFeed = std::string(*v);
        } else if (a == "--game-ui-scale") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            // strtod — 부동소수 from_chars 가 없는 표준 라이브러리 (macOS libc++) 가 있다
            const std::string text(*v);
            char* end = nullptr;
            const f64 s = std::strtod(text.c_str(), &end);
            if (text.empty() || end != text.c_str() + text.size() || !(s >= 0.75 && s <= 2.0)) {
                return makeError(ErrorCode::InvalidArgument, std::format("--game-ui-scale 은 0.75 ~ 2: '{}'", *v));
            }
            opts.gameUiScale = static_cast<f32>(s);
        } else if (a == "--quit-after-commands") {
            opts.quitAfterCommands = true;
        } else if (a == "--test-clients" || a == "--test-headless-frames" || a == "--test-port") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            const std::string text(*v);
            char* end = nullptr;
            const long n = std::strtol(text.c_str(), &end, 10);
            const long hi = a == "--test-clients" ? 4 : a == "--test-port" ? 65535 : 1000000;
            if (text.empty() || end != text.c_str() + text.size() || n < 1 || n > hi) {
                return makeError(ErrorCode::InvalidArgument, std::format("{} '{}' — 1 ~ {}", a, text, hi));
            }
            if (a == "--test-clients") {
                opts.testClients = static_cast<u32>(n);
            } else if (a == "--test-port") {
                opts.testPort = static_cast<u16>(n);
            } else {
                opts.testHeadlessFrames = static_cast<u32>(n);
            }
        } else if (a == "--test-net-sim") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            auto sim = net::parseSimulatedLink(*v);
            if (!sim) {
                return std::unexpected(sim.error());
            }
            if (sim->bandwidthBytesPerSec > 0) {
                return makeError(ErrorCode::InvalidArgument,
                                 "--test-net-sim 은 latency · jitter · loss 만 (kbps 없음)");
            }
            opts.testNetSim = *sim;
        } else if (a == "--play") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            opts.world = std::string(*v);
            opts.player = true;
        } else if (a == "--player") {
            opts.player = true;
        } else if (!a.starts_with("-") && a.ends_with(".sbpkg") && !opts.world) {
            // 파일 연결 (더블클릭): OS 가 경로 하나만 넘긴다 — --play 와 같다
            opts.world = std::string(a);
            opts.player = true;
        } else if (a == "--record") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            if (!net::isValidSaveName(*v)) {
                return makeError(ErrorCode::InvalidArgument,
                                 std::format("--record '{}' — 세이브 이름 규칙 (영숫자 · - · _ , 48 바이트)", *v));
            }
            opts.record = std::string(*v);
        } else if (a == "--report-on-exit") {
            opts.reportOnExit = true;
        } else if (a == "--replay-seek") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            u64 call = 0;
            const auto [ptr, ec] = std::from_chars(v->data(), v->data() + v->size(), call);
            if (v->empty() || ec != std::errc() || ptr != v->data() + v->size()) {
                return makeError(ErrorCode::InvalidArgument,
                                 std::format("--replay-seek '{}' — 0 이상의 call 번호", *v));
            }
            opts.replaySeek = call;
        } else if (a == "--replay") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            replayDir = std::string(*v);
        } else if (a == "--net-sim") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            auto sim = net::parseSimulatedLink(*v);
            if (!sim) {
                return std::unexpected(sim.error());
            }
            opts.netSim = *sim;
        } else if (a == "--layout") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            opts.layout = std::string(*v); // 이름 검사는 LayoutService (main) — 규칙이 한 곳에
        } else if (a == "--recover") {
            opts.recover = true;
#if SBX_TEST_HOOKS
        } else if (a == "--abort-after-autosaves") { // 시험 훅 (ADR-0216) — 배포 구성에는 없다
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            const std::string text(*v);
            char* end = nullptr;
            const long n = std::strtol(text.c_str(), &end, 10);
            if (text.empty() || end != text.c_str() + text.size() || n < 1 || n > 1000) {
                return makeError(ErrorCode::InvalidArgument,
                                 std::format("--abort-after-autosaves '{}' — 1 ~ 1000", text));
            }
            opts.abortAfterAutosaves = static_cast<u32>(n);
#endif
        } else if (a == "--autosave-seconds") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            const std::string text(*v);
            char* end = nullptr;
            const double s = std::strtod(text.c_str(), &end);
            if (text.empty() || end != text.c_str() + text.size() || !(s >= 0.0) || s > 86400.0) {
                return makeError(ErrorCode::InvalidArgument,
                                 std::format("--autosave-seconds '{}' — 0 ~ 86400 초", text));
            }
            opts.autosaveSeconds = s;
        } else if (a == "--run-command") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            if (v->empty()) {
                return makeError(ErrorCode::InvalidArgument, "--run-command 에 빈 값");
            }
            opts.runCommands.emplace_back(*v);
        } else if (a == "--new-project" || a == "--game-id" || a == "--template" || a == "--project-name") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            if (v->empty()) {
                return makeError(ErrorCode::InvalidArgument, std::format("{} 에 빈 값", a));
            }
            if (a == "--new-project") {
                opts.newProject = std::string(*v);
            } else if (a == "--game-id") {
                opts.newGameId = std::string(*v);
            } else if (a == "--template") {
                opts.newTemplate = std::string(*v);
            } else {
                opts.newName = std::string(*v);
            }
        } else if (a == "--locale") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            if (ui::normalizeLocale(*v).empty()) {
                return makeError(ErrorCode::InvalidArgument,
                                 std::format("--locale 은 BCP 47 로케일 (ko · en · en-US …): '{}'", *v));
            }
            opts.locale = std::string(*v);
        } else if (a == "--input") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            opts.inputFile = std::string(*v);
        } else {
            return makeError(ErrorCode::InvalidArgument, std::format("알 수 없는 옵션 '{}' (--help)", a));
        }
    }
    if (opts.player &&
        (opts.connect || opts.newProject || !replayDir.empty() || !opts.record.empty() || !opts.runCommands.empty())) {
        return makeError(ErrorCode::InvalidArgument,
                         "--play · --player 는 받는 사람의 모드 — --connect · --new-project · --replay · --record · "
                         "--run-command 와 같이 쓰지 않는다");
    }
    if (!opts.record.empty() && (!opts.world || !replayDir.empty())) {
        return makeError(ErrorCode::InvalidArgument,
                         "--record 는 --world 와 함께 (로컬 서버가 기록한다 — 재생 중이 아니다)");
    }
    if (opts.replaySeek && replayDir.empty()) {
        return makeError(ErrorCode::InvalidArgument, "--replay-seek 은 --replay 와 함께");
    }
    if (!replayDir.empty()) { // v0.8 M5-T1 — 기록 폴더를 월드 · 세이브 폴더 · 이름으로
        if (opts.world || opts.connect || opts.newProject || opts.script || opts.saves) {
            return makeError(
                ErrorCode::InvalidArgument,
                "--replay 는 --world · --connect · --new-project · --script · --saves 와 함께 쓰지 않는다");
        }
        std::error_code ec;
        std::filesystem::path dir = std::filesystem::absolute(std::filesystem::path(replayDir), ec).lexically_normal();
        if (!dir.has_filename()) {
            dir = dir.parent_path(); // "rec/" 의 끝 구분자
        }
        if (!std::filesystem::is_regular_file(dir / "replay.sbxr", ec)) {
            return makeError(ErrorCode::NotFound,
                             "--replay 폴더에 replay.sbxr 가 없다 (기록 폴더 = start/ + replay.sbxr)",
                             io::displayPath(dir));
        }
        opts.replayName = dir.filename().string();
        if (!net::isValidSaveName(opts.replayName)) {
            return makeError(ErrorCode::InvalidArgument,
                             std::format("--replay 폴더 이름 '{}' — 세이브 이름 규칙 (영숫자 · - · _ , 48 바이트)",
                                         opts.replayName));
        }
        const std::filesystem::path parent = dir.parent_path();
        const bool inProject = parent.filename() == "worlds" && project::isProjectFolder(parent.parent_path());
        const std::u8string world = (inProject ? parent.parent_path() : dir / "start").u8string();
        opts.world = std::string(world.begin(), world.end());
        const std::u8string saves = parent.u8string();
        opts.saves = std::string(saves.begin(), saves.end());
    }
    if (opts.world && opts.connect) {
        return makeError(ErrorCode::InvalidArgument, "--world(로컬 서버) 와 --connect(원격 서버) 중 하나만");
    }
    if (!opts.ownerKey.empty() && !opts.connect) {
        return makeError(ErrorCode::InvalidArgument, "--owner-key 는 --connect 와 함께 (싱글플레이는 언제나 owner)");
    }
    if (opts.saves && opts.connect) {
        return makeError(ErrorCode::InvalidArgument, "--saves 는 싱글플레이용 (원격 서버는 서버의 --saves 를 쓴다)");
    }
    if (opts.script && !opts.world) {
        return makeError(ErrorCode::InvalidArgument, "--script 는 --world 와 함께 (로컬 서버가 스크립트로 돈다)");
    }
    if (opts.quitAfterCommands && opts.runCommands.empty()) {
        return makeError(ErrorCode::InvalidArgument, "--quit-after-commands 는 --run-command 와 함께");
    }
    if (opts.newProject && (opts.world || opts.connect)) {
        return makeError(ErrorCode::InvalidArgument,
                         "--new-project 는 --world · --connect 와 함께 쓰지 않는다 (만든 프로젝트로 들어간다)");
    }
    if (opts.newProject.has_value() != !opts.newGameId.empty()) {
        return makeError(ErrorCode::InvalidArgument,
                         "--new-project 와 --game-id 는 함께 (--template · --project-name 은 선택)");
    }
    return opts;
}

std::string clientUsage(std::string_view app) {
    return std::string("사용법: ") + std::string(app) + " [옵션]\n"
           "  -h, --help             이 도움말\n"
           "      --version          버전과 빌드 정보\n"
           "      --version-json     버전 · 형식 판 (시뮬레이션 · 프로토콜 · 바이트코드 · 패키지 …) 을 JSON 한 줄로\n"
           "      --log-level <lvl>  trace|debug|info|warn|error|off (기본 info)\n"
           "      --console          (Windows) 콘솔 창에 로그를 낸다\n"
           "      --headless         OS 창 없이 실행 (CI, 창이 아직 없는 OS)\n"
#if SBX_TEST_HOOKS
           "      --crash-test       (시험 훅) 충돌 처리기를 단 뒤 일부러 충돌 — 보고 묶음 (SBX_REPORTS_DIR, v0.5)\n"
#endif
           "      --safe-mode        안전 모드 — 사용자 설정 (client.json) · 키 설정 (input.json) · UI 배율 · 패키지\n"
           "                         캐시를 쓰지 않고 시작 (설정 폴더: SBX_CONFIG_DIR · %APPDATA%\\sandbox · XDG, "
           "v0.5)\n"
           "      --update-feed <f>  릴리스 피드 파일 (GitHub Releases JSON) — 새 버전이면 알림만 (v0.5)\n"
           "      --game-ui-scale <s> 게임 UI 배율 0.75 ~ 2 (기본: client.json gameUiScale → 1, v0.7)\n"
           "      --locale <로케일>  게임 UI 문자열 표의 로케일 (ko · en · en-US … — 기본: client.json locale → OS, "
           "v0.7)\n"
           "      --frames <n>       n 프레임 뒤 끝낸다\n"
           "      --fps <hz>         프레임 페이싱 (기본: 렌더러 없는 창 60, 렌더러·--headless 0 = 페이싱 없음)\n"
           "      --width <w>        창 너비 (논리 단위, 기본 1600)\n"
           "      --height <h>       창 높이 (논리 단위, 기본 900)\n"
           "      --input <file>     기본 키 바인딩 위에 덮어쓸 settings/input.json\n"
           "      --log-input        입력 이벤트를 로그로 (수동 QA)\n"
           "      --no-render        렌더러 없이 창만 (Phase 6 동작)\n"
           "      --rhi <백엔드>     auto|dx12|vulkan|metal (기본 auto: Windows D3D12, Linux Vulkan, macOS Metal)\n"
           "      --platform <창>    (Linux) auto|x11|wayland — auto 는 Wayland 세션이면 Wayland, 안 되면 X11\n"
           "      --rhi-debug        D3D12 Debug Layer (Windows \"그래픽 도구\") · Vulkan Validation 레이어\n"
           "      --rhi-gbv          D3D12 GPU-Based Validation · Vulkan 동기화 검증 (느림, --rhi-debug 포함)\n"
           "      --rhi-warp         소프트웨어 디바이스 (D3D12 WARP · Vulkan CPU 디바이스 lavapipe)\n"
           "      --rhi-fl11         D3D12 FL 11_0 어댑터도 허용 (기본은 12_0 이상 — 오래된 GPU · Wine 시험용)\n"
           "      --vsync on|off     수직 동기 (기본 on)\n"
           "      --frames-in-flight 2|3  CPU 가 앞서 기록할 프레임 수 (기본 2)\n"
           "      --world <이름|폴더> 싱글플레이 — 같은 프로세스의 서버로 시나리오(ecosystem_survival, "
           "ecosystem_small,\n"
           "                         eco_lifecycle, random_walk_1k …), 게임 프로젝트 폴더(sandbox.project.json — "
           "v0.2)\n"
           "                         또는 세이브 폴더(world.json)를 돌려 접속 (Phase 10B)\n"
           "      --connect <h:p>    GenesyraServer 에 접속 (포트 기본 7777). 콘텐츠가 다르면 서버 팩을 --content 에서 "
           "읽는다\n"
           "      --name <이름>      접속 이름 (기본 player, 32 글자까지)\n"
           "      --owner-key <k>    서버의 --owner-key 와 같으면 owner 로 접속 (12C)\n"
           "      --saves <dir>      싱글플레이 세이브 · 리플레이 폴더 (기본 saves — 월드 창 · Ctrl+S, 12D)\n"
           "      --script <file>    자동 플레이 스크립트 (v0.2 M6-T1, --world 와) — 헤드리스면 게임이 끝날 때 결과 한 "
           "줄\n"
           "                         (\"게임 결과: …\") 을 쓰고 끝낸다. expect 가 다르면 종료 코드 1\n"
           "      --new-project <dir> --game-id <id> [--template <id>] [--project-name <이름>]\n"
           "                         Studio 홈의 새 프로젝트를 시작하자마자 — 만들고 들어간다 (템플릿 empty · "
           "시나리오\n"
           "                         이름, v0.8). 그 밖에는 --world 없이 열면 Studio 홈 (새 프로젝트 · 열기 · 최근)\n"
           "      --run-command <id> 들어간 뒤 Studio 명령 (studio.build · studio.check …, 여러 번 — v0.8)\n"
           "      --quit-after-commands  명령 (빌드 포함) 이 끝나면 끝낸다 — 실패가 있으면 종료 코드 1\n"
           "      --autosave-seconds <s>  프로젝트 자동 저장 주기 (기본 180, 0 = 끔 — 복구본은 설정 폴더 recovery/, "
           "v0.8)\n"
           "      --net-sim <글>     --connect 에서 보내는 쪽 지연 · 손실 흉내 — latency=80,jitter=10,loss=0.05 "
           "(v0.8)\n"
           "      --test-clients <n> · --test-net-sim <글> · --test-port <p>  Studio 테스트 세션 (서버 + n 클라이언트 "
           "—\n"
           "                         명령 studio.test-start · \"테스트\" 창, 기본 2 · 흉내 없음 · 7790 — v0.8)\n"
           "      --test-headless-frames <n>  테스트 클라이언트를 헤드리스로 n 프레임 (서버도 스스로 끝 — 자동 시험)\n"
           "      --replay <폴더>    기록 (start/ + replay.sbxr) 을 로컬 서버로 재생한다 — 헤드리스면 끝 줄을 쓰고 끝 "
           "(기록과\n"
           "                         다르면 종료 코드 1, v0.8)\n"
           "      --replay-seek <call>  --replay 를 끝 앞 → 그 call (뒤로 — 시작 세이브에서 다시) → 끝 으로 탐색 (시험 "
           "· 측정 —\n"
           "                         v0.8)\n"
           "      --play <패키지>    Player 모드 — 게임 (.sbpkg) 을 받는 사람으로 연다 (편집 · 개발 창 없음, 열지 "
           "못하면 오류 화면). .sbpkg 경로\n"
           "                         하나만 넘겨도 같다 (파일 연결). --player = 최근 게임 화면 (v0.8)\n"
           "      --record <이름>    첫 틱부터 세이브 폴더의 <이름> 에 기록 (--world — 끝내면 replay.sbxr, v0.8)\n"
           "      --report-on-exit   끝낼 때 보고 묶음 (로그 · --record 의 리플레이) 을 만든다 (sbx report 로 본다 — "
           "v0.8)\n"
           "      --layout <이름>    이 창 배치로 시작하고 기억한다 (설정 폴더 studio/layouts/<이름>.guidock — v0.8 · UI-R10-04)\n"
           "      --recover          앞 실행이 비정상으로 끝나 남은 복구본을 바로 연다 (worlds/recovered-<n> — v0.8)\n"
#if SBX_TEST_HOOKS
           "      --abort-after-autosaves <n>  (시험 훅) n 번째 자동 저장 뒤 정리 없이 끝낸다 — 충돌 흉내 (종료 코드 "
           "3)\n"
#endif
           "      --seed <n>         --world 시나리오의 월드 시드 (기본 1)\n"
           "      --threads <n>      --world 시뮬레이션의 Worker 수 (기본: 코어 수 - 2, 1~4. 결과는 같다 — D5)\n"
           "      --content <dir>    콘텐츠 팩 루트 (기본: 빌드 때 정한 저장소의 content/)\n"
           "      --assets <dir>     에셋 루트 — 스프라이트 PNG · materials.json (기본: 저장소의 assets/)\n"
           "      --font <file>      UI 폰트 (.ttf/.ttc — 기본: Windows 맑은 고딕 · Linux Noto CJK · 나눔고딕, 없으면 "
           "내장 영문)\n"
           "      --no-ui            UI 없이 (GraphicsUI 화면을 그리지 않는다 — 제목 줄만)\n"
           "      --ui graphicsui    (예전 명령줄 호환 — UI 는 GraphicsUI 만, ADR-0287)\n"
           "      --no-audio         소리 장치를 열지 않는다 (헤드리스는 늘 — v0.11)"
           "\n"
           "창 안 단축키 (수동 QA, docs/qa/MANUAL-QA.md): F2 글자 입력 켜기/끄기, F3 마우스 캡처, F4 커서 모양,\n"
           "Ctrl+C / Ctrl+V 글자 복사·붙여넣기, Esc 캡처 해제·글자 지우기, Ctrl+Q 종료, F1 패널(시뮬레이션 · 네트워크 "
           "· 통계).\n"
           "월드: WASD·화살표 이동, 휠 확대(커서 기준), 가운데 끌기, Home 맞춤, 왼쪽 클릭 · 끌기 선택, Space "
           "일시정지,\n"
           ". 한 틱, = / - 속도 (서버 명령 — 원격 서버는 admin 역할부터).\n";
}

WorldSaveDefaults worldSaveDefaults(const ClientOptions& options) {
    WorldSaveDefaults d;
    if (options.saves) {
        d.savesRoot = *options.saves;
    }
    // 게임 패키지 (v0.2 M5-T2): 세이브 폴더 = 패키지 옆 <이름>-saves (풀어 둔 캐시가 아니다), 처음 이름 = 시작 월드
    // 이름
    if (options.world && package::isPackageFile(*options.world)) {
        if (!options.saves) {
            d.savesRoot = package::packageSavesRoot(*options.world);
        }
        if (const auto idx = package::readPackageIndex(*options.world)) {
            project::GameManifest m;
            m.entryWorld = idx->entryWorld;
            if (auto name = project::entryWorldSaveName(m); name && net::isValidSaveName(*name)) {
                d.saveName = std::move(*name);
            }
        }
        return d;
    }
    if (!options.world || !project::isProjectFolder(*options.world)) {
        return d;
    }
    const std::filesystem::path dir{*options.world};
    if (!options.saves) {
        d.savesRoot = project::projectSavesRoot(dir);
    }
    // 매니페스트만 읽는다 — 검사 · 열기는 로컬 서버가 한다 (문제가 있으면 거기서 실패한다)
    if (const auto text = io::readFile(dir / std::string(project::kManifestFile))) {
        const auto parsed = project::parseManifest(*text);
        if (parsed.ok()) {
            if (auto name = project::entryWorldSaveName(parsed.manifest); name && net::isValidSaveName(*name)) {
                d.saveName = std::move(*name);
            }
        }
    }
    return d;
}

} // namespace sbx::client
