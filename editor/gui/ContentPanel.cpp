#include "editor/gui/ContentPanel.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <string_view>

#include "editor/gui/InspectorPanel.hpp"
#include "editor/gui/PanelKit.hpp"
#include "editor/services/TriggerNodes.hpp"
#include "script/tools/Formatter.hpp"

namespace sbx::editor::gui {

using kit::fit;
using kit::kFont;
using kit::rc;

namespace {

constexpr double kRowH = 20.0;
constexpr double kLine = 26.0;
constexpr double kIssuesH = 60.0;

// ImGui "콘텐츠" 창의 거르기와 같은 규칙 (ASCII 대소문자 무시 · 부분 글자)
[[nodiscard]] bool containsIgnoreCase(std::string_view text, std::string_view needle) {
    if (needle.empty()) {
        return true;
    }
    const auto lower = [](char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; };
    return std::ranges::search(text, needle, [&](char a, char b) { return lower(a) == lower(b); }).begin() != text.end();
}

[[nodiscard]] std::string_view kindName(content::ContentKind k) {
    switch (k) {
    case content::ContentKind::Rule:
        return "규칙";
    case content::ContentKind::Behavior:
        return "행동";
    case content::ContentKind::Prefab:
        return "Prefab";
    case content::ContentKind::Trigger:
        return "트리거";
    case content::ContentKind::Script:
        return "스크립트";
    }
    return "?";
}

void setKeys(gui::ListView& list, std::vector<gui::ListItemKey>& keys, usize count) {
    kit::setIndexKeys(list, keys, count); // 줄 차례 — 줄 수가 같으면 그대로 (스크롤 유지)
}

[[nodiscard]] std::optional<gui::LayoutRect> boundsOf(const gui::ListView& list, const std::vector<gui::ListItemKey>& keys,
                                                      usize index) {
    if (index >= keys.size()) {
        return std::nullopt;
    }
    const gui::ListRange range = list.visibleRange();
    for (usize i = range.first; i < range.past; ++i) {
        if (const auto r = list.visibleRow(i); r && r->key == keys[index]) {
            return r->bounds;
        }
    }
    return std::nullopt;
}

} // namespace

// ---- 보기 ----

void ContentPanel::setView(ContentView view) {
    m_view = std::move(view);
    rebuildItems(); // 줄 글은 보기를 빌린다 — 새 보기로 곧바로 (옛 보기를 가리키는 줄이 남지 않게)
}

void ContentPanel::setResult(std::vector<ContentIssueLine> issues, bool sent) {
    m_issues = std::move(issues);
    if (sent) {
        m_pendingFrom = m_sendFrom.value_or(std::string());
    }
    m_sendFrom.reset();
}

void ContentPanel::openItem(std::string id, std::string text, bool isNew) {
    m_selected = std::move(id);
    m_isNew = isNew;
    m_text = std::move(text);
    m_loaded = isNew ? std::string() : m_text;
    m_needLoad = false;
    m_pendingFrom.reset();
    m_issues.clear();
    m_formError.clear();
    m_selRow.reset();
    m_newId.setValue({});
}

bool ContentPanel::formMode() const {
    return m_kind == content::ContentKind::Prefab && m_view.available && m_view.catalog != nullptr && !m_selected.empty() &&
           !m_needLoad;
}

bool ContentPanel::codeMode() const {
    return m_view.available && !m_selected.empty() && !m_needLoad && !formMode();
}

bool ContentPanel::triggerMode() const {
    return m_kind == content::ContentKind::Trigger && codeMode();
}

std::string ContentPanel::title() const {
    if (!m_view.available) {
        return "콘텐츠 — 프로젝트 안에서 쓴다";
    }
    if (m_selected.empty()) {
        return std::format("{} — 왼쪽에서 항목을 고르십시오 (● = 이 월드가 바꾼 것){}", kindName(m_kind),
                           m_view.editable ? "" : " · 보기만");
    }
    const bool inOverlay = m_view.kind == m_kind && m_view.selected == m_selected && m_view.inOverlay;
    return std::format("{}  — {}{}{}", m_selected,
                       m_isNew      ? "새 항목 (적용하면 오버레이에 더한다)"
                       : inOverlay ? "월드 오버레이"
                                   : "팩 원본 (적용하면 오버레이로)",
                       dirty() ? " · 고침" : "", m_view.editable ? "" : " · 보기만");
}

const FormSection* ContentPanel::selectedSection() const {
    if (!m_selRow || !formMode()) {
        return nullptr;
    }
    const Row& r = m_rows[*m_selRow];
    if (r.kind != Row::Kind::Header && r.kind != Row::Kind::Field) {
        return nullptr;
    }
    return r.section < m_sections.size() ? &m_sections[r.section] : nullptr;
}

const FormField* ContentPanel::selectedField() const {
    const FormSection* s = selectedSection();
    if (s == nullptr || m_rows[*m_selRow].kind != Row::Kind::Field) {
        return nullptr;
    }
    const usize f = m_rows[*m_selRow].field;
    return f < s->fields.size() ? &s->fields[f] : nullptr;
}

std::string ContentPanel::message() const {
    if (!m_formError.empty()) {
        return m_formError;
    }
    if (!formMode()) {
        if (codeMode()) {
            if (triggerMode() && m_view.editable) {
                if (const auto s = selectedTriggerParam()) {
                    const trigger::ParamSpec& p = *s->param;
                    return std::format("{}.{}{} — {}{}", s->node, p.key, p.label.empty() ? std::string() : std::format(" ({})", p.label),
                                       triggerParamHint(p),
                                       p.required ? " · 필수" : s->value != nullptr ? " · [키 빼기] = 쓰지 않음" : " · 지금은 쓰지 않음");
                }
                return "트리거 — 키 줄을 고르면 아래 칸에서 값을 바꾼다 · 노드 · 연결은 아래 메뉴 (노드를 지우면 그 연결도), JSON 은 편집기";
            }
            return m_view.editable ? std::format("{} 를 고친다 — 검사 · 적용은 아래 단추 (Ctrl+Z 는 편집기 안)",
                                                 m_kind == content::ContentKind::Script ? "스크립트 소스" : "JSON")
                                   : std::string("보기만 — 지금 역할로는 고칠 수 없다 (옮기기 · 복사는 된다)");
        }
        return {};
    }
    if (const FormField* f = selectedField()) {
        return std::format("{}.{} — {}{}", selectedSection()->component, f->name, InspectorPanel::kindText(*f),
                           f->set ? "" : " · 지금은 기본값");
    }
    if (const FormSection* s = selectedSection()) {
        return std::format("{} — 컴포넌트 빼기, 또는 이름 칸으로 컴포넌트 더하기", s->component);
    }
    const std::vector<std::string> m = addMatches();
    if (!m_addName.value().empty()) {
        return m.empty() ? std::string("더할 수 있는 컴포넌트가 없다")
                         : std::format("더하기 후보 {} 개 — {}", m.size(), m.front());
    }
    return "줄을 고르면 아래 칸에서 값을 고친다 (Prefab 폼 — 검사 · 적용은 아래 단추)";
}

std::vector<std::string> ContentPanel::addMatches() const {
    std::vector<std::string> out;
    const std::string& q = m_addName.value();
    if (q.empty() || !formMode()) {
        return out;
    }
    for (const std::string& name : m_view.addable) {
        const bool present = std::ranges::any_of(m_sections, [&](const FormSection& s) { return s.component == name; });
        if (present) {
            continue;
        }
        if (name == q) {
            return {name}; // 정확한 이름이면 그것 하나
        }
        if (containsIgnoreCase(name, q)) {
            out.push_back(name);
        }
    }
    return out;
}

void ContentPanel::syncFromView() {
    // ImGui 창과 같은 다시 불러오기 — 보기가 지금 고른 항목의 것일 때만
    if (!m_view.available || m_selected.empty() || m_view.kind != m_kind || m_view.selected != m_selected) {
        return;
    }
    const std::string current = m_view.current.value_or(std::string());
    if (m_needLoad) {
        m_needLoad = false;
        if (!m_view.current) {
            m_selected.clear();
            return;
        }
        m_text = m_loaded = current;
        if (m_kind == content::ContentKind::Script) { // 보관한 고친 글이 있으면 그것으로 (ImGui 창과 같다 — 고침으로 보인다)
            if (const auto it = m_drafts.find(m_selected); it != m_drafts.end()) {
                m_text = it->second;
                m_drafts.erase(it);
                rebuildItems();
            }
        }
        return;
    }
    if (m_pendingFrom) {
        if (current != *m_pendingFrom) { // 보낸 것이 받아들여졌다 (또는 팩 값으로 돌아갔다)
            m_pendingFrom.reset();
            m_isNew = false;
            m_text = m_loaded = current;
            if (!m_view.current) {
                m_selected.clear();
            }
        }
    } else if (!m_isNew) {
        if (!m_view.current) {
            m_selected.clear(); // 오버레이로 더한 것을 누가 뺐다
        } else if (m_text == m_loaded && current != m_loaded) {
            m_text = m_loaded = current; // 고치지 않은 채 남이 바꿨다
            m_issues.clear();
        }
    }
}

void ContentPanel::rebuildItems() {
    m_items.clear();
    m_itemsFilter = m_filter.value();
    m_itemsKind = m_kind;
    if (m_view.available && m_view.kind == m_kind) {
        const std::string& filter = m_filter.value();
        std::vector<std::pair<const ContentListGroup*, std::vector<const ContentListItem*>>> shown;
        for (const ContentListGroup& g : m_view.groups) {
            std::vector<const ContentListItem*> its;
            for (const ContentListItem& it : g.items) {
                if (containsIgnoreCase(it.id, filter)) {
                    its.push_back(&it);
                }
            }
            if (!its.empty()) {
                shown.emplace_back(&g, std::move(its));
            }
        }
        for (const auto& [g, its] : shown) {
            if (shown.size() > 1) { // 팩별 묶음 — 하나면 머리 없이 (ImGui 창과 같다)
                m_items.push_back({true, g->label, false, false});
            }
            for (const ContentListItem* it : its) {
                const bool draft = m_kind == content::ContentKind::Script && m_drafts.contains(it->id);
                m_items.push_back({false, it->id, it->overlay, draft});
            }
        }
    }
    setKeys(m_itemList, m_itemKeys, m_items.size());
}

void ContentPanel::rebuildRows() {
    m_rows.clear();
    const bool viewMatches = m_view.available && m_view.kind == m_kind && m_view.selected == m_selected;
    if (m_view.available && !m_selected.empty() && !m_needLoad) {
        if (viewMatches && !m_isNew) {
            for (const std::string& s : m_view.summary) {
                Row r;
                r.kind = Row::Kind::Summary;
                r.name = s;
                m_rows.push_back(std::move(r));
            }
        }
        if (formMode()) {
            if (m_formText != m_text || m_sections.empty()) {
                m_formText = m_text;
                m_sections.clear();
                m_formWarnings.clear();
                const ecs::Json j = ecs::Json::parse(m_text, nullptr, false);
                if (j.is_discarded() || !j.is_object()) {
                    m_formWarnings.emplace_back("JSON 이 깨져 있다 — 기존 UI 의 콘텐츠 창 (JSON 탭) 에서 고치십시오");
                } else {
                    m_sections = prefabForm(j, *m_view.catalog, &m_formWarnings);
                }
            }
            for (const std::string& w : m_formWarnings) {
                Row r;
                r.kind = Row::Kind::Summary;
                r.name = w;
                m_rows.push_back(std::move(r));
            }
            for (usize i = 0; i < m_sections.size(); ++i) {
                const FormSection& s = m_sections[i];
                const bool collapsed = std::ranges::find(m_collapsed, s.component) != m_collapsed.end();
                const bool known = s.stableId != 0 && m_view.catalog->find(s.stableId) != nullptr;
                Row head;
                head.kind = Row::Kind::Header;
                head.section = i;
                head.component = s.component;
                head.name = std::format("{} {}{}", collapsed ? "▸" : "▾", s.component, known ? "" : "  (JSON 으로만)");
                m_rows.push_back(std::move(head));
                if (collapsed) {
                    continue;
                }
                for (usize j = 0; j < s.fields.size() && known; ++j) {
                    const FormField& f = s.fields[j];
                    Row r;
                    r.kind = Row::Kind::Field;
                    r.section = i;
                    r.field = j;
                    r.component = s.component;
                    r.name = f.name;
                    r.value = InspectorPanel::fieldText(f);
                    r.set = f.set;
                    r.editable = m_view.editable && f.editable();
                    m_rows.push_back(std::move(r));
                }
                if (!known || (s.fields.empty() && !s.raw.is_null())) {
                    Row r;
                    r.kind = Row::Kind::Text;
                    r.name = "(값)";
                    r.value = s.raw.dump();
                    if (r.value.size() > 80) {
                        r.value.resize(77);
                        r.value += "...";
                    }
                    m_rows.push_back(std::move(r));
                }
            }
        }
        if (triggerMode()) { // 노드 · 키 · 연결 줄 (ADR-0277) — JSON 은 아래 편집기 그대로
            const ecs::Json& t = triggerJson();
            if (!t.is_object()) {
                Row r;
                r.kind = Row::Kind::Summary;
                r.name = "JSON 이 깨져 있다 — 편집기에서 고치면 노드 · 키 줄이 다시 보인다";
                m_rows.push_back(std::move(r));
            } else {
                const auto nodes = t.find("nodes");
                for (usize i = 0; nodes != t.end() && nodes->is_array() && i < nodes->size(); ++i) {
                    const ecs::Json& n = (*nodes)[i];
                    const auto idIt = n.is_object() ? n.find("id") : n.end();
                    const std::string id = idIt != n.end() && idIt->is_string() ? idIt->get<std::string>() : std::string();
                    const bool collapsed = std::ranges::find(m_collapsed, id) != m_collapsed.end();
                    Row head;
                    head.kind = Row::Kind::Header;
                    head.section = i;
                    head.component = id;
                    head.name = std::format("{} {}", collapsed ? "▸" : "▾", describeTriggerNode(n));
                    m_rows.push_back(std::move(head));
                    const auto typeIt = n.is_object() ? n.find("type") : n.end();
                    const trigger::NodeTypeSpec* spec =
                        typeIt != n.end() && typeIt->is_string() ? trigger::findNodeType(typeIt->get<std::string>()) : nullptr;
                    if (collapsed || spec == nullptr) {
                        continue;
                    }
                    for (usize j = 0; j < spec->params.size(); ++j) {
                        const trigger::ParamSpec& p = spec->params[j];
                        const auto v = n.find(std::string(p.key));
                        Row r;
                        r.kind = Row::Kind::Field;
                        r.section = i;
                        r.field = j;
                        r.component = id;
                        r.name = std::string(p.key);
                        r.set = v != n.end();
                        r.value = r.set ? triggerParamText(p, *v) : p.required ? "(없음 — 필수)" : "(쓰지 않음)";
                        r.editable = m_view.editable && !id.empty();
                        m_rows.push_back(std::move(r));
                    }
                }
                const auto links = t.find("links");
                const usize linkCount = links != t.end() && links->is_array() ? links->size() : 0;
                const bool collapsed = std::ranges::find(m_collapsed, kLinksRow) != m_collapsed.end();
                Row head;
                head.kind = Row::Kind::Header;
                head.component = std::string(kLinksRow);
                head.name = std::format("{} 연결 {} 개", collapsed ? "▸" : "▾", linkCount);
                m_rows.push_back(std::move(head));
                for (usize k = 0; k < linkCount && !collapsed; ++k) {
                    Row r;
                    r.kind = Row::Kind::Text;
                    r.component = std::string(kLinksRow);
                    r.field = k;
                    r.name = describeTriggerLink((*links)[k]);
                    m_rows.push_back(std::move(r));
                }
            }
        }
        // 그 밖 (JSON · 스크립트 소스) 은 코드 편집 컨트롤 — syncCode
    }
    setKeys(m_rowList, m_rowKeys, m_rows.size());
    // 고른 줄을 이름으로 다시 찾는다 (폼의 머리 · 필드), 그 밖의 줄은 차례로
    const std::optional<usize> before = m_selRow;
    m_selRow.reset();
    for (usize i = 0; i < m_rows.size(); ++i) {
        const Row& r = m_rows[i];
        if ((m_selKind == Row::Kind::Header || m_selKind == Row::Kind::Field) && r.kind == m_selKind &&
            r.component == m_selComponent && (r.kind != Row::Kind::Field || r.name == m_selField)) {
            m_selRow = i;
            break;
        }
    }
    if (!m_selRow && before && *before < m_rows.size() && m_rows[*before].kind == m_selKind &&
        m_selKind != Row::Kind::Header && m_selKind != Row::Kind::Field) {
        m_selRow = before;
    }
    if (before != m_selRow) {
        loadValue();
    } else if (const auto focus = m_host->input().focus(); !(focus && *focus == m_value.handle())) {
        const std::string now = selectedValueText(); // 값 칸을 쓰는 중이 아니면 지금 값을 따라간다
        if (now != m_value.value()) {
            m_value.setValue(now);
        }
    }
}

void ContentPanel::applyEnabled() {
    if (!m_check) {
        return;
    }
    const bool ok = m_view.available;
    for (usize i = 0; i < kKinds; ++i) {
        (void)m_kindButtons[i]->setEnabled(ok);
    }
    m_filter.setEnabled(ok);
    const bool canNew = ok && m_view.editable && m_kind != content::ContentKind::Script; // 새 스크립트는 파일 — 기존 UI 로
    m_newId.setEnabled(canNew);
    (void)m_new->setEnabled(canNew && !m_newId.value().empty());
    const bool form = formMode() && m_view.editable;
    const FormField* f = selectedField();
    const auto tp = triggerMode() && m_view.editable ? selectedTriggerParam() : std::nullopt; // 트리거 키 (ADR-0277)
    const bool formField = form && f != nullptr && f->editable();
    const bool fieldOk = formField || tp.has_value();
    m_value.setEnabled(fieldOk);
    (void)m_set->setEnabled(fieldOk);
    (void)m_reset->setEnabled((formField && f->set) || (tp && !tp->param->required && tp->value != nullptr));
    const bool nodes = triggerMode() && m_view.editable; // 트리거 — 노드 메뉴 (ADR-0274)
    (void)m_remove->setEnabled((form && selectedSection() != nullptr) || nodes);
    m_addName.setEnabled(form);
    (void)m_add->setEnabled((form && addMatches().size() == 1) || nodes);
    const bool has = ok && !m_selected.empty() && !m_needLoad;
    (void)m_check->setEnabled(has);
    (void)m_apply->setEnabled(has && m_view.editable && dirty());
    (void)m_discard->setEnabled(has && m_view.editable && dirty());
    const bool matches = m_view.kind == m_kind && m_view.selected == m_selected;
    (void)m_revert->setEnabled(has && m_view.editable && !m_isNew && matches && m_view.inOverlay);
}

void ContentPanel::selectRow(std::optional<usize> row) {
    m_selRow = row;
    if (row) {
        const Row& r = m_rows[*row];
        m_selKind = r.kind;
        m_selComponent = r.component;
        m_selField = r.kind == Row::Kind::Field ? r.name : std::string();
        (void)m_rowList.reveal(m_rowKeys[*row]);
    }
    m_formError.clear();
    loadValue();
    applyEnabled();
}

void ContentPanel::loadValue() {
    m_value.setValue(selectedValueText());
}

const ecs::Json& ContentPanel::triggerJson() const {
    if (!m_triggerParsed || m_triggerText != m_text) {
        m_triggerText = m_text;
        m_trigger = ecs::Json::parse(m_text, nullptr, false);
        m_triggerParsed = true;
    }
    return m_trigger;
}

std::optional<ContentPanel::TriggerParamSel> ContentPanel::selectedTriggerParam() const {
    if (!m_selRow || *m_selRow >= m_rows.size() || !triggerMode()) {
        return std::nullopt;
    }
    const Row& r = m_rows[*m_selRow];
    const ecs::Json& t = triggerJson();
    if (r.kind != Row::Kind::Field || r.component.empty() || !t.is_object()) {
        return std::nullopt;
    }
    // 줄은 마지막 layout 의 것 — 그사이 글이 바뀌었으면 (메뉴로 노드를 지웠다) 그 자리의 노드가 같은 id 일 때만
    const auto nodes = t.find("nodes");
    if (nodes == t.end() || !nodes->is_array() || r.section >= nodes->size()) {
        return std::nullopt;
    }
    const ecs::Json& n = (*nodes)[r.section];
    const auto idIt = n.is_object() ? n.find("id") : n.end();
    const auto typeIt = n.is_object() ? n.find("type") : n.end();
    if (idIt == n.end() || !idIt->is_string() || idIt->get<std::string>() != r.component || typeIt == n.end() ||
        !typeIt->is_string()) {
        return std::nullopt;
    }
    const trigger::NodeTypeSpec* spec = trigger::findNodeType(typeIt->get<std::string>());
    if (spec == nullptr || r.field >= spec->params.size()) {
        return std::nullopt;
    }
    TriggerParamSel s{r.component, &spec->params[r.field], nullptr};
    if (const auto v = n.find(r.name); v != n.end()) {
        s.value = &*v;
    }
    return s;
}

std::string ContentPanel::selectedValueText() const {
    if (const FormField* f = selectedField()) {
        return InspectorPanel::fieldText(*f);
    }
    if (const auto s = selectedTriggerParam(); s && s->value != nullptr) {
        return triggerParamText(*s->param, *s->value);
    }
    return {};
}

bool ContentPanel::selectedBool() const {
    if (const FormField* f = selectedField()) {
        return f->kind == FormFieldKind::Bool;
    }
    const auto s = selectedTriggerParam();
    return s && s->param->type == trigger::ParamType::Bool;
}

// ---- 일 ----

void ContentPanel::selectKind(content::ContentKind k) {
    if (k == m_kind) {
        return;
    }
    stashDraft();
    m_kind = k;
    m_selected.clear();
    m_isNew = false;
    m_needLoad = false;
    m_pendingFrom.reset();
    m_text.clear();
    m_loaded.clear();
    m_issues.clear();
    m_formError.clear();
    m_selRow.reset();
}

void ContentPanel::selectItem(usize item) {
    if (item >= m_items.size() || m_items[item].header) {
        return;
    }
    (void)m_itemList.reveal(m_itemKeys[item]);
    if (m_items[item].text == m_selected && !m_isNew) {
        return; // 같은 항목 — 고친 것을 버리지 않는다
    }
    const std::string next(m_items[item].text); // stashDraft 가 목록을 다시 만든다 — 먼저 복사
    stashDraft();
    m_selected = next;
    m_isNew = false;
    m_needLoad = true; // 지금 값은 다음 보기에서 (앱이 이 id 로 만든다)
    m_pendingFrom.reset();
    m_text.clear();
    m_loaded.clear();
    m_issues.clear();
    m_formError.clear();
    m_selRow.reset();
}

bool ContentPanel::editPrefab(const std::function<Expected<void>(ecs::Json& prefab)>& f) {
    ecs::Json j = ecs::Json::parse(m_text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        m_formError = codeMode() ? "JSON 이 깨져 있다 — 편집기에서 고친 뒤 다시"
                                 : "JSON 이 깨져 있다 — 기존 UI 의 콘텐츠 창 (JSON 탭) 에서 고치십시오";
        return false;
    }
    if (auto r = f(j); !r) {
        m_formError = r.error().message;
        return false;
    }
    m_text = j.dump(2); // ImGui 폼과 같은 모양 (검사 · 적용은 아래 단추)
    m_formError.clear();
    return true;
}

void ContentPanel::setField() {
    if (triggerMode()) {
        setTriggerValue();
        return;
    }
    const FormField* f = selectedField();
    const FormSection* s = selectedSection();
    if (f == nullptr || s == nullptr || !m_view.editable || !f->editable()) {
        return;
    }
    if (m_value.value() == InspectorPanel::fieldText(*f)) {
        m_formError.clear(); // 바꾼 것이 없다 (보이는 자릿수로 원래 값을 덮지 않는다)
        return;
    }
    auto v = InspectorPanel::parseFieldText(*f, m_value.value());
    if (!v) {
        m_formError = std::format("{} — {}", f->name, v.error().message);
        return;
    }
    if (f->kind == FormFieldKind::PrefabRef && !m_view.prefabs.empty() &&
        std::ranges::find(m_view.prefabs, v->get<std::string>()) == m_view.prefabs.end()) {
        m_formError = std::format("없는 Prefab '{}'", v->get<std::string>());
        return;
    }
    const ecs::ComponentInfo* info = m_view.catalog->find(s->stableId);
    if (info == nullptr) {
        m_formError = "카탈로그에 없는 컴포넌트";
        return;
    }
    const std::string component = s->component;
    const std::string name = f->name;
    (void)editPrefab([&](ecs::Json& prefab) -> Expected<void> {
        ecs::Json& partial = prefab["components"][component];
        if (partial.is_null()) {
            partial = ecs::Json::object();
        }
        if (auto r = setFormField(*info, partial, name, *v); !r) {
            return makeError(r.error().code, std::format("{} — {}", name, r.error().message));
        }
        return {};
    });
    loadValue();
}

void ContentPanel::resetField() {
    if (triggerMode()) {
        unsetTriggerValue();
        return;
    }
    const FormField* f = selectedField();
    const FormSection* s = selectedSection();
    if (f == nullptr || s == nullptr || !m_view.editable || !f->set) {
        return;
    }
    const std::string component = s->component;
    const std::string name = f->name;
    (void)editPrefab([&](ecs::Json& prefab) -> Expected<void> {
        if (!resetFormField(prefab["components"][component], name)) {
            return makeError(ErrorCode::NotFound, "이미 기본값");
        }
        return {};
    });
    loadValue();
}

void ContentPanel::toggleBool() {
    if (!m_view.editable || !selectedBool()) {
        return;
    }
    if (const FormField* f = selectedField()) {
        m_value.setValue(f->value.is_boolean() && f->value.get<bool>() ? "false" : "true");
    } else {
        const auto s = selectedTriggerParam();
        m_value.setValue(s->value != nullptr && s->value->is_boolean() && s->value->get<bool>() ? "false" : "true");
    }
    setField();
}

void ContentPanel::setTriggerValue() {
    const auto s = selectedTriggerParam();
    if (!s || !m_view.editable) {
        return;
    }
    if (s->value != nullptr && m_value.value() == triggerParamText(*s->param, *s->value)) {
        m_formError.clear(); // 바꾼 것이 없다 (보이는 자릿수로 원래 값을 덮지 않는다)
        return;
    }
    auto v = parseTriggerParam(*s->param, m_value.value(), m_view.content);
    if (!v) {
        m_formError = std::format("{} — {}", s->param->key, v.error().message);
        return;
    }
    const std::string node = s->node;
    const std::string key(s->param->key);
    (void)editPrefab([&](ecs::Json& trigger) { return setTriggerParam(trigger, node, key, std::move(*v)); });
    loadValue();
}

void ContentPanel::unsetTriggerValue() {
    const auto s = selectedTriggerParam();
    if (!s || !m_view.editable || s->param->required || s->value == nullptr) {
        return;
    }
    const std::string node = s->node;
    const trigger::ParamSpec* param = s->param;
    (void)editPrefab([&](ecs::Json& trigger) -> Expected<void> {
        if (!unsetTriggerParam(trigger, node, *param)) {
            return makeError(ErrorCode::NotFound, std::format("{} 는 이미 쓰지 않는다", param->key));
        }
        return {};
    });
    loadValue();
}

void ContentPanel::removeComponent() {
    if (triggerMode()) {
        pickTriggerNodeToRemove();
        return;
    }
    const FormSection* s = selectedSection();
    if (s == nullptr || !m_view.editable) {
        return;
    }
    const std::string component = s->component;
    if (editPrefab([&](ecs::Json& prefab) -> Expected<void> {
            if (!removePrefabComponent(prefab, component)) {
                return makeError(ErrorCode::InvalidArgument, std::format("{} 은 뺄 수 없다", component));
            }
            return {};
        })) {
        selectRow(std::nullopt);
    }
}

void ContentPanel::addComponent() {
    if (triggerMode()) {
        pickTriggerNodeType();
        return;
    }
    const std::vector<std::string> m = addMatches();
    if (!formMode() || !m_view.editable || m.size() != 1) {
        return;
    }
    const std::string name = m.front();
    if (editPrefab([&](ecs::Json& prefab) -> Expected<void> {
            if (!addPrefabComponent(prefab, name, *m_view.catalog)) {
                return makeError(ErrorCode::InvalidArgument, std::format("{} 을 더할 수 없다", name));
            }
            return {};
        })) {
        m_addName.setValue({});
    }
}

void ContentPanel::pickTriggerNodeToRemove() {
    if (!m_view.editable) {
        return;
    }
    const ecs::Json t = ecs::Json::parse(m_text, nullptr, false);
    if (t.is_discarded() || !t.is_object() || !t.contains("nodes") || !t["nodes"].is_array()) {
        m_formError = "JSON 이 깨져 있다 — 편집기에서 고친 뒤 다시";
        return;
    }
    std::vector<PanelMenuItem>& m = m_ctx.menu;
    m.clear();
    for (const ecs::Json& n : t["nodes"]) {
        const std::string id = n.is_object() ? n.value("id", "") : std::string();
        m.push_back({describeTriggerNode(n), [this, id] {
                         if (!triggerMode()) {
                             return; // 메뉴를 연 뒤 항목이 바뀌었다
                         }
                         (void)editPrefab([&](ecs::Json& trigger) -> Expected<void> {
                             if (!removeTriggerNode(trigger, id)) {
                                 return makeError(ErrorCode::NotFound, std::format("노드 '{}' 가 없다", id));
                             }
                             return {};
                         });
                     },
                     !id.empty()});
    }
    if (m.empty()) {
        m.push_back({"노드가 없다", {}, false});
    }
    // 연결 (ADR-0277) — 메뉴를 연 뒤 글이 바뀌었으면 그 자리의 연결이 같을 때만 지운다
    if (t.contains("links") && t["links"].is_array() && !t["links"].empty()) {
        m.push_back({{}, {}, true, true});
        m.push_back({"— 연결 —", {}, false});
        for (usize k = 0; k < t["links"].size(); ++k) {
            std::string desc = describeTriggerLink(t["links"][k]);
            m.push_back({std::format("연결 지우기  {}", desc), [this, k, desc] {
                             if (!triggerMode()) {
                                 return;
                             }
                             (void)editPrefab([&](ecs::Json& trigger) -> Expected<void> {
                                 if (!trigger.contains("links") || !trigger["links"].is_array() || k >= trigger["links"].size() ||
                                     describeTriggerLink(trigger["links"][k]) != desc) {
                                     return makeError(ErrorCode::NotFound, "연결이 바뀌었다 — 메뉴를 다시 여십시오");
                                 }
                                 (void)removeTriggerLink(trigger, k);
                                 return {};
                             });
                         }});
        }
    }
}

void ContentPanel::pickTriggerNodeType() {
    if (!m_view.editable) {
        return;
    }
    // 두 단 (ADR-0277) — 범주 ▸ (그 범주의 종류는 다음 메뉴), 연결 더하기 ▸. 종류 전부를 한 메뉴에 두면 창보다 길다
    std::vector<PanelMenuItem>& m = m_ctx.menu;
    m.clear();
    std::optional<trigger::NodeCategory> category;
    for (const trigger::NodeTypeSpec& spec : trigger::nodeTypes()) { // 범주 순
        if (category == spec.category) {
            continue;
        }
        category = spec.category;
        const trigger::NodeCategory c = spec.category;
        m.push_back({std::format("{} 노드 ▸", triggerCategoryLabel(c)), [this, c] {
                         if (triggerMode()) {
                             pickTriggerNodeTypeIn(c); // 다음 메뉴 — 작업 공간의 다음 takeIntent 가 연다
                         }
                     }});
    }
    m.push_back({{}, {}, true, true});
    m.push_back({"연결 더하기 ▸  (시작 노드 → 끝 노드)", [this] {
                     if (triggerMode()) {
                         pickTriggerLinkFrom();
                     }
                 }});
}

void ContentPanel::pickTriggerNodeTypeIn(trigger::NodeCategory category) {
    std::vector<PanelMenuItem>& m = m_ctx.menu;
    m.clear();
    m.push_back({std::format("— {} —", triggerCategoryLabel(category)), {}, false});
    for (const trigger::NodeTypeSpec& spec : trigger::nodeTypes()) {
        if (spec.category != category) {
            continue;
        }
        const trigger::NodeTypeSpec* type = &spec; // 표는 정적 — 메뉴가 닫힐 때까지 산다
        m.push_back({std::format("{}  ({})", spec.label, spec.type), [this, type] {
                         if (!triggerMode()) {
                             return;
                         }
                         (void)editPrefab([&](ecs::Json& trigger) -> Expected<void> {
                             auto id = addTriggerNode(trigger, *type, m_view.content);
                             if (!id) {
                                 return makeError(id.error().code, id.error().message);
                             }
                             return {};
                         });
                     }});
    }
}

void ContentPanel::pickTriggerLinkFrom() {
    const ecs::Json& t = triggerJson();
    if (!t.is_object() || !t.contains("nodes") || !t["nodes"].is_array()) {
        m_formError = "JSON 이 깨져 있다 — 편집기에서 고친 뒤 다시";
        return;
    }
    std::vector<PanelMenuItem>& m = m_ctx.menu;
    m.clear();
    if (t["nodes"].size() < 2) {
        m.push_back({"노드가 둘 이상이어야 잇는다", {}, false});
        return;
    }
    m.push_back({"— 어디서 (시작 노드) —", {}, false});
    for (const ecs::Json& n : t["nodes"]) {
        const auto idIt = n.is_object() ? n.find("id") : n.end();
        const std::string id = idIt != n.end() && idIt->is_string() ? idIt->get<std::string>() : std::string();
        m.push_back({describeTriggerNode(n), [this, id] {
                         if (triggerMode()) {
                             pickTriggerLinkTo(id);
                         }
                     },
                     !id.empty()});
    }
}

void ContentPanel::pickTriggerLinkTo(const std::string& from) {
    const ecs::Json& t = triggerJson();
    if (!t.is_object() || !t.contains("nodes") || !t["nodes"].is_array()) {
        m_formError = "JSON 이 깨져 있다 — 편집기에서 고친 뒤 다시";
        return;
    }
    bool condition = false; // 조건 노드면 else 갈래도
    for (const ecs::Json& n : t["nodes"]) {
        if (n.is_object() && n.contains("id") && n["id"] == from && n.contains("type") && n["type"].is_string()) {
            const trigger::NodeTypeSpec* spec = trigger::findNodeType(n["type"].get<std::string>());
            condition = spec != nullptr && spec->category == trigger::NodeCategory::Condition;
        }
    }
    std::vector<PanelMenuItem>& m = m_ctx.menu;
    m.clear();
    m.push_back({std::format("— {} 에서 어디로 —", from), {}, false});
    const auto link = [this, from](const std::string& to, bool otherwise) {
        return [this, from, to, otherwise] {
            if (!triggerMode()) {
                return;
            }
            (void)editPrefab([&](ecs::Json& trigger) { return addTriggerLink(trigger, from, to, otherwise); });
        };
    };
    for (const ecs::Json& n : t["nodes"]) {
        const auto idIt = n.is_object() ? n.find("id") : n.end();
        const std::string id = idIt != n.end() && idIt->is_string() ? idIt->get<std::string>() : std::string();
        if (id.empty() || id == from) {
            continue;
        }
        m.push_back({std::format("→ {}", describeTriggerNode(n)), link(id, false)});
        if (condition) {
            m.push_back({std::format("→ {}  (else — 거짓일 때)", describeTriggerNode(n)), link(id, true)});
        }
    }
}

void ContentPanel::syncCode() {
    const bool shown = codeMode();
    if (shown != m_codeShown) {
        m_codeShown = shown;
        (void)m_host->input().setFocusable(m_codeNode, shown); // 숨은 칸은 Tab 순회에서 빠진다
        if (!shown) {
            if (const auto f = m_host->input().focus(); f && *f == m_codeNode) {
                (void)m_host->input().setFocus(m_rowsNode);
            }
        }
    }
    if (!shown) {
        if (m_assist.completionOpen()) {
            m_assist.closeCompletion();
            updatePopup();
        }
        return;
    }
    const SyntaxLanguage language = m_kind == content::ContentKind::Script ? SyntaxLanguage::GenesyraScript : SyntaxLanguage::Json;
    m_syntax.setLanguage(language);
    if (CodeEditing editing = codeEditingFor(language); editing != m_code.editing()) { // 바뀔 때만 (자동으로 닫은 짝의 기억을 지키게)
        m_code.setEditing(std::move(editing));
    }
    m_code.setReadOnly(!m_view.editable);
    const std::string assistFor = std::format("{}:{}", static_cast<int>(m_kind), m_selected);
    if (m_text != m_codeSynced || assistFor != m_assistFor) { // 바깥에서 바뀌었다 (불러오기 · 받아들여짐 · 버리기 · 다른 항목)
        if (m_text != m_codeSynced) {
            m_code.setText(m_text);
            m_codeSynced = m_text;
        }
        m_assistFor = assistFor;
        m_assist.reset(); // 진단을 지우고 곧 다시 (ImGui 편집기와 같다) — 완성 · hover 기억도 지운다
        m_completionWanted = false;
        m_hoverWanted.reset();
        m_hoverAt.reset();
        closeSignature();
        m_navWanted.reset();
        m_fixes.clear();
        if (m_kind != content::ContentKind::Script) {
            m_references.clear(); // 참조 목록은 다른 스크립트로 옮겨 가도 남긴다 (누르면 그 파일로) — 종류가 바뀌면 지운다
        }
        m_code.setMarks({});
        updatePopup();
        if (m_pendingCaret) { // F12 · 참조로 다른 스크립트를 열었다 — 그 자리로
            m_code.buffer().moveTo(markPos(*m_pendingCaret), false);
            m_code.revealCaret();
            (void)m_host->input().setFocus(m_codeNode);
            m_pendingCaret.reset();
        }
        if (m_pendingLine) { // 디버거의 [편집기에서 보기]
            m_code.buffer().moveTo({*m_pendingLine, 0}, false);
            m_code.revealCaret();
            (void)m_host->input().setFocus(m_codeNode);
            m_pendingLine.reset();
        }
    }
    // 디버거 (ADR-0211) — 이 스크립트의 중단점 · 멈춘 줄 (서비스의 줄은 1 부터)
    std::vector<usize> bps;
    std::optional<usize> paused;
    if (m_debugger != nullptr && m_kind == content::ContentKind::Script) {
        if (const auto path = content::scriptOverlayPath(m_selected)) {
            for (const u32 l : m_debugger->breakpointLines(path->pack, path->rel)) {
                if (l > 0) {
                    bps.push_back(l - 1);
                }
            }
            if (const auto at = m_debugger->pausedAt(); at && at->pack == path->pack && at->file == path->rel && at->line > 0) {
                paused = at->line - 1;
            }
        }
    }
    m_code.setBreakpoints(std::move(bps));
    m_code.setCurrentLine(paused);
    // 완성이 열린 동안 — 편집기가 포커스를 잃으면 닫고, 아니면 글 · 커서로 다시 거른다 (ImGui 편집기와 같다)
    if (m_assist.completionOpen()) {
        const auto focus = m_host->input().focus();
        if (!scriptEditing() || !focus || *focus != m_codeNode) {
            m_assist.closeCompletion();
        } else if (m_assist.refreshCompletion(m_text, caretOffset())) {
            m_completionWanted = true; // 접두가 처음보다 짧다 — 다시 묻는다
        }
        updatePopup();
    }
    updateTip();
}

void ContentPanel::closeSignature() {
    m_signatureParen.reset();
    m_signatureInfo.reset();
    if (m_hoverForSignature) {
        m_hoverWanted.reset();
        m_hoverForSignature = false;
    }
}

void ContentPanel::updateTip() {
    using Tone = CodeTip::Line::Tone;
    const auto focus = m_host->input().focus();
    const bool focused = focus && *focus == m_codeNode;
    // 서명 — 캐럿이 같은 줄 · '(' 뒤에 있는 동안 (편집기가 포커스를 잃으면 닫는다)
    if (m_signatureParen) {
        const CodePos caret = m_code.buffer().selection().caret;
        if (!scriptEditing() || !focused || caret.line != m_signatureLine || caretOffset() <= *m_signatureParen) {
            closeSignature();
        }
    }
    if (m_signatureParen && m_signatureInfo) {
        CodeTip tip;
        tip.anchor = markPos(*m_signatureParen);
        tip.above = true;
        tip.lines.push_back({m_signatureInfo->title, Tone::Text});
        if (!m_signatureInfo->doc.empty()) {
            tip.lines.push_back({m_signatureInfo->doc, Tone::Muted});
        }
        m_code.setTip(std::move(tip));
        return;
    }
    // hover — 글 위에 멈춘 마우스 (완성 목록이 열린 동안은 없다)
    const std::optional<CodePos> at = m_code.hoverPos();
    if (!scriptEditing() || !at || m_assist.completionOpen()) {
        m_hoverAt.reset();
        m_code.setTip(std::nullopt);
        return;
    }
    if (at != m_hoverAt) {
        m_hoverAt = at;
        m_hoverSince = m_now;
        m_code.setTip(std::nullopt);
        return;
    }
    if (m_now - m_hoverSince < kHoverDelay) {
        return;
    }
    const usize offset = offsetOf(*at);
    const ScriptMark* mark = m_assist.marksStale() ? nullptr : m_assist.markAt(offset);
    const std::optional<script::HoverInfo>* info = m_assist.cachedHover(offset);
    if (info == nullptr && !m_hoverWanted) {
        m_hoverWanted = offset; // 앱에 묻는다 — 답이 오면 다음 frame 에
        m_hoverForSignature = false;
    }
    CodeTip tip;
    tip.anchor = *at;
    if (mark != nullptr) {
        std::string_view t = mark->text;
        while (!t.empty()) {
            const usize nl = t.find('\n');
            tip.lines.push_back({std::string(t.substr(0, nl)), mark->error ? Tone::Error : Tone::Warning});
            t = nl == std::string_view::npos ? std::string_view() : t.substr(nl + 1);
        }
    }
    if (info != nullptr && info->has_value()) {
        tip.lines.push_back({(*info)->title, Tone::Text});
        if (!(*info)->doc.empty()) {
            tip.lines.push_back({(*info)->doc, Tone::Muted});
        }
    }
    if (tip.lines.empty()) {
        m_code.setTip(std::nullopt);
    } else {
        m_code.setTip(std::move(tip));
    }
}

std::optional<ScriptNavRequest> ContentPanel::scriptNavDue() {
    if (!m_navWanted) {
        return std::nullopt;
    }
    std::optional<ScriptNavRequest> r = std::move(m_navWanted);
    m_navWanted.reset();
    if (!scriptEditing() || m_text != m_codeSynced) {
        return std::nullopt;
    }
    return r;
}

void ContentPanel::navigateTo(const std::string& id, usize offset) {
    if (id == m_selected && scriptEditing()) {
        m_code.buffer().moveTo(markPos(offset), false);
        m_code.revealCaret();
        (void)m_host->input().setFocus(m_codeNode);
        return;
    }
    const std::string target = id; // stashDraft 가 목록을 다시 만든다 — id 가 그 글을 빌렸을 수 있다
    stashDraft();               // 고친 글은 남긴다 (ADR-0208 — 다시 열면 그 글)
    m_selected = target;
    m_isNew = false;
    m_needLoad = true; // 다음 보기에서 그 글 → syncCode 가 m_pendingCaret 로
    m_pendingFrom.reset();
    m_text.clear();
    m_loaded.clear();
    m_issues.clear();
    m_formError.clear();
    m_pendingCaret = offset;
}

void ContentPanel::setDebugger(services::ScriptDebugService* debugger) {
    m_debugger = debugger;
    if (debugger == nullptr) {
        m_code.setBreakpointToggle({});
        return;
    }
    m_code.setBreakpointToggle([this](usize line) {
        if (m_kind != content::ContentKind::Script) {
            return;
        }
        if (const auto path = content::scriptOverlayPath(m_selected)) {
            (void)m_debugger->toggleBreakpoint(path->pack, path->rel, static_cast<u32>(line + 1));
        }
    });
}

void ContentPanel::showScriptLine(const std::string& id, u32 line) {
    const usize at = line > 0 ? line - 1 : 0;
    if (m_kind == content::ContentKind::Script && id == m_selected && scriptEditing()) {
        m_code.buffer().moveTo({at, 0}, false);
        m_code.revealCaret();
        (void)m_host->input().setFocus(m_codeNode);
        return;
    }
    selectKind(content::ContentKind::Script); // 스크립트 종류가 아니면 (고친 스크립트는 drafts 에)
    stashDraft();
    m_selected = id;
    m_isNew = false;
    m_needLoad = true;
    m_pendingFrom.reset();
    m_text.clear();
    m_loaded.clear();
    m_issues.clear();
    m_formError.clear();
    m_pendingLine = at;
}

void ContentPanel::openScriptText(std::string id, std::string text) {
    selectKind(content::ContentKind::Script);
    stashDraft();
    openItem(std::move(id), std::move(text), true);
}

void ContentPanel::stashDraft() {
    if (m_kind != content::ContentKind::Script || m_selected.empty() || m_isNew || m_needLoad) {
        return;
    }
    if (m_text != m_loaded) {
        m_drafts[m_selected] = m_text;
    } else {
        m_drafts.erase(m_selected);
    }
    rebuildItems();
}

void ContentPanel::formatScript() {
    if (!scriptEditing()) {
        return;
    }
    if (!m_view.editable || m_code.readOnly()) {
        m_formError = "서식 맞추기 — 보기만 하는 스크립트다";
        return;
    }
    // IDE 와 같은 서식기 (script/tools — ADR-0234 · 0268). 바뀐 줄 구역만 한 되돌리기 단계 → Changed 가 m_text · 진단을 따라간다
    auto formatted = script::formatSource(m_text, m_selected);
    if (!formatted) {
        m_formError = "서식을 맞추지 못했다 — " + formatted.error().message;
        return;
    }
    const bool changed = m_code.assignText(*formatted); // Changed 가 메시지를 지우므로 그 뒤에 적는다
    m_formError = changed ? "서식을 맞췄다 (Ctrl+Z 로 되돌린다)" : "서식이 이미 맞다";
}

void ContentPanel::startRename() {
    if (!scriptEditing() || !m_view.editable) {
        return;
    }
    // 캐럿 둘레의 이름 (완성과 같은 이름 글자 — ASCII 이름 · '$' · 비 ASCII 바이트)
    const auto nameChar = [](char c) {
        return static_cast<unsigned char>(c) >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
               c == '_' || c == '$';
    };
    const usize caret = caretOffset();
    usize b = caret;
    while (b > 0 && nameChar(m_text[b - 1])) {
        --b;
    }
    usize e = caret;
    while (e < m_text.size() && nameChar(m_text[e])) {
        ++e;
    }
    if (b == e) {
        m_formError = "F2 — 이름 위에서 (바꿀 이름에 캐럿을 두십시오)";
        return;
    }
    m_renameOffset = caret;
    const std::string old = m_text.substr(b, e - b);
    m_code.openInput(markPos(b), old, "새 이름 — Enter 바꾸기 · Esc 그만", [this, old](std::optional<std::string> name) {
        if (name && !name->empty() && *name != old) {
            m_navWanted = ScriptNavRequest{ScriptNavRequest::Kind::Rename, m_selected, m_text, m_renameOffset, *name};
        }
    });
}

void ContentPanel::applyRename(const std::string& newName, std::vector<script::FileEdit> here,
                               std::map<std::string, std::string, std::less<>> others) {
    usize hereCount = 0;
    if (!here.empty() && scriptEditing()) {
        // 이 파일 — 걸친 구역 하나를 바꾼 글로 (한 되돌리기 단계). 캐럿은 바꾼 이름 자리로 옮겨 간다
        std::ranges::sort(here, [](const script::FileEdit& a, const script::FileEdit& b) { return a.begin < b.begin; });
        const usize rb = here.front().begin;
        usize re = rb;
        for (const script::FileEdit& e : here) {
            re = std::max(re, e.end);
        }
        if (re <= m_text.size()) {
            std::string region = m_text.substr(rb, re - rb);
            for (auto it = here.rbegin(); it != here.rend(); ++it) {
                region.replace(it->begin - rb, it->end - it->begin, it->text);
            }
            // 캐럿 — 앞 편집만큼 밀리고, 바꾼 이름 안이면 새 이름 안의 같은 자리 (넘치면 끝)
            const usize c = m_renameOffset;
            i64 delta = 0;
            std::optional<usize> inside;
            for (const script::FileEdit& e : here) {
                if (e.begin <= c && c <= e.end) {
                    inside = static_cast<usize>(static_cast<i64>(e.begin) + delta) + std::min(c - e.begin, e.text.size());
                    break;
                }
                if (e.end > c) {
                    break;
                }
                delta += static_cast<i64>(e.text.size()) - static_cast<i64>(e.end - e.begin);
            }
            const usize caret = inside ? *inside : static_cast<usize>(static_cast<i64>(c) + delta);
            m_code.replace(markPos(rb), markPos(re), region); // 편집기 글 → m_text (Changed)
            m_code.buffer().moveTo(markPos(caret), false);
            m_code.revealCaret();
            hereCount = here.size();
        }
    }
    for (auto& [id, text] : others) {
        m_drafts[id] = std::move(text);
    }
    rebuildItems();
    m_issues.push_back({false, std::format("'{}' 로 바꿨다 — 이 파일 {} 곳{}", newName, hereCount,
                                           others.empty() ? std::string()
                                                          : std::format(" · 다른 파일 {} 개 (✎ — 열어 [적용])", others.size()))});
}

void ContentPanel::setReferences(std::string of, std::vector<ScriptReference> refs) {
    m_referencesOf = std::move(of);
    m_references = std::move(refs);
    m_revealRefs = true;
    m_refsHeader = std::format("참조 '{}' — {} 곳 (누르면 그 자리로)", m_referencesOf, m_references.size());
    if (m_references.empty()) {
        m_formError = "참조 — 커서가 이름 위가 아니거나 찾지 못했다";
    }
}

void ContentPanel::setSearchResults(std::string query, std::vector<ScriptReference> hits, bool capped) {
    std::vector<std::string_view> files;
    for (const ScriptReference& h : hits) {
        if (std::ranges::find(files, std::string_view(h.path)) == files.end()) {
            files.push_back(h.path);
        }
    }
    m_refsHeader = std::format("찾기 '{}' — {} 곳{} · 파일 {} 개 (누르면 그 자리로)", query, hits.size(), capped ? " (처음 것만)" : "", files.size());
    m_referencesOf = std::move(query);
    m_references = std::move(hits);
    m_revealRefs = true;
    if (m_references.empty()) {
        m_formError = std::format("찾기 — '{}' 는 작업 공간 (이 팩 · 의존 팩의 스크립트) 에 없다", m_referencesOf);
    }
}

void ContentPanel::startSearch() {
    if (!scriptEditing()) {
        return;
    }
    // 처음 글 — 고른 한 줄 글, 없으면 캐럿의 이름
    std::string initial;
    const CodeSelection s = m_code.buffer().selection();
    if (!s.empty() && s.begin().line == s.end().line) {
        initial = m_code.buffer().selectedText();
    } else {
        const auto nameChar = [](char c) {
            return static_cast<unsigned char>(c) >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                   c == '_' || c == '$';
        };
        const usize caret = caretOffset();
        usize b = caret;
        while (b > 0 && nameChar(m_text[b - 1])) {
            --b;
        }
        usize e = caret;
        while (e < m_text.size() && nameChar(m_text[e])) {
            ++e;
        }
        initial = m_text.substr(b, e - b);
    }
    m_code.openInput(m_code.buffer().selection().caret, initial, "모든 스크립트에서 찾기 (이 팩 · 의존 팩) — Enter · Esc",
                     [this](std::optional<std::string> q) {
                         if (q && !q->empty()) {
                             m_navWanted = ScriptNavRequest{ScriptNavRequest::Kind::Search, m_selected, m_text, caretOffset(), *q};
                         }
                     });
}

void ContentPanel::setQuickFixes(std::vector<script::QuickFix> fixes) {
    m_fixes = std::move(fixes);
    m_fixSelected = 0;
    if (m_fixes.empty()) {
        m_formError = "빠른 수정 — 이 자리에는 없다";
        return;
    }
    m_assist.closeCompletion();
    m_popupMode = PopupMode::QuickFix;
    updatePopup();
}

void ContentPanel::setNavMessage(std::string message) {
    m_formError = std::move(message);
}

void ContentPanel::applyQuickFix(usize index) {
    if (index >= m_fixes.size()) {
        return;
    }
    // 이 파일의 편집만 (앱이 거른다) — 뒤에서부터 넣어 앞 자리가 그대로이게
    std::vector<script::FileEdit> edits = m_fixes[index].edits;
    std::ranges::sort(edits, [](const script::FileEdit& a, const script::FileEdit& b) { return a.begin > b.begin; });
    m_fixes.clear();
    m_popupMode = PopupMode::None;
    m_code.setPopup(std::nullopt);
    for (const script::FileEdit& e : edits) {
        if (e.begin <= e.end && e.end <= m_text.size()) {
            m_code.replace(markPos(e.begin), markPos(e.end), e.text);
        }
    }
}

std::optional<ScriptHoverRequest> ContentPanel::scriptHoverDue() {
    if (!m_hoverWanted || !scriptEditing() || m_text != m_codeSynced) {
        return std::nullopt;
    }
    if (m_hoverForSignature && m_signatureParen) {
        // 치는 중인 호출은 아직 닫히지 않았다 — 캐럿에 ')' 를 넣은 글로 묻는다 (편집기 글은 그대로, 물은 자리는 '(' 앞이라 같다).
        // 자동으로 닫은 ')' 가 이미 캐럿 뒤에 있으면 (ADR-0233) 넣지 않는다 — IDE 의 ScriptCodeAssist 와 같다
        std::string text = m_text;
        if (const usize c = std::min(caretOffset(), text.size()); c >= text.size() || text[c] != ')') {
            text.insert(c, ")");
        }
        return ScriptHoverRequest{m_selected, std::move(text), *m_hoverWanted};
    }
    return ScriptHoverRequest{m_selected, m_text, *m_hoverWanted};
}

void ContentPanel::setScriptHover(usize offset, std::optional<script::HoverInfo> info) {
    if (!m_hoverWanted || *m_hoverWanted != offset) {
        return; // 그사이 다른 것을 묻게 됐다
    }
    m_hoverWanted.reset();
    if (m_hoverForSignature) {
        m_hoverForSignature = false;
        if (!info) {
            closeSignature(); // 이름이 아니다 — 서명 없음
        } else {
            m_signatureInfo = std::move(info);
        }
        return;
    }
    m_assist.storeHover(offset, std::move(info));
}

usize ContentPanel::offsetOf(CodePos pos) const {
    usize start = 0;
    for (usize line = 0; line < pos.line; ++line) {
        const usize nl = m_text.find('\n', start);
        if (nl == std::string::npos) {
            return m_text.size();
        }
        start = nl + 1;
    }
    usize end = m_text.find('\n', start);
    end = end == std::string::npos ? m_text.size() : end;
    if (end > start && m_text[end - 1] == '\r') {
        --end; // 편집기 줄에는 CR 이 없다
    }
    return std::min(start + pos.byte, end);
}

void ContentPanel::updatePopup() {
    if (m_popupMode == PopupMode::QuickFix) {
        if (m_fixes.empty()) {
            m_popupMode = PopupMode::None;
        } else {
            CodePopup p; // 빠른 수정 — 캐럿 자리에
            p.anchor = m_code.buffer().selection().caret;
            for (const script::QuickFix& f : m_fixes) {
                p.labels.push_back(f.title);
                p.details.emplace_back();
            }
            p.selected = std::min(m_fixSelected, m_fixes.size() - 1);
            m_code.setPopup(std::move(p));
            return;
        }
    }
    if (!m_assist.completionOpen() || m_assist.completionItems().empty()) {
        m_popupMode = PopupMode::None;
        m_code.setPopup(std::nullopt);
        return;
    }
    m_popupMode = PopupMode::Completion;
    CodePopup p;
    p.anchor = markPos(m_assist.completionAnchor());
    for (const script::CompletionItem& c : m_assist.completionItems()) {
        p.labels.push_back(c.label);
        p.details.push_back(c.detail);
    }
    p.selected = m_assist.selected();
    m_code.setPopup(std::move(p));
}

std::optional<ScriptCompletionRequest> ContentPanel::scriptCompletionDue() {
    if (!m_completionWanted) {
        return std::nullopt;
    }
    m_completionWanted = false;
    if (!scriptEditing() || m_text != m_codeSynced || !m_view.editable) {
        return std::nullopt;
    }
    return ScriptCompletionRequest{m_selected, m_text};
}

void ContentPanel::openScriptCompletion(const ScriptWorkspace& ws) {
    if (!scriptEditing()) {
        return;
    }
    m_assist.openCompletion(ws, caretOffset());
    updatePopup();
}

void ContentPanel::acceptCompletion() {
    if (const std::optional<TextReplace> r = m_assist.acceptCompletion(m_text, caretOffset())) {
        m_code.replace(markPos(r->begin), markPos(r->end), r->text); // 편집기 글 → m_text (Changed)
    }
    updatePopup();
}

bool ContentPanel::completionKeys(const gui::KeyEvent& k) {
    if (m_popupMode == PopupMode::QuickFix && k.chord.modifiers == gui::KeyModifiers::none) {
        switch (k.chord.key) {
        case gui::up_key:
        case gui::down_key: // 끝에서 돌아간다 (완성과 같다)
            m_fixSelected = (m_fixSelected + (k.chord.key == gui::up_key ? m_fixes.size() - 1 : 1)) % m_fixes.size();
            updatePopup();
            return true;
        case gui::enter_key:
        case 0x09:
            applyQuickFix(m_fixSelected);
            return true;
        case gui::escape_key:
            m_fixes.clear();
            updatePopup();
            return true;
        default:
            m_fixes.clear(); // 다른 키 — 목록을 닫고 편집기로
            updatePopup();
            return false;
        }
    }
    if (!m_assist.completionOpen() || k.chord.modifiers != gui::KeyModifiers::none) {
        return false;
    }
    switch (k.chord.key) {
    case gui::up_key:
    case gui::down_key:
        m_assist.moveSelection(k.chord.key == gui::up_key ? -1 : 1);
        updatePopup();
        return true;
    case gui::enter_key:
    case 0x09: // Tab
        acceptCompletion();
        return true;
    case gui::escape_key:
        m_assist.closeCompletion();
        updatePopup();
        return true;
    default:
        return false; // 글자 · 지우기는 편집기로 — 고친 뒤 다시 거른다
    }
}

bool ContentPanel::scriptEditing() const {
    return m_codeShown && m_kind == content::ContentKind::Script && m_view.kind == m_kind && m_view.selected == m_selected;
}

std::optional<ScriptAnalysisRequest> ContentPanel::scriptAnalysisDue(f64 now) {
    m_now = now;
    if (!scriptEditing() || m_text != m_codeSynced || !m_assist.analysisDue(now)) {
        return std::nullopt;
    }
    return ScriptAnalysisRequest{m_assist.version(), m_selected, m_text};
}

void ContentPanel::setScriptMarks(u64 version, std::vector<ScriptMark> marks) {
    if (m_assist.analyzed(version, std::move(marks))) {
        showMarks();
    }
}

CodePos ContentPanel::markPos(usize offset) const {
    // 진단 자리는 m_text 의 바이트 — 편집기 줄은 "\n" 으로 나뉘고 줄 끝 CR 은 없다 (CR 을 가리키면 줄 끝으로 — clamp)
    offset = std::min(offset, m_text.size());
    usize line = 0;
    usize start = 0;
    for (usize i = 0; i < offset; ++i) {
        if (m_text[i] == '\n') {
            ++line;
            start = i + 1;
        }
    }
    return m_code.buffer().clamp({line, offset - start});
}

void ContentPanel::showMarks() {
    std::vector<CodeMark> out;
    for (const ScriptMark& m : m_assist.marks()) {
        out.push_back({m.error ? CodeMark::Kind::Error : CodeMark::Kind::Warning, markPos(m.begin), markPos(m.end)});
    }
    m_code.setMarks(std::move(out));
}

u32 ContentPanel::caretColumn() const {
    const CodePos c = m_code.buffer().selection().caret;
    const std::string_view line = m_code.buffer().line(c.line);
    u32 column = 1;
    for (usize i = 0; i < c.byte && i < line.size(); ++i) {
        if ((static_cast<unsigned char>(line[i]) & 0xC0) != 0x80) { // UTF-8 이어지는 바이트가 아니면 새 글자
            ++column;
        }
    }
    return column;
}

void ContentPanel::emitContent(WorkspaceIntent::Kind kind) {
    WorkspaceIntent i = WorkspaceIntent::of(kind, kind == WorkspaceIntent::Kind::ContentNew ? m_newId.value() : m_selected,
                                            static_cast<int>(m_kind));
    i.text = m_text;
    const bool matches = m_view.kind == m_kind && m_view.selected == m_selected;
    m_sendFrom = matches ? m_view.current.value_or(std::string()) : std::string();
    m_ctx.intent = std::move(i);
}

gui::EventReply ContentPanel::issueEvent(const gui::RoutedEvent& ev) {
    const auto* p = std::get_if<gui::PointerEvent>(&ev.input);
    if (ev.phase != gui::EventPhase::target || p == nullptr || p->action != gui::PointerAction::down ||
        p->button != gui::PointerButton::primary) {
        return {};
    }
    const auto row = m_issueList.hitTest({p->x - m_issueBounds.x, p->y - m_issueBounds.y});
    if (!row || row->key >= m_issueRefs.size()) {
        return {true, true};
    }
    const IssueRef& ref = m_issueRefs[static_cast<usize>(row->key)];
    if (ref.reference && *ref.reference < m_references.size()) {
        const ScriptReference r = m_references[*ref.reference]; // 복사 — navigateTo 가 목록을 건드릴 수 있다
        navigateTo(r.id, r.offset);
        return {true, true};
    }
    if (ref.mark && *ref.mark < m_assist.marks().size() && m_codeShown && !m_assist.marksStale()) {
        // 그 진단 자리로 — 편집기 밑줄의 시작에 캐럿 · 포커스 (ImGui 창의 "누르면 그 자리로")
        m_code.buffer().moveTo(markPos(m_assist.marks()[*ref.mark].begin), false);
        m_code.revealCaret();
        (void)m_host->input().setFocus(m_codeNode);
    }
    return {true, true};
}

gui::EventReply ContentPanel::itemEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    if (const auto* p = std::get_if<gui::PointerEvent>(&ev.input)) {
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::primary) {
            (void)m_host->input().setFocus(m_itemsNode);
            if (const auto row = m_itemList.hitTest({p->x - m_itemBounds.x, p->y - m_itemBounds.y})) {
                selectItem(static_cast<usize>(row->key));
            }
            return {true, true};
        }
        return {};
    }
    const bool up = kit::keyDown(ev, gui::up_key), down = kit::keyDown(ev, gui::down_key);
    if ((up || down) && !m_items.empty()) {
        std::optional<usize> at;
        for (usize i = 0; i < m_items.size(); ++i) {
            if (!m_items[i].header && m_items[i].text == m_selected) {
                at = i;
            }
        }
        if (down) {
            for (usize i = at ? *at + 1 : 0; i < m_items.size(); ++i) {
                if (!m_items[i].header) {
                    selectItem(i);
                    break;
                }
            }
        } else {
            for (usize i = at ? *at : m_items.size(); i-- > 0;) {
                if (!m_items[i].header) {
                    selectItem(i);
                    break;
                }
            }
        }
        return {true, true};
    }
    return {};
}

