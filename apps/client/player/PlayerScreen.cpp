#include "apps/client/player/PlayerScreen.hpp"

#include <algorithm>
#include <format>
#include <utility>

namespace sbx::client {

namespace {

constexpr double kPad = 12.0;
constexpr double kFieldEm = 15.0;
constexpr double kFieldPad = 8.0;
constexpr double kRowHeight = 64.0;
constexpr double kForgetWidth = 84.0;
constexpr double kNoticesWidth = 420.0;
constexpr double kLine = 1.3; // 줄 높이 = em × 이것
constexpr double kWheelStep = 48.0; // 휠 한 칸 (uihost DocumentView 와 같다)

gui::RenderColor rc(theme::Rgba8 c) {
    return {c.r, c.g, c.b, c.a};
}

double fit(double v) {
    return v > 0.0 ? v : 0.0;
}

std::string utf8(const std::filesystem::path& p) {
    const std::u8string u = p.generic_u8string();
    return {u.begin(), u.end()};
}

// 붙여 넣은 경로의 앞뒤 빈칸 · 따옴표 (탐색기의 "경로로 복사")
std::string trimmed(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '"')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '"')) {
        s.remove_suffix(1);
    }
    return std::string(s);
}

const theme::StudioColors& colors() {
    return theme::studioColors(theme::StudioTheme::Dark); // 받는 사람은 테마를 고르지 않는다 (어두움 — ImGui Player 와 같다)
}

bool keyDown(const gui::RoutedEvent& ev, gui::KeyCode key) {
    const auto* k = std::get_if<gui::KeyEvent>(&ev.input);
    return k != nullptr && k->action == gui::KeyAction::down && k->chord.key == key;
}

} // namespace

bool PlayerScreen::setModel(PlayerScreenModel model) {
    if (model == m_model) {
        return false;
    }
    const bool noticesShown = !m_model.notices.empty() && m_model.noticesOpen;
    const bool noticesNow = !model.notices.empty() && model.noticesOpen;
    const bool reshape = model.mode != m_model.mode || model.recent.size() != m_model.recent.size() ||
                         model.notices.size() != m_model.notices.size() || noticesShown != noticesNow ||
                         model.error.has_value() != m_model.error.has_value() || m_nodes.empty();
    if (model.mode != m_model.mode) {
        m_scroll = 0.0; // 다른 화면 — 맨 위부터
        m_revealed.reset();
    }
    m_model = std::move(model);
    return reshape;
}

std::optional<PlayerAction> PlayerScreen::takeAction() {
    return std::exchange(m_action, std::nullopt);
}

bool PlayerScreen::takeCloseNotices() {
    return std::exchange(m_closeNotices, false);
}

bool PlayerScreen::covers(double x, double y) const noexcept {
    if (m_model.mode != PlayerScreenMode::World) {
        return !m_nodes.empty(); // 홈 · 오류는 창 전체
    }
    for (const Node& n : m_nodes) {
        if (n.role == Role::Notices) {
            const gui::LayoutRect& b = n.bounds;
            return x >= b.x && y >= b.y && x < b.x + b.width && y < b.y + b.height;
        }
    }
    return false;
}

std::optional<gui::ComponentHandle> PlayerScreen::handleOf(Part part) const {
    const Role role = part == Part::Path           ? Role::Path
                      : part == Part::Open         ? Role::Open
                      : part == Part::Quit         ? Role::Quit
                      : part == Part::Report       ? Role::Report
                      : part == Part::Back         ? Role::Back
                                                   : Role::CloseNotices;
    for (const Node& n : m_nodes) {
        if (n.role == role) {
            return n.handle;
        }
    }
    return std::nullopt;
}

std::optional<gui::ComponentHandle> PlayerScreen::gameRow(usize index) const {
    for (const Node& n : m_nodes) {
        if (n.role == Role::Game && n.index == index) {
            return n.handle;
        }
    }
    return std::nullopt;
}

