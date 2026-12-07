#include <graphics-ui/core/document.hpp>
#include <graphics-ui/core/text.hpp>

#include "document_validation.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <thread>
#include <unordered_map>
#include <unordered_set>

namespace graphics_ui::core {
namespace {
std::atomic<std::uint64_t> next_mount_namespace{1};

std::vector<ComponentSpec> specsFromSnapshot(const ComponentSnapshot& snapshot) {
    std::vector<ComponentSpec> specs;
    specs.reserve(snapshot.components.size());
    std::unordered_map<std::uint64_t, std::size_t> index_by_gen;
    index_by_gen.reserve(snapshot.components.size());
    for (std::size_t index = 0; index < snapshot.components.size(); ++index) {
        const auto& info = snapshot.components[index];
        index_by_gen.emplace(info.handle.generation(), index);
        std::optional<std::size_t> parent_index;
        if (info.parent) {
            const auto it = index_by_gen.find(info.parent->generation());
            if (it != index_by_gen.end()) parent_index = it->second;
        }
        specs.push_back({parent_index, info.type, info.key, info.visible});
    }
    return specs;
}

std::vector<ComponentSpec> specsExcludingSubtree(const ComponentSnapshot& snapshot, ComponentHandle subtree_root) {
    std::unordered_set<std::uint64_t> excluded;
    excluded.insert(subtree_root.generation());
    for (const auto& info : snapshot.components) {
        if (info.parent && excluded.contains(info.parent->generation())) {
            excluded.insert(info.handle.generation());
        }
    }

    std::vector<ComponentSpec> remaining;
    remaining.reserve(snapshot.components.size());
    std::unordered_map<std::uint64_t, std::size_t> new_index_by_gen;
    new_index_by_gen.reserve(snapshot.components.size());
    for (const auto& info : snapshot.components) {
        if (excluded.contains(info.handle.generation())) continue;
        std::optional<std::size_t> parent_index;
        if (info.parent) {
            const auto it = new_index_by_gen.find(info.parent->generation());
            if (it != new_index_by_gen.end()) parent_index = it->second;
        }
        const std::size_t new_idx = remaining.size();
        new_index_by_gen.emplace(info.handle.generation(), new_idx);
        remaining.push_back({parent_index, info.type, info.key, info.visible});
    }
    return remaining;
}

struct Failure { ErrorCode code; };

template<class T>
T checked(Result<T> result) {
    if (!result) throw Failure{result.error()};
    if constexpr (!std::is_void_v<T>) return std::move(*result);
}

void require(bool condition) {
    if (!condition) throw Failure{ErrorCode::invalid_argument};
}

template<class Function>
auto guarded(Function&& run) -> decltype(run()) {
    try { return run(); }
    catch (const Failure& failure) { return std::unexpected(failure.code); }
    catch (const std::bad_alloc&) { return std::unexpected(ErrorCode::out_of_memory); }
    catch (const std::length_error&) { return std::unexpected(ErrorCode::limit_exceeded); }
    catch (...) { return std::unexpected(ErrorCode::evaluation_failed); }
}

bool nonnegative(double value) noexcept { return std::isfinite(value) && value >= 0; }

bool valid(const DocumentStyle& style) noexcept {
    for (const auto value : {style.width, style.height, style.gap, style.font_size})
        if (value && !nonnegative(*value)) return false;
    if ((style.font && !*style.font) || (style.font_size && !*style.font_size)) return false;
    if (style.grid_columns && *style.grid_columns == 0) return false;
    if (style.anchor) {
        for (const auto edge : {style.anchor->left, style.anchor->top, style.anchor->right, style.anchor->bottom})
            if (edge && !std::isfinite(*edge)) return false;
    }
    if (style.padding) {
        const auto& pad = *style.padding;
        return nonnegative(pad.left) && nonnegative(pad.right) && nonnegative(pad.top) && nonnegative(pad.bottom);
    }
    return true;
}

LayoutKind layoutKindFor(DocumentKind type, bool horizontal) noexcept {
    switch (type) {
    case DocumentKind::window:
    case DocumentKind::panel:
    case DocumentKind::dialog:
    case DocumentKind::tab_control:
    case DocumentKind::tab_item:
    case DocumentKind::property_grid:
    case DocumentKind::node_graph:
    case DocumentKind::virtual_canvas: return LayoutKind::column;
    case DocumentKind::stack_panel:
    case DocumentKind::menu_bar:
    case DocumentKind::toolbar:
    case DocumentKind::status_bar:
    case DocumentKind::ribbon: return horizontal ? LayoutKind::row : LayoutKind::column;
    case DocumentKind::grid: return LayoutKind::grid;
    case DocumentKind::flex_panel:
    case DocumentKind::splitter: return horizontal ? LayoutKind::flex_row : LayoutKind::flex_column;
    default: return LayoutKind::leaf;
    }
}

LayoutKind layoutKind(const DocumentNode& node) noexcept {
    return layoutKindFor(node.type, node.horizontal);
}

bool validType(DocumentKind kind) noexcept {
    return kind >= DocumentKind::window && kind <= DocumentKind::code_editor;
}

void combine(DocumentStyle& selected, const DocumentStyle& patch) {
    const auto copy = [](auto& target, const auto& value) { if (value) target = value; };
    copy(selected.width, patch.width);
    copy(selected.height, patch.height);
    copy(selected.gap, patch.gap);
    copy(selected.padding, patch.padding);
    copy(selected.color, patch.color);
    copy(selected.background, patch.background);
    copy(selected.font, patch.font);
    copy(selected.font_size, patch.font_size);
    copy(selected.horizontal, patch.horizontal);
    copy(selected.grid_columns, patch.grid_columns);
    copy(selected.anchor, patch.anchor);
}

std::array<std::size_t, 3> specificity(const DocumentRule& rule) {
    std::array<std::size_t, 3> weight{};
    for (const auto& part : rule.selector) {
        weight[0] += !part.id.empty();
        weight[1] += part.classes.size() + (part.state != DocumentState::none) + part.root;
        weight[2] += part.type.has_value();
    }
    return weight;
}

bool matches(const DocumentSelectorPart& part, const DocumentNode& node, const ControlVisualState& state) {
    if (part.type && *part.type != node.type) return false;
    if (part.root && node.parent) return false;
    const std::string_view id(node.id);
    const auto slash = id.rfind('/');
    const auto local_id = slash == id.npos ? id : id.substr(slash + 1);
    if (!part.id.empty() && part.id != local_id && std::ranges::find(node.template_ids, part.id) == node.template_ids.end())
        return false;
    for (const auto& name : part.classes)
        if (std::ranges::find(node.classes, name) == node.classes.end()) return false;
    switch (part.state) {
    case DocumentState::none: return true;
    case DocumentState::disabled: return !state.enabled;
    case DocumentState::focus: return state.focused;
    case DocumentState::hover: return state.hovered;
    case DocumentState::pressed: return state.pressed;
    }
    return false;
}
} // namespace

Result<void> detail::validateDocument(const Document& document) {
    return guarded([&]() -> Result<void> {
        if (document.nodes.size() > max_document_nodes || document.rules.size() > max_document_rules)
            return std::unexpected(ErrorCode::limit_exceeded);
        require(!document.nodes.empty());
        std::unordered_set<std::string_view> ids;
        for (std::size_t index = 0; index < document.nodes.size(); ++index) {
            const auto& node = document.nodes[index];
            require(validType(node.type) && valid(node.style) && !node.id.empty() && ids.insert(node.id).second);
            require((node.type == DocumentKind::window) == (index == 0) && node.parent.has_value() == (index != 0));
            if (node.parent) require(*node.parent < index && layoutKind(document.nodes[*node.parent]) != LayoutKind::leaf);
            require(node.type != DocumentKind::grid || node.columns > 0);
            const bool input_node =
                node.type == DocumentKind::text_box || node.type == DocumentKind::button ||
                node.type == DocumentKind::menu_item || node.type == DocumentKind::code_editor;
            require(input_node || (node.command.empty() && node.enabled_field.empty() && node.enabled));
            const bool titled_container = node.type == DocumentKind::dialog || node.type == DocumentKind::tab_item;
            if (layoutKind(node) != LayoutKind::leaf && !titled_container) {
                require(node.text.empty() && node.text_field.empty());
            }
        }
        for (const auto& rule : document.rules) {
            require(valid(rule.style) && !rule.selector.empty() && rule.selector.size() <= max_selector_parts);
            if (rule.min_width) require(nonnegative(*rule.min_width));
            if (rule.max_width) require(nonnegative(*rule.max_width));
            if (rule.min_width && rule.max_width) require(*rule.min_width <= *rule.max_width);
            for (std::size_t index = 0; index < rule.selector.size(); ++index) {
                const auto& part = rule.selector[index];
                require(!part.type || validType(*part.type));
                require(part.state >= DocumentState::none && part.state <= DocumentState::pressed && part.classes.size() <= 8);
                require(index == 0 ? part.relation == DocumentRelation::none :
                    (part.relation == DocumentRelation::child || part.relation == DocumentRelation::descendant));
                require(part.type || !part.id.empty() || !part.classes.empty() || part.state != DocumentState::none || part.root);
            }
        }
        return {};
    });
}

struct DocumentSession::Impl {
    struct Control {
        ComponentHandle handle;
        std::optional<StateField> text, enabled_field;
        const DocumentCommand* command{};
        std::unique_ptr<Button> button;
        std::unique_ptr<TextInput> editor;
        bool enabled{};
    };