gui::EventReply ContentPanel::rowEvent(const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    const auto toggleHeader = [this](usize row) {
        const Row& r = m_rows[row];
        const auto at = std::ranges::find(m_collapsed, r.component);
        if (at != m_collapsed.end()) {
            m_collapsed.erase(at);
        } else {
            m_collapsed.push_back(r.component);
        }
    };
    if (const auto* p = std::get_if<gui::PointerEvent>(&ev.input)) {
        if (p->action == gui::PointerAction::down && p->button == gui::PointerButton::primary) {
            (void)m_host->input().setFocus(m_rowsNode);
            if (const auto row = m_rowList.hitTest({p->x - m_rowBounds.x, p->y - m_rowBounds.y})) {
                const usize at = static_cast<usize>(row->key);
                selectRow(at);
                if (m_rows[at].kind == Row::Kind::Header) { // 머리 = 접기 · 펴기
                    toggleHeader(at);
                }
            }
            return {true, true};
        }
        return {};
    }
    if (m_rows.empty()) {
        return {};
    }
    const bool up = kit::keyDown(ev, gui::up_key), down = kit::keyDown(ev, gui::down_key);
    if (up || down) {
        usize at = m_selRow.value_or(up ? m_rows.size() : static_cast<usize>(-1));
        at = up ? (at == 0 ? 0 : at - 1) : std::min(at + 1, m_rows.size() - 1);
        selectRow(at);
        return {true, true};
    }
    if (m_selRow && (kit::keyDown(ev, gui::enter_key) || kit::keyDown(ev, gui::space_key))) {
        const bool space = kit::keyDown(ev, gui::space_key);
        const Row& r = m_rows[*m_selRow];
        if (r.kind == Row::Kind::Header) {
            toggleHeader(*m_selRow);
        } else if (selectedBool()) {
            toggleBool();
        } else if (!space && r.kind == Row::Kind::Field && r.editable) {
            m_value.focusAll();
        }
        return {true, true};
    }
    return {};
}

