#include "apps/client/ReplayViewer.hpp"

#include <algorithm>

#include "foundation/log/Log.hpp"

namespace sbx::client {

std::optional<bool> ReplayViewer::frame(IWorldSession& world, bool inWorld, bool transitionPending,
                                        std::span<const WorldOpOutcome> outcomes) {
    if (m_plan.name.empty() || transitionPending) {
        return std::nullopt;
    }
    if (m_stage == Stage::Idle && inWorld) {
        world.worldOp(WorldOp::Play, m_plan.name);
        m_stage = Stage::Requested;
        log::info("client", "리플레이 '{}' 를 재생한다", m_plan.name);
        return std::nullopt;
    }
    // --replay-seek (v0.8 M5-T2): 재생이 시작되고 전체 call 수를 알면 끝 바로 앞 → 그 call → 끝
    if (m_stage == Stage::Playing && m_plan.seek && m_seekStep == 0) {
        if (const auto ops = world.worldOps(); ops && ops->mode == 2 && ops->replayCalls > 1) {
            m_calls = ops->replayCalls;
            world.worldOp(WorldOp::Seek, m_plan.name, m_calls - 1);
            m_seekStep = 1;
        }
    }
    std::optional<bool> ended;
    for (const WorldOpOutcome& o : outcomes) {
        if (o.op == WorldOp::Seek && o.name == m_plan.name && m_stage == Stage::Playing) {
            if (!o.accepted) {
                log::error("client", "리플레이 탐색 실패: {}", o.detail);
                m_stage = Stage::Done;
                ended = false;
                continue;
            }
            log::info("client", "리플레이 탐색: {}", o.detail);
            if (m_seekStep == 1) {
                world.worldOp(WorldOp::Seek, m_plan.name, std::min(*m_plan.seek, m_calls));
                m_seekStep = 2;
            } else if (m_seekStep == 2) {
                world.worldOp(WorldOp::Seek, m_plan.name, m_calls); // 끝 — 재생 끝 결과가 온다
                m_seekStep = 3;
            }
            continue;
        }
        if (o.op != WorldOp::Play || o.name != m_plan.name || m_stage == Stage::Done) {
            continue;
        }
        if (m_stage == Stage::Requested && o.accepted) { // 시작
            m_stage = Stage::Playing;
            continue;
        }
        // 시작 거절 · 재생 오류 · 끝 (수락 = 기록과 같다)
        m_stage = Stage::Done;
        if (o.accepted) {
            log::info("client", "리플레이 끝: {} — {}", o.name, o.detail);
        } else {
            log::error("client", "리플레이 실패: {} — {}", o.name, o.detail);
        }
        ended = o.accepted;
    }
    return ended;
}

} // namespace sbx::client
