#include "core/simulation/SimulationWorld.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <set>
#include <tuple>
#include <utility>

#include <dynamoryta/dynamics/VelocityCommand2D.hpp>

#include "core/command/CommandJson.hpp"
#include "core/components/ai/Ai.hpp"
#include "core/components/core/Identity.hpp"
#include "core/components/core/Tags.hpp"
#include "core/components/core/Transform.hpp"
#include "core/components/core/Velocity.hpp"
#include "core/components/game/GameOwner.hpp"
#include "core/components/game/ScriptState.hpp"
#include "core/components/game/ScriptTimer.hpp"
#include "core/components/game/SpawnPoint.hpp"
#include "core/content/ContentLoader.hpp"
#include "core/content/PrefabDiff.hpp"
#include "core/content/ScriptPrograms.hpp"
#include "core/game/GameRules.hpp"
#include "core/replay/WorldHash.hpp"
#include "core/script/ScriptSystemAdapter.hpp"
#include "foundation/log/Log.hpp"

namespace sbx::sim {
namespace {

using cmd::CommandPayload;
using ecs::Json;

bool isFinite(Vec2 v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y);
}

// 정체성 · 게임 세션 컴포넌트는 엔진만 붙이고 뗀다
bool isProtected(ecs::StableId id) noexcept {
    return id == ecs::stableIdOf<comp::Persistence> || id == ecs::stableIdOf<comp::NetIdentity> ||
           id == ecs::stableIdOf<comp::GameSession> || // 게임 진행 상태 — 시작 · 재시작 명령만 (M2-T3)
           id == ecs::stableIdOf<comp::GameScore> ||   // 점수 — 효과 score.add · 시작만 (M3-T2)
           id == ecs::stableIdOf<comp::ScriptState> || // 월드 상태 개체의 표시 — 엔진만 (RT-06-10)
           id == ecs::stableIdOf<comp::ScriptTimer>; // 스크립트 타이머 — ctx.after · every · cancelTimer 만 (RT-06-10)
}

std::string hexId(ecs::StableId id) {
    return std::format("0x{:016x}", id);
}

world::WorldGrid makeGrid(const WorldDesc& desc, const content::ContentDatabase& content) {
    const auto fill = content.findMaterial(desc.fillMaterial);
    SBX_VERIFY(fill.has_value(), "WorldDesc.fillMaterial 이 콘텐츠에 없다 (validateWorldDesc 를 먼저 부르십시오)");
    auto grid = world::WorldGrid::create(desc.bounds, content, *fill);
    SBX_VERIFY(grid.has_value(), "WorldDesc.bounds 가 잘못되었다 (validateWorldDesc 를 먼저 부르십시오)");
    return std::move(*grid);
}

// 브러시 → 타일 목록 (행 우선, 경계로 자름)
std::vector<Vec2i> brushTiles(const cmd::PaintTerrain& p, const world::WorldGrid& grid) {
    std::vector<Vec2i> out;
    const i64 r = p.radius;
    for (i64 dy = -r; dy <= r; ++dy) {
        for (i64 dx = -r; dx <= r; ++dx) {
            if (p.shape == cmd::BrushShape::Circle && dx * dx + dy * dy > r * r) {
                continue;
            }
            const i64 x = static_cast<i64>(p.center.x) + dx;
            const i64 y = static_cast<i64>(p.center.y) + dy;
            if (x < std::numeric_limits<i32>::min() || x > std::numeric_limits<i32>::max() ||
                y < std::numeric_limits<i32>::min() || y > std::numeric_limits<i32>::max()) {
                continue;
            }
            const Vec2i t{static_cast<i32>(x), static_cast<i32>(y)};
            if (grid.containsTile(t)) {
                out.push_back(t);
            }
        }
    }
    return out;
}

} // namespace

Expected<void> validateWorldDesc(const WorldDesc& desc, const content::ContentDatabase& content) {
    const auto fill = content.findMaterial(desc.fillMaterial);
    if (!fill) {
        return makeError(ErrorCode::NotFound, std::format("머티리얼 '{}' 가 콘텐츠에 없다", desc.fillMaterial));
    }
    if (auto g = world::WorldGrid::create(desc.bounds, content, *fill); !g) {
        return std::unexpected(g.error());
    }
    return {};
}

SimulationWorld::SimulationWorld(const ecs::ComponentCatalog& catalog, const content::ContentDatabase& content,
                                 const WorldDesc& desc)
    : m_catalog(content.worldCatalog(catalog)), m_baseContent(content), m_content(&content), m_desc(desc),
      m_grid(makeGrid(desc, content)), m_spatial(desc.bounds), m_random(desc.seed) {
    m_clock.reset(0, desc.startPaused);
    if (desc.registerDefaultSystems) {
        registerDefaultSystems(m_scheduler);
    }
    // 스크립트 시스템 (ADR-0062) — 오버레이를 적용한 콘텐츠도 같은 바이트코드를 나누므로 한 번만 만든다
    syncScriptSystems();
}

SimulationWorld::~SimulationWorld() = default;

void SimulationWorld::enqueue(cmd::SimCommand command) {
    m_commands.push(std::move(command));
}

void SimulationWorld::tick(ISystemProfiler* profiler) {
    // 이번 호출의 모드는 시작할 때 정한다 — 이번 틱에 적용되는 Pause/Step 은 다음 호출부터 효과가 있다.
    // 게임 세션이 Lobby · Finished 면 편집 단계 (Step 도 소비하지 않는다 — ADR-0045)
    const bool run = !game::gameHoldsSimulation(m_registry) && (!m_clock.paused() || m_clock.consumeStep());
    m_editStep = !run;

    // --- 0 BeginTick ---------------------------------------------------------
    assignPendingIdentities(); // 틱 밖에서 직접 만든 엔티티
    m_registry.clearTickLogs();
    m_createdCursor = 0;
    m_destroyedCursor = 0;
    m_events.clear();
    m_results.clear();
    m_scriptActions.clear();
    m_scriptSignals.clear();
    m_physics.clear();
    m_physicsThisTick = 0;
    m_contactPairs.clear();
    m_contactChanges.clear();
    m_clientEvents.clear();
    m_clientEventsDropped = 0;
    m_signalCounts.clear();
    m_intents.clear();
    if (run) {
        m_clock.advance();
    }
    const Tick now = m_clock.tick();
    m_changeStamp = std::max(m_changeStamp + 1, now);
    m_registry.setCurrentTick(m_changeStamp);
    m_random.setTick(now);
    m_triggerStats = {};
    if (run) {
        snapshotForTriggers(); // 명령 전 — 명령으로 옮기거나 지운 개체도 이번 틱의 영역 진입 · 죽음이다
    }

    // --- 2·3 ApplyCommands + Structural① --------------------------------------
    // 일시정지 편집 단계는 "다음 틱" 몫의 명령을 지금 적용한다 (서버는 항상 현재 틱 + 1 로 스탬프한다).
    const Tick target = run ? now : now + 1;
    for (const cmd::SimCommand& c : m_commands.takeUpTo(target)) {
        applyCommand(c);
    }

    // --- 4 UpdateSpatialIndex ------------------------------------------------
    m_spatial.rebuild(m_registry);

    m_lastRanSystems = run;
    if (!run) {
        return;
    }

    // --- 5~16 Systems, 17 Structural② ----------------------------------------
    const bool contacts = wantsContacts(); // 충돌 · 트리거 이벤트 구독이 있을 때만 쌍을 모은다 (RT-06-5)
    const SystemContext base{m_registry,
                             m_baseEcb,
                             m_spatial,
                             m_grid,
                             m_random,
                             m_events,
                             m_spawns,
                             *m_content,
                             m_catalog,
                             m_saves,
                             m_intents,
                             m_paths,
                             m_paths.jobSystem(),
                             now,
                             kFixedDt,
                             contacts ? &m_contactPairs : nullptr};
    // 8b PrePhysics (v0.11 RT-06-2, ADR-0148) — onPrePhysics 가 있는 콘텐츠만 (없으면 단계도 없다 — 골든 그대로)
    if (m_scriptSystems && m_scriptSystems->hasPrePhysics()) {
        m_scheduler.run(base, profiler, [this, now] {
            ensureScriptState(now); // ctx.state 를 읽는다 — 상태 개체는 16b 와 같이 (없을 때만 만든다)
            m_scriptSystems->runPrePhysics(*this, now);
            applyPhysicsCommands(); // 물리 명령 (v0.11 RT-06-3) — 8b 의 모든 호출 뒤 · Movement 앞
        });
    } else {
        m_scheduler.run(base, profiler);
    }

    // --- 16a 물리 이벤트 (v0.11 RT-06-5, ADR-0151) -----------------------------------------------------------
    // 구독이 없으면 쌍도 상태 (core.contacts) 도 없다 — 골든 그대로
    if (contacts) {
        updateContacts();
    }

    // --- 16b Scripts -----------------------------------------------------------
    // 스크립트 시스템의 onTick — Native System 이 쓴 값을 보고, 쓰기는 호출마다 바로 적용 (17b · 17c 가 같은 틱에
    // 본다). 구조 변경 (spawn · destroy · add · remove — v0.5 M2-T3) 은 Native ECB · Prefab 생성 다음에 넣은 차례로.
    // 시스템이 없는 콘텐츠는 없다 (골든 그대로)
    if (m_scriptSystems) {
        ensureScriptState(
            now); // defineState 가 있으면 상태 개체 · 상태 컴포넌트 (v0.10 RT-06-10 — 없으면 아무것도 안 한다)
        m_scriptSystems->run(*this, now);
    }
    m_scheduler.applyBuffers(m_registry, [this] { syncIdentityLogs(); });
    applySpawns();           // Prefab 생성 — ECB 다음, (parent saveId, 순서) 정렬
    applyScriptStructural(); // 스크립트 구조 변경 — 넣은 차례 (시스템 차례 · 호출 순)

    // --- 17b GameRules ---------------------------------------------------------
    // 이번 틱의 생성 · 파괴가 반영된 뒤 세션 전이 (세션이 없으면 아무것도 안 한다)
    (void)game::stepGameRules(m_registry, *m_content, now);

    // --- 17c Triggers ----------------------------------------------------------
    // 콘텐츠 Trigger — 세션이 Running 일 때만 (Starting → Running 이 된 틱도). 효과가 낸 이벤트는 같은 틱에 이어서,
    // 예산까지
    runTriggers(now);

    // --- 17d Script callbacks --------------------------------------------------------------------------------
    // 스크립트 onStart · onEvent · onStop — 그 틱의 죽음 · 생성 · 영역 · 점수 · 세션 전이가 다 끝난 뒤 (ADR-0063).
    // client 구독이 있으면 서버 콜백이 없어도 사실을 모아 복제 이벤트로 (읽기만 — ADR-0141)
    const bool serverCallbacks = m_scriptSystems && (m_scriptSystems->hasCallbacks() || hasScriptTimers());
    if (serverCallbacks || m_clientEventKinds != 0) {
        runScriptCallbacks(now);
        if (serverCallbacks) {
            applyScriptStructural(); // 콜백의 구조 변경 — 이 틱 끝에 (그 이벤트는 다음 틱의 콜백이 보지 않는다)
        }
    }
}