std::optional<gui::LayoutRect> ContentPanel::itemBounds(usize item) const {
    return boundsOf(m_itemList, m_itemKeys, item);
}

std::optional<gui::LayoutRect> ContentPanel::rowBounds(usize row) const {
    return boundsOf(m_rowList, m_rowKeys, row);
}

std::optional<gui::LayoutRect> ContentPanel::issueBounds(usize line) const {
    return boundsOf(m_issueList, m_issueKeys, line);
}

// ---- 화면 ----

Expected<void> ContentPanel::mount(uihost::UiHost& host) {
    m_host = &host;
    // (종류: 1 뿌리 · 2 글 · 3 줄 · 4 단추 · 5 목록 · 6 글 칸 · 7 세로 칸) — 부모 우선
    std::vector<gui::ComponentSpec> specs;
    const auto add = [&specs](std::optional<usize> parent, gui::ComponentType kind, gui::ComponentKey order) {
        specs.push_back({parent, kind, order, true});
        return specs.size() - 1;
    };
    const usize root = add(std::nullopt, 1, 0);
    const usize bar = add(root, 3, 1);
    std::array<usize, kKinds> kinds{};
    for (usize i = 0; i < kKinds; ++i) {
        kinds[i] = add(bar, 4, static_cast<u32>(i + 1));
    }
    const usize overlay = add(bar, 2, 6);
    const usize body = add(root, 3, 2);
    const usize left = add(body, 7, 1);
    const usize filter = add(left, 6, 1);
    const usize items = add(left, 5, 2);
    const usize newRow = add(left, 3, 3);
    const usize newId = add(newRow, 6, 1);
    const usize newBtn = add(newRow, 4, 2);
    const usize right = add(body, 7, 2);
    const usize title = add(right, 2, 1);
    const usize rows = add(right, 5, 2);
    const usize code = add(right, 8, 3);
    const usize label = add(right, 2, 4);
    const usize editRow = add(right, 3, 5);
    const usize value = add(editRow, 6, 1);
    const usize setBtn = add(editRow, 4, 2);
    const usize resetBtn = add(editRow, 4, 3);
    const usize compRow = add(right, 3, 6);
    const usize removeBtn = add(compRow, 4, 1);
    const usize addName = add(compRow, 6, 2);
    const usize addBtn = add(compRow, 4, 3);
    const usize actionRow = add(right, 3, 7);
    const usize check = add(actionRow, 4, 1);
    const usize apply = add(actionRow, 4, 2);
    const usize discard = add(actionRow, 4, 3);
    const usize revert = add(actionRow, 4, 4);
    const usize issues = add(right, 5, 8);
    auto h = kit::commitTree(host, specs);
    if (!h) {
        return std::unexpected(h.error());
    }
    const auto& H = *h;
    m_root = H[root];
    m_kindBar = H[bar];
    for (usize i = 0; i < kKinds; ++i) {
        m_kindNodes[i] = H[kinds[i]];
        const content::ContentKind k = kKindOrder[i];
        m_kindButtons[i] = kit::bindButton(host, m_kindNodes[i], [this, k] {
            if (m_view.available) {
                selectKind(k);
            }
        });
    }
    m_overlayNode = H[overlay];
    m_body = H[body];
    m_left = H[left];
    m_itemsNode = H[items];
    m_newRow = H[newRow];
    m_newNode = H[newBtn];
    m_right = H[right];
    m_titleNode = H[title];
    m_rowsNode = H[rows];
    m_codeNode = H[code];
    m_label = H[label];
    m_editRow = H[editRow];
    m_setNode = H[setBtn];
    m_resetNode = H[resetBtn];
    m_compRow = H[compRow];
    m_removeNode = H[removeBtn];
    m_addNode = H[addBtn];
    m_actionRow = H[actionRow];
    m_checkNode = H[check];
    m_applyNode = H[apply];
    m_discardNode = H[discard];
    m_revertNode = H[revert];
    m_issuesNode = H[issues];
    const auto enterKey = [](const gui::KeyEvent& k) {
        return k.action == gui::KeyAction::down && k.chord.key == gui::enter_key && k.chord.modifiers == gui::KeyModifiers::none;
    };
    if (auto r = m_filter.mount(host, H[filter]); !r) {
        return r;
    }
    if (auto r = m_code.mount(host, m_codeNode, [this] {
            m_text = m_code.text(); // 고친 글이 곧 보낼 글 (검사 · 적용)
            m_codeSynced = m_text;
            m_formError.clear();
            if (m_kind == content::ContentKind::Script) {
                m_assist.edited(m_now); // 입력이 멈추면 다시 검사 (밑줄은 그때까지 옛 자리)
                if (m_popupMode == PopupMode::QuickFix) {
                    m_fixes.clear(); // 고쳤다 — 빠른 수정 자리가 어긋난다
                }
                // 한 묶음으로 온 글자 (붙여 친 IME · 빠른 입력) 는 마지막 글자로 본다
                const char last = m_code.lastTyped().empty() ? '\0' : m_code.lastTyped().back();
                if (last == '(') {
                    // 서명 — '(' 바로 앞이 이름이면 그 이름의 hover (같은 언어 서비스) 를 그 줄 위에
                    const usize paren = caretOffset() - 1;
                    const auto nameChar = [](char c) {
                        return static_cast<unsigned char>(c) >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                               (c >= '0' && c <= '9') || c == '_' || c == '$';
                    };
                    closeSignature();
                    if (paren > 0 && paren < m_text.size() && nameChar(m_text[paren - 1])) {
                        m_signatureParen = paren;
                        m_signatureLine = m_code.buffer().selection().caret.line;
                        m_hoverWanted = paren - 1;
                        m_hoverForSignature = true;
                    }
                } else if (last == ')') {
                    closeSignature();
                }
                if (last == '.') {
                    m_completionWanted = true; // 멤버 완성 (ImGui 편집기와 같다)
                } else if (m_assist.completionOpen() && m_assist.refreshCompletion(m_text, caretOffset())) {
                    m_completionWanted = true;
                }
                updatePopup();
            }
            applyEnabled();
        },
        [this](const gui::KeyEvent& k) {
            const bool primary = k.chord.modifiers == gui::KeyModifiers::control || k.chord.modifiers == gui::KeyModifiers::meta;
            if (primary && k.chord.key == gui::space_key && scriptEditing()) {
                m_completionWanted = true; // Ctrl+Space — 이름 완성
                return true;
            }
            constexpr gui::KeyCode kF12 = 0x7B;
            constexpr gui::KeyCode kPeriod = 0xBE; // uihost::toGuiKey (VK_OEM_PERIOD)
            const auto nav = [this](ScriptNavRequest::Kind kind) {
                if (scriptEditing() && m_view.editable) {
                    m_navWanted = ScriptNavRequest{kind, m_selected, m_text, caretOffset(), {}};
                }
                return true;
            };
            if (k.chord.key == 'F' && (k.chord.modifiers == (gui::KeyModifiers::control | gui::KeyModifiers::shift) ||
                                       k.chord.modifiers == (gui::KeyModifiers::meta | gui::KeyModifiers::shift))) {
                startSearch();
                return true;
            }
            if (k.chord.key == 'F' && k.chord.modifiers == (gui::KeyModifiers::shift | gui::KeyModifiers::alt)) {
                formatScript(); // Shift+Alt+F — IDE 와 같은 키 (ADR-0234)
                return true;
            }
            constexpr gui::KeyCode kF2 = 0x71;
            if (k.chord.key == kF2 && k.chord.modifiers == gui::KeyModifiers::none) {
                startRename();
                return true;
            }
            if (k.chord.key == kF12 && k.chord.modifiers == gui::KeyModifiers::none) {
                return nav(ScriptNavRequest::Kind::Definition);
            }
            if (k.chord.key == kF12 && k.chord.modifiers == gui::KeyModifiers::shift) {
                return nav(ScriptNavRequest::Kind::References);
            }
            if (primary && k.chord.key == kPeriod) {
                return nav(ScriptNavRequest::Kind::QuickFix);
            }
            if (k.chord.key == gui::escape_key && k.chord.modifiers == gui::KeyModifiers::none && m_signatureParen) {
                closeSignature(); // 서명만 닫는다 (완성 목록이 열려 있으면 그쪽이 먼저 받는다)
                m_code.setTip(std::nullopt);
                return true;
            }
            return false;
        });
        !r) {
        return r;
    }
    m_code.setPopupHandlers([this](const gui::KeyEvent& k) { return completionKeys(k); },
                            [this](usize index) {
                                if (m_popupMode == PopupMode::QuickFix) {
                                    applyQuickFix(index);
                                    return;
                                }
                                if (!m_assist.completionOpen() || index >= m_assist.completionItems().size()) {
                                    return;
                                }
                                m_assist.moveSelection(static_cast<i32>(index) - static_cast<i32>(m_assist.selected()));
                                acceptCompletion();
                            });
    m_code.setHighlighter(&m_syntax);
    (void)host.input().setFocusable(m_codeNode, false); // 고른 항목이 생길 때까지 숨김
    const auto newKeys = [this, enterKey](const gui::KeyEvent& k) {
        if (enterKey(k)) {
            if (m_new->enabled()) {
                emitContent(WorkspaceIntent::Kind::ContentNew);
            }
            return true;
        }
        return false;
    };
    if (auto r = m_newId.mount(host, H[newId], [this](const std::string&) { applyEnabled(); }, newKeys); !r) {
        return r;
    }
    const auto valueKeys = [this, enterKey](const gui::KeyEvent& k) {
        if (enterKey(k)) {
            setField();
            return true;
        }
        if (k.action == gui::KeyAction::down && k.chord.key == gui::escape_key && k.chord.modifiers == gui::KeyModifiers::none) {
            m_formError.clear(); // 쓰던 것을 버리고 지금 값으로
            loadValue();
            return true;
        }
        return false;
    };
    if (auto r = m_value.mount(host, H[value], [this](const std::string&) { m_formError.clear(); }, valueKeys); !r) {
        return r;
    }
    const auto addKeys = [this, enterKey](const gui::KeyEvent& k) {
        if (enterKey(k)) {
            addComponent();
            return true;
        }
        return false;
    };
    if (auto r = m_addName.mount(host, H[addName], [this](const std::string&) { m_formError.clear(); applyEnabled(); }, addKeys);
        !r) {
        return r;
    }
    m_new = kit::bindButton(host, m_newNode, [this] {
        if (!m_newId.value().empty()) {
            emitContent(WorkspaceIntent::Kind::ContentNew);
        }
    });
    m_set = kit::bindButton(host, m_setNode, [this] { setField(); });
    m_reset = kit::bindButton(host, m_resetNode, [this] { resetField(); });
    m_remove = kit::bindButton(host, m_removeNode, [this] { removeComponent(); });
    m_add = kit::bindButton(host, m_addNode, [this] { addComponent(); });
    m_check = kit::bindButton(host, m_checkNode, [this] { emitContent(WorkspaceIntent::Kind::ContentCheck); });
    m_apply = kit::bindButton(host, m_applyNode, [this] {
        if (m_view.editable && dirty()) {
            emitContent(WorkspaceIntent::Kind::ContentApply);
        }
    });
    m_discard = kit::bindButton(host, m_discardNode, [this] {
        m_text = m_loaded; // 고친 것 버리기 (ImGui 창과 같다 — 새 항목이면 놓는다)
        m_issues.clear();
        m_formError.clear();
        if (m_isNew) {
            m_selected.clear();
            m_isNew = false;
        }
    });
    m_revert = kit::bindButton(host, m_revertNode, [this] {
        if (m_view.editable && m_view.inOverlay) {
            emitContent(WorkspaceIntent::Kind::ContentRevert);
        }
    });
    applyEnabled();
    for (const auto& [node, handler] :
         std::array<std::pair<gui::ComponentHandle, gui::EventReply (ContentPanel::*)(const gui::RoutedEvent&)>, 2>{
             {{m_itemsNode, &ContentPanel::itemEvent}, {m_rowsNode, &ContentPanel::rowEvent}}}) {
        (void)host.input().setFocusable(node, true);
        (void)host.input().setHandler(node, [this, h = handler](const gui::RoutedEvent& ev) { return (this->*h)(ev); });
    }
    (void)host.setWheelHandler(m_itemsNode, [this](f32, f32 dy) {
        (void)m_itemList.scrollBy(-static_cast<double>(dy) * kRowH * 3.0);
        return true;
    });
    (void)host.setWheelHandler(m_rowsNode, [this](f32, f32 dy) {
        (void)m_rowList.scrollBy(-static_cast<double>(dy) * kRowH * 3.0);
        return true;
    });
    (void)host.input().setHandler(m_issuesNode, [this](const gui::RoutedEvent& ev) { return issueEvent(ev); });
    (void)host.setWheelHandler(m_issuesNode, [this](f32, f32 dy) {
        (void)m_issueList.scrollBy(-static_cast<double>(dy) * kRowH * 3.0);
        return true;
    });
    return {};
}

