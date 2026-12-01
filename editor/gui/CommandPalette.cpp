#include "editor/gui/CommandPalette.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <utility>
#include <variant>

#include "editor/gui/PanelKit.hpp"

namespace sbx::editor::gui {

namespace {
constexpr gui::KeyCode kPageUp = 0x21, kPageDown = 0x22; // uihost::toGuiKey (VK_PRIOR · VK_NEXT)
} // namespace

CommandPalette::CommandPalette(const services::StudioTheme& theme, const services::CommandService& commands,
                               std::function<void(const std::string&)> pick, std::function<void()> close, Options options)
    : m_theme(theme), m_commands(commands), m_pick(std::move(pick)), m_close(std::move(close)), m_options(std::move(options)) {
    if (!m_options.placeholder.empty()) {
        m_field = TextField(m_options.placeholder, 14.0);
    }
    if (m_options.noun.empty()) {
        m_options.noun = "명령";
    }
    if (m_options.verb.empty()) {
        m_options.verb = "실행";
    }
    refilter();
}

void CommandPalette::setQuery(std::string query) {
    m_field.setValue(std::move(query));
    refilter();
}

void CommandPalette::refilter() {
    m_results = m_commands.search(m_field.value(), m_options.searchIds);
    m_selected = 0;
    kit::setIndexKeys(m_list, m_keys, m_results.size());
    if (!m_keys.empty()) {
        (void)m_list.reveal(m_keys.front());
    }
}

void CommandPalette::accept(usize row) {
    if (row >= m_results.size()) {
        return;
    }
    const services::CommandSpec& c = *m_results[row];
    if (!m_commands.enabled(c.id)) {
        return; // 꺼진 명령 — 고른 채로 둔다
    }
    const std::string id = c.id; // 복사 — pick 이 표를 바꿀 수 있다
    if (m_close) {
        m_close();
    }
    if (m_pick) {
        m_pick(id);
    }
}

bool CommandPalette::keys(const gui::KeyEvent& k) {
    if (k.action != gui::KeyAction::down || k.chord.modifiers != gui::KeyModifiers::none) {
        return false;
    }
    const usize n = m_results.size();
    switch (k.chord.key) {
    case gui::up_key:
    case gui::down_key:
        if (n > 0) {
            m_selected = (m_selected + (k.chord.key == gui::up_key ? n - 1 : 1)) % n; // 끝에서 돌아간다
            (void)m_list.reveal(m_keys[m_selected]);
        }
        return true;
    case kPageUp:
    case kPageDown:
        if (n > 0) {
            const usize page = 8;
            m_selected = k.chord.key == kPageUp ? (m_selected > page ? m_selected - page : 0) : std::min(m_selected + page, n - 1);
            (void)m_list.reveal(m_keys[m_selected]);
        }
        return true;
    case gui::enter_key:
        accept(m_selected);
        return true;
    case gui::escape_key:
        if (m_close) {
            m_close();
        }
        return true;
    default:
        return false;
    }
}

std::optional<gui::LayoutRect> CommandPalette::rowBounds(usize row) const {
    if (row >= m_keys.size()) {
        return std::nullopt;
    }
    const gui::ListRange range = m_list.visibleRange();
    for (usize i = range.first; i < range.past; ++i) {
        if (const auto r = m_list.visibleRow(i); r && r->key == m_keys[row]) {
            return gui::LayoutRect{m_listBounds.x + r->bounds.x, m_listBounds.y + r->bounds.y, r->bounds.width, r->bounds.height};
        }
    }
    return std::nullopt;
}

gui::EventReply CommandPalette::listEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    const auto* p = std::get_if<gui::PointerEvent>(&ev.input);
    if (p == nullptr || p->action != gui::PointerAction::down || p->button != gui::PointerButton::primary) {
        return {};
    }
    if (const auto row = m_list.hitTest({p->x - m_listBounds.x, p->y - m_listBounds.y}); row && row->key < m_results.size()) {
        m_selected = static_cast<usize>(row->key);
        accept(m_selected);
    }
    return {true, true};
}

