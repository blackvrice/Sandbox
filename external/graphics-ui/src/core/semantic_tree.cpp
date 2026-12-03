#include <graphics-ui/core/semantic_tree.hpp>

#include <algorithm>
#include <cmath>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace graphics_ui::core {
namespace {

bool isValidRect(LayoutRect r) noexcept {
    return std::isfinite(r.x) && std::isfinite(r.y) &&
           std::isfinite(r.width) && std::isfinite(r.height) &&
           r.width >= 0.0 && r.height >= 0.0;
}

bool isValidUtf8(std::string_view text) noexcept {
    std::size_t i = 0;
    while (i < text.size()) {
        const auto c0 = static_cast<unsigned char>(text[i]);
        if (c0 <= 0x7F) {
            ++i;
            continue;
        }
        if (c0 >= 0xC2 && c0 <= 0xDF) {
            if (i + 1 >= text.size()) {
                return false;
            }
            if ((static_cast<unsigned char>(text[i + 1]) & 0xC0) != 0x80) {
                return false;
            }
            i += 2;
            continue;
        }
        if (c0 >= 0xE0 && c0 <= 0xEF) {
            if (i + 2 >= text.size()) {
                return false;
            }
            const auto c1 = static_cast<unsigned char>(text[i + 1]);
            const auto c2 = static_cast<unsigned char>(text[i + 2]);
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) {
                return false;
            }
            if ((c0 == 0xE0 && c1 < 0xA0) || (c0 == 0xED && c1 >= 0xA0)) {
                return false;
            }
            i += 3;
            continue;
        }
        if (c0 >= 0xF0 && c0 <= 0xF4) {
            if (i + 3 >= text.size()) {
                return false;
            }
            const auto c1 = static_cast<unsigned char>(text[i + 1]);
            const auto c2 = static_cast<unsigned char>(text[i + 2]);
            const auto c3 = static_cast<unsigned char>(text[i + 3]);
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) {
                return false;
            }
            if ((c0 == 0xF0 && c1 < 0x90) || (c0 == 0xF4 && c1 > 0x8F)) {
                return false;
            }
            i += 4;
            continue;
        }
        return false;
    }
    return true;
}

SemanticState withFocusedFlag(SemanticState state, bool focused) noexcept {
    auto bits = static_cast<std::uint32_t>(state);
    if (focused) {
        bits |= static_cast<std::uint32_t>(SemanticState::focused);
    } else {
        bits &= ~static_cast<std::uint32_t>(SemanticState::focused);
    }
    return static_cast<SemanticState>(bits);
}

} // namespace

std::string_view semanticRoleName(SemanticRole role) noexcept {
    switch (role) {
    case SemanticRole::window: return "window";
    case SemanticRole::menu_bar: return "menu_bar";
    case SemanticRole::menu: return "menu";
    case SemanticRole::menu_item: return "menu_item";
    case SemanticRole::toolbar: return "toolbar";
    case SemanticRole::status_bar: return "status_bar";
    case SemanticRole::ribbon: return "ribbon";
    case SemanticRole::dialog: return "dialog";
    case SemanticRole::tooltip: return "tooltip";
    case SemanticRole::tab_list: return "tab_list";
    case SemanticRole::tab: return "tab";
    case SemanticRole::splitter: return "splitter";
    case SemanticRole::property_grid: return "property_grid";
    case SemanticRole::property_row: return "property_row";
    case SemanticRole::tree: return "tree";
    case SemanticRole::tree_item: return "tree_item";
    case SemanticRole::list: return "list";
    case SemanticRole::list_item: return "list_item";
    case SemanticRole::node_graph: return "node_graph";
    case SemanticRole::graph_node: return "graph_node";
    case SemanticRole::canvas: return "canvas";
    case SemanticRole::code_editor: return "code_editor";
    case SemanticRole::button: return "button";
    case SemanticRole::text_input: return "text_input";
    case SemanticRole::group: return "group";
    }
    return "unknown";
}

struct SemanticTree::Impl {
    struct Entry {
        SemanticNodeSpec spec;
        ActionHandler handler;
        std::uint64_t order{};
    };

    std::unordered_map<SemanticNodeId, Entry> nodes;
    std::optional<SemanticNodeId> focused_id;
    std::uint64_t next_order{1};
    std::uint64_t revision{1};

    [[nodiscard]] bool isEffectivelyHidden(SemanticNodeId id) const noexcept {
        std::optional<SemanticNodeId> cur = id;
        std::size_t guard = 0;
        while (cur.has_value() && guard <= nodes.size()) {
            const auto it = nodes.find(*cur);
            if (it == nodes.end()) {
                return true;
            }
            if (hasSemanticState(it->second.spec.state, SemanticState::hidden)) {
                return true;
            }
            cur = it->second.spec.parent_id;
            ++guard;
        }
        return false;
    }

