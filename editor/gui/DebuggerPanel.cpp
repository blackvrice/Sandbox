#include "editor/gui/DebuggerPanel.hpp"

#include <algorithm>
#include <charconv>
#include <format>

#include "editor/gui/PanelKit.hpp"

namespace sbx::editor::gui {

using kit::fit;
using kit::kFont;
using kit::rc;
using script::DebugSessionState;
using script::vm::StepAction;

namespace {

constexpr double kLine = 26.0;
constexpr double kRowH = 20.0;
constexpr usize kButtons = 15; // Part::Prev ~ Part::SetBreakpoint

std::optional<u64> parseNumber(std::string_view s) {
    u64 v = 0;
    const auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc() || p != s.data() + s.size() || s.empty()) {
        return std::nullopt;
    }
    return v;
}

const char* labelOf(DebuggerPanel::Part p) {
    using P = DebuggerPanel::Part;
    switch (p) {
    case P::Prev:
        return "‹";
    case P::Next:
        return "›";
    case P::Open:
        return "열기";
    case P::Rescan:
        return "다시 찾기";
    case P::Start:
        return "시작";
    case P::Continue:
        return "계속";
    case P::Over:
        return "한 줄";
    case P::Into:
        return "들어가기";
    case P::Out:
        return "나가기";
    case P::Stop:
        return "그만";
    case P::Restart:
        return "처음부터";
    case P::Show:
        return "편집기에서 보기";
    case P::AddWatch:
        return "더하기";
    case P::Remove:
        return "빼기";
    case P::SetBreakpoint:
        return "놓기";
    default:
        return "";
    }
}

} // namespace

void DebuggerPanel::setDebugger(services::ScriptDebugService* service, std::filesystem::path savesRoot,
                                std::filesystem::path contentRoot) {
    m_service = service;
    m_savesRoot = std::move(savesRoot);
    m_contentRoot = std::move(contentRoot);
    m_scanned = false;
}

gui::ComponentHandle DebuggerPanel::handle(Part p) const noexcept {
    return m_parts[static_cast<usize>(p)];
}

void DebuggerPanel::rescan() {
    m_recordings = m_service != nullptr ? services::listRecordings(m_savesRoot) : std::vector<services::RecordingEntry>{};
    m_scanned = true;
    m_recording = std::min(m_recording, m_recordings.empty() ? usize{0} : m_recordings.size() - 1);
}

std::string DebuggerPanel::status() const {
    if (m_service == nullptr) {
        return "디버거 없음 — 프로젝트 안에서 쓴다";
    }
    const script::ScriptDebugSession* s = m_service->session();
    if (s == nullptr) {
        return m_recordings.empty() ? "기록이 없다 — 테스트 플레이를 기록하거나 (월드 패널 · --record) 세이브 폴더에 start/ + replay.sbxr"
                                    : "기록을 열면 그 시작 세이브에서 서버 스크립트를 다시 돌리며 중단점에서 멈춘다 (라이브 월드는 그대로)";
    }
    const std::u8string name = m_service->recording().filename().u8string();
    return std::format("{} · call {} · {}", std::string(name.begin(), name.end()), m_service->calls(),
                       script::debugSessionStateName(s->state()));
}

bool DebuggerPanel::enabled(Part p) const noexcept {
    const script::ScriptDebugSession* s = m_service != nullptr ? m_service->session() : nullptr;
    const std::optional<DebugSessionState> st = s != nullptr ? std::optional<DebugSessionState>(s->state()) : std::nullopt;
    const bool paused = st == DebugSessionState::Paused;
    switch (p) {
    case Part::Prev:
    case Part::Next:
        return m_recordings.size() > 1;
    case Part::Open:
        return m_service != nullptr && !m_recordings.empty();
    case Part::Rescan:
        return m_service != nullptr;
    case Part::Start:
    case Part::Tick:
        return st == DebugSessionState::Ready;
    case Part::Continue:
    case Part::Over:
    case Part::Into:
    case Part::Out:
        return paused;
    case Part::Stop:
        return paused || st == DebugSessionState::Running;
    case Part::Restart:
        return s != nullptr;
    case Part::Show:
        return paused && m_snap.has_value() && m_showInEditor != nullptr;
    case Part::AddWatch:
        return m_service != nullptr && !m_watch.value().empty();
    case Part::Remove:
        return m_selRow && *m_selRow < m_rows.size() &&
               (m_rows[*m_selRow].kind == Row::Kind::Watch || m_rows[*m_selRow].kind == Row::Kind::Breakpoint);
    case Part::Watch:
    case Part::BpPack:
    case Part::BpFile:
    case Part::BpLine:
    case Part::BpLog:
        return m_service != nullptr;
    case Part::SetBreakpoint: {
        const std::optional<u64> line = parseNumber(m_bpLine.value());
        return m_service != nullptr && !m_bpPack.value().empty() && !m_bpFile.value().empty() && line && *line > 0;
    }
    case Part::List:
        return true;
    }
    return false;
}

