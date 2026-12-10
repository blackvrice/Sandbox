#pragma once
// 뷰 접근 토큰 — Cytoryta ECS SDK (ADR-0295). registry.view<Write<A>, Read<B>, Exclude<C>>() 는 cytoryta::Query 를 돌려준다:
//   for (auto [e, a, b] : view)   · view.each([](EntityId e, A& a, const B& b) {...})  · view.count()
// 차이: each 는 도는 동안 구조를 잠근다 (구조 변경은 EntityCommandBuffer 로). range-for 는 잠그지 않는다.
#include <cytoryta/query/Access.hpp>
#include <cytoryta/query/Query.hpp>
#include "core/ecs/ComponentPool.hpp"

namespace sbx::ecs {
using cytoryta::Exclude;
using cytoryta::Read;
using cytoryta::Write;
} // namespace sbx::ecs