void SimulationWorld::queuePhysicsCommands(std::span<const PhysicsCommand> commands) {
    for (const PhysicsCommand& c : commands) {
        PhysicsCommand copy = c;
        const auto* p = m_registry.tryRead<comp::Persistence>(c.entity);
        copy.saveId = p != nullptr ? p->saveId : kInvalidSaveId;
        copy.seq = static_cast<u32>(m_physics.size());
        m_physics.push_back(copy);
        ++m_physicsThisTick;
    }
}

// (saveId, 넣은 차례) — 시스템 · 호출 차례와 무관하게 한 개체의 명령은 넣은 차례로 겹친다 (ADR-0149). 8b 안에는 구조
// 변경이 없어 개체 · 컴포넌트는 그대로지만, 없으면 건너뛴다
void SimulationWorld::applyPhysicsCommands() {
    if (m_physics.empty()) {
        return;
    }
    std::stable_sort(m_physics.begin(), m_physics.end(),
                     [](const PhysicsCommand& a, const PhysicsCommand& b) { return a.saveId < b.saveId; });
    for (const PhysicsCommand& c : m_physics) {
        if (!m_registry.alive(c.entity)) {
            continue;
        }
        if (c.kind == PhysicsCommand::Kind::Teleport) {
            if (m_registry.tryRead<comp::Transform>(c.entity) != nullptr) {
                m_registry.write<comp::Transform>(c.entity).position = m_grid.clampPoint(c.value);
                ++m_physicsApplied;
            }
            continue;
        }
        if (m_registry.tryRead<comp::Velocity>(c.entity) == nullptr) {
            continue;
        }
        // 질량 1 — Force: 가속도 × dt, Impulse: 속도 변화, SetVelocity: 대입 (dynamoryta::applyVelocityCommand, ADR-0296)
        dynamoryta::VelocityCommandKind kind = dynamoryta::VelocityCommandKind::SetVelocity;
        switch (c.kind) {
        case PhysicsCommand::Kind::Force:
            kind = dynamoryta::VelocityCommandKind::Force;
            break;
        case PhysicsCommand::Kind::Impulse:
            kind = dynamoryta::VelocityCommandKind::Impulse;
            break;
        case PhysicsCommand::Kind::SetVelocity:
        case PhysicsCommand::Kind::Teleport: // 위에서 처리했다
            break;
        }
        Vec2& v = m_registry.write<comp::Velocity>(c.entity).value;
        v = dynamoryta::applyVelocityCommand(v, kind, c.value, kFixedDt);
        ++m_physicsApplied;
    }
    m_physics.clear();
}

ecs::EntityId SimulationWorld::scriptStateEntity() const {
    const auto* pool = m_registry.findPool<comp::ScriptState>();
    return pool != nullptr && !pool->empty() ? pool->entityAt(0) : ecs::kNullEntity; // 월드에 하나 (엔진만 만든다)
}

// 콘텐츠의 상태 컴포넌트 (defineState — ComponentFlags::Singleton) 마다 상태 개체에 하나. 카탈로그 차례 (등록 순 —
// 결정적) 로 붙이고, 개체는 처음 필요할 때 만든다. 세이브에서 온 개체 · 값은 그대로 두고 빠진 것만 기본값으로
// (ADR-0139)
void SimulationWorld::ensureScriptState(Tick now) {
    ecs::EntityId holder = scriptStateEntity();
    bool changed = false;
    for (const ecs::ComponentInfo& info : m_catalog.all()) {
        if (!ecs::hasFlag(info.flags, ecs::ComponentFlags::Singleton)) {
            continue;
        }
        if (!holder.valid()) {
            holder = m_registry.create();
            m_registry.emplace<comp::ScriptState>(holder, comp::ScriptState{});
            changed = true;
        }
        if (ecs::ComponentPoolBase& pool = poolFor(info); !pool.contains(holder)) {
            (void)pool.emplaceDefaultRaw(holder, now);
            changed = true;
        }
    }
    if (changed) {
        syncIdentityLogs(); // 새 개체의 saveId · 생성 이벤트
    }
}

Expected<u64> SimulationWorld::worldHash() const {
    return replay::computeWorldHash(m_registry, m_catalog,
                                    replay::WorldHashHeader{m_clock.tick(), m_random.worldSeed(), m_clock.paused()},
                                    m_grid, *m_content);
}

ecs::EntityId SimulationWorld::resolveSave(SaveId id) const noexcept {
    const ecs::EntityId e = m_saves.find(id);
    return m_registry.alive(e) ? e : ecs::kNullEntity;
}

ecs::EntityId SimulationWorld::resolve(NetEntityId id) const noexcept {
    const auto it = m_netToEntity.find(id);
    if (it == m_netToEntity.end() || !m_registry.alive(it->second)) {
        return ecs::kNullEntity;
    }
    return it->second;
}

void SimulationWorld::assignPendingIdentities() {
    syncIdentityLogs();
}

void SimulationWorld::syncIdentityLogs() {
    // 파괴 먼저: 같은 구간에서 파괴된 슬롯을 새 엔티티가 재사용했을 수 있다 (LIFO 자유 목록).
    const auto destroyed = m_registry.destroyedThisTick();
    for (; m_destroyedCursor < destroyed.size(); ++m_destroyedCursor) {
        const ecs::EntityId e = destroyed[m_destroyedCursor];
        const u32 idx = e.index();
        if (idx >= m_slots.size() || m_slots[idx].entity != e) {
            continue; // 정체성을 받기 전에 사라진 엔티티
        }
        m_events.push(SimEvent{EventKind::EntityDestroyed, e, m_slots[idx].saveId, 0, 0});
        m_netToEntity.erase(m_slots[idx].netId);
        m_saves.erase(m_slots[idx].saveId);
        m_opaque.erase(m_slots[idx].saveId);
        m_slots[idx] = SlotIdentity{};
    }

    const auto created = m_registry.createdThisTick();
    for (; m_createdCursor < created.size(); ++m_createdCursor) {
        const ecs::EntityId e = created[m_createdCursor];
        if (!m_registry.alive(e) || m_registry.has<comp::Persistence>(e)) {
            continue;
        }
        const SaveId saveId = m_nextSaveId++;
        const NetEntityId netId = m_nextNetId++;
        SBX_VERIFY(netId != kInvalidNetEntityId, "NetEntityId 고갈 (2^32)");
        m_registry.emplace<comp::Persistence>(e, comp::Persistence{saveId});
        m_registry.emplace<comp::NetIdentity>(e, comp::NetIdentity{netId});
        const u32 idx = e.index();
        if (idx >= m_slots.size()) {
            m_slots.resize(static_cast<usize>(idx) + 1);
        }
        m_slots[idx] = SlotIdentity{e, saveId, netId};
        m_netToEntity[netId] = e;
        m_saves.set(saveId, e);
        m_events.push(SimEvent{EventKind::EntitySpawned, e, saveId, 0, 0});
    }
}

void SimulationWorld::beginRestore(Tick tick) {
    SBX_VERIFY(m_registry.aliveCount() == 0 && m_nextSaveId == 1, "restore 는 빈 월드에서만");
    m_changeStamp = tick;
    m_registry.setCurrentTick(tick);
}

ecs::EntityId SimulationWorld::restoreEntity(SaveId saveId) {
    SBX_VERIFY(saveId != kInvalidSaveId, "restoreEntity: saveId 0");
    const ecs::EntityId e = m_registry.create();
    const NetEntityId netId = m_nextNetId++;
    m_registry.emplace<comp::Persistence>(e, comp::Persistence{saveId});
    m_registry.emplace<comp::NetIdentity>(e, comp::NetIdentity{netId});
    const u32 idx = e.index();
    if (idx >= m_slots.size()) {
        m_slots.resize(static_cast<usize>(idx) + 1);
    }
    m_slots[idx] = SlotIdentity{e, saveId, netId};
    m_netToEntity[netId] = e;
    m_saves.set(saveId, e);
    return e;
}

void SimulationWorld::restoreOpaque(SaveId saveId, ecs::Json components) {
    m_opaque[saveId] = std::move(components);
}

