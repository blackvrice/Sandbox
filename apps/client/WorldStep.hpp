#pragma once
// 게임 프레임의 월드 진행 · 세션 흐름 (APP-B-02 조각 5 — Application 에서 꺼냄, ADR-0257). UI · 창 · 제작 코드를 모른다 (게임 런타임).
//
//   stepWorld       InWorld 한 프레임: 관심 영역 = 카메라가 보는 곳 → update(dt) → client 스크립트 소리 이벤트 (세기 · 기록만 —
//                   v0.5 M2-T6) → RenderWorld 를 비우고 다시 채운다. 오버레이 (끄는 박스 · 에디터 자리) 는 부른 쪽이 뒤에 더한다
//   advanceSession  프레임 끝: 세션 상태로 다음 상태를 요청한다 — 접속 · 월드 실패면 Shutdown (돌려준 글자 = 실패 — 앱이 기록 ·
//                   종료 코드 1), MainMenu → Connecting (세션이 있으면 메뉴를 거치지 않는다), Connecting · 준비됨 → InWorld.
//                   요청이 이미 있으면 아무것도 하지 않는다

#include <optional>
#include <string>

#include "apps/client/AppStates.hpp"
#include "apps/client/WorldSession.hpp"
#include "foundation/types/Types.hpp"
#include "render/renderer/Camera2D.hpp"
#include "render/renderer/RenderWorld.hpp"

namespace sbx::client {

struct WorldStepResult {
    f64 worldS = 0;     // update (스냅숏 적용 · 헤드리스 로컬 서버면 틱 실행 포함) — FrameTimingStats 의 월드
    f64 extractS = 0;   // reset + extract — 추출
    u64 scriptSounds = 0; // 이번 프레임의 client 스크립트 소리 이벤트
};

WorldStepResult stepWorld(IWorldSession& world, render::RenderWorld& out, const render::Camera2D& camera, f64 dt);

std::optional<std::string> advanceSession(AppStateMachine& states, const IWorldSession& world);

} // namespace sbx::client
