#pragma once

#include <graphics-ui/core/application_host.hpp>
#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

// ---------- DialogManager ----------

using DialogId = std::uint64_t;

enum class DialogModality : std::uint8_t {
    modeless = 0,
    modal,
};

enum class DialogResultKind : std::uint8_t {
    accepted = 0,
    rejected,
    cancelled,
    closed_by_host,
};

struct DialogSpec {
    std::string title;
    DialogModality modality{DialogModality::modal};
    LayoutSize preferred_size{360.0, 220.0};
    bool close_on_escape{true};
    bool close_on_backdrop{false};
    std::optional<ComponentHandle> restore_focus_target;
    bool operator==(const DialogSpec&) const = default;
};

struct DialogCloseInfo {
    DialogId id{};
    DialogResultKind result{DialogResultKind::cancelled};
    std::optional<ComponentHandle> restored_focus;
    bool operator==(const DialogCloseInfo&) const = default;
};

struct DialogInputResult {
    bool consumed{};
    bool blocked_by_modal{};
    std::optional<DialogCloseInfo> closed;
    bool operator==(const DialogInputResult&) const = default;
};

struct DialogLayoutEntry {
    DialogId id{};
    std::string title;
    DialogModality modality{DialogModality::modal};
    LayoutRect bounds;
    bool is_topmost{};
    bool operator==(const DialogLayoutEntry&) const = default;
};

// 중첩 Modal/Modeless 다이얼로그 스택, 입력 차단, Esc 닫기, 포커스 복원 및 재진입 안전 콜백 수명을 관리한다.
class DialogManager {
public:
    using ResultCallback = std::function<void(DialogId, DialogResultKind, std::string_view payload)>;

    [[nodiscard]] static Result<std::unique_ptr<DialogManager>> create();

    DialogManager(const DialogManager&) = delete;
    DialogManager& operator=(const DialogManager&) = delete;
    ~DialogManager() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] std::size_t depth() const noexcept;
    [[nodiscard]] bool hasActiveModal() const noexcept;
    [[nodiscard]] std::optional<DialogId> topmostDialog() const noexcept;
    [[nodiscard]] bool isInputBlockedFor(std::optional<DialogId> target_dialog) const noexcept;

    [[nodiscard]] Result<DialogId> openDialog(DialogSpec spec, ResultCallback on_result = {});
    [[nodiscard]] Result<DialogCloseInfo> closeDialog(
        DialogId id,
        DialogResultKind result,
        std::string_view payload = {});

    [[nodiscard]] Result<DialogInputResult> handleKey(KeyAction action, KeyChord chord);
    [[nodiscard]] Result<DialogInputResult> handlePointer(
        PointerAction action,
        LayoutPoint position,
        LayoutRect viewport);
    [[nodiscard]] Result<std::vector<DialogLayoutEntry>> arrange(LayoutRect viewport) const;

private:
    struct Impl;
    explicit DialogManager(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

// ---------- TooltipController ----------

enum class TooltipState : std::uint8_t {
    hidden = 0,
    pending_show,
    visible,
    pending_hide,
};

struct TooltipSpec {
    std::uint64_t owner_id{};
    std::string text;
    LayoutRect anchor_bounds{};
    LayoutSize preferred_size{160.0, 28.0};
    std::uint64_t show_delay_ms{500};
    std::uint64_t hide_delay_ms{100};
    double gap_px{6.0};
    bool operator==(const TooltipSpec&) const = default;
};

struct TooltipFrame {
    TooltipState state{TooltipState::hidden};
    std::uint64_t owner_id{};
    std::string text;
    LayoutRect bounds{};
    bool flipped_above{};
    bool interactive{false}; // 항상 false (non-interactive 불변식)
    bool operator==(const TooltipFrame&) const = default;
};

// 시간 기반(show/hide delay) non-interactive 툴팁 및 앵커 반전/클램프 배치 컨트롤러.
class TooltipController {
public:
    [[nodiscard]] static Result<std::unique_ptr<TooltipController>> create();

    TooltipController(const TooltipController&) = delete;
    TooltipController& operator=(const TooltipController&) = delete;
    ~TooltipController() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] TooltipState state() const noexcept;
    [[nodiscard]] constexpr bool isInteractive() const noexcept { return false; }

    [[nodiscard]] Result<void> hoverEnter(TooltipSpec spec, std::uint64_t now_ms);
    void hoverLeave(std::uint64_t now_ms) noexcept;
    void advanceTime(std::uint64_t now_ms) noexcept;
    void cancel() noexcept;

    [[nodiscard]] Result<std::optional<TooltipFrame>> layout(LayoutRect viewport) const;

private:
    struct Impl;
    explicit TooltipController(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
