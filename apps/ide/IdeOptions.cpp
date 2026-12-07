#include "apps/ide/IdeOptions.hpp"

#include <array>
#include <charconv>
#include <format>
#include <system_error>

#include "editor/services/StudioTokens.hpp"

namespace sbx::ide {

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

Expected<u64> parseU64(std::string_view option, std::string_view text, u64 min, u64 max) {
    u64 v = 0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), v);
    if (text.empty() || ec != std::errc{} || ptr != text.data() + text.size() || v < min || v > max) {
        return makeError(ErrorCode::InvalidArgument, std::format("{} 에는 {} ~ {} 의 정수가 필요하다: '{}'", option, min, max, text));
    }
    return v;
}

} // namespace

Expected<IdeOptions> parseIdeOptions(std::span<const std::string_view> args) {
    IdeOptions opts;
    for (usize i = 0; i < args.size(); ++i) {
        const std::string_view a = args[i];
        const auto value = [&]() -> Expected<std::string_view> {
            if (i + 1 >= args.size()) {
                return makeError(ErrorCode::InvalidArgument, std::format("{} 뒤에 값이 필요하다", a));
            }
            return args[++i];
        };
        if (a == "-h" || a == "--help") {
            opts.showHelp = true;
        } else if (a == "--version") {
            opts.showVersion = true;
        } else if (a == "--version-json") {
            opts.showVersionJson = true;
        } else if (a == "--console") {
            opts.console = true;
        } else if (a == "--headless") {
            opts.headless = true;
        } else if (a == "--log-level") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            const auto level = parseLevel(*v);
            if (!level) {
                return makeError(ErrorCode::InvalidArgument, std::format("알 수 없는 로그 레벨 '{}' (trace|debug|info|warn|error|off)", *v));
            }
            opts.logLevel = level;
        } else if (a == "--project") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            opts.project = std::string(*v);
        } else if (a == "--open") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            opts.open = std::string(*v);
        } else if (a == "--line" || a == "--column") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            auto n = parseU64(a, *v, 1, 10'000'000);
            if (!n) {
                return std::unexpected(n.error());
            }
            (a == "--line" ? opts.line : opts.column) = static_cast<u32>(*n);
        } else if (a == "--no-link") {
            opts.noIdeLink = true;
        } else if (a == "--frames") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            auto n = parseU64(a, *v, 1, 100'000'000);
            if (!n) {
                return std::unexpected(n.error());
            }
            opts.frames = *n;
        } else if (a == "--font") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            opts.font = std::string(*v);
        } else if (a == "--theme") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            if (!editor::services::studioThemeFromName(*v)) {
                return makeError(ErrorCode::InvalidArgument, std::format("--theme '{}' — dark | light | high-contrast", *v));
            }
            opts.theme = std::string(*v);
        } else if (a == "--settings") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            opts.settings = std::string(*v);
        } else if (a == "--no-settings") {
            opts.noSettings = true;
        } else if (a == "--size") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            const usize x = v->find('x');
            auto w = parseU64(a, v->substr(0, x), 320, 16384);
            auto h = x == std::string_view::npos ? w : parseU64(a, v->substr(x + 1), 240, 16384);
            if (!w || !h || x == std::string_view::npos) {
                return makeError(ErrorCode::InvalidArgument, std::format("--size '{}' — <너비>x<높이> (예: 1600x900)", *v));
            }
            opts.width = static_cast<u32>(*w);
            opts.height = static_cast<u32>(*h);
        } else {
            return makeError(ErrorCode::InvalidArgument, std::format("모르는 옵션 '{}'", a));
        }
    }
    if (opts.open && !opts.project) {
        return makeError(ErrorCode::InvalidArgument, "--open 은 --project 와 함께");
    }
    if (opts.line && !opts.open) {
        return makeError(ErrorCode::InvalidArgument, "--line 은 --open 과 함께");
    }
    if (opts.column && !opts.line) {
        return makeError(ErrorCode::InvalidArgument, "--column 은 --line 과 함께");
    }
    if (opts.settings && opts.noSettings) {
        return makeError(ErrorCode::InvalidArgument, "--settings 와 --no-settings 는 함께 쓰지 않는다");
    }
    return opts;
}

std::string ideUsage() {
    return "사용법: GenesyraIDE [옵션]\n"
           "  -h, --help             이 도움말\n"
           "      --version          버전과 빌드 정보\n"
           "      --version-json     버전 · 형식 판을 JSON 한 줄로\n"
           "      --console          (Windows) 콘솔 창에 로그를 낸다\n"
           "      --log-level <lvl>  trace|debug|info|warn|error|off (기본 info)\n"
           "      --project <폴더>   시작할 때 이 프로젝트 (또는 아무 폴더) 를 연다\n"
           "      --open <경로>      그 프로젝트 기준 파일도 연다 (예: content/regen/scripts/regen.ts)\n"
           "      --line <n>         그 파일의 줄로 (--open 과 함께, 1 부터)\n"
           "      --column <n>       그 줄의 칸으로 (--line 과 함께, 1 부터)\n"
           "      --no-link          Studio 연결 (사용자 설정 폴더의 ipc/) 을 열지 않는다 (--headless 는 늘 열지 않는다)\n"
           "      --theme <이름>     dark | light | high-contrast (없으면 설정의 테마, 그것도 없으면 dark)\n"
           "      --settings <파일>  IDE 설정 파일 (최근 프로젝트 · 테마 · 배치 — 기본 <사용자 설정 폴더>/ide.json)\n"
           "      --no-settings      설정을 읽지도 쓰지도 않는다 (--headless 의 기본)\n"
           "      --font <ttf|ttc>   UI 글꼴 (비면 OS 한글 글꼴 → 내장)\n"
           "      --size <W>x<H>     창 크기 (논리 단위, 기본 1600x900)\n"
           "      --headless         OS 창 · GPU 없이 (CI · 자동 시험)\n"
           "      --frames <n>       n frame 뒤 끝낸다 (시험)\n"
           "\n"
           "GenesyraIDE 는 게임 월드 · 서버를 띄우지 않는다. 스크립트 · 데이터 파일을 열고 고치고 저장한다 (ADR-0217).\n";
}

} // namespace sbx::ide
