#pragma once
// 불변식 검사. docs/12-CODING-STANDARDS.md 5장.
//
//   SBX_ASSERT(cond, "msg")  Debug(또는 SBX_ENABLE_ASSERTS=1)에서만 평가. Release 에서는 cond 를 평가하지 않는다.
//   SBX_VERIFY(cond, "msg")  항상 평가. 실패하면 로그 후 중단.
//
// 외부 입력(파일·네트워크·콘텐츠)의 오류를 assert 로 처리하지 않는다 — Expected<T> 를 쓴다.
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
// Sandbox 빌드가 SBX_ENABLE_ASSERTS 를 정했으면 그 값을 Axiontela 에도 준다
#if defined(SBX_ENABLE_ASSERTS) && !defined(AXIONTELA_ENABLE_ASSERTS)
#define AXIONTELA_ENABLE_ASSERTS SBX_ENABLE_ASSERTS
#endif
#include <axiontela/diagnostics/Assert.hpp>
#ifndef SBX_ENABLE_ASSERTS
#define SBX_ENABLE_ASSERTS AXIONTELA_ENABLE_ASSERTS
#endif
#define SBX_ASSERT(cond, msg) AXIONTELA_ASSERT(cond, msg)
#define SBX_VERIFY(cond, msg) AXIONTELA_VERIFY(cond, msg)
namespace sbx {
using axiontela::AssertHandler;
using axiontela::AssertInfo;
using axiontela::setAssertHandler;
namespace detail {
using axiontela::detail::assertFailed;
} // namespace detail
} // namespace sbx
