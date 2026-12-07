#pragma once
// 클라이언트 스크립트의 표시 (v0.3 M5-T3, docs/19-SANDBOXSCRIPT.md 21장, ADR-0067) — 게임 화면 (APP-B-02 조각 5: 게임 앱 층
// GenesyraClientGame, ADR-0257 — 프로파일 패널 (Studio 디버그 UI) 과 나눴다). ctx.label 의 글자를 개체의 그린 자리 위에 (ImGui 배경
// 그리기 목록 — 패널 아래), onRender 의 drawText 를 월드 자리에, ctx.print 의 줄을 "스크립트" 칸에. 패널을 숨겨도 그린다 (칸은 줄이
// 있을 때만). ImGui:: 호출만 한다.

#include "apps/client/WorldSession.hpp"
#include "render/renderer/Camera2D.hpp"

namespace sbx::client {

void drawScriptOverlay(const ScriptOverlayInfo& info, const render::Camera2D& camera);

} // namespace sbx::client