void DebuggerPanel::act(Part p) {
    if (!enabled(p)) {
        return;
    }
    script::ScriptDebugSession* s = m_service->session();
    switch (p) {
    case Part::Prev:
        m_recording = (m_recording + m_recordings.size() - 1) % m_recordings.size();
        break;
    case Part::Next:
        m_recording = (m_recording + 1) % m_recordings.size();
        break;
    case Part::Open:
        if (Expected<void> r = m_service->open(m_recordings[m_recording].dir, m_contentRoot); !r) {
            m_message = r.error().describe();
        } else {
            m_message.clear();
        }
        break;
    case Part::Rescan:
        m_scanned = false;
        break;
    case Part::Start: {
        const std::optional<u64> tick = parseNumber(m_tick.value());
        if (!m_tick.value().empty() && !tick) {
            m_message = "틱은 수 — 비우면 처음 중단점에서 멈춘다";
            return;
        }
        m_message.clear();
        m_service->start(tick ? std::optional<sim::Tick>(static_cast<sim::Tick>(*tick)) : std::nullopt);
        break;
    }
    case Part::Continue:
        s->resume(StepAction::Continue);
        break;
    case Part::Over:
        s->resume(StepAction::Over);
        break;
    case Part::Into:
        s->resume(StepAction::Into);
        break;
    case Part::Out:
        s->resume(StepAction::Out);
        break;
    case Part::Stop:
        s->abort();
        break;
    case Part::Restart:
        if (Expected<void> r = m_service->restart(); !r) {
            m_message = r.error().describe();
        } else {
            m_message.clear();
        }
        break;
    case Part::Show:
        m_showInEditor(services::DebugLocation{m_snap->pack, m_snap->file, m_snap->line});
        break;
    case Part::AddWatch: {
        std::vector<std::string> w = m_service->watches();
        w.push_back(m_watch.value());
        m_service->setWatches(std::move(w));
        m_watch.setValue({});
        m_frameWatchKey = static_cast<usize>(-1);
        break;
    }
    case Part::SetBreakpoint: // 같은 줄이 있으면 logpoint 글만 바꾼다 (서비스) — 재생 중이면 멈출 때 넣는다
        m_service->setBreakpoint(m_bpPack.value(), m_bpFile.value(), static_cast<u32>(*parseNumber(m_bpLine.value())), m_bpLog.value());
        m_message.clear();
        break;
    case Part::Remove: {
        const Row r = m_rows[*m_selRow];
        if (r.kind == Row::Kind::Watch) {
            std::vector<std::string> w = m_service->watches();
            if (r.index < w.size()) {
                w.erase(w.begin() + static_cast<std::ptrdiff_t>(r.index));
                m_service->setWatches(std::move(w));
                m_frameWatchKey = static_cast<usize>(-1);
            }
        } else if (r.index < m_service->breakpoints().size()) {
            const services::DebugBreakpoint b = m_service->breakpoints()[r.index];
            (void)m_service->removeBreakpoint(b.pack, b.file, b.line);
        }
        m_selRow.reset();
        break;
    }
    default:
        break;
    }
    applyEnabled();
}

