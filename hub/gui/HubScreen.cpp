#include "hub/gui/HubScreen.hpp"

#include <algorithm>
#include <array>
#include <format>

#include "editor/gui/PanelKit.hpp"
#include "editor/services/ProjectHome.hpp"
#include "foundation/io/FileIo.hpp"

namespace sbx::hub::gui {

namespace kit = editor::gui::kit;
using editor::services::displayTime;
using services::HubProject;
using services::HubServer;

namespace {

constexpr double kPad = 12.0;
constexpr gui::KeyCode kF5 = 0x74; // uihost 의 기능 키 = VK_F1 + n (InputRouting)

// 계정 · 스토어 — 플랫폼 서비스가 없다 (PLATFORM_SERVICES). 영역과 상태만 보인다 — 가짜 데이터 없음
struct ServiceArea {
    std::string_view title;
    std::string_view detail;
};
constexpr std::array<ServiceArea, 5> kServiceAreas{{
    {"계정", "로그인 · 프로필 — 플랫폼 서비스 없음 (오프라인)"},
    {"스토어", "게임 찾기 · 받기 — 플랫폼 서비스 없음. 받은 .sbpkg 는 게임 탭 · GenesyraClient --play"},
    {"다운로드 · 업데이트", "프로그램 · 게임 업데이트 — 플랫폼 서비스 없음. 새 판은 배포 묶음으로"},
    {"친구 · 초대", "플랫폼 서비스 없음. 서버 주소로 직접 접속 (GenesyraClient --connect)"},
    {"클라우드 저장", "플랫폼 서비스 없음. 저장은 이 컴퓨터의 사용자 폴더"},
}};

std::string folderName(const std::filesystem::path& dir) {
    std::filesystem::path p = dir;
    if (!p.has_filename() && p.has_parent_path()) {
        p = p.parent_path();
    }
    const std::u8string s = p.filename().u8string();
    return {s.begin(), s.end()};
}

} // namespace

HubScreen::HubScreen(services::HubService& service, std::string version) : m_service(service), m_version(std::move(version)) {}

usize HubScreen::rowCount() const noexcept {
    switch (m_section) {
    case HubSection::Programs:
        return m_service.programs().size();
    case HubSection::Projects:
        return m_service.projects().size();
    case HubSection::Games:
        return m_service.games().size();
    case HubSection::Servers:
        return m_service.servers().size();
    case HubSection::Account:
        return kServiceAreas.size();
    }
    return 0;
}

std::optional<usize> HubScreen::selected() const noexcept {
    const auto key = m_list.selection();
    if (!key || static_cast<usize>(*key) >= rowCount()) {
        return std::nullopt;
    }
    return static_cast<usize>(*key);
}

void HubScreen::select(usize row) {
    if (row < rowCount()) {
        (void)m_list.select(static_cast<gui::ListItemKey>(row));
        (void)m_list.reveal(static_cast<gui::ListItemKey>(row));
    }
}

void HubScreen::rebuildRows() {
    const usize count = rowCount();
    const auto prev = m_list.selection();
    m_keys.clear(); // 갈래가 바뀌면 같은 수여도 다른 목록 — 늘 다시 놓는다
    kit::setIndexKeys(m_list, m_keys, count);
    if (count == 0) {
        (void)m_list.select(std::nullopt);
    } else if (!prev || static_cast<usize>(*prev) >= count) {
        (void)m_list.select(gui::ListItemKey{0});
    } else {
        (void)m_list.select(*prev);
    }
}

void HubScreen::selectSection(HubSection section) {
    if (section == m_section) {
        return;
    }
    m_section = section;
    (void)m_list.select(std::nullopt);
    rebuildRows();
    (void)m_list.scrollTo(0.0);
}

void HubScreen::refresh() {
    m_service.refresh(m_probeOnRefresh);
    rebuildRows();
    const usize warnings = m_service.warnings().size();
    m_status = warnings == 0 ? std::string("새로 읽었다") : std::format("새로 읽었다 — 경고 {}", warnings);
    m_failed = false;
}

void HubScreen::setStatus(services::HubResult r) {
    m_status = std::move(r.message);
    m_failed = r.failed;
}

std::string HubScreen::actionLabel(usize slot) const {
    static constexpr std::array<std::array<std::string_view, kActionSlots>, services::kHubSectionCount> kLabels{{
        {"실행", "", ""},
        {"Studio 로 열기", "IDE 로 열기", "새 프로젝트"},
        {"플레이", "", ""},
        {"멈추기", "", ""},
        {"", "", ""},
    }};
    return slot < kActionSlots ? std::string(kLabels[static_cast<usize>(m_section)][slot]) : std::string();
}

bool HubScreen::actionEnabled(usize slot) const {
    if (actionLabel(slot).empty()) {
        return false;
    }
    const auto sel = selected();
    switch (m_section) {
    case HubSection::Programs:
        return sel && m_service.launchable(*sel);
    case HubSection::Projects:
        if (slot == 2) {
            return true; // 새 프로젝트 — 고른 것과 상관없다
        }
        if (!sel || m_service.projects()[*sel].missing) {
            return false;
        }
        return slot == 1 || m_service.projects()[*sel].sandbox;
    case HubSection::Games:
        return sel && !m_service.games()[*sel].missing;
    case HubSection::Servers:
        return sel && m_service.servers()[*sel].alive;
    case HubSection::Account:
        return false;
    }
    return false;
}

void HubScreen::runAction(usize slot) {
    if (!actionEnabled(slot)) {
        return;
    }
    const usize sel = selected().value_or(0);
    switch (m_section) {
    case HubSection::Programs:
        setStatus(m_service.launchProgram(sel));
        break;
    case HubSection::Projects:
        setStatus(slot == 2 ? m_service.newProject() : m_service.openProject(sel, slot == 1));
        break;
    case HubSection::Games:
        setStatus(m_service.playGame(sel));
        break;
    case HubSection::Servers:
        setStatus(m_service.stopServer(sel));
        break;
    case HubSection::Account:
        break;
    }
}

HubScreen::Row HubScreen::rowOf(usize index) const {
    Row r;
    switch (m_section) {
    case HubSection::Programs: {
        const apps::InstalledProgram& p = m_service.programs()[index];
        r.title = p.name;
        r.detail = p.role;
        if (!p.present) {
            r.badge = "설치 안 됨";
            r.badgeTone = 3;
            r.dim = true;
        } else {
            r.detail += " · " + (p.version.empty() ? io::displayPath(p.path) : p.version);
            r.badge = p.name == "GenesyraHub" ? "지금 이것" : "있음";
            r.badgeTone = 1;
        }
        break;
    }
    case HubSection::Projects: {
        const HubProject& p = m_service.projects()[index];
        r.title = p.name.empty() ? folderName(p.dir) : p.name;
        r.detail = p.gameId.empty() ? io::displayPath(p.dir) : std::format("{} · {}", p.gameId, io::displayPath(p.dir));
        if (!p.openedAt.empty()) {
            r.detail += " · " + displayTime(p.openedAt);
        }
        if (p.missing) {
            r.badge = "폴더가 없다";
            r.badgeTone = 3;
            r.dim = true;
        } else {
            r.badge = p.inStudio && p.inIde ? "Studio · IDE" : p.inStudio ? "Studio" : p.sandbox ? "IDE" : "IDE · 폴더";
        }
        break;
    }
    case HubSection::Games: {
        const apps::RecentGame& g = m_service.games()[index];
        r.title = g.name.empty() ? (g.gameId.empty() ? folderName(g.path) : g.gameId) : g.name;
        r.detail = io::displayPath(g.path);
        if (!g.gameId.empty()) {
            r.detail = std::format("{}{} · {}", g.gameId, g.version.empty() ? std::string() : " " + g.version, r.detail);
        }
        if (!g.playedAt.empty()) {
            r.detail += " · " + displayTime(g.playedAt);
        }
        if (g.missing) {
            r.badge = "파일이 없다";
            r.badgeTone = 3;
            r.dim = true;
        }
        break;
    }
    case HubSection::Servers: {
        const HubServer& s = m_service.servers()[index];
        r.title = s.record.name;
        r.detail = std::format("pid {} · 포트 {} · {} · {}", s.record.pid, s.record.port, s.record.world, s.record.target);
        r.badge = s.alive ? "돈다" : "끝남";
        r.badgeTone = s.alive ? 1 : 0;
        r.dim = !s.alive;
        break;
    }
    case HubSection::Account:
        r.title = std::string(kServiceAreas[index].title);
        r.detail = std::string(kServiceAreas[index].detail);
        r.badge = "서비스 없음";
        r.badgeTone = 2;
        break;
    }
    return r;
}

std::string HubScreen::textOf(const Node& n) const {
    switch (n.role) {
    case Role::Title:
        return "Genesyra Hub";
    case Role::Version:
        return m_version.empty() ? std::string("플랫폼 런처") : std::format("플랫폼 런처 · {}", m_version);
    case Role::Tab: {
        const auto s = static_cast<HubSection>(n.index);
        std::string t(services::sectionTitle(s));
        if (s != HubSection::Account) {
            const usize count = s == HubSection::Programs   ? m_service.programs().size()
                                : s == HubSection::Projects ? m_service.projects().size()
                                : s == HubSection::Games    ? m_service.games().size()
                                                            : m_service.servers().size();
            t += std::format(" ({})", count);
        }
        return t;
    }
    case Role::Action:
        return actionLabel(n.index);
    case Role::Refresh:
        return "새로 고침";
    case Role::Quit:
        return "종료";
    case Role::Message:
        return m_status.empty() ? std::string(" ") : m_status;
    case Role::Warning: {
        const auto& w = m_service.warnings();
        if (w.empty()) {
            return " ";
        }
        return w.size() == 1 ? w.front() : std::format("{} (외 {})", w.front(), w.size() - 1);
    }
    default:
        return {};
    }
}

const HubScreen::Node* HubScreen::nodeOf(gui::ComponentHandle h) const {
    const auto it = std::find_if(m_nodes.begin(), m_nodes.end(), [&](const Node& n) { return n.handle == h; });
    return it == m_nodes.end() ? nullptr : &*it;
}

std::optional<gui::ComponentHandle> HubScreen::handleOf(Part part, usize index) const {
    for (const Node& n : m_nodes) {
        const bool match = (part == Part::Tab && n.role == Role::Tab && n.index == index) ||
                           (part == Part::List && n.role == Role::List) ||
                           (part == Part::Action && n.role == Role::Action && n.index == index) ||
                           (part == Part::Refresh && n.role == Role::Refresh) || (part == Part::Quit && n.role == Role::Quit);
        if (match) {
            return n.handle;
        }
    }
    return std::nullopt;
}

void HubScreen::activate(const Node& n) {
    switch (n.role) {
    case Role::Tab:
        selectSection(static_cast<HubSection>(n.index));
        // 목록으로 포커스를 돌린다 — ↑↓ · Enter 가 바로 그 갈래에
        if (const auto list = handleOf(Part::List); list && m_host != nullptr) {
            (void)m_host->input().setFocus(list);
        }
        break;
    case Role::Action:
        runAction(n.index);
        break;
    case Role::Refresh:
        refresh();
        break;
    case Role::Quit:
        m_quit = true;
        break;
    default:
        break;
    }
}

void HubScreen::moveSelection(std::ptrdiff_t delta, bool toEnd, bool toStart) {
    const usize n = m_list.itemCount();
    if (n == 0) {
        return;
    }
    std::ptrdiff_t at = 0;
    if (const auto key = m_list.selection()) {
        at = static_cast<std::ptrdiff_t>(m_list.indexOf(*key).value_or(0));
    }
    at = toStart ? 0 : toEnd ? static_cast<std::ptrdiff_t>(n) - 1 : at + delta;
    at = std::clamp<std::ptrdiff_t>(at, 0, static_cast<std::ptrdiff_t>(n) - 1);
    const auto key = m_list.itemKey(static_cast<usize>(at));
    (void)m_list.select(key);
    if (key) {
        (void)m_list.reveal(*key);
    }
}

gui::EventReply HubScreen::listEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    const Node* list = nodeOf(ev.receiver);
    if (list == nullptr) {
        return {};
    }
    if (const auto* p = std::get_if<gui::PointerEvent>(&ev.input)) {
        const gui::LayoutPoint local{p->x - list->bounds.x, p->y - list->bounds.y};
        const auto row = m_list.hitTest(local);
        switch (p->action) {
        case gui::PointerAction::down:
            if (p->button != gui::PointerButton::primary) {
                return {};
            }
            (void)m_host->input().setFocus(list->handle);
            (void)m_host->input().capturePointer(p->pointer, list->handle);
            m_pressKey = row ? std::optional<gui::ListItemKey>(row->key) : std::nullopt;
            m_pressWasSelected = row && m_list.selection() == row->key;
            if (row) {
                (void)m_list.select(row->key);
            }
            return {true, true};
        case gui::PointerAction::up: {
            (void)m_host->input().releasePointer(p->pointer);
            const bool same = row && m_pressKey && row->key == *m_pressKey;
            m_pressKey.reset();
            if (same && m_pressWasSelected && p->button == gui::PointerButton::primary) {
                runAction(0);
            }
            m_pressWasSelected = false;
            return {true, true};
        }
        case gui::PointerAction::cancel:
            m_pressKey.reset();
            m_pressWasSelected = false;
            return {true, false};
        default:
            return {};
        }
    }
    const auto& k = std::get<gui::KeyEvent>(ev.input);
    if (k.action != gui::KeyAction::down || k.chord.modifiers != gui::KeyModifiers::none) {
        return {};
    }
    switch (k.chord.key) {
    case gui::up_key:
        moveSelection(-1);
        return {true, true};
    case gui::down_key:
        moveSelection(+1);
        return {true, true};
    case gui::home_key:
        moveSelection(0, false, true);
        return {true, true};
    case gui::end_key:
        moveSelection(0, true, false);
        return {true, true};
    case gui::left_key:
    case gui::right_key: { // 갈래 넘기기 (끝에서 처음으로 돈다)
        const usize at = static_cast<usize>(m_section);
        const usize next = k.chord.key == gui::right_key ? (at + 1) % services::kHubSectionCount
                                                         : (at + services::kHubSectionCount - 1) % services::kHubSectionCount;
        selectSection(static_cast<HubSection>(next));
        return {true, true};
    }
    case gui::enter_key:
        if (!k.repeat) {
            runAction(0);
        }
        return {true, true};
    default:
        return {}; // F5 는 뿌리가 받는다 (어디에 포커스가 있어도)
    }
}

