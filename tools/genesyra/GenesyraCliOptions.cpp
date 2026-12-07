#include "tools/genesyra/GenesyraCliOptions.hpp"

#include <charconv>
#include <format>

namespace sbx::tool {

namespace {

// open · run · server start 의 공통 꼬리: <대상> [--dry-run] [--ide] [--name n] [--port p] [-- <인자>…]
Expected<void> parseLaunchTail(std::span<const std::string_view> rest, GenesyraCliOptions& o, bool allowIde,
                               bool allowServer) {
    for (usize i = 0; i < rest.size(); ++i) {
        const std::string_view a = rest[i];
        if (a == "--") {
            for (usize j = i + 1; j < rest.size(); ++j) {
                o.extra.emplace_back(rest[j]);
            }
            break;
        }
        if (a == "--dry-run") {
            o.dryRun = true;
        } else if (a == "--ide" && allowIde) {
            o.ide = true;
        } else if ((a == "--name" || a == "--port") && allowServer) {
            if (i + 1 >= rest.size()) {
                return makeError(ErrorCode::InvalidArgument, std::format("{} 에 값이 없다", a));
            }
            const std::string_view v = rest[++i];
            if (a == "--name") {
                if (!isValidServerName(v)) {
                    return makeError(ErrorCode::InvalidArgument,
                                     std::format("--name '{}' — 영숫자 · - · _ , 1 ~ 32 바이트", v));
                }
                o.name = std::string(v);
            } else {
                unsigned port = 0;
                const auto [p, ec] = std::from_chars(v.data(), v.data() + v.size(), port);
                if (ec != std::errc{} || p != v.data() + v.size() || port > 65535) {
                    return makeError(ErrorCode::InvalidArgument, std::format("--port '{}' — 0 ~ 65535", v));
                }
                o.port = static_cast<u16>(port);
            }
        } else if (a.starts_with("-")) {
            return makeError(ErrorCode::InvalidArgument, std::format("모르는 옵션 '{}'", a));
        } else if (o.target.empty()) {
            o.target = std::string(a);
        } else {
            return makeError(ErrorCode::InvalidArgument, std::format("대상은 하나 — '{}' 가 더 있다", a));
        }
    }
    if (o.target.empty()) {
        return makeError(ErrorCode::InvalidArgument, "대상 (프로젝트 폴더 · .sbpkg) 이 없다");
    }
    return {};
}

} // namespace

bool isValidServerName(std::string_view name) {
    if (name.empty() || name.size() > 32) {
        return false;
    }
    for (const char c : name) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (!ok) {
            return false;
        }
    }
    return true;
}

