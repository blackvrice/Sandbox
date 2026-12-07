#include "apps/client/SessionFormat.hpp"

#include <format>
#include <utility>

#include "core/simulation/SimConstants.hpp"

namespace sbx::client {
namespace {

// 틱 → 올림한 초 (카운트다운)
u64 ceilSeconds(u64 ticks) {
    return (ticks + sim::kTickRate - 1) / sim::kTickRate;
}

} // namespace

std::string gameClock(u64 ticks) {
    const u64 s = ticks / sim::kTickRate;
    return std::format("{}:{:02}", s / 60, s % 60);
}

std::string gameStateLine(const GameInfo& info) {
    const u64 elapsed = info.tick >= info.stateTick ? info.tick - info.stateTick : 0;
    switch (info.state) {
    case 0:
        return "Lobby — 시작을 기다립니다";
    case 1:
        return std::format("Starting — {} 초",
                           ceilSeconds(info.countdownTicks > elapsed ? info.countdownTicks - elapsed : 0));
    case 2:
        return std::format("Running — {}", gameClock(elapsed));
    case 3: {
        const char* result = info.result == 1   ? "승리"
                             : info.result == 2 ? "패배"
                             : info.result == 3 ? "무승부"
                                                : "중단";
        return info.team.empty() ? std::format("Finished — {}", result)
                                 : std::format("Finished — {} ({})", result, info.team);
    }
    default:
        return std::format("상태 {}", info.state);
    }
}

std::vector<ScoreRow> scoreRows(const comp::GameScore& score, const content::GameMode* mode) {
    std::vector<ScoreRow> rows;
    if (mode == nullptr || mode->teams.empty()) {
        rows.push_back(ScoreRow{"점수", score.points[0]});
        return rows;
    }
    for (usize i = 0; i < mode->teams.size() && i + 1 < comp::kScoreSlots; ++i) {
        rows.push_back(ScoreRow{mode->teams[i].name, score.points[i + 1]});
    }
    if (score.points[0] != 0) {
        rows.push_back(ScoreRow{"공용", score.points[0]}); // 팀 태그가 없는 개체가 얻은 점수
    }
    return rows;
}

std::string scoreLine(const GameInfo& info) {
    std::string line;
    for (const ScoreRow& r : info.scores) {
        line += std::format("{}{} {}", line.empty() ? "" : " · ", r.name, r.points);
    }
    return line;
}

ScriptProfileRow scriptProfileRow(std::string id, u64 calls, u64 fuel, u64 nanos, f64 seconds, u64 maxNanos,
                                  u64 maxFuel, u64 traps, u64 budget, u64 cut, bool disabled) {
    ScriptProfileRow r;
    r.id = std::move(id);
    const f64 ms = static_cast<f64>(nanos) / 1e6;
    if (seconds > 0) {
        r.callsPerSecond = static_cast<f64>(calls) / seconds;
        r.msPerSecond = ms / seconds;
    }
    if (calls > 0) {
        r.fuelPerCall = static_cast<f64>(fuel) / static_cast<f64>(calls);
        r.msPerCall = ms / static_cast<f64>(calls);
    }
    r.maxMs = static_cast<f64>(maxNanos) / 1e6;
    r.maxFuel = maxFuel;
    r.traps = traps;
    r.budget = budget;
    r.cut = cut;
    r.disabled = disabled;
    return r;
}

} // namespace sbx::client