void DebuggerPanel::rebuild() {
    m_rows.clear();
    const auto add = [this](Row::Kind kind, std::string text, u8 tone = 0, usize index = 0) {
        m_rows.push_back({kind, index, std::move(text), tone});
    };
    script::ScriptDebugSession* s = m_service != nullptr ? m_service->session() : nullptr;
    if (m_service != nullptr) {
        m_service->update(); // 멈췄으면 미뤄 둔 중단점 바꾸기를 넣는다 (ImGui 창과 같다)
        if (!m_scanned) {
            rescan();
        }
        s = m_service->session();
    }
    m_snap.reset();
    if (s != nullptr) {
        const DebugSessionState state = s->state();
        m_snap = s->snapshot();
        if (m_snap) {
            if (m_snap->stop != m_frameStop) { // 새로 멈췄다 — 안쪽 프레임으로
                m_frameStop = m_snap->stop;
                m_frame = 0;
                m_frameWatchKey = static_cast<usize>(-1);
            }
            m_frame = std::min(m_frame, m_snap->frames.empty() ? usize{0} : m_snap->frames.size() - 1);
            add(Row::Kind::Paused,
                std::format("{} {}:{} (팩 {}) — tick {} · call {}", m_snap->reason == script::vm::StopReason::Breakpoint ? "중단점" : "단계",
                            m_snap->file, m_snap->line, m_snap->pack, m_snap->tick, m_snap->call),
                2);
            add(Row::Kind::Header, "호출 스택 — 누르면 그 프레임");
            for (usize i = 0; i < m_snap->frames.size(); ++i) {
                add(Row::Kind::Frame, std::format("{} {}", i == m_frame ? "▶" : "  ", m_snap->frames[i].site), i == m_frame ? 2 : 0, i);
            }
            add(Row::Kind::Header, m_snap->frames.empty() ? std::string("지역") : std::format("지역 — {}", m_snap->frames[m_frame].function));
            if (m_snap->frames.empty() || m_snap->frames[m_frame].locals.empty()) {
                add(Row::Kind::Hint, "(없음)", 1);
            } else {
                for (const script::vm::DebugVariable& v : m_snap->frames[m_frame].locals) {
                    add(Row::Kind::Local, std::format("{}: {} = {}", v.name, v.type, v.value));
                }
            }
        } else if (state == DebugSessionState::Running) {
            add(Row::Kind::Hint, "재생 중… (중단점에서 멈춘다)", 1);
        } else if (state == DebugSessionState::Ready) {
            add(Row::Kind::Hint, "시작 — 틱 칸이 비면 처음 중단점에서 멈춘다", 1);
        }
        if (state == DebugSessionState::Finished || state == DebugSessionState::Failed) {
            const replay::PlaybackResult r = s->result();
            if (state == DebugSessionState::Failed) {
                add(Row::Kind::Result, std::format("재생 실패: {}", s->error()), 4);
            } else if (s->aborted()) {
                add(Row::Kind::Result, std::format("그쳤다 — call {} 까지 재생", r.calls), 1);
            } else if (r.mismatch) {
                add(Row::Kind::Result, std::format("해시가 다르다 — call {} (tick {})", r.mismatch->call, r.mismatch->tick), 4);
            } else {
                add(Row::Kind::Result,
                    std::format("끝 — call {} · 해시 기록 {} 개 일치 · 끝 해시 {:016x}", r.calls, r.hashesCompared, s->finalHash()), 5);
            }
        }
    }
    if (m_service != nullptr) {
        // 감시 — 안쪽 프레임은 스냅숏의 것, 다른 프레임은 디버그 스레드에 묻는다 (멈춤 · 프레임 · 식 수가 바뀔 때만)
        add(Row::Kind::Header, "감시");
        const std::vector<script::vm::WatchResult>* shown = m_snap ? &m_snap->watches : nullptr;
        if (m_snap && m_frame != 0 && s != nullptr) {
            const usize key = static_cast<usize>(m_snap->stop) * 4096 + m_frame * 64 + m_service->watches().size();
            if (key != m_frameWatchKey) {
                m_frameWatchKey = key;
                m_frameWatches.clear();
                for (const std::string& w : m_service->watches()) {
                    m_frameWatches.push_back(s->evaluate(m_frame, w));
                }
            }
            shown = &m_frameWatches;
        }
        const std::vector<std::string>& watches = m_service->watches();
        for (usize i = 0; i < watches.size(); ++i) {
            if (shown != nullptr && i < shown->size()) {
                const script::vm::WatchResult& w = (*shown)[i];
                add(Row::Kind::Watch, w.ok ? std::format("{} = {}", watches[i], w.var.value) : std::format("{} — {}", watches[i], w.var.value),
                    w.ok ? 0 : 3, i);
            } else {
                add(Row::Kind::Watch, watches[i], 1, i);
            }
        }
        if (watches.empty()) {
            add(Row::Kind::Hint, "아래 칸에 식을 쓰고 더하기 (멈추면 값)", 1);
        }
        add(Row::Kind::Header, "중단점");
        const std::vector<services::DebugBreakpoint>& bps = m_service->breakpoints();
        for (usize i = 0; i < bps.size(); ++i) {
            const services::DebugBreakpoint& b = bps[i];
            std::string text = std::format("{} {}:{}", b.pack, b.file, b.line);
            if (b.sites == 0) {
                text += m_service->pendingChanges() ? " — 그 줄에 코드 없음 (멈추면 넣는다)" : " — 그 줄에 코드 없음";
            } else if (!b.log.empty()) {
                text += std::format(" — logpoint \"{}\"", b.log);
            }
            add(Row::Kind::Breakpoint, std::move(text), b.sites == 0 ? 1 : 0, i);
        }
        if (bps.empty()) {
            add(Row::Kind::Hint, "콘텐츠 패널 스크립트 편집기의 줄 번호 칸 (왼쪽 끝) 을 누르거나 아래 칸으로 놓는다", 1);
        }
        if (s != nullptr) {
            const std::vector<std::string> logs = s->logs();
            if (!logs.empty()) {
                add(Row::Kind::Header, "logpoint 글");
                for (const std::string& l : logs) {
                    add(Row::Kind::Log, l);
                }
            }
        }
    }
    kit::setIndexKeys(m_list, m_keys, m_rows.size());
    if (m_selRow && (*m_selRow >= m_rows.size() || (m_rows[*m_selRow].kind != Row::Kind::Watch &&
                                                     m_rows[*m_selRow].kind != Row::Kind::Breakpoint &&
                                                     m_rows[*m_selRow].kind != Row::Kind::Frame))) {
        m_selRow.reset();
    }
}

