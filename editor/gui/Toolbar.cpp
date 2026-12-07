#include "editor/gui/Toolbar.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "editor/gui/PanelKit.hpp"

namespace sbx::editor::gui {

namespace {
constexpr double kEm = 13.0;
constexpr double kSeparatorWidth = 9.0;
constexpr double kPadX = 6.0, kPadY = 3.0, kGap = 2.0;
} // namespace

Toolbar::Toolbar(const services::StudioTheme& theme, std::function<void(u32)> pick) : m_theme(theme), m_pick(std::move(pick)) {}

bool Toolbar::sameShape(const std::vector<ToolbarItem>& a, const std::vector<ToolbarItem>& b) {
    return std::ranges::equal(a, b, [](const ToolbarItem& x, const ToolbarItem& y) { return (x.command_id == 0) == (y.command_id == 0); });
}

bool Toolbar::setItems(std::vector<ToolbarItem> items) {
    const bool reshape = !sameShape(m_items, items);
    m_items = std::move(items);
    if (!reshape) {
        // 같은 모양 — 단추의 켜짐 · 명령만 (handler 는 차례로 m_items 를 읽는다)
        for (usize i = 0; i < m_slots.size() && i < m_items.size(); ++i) {
            if (m_slots[i].button) {
                (void)m_slots[i].button->setEnabled(m_items[i].enabled);
            }
        }
    }
    return reshape;
}

std::optional<gui::LayoutRect> Toolbar::itemBounds(usize index) const {
    if (index >= m_slots.size() || m_slots[index].bounds.width <= 0) {
        return std::nullopt;
    }
    return m_slots[index].bounds;
}

std::optional<usize> Toolbar::hovered() const {
    if (m_host == nullptr) {
        return std::nullopt;
    }
    const auto hit = m_host->pointerHit();
    if (!hit) {
        return std::nullopt;
    }
    for (usize i = 0; i < m_slots.size(); ++i) {
        if (m_slots[i].button && m_slots[i].node == *hit) {
            return i;
        }
    }
    return std::nullopt;
}

std::string Toolbar::hint() const {
    const auto at = hovered();
    if (!at || *at >= m_items.size()) {
        return {};
    }
    const ToolbarItem& item = m_items[*at];
    const std::string& text = item.hint.empty() ? item.label : item.hint;
    return item.enabled ? text : text + " (지금은 쓸 수 없다)";
}

Expected<void> Toolbar::mount(uihost::UiHost& host) {
    m_host = &host;
    // 뿌리 (가로) · 단추 · 구분선 … · 안내
    std::vector<gui::ComponentSpec> specs;
    specs.push_back(gui::ComponentSpec{std::nullopt, 1, 0, true});
    for (usize i = 0; i < m_items.size(); ++i) {
        specs.push_back(gui::ComponentSpec{0, 1, static_cast<gui::ComponentKey>(i + 1), true});
    }
    specs.push_back(gui::ComponentSpec{0, 1, static_cast<gui::ComponentKey>(m_items.size() + 1), true});
    auto h = kit::commitTree(host, specs);
    if (!h) {
        return std::unexpected(h.error());
    }
    m_root = (*h)[0];
    m_hintNode = h->back();
    m_slots.clear();
    for (usize i = 0; i < m_items.size(); ++i) {
        Slot s;
        s.node = (*h)[i + 1];
        if (m_items[i].command_id != 0) {
            // 누를 때의 명령은 그때의 m_items 에서 (setItems 가 모양을 그대로 두고 명령 · 켜짐을 바꿀 수 있다)
            s.button = kit::bindButton(host, s.node, [this, i] {
                if (i < m_items.size() && m_items[i].enabled && m_items[i].command_id != 0 && m_pick) {
                    m_pick(m_items[i].command_id);
                }
            });
            (void)s.button->setEnabled(m_items[i].enabled);
        }
        m_slots.push_back(std::move(s));
    }
    return {};
}

Expected<void> Toolbar::layout(uihost::UiHost& host, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) {
    const gui::LayoutSize vp = host.viewport();
    gui::LayoutNode root;
    root.component = m_root;
    root.style.kind = gui::LayoutKind::row;
    root.style.padding = {kPadX, kPadY, kPadX, kPadY};
    root.style.gap = kGap;
    out.push_back(root);
    const double h = kit::fit(vp.height - 2 * kPadY);
    double used = 0;
    for (usize i = 0; i < m_items.size(); ++i) {
        const ToolbarItem& item = m_items[i];
        const double w = item.command_id == 0 ? kSeparatorWidth : std::max(44.0, host.text().measure(item.label, kEm).width + 20);
        gui::LayoutNode n;
        n.component = m_slots[i].node;
        n.style.preferred_width = w;
        n.style.preferred_height = h;
        out.push_back(n);
        used += w + kGap;
    }
    gui::LayoutNode hint;
    hint.component = m_hintNode;
    hint.style.preferred_width = kit::fit(vp.width - 2 * kPadX - used);
    hint.style.preferred_height = h;
    out.push_back(hint);
    return {};
}

Expected<void> Toolbar::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const services::StudioColors& c = services::studioColors(m_theme);
    for (Slot& s : m_slots) {
        s.bounds = {};
    }
    for (const gui::LayoutBox& box : frame.boxes()) {
        const double w = box.bounds.width;
        const double h = box.bounds.height;
        if (box.component == m_root) {
            out.add(box.component, {gui::FillRect{{0, 0, w, h}, kit::rc(c.surface)}, gui::FillRect{{0, kit::fit(h - 1), w, 1}, kit::rc(c.border)}});
            continue;
        }
        if (box.component == m_hintNode) {
            const std::string text = hint();
            if (!text.empty()) {
                const double tw = std::min(host.text().measure(text, 12.0).width, w);
                out.add(box.component,
                        {gui::DrawText{{kit::fit(w - tw - 4), kit::fit((h - 15) / 2), tw, 15}, kit::kFont, 12.0, text, kit::rc(c.muted)}}, true);
            }
            continue;
        }
        for (usize i = 0; i < m_slots.size(); ++i) {
            Slot& s = m_slots[i];
            if (box.component != s.node) {
                continue;
            }
            s.bounds = box.bounds;
            const ToolbarItem& item = m_items[i];
            if (item.command_id == 0) {
                out.add(box.component, {gui::FillRect{{std::floor(w / 2), 5, 1, kit::fit(h - 10)}, kit::rc(c.border)}});
                break;
            }
            // 평평한 단추 — 평소엔 바탕 없음, hover · 누름 · 켜진 토글만 칠한다
            const gui::ControlVisualState vs = kit::visualOf(*s.button, host);
            std::vector<gui::DrawCommand> d;
            if (item.enabled && vs.pressed) {
                d.push_back(gui::FillRect{{0, 0, w, h}, kit::rc(c.controlActive)});
            } else if (item.checked) {
                d.push_back(gui::FillRect{{0, 0, w, h}, kit::rc(c.header)});
                d.push_back(gui::FillRect{{0, kit::fit(h - 2), w, 2}, kit::rc(c.accent)});
            } else if (item.enabled && vs.hovered) {
                d.push_back(gui::FillRect{{0, 0, w, h}, kit::rc(c.controlHover)});
            }
            const double tw = std::min(host.text().measure(item.label, kEm).width, w);
            d.push_back(gui::DrawText{{kit::fit((w - tw) / 2), kit::fit((h - kEm * 1.25) / 2), tw, kEm * 1.25}, kit::kFont, kEm, item.label,
                                      item.enabled ? kit::rc(c.text) : kit::rc(c.muted)});
            out.add(box.component, std::move(d), true);
            break;
        }
    }
    return {};
}

} // namespace sbx::editor::gui