std::optional<gui::ComponentHandle> PlayerScreen::forgetRow(usize index) const {
    for (const Node& n : m_nodes) {
        if (n.role == Role::Forget && n.index == index) {
            return n.handle;
        }
    }
    return std::nullopt;
}

std::string PlayerScreen::textOf(const Node& n) const {
    switch (n.role) {
    case Role::Title:
        return m_model.mode == PlayerScreenMode::Error && m_model.error ? m_model.error->title : std::string("Genesyra Player");
    case Role::Subtitle:
        return m_model.mode == PlayerScreenMode::Error && m_model.error
                   ? m_model.error->advice
                   : std::format("게임 파일 (.sbpkg) 을 연다 — Genesyra {}", m_model.version);
    case Role::Open:
        return "열기";
    case Role::Message:
        return m_model.message;
    case Role::Heading:
        return m_model.mode == PlayerScreenMode::Error ? "자세히" : "최근 게임";
    case Role::Empty:
        return "아직 연 게임이 없다 — 받은 .sbpkg 파일을 열면 여기 남는다";
    case Role::Forget:
        return "빼기";
    case Role::Report:
        return "보고 묶음 만들기";
    case Role::Back:
        return "다른 게임 열기";
    case Role::Quit:
        return "끝내기";
    case Role::ReportPath:
        return m_model.reportPath.empty() ? std::string() : std::format("보고 묶음: {}", m_model.reportPath);
    case Role::NoticesTitle:
        return "알림";
    case Role::CloseNotices:
        return "닫기";
    default:
        return {};
    }
}

double PlayerScreen::emOf(Role role) const noexcept {
    switch (role) {
    case Role::Title:
        return 26.0;
    case Role::Heading:
    case Role::NoticesTitle:
        return 17.0;
    case Role::Message:
    case Role::ReportPath:
    case Role::Empty:
        return 14.0;
    default:
        return 15.0;
    }
}

double PlayerScreen::columnWidth() const noexcept {
    return std::min(720.0, fit(m_viewport.width - 64.0));
}

std::vector<std::string> PlayerScreen::wrapped(const std::string& text, double em, double width) const {
    // 글자 단위 줄 바꿈 (낱말 경계를 먼저 — 빈칸) — 오류의 자세히 · 알림. '\n' 은 새 줄
    std::vector<std::string> lines;
    if (m_host == nullptr || width <= em) {
        lines.push_back(text);
        return lines;
    }
    const uihost::ITextMeasure& m = m_host->text();
    usize start = 0;
    while (start <= text.size()) {
        const usize nl = text.find('\n', start);
        const std::string_view para = std::string_view(text).substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        usize from = 0;
        do {
            usize end = para.size();
            if (m.measure(para.substr(from), em).width > width) {
                // 들어가는 가장 긴 앞부분 — UTF-8 글자 경계에서
                usize lo = from, best = from;
                for (usize i = from + 1; i <= para.size(); ++i) {
                    if (i < para.size() && (static_cast<unsigned char>(para[i]) & 0xC0) == 0x80) {
                        continue;
                    }
                    if (m.measure(para.substr(from, i - from), em).width > width) {
                        break;
                    }
                    best = i;
                    if (i < para.size() && para[i] == ' ') {
                        lo = i;
                    }
                }
                end = lo > from ? lo : std::max(best, from + 1);
            }
            lines.emplace_back(para.substr(from, end - from));
            from = end;
            while (from < para.size() && para[from] == ' ') {
                ++from;
            }
        } while (from < para.size());
        if (nl == std::string::npos) {
            break;
        }
        start = nl + 1;
    }
    return lines;
}