void SimulationWorld::finishRestore(const RestoreState& state) {
    m_clock.restore(state.tick, state.paused, state.speed, state.pendingSteps, state.editSequence);
    m_nextSaveId = state.nextSaveId;
    m_changeStamp = std::max(m_changeStamp, state.tick);
    m_registry.setCurrentTick(m_changeStamp);
    m_random.setTick(state.tick);
    m_registry.clearTickLogs();
    m_createdCursor = 0;
    m_destroyedCursor = 0;
    m_events.clear();
    m_results.clear();
    m_scriptActions.clear();
    m_scriptSignals.clear();
    m_physics.clear();
    m_physicsThisTick = 0;
    m_contactPairs.clear();
    m_contactChanges.clear();
    m_clientEvents.clear();
    m_clientEventsDropped = 0;
    m_signalCounts.clear();
    m_intents.clear();
    m_spatial.rebuild(m_registry);

    // 저장 시점에 진행 중이던 경로 Job (03 7.1): 같은 입력(ai.path 의 start·goal)과 같은 지형(다음 틱 명령 전)으로
    // saveId 순서로 다시 제출한다 → 다음 틱 Stage 5 가 저장하지 않은 실행과 같은 결과를 받는다.
    m_paths.discard();
    std::vector<std::pair<SaveId, ecs::EntityId>> submitted;
    for (auto [e, p, id] : m_registry.view<ecs::Read<comp::Path>, ecs::Read<comp::Persistence>>()) {
        if (p.state == comp::PathState::Submitted) {
            submitted.emplace_back(id.saveId, e);
        }
    }
    std::sort(submitted.begin(), submitted.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    if (!submitted.empty()) {
        m_paths.refreshSnapshot(m_grid);
        for (const auto& [saveId, e] : submitted) {
            const comp::Path& p = m_registry.read<comp::Path>(e);
            m_paths.submit(saveId, e, p.submittedTick, p.start, p.goal);
        }
    }
}

ecs::ComponentPoolBase& SimulationWorld::poolFor(const ecs::ComponentInfo& info) {
    if (ecs::ComponentPoolBase* p = m_registry.poolByStableId(info.stableId)) {
        return *p;
    }
    return m_registry.adoptPool(info.makePool());
}

Expected<ecs::EntityId> SimulationWorld::instantiate(const content::Prefab* prefab, Vec2 position,
                                                     std::span<const cmd::ComponentValue> overrides) {
    if (!isFinite(position)) {
        return makeError(ErrorCode::InvalidArgument, "position 이 유한하지 않다");
    }
    if (overrides.size() > kMaxCommandComponents) {
        return makeError(ErrorCode::InvalidArgument,
                         std::format("컴포넌트 {}개 (최대 {})", overrides.size(), kMaxCommandComponents));
    }
    const bool templatable = prefab != nullptr && overrides.empty();
    if (templatable) {
        if (m_prefabTemplatesRevision != m_contentRevision) {
            m_prefabTemplates.clear(); // 콘텐츠가 바뀌었다 (Prefab 포인터도 다른 DB 의 것일 수 있다)
            m_prefabTemplatesRevision = m_contentRevision;
        }
        if (const auto it = m_prefabTemplates.find(prefab); it != m_prefabTemplates.end()) {
            return instantiateFromTemplate(*prefab, it->second, position);
        }
    }
    struct Pending {
        const ecs::ComponentInfo* info;
        Json value;
    };
    std::vector<Pending> pending;
    const auto findPending = [&](const ecs::ComponentInfo* info) {
        return std::find_if(pending.begin(), pending.end(), [&](const Pending& p) { return p.info == info; });
    };
    // 1) Prefab 의 컴포넌트 (P2: 생략한 필드는 기본값)
    if (prefab != nullptr) {
        for (const content::PrefabComponent& pc : prefab->components) {
            if (pc.opaque) {
                continue;
            }
            const ecs::ComponentInfo* info = m_catalog.find(pc.stableId);
            if (info == nullptr) {
                return makeError(ErrorCode::NotFound,
                                 std::format("Prefab '{}' 의 컴포넌트 '{}' 가 카탈로그에 없다", prefab->id, pc.name));
            }
            pending.push_back(Pending{info, pc.value});
        }
    }
    // 2) 명령의 컴포넌트 — 같은 컴포넌트면 키 단위로 덮어쓴다
    std::vector<const ecs::ComponentInfo*> seen;
    bool overridePosition = false;
    for (const cmd::ComponentValue& cv : overrides) {
        const ecs::ComponentInfo* info = m_catalog.find(cv.stableId);
        if (info == nullptr) {
            return makeError(ErrorCode::NotFound, std::format("모르는 컴포넌트 stableId {}", hexId(cv.stableId)));
        }
        if (isProtected(cv.stableId)) {
            return makeError(ErrorCode::PermissionDenied,
                             std::format("'{}' 는 엔진이 관리한다 — 명령으로 바꿀 수 없다", info->name));
        }
        if (std::find(seen.begin(), seen.end(), info) != seen.end()) {
            return makeError(ErrorCode::InvalidArgument, std::format("'{}' 가 두 번 나온다", info->name));
        }
        seen.push_back(info);
        if (!cv.value.is_object()) {
            return makeError(ErrorCode::InvalidArgument, std::format("'{}' 값은 JSON 객체여야 한다", info->name));
        }
        if (info->stableId == ecs::stableIdOf<comp::Transform> && cv.value.contains("position")) {
            overridePosition = true;
        }
        if (const auto it = findPending(info); it != pending.end()) {
            for (const auto& [k, v] : cv.value.items()) {
                it->value[k] = v;
            }
        } else {
            pending.push_back(Pending{info, cv.value});
        }
    }
    // 3) 위치 (P4): 명령의 core.transform.position > position 인자 > Prefab 의 값
    const ecs::ComponentInfo* trInfo = m_catalog.find(ecs::stableIdOf<comp::Transform>);
    SBX_VERIFY(trInfo != nullptr, "core.transform 이 카탈로그에 없다");
    auto tr = findPending(trInfo);
    if (tr == pending.end()) {
        pending.push_back(Pending{trInfo, Json::object()});
        tr = pending.end() - 1;
    }
    if (!overridePosition) {
        tr->value["position"] = Json::array({static_cast<f64>(position.x), static_cast<f64>(position.y)});
    }
    // 4) 전부 검증 (원자성: 하나라도 틀리면 아무것도 만들지 않는다)
    for (const Pending& p : pending) {
        if (auto r = p.info->validateJson(p.value, p.info->name); !r) {
            return std::unexpected(r.error());
        }
    }
    comp::Transform probe{};
    (void)ecs::componentFromJson(probe, tr->value, "core.transform");
    if (!m_grid.containsPoint(probe.position)) {
        return makeError(ErrorCode::OutOfRange,
                         std::format("위치 ({}, {}) 가 월드 경계 밖이다", probe.position.x, probe.position.y));
    }
    // 5) 적용 — 검증을 통과했으므로 실패하지 않는다
    const Tick tick = m_clock.tick();
    const ecs::EntityId e = m_registry.create();
    PrefabTemplate made;
    for (const Pending& p : pending) {
        void* raw = poolFor(*p.info).emplaceDefaultRaw(e, tick);
        const auto r = p.info->readJson(raw, p.value, p.info->name);
        SBX_VERIFY(r.has_value(), "검증을 통과한 컴포넌트 값의 적용이 실패했다");
        if (templatable) {
            std::vector<u8> bytes;
            p.info->writeBinary(raw, bytes, nullptr);
            made.components.emplace_back(p.info, std::move(bytes));
        }
    }
    if (templatable) {
        m_prefabTemplates.emplace(prefab, std::move(made));
    }
    finishPrefabEntity(e, prefab);
    return e;
}

Expected<ecs::EntityId> SimulationWorld::instantiateFromTemplate(const content::Prefab& prefab, const PrefabTemplate& t,
                                                                 Vec2 position) {
    // JSON 경로의 위치 검사와 같다 (position 은 f32 → f64 → f32 로 그대로 돌아온다)
    if (!m_grid.containsPoint(position)) {
        return makeError(ErrorCode::OutOfRange,
                         std::format("위치 ({}, {}) 가 월드 경계 밖이다", position.x, position.y));
    }
    const Tick tick = m_clock.tick();
    const ecs::EntityId e = m_registry.create();
    for (const auto& [info, bytes] : t.components) {
        void* raw = poolFor(*info).emplaceDefaultRaw(e, tick);
        const bool ok = info->readBinary(raw, bytes.data(), bytes.size(), nullptr);
        SBX_VERIFY(ok, "Prefab 템플릿 바이트를 읽지 못했다");
        if (info->stableId == ecs::stableIdOf<comp::Transform>) {
            static_cast<comp::Transform*>(raw)->position = position; // JSON 경로의 "position" 덮어쓰기와 같다
        }
    }
    finishPrefabEntity(e, &prefab);
    return e;
}

void SimulationWorld::finishPrefabEntity(ecs::EntityId e, const content::Prefab* prefab) {
    if (prefab != nullptr) {
        if (!m_registry.has<comp::Tags>(e)) {
            m_registry.emplace<comp::Tags>(e, comp::Tags{prefab->tags});
        }
        if (!m_registry.has<comp::PrefabSource>(e)) {
            comp::PrefabSource src;
            SBX_VERIFY(src.prefab.assign(prefab->id), "Prefab id 가 ContentId 용량을 넘는다 (로더가 막아야 한다)");
            m_registry.emplace<comp::PrefabSource>(e, src);
        }
    }
    syncIdentityLogs();
    if (prefab != nullptr) {
        Json opaque = Json::object();
        for (const content::PrefabComponent& pc : prefab->components) {
            if (pc.opaque) {
                opaque[pc.name] = Json{{"version", 1}, {"value", pc.value}};
            }
        }
        if (!opaque.empty()) {
            m_opaque[m_registry.read<comp::Persistence>(e).saveId] = std::move(opaque);
        }
    }
}

void SimulationWorld::applySpawns() {
    std::set<std::tuple<i32, i32, u64>> usedTiles;
    for (const SpawnRequest& req : m_spawns.take()) {
        if (req.prefab == nullptr) {
            continue;
        }
        const Vec2 pos = m_grid.clampPoint(req.position);
        if (req.uniqueTile) {
            const auto key = std::make_tuple(static_cast<i32>(std::floor(pos.x)), static_cast<i32>(std::floor(pos.y)),
                                             req.prefab->stableId);
            if (!usedTiles.insert(key).second) {
                continue;
            }
        }
        if (auto e = instantiate(req.prefab, pos, {}); !e) {
            log::warn("sim", "Prefab '{}' 생성 실패 (parent saveId {}): {}", req.prefab->id, req.parent,
                      e.error().describe());
        }
    }
}

void SimulationWorld::queueScriptStructural(ScriptStructuralBatch batch) {
    if (batch.ops.empty()) {
        return;
    }
    if (m_scriptSpawnTick != m_clock.tick()) {
        m_scriptSpawnTick = m_clock.tick();
        m_scriptSpawns = 0;
    }
    for (const ScriptStructuralOp& op : batch.ops) {
        m_scriptSpawns += op.kind == ScriptStructuralOp::Kind::Spawn ? 1u : 0u;
    }
    m_scriptOps.push_back(std::move(batch));
}

u32 SimulationWorld::scriptSpawnsThisTick() const noexcept {
    return m_scriptSpawnTick == m_clock.tick() ? m_scriptSpawns : 0u;
}

Expected<void> SimulationWorld::runScriptMigration(std::string_view systemId) {
    if (m_scriptSystems == nullptr) {
        return makeError(ErrorCode::NotFound,
                         std::format("스크립트 시스템이 없다 — 마이그레이션 '{}' 을 돌릴 수 없다", systemId));
    }
    if (auto why = m_scriptSystems->runMigration(*this, currentTick(), systemId)) {
        return makeError(ErrorCode::ValidationFailed, std::move(*why));
    }
    applyScriptStructural();
    return {};
}

void SimulationWorld::applyScriptStructural() {
    if (m_scriptOps.empty()) {
        return;
    }
    std::vector<ScriptStructuralBatch> batches = std::move(m_scriptOps);
    m_scriptOps.clear();
    ScriptStructuralStats& s = m_scriptStructuralStats;
    const Tick tick = m_registry.currentTick();
    for (ScriptStructuralBatch& b : batches) {
        std::vector<ecs::EntityId> made; // newIndex - 1 → 만든 개체 (실패면 null)
        for (ScriptStructuralOp& op : b.ops) {
            const ecs::EntityId target = op.newIndex == 0             ? op.target
                                         : op.newIndex <= made.size() ? made[op.newIndex - 1]
                                                                      : ecs::kNullEntity;
            const bool alive = target.valid() && m_registry.alive(target);
            switch (op.kind) {
            case ScriptStructuralOp::Kind::Spawn: {
                auto e = instantiate(op.prefab, op.position, {});
                made.push_back(e ? *e : ecs::kNullEntity);
                ++(e ? s.spawned : s.dropped);
                break;
            }
            case ScriptStructuralOp::Kind::Destroy:
                if (alive) {
                    m_registry.destroy(target);
                    ++s.destroyed;
                } else {
                    ++s.dropped; // 이미 없다 (같은 틱에 다른 시스템이 지웠다)
                }
                break;
            case ScriptStructuralOp::Kind::Add: {
                ecs::ComponentPoolBase& pool = poolFor(*op.component);
                if (alive && !pool.contains(target)) {
                    void* raw = pool.emplaceDefaultRaw(target, tick);
                    std::memcpy(raw, op.bytes.data(), op.bytes.size());
                    ++s.added;
                } else {
                    ++s.dropped; // 개체가 없거나 이미 붙어 있다
                }
                break;
            }
            case ScriptStructuralOp::Kind::SetOwner:
                // 있으면 바꾸고 없으면 붙인다 (M2-T5 (4b) — ctx.setOwner)
                if (alive) {
                    if (comp::GameOwner* o = m_registry.tryWrite<comp::GameOwner>(target)) {
                        o->player = op.player;
                    } else {
                        m_registry.emplace<comp::GameOwner>(target, comp::GameOwner{op.player});
                    }
                    ++s.added;
                } else {
                    ++s.dropped;
                }
                break;
            case ScriptStructuralOp::Kind::TimerAdd: {
                // 타이머 하나 = 개체 하나 (script.timer — 세이브 · 해시). 시스템마다 상한 (넘으면 버린다)
                usize mine = 0;
                for (auto [e, t] : m_registry.view<ecs::Read<comp::ScriptTimer>>()) {
                    (void)e;
                    mine += t.system.view() == op.system ? usize{1} : usize{0};
                }
                comp::ScriptTimer timer;
                if (mine >= comp::kMaxTimersPerSystem || !timer.system.assign(op.system) || !timer.key.assign(op.key)) {
                    ++s.dropped;
                    break;
                }
                timer.dueTick = tick + op.delay;
                timer.period = op.period;
                const ecs::EntityId e = m_registry.create();
                m_registry.emplace<comp::ScriptTimer>(e, timer);
                ++s.timersAdded;
                break;
            }
            case ScriptStructuralOp::Kind::TimerCancel: {
                std::vector<ecs::EntityId> gone;
                for (auto [e, t] : m_registry.view<ecs::Read<comp::ScriptTimer>>()) {
                    if (t.system.view() == op.system && t.key.view() == op.key) {
                        gone.push_back(e);
                    }
                }
                for (const ecs::EntityId e : gone) {
                    m_registry.destroy(e);
                }
                s.timersCancelled += gone.size();
                break;
            }
            case ScriptStructuralOp::Kind::Remove: {
                ecs::ComponentPoolBase* pool = m_registry.poolByStableId(op.component->stableId);
                if (alive && pool != nullptr && pool->remove(target)) {
                    ++s.removed;
                } else {
                    ++s.dropped;
                }
                break;
            }
            }
        }
    }
    syncIdentityLogs(); // 만든 차례로 saveId · netId, 파괴 이벤트
}

SaveId SimulationWorld::saveIdOfNet(NetEntityId id) const noexcept {
    const ecs::EntityId e = resolve(id);
    const comp::Persistence* p = e.valid() ? m_registry.tryRead<comp::Persistence>(e) : nullptr;
    return p != nullptr ? p->saveId : kInvalidSaveId;
}

void SimulationWorld::applyCommand(const cmd::SimCommand& command) {
    ecs::Json recorded;
    if (m_commandObserver) {
        recorded = cmd::payloadToJson(command.payload, [this](NetEntityId n) { return u64{saveIdOfNet(n)}; });
    }
    cmd::CommandResult result;
    result.issuer = command.header.issuer;
    result.sequence = command.header.sequence;
    result.appliedTick = m_clock.tick();
    m_applyingIssuer = command.header.issuer;
    auto applied = applyPayload(command.payload);
    syncIdentityLogs();
    if (applied) {
        result.accepted = true;
        result.created = std::move(*applied);
        // 스크립트 action 이벤트 (17d) — 구독이 있을 때만 모은다 (없으면 아무것도 바뀌지 않는다)
        if (const auto* pa = std::get_if<cmd::PlayerAction>(&command.payload);
            pa != nullptr && wantsEvent(static_cast<u8>(script::api::GameEventKind::Action))) {
            m_scriptActions.push_back(ScriptAction{pa->action, static_cast<i32>(command.header.issuer), pa->position,
                                                   std::move(m_actionTargets)});
        }
        if (m_commandObserver) {
            m_commandObserver(recorded);
        }
        if (m_editStep) {
            m_clock.bumpEditSequence();
        }
    } else {
        result.error = std::move(applied.error());
        log::debug("sim", "명령 거절 tick {} issuer {} seq {} {}: {}", m_clock.tick(), command.header.issuer,
                   command.header.sequence, cmd::commandName(command.payload), result.error.describe());
    }
    m_results.push_back(std::move(result));
}

Expected<std::vector<NetEntityId>> SimulationWorld::applyPayload(const CommandPayload& payload) {
    using Result = Expected<std::vector<NetEntityId>>;
    const Tick tick = m_clock.tick();

    // 공통 검사: 대상 해석
    const auto resolveTarget = [&](NetEntityId id) -> Expected<ecs::EntityId> {
        const ecs::EntityId e = resolve(id);
        if (!e.valid()) {
            return makeError(ErrorCode::NotFound, std::format("대상 엔티티가 없다 (netId {})", id));
        }
        return e;
    };
    const auto resolveTargets = [&](const std::vector<NetEntityId>& ids) -> Expected<std::vector<ecs::EntityId>> {
        if (ids.empty() || ids.size() > kMaxCommandTargets) {
            return makeError(ErrorCode::InvalidArgument,
                             std::format("대상 수 {} (1~{} 이어야 한다)", ids.size(), kMaxCommandTargets));
        }
        std::vector<ecs::EntityId> out;
        out.reserve(ids.size());
        for (const NetEntityId id : ids) {
            auto e = resolveTarget(id);
            if (!e) {
                return std::unexpected(e.error());
            }
            out.push_back(*e);
        }
        return out;
    };
    // 공통 검사: 사용자가 다룰 수 있는 컴포넌트인가
    const auto editableInfo = [&](ecs::StableId id) -> Expected<const ecs::ComponentInfo*> {
        const ecs::ComponentInfo* info = m_catalog.find(id);
        if (info == nullptr) {
            return makeError(ErrorCode::NotFound, std::format("모르는 컴포넌트 stableId {}", hexId(id)));
        }
        if (isProtected(id)) {
            return makeError(ErrorCode::PermissionDenied,
                             std::format("'{}' 는 엔진이 관리한다 — 명령으로 바꿀 수 없다", info->name));
        }
        return info;
    };

    // --- 편집 ---------------------------------------------------------------
    if (const auto* c = std::get_if<cmd::CreateEntity>(&payload)) {
        const content::Prefab* prefab = nullptr;
        if (!c->prefab.empty()) {
            prefab = m_content->findPrefab(c->prefab);
            if (prefab == nullptr) {
                return makeError(ErrorCode::NotFound, std::format("Prefab '{}' 가 콘텐츠에 없다", c->prefab));
            }
        }
        auto e = instantiate(prefab, c->position, c->components);
        if (!e) {
            return std::unexpected(e.error());
        }
        return Result{std::in_place, std::vector<NetEntityId>{m_registry.read<comp::NetIdentity>(*e).netId}};
    }

    if (const auto* c = std::get_if<cmd::DeleteEntity>(&payload)) {
        auto targets = resolveTargets(c->targets);
        if (!targets) {
            return std::unexpected(targets.error());
        }
        for (const ecs::EntityId e : *targets) {
            (void)m_registry.destroy(e); // 같은 대상이 두 번 있으면 두 번째는 무시된다
        }
        return Result{};
    }

    if (const auto* c = std::get_if<cmd::MoveEntity>(&payload)) {
        if (!isFinite(c->value)) {
            return makeError(ErrorCode::InvalidArgument, "이동 값이 유한하지 않다");
        }
        auto targets = resolveTargets(c->targets);
        if (!targets) {
            return std::unexpected(targets.error());
        }
        for (const ecs::EntityId e : *targets) {
            const comp::Transform* tr = m_registry.tryRead<comp::Transform>(e);
            if (tr == nullptr) {
                return makeError(ErrorCode::ValidationFailed, "core.transform 이 없는 대상");
            }
            const Vec2 to = c->absolute ? c->value : tr->position + c->value;
            if (!m_grid.containsPoint(to)) {
                return makeError(ErrorCode::OutOfRange,
                                 std::format("이동 결과 ({}, {}) 가 월드 경계 밖이다", to.x, to.y));
            }
        }
        for (const ecs::EntityId e : *targets) {
            comp::Transform& tr = m_registry.write<comp::Transform>(e);
            tr.position = c->absolute ? c->value : tr.position + c->value;
        }
        return Result{};
    }

    if (const auto* c = std::get_if<cmd::AddComponent>(&payload)) {
        auto e = resolveTarget(c->target);
        if (!e) {
            return std::unexpected(e.error());
        }
        auto info = editableInfo(c->component.stableId);
        if (!info) {
            return std::unexpected(info.error());
        }
        ecs::ComponentPoolBase& pool = poolFor(**info);
        if (pool.contains(*e)) {
            return makeError(ErrorCode::AlreadyExists, std::format("'{}' 가 이미 있다", (*info)->name));
        }
        if (auto r = (*info)->validateJson(c->component.value, (*info)->name); !r) {
            return std::unexpected(r.error());
        }
        if ((*info)->stableId == ecs::stableIdOf<comp::Transform>) {
            comp::Transform probe{};
            (void)ecs::componentFromJson(probe, c->component.value, "core.transform");
            if (!m_grid.containsPoint(probe.position)) {
                return makeError(ErrorCode::OutOfRange, "core.transform 위치가 월드 경계 밖이다");
            }
        }
        void* raw = pool.emplaceDefaultRaw(*e, m_changeStamp);
        const auto r = (*info)->readJson(raw, c->component.value, (*info)->name);
        SBX_VERIFY(r.has_value(), "검증을 통과한 컴포넌트 값의 적용이 실패했다");
        return Result{};
    }

    if (const auto* c = std::get_if<cmd::RemoveComponent>(&payload)) {
        auto e = resolveTarget(c->target);
        if (!e) {
            return std::unexpected(e.error());
        }
        auto info = editableInfo(c->stableId);
        if (!info) {
            return std::unexpected(info.error());
        }
        ecs::ComponentPoolBase* pool = m_registry.poolByStableId(c->stableId);
        if (pool == nullptr || !pool->remove(*e)) {
            return makeError(ErrorCode::NotFound, std::format("'{}' 가 없다", (*info)->name));
        }
        return Result{};
    }

    if (const auto* c = std::get_if<cmd::ChangeComponent>(&payload)) {
        auto e = resolveTarget(c->target);
        if (!e) {
            return std::unexpected(e.error());
        }
        auto info = editableInfo(c->stableId);
        if (!info) {
            return std::unexpected(info.error());
        }
        if (!c->patch.is_object()) {
            return makeError(ErrorCode::InvalidArgument, "patch 는 JSON 객체여야 한다");
        }
        if ((*info)->patchJson == nullptr) {
            return makeError(ErrorCode::Unsupported, std::format("'{}' 는 패치할 수 없다", (*info)->name));
        }
        ecs::ComponentPoolBase* pool = m_registry.poolByStableId(c->stableId);
        if (pool == nullptr || !pool->contains(*e)) {
            return makeError(ErrorCode::NotFound, std::format("'{}' 가 없다", (*info)->name));
        }
        // patchJson 은 원자적이다: 실패하면 아무것도 바뀌지 않는다. changed 틱은 성공했을 때만 올린다.
        if ((*info)->stableId == ecs::stableIdOf<comp::Transform>) {
            comp::Transform probe = m_registry.read<comp::Transform>(*e);
            if (auto r = (*info)->patchJson(&probe, c->patch, (*info)->name); !r) {
                return std::unexpected(r.error());
            }
            if (!m_grid.containsPoint(probe.position)) {
                return makeError(ErrorCode::OutOfRange, "core.transform 위치가 월드 경계 밖이다");
            }
        }
        void* raw = const_cast<void*>(pool->getRaw(*e)); // NOLINT(cppcoreguidelines-pro-type-const-cast)
        if (auto r = (*info)->patchJson(raw, c->patch, (*info)->name); !r) {
            return std::unexpected(r.error());
        }
        // 바뀐 틱 = 변경 스탬프 (복제가 견주는 값) — 시계 틱은 일시정지 편집에서 멈춰 있어 클라이언트에 가지 않았다
        (void)pool->getRawForWrite(*e, m_changeStamp);
        return Result{};
    }

    if (const auto* c = std::get_if<cmd::PaintTerrain>(&payload)) {
        const auto m = m_content->findMaterial(c->materialId);
        if (!m) {
            return makeError(ErrorCode::NotFound, std::format("머티리얼 '{}' 가 콘텐츠에 없다", c->materialId));
        }
        std::vector<Vec2i> tiles;
        if (!c->cells.empty()) {
            if (c->cells.size() > kMaxPaintTiles) {
                return makeError(ErrorCode::InvalidArgument,
                                 std::format("타일 {}개 (최대 {})", c->cells.size(), kMaxPaintTiles));
            }
            for (const Vec2i t : c->cells) {
                if (!m_grid.containsTile(t)) {
                    return makeError(ErrorCode::OutOfRange, std::format("타일 ({}, {}) 가 월드 경계 밖이다", t.x, t.y));
                }
            }
            tiles = c->cells;
        } else {
            if (c->radius > kMaxBrushRadius) {
                return makeError(ErrorCode::OutOfRange,
                                 std::format("브러시 반경 {} (최대 {})", c->radius, kMaxBrushRadius));
            }
            if (c->shape != cmd::BrushShape::Square && c->shape != cmd::BrushShape::Circle) {
                return makeError(ErrorCode::InvalidArgument, "모르는 브러시 모양");
            }
            tiles = brushTiles(*c, m_grid);
        }
        (void)m_grid.paint(tiles, *m, m_content->material(*m));
        return Result{};
    }

    // --- 실행 제어 -----------------------------------------------------------
    if (std::holds_alternative<cmd::PauseSimulation>(payload)) {
        m_clock.setPaused(true);
        return Result{};
    }
    if (std::holds_alternative<cmd::ResumeSimulation>(payload)) {
        m_clock.setPaused(false);
        return Result{};
    }
    if (const auto* c = std::get_if<cmd::StepSimulation>(&payload)) {
        if (!m_clock.paused()) {
            return makeError(ErrorCode::InvalidArgument, "StepSimulation 은 일시정지 상태에서만 쓸 수 있다");
        }
        if (c->ticks == 0 || c->ticks > kMaxStepTicks) {
            return makeError(ErrorCode::OutOfRange, std::format("ticks {} (1~{})", c->ticks, kMaxStepTicks));
        }
        m_clock.addSteps(c->ticks);
        return Result{};
    }
    if (const auto* c = std::get_if<cmd::SetSimulationSpeed>(&payload)) {
        if (!SimulationClock::isValidSpeed(c->speed)) {
            return makeError(
                ErrorCode::OutOfRange,
                std::format("speed {} ({}~{})", c->speed, SimulationClock::kMinSpeed, SimulationClock::kMaxSpeed));
        }
        m_clock.setSpeed(c->speed);
        return Result{};
    }
    if (const auto* c = std::get_if<cmd::EditContent>(&payload)) {
        if (auto r = applyEditContent(*c); !r) {
            return std::unexpected(r.error());
        }
        return Result{};
    }

    // --- 플레이어 행동 (v0.2 M3-T1) · 신호 (v0.5 M2-T5 (3)) -----------------------
    if (const auto* c = std::get_if<cmd::PlayerAction>(&payload)) {
        return applyPlayerAction(*c);
    }
    if (const auto* c = std::get_if<cmd::PlayerSignal>(&payload)) {
        return applyPlayerSignal(*c);
    }
    if (const auto* c = std::get_if<cmd::PlayerJoin>(&payload)) {
        return applyPlayerJoin(*c);
    }
    if (const auto* c = std::get_if<cmd::PlayerLeave>(&payload)) {
        return applyPlayerLeave(*c);
    }

    // --- 게임 진행 (v0.2 M2-T3) -------------------------------------------------
    if (const auto* c = std::get_if<cmd::GameControl>(&payload)) {
        if (auto r = game::applyGameControl(m_registry, *m_content, c->op, tick); !r) {
            return std::unexpected(r.error());
        }
        if (c->op == cmd::GameControlOp::Start) {
            return spawnAtSpawnPoints(); // 만든 개체 = 명령 결과의 created
        }
        return Result{};
    }
    SBX_VERIFY(false, "처리하지 않은 명령 종류");
    return makeError(ErrorCode::Unsupported, std::string(cmd::commandName(payload)));
}

// --- 플레이어 행동 (v0.2 M3-T1, ADR-0047, 11 6장) --------------------------------------------------------------
// 1) 검사 (바뀌는 것 없음): 행동 id · 위치(유한 · 경계 안) · 게임 세션이 있으면 Running · 대상 하나 이상
// 2) 대상 = core.transform 이 있는 개체 중 위치에서 range 안 · targets 태그 식 · conditions 에 맞는 것, (거리², saveId)
//    오름차순으로 maxTargets 개 — 순회 순서와 무관하다
// 3) 대상마다 효과를 정의 순서로: field.add/set (FieldMeta 범위로 자름), destroy (바로 — 명령 단계의 구조 변경),
//    spawn (대상 위치 ±0.5, 난수 PlayerAction 스트림 · 키 = (대상 saveId, 이번 틱 명령 순번)), tag.add/remove,
//    event (EventStream.Custom), score.add (v0.2 M3-T2). 앞 대상의 효과로 파괴된 대상은 건너뛴다
Expected<std::vector<NetEntityId>> SimulationWorld::applyPlayerAction(const cmd::PlayerAction& c) {
    const content::PlayerActionDef* def = m_content->findPlayerAction(c.action);
    if (def == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("PlayerAction '{}' 가 콘텐츠에 없다", c.action));
    }
    if (!isFinite(c.position) || !m_grid.containsPoint(c.position)) {
        return makeError(ErrorCode::OutOfRange,
                         std::format("위치 ({}, {}) 가 월드 경계 밖이다", c.position.x, c.position.y));
    }
    if (const comp::GameSession* s = game::findSession(m_registry);
        s != nullptr && s->gameState() != comp::GameState::Running) {
        return makeError(ErrorCode::InvalidArgument,
                         std::format("게임이 진행 중일 때만 (지금 {})", game::gameStateName(s->gameState())));
    }
    struct Candidate {
        f32 dist2;
        SaveId saveId;
        ecs::EntityId e;
    };
    std::vector<Candidate> found;
    const f32 range2 = def->range * def->range;
    for (auto [e, tr, id] : m_registry.view<ecs::Read<comp::Transform>, ecs::Read<comp::Persistence>>()) {
        const f32 d2 = (tr.position - c.position).lengthSquared();
        if (d2 > range2) {
            continue;
        }
        const comp::Tags* tags = m_registry.tryRead<comp::Tags>(e);
        if (!def->targets.matches(tags != nullptr ? tags->set : content::TagSet{})) {
            continue;
        }
        const bool ok =
            std::all_of(def->conditions.begin(), def->conditions.end(), [&](const content::RuleCondition& rc) {
                const ecs::ComponentPoolBase* pool = m_registry.poolByStableId(rc.ref.component);
                const ecs::ComponentInfo* info = m_catalog.find(rc.ref.component);
                const void* raw = pool != nullptr ? pool->getRaw(e) : nullptr;
                const auto v = raw != nullptr && info != nullptr && info->getNumber != nullptr
                                   ? info->getNumber(raw, rc.ref.field)
                                   : std::nullopt;
                return v.has_value() && content::compare(*v, rc.op, rc.value);
            });
        if (ok) {
            found.push_back(Candidate{d2, id.saveId, e});
        }
    }
    if (found.empty()) {
        return makeError(ErrorCode::NotFound, std::format("'{}' 의 대상이 없다 (반경 {})", def->name, def->range));
    }
    std::sort(found.begin(), found.end(), [](const Candidate& a, const Candidate& b) {
        return a.dist2 != b.dist2 ? a.dist2 < b.dist2 : a.saveId < b.saveId;
    });
    if (found.size() > def->maxTargets) {
        found.resize(def->maxTargets);
    }
    m_actionTargets.clear();
    for (const Candidate& t : found) {
        m_actionTargets.push_back(t.e); // 스크립트 action 이벤트의 targets (applyCommand 가 받아들임 뒤 옮긴다)
    }

    const u64 commandIndex = m_results.size(); // 이번 tick() 에서 이 명령의 순번 (결정적)
    std::vector<NetEntityId> created;
    std::set<SaveId> destroyed;
    for (const Candidate& t : found) {
        if (destroyed.contains(t.saveId)) {
            continue;
        }
        for (const content::RuleEffect& fx : def->effects) {
            if (destroyed.contains(t.saveId)) {
                break; // 앞 효과가 대상을 지웠다
            }
            // 흩뿌리기 난수 키 = (대상 saveId, 이번 틱 명령 순번) — M3-T1 과 같다
            const EffectOutcome out = applyEffectNow(fx, t.e, t.saveId, std::nullopt, rnd::Purpose::PlayerAction,
                                                     (u64{t.saveId} << 16) ^ commandIndex);
            for (const ecs::EntityId e : out.spawned) {
                created.push_back(m_registry.read<comp::NetIdentity>(e).netId);
                // "owner": true (M2-T5 (4b)) — 만든 개체의 주인 = 명령을 낸 쪽. 서버 (0) 가 낸 행동은 주인 없음
                if (fx.owner && m_applyingIssuer != cmd::kServerIssuer) {
                    m_registry.emplace<comp::GameOwner>(e, comp::GameOwner{m_applyingIssuer});
                }
            }
            if (out.destroyed) {
                destroyed.insert(t.saveId);
            }
        }
    }
    return created;
}