void DebuggerPanel::applyEnabled() {
    for (usize i = 0; i < kButtons; ++i) {
        if (m_buttons[i]) {
            (void)m_buttons[i]->setEnabled(enabled(static_cast<Part>(i)));
        }
    }
    m_tick.setEnabled(enabled(Part::Tick));
    m_watch.setEnabled(enabled(Part::Watch));
    for (TextField* t : {&m_bpPack, &m_bpFile, &m_bpLine, &m_bpLog}) {
        t->setEnabled(m_service != nullptr);
    }
}

void DebuggerPanel::clickRow(usize row) {
    if (row >= m_rows.size()) {
        return;
    }
    const Row& r = m_rows[row];
    if (r.kind == Row::Kind::Frame) {
        m_frame = r.index; // 그 프레임의 지역 · 감시
        m_frameWatchKey = static_cast<usize>(-1);
    }
    if (r.kind == Row::Kind::Frame || r.kind == Row::Kind::Watch || r.kind == Row::Kind::Breakpoint) {
        m_selRow = row;
    }
    if (r.kind == Row::Kind::Breakpoint && m_service != nullptr && r.index < m_service->breakpoints().size()) {
        // 고른 중단점을 칸으로 — logpoint 글을 고쳐 다시 놓는다
        const services::DebugBreakpoint& b = m_service->breakpoints()[r.index];
        m_bpPack.setValue(b.pack);
        m_bpFile.setValue(b.file);
        m_bpLine.setValue(std::to_string(b.line));
        m_bpLog.setValue(b.log);
    }
    applyEnabled();
}

std::optional<gui::LayoutRect> DebuggerPanel::rowBounds(usize row) const {
    if (row >= m_keys.size()) {
        return std::nullopt;
    }
    const gui::ListRange range = m_list.visibleRange();
    for (usize i = range.first; i < range.past; ++i) {
        if (const auto r = m_list.visibleRow(i); r && r->key == m_keys[row]) {
            return r->bounds;
        }
    }
    return std::nullopt;
}

gui::EventReply DebuggerPanel::listEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    if (const auto* p = std::get_if<gui::PointerEvent>(&ev.input)) {
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::primary) {
            (void)m_host->input().setFocus(m_listNode);
            if (const auto row = m_list.hitTest({p->x - m_listBounds.x, p->y - m_listBounds.y})) {
                clickRow(static_cast<usize>(row->key));
            }
            return {true, true};
        }
        return {};
    }
    if (kit::keyDown(ev, gui::delete_key)) {
        act(Part::Remove); // 고른 감시 · 중단점 빼기
        return {true, true};
    }
    return {};
}

