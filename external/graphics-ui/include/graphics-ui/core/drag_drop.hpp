#pragma once

#include <graphics-ui/core/application_host.hpp>
#include <graphics-ui/core/component_tree.hpp>
#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>
#include <graphics-ui/core/render.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace graphics_ui::core {

using DragSessionId = std::uint64_t;

enum class DragOperation : std::uint8_t {
    none = 0,
    copy = 1,
    move = 2,
    link = 4,
};

constexpr DragOperation operator|(DragOperation a, DragOperation b) noexcept {
    return static_cast<DragOperation>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}

constexpr DragOperation operator&(DragOperation a, DragOperation b) noexcept {
    return static_cast<DragOperation>(static_cast<unsigned>(a) & static_cast<unsigned>(b));
}

constexpr bool hasDragOperation(DragOperation value, DragOperation flag) noexcept {
    return (static_cast<unsigned>(value) & static_cast<unsigned>(flag)) != 0;
}

inline constexpr std::size_t drag_payload_byte_limit = 16 * 1024 * 1024;

struct DragPayload {
    std::string mime_type;
    std::vector<std::byte> bytes;
    bool operator==(const DragPayload&) const = default;
};

struct DropTargetSpec {
    ComponentHandle handle;
    LayoutRect bounds;
    std::vector<std::string> accepted_mime_types;
    DragOperation allowed_operations{DragOperation::copy | DragOperation::move};
    std::int32_t z_order{};
    std::function<bool(const DragPayload&, DragOperation)> can_accept;
};

enum class DragSessionOutcome : std::uint8_t {
    active = 0,
    committed,
    cancelled_by_user,
    cancelled_rejected,
    cancelled_source_unmounted,
};

struct DragVisualState {
    DragSessionId session_id{};
    bool active{};
    bool keyboard_mode{};
    LayoutPoint pointer;
    std::string preview_label;
    std::optional<ComponentHandle> active_target;
    std::optional<LayoutRect> target_bounds;
    DragOperation effective_operation{DragOperation::none};
    bool operator==(const DragVisualState&) const = default;
};

struct DragDropResult {
    DragSessionOutcome outcome{DragSessionOutcome::active};
    ComponentHandle source;
    std::optional<ComponentHandle> target;
    DragOperation operation{DragOperation::none};
    std::optional<DragPayload> payload;
};

// ComponentTree 세대 검증 기반 OS 독립 범용 Drag & Drop 세션 관리자.
// 타입 페이로드 협상, 최상위 z-order 히트 테스트, cross-panel move/copy/cancel,
// 키보드 대체 경로 및 stale source/target 거부를 제공한다.
class DragDropManager {
public:
    [[nodiscard]] static Result<std::unique_ptr<DragDropManager>> create(const ComponentTree& tree);

    DragDropManager(const DragDropManager&) = delete;
    DragDropManager& operator=(const DragDropManager&) = delete;
    ~DragDropManager() noexcept;

    [[nodiscard]] bool isDragging() const noexcept;
    [[nodiscard]] DragVisualState visualState() const;

    // 드롭 타깃 등록·해제 (비생존 핸들은 stale_handle 거부)
    [[nodiscard]] Result<void> registerTarget(DropTargetSpec spec);
    [[nodiscard]] Result<void> unregisterTarget(ComponentHandle handle) noexcept;
    void clearTargets() noexcept;

    // 포인터 / 키보드 드래그 시작.
    [[nodiscard]] Result<DragSessionId> beginDrag(
        ComponentHandle source,
        DragPayload payload,
        DragOperation allowed_operations,
        LayoutPoint start_point,
        std::string preview_label = {});

    [[nodiscard]] Result<DragSessionId> beginKeyboardDrag(
        ComponentHandle source,
        DragPayload payload,
        DragOperation allowed_operations,
        std::string preview_label = {});

    // 포인터 이동·드롭·취소.
    [[nodiscard]] Result<DragDropResult> updatePointer(
        DragSessionId session_id,
        LayoutPoint pointer,
        KeyModifiers modifiers = KeyModifiers::none);

    [[nodiscard]] Result<DragDropResult> drop(DragSessionId session_id);
    [[nodiscard]] Result<DragDropResult> cancel(DragSessionId session_id);

    // 키보드 대체 드래그 조작 (Tab/방향키 타깃 순환, C/M 모드 전환, Enter 드롭, Esc 취소)
    [[nodiscard]] Result<DragDropResult> handleKey(
        DragSessionId session_id,
        KeyAction action,
        KeyChord chord);

    // 현재 드래그 시각 상태(타깃 강조 + 프리뷰 배지)를 RenderCommand로 생성.
    [[nodiscard]] Result<std::vector<RenderCommand>> buildDisplayList(LayoutSize viewport) const;

private:
    struct Impl;
    explicit DragDropManager(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