// --- 플레이어 신호 (v0.5 M2-T5 (3), 11 6.1장) -------------------------------------------------------------------
// 선언된 id · 값 범위 · 게임 세션이 있으면 Running · 이 틱에 같은 issuer 의 같은 id 가 perTick 개 미만. 월드는 바꾸지
// 않는다 — 받아들인 신호는 (구독이 있으면) 같은 틱 17d 의 onEvent "signal" 로. 상한 셈은 틱마다 새로 (틱을 넘는 상태
// 없음)
Expected<std::vector<NetEntityId>> SimulationWorld::applyPlayerSignal(const cmd::PlayerSignal& c) {
    const content::SignalDef* def = m_content->findSignal(c.name);
    if (def == nullptr) {
        return makeError(ErrorCode::NotFound, std::format("PlayerSignal '{}' 가 콘텐츠에 없다 (signals.json)", c.name));
    }
    if (c.value < def->min || c.value > def->max) {
        return makeError(ErrorCode::OutOfRange,
                         std::format("'{}' 의 값 {} 이 범위 [{}, {}] 밖이다", c.name, c.value, def->min, def->max));
    }
    if (const comp::GameSession* s = game::findSession(m_registry);
        s != nullptr && s->gameState() != comp::GameState::Running) {
        return makeError(ErrorCode::InvalidArgument,
                         std::format("게임이 진행 중일 때만 (지금 {})", game::gameStateName(s->gameState())));
    }
    u32& sent = m_signalCounts[{m_applyingIssuer, c.name}];
    if (sent >= def->perTick) {
        return makeError(ErrorCode::RateLimited,
                         std::format("'{}' 는 한 틱에 {} 번까지 (보낸 쪽 {})", c.name, def->perTick, m_applyingIssuer));
    }
    ++sent;
    if (wantsEvent(static_cast<u8>(script::api::GameEventKind::Signal))) {
        m_scriptSignals.push_back(ScriptSignal{c.name, static_cast<i32>(m_applyingIssuer), c.value});
    }
    return std::vector<NetEntityId>{};
}