Expected<void> DebuggerPanel::mount(uihost::UiHost& host) {
    m_host = &host;
    // 뿌리 · 상태 · 위 줄 (‹ 이름 › 열기 다시 찾기) · 막대 (틱 칸 · 단추 8) · 목록 · 아래 줄 (감시 칸 · 더하기 · 빼기) · 알림
    // (종류: 1 뿌리 · 2 글 · 3 줄 · 4 단추 · 5 목록 · 6 글 칸)
    std::vector<gui::ComponentSpec> specs;
    const auto add = [&specs](std::optional<usize> parent, gui::ComponentType kind, gui::ComponentKey order) {
        specs.push_back({parent, kind, order, true});
        return specs.size() - 1;
    };
    const usize root = add(std::nullopt, 1, 0);
    const usize status = add(root, 2, 1);
    const usize top = add(root, 3, 2);
    const usize prev = add(top, 4, 1);
    const usize name = add(top, 2, 2);
    const usize next = add(top, 4, 3);
    const usize open = add(top, 4, 4);
    const usize rescan = add(top, 4, 5);
    const usize bar = add(root, 3, 3);
    const usize tick = add(bar, 6, 1);
    std::array<usize, 8> acts{};
    for (usize i = 0; i < acts.size(); ++i) {
        acts[i] = add(bar, 4, static_cast<gui::ComponentKey>(2 + i));
    }
    const usize list = add(root, 5, 4);
    const usize bottom = add(root, 3, 5);
    const usize watch = add(bottom, 6, 1);
    const usize addWatch = add(bottom, 4, 2);
    const usize remove = add(bottom, 4, 3);
    const usize bpRow = add(root, 3, 6);
    const usize bpPack = add(bpRow, 6, 1);
    const usize bpFile = add(bpRow, 6, 2);
    const usize bpLine = add(bpRow, 6, 3);
    const usize bpLog = add(bpRow, 6, 4);
    const usize bpSet = add(bpRow, 4, 5);
    const usize message = add(root, 2, 7);
    auto h = kit::commitTree(host, specs);
    if (!h) {
        return std::unexpected(h.error());
    }
    const auto& H = *h;
    m_root = H[root];
    m_status = H[status];
    m_top = H[top];
    m_name = H[name];
    m_bar = H[bar];
    m_listNode = H[list];
    m_bottom = H[bottom];
    m_bpRow = H[bpRow];
    m_messageNode = H[message];
    const auto set = [&](Part p, usize spec) { m_parts[static_cast<usize>(p)] = H[spec]; };
    set(Part::Prev, prev);
    set(Part::Next, next);
    set(Part::Open, open);
    set(Part::Rescan, rescan);
    set(Part::Start, acts[0]);
    set(Part::Continue, acts[1]);
    set(Part::Over, acts[2]);
    set(Part::Into, acts[3]);
    set(Part::Out, acts[4]);
    set(Part::Stop, acts[5]);
    set(Part::Restart, acts[6]);
    set(Part::Show, acts[7]);
    set(Part::AddWatch, addWatch);
    set(Part::Remove, remove);
    set(Part::List, list);
    set(Part::Tick, tick);
    set(Part::Watch, watch);
    set(Part::SetBreakpoint, bpSet);
    set(Part::BpPack, bpPack);
    set(Part::BpFile, bpFile);
    set(Part::BpLine, bpLine);
    set(Part::BpLog, bpLog);
    for (usize i = 0; i < kButtons; ++i) {
        const auto p = static_cast<Part>(i);
        m_buttons[i] = kit::bindButton(host, m_parts[i], [this, p] { act(p); });
    }
    const auto enterKey = [](const gui::KeyEvent& k) {
        return k.action == gui::KeyAction::down && k.chord.key == gui::enter_key && k.chord.modifiers == gui::KeyModifiers::none;
    };
    if (auto r = m_tick.mount(host, H[tick], [this](const std::string&) { m_message.clear(); },
                              [this, enterKey](const gui::KeyEvent& k) {
                                  if (enterKey(k)) {
                                      act(Part::Start);
                                      return true;
                                  }
                                  return false;
                              });
        !r) {
        return r;
    }
    if (auto r = m_watch.mount(host, H[watch], [this](const std::string&) { applyEnabled(); },
                               [this, enterKey](const gui::KeyEvent& k) {
                                   if (enterKey(k)) {
                                       act(Part::AddWatch);
                                       return true;
                                   }
                                   return false;
                               });
        !r) {
        return r;
    }
    const auto setKeys = [this, enterKey](const gui::KeyEvent& k) {
        if (enterKey(k)) {
            act(Part::SetBreakpoint);
            return true;
        }
        return false;
    };
    const std::array<std::pair<TextField*, usize>, 4> bpFields{{{&m_bpPack, bpPack}, {&m_bpFile, bpFile}, {&m_bpLine, bpLine}, {&m_bpLog, bpLog}}};
    for (const auto& [field, spec] : bpFields) {
        if (auto r = field->mount(host, H[spec], [this](const std::string&) { applyEnabled(); }, setKeys); !r) {
            return r;
        }
    }
    applyEnabled();
    (void)host.input().setFocusable(m_listNode, true);
    (void)host.input().setHandler(m_listNode, [this](const gui::RoutedEvent& ev) { return listEvent(ev); });
    (void)host.setWheelHandler(m_listNode, [this](f32, f32 dy) {
        (void)m_list.scrollBy(-static_cast<double>(dy) * kRowH * 3.0);
        return true;
    });
    return {};
}

