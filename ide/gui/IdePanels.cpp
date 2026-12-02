#include "ide/gui/IdePanels.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <variant>

#include "editor/gui/PanelKit.hpp"

namespace sbx::ide::gui {

namespace kit = editor::gui::kit;
using editor::services::StudioColors;
using editor::services::studioColors;

namespace {

gui::RenderColor toneColor(IdeTone tone, const StudioColors& c) {
    switch (tone) {
    case IdeTone::Muted:
        return kit::rc(c.muted);
    case IdeTone::Accent:
        return kit::rc(c.accent);
    case IdeTone::Warning:
        return kit::rc(c.warning);
    case IdeTone::Error:
        return kit::rc(c.error);
    case IdeTone::Text:
        break;
    }
    return kit::rc(c.text);
}

bool focusedOn(uihost::UiHost& host, gui::ComponentHandle node) {
    const auto f = host.input().focus();
    return f && *f && **f == node;
}

} // namespace

// ---- IdeListPanel ----

void IdeListPanel::setRows(std::vector<IdeRow> rows) {
    if (rows == m_rows) {
        return;
    }
    m_rows = std::move(rows);
    kit::setIndexKeys(m_list, m_keys, m_rows.size());
    if (m_selected && *m_selected >= m_rows.size()) {
        m_selected.reset();
    }
}

void IdeListPanel::select(std::optional<usize> row) {
    m_selected = row && *row < m_rows.size() ? row : std::nullopt;
    if (m_selected) {
        reveal(*m_selected);
    }
}

void IdeListPanel::reveal(usize row) {
    if (row < m_keys.size()) {
        (void)m_list.reveal(m_keys[row]);
    }
}

void IdeListPanel::prompt(std::string label, std::string initial, PromptDone done) {
    finishPrompt(std::nullopt); // 열린 것은 그만
    m_promptLabel = std::move(label);
    m_promptDone = std::move(done);
    m_field.setValue(std::move(initial));
    if (m_host != nullptr) {
        (void)m_host->input().setFocusable(m_promptNode, true);
        m_field.focusAll();
    }
}

void IdeListPanel::cancelPrompt() {
    finishPrompt(std::nullopt);
}

void IdeListPanel::finishPrompt(std::optional<std::string> text) {
    if (!m_promptDone) {
        return;
    }
    PromptDone done = std::move(m_promptDone); // 먼저 비운다 — done 이 다시 열 수 있다
    m_promptDone = nullptr;
    m_promptLabel.clear();
    if (m_host != nullptr) {
        (void)m_host->input().setFocusable(m_promptNode, false);
        focusList();
    }
    done(std::move(text));
}

bool IdeListPanel::promptKey(const gui::KeyEvent& k) {
    if (k.action != gui::KeyAction::down || k.chord.modifiers != gui::KeyModifiers::none) {
        return false;
    }
    if (k.chord.key == gui::enter_key) {
        finishPrompt(m_field.value());
        return true;
    }
    if (k.chord.key == gui::escape_key) {
        finishPrompt(std::nullopt);
        return true;
    }
    return false;
}

std::optional<usize> IdeListPanel::rowAt(double x, double y) const {
    if (x < m_listBounds.x || y < m_listBounds.y || x >= m_listBounds.x + m_listBounds.width || y >= m_listBounds.y + m_listBounds.height) {
        return std::nullopt;
    }
    if (const auto row = m_list.hitTest({x - m_listBounds.x, y - m_listBounds.y}); row && row->key < m_rows.size()) {
        return static_cast<usize>(row->key);
    }
    return std::nullopt;
}

void IdeListPanel::endDrag(bool commit) {
    if (!m_drag) {
        return;
    }
    const gui::DragSessionId id = *m_drag;
    m_drag.reset();
    const std::optional<usize> to = m_dropRow;
    const usize from = m_dragFrom;
    m_dropRow.reset();
    m_press.reset();
    if (!commit) {
        (void)m_dnd->cancel(id);
        return;
    }
    // 놓을 곳은 목록 하나 — DragDropManager 가 받아들였으면 (목록 위에서 뗐다) 그 자리의 줄로
    const auto r = m_dnd->drop(id);
    if (r && r->outcome == gui::DragSessionOutcome::committed && m_dragHooks.drop &&
        (!m_dragHooks.canDrop || m_dragHooks.canDrop(from, to))) {
        m_dragHooks.drop(from, to);
    }
}

void IdeListPanel::focusList() {
    if (m_host != nullptr && m_listNode != gui::ComponentHandle{}) {
        (void)m_host->input().setFocus(m_listNode);
    }
}

std::optional<gui::LayoutRect> IdeListPanel::rowBounds(usize row) const {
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

gui::EventReply IdeListPanel::listEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    if (const auto* p = std::get_if<gui::PointerEvent>(&ev.input)) {
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::secondary) {
            // 맥락 — 그 줄을 고르고 (열지 않는다), 빈 곳이면 고르기를 지운다
            (void)m_host->input().setFocus(m_listNode);
            std::optional<usize> at;
            if (const auto row = m_list.hitTest({p->x - m_listBounds.x, p->y - m_listBounds.y}); row && row->key < m_rows.size()) {
                at = static_cast<usize>(row->key);
            }
            m_selected = at;
            if (m_context) {
                m_context(at);
            }
            return {true, true};
        }
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::primary) {
            if (prompting()) {
                finishPrompt(std::nullopt); // 칸 밖 누르기 = 그만
            }
            (void)m_host->input().setFocus(m_listNode);
            m_press = rowAt(p->x, p->y);
            m_pressAt = {p->x, p->y};
            if (m_press) {
                m_selected = m_press;
            }
            return {true, true};
        }
        if (p->action == gui::PointerAction::move && m_press && !m_drag && m_dnd && m_dragHooks.label &&
            std::abs(p->x - m_pressAt.x) + std::abs(p->y - m_pressAt.y) > kDragThreshold) {
            // 끌기 시작 — 페이로드는 줄 차례 (같은 패널 안 — 놓을 때 이 패널이 줄을 고른다)
            if (const std::optional<std::string> label = m_dragHooks.label(*m_press)) {
                const std::string key = std::to_string(*m_press);
                std::vector<std::byte> bytes;
                for (const char c : key) {
                    bytes.push_back(static_cast<std::byte>(c));
                }
                auto id = m_dnd->beginDrag(m_listNode, gui::DragPayload{"application/x-sandbox-list-row", std::move(bytes)},
                                           gui::DragOperation::move, m_pressAt, *label);
                if (id) {
                    m_drag = *id;
                    m_dragFrom = *m_press;
                    m_dragLabel = *label;
                }
            }
        }
        if (p->action == gui::PointerAction::move && m_drag) {
            m_dragAt = {p->x, p->y};
            (void)m_dnd->updatePointer(*m_drag, m_dragAt, p->modifiers);
            m_dropRow = rowAt(p->x, p->y);
            m_dropOk = !m_dragHooks.canDrop || m_dragHooks.canDrop(m_dragFrom, m_dropRow);
            return {true, true};
        }
        if (p->action == gui::PointerAction::up && p->button == gui::PointerButton::primary) {
            if (m_drag) {
                endDrag(true);
            } else if (m_press && rowAt(p->x, p->y) == m_press && m_activate) {
                m_activate(*m_press); // 누르기 = 열기 (탐색기 · 문제) — 끌지 않고 같은 줄에서 뗐다
            }
            m_press.reset();
            return {true, true};
        }
        return {};
    }
    const auto* k = std::get_if<gui::KeyEvent>(&ev.input);
    if (k == nullptr || k->action != gui::KeyAction::down) {
        return {};
    }
    const bool plain = k->chord.modifiers == gui::KeyModifiers::none;
    if (m_drag && plain && k->chord.key == gui::escape_key) {
        endDrag(false); // 끌기 그만
        return {true, true};
    }
    if (plain && (k->chord.key == gui::up_key || k->chord.key == gui::down_key) && !m_rows.empty()) {
        const bool up = k->chord.key == gui::up_key;
        usize at = m_selected.value_or(up ? m_rows.size() : static_cast<usize>(-1));
        at = up ? (at == 0 ? 0 : at - 1) : std::min(at + 1, m_rows.size() - 1);
        select(at);
        return {true, true};
    }
    if (plain && k->chord.key == gui::enter_key && m_selected && m_activate) {
        m_activate(*m_selected);
        return {true, true};
    }
    constexpr gui::KeyCode kF10 = 0x79;
    if (k->chord.key == kF10 && k->chord.modifiers == gui::KeyModifiers::shift && m_context) {
        m_context(m_selected); // 키보드로 맥락 메뉴 (고른 줄)
        return {true, true};
    }
    if (m_panelKeys && m_panelKeys(*k)) {
        return {true, true};
    }
    if (m_ctx.globalKey && m_ctx.globalKey(*k)) {
        return {true, true};
    }
    return {};
}