    explicit Impl(Document input_document) : document(std::move(input_document)) {}

    void prepareRuleOrder() {
        order.resize(document.rules.size());
        std::iota(order.begin(), order.end(), std::size_t{});
        std::stable_sort(order.begin(), order.end(), [&](std::size_t left, std::size_t right) {
            return specificity(document.rules[left]) < specificity(document.rules[right]);
        });
    }

    void bindHostAndControls(const Setup& setup, std::size_t snapshot_offset) {
        if (setup) host = checked(setup(*store_ref));
        const auto bindings = checked(store_ref->inspectBindings());
        std::unordered_set<std::string_view> field_names, commands;
        for (const auto& field : host.fields) {
            require(!field.name.empty() && field_names.insert(field.name).second);
            checked(store_ref->read(field.field));
        }
        for (const auto& command : host.commands)
            require(!command.name.empty() && commands.insert(command.name).second &&
                std::visit([](const auto& handler) { return bool(handler); }, command.handler));

        const auto resolve = [&](const std::string& name, StateType type, bool writable) -> std::optional<StateField> {
            if (name.empty()) return {};
            const auto field = std::ranges::find(host.fields, name, &DocumentField::name);
            require(field != host.fields.end());
            const auto entry = std::ranges::find(bindings.fields, field->field, &StateBindingField::field);
            require(entry != bindings.fields.end() && entry->type == type && (!writable || !entry->computed));
            return field->field;
        };

        controls.resize(document.nodes.size());
        scroll_offsets.assign(document.nodes.size(), {});
        index_by_generation.clear();
        index_by_generation.reserve(controls.size());
        mounted.components.clear();
        mounted.components.reserve(controls.size());

        const auto full_snap = checked(tree_ref->snapshot());
        mounted.revision = full_snap.revision;
        require(snapshot_offset + controls.size() <= full_snap.components.size());

        for (std::size_t index = 0; index < controls.size(); ++index) {
            const auto& node = document.nodes[index];
            auto& control = controls[index];
            auto info = full_snap.components[snapshot_offset + index];
            if (index == 0) info.parent = std::nullopt;
            mounted.components.push_back(info);

            control.handle = info.handle;
            index_by_generation.emplace(control.handle.generation(), index);
            const bool editable = node.type == DocumentKind::text_box ||
                (node.type == DocumentKind::code_editor && !node.command.empty());
            control.text = resolve(node.text_field, StateType::text, editable);
            control.enabled_field = resolve(node.enabled_field, StateType::boolean, false);
            if (!node.command.empty()) {
                const auto command = std::ranges::find(host.commands, node.command, &DocumentCommand::name);
                require(command != host.commands.end() && editable == std::holds_alternative<DocumentCommand::Edit>(command->handler));
                control.command = &*command;
            }
            if (editable) {
                require(control.text && control.command && control.command->writes == node.text_field);
                control.editor = std::make_unique<TextInput>(*input_ref, control.handle);
            }
            if (node.type == DocumentKind::button || node.type == DocumentKind::menu_item) {
                control.button = std::make_unique<Button>(*input_ref, control.handle);
            }
            if (control.button || control.editor) bind(index);
        }
        synchronize();
        mounted_active = true;
    }

    void mountStandalone(const Setup& setup) {
        checked(detail::validateDocument(document));
        prepareRuleOrder();
        owned_tree = checked(ComponentTree::create());
        mount_namespace_key = 0;
        stable_key_by_id.clear();
        std::vector<ComponentSpec> topology;
        topology.reserve(document.nodes.size());
        for (std::size_t index = 0; index < document.nodes.size(); ++index) {
            const auto& node = document.nodes[index];
            const ComponentKey key = index + 1;
            stable_key_by_id.emplace(node.id, key);
            topology.push_back({node.parent, static_cast<ComponentType>(node.type) + 1, key});
        }
        next_local_key = static_cast<std::uint32_t>(document.nodes.size() + 1);
        checked(owned_tree->commit(topology));
        owned_store = checked(StateStore::create(*owned_tree));
        owned_input = checked(InputDispatcher::create(*owned_tree));
        tree_ref = owned_tree.get();
        store_ref = owned_store.get();
        input_ref = owned_input.get();
        external_host = false;
        bindHostAndControls(setup, 0);
    }

