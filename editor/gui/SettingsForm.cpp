#include "editor/gui/SettingsForm.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <format>
#include <set>
#include <variant>

#include "editor/gui/PanelKit.hpp"

namespace sbx::editor::gui {

namespace {

constexpr gui::PropertyTargetId kTarget = 1; // 폼은 대상 하나 (설정 한 벌)
constexpr gui::KeyCode kHome = 0x24, kEnd = 0x23; // uihost::toGuiKey (VK_HOME · VK_END)

std::string trim(std::string_view s) {
    const auto b = s.find_first_not_of(" \t");
    if (b == std::string_view::npos) {
        return {};
    }
    const auto e = s.find_last_not_of(" \t");
    return std::string(s.substr(b, e - b + 1));
}

std::string numberText(double d) {
    if (d == std::floor(d) && std::abs(d) < 1e15) {
        return std::format("{}", static_cast<i64>(d));
    }
    return std::format("{}", d);
}

bool focusedOn(uihost::UiHost& host, gui::ComponentHandle node) {
    const auto f = host.input().focus();
    return f && *f && **f == node;
}

} // namespace

SettingsForm::SettingsForm(const services::StudioTheme& theme, std::unique_ptr<gui::PropertyGridModel> model)
    : m_theme(theme), m_model(std::move(model)) {}

SettingsForm::~SettingsForm() = default;

Expected<std::unique_ptr<SettingsForm>> SettingsForm::create(const services::StudioTheme& theme, std::string title, std::string subtitle,
                                                             std::vector<SettingsField> fields, const Values& initial,
                                                             std::vector<SettingsAction> actions, Hooks hooks) {
    if (fields.empty()) {
        return makeError(ErrorCode::InvalidArgument, "설정 폼: 칸이 없다");
    }
    // 묶음은 처음 나온 차례 — 칸도 그 차례로 모은다 (보이는 차례 = Tab 차례)
    std::vector<std::string> categories;
    for (const SettingsField& f : fields) {
        if (std::ranges::find(categories, f.schema.category) == categories.end()) {
            categories.push_back(f.schema.category);
        }
    }
    std::vector<SettingsField> ordered;
    ordered.reserve(fields.size());
    for (const std::string& c : categories) {
        for (SettingsField& f : fields) {
            if (f.schema.category == c) {
                ordered.push_back(std::move(f));
            }
        }
    }
    std::vector<gui::PropertySchema> schema;
    for (const SettingsField& f : ordered) {
        schema.push_back(f.schema);
    }
    auto model = gui::PropertyGridModel::create(schema);
    if (!model) {
        return std::unexpected(uihost::toError(model.error(), "설정 폼 스키마"));
    }
    gui::PropertyTargetEntry entry;
    entry.target_id = kTarget;
    entry.values = initial;
    if (auto r = (*model)->upsertTarget(entry); !r) {
        return std::unexpected(uihost::toError(r.error(), "설정 폼 처음 값"));
    }
    const std::array<gui::PropertyTargetId, 1> selected{kTarget};
    if (auto r = (*model)->setSelectedTargets(selected); !r) {
        return std::unexpected(uihost::toError(r.error(), "설정 폼 대상"));
    }
    std::unique_ptr<SettingsForm> form(new SettingsForm(theme, std::move(*model)));
    form->m_title = std::move(title);
    form->m_subtitle = std::move(subtitle);
    form->m_categories = std::move(categories);
    form->m_initial = initial;
    form->m_hooks = std::move(hooks);
    for (SettingsField& spec : ordered) {
        Field f;
        f.category = static_cast<usize>(std::ranges::find(form->m_categories, spec.schema.category) - form->m_categories.begin());
        switch (spec.schema.kind) {
        case gui::PropertyValueKind::boolean:
            f.control = Control::Toggle;
            break;
        case gui::PropertyValueKind::text:
            f.control = spec.choices.empty() ? Control::Text : Control::Segments;
            break;
        case gui::PropertyValueKind::integer:
            f.control = spec.schema.min_number && spec.schema.max_number &&
                                *spec.schema.max_number - *spec.schema.min_number < static_cast<double>(kMaxSegments)
                            ? Control::Segments
                            : Control::Text;
            break;
        default:
            f.control = Control::Text;
            break;
        }
        f.spec = std::move(spec);
        form->m_fields.push_back(std::move(f));
    }
    for (Field& f : form->m_fields) {
        const auto v = form->value(f.spec.schema.id);
        if (!v) {
            return makeError(ErrorCode::InvalidArgument, std::format("설정 폼: '{}' 의 처음 값이 없다", f.spec.schema.id));
        }
        if (f.control == Control::Segments && !form->segmentIndex(f)) {
            return makeError(ErrorCode::InvalidArgument, std::format("설정 폼: '{}' 의 처음 값이 고르기 밖이다", f.spec.schema.id));
        }
        if (f.control == Control::Text) {
            f.text = std::make_unique<TextField>(f.spec.schema.label, 13.5, f.spec.schema.max_text_bytes.value_or(512));
            f.text->setValue(form->formatValue(*v));
        }
    }
    for (SettingsAction& a : actions) {
        form->m_buttons.push_back(Button{std::move(a.id), std::move(a.label), false, {}, nullptr, {}});
    }
    form->m_buttons.push_back(Button{"cancel", "취소", false, {}, nullptr, {}});
    form->m_buttons.push_back(Button{"apply", "확인", true, {}, nullptr, {}});
    return form;
}

SettingsForm::Field* SettingsForm::find(const std::string& id) {
    for (Field& f : m_fields) {
        if (f.spec.schema.id == id) {
            return &f;
        }
    }
    return nullptr;
}

const SettingsForm::Field* SettingsForm::find(const std::string& id) const {
    return const_cast<SettingsForm*>(this)->find(id);
}

std::optional<gui::PropertyValue> SettingsForm::value(const std::string& id) const {
    auto v = m_model->readTargetProperty(kTarget, id);
    if (!v) {
        return std::nullopt;
    }
    return *v;
}

std::string SettingsForm::formatValue(const gui::PropertyValue& v) const {
    if (const auto* b = std::get_if<bool>(&v)) {
        return *b ? "켜짐" : "꺼짐";
    }
    if (const auto* i = std::get_if<std::int64_t>(&v)) {
        return std::to_string(*i);
    }
    if (const auto* d = std::get_if<double>(&v)) {
        return numberText(*d);
    }
    if (const auto* s = std::get_if<std::string>(&v)) {
        return *s;
    }
    return {};
}

bool SettingsForm::write(Field& f, const gui::PropertyValue& v) {
    const gui::PropertySchema& s = f.spec.schema;
    m_error.clear();
    m_message.clear();
    if (gui::propertyValueKind(v) != s.kind) {
        f.error = "종류가 다르다";
        return false;
    }
    std::optional<double> number;
    if (const auto* i = std::get_if<std::int64_t>(&v)) {
        number = static_cast<double>(*i);
    } else if (const auto* d = std::get_if<double>(&v)) {
        number = *d;
    }
    if (number && ((s.min_number && *number < *s.min_number) || (s.max_number && *number > *s.max_number))) {
        f.error = std::format("범위 밖 — {} ~ {}", s.min_number ? numberText(*s.min_number) : std::string("…"),
                              s.max_number ? numberText(*s.max_number) : std::string("…"));
        return false;
    }
    if (const auto* t = std::get_if<std::string>(&v); t != nullptr && !f.spec.choices.empty() &&
                                                       std::ranges::find(f.spec.choices, *t) == f.spec.choices.end()) {
        f.error = "고를 수 있는 값이 아니다";
        return false;
    }
    if (auto r = m_model->applyWrite(m_model->revision(), gui::PropertyWrite{s.id, v}); !r) {
        f.error = "받아들이지 않는 값";
        return false;
    }
    f.error.clear();
    return true;
}

bool SettingsForm::setValue(const std::string& id, const gui::PropertyValue& v) {
    Field* f = find(id);
    if (f == nullptr) {
        return false;
    }
    const bool ok = write(*f, v);
    if (ok && f->text) {
        f->text->setValue(formatValue(v));
    }
    return ok;
}

void SettingsForm::textChanged(Field& f, const std::string& text) {
    const std::string t = trim(text);
    switch (f.spec.schema.kind) {
    case gui::PropertyValueKind::integer: {
        std::int64_t n = 0;
        const auto [p, ec] = std::from_chars(t.data(), t.data() + t.size(), n);
        if (t.empty() || ec != std::errc{} || p != t.data() + t.size()) {
            f.error = "정수가 아니다";
            m_error.clear();
            return;
        }
        (void)write(f, gui::PropertyValue{n});
        return;
    }
    case gui::PropertyValueKind::floating: {
        // strtod — 부동소수 from_chars 는 macOS libc++ 에 없다 (CI). 글 전체를 읽어야 한다
        char* end = nullptr;
        const double d = t.empty() ? 0.0 : std::strtod(t.c_str(), &end);
        if (t.empty() || end != t.c_str() + t.size() || !std::isfinite(d)) {
            f.error = "수가 아니다";
            m_error.clear();
            return;
        }
        (void)write(f, gui::PropertyValue{d});
        return;
    }
    default:
        (void)write(f, gui::PropertyValue{text});
        return;
    }
}

std::string SettingsForm::fieldText(const std::string& id) const {
    const Field* f = find(id);
    return f != nullptr && f->text ? f->text->value() : std::string();
}

std::string SettingsForm::fieldError(const std::string& id) const {
    const Field* f = find(id);
    return f != nullptr ? f->error : std::string();
}

bool SettingsForm::changed() const {
    for (const auto& [id, v] : m_initial) {
        if (value(id) != std::optional<gui::PropertyValue>(v)) {
            return true;
        }
    }
    return false;
}

std::vector<std::string> SettingsForm::segmentLabels(const Field& f) const {
    if (f.spec.schema.kind == gui::PropertyValueKind::integer) {
        std::vector<std::string> out;
        for (auto i = static_cast<i64>(*f.spec.schema.min_number); i <= static_cast<i64>(*f.spec.schema.max_number); ++i) {
            out.push_back(std::to_string(i));
        }
        return out;
    }
    return f.spec.choiceLabels.size() == f.spec.choices.size() ? f.spec.choiceLabels : f.spec.choices;
}

std::optional<usize> SettingsForm::segmentIndex(const Field& f) const {
    const auto v = value(f.spec.schema.id);
    if (!v) {
        return std::nullopt;
    }
    if (const auto* i = std::get_if<std::int64_t>(&*v)) {
        const i64 at = *i - static_cast<i64>(*f.spec.schema.min_number);
        return at >= 0 ? std::optional<usize>(static_cast<usize>(at)) : std::nullopt;
    }
    if (const auto* s = std::get_if<std::string>(&*v)) {
        const auto it = std::ranges::find(f.spec.choices, *s);
        if (it != f.spec.choices.end()) {
            return static_cast<usize>(it - f.spec.choices.begin());
        }
    }
    return std::nullopt;
}

void SettingsForm::pickSegment(Field& f, usize index) {
    if (f.spec.schema.kind == gui::PropertyValueKind::integer) {
        (void)write(f, gui::PropertyValue{static_cast<std::int64_t>(*f.spec.schema.min_number) + static_cast<std::int64_t>(index)});
    } else if (index < f.spec.choices.size()) {
        (void)write(f, gui::PropertyValue{f.spec.choices[index]});
    }
}

std::optional<std::string> SettingsForm::focusedField() const {
    if (m_host == nullptr) {
        return std::nullopt;
    }
    for (const Field& f : m_fields) {
        if (focusedOn(*m_host, f.node)) {
            return f.spec.schema.id;
        }
    }
    return std::nullopt;
}

void SettingsForm::focusField(const std::string& id) {
    Field* f = find(id);
    if (f == nullptr || m_host == nullptr || !f->visible) {
        return;
    }
    if (f->text) {
        f->text->focusAll();
    } else {
        (void)m_host->input().setFocus(f->node);
    }
}

void SettingsForm::moveFocus(int dir) {
    std::vector<usize> shown;
    for (usize i = 0; i < m_fields.size(); ++i) {
        if (m_fields[i].visible) {
            shown.push_back(i);
        }
    }
    if (shown.empty()) {
        m_search.focusAll();
        return;
    }
    std::optional<usize> at;
    const auto cur = focusedField();
    for (usize k = 0; k < shown.size(); ++k) {
        if (cur && m_fields[shown[k]].spec.schema.id == *cur) {
            at = k;
        }
    }
    if (!at) {
        if (dir > 0) {
            focusField(m_fields[shown.front()].spec.schema.id); // 찾기 칸 (또는 단추) 에서 ↓ = 첫 칸
        }
        return;
    }
    if (dir < 0 && *at == 0) {
        m_search.focusAll(); // 첫 칸에서 ↑ = 찾기 칸
        return;
    }
    const usize next = dir < 0 ? *at - 1 : std::min(*at + 1, shown.size() - 1);
    focusField(m_fields[shown[next]].spec.schema.id);
}

bool SettingsForm::commonKeys(const gui::KeyEvent& k) {
    if (k.action != gui::KeyAction::down || k.chord.modifiers != gui::KeyModifiers::none) {
        return false;
    }
    switch (k.chord.key) {
    case gui::up_key:
        moveFocus(-1);
        return true;
    case gui::down_key:
        moveFocus(1);
        return true;
    case gui::enter_key:
        (void)apply();
        return true;
    case gui::escape_key:
        cancel();
        return true;
    default:
        return false;
    }
}

void SettingsForm::setQuery(std::string query) {
    m_search.setValue(std::move(query));
    refilter();
}

void SettingsForm::refilter() {
    std::set<std::string> shown;
    if (auto rows = m_model->rows(trim(m_search.value())); rows) {
        for (const gui::PropertyRowView& r : *rows) {
            shown.insert(r.id);
        }
    }
    const auto cur = focusedField();
    for (Field& f : m_fields) {
        f.visible = shown.contains(f.spec.schema.id);
        if (m_host != nullptr && f.node != gui::ComponentHandle{}) {
            (void)m_host->input().setFocusable(f.node, f.visible); // 숨은 칸은 Tab 이 건너뛴다
        }
    }
    if (cur) {
        if (const Field* f = find(*cur); f != nullptr && !f->visible) {
            m_search.focusAll();
        }
    }
}

std::vector<std::string> SettingsForm::visibleFields() const {
    std::vector<std::string> out;
    for (const Field& f : m_fields) {
        if (f.visible) {
            out.push_back(f.spec.schema.id);
        }
    }
    return out;
}

bool SettingsForm::apply() {
    for (const Field& f : m_fields) {
        if (!f.error.empty()) {
            m_error = std::format("{}: {}", f.spec.schema.label, f.error);
            if (!f.visible) {
                setQuery({}); // 거른 칸이 틀렸다 — 보이게
            }
            focusField(f.spec.schema.id);
            return false;
        }
    }
    Values values;
    for (const Field& f : m_fields) {
        if (const auto v = value(f.spec.schema.id)) {
            values.emplace_back(f.spec.schema.id, *v);
        }
    }
    if (m_hooks.apply) {
        if (auto r = m_hooks.apply(values); !r) {
            m_error = r.error().message;
            return false;
        }
    }
    if (m_hooks.close) {
        m_hooks.close();
    }
    return true;
}

void SettingsForm::cancel() {
    if (m_hooks.close) {
        m_hooks.close();
    }
}

std::optional<gui::LayoutRect> SettingsForm::controlBounds(const std::string& id) const {
    const Field* f = find(id);
    if (f == nullptr || !f->visible || f->bounds.height <= 0) {
        return std::nullopt;
    }
    return f->bounds;
}

std::optional<gui::LayoutRect> SettingsForm::buttonBounds(const std::string& id) const {
    for (const Button& b : m_buttons) {
        if (b.id == id && b.bounds.width > 0) {
            return b.bounds;
        }
    }
    return std::nullopt;
}

gui::EventReply SettingsForm::controlEvent(Field& f, const gui::RoutedEvent& ev) {
    if (ev.phase != gui::EventPhase::target) {
        return {};
    }
    if (const auto* k = std::get_if<gui::KeyEvent>(&ev.input)) {
        if (commonKeys(*k)) {
            return {true, true};
        }
        if (f.control == Control::Segments && k->action == gui::KeyAction::down && k->chord.modifiers == gui::KeyModifiers::none) {
            const usize n = segmentLabels(f).size();
            const usize at = segmentIndex(f).value_or(0);
            switch (k->chord.key) {
            case gui::left_key:
                pickSegment(f, at > 0 ? at - 1 : 0);
                return {true, true};
            case gui::right_key:
                pickSegment(f, std::min(at + 1, n - 1));
                return {true, true};
            case kHome:
                pickSegment(f, 0);
                return {true, true};
            case kEnd:
                pickSegment(f, n - 1);
                return {true, true};
            default:
                break;
            }
        }
    }
    if (f.control == Control::Toggle && f.toggle) {
        const auto v = value(f.spec.schema.id);
        const bool checked = v && std::holds_alternative<bool>(*v) && std::get<bool>(*v);
        const auto r = f.toggle->handle(ev, checked);
        if (r && r->proposed) {
            (void)write(f, gui::PropertyValue{*r->proposed});
        }
        return r ? r->reply : gui::EventReply{};
    }
    if (f.control == Control::Segments) {
        const auto* p = std::get_if<gui::PointerEvent>(&ev.input);
        if (p != nullptr && p->action == gui::PointerAction::down && p->button == gui::PointerButton::primary) {
            (void)m_host->input().setFocus(f.node);
            const usize n = segmentLabels(f).size();
            if (n > 0 && f.bounds.width > 0) {
                const double x = std::clamp(p->x - f.bounds.x, 0.0, f.bounds.width - 1);
                pickSegment(f, std::min(static_cast<usize>(x / (f.bounds.width / static_cast<double>(n))), n - 1));
            }
            return {true, true};
        }
    }
    return {};
}

Expected<void> SettingsForm::mount(uihost::UiHost& host) {
    m_host = &host;
    // 뿌리 · 제목 · 찾기 칸 · 몸 (묶음 머리 · 줄 (이름 · 컨트롤)) · 안내 줄 · 아래 띠 (단추 … · 빈칸 · 취소 · 확인)
    std::vector<gui::ComponentSpec> specs;
    const auto add = [&specs](std::optional<usize> parent) {
        specs.push_back(gui::ComponentSpec{parent, 1, static_cast<gui::ComponentKey>(specs.size()), true});
        return specs.size() - 1;
    };
    const usize root = add(std::nullopt);
    const usize title = add(root);
    const usize search = add(root);
    const usize body = add(root);
    std::vector<usize> headerAt;
    struct FieldAt {
        usize row, label, node;
    };
    std::vector<FieldAt> fieldAt;
    for (usize c = 0; c < m_categories.size(); ++c) {
        headerAt.push_back(add(body));
        for (const Field& f : m_fields) {
            if (f.category == c) {
                const usize row = add(body);
                const usize label = add(row);
                const usize node = add(row);
                fieldAt.push_back({row, label, node});
            }
        }
    }
    const usize status = add(root);
    const usize footer = add(root);
    std::vector<usize> buttonAt;
    for (usize i = 0; i + 2 < m_buttons.size(); ++i) {
        buttonAt.push_back(add(footer));
    }
    const usize spacer = add(footer);
    buttonAt.push_back(add(footer));
    buttonAt.push_back(add(footer));
    auto h = kit::commitTree(host, specs);
    if (!h) {
        return std::unexpected(h.error());
    }
    m_root = (*h)[root];
    m_titleNode = (*h)[title];
    m_searchNode = (*h)[search];
    m_body = (*h)[body];
    m_status = (*h)[status];
    m_footer = (*h)[footer];
    m_spacer = (*h)[spacer];
    m_headers.clear();
    for (const usize at : headerAt) {
        m_headers.push_back((*h)[at]);
    }
    // 칸은 묶음 차례로 모았다 (create) — fieldAt 도 같은 차례
    for (usize i = 0; i < m_fields.size(); ++i) {
        Field& f = m_fields[i];
        f.row = (*h)[fieldAt[i].row];
        f.label = (*h)[fieldAt[i].label];
        f.node = (*h)[fieldAt[i].node];
        Field* fp = &f;
        if (f.text) {
            if (auto r = f.text->mount(host, f.node, [this, fp](const std::string& t) { textChanged(*fp, t); },
                                       [this](const gui::KeyEvent& k) { return commonKeys(k); });
                !r) {
                return r;
            }
        } else {
            if (f.control == Control::Toggle) {
                f.toggle = std::make_unique<gui::Toggle>(host.input(), f.node);
                (void)f.toggle->setEnabled(true);
            }
            (void)host.input().setHandler(f.node, [this, fp](const gui::RoutedEvent& ev) { return controlEvent(*fp, ev); });
        }
        (void)host.input().setFocusable(f.node, f.visible);
    }
    for (usize i = 0; i < m_buttons.size(); ++i) {
        Button& b = m_buttons[i];
        b.node = (*h)[buttonAt[i]];
        const std::string id = b.id;
        b.control = kit::bindButton(host, b.node, [this, id] {
            if (id == "apply") {
                (void)apply();
            } else if (id == "cancel") {
                cancel();
            } else if (m_hooks.action) {
                m_error.clear();
                m_message = m_hooks.action(id);
            }
        });
        (void)host.input().setFocusable(b.node, true);
    }
    if (auto r = m_search.mount(host, m_searchNode, [this](const std::string&) { refilter(); },
                                [this](const gui::KeyEvent& k) {
                                    if (k.action != gui::KeyAction::down || k.chord.modifiers != gui::KeyModifiers::none) {
                                        return false;
                                    }
                                    if (k.chord.key == gui::down_key || k.chord.key == gui::enter_key) {
                                        moveFocus(1); // 첫 칸
                                        return true;
                                    }
                                    if (k.chord.key == gui::escape_key) {
                                        cancel();
                                        return true;
                                    }
                                    return false;
                                });
        !r) {
        return r;
    }
    (void)host.input().setFocusable(m_searchNode, true);
    // 아무 칸도 받지 않은 Enter · Esc (단추에 포커스가 없을 때 등)
    (void)host.input().setHandler(m_root, [this](const gui::RoutedEvent& ev) -> gui::EventReply {
        if (ev.phase == gui::EventPhase::capture) {
            return {};
        }
        if (kit::keyDown(ev, gui::escape_key)) {
            cancel();
            return {true, true};
        }
        if (kit::keyDown(ev, gui::enter_key)) {
            (void)apply();
            return {true, true};
        }
        return {};
    });
    refilter();
    m_search.focusAll(); // 열면 곧 찾는다
    return {};
}

Expected<void> SettingsForm::layout(uihost::UiHost& host, const gui::ComponentSnapshot&, std::vector<gui::LayoutNode>& out) {
    const gui::LayoutSize vp = host.viewport();
    constexpr double kPadX = 12, kPadY = 10, kGap = 6, kTitle = 24, kSearch = 28, kStatus = 18, kFooter = 30;
    const double inner = kit::fit(vp.width - 2 * kPadX);
    const auto leaf = [&out](gui::ComponentHandle c, double w, double h) {
        gui::LayoutNode n;
        n.component = c;
        n.style.preferred_width = kit::fit(w);
        n.style.preferred_height = kit::fit(h);
        out.push_back(n);
    };
    gui::LayoutNode root;
    root.component = m_root;
    root.style.kind = gui::LayoutKind::column;
    root.style.padding = {kPadX, kPadY, kPadX, kPadY};
    root.style.gap = kGap;
    out.push_back(root);
    leaf(m_titleNode, inner, kTitle);
    leaf(m_searchNode, inner, kSearch);
    gui::LayoutNode body;
    body.component = m_body;
    body.style.kind = gui::LayoutKind::column;
    body.style.preferred_width = inner;
    body.style.preferred_height = kit::fit(vp.height - 2 * kPadY - kTitle - kSearch - kStatus - kFooter - 4 * kGap);
    out.push_back(body);
    const double labelW = std::floor((inner - 8) * 0.55);
    for (usize c = 0; c < m_categories.size(); ++c) {
        const bool any = std::ranges::any_of(m_fields, [c](const Field& f) { return f.category == c && f.visible; });
        leaf(m_headers[c], inner, any ? kHeaderHeight : 0);
        for (const Field& f : m_fields) {
            if (f.category != c) {
                continue;
            }
            gui::LayoutNode row;
            row.component = f.row;
            row.style.kind = gui::LayoutKind::row;
            row.style.gap = f.visible ? 8 : 0;
            row.style.padding = f.visible ? gui::LayoutInsets{0, 6, 0, 6} : gui::LayoutInsets{};
            row.style.preferred_width = inner;
            row.style.preferred_height = f.visible ? kRowHeight : 0;
            out.push_back(row);
            const double h = f.visible ? kRowHeight - 12 : 0;
            leaf(f.label, f.visible ? labelW : 0, h);
            leaf(f.node, f.visible ? inner - labelW - 8 : 0, h);
        }
    }
    leaf(m_status, inner, kStatus);
    gui::LayoutNode footer;
    footer.component = m_footer;
    footer.style.kind = gui::LayoutKind::row;
    footer.style.gap = 8;
    footer.style.preferred_width = inner;
    footer.style.preferred_height = kFooter;
    out.push_back(footer);
    std::vector<double> widths;
    double used = 0;
    for (const Button& b : m_buttons) {
        widths.push_back(std::max(84.0, host.text().measure(b.label, 13.0).width + 28));
        used += widths.back();
    }
    const double gaps = 8.0 * static_cast<double>(m_buttons.size()); // 단추 사이 + 빈칸 양쪽
    for (usize i = 0; i + 2 < m_buttons.size(); ++i) {
        leaf(m_buttons[i].node, widths[i], kFooter);
    }
    leaf(m_spacer, inner - used - gaps, kFooter);
    leaf(m_buttons[m_buttons.size() - 2].node, widths[m_buttons.size() - 2], kFooter);
    leaf(m_buttons.back().node, widths.back(), kFooter);
    return {};
}

Expected<void> SettingsForm::paint(uihost::UiHost& host, const gui::LayoutFrame& frame, uihost::PaintList& out) {
    const services::StudioColors& c = services::studioColors(m_theme);
    gui::LayoutRect bodyBox;
    for (const gui::LayoutBox& box : frame.boxes()) {
        if (box.component == m_body) {
            bodyBox = box.bounds;
        }
    }
    const double bodyBottom = bodyBox.y + bodyBox.height;
    for (Field& f : m_fields) {
        f.bounds = {};
    }
    for (Button& b : m_buttons) {
        b.bounds = {};
    }
    const auto focusedHere = [&host](gui::ComponentHandle n) { return focusedOn(host, n); };
    for (const gui::LayoutBox& box : frame.boxes()) {
        const double w = box.bounds.width;
        const double h = box.bounds.height;
        if (box.component == m_root) {
            out.add(box.component, {gui::FillRect{{0, 0, w, h}, kit::rc(c.elevated)}, gui::FillRect{{0, 0, w, 1}, kit::rc(c.accent)},
                                    gui::FillRect{{0, kit::fit(h - 1), w, 1}, kit::rc(c.border)}, gui::FillRect{{0, 0, 1, h}, kit::rc(c.border)},
                                    gui::FillRect{{kit::fit(w - 1), 0, 1, h}, kit::rc(c.border)}});
            continue;
        }
        if (box.component == m_titleNode) {
            const double tw = std::min(host.text().measure(m_title, 15.0).width, w);
            out.add(box.component,
                    {gui::DrawText{{0, 2, tw, 20}, kit::kFont, 15.0, m_title, kit::rc(c.text)},
                     gui::DrawText{{tw + 12, 5, kit::fit(w - tw - 12), 16}, kit::kFont, 11.5, m_subtitle, kit::rc(c.muted)}},
                    true);
            continue;
        }
        if (box.component == m_searchNode) {
            m_search.paint(host, box, focusedHere(m_searchNode), c, out);
            continue;
        }
        if (box.component == m_body) {
            out.add(box.component, {gui::FillRect{{0, 0, w, h}, kit::rc(c.surface)}});
            continue;
        }
        if (box.component == m_status) {
            std::string line = !m_error.empty()     ? m_error
                               : !m_message.empty() ? m_message
                                                    : "Tab · ↑↓ 칸 · ←→ · Space 바꾸기 · Enter 확인 · Esc 취소";
            if (m_error.empty() && m_message.empty() && visibleFields().empty()) {
                line = "맞는 설정이 없다";
            }
            out.add(box.component,
                    {gui::DrawText{{0, 1, w, 16}, kit::kFont, 12.0, line, !m_error.empty() ? kit::rc(c.error) : kit::rc(c.muted)}}, true);
            continue;
        }
        if (h <= 0 || box.bounds.y + h > bodyBottom + 0.5) {
            // 숨은 줄 · 몸 밖으로 넘친 줄 (스크롤 [계획]) 은 그리지 않는다
            if (box.component != m_footer && box.component != m_spacer &&
                std::ranges::none_of(m_buttons, [&box](const Button& b) { return b.node == box.component; })) {
                continue;
            }
        }
        if (const auto hd = std::ranges::find(m_headers, box.component); hd != m_headers.end()) {
            const std::string& name = m_categories[static_cast<usize>(hd - m_headers.begin())];
            out.add(box.component,
                    {gui::DrawText{{8, 6, kit::fit(w - 16), 16}, kit::kFont, 12.5, name.empty() ? std::string("일반") : name, kit::rc(c.accent)},
                     gui::FillRect{{8, kit::fit(h - 1), kit::fit(w - 16), 1}, kit::rc(c.border)}},
                    true);
            continue;
        }
        bool done = false;
        for (Field& f : m_fields) {
            if (box.component == f.row) {
                if (focusedHere(f.node)) {
                    out.add(box.component, {gui::FillRect{{0, 0, w, h}, kit::rc(c.header)}, gui::FillRect{{0, 0, 2, h}, kit::rc(c.accent)}});
                }
                done = true;
            } else if (box.component == f.label) {
                const bool bad = !f.error.empty();
                out.add(box.component,
                        {gui::DrawText{{10, 0, kit::fit(w - 10), 17}, kit::kFont, 13.5, f.spec.schema.label, kit::rc(c.text)},
                         gui::DrawText{{10, 17, kit::fit(w - 10), 15}, kit::kFont, 11.5, bad ? f.error : f.spec.help,
                                       bad ? kit::rc(c.error) : kit::rc(c.muted)}},
                        true);
                done = true;
            } else if (box.component == f.node) {
                f.bounds = box.bounds;
                const bool focused = focusedHere(f.node);
                if (f.text) {
                    f.text->paint(host, box, focused, c, out);
                } else if (f.control == Control::Toggle) {
                    const auto v = value(f.spec.schema.id);
                    const bool on = v && std::holds_alternative<bool>(*v) && std::get<bool>(*v);
                    const double py = std::floor((h - 20) / 2);
                    std::vector<gui::DrawCommand> d;
                    d.push_back(gui::FillRect{{0, py, 40, 20}, on ? kit::rc(c.accent) : kit::rc(c.border)});
                    d.push_back(gui::FillRect{{on ? 23.0 : 3.0, py + 3, 14, 14}, on ? kit::rc(c.accentText) : kit::rc(c.muted)});
                    if (focused) {
                        d.push_back(gui::FillRect{{0, py + 22, 40, 2}, kit::rc(c.accent)});
                    }
                    d.push_back(gui::DrawText{{50, py + 1, kit::fit(w - 50), 18}, kit::kFont, 13.0, on ? "켜짐" : "꺼짐",
                                              on ? kit::rc(c.text) : kit::rc(c.muted)});
                    out.add(box.component, std::move(d), true);
                } else {
                    const std::vector<std::string> labels = segmentLabels(f);
                    const usize n = labels.size();
                    const std::optional<usize> at = segmentIndex(f);
                    std::vector<gui::DrawCommand> d;
                    d.push_back(gui::FillRect{{0, 0, w, h}, kit::rc(c.background)});
                    const double sw = n > 0 ? w / static_cast<double>(n) : w;
                    for (usize i = 0; i < n; ++i) {
                        const double x = std::floor(sw * static_cast<double>(i));
                        const double segW = std::floor(sw * static_cast<double>(i + 1)) - x;
                        const bool picked = at && *at == i;
                        if (picked) {
                            d.push_back(gui::FillRect{{x + 1, 1, kit::fit(segW - 2), kit::fit(h - 2)}, kit::rc(c.accent)});
                        } else if (i > 0) {
                            d.push_back(gui::FillRect{{x, 6, 1, kit::fit(h - 12)}, kit::rc(c.border)});
                        }
                        const double tw = std::min(host.text().measure(labels[i], 13.0).width, segW);
                        d.push_back(gui::DrawText{{x + kit::fit((segW - tw) / 2), kit::fit((h - 16) / 2), tw, 16}, kit::kFont, 13.0, labels[i],
                                                  picked ? kit::rc(c.accentText) : kit::rc(c.text)});
                    }
                    d.push_back(gui::FillRect{{0, kit::fit(h - 2), w, 2}, focused ? kit::rc(c.accent) : kit::rc(c.border)});
                    out.add(box.component, std::move(d), true);
                }
                done = true;
            }
            if (done) {
                break;
            }
        }
        if (done) {
            continue;
        }
        for (Button& b : m_buttons) {
            if (box.component == b.node) {
                b.bounds = box.bounds;
                out.add(box.component, kit::button(host, box, kit::visualOf(*b.control, host), b.label, 13.0, b.accent, c));
                break;
            }
        }
    }
    return {};
}

} // namespace sbx::editor::gui
