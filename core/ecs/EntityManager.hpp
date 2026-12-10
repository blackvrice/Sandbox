#pragma once
// EntityManager — Cytoryta ECS SDK (ADR-0295). 슬롯 LIFO 재사용 · generation · 소진 슬롯 퇴역은 Genesyra 와 같다.
#include <cytoryta/entity/EntityManager.hpp>
#include "core/ecs/EntityId.hpp"

namespace sbx::ecs {
using cytoryta::EntityManager;
} // namespace sbx::ecs
