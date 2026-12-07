#include "apps/client/GameWorldFrame.hpp"

#include <algorithm>
#include <chrono>

#include "foundation/log/Log.hpp"

namespace sbx::client {

void GameKeys::lookup(const platform::ActionMap& map) {
    quit = map.find("app.quit");
    escape = map.find("app.cancel"); // 옛 debug.escape (ADR-0216 — 이름만 바뀌었다)
    panUp = map.find("camera.pan.up");
    panDown = map.find("camera.pan.down");
    panLeft = map.find("camera.pan.left");
    panRight = map.find("camera.pan.right");
    drag = map.find("camera.drag");
    cameraReset = map.find("camera.reset");
    select = map.find("editor.select");
    selectAdd = map.find("editor.select_add");
    pause = map.find("sim.toggle_pause");
    step = map.find("sim.step");
    faster = map.find("sim.speed_up");
    slower = map.find("sim.speed_down");
    toggleGrid = map.find("view.grid");
    toggleDetails = map.find("view.details");
}

void GameWorldFrame::syncViewport(platform::Extent2D framebuffer) {
    m_renderWorld.camera.viewportWidth = std::max(framebuffer.width, 1u);
    m_renderWorld.camera.viewportHeight = std::max(framebuffer.height, 1u);
}

GameWorldInputResult GameWorldFrame::input(IWorldSession& world, const GameWorldInput& in, std::string& armedAction,
                                           const WorldPointerHook& pointer) {
    GameWorldInputResult r;
    const platform::ActionState& ks = *in.keys;
    const platform::InputState& ds = *in.downstream;
    const auto pressed = [&](const std::optional<platform::ActionId>& id) { return id.has_value() && ks.pressed(*id); };
    const auto down = [&](const std::optional<platform::ActionId>& id) { return id.has_value() && ks.down(*id); };
    render::Camera2D& cam = m_renderWorld.camera;
    // 마우스: 논리 좌표 → 프레임버퍼 픽셀
    const f32 scale = in.contentScale > 0.f ? in.contentScale : 1.f;
    m_camera.update(cam, world,
                    CameraInput{pressed(m_keys.cameraReset), down(m_keys.panUp), down(m_keys.panDown), down(m_keys.panLeft),
                                down(m_keys.panRight), down(m_keys.drag), ds.mouseDelta * scale, in.dt});
    const Vec2 mousePx = ds.mousePosition * scale;
    // 행동을 쥐고 있으면 (v0.2 M3-T1 "행동" 창) 왼쪽 클릭 = 그 자리에 PlayerAction, Esc = 놓기. 에디터 · 선택은
    // 클릭을 받지 않는다
    const bool acting = !armedAction.empty();
    if (acting) {
        if (pressed(m_keys.escape)) {
            armedAction.clear();
        } else if (pressed(m_keys.select) || pressed(m_keys.selectAdd)) {
            world.playerAction(armedAction, cam.screenToWorld(mousePx));
        }
    }
    r.actionKeys = m_playInput.update(world, *in.engine, ds, in.menuOpen, in.dt, cam, mousePx, in.hasPointer);
    if (acting) {
        // 클릭은 행동이 가져갔다 — 카메라 · 단축키는 아래에서 그대로
    } else if (pointer) {
        r.titleDirty = pointer(cam, mousePx) || r.titleDirty; // Studio 에디터 (툴 · 초점)
    } else if (m_boxSelect.update(world, cam, mousePx, pressed(m_keys.select), pressed(m_keys.selectAdd),
                                  down(m_keys.select) || down(m_keys.selectAdd), pressed(m_keys.escape))) {
        r.titleDirty = true;
    }
    if (pressed(m_keys.toggleGrid)) {
        m_renderWorld.overlay.grid = !m_renderWorld.overlay.grid;
        log::info("client", "격자 {}", m_renderWorld.overlay.grid ? "켬" : "끔");
    }
    if (pressed(m_keys.toggleDetails)) {
        setDetailOverlay(world, !m_detailOverlay);
        log::info("client", "선택한 개체의 감지 반경 · 경로 {}", m_detailOverlay ? "켬" : "끔");
    }
    CameraControl::zoom(cam, ds.mousePosition * scale, ds.wheel.y); // 클릭 처리 뒤 — 같은 프레임의 클릭이 확대 전 화면을 본다
    if (pressed(m_keys.pause)) {
        world.togglePause();
        r.titleDirty = true;
    }
    if (pressed(m_keys.step)) {
        world.stepOnce();
    }
    if (pressed(m_keys.faster)) {
        world.changeSpeed(+1);
        r.titleDirty = true;
    }
    if (pressed(m_keys.slower)) {
        world.changeSpeed(-1);
        r.titleDirty = true;
    }
    return r;
}

WorldStepResult GameWorldFrame::step(IWorldSession& world, f64 dt, bool boxOverlay) {
    WorldStepResult s = stepWorld(world, m_renderWorld, m_renderWorld.camera, dt);
    m_scriptSounds += s.scriptSounds;
    if (boxOverlay) {
        using Clock = std::chrono::steady_clock;
        const auto o0 = Clock::now();
        m_boxSelect.drawOverlay(m_renderWorld); // 끌고 있는 박스 — 추출 구간 (나누기 전과 같은 계측)
        s.extractS += std::chrono::duration<f64>(Clock::now() - o0).count();
    }
    return s;
}

void GameWorldFrame::setDetailOverlay(IWorldSession& world, bool on) {
    if (on != m_detailOverlay) {
        m_detailOverlay = on;
        world.setDetailOverlay(on);
    }
}

} // namespace sbx::client