Expected<void> HubScreen::mount(uihost::UiHost& host) {
    m_host = &host;
    m_nodes.clear();
    m_pressKey.reset();
    m_pressWasSelected = false;

    std::vector<gui::ComponentSpec> specs;
    const auto push = [&](std::optional<usize> parent, Role role, gui::ComponentKey key, usize index = 0) {
        specs.push_back({parent, static_cast<gui::ComponentType>(role) + 1, key, true});
        Node n;
        n.role = role;
        n.index = index;
        m_nodes.push_back(std::move(n));
        return specs.size() - 1;
    };
    const usize root = push(std::nullopt, Role::Root, 0);
    push(root, Role::Title, 1);
    push(root, Role::Version, 2);
    const usize tabs = push(root, Role::Tabs, 3);
    for (usize i = 0; i < services::kHubSectionCount; ++i) {
        push(tabs, Role::Tab, static_cast<gui::ComponentKey>(i + 1), i);
    }
    push(root, Role::List, 4);
    const usize bar = push(root, Role::Bar, 5);
    for (usize i = 0; i < kActionSlots; ++i) {
        push(bar, Role::Action, static_cast<gui::ComponentKey>(i + 1), i);
    }
    push(bar, Role::Refresh, kActionSlots + 1);
    push(bar, Role::Quit, kActionSlots + 2);
    push(root, Role::Message, 6);
    push(root, Role::Warning, 7);

    auto handles = kit::commitTree(host, specs);
    if (!handles) {
        return std::unexpected(handles.error());
    }
    std::optional<gui::ComponentHandle> listHandle;
    for (usize i = 0; i < m_nodes.size(); ++i) {
        Node& n = m_nodes[i];
        n.handle = (*handles)[i];
        switch (n.role) {
        case Role::Root:
            // F5 = 새로 고침 — 포커스가 단추 · 목록 어디에 있어도 (거품 단계로 뿌리까지 온다)
            if (auto r = host.input().setHandler(n.handle,
                                                 [this](const gui::RoutedEvent& ev) -> gui::EventReply {
                                                     if (ev.phase == gui::EventPhase::capture) {
                                                         return {};
                                                     }
                                                     const auto* k = std::get_if<gui::KeyEvent>(&ev.input);
                                                     if (k == nullptr || k->action != gui::KeyAction::down || k->chord.key != kF5 ||
                                                         k->chord.modifiers != gui::KeyModifiers::none) {
                                                         return {};
                                                     }
                                                     if (!k->repeat) {
                                                         refresh();
                                                     }
                                                     return {true, true};
                                                 });
                !r) {
                return std::unexpected(uihost::toError(r.error(), "setHandler"));
            }
            break;
        case Role::List:
            listHandle = n.handle;
            if (auto r = host.input().setFocusable(n.handle, true); !r) {
                return std::unexpected(uihost::toError(r.error(), "setFocusable"));
            }
            if (auto r = host.input().setHandler(n.handle, [this](const gui::RoutedEvent& ev) { return listEvent(ev); }); !r) {
                return std::unexpected(uihost::toError(r.error(), "setHandler"));
            }
            if (auto r = host.setWheelHandler(n.handle,
                                              [this](f32, f32 dy) {
                                                  (void)m_list.scrollBy(-static_cast<double>(dy) * kRowHeight * 3.0);
                                                  return true;
                                              });
                !r) {
                return r;
            }
            break;
        case Role::Tab:
        case Role::Action:
        case Role::Refresh:
        case Role::Quit: {
            const usize ni = i;
            n.button = kit::bindButton(host, n.handle, [this, ni] { activate(m_nodes[ni]); });
            break;
        }
        default:
            break;
        }
    }
    rebuildRows();
    if (listHandle) {
        if (auto r = host.input().setFocus(listHandle); !r) {
            return std::unexpected(uihost::toError(r.error(), "setFocus"));
        }
    }
    return {};
}

