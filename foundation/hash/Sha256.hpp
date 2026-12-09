#pragma once
// SHA-256 (FIPS 180-4) — 게임 패키지의 파일 · 다이제스트 (v0.2 M5-T2, ADR-0054, docs/09-SERIALIZATION.md 9장).
// 보안 경계가 아니라 무결성 · 동일성 확인용이다 (서명은 [계획] — v0.6 Hub). 시뮬레이션은 쓰지 않는다 (지문은 FNV-1a).
//
//   Sha256 h;  h.update(bytes);  h.update(more);  const Sha256Digest d = h.finish();   toHex(d) = 소문자 64 글자
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/utility/Sha256.hpp>
#include "foundation/types/Types.hpp"
namespace sbx {
using axiontela::isSha256Hex;
using axiontela::Sha256;
using axiontela::sha256;
using axiontela::Sha256Digest;
using axiontela::toHex;
} // namespace sbx
