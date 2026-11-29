#include "editor/gui/GameUiDesignerPanel.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>

#include "editor/gui/PanelKit.hpp"
#include "editor/gui/UiPaintRenderer.hpp"

namespace sbx::editor::gui {

using kit::fit;
using kit::kFont;
using kit::rc;
using Json = nlohmann::ordered_json;

namespace {

constexpr double kLine = 26.0;
constexpr double kRowH = 20.0;
constexpr double kTextH = 18.0;
constexpr double kGap = 6.0;
constexpr double kEm = 12.5;
constexpr usize kIssueLines = 3;
constexpr f32 kScaleMin = 0.75f, kScaleMax = 2.0f, kScaleStep = 0.25f;

std::array<f32, 2> pairOf(const Json& node, const char* key, const char* sub) {
    if (node.contains(key) && node[key].is_object() && node[key].contains(sub) && node[key][sub].is_array() &&
        node[key][sub].size() == 2 && node[key][sub][0].is_number() && node[key][sub][1].is_number()) {
        return {node[key][sub][0].get<f32>(), node[key][sub][1].get<f32>()};
    }
    return {0, 0};
}

std::array<f32, 4> offsetOf(const Json& node) {
    std::array<f32, 4> o{};
    if (node.contains("offset") && node["offset"].is_array() && node["offset"].size() == 4) {
        for (usize i = 0; i < 4; ++i) {
            o[i] = node["offset"][i].is_number() ? node["offset"][i].get<f32>() : 0.f;
        }
    }
    return o;
}

std::string docLabel(const std::filesystem::path& f) {
    // "<이름>.json — <팩 폴더>" (ImGui 창과 같다)
    const std::u8string name = f.filename().u8string();
    const std::u8string pack = f.parent_path().parent_path().parent_path().filename().u8string();
    return std::format("{} — {}", std::string(name.begin(), name.end()), std::string(pack.begin(), pack.end()));
}

std::string scaleText(f32 s) {
    return std::format("×{:.2f}", static_cast<double>(s));
}

} // namespace

void GameUiDesignerPanel::setFiles(std::vector<std::filesystem::path> files) {
    if (files != m_files) {
        m_files = std::move(files);
    }
}

void GameUiDesignerPanel::openFile(const std::filesystem::path& file) {
    if (m_design == nullptr) {
        return;
    }
    const Expected<void> r = m_design->open(file);
    m_file = r ? file : std::filesystem::path();
    m_selected.clear();
    m_propsFor.clear();
    m_key.setValue({});
    m_value.setValue({});
    m_dragging = false;
    report(r, "열었다");
    refresh();
}

void GameUiDesignerPanel::report(const Expected<void>& r, std::string_view ok) {
    m_status = r ? std::string(ok) : r.error().describe();
}

bool GameUiDesignerPanel::container() const {
    if (m_design == nullptr || !m_design->isOpen()) {
        return false;
    }
    const auto n = m_design->node(m_selected);
    const std::string k = n ? n->value("kind", std::string()) : std::string();
    return k == "panel" || k == "scroll";
}

std::vector<std::string> GameUiDesignerPanel::issueLines() const {
    std::vector<std::string> out;
    if (m_design == nullptr || !m_design->isOpen()) {
        return out;
    }
    if (!m_design->parseError().empty()) {
        out.push_back(m_design->parseError());
    }
    for (const sbx::ui::UiIssue& i : m_design->issues()) {
        out.push_back(std::format("{} {} — {}", i.rule, i.pointer, i.message));
    }
    return out;
}

void GameUiDesignerPanel::refresh() {
    if (m_design == nullptr || !m_design->isOpen()) {
        m_nodes.clear();
        m_props.clear();
        m_propsFor.clear();
        kit::setIndexKeys(m_tree, m_treeKeys, 0);
        kit::setIndexKeys(m_propsList, m_propKeys, 0);
        applyEnabled();
        return;
    }
    m_nodes = m_design->nodes();
    kit::setIndexKeys(m_tree, m_treeKeys, m_nodes.size());
    auto n = m_design->node(m_selected);
    if (!n) { // 지웠거나 되돌렸다 — 뿌리로
        m_selected.clear();
        n = m_design->node(m_selected);
    }
    std::string key;
    for (const u32 i : m_selected) {
        key += std::format("{}.", i);
    }
    key += "|" + (n ? n->dump() : std::string());
    if (key != m_propsFor) {
        m_propsFor = std::move(key);
        m_props.clear();
        if (n && n->is_object()) {
            for (const auto& [k, v] : n->items()) {
                if (k != "children" && k != "item") { // 자식은 계층에서
                    m_props.emplace_back(k, v.dump());
                }
            }
        }
        kit::setIndexKeys(m_propsList, m_propKeys, m_props.size());
        // 고친 키의 값 칸은 새 값으로 (쓰던 칸이 포커스면 그대로)
        bool editing = false;
        if (m_host != nullptr) {
            const auto focus = m_host->input().focus();
            editing = focus && *focus && (**focus == m_value.handle() || **focus == m_key.handle());
        }
        if (!editing) {
            const auto it = std::ranges::find(m_props, m_key.value(), &std::pair<std::string, std::string>::first);
            m_value.setValue(it != m_props.end() ? it->second : std::string());
        }
    }
    applyEnabled();
}

void GameUiDesignerPanel::applyEnabled() {
    if (!m_docPrev) {
        return;
    }
    const bool open = m_design != nullptr && m_design->isOpen();
    const bool any = m_design != nullptr && !m_files.empty();
    (void)m_docPrev->setEnabled(any);
    (void)m_docNext->setEnabled(any);
    (void)m_sizePrev->setEnabled(open);
    (void)m_sizeNext->setEnabled(open);
    (void)m_scaleDown->setEnabled(open && m_scale > kScaleMin + 1e-4f);
    (void)m_scaleUp->setEnabled(open && m_scale < kScaleMax - 1e-4f);
    (void)m_save->setEnabled(open);
    const bool child = open && !m_selected.empty();
    (void)m_up->setEnabled(child);
    (void)m_down->setEnabled(child);
    (void)m_remove->setEnabled(child);
    (void)m_kindPrev->setEnabled(open);
    (void)m_kindNext->setEnabled(open);
    (void)m_add->setEnabled(container());
    m_key.setEnabled(open);
    m_value.setEnabled(open);
    (void)m_apply->setEnabled(open && !m_key.value().empty());
    (void)m_removeKey->setEnabled(open && !m_key.value().empty() && m_key.value() != "kind" &&
                                  std::ranges::find(m_props, m_key.value(), &std::pair<std::string, std::string>::first) !=
                                      m_props.end());
}

void GameUiDesignerPanel::select(services::UiNodePath path) {
    if (path != m_selected) {
        m_selected = std::move(path);
        m_key.setValue({});
        m_value.setValue({});
    }
    refresh();
}

void GameUiDesignerPanel::selectProp(usize row) {
    if (row < m_props.size()) {
        m_key.setValue(m_props[row].first);
        m_value.setValue(m_props[row].second);
        applyEnabled();
    }
}

void GameUiDesignerPanel::applyProperty() {
    if (m_design == nullptr || !m_design->isOpen() || m_key.value().empty()) {
        return;
    }
    const Json v = Json::parse(m_value.value(), nullptr, false);
    if (v.is_discarded()) {
        m_status = "값이 JSON 이 아니다 — 글자는 \"따옴표\" 로";
        return;
    }
    report(m_design->setProperty(m_selected, m_key.value(), v), std::format("{} 를 고쳤다", m_key.value()));
    m_propsFor.clear(); // 값 칸을 서비스의 글로 다시
    refresh();
}

void GameUiDesignerPanel::removeProperty() {
    if (m_design == nullptr || !m_design->isOpen() || m_key.value().empty()) {
        return;
    }
    const std::string key = m_key.value();
    report(m_design->removeProperty(m_selected, key), std::format("{} 를 지웠다", key));
    m_key.setValue({});
    m_value.setValue({});
    refresh();
}

std::array<f32, 2> GameUiDesignerPanel::canvasPoint(f32 x, f32 y) const noexcept {
    const f32 z = m_fit.zoom > 0 ? m_fit.zoom : 1.f;
    return {(x - m_fit.x) / z, (y - m_fit.y) / z};
}

gui::ComponentHandle GameUiDesignerPanel::handleOf(Part part) const noexcept {
    switch (part) {
    case Part::DocPrev: return m_docPrevNode;
    case Part::DocNext: return m_docNextNode;
    case Part::SizePrev: return m_sizePrevNode;
    case Part::SizeNext: return m_sizeNextNode;
    case Part::ScaleDown: return m_scaleDownNode;
    case Part::ScaleUp: return m_scaleUpNode;
    case Part::Save: return m_saveNode;
    case Part::Tree: return m_treeNode;
    case Part::Up: return m_upNode;
    case Part::Down: return m_downNode;
    case Part::Remove: return m_removeNode;
    case Part::KindPrev: return m_kindPrevNode;
    case Part::KindNext: return m_kindNextNode;
    case Part::Add: return m_addNode;
    case Part::Canvas: return m_canvasNode;
    case Part::Props: return m_propsNode;
    case Part::Key: return m_key.handle();
    case Part::Value: return m_value.handle();
    case Part::Apply: return m_applyNode;
    case Part::RemoveKey: return m_removeKeyNode;
    }
    return {};
}

namespace {

std::optional<gui::LayoutRect> rowBounds(const gui::ListView& list, const std::vector<gui::ListItemKey>& keys, usize row) {
    if (row >= keys.size()) {
        return std::nullopt;
    }
    const gui::ListRange range = list.visibleRange();
    for (usize i = range.first; i < range.past; ++i) {
        if (const auto r = list.visibleRow(i); r && r->key == keys[row]) {
            return r->bounds;
        }
    }
    return std::nullopt;
}

} // namespace

std::optional<gui::LayoutRect> GameUiDesignerPanel::treeRowBounds(usize row) const {
    return rowBounds(m_tree, m_treeKeys, row);
}

std::optional<gui::LayoutRect> GameUiDesignerPanel::propRowBounds(usize row) const {
    return rowBounds(m_propsList, m_propKeys, row);
}

gui::EventReply GameUiDesignerPanel::treeEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    if (const auto* p = std::get_if<gui::PointerEvent>(&ev.input)) {
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::primary) {
            (void)m_host->input().setFocus(m_treeNode);
            if (const auto row = m_tree.hitTest({p->x - m_treeBounds.x, p->y - m_treeBounds.y}); row && row->key < m_nodes.size()) {
                select(m_nodes[static_cast<usize>(row->key)].path);
            }
            return {true, true};
        }
        return {};
    }
    const bool up = kit::keyDown(ev, gui::up_key), down = kit::keyDown(ev, gui::down_key);
    if ((up || down) && !m_nodes.empty()) {
        usize at = 0;
        for (usize i = 0; i < m_nodes.size(); ++i) {
            if (m_nodes[i].path == m_selected) {
                at = i;
            }
        }
        at = up ? (at > 0 ? at - 1 : 0) : std::min(at + 1, m_nodes.size() - 1);
        select(m_nodes[at].path);
        (void)m_tree.reveal(m_treeKeys[at]);
        return {true, true};
    }
    return {};
}

