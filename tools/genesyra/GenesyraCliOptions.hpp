#pragma once
// genesyra — 플랫폼 명령줄 (APP-E-03, ADR-0245). 게임 프로젝트 도구 sbx 의 명령을 그대로 받고 (같은 구현 — GenesyraCliCore),
// 플랫폼 동사를 더한다: create · validate · package (= sbx new · check · build), open (Studio · IDE), run (Client),
// server start · stop · list (분리된 GenesyraServer — 멈춤 파일로 깨끗이), version (설치된 프로그램마다 --version), publish (서비스 없음).
//
//   genesyra create <폴더> --id <gameId> …       sbx new 와 같다
//   genesyra validate <폴더 | 파일.sbpkg>         sbx check
//   genesyra package <폴더> [--out …]            sbx build
//   genesyra open <폴더> [--ide] [--dry-run] [-- <인자>…]          GenesyraStudio --world <폴더> (--ide: GenesyraIDE --project <폴더>)
//   genesyra run <폴더 | 파일.sbpkg> [--dry-run] [-- <인자>…]      GenesyraClient --world <…>
//   genesyra server start <폴더 | 파일.sbpkg> [--name <n>] [--port <p>] [--dry-run] [-- <인자>…]
//   genesyra server stop [<n>] · genesyra server list
//   genesyra version                              이 판 + 같은 폴더의 프로그램마다 --version 첫 줄
//   genesyra publish …                            "플랫폼 서비스 없음" (종료 코드 3 — PS-12 전)
//   그 밖 (new · check · build · doctor · ui …)  sbx 명령 그대로

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "foundation/types/Error.hpp"

namespace sbx::tool {

inline constexpr int kExitNoService = 3; // 플랫폼 서비스 (계정 · 스토어 · 게시) 가 아직 없다

enum class GenesyraVerb : u8 {
    Help,
    Version,     // 이 판 + 같은 폴더의 프로그램 판 · 호환 검사 (--json 이면 JSON)
    VersionJson, // --version-json — 이 프로그램만 (APP-F-02, ADR-0265)
    Open,        // Studio (또는 --ide 면 IDE)
    Run,         // Client
    ServerStart, // 분리된 서버 + 기록
    ServerStop,
    ServerList,
    Publish,     // 서비스 없음
    Forward      // sbx 명령 (forward 에 인자)
};

inline constexpr u16 kSandboxDefaultPort = 7777; // GenesyraServer 의 기본값과 같다

struct GenesyraCliOptions {
    GenesyraVerb verb = GenesyraVerb::Help;
    std::vector<std::string> forward; // Forward: sbx 에 넘길 인자 (create · validate · package 는 이름을 바꿔서)
    std::string target;               // open · run · server start: 프로젝트 폴더 · .sbpkg
    bool ide = false;                 // open --ide
    bool dryRun = false;              // open · run · server start --dry-run: 띄우지 않고 명령줄만 쓴다
    bool json = false;                // version --json: 프로그램마다 --version-json · 호환 검사 결과를 JSON 하나로
    std::string name = "default";     // server start · stop 의 이름 (영숫자 · - · _ , 32 바이트)
    u16 port = kSandboxDefaultPort;   // server start --port (0 = 빈 포트 — 준비 파일이 실제 포트를 알린다)
    std::vector<std::string> extra;   // `--` 뒤: 띄우는 프로그램에 그대로
};

[[nodiscard]] Expected<GenesyraCliOptions> parseGenesyraCli(std::span<const std::string_view> args);
[[nodiscard]] bool isValidServerName(std::string_view name);
[[nodiscard]] std::string sandboxUsage();

} // namespace sbx::tool
