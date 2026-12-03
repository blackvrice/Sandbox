#include <graphics-ui/core/dialog_tooltip.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace graphics_ui::core {
namespace {

bool isValidSize(LayoutSize s) noexcept {
    return std::isfinite(s.width) && std::isfinite(s.height) && s.width >= 0.0 && s.height >= 0.0;
}

bool isValidRect(LayoutRect r) noexcept {
    return std::isfinite(r.x) && std::isfinite(r.y) &&
           std::isfinite(r.width) && std::isfinite(r.height) &&
           r.width >= 0.0 && r.height >= 0.0;
}

bool isFinitePoint(LayoutPoint p) noexcept {
    return std::isfinite(p.x) && std::isfinite(p.y);
}

bool pointInRect(LayoutPoint p, LayoutRect r) noexcept {
    return p.x >= r.x && p.x <= r.x + r.width &&
           p.y >= r.y && p.y <= r.y + r.height;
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

} // namespace

// ---------- DialogManager ----------

struct DialogManager::Impl {
    struct Entry {
        DialogId id{};
        DialogSpec spec;
        ResultCallback callback;
    };
    std::vector<Entry> stack;
    DialogId next_id{1};
    std::uint64_t revision{1};

    [[nodiscard]] std::optional<std::size_t> highestModalIndex() const noexcept {
        for (std::size_t i = stack.size(); i-- > 0;) {
            if (stack[i].spec.modality == DialogModality::modal) {
                return i;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] LayoutRect computeDialogBounds(std::size_t index, LayoutRect viewport) const noexcept {
        const auto& size = stack[index].spec.preferred_size;
        const double w = std::min(size.width, viewport.width);
        const double h = std::min(size.height, viewport.height);
        const double cascade = static_cast<double>(index) * 18.0;
        const double raw_x = viewport.x + (viewport.width - w) * 0.5 + cascade;
        const double raw_y = viewport.y + (viewport.height - h) * 0.5 + cascade;
        const double x = std::clamp(raw_x, viewport.x, viewport.x + std::max(0.0, viewport.width - w));
        const double y = std::clamp(raw_y, viewport.y, viewport.y + std::max(0.0, viewport.height - h));
        return LayoutRect{x, y, w, h};
    }
};

DialogManager::DialogManager(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
DialogManager::~DialogManager() noexcept = default;

Result<std::unique_ptr<DialogManager>> DialogManager::create() {
    return std::unique_ptr<DialogManager>(new DialogManager(std::make_unique<Impl>()));
}

std::uint64_t DialogManager::revision() const noexcept { return impl_->revision; }
std::size_t DialogManager::depth() const noexcept { return impl_->stack.size(); }
bool DialogManager::hasActiveModal() const noexcept { return impl_->highestModalIndex().has_value(); }

std::optional<DialogId> DialogManager::topmostDialog() const noexcept {
    if (impl_->stack.empty()) {
        return std::nullopt;
    }
    return impl_->stack.back().id;
}

bool DialogManager::isInputBlockedFor(std::optional<DialogId> target_dialog) const noexcept {
    const auto modal_idx = impl_->highestModalIndex();
    if (!modal_idx.has_value()) {
        return false;
    }
    if (!target_dialog.has_value()) {
        return true; // 기본 호스트 창은 모달에 의해 입력 차단
    }
    for (std::size_t i = *modal_idx; i < impl_->stack.size(); ++i) {
        if (impl_->stack[i].id == *target_dialog) {
            return false;
        }
    }
    return true;
}

Result<DialogId> DialogManager::openDialog(DialogSpec spec, ResultCallback on_result) {
    if (!isValidUtf8(spec.title) || !isValidSize(spec.preferred_size) ||
        spec.preferred_size.width <= 0.0 || spec.preferred_size.height <= 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (spec.modality != DialogModality::modal && spec.modality != DialogModality::modeless) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    const DialogId id = impl_->next_id++;
    impl_->stack.push_back(Impl::Entry{id, std::move(spec), std::move(on_result)});
    ++impl_->revision;
    return id;
}

Result<DialogCloseInfo> DialogManager::closeDialog(
    DialogId id,
    DialogResultKind result,
    std::string_view payload) {
    if (!isValidUtf8(payload)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    const auto it = std::find_if(impl_->stack.begin(), impl_->stack.end(), [id](const Impl::Entry& e) {
        return e.id == id;
    });
    if (it == impl_->stack.end()) {
        return std::unexpected(ErrorCode::stale_handle);
    }

    // 콜백을 먼저 추출하고 스택에서 제거하여 재진입 시 안전하게 수명을 보장한다.
    auto callback = std::move(it->callback);
    const auto restore_target = it->spec.restore_focus_target;
    impl_->stack.erase(it);
    ++impl_->revision;

    DialogCloseInfo info;
    info.id = id;
    info.result = result;
    if (impl_->stack.empty()) {
        info.restored_focus = restore_target;
    }

    if (callback) {
        callback(id, result, payload);
    }
    return info;
}

Result<DialogInputResult> DialogManager::handleKey(KeyAction action, KeyChord chord) {
    DialogInputResult out{};
    if (impl_->stack.empty()) {
        return out;
    }

    const bool modal = hasActiveModal();
    if (action == KeyAction::down && chord.key == keyCode(LogicalKey::escape)) {
        const auto& top = impl_->stack.back();
        if (top.spec.close_on_escape) {
            auto closed = closeDialog(top.id, DialogResultKind::cancelled);
            if (!closed) {
                return std::unexpected(closed.error());
            }
            out.consumed = true;
            out.blocked_by_modal = modal;
            out.closed = *closed;
            return out;
        }
    }

    if (modal) {
        out.consumed = true;
        out.blocked_by_modal = true;
    }
    return out;
}

Result<DialogInputResult> DialogManager::handlePointer(
    PointerAction action,
    LayoutPoint position,
    LayoutRect viewport) {
    if (!isFinitePoint(position) || !isValidRect(viewport)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    DialogInputResult out{};
    if (impl_->stack.empty()) {
        return out;
    }

    const std::size_t top_idx = impl_->stack.size() - 1;
    const LayoutRect top_bounds = impl_->computeDialogBounds(top_idx, viewport);
    const bool inside_top = pointInRect(position, top_bounds);
    const bool modal = hasActiveModal();

    if (!inside_top && action == PointerAction::down && impl_->stack.back().spec.close_on_backdrop) {
        auto closed = closeDialog(impl_->stack.back().id, DialogResultKind::cancelled);
        if (!closed) {
            return std::unexpected(closed.error());
        }
        out.consumed = true;
        out.blocked_by_modal = modal;
        out.closed = *closed;
        return out;
    }

    if (inside_top || modal) {
        out.consumed = true;
        out.blocked_by_modal = modal && !inside_top;
    }
    return out;
}

Result<std::vector<DialogLayoutEntry>> DialogManager::arrange(LayoutRect viewport) const {
    if (!isValidRect(viewport)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    std::vector<DialogLayoutEntry> out;
    out.reserve(impl_->stack.size());
    for (std::size_t i = 0; i < impl_->stack.size(); ++i) {
        out.push_back(DialogLayoutEntry{
            impl_->stack[i].id,
            impl_->stack[i].spec.title,
            impl_->stack[i].spec.modality,
            impl_->computeDialogBounds(i, viewport),
            (i + 1 == impl_->stack.size()),
        });
    }
    return out;
}

// ---------- TooltipController ----------

struct TooltipController::Impl {
    TooltipState state{TooltipState::hidden};
    std::optional<TooltipSpec> spec;
    std::uint64_t transition_start_ms{};
    std::uint64_t revision{1};
};

TooltipController::TooltipController(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
TooltipController::~TooltipController() noexcept = default;

Result<std::unique_ptr<TooltipController>> TooltipController::create() {
    return std::unique_ptr<TooltipController>(new TooltipController(std::make_unique<Impl>()));
}

std::uint64_t TooltipController::revision() const noexcept { return impl_->revision; }
TooltipState TooltipController::state() const noexcept { return impl_->state; }

Result<void> TooltipController::hoverEnter(TooltipSpec spec, std::uint64_t now_ms) {
    if (spec.owner_id == 0 || spec.text.empty() || !isValidUtf8(spec.text) ||
        !isValidRect(spec.anchor_bounds) || !isValidSize(spec.preferred_size) ||
        !std::isfinite(spec.gap_px) || spec.gap_px < 0.0) {
        return std::unexpected(ErrorCode::invalid_argument);
    }

    impl_->spec = std::move(spec);
    impl_->transition_start_ms = now_ms;
    impl_->state = (impl_->spec->show_delay_ms == 0) ? TooltipState::visible : TooltipState::pending_show;
    ++impl_->revision;
    return {};
}

void TooltipController::hoverLeave(std::uint64_t now_ms) noexcept {
    if (impl_->state == TooltipState::hidden) {
        return;
    }
    if (impl_->state == TooltipState::pending_show || !impl_->spec.has_value() || impl_->spec->hide_delay_ms == 0) {
        impl_->state = TooltipState::hidden;
        impl_->spec.reset();
        ++impl_->revision;
        return;
    }
    impl_->state = TooltipState::pending_hide;
    impl_->transition_start_ms = now_ms;
    ++impl_->revision;
}

void TooltipController::advanceTime(std::uint64_t now_ms) noexcept {
    if (!impl_->spec.has_value()) {
        return;
    }
    if (impl_->state == TooltipState::pending_show) {
        if (now_ms >= impl_->transition_start_ms &&
            (now_ms - impl_->transition_start_ms) >= impl_->spec->show_delay_ms) {
            impl_->state = TooltipState::visible;
            ++impl_->revision;
        }
    } else if (impl_->state == TooltipState::pending_hide) {
        if (now_ms >= impl_->transition_start_ms &&
            (now_ms - impl_->transition_start_ms) >= impl_->spec->hide_delay_ms) {
            impl_->state = TooltipState::hidden;
            impl_->spec.reset();
            ++impl_->revision;
        }
    }
}

void TooltipController::cancel() noexcept {
    if (impl_->state != TooltipState::hidden || impl_->spec.has_value()) {
        impl_->state = TooltipState::hidden;
        impl_->spec.reset();
        ++impl_->revision;
    }
}

Result<std::optional<TooltipFrame>> TooltipController::layout(LayoutRect viewport) const {
    if (!isValidRect(viewport)) {
        return std::unexpected(ErrorCode::invalid_argument);
    }
    if (!impl_->spec.has_value() ||
        (impl_->state != TooltipState::visible && impl_->state != TooltipState::pending_hide)) {
        return std::optional<TooltipFrame>{};
    }

    const auto& s = *impl_->spec;
    const double w = std::min(s.preferred_size.width, viewport.width);
    const double h = std::min(s.preferred_size.height, viewport.height);

    // 앵커 아래쪽 우선 배치, 하단 넘치면 위쪽으로 반전
    const double below_y = s.anchor_bounds.y + s.anchor_bounds.height + s.gap_px;
    const double above_y = s.anchor_bounds.y - s.gap_px - h;
    bool flipped = false;
    double y = below_y;
    if (below_y + h > viewport.y + viewport.height && above_y >= viewport.y) {
        y = above_y;
        flipped = true;
    } else {
        y = std::clamp(below_y, viewport.y, viewport.y + std::max(0.0, viewport.height - h));
    }

    const double centered_x = s.anchor_bounds.x + (s.anchor_bounds.width - w) * 0.5;
    const double x = std::clamp(centered_x, viewport.x, viewport.x + std::max(0.0, viewport.width - w));

    return TooltipFrame{
        impl_->state,
        s.owner_id,
        s.text,
        LayoutRect{x, y, w, h},
        flipped,
        false,
    };
}

} // namespace graphics_ui::core
