#pragma once
// 기본 키 바인딩 (settings/input.json 형식, docs/07-PLATFORM.md 5장).
// 실행 파일에 넣어 두어 경로 문제가 없다. 사용자 파일(--input)은 이 위에 액션 단위로 덮어쓴다 (ActionMap::merge).
// [계획] 사용자 설정 경로 platformPaths()/settings/input.json 자동 로드 — Phase 8.

#include <string>
#include <string_view>
#include <vector>

#include "platform/common/ActionMap.hpp"

namespace sbx::client {

[[nodiscard]] std::string_view defaultInputJson() noexcept;

// 지운 액션 (Phase 6 의 debug.* — ADR-0216) 을 사용자 바인딩에서 뺀다 (debug.escape 는 그 바인딩을 app.cancel 로 옮긴다). 뺀 이름
// (없으면 빈 목록). 사용자 파일은 고치지 않는다 —
// 다음에 "키" 창이 저장하면 (overridesFrom) 빠진다
std::vector<std::string> migrateLegacyBindings(platform::ActionMap& actions);

} // namespace sbx::client