gui::EventReply GameUiDesignerPanel::propsEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    if (const auto* p = std::get_if<gui::PointerEvent>(&ev.input)) {
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::primary) {
            (void)m_host->input().setFocus(m_propsNode);
            if (const auto row = m_propsList.hitTest({p->x - m_propsBounds.x, p->y - m_propsBounds.y});
                row && row->key < m_props.size()) {
                selectProp(static_cast<usize>(row->key));
            }
            return {true, true};
        }
    }
    return {};
}

gui::EventReply GameUiDesignerPanel::canvasEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target || m_design == nullptr || !m_design->isOpen()) {
        return {};
    }
    const auto* p = std::get_if<gui::PointerEvent>(&ev.input);
    if (p == nullptr) {
        return {};
    }
    const std::array<f32, 2> at =
        canvasPoint(static_cast<f32>(p->x - m_canvasBounds.x), static_cast<f32>(p->y - m_canvasBounds.y));
    switch (p->action) {
    case gui::PointerAction::down: {
        if (p->button != gui::PointerButton::primary) {
            return {};
        }
        (void)m_host->input().setFocus(m_canvasNode);
        const auto picked = services::pickNode(m_rects, at[0], at[1]);
        if (!picked) {
            return {true, true};
        }
        select(*picked);
        if (const auto n = m_design->node(m_selected)) {
            (void)m_host->input().capturePointer(p->pointer, m_canvasNode);
            m_dragging = true;
            m_dragFrom = at;
            m_dragNow = at;
            m_dragStart = offsetOf(*n);
        }
        return {true, true};
    }
    case gui::PointerAction::move:
        if (m_dragging) {
            m_dragNow = at;
            return {true, true};
        }
        return {};
    case gui::PointerAction::up: {
        if (!m_dragging) {
            return {};
        }
        (void)m_host->input().releasePointer(p->pointer);
        m_dragging = false;
        const f32 dx = at[0] - m_dragFrom[0];
        const f32 dy = at[1] - m_dragFrom[1];
        if (std::abs(dx) >= 1.0f || std::abs(dy) >= 1.0f) {
            if (const auto n = m_design->node(m_selected)) {
                report(m_design->setPlacement(m_selected, pairOf(*n, "anchor", "min"), pairOf(*n, "anchor", "max"),
                                              services::dragOffset(m_dragStart, dx, dy, m_scale)),
                       "옮겼다 (쌓기 안의 노드는 쌓기를 따른다)");
                refresh();
            }
        }
        return {true, true};
    }
    case gui::PointerAction::cancel:
        m_dragging = false;
        return {true, false};
    }
    return {};
}

