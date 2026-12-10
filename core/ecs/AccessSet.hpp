#pragma once
// 시스템 접근 선언 — Cytoryta ECS SDK (ADR-0295). Debug 에서 World 가 선언 밖 접근을 단언한다 (v0.12 RT-06-11).
#include <cytoryta/component/AccessSet.hpp>
#include "core/ecs/Component.hpp"

namespace sbx::ecs {
using cytoryta::AccessSet;
} // namespace sbx::ecs