Expected<void> HubScreen::layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) {
    if (tree.components.size() != m_nodes.size()) {
        return makeError(ErrorCode::Unknown, "Hub 화면: 트리와 노드 수가 다르다");
    }
    const gui::LayoutSize vp = host.viewport();
    const double inner = kit::fit(vp.width - 64.0);
    // 목록 = 남는 높이 (제목 · 탭 · 단추 줄 · 결과 · 경고 · 여백), 적어도 행 둘
    const double listH = std::max(kRowHeight * 2.0, vp.height - 300.0);
    for (const Node& n : m_nodes) {
        gui::LayoutNode node;
        node.component = n.handle;
        gui::LayoutStyle& st = node.style;
        switch (n.role) {
        case Role::Root:
            st.kind = gui::LayoutKind::column;
            st.padding = {32, 26, 32, 18};
            st.gap = 10;
            break;
        case Role::Tabs:
        case Role::Bar:
            st.kind = gui::LayoutKind::row;
            st.gap = n.role == Role::Tabs ? 6 : 12;
            break;
        case Role::List:
            st.preferred_width = inner;
            st.preferred_height = listH;
            break;
        case Role::Action:
            if (actionLabel(n.index).empty()) {
                st.preferred_width = 0; // 이 갈래에 없는 칸 — 자리를 차지하지 않는다
                st.preferred_height = 0;
                break;
            }
            st.padding = {16, 8, 16, 8};
            node.intrinsic = kit::textIntrinsic(host.text(), textOf(n), 15.0);
            break;
        case Role::Tab:
        case Role::Refresh:
        case Role::Quit:
            st.padding = {16, 8, 16, 8};
            node.intrinsic = kit::textIntrinsic(host.text(), textOf(n), 15.0);
            break;
        case Role::Title:
            node.intrinsic = kit::textIntrinsic(host.text(), textOf(n), 28.0);
            break;
        default:
            node.intrinsic = kit::textIntrinsic(host.text(), textOf(n), 13.0);
            break;
        }
        out.push_back(std::move(node));
    }
    return {};
}

