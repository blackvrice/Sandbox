#pragma once
// 게임의 월드 프레임 (APP-B-02 조각 6 — Application 에서 꺼냄, ADR-0258). 게임 런타임 — UI · 창 · 에디터를 모른다.
// 조각 4 · 5 의 부품 (CameraControl · BoxSelect · PlayInput · stepWorld) 과 그 상태 (RenderWorld · 자세히 보기 · 구간 시간 ·
// 스크립트 소리 수) 와 게임 엔진 키 (GameKeys) 를 한 곳에 둔다. 게임 앱 · Studio 가 같은 것을 같은 차례로 부른다:
//
//   syncViewport → input (카메라 → 쥔 행동 → 게임 키 → 클릭 (Studio 에디터 훅 · 없으면 박스 선택) → 격자 · 자세히 → 휠 → 시뮬레이션 키)
//   → step (stepWorld + 끄는 박스) → (앱이 그린다) → addTimings
//
// Studio 의 키 (에디터 툴 · 되돌리기 · 초점 · 빠른 저장 · 패널) 는 앱 쪽에 남는다.

#include <functional>
#include <map>
#include <optional>
#include <string>

#include "apps/client/AppStates.hpp"
#include "apps/client/WorldControls.hpp"
#include "apps/client/WorldSession.hpp"
#include "apps/client/WorldStep.hpp"
#include "platform/common/ActionMap.hpp"
#include "platform/common/InputSystem.hpp"
#include "platform/common/PlatformEvent.hpp"
#include "render/renderer/RenderWorld.hpp"

namespace sbx::client {

// 게임 프레임이 읽는 엔진 키 (ActionId 는 이름 순 번호 — 맵이 바뀌면 다시 찾는다)
struct GameKeys {
    std::optional<platform::ActionId> quit;   // app.quit
    std::optional<platform::ActionId> escape; // app.cancel (Esc — 선택 해제 · 쥔 행동 놓기 · 편집기 취소)
    std::optional<platform::ActionId> panUp, panDown, panLeft, panRight, drag, cameraReset;
    std::optional<platform::ActionId> select, selectAdd; // editor.select · editor.select_add (점 · 박스 선택 · 행동 클릭)
    std::optional<platform::ActionId> pause, step, faster, slower;
    std::optional<platform::ActionId> toggleGrid, toggleDetails;

    void lookup(const platform::ActionMap& map);
};

// 그 프레임의 월드 입력
struct GameWorldInput {
    const platform::ActionState* keys = nullptr;       // 엔진 키 상태 (앱이 이 프레임에 update)
    const platform::ActionMap* engine = nullptr;       // 엔진 키 맵 (게임 키의 겹침 · 덮어쓰기)
    const platform::InputState* downstream = nullptr;  // UI 가 쓰지 않은 입력 (마우스는 창 논리 좌표)
    f32 contentScale = 1.f;                            // 논리 좌표 → 프레임버퍼 픽셀
    bool menuOpen = false;                             // 게임 UI 메뉴가 열려 있다 (게임 키 Context)
    bool hasPointer = true;                            // 커서가 게임 화면 위 (UI 창이 마우스를 쓰지 않는다)
    f64 dt = 0;
};

// 클릭을 가져가는 쪽 (Studio 에디터) — 있으면 박스 선택 대신 부른다. true = 제목 줄을 다시
using WorldPointerHook = std::function<bool(render::Camera2D& cam, Vec2 mousePx)>;

struct GameWorldInputResult {
    bool titleDirty = false;                                     // 선택 · 일시정지 · 속도가 바뀌었다
    std::optional<std::map<std::string, std::string>> actionKeys; // 행동 키 이름표가 바뀌었다 ("행동" 창)
};

class GameWorldFrame {
public:
    void lookupKeys(const platform::ActionMap& map) { m_keys.lookup(map); }
    // 엔진 맵이 바뀌었다 (키 다시 묶기) — 키를 다시 찾고 게임 키를 다음 프레임에 다시 만든다
    void keysChanged(const platform::ActionMap& map) {
        m_keys.lookup(map);
        m_playInput.invalidate();
    }
    [[nodiscard]] const GameKeys& keys() const noexcept { return m_keys; }

    // 카메라 뷰포트 = 프레임버퍼 (0 이면 1)
    void syncViewport(platform::Extent2D framebuffer);
    // 월드 입력 한 프레임. armedAction = 쥐고 있는 PlayerAction (비면 없음 — 왼쪽 클릭 = 그 행동, Esc = 놓기). pointer = Studio 에디터
    // (비었으면 박스 선택)
    GameWorldInputResult input(IWorldSession& world, const GameWorldInput& in, std::string& armedAction,
                               const WorldPointerHook& pointer = {});
    // 월드 진행 · 추출 (stepWorld). boxOverlay = 끄는 박스를 그린다 (에디터가 없을 때 — 있으면 에디터가 제 오버레이를 그 뒤에)
    WorldStepResult step(IWorldSession& world, f64 dt, bool boxOverlay);
    void addTimings(f64 realDt, const WorldStepResult& step, f64 renderS) {
        m_stats.add(realDt, step.worldS, step.extractS, renderS);
    }

    // 자세히 보기 (선택한 개체의 감지 반경 · 경로 — V · 보기 메뉴). 바뀌면 세션에 알린다
    void setDetailOverlay(IWorldSession& world, bool on);
    [[nodiscard]] bool detailOverlay() const noexcept { return m_detailOverlay; }

    [[nodiscard]] render::RenderWorld& renderWorld() noexcept { return m_renderWorld; }
    [[nodiscard]] const render::RenderWorld& renderWorld() const noexcept { return m_renderWorld; }
    [[nodiscard]] render::Camera2D& camera() noexcept { return m_renderWorld.camera; }
    [[nodiscard]] const render::Camera2D& camera() const noexcept { return m_renderWorld.camera; }
    [[nodiscard]] const FrameTimingStats& stats() const noexcept { return m_stats; }
    [[nodiscard]] const platform::ActionMap& playKeys() const noexcept { return m_playInput.map(); } // 팩 게임 키 ("키" 창)
    [[nodiscard]] u64 scriptSoundEvents() const noexcept { return m_scriptSounds; }

private:
    GameKeys m_keys;
    render::RenderWorld m_renderWorld;
    CameraControl m_camera; // 처음 자리 · Home · 이동 · 끌기 · 휠
    BoxSelect m_boxSelect;  // 8B 점 · 박스 선택 (에디터가 없을 때)
    PlayInput m_playInput;  // 팩 게임 키 · 입력 Context · 트리거 · 스크립트 입력
    bool m_detailOverlay = true;
    FrameTimingStats m_stats;
    u64 m_scriptSounds = 0; // client 스크립트의 소리 이벤트 수 (v0.5 M2-T6 — 출력은 v0.6)
};

} // namespace sbx::client
