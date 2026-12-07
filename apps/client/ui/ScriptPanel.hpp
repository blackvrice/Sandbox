#pragma once
// "스크립트 프로파일" 패널 (v0.3 M5-T4, 19 22장, ADR-0068): 서버 · 클라이언트 스크립트 시스템의 표 — 호출/초 · 연료/호출 ·
// ms/초 · ms/호출 · 최대 ms · 최대 연료 · 트랩 · 예산 · 건너뜀 · 꺼짐. 패널이 보일 때만. Studio 디버그 UI — 개체 위 글자 · 스크립트 줄
// (게임 화면) 은 ui/ScriptOverlay (게임 앱 층, ADR-0257).

#include <string>

#include "apps/client/SessionFormat.hpp" // scriptProfileRow (UI 와 무관 — 런타임)
#include "apps/client/WorldSession.hpp"

namespace sbx::client {

void drawScriptProfilePanel(const ScriptProfileInfo& info);

} // namespace sbx::client