void PlayerScreen::activate(const Node& n) {
    switch (n.role) {
    case Role::Open: {
        const std::string p = trimmed(m_path);
        if (!p.empty()) {
            m_action = PlayerAction{PlayerAction::Kind::OpenGame, std::filesystem::path(std::u8string(p.begin(), p.end()))};
        }
        break;
    }
    case Role::Game:
        if (n.index < m_model.recent.size() && !m_model.recent[n.index].missing) {
            m_action = PlayerAction{PlayerAction::Kind::OpenGame, m_model.recent[n.index].path};
        }
        break;
    case Role::Forget:
        if (n.index < m_model.recent.size()) {
            m_action = PlayerAction{PlayerAction::Kind::Forget, m_model.recent[n.index].path};
        }
        break;
    case Role::Report:
        if (m_model.reportPath.empty()) {
            m_action = PlayerAction{PlayerAction::Kind::MakeReport, {}};
        }
        break;
    case Role::Back:
        m_action = PlayerAction{PlayerAction::Kind::Back, {}};
        break;
    case Role::Quit:
        m_action = PlayerAction{PlayerAction::Kind::Quit, {}};
        break;
    case Role::CloseNotices:
        m_closeNotices = true;
        break;
    default:
        break;
    }
}

void PlayerScreen::editPath(std::string_view text) {
    if (!m_pathInput) {
        return;
    }
    if (auto session = m_pathInput->beginInput(); session && *session) {
        (void)m_pathInput->edit(**session, gui::TextEdit{gui::TextEditAction::replace_selection, text, false, std::nullopt},
                                m_host->editCallbacks([this](std::string_view v) -> gui::Result<void> {
                                    m_path = std::string(v);
                                    return {};
                                }));
    }
}

gui::EventReply PlayerScreen::pathEvent(const gui::RoutedEvent& ev) {
    const auto r = m_pathInput->handle(ev, m_host->editCallbacks([this](std::string_view v) -> gui::Result<void> {
        m_path = std::string(v);
        return {};
    }));
    // 눌러 캐럿 놓기 — 자리는 호스트의 글자 배치가 안다 (그래핌 경계)
    if (const auto* p = std::get_if<gui::PointerEvent>(&ev.input);
        p != nullptr && p->action == gui::PointerAction::down && ev.phase == gui::EventPhase::target) {
        for (const Node& n : m_nodes) {
            if (n.role == Role::Path) {
                const usize at = uihost::caretFromX(m_host->text(), m_path, kFieldEm, p->x - n.bounds.x - kFieldPad);
                if (auto session = m_pathInput->beginInput(); session && *session) {
                    (void)m_pathInput->setSelection(**session, {at, at});
                }
            }
        }
    }
    if (r && r->handled) {
        return *r;
    }
    if (ev.phase == gui::EventPhase::target && keyDown(ev, gui::enter_key)) {
        for (const Node& n : m_nodes) {
            if (n.role == Role::Open) {
                activate(n);
            }
        }
        return {true, true};
    }
    return r ? *r : gui::EventReply{};
}

