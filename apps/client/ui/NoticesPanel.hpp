#pragma once
// "알림" 창 (v0.5 M1-T3 — 안전 모드 · 깨진 설정 · 새 버전). 게임 층 (APP-C-02 — DebugPanels 에서 옮김, ADR-0262): Player · Studio 가
// 같이 그린다. F1 로 패널을 숨겨도 보인다. 닫으면 open = false. ImGui:: 호출만 한다.

#include <span>
#include <string>

namespace sbx::client {

void drawNotices(std::span<const std::string> notices, bool& open);

} // namespace sbx::client
