#include <graphics-ui/core/drag_drop.hpp>

#include <algorithm>
#include <cmath>
#include <new>

namespace graphics_ui::core {
namespace {

bool containsPoint(const LayoutRect& r, LayoutPoint p) noexcept {
    return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y && p.y < r.y + r.height;
}

bool validRect(const LayoutRect& r) noexcept {
    return std::isfinite(r.x) && std::isfinite(r.y) &&
           std::isfinite(r.width) && std::isfinite(r.height) &&
           r.width >= 0.0 && r.height >= 0.0;
}

bool validPoint(LayoutPoint p) noexcept {
    return std::isfinite(p.x) && std::isfinite(p.y);
}

bool hasModifier(KeyModifiers mods, KeyModifiers flag) noexcept {
    return (static_cast<unsigned>(mods) & static_cast<unsigned>(flag)) != 0;
}

bool mimeAccepted(const DropTargetSpec& target, std::string_view mime_type) noexcept {
    for (const auto& accepted : target.accepted_mime_types) {
        if (accepted == mime_type || accepted == "*") return true;
    }
    return false;
}

DragOperation negotiateOperation(
    DragOperation source_allowed,
    DragOperation target_allowed,
    bool prefer_copy) noexcept {
    const DragOperation common = source_allowed & target_allowed;
    if (common == DragOperation::none) return DragOperation::none;
    if (prefer_copy && hasDragOperation(common, DragOperation::copy)) return DragOperation::copy;
    if (hasDragOperation(common, DragOperation::move)) return DragOperation::move;
    if (hasDragOperation(common, DragOperation::copy)) return DragOperation::copy;
    if (hasDragOperation(common, DragOperation::link)) return DragOperation::link;
    return DragOperation::none;
}

struct ActiveSession {
    DragSessionId id{};
    ComponentHandle source;
    DragPayload payload;
    DragOperation allowed_operations{DragOperation::none};
    bool keyboard_mode{};
    bool prefer_copy{};
    LayoutPoint pointer;
    std::string preview_label;
    std::optional<ComponentHandle> active_target;
    std::optional<LayoutRect> target_bounds;
    DragOperation effective_operation{DragOperation::none};
};

} // namespace

struct DragDropManager::Impl {
    const ComponentTree* tree;
    DragSessionId next_id{1};
    std::vector<DropTargetSpec> targets;
    std::optional<ActiveSession> session;

    explicit Impl(const ComponentTree& t) noexcept : tree(&t) {}

    bool isAliveVisible(ComponentHandle handle) const noexcept {
        const auto info = tree->resolve(handle);
        return info.has_value() && info->effectively_visible;
    }

    bool isAlive(ComponentHandle handle) const noexcept {
        return tree->resolve(handle).has_value();
    }

    DragOperation evaluateTarget(
        const DropTargetSpec& target,
        const ActiveSession& s,
        bool prefer_copy) const {
        if (!isAliveVisible(target.handle)) return DragOperation::none;
        if (!mimeAccepted(target, s.payload.mime_type)) return DragOperation::none;
        const DragOperation op = negotiateOperation(s.allowed_operations, target.allowed_operations, prefer_copy);
        if (op == DragOperation::none) return DragOperation::none;
        if (target.can_accept && !target.can_accept(s.payload, op)) return DragOperation::none;
        return op;
    }

    std::vector<std::size_t> compatibleTargetIndices(const ActiveSession& s) const {
        std::vector<std::size_t> indices;
        for (std::size_t i = 0; i < targets.size(); ++i) {
            if (evaluateTarget(targets[i], s, s.prefer_copy) != DragOperation::none) {
                indices.push_back(i);
            }
        }
        return indices;
    }

    void selectKeyboardTargetIndex(std::size_t idx) {
        auto& s = *session;
        const auto& t = targets[idx];
        s.active_target = t.handle;
        s.target_bounds = t.bounds;
        s.pointer = LayoutPoint{t.bounds.x + t.bounds.width * 0.5, t.bounds.y + t.bounds.height * 0.5};
        s.effective_operation = evaluateTarget(t, s, s.prefer_copy);
    }

