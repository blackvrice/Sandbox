#pragma once
// GenesyraIDE 명령줄 (IDE-P2-03, ADR-0217). 구현된 옵션만 — 받지 않는 것은 "모르는 옵션" 오류다.

#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "foundation/log/Log.hpp"
#include "foundation/types/Error.hpp"
#include "foundation/types/Types.hpp"

namespace sbx::ide {

struct IdeOptions {
    bool showHelp = false;
    bool showVersion = false;
    bool showVersionJson = false; // --version-json — 기계가 읽는 한 줄 (APP-F-02, ADR-0265)
    bool console = false;  // Windows: 콘솔을 붙인다 (GUI 서브시스템 실행 파일)
    bool headless = false; // OS 창 · GPU 없이 (CI · 자동 시험)
    std::optional<log::Level> logLevel;
    std::optional<std::string> project; // --project <폴더>: 시작할 때 연다
    std::optional<std::string> open;    // --open <프로젝트 기준 경로>: 그 파일도 연다 (--project 와 함께)
    std::optional<u32> line;            // --line <n>: 그 파일의 줄 (--open 과 함께 — Studio 가 IDE 를 띄울 때, ADR-0235)
    std::optional<u32> column;          // --column <n>: 그 줄의 칸 (--line 과 함께)
    bool noIdeLink = false;             // --no-link: Studio 연결 (사용자 설정 폴더의 ipc/) 을 열지 않는다 (헤드리스는 늘 열지 않는다)
    std::optional<u64> frames;          // 이만큼 돌고 끝 (시험)
    std::string font;                   // --font <ttf|ttc> (비면 OS 한글 글꼴)
    std::optional<std::string> theme;   // --theme dark|light|high-contrast (없으면 설정의 테마 → dark)
    std::optional<std::string> settings; // --settings <파일> — IDE 설정 (최근 · 테마 · 배치, ADR-0221)
    bool noSettings = false;             // --no-settings — 읽지도 쓰지도 않는다 (헤드리스의 기본)
    u32 width = 1600;
    u32 height = 900;
};

[[nodiscard]] Expected<IdeOptions> parseIdeOptions(std::span<const std::string_view> args);
[[nodiscard]] std::string ideUsage();

} // namespace sbx::ide