Expected<void> ContentPanel::layout(uihost::UiHost& host, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) {
    syncFromView();
    if (m_itemsFilter != m_filter.value() || m_itemsKind != m_kind) {
        rebuildItems(); // 거르기 · 종류가 바뀌었다 (보기가 바뀌면 setView 가 이미)
    }
    rebuildRows();
    syncCode();
    // 검사 결과 줄 — 여러 줄 문제 ("고치는 법", 스크립트 줄) 는 줄마다, 끝에 Editor 의 콘텐츠 거절, 그 뒤 실시간 진단 (스크립트)
    m_issueLines.clear();
    m_issueRefs.clear();
    const auto addLines = [this](const std::string& t, bool error) {
        std::string_view v = t;
        while (true) {
            const usize nl = v.find('\n');
            m_issueLines.push_back({error, std::string(v.substr(0, nl))});
            m_issueRefs.push_back({});
            if (nl == std::string_view::npos) {
                break;
            }
            v = v.substr(nl + 1);
        }
    };
    for (const ContentIssueLine& i : m_issues) {
        addLines(i.text, i.error);
    }
    if (!m_view.message.empty()) {
        addLines(m_view.message, true);
    }
    if (scriptEditing()) {
        const std::vector<ScriptMark>& marks = m_assist.marks();
        const auto errors = static_cast<usize>(std::ranges::count_if(marks, [](const ScriptMark& m) { return m.error; }));
        m_issueLines.push_back({false, m_assist.marksStale() ? std::string("실시간 진단 — 입력이 멈추면 다시 검사합니다")
                                       : marks.empty()       ? std::string("실시간 진단 — 문제 없음")
                                                             : std::format("실시간 진단 — 오류 {} · 경고 {} (누르면 그 자리로)", errors,
                                                                           marks.size() - errors)});
        m_issueRefs.push_back({true, std::nullopt, std::nullopt});
        for (usize i = 0; i < marks.size(); ++i) {
            m_issueLines.push_back({marks[i].error, marks[i].text.substr(0, marks[i].text.find('\n'))});
            m_issueRefs.push_back({true, i, std::nullopt});
        }
    }
    std::optional<usize> refsHead;
    if (!m_references.empty() && m_kind == content::ContentKind::Script) {
        refsHead = m_issueLines.size();
        m_issueLines.push_back({false, m_refsHeader});
        m_issueRefs.push_back({true, std::nullopt, std::nullopt});
        for (usize i = 0; i < m_references.size(); ++i) {
            const ScriptReference& r = m_references[i];
            m_issueLines.push_back({false, std::format("{}:{}  {}", r.path, r.line, r.preview)});
            m_issueRefs.push_back({false, std::nullopt, i});
        }
    }
    setKeys(m_issueList, m_issueKeys, m_issueLines.size());
    if (m_revealRefs && refsHead) { // 새 참조 — 끝 줄을 보이고 머리를 보인다 (칸이 작아도 머리부터 보이게)
        (void)m_issueList.reveal(m_issueKeys.back());
        (void)m_issueList.reveal(m_issueKeys[*refsHead]);
    }
    m_revealRefs = false;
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
    const auto box = [&](gui::ComponentHandle c, gui::LayoutKind kind, double gap, std::optional<double> w = std::nullopt) {
        gui::LayoutNode n;
        n.component = c;
        n.style.kind = kind;
        n.style.gap = gap;
        n.style.preferred_width = w;
        out.push_back(n);
    };
    gui::LayoutNode root;
    root.component = m_root;
    root.style.kind = gui::LayoutKind::column;
    root.style.padding = {8, 8, 8, 8};
    root.style.gap = kGap;
    out.push_back(root);
    // 종류 단추 (ImGui 창의 라디오) · 오버레이 수
    box(m_kindBar, gui::LayoutKind::row, 4);
    const double kindW = 84;
    for (const gui::ComponentHandle k : m_kindNodes) {
        leaf(k, kindW, kLine);
    }
    leaf(m_overlayNode, fit(inner - kKinds * (kindW + 4)), kLine);
    // 몸통 — 왼쪽 목록 | 오른쪽 내용 (ImGui 창의 두 칸)
    const double body = fit(vp.height - 16 - kLine - kGap);
    const double leftW = std::clamp(std::floor(inner * 0.32), 150.0, 280.0);
    const double rightW = fit(inner - leftW - 8);
    box(m_body, gui::LayoutKind::row, 8);
    box(m_left, gui::LayoutKind::column, kGap, leftW);
    leaf(m_filter.handle(), leftW, kLine);
    leaf(m_itemsNode, leftW, fit(body - 2 * kLine - 2 * kGap));
    box(m_newRow, gui::LayoutKind::row, kGap);
    leaf(m_newId.handle(), fit(leftW - 64 - kGap), kLine);
    leaf(m_newNode, 64, kLine);
    box(m_right, gui::LayoutKind::column, kGap, rightW);
    leaf(m_titleNode, rightW, 16);
    // 내용 칸 = 줄 목록 (+ 편집기). 편집기가 보이면 줄 목록은 요약 줄만 (넉 줄까지), 나머지는 편집기 — 숨으면 0 크기 (그리지 않는다)
    const double content = fit(body - 16 - 16 - 3 * kLine - kIssuesH - 7 * kGap);
    // 트리거는 노드 · 키 · 연결 줄이 위 반 남짓 (ADR-0277)
    const double rowsH = !m_codeShown  ? content
                         : triggerMode() ? std::floor(content * 0.55)
                                         : std::min(content * 0.4, static_cast<double>(std::min<usize>(m_rows.size(), 4)) * kRowH + 4);
    leaf(m_rowsNode, rightW, rowsH);
    leaf(m_codeNode, m_codeShown ? rightW : 0.0, m_codeShown ? fit(content - rowsH) : 0.0);
    leaf(m_label, rightW, 16);
    box(m_editRow, gui::LayoutKind::row, kGap);
    leaf(m_value.handle(), fit(rightW - 56 - 96 - 2 * kGap), kLine);
    leaf(m_setNode, 56, kLine);
    leaf(m_resetNode, 96, kLine);
    box(m_compRow, gui::LayoutKind::row, kGap);
    if (triggerMode()) { // 이름 칸 대신 노드 · 연결 메뉴 둘 (ADR-0274 · 0277)
        const double half = fit((rightW - 2 * kGap) / 2);
        leaf(m_removeNode, half, kLine);
        leaf(m_addName.handle(), 0.0, kLine);
        leaf(m_addNode, half, kLine);
    } else {
        leaf(m_removeNode, 110, kLine);
        leaf(m_addName.handle(), fit(rightW - 110 - 56 - 2 * kGap), kLine);
        leaf(m_addNode, 56, kLine);
    }
    box(m_actionRow, gui::LayoutKind::row, kGap);
    const double actW = fit((rightW - 3 * kGap) / 4);
    for (const gui::ComponentHandle a : {m_checkNode, m_applyNode, m_discardNode, m_revertNode}) {
        leaf(a, actW, kLine);
    }
    leaf(m_issuesNode, rightW, kIssuesH);
    return {};
}

