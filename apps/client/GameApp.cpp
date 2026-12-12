#include "apps/client/GameApp.hpp"

#include <array>
#include <format>
#include <utility>

#include "apps/client/ui/GameUiGraphics.hpp"
#include "foundation/log/Log.hpp"

namespace sbx::client {

using namespace sbx::platform;

namespace {

constexpr usize kKeysShow = 6; // 진단 제목에 보일 누른 키 수

using Clock = std::chrono::steady_clock;

f64 seconds(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<f64>(b - a).count();
}

} // namespace

GameApp::GameApp(IWindow& window, ActionMap actions, IAudioBackend& audio, GameConfig& config)
    : m_window(window), m_actionMap(std::move(actions)), m_audio(audio), m_config(config) {
    m_gameUi.layer().setLocale(m_config.locale);
    m_rebinder = KeyRebinder(m_config.defaultActions ? *m_config.defaultActions : m_actionMap, m_actionMap,
                             m_config.userInputFile);
    // 게임 UI 입력 컨트롤이 바꾼 값 → 세션의 var 표 (v0.7 NG-06 (1))
    m_gameUi.layer().setVarWriter([this](std::string_view key, const ui::UiScalar& v) {
        if (m_config.world != nullptr) {
            m_config.world->setUiVar(std::string(key), v);
        }
    });
    m_world.lookupKeys(m_actionMap);
    m_replay = ReplayViewer(ReplayPlan{m_config.replayName, m_config.replaySeek});
    (void)m_states.request(AppState::MainMenu); // 부팅은 첫 프레임 하나 — 이후 Phase 8 의 에셋 로드가 여기 들어간다
}

Expected<void> GameApp::setWorldMode(WorldMode mode) {
    Expected<void> r = m_states.setWorldMode(mode);
    m_titleDirty = m_titleDirty || r.has_value();
    return r;
}

void GameApp::handleEvent(const PlatformEvent& e) {
    if (m_config.logInput) {
        log::info("input", "{}", describeEvent(e));
    }
    if (std::holds_alternative<CloseRequested>(e)) {
        (void)request(AppState::Shutdown);
    } else if (const auto* r = std::get_if<Resized>(&e)) {
        log::debug("client", "창 크기 {}×{} px", r->framebuffer.width, r->framebuffer.height);
        if (m_config.renderer != nullptr) {
            m_config.renderer->resize(r->framebuffer.width, r->framebuffer.height);
        }
        m_titleDirty = true;
    } else if (const auto* s = std::get_if<ContentScaleChanged>(&e)) {
        log::info("client", "DPI 배율 {:.2f}", s->scale);
        m_titleDirty = true;
    } else if (std::holds_alternative<FocusLost>(e) || std::holds_alternative<FocusGained>(e)) {
        m_titleDirty = true;
    } else if (const auto* w = std::get_if<MouseWheel>(&e)) {
        m_wheelTotal += w->delta;
    } else if (const auto* b = std::get_if<MouseButtonDown>(&e)) {
        m_lastClickButton = b->button;
        m_lastClicks = b->clicks;
    }
}

void GameApp::applyKeysRequest(const KeysPanelRequest& r, IGameAppHost& host) {
    if (m_rebinder.apply(r)) {
        applyKeyBindings(host);
    }
}

void GameApp::applyKeyBindings(IGameAppHost& host) {
    // ActionId 는 이름 순 번호 — 액션이 늘거나 줄면 바뀌므로 다시 찾고, 켜짐 상태를 버린다
    m_actionMap = m_rebinder.editor().current();
    m_world.keysChanged(m_actionMap); // 게임 키 (팩 기본 + play.* 덮어쓰기) 도 다음 프레임에 다시
    host.keysChanged(m_actionMap);
    m_actionState.reset();
    for (const auto& c : m_actionMap.conflicts()) {
        log::warn("client", "키 바인딩 겹침: {} 이(가) {} 와 {} 에 있습니다", platform::bindingName(c.binding), c.first,
                  c.second);
    }
}

void GameApp::worldInput(IGameAppHost& host, f64 dt) {
    // 게임의 월드 입력 (GameWorldFrame — ADR-0258). 클릭은 호스트 (Studio 에디터) 가 가져가거나 박스 선택
    GameWorldInput in;
    in.keys = &m_actionState;
    in.engine = &m_actionMap;
    in.downstream = &m_input.downstream();
    in.contentScale = m_window.contentScale();
    in.menuOpen = m_gameUi.layer().menuOpen();
    in.hasPointer = !m_uiPointer;
    in.dt = dt;
    GameWorldInputResult r = m_world.input(*m_config.world, in, m_actionPanel.armed, host.worldPointer(dt));
    if (r.actionKeys) {
        m_actionPanel.keys = std::move(*r.actionKeys); // "행동" 창의 키 이름표
    }
    m_titleDirty = m_titleDirty || r.titleDirty;
    host.afterWorldInput();
}

void GameApp::applyPendingTransition(IGameAppHost& host) {
    const std::optional<AppState> applied = m_states.applyPending();
    if (!applied) {
        return;
    }
    m_titleDirty = true;
    host.stateApplied(*applied);
}

bool GameApp::frame(IGameAppHost& host) {
    if (m_states.state() == AppState::Shutdown) {
        return false;
    }
    ++m_frame;

    m_events.clear();
    m_window.pollEvents(m_events);
    m_input.beginFrame();
    m_input.consume(m_events);
    if (m_config.gamepads != nullptr) { // I5 — v0.7 NG-06 (4)
        std::array<GamepadState, kMaxGamepads> pads{};
        m_config.gamepads->poll(pads);
        m_input.setGamepads(pads);
    }
    for (const PlatformEvent& e : m_events) {
        handleEvent(e);
    }
    // 실제 시간 (월드 진행 · UI)
    const auto now = Clock::now();
    const f64 realDt = seconds(m_lastFrameTime, now);
    m_lastFrameTime = now;

    // I1: UI 가 먼저 본다 — 호스트 UI (Studio 작업 공간 · Player 화면 — 지난 frame 배치) · 게임 UI 위면 그 장치를 게임 입력에서 뺀다
    m_uiPointer = false;
    if (m_config.ui != nullptr) {
        (void)m_config.ui->beginFrame(m_events, m_config.fixedDt > 0 ? m_config.fixedDt : realDt);
        host.beforeUiFrame();
        const IGameAppHost::Capture hostCap = host.uiCapture(m_input.raw());
        // 게임 UI (v0.7 M3-T3): modal · menu · hud 버튼 위면 게임 (카메라 · 선택 · 행동) 에 마우스를 주지 않는다. 호스트 UI 가 쓰는
        // 장치는 게임 UI 에도 주지 않는다
        const bool gameUiMouse = m_states.state() == AppState::InWorld && m_config.world != nullptr &&
            m_gameUi.route(*m_config.world, m_input.raw(),
                           GameUiFrameInput{m_window.windowSize(), m_config.gameUiScale, hostCap.mouse, hostCap.keys,
                                            m_world.camera().center},
                           m_config.ui->textMeasure());
        // 게임 UI 에 키보드 포커스가 있으면 키는 게임 · 엔진 키에 가지 않는다 (v0.7 NG-06 (1) — Esc 가 놓는다). 호스트 UI
        // (GraphicsUI 작업 공간 — ADR-0179) 가 쓰는 장치도
        m_input.setCapture(gameUiMouse || hostCap.mouse, m_gameUi.layer().hasFocus() || hostCap.keys);
        m_uiPointer = hostCap.mouse;
        // 게임 UI 글자 칸을 편집하는 동안 창의 글자 입력 (IME) 을 켜고, 끝나면 우리가 켠 것만 끈다 (v0.7 NG-06 (2) —
        // GraphicsUI 글자 칸과 같은 규칙: 남이 켠 것은 끄지 않는다)
        const bool editing = m_states.state() == AppState::InWorld && m_config.world != nullptr && m_gameUi.layer().editingText();
        if (editing && !m_window.textInputActive()) {
            m_window.setTextInputActive(true);
            m_gameUiTextInput = true;
        } else if (!editing && m_gameUiTextInput) {
            m_window.setTextInputActive(false);
            m_gameUiTextInput = false;
        }
    } else {
        m_input.setCapture(false, false);
    }
    // 키 다시 묶기 (v0.7 M4-T3): 바꾸는 중이면 누른 키는 바인딩이 된다 — 엔진 · 게임 키에는 주지 않는다
    const bool capturingKey = m_rebinder.capturing();
    if (capturingKey) {
        // 마우스 버튼은 호스트 UI (ADR-0194 — 패널 · 탭 위, 장면 칸 = 통과 위만) 위가 아닐 때만 바인딩
        const InputState& raw = m_input.raw();
        const bool pointerBlocked = host.rebindPointerBlocked(raw);
        if (m_rebinder.capture(raw, pointerBlocked)) {
            applyKeyBindings(host);
        }
    }
    m_actionState.update(m_actionMap, capturingKey ? InputState{} : m_input.downstream());

    // Phase 6 의 debug.* 시험 액션은 지웠다 (ADR-0216) — 종료만
    if (pressed(m_world.keys().quit)) {
        (void)request(AppState::Shutdown);
    }
    host.afterKeys();

    const f64 dt = m_config.fps > 0 ? 1.0 / m_config.fps : 1.0 / 60.0;
    m_audio.update(static_cast<f32>(dt));

    // 월드 진행 · 그릴 거리 (InWorld — GameWorldFrame)
    const bool inWorld = m_states.state() == AppState::InWorld && m_config.world != nullptr;
    WorldStepResult step;
    if (m_states.state() == AppState::Connecting && m_config.world != nullptr) {
        m_config.world->update(m_config.fixedDt > 0 ? m_config.fixedDt : realDt); // 접속 진행 (10B)
    }
    if (inWorld) {
        const f64 worldDt = m_config.fixedDt > 0 ? m_config.fixedDt : realDt;
        m_world.syncViewport(m_window.framebufferSize());
        if (!capturingKey) {
            worldInput(host, worldDt);
        }
        m_audio.setListener(m_world.camera().center); // 위치 소리의 리스너 = 카메라 (v0.12 RT-06-15)
        const bool editing = host.editsWorld();
        step = m_world.step(*m_config.world, worldDt, !editing); // 호스트가 그리지 않으면 끄는 박스까지
        if (editing) {
            const auto o0 = Clock::now();
            host.drawWorldOverlay(m_world.renderWorld()); // 에디터의 끄는 박스 · 브러시 · 배치 자리 (12A)
            step.extractS += seconds(o0, Clock::now());   // 오버레이도 추출 구간 (나누기 전과 같은 계측)
        }
    }

    // UI (ADR-0288): 게임 UI · 스크립트 글자 (게임 화면 위) → 호스트 화면 (그 위 — Studio 작업 공간 · Player 화면) → GraphicsUI 층
    const appshell::GpuLayerFrame* ui = nullptr;
    if (m_config.ui != nullptr) {
        if (inWorld) {
            if (!m_config.world->playerActions()) {
                m_actionPanel.armed.clear(); // 행동이 없어졌다 (월드 · 콘텐츠가 바뀜)
            }
            const appshell::GuiWindowFrame& uf = m_config.ui->frame();
            const double toUi = 1.0 / static_cast<double>(uf.scale);
            m_uiCommands.clear();
            m_gameUi.draw(m_uiCommands, toUi, m_config.ui->textMeasure()); // v0.7 M3-T3
            if (!m_uiCommands.empty()) {
                m_config.ui->markShown("게임 UI");
            }
            if (const auto so = m_config.world->scriptOverlay()) {
                // v0.3 M5-T3 — 게임 화면이라 늘. 카메라 좌표 (프레임버퍼 픽셀) → 논리
                const platform::Extent2D fb = m_window.framebufferSize();
                const double fbPerLogical = uf.logical.width > 0.0 ? static_cast<double>(fb.width) / uf.logical.width : 1.0;
                const usize before = m_uiCommands.size();
                scriptOverlayCommands(*so, m_world.camera(), fbPerLogical, toUi, m_config.ui->textMeasure(), m_uiCommands);
                if (m_uiCommands.size() != before) {
                    m_config.ui->markShown("스크립트 글자");
                }
            }
            if (!m_uiCommands.empty()) {
                m_config.ui->add(m_uiCommands);
            }
        }
        host.drawUi(IGameAppHost::UiPass{inWorld, realDt});
        (void)m_config.ui->endFrame(m_cursor);
        ui = m_config.ui->layerFrame();
    }

    auto t3 = Clock::now(), t4 = t3;
    if (m_config.renderer != nullptr && !m_window.minimized()) {
        // 애니메이션은 실제 시간으로 (VSync 를 끄면 프레임 수가 시간과 따로 논다)
        m_config.renderer->render(seconds(m_startTime, now), inWorld ? &m_world.renderWorld() : nullptr, ui);
        t4 = Clock::now();
    }
    if (inWorld) {
        m_world.addTimings(realDt, step, seconds(t3, t4));
    }

    host.afterRender();
    if (m_config.world != nullptr) {
        // WorldOp 결과는 늘 꺼낸다 (쌓이지 않게) — 호스트가 먼저 보고 (편집기 그룹), 리플레이 뷰어 (--replay)
        const std::vector<WorldOpOutcome> outcomes = m_config.world->takeWorldOpOutcomes();
        host.worldOpOutcomes(outcomes);
        const std::optional<bool> ended = m_replay.frame(*m_config.world, m_states.state() == AppState::InWorld,
                                                         m_states.pending(), outcomes);
        if (ended && m_config.replayQuitAtEnd) {
            m_exitCode = *ended ? m_exitCode : 1;
            (void)request(AppState::Shutdown);
        }
    }
    // 월드 세션이 있으면 메뉴를 거치지 않고 바로 들어간다. Connecting 은 세션이 준비될 때까지 (접속 · 첫 스냅숏 — 10B).
    // 접속 실패 · 끊김이면 끝낸다 (종료 코드 1)
    if (m_config.world != nullptr) {
        if (const auto failure = advanceSession(m_states, *m_config.world)) {
            log::error("client", "{}", *failure);
            m_exitCode = 1;
        }
    }

    if ((m_config.maxFrames != 0 && m_frame >= m_config.maxFrames) || (m_config.quitWhen && m_config.quitWhen())) {
        (void)request(AppState::Shutdown);
    }

    applyPendingTransition(host); // 제목 줄이 새 상태를 보이도록 그 전에
    if (m_titleDirty || m_frame - m_lastTitleFrame >= m_config.titleEveryFrames) {
        std::optional<std::string> hostTitle = host.title();
        std::string title = hostTitle ? std::move(*hostTitle) : statusLine(host.worldStatus());
        if (title != m_lastTitle) {
            m_window.setTitle(title);
            m_lastTitle = std::move(title);
        }
        m_lastTitleFrame = m_frame;
        m_titleDirty = false;
    }

    return m_states.state() != AppState::Shutdown;
}

int GameApp::run(IGameAppHost& host, FramePacer* pacer) {
    while (frame(host)) {
        if (m_window.minimized()) {
            m_window.waitEvents(std::chrono::milliseconds(100)); // 최소화: 그릴 것이 없으니 이벤트만 기다린다
            if (pacer != nullptr) {
                pacer->reset();
            }
        } else if (pacer != nullptr) {
            pacer->wait();
        }
    }
    return m_exitCode;
}

f64 GameApp::secondsSinceStart() const {
    return seconds(m_startTime, Clock::now());
}

std::string GameApp::statusLine(std::string_view worldStatus) const {
    const InputState& in = m_input.raw();
    std::string s = std::format("Genesyra — {}", appStateName(m_states.state()));
    if (m_states.state() == AppState::InWorld) {
        s += m_states.mode() == WorldMode::Play ? " (Play)" : " (Edit)";
    }
    if (m_states.state() == AppState::InWorld && m_config.world != nullptr) {
        // 월드 보기: 입력 모니터 대신 월드 · 카메라 상태
        s += " | " + m_config.world->status();
        if (const std::string sel = m_config.world->selectionStatus(); !sel.empty()) {
            s += " | " + sel;
        }
        if (!worldStatus.empty()) {
            s += " | ";
            s += worldStatus;
        }
        s += std::format(" | 줌 {:.1f} px/칸", m_world.camera().pixelsPerUnit);
        if (const FrameTimings& t = m_world.stats().recent(); t.frames > 0) {
            // 어디가 느린지 바로 보이게 (MANUAL-QA 8A 에 그대로 적는다)
            s += std::format(" | {:.0f} fps · 월드 {:.1f} · 추출 {:.1f} · 렌더 {:.1f} ms", 1000.0 / t.frameMs, t.worldMs,
                             t.extractMs, t.renderMs);
        }
        if (m_config.renderer != nullptr) {
            s += " | " + m_config.renderer->status();
        }
        return s;
    }
    const Extent2D fb = m_window.framebufferSize();
    s += std::format(" | {}×{} px ×{:.2f}", fb.width, fb.height, m_window.contentScale());
    s += std::format(" | 마우스 {:.0f},{:.0f}", in.mousePosition.x, in.mousePosition.y);
    std::string buttons;
    for (usize i = 0; i < kMouseButtonCount; ++i) {
        if (in.buttonDown[i]) {
            buttons += buttons.empty() ? "" : " ";
            buttons += mouseButtonBindingName(static_cast<MouseButton>(i)).substr(5); // "MouseLeft" → "Left"
        }
    }
    if (!buttons.empty()) {
        s += " [" + buttons + "]";
    }
    if (m_lastClicks >= 2) {
        s += std::format(" 더블클릭 {}", mouseButtonBindingName(m_lastClickButton).substr(5));
    }
    s += std::format(" 휠 {:+.0f}", m_wheelTotal.y);
    if (m_wheelTotal.x != 0.f) {
        s += std::format("/{:+.0f}", m_wheelTotal.x);
    }
    s += " | 키";
    usize shown = 0;
    for (usize i = 1; i < kKeyCount && shown < kKeysShow; ++i) {
        if (in.keyDown.test(i)) {
            s += " ";
            s += keyName(static_cast<Key>(i));
            ++shown;
        }
    }
    if (shown == 0) {
        s += " -";
    }
    if (m_window.textInputActive()) {
        s += " | 글자 입력"; // 누가 켰든 (게임 UI · GraphicsUI 글자 칸)
    }
    if (m_window.cursorCaptured()) {
        s += " | 캡처";
    }
    if (!m_window.focused()) {
        s += " | 포커스 없음";
    }
    if (m_config.renderer != nullptr) {
        s += " | " + m_config.renderer->status();
    }
    return s;
}

} // namespace sbx::client