    void mountExternal(const DocumentMountTarget& target, const Setup& setup) {
        require(target.tree != nullptr && target.input != nullptr && target.store != nullptr);
        checked(detail::validateDocument(document));
        prepareRuleOrder();

        // 호스트 스레드·스냅샷·타깃 부모 유효성을 사전 검증한다.
        const auto prior_snapshot = checked(target.tree->snapshot());
        checked(target.input->focus());
        checked(target.store->inspectBindings());

        std::vector<ComponentSpec> previous_specs = specsFromSnapshot(prior_snapshot);
        std::vector<ComponentSpec> merged_specs = previous_specs;
        std::size_t snapshot_offset = 0;

        const std::uint64_t ns_key = target.mount_key != 0
            ? target.mount_key
            : next_mount_namespace.fetch_add(1, std::memory_order_relaxed);
        mount_namespace_key = ns_key;
        stable_key_by_id.clear();

        if (target.parent) {
            checked(target.tree->resolve(*target.parent));
            const auto parent_it = std::ranges::find(
                prior_snapshot.components, *target.parent, &ComponentInfo::handle);
            if (parent_it == prior_snapshot.components.end()) throw Failure{ErrorCode::stale_handle};
            const std::size_t parent_index = static_cast<std::size_t>(parent_it - prior_snapshot.components.begin());
            snapshot_offset = merged_specs.size();
            merged_specs.reserve(snapshot_offset + document.nodes.size());
            for (std::size_t index = 0; index < document.nodes.size(); ++index) {
                const auto& node = document.nodes[index];
                const std::size_t mapped_parent = node.parent ? (snapshot_offset + *node.parent) : parent_index;
                const ComponentKey key = (ns_key << 32) | static_cast<std::uint64_t>(index + 1);
                stable_key_by_id.emplace(node.id, key);
                merged_specs.push_back({mapped_parent, static_cast<ComponentType>(node.type) + 1, key});
            }
        } else {
            // 루트 직접 마운트는 비어 있는 호스트 트리에서만 허용하여 기존 호스트 노드를 덮어쓰지 않는다.
            require(prior_snapshot.components.empty());
            merged_specs.reserve(document.nodes.size());
            for (std::size_t index = 0; index < document.nodes.size(); ++index) {
                const auto& node = document.nodes[index];
                const ComponentKey key = (ns_key << 32) | static_cast<std::uint64_t>(index + 1);
                stable_key_by_id.emplace(node.id, key);
                merged_specs.push_back({node.parent, static_cast<ComponentType>(node.type) + 1, key});
            }
        }
        next_local_key = static_cast<std::uint32_t>(document.nodes.size() + 1);

        tree_ref = target.tree;
        store_ref = target.store;
        input_ref = target.input;
        external_host = true;
        host_parent = target.parent;

        checked(tree_ref->commit(merged_specs));
        try {
            bindHostAndControls(setup, snapshot_offset);
        } catch (...) {
            // 실패 시 등록했던 핸들러를 제거하고 호스트 트리를 이전 스냅샷으로 원자적으로 롤백한다.
            for (const auto& control : controls) {
                if (control.handle.generation() != 0 && (control.button || control.editor)) {
                    (void)input_ref->setHandler(control.handle, {});
                }
            }
            controls.clear();
            index_by_generation.clear();
            (void)tree_ref->commit(previous_specs);
            mounted_active = false;
            throw;
        }
    }

    void ensureMounted() {
        if (!mounted_active) throw Failure{ErrorCode::stale_handle};
        if (external_host) {
            if (controls.empty()) throw Failure{ErrorCode::stale_handle};
            const auto resolved = tree_ref->resolve(controls[0].handle);
            if (!resolved) {
                mounted_active = false;
                throw Failure{resolved.error()};
            }
            if (host_parent) {
                const auto parent_ok = tree_ref->resolve(*host_parent);
                if (!parent_ok) {
                    mounted_active = false;
                    throw Failure{parent_ok.error()};
                }
            }
            const auto latest = checked(tree_ref->snapshot());
            mounted.revision = latest.revision;
        }
    }

    void detachHandlersNoThrow() noexcept {
        if (!input_ref) return;
        for (const auto& control : controls) {
            if (control.handle.generation() != 0 && (control.button || control.editor)) {
                (void)input_ref->setHandler(control.handle, {});
            }
        }
    }

    Result<void> performUnmount(bool from_destructor) noexcept {
        if (!from_destructor) {
            if (owner != std::this_thread::get_id()) return std::unexpected(ErrorCode::wrong_thread);
            if (busy) return std::unexpected(ErrorCode::busy);
            if (!mounted_active) return std::unexpected(ErrorCode::stale_handle);
        } else {
            if (!mounted_active || owner != std::this_thread::get_id()) return {};
        }

        mounted_active = false;
        active_composition.reset();
        detachHandlersNoThrow();

        if (external_host && tree_ref != nullptr && !controls.empty()) {
            const auto snap = tree_ref->snapshot();
            if (snap) {
                const auto root_handle = controls[0].handle;
                const bool still_present = std::ranges::any_of(
                    snap->components, [&](const ComponentInfo& info) { return info.handle == root_handle; });
                if (still_present) {
                    try {
                        const auto remaining = specsExcludingSubtree(*snap, root_handle);
                        (void)tree_ref->commit(remaining);
                    } catch (...) {
                    }
                }
            }
        } else if (!external_host && owned_tree) {
            (void)owned_tree->close();
        }
        return {};
    }

    TextEditCallbacks callbacks(const Control& control) const {
        return {
            [command = control.command](std::string_view proposal) {
                return guarded([&] { return std::get<DocumentCommand::Edit>(command->handler)(proposal); });
            },
            host.read_clipboard,
            host.write_clipboard,
        };
    }

    struct ActiveComposition {
        std::size_t node_index{};
        std::uint64_t token{};
        TextInput::EditSession edit_session;
        std::string utf8;
        TextSelection selection;
    };

    bool isCompositionValid() const noexcept {
        if (!active_composition) return false;
        const auto& comp = *active_composition;
        if (comp.node_index >= controls.size() || !controls[comp.node_index].editor) return false;
        const auto current_session = controls[comp.node_index].editor->beginInput();
        if (!current_session || !current_session->has_value()) return false;
        return **current_session == comp.edit_session;
    }

    bool isDescendantOf(std::size_t candidate, std::size_t ancestor) const noexcept {
        auto cursor = document.nodes[candidate].parent;
        while (cursor) {
            if (*cursor == ancestor) return true;
            cursor = document.nodes[*cursor].parent;
        }
        return false;
    }

    // 스크롤 범위는 오프셋을 적용하지 않은 배치(content_frame)로 계산한다 — 현재 오프셋과 무관하게 같은 범위.
    DocumentScrollOffset maxScrollFor(std::size_t container_index) const noexcept {
        return maxScrollIn(content_frame, container_index);
    }

    DocumentScrollOffset maxScrollIn(const LayoutFrame& content, std::size_t container_index) const noexcept {
        if (content.boxes().empty() || container_index >= controls.size()) return {};
        const auto target_handle = controls[container_index].handle;
        const LayoutRect* viewport = nullptr;
        for (const auto& box : content.boxes()) {
            if (box.component == target_handle) {
                viewport = &box.bounds;
                break;
            }
        }
        if (viewport == nullptr) return {};
        double max_right = viewport->x + viewport->width;
        double max_bottom = viewport->y + viewport->height;
        for (const auto& box : content.boxes()) {
            const auto it = index_by_generation.find(box.component.generation());
            if (it == index_by_generation.end()) continue;
            if (!isDescendantOf(it->second, container_index)) continue;
            max_right = std::max(max_right, box.bounds.x + box.bounds.width);
            max_bottom = std::max(max_bottom, box.bounds.y + box.bounds.height);
        }
        return {
            std::max(0.0, (max_right - viewport->x) - viewport->width),
            std::max(0.0, (max_bottom - viewport->y) - viewport->height),
        };
    }

    DocumentScrollOffset clampScroll(std::size_t index, DocumentScrollOffset requested) const noexcept {
        return clampScrollIn(content_frame, index, requested);
    }

    DocumentScrollOffset clampScrollIn(
        const LayoutFrame& content, std::size_t index, DocumentScrollOffset requested) const noexcept {
        if (content.boxes().empty()) {
            return {std::max(0.0, requested.x), std::max(0.0, requested.y)};
        }
        const auto max_offset = maxScrollIn(content, index);
        return {
            std::clamp(requested.x, 0.0, max_offset.x),
            std::clamp(requested.y, 0.0, max_offset.y),
        };
    }