Expected<void> PlayerScreen::mount(uihost::UiHost& host) {
    m_host = &host;
    m_nodes.clear();
    m_action.reset();
    m_closeNotices = false;
    m_pathInput.reset();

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
    gui::ComponentKey key = 1;
    if (!m_model.notices.empty() && m_model.noticesOpen) {
        const usize card = push(root, Role::Notices, key++);
        const usize head = push(card, Role::NoticesHead, 1);
        push(head, Role::NoticesTitle, 1);
        push(head, Role::CloseNotices, 2);
        for (usize i = 0; i < m_model.notices.size(); ++i) {
            push(card, Role::Notice, static_cast<gui::ComponentKey>(i + 2), i);
        }
    }
    if (m_model.mode != PlayerScreenMode::World) {
        const usize col = push(root, Role::Column, key++);
        gui::ComponentKey k = 1;
        push(col, Role::Title, k++);
        push(col, Role::Subtitle, k++);
        if (m_model.mode == PlayerScreenMode::Home) {
            const usize row = push(col, Role::PathRow, k++);
            push(row, Role::Path, 1);
            push(row, Role::Open, 2);
            push(col, Role::Message, k++);
            push(col, Role::Heading, k++);
            if (m_model.recent.empty()) {
                push(col, Role::Empty, k++);
            }
            for (usize i = 0; i < m_model.recent.size(); ++i) {
                const usize gr = push(col, Role::GameRow, k++, i);
                push(gr, Role::Game, 1, i);
                push(gr, Role::Forget, 2, i);
            }
            const usize bar = push(col, Role::Buttons, k++);
            push(bar, Role::Quit, 1);
        } else {
            push(col, Role::Heading, k++);
            push(col, Role::Detail, k++);
            const usize bar = push(col, Role::Buttons, k++);
            push(bar, Role::Report, 1);
            push(bar, Role::Back, 2);
            push(bar, Role::Quit, 3);
            push(col, Role::ReportPath, k++);
        }
    }

    if (auto r = host.tree().commit(specs); !r) {
        return std::unexpected(uihost::toError(r.error(), "Player 화면 트리 게시"));
    }
    auto snapshot = host.tree().snapshot();
    if (!snapshot || snapshot->components.size() != m_nodes.size()) {
        return makeError(ErrorCode::Unknown, "Player 화면: 게시한 트리를 읽지 못했다");
    }
    const auto check = [](gui::Result<void> r, std::string_view what) -> Expected<void> {
        if (!r) {
            return std::unexpected(uihost::toError(r.error(), what));
        }
        return {};
    };
    std::optional<gui::ComponentHandle> first;
    for (usize i = 0; i < m_nodes.size(); ++i) {
        Node& n = m_nodes[i];
        n.handle = snapshot->components[i].handle;
        switch (n.role) {
        case Role::Path: {
            m_pathInput = std::make_unique<gui::TextInput>(host.input(), n.handle, 1024);
            if (auto r = check(m_pathInput->setEnabled(true), "TextInput::setEnabled"); !r) {
                return r;
            }
            if (auto r = check(m_pathInput->setText(m_path), "TextInput::setText"); !r) {
                return r;
            }
            if (auto r = check(host.input().setHandler(n.handle, [this](const gui::RoutedEvent& ev) { return pathEvent(ev); }),
                               "setHandler");
                !r) {
                return r;
            }
            uihost::TextTarget target;
            target.insert = [this](std::string_view s) { editPath(s); };
            target.caret = [this]() -> std::optional<gui::LayoutRect> {
                const usize caret = std::min(m_pathInput->selection().caret, m_path.size());
                const double x = kFieldPad + m_host->text().measure(std::string_view(m_path).substr(0, caret), kFieldEm).width;
                return gui::LayoutRect{x, kFieldPad, 1.0, kFieldEm * 1.25};
            };
            if (auto r = host.setTextTarget(n.handle, std::move(target)); !r) {
                return r;
            }
            first = n.handle;
            break;
        }
        case Role::Open:
        case Role::Game:
        case Role::Forget:
        case Role::Report:
        case Role::Back:
        case Role::Quit:
        case Role::CloseNotices: {
            n.button = std::make_unique<gui::Button>(host.input(), n.handle);
            const bool enabled = !(n.role == Role::Report && !m_model.reportPath.empty()) &&
                                 !(n.role == Role::Game && n.index < m_model.recent.size() && m_model.recent[n.index].missing);
            if (auto r = check(n.button->setEnabled(enabled), "Button::setEnabled"); !r) {
                return r;
            }
            const usize ni = i;
            if (auto r = check(host.input().setHandler(n.handle,
                                                       [this, ni](const gui::RoutedEvent& ev) -> gui::EventReply {
                                                           Node& self = m_nodes[ni];
                                                           const auto b = self.button->handle(ev);
                                                           if (!b) {
                                                               return {};
                                                           }
                                                           if (b->activated) {
                                                               activate(self);
                                                           }
                                                           return b->reply;
                                                       }),
                               "setHandler");
                !r) {
                return r;
            }
            if (!first && n.role != Role::CloseNotices && enabled) {
                first = n.handle;
            }
            break;
        }
        default:
            break;
        }
    }
    // 홈 · 오류: 뿌리가 휠을 받는다 (안쪽에 다른 스크롤 영역이 없다). 게임 안의 휠은 게임 것
    if (m_model.mode != PlayerScreenMode::World && !m_nodes.empty()) {
        if (auto r = host.setWheelHandler(m_nodes.front().handle,
                                          [this](f32, f32 dy) { return scrollBy(-static_cast<double>(dy) * kWheelStep); });
            !r) {
            return r;
        }
    }
    // 첫 포커스 = 경로 칸 (홈) · 첫 단추 (오류). 게임 안 (알림만) 은 포커스를 가져가지 않는다 — 키는 게임 것
    if (first && m_model.mode != PlayerScreenMode::World) {
        if (auto r = check(host.input().setFocus(first), "setFocus"); !r) {
            return r;
        }
    }
    return {};
}