Expected<void> IdeListPanel::mount(uihost::UiHost& host) {
    m_host = &host;
    // 뿌리 (세로) · 머리글 · 이름 칸 (묻는 동안만 높이) · 목록
    const std::array<gui::ComponentSpec, 4> specs{{{std::nullopt, 1, 0, true}, {0, 2, 1, true}, {0, 3, 2, true}, {0, 5, 3, true}}};
    auto h = kit::commitTree(host, specs);
    if (!h) {
        return std::unexpected(h.error());
    }
    m_root = (*h)[0];
    m_headerNode = (*h)[1];
    m_promptNode = (*h)[2];
    m_listNode = (*h)[3];
    if (auto r = m_field.mount(host, m_promptNode, {}, [this](const gui::KeyEvent& k) { return promptKey(k); }); !r) {
        return r;
    }
    (void)host.input().setFocusable(m_promptNode, prompting());
    kit::setIndexKeys(m_list, m_keys, m_rows.size());
    if (auto dnd = gui::DragDropManager::create(host.tree()); dnd) {
        m_dnd = std::move(*dnd);
    }
    (void)host.input().setFocusable(m_listNode, true);
    (void)host.input().setHandler(m_listNode, [this](const gui::RoutedEvent& ev) { return listEvent(ev); });
    (void)host.setWheelHandler(m_listNode, [this](f32, f32 dy) {
        (void)m_list.scrollBy(-static_cast<double>(dy) * kRowHeight * 3.0);
        return true;
    });
    return {};
}