    [[nodiscard]] bool isDescendantOrSelf(SemanticNodeId node_id, SemanticNodeId ancestor_id) const noexcept {
        std::optional<SemanticNodeId> cur = node_id;
        std::size_t guard = 0;
        while (cur.has_value() && guard <= nodes.size()) {
            if (*cur == ancestor_id) {
                return true;
            }
            const auto it = nodes.find(*cur);
            if (it == nodes.end()) {
                return false;
            }
            cur = it->second.spec.parent_id;
            ++guard;
        }
        return false;
    }

    [[nodiscard]] std::optional<SemanticNodeId> activeModalId() const noexcept {
        std::optional<SemanticNodeId> best;
        std::uint64_t best_order = 0;
        for (const auto& [id, entry] : nodes) {
            if (hasSemanticState(entry.spec.state, SemanticState::modal) &&
                !isEffectivelyHidden(id) &&
                entry.order >= best_order) {
                best_order = entry.order;
                best = id;
            }
        }
        return best;
    }

    void collectDfs(
        std::optional<SemanticNodeId> parent,
        std::size_t depth,
        std::vector<SemanticSnapshotNode>& out) const {
        std::vector<const Entry*> children;
        for (const auto& [_, entry] : nodes) {
            if (entry.spec.parent_id == parent) {
                children.push_back(&entry);
            }
        }
        std::sort(children.begin(), children.end(), [](const Entry* a, const Entry* b) {
            return a->order < b->order;
        });

        for (const Entry* child : children) {
            SemanticNodeSpec copy = child->spec;
            copy.state = withFocusedFlag(copy.state, focused_id.has_value() && *focused_id == copy.id);
            out.push_back(SemanticSnapshotNode{std::move(copy), depth});
            collectDfs(child->spec.id, depth + 1, out);
        }
    }

    [[nodiscard]] bool isFocusable(SemanticNodeId id, std::optional<SemanticNodeId> modal_id) const noexcept {
        const auto it = nodes.find(id);
        if (it == nodes.end()) {
            return false;
        }
        const auto& s = it->second.spec;
        if (!hasSemanticState(s.state, SemanticState::enabled) ||
            !hasSemanticAction(s.actions, SemanticAction::focus) ||
            isEffectivelyHidden(id)) {
            return false;
        }
        if (modal_id.has_value() && !isDescendantOrSelf(id, *modal_id)) {
            return false;
        }
        return true;
    }
};