    void bind(std::size_t index) {
        auto& control = controls[index];
        checked(input_ref->setHandler(control.handle, [this, index](const RoutedEvent& event) noexcept {
            auto& receiver = controls[index];
            auto result = guarded([&]() -> Result<EventReply> {
                if (receiver.editor) return receiver.editor->handle(event, callbacks(receiver));
                const auto action = checked(receiver.button->handle(event));
                if (action.activated && receiver.command) checked(std::get<DocumentCommand::Invoke>(receiver.command->handler)());
                return action.reply;
            });
            if (!result) input_error = result.error();
            return result.value_or(EventReply{});
        }));
    }

    void synchronize() {
        for (std::size_t index = 0; index < controls.size(); ++index) {
            auto& control = controls[index];
            if (!control.button && !control.editor) continue;
            const bool enabled = control.enabled_field ? std::get<bool>(checked(store_ref->read(*control.enabled_field))) :
                document.nodes[index].enabled;
            if (control.enabled != enabled) {
                checked(control.button ? control.button->setEnabled(enabled) : control.editor->setEnabled(enabled));
                control.enabled = enabled;
            }
            if (control.editor) {
                auto value = std::get<std::string>(checked(store_ref->read(*control.text)));
                if (value != control.editor->text()) checked(control.editor->setText(value));
            }
        }
    }

    std::vector<DocumentStyle> cascade(double viewport_width) const {
        const auto count = document.nodes.size();
        std::vector<DocumentStyle> selected;
        std::vector<ControlVisualState> visual;
        selected.reserve(count);
        visual.reserve(count);
        const auto hit = pointer_at ? frame.hitTest(*pointer_at) : std::nullopt;
        for (std::size_t index = 0; index < count; ++index) {
            selected.push_back(document.nodes[index].style);
            const auto& control = controls[index];
            if (control.button) visual.push_back(checked(control.button->visualState(hit)));
            else if (control.editor) visual.push_back(checked(control.editor->visualState(hit)));
            else visual.push_back({true, false, false, false});
        }
        std::vector<char> previous(count), current(count), ancestors(count);
        for (const auto index : order) {
            const auto& rule = document.rules[index];
            if (rule.min_width && viewport_width < *rule.min_width) continue;
            if (rule.max_width && viewport_width > *rule.max_width) continue;
            for (const auto& part : rule.selector) {
                for (std::size_t node = 0; node < count; ++node) {
                    const auto parent = document.nodes[node].parent;
                    ancestors[node] = parent && (previous[*parent] || ancestors[*parent]);
                    const bool related = part.relation == DocumentRelation::none ||
                        (part.relation == DocumentRelation::child && parent && previous[*parent]) ||
                        (part.relation == DocumentRelation::descendant && ancestors[node]);
                    current[node] = related && matches(part, document.nodes[node], visual[node]);
                }
                previous.swap(current);
            }
            for (std::size_t node = 0; node < count; ++node)
                if (previous[node]) combine(selected[node], rule.style);
        }
        return selected;
    }

    void draw(LayoutConstraints offer) {
        synchronize();
        double viewport_width = 0.0;
        if (offer.width.maximum) viewport_width = *offer.width.maximum;
        else if (!document.nodes.empty() && document.nodes[0].style.width) viewport_width = *document.nodes[0].style.width;
        else viewport_width = offer.width.minimum;

        const auto styled = cascade(viewport_width);
        const auto count = controls.size();
        std::vector<LayoutNode> layout;
        std::vector<StyleProperties> styles;
        layout.reserve(count);
        styles.reserve(count);
        for (std::size_t index = 0; index < count; ++index) {
            const auto& node = document.nodes[index];
            const auto& patch = styled[index];
            StyleProperties style;
            if (node.parent) {
                style.ink = styles[*node.parent].ink;
                style.font = styles[*node.parent].font;
            }
            if (patch.color) style.ink = *patch.color;
            if (patch.background) style.fill = *patch.background;
            if (patch.font) style.font.font = *patch.font;
            if (patch.font_size) style.font.em_size = *patch.font_size;
            style.padding = patch.padding.value_or(LayoutInsets{});
            style.gap = patch.gap.value_or(0);
            LayoutStyle box;
            box.kind = layoutKindFor(node.type, patch.horizontal.value_or(node.horizontal));
            box.grid_columns = patch.grid_columns.value_or(node.columns);
            box.preferred_width = patch.width;
            box.preferred_height = patch.height;
            box.padding = style.padding;
            box.gap = style.gap;
            if (box.kind == LayoutKind::leaf) {
                if (!box.preferred_width) box.preferred_width = 160;
                if (!box.preferred_height) box.preferred_height = 24;
            }
            styles.push_back(style);
            layout.push_back({controls[index].handle, box, {}, {}});
        }
        const auto measured = checked(measureLayout(mounted, layout, offer));
        auto unscrolled = checked(arrangeLayout(measured));
        // 스크롤 오프셋(GUI-UP-15): 새 콘텐츠 범위로 다시 클램프한 뒤, 0 이 아닌 컨테이너의 자손을 -오프셋만큼 옮겨 배치한다.
        // 옮긴 상자의 hit 영역은 조상 상자로 잘리고, 그리기는 컨테이너의 clip_to_bounds 로 잘린다 — 배치·그리기·hit-test 가 같은 자리.
        auto next_scrolls = scroll_offsets;
        std::vector<LayoutScroll> scrolls;
        for (std::size_t index = 0; index < next_scrolls.size(); ++index) {
            auto& offset = next_scrolls[index];
            if (offset.x == 0.0 && offset.y == 0.0) continue; // 0 은 어떤 범위로 클램프해도 0
            offset = clampScrollIn(unscrolled, index, offset);
            if (offset.x != 0.0 || offset.y != 0.0) scrolls.push_back({controls[index].handle, {offset.x, offset.y}});
        }
        auto positioned = scrolls.empty() ? unscrolled : checked(arrangeLayout(measured, {}, scrolls));
        std::vector<LayoutRect> next_bounds(count);
        for (const auto& item : positioned.boxes()) {
            const auto index = index_by_generation.at(item.component.generation());
            next_bounds[index] = item.bounds;
        }
        // Anchor 배치가 지정된 자식 노드는 부모 콘텐츠 영역을 기준으로 최종 좌표를 해석한다.
        for (std::size_t index = 1; index < count; ++index) {
            const auto& anchor = styled[index].anchor;
            const auto parent = document.nodes[index].parent;
            if (!anchor || !parent) continue;
            const auto& pbounds = next_bounds[*parent];
            const auto& ppad = styles[*parent].padding;
            const double cx = pbounds.x + ppad.left;
            const double cy = pbounds.y + ppad.top;
            const double cw = std::max(0.0, pbounds.width - ppad.left - ppad.right);
            const double ch = std::max(0.0, pbounds.height - ppad.top - ppad.bottom);
            auto& rect = next_bounds[index];
            if (anchor->left && anchor->right) {
                rect.x = cx + *anchor->left;
                rect.width = std::max(0.0, cw - *anchor->left - *anchor->right);
            } else if (anchor->left) {
                rect.x = cx + *anchor->left;
            } else if (anchor->right) {
                rect.x = cx + cw - *anchor->right - rect.width;
            }
            if (anchor->top && anchor->bottom) {
                rect.y = cy + *anchor->top;
                rect.height = std::max(0.0, ch - *anchor->top - *anchor->bottom);
            } else if (anchor->top) {
                rect.y = cy + *anchor->top;
            } else if (anchor->bottom) {
                rect.y = cy + ch - *anchor->bottom - rect.height;
            }
        }
        std::vector<std::array<DrawCommand, 2>> draws(count);
        std::vector<RenderNode> paint;
        paint.reserve(count);
        for (const auto& item : positioned.boxes()) {
            const auto index = index_by_generation.at(item.component.generation());
            const auto& style = styles[index];
            const auto& bounds = next_bounds[index];
            const auto& control = controls[index];
            std::size_t used{};
            if (style.fill.alpha)
                draws[index][used++] = FillRect{{0, 0, bounds.width, bounds.height}, style.fill};
            auto text = control.text ? std::get<std::string>(checked(store_ref->read(*control.text))) : document.nodes[index].text;
            if (!text.empty()) {
                const LayoutRect content{style.padding.left, style.padding.top,
                    std::max(0.0, bounds.width - style.padding.left - style.padding.right),
                    std::max(0.0, bounds.height - style.padding.top - style.padding.bottom)};
                draws[index][used++] = checked(makeText(content, text, style));
            }
            paint.push_back({control.handle, true, std::span(draws[index]).first(used)});
        }
        auto recorded = checked(buildDisplayList(positioned, paint));
        frame = std::move(positioned);
        content_frame = std::move(unscrolled);
        scroll_offsets = std::move(next_scrolls);
        display = std::move(recorded);
        resolved_bounds = std::move(next_bounds);
        last_breakpoint_width = viewport_width;
    }

