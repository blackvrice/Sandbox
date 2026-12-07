#pragma once
// 옮긴 자리: apps/shell/GraphicsUiImGuiBridge.hpp (GenesyraAppShell — 클라이언트 · GenesyraIDE 가 같이 쓰는 앱 셸, ADR-0217). 클라이언트 코드 · 시험은 예전
// 이름 (sbx::client::…) 그대로 — 이 헤더가 이름만 넘긴다.

#include "apps/shell/GraphicsUiImGuiBridge.hpp"

namespace sbx::client {

namespace gui = graphics_ui::core; // 옮기기 전 헤더가 이 이름을 두었다 (클라이언트 · 시험이 쓴다)
using namespace appshell; // 앱 셸의 이름 전부 (함수 · 상수 포함)

} // namespace sbx::client