Expected<void> HubScreen::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const editor::services::StudioColors& c = editor::services::studioColors(m_theme);
    const auto hit = host.pointerHit();
    const auto focusR = host.input().focus();
    const std::optional<gui::ComponentHandle> focus = focusR ? *focusR : std::nullopt;
    const auto tone = [&](u8 t) {
        return t == 1 ? kit::rc(c.success) : t == 2 ? kit::rc(c.warning) : t == 3 ? kit::rc(c.error) : kit::rc(c.muted);
    };
    for (const gui::LayoutBox& box : frame.boxes()) {
        const auto it = std::find_if(m_nodes.begin(), m_nodes.end(), [&](const Node& n) { return n.handle == box.component; });
        if (it == m_nodes.end()) {
            continue;
        }
        Node& n = *it;
        n.bounds = box.bounds;
        const double w = box.bounds.width;
        const double h = box.bounds.height;
        std::vector<gui::DrawCommand> draws;
        bool clip = false;
        switch (n.role) {
        case Role::Root:
            draws.push_back(gui::FillRect{{0, 0, w, h}, kit::rc(c.background)});
            break;
        case Role::Title:
            draws.push_back(gui::DrawText{{0, 0, w, h}, kit::kFont, 28.0, textOf(n), kit::rc(c.text)});
            break;
        case Role::Version:
            draws.push_back(gui::DrawText{{0, 0, w, h}, kit::kFont, 13.0, textOf(n), kit::rc(c.muted)});
            break;
        case Role::Tab: {
            // 지금 갈래 = 강조 채움 (주 단추 모양)
            const bool current = static_cast<HubSection>(n.index) == m_section;
            draws = kit::button(host, box, kit::visualOf(*n.button, host), textOf(n), 15.0, current, c);
            break;
        }
        case Role::Action:
            if (actionLabel(n.index).empty() || w <= 0.0) {
                break;
            }
            draws = actionEnabled(n.index) ? kit::button(host, box, kit::visualOf(*n.button, host), textOf(n), 15.0, n.index == 0, c)
                                           : kit::disabledButton(host, box, textOf(n), 15.0, c);
            break;
        case Role::Refresh:
        case Role::Quit:
            draws = kit::button(host, box, kit::visualOf(*n.button, host), textOf(n), 15.0, false, c);
            break;
        case Role::List: {
            clip = true;
            const bool focused = focus && *focus == n.handle;
            (void)m_list.resize({w, h}, kRowHeight);
            draws.push_back(gui::FillRect{{0, 0, w, h}, kit::rc(c.surface)});
            const gui::ListRange range = m_list.visibleRange();
            for (usize i = range.first; i < range.past; ++i) {
                const auto vr = m_list.visibleRow(i);
                if (!vr || static_cast<usize>(vr->key) >= rowCount()) {
                    continue;
                }
                const Row row = rowOf(static_cast<usize>(vr->key));
                const gui::LayoutRect r = vr->bounds;
                const bool pressing = hit && *hit == n.handle && m_pressKey && *m_pressKey == vr->key;
                draws.push_back(gui::FillRect{{r.x, r.y + 1, r.width, kit::fit(r.height - 2)},
                                              vr->selected ? kit::rc(c.header)
                                              : pressing   ? kit::rc(c.headerHover)
                                                           : kit::rc(c.elevated)});
                if (vr->selected && focused) {
                    draws.push_back(gui::FillRect{{r.x, r.y + 1, 3, kit::fit(r.height - 2)}, kit::rc(c.accent)});
                }
                double badgeW = 0.0;
                if (!row.badge.empty()) {
                    badgeW = host.text().measure(row.badge, 12.0).width;
                    draws.push_back(gui::DrawText{{kit::fit(r.x + r.width - kPad - badgeW), r.y + 6, badgeW, 18}, kit::kFont, 12.0,
                                                  row.badge, tone(row.badgeTone)});
                }
                const double titleW = kit::fit(r.width - 2 * kPad - (badgeW > 0 ? badgeW + kPad : 0.0));
                draws.push_back(gui::DrawText{{r.x + kPad, r.y + 5, titleW, 20}, kit::kFont, 16.0, row.title,
                                              row.dim ? kit::rc(c.muted) : kit::rc(c.text)});
                draws.push_back(gui::DrawText{{r.x + kPad, r.y + 28, kit::fit(r.width - 2 * kPad), 16}, kit::kFont, 12.0, row.detail,
                                              kit::rc(c.muted)});
            }
            if (m_list.itemCount() == 0) {
                const std::string_view empty = m_section == HubSection::Projects ? "최근 프로젝트가 없다 — 새 프로젝트로 Studio 를 연다"
                                               : m_section == HubSection::Games  ? "아직 연 게임이 없다 — .sbpkg 를 GenesyraClient 로 열면 여기 남는다"
                                               : m_section == HubSection::Servers ? "띄운 서버가 없다 — genesyra server start <프로젝트>"
                                                                                  : "없음";
                draws.push_back(gui::DrawText{{kPad, kPad, kit::fit(w - 2 * kPad), 22}, kit::kFont, 14.0, std::string(empty),
                                              kit::rc(c.muted)});
            }
            break;
        }
        case Role::Message:
            draws.push_back(gui::DrawText{{0, 0, w, h}, kit::kFont, 13.0, textOf(n), m_failed ? kit::rc(c.error) : kit::rc(c.success)});
            break;
        case Role::Warning:
            draws.push_back(gui::DrawText{{0, 0, w, h}, kit::kFont, 13.0, textOf(n), kit::rc(c.warning)});
            break;
        default:
            break;
        }
        if (!draws.empty()) {
            out.add(n.handle, std::move(draws), clip);
        }
    }
    return {};
}

} // namespace sbx::hub::gui
