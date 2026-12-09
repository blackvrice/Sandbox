#pragma once
// 복구 가능한 실패의 표현. docs/12-CODING-STANDARDS.md 5장.
//
// - 프로그래머 오류(불변식 위반)는 SBX_ASSERT 로.
// - 외부 입력(파일, 네트워크, 콘텐츠)의 실패는 반드시 Expected<T> 로 돌려준다.
// - 엔진 코드는 예외를 던지지 않는다. 서드파티 예외는 경계에서 잡아 Error 로 바꾼다.
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/base/Error.hpp>
#include "foundation/types/Types.hpp"
namespace sbx {
using axiontela::Error;
using axiontela::ErrorCode;
using axiontela::errorCodeName;
using axiontela::Expected;
using axiontela::makeError;
// 와이어 · 세이브 범위 검사 상한 — Axiontela 가 끝에 추가한 코드 (Timeout · Cancelled · OutOfMemory · SystemError) 를
// 받아들이지 않도록 Genesyra 자신의 값으로 고정한다 (axiontela::kLastErrorCode 를 쓰지 않는다). 올리면 08-NETWORK 의 버전도 올린다.
inline constexpr ErrorCode kLastErrorCode = ErrorCode::RateLimited;
} // namespace sbx
