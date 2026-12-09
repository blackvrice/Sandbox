#pragma once
// 2D 벡터. 월드 좌표는 float (docs/05-WORLD.md 1장), 타일·청크 좌표는 int32 (Vec2i).
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/math/Vec2.hpp>
#include "foundation/types/Types.hpp"
namespace sbx {
using axiontela::Vec2;
using axiontela::Vec2i;
} // namespace sbx
