#pragma once
// 로그. 카테고리는 모듈 이름("core", "net", "render" …)을 쓴다.
//
//   sbx::log::info("net", "client {} connected", clientId);
//
// 스레드 안전. 시뮬레이션 핫 경로에서는 레벨 검사가 먼저 일어나므로 꺼진 레벨의 포맷 비용이 없다.
// 구현은 Axiontela 바이너리 패키지 — 여기서는 Genesyra 이름 (sbx::) 으로 전달만 한다 (ADR-0292).
#include <axiontela/diagnostics/Log.hpp>
namespace sbx::log {
using namespace axiontela::log; // 로그 상태는 하나 — Axiontela 의 것
} // namespace sbx::log