// --- 플레이어 표 (v0.5 M2-T5 (4a), ADR-0093) ---------------------------------------------------------------------
// 서버 명령만 (issuer = 서버). ECS 개체가 아니다 — 개체로 두면 saveId 가 밀려 (saveId 를 키로 쓰는 난수 흐름이 바뀌어)
// 같은 게임이 헤드리스 서버와 클라이언트 호스트에서 달라진다 (쟀다 — ADR-0093). 표는 세이브 · WorldHash 밖이고 명령
// (리플레이) 으로만 바뀐다. Join = 같은 id 면 역할 · 이름을 바꾸고 없으면 더한다, Leave = 뺀다 (없으면 거절)
Expected<std::vector<NetEntityId>> SimulationWorld::applyPlayerJoin(const cmd::PlayerJoin& c) {
    if (m_applyingIssuer != cmd::kServerIssuer) {
        return makeError(ErrorCode::PermissionDenied, "PlayerJoin 은 서버만 낸다");
    }
    if (c.player == cmd::kServerIssuer || c.role > 4) {
        return makeError(ErrorCode::InvalidArgument,
                         std::format("플레이어 {} · 역할 {} 가 맞지 않다", c.player, c.role));
    }
    if (c.name.size() > kMaxPlayerNameBytes) {
        return makeError(ErrorCode::InvalidArgument, std::format("이름이 {} 바이트를 넘는다", kMaxPlayerNameBytes));
    }
    m_players[c.player] = PlayerRow{c.role, c.name};
    return std::vector<NetEntityId>{};
}

