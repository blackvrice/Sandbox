#pragma once
// Registry — Cytoryta ECS SDK 의 World (ADR-0295) 에 Genesyra 이름 몇 개를 더한다.
// 엔티티 · 컴포넌트 · 리소스 · 틱 로그 · 구조 잠금 · 접근 가드 · 풀 조회는 모두 cytoryta::World 그대로다.
#include <memory>
#include <cytoryta/world/World.hpp>
#include "core/ecs/AccessSet.hpp"
#include "core/ecs/ComponentPool.hpp"
#include "core/ecs/EntityManager.hpp"
#include "core/ecs/View.hpp"
#include "foundation/assert/Assert.hpp"

namespace sbx::ecs {

class Registry : public cytoryta::World {
public:
    Registry() = default;
    Registry(Registry&&) noexcept = default;
    Registry& operator=(Registry&&) noexcept = default;
    Registry(const Registry&) = delete;
    Registry& operator=(const Registry&) = delete;
    ~Registry() = default;

    template <Component T>
    [[nodiscard]] const T* tryRead(EntityId e) const noexcept {
        return tryGet<T>(e);
    }
    template <Component T>
    [[nodiscard]] const T& read(EntityId e) const noexcept {
        return get<T>(e);
    }
    // 같은 typeId 의 풀이 이미 있으면 그것을 돌려준다 (DynamicComponentPool · 카탈로그)
    ComponentPoolBase& adoptPool(std::unique_ptr<ComponentPoolBase> pool) { return pools().adopt(std::move(pool)); }
    [[nodiscard]] const AccessSet* accessGuard() const noexcept { return structuralState().accessGuard(); }
};

class StructuralLockGuard {
public:
    explicit StructuralLockGuard(Registry& r) noexcept : m_registry(r) { m_registry.lockStructure(); }
    ~StructuralLockGuard() { m_registry.unlockStructure(); }
    StructuralLockGuard(const StructuralLockGuard&) = delete;
    StructuralLockGuard& operator=(const StructuralLockGuard&) = delete;

private:
    Registry& m_registry;
};

} // namespace sbx::ecs
