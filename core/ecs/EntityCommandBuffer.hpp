#pragma once
// EntityCommandBuffer — Cytoryta ECS SDK 의 CommandBuffer (ADR-0295) 를 Genesyra 형식으로 감싼다.
// 의미는 같다: 기록 순서 적용 · 같은 버퍼 안 생성→파괴 상쇄 · 죽은 대상 건너뜀. 구조 잠금 중 apply 는 VERIFY.
#include <utility>
#include <vector>
#include <cytoryta/command/CommandBuffer.hpp>
#include "core/ecs/Registry.hpp"
#include "foundation/assert/Assert.hpp"

namespace sbx::ecs {

using PendingEntity = cytoryta::DeferredEntity;
using EntityRef = cytoryta::CommandTarget;

struct EcbApplyStats {
    usize created = 0;
    usize destroyed = 0;
    usize emplaced = 0;
    usize removed = 0;
    usize cancelled = 0; // 같은 ECB 안에서 생성→파괴되어 상쇄된 엔티티
    usize skipped = 0;   // 죽은 대상에 대한 명령
};

class EntityCommandBuffer {
public:
    [[nodiscard]] PendingEntity createEmpty() { return m_buffer.create(); }
    void destroy(EntityRef target) { m_buffer.destroy(target); }
    template <Component T>
    void emplace(EntityRef target, T value) {
        m_buffer.add<T>(target, std::move(value));
    }
    template <Component T>
    void remove(EntityRef target) {
        m_buffer.remove<T>(target);
    }

    EcbApplyStats apply(Registry& registry, std::vector<EntityId>* resolvedOut = nullptr) {
        SBX_VERIFY(!registry.structureLocked(), "ECB 는 구조 잠금이 풀린 동기화 지점에서 적용한다");
        auto r = m_buffer.apply(registry, resolvedOut);
        SBX_VERIFY(r.has_value(), "ECB 적용 실패");
        const cytoryta::CommandApplyStats& s = *r;
        return EcbApplyStats{s.created, s.destroyed, s.added, s.removed, s.cancelled, s.skipped};
    }

    [[nodiscard]] bool empty() const noexcept { return m_buffer.empty(); }
    [[nodiscard]] usize commandCount() const noexcept { return m_buffer.commandCount(); }
    void clear() noexcept { m_buffer.clear(); }

private:
    cytoryta::CommandBuffer m_buffer;
};

} // namespace sbx::ecs
