// BehaviorSystem (Stage 7). docs/03-SIMULATION.md 5장, docs/11-CONTENT-SCHEMA.md 4장.
//
// 엔티티마다 (자기 컴포넌트에만 쓴다 → 순회 순서와 무관)
//   0. pendingAction = 0. 아직 시작 전이면 initial 로 들어간다 (onEnter).
//   1. 전이: (priority 내림, 정의 순) 으로 정렬된 전이 중 from 이 지금 상태이거나 "*" 이고 to 가 지금 상태가 아닌
//      첫 참인 것 하나 → onExit → 상태 바꿈 · enteredTick = tick → onEnter.
//      ("*" → 지금 상태 자신으로의 전이는 건너뛴다 — 매 틱 다시 들어가 stateTime 이 0 으로 돌아가지 않게.)
//   2. 지금 상태의 onTick 노드를 순서대로.
//
// 0 · 1 (시작 · 전이 고르기 · onExit → onEnter 순서) 은 Cognoryta StateMachine 이 한다 (ADR-0299):
//   그래프 구조 → StateMachineDefinition (TransitionOrder::Unified — 위 순서 그대로, 틱당 전이 1, guard 는 아래 eval).
//   상태 (state · enteredTick) 는 여전히 ai.behavior 에 있고, 매 틱 그 값으로 실행기를 restore 한 뒤 tick 한다 —
//   세이브 · 해시 · 복제되는 값은 바뀌지 않는다. 조건 · 행동 노드 · 난수 · 이동 목표는 이 파일에 남는다.
// 난수는 엔티티당 틱마다 스트림 하나(Behavior, saveId)를 열어 노드 평가 순서대로 꺼낸다.
//
// 이동 목표 (setMoveGoal)
//   core.movement.goal 을 바꾸고, ai.path 가 있으면:
//   - 진행 중인 요청·경로의 목표와 1 이내면 그대로 둔다 (움직이는 대상을 쫓을 때 매 틱 다시 요청하지 않게)
//   - 지금 위치에서 목표까지 직선이 막히지 않으면 경로 없이 곧장 (state None)
//   - 막혔으면 Pending → Stage 8 이 Job 을 제출한다

#include <cmath>
#include <string>
#include <vector>

#include <cognoryta/statemachine/StateMachine.hpp>

#include "core/components/ai/Ai.hpp"
#include "core/components/core/Identity.hpp"
#include "core/components/core/Movement.hpp"
#include "core/components/core/Transform.hpp"
#include "core/components/life/Life.hpp"
#include "core/path/PathGrid.hpp"
#include "core/systems/AiCommon.hpp"
#include "core/systems/AiSystems.hpp"
#include "foundation/job/JobSystem.hpp"

namespace sbx::sys {
namespace {

using content::ActionNode;
using content::Condition;

constexpr f32 kRepathDistance = 1.0f; // 목표가 이만큼 움직여야 경로를 다시 요청한다
constexpr u32 kWanderTries = 8;

class Evaluator {
public:
    Evaluator(sim::SystemContext& ctx, ecs::EntityId e, SaveId self, const content::BehaviorGraph& g, Vec2 position)
        : m_ctx(ctx), m_e(e), m_g(g), m_pos(position), m_sensor(ctx.reg.tryRead<comp::Sensor>(e)),
          m_rng(ctx.random.stream(rnd::Purpose::Behavior, self)) {}

    void run(cognoryta::StateMachine& fsm) {
        comp::Behavior& b = m_ctx.reg.write<comp::Behavior>(m_e);
        m_b = &b;
        b.pendingAction = 0;
        // ai.behavior 의 값으로 실행기를 맞춘다. 시작 전 (또는 그래프가 바뀌어 범위 밖) 이면 tick 이 initial 로 들어간다.
        const bool started = b.state != comp::kBehaviorNotStarted && b.state < m_g.states.size();
        cognoryta::StateMachineSnapshot snap;
        snap.definition = fsm.definition().name();
        snap.state = started ? b.state : 0u;
        snap.status = cognoryta::Status::Running;
        snap.started = started;
        (void)fsm.restore(snap, cognoryta::Duration{0}); // 정의 · 범위는 위에서 맞췄다 — 실패하지 않는다
        cognoryta::TickContext tc;
        tc.userData = this;
        fsm.tick(tc); // 시작 (onEnter) → 전이 하나 (guard · onExit · onEnter) — 아래 훅이 ai.behavior 에 쓴다
        runActions(b, m_g.states[b.state].onTick);
    }