Expected<void> ContentPanel::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const services::StudioColors& c = services::studioColors(m_ctx.theme);
    const auto focusR = host.input().focus();
    const std::optional<gui::ComponentHandle> focus = focusR ? *focusR : std::nullopt;
    const auto btn = [&](const gui::LayoutBox& box, const gui::Button& b, const std::string& label, bool accent) {
        out.add(box.component, b.enabled() ? kit::button(host, box, kit::visualOf(b, host), label, 13.0, accent, c)
                                           : kit::disabledButton(host, box, label, 13.0, c));
    };
    const auto text = [&](const gui::LayoutBox& box, const std::string& s, double em, services::Rgba8 color) {
        out.add(box.component,
                {gui::DrawText{{0, fit((box.bounds.height - 16) / 2), box.bounds.width, 16}, kFont, em, s, rc(color)}}, true);
    };
    for (const gui::LayoutBox& box : frame.boxes()) {
        const double w = box.bounds.width;
        const double h = box.bounds.height;
        if (box.component == m_root) {
            out.add(box.component, {gui::FillRect{{0, 0, w, h}, rc(c.surface)}});
            continue;
        }
        if (const auto k = std::ranges::find(m_kindNodes, box.component); k != m_kindNodes.end()) {
            const usize i = static_cast<usize>(k - m_kindNodes.begin());
            btn(box, *m_kindButtons[i], std::string(kindName(kKindOrder[i])), m_view.available && kKindOrder[i] == m_kind);
            continue;
        }
        if (box.component == m_overlayNode) {
            text(box, m_view.available ? std::format("· 오버레이 {}", m_view.overlayCount) : std::string(), 12.5, c.muted);
        } else if (box.component == m_titleNode) {
            text(box, title(), 13.0, m_selected.empty() ? c.muted : c.text);
        } else if (box.component == m_label) {
            text(box, message(), 12.5, m_formError.empty() ? c.muted : c.error);
        } else if (box.component == m_codeNode) {
            if (m_codeShown && w >= 1 && h >= 1) {
                m_code.paint(host, box, focus && *focus == m_codeNode, c, out);
            }
        } else if (box.component == m_filter.handle()) {
            m_filter.paint(host, box, focus && *focus == box.component, c, out);
        } else if (box.component == m_newId.handle()) {
            m_newId.paint(host, box, focus && *focus == box.component, c, out);
        } else if (box.component == m_value.handle()) {
            m_value.paint(host, box, focus && *focus == box.component, c, out);
        } else if (box.component == m_addName.handle()) {
            if (w <= 0.0) {
                continue; // 트리거 — 숨은 칸
            }
            m_addName.paint(host, box, focus && *focus == box.component, c, out);
        } else if (box.component == m_newNode) {
            btn(box, *m_new, "새 항목", false);
        } else if (box.component == m_setNode) {
            btn(box, *m_set, "바꾸기", false);
        } else if (box.component == m_resetNode) {
            btn(box, *m_reset, triggerMode() ? "키 빼기" : "기본값으로", false);
        } else if (box.component == m_removeNode) {
            btn(box, *m_remove, triggerMode() ? "노드 · 연결 지우기 ▾" : "컴포넌트 빼기", false);
        } else if (box.component == m_addNode) {
            btn(box, *m_add, triggerMode() ? "노드 · 연결 더하기 ▾" : "더하기", false);
        } else if (box.component == m_checkNode) {
            btn(box, *m_check, "검사", false);
        } else if (box.component == m_applyNode) {
            btn(box, *m_apply, "적용", true);
        } else if (box.component == m_discardNode) {
            btn(box, *m_discard, "고친 것 버리기", false);
        } else if (box.component == m_revertNode) {
            btn(box, *m_revert, "팩 값으로", false);
        } else if (box.component == m_itemsNode) {
            m_itemBounds = box.bounds;
            (void)m_itemList.resize({w, h}, kRowH);
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
            const bool focused = focus && *focus == m_itemsNode;
            const gui::ListRange range = m_itemList.visibleRange();
            for (usize i = range.first; i < range.past; ++i) {
                const auto vr = m_itemList.visibleRow(i);
                if (!vr || vr->key >= m_items.size()) {
                    continue;
                }
                const Item& it = m_items[static_cast<usize>(vr->key)];
                const gui::LayoutRect b = vr->bounds;
                if (it.header) {
                    d.push_back(gui::FillRect{{b.x, b.y + 1, b.width, fit(b.height - 2)}, rc(c.elevated)});
                    d.push_back(gui::DrawText{{b.x + 6, b.y + 2, fit(b.width - 12), 16}, kFont, 12.5, std::string(it.text),
                                              rc(c.accent)});
                    continue;
                }
                if (it.text == m_selected && !m_isNew) {
                    d.push_back(gui::FillRect{b, focused ? rc(c.header) : rc(c.headerHover)});
                    d.push_back(gui::FillRect{{b.x, b.y, 2, b.height}, rc(c.accent)});
                }
                d.push_back(gui::DrawText{{b.x + 8, b.y + 2, fit(b.width - 14), 16}, kFont, 13.0,
                                          std::string(it.draft ? "✎ " : it.overlay ? "● " : "   ").append(it.text), rc(c.text)});
            }
            if (m_items.empty()) {
                d.push_back(gui::DrawText{{8, 8, fit(w - 16), 18}, kFont, 13.0,
                                          !m_view.available ? "프로젝트 밖"
                                          : m_filter.value().empty() ? "항목이 없다"
                                                                     : "거르기에 맞는 항목이 없다",
                                          rc(c.muted)});
            }
            out.add(box.component, std::move(d), true);
        } else if (box.component == m_rowsNode) {
            m_rowBounds = box.bounds;
            (void)m_rowList.resize({w, h}, kRowH);
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
            const bool focused = focus && *focus == m_rowsNode;
            const gui::ListRange range = m_rowList.visibleRange();
            for (usize i = range.first; i < range.past; ++i) {
                const auto vr = m_rowList.visibleRow(i);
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
                    d.push_back(gui::FillRect{b, focused ? rc(c.header) : rc(c.headerHover)});
                    if (focused) {
                        d.push_back(gui::FillRect{{b.x, b.y, 2, b.height}, rc(c.accent)});
                    }
                }
                switch (r.kind) {
                case Row::Kind::Summary:
                    d.push_back(gui::DrawText{{b.x + 6, b.y + 2, fit(b.width - 12), 16}, kFont, 12.5, r.name, rc(c.muted)});
                    break;
                case Row::Kind::Header:
                    d.push_back(gui::DrawText{{b.x + 6, b.y + 2, fit(b.width - 12), 16}, kFont, 13.0, r.name, rc(c.accent)});
                    break;
                case Row::Kind::Field: {
                    // 이름 | 값 — 원본에 쓴 필드는 밝게, 기본값은 흐리게 (ImGui 폼과 같은 뜻)
                    const double split = std::floor(b.width * 0.42);
                    d.push_back(gui::DrawText{{b.x + 16, b.y + 2, fit(split - 20), 16}, kFont, 12.5, r.name, rc(c.muted)});
                    d.push_back(gui::DrawText{{b.x + split, b.y + 2, fit(b.width - split - 6), 16}, kFont, 12.5,
                                              r.set || triggerMode() ? r.value : r.value + "  (기본)",
                                              r.set && r.editable ? rc(c.text) : rc(c.muted)});
                    break;
                }
                case Row::Kind::Text:
                    d.push_back(gui::DrawText{{b.x + (r.component == kLinksRow ? 16.0 : 6.0), b.y + 2, fit(b.width - 12), 16}, kFont, 12.5,
                                              r.value.empty() ? r.name : r.name + "  " + r.value, rc(c.text)});
                    break;
                }
            }
            if (m_rows.empty()) {
                d.push_back(gui::DrawText{{8, 8, fit(w - 16), 18}, kFont, 13.0,
                                          m_needLoad ? "불러오는 중" : m_selected.empty() ? "고른 항목이 없다" : "내용이 없다",
                                          rc(c.muted)});
            }
            out.add(box.component, std::move(d), true);
        } else if (box.component == m_issuesNode) {
            m_issueBounds = box.bounds;
            (void)m_issueList.resize({w, h}, kRowH);
            std::vector<gui::DrawCommand> d;
            d.push_back(gui::FillRect{{0, 0, w, h}, rc(c.background)});
            const gui::ListRange range = m_issueList.visibleRange();
            for (usize i = range.first; i < range.past; ++i) {
                const auto vr = m_issueList.visibleRow(i);
                if (!vr || vr->key >= m_issueLines.size()) {
                    continue;
                }
                const usize li = static_cast<usize>(vr->key);
                const ContentIssueLine& line = m_issueLines[li];
                const IssueRef ref = li < m_issueRefs.size() ? m_issueRefs[li] : IssueRef{};
                const gui::LayoutRect b = vr->bounds;
                // 실시간 진단 — 머리는 흐리게, 경고는 경고색 (검사 결과의 "통과" 초록과 가른다)
                const services::Rgba8 col = line.error       ? c.error
                                            : ref.reference  ? c.text
                                            : ref.live       ? (ref.mark ? c.warning : c.muted)
                                                             : c.success;
                d.push_back(gui::DrawText{{b.x + 6, b.y + 2, fit(b.width - 12), 16}, kFont, 12.5, line.text, rc(col)});
            }
            out.add(box.component, std::move(d), true);
        }
    }
    return {};
}

} // namespace sbx::editor::gui