Expected<void> CommandPalette::mount(uihost::UiHost& host) {
    m_host = &host;
    // 뿌리 (세로) · 찾기 칸 · 목록 · 안내 줄
    const std::array<gui::ComponentSpec, 4> specs{{{std::nullopt, 1, 0, true}, {0, 3, 1, true}, {0, 5, 2, true}, {0, 2, 3, true}}};
    auto h = kit::commitTree(host, specs);
    if (!h) {
        return std::unexpected(h.error());
    }
    m_root = (*h)[0];
    m_fieldNode = (*h)[1];
    m_listNode = (*h)[2];
    m_hintNode = (*h)[3];
    if (auto r = m_field.mount(host, m_fieldNode, [this](const std::string&) { refilter(); }, [this](const gui::KeyEvent& k) { return keys(k); });
        !r) {
        return r;
    }
    kit::setIndexKeys(m_list, m_keys, m_results.size());
    (void)host.input().setHandler(m_listNode, [this](const gui::RoutedEvent& ev) { return listEvent(ev); });
    (void)host.setWheelHandler(m_listNode, [this](f32, f32 dy) {
        (void)m_list.scrollBy(-static_cast<double>(dy) * kRowHeight * 3.0);
        return true;
    });
    m_field.focusAll(); // 열면 곧 친다
    return {};
}

Expected<void> CommandPalette::layout(uihost::UiHost& host, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) {
    const gui::LayoutSize vp = host.viewport();
    gui::LayoutNode root;
    root.component = m_root;
    root.style.kind = gui::LayoutKind::column;
    root.style.padding = {8, 10, 8, 10};
    root.style.gap = 6;
    out.push_back(root);
    const double inner = kit::fit(vp.width - 20);
    gui::LayoutNode field;
    field.component = m_fieldNode;
    field.style.preferred_width = inner;
    field.style.preferred_height = 28;
    out.push_back(field);
    gui::LayoutNode list;
    list.component = m_listNode;
    list.style.preferred_width = inner;
    list.style.preferred_height = kit::fit(vp.height - 16 - 28 - 18 - 12);
    out.push_back(list);
    gui::LayoutNode hint;
    hint.component = m_hintNode;
    hint.style.preferred_width = inner;
    hint.style.preferred_height = 18;
    out.push_back(hint);
    return {};
}

Expected<void> CommandPalette::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const services::StudioColors& c = services::studioColors(m_theme);
    for (const gui::LayoutBox& box : frame.boxes()) {
        const double w = box.bounds.width;
        const double h = box.bounds.height;
        if (box.component == m_root) {
            // 떠 있는 창 — 바탕 · 테두리
            out.add(box.component, {gui::FillRect{{0, 0, w, h}, kit::rc(c.elevated)}, gui::FillRect{{0, 0, w, 1}, kit::rc(c.accent)},
                                    gui::FillRect{{0, kit::fit(h - 1), w, 1}, kit::rc(c.border)}, gui::FillRect{{0, 0, 1, h}, kit::rc(c.border)},
                                    gui::FillRect{{kit::fit(w - 1), 0, 1, h}, kit::rc(c.border)}});
        } else if (box.component == m_fieldNode) {
            const auto f = host.input().focus();
            m_field.paint(host, box, f && *f && **f == m_fieldNode, c, out);
        } else if (box.component == m_hintNode) {
            out.add(box.component,
                    {gui::DrawText{{0, 0, w, h}, kit::kFont, 12.0,
                                   std::format("{} {} 개 · ↑↓ 고르기 · Enter {} · Esc 닫기", m_options.noun, m_results.size(), m_options.verb), kit::rc(c.muted)}},
                    true);
        } else if (box.component == m_listNode) {
            m_listBounds = box.bounds;
            (void)m_list.resize({w, h}, kRowHeight);
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, kit::rc(c.background)});
            const gui::ListRange range = m_list.visibleRange();
            for (usize i = range.first; i < range.past; ++i) {
                const auto vr = m_list.visibleRow(i);
                if (!vr || vr->key >= m_results.size()) {
                    continue;
                }
                const usize at = static_cast<usize>(vr->key);
                const services::CommandSpec& cmd = *m_results[at];
                const bool on = m_commands.enabled(cmd.id);
                const gui::LayoutRect b = vr->bounds;
                if (at == m_selected) {
                    d.push_back(gui::FillRect{b, kit::rc(c.header)});
                    d.push_back(gui::FillRect{{b.x, b.y, 2, b.height}, kit::rc(c.accent)});
                }
                const std::string& key = cmd.shortcut.empty() ? cmd.keyHint : cmd.shortcut;
                const double keyW = key.empty() ? 0.0 : std::min(200.0, host.text().measure(key, 12.5).width + 12.0);
                d.push_back(gui::DrawText{{b.x + 10, b.y + 4, kit::fit(b.width - keyW - 20), 18}, kit::kFont, 13.5, cmd.title,
                                          on ? kit::rc(c.text) : kit::rc(c.muted)});
                if (keyW > 0) {
                    d.push_back(gui::DrawText{{b.x + b.width - keyW - 4, b.y + 5, keyW, 16}, kit::kFont, 12.5, key, kit::rc(c.muted)});
                }
            }
            out.add(box.component, std::move(d), true);
        }
    }
    return {};
}

} // namespace sbx::editor::gui