Expected<void> DebuggerPanel::layout(uihost::UiHost& host, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) {
    rebuild();
    applyEnabled();
    const gui::LayoutSize vp = host.viewport();
    const double inner = fit(vp.width - 16);
    constexpr double kGap = 6;
    const auto leaf = [&](gui::ComponentHandle c, double w, double h) {
        gui::LayoutNode n;
        n.component = c;
        n.style.preferred_width = w;
        n.style.preferred_height = h;
        out.push_back(n);
    };
    const auto row = [&](gui::ComponentHandle c) {
        gui::LayoutNode n;
        n.component = c;
        n.style.kind = gui::LayoutKind::row;
        n.style.gap = kGap;
        out.push_back(n);
    };
    gui::LayoutNode root;
    root.component = m_root;
    root.style.kind = gui::LayoutKind::column;
    root.style.padding = {8, 8, 8, 8};
    root.style.gap = kGap;
    out.push_back(root);
    leaf(m_status, inner, 16);
    row(m_top);
    leaf(handle(Part::Prev), 28, kLine);
    leaf(m_name, fit(inner - 28 - 28 - 56 - 84 - 4 * kGap), kLine);
    leaf(handle(Part::Next), 28, kLine);
    leaf(handle(Part::Open), 56, kLine);
    leaf(handle(Part::Rescan), 84, kLine);
    row(m_bar);
    leaf(handle(Part::Tick), 96, kLine);
    // 단추 8 — 편집기에서 보기는 두 몫
    const double unit = fit((inner - 96 - 8 * kGap) / 9);
    for (const Part p : {Part::Start, Part::Continue, Part::Over, Part::Into, Part::Out, Part::Stop, Part::Restart}) {
        leaf(handle(p), unit, kLine);
    }
    leaf(handle(Part::Show), 2 * unit, kLine);
    // 고정 높이: 여백 16 · 글 줄 2 (16) · 칸 줄 4 (26) · 사이 6
    leaf(m_listNode, inner, fit(vp.height - 16 - 2 * 16 - 4 * kLine - 6 * kGap));
    row(m_bottom);
    leaf(handle(Part::Watch), fit(inner - 64 - 56 - 2 * kGap), kLine);
    leaf(handle(Part::AddWatch), 64, kLine);
    leaf(handle(Part::Remove), 56, kLine);
    row(m_bpRow);
    const double rest = fit(inner - 70 - 50 - 56 - 4 * kGap);
    leaf(handle(Part::BpPack), 70, kLine);
    leaf(handle(Part::BpFile), std::floor(rest * 0.45), kLine);
    leaf(handle(Part::BpLine), 50, kLine);
    leaf(handle(Part::BpLog), fit(rest - std::floor(rest * 0.45)), kLine);
    leaf(handle(Part::SetBreakpoint), 56, kLine);
    leaf(m_messageNode, inner, 16);
    return {};
}