Expected<void> GameUiDesignerPanel::mount(uihost::UiHost& host) {
    m_host = &host;
    // 종류: 1 뿌리 · 2 글 · 3 줄 · 4 단추 · 5 목록 · 6 글 칸 · 7 세로 칸 · 8 미리보기
    std::vector<gui::ComponentSpec> specs;
    const auto add = [&specs](std::optional<usize> parent, gui::ComponentType kind, gui::ComponentKey order) {
        specs.push_back({parent, kind, order, true});
        return specs.size() - 1;
    };
    const usize root = add(std::nullopt, 1, 0);
    const usize bar = add(root, 3, 1);
    const usize docPrev = add(bar, 4, 1);
    const usize docLabel = add(bar, 2, 2);
    const usize docNext = add(bar, 4, 3);
    const usize sizePrev = add(bar, 4, 4);
    const usize sizeLabel = add(bar, 2, 5);
    const usize sizeNext = add(bar, 4, 6);
    const usize scaleDown = add(bar, 4, 7);
    const usize scaleLabel = add(bar, 2, 8);
    const usize scaleUp = add(bar, 4, 9);
    const usize save = add(bar, 4, 10);
    const usize status = add(root, 2, 2);
    const usize body = add(root, 3, 3);
    const usize left = add(body, 7, 1);
    const usize tree = add(left, 5, 1);
    const usize treeBar = add(left, 3, 2);
    const usize up = add(treeBar, 4, 1);
    const usize down = add(treeBar, 4, 2);
    const usize remove = add(treeBar, 4, 3);
    const usize addBar = add(left, 3, 3);
    const usize kindPrev = add(addBar, 4, 1);
    const usize kindLabel = add(addBar, 2, 2);
    const usize kindNext = add(addBar, 4, 3);
    const usize addBtn = add(addBar, 4, 4);
    const usize canvas = add(body, 8, 2);
    const usize right = add(body, 7, 3);
    const usize props = add(right, 5, 1);
    const usize key = add(right, 6, 2);
    const usize value = add(right, 6, 3);
    const usize propBar = add(right, 3, 4);
    const usize apply = add(propBar, 4, 1);
    const usize removeKey = add(propBar, 4, 2);
    const usize issues = add(root, 2, 4);
    auto h = kit::commitTree(host, specs);
    if (!h) {
        return std::unexpected(h.error());
    }
    const auto& H = *h;
    m_root = H[root];
    m_bar = H[bar];
    m_docPrevNode = H[docPrev];
    m_docLabel = H[docLabel];
    m_docNextNode = H[docNext];
    m_sizePrevNode = H[sizePrev];
    m_sizeLabel = H[sizeLabel];
    m_sizeNextNode = H[sizeNext];
    m_scaleDownNode = H[scaleDown];
    m_scaleLabel = H[scaleLabel];
    m_scaleUpNode = H[scaleUp];
    m_saveNode = H[save];
    m_statusNode = H[status];
    m_body = H[body];
    m_left = H[left];
    m_treeNode = H[tree];
    m_treeBar = H[treeBar];
    m_upNode = H[up];
    m_downNode = H[down];
    m_removeNode = H[remove];
    m_addBar = H[addBar];
    m_kindPrevNode = H[kindPrev];
    m_kindLabel = H[kindLabel];
    m_kindNextNode = H[kindNext];
    m_addNode = H[addBtn];
    m_canvasNode = H[canvas];
    m_right = H[right];
    m_propsNode = H[props];
    m_propBar = H[propBar];
    m_applyNode = H[apply];
    m_removeKeyNode = H[removeKey];
    m_issuesNode = H[issues];

    const auto stepFile = [this](int d) {
        if (m_files.empty() || m_design == nullptr) {
            return;
        }
        const auto it = std::ranges::find(m_files, m_file);
        const auto n = static_cast<std::ptrdiff_t>(m_files.size());
        std::ptrdiff_t i = it == m_files.end() ? (d > 0 ? -1 : n) : it - m_files.begin();
        i = ((i + d) % n + n) % n;
        openFile(m_files[static_cast<usize>(i)]);
    };
    m_docPrev = kit::bindButton(host, m_docPrevNode, [stepFile] { stepFile(-1); });
    m_docNext = kit::bindButton(host, m_docNextNode, [stepFile] { stepFile(+1); });
    m_sizePrev = kit::bindButton(host, m_sizePrevNode, [this] {
        m_size = (m_size + services::kUiPreviewSizes.size() - 1) % services::kUiPreviewSizes.size();
    });
    m_sizeNext = kit::bindButton(host, m_sizeNextNode, [this] { m_size = (m_size + 1) % services::kUiPreviewSizes.size(); });
    m_scaleDown = kit::bindButton(host, m_scaleDownNode, [this] {
        m_scale = std::max(kScaleMin, m_scale - kScaleStep);
        applyEnabled();
    });
    m_scaleUp = kit::bindButton(host, m_scaleUpNode, [this] {
        m_scale = std::min(kScaleMax, m_scale + kScaleStep);
        applyEnabled();
    });
    m_save = kit::bindButton(host, m_saveNode, [this] {
        if (m_design != nullptr && m_design->isOpen()) {
            report(m_design->save(), "저장했다");
        }
    });
    m_up = kit::bindButton(host, m_upNode, [this] {
        if (m_design != nullptr && !m_selected.empty()) {
            if (const auto moved = m_design->move(m_selected, -1)) {
                select(*moved);
            }
        }
    });
    m_down = kit::bindButton(host, m_downNode, [this] {
        if (m_design != nullptr && !m_selected.empty()) {
            if (const auto moved = m_design->move(m_selected, 1)) {
                select(*moved);
            }
        }
    });
    m_remove = kit::bindButton(host, m_removeNode, [this] {
        if (m_design != nullptr && !m_selected.empty()) {
            const Expected<void> r = m_design->remove(m_selected);
            report(r, "지웠다");
            services::UiNodePath parent = m_selected;
            if (r) {
                parent.pop_back();
            }
            select(std::move(parent));
        }
    });
    m_kindPrev = kit::bindButton(host, m_kindPrevNode, [this] {
        m_kind = (m_kind + services::kUiLibrary.size() - 1) % services::kUiLibrary.size();
    });
    m_kindNext = kit::bindButton(host, m_kindNextNode, [this] { m_kind = (m_kind + 1) % services::kUiLibrary.size(); });
    m_add = kit::bindButton(host, m_addNode, [this] {
        if (m_design == nullptr || !container()) {
            return;
        }
        const std::string_view k = services::kUiLibrary[m_kind];
        const auto made = m_design->addChild(m_selected, k);
        if (made) {
            m_status = std::format("{} 를 더했다", k);
            select(*made);
        } else {
            m_status = made.error().describe();
        }
    });
    m_apply = kit::bindButton(host, m_applyNode, [this] { applyProperty(); });
    m_removeKey = kit::bindButton(host, m_removeKeyNode, [this] { removeProperty(); });
    const auto enterKey = [](const gui::KeyEvent& k) {
        return k.action == gui::KeyAction::down && k.chord.key == gui::enter_key && k.chord.modifiers == gui::KeyModifiers::none;
    };
    const auto applyOnEnter = [this, enterKey](const gui::KeyEvent& k) {
        if (enterKey(k)) {
            applyProperty();
            return true;
        }
        return false;
    };
    if (auto r = m_key.mount(host, H[key], [this](const std::string&) { applyEnabled(); }, applyOnEnter); !r) {
        return r;
    }
    if (auto r = m_value.mount(host, H[value], {}, applyOnEnter); !r) {
        return r;
    }
    (void)host.input().setFocusable(m_treeNode, true);
    (void)host.input().setHandler(m_treeNode, [this](const gui::RoutedEvent& ev) { return treeEvent(ev); });
    (void)host.setWheelHandler(m_treeNode, [this](f32, f32 dy) {
        (void)m_tree.scrollBy(-static_cast<double>(dy) * kRowH * 3.0);
        return true;
    });
    (void)host.input().setFocusable(m_propsNode, true);
    (void)host.input().setHandler(m_propsNode, [this](const gui::RoutedEvent& ev) { return propsEvent(ev); });
    (void)host.setWheelHandler(m_propsNode, [this](f32, f32 dy) {
        (void)m_propsList.scrollBy(-static_cast<double>(dy) * kRowH * 3.0);
        return true;
    });
    (void)host.input().setFocusable(m_canvasNode, true);
    (void)host.input().setHandler(m_canvasNode, [this](const gui::RoutedEvent& ev) { return canvasEvent(ev); });
    refresh();
    return {};
}