Expected<void> PlayerScreen::layout(uihost::UiHost& host, const gui::ComponentSnapshot& tree, std::vector<gui::LayoutNode>& out) {
    if (tree.components.size() != m_nodes.size()) {
        return makeError(ErrorCode::Unknown, "Player 화면: 트리와 노드 수가 다르다");
    }
    m_viewport = host.viewport();
    const double colW = columnWidth();
    const double side = fit((m_viewport.width - colW) / 2.0);
    const double noticesW = std::min(kNoticesWidth, fit(m_viewport.width - 32.0));
    const auto intrinsic = [&host](std::string s, double em) -> gui::LayoutNode::Intrinsic {
        return [&host, s = std::move(s), em](const gui::LayoutConstraints&) -> gui::Result<gui::LayoutSize> {
            return host.text().measure(s, em);
        };
    };
    for (const Node& n : m_nodes) {
        gui::LayoutNode node;
        node.component = n.handle;
        gui::LayoutStyle& st = node.style;
        switch (n.role) {
        case Role::Root:
            st.kind = gui::LayoutKind::column;
            st.gap = 16;
            st.padding = {16, 16, 16, 16};
            st.preferred_width = m_viewport.width;
            st.preferred_height = m_viewport.height;
            break;
        case Role::Notices:
            st.kind = gui::LayoutKind::column;
            st.gap = 6;
            st.padding = {fit(m_viewport.width - 32.0 - noticesW) + kPad, kPad, kPad, kPad};
            st.preferred_width = fit(m_viewport.width - 32.0);
            break;
        case Role::NoticesHead:
            st.kind = gui::LayoutKind::row;
            st.gap = 8;
            break;
        case Role::NoticesTitle:
            st.preferred_width = fit(noticesW - 2 * kPad - 8 - 64);
            st.preferred_height = 24;
            break;
        case Role::CloseNotices:
            st.preferred_width = 64;
            st.preferred_height = 26;
            break;
        case Role::Notice: {
            const auto lines = wrapped(m_model.notices[n.index], 14.0, fit(noticesW - 2 * kPad - 14));
            st.preferred_width = fit(noticesW - 2 * kPad);
            st.preferred_height = static_cast<double>(lines.size()) * 14.0 * kLine;
            break;
        }
        case Role::Column:
            st.kind = gui::LayoutKind::column;
            st.gap = 10;
            st.padding = {fit(side - 16.0), 24, 0, 0};
            break;
        case Role::PathRow:
        case Role::Buttons:
            st.kind = gui::LayoutKind::row;
            st.gap = 10;
            break;
        case Role::Path:
            st.preferred_width = fit(colW - 120.0);
            st.preferred_height = 34;
            break;
        case Role::Open:
            st.preferred_width = 110;
            st.preferred_height = 34;
            break;
        case Role::GameRow:
            st.kind = gui::LayoutKind::row;
            st.gap = 8;
            break;
        case Role::Game:
            st.preferred_width = fit(colW - kForgetWidth - 8.0);
            st.preferred_height = kRowHeight;
            break;
        case Role::Forget:
            st.preferred_width = kForgetWidth;
            st.preferred_height = kRowHeight;
            break;
        case Role::Detail: {
            const std::string detail = m_model.error ? m_model.error->detail : std::string();
            st.preferred_width = colW;
            st.preferred_height = static_cast<double>(wrapped(detail, 14.0, colW).size()) * 14.0 * kLine;
            break;
        }
        case Role::Report:
        case Role::Back:
        case Role::Quit:
            st.padding = {14, 8, 14, 8};
            node.intrinsic = intrinsic(textOf(n), emOf(n.role));
            break;
        case Role::Title:
        case Role::Subtitle:
        case Role::Message:
        case Role::Heading:
        case Role::Empty:
        case Role::ReportPath:
            st.preferred_width = colW;
            st.preferred_height = emOf(n.role) * kLine;
            break;
        default:
            node.intrinsic = intrinsic(textOf(n), emOf(n.role));
            break;
        }
        out.push_back(std::move(node));
    }
    return {};
}