Expected<std::vector<NetEntityId>> SimulationWorld::applyPlayerLeave(const cmd::PlayerLeave& c) {
    if (m_applyingIssuer != cmd::kServerIssuer) {
        return makeError(ErrorCode::PermissionDenied, "PlayerLeave 는 서버만 낸다");
    }
    if (m_players.erase(c.player) == 0) {
        return makeError(ErrorCode::NotFound, std::format("플레이어 {} 가 없다", c.player));
    }
    return std::vector<NetEntityId>{};
}

// --- 효과 바로 적용 (PlayerAction · Trigger 공용) -----------------------------------------------------------------
SimulationWorld::EffectOutcome SimulationWorld::applyEffectNow(const content::RuleEffect& fx, ecs::EntityId who,
                                                               SaveId whoSave, std::optional<Vec2> spawnAt,
                                                               rnd::Purpose purpose, u64 rngKey) {
    EffectOutcome out;
    const bool alive = who.valid() && m_registry.alive(who);
    switch (fx.op) {
    case content::EffectOp::FieldAdd:
    case content::EffectOp::FieldSet: {
        ecs::ComponentPoolBase* pool = m_registry.poolByStableId(fx.field.component);
        const ecs::ComponentInfo* info = m_catalog.find(fx.field.component);
        if (alive && pool != nullptr && info != nullptr && info->applyNumber != nullptr &&
            pool->getRaw(who) != nullptr) {
            (void)info->applyNumber(pool->getRawForWrite(who, m_changeStamp), fx.field.field, fx.value,
                                    fx.op == content::EffectOp::FieldAdd);
        }
        break;
    }
    case content::EffectOp::Destroy:
        if (alive) {
            m_events.push(SimEvent{EventKind::Died, who, whoSave, static_cast<u64>(DeathCause::Killed), 0});
            (void)m_registry.destroy(who);
            syncIdentityLogs();
            out.destroyed = true;
        }
        break;
    case content::EffectOp::Spawn: {
        const content::Prefab* prefab = m_content->findPrefab(fx.prefab);
        std::optional<Vec2> at = spawnAt;
        if (!at && alive) {
            if (const comp::Transform* tr = m_registry.tryRead<comp::Transform>(who)) {
                at = tr->position;
            }
        }
        if (prefab == nullptr || !at) {
            break;
        }
        auto rng = m_random.stream(purpose, rngKey);
        for (u32 k = 0; k < fx.count; ++k) {
            const Vec2 off{rng.rangeF32(-0.5f, 0.5f), rng.rangeF32(-0.5f, 0.5f)};
            if (auto e = instantiate(prefab, m_grid.clampPoint(*at + off), {})) {
                out.spawned.push_back(*e);
            }
        }
        break;
    }
    case content::EffectOp::TagAdd:
    case content::EffectOp::TagRemove:
        if (comp::Tags* tags = alive ? m_registry.tryWrite<comp::Tags>(who) : nullptr) {
            if (fx.op == content::EffectOp::TagAdd) {
                tags->set.set(fx.tag);
            } else {
                tags->set.reset(fx.tag);
            }
        }
        break;
    case content::EffectOp::Event:
        m_events.push(SimEvent{EventKind::Custom, alive ? who : ecs::kNullEntity, whoSave, fx.eventCode, 0});
        break;
    case content::EffectOp::ScoreAdd:
        (void)game::addScore(m_registry, *m_content, fx, alive ? who : ecs::kNullEntity);
        break;
    }
    return out;
}

