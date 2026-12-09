#pragma once
// 세대(generation) 핸들. 슬롯이 재사용되면 generation 이 바뀌어 옛 핸들이 무효가 된다.
// 엔티티 이외의 자원(에셋, GPU 리소스, 렌더 리소스)이 공통으로 쓴다. EntityId 는 02-ECS 2장의 전용 타입.
//
// Tag 는 서로 다른 자원의 핸들이 섞이지 않게 하는 빈 타입이다:
//   using TextureHandle = sbx::Handle<struct TextureTag>;
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/base/Handle.hpp>
#include "foundation/types/Types.hpp"
namespace sbx {
using axiontela::Handle;
} // namespace sbx
