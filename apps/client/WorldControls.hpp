#pragma once
// 월드 입력 부품 (APP-B-02 조각 4 — Application 에서 꺼냄, ADR-0252). 게임 런타임 — UI · 창 · 에디터를 모른다. 앱은 엔진 키 (ActionMap) 를
// 읽어 그 프레임의 눌림을 넘긴다.
//
//   CameraControl  처음 자리 (game.camera_start — 월드마다 한 번 · 없으면 월드 전체에 맞춤) · Home · 키 이동 · 끌기 · 휠 확대 (v0.2 M3-T3 · 8A)
//   BoxSelect      왼쪽 누름 → 4 px 넘게 끌면 박스 · 아니면 점, 떼는 순간 세션에 (Shift = 더하기) · Esc 해제 · 끄는 박스 그리기 (8B)
//   PlayInput      팩 게임 키 (play.* — ADR-0049): 바인딩 · 행동이 바뀌면 다시, 입력 Context 로 거르기 (RT-06-8) · 트리거 시계 (RT-06-13),
//                  client 스크립트 입력 (v0.5 M2-T6), play.action.<id> → 커서 자리 PlayerAction

#include <map>
#include <optional>
#include <string>

#include "apps/client/PlayKeys.hpp"
#include "apps/client/WorldSession.hpp"
#include "platform/common/ActionMap.hpp"
#include "platform/common/InputSystem.hpp"
#include "render/renderer/RenderWorld.hpp"

namespace sbx::client {

// 그 프레임의 카메라 입력 (엔진 키 — 앱이 ActionState 로 읽는다). 마우스는 프레임버퍼 픽셀
struct CameraInput {
    bool reset = false; // camera.reset (Home) 을 이 프레임에 눌렀다
    bool panUp = false, panDown = false, panLeft = false, panRight = false;
    bool drag = false; // camera.drag 가 눌려 있다
    Vec2 mouseDeltaPx;
    f64 dt = 0;
};

class CameraControl {
public:
    // 처음 자리 · Home · 키 이동 · 끌기 (휠은 zoom — 클릭 처리 뒤에)
    void update(render::Camera2D& cam, const IWorldSession& world, const CameraInput& in);
    static void zoom(render::Camera2D& cam, Vec2 mousePx, f32 wheel);

private:
    bool m_fitted = false;
    std::optional<u32> m_startGeneration; // game.camera_start 를 맞춘 월드 (generation)
};

class BoxSelect {
public:
    // start = 선택 (editor.select) · 더하기 (editor.select_add) 를 이 프레임에 눌렀다, held = 둘 중 하나가 눌려 있다,
    // cancel = Esc. 세션에 보냈으면 true (제목 줄을 다시)
    bool update(IWorldSession& world, const render::Camera2D& cam, Vec2 mousePx, bool startPlain, bool startAdditive,
                bool held, bool cancel);
    // 끌고 있는 박스 (화면 사각형 → 월드) — 박스가 아니면 아무것도
    void drawOverlay(render::RenderWorld& rw) const;

private:
    bool m_selecting = false;
    bool m_additive = false;
    bool m_boxing = false;
    Vec2 m_start{}; // 프레임버퍼 픽셀
    Vec2 m_now{};
};

class PlayInput {
public:
    // 한 프레임. engine = 엔진 키 맵 (겹침 경고 · 덮어쓰기), downstream = UI 가 쓰지 않은 입력, hasPointer = 커서가 게임 화면 위.
    // 행동 키 이름표 (PlayerAction id → "Q") 가 바뀌었으면 새 표를 돌려준다 (게임 키가 없어지면 빈 표)
    std::optional<std::map<std::string, std::string>> update(IWorldSession& world, const platform::ActionMap& engine,
                                                             const platform::InputState& downstream, bool menuOpen, f64 dt,
                                                             const render::Camera2D& cam, Vec2 mousePx, bool hasPointer);
    // 엔진 맵이 바뀌었다 — 다음 프레임에 게임 키를 다시 만든다 (팩 기본 + play.* 덮어쓰기)
    void invalidate() noexcept { m_signature.clear(); }
    [[nodiscard]] const platform::ActionMap& map() const noexcept { return m_keys.map; }

private:
    PlayKeys m_keys;
    platform::ActionState m_state;
    PlayGate m_gate;       // 입력 Context 로 거른 게임 키 (v0.10 RT-06-8 조각 2)
    f64 m_clock = 0.0;     // 월드 입력 프레임 시계 (초 — 트리거, v0.12 RT-06-13)
    std::string m_signature; // 팩 바인딩 · 행동 목록이 바뀌면 다시 만든다
};

} // namespace sbx::client
