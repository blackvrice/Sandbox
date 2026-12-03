#include "apps/client/WorldControls.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/script/ClientScriptHost.hpp"
#include "foundation/log/Log.hpp"

namespace sbx::client {

void CameraControl::update(render::Camera2D& cam, const IWorldSession& world, const CameraInput& in) {
    // 카메라 처음 자리 (v0.2 M3-T3): 월드의 game.camera_start 가 보이면 월드마다 (generation) 한 번, Home 도 그리로.
    // 없으면 월드 전체에 맞춘다 — 처음 맞춘 화면이 월드 전체라 관심 영역에 든 지점이 곧 복제된다
    const std::optional<CameraStart> start = world.cameraStart();
    if (!m_fitted || (in.reset && !start)) {
        cam.fit(world.bounds());
        m_fitted = true;
    }
    if (start && (m_startGeneration != start->generation || in.reset)) {
        cam.center = start->center;
        const f32 height = std::clamp(start->height, 2.f, 512.f);
        cam.pixelsPerUnit = std::clamp(static_cast<f32>(cam.viewportHeight) / height,
                                       render::Camera2D::kMinPixelsPerUnit, render::Camera2D::kMaxPixelsPerUnit);
        m_startGeneration = start->generation;
    }
    // 키보드 이동: 화면 기준 초당 뷰포트 짧은 변의 0.6 배
    const f32 speed = 0.6f * static_cast<f32>(std::min(cam.viewportWidth, cam.viewportHeight));
    Vec2 dir{};
    dir.x += in.panRight ? 1.f : 0.f;
    dir.x -= in.panLeft ? 1.f : 0.f;
    dir.y -= in.panUp ? 1.f : 0.f; // 화면 y 는 아래 +
    dir.y += in.panDown ? 1.f : 0.f;
    if (dir.x != 0.f || dir.y != 0.f) {
        cam.panByScreen(dir * (-speed * static_cast<f32>(in.dt))); // 카메라가 dir 로 가면 세상은 반대로 끌린다
    }
    if (in.drag) {
        cam.panByScreen(in.mouseDeltaPx);
    }
}

void CameraControl::zoom(render::Camera2D& cam, Vec2 mousePx, f32 wheel) {
    if (wheel != 0.f) {
        cam.zoomAt(mousePx, std::pow(1.15f, wheel));
    }
}

bool BoxSelect::update(IWorldSession& world, const render::Camera2D& cam, Vec2 mousePx, bool startPlain,
                       bool startAdditive, bool held, bool cancel) {
    bool sent = false;
    // 선택 (8B): 누른 자리에서 4 px 넘게 끌면 박스, 아니면 점. 떼는 순간 세션에 알린다
    if (!m_selecting && (startPlain || startAdditive)) {
        m_selecting = true;
        m_additive = startAdditive;
        m_boxing = false;
        m_start = mousePx;
    }
    if (m_selecting) {
        m_now = mousePx;
        const Vec2 d = mousePx - m_start;
        if (d.x * d.x + d.y * d.y > 16.f) {
            m_boxing = true;
        }
        if (!held) {
            const Vec2 a = cam.screenToWorld(m_start), b = cam.screenToWorld(mousePx);
            if (m_boxing) {
                world.selectBox({a, b}, m_additive);
            } else {
                world.selectAt(b, m_additive);
            }
            m_selecting = false;
            m_boxing = false;
            sent = true;
        }
    }
    if (cancel) {
        world.clearSelection();
        sent = true;
    }
    return sent;
}

void BoxSelect::drawOverlay(render::RenderWorld& rw) const {
    if (m_selecting && m_boxing) {
        const render::Camera2D& cam = rw.camera;
        rw.selection.rect(cam.screenToWorld(m_start), cam.screenToWorld(m_now), render::packRgba8(255, 214, 0, 200), 1.f);
    }
}

// 게임 키 (v0.2 M3-T3, ADR-0049): 팩 바인딩이 바뀌면 다시 만들고, play.action.<id> 를 누르면 커서 자리에 그 행동
std::optional<std::map<std::string, std::string>> PlayInput::update(IWorldSession& world,
                                                                    const platform::ActionMap& engine,
                                                                    const platform::InputState& downstream,
                                                                    bool menuOpen, f64 dt, const render::Camera2D& cam,
                                                                    Vec2 mousePx, bool hasPointer) {
    m_clock += dt; // 입력 트리거의 시계 (v0.12 RT-06-13 — hold · doubleTap · combo)
    const std::optional<ActionsInfo> acts = world.playerActions();
    if (!acts) {
        if (m_signature.empty()) {
            return std::nullopt;
        }
        m_keys = {};
        m_signature.clear();
        m_state.reset();
        m_gate.reset();
        return std::map<std::string, std::string>{};
    }
    std::optional<std::map<std::string, std::string>> labels;
    std::string signature;
    for (const PackInput& p : acts->packInput) {
        signature += p.pack + '\0' + p.text + '\0';
    }
    for (const ActionRow& a : acts->actions) {
        signature += a.id + '\0';
    }
    if (signature != m_signature) {
        m_signature = std::move(signature);
        m_keys = buildPlayKeys(acts->packInput, engine);
        for (const std::string& w : m_keys.warnings) {
            log::warn("client", "게임 키: {}", w);
        }
        labels.emplace();
        for (const ActionRow& a : acts->actions) {
            if (std::string label = playKeyLabel(m_keys.map, a.id); !label.empty()) {
                (*labels)[a.id] = std::move(label);
            }
        }
        m_state.reset();
        m_gate.reset();
    }
    m_state.update(m_keys.map, downstream);
    // 입력 Context (v0.10 RT-06-8 조각 2): 메뉴 · 모달이 보이면 "game" 키를 먹는다 — 스크립트 키 · onAction · 행동 키
    // 모두
    m_gate.update(m_keys, m_state, menuOpen, m_clock); // 트리거 시계 (v0.12 RT-06-13)
    // client 스크립트의 입력 (v0.5 M2-T6) — 게임 키 ("play.<이름>" 의 <이름> — ActionId 가 이름 순이라 정렬 그대로) ·
    // 커서
    script::ClientScriptInput scriptInput;
    for (platform::ActionId id = 0; id < m_keys.map.size(); ++id) {
        const std::string_view name = m_keys.map.name(id);
        if (name.starts_with(kPlayPrefix)) {
            scriptInput.keys.push_back({std::string(name.substr(kPlayPrefix.size())), m_gate.down(id),
                                        m_gate.pressed(id), m_gate.released(id)});
        }
    }
    scriptInput.hasPointer = hasPointer;
    scriptInput.pointer = cam.screenToWorld(mousePx);
    world.setScriptInput(scriptInput);
    if (!acts->canAct) {
        return labels; // 역할 player 아래 — 보내도 서버가 거절한다
    }
    for (const ActionRow& a : acts->actions) {
        const auto id = m_keys.map.find(std::string(kPlayActionPrefix) + a.id);
        if (id && m_gate.pressed(*id)) {
            world.playerAction(a.id, cam.screenToWorld(mousePx));
        }
    }
    return labels;
}

} // namespace sbx::client