bool PlayerScreen::insideColumn(Role role) noexcept {
    switch (role) {
    case Role::Root:
    case Role::Column:
    case Role::Notices:
    case Role::NoticesHead:
    case Role::NoticesTitle:
    case Role::CloseNotices:
    case Role::Notice:
        return false;
    default:
        return true;
    }
}

std::optional<gui::ComponentHandle> PlayerScreen::columnHandle() const noexcept {
    for (const Node& n : m_nodes) {
        if (n.role == Role::Column) {
            return n.handle;
        }
    }
    return std::nullopt;
}

// 스크롤 영역 = 본문 열 (Column) — 뿌리 열이 창 높이로 줄인 상자는 그대로 두고 안의 줄이 움직인다 (맞힘 상자는 열에 잘린다)
std::vector<gui::LayoutScroll> PlayerScreen::scrolls() const {
    const auto column = columnHandle();
    if (!column || m_scroll <= 0.0) {
        return {};
    }
    return {gui::LayoutScroll{*column, {0.0, m_scroll}}};
}

bool PlayerScreen::scrollBy(double delta) {
    const double next = std::clamp(m_scroll + delta, 0.0, m_scrollRange);
    if (next == m_scroll) {
        return false;
    }
    m_scroll = next;
    return true;
}

// 배치가 끝난 뒤 (paint 앞): 열 안 내용의 아래 끝으로 범위를 다시 재고, 포커스가 열 안의 다른 부분으로 옮겨 갔으면 그 상자가 열 안에
// 보이게 오프셋을 고친다 — 고친 값은 다음 frame 의 배치부터 (이 frame 은 이미 배치됐다). 열 안 상자는 스크롤로 옮겨진 자리라
// m_scroll 을 더하면 내용 좌표
void PlayerScreen::updateScroll(const gui::LayoutFrame& frame, std::optional<gui::ComponentHandle> focus) {
    const auto column = columnHandle();
    if (!column) {
        m_scroll = 0.0;
        m_scrollRange = 0.0;
        return;
    }
    std::optional<gui::LayoutRect> area;
    std::optional<gui::LayoutRect> focused;
    double bottom = 0.0;
    for (const gui::LayoutBox& box : frame.boxes()) {
        if (box.component == *column) {
            area = box.bounds;
            continue;
        }
        const auto it = std::find_if(m_nodes.begin(), m_nodes.end(), [&](const Node& n) { return n.handle == box.component; });
        if (it == m_nodes.end() || !insideColumn(it->role)) {
            continue;
        }
        bottom = std::max(bottom, box.bounds.y + box.bounds.height + m_scroll);
        if (focus && box.component == *focus) {
            focused = box.bounds;
        }
    }
    if (!area) {
        return;
    }
    const double areaBottom = area->y + area->height;
    m_scrollRange = std::max(0.0, bottom - areaBottom);
    if (focus != m_revealed) {
        m_revealed = focus;
        if (focused) {
            if (focused->y < area->y) {
                m_scroll -= area->y - focused->y;
            } else if (focused->y + focused->height > areaBottom) {
                m_scroll += focused->y + focused->height - areaBottom;
            }
        }
    }
    m_scroll = std::clamp(m_scroll, 0.0, m_scrollRange);
}