    DragDropResult cancelSourceUnmounted() {
        DragDropResult res;
        res.outcome = DragSessionOutcome::cancelled_source_unmounted;
        res.source = session->source;
        session.reset();
        return res;
    }
};

DragDropManager::DragDropManager(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
DragDropManager::~DragDropManager() noexcept = default;

Result<std::unique_ptr<DragDropManager>> DragDropManager::create(const ComponentTree& tree) {
    try {
        return std::unique_ptr<DragDropManager>(new DragDropManager(std::make_unique<Impl>(tree)));
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

bool DragDropManager::isDragging() const noexcept { return impl_->session.has_value(); }

DragVisualState DragDropManager::visualState() const {
    if (!impl_->session) return {};
    const auto& s = *impl_->session;
    return DragVisualState{
        s.id,
        true,
        s.keyboard_mode,
        s.pointer,
        s.preview_label,
        s.active_target,
        s.target_bounds,
        s.effective_operation,
    };
}

Result<void> DragDropManager::registerTarget(DropTargetSpec spec) {
    if (!impl_->isAlive(spec.handle)) return std::unexpected(ErrorCode::stale_handle);
    if (!validRect(spec.bounds) || spec.accepted_mime_types.empty() || spec.allowed_operations == DragOperation::none) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    for (const auto& mime : spec.accepted_mime_types) {
        if (mime.empty()) return std::unexpected(ErrorCode::invalid_argument);
    }
    try {
        auto it = std::find_if(impl_->targets.begin(), impl_->targets.end(), [&](const DropTargetSpec& existing) {
            return existing.handle == spec.handle;
        });
        if (it != impl_->targets.end()) {
            *it = std::move(spec);
        } else {
            impl_->targets.push_back(std::move(spec));
        }
        return {};
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<void> DragDropManager::unregisterTarget(ComponentHandle handle) noexcept {
    auto it = std::find_if(impl_->targets.begin(), impl_->targets.end(), [&](const DropTargetSpec& existing) {
        return existing.handle == handle;
    });
    if (it == impl_->targets.end()) return std::unexpected(ErrorCode::stale_handle);
    impl_->targets.erase(it);
    if (impl_->session && impl_->session->active_target == handle) {
        impl_->session->active_target.reset();
        impl_->session->target_bounds.reset();
        impl_->session->effective_operation = DragOperation::none;
    }
    return {};
}

void DragDropManager::clearTargets() noexcept {
    impl_->targets.clear();
    if (impl_->session) {
        impl_->session->active_target.reset();
        impl_->session->target_bounds.reset();
        impl_->session->effective_operation = DragOperation::none;
    }
}

Result<DragSessionId> DragDropManager::beginDrag(
    ComponentHandle source,
    DragPayload payload,
    DragOperation allowed_operations,
    LayoutPoint start_point,
    std::string preview_label) {
    if (impl_->session.has_value()) return std::unexpected(ErrorCode::busy);
    if (!impl_->isAlive(source)) return std::unexpected(ErrorCode::stale_handle);
    if (payload.mime_type.empty() || payload.bytes.size() > drag_payload_byte_limit ||
        allowed_operations == DragOperation::none || !validPoint(start_point)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    try {
        ActiveSession s;
        s.id = impl_->next_id++;
        s.source = source;
        s.payload = std::move(payload);
        s.allowed_operations = allowed_operations;
        s.keyboard_mode = false;
        s.pointer = start_point;
        s.preview_label = std::move(preview_label);
        const DragSessionId id = s.id;
        impl_->session = std::move(s);
        return id;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

Result<DragSessionId> DragDropManager::beginKeyboardDrag(
    ComponentHandle source,
    DragPayload payload,
    DragOperation allowed_operations,
    std::string preview_label) {
    auto id = beginDrag(source, std::move(payload), allowed_operations, LayoutPoint{0.0, 0.0}, std::move(preview_label));
    if (!id) return id;
    impl_->session->keyboard_mode = true;
    const auto compatible = impl_->compatibleTargetIndices(*impl_->session);
    if (!compatible.empty()) {
        impl_->selectKeyboardTargetIndex(compatible.front());
    }
    return id;
}

Result<DragDropResult> DragDropManager::updatePointer(
    DragSessionId session_id,
    LayoutPoint pointer,
    KeyModifiers modifiers) {
    if (!impl_->session || impl_->session->id != session_id) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!validPoint(pointer)) return std::unexpected(ErrorCode::invalid_argument);
    if (!impl_->isAlive(impl_->session->source)) {
        return impl_->cancelSourceUnmounted();
    }

    auto& s = *impl_->session;
    s.pointer = pointer;
    s.prefer_copy = hasModifier(modifiers, KeyModifiers::control);
    s.active_target.reset();
    s.target_bounds.reset();
    s.effective_operation = DragOperation::none;

    // z_order가 가장 높은 생존·가시 타깃 우선 선택
    std::optional<std::size_t> best_idx;
    for (std::size_t i = 0; i < impl_->targets.size(); ++i) {
        const auto& t = impl_->targets[i];
        if (!impl_->isAliveVisible(t.handle)) continue;
        if (!containsPoint(t.bounds, pointer)) continue;
        if (!best_idx || t.z_order >= impl_->targets[*best_idx].z_order) {
            best_idx = i;
        }
    }

    if (best_idx) {
        const auto& t = impl_->targets[*best_idx];
        const DragOperation op = impl_->evaluateTarget(t, s, s.prefer_copy);
        if (op != DragOperation::none) {
            s.active_target = t.handle;
            s.target_bounds = t.bounds;
            s.effective_operation = op;
        }
    }

    return DragDropResult{
        DragSessionOutcome::active,
        s.source,
        s.active_target,
        s.effective_operation,
        std::nullopt,
    };
}

Result<DragDropResult> DragDropManager::drop(DragSessionId session_id) {
    if (!impl_->session || impl_->session->id != session_id) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!impl_->isAlive(impl_->session->source)) {
        return impl_->cancelSourceUnmounted();
    }

    auto s = std::move(*impl_->session);
    impl_->session.reset();

    if (s.active_target && s.effective_operation != DragOperation::none) {
        auto it = std::find_if(impl_->targets.begin(), impl_->targets.end(), [&](const DropTargetSpec& t) {
            return t.handle == *s.active_target;
        });
        if (it != impl_->targets.end()) {
            const DragOperation rechecked = impl_->evaluateTarget(*it, s, s.prefer_copy);
            if (rechecked != DragOperation::none) {
                return DragDropResult{
                    DragSessionOutcome::committed,
                    s.source,
                    s.active_target,
                    rechecked,
                    std::move(s.payload),
                };
            }
        }
    }

    return DragDropResult{
        DragSessionOutcome::cancelled_rejected,
        s.source,
        std::nullopt,
        DragOperation::none,
        std::nullopt,
    };
}

Result<DragDropResult> DragDropManager::cancel(DragSessionId session_id) {
    if (!impl_->session || impl_->session->id != session_id) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    const ComponentHandle src = impl_->session->source;
    impl_->session.reset();
    return DragDropResult{
        DragSessionOutcome::cancelled_by_user,
        src,
        std::nullopt,
        DragOperation::none,
        std::nullopt,
    };
}

Result<DragDropResult> DragDropManager::handleKey(
    DragSessionId session_id,
    KeyAction action,
    KeyChord chord) {
    if (!impl_->session || impl_->session->id != session_id) {
        return std::unexpected(ErrorCode::stale_handle);
    }
    if (!impl_->isAlive(impl_->session->source)) {
        return impl_->cancelSourceUnmounted();
    }
    if (action != KeyAction::down) {
        return DragDropResult{
            DragSessionOutcome::active,
            impl_->session->source,
            impl_->session->active_target,
            impl_->session->effective_operation,
            std::nullopt,
        };
    }

    if (chord.key == keyCode(LogicalKey::escape)) {
        return cancel(session_id);
    }
    if (chord.key == keyCode(LogicalKey::enter) || chord.key == keyCode(LogicalKey::space)) {
        return drop(session_id);
    }

    auto& s = *impl_->session;
    if (chord.key == keyCode(LogicalKey::c)) {
        s.prefer_copy = true;
    } else if (chord.key == keyCode(LogicalKey::m)) {
        s.prefer_copy = false;
    }

    const auto compatible = impl_->compatibleTargetIndices(s);
    if (compatible.empty()) {
        s.active_target.reset();
        s.target_bounds.reset();
        s.effective_operation = DragOperation::none;
        return DragDropResult{DragSessionOutcome::active, s.source, std::nullopt, DragOperation::none, std::nullopt};
    }

    const bool shift = hasModifier(chord.modifiers, KeyModifiers::shift);
    int dir = 0;
    if ((chord.key == keyCode(LogicalKey::tab) && !shift) ||
        chord.key == keyCode(LogicalKey::down) || chord.key == keyCode(LogicalKey::right)) {
        dir = +1;
    } else if ((chord.key == keyCode(LogicalKey::tab) && shift) ||
               chord.key == keyCode(LogicalKey::up) || chord.key == keyCode(LogicalKey::left)) {
        dir = -1;
    }

    std::size_t pos = 0;
    bool found = false;
    if (s.active_target) {
        for (std::size_t i = 0; i < compatible.size(); ++i) {
            if (impl_->targets[compatible[i]].handle == *s.active_target) {
                pos = i;
                found = true;
                break;
            }
        }
    }

    if (dir != 0) {
        const std::size_t n = compatible.size();
        pos = found
            ? (dir > 0 ? (pos + 1) % n : (pos + n - 1) % n)
            : (dir > 0 ? 0 : n - 1);
    } else if (!found) {
        pos = 0;
    }
    impl_->selectKeyboardTargetIndex(compatible[pos]);

    return DragDropResult{
        DragSessionOutcome::active,
        s.source,
        s.active_target,
        s.effective_operation,
        std::nullopt,
    };
}

Result<std::vector<RenderCommand>> DragDropManager::buildDisplayList(LayoutSize viewport) const {
    if (!std::isfinite(viewport.width) || !std::isfinite(viewport.height) ||
        viewport.width < 0.0 || viewport.height < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    try {
        std::vector<RenderCommand> cmds;
        if (!impl_->session) return cmds;
        const auto& s = *impl_->session;

        cmds.push_back(PushClip{LayoutRect{0.0, 0.0, viewport.width, viewport.height}});
        if (s.target_bounds && s.effective_operation != DragOperation::none) {
            const RenderColor hl = (s.effective_operation == DragOperation::copy)
                ? RenderColor{0x16, 0xA3, 0x4A, 0x60}
                : RenderColor{0x25, 0x63, 0xEB, 0x60};
            cmds.push_back(FillRect{*s.target_bounds, hl});
        }
        const LayoutRect badge{
            std::clamp(s.pointer.x + 12.0, 0.0, std::max(0.0, viewport.width - 120.0)),
            std::clamp(s.pointer.y + 12.0, 0.0, std::max(0.0, viewport.height - 24.0)),
            std::min(120.0, viewport.width),
            std::min(24.0, viewport.height),
        };
        cmds.push_back(FillRect{badge, RenderColor{0x1E, 0x29, 0x3B, 0xE0}});
        if (!s.preview_label.empty()) {
            cmds.push_back(DrawText{badge, FontId{1}, 12.0, s.preview_label, RenderColor{0xF8, 0xFA, 0xFC, 0xFF}});
        }
        cmds.push_back(PopClip{});
        return cmds;
    } catch (const std::bad_alloc&) {
        return std::unexpected(ErrorCode::out_of_memory);
    }
}

} // namespace graphics_ui::core