// --- 스폰 지점 (v0.2 M3-T2, ADR-0048) -------------------------------------------------------------------------
// game.spawn_point + core.transform 이 있는 개체를 saveId 순으로, 지점마다 prefab 을 count 개 위치 ±radius 정사각형
// 안에 (월드 경계로 자름, 난수 GameStart · 키 = 지점 saveId). 콘텐츠에 없는 prefab 의 지점은 건너뛴다.
// 한 번의 시작에 kMaxStartSpawns 개까지 (넘으면 거기서 멈춘다 — 순서가 정해져 있어 결정적).
std::vector<NetEntityId> SimulationWorld::spawnAtSpawnPoints() {
    constexpr usize kMaxStartSpawns = 4096;
    struct Point {
        SaveId saveId;
        Vec2 at;
        const content::Prefab* prefab;
        u16 count;
        f32 radius;
    };
    std::vector<Point> points; // 먼저 모은다 — 만들면서 풀이 바뀐다
    for (auto [e, sp, tr, id] :
         m_registry.view<ecs::Read<comp::SpawnPoint>, ecs::Read<comp::Transform>, ecs::Read<comp::Persistence>>()) {
        const content::Prefab* prefab = m_content->findPrefab(std::string_view(sp.prefab.view()));
        if (prefab == nullptr || sp.count == 0) {
            continue;
        }
        const f32 radius = std::isfinite(sp.radius) ? std::clamp(sp.radius, 0.f, 16.f) : 0.f;
        points.push_back(Point{id.saveId, tr.position, prefab, std::min(sp.count, comp::kMaxSpawnPointCount), radius});
    }
    std::sort(points.begin(), points.end(), [](const Point& a, const Point& b) { return a.saveId < b.saveId; });
    std::vector<NetEntityId> created;
    for (const Point& p : points) {
        auto rng = m_random.stream(rnd::Purpose::GameStart, p.saveId);
        for (u16 k = 0; k < p.count; ++k) {
            if (created.size() >= kMaxStartSpawns) {
                return created;
            }
            const Vec2 off{rng.rangeF32(-p.radius, p.radius), rng.rangeF32(-p.radius, p.radius)};
            if (auto e = instantiate(p.prefab, m_grid.clampPoint(p.at + off), {})) {
                created.push_back(m_registry.read<comp::NetIdentity>(*e).netId);
            }
        }
    }
    return created;
}

// --- 월드 오버레이 (ADR-0030) ---------------------------------------------------------------------------------

Expected<std::shared_ptr<const content::ContentDatabase>>
SimulationWorld::buildOverlaid(const content::ContentOverlay& overlay) const {
    content::ContentLoadResult r = content::ContentLoader::applyOverlay(m_baseContent, overlay, m_catalog);
    if (!r.ok()) {
        std::string msg = std::format("콘텐츠 검증 오류 {}개", r.errorCount());
        usize shown = 0;
        for (const content::ContentIssue& i : r.issues) {
            if (i.severity == content::ContentIssue::Severity::Error && shown++ < 3) {
                msg += "\n  " + i.describe();
            }
        }
        return makeError(ErrorCode::ValidationFailed, msg);
    }
    return std::make_shared<const content::ContentDatabase>(std::move(r.db));
}

Expected<void> SimulationWorld::setContentOverlay(const content::ContentOverlay& overlay) {
    if (overlay == m_content->overlay()) {
        return {};
    }
    if (overlay.empty()) {
        m_overlaid.reset();
        m_content = &m_baseContent;
        ++m_contentRevision;
        syncScriptSystems();
        return {};
    }
    auto db = buildOverlaid(overlay);
    if (!db) {
        return std::unexpected(db.error());
    }
    m_overlaid = std::move(*db);
    m_content = m_overlaid.get();
    ++m_contentRevision;
    syncScriptSystems();
    return {};
}

Expected<void> SimulationWorld::applyEditContent(const cmd::EditContent& c) {
    if (!content::isValidContentId(c.id) || c.id.size() > ContentId::kCapacity) {
        return makeError(ErrorCode::InvalidArgument, std::format("콘텐츠 id '{}' 가 규칙에 맞지 않다", c.id));
    }
    content::ContentOverlay next = m_content->overlay();
    if (c.value.is_null()) {
        if (!next.erase(c.kind, c.id)) {
            return makeError(ErrorCode::NotFound, std::format("오버레이에 {} '{}' 가 없다 (이미 팩 값)",
                                                              content::contentKindName(c.kind), c.id));
        }
    } else {
        if (!c.value.is_object()) {
            return makeError(ErrorCode::InvalidArgument, "콘텐츠 값은 JSON 객체 또는 null");
        }
        if (c.value.dump().size() > content::kMaxOverlayItemBytes) {
            return makeError(ErrorCode::OutOfRange,
                             std::format("콘텐츠 JSON 이 {} 바이트를 넘는다", content::kMaxOverlayItemBytes));
        }
        if (next.find(c.kind, c.id) == nullptr && next.size() >= content::kMaxOverlayItems) {
            return makeError(ErrorCode::OutOfRange,
                             std::format("오버레이 항목이 {}개를 넘는다", content::kMaxOverlayItems));
        }
        next.set(c.kind, c.id, c.value);
    }
    if (next == m_content->overlay()) {
        return {}; // 같은 값 — 바뀐 것이 없다
    }
    std::shared_ptr<const content::ContentDatabase> db;
    if (!next.empty()) {
        auto built = buildOverlaid(next);
        if (!built) {
            return std::unexpected(built.error());
        }
        db = std::move(*built);
    }
    const content::ContentDatabase& after = db ? *db : m_baseContent;

    // BehaviorGraph 가 바뀌면 그 그래프를 쓰는 개체의 상태 번호를 상태 id 로 옮긴다 (없어진 상태면 처음부터 — initial).
    // 번호가 같으면 쓰지 않는다 (changed 를 올리지 않게)
    if (c.kind == content::ContentKind::Behavior) {
        const content::BehaviorGraph* before = m_content->findBehavior(c.id);
        const content::BehaviorGraph* now = after.findBehavior(c.id);
        if (before != nullptr) {
            std::vector<std::pair<ecs::EntityId, u16>> moves; // 순회 중에는 쓰지 않는다
            for (auto [e, b] : m_registry.view<ecs::Read<comp::Behavior>>()) {
                if (b.graph.view() != c.id || b.state == comp::kBehaviorNotStarted) {
                    continue;
                }
                u16 mapped = comp::kBehaviorNotStarted;
                if (now != nullptr && b.state < before->states.size()) {
                    const std::string& name = before->states[b.state].id;
                    for (usize i = 0; i < now->states.size(); ++i) {
                        if (now->states[i].id == name) {
                            mapped = static_cast<u16>(i);
                            break;
                        }
                    }
                }
                if (mapped != b.state) {
                    moves.emplace_back(e, mapped);
                }
            }
            for (const auto& [e, state] : moves) {
                m_registry.write<comp::Behavior>(e).state = state;
            }
        }
    }
    const std::shared_ptr<const content::ContentDatabase> keep = m_overlaid; // 전파가 옛 정의를 읽는 동안 살려 둔다
    const content::ContentDatabase& previous = *m_content;
    m_overlaid = std::move(db);
    m_content = m_overlaid ? m_overlaid.get() : &m_baseContent;
    ++m_contentRevision;
    if (c.kind == content::ContentKind::Prefab && c.propagate) {
        propagatePrefabs(previous, *m_content);
    }
    syncScriptSystems();
    return {};
}

