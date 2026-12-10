#pragma once
// 컴포넌트 풀 (페이지 sparse set) — Cytoryta ECS SDK (ADR-0295). 순서 · swap-and-pop 제거는 Genesyra 와 같다.
#include <cytoryta/storage/ComponentPool.hpp>
#include "core/ecs/Component.hpp"
#include "core/ecs/EntityId.hpp"
#include "core/simulation/SimConstants.hpp"
#include "foundation/types/Error.hpp"

namespace sbx::ecs {
using sim::Tick;
using cytoryta::ComponentPool;
using cytoryta::ComponentPoolBase;
using cytoryta::ComponentPoolInfo;
} // namespace sbx::ecs
