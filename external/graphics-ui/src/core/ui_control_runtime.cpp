#include <graphics-ui/core/ui_control_runtime.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace graphics_ui::core {
namespace {

constexpr KeyCode kBackspaceKey = 8;
constexpr KeyCode kTabKey = 9;
constexpr KeyCode kEnterKey = 13;
constexpr KeyCode kEscapeKey = 27;
constexpr KeyCode kSpaceKey = 32;
constexpr KeyCode kLeftKey = 37;
constexpr KeyCode kUpKey = 38;
constexpr KeyCode kRightKey = 39;
constexpr KeyCode kDownKey = 40;

UiControlKind effectiveControlKind(const UiElementSpec& spec) noexcept {
    if (spec.control_kind) return *spec.control_kind;
    switch (spec.kind) {
    case TemplateControlKind::button: return UiControlKind::button;
    case TemplateControlKind::check_box: return UiControlKind::check_box;
    case TemplateControlKind::text_box: return UiControlKind::text_box;
    case TemplateControlKind::progress_bar: return UiControlKind::progress_bar;
    case TemplateControlKind::tab_item: return UiControlKind::tab_control;
    default: return UiControlKind::panel;
    }
}

TemplateControlKind toTemplateKind(UiControlKind ck, TemplateControlKind fallback) noexcept {
    switch (ck) {
    case UiControlKind::button:
    case UiControlKind::repeat_button:
    case UiControlKind::hyperlink:
    case UiControlKind::expander:
    case UiControlKind::combo_box:
    case UiControlKind::date_picker:
    case UiControlKind::time_picker:
    case UiControlKind::color_picker:
    case UiControlKind::font_picker:
    case UiControlKind::breadcrumb:
        return TemplateControlKind::button;
    case UiControlKind::toggle_button:
    case UiControlKind::check_box:
    case UiControlKind::radio_button:
        return TemplateControlKind::check_box;
    case UiControlKind::text_box:
    case UiControlKind::password_box:
    case UiControlKind::search_box:
    case UiControlKind::numeric_up_down:
        return TemplateControlKind::text_box;
    case UiControlKind::slider:
    case UiControlKind::range_slider:
    case UiControlKind::progress_bar:
    case UiControlKind::spinner:
        return TemplateControlKind::progress_bar;
    case UiControlKind::tab_control:
        return TemplateControlKind::tab_item;
    case UiControlKind::panel:
    case UiControlKind::separator:
    case UiControlKind::image:
    case UiControlKind::icon:
    case UiControlKind::list_box:
    case UiControlKind::tree_view:
    case UiControlKind::data_grid:
    case UiControlKind::property_grid:
    case UiControlKind::calendar:
        return TemplateControlKind::card_panel;
    default:
        return fallback;
    }
}

LayoutKind toLayoutKind(UiLayoutMode mode, LayoutKind current) noexcept {
    if (current != LayoutKind::leaf) return current;
    switch (mode) {
    case UiLayoutMode::flow_row:
    case UiLayoutMode::split_view:
    case UiLayoutMode::dock_panel:
        return LayoutKind::row;
    case UiLayoutMode::grid:
    case UiLayoutMode::uniform_grid:
        return LayoutKind::grid;
    case UiLayoutMode::flex_row:
    case UiLayoutMode::wrap_panel:
        return LayoutKind::flex_row;
    case UiLayoutMode::flex_column:
        return LayoutKind::flex_column;
    case UiLayoutMode::flow_column:
    case UiLayoutMode::scroll_view:
    case UiLayoutMode::overlay_panel:
    case UiLayoutMode::absolute_canvas:
    default:
        return LayoutKind::column;
    }
}

SemanticRole toSemanticRole(const UiElementSpec& spec) noexcept {
    switch (effectiveControlKind(spec)) {
    case UiControlKind::button:
    case UiControlKind::toggle_button:
    case UiControlKind::repeat_button:
    case UiControlKind::check_box:
    case UiControlKind::radio_button:
    case UiControlKind::hyperlink:
    case UiControlKind::expander:
        return SemanticRole::button;
    case UiControlKind::text_box:
    case UiControlKind::password_box:
    case UiControlKind::search_box:
    case UiControlKind::numeric_up_down:
    case UiControlKind::code_editor:
    case UiControlKind::rich_text_editor:
        return SemanticRole::text_input;
    case UiControlKind::list_box:
    case UiControlKind::combo_box:
        return SemanticRole::list;
    case UiControlKind::tree_view:
        return SemanticRole::tree;
    case UiControlKind::property_grid:
    case UiControlKind::data_grid:
    case UiControlKind::table_editor:
        return SemanticRole::property_grid;
    case UiControlKind::tab_control:
        return SemanticRole::tab;
    default:
        return SemanticRole::group;
    }
}

TemplateControlKind tagToControlKind(std::string_view tag) noexcept {
    if (tag == "Button") return TemplateControlKind::button;
    if (tag == "CheckBox" || tag == "ToggleButton") return TemplateControlKind::check_box;
    if (tag == "TextBox" || tag == "TextInput" || tag == "PasswordBox") return TemplateControlKind::text_box;
    if (tag == "ProgressBar") return TemplateControlKind::progress_bar;
    if (tag == "MenuItem") return TemplateControlKind::menu_item;
    if (tag == "TabItem") return TemplateControlKind::tab_item;
    if (tag == "Dialog") return TemplateControlKind::dialog_surface;
    return TemplateControlKind::card_panel;
}

bool containsPoint(const LayoutRect& r, double x, double y) noexcept {
    return x >= r.x && y >= r.y && x < (r.x + r.width) && y < (r.y + r.height);
}

struct ElementRecord {
    UiElementSpec spec;
    std::uint64_t stable_key{0};
    SemanticNodeId semantic_id{0};
    ComponentHandle handle{};
    LayoutRect arranged_bounds{};
    std::unordered_map<std::string, StateValue> properties;
};

struct BindingEntry {
    std::string element_id;
    std::string prop_name;
    std::string field_name;
    BindingMode mode{BindingMode::one_way};
};

struct OverlayEntry {
    UiOverlaySurfaceSpec spec;
    LayoutRect bounds{};
    std::size_t selected_index{0};
    std::string previous_focus_id;
};

LayoutRect computeClampedOverlayBounds(const UiOverlaySurfaceSpec& spec, LayoutSize viewport) noexcept {
    const double w = std::max(1.0, std::min(spec.preferred_size.width, viewport.width > 0.0 ? viewport.width : spec.preferred_size.width));
    const double h = std::max(1.0, std::min(spec.preferred_size.height, viewport.height > 0.0 ? viewport.height : spec.preferred_size.height));
    double x = spec.anchor.x;
    double y = spec.anchor.y + spec.anchor.height;
    if (viewport.width > 0.0 && x + w > viewport.width) {
        // 오른쪽 경계 초과 시 앵커 왼쪽으로 반전 후 클램프.
        x = std::clamp(spec.anchor.x + spec.anchor.width - w, 0.0, std::max(0.0, viewport.width - w));
    }
    if (viewport.height > 0.0 && y + h > viewport.height) {
        // 아래쪽 경계 초과 시 앵커 위쪽으로 반전 후 클램프.
        y = std::clamp(spec.anchor.y - h, 0.0, std::max(0.0, viewport.height - h));
    }
    return LayoutRect{std::max(0.0, x), std::max(0.0, y), w, h};
}

} // namespace