SemanticTree::SemanticTree(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
SemanticTree::~SemanticTree() noexcept = default;

Result<std::unique_ptr<SemanticTree>> SemanticTree::create() {
    return std::unique_ptr<SemanticTree>(new SemanticTree(std::make_unique<Impl>()));
}

std::uint64_t SemanticTree::revision() const noexcept { return impl_->revision; }
std::size_t SemanticTree::nodeCount() const noexcept { return impl_->nodes.size(); }
std::optional<SemanticNodeId> SemanticTree::focusedNode() const noexcept { return impl_->focused_id; }

std::optional<SemanticNodeSpec> SemanticTree::find(SemanticNodeId id) const {
    const auto it = impl_->nodes.find(id);
    if (it == impl_->nodes.end()) {
        return std::nullopt;
    }
    SemanticNodeSpec copy = it->second.spec;
    copy.state = withFocusedFlag(copy.state, impl_->focused_id.has_value() && *impl_->focused_id == id);
    return copy;
}

Result<void> SemanticTree::upsertNode(SemanticNodeSpec spec, ActionHandler handler) {
    if (spec.id == 0 || !isValidUtf8(spec.name) || !isValidUtf8(spec.value) ||
        !isValidUtf8(spec.description) || !isValidRect(spec.bounds)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (spec.parent_id.has_value()) {
        if (*spec.parent_id == spec.id) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
        if (!impl_->nodes.contains(*spec.parent_id)) {
            return std::unexpected(ErrorCode::stale_handle);
        }
        if (impl_->nodes.contains(spec.id) && impl_->isDescendantOrSelf(*spec.parent_id, spec.id)) {
            return std::unexpected(ErrorCode::invalid_argument);
        }
    }

    const SemanticNodeId id = spec.id;
    spec.state = withFocusedFlag(spec.state, impl_->focused_id.has_value() && *impl_->focused_id == id);

    auto it = impl_->nodes.find(id);
    if (it != impl_->nodes.end()) {
        it->second.spec = std::move(spec);
        if (handler) {
            it->second.handler = std::move(handler);
        }
    } else {
        impl_->nodes.emplace(id, Impl::Entry{std::move(spec), std::move(handler), impl_->next_order++});
    }

    // 포커스된 노드가 비활성/숨김/모달 밖이 되면 포커스 해제
    if (impl_->focused_id.has_value() && !impl_->isFocusable(*impl_->focused_id, impl_->activeModalId())) {
        impl_->focused_id.reset();
    }

    ++impl_->revision;
    return {};
}

Result<void> SemanticTree::removeNode(SemanticNodeId id) noexcept {
    if (!impl_->nodes.contains(id)) {
        return std::unexpected(ErrorCode::stale_handle);
    }

    std::vector<SemanticNodeId> to_erase;
    to_erase.push_back(id);
    for (std::size_t i = 0; i < to_erase.size(); ++i) {
        const SemanticNodeId cur = to_erase[i];
        for (const auto& [cid, entry] : impl_->nodes) {
            if (entry.spec.parent_id == std::optional<SemanticNodeId>{cur}) {
                to_erase.push_back(cid);
            }
        }
    }

    for (SemanticNodeId victim : to_erase) {
        if (impl_->focused_id == std::optional<SemanticNodeId>{victim}) {
            impl_->focused_id.reset();
        }
        impl_->nodes.erase(victim);
    }
    ++impl_->revision;
    return {};
}

Result<void> SemanticTree::setFocus(SemanticNodeId id) noexcept {
    if (!impl_->nodes.contains(id)) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!impl_->isFocusable(id, impl_->activeModalId())) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (impl_->focused_id != std::optional<SemanticNodeId>{id}) {
        impl_->focused_id = id;
        ++impl_->revision;
    }
    return {};
}

void SemanticTree::clearFocus() noexcept {
    if (impl_->focused_id.has_value()) {
        impl_->focused_id.reset();
        ++impl_->revision;
    }
}

Result<std::optional<SemanticNodeId>> SemanticTree::navigateFocus(bool forward) noexcept {
    std::vector<SemanticSnapshotNode> ordered;
    ordered.reserve(impl_->nodes.size());
    impl_->collectDfs(std::nullopt, 0, ordered);

    const auto modal = impl_->activeModalId();
    std::vector<SemanticNodeId> focusable;
    for (const auto& node : ordered) {
        if (impl_->isFocusable(node.spec.id, modal)) {
            focusable.push_back(node.spec.id);
        }
    }
    if (focusable.empty()) {
        impl_->focused_id.reset();
        return std::optional<SemanticNodeId>{};
    }

    std::optional<std::size_t> cur_idx;
    if (impl_->focused_id.has_value()) {
        for (std::size_t i = 0; i < focusable.size(); ++i) {
            if (focusable[i] == *impl_->focused_id) {
                cur_idx = i;
                break;
            }
        }
    }

    std::size_t next_idx = 0;
    if (forward) {
        next_idx = cur_idx.has_value() ? (*cur_idx + 1) % focusable.size() : 0;
    } else {
        next_idx = cur_idx.has_value() ? (*cur_idx + focusable.size() - 1) % focusable.size() : focusable.size() - 1;
    }

    if (impl_->focused_id != std::optional<SemanticNodeId>{focusable[next_idx]}) {
        impl_->focused_id = focusable[next_idx];
        ++impl_->revision;
    }
    return impl_->focused_id;
}

Result<void> SemanticTree::performAction(SemanticNodeId id, SemanticAction action) {
    const auto it = impl_->nodes.find(id);
    if (it == impl_->nodes.end()) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (action == SemanticAction::none ||
        !hasSemanticState(it->second.spec.state, SemanticState::enabled) ||
        !hasSemanticAction(it->second.spec.actions, action) ||
        impl_->isEffectivelyHidden(id)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (const auto modal = impl_->activeModalId();
        modal.has_value() && !impl_->isDescendantOrSelf(id, *modal)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (action == SemanticAction::focus) {
        return setFocus(id);
    }
    auto handler = it->second.handler;
    if (handler) {
        return handler(id, action);
    }
    return {};
}

SemanticSnapshot SemanticTree::snapshot() const {
    SemanticSnapshot snap;
    snap.revision = impl_->revision;
    snap.focused_id = impl_->focused_id;
    snap.active_modal_id = impl_->activeModalId();
    snap.nodes.reserve(impl_->nodes.size());
    impl_->collectDfs(std::nullopt, 0, snap.nodes);
    return snap;
}

std::string SemanticTree::formatSnapshotText() const {
    const auto snap = snapshot();
    std::ostringstream oss;
    for (const auto& item : snap.nodes) {
        for (std::size_t d = 0; d < item.depth; ++d) {
            oss << "  ";
        }
        oss << semanticRoleName(item.spec.role) << '#' << item.spec.id << " \"" << item.spec.name << '"';
        if (!item.spec.value.empty()) {
            oss << " value=\"" << item.spec.value << '"';
        }
        if (hasSemanticState(item.spec.state, SemanticState::focused)) {
            oss << " [focused]";
        }
        if (hasSemanticState(item.spec.state, SemanticState::modal)) {
            oss << " [modal]";
        }
        if (hasSemanticState(item.spec.state, SemanticState::selected)) {
            oss << " [selected]";
        }
        if (hasSemanticState(item.spec.state, SemanticState::checked)) {
            oss << " [checked]";
        }
        if (!hasSemanticState(item.spec.state, SemanticState::enabled)) {
            oss << " [disabled]";
        }
        if (hasSemanticState(item.spec.state, SemanticState::hidden)) {
            oss << " [hidden]";
        }
        oss << '\n';
    }
    return oss.str();
}

} // namespace graphics_ui::core