Expected<void> IdeListPanel::layout(uihost::UiHost& host, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) {
    const gui::LayoutSize vp = host.viewport();
    gui::LayoutNode root;
    root.component = m_root;
    root.style.kind = gui::LayoutKind::column;
    root.style.padding = {4, 6, 4, 6};
    root.style.gap = 4;
    out.push_back(root);
    const double inner = kit::fit(vp.width - 12);
    gui::LayoutNode header;
    header.component = m_headerNode;
    header.style.preferred_width = inner;
    header.style.preferred_height = 18;
    out.push_back(header);
    const double promptH = prompting() ? kPromptHeight : 0.0;
    gui::LayoutNode field;
    field.component = m_promptNode;
    field.style.preferred_width = prompting() ? inner : 0.0;
    field.style.preferred_height = promptH;
    out.push_back(field);
    gui::LayoutNode list;
    list.component = m_listNode;
    list.style.preferred_width = inner;
    list.style.preferred_height = kit::fit(vp.height - 8 - 18 - 4 - (prompting() ? promptH + 4 : 0.0));
    out.push_back(list);
    return {};
}

Expected<void> IdeListPanel::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const StudioColors& c = studioColors(m_ctx.theme);
    const bool focused = focusedOn(host, m_listNode);
    for (const gui::LayoutBox& box : frame.boxes()) {
        const double w = box.bounds.width;
        const double h = box.bounds.height;
        if (box.component == m_root) {
            out.add(box.component, {gui::FillRect{{0, 0, w, h}, kit::rc(c.surface)}});
        } else if (box.component == m_headerNode) {
            // 묻는 동안 머리글 자리 = 물음 ("새 파일 이름 — Enter 만들기 · Esc 그만")
            out.add(box.component,
                    {gui::DrawText{{0, 0, w, h}, kit::kFont, 12.5, prompting() ? m_promptLabel : m_header,
                                   prompting() ? kit::rc(c.accent) : kit::rc(c.muted)}},
                    true);
        } else if (box.component == m_promptNode) {
            if (prompting() && w > 0 && h > 0) {
                m_field.paint(host, box, focusedOn(host, m_promptNode), c, out);
            }
        } else if (box.component == m_listNode) {
            m_listBounds = box.bounds;
            (void)m_list.resize({w, h}, kRowHeight);
            if (m_dnd && m_dragHooks.drop && !(box.bounds == m_targetBounds)) {
                // 놓을 곳 = 목록 (자리가 바뀌면 다시 건다 — 끄는 동안 히트 테스트가 쓴다)
                (void)m_dnd->unregisterTarget(m_listNode);
                gui::DropTargetSpec spec;
                spec.handle = m_listNode;
                spec.bounds = box.bounds;
                spec.accepted_mime_types = {"application/x-sandbox-list-row"};
                spec.allowed_operations = gui::DragOperation::move;
                if (m_dnd->registerTarget(std::move(spec))) {
                    m_targetBounds = box.bounds;
                }
            }
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, kit::rc(c.background)});
            const gui::ListRange range = m_list.visibleRange();
            for (usize i = range.first; i < range.past; ++i) {
                const auto vr = m_list.visibleRow(i);
                if (!vr || vr->key >= m_rows.size()) {
                    continue;
                }
                const usize at = static_cast<usize>(vr->key);
                const IdeRow& row = m_rows[at];
                const gui::LayoutRect b = vr->bounds;
                if (m_selected == at) {
                    d.push_back(gui::FillRect{b, focused ? kit::rc(c.header) : kit::rc(c.headerHover)});
                    d.push_back(gui::FillRect{{b.x, b.y, 2, b.height}, kit::rc(c.accent)});
                }
                if (m_drag && m_dropRow == at) {
                    // 놓을 줄 — 받아들이면 강조 색 테두리, 아니면 오류 색
                    const gui::RenderColor edge = m_dropOk ? kit::rc(c.accent) : kit::rc(c.error);
                    d.push_back(gui::FillRect{{b.x, b.y, b.width, 1}, edge});
                    d.push_back(gui::FillRect{{b.x, b.y + b.height - 1, b.width, 1}, edge});
                    d.push_back(gui::FillRect{{b.x, b.y, 1, b.height}, edge});
                    d.push_back(gui::FillRect{{b.x + b.width - 1, b.y, 1, b.height}, edge});
                }
                const double x = b.x + 6 + 14.0 * row.indent;
                const double detailW = row.detail.empty() ? 0.0 : std::min(160.0, std::floor(b.width * 0.35));
                d.push_back(gui::DrawText{{x, b.y + 3, kit::fit(b.x + b.width - detailW - x - 6), 16}, kit::kFont, 13.0, row.text,
                                          toneColor(row.tone, c)});
                if (detailW > 0) {
                    d.push_back(gui::DrawText{{b.x + b.width - detailW, b.y + 3, kit::fit(detailW - 6), 16}, kit::kFont, 12.0,
                                              row.detail, kit::rc(c.muted)});
                }
            }
            if (m_drag) {
                // 끄는 것의 이름 — 포인터 옆 (목록 기준)
                const double lw = std::clamp(host.text().measure(m_dragLabel, 12.5).width + 16.0, 40.0, 320.0);
                const double lx = m_dragAt.x - m_listBounds.x + 12;
                const double ly = m_dragAt.y - m_listBounds.y + 8;
                d.push_back(gui::FillRect{{lx, ly, lw, 20}, kit::rc(c.elevated)});
                d.push_back(gui::FillRect{{lx, ly, 2, 20}, m_dropOk ? kit::rc(c.accent) : kit::rc(c.error)});
                d.push_back(gui::DrawText{{lx + 8, ly + 2, kit::fit(lw - 12), 16}, kit::kFont, 12.5, m_dragLabel, kit::rc(c.text)});
            }
            out.add(box.component, std::move(d), true);
        }
    }
    return {};
}