    // --- Cognoryta 훅 (FsmCache 가 정의에 건다) ---
    static Evaluator& of(const cognoryta::TickContext& tc) noexcept { return *static_cast<Evaluator*>(tc.userData); }

    void enterHook(u16 state) {
        m_b->state = state;
        m_b->enteredTick = m_ctx.tick;
        runActions(*m_b, m_g.states[state].onEnter);
    }

    void exitHook() { runActions(*m_b, m_g.states[m_b->state].onExit); }

    // 전이 i 의 guard. 지금 상태로 가는 전이는 조건을 평가하지 않고 거짓 (난수를 꺼내지 않는다 — 옛 순서와 같다).
    [[nodiscard]] bool guard(u32 i) {
        const content::Transition& t = m_g.transitions[i];
        return t.to != m_b->state && eval(*m_b, t.when);
    }

private:

    [[nodiscard]] const comp::SensedSlot* slot(u8 query) const noexcept {
        if (m_sensor == nullptr || query >= m_g.queries.size() || m_sensor->sensed[query].count == 0) {
            return nullptr;
        }
        return &m_sensor->sensed[query];
    }

    [[nodiscard]] bool eval(const comp::Behavior& b, const Condition& c) {
        using K = Condition::Kind;
        switch (c.kind) {
        case K::True:
            return true;
        case K::EnergyBelow:
        case K::EnergyAbove: {
            const comp::Energy* en = m_ctx.reg.tryRead<comp::Energy>(m_e);
            if (en == nullptr) {
                return false;
            }
            return c.kind == K::EnergyBelow ? en->value < c.value : en->value > c.value;
        }
        case K::HealthBelow: {
            const comp::Health* h = m_ctx.reg.tryRead<comp::Health>(m_e);
            return h != nullptr && h->value < c.value;
        }
        case K::Sensed:
            return slot(c.query) != nullptr;
        case K::TargetValid:
            return ai::resolveSave(m_ctx, b.target).valid();
        case K::TargetInRange: {
            const ecs::EntityId t = ai::resolveSave(m_ctx, b.target);
            if (!t.valid()) {
                return false;
            }
            const comp::Transform* tt = m_ctx.reg.tryRead<comp::Transform>(t);
            const f64 r = c.value;
            return tt != nullptr && static_cast<f64>((tt->position - m_pos).lengthSquared()) <= r * r;
        }
        case K::StateTime: {
            const f64 seconds = static_cast<f64>(m_ctx.tick - b.enteredTick) / static_cast<f64>(sim::kTickRate);
            return content::compare(seconds, c.op, c.value);
        }
        case K::Random:
            return static_cast<f64>(m_rng.unitF32()) < c.value;
        case K::And:
            for (const Condition& child : c.children) {
                if (!eval(b, child)) {
                    return false;
                }
            }
            return true;
        case K::Or:
            for (const Condition& child : c.children) {
                if (eval(b, child)) {
                    return true;
                }
            }
            return false;
        case K::Not:
            return !c.children.empty() && !eval(b, c.children.front());
        }
        return false;
    }

    void runActions(comp::Behavior& b, const std::vector<ActionNode>& actions) {
        for (const ActionNode& a : actions) {
            runAction(b, a);
        }
    }