    template<class Function>
    auto operate(Function&& run) -> decltype(run()) {
        if (owner != std::this_thread::get_id()) return std::unexpected(ErrorCode::wrong_thread);
        if (busy) return std::unexpected(ErrorCode::busy);
        busy = true;
        struct Reset { bool& flag; ~Reset() { flag = false; } } reset{busy};
        return guarded(std::forward<Function>(run));
    }

    std::optional<std::size_t> indexOf(std::string_view id) const noexcept {
        const auto node = std::ranges::find(document.nodes, id, &DocumentNode::id);
        if (node == document.nodes.end()) return {};
        return static_cast<std::size_t>(node - document.nodes.begin());
    }

    DispatchResult delivered(Result<DispatchResult> result) {
        auto action = checked(std::move(result));
        if (const auto error = std::exchange(input_error, {})) throw Failure{*error};
        return action;
    }

    DocumentReloadResult reloadImpl(std::uint64_t candidate_version, Document candidate, LayoutConstraints offer) {
        ensureMounted();
        if (candidate_version <= reload_version) throw Failure{ErrorCode::stale_handle};
        for (const auto& limit : {offer.width, offer.height})
            require(nonnegative(limit.minimum) && (!limit.maximum || (nonnegative(*limit.maximum) && *limit.maximum >= limit.minimum)));

        // 1) 사전 검증(Preflight): 트리나 기존 프레임을 건드리기 전에 문서 구조·바인딩·커맨드 계약을 모두 검증한다.
        checked(detail::validateDocument(candidate));
        const auto bindings = checked(store_ref->inspectBindings());
        const auto preflight_field = [&](const std::string& name, StateType type, bool writable) {
            if (name.empty()) return;
            const auto field = std::ranges::find(host.fields, name, &DocumentField::name);
            require(field != host.fields.end());
            const auto entry = std::ranges::find(bindings.fields, field->field, &StateBindingField::field);
            require(entry != bindings.fields.end() && entry->type == type && (!writable || !entry->computed));
        };
        for (const auto& node : candidate.nodes) {
            const bool editable = node.type == DocumentKind::text_box ||
                (node.type == DocumentKind::code_editor && !node.command.empty());
            preflight_field(node.text_field, StateType::text, editable);
            preflight_field(node.enabled_field, StateType::boolean, false);
            if (!node.command.empty()) {
                const auto cmd = std::ranges::find(host.commands, node.command, &DocumentCommand::name);
                require(cmd != host.commands.end() && editable == std::holds_alternative<DocumentCommand::Edit>(cmd->handler));
                if (editable) require(!node.text_field.empty() && cmd->writes == node.text_field);
            } else if (editable) {
                require(false);
            }
        }

        // 2) 현재 상태 스냅샷(포커스·스크롤·선택·IME 조합·기존 핸들) 캡처
        const auto prior_snap = checked(tree_ref->snapshot());
        const auto prior_specs = specsFromSnapshot(prior_snap);

        std::optional<std::string> prev_focused_id;
        if (const auto cur_focus = input_ref->focus(); cur_focus && cur_focus->has_value()) {
            const auto it = index_by_generation.find((*cur_focus)->generation());
            if (it != index_by_generation.end()) prev_focused_id = document.nodes[it->second].id;
        }
        std::unordered_map<std::string, DocumentScrollOffset> prev_scrolls;
        std::unordered_map<std::string, TextSelection> prev_selections;
        std::unordered_map<std::string, ComponentHandle> prev_handles;
        for (std::size_t i = 0; i < document.nodes.size(); ++i) {
            const auto& nid = document.nodes[i].id;
            prev_scrolls.emplace(nid, scroll_offsets[i]);
            prev_handles.emplace(nid, controls[i].handle);
            if (controls[i].editor) prev_selections.emplace(nid, controls[i].editor->selection());
        }
        std::optional<ActiveComposition> prev_comp;
        std::optional<std::string> prev_comp_id;
        if (isCompositionValid() && active_composition) {
            prev_comp = active_composition;
            prev_comp_id = document.nodes[active_composition->node_index].id;
        }

        // 3) 안정 ID 키 매핑 및 새 토폴로지 구성
        auto next_keys = stable_key_by_id;
        std::uint32_t local_key_cursor = next_local_key;
        auto key_for = [&](const std::string& id) -> ComponentKey {
            if (const auto it = next_keys.find(id); it != next_keys.end()) return it->second;
            const ComponentKey allocated = (mount_namespace_key << 32) | static_cast<std::uint64_t>(local_key_cursor++);
            next_keys.emplace(id, allocated);
            return allocated;
        };

        std::vector<ComponentSpec> merged_specs;
        std::size_t snapshot_offset = 0;
        if (!external_host || !host_parent) {
            merged_specs.reserve(candidate.nodes.size());
            for (const auto& node : candidate.nodes) {
                merged_specs.push_back({node.parent, static_cast<ComponentType>(node.type) + 1, key_for(node.id)});
            }
        } else {
            merged_specs = specsExcludingSubtree(prior_snap, controls[0].handle);
            std::optional<std::size_t> parent_idx;
            std::size_t kept_index = 0;
            std::unordered_set<std::uint64_t> excluded;
            excluded.insert(controls[0].handle.generation());
            for (const auto& info : prior_snap.components) {
                if (info.parent && excluded.contains(info.parent->generation())) {
                    excluded.insert(info.handle.generation());
                }
            }
            for (const auto& info : prior_snap.components) {
                if (excluded.contains(info.handle.generation())) continue;
                if (info.handle == *host_parent) {
                    parent_idx = kept_index;
                    break;
                }
                ++kept_index;
            }
            if (!parent_idx) throw Failure{ErrorCode::stale_handle};
            snapshot_offset = merged_specs.size();
            merged_specs.reserve(snapshot_offset + candidate.nodes.size());
            for (const auto& node : candidate.nodes) {
                const std::size_t mapped_parent = node.parent ? (snapshot_offset + *node.parent) : *parent_idx;
                merged_specs.push_back({mapped_parent, static_cast<ComponentType>(node.type) + 1, key_for(node.id)});
            }
        }

        // 4) 백업 후 원자적 커밋 + 렌더. 실패 시 이전 문서·트리·핸들러·프레임을 완전 복구한다.
        Document backup_doc = std::move(document);
        auto backup_order = std::move(order);
        auto backup_mounted = std::move(mounted);
        auto backup_controls = std::move(controls);
        auto backup_scrolls = std::move(scroll_offsets);
        auto backup_index = std::move(index_by_generation);
        auto backup_comp = std::move(active_composition);

        for (const auto& control : backup_controls) {
            if (control.handle.generation() != 0 && (control.button || control.editor)) {
                (void)input_ref->setHandler(control.handle, {});
            }
        }

        try {
            document = std::move(candidate);
            prepareRuleOrder();
            checked(tree_ref->commit(merged_specs));
            bindHostAndControls({}, snapshot_offset);
            // 같은 ID 의 스크롤 오프셋을 그리기 전에 되살린다 — draw 가 새 콘텐츠 범위로 클램프하고 첫 프레임부터 반영한다.
            for (std::size_t i = 0; i < document.nodes.size(); ++i) {
                if (const auto sit = prev_scrolls.find(document.nodes[i].id); sit != prev_scrolls.end())
                    scroll_offsets[i] = sit->second;
            }
            draw(offer);
        } catch (...) {
            detachHandlersNoThrow();
            (void)tree_ref->commit(prior_specs);
            document = std::move(backup_doc);
            order = std::move(backup_order);
            mounted = std::move(backup_mounted);
            controls = std::move(backup_controls);
            scroll_offsets = std::move(backup_scrolls);
            index_by_generation = std::move(backup_index);
            active_composition = std::move(backup_comp);
            for (std::size_t i = 0; i < controls.size(); ++i) {
                if (controls[i].button || controls[i].editor) bind(i);
            }
            throw;
        }

        // 5) 성공 시 안정 키·버전 확정 및 스크롤/포커스/선택/IME 상태 복원
        stable_key_by_id = std::move(next_keys);
        next_local_key = local_key_cursor;
        reload_version = candidate_version;

        std::size_t preserved_nodes = 0;
        for (std::size_t i = 0; i < document.nodes.size(); ++i) {
            const auto& nid = document.nodes[i].id;
            if (const auto it = prev_handles.find(nid); it != prev_handles.end() && it->second == controls[i].handle) {
                ++preserved_nodes;
            }
        }

        bool focus_preserved = false;
        if (prev_focused_id) {
            if (const auto fidx = indexOf(*prev_focused_id);
                fidx && (controls[*fidx].button || controls[*fidx].editor)) {
                if (input_ref->setFocus(controls[*fidx].handle).has_value()) {
                    focus_preserved = true;
                }
            }
        }

        for (std::size_t i = 0; i < document.nodes.size(); ++i) {
            if (!controls[i].editor) continue;
            const auto sel_it = prev_selections.find(document.nodes[i].id);
            if (sel_it == prev_selections.end()) continue;
            if (const auto sess = controls[i].editor->beginInput(); sess && sess->has_value()) {
                (void)controls[i].editor->setSelection(**sess, sel_it->second);
            }
        }

        bool composition_preserved = false;
        if (prev_comp && prev_comp_id) {
            if (const auto cidx = indexOf(*prev_comp_id); cidx && controls[*cidx].editor) {
                if (const auto sess = controls[*cidx].editor->beginInput(); sess && sess->has_value()) {
                    active_composition = ActiveComposition{
                        *cidx, prev_comp->token, **sess, prev_comp->utf8, prev_comp->selection};
                    composition_preserved = true;
                }
            }
        }

        return DocumentReloadResult{reload_version, preserved_nodes, focus_preserved, composition_preserved};
    }

