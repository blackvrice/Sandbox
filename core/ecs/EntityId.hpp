#pragma once
// EntityId — Cytoryta ECS SDK (ADR-0295). 구현은 <cytoryta/entity/EntityId.hpp>: [generation:32 | index:32], 무효 = ~0.
// 이 헤더는 sbx::ecs 이름만 잇는다 (std::hash 도 Cytoryta 가 제공한다).
#include <cytoryta/entity/EntityId.hpp>
#include "foundation/types/Types.hpp"

namespace sbx::ecs {
using cytoryta::EntityId;
using cytoryta::kNullEntity;
} // namespace sbx::ecs
