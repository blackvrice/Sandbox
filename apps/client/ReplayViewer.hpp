#pragma once
// 리플레이 뷰어 (v0.8 M5-T1 · T2 — docs/20-CREATOR-ALPHA.md 4장, APP-C-02 조각 1 — Studio 앱에서 꺼냄, ADR-0262). 게임 런타임: UI · 창 ·
// 제작 코드를 모른다. 게임 앱 (GameApp) 이 프레임마다 받은 WorldOp 결과와 함께 부른다 — Player · Studio 가 같은 길.
//
//   InWorld 가 되면  WorldOp Play <이름> (재생 요청)
//   수락              재생 중 — --replay-seek 이면 끝 바로 앞 → 그 call (뒤로 — 시작 세이브에서 다시) → 끝 으로 탐색 (걸린 시간은 로그)
//   끝 · 거절 · 오류  한 번만 끝 (수락 = 기록과 같다) — 탐색 실패도 끝 (실패)
//
// 상태 전이 요청이 걸려 있는 프레임에는 아무것도 하지 않는다 (그 프레임의 결과는 버린다 — 나누기 전과 같다).

#include <optional>
#include <span>
#include <string>
#include <utility>

#include "apps/client/WorldSession.hpp"
#include "foundation/types/Types.hpp"

namespace sbx::client {

struct ReplayPlan {
    std::string name;          // 비면 뷰어가 아니다
    std::optional<u64> seek;   // --replay-seek <call>
};

class ReplayViewer {
public:
    ReplayViewer() = default;
    explicit ReplayViewer(ReplayPlan plan) : m_plan(std::move(plan)) {}

    // 한 프레임. 끝났으면 (처음 한 번만) 성공 여부 — 앱이 quitAtEnd 면 끝낸다 (실패 = 종료 코드 1)
    [[nodiscard]] std::optional<bool> frame(IWorldSession& world, bool inWorld, bool transitionPending,
                                            std::span<const WorldOpOutcome> outcomes);

    [[nodiscard]] bool active() const noexcept { return !m_plan.name.empty(); }
    [[nodiscard]] bool finished() const noexcept { return m_stage == Stage::Done; }

private:
    enum class Stage : u8 { Idle, Requested, Playing, Done };

    ReplayPlan m_plan;
    Stage m_stage = Stage::Idle;
    u8 m_seekStep = 0; // 0 아직 · 1 끝 앞 · 2 그 call · 3 끝
    u64 m_calls = 0;   // 재생 중인 리플레이의 call 수 (서버 통계에서)
};

} // namespace sbx::client