Expected<void> GameUiDesignerPanel::layout(uihost::UiHost& host, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) {
    refresh(); // 서비스의 글 (되돌리기 · ImGui 창의 편집도) 을 본다 — nodes 는 서비스가 글이 바뀔 때만 다시 만든다
    const gui::LayoutSize vp = host.viewport();
    const double inner = fit(vp.width - 16);
    const auto leaf = [&](gui::ComponentHandle c, double w, double h) {
        gui::LayoutNode n;
        n.component = c;
        n.style.preferred_width = fit(w);
        n.style.preferred_height = fit(h);
        out.push_back(n);
    };
    const auto box = [&](gui::ComponentHandle c, gui::LayoutKind kind) {
        gui::LayoutNode n;
        n.component = c;
        n.style.kind = kind;
        n.style.gap = kGap;
        out.push_back(n);
    };
    gui::LayoutNode root;
    root.component = m_root;
    root.style.kind = gui::LayoutKind::column;
    root.style.padding = {8, 8, 8, 8};
    root.style.gap = kGap;
    out.push_back(root);
    // 위 막대: ‹ 문서 › · ‹ 해상도 › · − 배율 + · 저장
    box(m_bar, gui::LayoutKind::row);
    constexpr double kStep = 26.0;
    const double saveW = 56;
    const double sizeW = 120, scaleW = 52;
    const double docW = fit(inner - 6 * kStep - sizeW - scaleW - saveW - 9 * kGap);
    leaf(m_docPrevNode, kStep, kLine);
    leaf(m_docLabel, docW, kLine);
    leaf(m_docNextNode, kStep, kLine);
    leaf(m_sizePrevNode, kStep, kLine);
    leaf(m_sizeLabel, sizeW, kLine);
    leaf(m_sizeNextNode, kStep, kLine);
    leaf(m_scaleDownNode, kStep, kLine);
    leaf(m_scaleLabel, scaleW, kLine);
    leaf(m_scaleUpNode, kStep, kLine);
    leaf(m_saveNode, saveW, kLine);
    leaf(m_statusNode, inner, kTextH);
    // 몸통: 왼쪽 (계층 · 막대 둘) · 미리보기 · 오른쪽 (속성 · 칸 둘 · 막대)
    const double issuesH = kIssueLines * kTextH;
    const double bodyH = fit(vp.height - 16 - kLine - kTextH - issuesH - 3 * kGap);
    box(m_body, gui::LayoutKind::row);
    const double side = std::clamp(inner * 0.24, 150.0, 280.0);
    const double canvasW = fit(inner - 2 * side - 2 * kGap);
    box(m_left, gui::LayoutKind::column);
    leaf(m_treeNode, side, bodyH - 2 * kLine - 2 * kGap);
    box(m_treeBar, gui::LayoutKind::row);
    const double third = fit((side - 2 * kGap) / 3);
    leaf(m_upNode, third, kLine);
    leaf(m_downNode, third, kLine);
    leaf(m_removeNode, third, kLine);
    box(m_addBar, gui::LayoutKind::row);
    leaf(m_kindPrevNode, kStep, kLine);
    leaf(m_kindLabel, side - 2 * kStep - 52 - 3 * kGap, kLine);
    leaf(m_kindNextNode, kStep, kLine);
    leaf(m_addNode, 52, kLine);
    leaf(m_canvasNode, canvasW, bodyH);
    box(m_right, gui::LayoutKind::column);
    leaf(m_propsNode, side, bodyH - 3 * kLine - 3 * kGap);
    leaf(m_key.handle(), side, kLine);
    leaf(m_value.handle(), side, kLine);
    box(m_propBar, gui::LayoutKind::row);
    const double half = fit((side - kGap) / 2);
    leaf(m_applyNode, half, kLine);
    leaf(m_removeKeyNode, half, kLine);
    leaf(m_issuesNode, inner, issuesH);
    return {};
}