    void runAction(comp::Behavior& b, const ActionNode& a) {
        using K = ActionNode::Kind;
        switch (a.kind) {
        case K::Seek: {
            const comp::SensedSlot* s = slot(a.query);
            if (s == nullptr) {
                b.target = kInvalidSaveId; // 보이지 않으면 대상을 놓는다
                stop();
                return;
            }
            b.target = s->nearestSaveId;
            if (const comp::Transform* tt = m_ctx.reg.tryRead<comp::Transform>(s->nearest)) {
                setMoveGoal(tt->position);
            }
            return;
        }
        case K::Flee: {
            const comp::SensedSlot* s = slot(a.query);
            if (s == nullptr) {
                return;
            }
            const comp::Transform* tt = m_ctx.reg.tryRead<comp::Transform>(s->nearest);
            if (tt == nullptr) {
                return;
            }
            Vec2 away = m_pos - tt->position;
            const f32 l2 = away.lengthSquared();
            away = l2 > 1.0e-12f ? away / std::sqrt(l2) : Vec2{1.f, 0.f};
            // 목표가 물·바위 위면 닿을 수 없는 목표로 A* 가 확장 상한까지 헤맨다 → 거리를 줄여 가며 통행 가능한 점을
            // 고른다
            for (const f32 k : {1.f, 0.75f, 0.5f, 0.25f}) {
                const Vec2 goal = m_ctx.grid.clampPoint(m_pos + away * (a.distance * k));
                if (ai::passable(m_ctx.grid, path::tileOf(goal))) {
                    setMoveGoal(goal);
                    return;
                }
            }
            return;
        }
        case K::Wander: {
            const auto interval =
                static_cast<u64>(std::max(1.0, std::floor(static_cast<f64>(a.interval) * sim::kTickRate + 0.5)));
            if ((m_ctx.tick - b.enteredTick) % interval != 0) {
                return;
            }
            for (u32 i = 0; i < kWanderTries; ++i) {
                const Vec2 off{m_rng.rangeF32(-1.f, 1.f), m_rng.rangeF32(-1.f, 1.f)};
                if (off.lengthSquared() > 1.f) {
                    continue;
                }
                const Vec2 goal = m_ctx.grid.clampPoint(m_pos + off * a.radius);
                if (ai::passable(m_ctx.grid, path::tileOf(goal))) {
                    setMoveGoal(goal);
                    return;
                }
            }
            return;
        }
        case K::Interact:
            b.pendingAction = a.actionId;
            stop();
            return;
        case K::Idle:
            stop();
            return;
        case K::SetBlackboard:
            b.blackboard[a.slot] = static_cast<f32>(a.value);
            return;
        }
    }

    void stop() {
        if (comp::Movement* mv = m_ctx.reg.tryWrite<comp::Movement>(m_e); mv != nullptr && mv->hasGoal) {
            mv->hasGoal = false;
        }
        if (comp::Path* p = m_ctx.reg.tryWrite<comp::Path>(m_e);
            p != nullptr && (p->state != comp::PathState::None || !p->waypoints.empty())) {
            p->state = comp::PathState::None;
            p->waypoints.clear();
            p->cursor = 0;
            p->partial = false;
        }
    }

    void setMoveGoal(Vec2 goal) {
        comp::Movement* mv = m_ctx.reg.tryWrite<comp::Movement>(m_e);
        if (mv == nullptr) {
            return;
        }
        mv->goal = goal;
        mv->hasGoal = true;
        comp::Path* p = m_ctx.reg.tryWrite<comp::Path>(m_e);
        if (p == nullptr) {
            return;
        }
        const bool near = (p->goal - goal).lengthSquared() <= kRepathDistance * kRepathDistance;
        const bool active = p->state == comp::PathState::Pending || p->state == comp::PathState::Submitted ||
                            p->state == comp::PathState::Following;
        if (near && (active || p->state == comp::PathState::Failed)) {
            return; // 진행 중인 경로를 그대로 쓴다 (실패한 목표를 매 틱 다시 요청하지도 않는다)
        }
        const auto open = [this](Vec2i t) { return ai::passable(m_ctx.grid, t); };
        p->goal = goal;
        if (path::tileLineClear(m_pos, goal, open)) {
            p->state = comp::PathState::None;
            p->waypoints.clear();
            p->cursor = 0;
            p->partial = false;
        } else {
            p->state = comp::PathState::Pending; // 새 결과가 올 때까지 옛 경유점을 계속 따라간다
        }
    }

