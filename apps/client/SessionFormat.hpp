#pragma once
// 월드 세션 정보의 글자 · 줄 (APP-B-01, ADR-0248): 게임 진행 한 줄 · 점수 줄 · 스크립트 프로파일 한 줄. UI 기술과 무관 — 게임 세션
// (NetworkSession — 점수 · 프로파일 줄을 만든다) 과 패널 (ui/GamePanel · ScriptPanel — ImGui) · 제목 줄이 같이 쓴다.

#include <string>
#include <vector>

#include "apps/client/WorldSession.hpp"
#include "core/components/game/GameScore.hpp"
#include "core/content/ContentModel.hpp"

namespace sbx::client {

// 틱 → m:ss (경과 · 남은 시간)
[[nodiscard]] std::string gameClock(u64 ticks);
// 상태 한 줄 ("Lobby — 시작을 기다립니다" · "Starting — 3 초" · "Running — 1:05" · "Finished — 승리 (빨강)")
[[nodiscard]] std::string gameStateLine(const GameInfo& info);

// game.score → 표시 줄 (v0.2 M3-T2). mode 가 없거나 팀이 없으면 공용 칸 하나 ("점수")
[[nodiscard]] std::vector<ScoreRow> scoreRows(const comp::GameScore& score, const content::GameMode* mode);
// "점수 12" · "빨강 3 · 파랑 5" (scores 가 비면 빈 문자열)
[[nodiscard]] std::string scoreLine(const GameInfo& info);

// 스크립트 프로파일 (v0.3 M5-T4): 창의 누적 차이 → 한 줄 (seconds ≤ 0 이면 초당 값은 0)
[[nodiscard]] ScriptProfileRow scriptProfileRow(std::string id, u64 calls, u64 fuel, u64 nanos, f64 seconds,
                                                u64 maxNanos, u64 maxFuel, u64 traps, u64 budget, u64 cut,
                                                bool disabled);

} // namespace sbx::client