// ---- IdeEditorPanel ----

IdeEditorPanel::IdeEditorPanel(IdeContext& ctx) : m_ctx(ctx) {}

void IdeEditorPanel::setTabs(std::vector<Tab> tabs, std::optional<usize> active) {
    m_tabs = std::move(tabs);
    m_active = active && *active < m_tabs.size() ? active : std::nullopt;
}

std::optional<gui::LayoutRect> IdeEditorPanel::tabBounds(usize tab) const {
    if (tab >= m_tabRects.size()) {
        return std::nullopt;
    }
    const gui::LayoutRect& r = m_tabRects[tab];
    return gui::LayoutRect{m_tabsBounds.x + r.x, m_tabsBounds.y + r.y, r.width, r.height};
}

void IdeEditorPanel::load(std::string_view text, std::optional<editor::SyntaxLanguage> syntax, bool readOnly,
                          std::optional<graphics_ui::core::SyntaxLanguage> gui) {
    m_editor.setText(text);
    configure(syntax, readOnly, gui);
}

void IdeEditorPanel::restore(editor::gui::CodeEditorView view, std::string_view text, std::optional<editor::SyntaxLanguage> syntax,
                             bool readOnly, std::optional<graphics_ui::core::SyntaxLanguage> gui) {
    m_editor.restoreView(std::move(view));
    (void)m_editor.buffer().assign(text); // 버퍼 직접 — 편집기의 Changed 를 부르지 않는다 (문서는 이미 이 글)
    configure(syntax, readOnly, gui);
}

