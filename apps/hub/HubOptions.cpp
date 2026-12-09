#include "apps/hub/HubOptions.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <format>
#include <sstream>
#include <system_error>

#include "editor/services/StudioTokens.hpp"

namespace sbx::hub {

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

constexpr std::array<std::string_view, 5> kSections{"programs", "projects", "games", "servers", "account"};

} // namespace

Expected<HubOptions> parseHubOptions(std::span<const std::string_view> args) {
    HubOptions opts;
    for (usize i = 0; i < args.size(); ++i) {
        const std::string_view a = args[i];
        const auto value = [&]() -> Expected<std::string_view> {
            if (i + 1 >= args.size()) {
                return makeError(ErrorCode::InvalidArgument, std::format("{} 뒤에 값이 필요하다", a));
            }
            return args[++i];
        };
        const auto number = [&](u64 min, u64 max) -> Expected<u64> {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            return parseU64(a, *v, min, max);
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
        } else if (a == "--no-probe") {
            opts.noProbe = true;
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
        } else if (a == "--config-dir") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            opts.configDir = std::string(*v);
        } else if (a == "--section") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            if (std::find(kSections.begin(), kSections.end(), *v) == kSections.end()) {
                return makeError(ErrorCode::InvalidArgument, std::format("--section '{}' — programs | projects | games | servers | account", *v));
            }
            opts.section = std::string(*v);
        } else if (a == "--select") {
            auto n = number(0, 1'000'000);
            if (!n) {
                return std::unexpected(n.error());
            }
            opts.select = *n;
        } else if (a == "--action") {
            auto n = number(0, 2);
            if (!n) {
                return std::unexpected(n.error());
            }
            opts.action = *n;
        } else if (a == "--frames") {
            auto n = number(1, 100'000'000);
            if (!n) {
                return std::unexpected(n.error());
            }
            opts.frames = *n;
        } else if (a == "--launch-append") {
            auto v = value();
            if (!v) {
                return std::unexpected(v.error());
            }
            std::istringstream words{std::string(*v)};
            for (std::string w; words >> w;) {
                opts.launchAppend.push_back(std::move(w));
            }
            if (opts.launchAppend.empty()) {
                return makeError(ErrorCode::InvalidArgument, "--launch-append 에 인자가 없다");
            }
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
        } else {
            return makeError(ErrorCode::InvalidArgument, std::format("모르는 옵션 '{}'", a));
        }
    }
    if (opts.action && !opts.headless) {
        return makeError(ErrorCode::InvalidArgument, "--action 은 --headless 와 함께 (시험 — 창에서는 단추를 누른다)");
    }
    if (!opts.launchAppend.empty() && !opts.headless) {
        return makeError(ErrorCode::InvalidArgument, "--launch-append 는 --headless 와 함께 (시험 — 창에서는 그대로 띄운다)");
    }
    return opts;
}

std::optional<usize> sectionIndex(std::string_view name) {
    for (usize i = 0; i < kSections.size(); ++i) {
        if (kSections[i] == name) {
            return i;
        }
    }
    return std::nullopt;
}

std::string hubUsage() {
    return "사용법: GenesyraHub [옵션]\n"
           "  -h, --help              이 도움말\n"
           "      --version           버전과 빌드 정보\n"
           "      --version-json      버전 · 형식 판을 JSON 한 줄로\n"
           "      --console           (Windows) 콘솔 창에 로그를 낸다\n"
           "      --log-level <lvl>   trace|debug|info|warn|error|off (기본 info)\n"
           "      --section <갈래>    programs | projects | games | servers | account (처음 보일 갈래)\n"
           "      --theme <이름>      dark | light | high-contrast (기본 dark)\n"
           "      --font <ttf|ttc>    UI 글꼴 (비면 OS 한글 글꼴 → 내장)\n"
           "      --no-probe          프로그램마다 --version 을 묻지 않는다\n"
           "      --config-dir <폴더> 사용자 설정 폴더 대신 이 폴더의 studio.json · ide.json · player.json · servers/ 를 읽는다\n"
           "      --headless          OS 창 · GPU 없이 (CI · 자동 시험 — 설정은 --config-dir 일 때만 읽는다)\n"
           "      --select <n>        그 갈래의 n 번째 (0 부터) 를 고른다\n"
           "      --action <칸>       (--headless) 행동 단추를 누른다 — 프로그램을 띄우지 않고 명령을 로그에 낸다\n"
           "      --frames <n>        n frame 뒤 끝낸다 (시험)\n"
           "      --launch-append \"<인자 …>\"  (--headless) 행동이 프로그램을 실제로 따로 띄운다 — 명령 끝에 이 인자들을 더해서\n"
           "                          (시험 — 띄운 프로그램도 --headless 로)\n"
           "\n"
           "GenesyraHub 는 런처다. 프로그램 · 프로젝트 · 게임을 따로 띄우고 (Hub 를 닫아도 돈다), 다른 프로그램의 설정은 읽기만 한다.\n"
           "계정 · 스토어 · 업데이트는 플랫폼 서비스가 없다 (ADR-0246).\n";
}

} // namespace sbx::hub