    sim::SystemContext& m_ctx;
    ecs::EntityId m_e;
    const content::BehaviorGraph& m_g;
    Vec2 m_pos;
    const comp::Sensor* m_sensor;
    rnd::CounterRng m_rng;
    comp::Behavior* m_b = nullptr;
};

// 그래프 구조의 지문 — 상태 수 · initial · 전이 (from · to · priority · order). 조건 · 행동 노드는 훅이 매번 그래프에서 읽으므로
// 지문이 같으면 같은 정의를 다시 쓴다 (콘텐츠 다시 읽기 뒤에도).
[[nodiscard]] u64 fingerprint(const content::BehaviorGraph& g) noexcept {
    u64 h = 14695981039346656037ull;
    const auto mix = [&h](u64 v) {
        for (int k = 0; k < 8; ++k) {
            h ^= (v >> (k * 8)) & 0xFFu;
            h *= 1099511628211ull;
        }
    };
    mix(g.states.size());
    mix(g.initial);
    for (const content::Transition& t : g.transitions) {
        mix(t.from);
        mix(t.to);
        mix(static_cast<u64>(static_cast<u32>(t.priority)));
        mix(t.order);
    }
    return h;
}

[[nodiscard]] cognoryta::Name stateName(usize i) {
    const std::string text = "s" + std::to_string(i);
    return cognoryta::Name(std::string_view(text));
}

// BehaviorGraph → Cognoryta 정의. 전이는 그래프 순서 (priority 내림, order 오름) 그대로 선언하고 Unified 로 고르게 해
// 옛 선택 규칙과 같게 한다. 틱당 전이 1. 실패 (잘못된 상태 번호) 면 nullptr — 그 그래프의 엔티티는 생각하지 않는다.
[[nodiscard]] std::shared_ptr<const cognoryta::StateMachineDefinition> compile(const content::BehaviorGraph& g) {
    namespace co = cognoryta;
    if (g.states.empty() || g.initial >= g.states.size()) {
        return nullptr;
    }
    co::StateMachineBuilder b(co::Name(std::string_view(g.id)));
    for (usize i = 0; i < g.states.size(); ++i) {
        const auto idx = static_cast<u16>(i);
        b.state({.id = stateName(i),
                 .onEnter = [idx](co::TickContext& tc) { Evaluator::of(tc).enterHook(idx); },
                 .onExit = [](co::TickContext& tc) { Evaluator::of(tc).exitHook(); }});
    }
    b.initial(stateName(g.initial)).maxTransitionsPerTick(1).transitionOrder(co::TransitionOrder::Unified);
    for (usize i = 0; i < g.transitions.size(); ++i) {
        const content::Transition& t = g.transitions[i];
        if ((t.from != content::kAnyState && t.from >= g.states.size()) || t.to >= g.states.size()) {
            return nullptr;
        }
        const auto ti = static_cast<u32>(i);
        b.onCondition(t.from == content::kAnyState ? co::Name{} : stateName(t.from), stateName(t.to),
                      co::Condition::custom(co::Name(std::string_view("when")),
                                            [ti](const co::TickContext& tc) { return Evaluator::of(tc).guard(ti); }),
                      t.priority);
    }
    auto def = b.build();
    if (!def) {
        return nullptr;
    }
    return def.value();
}

} // namespace

struct BehaviorSystem::FsmCache {
    struct Compiled {
        u64 fingerprint = 0;
        std::shared_ptr<const cognoryta::StateMachineDefinition> def;
    };
    std::vector<Compiled> graphs;                                // ContentDatabase::behaviors() 인덱스마다
    std::vector<std::unique_ptr<cognoryta::StateMachine>> slots; // 이번 틱 작업 번호마다 (Worker 끼리 겹치지 않는다)

