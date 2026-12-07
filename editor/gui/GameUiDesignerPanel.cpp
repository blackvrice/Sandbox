#include "editor/gui/GameUiDesignerPanel.hpp"

#include <algorithm>
#include <charconv>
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
using EventKind = services::UiEventSpec::Kind;

namespace {

constexpr double kLine = 26.0;
constexpr double kRowH = 20.0;
constexpr double kTextH = 18.0;
constexpr double kGap = 6.0;
constexpr double kEm = 12.5;
constexpr usize kIssueLines = 3;
constexpr usize kHintLines = 2;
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

// 출처 ‹ › 가 고를 수 있는 것 — var 만 (입력 컨트롤 value) · 바인딩만 (list items) · 모두
std::vector<usize> sourcesFor(const services::UiBindingSlot* slot) {
    if (slot != nullptr && slot->varOnly) {
        return {1};
    }
    if (slot != nullptr && slot->bindOnly) {
        return {1, 2, 3};
    }
    return {0, 1, 2, 3};
}

usize stepIn(const std::vector<usize>& allowed, usize now, int d) {
    const auto it = std::ranges::find(allowed, now);
    const auto n = static_cast<std::ptrdiff_t>(allowed.size());
    std::ptrdiff_t i = it == allowed.end() ? (d > 0 ? -1 : 0) : it - allowed.begin();
    i = ((i + d) % n + n) % n;
    return allowed[static_cast<usize>(i)];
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
    m_slot.reset();
    m_key.setValue({});
    m_value.setValue({});
    m_dragging = false;
    report(r, "열었다");
    refresh();
}

void GameUiDesignerPanel::report(const Expected<void>& r, std::string_view ok) {
    m_status = r ? std::string(ok) : r.error().describe();
}

void GameUiDesignerPanel::dropAsset(std::string_view assetId) {
    if (m_design == nullptr || !m_design->isOpen() || m_file.empty()) {
        m_status = "UI 문서를 먼저 연다 — 그림은 고른 image 노드에 놓는다";
        return;
    }
    report(services::dropAssetOnUiImage(*m_design, m_file, m_selected, assetId), "머티리얼을 넣었다"); // ImGui 창과 같은 서비스
    refresh();
}

bool GameUiDesignerPanel::container() const {
    if (m_design == nullptr || !m_design->isOpen()) {
        return false;
    }
    const auto n = m_design->node(m_selected);
    const std::string k = n ? n->value("kind", std::string()) : std::string();
    return k == "panel" || k == "scroll";
}

bool GameUiDesignerPanel::editing(const TextField& field) const {
    if (m_host == nullptr) {
        return false;
    }
    const auto focus = m_host->input().focus();
    return focus && *focus && **focus == field.handle();
}

std::string_view GameUiDesignerPanel::eventOp() const noexcept {
    switch (static_cast<EventKind>(m_evKind)) {
    case EventKind::Ui: return services::kUiEventOps[m_evOp % services::kUiEventOps.size()];
    case EventKind::Game: return services::kUiGameOps[m_evOp % services::kUiGameOps.size()];
    default: return {};
    }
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
        m_slots.clear();
        m_slot.reset();
        m_eventName.clear();
        m_styleNames.clear();
        m_styleRow.reset();
        m_styleFor.clear();
        kit::setIndexKeys(m_tree, m_treeKeys, 0);
        kit::setIndexKeys(m_propsList, m_propKeys, 0);
        kit::setIndexKeys(m_slotsList, m_slotKeys, 0);
        kit::setIndexKeys(m_stylesList, m_styleKeys, 0);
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
    const bool changed = key != m_propsFor;
    if (changed) {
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
        if (!editing(m_value) && !editing(m_key)) {
            const auto it = std::ranges::find(m_props, m_key.value(), &std::pair<std::string, std::string>::first);
            m_value.setValue(it != m_props.end() ? it->second : std::string());
        }
        const Json node = n ? *n : Json::object();
        loadEvent(node);
        loadBinding(node);
    }
    refreshStyles(n ? *n : Json::object(), changed);
    applyEnabled();
}

void GameUiDesignerPanel::refreshStyles(const Json& node, bool nodeChanged) {
    const std::vector<std::string>& names = m_design->styleNames();
    if (names != m_styleNames) {
        m_styleNames = names;
        kit::setIndexKeys(m_stylesList, m_styleKeys, m_styleNames.size());
    }
    m_nodeStyle = node.is_object() && node.contains("style") && node["style"].is_string() ? node["style"].get<std::string>()
                                                                                             : std::string();
    if (nodeChanged) { // 고른 노드의 스타일 줄로
        if (const auto it = std::ranges::find(m_styleNames, m_nodeStyle); it != m_styleNames.end()) {
            m_styleRow = static_cast<usize>(it - m_styleNames.begin());
        }
    }
    if (m_styleRow && *m_styleRow >= m_styleNames.size()) {
        m_styleRow.reset();
    }
    if (!m_styleRow && !m_styleNames.empty()) {
        m_styleRow = 0;
    }
    if (m_edit != Edit::Style) { // 값 칸 · 안내는 스타일 모드에서만 (스타일 JSON 읽기)
        return;
    }
    const std::string_view field = services::kUiStyleFields[m_styleField];
    std::optional<Json> st;
    std::string key;
    if (m_styleRow) {
        st = m_design->style(m_styleNames[*m_styleRow]);
        key = std::format("{}|{}|{}", m_styleNames[*m_styleRow], field, st ? st->dump() : std::string());
    }
    m_styleJson = st ? st->dump() : std::string();
    m_styleHasField = st && st->is_object() && st->contains(std::string(field));
    if (key != m_styleFor) {
        m_styleFor = std::move(key);
        if (!editing(m_styleValue)) {
            m_styleValue.setValue(m_styleHasField ? (*st)[std::string(field)].dump() : std::string());
        }
    }
}

void GameUiDesignerPanel::selectStyle(usize row) {
    if (row < m_styleNames.size()) {
        m_styleRow = row;
        m_styleFor.clear();
        refresh();
    }
}

void GameUiDesignerPanel::applyStyleField() {
    if (m_design == nullptr || !m_design->isOpen() || !m_styleRow) {
        return;
    }
    const Json v = Json::parse(m_styleValue.value(), nullptr, false);
    if (v.is_discarded()) {
        m_status = "값이 JSON 이 아니다";
        return;
    }
    const std::string name = m_styleNames[*m_styleRow];
    const std::string_view field = services::kUiStyleFields[m_styleField];
    report(m_design->setStyleField(name, field, v), std::format("{} · {} 를 고쳤다", name, field));
    m_styleFor.clear();
    refresh();
}

void GameUiDesignerPanel::loadEvent(const Json& node) {
    m_eventName = std::string(services::uiEventName(node.is_object() ? node.value("kind", std::string()) : std::string()));
    const services::UiEventSpec e = services::uiEventOf(node);
    m_evKind = static_cast<usize>(e.kind);
    m_evOp = 0;
    if (e.kind == EventKind::Ui) {
        const auto it = std::ranges::find(services::kUiEventOps, std::string_view(e.op));
        m_evOp = it != services::kUiEventOps.end() ? static_cast<usize>(it - services::kUiEventOps.begin()) : 0;
    } else if (e.kind == EventKind::Game) {
        const auto it = std::ranges::find(services::kUiGameOps, std::string_view(e.op));
        m_evOp = it != services::kUiGameOps.end() ? static_cast<usize>(it - services::kUiGameOps.begin()) : 0;
    }
    if (!editing(m_evTarget)) {
        m_evTarget.setValue(e.target);
    }
    if (!editing(m_evValue)) {
        m_evValue.setValue(e.value ? std::format("{}", *e.value) : std::string());
    }
}

void GameUiDesignerPanel::loadBinding(const Json& node) {
    m_slots = services::uiBindingSlots(node);
    kit::setIndexKeys(m_slotsList, m_slotKeys, m_slots.size());
    if (m_slots.empty()) {
        m_slot.reset();
        return;
    }
    if (!m_slot || *m_slot >= m_slots.size()) {
        m_slot = 0;
    }
    const services::UiBindingSpec b = services::uiBindingOf(node, m_slots[*m_slot].key);
    m_bindSource = static_cast<usize>(b.source);
    if (!editing(m_bindText)) {
        m_bindText.setValue(b.text);
    }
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
    (void)m_all->setEnabled(open);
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
    (void)m_tabProps->setEnabled(open);
    (void)m_tabEvent->setEnabled(open);
    (void)m_tabBinding->setEnabled(open);
    // 속성
    const bool props = open && m_edit == Edit::Props;
    m_key.setEnabled(props);
    m_value.setEnabled(props);
    (void)m_apply->setEnabled(props && !m_key.value().empty());
    (void)m_removeKey->setEnabled(props && !m_key.value().empty() && m_key.value() != "kind" &&
                                  std::ranges::find(m_props, m_key.value(), &std::pair<std::string, std::string>::first) !=
                                      m_props.end());
    // 이벤트 — 대상은 signal · action · ui, 값은 click 의 signal, op 는 ui · game, 후보는 ui
    const bool ev = open && m_edit == Edit::Event && !m_eventName.empty();
    const auto k = static_cast<EventKind>(m_evKind);
    (void)m_evKindPrev->setEnabled(ev);
    (void)m_evKindNext->setEnabled(ev);
    (void)m_evOpPrev->setEnabled(ev && (k == EventKind::Ui || k == EventKind::Game));
    (void)m_evOpNext->setEnabled(ev && (k == EventKind::Ui || k == EventKind::Game));
    m_evTarget.setEnabled(ev && (k == EventKind::Signal || k == EventKind::Action || k == EventKind::Ui));
    m_evValue.setEnabled(ev && k == EventKind::Signal && m_eventName == "click");
    (void)m_evPick->setEnabled(ev && k == EventKind::Ui);
    (void)m_evApply->setEnabled(ev);
    // 바인딩
    const bool bind = open && m_edit == Edit::Binding && m_slot.has_value();
    const services::UiBindingSlot* slot = bind ? &m_slots[*m_slot] : nullptr;
    (void)m_srcPrev->setEnabled(bind && sourcesFor(slot).size() > 1);
    (void)m_srcNext->setEnabled(bind && sourcesFor(slot).size() > 1);
    m_bindText.setEnabled(bind);
    (void)m_bindApply->setEnabled(bind);
    (void)m_bindRemove->setEnabled(bind && !slot->required && slot->present);
    // 스타일
    const bool style = open && m_edit == Edit::Style;
    const bool row = style && m_styleRow.has_value();
    (void)m_tabStyle->setEnabled(open);
    (void)m_use->setEnabled(row && m_styleNames[*m_styleRow] != m_nodeStyle);
    (void)m_clear->setEnabled(style && !m_nodeStyle.empty());
    (void)m_fieldPrev->setEnabled(row);
    (void)m_fieldNext->setEnabled(row);
    m_styleValue.setEnabled(row);
    (void)m_styleApply->setEnabled(row);
    (void)m_styleRemove->setEnabled(row && m_styleHasField);
    m_styleName.setEnabled(style && !m_design->packId().empty());
    (void)m_styleAdd->setEnabled(style && !m_design->packId().empty() && !m_styleName.value().empty());
    if (m_host != nullptr) { // 보이지 않는 목록은 포커스 차례에서 뺀다
        (void)m_host->input().setFocusable(m_propsNode, m_edit == Edit::Props);
        (void)m_host->input().setFocusable(m_slotsNode, m_edit == Edit::Binding);
        (void)m_host->input().setFocusable(m_stylesNode, m_edit == Edit::Style);
    }
}

void GameUiDesignerPanel::select(services::UiNodePath path) {
    if (path != m_selected) {
        m_selected = std::move(path);
        m_key.setValue({});
        m_value.setValue({});
        m_slot.reset();
        m_pick = 0;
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

void GameUiDesignerPanel::selectSlot(usize row) {
    if (row >= m_slots.size() || m_design == nullptr) {
        return;
    }
    m_slot = row;
    const auto n = m_design->node(m_selected);
    const services::UiBindingSpec b = services::uiBindingOf(n ? *n : Json::object(), m_slots[row].key);
    m_bindSource = static_cast<usize>(b.source);
    m_bindText.setValue(b.text);
    applyEnabled();
}

void GameUiDesignerPanel::setEdit(Edit edit) {
    m_edit = edit;
    m_styleFor.clear();
    refresh();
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

void GameUiDesignerPanel::applyEvent() {
    if (m_design == nullptr || !m_design->isOpen() || m_eventName.empty()) {
        return;
    }
    services::UiEventSpec e;
    e.kind = static_cast<EventKind>(m_evKind);
    e.op = std::string(eventOp());
    if (e.kind == EventKind::Signal || e.kind == EventKind::Action || e.kind == EventKind::Ui) {
        e.target = m_evTarget.value();
    }
    if (e.kind == EventKind::Signal && m_eventName == "click" && !m_evValue.value().empty()) {
        const std::string& s = m_evValue.value();
        i32 v = 0;
        const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
        if (ec != std::errc() || end != s.data() + s.size()) {
            m_status = "신호의 값은 정수 (비우면 없음)";
            return;
        }
        e.value = v;
    }
    report(m_design->setEvent(m_selected, e),
           e.kind == EventKind::None ? std::string("이벤트를 뺐다") : std::format("on.{} 를 고쳤다", m_eventName));
    m_propsFor.clear();
    refresh();
}

void GameUiDesignerPanel::pickTarget() {
    if (m_design == nullptr || static_cast<EventKind>(m_evKind) != EventKind::Ui) {
        return;
    }
    // ui show · hide · toggle = 이 문서의 노드, theme = styles.json 의 테마 · none
    const std::vector<std::string> c = eventOp() == "theme" ? m_design->themeCandidates() : m_design->targetCandidates();
    if (c.empty()) {
        m_status = "후보가 없다 — id 있는 노드가 없다";
        return;
    }
    m_evTarget.setValue(c[m_pick % c.size()]);
    m_status = std::format("후보 {} / {}", m_pick % c.size() + 1, c.size());
    ++m_pick;
}

void GameUiDesignerPanel::applyBinding() {
    if (m_design == nullptr || !m_design->isOpen() || !m_slot) {
        return;
    }
    const std::string slot = m_slots[*m_slot].key;
    const services::UiBindingSpec b{static_cast<services::UiBindSource>(m_bindSource), m_bindText.value()};
    report(m_design->setBinding(m_selected, slot, b), std::format("{} 를 고쳤다", slot));
    m_propsFor.clear();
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
    case Part::AllSizes: return m_allNode;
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
    case Part::TabProps: return m_tabPropsNode;
    case Part::TabEvent: return m_tabEventNode;
    case Part::TabBinding: return m_tabBindingNode;
    case Part::Props: return m_propsNode;
    case Part::Key: return m_key.handle();
    case Part::Value: return m_value.handle();
    case Part::Apply: return m_applyNode;
    case Part::RemoveKey: return m_removeKeyNode;
    case Part::EventKindPrev: return m_evKindPrevNode;
    case Part::EventKindNext: return m_evKindNextNode;
    case Part::EventOpPrev: return m_evOpPrevNode;
    case Part::EventOpNext: return m_evOpNextNode;
    case Part::EventTarget: return m_evTarget.handle();
    case Part::EventValue: return m_evValue.handle();
    case Part::EventPick: return m_evPickNode;
    case Part::EventApply: return m_evApplyNode;
    case Part::Slots: return m_slotsNode;
    case Part::SourcePrev: return m_srcPrevNode;
    case Part::SourceNext: return m_srcNextNode;
    case Part::BindText: return m_bindText.handle();
    case Part::BindApply: return m_bindApplyNode;
    case Part::BindRemove: return m_bindRemoveNode;
    case Part::TabStyle: return m_tabStyleNode;
    case Part::Styles: return m_stylesNode;
    case Part::UseStyle: return m_useNode;
    case Part::ClearStyle: return m_clearNode;
    case Part::FieldPrev: return m_fieldPrevNode;
    case Part::FieldNext: return m_fieldNextNode;
    case Part::StyleValue: return m_styleValue.handle();
    case Part::StyleApply: return m_styleApplyNode;
    case Part::StyleRemoveField: return m_styleRemoveNode;
    case Part::StyleName: return m_styleName.handle();
    case Part::StyleAdd: return m_styleAddNode;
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

std::optional<gui::LayoutRect> GameUiDesignerPanel::slotRowBounds(usize row) const {
    return rowBounds(m_slotsList, m_slotKeys, row);
}

std::optional<gui::LayoutRect> GameUiDesignerPanel::styleRowBounds(usize row) const {
    return rowBounds(m_stylesList, m_styleKeys, row);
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

gui::EventReply GameUiDesignerPanel::slotsEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    if (const auto* p = std::get_if<gui::PointerEvent>(&ev.input)) {
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::primary) {
            (void)m_host->input().setFocus(m_slotsNode);
            if (const auto row = m_slotsList.hitTest({p->x - m_slotsBounds.x, p->y - m_slotsBounds.y});
                row && row->key < m_slots.size()) {
                selectSlot(static_cast<usize>(row->key));
            }
            return {true, true};
        }
        return {};
    }
    const bool up = kit::keyDown(ev, gui::up_key), down = kit::keyDown(ev, gui::down_key);
    if ((up || down) && !m_slots.empty()) {
        const usize at = m_slot.value_or(0);
        selectSlot(up ? (at > 0 ? at - 1 : 0) : std::min(at + 1, m_slots.size() - 1));
        return {true, true};
    }
    return {};
}

gui::EventReply GameUiDesignerPanel::stylesEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    if (const auto* p = std::get_if<gui::PointerEvent>(&ev.input)) {
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::primary) {
            (void)m_host->input().setFocus(m_stylesNode);
            if (const auto r = m_stylesList.hitTest({p->x - m_stylesBounds.x, p->y - m_stylesBounds.y});
                r && r->key < m_styleNames.size()) {
                selectStyle(static_cast<usize>(r->key));
            }
            return {true, true};
        }
        return {};
    }
    const bool up = kit::keyDown(ev, gui::up_key), down = kit::keyDown(ev, gui::down_key);
    if ((up || down) && !m_styleNames.empty()) {
        const usize at = m_styleRow.value_or(0);
        selectStyle(up ? (at > 0 ? at - 1 : 0) : std::min(at + 1, m_styleNames.size() - 1));
        return {true, true};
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
    const f32 lx = static_cast<f32>(p->x - m_canvasBounds.x);
    const f32 ly = static_cast<f32>(p->y - m_canvasBounds.y);
    if (m_allSizes) { // "모두" — 칸을 누르면 그 해상도 하나로 (끌기 없음)
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::primary) {
            (void)m_host->input().setFocus(m_canvasNode);
            for (usize i = 0; i < m_cells.size(); ++i) {
                const gui::LayoutRect& c = m_cells[i];
                if (lx >= c.x && ly >= c.y && lx < c.x + c.width && ly < c.y + c.height) {
                    m_size = i;
                    m_allSizes = false;
                    m_status = std::format("해상도 {}", services::kUiPreviewSizes[i].name);
                    break;
                }
            }
            return {true, true};
        }
        return {};
    }
    const std::array<f32, 2> at = canvasPoint(lx, ly);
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
    const usize all = add(bar, 4, 7);
    const usize scaleDown = add(bar, 4, 8);
    const usize scaleLabel = add(bar, 2, 9);
    const usize scaleUp = add(bar, 4, 10);
    const usize save = add(bar, 4, 11);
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
    const usize tabBar = add(right, 3, 1);
    const usize tabProps = add(tabBar, 4, 1);
    const usize tabEvent = add(tabBar, 4, 2);
    const usize tabBinding = add(tabBar, 4, 3);
    const usize tabStyle = add(tabBar, 4, 4);
    // 속성
    const usize propsGroup = add(right, 7, 2);
    const usize props = add(propsGroup, 5, 1);
    const usize key = add(propsGroup, 6, 2);
    const usize value = add(propsGroup, 6, 3);
    const usize propBar = add(propsGroup, 3, 4);
    const usize apply = add(propBar, 4, 1);
    const usize removeKey = add(propBar, 4, 2);
    // 이벤트
    const usize eventGroup = add(right, 7, 3);
    const usize eventInfo = add(eventGroup, 2, 1);
    const usize evKindBar = add(eventGroup, 3, 2);
    const usize evKindPrev = add(evKindBar, 4, 1);
    const usize evKindLabel = add(evKindBar, 2, 2);
    const usize evKindNext = add(evKindBar, 4, 3);
    const usize evOpBar = add(eventGroup, 3, 3);
    const usize evOpPrev = add(evOpBar, 4, 1);
    const usize evOpLabel = add(evOpBar, 2, 2);
    const usize evOpNext = add(evOpBar, 4, 3);
    const usize evTarget = add(eventGroup, 6, 4);
    const usize evValue = add(eventGroup, 6, 5);
    const usize evBar = add(eventGroup, 3, 6);
    const usize evPick = add(evBar, 4, 1);
    const usize evApply = add(evBar, 4, 2);
    // 바인딩
    const usize bindGroup = add(right, 7, 4);
    const usize slots = add(bindGroup, 5, 1);
    const usize srcBar = add(bindGroup, 3, 2);
    const usize srcPrev = add(srcBar, 4, 1);
    const usize srcLabel = add(srcBar, 2, 2);
    const usize srcNext = add(srcBar, 4, 3);
    const usize bindText = add(bindGroup, 6, 3);
    const usize bindHint = add(bindGroup, 2, 4);
    const usize bindBar = add(bindGroup, 3, 5);
    const usize bindApply = add(bindBar, 4, 1);
    const usize bindRemove = add(bindBar, 4, 2);
    // 스타일
    const usize styleGroup = add(right, 7, 5);
    const usize stylesList = add(styleGroup, 5, 1);
    const usize useBar = add(styleGroup, 3, 2);
    const usize use = add(useBar, 4, 1);
    const usize clear = add(useBar, 4, 2);
    const usize fieldBar = add(styleGroup, 3, 3);
    const usize fieldPrev = add(fieldBar, 4, 1);
    const usize fieldLabel = add(fieldBar, 2, 2);
    const usize fieldNext = add(fieldBar, 4, 3);
    const usize styleValue = add(styleGroup, 6, 4);
    const usize styleHint = add(styleGroup, 2, 5);
    const usize styleEditBar = add(styleGroup, 3, 6);
    const usize styleApply = add(styleEditBar, 4, 1);
    const usize styleRemove = add(styleEditBar, 4, 2);
    const usize newBar = add(styleGroup, 3, 7);
    const usize styleName = add(newBar, 6, 1);
    const usize styleAdd = add(newBar, 4, 2);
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
    m_allNode = H[all];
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
    m_tabBar = H[tabBar];
    m_tabPropsNode = H[tabProps];
    m_tabEventNode = H[tabEvent];
    m_tabBindingNode = H[tabBinding];
    m_propsGroup = H[propsGroup];
    m_propsNode = H[props];
    m_propBar = H[propBar];
    m_applyNode = H[apply];
    m_removeKeyNode = H[removeKey];
    m_eventGroup = H[eventGroup];
    m_eventInfo = H[eventInfo];
    m_evKindBar = H[evKindBar];
    m_evKindPrevNode = H[evKindPrev];
    m_evKindLabel = H[evKindLabel];
    m_evKindNextNode = H[evKindNext];
    m_evOpBar = H[evOpBar];
    m_evOpPrevNode = H[evOpPrev];
    m_evOpLabel = H[evOpLabel];
    m_evOpNextNode = H[evOpNext];
    m_evBar = H[evBar];
    m_evPickNode = H[evPick];
    m_evApplyNode = H[evApply];
    m_bindGroup = H[bindGroup];
    m_slotsNode = H[slots];
    m_srcBar = H[srcBar];
    m_srcPrevNode = H[srcPrev];
    m_srcLabel = H[srcLabel];
    m_srcNextNode = H[srcNext];
    m_bindHint = H[bindHint];
    m_bindBar = H[bindBar];
    m_bindApplyNode = H[bindApply];
    m_bindRemoveNode = H[bindRemove];
    m_tabStyleNode = H[tabStyle];
    m_styleGroup = H[styleGroup];
    m_stylesNode = H[stylesList];
    m_useBar = H[useBar];
    m_useNode = H[use];
    m_clearNode = H[clear];
    m_fieldBar = H[fieldBar];
    m_fieldPrevNode = H[fieldPrev];
    m_fieldLabel = H[fieldLabel];
    m_fieldNextNode = H[fieldNext];
    m_styleHint = H[styleHint];
    m_styleEditBar = H[styleEditBar];
    m_styleApplyNode = H[styleApply];
    m_styleRemoveNode = H[styleRemove];
    m_newBar = H[newBar];
    m_styleAddNode = H[styleAdd];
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
    m_all = kit::bindButton(host, m_allNode, [this] {
        m_allSizes = !m_allSizes;
        m_dragging = false;
    });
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
    m_tabProps = kit::bindButton(host, m_tabPropsNode, [this] { setEdit(Edit::Props); });
    m_tabEvent = kit::bindButton(host, m_tabEventNode, [this] { setEdit(Edit::Event); });
    m_tabBinding = kit::bindButton(host, m_tabBindingNode, [this] { setEdit(Edit::Binding); });
    m_apply = kit::bindButton(host, m_applyNode, [this] { applyProperty(); });
    m_removeKey = kit::bindButton(host, m_removeKeyNode, [this] { removeProperty(); });
    // 이벤트 — 종류 ‹ › (change 는 없음 · signal 만), op ‹ › (ui 넷 · game 셋)
    const auto stepKind = [this](int d) {
        const usize n = m_eventName == "change" ? 2 : services::kUiEventKinds.size();
        m_evKind = (m_evKind % n + n + static_cast<usize>(d + static_cast<int>(n))) % n;
        m_evOp = 0;
        m_pick = 0;
        applyEnabled();
    };
    m_evKindPrev = kit::bindButton(host, m_evKindPrevNode, [stepKind] { stepKind(-1); });
    m_evKindNext = kit::bindButton(host, m_evKindNextNode, [stepKind] { stepKind(+1); });
    const auto stepOp = [this](int d) {
        const usize n = static_cast<EventKind>(m_evKind) == EventKind::Ui ? services::kUiEventOps.size() : services::kUiGameOps.size();
        m_evOp = (m_evOp % n + n + static_cast<usize>(d + static_cast<int>(n))) % n;
        m_pick = 0;
    };
    m_evOpPrev = kit::bindButton(host, m_evOpPrevNode, [stepOp] { stepOp(-1); });
    m_evOpNext = kit::bindButton(host, m_evOpNextNode, [stepOp] { stepOp(+1); });
    m_evPick = kit::bindButton(host, m_evPickNode, [this] { pickTarget(); });
    m_evApply = kit::bindButton(host, m_evApplyNode, [this] { applyEvent(); });
    // 바인딩 — 출처 ‹ › (칸이 받는 것만)
    const auto stepSource = [this](int d) {
        if (!m_slot) {
            return;
        }
        m_bindSource = stepIn(sourcesFor(&m_slots[*m_slot]), m_bindSource, d);
    };
    m_srcPrev = kit::bindButton(host, m_srcPrevNode, [stepSource] { stepSource(-1); });
    m_srcNext = kit::bindButton(host, m_srcNextNode, [stepSource] { stepSource(+1); });
    m_bindApply = kit::bindButton(host, m_bindApplyNode, [this] { applyBinding(); });
    m_bindRemove = kit::bindButton(host, m_bindRemoveNode, [this] {
        if (m_design != nullptr && m_slot) {
            const std::string slot = m_slots[*m_slot].key;
            report(m_design->removeBinding(m_selected, slot), std::format("{} 를 뺐다", slot));
            m_propsFor.clear();
            refresh();
        }
    });
    // 스타일 — 노드에 쓰기 · 빼기, ‹ 칸 ›, 적용 · 칸 빼기, 더하기
    m_tabStyle = kit::bindButton(host, m_tabStyleNode, [this] { setEdit(Edit::Style); });
    m_use = kit::bindButton(host, m_useNode, [this] {
        if (m_design != nullptr && m_styleRow) {
            const std::string name = m_styleNames[*m_styleRow];
            report(m_design->setProperty(m_selected, "style", name), std::format("스타일 {} 를 썼다", name));
            m_propsFor.clear();
            refresh();
        }
    });
    m_clear = kit::bindButton(host, m_clearNode, [this] {
        if (m_design != nullptr) {
            report(m_design->removeProperty(m_selected, "style"), "style 를 뺐다");
            m_propsFor.clear();
            refresh();
        }
    });
    const auto stepField = [this](int d) {
        const usize n = services::kUiStyleFields.size();
        m_styleField = (m_styleField + n + static_cast<usize>(d + static_cast<int>(n))) % n;
        m_styleFor.clear();
        refresh();
    };
    m_fieldPrev = kit::bindButton(host, m_fieldPrevNode, [stepField] { stepField(-1); });
    m_fieldNext = kit::bindButton(host, m_fieldNextNode, [stepField] { stepField(+1); });
    m_styleApply = kit::bindButton(host, m_styleApplyNode, [this] { applyStyleField(); });
    m_styleRemove = kit::bindButton(host, m_styleRemoveNode, [this] {
        if (m_design != nullptr && m_styleRow) {
            const std::string name = m_styleNames[*m_styleRow];
            const std::string_view field = services::kUiStyleFields[m_styleField];
            report(m_design->removeStyleField(name, field), std::format("{} · {} 를 뺐다", name, field));
            m_styleFor.clear();
            refresh();
        }
    });
    const auto addStyle = [this] {
        if (m_design == nullptr || m_styleName.value().empty()) {
            return;
        }
        const auto made = m_design->addStyle(m_styleName.value());
        if (!made) {
            m_status = made.error().describe();
            return;
        }
        m_status = std::format("{} 를 더했다", *made);
        m_styleName.setValue({});
        refresh();
        if (const auto it = std::ranges::find(m_styleNames, *made); it != m_styleNames.end()) {
            selectStyle(static_cast<usize>(it - m_styleNames.begin()));
        }
    };
    m_styleAdd = kit::bindButton(host, m_styleAddNode, addStyle);
    const auto enterKey = [](const gui::KeyEvent& k) {
        return k.action == gui::KeyAction::down && k.chord.key == gui::enter_key && k.chord.modifiers == gui::KeyModifiers::none;
    };
    const auto onEnter = [enterKey](std::function<void()> f) {
        return [enterKey, f = std::move(f)](const gui::KeyEvent& k) {
            if (enterKey(k)) {
                f();
                return true;
            }
            return false;
        };
    };
    const auto applyProp = [this] { applyProperty(); };
    if (auto r = m_key.mount(host, H[key], [this](const std::string&) { applyEnabled(); }, onEnter(applyProp)); !r) {
        return r;
    }
    if (auto r = m_value.mount(host, H[value], {}, onEnter(applyProp)); !r) {
        return r;
    }
    if (auto r = m_evTarget.mount(host, H[evTarget], {}, onEnter([this] { applyEvent(); })); !r) {
        return r;
    }
    if (auto r = m_evValue.mount(host, H[evValue], {}, onEnter([this] { applyEvent(); })); !r) {
        return r;
    }
    if (auto r = m_bindText.mount(host, H[bindText], {}, onEnter([this] { applyBinding(); })); !r) {
        return r;
    }
    if (auto r = m_styleValue.mount(host, H[styleValue], {}, onEnter([this] { applyStyleField(); })); !r) {
        return r;
    }
    if (auto r = m_styleName.mount(host, H[styleName], [this](const std::string&) { applyEnabled(); }, onEnter(addStyle)); !r) {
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
    (void)host.input().setHandler(m_slotsNode, [this](const gui::RoutedEvent& ev) { return slotsEvent(ev); });
    (void)host.setWheelHandler(m_slotsNode, [this](f32, f32 dy) {
        (void)m_slotsList.scrollBy(-static_cast<double>(dy) * kRowH * 3.0);
        return true;
    });
    (void)host.input().setHandler(m_stylesNode, [this](const gui::RoutedEvent& ev) { return stylesEvent(ev); });
    (void)host.setWheelHandler(m_stylesNode, [this](f32, f32 dy) {
        (void)m_stylesList.scrollBy(-static_cast<double>(dy) * kRowH * 3.0);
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
    // on = false 면 크기 0 · 간격 0 (오른쪽의 보이지 않는 모드 — 상자는 있어야 한다: 트리의 모든 컴포넌트에 배치 하나)
    const auto box = [&](gui::ComponentHandle c, gui::LayoutKind kind, bool on = true, double top = 0) {
        gui::LayoutNode n;
        n.component = c;
        n.style.kind = kind;
        n.style.gap = on ? kGap : 0.0;
        if (on && top > 0) {
            n.style.padding = {0, top, 0, 0}; // left · top · right · bottom
        }
        out.push_back(n);
    };
    gui::LayoutNode root;
    root.component = m_root;
    root.style.kind = gui::LayoutKind::column;
    root.style.padding = {8, 8, 8, 8};
    root.style.gap = kGap;
    out.push_back(root);
    // 위 막대: ‹ 문서 › · ‹ 해상도 › · 모두 · − 배율 + · 저장
    box(m_bar, gui::LayoutKind::row);
    constexpr double kStep = 26.0;
    const double saveW = 56, allW = 52;
    const double sizeW = 150, scaleW = 52;
    const double docW = fit(inner - 6 * kStep - sizeW - allW - scaleW - saveW - 10 * kGap);
    leaf(m_docPrevNode, kStep, kLine);
    leaf(m_docLabel, docW, kLine);
    leaf(m_docNextNode, kStep, kLine);
    leaf(m_sizePrevNode, kStep, kLine);
    leaf(m_sizeLabel, sizeW, kLine);
    leaf(m_sizeNextNode, kStep, kLine);
    leaf(m_allNode, allW, kLine);
    leaf(m_scaleDownNode, kStep, kLine);
    leaf(m_scaleLabel, scaleW, kLine);
    leaf(m_scaleUpNode, kStep, kLine);
    leaf(m_saveNode, saveW, kLine);
    leaf(m_statusNode, inner, kTextH);
    // 몸통: 왼쪽 (계층 · 막대 둘) · 미리보기 · 오른쪽 (모드 막대 · 그 모드의 칸들)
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
    // 오른쪽 — 모드 사이의 간격은 그룹의 위 여백 (보이지 않는 그룹은 0)
    gui::LayoutNode rightNode;
    rightNode.component = m_right;
    rightNode.style.kind = gui::LayoutKind::column;
    out.push_back(rightNode);
    box(m_tabBar, gui::LayoutKind::row);
    const double quarter = fit((side - 3 * kGap) / 4);
    leaf(m_tabPropsNode, quarter, kLine);
    leaf(m_tabEventNode, quarter, kLine);
    leaf(m_tabBindingNode, quarter, kLine);
    leaf(m_tabStyleNode, quarter, kLine);
    const double rest = bodyH - kLine - kGap; // 모드 막대 아래
    const double half = fit((side - kGap) / 2);
    const double stepLabel = fit(side - 2 * kStep - 2 * kGap);
    const auto stepper = [&](gui::ComponentHandle bar, gui::ComponentHandle prev, gui::ComponentHandle label, gui::ComponentHandle next,
                             bool on) {
        box(bar, gui::LayoutKind::row, on);
        leaf(prev, on ? kStep : 0, on ? kLine : 0);
        leaf(label, on ? stepLabel : 0, on ? kLine : 0);
        leaf(next, on ? kStep : 0, on ? kLine : 0);
    };
    {
        const bool on = m_edit == Edit::Props;
        box(m_propsGroup, gui::LayoutKind::column, on, kGap);
        leaf(m_propsNode, on ? side : 0, on ? rest - 3 * kLine - 3 * kGap : 0);
        leaf(m_key.handle(), on ? side : 0, on ? kLine : 0);
        leaf(m_value.handle(), on ? side : 0, on ? kLine : 0);
        box(m_propBar, gui::LayoutKind::row, on);
        leaf(m_applyNode, on ? half : 0, on ? kLine : 0);
        leaf(m_removeKeyNode, on ? half : 0, on ? kLine : 0);
    }
    {
        const bool on = m_edit == Edit::Event;
        box(m_eventGroup, gui::LayoutKind::column, on, kGap);
        leaf(m_eventInfo, on ? side : 0, on ? rest - 5 * kLine - 5 * kGap : 0);
        stepper(m_evKindBar, m_evKindPrevNode, m_evKindLabel, m_evKindNextNode, on);
        stepper(m_evOpBar, m_evOpPrevNode, m_evOpLabel, m_evOpNextNode, on);
        leaf(m_evTarget.handle(), on ? side : 0, on ? kLine : 0);
        leaf(m_evValue.handle(), on ? side : 0, on ? kLine : 0);
        box(m_evBar, gui::LayoutKind::row, on);
        leaf(m_evPickNode, on ? half : 0, on ? kLine : 0);
        leaf(m_evApplyNode, on ? half : 0, on ? kLine : 0);
    }
    {
        const bool on = m_edit == Edit::Binding;
        const double hintH = kHintLines * kTextH;
        box(m_bindGroup, gui::LayoutKind::column, on, kGap);
        leaf(m_slotsNode, on ? side : 0, on ? rest - 3 * kLine - hintH - 4 * kGap : 0);
        stepper(m_srcBar, m_srcPrevNode, m_srcLabel, m_srcNextNode, on);
        leaf(m_bindText.handle(), on ? side : 0, on ? kLine : 0);
        leaf(m_bindHint, on ? side : 0, on ? hintH : 0);
        box(m_bindBar, gui::LayoutKind::row, on);
        leaf(m_bindApplyNode, on ? half : 0, on ? kLine : 0);
        leaf(m_bindRemoveNode, on ? half : 0, on ? kLine : 0);
    }
    {
        const bool on = m_edit == Edit::Style;
        const double hintH = kHintLines * kTextH;
        box(m_styleGroup, gui::LayoutKind::column, on, kGap);
        leaf(m_stylesNode, on ? side : 0, on ? rest - 5 * kLine - hintH - 6 * kGap : 0);
        box(m_useBar, gui::LayoutKind::row, on);
        leaf(m_useNode, on ? half : 0, on ? kLine : 0);
        leaf(m_clearNode, on ? half : 0, on ? kLine : 0);
        stepper(m_fieldBar, m_fieldPrevNode, m_fieldLabel, m_fieldNextNode, on);
        leaf(m_styleValue.handle(), on ? side : 0, on ? kLine : 0);
        leaf(m_styleHint, on ? side : 0, on ? hintH : 0);
        box(m_styleEditBar, gui::LayoutKind::row, on);
        leaf(m_styleApplyNode, on ? half : 0, on ? kLine : 0);
        leaf(m_styleRemoveNode, on ? half : 0, on ? kLine : 0);
        box(m_newBar, gui::LayoutKind::row, on);
        leaf(m_styleName.handle(), on ? side - 52 - kGap : 0, on ? kLine : 0);
        leaf(m_styleAddNode, on ? 52 : 0, on ? kLine : 0);
    }
    leaf(m_issuesNode, inner, issuesH);
    return {};
}

std::vector<std::string> GameUiDesignerPanel::eventHints() const {
    std::vector<std::string> out;
    if (m_design == nullptr || !m_design->isOpen()) {
        return out;
    }
    if (m_eventName.empty()) {
        out.emplace_back("이 요소에는 이벤트가 없다");
        out.emplace_back("button (on.click) · 입력 컨트롤 (on.change)");
        return out;
    }
    const auto it = std::ranges::find(m_props, std::string("on"), &std::pair<std::string, std::string>::first);
    out.push_back(std::format("on.{} — 지금 {}", m_eventName, it != m_props.end() ? it->second : std::string("없음")));
    if (m_eventName == "change") {
        out.emplace_back("바뀜은 signal 만 — 값은 컨트롤이");
    }
    switch (static_cast<EventKind>(m_evKind)) {
    case EventKind::None: out.emplace_back("적용하면 이벤트를 뺀다"); break;
    case EventKind::Signal: out.emplace_back("대상 = 신호 id (팩 signals.json)"); break;
    case EventKind::Action: out.emplace_back("대상 = 행동 id (팩 actions.json)"); break;
    case EventKind::Ui:
        out.emplace_back(eventOp() == "theme" ? "대상 = <팩>.<테마> · none (후보 ›)" : "대상 = <문서>.<노드> (후보 ›)");
        break;
    case EventKind::Game: out.emplace_back("게임 진행 — 권한은 서버가"); break;
    }
    return out;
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
    const auto lines = [&](const gui::LayoutBox& b, const std::vector<std::string>& text, gui::RenderColor color) {
        std::vector<gui::DrawCommand> d;
        for (usize i = 0; i < text.size() && static_cast<double>(i + 1) * kTextH <= b.bounds.height + 0.5; ++i) {
            d.push_back(gui::DrawText{{0, static_cast<double>(i) * kTextH, b.bounds.width, 16}, kFont, kEm, text[i], color});
        }
        out.add(b.component, std::move(d), true);
    };
    const auto outline = [](std::vector<gui::DrawCommand>& d, double x, double y, double rw, double rh, gui::RenderColor col) {
        d.push_back(gui::FillRect{{x, y, fit(rw), 1}, col});
        d.push_back(gui::FillRect{{x, y + fit(rh - 1), fit(rw), 1}, col});
        d.push_back(gui::FillRect{{x, y, 1, fit(rh)}, col});
        d.push_back(gui::FillRect{{x + fit(rw - 1), y, 1, fit(rh)}, col});
    };
    // 한 해상도의 미리보기 (게임과 같은 그리기 — ADR-0196) + 노드 테두리 · 고른 노드. 돌려준 것 = 게임 UI 그리기 명령 수
    const auto preview = [&](std::vector<gui::DrawCommand>& d, const services::UiPreviewFit& f, const services::UiPreviewSize& size,
                             bool outlines, bool drag) -> usize {
        const double z = f.zoom;
        d.push_back(gui::FillRect{{f.x, f.y, size.width * z, size.height * z}, {24, 28, 36, 255}});
        UiPaintRenderer painter(f.x, f.y, z, kFont);
        m_design->drawPreview(size.width, size.height, m_scale, painter);
        std::vector<gui::DrawCommand> game = painter.take();
        const usize count = game.size();
        d.insert(d.end(), std::make_move_iterator(game.begin()), std::make_move_iterator(game.end()));
        const std::vector<services::UiDesignRect> rects = m_design->layout(size.width, size.height, m_scale);
        if (outlines) {
            for (const services::UiDesignRect& r : rects) {
                outline(d, f.x + r.rect.x * z, f.y + r.rect.y * z, r.rect.w * z, r.rect.h * z, rc(c.muted, 90));
            }
        }
        for (const services::UiDesignRect& r : rects) {
            if (r.path != m_selected) {
                continue;
            }
            double x = f.x + r.rect.x * z, y = f.y + r.rect.y * z;
            if (drag && m_dragging) {
                x += (m_dragNow[0] - m_dragFrom[0]) * z;
                y += (m_dragNow[1] - m_dragFrom[1]) * z;
            }
            d.push_back(gui::FillRect{{x, y, r.rect.w * z, r.rect.h * z}, rc(c.accent, 50)});
            outline(d, x, y, r.rect.w * z, r.rect.h * z, rc(c.accent));
            break; // list 항목은 같은 경로가 여럿 — 첫 것만
        }
        if (drag) {
            m_rects = rects;
        }
        return count;
    };
    const bool open = m_design != nullptr && m_design->isOpen();
    const services::UiPreviewSize& size = services::kUiPreviewSizes[m_size];
    for (const gui::LayoutBox& b : frame.boxes()) {
        const double w = b.bounds.width;
        const double h = b.bounds.height;
        if (w < 1 || h < 1) { // 보이지 않는 모드의 상자 (크기 0)
            continue;
        }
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
        } else if (b.component == m_allNode) {
            btn(b, *m_all, "모두", m_allSizes);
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
            m_cells.clear();
            if (open && m_allSizes) {
                // 화면 비율 전부 (UI-R6-04) — 넓으면 3 열, 아니면 2 열. 칸마다 이름 · 맞춘 미리보기 · 고른 노드
                m_rects.clear();
                const usize n = services::kUiPreviewSizes.size();
                const usize cols = w >= h ? 3 : 2;
                const usize rows = (n + cols - 1) / cols;
                const double cw = w / static_cast<double>(cols), ch = h / static_cast<double>(rows);
                for (usize i = 0; i < n; ++i) {
                    const gui::LayoutRect cell{static_cast<double>(i % cols) * cw, static_cast<double>(i / cols) * ch, cw, ch};
                    m_cells.push_back(cell);
                    const services::UiPreviewSize& s = services::kUiPreviewSizes[i];
                    if (i == m_size) {
                        d.push_back(gui::FillRect{cell, rc(c.headerHover)});
                    }
                    d.push_back(gui::DrawText{{cell.x + 4, cell.y + 1, fit(cw - 8), 16}, kFont, kEm, s.name,
                                              i == m_size ? rc(c.accent) : rc(c.muted)});
                    services::UiPreviewFit f = services::fitPreview(static_cast<f32>(fit(cw - 8)), static_cast<f32>(fit(ch - kTextH - 6)),
                                                                    s.width, s.height);
                    f.x += static_cast<f32>(cell.x + 4);
                    f.y += static_cast<f32>(cell.y + kTextH + 2);
                    m_previewCommands += preview(d, f, s, false, false);
                }
            } else if (open) {
                m_fit = services::fitPreview(static_cast<f32>(w), static_cast<f32>(h), size.width, size.height);
                m_previewCommands = preview(d, m_fit, size, true, true);
            } else {
                m_rects.clear();
            }
            out.add(b.component, std::move(d), true);
        } else if (b.component == m_tabPropsNode) {
            btn(b, *m_tabProps, "속성", m_edit == Edit::Props);
        } else if (b.component == m_tabEventNode) {
            btn(b, *m_tabEvent, "이벤트", m_edit == Edit::Event);
        } else if (b.component == m_tabBindingNode) {
            btn(b, *m_tabBinding, "바인딩", m_edit == Edit::Binding);
        } else if (b.component == m_tabStyleNode) {
            btn(b, *m_tabStyle, "스타일", m_edit == Edit::Style);
        } else if (b.component == m_stylesNode) {
            m_stylesBounds = b.bounds;
            (void)m_stylesList.resize({w, h}, kRowH);
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
            const gui::ListRange range = m_stylesList.visibleRange();
            for (usize i = range.first; i < range.past; ++i) {
                const auto vr = m_stylesList.visibleRow(i);
                if (!vr || vr->key >= m_styleNames.size()) {
                    continue;
                }
                const std::string& name = m_styleNames[static_cast<usize>(vr->key)];
                const gui::LayoutRect r = vr->bounds;
                if (m_styleRow && *m_styleRow == static_cast<usize>(vr->key)) {
                    d.push_back(gui::FillRect{r, focused(m_stylesNode) ? rc(c.header) : rc(c.headerHover)});
                    d.push_back(gui::FillRect{{r.x, r.y, 3, r.height}, rc(c.accent)});
                }
                d.push_back(gui::DrawText{{r.x + 6, r.y + 2, fit(r.width - 10), 16}, kFont, kEm,
                                          name == m_nodeStyle ? "● " + name : "   " + name, rc(c.text)});
            }
            if (open && m_styleNames.empty()) {
                d.push_back(gui::DrawText{{6, 6, fit(w - 12), 16}, kFont, kEm,
                                          m_design->stylesDocument() ? "스타일이 없다" : "styles.json 이 없다 — 더하면 만든다",
                                          rc(c.muted)});
            }
            out.add(b.component, std::move(d), true);
        } else if (b.component == m_useNode) {
            btn(b, *m_use, "노드에 쓰기");
        } else if (b.component == m_clearNode) {
            btn(b, *m_clear, "노드에서 빼기");
        } else if (b.component == m_fieldPrevNode) {
            btn(b, *m_fieldPrev, "‹");
        } else if (b.component == m_fieldNextNode) {
            btn(b, *m_fieldNext, "›");
        } else if (b.component == m_fieldLabel) {
            label(b, std::string(styleField()), m_fieldPrev->enabled() ? rc(c.text) : rc(c.muted), true);
        } else if (b.component == m_styleValue.handle()) {
            m_styleValue.paint(host, b, focused(b.component), c, out);
        } else if (b.component == m_styleHint) {
            static constexpr std::array<std::string_view, 4> kFieldHint{"[r, g, b, a] (0 ~ 255)", R"({"color": [r, g, b, a], "width": 0 ~ 64})",
                                                                       "1 ~ 256", "0 ~ 4096"};
            std::vector<std::string> hint;
            if (m_styleRow) {
                hint.push_back(m_styleJson.empty() ? m_styleNames[*m_styleRow] : m_styleJson);
                hint.emplace_back(kFieldHint[m_styleField % kFieldHint.size()]);
            }
            lines(b, hint, rc(c.muted));
        } else if (b.component == m_styleApplyNode) {
            btn(b, *m_styleApply, "적용");
        } else if (b.component == m_styleRemoveNode) {
            btn(b, *m_styleRemove, "칸 빼기");
        } else if (b.component == m_styleName.handle()) {
            m_styleName.paint(host, b, focused(b.component), c, out);
        } else if (b.component == m_styleAddNode) {
            btn(b, *m_styleAdd, "더하기");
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
        } else if (b.component == m_eventInfo) {
            lines(b, eventHints(), rc(c.muted));
        } else if (b.component == m_evKindPrevNode) {
            btn(b, *m_evKindPrev, "‹");
        } else if (b.component == m_evKindNextNode) {
            btn(b, *m_evKindNext, "›");
        } else if (b.component == m_evKindLabel) {
            label(b, std::string(eventKind()), m_evKindPrev->enabled() ? rc(c.text) : rc(c.muted), true);
        } else if (b.component == m_evOpPrevNode) {
            btn(b, *m_evOpPrev, "‹");
        } else if (b.component == m_evOpNextNode) {
            btn(b, *m_evOpNext, "›");
        } else if (b.component == m_evOpLabel) {
            label(b, eventOp().empty() ? std::string("—") : std::string(eventOp()), m_evOpPrev->enabled() ? rc(c.text) : rc(c.muted),
                  true);
        } else if (b.component == m_evTarget.handle()) {
            m_evTarget.paint(host, b, focused(b.component), c, out);
        } else if (b.component == m_evValue.handle()) {
            m_evValue.paint(host, b, focused(b.component), c, out);
        } else if (b.component == m_evPickNode) {
            btn(b, *m_evPick, "후보 ›");
        } else if (b.component == m_evApplyNode) {
            btn(b, *m_evApply, "적용");
        } else if (b.component == m_slotsNode) {
            m_slotsBounds = b.bounds;
            (void)m_slotsList.resize({w, h}, kRowH);
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
            const double keyW = fit(std::min(w * 0.4, 90.0));
            const gui::ListRange range = m_slotsList.visibleRange();
            for (usize i = range.first; i < range.past; ++i) {
                const auto vr = m_slotsList.visibleRow(i);
                if (!vr || vr->key >= m_slots.size()) {
                    continue;
                }
                const services::UiBindingSlot& s = m_slots[static_cast<usize>(vr->key)];
                const gui::LayoutRect r = vr->bounds;
                if (m_slot && *m_slot == static_cast<usize>(vr->key)) {
                    d.push_back(gui::FillRect{r, focused(m_slotsNode) ? rc(c.header) : rc(c.headerHover)});
                    d.push_back(gui::FillRect{{r.x, r.y, 3, r.height}, rc(c.accent)});
                }
                d.push_back(gui::DrawText{{r.x + 6, r.y + 2, fit(keyW - 8), 16}, kFont, kEm, s.required ? s.key + " *" : s.key,
                                          rc(c.text)});
                d.push_back(gui::DrawText{{r.x + keyW, r.y + 2, fit(r.width - keyW - 4), 16}, kFont, kEm,
                                          s.present ? s.current : std::string("(없음)"), s.present ? rc(c.muted) : rc(c.muted, 140)});
            }
            if (open && m_slots.empty()) {
                d.push_back(gui::DrawText{{6, 6, fit(w - 12), 16}, kFont, kEm, "이 요소에는 값 칸이 없다", rc(c.muted)});
            }
            out.add(b.component, std::move(d), true);
        } else if (b.component == m_srcPrevNode) {
            btn(b, *m_srcPrev, "‹");
        } else if (b.component == m_srcNextNode) {
            btn(b, *m_srcNext, "›");
        } else if (b.component == m_srcLabel) {
            label(b, std::string(bindingSource()), m_bindApply->enabled() ? rc(c.text) : rc(c.muted), true);
        } else if (b.component == m_bindText.handle()) {
            m_bindText.paint(host, b, focused(b.component), c, out);
        } else if (b.component == m_bindHint) {
            std::vector<std::string> hint;
            if (m_slot) {
                const services::UiBindingSlot& s = m_slots[*m_slot];
                hint.push_back(std::format("{}{}", s.key,
                                           s.varOnly    ? " — var: 만 (컨트롤이 쓴다)"
                                           : s.bindOnly ? " — 바인딩만"
                                           : s.required ? " — 꼭 있어야"
                                                        : " — 빼도 된다"));
                static constexpr std::array<std::string_view, 4> kSourceHint{
                    "수 (disabled 는 true · false)", "<키> — 스크립트 ctx.ui.set", "state · tick · time · team · message · score[i]",
                    "<컴포넌트>.<칸>@owned · selected"};
                hint.emplace_back(kSourceHint[m_bindSource % kSourceHint.size()]);
            }
            lines(b, hint, rc(c.muted));
        } else if (b.component == m_bindApplyNode) {
            btn(b, *m_bindApply, "적용");
        } else if (b.component == m_bindRemoveNode) {
            btn(b, *m_bindRemove, "빼기");
        } else if (b.component == m_issuesNode) {
            std::vector<gui::DrawCommand> d;
            const std::vector<std::string> issueText = issueLines();
            for (usize i = 0; i < std::min(issueText.size(), kIssueLines); ++i) {
                const bool error = m_design != nullptr &&
                                   (!m_design->parseError().empty() ? i == 0
                                                                    : i < m_design->issues().size() &&
                                                                          m_design->issues()[i].severity ==
                                                                              sbx::ui::UiIssue::Severity::Error);
                const std::string text = i + 1 == kIssueLines && issueText.size() > kIssueLines
                                             ? std::format("{} (외 {})", issueText[i], issueText.size() - kIssueLines)
                                             : issueText[i];
                d.push_back(gui::DrawText{{0, static_cast<double>(i) * kTextH, w, 16}, kFont, kEm, text,
                                          error ? rc(c.error) : rc(c.warning)});
            }
            if (open && issueText.empty()) {
                d.push_back(gui::DrawText{{0, 0, w, 16}, kFont, kEm, "검사 — 문제 없음", rc(c.muted)});
            }
            out.add(b.component, std::move(d), true);
        }
    }
    return {};
}

} // namespace sbx::editor::gui
