#pragma once
// 컴포넌트 선언 — Cytoryta ECS SDK (ADR-0295). 이름 규칙 · stableId (FNV-1a 64) · 플래그 비트는 Genesyra 와 같다.
//   SBX_COMPONENT(Type, "core.transform", 1, ComponentFlags::Persistent)  →  cytoryta::ComponentTraits<Type> 특수화
// 월드에 하나인 상태 컴포넌트 (defineState, ADR-0139) 는 ComponentFlags::Singleton (옛 이름 WorldState, 같은 비트 1<<7).
#include <cytoryta/component/Component.hpp>
#include "foundation/hash/Fnv1a.hpp"
#include "foundation/types/Types.hpp"

namespace sbx::ecs {
using cytoryta::Component;
using cytoryta::ComponentFlags;
using cytoryta::ComponentTraits;
using cytoryta::ComponentTypeId;
using cytoryta::componentTypeId;
using cytoryta::effectiveFlags;
using cytoryta::hasFlag;
using cytoryta::isValidComponentName;
using cytoryta::kInvalidComponentTypeId;
using cytoryta::StableId;
using cytoryta::stableIdOf;

namespace detail {
using cytoryta::detail::allocateComponentTypeId;
} // namespace detail
} // namespace sbx::ecs

#define SBX_COMPONENT(Type, Name, Version, DeclaredFlags) CYTORYTA_COMPONENT(Type, Name, Version, DeclaredFlags)
