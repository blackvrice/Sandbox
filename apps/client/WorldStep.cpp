#include "apps/client/WorldStep.hpp"

#include <chrono>

#include "foundation/log/Log.hpp"

namespace sbx::client {

namespace {

using Clock = std::chrono::steady_clock; // 구간 시간 (계측만 — 시뮬레이션은 dt 를 받는다)

f64 seconds(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<f64>(b - a).count();
}

} // namespace

WorldStepResult stepWorld(IWorldSession& world, render::RenderWorld& out, const render::Camera2D& camera, f64 dt) {
    WorldStepResult r;
    world.setView(camera.visibleRect()); // 관심 영역 (Phase 11)
    const auto t0 = Clock::now();
    world.update(dt);
    // client 스크립트의 소리 이벤트 (v0.5 M2-T6) — 세기만 한다 (실제 출력 · sounds.json 은 v0.6, ADR-0095)
    for (const std::string& id : world.takeScriptSounds()) {
        ++r.scriptSounds;
        log::debug("client", "스크립트 소리 이벤트 '{}'", id);
    }
    const auto t1 = Clock::now();
    out.reset();
    world.extract(out);
    const auto t2 = Clock::now();
    r.worldS = seconds(t0, t1);
    r.extractS = seconds(t1, t2);
    return r;
}

std::optional<std::string> advanceSession(AppStateMachine& states, const IWorldSession& world) {
    if (states.pending()) {
        return std::nullopt;
    }
    std::optional<std::string> failed;
    if (states.state() == AppState::Connecting || states.state() == AppState::InWorld) {
        if (auto failure = world.failure()) {
            failed = std::move(failure);
            (void)states.request(AppState::Shutdown);
        }
    }
    if (!states.pending() && states.state() == AppState::MainMenu) {
        (void)states.request(AppState::Connecting);
    } else if (!states.pending() && states.state() == AppState::Connecting && world.ready()) {
        (void)states.request(AppState::InWorld);
    }
    return failed;
}

} // namespace sbx::client