Expected<void> PlayerScreen::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const theme::StudioColors& c = colors();
    const auto hit = host.pointerHit();
    const auto focusR = host.input().focus();
    const std::optional<gui::ComponentHandle> focus = focusR ? *focusR : std::nullopt;
    updateScroll(frame, focus);
    const double noticesW = std::min(kNoticesWidth, fit(m_viewport.width - 32.0));
    for (const gui::LayoutBox& box : frame.boxes()) {
        const auto it = std::find_if(m_nodes.begin(), m_nodes.end(), [&](const Node& n) { return n.handle == box.component; });
        if (it == m_nodes.end()) {
            continue;
        }
        Node& n = *it;
        n.bounds = box.bounds;
        const double w = box.bounds.width;
        const double h = box.bounds.height;
        const bool focused = focus && *focus == n.handle;
        gui::ControlVisualState vs;
        if (n.button) {
            if (auto v = n.button->visualState(hit)) {
                vs = *v;
            }
        }
        std::vector<gui::DrawCommand> d;
        bool clip = false;
        const auto text = [&](double x, double y, double tw, const std::string& s, double em, theme::Rgba8 color) {
            d.push_back(gui::DrawText{{x, y, fit(tw), em * kLine}, kFont, em, s, rc(color)});
        };
        switch (n.role) {
        case Role::Root:
            if (m_model.mode != PlayerScreenMode::World) {
                d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
            }
            break;
        case Role::Column:
            clip = m_scrollRange > 0.0; // 스크롤 중 — 열 밖 (알림 카드 · 창 가장자리) 으로 줄이 비치지 않게
            break;
        case Role::Notices: {
            // 카드는 오른쪽 위 — 상자 안의 왼쪽 여백 뒤 (layout 의 padding 과 같은 자리)
            const double x0 = fit(w - noticesW);
            n.bounds = {box.bounds.x + x0, box.bounds.y, noticesW, h};
            d.push_back(gui::FillRect{{x0, 0, noticesW, h}, rc(c.elevated)});
            d.push_back(gui::FillRect{{x0, 0, 3, h}, rc(c.warning)});
            break;
        }
        case Role::NoticesTitle:
        case Role::Title:
        case Role::Heading:
            text(0, 0, w, textOf(n), emOf(n.role), c.text);
            break;
        case Role::Subtitle:
        case Role::Empty:
            text(0, 0, w, textOf(n), emOf(n.role), c.muted);
            break;
        case Role::Message:
            text(0, 0, w, textOf(n), emOf(n.role), m_model.failed ? c.error : c.success);
            break;
        case Role::ReportPath:
            text(0, 0, w, textOf(n), emOf(n.role), c.success);
            break;
        case Role::Notice: {
            const auto lines = wrapped(m_model.notices[n.index], 14.0, fit(w - 14));
            d.push_back(gui::FillRect{{2, 7, 4, 4}, rc(c.muted)});
            for (usize i = 0; i < lines.size(); ++i) {
                text(14, static_cast<double>(i) * 14.0 * kLine, w - 14, lines[i], 14.0, c.text);
            }
            break;
        }
        case Role::Detail: {
            const auto lines = wrapped(m_model.error ? m_model.error->detail : std::string(), 14.0, w);
            for (usize i = 0; i < lines.size(); ++i) {
                text(0, static_cast<double>(i) * 14.0 * kLine, w, lines[i], 14.0, c.muted);
            }
            break;
        }
        case Role::Path: {
            clip = true;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.elevated)});
            d.push_back(gui::FillRect{{0, fit(h - 2), w, 2}, focused ? rc(c.accent) : rc(c.border)});
            const gui::TextSelection sel = m_pathInput ? m_pathInput->selection() : gui::TextSelection{};
            const usize a = std::min({sel.anchor, sel.caret, m_path.size()});
            const usize b = std::min(std::max(sel.anchor, sel.caret), m_path.size());
            const std::string_view v = m_path;
            if (focused && a != b) {
                const double x0 = host.text().measure(v.substr(0, a), kFieldEm).width;
                const double x1 = host.text().measure(v.substr(0, b), kFieldEm).width;
                d.push_back(gui::FillRect{{kFieldPad + x0, 5, fit(x1 - x0), fit(h - 10)}, rc(c.header)});
            }
            const bool empty = m_path.empty();
            text(kFieldPad, fit((h - kFieldEm * 1.25) / 2), w - 2 * kFieldPad,
                 empty ? std::string("게임 파일 경로 (예: D:\\Games\\omok-1.0.0.sbpkg)") : m_path, kFieldEm,
                 empty ? c.muted : c.text);
            if (focused) {
                const usize at = std::min(sel.caret, m_path.size());
                const double x = host.text().measure(v.substr(0, at), kFieldEm).width;
                d.push_back(gui::FillRect{{kFieldPad + x, 6, 1.5, fit(h - 12)}, rc(c.text)});
            }
            break;
        }
        case Role::Game: {
            clip = true;
            const apps::RecentGame& g = m_model.recent[n.index];
            const bool hot = vs.hovered || vs.pressed;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(vs.pressed ? c.headerActive : hot ? c.headerHover : c.elevated)});
            if (vs.focused) {
                d.push_back(gui::FillRect{{0, 0, 3, h}, rc(c.accent)});
            }
            const std::string name = g.name.empty() ? g.gameId : g.name;
            text(kPad, 6, w - 2 * kPad, name, 16.0, g.missing ? c.muted : c.text);
            text(kPad, 27, w - 2 * kPad, std::format("{}{}{}", g.gameId, g.version.empty() ? "" : " · v", g.version), 12.0,
                 c.muted);
            text(kPad, 44, w - 2 * kPad, utf8(g.path), 12.0, c.muted);
            if (g.missing) {
                const std::string badge = "파일이 없다";
                const double bw = host.text().measure(badge, 12.0).width;
                text(fit(w - kPad - bw), 6, bw, badge, 12.0, c.error);
            }
            break;
        }
        case Role::Open:
        case Role::Forget:
        case Role::Report:
        case Role::Back:
        case Role::Quit:
        case Role::CloseNotices: {
            const bool accent = n.role == Role::Open || n.role == Role::Quit;
            const bool hot = vs.hovered || vs.pressed;
            const bool off = !vs.enabled;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(off           ? c.surface
                                                       : accent      ? (hot ? c.accentHover : c.accent)
                                                       : vs.pressed  ? c.controlActive
                                                       : hot         ? c.controlHover
                                                                     : c.elevated)});
            if (vs.focused) {
                d.push_back(gui::FillRect{{0, fit(h - 2), w, 2}, rc(accent ? c.accentText : c.accent)});
            }
            const double em = emOf(n.role);
            const std::string label = textOf(n);
            const double tw = std::min(host.text().measure(label, em).width, w);
            text(fit((w - tw) / 2), fit((h - em * 1.25) / 2), tw, label, em,
                 off ? c.muted : accent ? c.accentText : c.text);
            break;
        }
        default:
            break;
        }
        if (!d.empty() || clip) {
            out.add(n.handle, std::move(d), clip);
        }
    }
    return {};
}

} // namespace sbx::client
