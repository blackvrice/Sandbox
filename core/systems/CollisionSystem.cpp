// CollisionSystem (Stage 16). docs/05-WORLD.md 4.3.
//
// 1) 읽기 패스: core.collider 를 가진 엔티티마다 이웃(Stage 4 색인으로 후보를 찾고, 위치는 지금 Transform)과의
//    겹침을 모아 밀어낼 양을 계산한다 — 두 원이 겹친 깊이의 반씩, 서로 반대 방향. 정확히 같은 위치면
//    saveId 가 작은 쪽이 −x, 큰 쪽이 +x 로 (결정적).
//    색인은 이번 틱 Movement 전 위치라서, 후보 반경에 "이번 틱 최대 속도 × dt × 2" 를 더한다.
//    (15A) 후보 반경의 "상대 반지름" 은 이번 틱 항목의 가장 큰 반지름 (전에는 상한 kMaxColliderRadius 2) — 겹칠 수 있는
//    이웃은 모두 그 안에 있으므로 찾는 이웃 · 더하는 순서가 같고 결과도 같다. 후보가 수 배 준다.
// 2) 쓰기 패스: 모은 양을 더한 뒤 통행 불가 타일(moveCost 0)과 겹치면 밖으로 밀어내고 월드 경계로 자른다.
// 엔티티마다 자기 위치에만 쓰고, 읽기는 모두 1) 에서 끝나므로 순회 순서와 무관하다 (Jacobi 방식).
// (Phase 5C) 1) 은 Worker 와 나눠 계산한다 — 레지스트리는 읽기만, 쓰기는 2) 에서 호출 스레드가.
// (15A) 후보의 콜라이더 · 위치는 레지스트리 대신 이번 틱 항목 표(엔티티 index → 항목)에서 — 후보 대부분(풀)은
// 콜라이더가 없어 한 번의 배열 읽기로 거른다. 값은 같은 틱 같은 단계에 읽은 것이라 레지스트리 조회와 같다. 정밀 물리가
// 목표가 아니다 — 한 틱에 한 번, 반복하지 않는다. (v0.11 RT-06-4) layer · mask: 두 쪽 다 (내 layer & 상대 mask) ≠ 0 일
// 때만 겹친다. core.trigger 가 있는 쪽이 하나라도 있으면 겹쳐도 밀어내지 않는다 (트리거 — 겹침만, ADR-0150).
// (v0.11 RT-06-5) ctx.contacts 가 있으면 겹친 쌍 (작은 saveId, 큰) 을 모은다 — 항목마다 자기 목록에 (Worker 안전), 끝에
// 항목 차례로 합치고 (a, b) 로 정렬. 단계 16a (SimulationWorld) 가 지난 틱의 쌍과 비교해 Enter · Exit 를 낸다
// (ADR-0151).
// (ADR-0296) 원-원 · 원-타일 계산은 Dynamoryta 물리 SDK 바이너리 패키지 (dynamoryta/collision/Circle2D.hpp) — 식 · 연산
// 순서가 옮기기 전과 같아 결과가 비트 단위로 같다. 이웃 찾기 · layer/mask · 트리거 · 접촉 쌍 · Jacobi 순서는 여기 남는다.

#include <algorithm>
#include <cmath>
#include <vector>

#include <dynamoryta/collision/Circle2D.hpp>

#include "core/components/core/Identity.hpp"
#include "core/components/core/Movement.hpp"
#include "core/components/core/Transform.hpp"
#include "core/components/core/Velocity.hpp"
#include "core/path/PathGrid.hpp"
#include "core/systems/AiCommon.hpp"
#include "core/systems/AiSystems.hpp"
#include "core/world/SpatialIndex.hpp"
#include "foundation/job/JobSystem.hpp"