// Prefab 전파 (v0.12 ST-06-5, ADR-0158 3) — EditContent{Prefab, propagate} 가 콘텐츠를 바꾼 뒤 같은 명령 안에서. 정의
// (컴포넌트 · 태그) 가 바뀐 Prefab 의 개체마다 saveId 차례로: 개체 값 = 옛 Prefab 값인 필드만 새 값, 새로 생긴
// 컴포넌트는 붙이고, 없어진 컴포넌트는 개체 값이 옛 값과 모두 같을 때만 뗀다. 패치가 틀리면 (범위 · 경계) 그 컴포넌트만
// 그대로 — 결정적
void SimulationWorld::propagatePrefabs(const content::ContentDatabase& before, const content::ContentDatabase& after) {
    struct Change {
        const content::Prefab* old;
        const content::Prefab* now;
        std::map<std::string, std::pair<Json, Json>, std::less<>>
            canon; // 이름 → (옛 정규 값, 새 정규 값) — 없으면 null
    };
    const auto sameComponents = [](const content::Prefab& a, const content::Prefab& b) {
        if (a.components.size() != b.components.size() || a.tags != b.tags) {
            return false;
        }
        for (usize i = 0; i < a.components.size(); ++i) {
            if (a.components[i].name != b.components[i].name || a.components[i].value != b.components[i].value) {
                return false;
            }
        }
        return true;
    };
    std::map<std::string, Change, std::less<>> changed;
    for (const content::Prefab& p : before.prefabs()) {
        const content::Prefab* now = after.findPrefab(p.id);
        if (now == nullptr || sameComponents(p, *now)) {
            continue; // 없어진 Prefab 의 개체는 그대로 (출처 id 만 남는다)
        }
        Change ch{&p, now, {}};
        const auto canonOf = [&](const content::Prefab& pf, std::string_view name) -> Json {
            const content::PrefabComponent* pc = content::findPrefabComponent(pf, name);
            if (pc == nullptr) {
                return nullptr;
            }
            if (pc->opaque) {
                return pc->value;
            }
            const ecs::ComponentInfo* info = m_catalog.find(pc->stableId);
            auto c = info != nullptr ? content::canonicalComponentJson(*info, pc->value) : Expected<Json>(Json());
            return c ? *c : Json();
        };
        for (const content::Prefab* pf : {&p, now}) {
            for (const content::PrefabComponent& pc : pf->components) {
                if (content::tracksPrefabComponent(pc.name) && !ch.canon.contains(pc.name)) {
                    ch.canon.emplace(pc.name, std::make_pair(canonOf(p, pc.name), canonOf(*now, pc.name)));
                }
            }
        }
        changed.emplace(p.id, std::move(ch));
    }
    if (changed.empty()) {
        return;
    }
    std::vector<std::tuple<u64, ecs::EntityId, const Change*>> targets; // saveId 차례
    for (auto [e, src, per] : m_registry.view<ecs::Read<comp::PrefabSource>, ecs::Read<comp::Persistence>>()) {
        if (const auto it = changed.find(src.prefab.view()); it != changed.end()) {
            targets.emplace_back(per.saveId, e, &it->second);
        }
    }
    std::ranges::sort(targets, {}, [](const auto& t) { return std::get<0>(t); });
    for (const auto& [saveId, e, ch] : targets) {
        for (const auto& [name, values] : ch->canon) {
            const auto& [oldC, newC] = values;
            const content::PrefabComponent* now = content::findPrefabComponent(*ch->now, name);
            const content::PrefabComponent* old = content::findPrefabComponent(*ch->old, name);
            const bool opaque = (now != nullptr && now->opaque) || (old != nullptr && old->opaque);
            if (opaque) {
                Json& bag = m_opaque[saveId];
                if (!bag.is_object()) {
                    bag = Json::object();
                }
                const Json* inst = bag.contains(name) && bag[name].contains("value") ? &bag[name]["value"] : nullptr;
                if (inst != nullptr && old != nullptr && *inst == oldC) {
                    if (now == nullptr) {
                        bag.erase(name);
                    } else {
                        bag[name] = Json{{"version", 1}, {"value", newC}};
                    }
                } else if (inst == nullptr && old == nullptr && now != nullptr) {
                    bag[name] = Json{{"version", 1}, {"value", newC}};
                }
                if (bag.empty()) {
                    m_opaque.erase(saveId);
                }
                continue;
            }
            const ecs::StableId sid = now != nullptr ? now->stableId : old->stableId;
            const ecs::ComponentInfo* info = m_catalog.find(sid);
            if (info == nullptr) {
                continue;
            }
            ecs::ComponentPoolBase& pool = poolFor(*info);
            if (pool.contains(e)) {
                Json inst;
                info->writeJson(pool.getRaw(e), inst);
                if (now == nullptr) { // Prefab 에서 없어졌다 — 개체 값이 옛 값 그대로일 때만 뗀다
                    if (inst == oldC) {
                        (void)pool.remove(e);
                    }
                    continue;
                }
                if (old == nullptr || info->patchJson == nullptr) {
                    continue; // 개체가 먼저 더한 컴포넌트 — 오버라이드
                }
                const Json patch = content::followPatch(oldC, newC, inst);
                if (patch.empty()) {
                    continue;
                }
                void* raw = const_cast<void*>(pool.getRaw(e)); // NOLINT(cppcoreguidelines-pro-type-const-cast)
                if (info->stableId == ecs::stableIdOf<comp::Transform>) {
                    continue; // tracksPrefabComponent 가 막는다 — 자리는 개체의 것
                }
                if (auto r = info->patchJson(raw, patch, info->name); r) {
                    (void)pool.getRawForWrite(e, m_changeStamp);
                }
            } else if (old == nullptr && now != nullptr) { // 새로 생긴 컴포넌트 — 붙인다
                if (info->validateJson(newC, info->name)) {
                    void* raw = pool.emplaceDefaultRaw(e, m_changeStamp);
                    const auto r = info->readJson(raw, newC, info->name);
                    SBX_VERIFY(r.has_value(), "검증을 통과한 컴포넌트 값의 적용이 실패했다");
                }
            }
        }
        if (ch->old->tags != ch->now->tags) {
            if (const auto* tags = m_registry.tryRead<comp::Tags>(e); tags != nullptr && tags->set == ch->old->tags) {
                m_registry.write<comp::Tags>(e).set = ch->now->tags;
            }
        }
    }
}

void SimulationWorld::setScriptClock(script::ScriptClock scriptClock) noexcept {
    m_scriptClock = scriptClock;
    if (m_scriptSystems) {
        m_scriptSystems->setClock(scriptClock);
    }
}

void SimulationWorld::syncScriptSystems() {
    // 스크립트 오버레이 (v0.3 M5-T2, ADR-0066) 가 팩 바이트코드를 바꿨으면 어댑터를 다시 만든다. 이어진 트랩 · 꺼짐은
    // 옮긴다 — digest 가 같은 팩 (바뀌지 않은 팩) 의 시스템만 되살아난다 (ADR-0064 4 와 같은 규칙)
    const auto& programs = m_content->scriptPrograms();
    // client 시스템의 구독 종류 (복제 이벤트 — v0.10 RT-06-7 조각 2, ADR-0141). 서버는 client 시스템을 돌리지 않고
    // 그 구독만 본다 — 같은 콘텐츠라 클라이언트와 같은 표
    m_clientEventKinds = 0;
    if (programs) {
        for (const content::ScriptPackProgram& pp : programs->packs) {
            for (usize si = 0; si < pp.module.systems.size() && si < pp.events.size(); ++si) {
                if (pp.module.systems[si].domain != script::api::HostDomain::Client) {
                    continue;
                }
                for (const content::ScriptEventFilter& f : pp.events[si]) {
                    m_clientEventKinds |= 1u << f.kind;
                }
            }
        }
    }
    const bool want = programs && programs->systemCount(script::api::HostDomain::Server) > 0;
    if (want && m_scriptSystems && m_scriptSystems->programs() == programs) {
        return;
    }
    std::vector<script::ScriptSystemState> carried;
    if (m_scriptSystems) {
        carried = m_scriptSystems->state();
    }
    if (!want) {
        m_scriptSystems.reset();
        return;
    }
    // 새 것을 먼저 만들고 바꿔 낀다 — 옛 어댑터의 자리를 다시 쓰지 않아 "다시 만들었다" 가 포인터로도 보인다
    m_scriptSystems = std::make_unique<script::ScriptSystemAdapter>(programs);
    m_scriptSystems->setClock(m_scriptClock);
    for (const std::string& line : m_scriptSystems->restoreState(carried)) {
        log::info("script", "{}", line); // 바뀐 팩의 시스템은 새로 시작한다
    }
}

} // namespace sbx::sim