    const std::thread::id owner = std::this_thread::get_id();
    Document document;
    std::vector<std::size_t> order;
    std::unique_ptr<ComponentTree> owned_tree;
    std::unique_ptr<StateStore> owned_store;
    std::unique_ptr<InputDispatcher> owned_input;
    ComponentTree* tree_ref{};
    StateStore* store_ref{};
    InputDispatcher* input_ref{};
    bool external_host{};
    bool mounted_active{};
    std::optional<ComponentHandle> host_parent;
    std::uint64_t mount_namespace_key{};
    std::uint32_t next_local_key{1};
    std::uint64_t reload_version{1};
    std::unordered_map<std::string, ComponentKey> stable_key_by_id;
    ComponentSnapshot mounted;
    DocumentHost host;
    std::vector<Control> controls;
    std::vector<DocumentScrollOffset> scroll_offsets;
    std::unordered_map<std::uint64_t, std::size_t> index_by_generation;
    std::optional<ActiveComposition> active_composition;
    std::uint64_t next_composition_token{1};
    LayoutFrame frame;          // 스크롤 오프셋을 적용한 배치 — layout() · hit-test · 그리기.
    LayoutFrame content_frame;  // 같은 측정의 오프셋 없는 배치 — 스크롤 범위 계산.
    DisplayList display;
    std::vector<LayoutRect> resolved_bounds;
    double last_breakpoint_width{};
    std::optional<LayoutPoint> pointer_at;
    std::optional<ErrorCode> input_error;
    bool busy{};
};

DocumentSession::DocumentSession(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
DocumentSession::~DocumentSession() noexcept {
    if (impl_) (void)impl_->performUnmount(true);
}

Result<std::unique_ptr<DocumentSession>> DocumentSession::create(Document document, Setup setup) {
    return guarded([&]() -> Result<std::unique_ptr<DocumentSession>> {
        auto impl = std::make_unique<Impl>(std::move(document));
        impl->mountStandalone(setup);
        return std::unique_ptr<DocumentSession>(new DocumentSession(std::move(impl)));
    });
}

Result<std::unique_ptr<DocumentSession>> DocumentSession::mount(
    Document document, DocumentMountTarget target, Setup setup) {
    return guarded([&]() -> Result<std::unique_ptr<DocumentSession>> {
        auto impl = std::make_unique<Impl>(std::move(document));
        impl->mountExternal(target, setup);
        return std::unique_ptr<DocumentSession>(new DocumentSession(std::move(impl)));
    });
}

Result<void> DocumentSession::unmount() noexcept {
    return impl_->performUnmount(false);
}

bool DocumentSession::isMounted() const noexcept {
    if (!impl_ || !impl_->mounted_active) return false;
    if (impl_->external_host && impl_->tree_ref != nullptr && !impl_->controls.empty() &&
        impl_->owner == std::this_thread::get_id()) {
        return impl_->tree_ref->resolve(impl_->controls[0].handle).has_value();
    }
    return impl_->mounted_active;
}

bool DocumentSession::isExternalHost() const noexcept { return impl_ && impl_->external_host; }
std::optional<ComponentHandle> DocumentSession::hostParent() const noexcept {
    return impl_ ? impl_->host_parent : std::nullopt;
}

Result<void> DocumentSession::render(LayoutConstraints offer) {
    return impl_->operate([&]() -> Result<void> {
        impl_->ensureMounted();
        for (const auto& limit : {offer.width, offer.height})
            require(nonnegative(limit.minimum) && (!limit.maximum || (nonnegative(*limit.maximum) && *limit.maximum >= limit.minimum)));
        impl_->draw(offer);
        return {};
    });
}

Result<DispatchResult> DocumentSession::pointer(PointerEvent event) {
    return impl_->operate([&]() -> Result<DispatchResult> {
        impl_->ensureMounted();
        require(!impl_->frame.boxes().empty());
        impl_->synchronize();
        impl_->input_error.reset();
        const LayoutPoint point{event.x, event.y};
        const auto action = impl_->delivered(impl_->input_ref->dispatchPointer(event, impl_->frame.hitTest(point)));
        impl_->pointer_at = event.action == PointerAction::cancel ? std::nullopt : std::optional(point);
        return action;
    });
}

Result<DispatchResult> DocumentSession::key(KeyEvent event) {
    return impl_->operate([&]() -> Result<DispatchResult> {
        impl_->ensureMounted();
        impl_->synchronize();
        impl_->input_error.reset();
        return impl_->delivered(impl_->input_ref->dispatchKey(event));
    });
}

Result<bool> DocumentSession::editText(std::string_view id, TextEdit edit) {
    return impl_->operate([&]() -> Result<bool> {
        impl_->ensureMounted();
        const auto index = impl_->indexOf(id);
        if (!index) return std::unexpected(ErrorCode::stale_handle);
        const auto& control = impl_->controls[*index];
        require(bool(control.editor));
        impl_->synchronize();
        const auto session = checked(control.editor->beginInput());
        if (!session) return std::unexpected(ErrorCode::stale_handle);
        return control.editor->edit(*session, edit, impl_->callbacks(control));
    });
}

Result<std::optional<ComponentHandle>> DocumentSession::find(std::string_view id) const noexcept {
    if (impl_->owner != std::this_thread::get_id()) return std::unexpected(ErrorCode::wrong_thread);
    if (!isMounted()) return std::unexpected(ErrorCode::stale_handle);
    const auto index = impl_->indexOf(id);
    return index ? std::optional(impl_->controls[*index].handle) : std::nullopt;
}

Result<std::optional<ComponentHandle>> DocumentSession::focus() const noexcept {
    if (impl_->owner != std::this_thread::get_id()) return std::unexpected(ErrorCode::wrong_thread);
    if (!isMounted()) return std::unexpected(ErrorCode::stale_handle);
    return impl_->input_ref->focus();
}

Result<std::optional<std::string>> DocumentSession::focusedId() const {
    if (impl_->owner != std::this_thread::get_id()) return std::unexpected(ErrorCode::wrong_thread);
    if (!isMounted()) return std::unexpected(ErrorCode::stale_handle);
    const auto current = impl_->input_ref->focus();
    if (!current) return std::unexpected(current.error());
    if (!current->has_value()) return std::optional<std::string>{};
    const auto it = impl_->index_by_generation.find((*current)->generation());
    if (it == impl_->index_by_generation.end()) return std::optional<std::string>{};
    return std::optional<std::string>{impl_->document.nodes[it->second].id};
}

Result<void> DocumentSession::setFocus(std::optional<std::string_view> id) {
    return impl_->operate([&]() -> Result<void> {
        impl_->ensureMounted();
        impl_->synchronize();
        if (!id.has_value()) {
            checked(impl_->input_ref->setFocus(std::nullopt));
            if (!impl_->isCompositionValid()) impl_->active_composition.reset();
            return {};
        }
        const auto index = impl_->indexOf(*id);
        if (!index) return std::unexpected(ErrorCode::stale_handle);
        checked(impl_->input_ref->setFocus(impl_->controls[*index].handle));
        if (!impl_->isCompositionValid()) impl_->active_composition.reset();
        return {};
    });
}

Result<std::optional<ComponentHandle>> DocumentSession::moveFocus(FocusDirection direction) {
    return impl_->operate([&]() -> Result<std::optional<ComponentHandle>> {
        impl_->ensureMounted();
        impl_->synchronize();
        const auto moved = checked(impl_->input_ref->moveFocus(direction));
        if (!impl_->isCompositionValid()) impl_->active_composition.reset();
        return moved;
    });
}

Result<TextSelection> DocumentSession::selection(std::string_view id) const {
    if (impl_->owner != std::this_thread::get_id()) return std::unexpected(ErrorCode::wrong_thread);
    if (!isMounted()) return std::unexpected(ErrorCode::stale_handle);
    const auto index = impl_->indexOf(id);
    if (!index) return std::unexpected(ErrorCode::stale_handle);
    const auto& control = impl_->controls[*index];
    if (!control.editor) return std::unexpected(ErrorCode::invalid_argument);
    return control.editor->selection();
}

Result<bool> DocumentSession::setSelection(std::string_view id, TextSelection sel) {
    return impl_->operate([&]() -> Result<bool> {
        impl_->ensureMounted();
        const auto index = impl_->indexOf(id);
        if (!index) return std::unexpected(ErrorCode::stale_handle);
        const auto& control = impl_->controls[*index];
        require(bool(control.editor));
        impl_->synchronize();
        const auto session = checked(control.editor->beginInput());
        if (!session) return std::unexpected(ErrorCode::stale_handle);
        return control.editor->setSelection(*session, sel);
    });
}

Result<std::uint64_t> DocumentSession::beginComposition(std::string_view id) {
    return impl_->operate([&]() -> Result<std::uint64_t> {
        impl_->ensureMounted();
        if (impl_->active_composition && !impl_->isCompositionValid()) {
            impl_->active_composition.reset();
        }
        if (impl_->active_composition) return std::unexpected(ErrorCode::busy);
        const auto index = impl_->indexOf(id);
        if (!index) return std::unexpected(ErrorCode::stale_handle);
        const auto& control = impl_->controls[*index];
        require(bool(control.editor));
        impl_->synchronize();
        const auto session = checked(control.editor->beginInput());
        if (!session) return std::unexpected(ErrorCode::stale_handle);
        const std::uint64_t token = impl_->next_composition_token++;
        impl_->active_composition = Impl::ActiveComposition{*index, token, *session, {}, {0, 0}};
        return token;
    });
}

Result<void> DocumentSession::updateComposition(std::uint64_t token, std::string_view utf8, TextSelection sel) {
    return impl_->operate([&]() -> Result<void> {
        impl_->ensureMounted();
        if (!impl_->active_composition || impl_->active_composition->token != token) {
            return std::unexpected(ErrorCode::stale_handle);
        }
        if (!impl_->isCompositionValid()) {
            impl_->active_composition.reset();
            return std::unexpected(ErrorCode::stale_handle);
        }
        const auto bounds = textBoundaries(utf8);
        if (!bounds) return std::unexpected(bounds.error());
        const auto& graphemes = bounds->graphemes;
        if (std::ranges::find(graphemes, sel.anchor) == graphemes.end() ||
            std::ranges::find(graphemes, sel.caret) == graphemes.end()) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        impl_->active_composition->utf8.assign(utf8);
        impl_->active_composition->selection = sel;
        return {};
    });
}

Result<bool> DocumentSession::commitComposition(std::uint64_t token, std::string_view utf8) {
    return impl_->operate([&]() -> Result<bool> {
        impl_->ensureMounted();
        if (!impl_->active_composition || impl_->active_composition->token != token) {
            return std::unexpected(ErrorCode::stale_handle);
        }
        if (!impl_->isCompositionValid()) {
            impl_->active_composition.reset();
            return std::unexpected(ErrorCode::stale_handle);
        }
        const auto comp = *impl_->active_composition;
        const auto& control = impl_->controls[comp.node_index];
        impl_->synchronize();
        const auto changed = checked(control.editor->edit(
            comp.edit_session,
            TextEdit{TextEditAction::replace_selection, utf8},
            impl_->callbacks(control)));
        impl_->active_composition.reset();
        return changed;
    });
}

Result<void> DocumentSession::cancelComposition(std::uint64_t token) {
    return impl_->operate([&]() -> Result<void> {
        impl_->ensureMounted();
        if (!impl_->active_composition || impl_->active_composition->token != token) {
            return std::unexpected(ErrorCode::stale_handle);
        }
        impl_->active_composition.reset();
        return {};
    });
}

Result<std::optional<DocumentCompositionState>> DocumentSession::composition() const {
    if (impl_->owner != std::this_thread::get_id()) return std::unexpected(ErrorCode::wrong_thread);
    if (!isMounted()) return std::unexpected(ErrorCode::stale_handle);
    if (!impl_->active_composition || !impl_->isCompositionValid()) {
        return std::optional<DocumentCompositionState>{};
    }
    const auto& comp = *impl_->active_composition;
    return DocumentCompositionState{
        impl_->document.nodes[comp.node_index].id,
        comp.token,
        comp.utf8,
        comp.selection,
    };
}

Result<DocumentScrollOffset> DocumentSession::scroll(LayoutPoint point, double delta_x, double delta_y) {
    return impl_->operate([&]() -> Result<DocumentScrollOffset> {
        impl_->ensureMounted();
        require(std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(delta_x) && std::isfinite(delta_y));
        require(!impl_->frame.boxes().empty());
        const auto hit = impl_->frame.hitTest(point);
        std::size_t target_index = 0;
        if (hit) {
            const auto it = impl_->index_by_generation.find(hit->generation());
            if (it != impl_->index_by_generation.end()) {
                std::size_t cursor = it->second;
                target_index = cursor;
                // 스크롤 가능한(콘텐츠 > 뷰포트) 가장 가까운 컨테이너를 찾는다.
                while (true) {
                    const auto max_off = impl_->maxScrollFor(cursor);
                    if (max_off.x > 0.0 || max_off.y > 0.0) {
                        target_index = cursor;
                        break;
                    }
                    if (!impl_->document.nodes[cursor].parent) {
                        target_index = cursor;
                        break;
                    }
                    cursor = *impl_->document.nodes[cursor].parent;
                }
            }
        }
        auto current = impl_->scroll_offsets[target_index];
        current.x += delta_x;
        current.y += delta_y;
        const auto clamped = impl_->clampScroll(target_index, current);
        impl_->scroll_offsets[target_index] = clamped;
        return clamped;
    });
}

Result<DocumentScrollOffset> DocumentSession::scrollOffset(std::string_view id) const {
    if (impl_->owner != std::this_thread::get_id()) return std::unexpected(ErrorCode::wrong_thread);
    if (!isMounted()) return std::unexpected(ErrorCode::stale_handle);
    const auto index = impl_->indexOf(id);
    if (!index) return std::unexpected(ErrorCode::stale_handle);
    return impl_->scroll_offsets[*index];
}

Result<DocumentScrollOffset> DocumentSession::setScrollOffset(std::string_view id, DocumentScrollOffset offset) {
    return impl_->operate([&]() -> Result<DocumentScrollOffset> {
        impl_->ensureMounted();
        require(std::isfinite(offset.x) && std::isfinite(offset.y));
        const auto index = impl_->indexOf(id);
        if (!index) return std::unexpected(ErrorCode::stale_handle);
        const auto clamped = impl_->clampScroll(*index, offset);
        impl_->scroll_offsets[*index] = clamped;
        return clamped;
    });
}

Result<std::uint64_t> DocumentSession::applyBindings(std::span<const DocumentBindingWrite> writes) {
    return impl_->operate([&]() -> Result<std::uint64_t> {
        impl_->ensureMounted();
        const auto bindings = checked(impl_->store_ref->inspectBindings());
        std::vector<StateWrite> state_writes;
        state_writes.reserve(writes.size());
        std::unordered_set<std::string_view> seen;
        for (const auto& w : writes) {
            require(!w.field_name.empty() && seen.insert(w.field_name).second);
            const auto field_it = std::ranges::find(impl_->host.fields, w.field_name, &DocumentField::name);
            require(field_it != impl_->host.fields.end());
            const auto entry_it = std::ranges::find(bindings.fields, field_it->field, &StateBindingField::field);
            require(entry_it != bindings.fields.end() && !entry_it->computed);
            state_writes.push_back({field_it->field, w.value});
        }
        const auto rev = checked(impl_->store_ref->transact(state_writes));
        impl_->synchronize();
        return rev;
    });
}

Result<void> DocumentSession::invokeCommand(std::string_view command_name) {
    return impl_->operate([&]() -> Result<void> {
        impl_->ensureMounted();
        require(!command_name.empty());
        const auto it = std::ranges::find(impl_->host.commands, command_name, &DocumentCommand::name);
        require(it != impl_->host.commands.end());
        const auto* fn = std::get_if<DocumentCommand::Invoke>(&it->handler);
        require(fn != nullptr && bool(*fn));
        checked((*fn)());
        impl_->synchronize();
        return {};
    });
}

Result<void> DocumentSession::invokeEditCommand(std::string_view command_name, std::string_view proposal) {
    return impl_->operate([&]() -> Result<void> {
        impl_->ensureMounted();
        require(!command_name.empty());
        const auto it = std::ranges::find(impl_->host.commands, command_name, &DocumentCommand::name);
        require(it != impl_->host.commands.end());
        const auto* fn = std::get_if<DocumentCommand::Edit>(&it->handler);
        require(fn != nullptr && bool(*fn));
        checked((*fn)(proposal));
        impl_->synchronize();
        return {};
    });
}

double DocumentSession::activeBreakpointWidth() const noexcept {
    return impl_ ? impl_->last_breakpoint_width : 0.0;
}

Result<LayoutRect> DocumentSession::resolvedBounds(std::string_view id) const {
    if (impl_->owner != std::this_thread::get_id()) return std::unexpected(ErrorCode::wrong_thread);
    if (!isMounted()) return std::unexpected(ErrorCode::stale_handle);
    const auto index = impl_->indexOf(id);
    if (!index) return std::unexpected(ErrorCode::stale_handle);
    if (*index >= impl_->resolved_bounds.size()) return std::unexpected(ErrorCode::invalid_argument);
    return impl_->resolved_bounds[*index];
}

std::uint64_t DocumentSession::reloadVersion() const noexcept {
    return impl_ ? impl_->reload_version : 0;
}

Result<DocumentReloadResult> DocumentSession::reload(
    std::uint64_t candidate_version, Document candidate, LayoutConstraints offer) {
    return impl_->operate([&]() -> Result<DocumentReloadResult> {
        return impl_->reloadImpl(candidate_version, std::move(candidate), offer);
    });
}

const LayoutFrame& DocumentSession::layout() const & noexcept { return impl_->frame; }
const DisplayList& DocumentSession::display() const & noexcept { return impl_->display; }

} // namespace graphics_ui::core