    const cognoryta::StateMachineDefinition* definition(const content::ContentDatabase& db,
                                                         const content::BehaviorGraph& g) {
        const auto index = static_cast<usize>(&g - db.behaviors().data());
        if (graphs.size() <= index) {
            graphs.resize(index + 1);
        }
        Compiled& c = graphs[index];
        const u64 fp = fingerprint(g);
        if (!c.def || c.fingerprint != fp) {
            c.def = compile(g);
            c.fingerprint = fp;
        }
        return c.def.get();
    }
};

BehaviorSystem::BehaviorSystem() : m_fsm(std::make_unique<FsmCache>()) {}
BehaviorSystem::~BehaviorSystem() = default;

// (15A) 평가는 Worker 와 나눈다 (04 7장 "System 내 병렬: dense 범위 분할"). 엔티티마다
//   쓰기 = 자기 컴포넌트(Behavior · Movement · Path)만 — 풀의 원소 칸(값 · changed 틱)이라 서로 겹치지 않는다
//   읽기 = 자기 컴포넌트 + 다른 엔티티의 Transform(이 System 이 쓰지 않는다) · saveId 표 · 지형 · 콘텐츠 (불변)
//   난수 = (틱, Behavior, saveId) 스트림 — 엔티티마다 따로
// 그래서 순서 · Worker 수와 무관하다 (D5). 구조 변경 · 이벤트 · ECB 를 쓰는 행동이 생기면 다시 나눠야 한다.
// 그래프 찾기(graphOf — Behavior 의 캐시 칸을 고친다)는 먼저 호출 스레드에서.
ecs::AccessSet BehaviorSystem::access() const {
    return ecs::AccessSet::declare()
        .read<comp::Persistence, comp::Transform, comp::Energy, comp::Health, comp::Sensor>()
        .write<comp::Behavior, comp::Movement, comp::Path>();
}

void BehaviorSystem::run(sim::SystemContext& ctx) {
    struct Job {
        ecs::EntityId entity;
        SaveId saveId;
        const content::BehaviorGraph* graph;
        const cognoryta::StateMachineDefinition* def;
        Vec2 position;
    };
    std::vector<Job> jobs;
    FsmCache& cache = *m_fsm;
    for (auto [e, beh, id, tr] :
         ctx.reg.view<ecs::Read<comp::Behavior>, ecs::Read<comp::Persistence>, ecs::Read<comp::Transform>>()) {
        const content::BehaviorGraph* g = ai::graphOf(ctx.content, beh);
        if (g == nullptr || g->states.empty()) {
            continue;
        }
        const cognoryta::StateMachineDefinition* def = cache.definition(ctx.content, *g);
        if (def == nullptr) {
            continue;
        }
        jobs.push_back(Job{e, id.saveId, g, def, tr.position});
    }
    // 실행기는 작업 번호마다 하나 — 정의가 같으면 다시 쓴다 (틱마다 할당하지 않는다). 상태는 run 이 restore 한다.
    if (cache.slots.size() < jobs.size()) {
        cache.slots.resize(jobs.size());
    }
    for (usize i = 0; i < jobs.size(); ++i) {
        auto& slot = cache.slots[i];
        if (!slot || &slot->definition() != jobs[i].def) {
            const auto& c = cache.graphs[static_cast<usize>(jobs[i].graph - ctx.content.behaviors().data())];
            slot = std::make_unique<cognoryta::StateMachine>(c.def);
        }
    }
    parallelFor(ctx.jobs, jobs.size(), 128, [&](usize begin, usize end) {
        for (usize i = begin; i < end; ++i) {
            Evaluator(ctx, jobs[i].entity, jobs[i].saveId, *jobs[i].graph, jobs[i].position).run(*cache.slots[i]);
        }
    });
}

} // namespace sbx::sys
