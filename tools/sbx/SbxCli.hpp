#pragma once
// sbx 명령 실행 (APP-E-03, ADR-0245) — sbx 실행 파일과 sandbox (플랫폼 명령줄) 가 같은 구현을 쓴다 (정적 라이브러리 GenesyraCliCore).
// args = 프로그램 이름을 뺀 인자 (UTF-8). program = 오류 줄 앞 이름 ("sbx: …" · "sandbox: …"). 돌려주는 것 = 종료 코드 (SbxOptions.hpp)

#include <span>
#include <string_view>

namespace sbx::tool {

[[nodiscard]] int runSbxCli(std::span<const std::string_view> args, std::string_view program = "sbx");

} // namespace sbx::tool