PropertyMetadataRegistry::PropertyMetadataRegistry() {
    (void)registerProperty({"text", StateType::text, StateValue{std::string{}}, false, true, false});
    (void)registerProperty({"enabled", StateType::boolean, StateValue{true}, false, true, true});
    (void)registerProperty({"checked", StateType::boolean, StateValue{false}, false, true, false});
    (void)registerProperty({"expanded", StateType::boolean, StateValue{false}, true, true, false});
    (void)registerProperty({"numeric_value", StateType::number, StateValue{0.0}, false, true, false});
    (void)registerProperty({"selected_index", StateType::integer, StateValue{std::int64_t{0}}, false, true, false});
    (void)registerProperty({"progress", StateType::number, StateValue{0.0}, false, true, false});
    (void)registerProperty({"width", StateType::number, StateValue{120.0}, true, true, false});
    (void)registerProperty({"height", StateType::number, StateValue{36.0}, true, true, false});
}

Result<void> PropertyMetadataRegistry::registerProperty(PropertyMetadata meta) {
    if (meta.name.empty()) return std::unexpected(ErrorCode::invalid_argument);
    props_[meta.name] = std::move(meta);
    return {};
}

std::optional<PropertyMetadata> PropertyMetadataRegistry::find(std::string_view name) const {
    if (const auto it = props_.find(std::string(name)); it != props_.end()) return it->second;
    return std::nullopt;
}

struct UiControlHost::Impl {
    std::shared_ptr<ThemeManager> theme_manager;
    std::shared_ptr<ControlTemplateRegistry> templates;
    std::unique_ptr<ComponentTree> tree;
    std::unique_ptr<SemanticTree> semantic;
    PropertyMetadataRegistry prop_registry;

    std::vector<ElementRecord> elements;
    std::unordered_map<std::string, std::size_t> id_index;
    std::vector<BindingEntry> bindings;
    std::vector<OverlayEntry> overlays;
    std::unordered_map<std::string, std::vector<std::pair<UiEventKind, UiEventHandler>>> handlers;
    std::unordered_map<std::string, UiCustomDrawCallback> custom_draws;
    std::optional<CompiledGxmlPackage> active_style_pkg;

    std::uint64_t next_key{1};
    double dpi_scale{1.0};
    bool layout_dirty{true};
    bool render_dirty{true};
    LayoutSize last_viewport{0.0, 0.0};
    LayoutFrame cached_layout{};
    std::uint64_t layout_passes{0};

    std::string hovered_id;
    std::string pressed_id;
    std::string focused_id;
    std::string captured_id;

    void rebuildIndex() {
        id_index.clear();
        for (std::size_t i = 0; i < elements.size(); ++i) {
            id_index[elements[i].spec.id] = i;
        }
    }

    ElementRecord* findElem(std::string_view id) {
        const auto it = id_index.find(std::string(id));
        return (it != id_index.end()) ? &elements[it->second] : nullptr;
    }

    const ElementRecord* findElem(std::string_view id) const {
        const auto it = id_index.find(std::string(id));
        return (it != id_index.end()) ? &elements[it->second] : nullptr;
    }

    void emit(const UiEvent& ev) {
        const auto it = handlers.find(ev.element_id);
        if (it == handlers.end()) return;
        // 콜백 중 핸들러 변경에 안전하도록 복사본 순회.
        auto copy = it->second;
        for (const auto& [kind, fn] : copy) {
            if (kind == ev.kind && fn) fn(ev);
        }
    }

    Result<void> syncComponentTree() {
        if (elements.empty()) return {};
        std::vector<ComponentSpec> specs;
        specs.reserve(elements.size());
        for (const auto& elem : elements) {
            ComponentSpec cs{};
            cs.type = static_cast<ComponentType>(static_cast<std::uint32_t>(elem.spec.kind) + 1u);
            cs.key = elem.stable_key;
            if (!elem.spec.parent_id.empty()) {
                if (const auto* parent = findElem(elem.spec.parent_id)) {
                    cs.parent_index = static_cast<std::size_t>(parent - elements.data());
                }
            }
            specs.push_back(cs);
        }
        auto rev = tree->commit(specs);
        if (!rev) return std::unexpected(rev.error());
        auto snap = tree->snapshot();
        if (!snap || snap->components.size() != elements.size()) {
            return std::unexpected(ErrorCode::evaluation_failed);
        }
        for (std::size_t i = 0; i < elements.size(); ++i) {
            elements[i].handle = snap->components[i].handle;
        }
        return {};
    }

    void syncSemanticNode(const ElementRecord& elem) {
        SemanticNodeSpec s{};
        s.id = elem.semantic_id;
        if (!elem.spec.parent_id.empty()) {
            if (const auto* p = findElem(elem.spec.parent_id)) {
                s.parent_id = p->semantic_id;
            }
        }
        s.component = elem.handle;
        s.role = toSemanticRole(elem.spec);
        s.name = elem.spec.text.empty() ? elem.spec.id : elem.spec.text;
        s.bounds = elem.arranged_bounds;
        SemanticState st = SemanticState::none;
        if (elem.spec.enabled) st = st | SemanticState::enabled;
        if (elem.spec.id == focused_id) st = st | SemanticState::focused;
        if (elem.spec.checked) st = st | SemanticState::checked;
        if (effectiveControlKind(elem.spec) == UiControlKind::expander) {
            st = st | (elem.spec.expanded ? SemanticState::expanded : SemanticState::collapsed);
        }
        s.state = st;
        s.actions = elem.spec.focusable
            ? (SemanticAction::focus | SemanticAction::invoke)
            : SemanticAction::none;
        (void)semantic->upsertNode(s);
    }

    ThemeControlState computeVisualState(const ElementRecord& elem) const noexcept {
        if (!elem.spec.enabled) return ThemeControlState::disabled;
        if (elem.spec.id == pressed_id) return ThemeControlState::pressed;
        if (elem.spec.id == hovered_id) return ThemeControlState::hover;
        if (elem.spec.id == focused_id) return ThemeControlState::focused;
        if (elem.spec.checked) return ThemeControlState::checked;
        return ThemeControlState::normal;
    }
};