void IdeEditorPanel::setAutoClose(bool on) {
    m_autoClose = on;
    applyEditing();
}

void IdeEditorPanel::applyEditing() {
    editor::gui::CodeEditing editing = m_syntax ? editor::gui::codeEditingFor(*m_syntax) : editor::gui::CodeEditing{};
    if (!m_autoClose) {
        editing.pairs.clear();
    }
    if (editing != m_editor.editing()) {
        m_editor.setEditing(std::move(editing));
    }
}

void IdeEditorPanel::configure(std::optional<editor::SyntaxLanguage> syntax, bool readOnly,
                               std::optional<graphics_ui::core::SyntaxLanguage> gui) {
    m_editor.setReadOnly(readOnly);
    m_syntax = syntax;
    applyEditing();
    if (syntax) {
        m_highlighter.setLanguage(*syntax);
        m_editor.setHighlighter(&m_highlighter);
    } else if (gui) {
        m_guiHighlighter.setLanguage(*gui);
        m_editor.setHighlighter(&m_guiHighlighter);
    } else {
        m_editor.setHighlighter(nullptr);
    }
    m_editor.setMarks({});
}

bool IdeEditorPanel::editorFocused() const {
    return m_host != nullptr && focusedOn(*m_host, m_editorNode);
}

void IdeEditorPanel::focusEditor() {
    if (m_host != nullptr && m_editorNode != gui::ComponentHandle{}) {
        (void)m_host->input().setFocus(m_editorNode);
    }
}

gui::EventReply IdeEditorPanel::tabsEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    const auto* p = std::get_if<gui::PointerEvent>(&ev.input);
    if (p == nullptr || p->action != gui::PointerAction::down || p->button != gui::PointerButton::primary) {
        return {};
    }
    const double x = p->x - m_tabsBounds.x;
    const double y = p->y - m_tabsBounds.y;
    for (usize i = 0; i < m_tabRects.size(); ++i) {
        const gui::LayoutRect& r = m_tabRects[i];
        if (x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height) {
            if (m_onTab) {
                m_onTab(i);
            }
            focusEditor();
            return {true, true};
        }
    }
    return {true, true};
}

Expected<void> IdeEditorPanel::mount(uihost::UiHost& host) {
    m_host = &host;
    const std::array<gui::ComponentSpec, 3> specs{{{std::nullopt, 1, 0, true}, {0, 2, 1, true}, {0, 3, 2, true}}};
    auto h = kit::commitTree(host, specs);
    if (!h) {
        return std::unexpected(h.error());
    }
    m_root = (*h)[0];
    m_tabsNode = (*h)[1];
    m_editorNode = (*h)[2];
    (void)host.input().setHandler(m_tabsNode, [this](const gui::RoutedEvent& ev) { return tabsEvent(ev); });
    if (auto r = m_editor.mount(
            host, m_editorNode,
            [this] {
                m_assist.changed(); // 진단 지연 · '.' 완성 · '(' 서명
                if (m_onChanged) {
                    m_onChanged();
                }
            },
            [this](const gui::KeyEvent& k) { return m_assist.key(k) || (m_ctx.globalKey && m_ctx.globalKey(k)); });
        !r) {
        return r;
    }
    (void)host.input().setFocus(m_editorNode);
    return {};
}

