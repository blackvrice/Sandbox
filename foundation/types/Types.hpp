#pragma once
// 고정 폭 정수 별칭. 엔진 전역에서 이 이름을 쓴다 (docs/12-CODING-STANDARDS.md 2장).
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/base/Types.hpp>
namespace sbx {
using axiontela::f32;
using axiontela::f64;
using axiontela::i16;
using axiontela::i32;
using axiontela::i64;
using axiontela::i8;
using axiontela::u16;
using axiontela::u32;
using axiontela::u64;
using axiontela::u8;
using axiontela::usize;
} // namespace sbx
