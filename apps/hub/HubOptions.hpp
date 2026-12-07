#pragma once
// GenesyraHub 명령줄 (APP-E-01, ADR-0246). 구현된 옵션만 — 받지 않는 것은 "모르는 옵션" 오류다.

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "foundation/log/Log.hpp"
#include "foundation/types/Error.hpp"
#include "foundation/types/Types.hpp"

namespace sbx::hub {

struct HubOptions {
    bool showHelp = false;
    bool showVersion = false;
    bool showVersionJson = false; // --version-json — 기계가 읽는 한 줄 (APP-F-02, ADR-0265)
    bool console = false;  // Windows: 콘솔을 붙인다 (GUI 서브시스템 실행 파일)
    bool headless = false; // OS 창 · GPU 없이 (CI · 자동 시험) — 띄우기는 명령을 로그에만 (프로그램을 띄우지 않는다)
    bool noProbe = false;  // --no-probe: 프로그램마다 --version 을 묻지 않는다
    std::optional<log::Level> logLevel;
    std::optional<std::string> configDir; // --config-dir <폴더>: 사용자 설정 폴더 대신 (시험 — 헤드리스는 이것이 없으면 아무 설정도 읽지 않는다)
    std::optional<std::string> section;   // --section programs|projects|games|servers|account: 처음 갈래
    std::optional<u64> select;            // --select <n>: 그 갈래의 n 번째 (0 부터) 를 고른다 (시험 · 자동화)
    std::optional<u64> action;            // --action <칸>: 첫 frame 뒤 그 행동 단추 (0 부터) 를 누른다 (시험 — 헤드리스는 명령을 로그에만)
    std::optional<u64> frames;            // 이만큼 돌고 끝 (시험)
    // --launch-append "<인자 …>": 헤드리스의 행동이 프로그램을 실제로 따로 띄운다 — 띄우는 명령 끝에 이 인자들 (빈칸으로 나눔) 을 더해서
    // (시험 — 띄운 프로그램도 헤드리스로. Hub 가 끝난 뒤에도 그 프로그램이 끝까지 도는지 본다, APP-G-01 · platform_e2e)
    std::vector<std::string> launchAppend;
    std::string font;                     // --font <ttf|ttc> (비면 OS 한글 글꼴)
    std::optional<std::string> theme;     // --theme dark|light|high-contrast
    u32 width = 1100;
    u32 height = 720;
};

[[nodiscard]] Expected<HubOptions> parseHubOptions(std::span<const std::string_view> args);
[[nodiscard]] std::string hubUsage();
// --section 이름 → 갈래 차례 (programs 0 … account 4)
[[nodiscard]] std::optional<usize> sectionIndex(std::string_view name);

} // namespace sbx::hub