UiControlHost::UiControlHost(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
UiControlHost::~UiControlHost() noexcept = default;

Result<std::unique_ptr<UiControlHost>> UiControlHost::create(
    std::shared_ptr<ThemeManager> theme_manager,
    std::shared_ptr<ControlTemplateRegistry> templates) {
    if (!theme_manager || !templates) return std::unexpected(ErrorCode::invalid_argument);
    auto tree = ComponentTree::create();
    auto sem = SemanticTree::create();
    if (!tree || !sem) return std::unexpected(ErrorCode::out_of_memory);
    auto impl = std::make_unique<Impl>();
    impl->theme_manager = std::move(theme_manager);
    impl->templates = std::move(templates);
    impl->tree = std::move(*tree);
    impl->semantic = std::move(*sem);
    return std::unique_ptr<UiControlHost>(new UiControlHost(std::move(impl)));
}

PropertyMetadataRegistry& UiControlHost::propertyRegistry() noexcept {
    return impl_->prop_registry;
}

Result<ComponentHandle> UiControlHost::createElement(UiElementSpec spec) {
    if (spec.id.empty() || impl_->id_index.contains(spec.id)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!spec.parent_id.empty() && !impl_->id_index.contains(spec.parent_id)) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    ElementRecord rec{};
    rec.spec = std::move(spec);
    rec.stable_key = impl_->next_key++;
    rec.semantic_id = static_cast<SemanticNodeId>(rec.stable_key);
    rec.properties["text"] = StateValue{rec.spec.text};
    rec.properties["enabled"] = StateValue{rec.spec.enabled};
    rec.properties["checked"] = StateValue{rec.spec.checked};
    rec.properties["expanded"] = StateValue{rec.spec.expanded};
    rec.properties["numeric_value"] = StateValue{rec.spec.numeric_value};
    rec.properties["selected_index"] = StateValue{static_cast<std::int64_t>(rec.spec.selected_index)};
    rec.properties["progress"] = StateValue{rec.spec.progress};

    impl_->elements.push_back(std::move(rec));
    impl_->rebuildIndex();

    if (auto sync = impl_->syncComponentTree(); !sync) {
        impl_->elements.pop_back();
        impl_->rebuildIndex();
        return std::unexpected(sync.error());
    }
    impl_->syncSemanticNode(impl_->elements.back());
    impl_->layout_dirty = true;
    impl_->render_dirty = true;
    return impl_->elements.back().handle;
}

Result<void> UiControlHost::destroyElement(std::string_view id) {
    const auto* target = impl_->findElem(id);
    if (!target) return std::unexpected(ErrorCode::stale_handle);

    // 서브트리 전체 수집 후 원자적 제거.
    std::vector<std::string> to_remove = {std::string(id)};
    for (std::size_t i = 0; i < to_remove.size(); ++i) {
        for (const auto& elem : impl_->elements) {
            if (elem.spec.parent_id == to_remove[i]) {
                to_remove.push_back(elem.spec.id);
            }
        }
    }
    auto isRemoved = [&](std::string_view eid) {
        return std::find(to_remove.begin(), to_remove.end(), eid) != to_remove.end();
    };

    for (const auto& elem : impl_->elements) {
        if (isRemoved(elem.spec.id)) {
            (void)impl_->semantic->removeNode(elem.semantic_id);
            impl_->handlers.erase(elem.spec.id);
        }
    }
    if (isRemoved(impl_->hovered_id)) impl_->hovered_id.clear();
    if (isRemoved(impl_->pressed_id)) impl_->pressed_id.clear();
    if (isRemoved(impl_->focused_id)) {
        impl_->focused_id.clear();
        impl_->semantic->clearFocus();
    }
    if (isRemoved(impl_->captured_id)) impl_->captured_id.clear();

    std::erase_if(impl_->bindings, [&](const BindingEntry& b) { return isRemoved(b.element_id); });
    std::erase_if(impl_->elements, [&](const ElementRecord& e) { return isRemoved(e.spec.id); });
    impl_->rebuildIndex();

    if (!impl_->elements.empty()) {
        if (auto sync = impl_->syncComponentTree(); !sync) return sync;
    }
    impl_->layout_dirty = true;
    impl_->render_dirty = true;
    return {};
}

std::size_t UiControlHost::elementCount() const noexcept {
    return impl_->elements.size();
}

std::optional<ComponentHandle> UiControlHost::componentHandleOf(std::string_view id) const {
    if (const auto* e = impl_->findElem(id)) return e->handle;
    return std::nullopt;
}

Result<void> UiControlHost::setProperty(std::string_view id, std::string_view prop_name, StateValue value) {
    auto* elem = impl_->findElem(id);
    if (!elem) return std::unexpected(ErrorCode::stale_handle);
    const auto meta = impl_->prop_registry.find(prop_name);
    if (meta) {
        if (meta->affects_layout) impl_->layout_dirty = true;
        if (meta->affects_render) impl_->render_dirty = true;
    } else {
        impl_->render_dirty = true;
    }

    elem->properties[std::string(prop_name)] = value;
    if (prop_name == "text") {
        if (const auto* s = std::get_if<std::string>(&value)) elem->spec.text = *s;
    } else if (prop_name == "class" || prop_name == "class_name") {
        if (const auto* s = std::get_if<std::string>(&value)) elem->spec.class_name = *s;
    } else if (prop_name == "enabled") {
        if (const auto* b = std::get_if<bool>(&value)) elem->spec.enabled = *b;
    } else if (prop_name == "checked") {
        if (const auto* b = std::get_if<bool>(&value)) elem->spec.checked = *b;
    } else if (prop_name == "expanded") {
        if (const auto* b = std::get_if<bool>(&value)) elem->spec.expanded = *b;
    } else if (prop_name == "numeric_value") {
        if (const auto* d = std::get_if<double>(&value)) {
            elem->spec.numeric_value = std::clamp(*d, elem->spec.min_value, elem->spec.max_value);
            const double span = elem->spec.max_value - elem->spec.min_value;
            if (span > 0.0) {
                elem->spec.progress = (elem->spec.numeric_value - elem->spec.min_value) / span;
                elem->properties["progress"] = StateValue{elem->spec.progress};
            }
        }
    } else if (prop_name == "selected_index") {
        if (const auto* idx = std::get_if<std::int64_t>(&value); idx && *idx >= 0) {
            elem->spec.selected_index = static_cast<std::size_t>(*idx);
        }
    } else if (prop_name == "progress") {
        if (const auto* d = std::get_if<double>(&value)) elem->spec.progress = *d;
    } else if (prop_name == "width") {
        if (const auto* d = std::get_if<double>(&value)) elem->spec.layout_style.preferred_width = *d;
    } else if (prop_name == "height") {
        if (const auto* d = std::get_if<double>(&value)) elem->spec.layout_style.preferred_height = *d;
    }
    impl_->syncSemanticNode(*elem);
    return {};
}

Result<StateValue> UiControlHost::getProperty(std::string_view id, std::string_view prop_name) const {
    const auto* elem = impl_->findElem(id);
    if (!elem) return std::unexpected(ErrorCode::stale_handle);
    if (const auto it = elem->properties.find(std::string(prop_name)); it != elem->properties.end()) {
        return it->second;
    }
    if (const auto meta = impl_->prop_registry.find(prop_name)) {
        return meta->default_value;
    }
    return std::unexpected(ErrorCode::invalid_argument);
}

Result<void> UiControlHost::bindProperty(
    std::string_view element_id,
    std::string_view prop_name,
    std::string_view field_name,
    BindingMode mode) {
    if (!impl_->findElem(element_id) || prop_name.empty() || field_name.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    impl_->bindings.push_back(BindingEntry{
        std::string(element_id), std::string(prop_name), std::string(field_name), mode});
    return {};
}

Result<std::size_t> UiControlHost::notifyFieldChanged(std::string_view field_name, const StateValue& value) {
    std::size_t updated = 0;
    for (const auto& b : impl_->bindings) {
        if (b.field_name == field_name) {
            if (auto res = setProperty(b.element_id, b.prop_name, value); res) {
                ++updated;
            }
        }
    }
    return updated;
}

Result<std::size_t> UiControlHost::mountGxmlPackage(
    const CompiledGxmlPackage& pkg,
    const std::unordered_map<std::string, bool>& bool_flags,
    const std::unordered_map<std::string, std::vector<std::string>>& repeat_lists) {
    auto eval = evaluateGxmlTemplates(pkg, bool_flags, repeat_lists, impl_->theme_manager->activeTheme());
    if (!eval) return std::unexpected(eval.error());

    auto parseAttrDouble = [](const std::unordered_map<std::string, std::string>& attrs,
                              const char* key) -> std::optional<double> {
        const auto it = attrs.find(key);
        if (it == attrs.end() || it->second.empty()) return std::nullopt;
        try {
            const double v = std::stod(it->second);
            return std::isfinite(v) && v > 0.0 ? std::optional<double>{v} : std::nullopt;
        } catch (...) {
            return std::nullopt;
        }
    };

    const ThemeProfile active_theme = impl_->theme_manager->activeTheme();
    std::string fallback_root_id;
    std::size_t created = 0;
    for (const auto& node : *eval) {
        const GcssResolvedStyle gcss_style = resolveGcssStyle(
            pkg, node.tag, node.id, node.class_name, GcssPseudoState::none, active_theme);

        UiElementSpec spec{};
        spec.id = node.id;
        spec.parent_id = !node.parent_id.empty() ? node.parent_id : fallback_root_id;
        spec.kind = tagToControlKind(node.tag);
        spec.class_name = node.class_name;
        spec.text = node.resolved_text;
        const bool is_root = spec.parent_id.empty();
        const bool is_container = (spec.kind == TemplateControlKind::card_panel);
        if (auto w = parseAttrDouble(node.attributes, "width")) {
            spec.layout_style.preferred_width = *w;
        } else if (!is_root) {
            spec.layout_style.preferred_width = 180.0;
        }
        if (auto h = parseAttrDouble(node.attributes, "height")) {
            spec.layout_style.preferred_height = *h;
        } else if (!is_root) {
            spec.layout_style.preferred_height = 36.0;
        }
        if (is_root || is_container) {
            const auto ori = node.attributes.find("orientation");
            spec.layout_mode = (ori != node.attributes.end() && ori->second == "horizontal")
                ? UiLayoutMode::flow_row
                : UiLayoutMode::flow_column;
            spec.layout_style.kind = (spec.layout_mode == UiLayoutMode::flow_row) ? LayoutKind::row : LayoutKind::column;
            spec.layout_style.gap = 8.0;
            spec.layout_style.padding = LayoutInsets{8.0, 8.0, 8.0, 8.0};
            if (is_root) spec.focusable = false;
        }
        // GCSS 확장 레이아웃 속성(width/height/min/max/margin/padding/gap/flex_grow) 실제 반영.
        applyGcssStyleToLayout(gcss_style, spec.layout_style);

        const std::string elem_id = spec.id;
        const std::string elem_text = spec.text;
        auto h = createElement(std::move(spec));
        if (!h) return std::unexpected(h.error());

        // GCSS 시각 속성(Gradient/Shadow/Background/Border/FontSize/Color) 실제 DisplayList 렌더링 연결.
        if (gcss_style.has_explicit_visual) {
            setCustomDrawCallback(elem_id, [st = gcss_style, txt = elem_text](
                                               const UiCustomDrawContext& ctx, std::vector<DrawCommand>& out) {
                const LayoutRect b = ctx.local_bounds;
                if (b.width <= 0.0 || b.height <= 0.0) return;
                if (st.extended.shadow_color && st.extended.shadow_radius && *st.extended.shadow_radius > 0.0) {
                    out.push_back(DropShadow{
                        LayoutRect{b.x + 2.0, b.y + 2.0, std::max(1.0, b.width - 4.0), std::max(1.0, b.height - 4.0)},
                        *st.extended.shadow_color,
                        *st.extended.shadow_radius,
                    });
                }
                if (st.extended.gradient_start && st.extended.gradient_end) {
                    out.push_back(LinearGradient{b, *st.extended.gradient_start, *st.extended.gradient_end, GradientAxis::horizontal});
                } else {
                    out.push_back(FillRect{b, st.background});
                }
                if (st.extended.border_color) {
                    const double bw = std::max(1.0, st.extended.border_width.value_or(1.0));
                    out.push_back(FillRect{LayoutRect{b.x, b.y, b.width, bw}, *st.extended.border_color});
                    out.push_back(FillRect{LayoutRect{b.x, b.y + std::max(0.0, b.height - bw), b.width, bw}, *st.extended.border_color});
                    out.push_back(FillRect{LayoutRect{b.x, b.y, bw, b.height}, *st.extended.border_color});
                    out.push_back(FillRect{LayoutRect{b.x + std::max(0.0, b.width - bw), b.y, bw, b.height}, *st.extended.border_color});
                }
                if (!txt.empty()) {
                    const double fs = st.extended.font_size.value_or(13.0);
                    out.push_back(DrawText{
                        LayoutRect{b.x + 6.0, b.y + 4.0, std::max(1.0, b.width - 12.0), std::max(1.0, b.height - 8.0)},
                        ctx.font, fs, txt, st.color,
                    });
                }
            });
        }
        if (fallback_root_id.empty()) fallback_root_id = node.id;
        ++created;
    }
    return created;
}

void UiControlHost::setActiveStylePackage(CompiledGxmlPackage pkg) {
    impl_->active_style_pkg = std::move(pkg);
    impl_->render_dirty = true;
}

void UiControlHost::clearActiveStylePackage() noexcept {
    impl_->active_style_pkg.reset();
    impl_->render_dirty = true;
}

Result<void> UiControlHost::setDpiScale(double dpi_scale) {
    if (!std::isfinite(dpi_scale) || dpi_scale < 0.5 || dpi_scale > 4.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (impl_->dpi_scale != dpi_scale) {
        impl_->dpi_scale = dpi_scale;
        impl_->layout_dirty = true;
        impl_->render_dirty = true;
    }
    return {};
}

double UiControlHost::dpiScale() const noexcept {
    return impl_->dpi_scale;
}

Result<LayoutFrame> UiControlHost::layout(LayoutSize viewport) {
    if (!std::isfinite(viewport.width) || !std::isfinite(viewport.height) ||
        viewport.width <= 0.0 || viewport.height <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!impl_->layout_dirty &&
        impl_->last_viewport.width == viewport.width &&
        impl_->last_viewport.height == viewport.height) {
        return impl_->cached_layout;
    }
    if (impl_->elements.empty()) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    auto snap = impl_->tree->snapshot();
    if (!snap) return std::unexpected(snap.error());

    std::vector<LayoutNode> lnodes;
    lnodes.reserve(impl_->elements.size());
    for (std::size_t i = 0; i < impl_->elements.size(); ++i) {
        LayoutNode ln{};
        ln.component = impl_->elements[i].handle;
        ln.style = impl_->elements[i].spec.layout_style;
        if (i == 0 || effectiveControlKind(impl_->elements[i].spec) == UiControlKind::panel) {
            ln.style.kind = toLayoutKind(impl_->elements[i].spec.layout_mode, ln.style.kind);
        }
        if (i == 0) {
            if (!ln.style.preferred_width) ln.style.preferred_width = viewport.width;
            if (!ln.style.preferred_height) ln.style.preferred_height = viewport.height;
        }
        lnodes.push_back(ln);
    }
    auto measured = measureLayout(*snap, lnodes);
    if (!measured) return std::unexpected(measured.error());
    auto arranged = arrangeLayout(*measured);
    if (!arranged) return std::unexpected(arranged.error());

    const auto boxes = arranged->boxes();
    std::unordered_map<std::uint64_t, const LayoutBox*> box_by_gen;
    box_by_gen.reserve(boxes.size());
    for (const auto& box : boxes) {
        box_by_gen[box.component.generation()] = &box;
    }
    for (auto& elem : impl_->elements) {
        if (const auto it = box_by_gen.find(elem.handle.generation());
            it != box_by_gen.end() && it->second->component == elem.handle) {
            elem.arranged_bounds = it->second->bounds;
        }
        impl_->syncSemanticNode(elem);
    }
    impl_->cached_layout = *arranged;
    impl_->last_viewport = viewport;
    impl_->layout_dirty = false;
    ++impl_->layout_passes;
    return impl_->cached_layout;
}

std::uint64_t UiControlHost::layoutPassCount() const noexcept {
    return impl_->layout_passes;
}

std::optional<LayoutRect> UiControlHost::elementBounds(std::string_view id) const {
    if (const auto* elem = impl_->findElem(id)) {
        return elem->arranged_bounds;
    }
    return std::nullopt;
}

void UiControlHost::setCustomDrawCallback(std::string_view element_id, UiCustomDrawCallback callback) {
    if (callback) {
        impl_->custom_draws[std::string(element_id)] = std::move(callback);
    } else {
        impl_->custom_draws.erase(std::string(element_id));
    }
    impl_->render_dirty = true;
}

Result<DisplayList> UiControlHost::buildDisplayListForViewport(LayoutSize viewport, FontId font_id) {
    auto frame = layout(viewport);
    if (!frame) return std::unexpected(frame.error());

    const ThemeProfile active = impl_->theme_manager->activeTheme();
    std::optional<GcssStyleEngine> gcss_engine;
    if (impl_->active_style_pkg) {
        gcss_engine.emplace();
        gcss_engine->setTheme(active);
        gcss_engine->setMediaEnvironment(GcssMediaEnvironment{
            viewport.width, viewport.height, active.variant == ThemeVariant::dark,
            impl_->theme_manager->density(), impl_->dpi_scale});
        gcss_engine->setPackage(*impl_->active_style_pkg);
    }

    auto controlKindToGcssTag = [](UiControlKind ck) noexcept -> const char* {
        switch (ck) {
        case UiControlKind::button:
        case UiControlKind::toggle_button:
        case UiControlKind::repeat_button: return "Button";
        case UiControlKind::text_box:
        case UiControlKind::password_box:
        case UiControlKind::search_box: return "TextBox";
        case UiControlKind::check_box:
        case UiControlKind::radio_button: return "CheckBox";
        case UiControlKind::slider:
        case UiControlKind::range_slider: return "Slider";
        case UiControlKind::combo_box: return "ComboBox";
        case UiControlKind::data_grid: return "DataGrid";
        case UiControlKind::tree_view: return "TreeView";
        default: return "Panel";
        }
    };

    std::vector<std::vector<DrawCommand>> draw_storage;
    draw_storage.reserve(impl_->elements.size());
    std::vector<RenderNode> rnodes;
    rnodes.reserve(impl_->elements.size());
    for (const auto& elem : impl_->elements) {
        const UiControlKind ck = effectiveControlKind(elem.spec);
        const LayoutRect local_bounds{0.0, 0.0, elem.arranged_bounds.width, elem.arranged_bounds.height};
        const ThemeControlState visual_state = impl_->computeVisualState(elem);
        if (const auto custom_it = impl_->custom_draws.find(elem.spec.id); custom_it != impl_->custom_draws.end()) {
            std::vector<DrawCommand> custom_cmds;
            UiCustomDrawContext cctx{};
            cctx.element_id = elem.spec.id;
            cctx.local_bounds = local_bounds;
            cctx.theme = &active;
            cctx.state = visual_state;
            cctx.font = font_id;
            custom_it->second(cctx, custom_cmds);
            draw_storage.push_back(std::move(custom_cmds));
            rnodes.push_back(RenderNode{elem.handle, true, draw_storage.back(), {}});
            continue;
        }
        if (gcss_engine && local_bounds.width > 0.0 && local_bounds.height > 0.0) {
            GcssMatchContext mctx;
            mctx.target.tag = controlKindToGcssTag(ck);
            mctx.target.id = elem.spec.id;
            if (!elem.spec.class_name.empty()) mctx.target.classes.push_back(elem.spec.class_name);
            if (!elem.spec.enabled) mctx.target.pseudos.push_back(GcssPseudoState::disabled);
            if (visual_state == ThemeControlState::hover) mctx.target.pseudos.push_back(GcssPseudoState::hover);
            if (visual_state == ThemeControlState::pressed) mctx.target.pseudos.push_back(GcssPseudoState::active);
            if (visual_state == ThemeControlState::focused) {
                mctx.target.pseudos.push_back(GcssPseudoState::focus);
                mctx.target.pseudos.push_back(GcssPseudoState::focus_visible);
            }
            if (elem.spec.checked) mctx.target.pseudos.push_back(GcssPseudoState::checked);

            if (auto st = gcss_engine->resolveNode(elem.spec.id, mctx); st && st->has_explicit_visual) {
                std::vector<DrawCommand> gcmds;
                gcmds.push_back(FillRect{local_bounds, st->background});
                const double bw = st->extended.border_width.value_or(1.0);
                const RenderColor bc = st->extended.border_color.value_or(
                    visual_state == ThemeControlState::focused ? active.colors.focus_ring : active.colors.border);
                if (bw > 0.0) {
                    gcmds.push_back(FillRect{LayoutRect{0.0, 0.0, local_bounds.width, bw}, bc});
                    gcmds.push_back(FillRect{LayoutRect{0.0, std::max(0.0, local_bounds.height - bw), local_bounds.width, bw}, bc});
                    gcmds.push_back(FillRect{LayoutRect{0.0, 0.0, bw, local_bounds.height}, bc});
                    gcmds.push_back(FillRect{LayoutRect{std::max(0.0, local_bounds.width - bw), 0.0, bw, local_bounds.height}, bc});
                }
                if (!elem.spec.text.empty()) {
                    gcmds.push_back(DrawText{
                        LayoutRect{6.0, 4.0, std::max(1.0, local_bounds.width - 12.0), std::max(1.0, local_bounds.height - 8.0)},
                        font_id, st->extended.font_size.value_or(13.0), elem.spec.text, st->color});
                }
                draw_storage.push_back(std::move(gcmds));
                rnodes.push_back(RenderNode{elem.handle, true, draw_storage.back(), {}});
                continue;
            }
        }
        ControlTemplateRenderContext ctx{};
        ctx.kind = toTemplateKind(ck, elem.spec.kind);
        ctx.bounds = local_bounds;
        if (ck == UiControlKind::password_box) {
            ctx.label = std::string(elem.spec.text.size(), '*');
        } else if ((ck == UiControlKind::combo_box || ck == UiControlKind::list_box || ck == UiControlKind::tab_control) &&
                   elem.spec.selected_index < elem.spec.items.size()) {
            ctx.label = elem.spec.items[elem.spec.selected_index];
        } else if (ck == UiControlKind::numeric_up_down) {
            ctx.label = std::to_string(static_cast<long long>(std::llround(elem.spec.numeric_value)));
        } else {
            ctx.label = elem.spec.text;
        }
        ctx.icon_key = elem.spec.icon_name;
        ctx.state = visual_state;
        ctx.checked = elem.spec.checked || (ck == UiControlKind::expander && elem.spec.expanded);
        ctx.progress_ratio = elem.spec.progress;
        ctx.font = font_id;
        auto draws = impl_->templates->renderControl(
            active, ctx, "graphics.icons.default", ThemeDensity::comfortable, EffectQuality::high);
        if (!draws) return std::unexpected(draws.error());
        draw_storage.push_back(std::move(*draws));
        rnodes.push_back(RenderNode{elem.handle, false, draw_storage.back(), {}});
    }
    // 활성 오버레이(메뉴·팝업·플라이아웃·토스트·커맨드 팔레트)를 최상위 Z-Order로 마지막에 합성한다.
    if (!impl_->overlays.empty() && !rnodes.empty()) {
        auto& last_draws = draw_storage.back();
        const auto& last_bounds = impl_->elements.back().arranged_bounds;
        for (const auto& ov : impl_->overlays) {
            const bool can_use_last =
                (ov.bounds.x >= last_bounds.x) && (ov.bounds.y >= last_bounds.y);
            auto& target_draws = can_use_last ? last_draws : draw_storage.front();
            const LayoutRect local_ov = can_use_last
                ? LayoutRect{ov.bounds.x - last_bounds.x, ov.bounds.y - last_bounds.y, ov.bounds.width, ov.bounds.height}
                : ov.bounds;
            target_draws.push_back(FillRect{local_ov, active.colors.surface_elevated});
            target_draws.push_back(FillRect{LayoutRect{local_ov.x, local_ov.y, local_ov.width, 3.0}, active.colors.accent});
            ControlTemplateRenderContext ov_ctx{};
            ov_ctx.kind = TemplateControlKind::button;
            ov_ctx.bounds = LayoutRect{local_ov.x + 6.0, local_ov.y + 8.0,
                                       std::max(1.0, local_ov.width - 12.0), std::min(32.0, std::max(1.0, local_ov.height - 16.0))};
            ov_ctx.label = ov.spec.items.empty()
                ? ov.spec.id
                : ov.spec.items[std::min(ov.selected_index, ov.spec.items.size() - 1u)];
            ov_ctx.state = ThemeControlState::focused;
            ov_ctx.font = font_id;
            auto ov_cmds = impl_->templates->renderControl(
                active, ov_ctx, "graphics.icons.default", ThemeDensity::comfortable, EffectQuality::high);
            if (ov_cmds) {
                target_draws.insert(target_draws.end(), ov_cmds->begin(), ov_cmds->end());
            }
        }
        rnodes.front().draws = draw_storage.front();
        rnodes.back().draws = draw_storage.back();
    }
    impl_->render_dirty = false;
    return buildDisplayList(*frame, rnodes);
}

std::optional<std::string> UiControlHost::hitTest(double x, double y) const {
    // 1) 최상위 Z-Order 오버레이 스택 우선 히트 테스트(non_interactive Tooltip은 통과).
    for (auto it = impl_->overlays.rbegin(); it != impl_->overlays.rend(); ++it) {
        if (it->spec.non_interactive) continue;
        if (containsPoint(it->bounds, x, y)) {
            return it->spec.id;
        }
        if (it->spec.modal) {
            return std::nullopt;
        }
    }
    // 2) 일반 컨트롤 역-페인트 순서 히트 테스트.
    for (auto it = impl_->elements.rbegin(); it != impl_->elements.rend(); ++it) {
        if (containsPoint(it->arranged_bounds, x, y)) {
            return it->spec.id;
        }
    }
    return std::nullopt;
}

void UiControlHost::onEvent(std::string_view element_id, UiEventKind kind, UiEventHandler handler) {
    impl_->handlers[std::string(element_id)].emplace_back(kind, std::move(handler));
}

Result<void> UiControlHost::dispatchPointerMove(double x, double y) {
    const std::string target_id = !impl_->captured_id.empty()
        ? impl_->captured_id
        : hitTest(x, y).value_or(std::string{});
    if (target_id != impl_->hovered_id) {
        if (!impl_->hovered_id.empty()) {
            impl_->emit(UiEvent{UiEventKind::hover_leave, impl_->hovered_id, x, y, 0, KeyModifiers::none, std::nullopt});
        }
        impl_->hovered_id = target_id;
        if (!impl_->hovered_id.empty()) {
            impl_->emit(UiEvent{UiEventKind::hover_enter, impl_->hovered_id, x, y, 0, KeyModifiers::none, std::nullopt});
        }
        impl_->render_dirty = true;
    }
    if (!target_id.empty()) {
        impl_->emit(UiEvent{UiEventKind::pointer_move, target_id, x, y, 0, KeyModifiers::none, std::nullopt});
    }
    return {};
}

Result<void> UiControlHost::dispatchPointerDown(double x, double y) {
    // 최상위 오버레이가 열려 있는 경우 내부 클릭 처리 또는 외부 클릭(Outside Click) 닫기.
    if (!impl_->overlays.empty()) {
        auto& top = impl_->overlays.back();
        if (!top.spec.non_interactive) {
            if (containsPoint(top.bounds, x, y)) {
                const std::string ov_id = top.spec.id;
                std::optional<StateValue> val;
                if (!top.spec.items.empty()) {
                    const double row_h = top.bounds.height / static_cast<double>(top.spec.items.size());
                    const auto idx = std::min<std::size_t>(
                        top.spec.items.size() - 1u,
                        static_cast<std::size_t>(std::max(0.0, (y - top.bounds.y) / std::max(1.0, row_h))));
                    top.selected_index = idx;
                    val = StateValue{top.spec.items[idx]};
                }
                impl_->emit(UiEvent{UiEventKind::click, ov_id, x, y, 0, KeyModifiers::none, val});
                return {};
            }
            if (top.spec.dismiss_on_outside_click) {
                const bool was_modal = top.spec.modal;
                (void)closeTopOverlay();
                if (was_modal) return {};
            } else if (top.spec.modal) {
                return {};
            }
        }
    }

    const auto hit = hitTest(x, y);
    if (!hit) return {};
    auto* elem = impl_->findElem(*hit);
    if (!elem || !elem->spec.enabled) return {};
    impl_->pressed_id = elem->spec.id;
    impl_->captured_id = elem->spec.id;
    if (elem->spec.focusable) {
        (void)setFocus(elem->spec.id);
    }
    impl_->emit(UiEvent{UiEventKind::pointer_down, elem->spec.id, x, y, 0, KeyModifiers::none, std::nullopt});
    impl_->render_dirty = true;
    return {};
}

Result<void> UiControlHost::dispatchPointerUp(double x, double y) {
    const std::string active_id = impl_->captured_id;
    impl_->captured_id.clear();
    impl_->pressed_id.clear();
    impl_->render_dirty = true;

    if (active_id.empty()) return {};
    auto* elem = impl_->findElem(active_id);
    if (!elem || !elem->spec.enabled) return {};
    if (containsPoint(elem->arranged_bounds, x, y)) {
        const UiControlKind ck = effectiveControlKind(elem->spec);
        if (ck == UiControlKind::check_box || ck == UiControlKind::toggle_button) {
            elem->spec.checked = !elem->spec.checked;
            elem->properties["checked"] = StateValue{elem->spec.checked};
            impl_->syncSemanticNode(*elem);
            impl_->emit(UiEvent{UiEventKind::value_changed, elem->spec.id, x, y, 0, KeyModifiers::none, StateValue{elem->spec.checked}});
        } else if (ck == UiControlKind::radio_button) {
            for (auto& other : impl_->elements) {
                if (effectiveControlKind(other.spec) == UiControlKind::radio_button &&
                    other.spec.radio_group == elem->spec.radio_group) {
                    other.spec.checked = (other.spec.id == elem->spec.id);
                    other.properties["checked"] = StateValue{other.spec.checked};
                    impl_->syncSemanticNode(other);
                }
            }
            impl_->emit(UiEvent{UiEventKind::value_changed, elem->spec.id, x, y, 0, KeyModifiers::none, StateValue{true}});
        } else if (ck == UiControlKind::expander) {
            elem->spec.expanded = !elem->spec.expanded;
            elem->properties["expanded"] = StateValue{elem->spec.expanded};
            impl_->layout_dirty = true;
            impl_->syncSemanticNode(*elem);
            impl_->emit(UiEvent{UiEventKind::value_changed, elem->spec.id, x, y, 0, KeyModifiers::none, StateValue{elem->spec.expanded}});
        } else if (ck == UiControlKind::slider && elem->arranged_bounds.width > 0.0) {
            const double ratio = std::clamp((x - elem->arranged_bounds.x) / elem->arranged_bounds.width, 0.0, 1.0);
            elem->spec.progress = ratio;
            elem->spec.numeric_value = elem->spec.min_value + ratio * (elem->spec.max_value - elem->spec.min_value);
            elem->properties["progress"] = StateValue{elem->spec.progress};
            elem->properties["numeric_value"] = StateValue{elem->spec.numeric_value};
            impl_->emit(UiEvent{UiEventKind::value_changed, elem->spec.id, x, y, 0, KeyModifiers::none, StateValue{elem->spec.numeric_value}});
        }
        impl_->emit(UiEvent{UiEventKind::click, elem->spec.id, x, y, 0, KeyModifiers::none, std::nullopt});
    }
    return {};
}

Result<void> UiControlHost::dispatchKeyDown(KeyCode key, KeyModifiers modifiers) {
    // 최상위 오버레이 키보드 처리(Escape 닫기, Down/Up 항목 순환, Enter 실행 후 닫기).
    if (!impl_->overlays.empty()) {
        auto& top = impl_->overlays.back();
        if (!top.spec.non_interactive) {
            if (key == kEscapeKey && top.spec.dismiss_on_escape) {
                (void)closeTopOverlay();
                return {};
            }
            if (!top.spec.items.empty() && (key == kDownKey || key == kUpKey)) {
                if (key == kDownKey) top.selected_index = (top.selected_index + 1u) % top.spec.items.size();
                else top.selected_index = (top.selected_index == 0u) ? (top.spec.items.size() - 1u) : (top.selected_index - 1u);
                impl_->render_dirty = true;
                return {};
            }
            if (key == kEnterKey) {
                const std::string ov_id = top.spec.id;
                std::optional<StateValue> val;
                if (top.selected_index < top.spec.items.size()) {
                    val = StateValue{top.spec.items[top.selected_index]};
                }
                (void)closeTopOverlay();
                impl_->emit(UiEvent{UiEventKind::click, ov_id, 0.0, 0.0, key, modifiers, val});
                return {};
            }
            if (top.spec.modal) {
                return {};
            }
        }
    }

    if (key == kTabKey) {
        const bool forward = (static_cast<unsigned>(modifiers) & static_cast<unsigned>(KeyModifiers::shift)) == 0u;
        auto next = impl_->semantic->navigateFocus(forward);
        if (!next) return std::unexpected(next.error());
        if (next->has_value()) {
            for (const auto& elem : impl_->elements) {
                if (elem.semantic_id == **next) {
                    (void)setFocus(elem.spec.id);
                    break;
                }
            }
        }
        return {};
    }
    if (impl_->focused_id.empty()) return {};
    auto* elem = impl_->findElem(impl_->focused_id);
    if (!elem || !elem->spec.enabled) return {};

    const UiControlKind ck = effectiveControlKind(elem->spec);
    impl_->emit(UiEvent{UiEventKind::key_down, elem->spec.id, 0.0, 0.0, key, modifiers, std::nullopt});
    if (key == kBackspaceKey &&
        (ck == UiControlKind::text_box || ck == UiControlKind::password_box || ck == UiControlKind::search_box)) {
        if (!elem->spec.text.empty()) {
            elem->spec.text.pop_back();
            elem->properties["text"] = StateValue{elem->spec.text};
            impl_->syncSemanticNode(*elem);
            impl_->render_dirty = true;
            impl_->emit(UiEvent{UiEventKind::value_changed, elem->spec.id, 0.0, 0.0, key, modifiers, StateValue{elem->spec.text}});
        }
        return {};
    }
    if ((ck == UiControlKind::numeric_up_down || ck == UiControlKind::slider) &&
        (key == kUpKey || key == kRightKey || key == kDownKey || key == kLeftKey)) {
        const double delta = (key == kUpKey || key == kRightKey) ? elem->spec.step : -elem->spec.step;
        elem->spec.numeric_value = std::clamp(elem->spec.numeric_value + delta, elem->spec.min_value, elem->spec.max_value);
        const double span = elem->spec.max_value - elem->spec.min_value;
        elem->spec.progress = (span > 0.0) ? ((elem->spec.numeric_value - elem->spec.min_value) / span) : 0.0;
        elem->properties["numeric_value"] = StateValue{elem->spec.numeric_value};
        elem->properties["progress"] = StateValue{elem->spec.progress};
        impl_->render_dirty = true;
        impl_->emit(UiEvent{UiEventKind::value_changed, elem->spec.id, 0.0, 0.0, key, modifiers, StateValue{elem->spec.numeric_value}});
        return {};
    }
    if ((ck == UiControlKind::combo_box || ck == UiControlKind::list_box || ck == UiControlKind::tab_control) &&
        !elem->spec.items.empty() && (key == kDownKey || key == kUpKey || key == kRightKey || key == kLeftKey)) {
        const bool inc = (key == kDownKey || key == kRightKey);
        if (inc) elem->spec.selected_index = (elem->spec.selected_index + 1u) % elem->spec.items.size();
        else elem->spec.selected_index = (elem->spec.selected_index == 0u) ? (elem->spec.items.size() - 1u) : (elem->spec.selected_index - 1u);
        elem->properties["selected_index"] = StateValue{static_cast<std::int64_t>(elem->spec.selected_index)};
        impl_->render_dirty = true;
        impl_->emit(UiEvent{UiEventKind::value_changed, elem->spec.id, 0.0, 0.0, key, modifiers, StateValue{static_cast<std::int64_t>(elem->spec.selected_index)}});
        return {};
    }
    if (key == kEnterKey || key == kSpaceKey) {
        if (ck == UiControlKind::check_box || ck == UiControlKind::toggle_button) {
            elem->spec.checked = !elem->spec.checked;
            elem->properties["checked"] = StateValue{elem->spec.checked};
            impl_->syncSemanticNode(*elem);
            impl_->emit(UiEvent{UiEventKind::value_changed, elem->spec.id, 0.0, 0.0, key, modifiers, StateValue{elem->spec.checked}});
        } else if (ck == UiControlKind::expander) {
            elem->spec.expanded = !elem->spec.expanded;
            elem->properties["expanded"] = StateValue{elem->spec.expanded};
            impl_->layout_dirty = true;
            impl_->syncSemanticNode(*elem);
            impl_->emit(UiEvent{UiEventKind::value_changed, elem->spec.id, 0.0, 0.0, key, modifiers, StateValue{elem->spec.expanded}});
        }
        impl_->emit(UiEvent{UiEventKind::click, elem->spec.id, 0.0, 0.0, key, modifiers, std::nullopt});
    }
    return {};
}

Result<void> UiControlHost::dispatchTextInput(std::string_view utf8_text) {
    if (impl_->focused_id.empty() || utf8_text.empty()) return {};
    auto* elem = impl_->findElem(impl_->focused_id);
    if (!elem || !elem->spec.enabled) return {};
    impl_->emit(UiEvent{UiEventKind::text_input, elem->spec.id, 0.0, 0.0, 0, KeyModifiers::none, StateValue{std::string(utf8_text)}});
    const UiControlKind ck = effectiveControlKind(elem->spec);
    if (ck != UiControlKind::text_box && ck != UiControlKind::password_box && ck != UiControlKind::search_box) {
        impl_->render_dirty = true;
        return {};
    }
    elem->spec.text.append(utf8_text);
    elem->properties["text"] = StateValue{elem->spec.text};
    impl_->syncSemanticNode(*elem);
    impl_->render_dirty = true;
    impl_->emit(UiEvent{UiEventKind::value_changed, elem->spec.id, 0.0, 0.0, 0, KeyModifiers::none, StateValue{elem->spec.text}});
    return {};
}

Result<void> UiControlHost::setFocus(std::string_view id) {
    auto* elem = impl_->findElem(id);
    if (!elem || !elem->spec.enabled || !elem->spec.focusable) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (impl_->focused_id == elem->spec.id) return {};
    const std::string prev = impl_->focused_id;
    impl_->focused_id = elem->spec.id;
    (void)impl_->semantic->setFocus(elem->semantic_id);
    if (!prev.empty()) {
        if (auto* pe = impl_->findElem(prev)) impl_->syncSemanticNode(*pe);
        impl_->emit(UiEvent{UiEventKind::focus_lost, prev, 0.0, 0.0, 0, KeyModifiers::none, std::nullopt});
    }
    impl_->syncSemanticNode(*elem);
    impl_->emit(UiEvent{UiEventKind::focus_gained, elem->spec.id, 0.0, 0.0, 0, KeyModifiers::none, std::nullopt});
    impl_->render_dirty = true;
    return {};
}

std::string UiControlHost::focusedElementId() const {
    return impl_->focused_id;
}

std::string UiControlHost::capturedElementId() const {
    return impl_->captured_id;
}

ThemeControlState UiControlHost::visualStateOf(std::string_view id) const {
    if (const auto* elem = impl_->findElem(id)) return impl_->computeVisualState(*elem);
    return ThemeControlState::normal;
}

Result<LayoutRect> UiControlHost::openOverlay(UiOverlaySurfaceSpec spec) {
    if (spec.id.empty() || spec.preferred_size.width <= 0.0 || spec.preferred_size.height <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& ov : impl_->overlays) {
        if (ov.spec.id == spec.id) return std::unexpected(ErrorCode::invalid_argument);
    }
    const LayoutRect clamped = computeClampedOverlayBounds(spec, impl_->last_viewport);
    impl_->overlays.push_back(OverlayEntry{std::move(spec), clamped, 0u, impl_->focused_id});
    impl_->render_dirty = true;
    return clamped;
}

Result<void> UiControlHost::closeOverlay(std::string_view id) {
    const auto it = std::find_if(impl_->overlays.begin(), impl_->overlays.end(),
                                 [id](const OverlayEntry& e) { return e.spec.id == id; });
    if (it == impl_->overlays.end()) return std::unexpected(ErrorCode::stale_handle);
    const std::string restore_focus = it->previous_focus_id;
    impl_->overlays.erase(it);
    if (impl_->overlays.empty() && !restore_focus.empty()) {
        (void)setFocus(restore_focus);
    }
    impl_->render_dirty = true;
    return {};
}

bool UiControlHost::closeTopOverlay() {
    if (impl_->overlays.empty()) return false;
    const std::string restore_focus = impl_->overlays.back().previous_focus_id;
    impl_->overlays.pop_back();
    if (impl_->overlays.empty() && !restore_focus.empty()) {
        (void)setFocus(restore_focus);
    }
    impl_->render_dirty = true;
    return true;
}

std::vector<std::string> UiControlHost::openOverlayIds() const {
    std::vector<std::string> ids;
    ids.reserve(impl_->overlays.size());
    for (const auto& ov : impl_->overlays) ids.push_back(ov.spec.id);
    return ids;
}

std::optional<LayoutRect> UiControlHost::overlayBounds(std::string_view id) const {
    for (const auto& ov : impl_->overlays) {
        if (ov.spec.id == id) return ov.bounds;
    }
    return std::nullopt;
}

std::optional<std::size_t> UiControlHost::overlaySelectedIndex(std::string_view id) const {
    for (const auto& ov : impl_->overlays) {
        if (ov.spec.id == id) return ov.selected_index;
    }
    return std::nullopt;
}

SemanticSnapshot UiControlHost::semanticSnapshot() const {
    return impl_->semantic->snapshot();
}

} // namespace graphics_ui::core