Expected<GenesyraCliOptions> parseGenesyraCli(std::span<const std::string_view> args) {
    GenesyraCliOptions o;
    if (args.empty()) {
        return o;
    }
    const std::string_view cmd = args[0];
    const std::span<const std::string_view> rest = args.subspan(1);
    if (cmd == "-h" || cmd == "--help" || cmd == "help") {
        return o;
    }
    if (cmd == "--version-json") {
        if (!rest.empty()) {
            return makeError(ErrorCode::InvalidArgument, std::format("--version-json 은 인자를 받지 않는다 — '{}'", rest[0]));
        }
        o.verb = GenesyraVerb::VersionJson;
        return o;
    }
    if (cmd == "version" || cmd == "--version") {
        for (const std::string_view a : rest) {
            if (a == "--json" && cmd == "version") {
                o.json = true;
            } else {
                return makeError(ErrorCode::InvalidArgument, std::format("version 은 --json 만 받는다 — '{}'", a));
            }
        }
        o.verb = GenesyraVerb::Version;
        return o;
    }
    if (cmd == "publish") {
        o.verb = GenesyraVerb::Publish; // 인자는 보지 않는다 — 서비스가 없으니
        return o;
    }
    if (cmd == "open" || cmd == "run") {
        o.verb = cmd == "open" ? GenesyraVerb::Open : GenesyraVerb::Run;
        if (auto r = parseLaunchTail(rest, o, cmd == "open", false); !r) {
            return std::unexpected(r.error());
        }
        return o;
    }
    if (cmd == "server") {
        if (rest.empty()) {
            return makeError(ErrorCode::InvalidArgument, "server 다음에 start · stop · list");
        }
        const std::string_view sub = rest[0];
        const std::span<const std::string_view> tail = rest.subspan(1);
        if (sub == "start") {
            o.verb = GenesyraVerb::ServerStart;
            if (auto r = parseLaunchTail(tail, o, false, true); !r) {
                return std::unexpected(r.error());
            }
            return o;
        }
        if (sub == "stop") {
            o.verb = GenesyraVerb::ServerStop;
            if (tail.size() > 1) {
                return makeError(ErrorCode::InvalidArgument, "server stop [<이름>]");
            }
            if (!tail.empty()) {
                if (!isValidServerName(tail[0])) {
                    return makeError(ErrorCode::InvalidArgument,
                                     std::format("서버 이름 '{}' — 영숫자 · - · _ , 1 ~ 32 바이트", tail[0]));
                }
                o.name = std::string(tail[0]);
            }
            return o;
        }
        if (sub == "list") {
            if (!tail.empty()) {
                return makeError(ErrorCode::InvalidArgument, "server list 는 인자를 받지 않는다");
            }
            o.verb = GenesyraVerb::ServerList;
            return o;
        }
        return makeError(ErrorCode::InvalidArgument, std::format("server 의 모르는 명령 '{}' (start · stop · list)", sub));
    }
    // 그 밖은 sbx 명령 — 플랫폼 이름은 sbx 이름으로 바꾼다 (같은 구현)
    o.verb = GenesyraVerb::Forward;
    const std::string_view renamed = cmd == "help-sbx" ? std::string_view("--help")
                                     : cmd == "create" ? std::string_view("new")
                                     : cmd == "validate" ? std::string_view("check")
                                     : cmd == "package"  ? std::string_view("build")
                                                         : cmd;
    o.forward.emplace_back(renamed);
    for (const std::string_view a : rest) {
        o.forward.emplace_back(a);
    }
    return o;
}

std::string sandboxUsage() {
    return "사용법: genesyra <명령> [옵션]  — Genesyra 플랫폼 명령줄 (APP-E-03)\n"
           "  create <폴더> --id <gameId> [...]    새 게임 프로젝트 (= sbx new)\n"
           "  validate <폴더 | 파일.sbpkg>          검사 (= sbx check — 오류면 종료 코드 1)\n"
           "  package <폴더> [--out <파일>] [--profile <이름>]   게임 패키지 .sbpkg (= sbx build)\n"
           "  open <폴더> [--ide]                  GenesyraStudio 로 연다 (--ide: GenesyraIDE)\n"
           "  run <폴더 | 파일.sbpkg>               GenesyraClient 로 게임을 연다\n"
           "  server start <폴더 | 파일.sbpkg> [--name <n>] [--port <p>]   GenesyraServer 를 따로 띄운다 (기본 이름 default · 포트 7777)\n"
           "  server stop [<n>]                    그 서버를 깨끗이 멈춘다 (멈춤 파일)\n"
           "  server list                          띄운 서버 (사용자 설정 폴더 servers/)\n"
           "  version [--json]                     이 판과 같은 폴더의 프로그램 판 · 형식 판 호환 검사 (다르면 종료 코드 1)\n"
           "  --version-json                       이 프로그램의 판 · 형식 판을 JSON 한 줄로\n"
           "  publish                              플랫폼 서비스 없음 (종료 코드 3)\n"
           "  (open · run · server start: --dry-run = 띄우지 않고 명령줄만, -- <인자>… = 그 프로그램에 그대로)\n"
           "  그 밖의 명령은 sbx 와 같다 (new · check · build · test · doctor · sdk · ui …) — genesyra help-sbx 로 목록\n";
}

} // namespace sbx::tool