Expected<void> IdeEditorPanel::layout(uihost::UiHost& host, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) {
    const gui::LayoutSize vp = host.viewport();
    gui::LayoutNode root;
    root.component = m_root;
    root.style.kind = gui::LayoutKind::column;
    out.push_back(root);
    gui::LayoutNode tabs;
    tabs.component = m_tabsNode;
    tabs.style.preferred_width = vp.width;
    tabs.style.preferred_height = kTabsHeight;
    out.push_back(tabs);
    gui::LayoutNode ed;
    ed.component = m_editorNode;
    ed.style.preferred_width = vp.width;
    ed.style.preferred_height = kit::fit(vp.height - kTabsHeight);
    out.push_back(ed);
    return {};
}

Expected<void> IdeEditorPanel::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const StudioColors& c = studioColors(m_ctx.theme);
    for (const gui::LayoutBox& box : frame.boxes()) {
        const double w = box.bounds.width;
        const double h = box.bounds.height;
        if (box.component == m_root) {
            out.add(box.component, {gui::FillRect{{0, 0, w, h}, kit::rc(c.surface)}});
        } else if (box.component == m_tabsNode) {
            m_tabsBounds = box.bounds;
            m_tabRects.clear();
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, kit::rc(c.background)});
            double x = 0;
            for (usize i = 0; i < m_tabs.size(); ++i) {
                const std::string label = m_tabs[i].dirty ? m_tabs[i].title + " ●" : m_tabs[i].title;
                const double tw = std::clamp(host.text().measure(label, 12.5).width + 24.0, 64.0, 240.0);
                const gui::LayoutRect r{x, 0, tw, h};
                m_tabRects.push_back(r);
                const bool active = m_active == i;
                d.push_back(gui::FillRect{r, active ? kit::rc(c.surface) : kit::rc(c.background)});
                if (active) {
                    d.push_back(gui::FillRect{{r.x, r.y + h - 2, r.width, 2}, kit::rc(c.accent)});
                }
                d.push_back(gui::FillRect{{r.x + r.width - 1, r.y + 4, 1, kit::fit(h - 8)}, kit::rc(c.border)});
                d.push_back(gui::DrawText{{r.x + 12, r.y + 6, kit::fit(r.width - 20), 16}, kit::kFont, 12.5, label,
                                          active ? kit::rc(c.text) : kit::rc(c.muted)});
                x += tw;
            }
            out.add(box.component, std::move(d), true);
        } else if (box.component == m_editorNode) {
            m_editor.paint(host, box, focusedOn(host, m_editorNode), c, out);
        }
    }
    return {};
}

// ---- IdeStatusBar ----

Expected<void> IdeStatusBar::mount(uihost::UiHost& host) {
    const std::array<gui::ComponentSpec, 1> specs{{{std::nullopt, 1, 0, true}}};
    auto h = kit::commitTree(host, specs);
    if (!h) {
        return std::unexpected(h.error());
    }
    m_root = (*h)[0];
    return {};
}

Expected<void> IdeStatusBar::layout(uihost::UiHost& host, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) {
    const gui::LayoutSize vp = host.viewport();
    gui::LayoutNode root;
    root.component = m_root;
    root.style.preferred_width = vp.width;
    root.style.preferred_height = vp.height;
    out.push_back(root);
    return {};
}

Expected<void> IdeStatusBar::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const StudioColors& c = studioColors(m_ctx.theme);
    for (const gui::LayoutBox& box : frame.boxes()) {
        if (box.component != m_root) {
            continue;
        }
        const double w = box.bounds.width;
        const double h = box.bounds.height;
        const double rightW = std::min(kit::fit(w - 16), host.text().measure(m_right, 12.5).width + 4);
        out.add(box.component,
                {gui::FillRect{{0, 0, w, h}, kit::rc(c.accent)},
                 gui::DrawText{{8, 4, kit::fit(w - rightW - 24), 16}, kit::kFont, 12.5, m_left, kit::rc(c.accentText)},
                 gui::DrawText{{kit::fit(w - rightW - 8), 4, rightW, 16}, kit::kFont, 12.5, m_right, kit::rc(c.accentText)}},
                true);
    }
    return {};
}

} // namespace sbx::ide::gui