Expected<void> GameUiDesignerPanel::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const services::StudioColors& c = services::studioColors(m_ctx.theme);
    const auto focusR = host.input().focus();
    const auto focused = [&](gui::ComponentHandle h) { return focusR && *focusR && **focusR == h; };
    const auto btn = [&](const gui::LayoutBox& b, const gui::Button& button, const std::string& label, bool accent = false) {
        out.add(b.component, button.enabled() ? kit::button(host, b, kit::visualOf(button, host), label, 13.0, accent, c)
                                              : kit::disabledButton(host, b, label, 13.0, c));
    };
    const auto label = [&](const gui::LayoutBox& b, const std::string& text, gui::RenderColor color, bool center = false) {
        const double w = b.bounds.width;
        const double tw = center ? std::min(host.text().measure(text, kEm).width, w) : w;
        const double x = center ? fit((w - tw) / 2) : 0.0;
        out.add(b.component, {gui::DrawText{{x, fit((b.bounds.height - kEm * 1.25) / 2), fit(tw), kEm * 1.25}, kFont, kEm, text, color}},
                true);
    };
    const bool open = m_design != nullptr && m_design->isOpen();
    const services::UiPreviewSize& size = services::kUiPreviewSizes[m_size];
    for (const gui::LayoutBox& b : frame.boxes()) {
        const double w = b.bounds.width;
        const double h = b.bounds.height;
        if (b.component == m_root) {
            out.add(b.component, {gui::FillRect{{0, 0, w, h}, rc(c.surface)}});
        } else if (b.component == m_docPrevNode) {
            btn(b, *m_docPrev, "‹");
        } else if (b.component == m_docNextNode) {
            btn(b, *m_docNext, "›");
        } else if (b.component == m_docLabel) {
            label(b, m_file.empty() ? std::string(m_files.empty() ? "UI 문서가 없다" : "(UI 문서를 고른다)") : docLabel(m_file),
                  m_file.empty() ? rc(c.muted) : rc(c.text));
        } else if (b.component == m_sizePrevNode) {
            btn(b, *m_sizePrev, "‹");
        } else if (b.component == m_sizeNextNode) {
            btn(b, *m_sizeNext, "›");
        } else if (b.component == m_sizeLabel) {
            label(b, size.name, rc(c.text), true);
        } else if (b.component == m_scaleDownNode) {
            btn(b, *m_scaleDown, "−");
        } else if (b.component == m_scaleUpNode) {
            btn(b, *m_scaleUp, "+");
        } else if (b.component == m_scaleLabel) {
            label(b, scaleText(m_scale), rc(c.text), true);
        } else if (b.component == m_saveNode) {
            btn(b, *m_save, "저장", true);
        } else if (b.component == m_statusNode) {
            label(b, m_status, rc(c.muted));
        } else if (b.component == m_treeNode) {
            m_treeBounds = b.bounds;
            (void)m_tree.resize({w, h}, kRowH);
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
            const gui::ListRange range = m_tree.visibleRange();
            for (usize i = range.first; i < range.past; ++i) {
                const auto vr = m_tree.visibleRow(i);
                if (!vr || vr->key >= m_nodes.size()) {
                    continue;
                }
                const services::UiDesignNode& n = m_nodes[static_cast<usize>(vr->key)];
                const gui::LayoutRect r = vr->bounds;
                if (n.path == m_selected) {
                    d.push_back(gui::FillRect{r, focused(m_treeNode) ? rc(c.header) : rc(c.headerHover)});
                    d.push_back(gui::FillRect{{r.x, r.y, 3, r.height}, rc(c.accent)});
                }
                const double x = 6 + static_cast<double>(n.depth) * 12;
                d.push_back(gui::DrawText{{r.x + x, r.y + 2, fit(r.width - x - 4), 16}, kFont, kEm, n.label, rc(c.text)});
            }
            if (!open) {
                d.push_back(gui::DrawText{{6, 6, fit(w - 12), 16}, kFont, kEm,
                                          m_files.empty() ? "팩의 presentation/ui/<이름>.json" : "‹ › 로 문서를 고른다",
                                          rc(c.muted)});
            }
            out.add(b.component, std::move(d), true);
        } else if (b.component == m_upNode) {
            btn(b, *m_up, "위로");
        } else if (b.component == m_downNode) {
            btn(b, *m_down, "아래로");
        } else if (b.component == m_removeNode) {
            btn(b, *m_remove, "지우기");
        } else if (b.component == m_kindPrevNode) {
            btn(b, *m_kindPrev, "‹");
        } else if (b.component == m_kindNextNode) {
            btn(b, *m_kindNext, "›");
        } else if (b.component == m_kindLabel) {
            label(b, std::string(services::kUiLibrary[m_kind]), open ? rc(c.text) : rc(c.muted), true);
        } else if (b.component == m_addNode) {
            btn(b, *m_add, "더하기");
        } else if (b.component == m_canvasNode) {
            m_canvasBounds = b.bounds;
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
            m_previewCommands = 0;
            if (open) {
                m_fit = services::fitPreview(static_cast<f32>(w), static_cast<f32>(h), size.width, size.height);
                const double z = m_fit.zoom;
                d.push_back(gui::FillRect{{m_fit.x, m_fit.y, size.width * z, size.height * z}, {24, 28, 36, 255}});
                // 게임과 같은 그리기 (ui/ — ADR-0196)
                UiPaintRenderer painter(m_fit.x, m_fit.y, z, kFont);
                m_design->drawPreview(size.width, size.height, m_scale, painter);
                std::vector<gui::DrawCommand> game = painter.take();
                m_previewCommands = game.size();
                d.insert(d.end(), std::make_move_iterator(game.begin()), std::make_move_iterator(game.end()));
                // 노드 테두리 (흐리게) · 고른 노드 (강조 — 끄는 중이면 옮긴 자리)
                m_rects = m_design->layout(size.width, size.height, m_scale);
                const auto outline = [&](double x, double y, double rw, double rh, gui::RenderColor col) {
                    d.push_back(gui::FillRect{{x, y, fit(rw), 1}, col});
                    d.push_back(gui::FillRect{{x, y + fit(rh - 1), fit(rw), 1}, col});
                    d.push_back(gui::FillRect{{x, y, 1, fit(rh)}, col});
                    d.push_back(gui::FillRect{{x + fit(rw - 1), y, 1, fit(rh)}, col});
                };
                for (const services::UiDesignRect& r : m_rects) {
                    outline(m_fit.x + r.rect.x * z, m_fit.y + r.rect.y * z, r.rect.w * z, r.rect.h * z, rc(c.muted, 90));
                }
                for (const services::UiDesignRect& r : m_rects) {
                    if (r.path != m_selected) {
                        continue;
                    }
                    double x = m_fit.x + r.rect.x * z, y = m_fit.y + r.rect.y * z;
                    if (m_dragging) {
                        x += (m_dragNow[0] - m_dragFrom[0]) * z;
                        y += (m_dragNow[1] - m_dragFrom[1]) * z;
                    }
                    d.push_back(gui::FillRect{{x, y, r.rect.w * z, r.rect.h * z}, rc(c.accent, 50)});
                    outline(x, y, r.rect.w * z, r.rect.h * z, rc(c.accent));
                    break; // list 항목은 같은 경로가 여럿 — 첫 것만
                }
            } else {
                m_rects.clear();
            }
            out.add(b.component, std::move(d), true);
        } else if (b.component == m_propsNode) {
            m_propsBounds = b.bounds;
            (void)m_propsList.resize({w, h}, kRowH);
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
            const double keyW = fit(std::min(w * 0.4, 110.0));
            const gui::ListRange range = m_propsList.visibleRange();
            for (usize i = range.first; i < range.past; ++i) {
                const auto vr = m_propsList.visibleRow(i);
                if (!vr || vr->key >= m_props.size()) {
                    continue;
                }
                const auto& [k, v] = m_props[static_cast<usize>(vr->key)];
                const gui::LayoutRect r = vr->bounds;
                if (k == m_key.value()) {
                    d.push_back(gui::FillRect{r, focused(m_propsNode) ? rc(c.header) : rc(c.headerHover)});
                    d.push_back(gui::FillRect{{r.x, r.y, 3, r.height}, rc(c.accent)});
                }
                d.push_back(gui::DrawText{{r.x + 6, r.y + 2, fit(keyW - 8), 16}, kFont, kEm, k, rc(c.text)});
                d.push_back(gui::DrawText{{r.x + keyW, r.y + 2, fit(r.width - keyW - 4), 16}, kFont, kEm, v, rc(c.muted)});
            }
            if (open && m_props.empty()) {
                d.push_back(gui::DrawText{{6, 6, fit(w - 12), 16}, kFont, kEm, "계층 · 미리보기에서 노드를 고른다", rc(c.muted)});
            }
            out.add(b.component, std::move(d), true);
        } else if (b.component == m_key.handle()) {
            m_key.paint(host, b, focused(b.component), c, out);
        } else if (b.component == m_value.handle()) {
            m_value.paint(host, b, focused(b.component), c, out);
        } else if (b.component == m_applyNode) {
            btn(b, *m_apply, "적용");
        } else if (b.component == m_removeKeyNode) {
            btn(b, *m_removeKey, "키 지우기");
        } else if (b.component == m_issuesNode) {
            std::vector<gui::DrawCommand> d;
            const std::vector<std::string> lines = issueLines();
            for (usize i = 0; i < std::min(lines.size(), kIssueLines); ++i) {
                const bool error = m_design != nullptr &&
                                   (!m_design->parseError().empty() ? i == 0
                                                                    : i < m_design->issues().size() &&
                                                                          m_design->issues()[i].severity ==
                                                                              sbx::ui::UiIssue::Severity::Error);
                const std::string text =
                    i + 1 == kIssueLines && lines.size() > kIssueLines ? std::format("{} (외 {})", lines[i], lines.size() - kIssueLines)
                                                                       : lines[i];
                d.push_back(gui::DrawText{{0, static_cast<double>(i) * kTextH, w, 16}, kFont, kEm, text,
                                          error ? rc(c.error) : rc(c.warning)});
            }
            if (open && lines.empty()) {
                d.push_back(gui::DrawText{{0, 0, w, 16}, kFont, kEm, "검사 — 문제 없음", rc(c.muted)});
            }
            out.add(b.component, std::move(d), true);
        }
    }
    return {};
}

} // namespace sbx::editor::gui