Expected<void> DebuggerPanel::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const services::StudioColors& c = services::studioColors(m_ctx.theme);
    const auto focusR = host.input().focus();
    const std::optional<gui::ComponentHandle> focus = focusR ? *focusR : std::nullopt;
    const auto toneColor = [&](u8 tone) {
        switch (tone) {
        case 1:
            return c.muted;
        case 2:
            return c.accent;
        case 3:
            return c.warning;
        case 4:
            return c.error;
        case 5:
            return c.success;
        default:
            return c.text;
        }
    };
    for (const gui::LayoutBox& box : frame.boxes()) {
        const double w = box.bounds.width;
        const double h = box.bounds.height;
        if (box.component == m_root) {
            out.add(box.component, {gui::FillRect{{0, 0, w, h}, rc(c.surface)}});
            continue;
        }
        if (const auto it = std::ranges::find(m_parts, box.component); it != m_parts.end()) {
            const usize i = static_cast<usize>(it - m_parts.begin());
            if (i < kButtons) {
                const gui::Button& b = *m_buttons[i];
                const std::string label = labelOf(static_cast<Part>(i));
                const bool accent = static_cast<Part>(i) == Part::Start || static_cast<Part>(i) == Part::Continue;
                out.add(box.component, b.enabled() ? kit::button(host, box, kit::visualOf(b, host), label, 13.0, accent, c)
                                                   : kit::disabledButton(host, box, label, 13.0, c));
                continue;
            }
        }
        if (box.component == m_status) {
            out.add(box.component, {gui::DrawText{{0, 0, w, h}, kFont, 13.0, status(), m_service != nullptr && m_service->session() ? rc(c.text) : rc(c.muted)}},
                    true);
        } else if (box.component == m_name) {
            const std::string t = m_recordings.empty() ? std::string("(기록 없음)")
                                                       : std::format("{} ({} / {})", m_recordings[m_recording].name, m_recording + 1,
                                                                     m_recordings.size());
            out.add(box.component, {gui::DrawText{{6, fit((h - 16) / 2), fit(w - 12), 16}, kFont, 13.0, t, rc(c.text)}}, true);
        } else if (box.component == m_tick.handle()) {
            m_tick.paint(host, box, focus && *focus == box.component, c, out);
        } else if (box.component == m_watch.handle()) {
            m_watch.paint(host, box, focus && *focus == box.component, c, out);
        } else if (box.component == m_bpPack.handle() || box.component == m_bpFile.handle() || box.component == m_bpLine.handle() ||
                   box.component == m_bpLog.handle()) {
            TextField& t = box.component == m_bpPack.handle() ? m_bpPack
                           : box.component == m_bpFile.handle() ? m_bpFile
                           : box.component == m_bpLine.handle() ? m_bpLine
                                                                : m_bpLog;
            t.paint(host, box, focus && *focus == box.component, c, out);
        } else if (box.component == m_messageNode) {
            out.add(box.component, {gui::DrawText{{0, 0, w, h}, kFont, 12.5, m_message, rc(c.error)}}, true);
        } else if (box.component == m_listNode) {
            m_listBounds = box.bounds;
            (void)m_list.resize({w, h}, kRowH);
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
            const bool listFocused = focus && *focus == m_listNode;
            const gui::ListRange range = m_list.visibleRange();
            for (usize i = range.first; i < range.past; ++i) {
                const auto vr = m_list.visibleRow(i);
                if (!vr || vr->key >= m_rows.size()) {
                    continue;
                }
                const usize index = static_cast<usize>(vr->key);
                const Row& r = m_rows[index];
                const gui::LayoutRect b = vr->bounds;
                if (r.kind == Row::Kind::Header) {
                    d.push_back(gui::FillRect{{b.x, b.y + 1, b.width, fit(b.height - 2)}, rc(c.elevated)});
                }
                if (m_selRow == index) {
                    d.push_back(gui::FillRect{b, listFocused ? rc(c.header) : rc(c.headerHover)});
                    d.push_back(gui::FillRect{{b.x, b.y, 2, b.height}, rc(c.accent)});
                }
                const double indent = r.kind == Row::Kind::Header || r.kind == Row::Kind::Paused || r.kind == Row::Kind::Result ? 6 : 16;
                d.push_back(gui::DrawText{{b.x + indent, b.y + 2, fit(b.width - indent - 6), 16}, kFont,
                                          r.kind == Row::Kind::Header ? 12.5 : 12.5, r.text,
                                          r.kind == Row::Kind::Header ? rc(c.accent) : rc(toneColor(r.tone))});
            }
            out.add(box.component, std::move(d), true);
        }
    }
    return {};
}

} // namespace sbx::editor::gui
