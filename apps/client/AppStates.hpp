#pragma once
// 게임 앱의 상태 기계 · 프레임 구간 시간 (APP-B-02 조각 3 — Application 에서 꺼냄, ADR-0251). UI · 창을 모른다 (게임 런타임).
//
//   Boot → MainMenu → Connecting → InWorld(Play|Edit) → Shutdown
//
// 상태 전이는 요청만 받고 프레임 끝에서 적용한다 (프레임 중간에 상태가 바뀌어 반쯤 다른 상태로 도는 일이 없게).

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "foundation/types/Error.hpp"
#include "foundation/types/Types.hpp"
#include "platform/common/PlatformEvent.hpp"

namespace sbx::client {

enum class AppState : u8 { Boot = 0, MainMenu, Connecting, InWorld, Shutdown };
enum class WorldMode : u8 { Play = 0, Edit };

[[nodiscard]] std::string_view appStateName(AppState s) noexcept;
// 허용된 전이: Boot→MainMenu · MainMenu→Connecting · Connecting→InWorld|MainMenu · InWorld→MainMenu,
// 그리고 Shutdown 이 아닌 모든 상태 → Shutdown. 같은 상태로의 전이는 없다.
[[nodiscard]] bool transitionAllowed(AppState from, AppState to) noexcept;

// 지금 상태 · 다음 프레임 경계의 요청 · 월드 모드. 전이의 부수 효과 (저장 · 정리) 는 앱이 applyPending 의 결과로 한다
class AppStateMachine {
public:
    [[nodiscard]] AppState state() const noexcept { return m_state; }
    [[nodiscard]] WorldMode mode() const noexcept { return m_mode; }
    [[nodiscard]] bool pending() const noexcept { return m_pending.has_value(); }
    // 다음 프레임 경계에서 바꿀 상태. 허용되지 않은 전이는 오류. Shutdown 요청은 다른 요청보다 우선한다.
    Expected<void> request(AppState next);
    // InWorld 안에서만 (Play ↔ Edit)
    Expected<void> setWorldMode(WorldMode mode);
    // 요청이 있으면 적용하고 새 상태를 돌려준다 (기록을 남긴다)
    std::optional<AppState> applyPending();

private:
    AppState m_state = AppState::Boot;
    std::optional<AppState> m_pending;
    WorldMode m_mode = WorldMode::Play;
};

// 프레임 구간별 CPU 시간 (ms, 최근 0.5 초 평균). 제목 줄 · --console 로그 · 헤드리스 끝 요약에 쓴다 (MANUAL-QA 8A)
struct FrameTimings {
    f64 frameMs = 0;    // 프레임 사이 실제 시간 (fps = 1000 / frameMs)
    f64 worldMs = 0;    // IWorldSession::update (받은 스냅숏 적용, 헤드리스 로컬 서버면 틱 실행 포함)
    f64 extractMs = 0;  // IWorldSession::extract
    f64 renderMs = 0;   // IFrameRenderer::render (기록 · 제출 · Present, GPU 대기 포함)
    u64 frames = 0;     // 이 평균에 들어간 프레임 수
    f64 p99FrameMs = 0; // 상위 1% 프레임 시간 (1% Low FPS = 1000 / p99FrameMs)
    f64 p999FrameMs = 0; // 상위 0.1% 프레임 시간 (0.1% Low FPS = 1000 / p999FrameMs)
};

// 구간 시간 모으기: 창 (0.5 초) 마다 평균을 recent 로, 전체 합 · 프레임 시간 표본 (상위 % — 6 만 개까지) 은 total 로
class FrameTimingStats {
public:
    void add(f64 frameS, f64 worldS, f64 extractS, f64 renderS);
    [[nodiscard]] const FrameTimings& recent() const noexcept { return m_recent; }
    [[nodiscard]] FrameTimings total() const noexcept;

private:
    FrameTimings m_windowSum;
    f64 m_windowSeconds = 0;
    FrameTimings m_recent;
    FrameTimings m_total;
    mutable std::vector<f64> m_frameSamplesMs; // total 이 nth_element 로 순서를 바꾼다 (값은 그대로)
};

// 이벤트 한 줄 설명 (--log-input)
[[nodiscard]] std::string describeEvent(const platform::PlatformEvent& e);

} // namespace sbx::client