namespace sbx::sys {
namespace {

struct Item {
    ecs::EntityId entity;
    SaveId saveId;
    Vec2 position;
    comp::Collider collider;
    Vec2 push;
    bool trigger = false;                   // core.trigger (v0.11 RT-06-4) — 밀지도 밀리지도 않는다
    std::vector<sim::ContactPair> contacts; // 이 항목이 작은 쪽인 겹침 (ctx.contacts 가 있을 때만)
};

// 원(pos, r)을 통행 불가 타일 밖으로 — 계산은 Dynamoryta (dynamoryta::resolveCircleTiles, 타일은 (y, x) 오름차순으로 한 번씩,
// ADR-0296). 여기서는 "통행 불가" 만 정한다: 격자 안이고 moveCost 0. 경계 밖은 clampPoint 가 맡는다
bool solidTile(void* user, i32 x, i32 y) {
    const auto& grid = *static_cast<const world::WorldGrid*>(user);
    const Vec2i t{x, y};
    return grid.containsTile(t) && grid.moveCostAt(t) == 0;
}

Vec2 resolveTerrain(const world::WorldGrid& grid, Vec2 pos, f32 r) {
    return dynamoryta::resolveCircleTiles(pos, r, &solidTile, const_cast<world::WorldGrid*>(&grid));
}

} // namespace

ecs::AccessSet CollisionSystem::access() const {
    return ecs::AccessSet::declare()
        .read<comp::Collider, comp::Persistence, comp::Trigger, comp::Velocity>()
        .write<comp::Transform>();
}

void CollisionSystem::run(sim::SystemContext& ctx) {
    std::vector<Item> items;
    f32 maxSpeed2 = 0.f;
    f32 maxRadius = 0.f;
    for (auto [e, col, tr, id] :
         ctx.reg.view<ecs::Read<comp::Collider>, ecs::Read<comp::Transform>, ecs::Read<comp::Persistence>>()) {
        items.push_back(Item{e, id.saveId, tr.position, col, Vec2{}, ctx.reg.tryRead<comp::Trigger>(e) != nullptr, {}});
        maxRadius = std::max(maxRadius, col.radius);
        if (const comp::Velocity* v = ctx.reg.tryRead<comp::Velocity>(e)) {
            maxSpeed2 = std::max(maxSpeed2, v->value.lengthSquared());
        }
    }
    if (items.empty()) {
        return;
    }
    // 엔티티 index → 항목 번호 + 1 (0 = 콜라이더 없음). 이 단계에서는 구조 변경이 없어 index 가 바뀌지 않는다
    std::vector<u32> itemOf(ctx.reg.slotCount(), 0u);
    for (usize i = 0; i < items.size(); ++i) {
        itemOf[items[i].entity.index()] = static_cast<u32>(i + 1);
    }
    const f32 margin = 2.f * std::sqrt(maxSpeed2) * ctx.dt + 0.01f;

    // 1) 읽기 패스 — 항목마다 자기 push 에만 쓰므로 Worker 와 나눠도 결과가 같다 (D5)
    const auto readPass = [&](Item& it) {
        const f32 queryR = it.collider.radius + maxRadius + margin;
        ctx.spatial.forEachInRadius(it.position, queryR, [&](const world::SpatialEntry& c) {
            if (c.entity == it.entity) {
                return;
            }
            const u32 k = c.entity.index() < itemOf.size() ? itemOf[c.entity.index()] : 0u;
            if (k == 0 || items[k - 1].entity != c.entity) {
                return;
            }
            const Item& o = items[k - 1];
            if ((it.collider.layer & o.collider.mask) == 0 || (o.collider.layer & it.collider.mask) == 0) {
                return;
            }
            // 겹침 깊이의 반을 밀어낸다 (dynamoryta::circleOverlapPush — 같은 위치면 saveId 가 작은 쪽이 −x, ADR-0296)
            const dynamoryta::CircleOverlap ov = dynamoryta::circleOverlapPush(
                it.position, it.collider.radius, it.saveId, o.position, o.collider.radius, c.saveId);
            if (!ov.overlapping) {
                return;
            }
            if (ctx.contacts != nullptr && it.saveId < o.saveId) {
                it.contacts.push_back(sim::ContactPair{it.saveId, o.saveId, it.trigger || o.trigger});
            }
            if (it.trigger || o.trigger) {
                return; // 트리거 — 밀어내지 않는다 (겹침만 — 16a 의 trigger 이벤트)
            }
            it.push = it.push + ov.push;
        });
    };
    parallelFor(ctx.jobs, items.size(), 256, [&](usize begin, usize end) {
        for (usize i = begin; i < end; ++i) {
            readPass(items[i]);
        }
    });

    if (ctx.contacts != nullptr) {
        for (const Item& it : items) {
            ctx.contacts->insert(ctx.contacts->end(), it.contacts.begin(), it.contacts.end());
        }
        std::sort(ctx.contacts->begin(), ctx.contacts->end(), [](const sim::ContactPair& x, const sim::ContactPair& y) {
            return x.a != y.a ? x.a < y.a : x.b < y.b;
        });
    }

    // 2) 쓰기 패스 — 지형 밀어내기 계산은 항목마다 독립 (Worker 와 나눈다, 15A), 레지스트리 쓰기는 호출 스레드가
    // 순서대로
    std::vector<Vec2> finalPos(items.size());
    parallelFor(ctx.jobs, items.size(), 256, [&](usize begin, usize end) {
        for (usize i = begin; i < end; ++i) {
            const Item& it = items[i];
            finalPos[i] = ctx.grid.clampPoint(resolveTerrain(ctx.grid, it.position + it.push, it.collider.radius));
        }
    });
    for (usize i = 0; i < items.size(); ++i) {
        if (!(finalPos[i] == items[i].position)) {
            ctx.reg.write<comp::Transform>(items[i].entity).position = finalPos[i];
        }
    }
}

} // namespace sbx::sys
