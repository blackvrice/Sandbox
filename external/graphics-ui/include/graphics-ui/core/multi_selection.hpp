#pragma once

#include <graphics-ui/core/application_host.hpp>
#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/data_views.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace graphics_ui::core {

enum class HiddenSelectionPolicy : std::uint8_t {
    preserve_hidden = 0, // 필터/접힘으로 일시 숨겨진 항목의 선택을 키 기준으로 보존.
    deselect_hidden,     // 현재 가시 투영에 없는 항목은 자동 선택 해제.
};

enum class SelectionDeltaOp : std::uint8_t {
    add = 0,
    remove,
    toggle,
};

struct SelectionDelta {
    SelectionDeltaOp op{SelectionDeltaOp::add};
    ListItemKey key{};
};

struct MultiSelectionOptions {
    HiddenSelectionPolicy hidden_policy{HiddenSelectionPolicy::preserve_hidden};
    std::size_t page_step = 20;
};

struct SelectionKeyResult {
    bool handled{};
    bool selection_changed{};
    bool focus_changed{};
    std::optional<ListItemKey> reveal_key;
    std::uint64_t revision{};
    bool operator==(const SelectionKeyResult&) const = default;
};

// ListView / TableView / TreeView 공통 안정 키 기반 다중 선택 모델.
// 정렬·필터·삭제·10만 행 규모 범위 선택, anchor/focus 추적, 원자적 배치 변경 및 stale 개정 거부를 제공한다.
class MultiSelectionModel {
public:
    [[nodiscard]] static Result<std::unique_ptr<MultiSelectionModel>> create(
        MultiSelectionOptions options = {});

    MultiSelectionModel(const MultiSelectionModel&) = delete;
    MultiSelectionModel& operator=(const MultiSelectionModel&) = delete;
    ~MultiSelectionModel() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] HiddenSelectionPolicy hiddenPolicy() const noexcept;
    [[nodiscard]] std::size_t selectedCount() const noexcept;
    [[nodiscard]] std::size_t visibleSelectedCount() const noexcept;
    [[nodiscard]] std::size_t visibleCount() const noexcept;
    [[nodiscard]] bool isSelected(ListItemKey key) const noexcept;
    [[nodiscard]] std::optional<ListItemKey> anchor() const noexcept;
    [[nodiscard]] std::optional<ListItemKey> focused() const noexcept;

    // 현재 가시 정렬 순서대로 선택된 키 목록 반환.
    [[nodiscard]] Result<std::vector<ListItemKey>> selectedVisibleKeys() const;

    // 전체 모델 키 집합과 현재 정렬/필터된 가시 키 순서를 동기화한다.
    // 삭제된 키는 항상 제거하며, 숨겨진 키는 hiddenPolicy에 따라 보존하거나 해제한다.
    [[nodiscard]] Result<void> syncProjection(
        std::span<const ListItemKey> all_model_keys,
        std::span<const ListItemKey> visible_ordered_keys);

    // 단일/토글/범위/전체/초기화 선택 연산.
    [[nodiscard]] Result<std::uint64_t> selectSingle(ListItemKey key);
    [[nodiscard]] Result<std::uint64_t> toggle(ListItemKey key);
    [[nodiscard]] Result<std::uint64_t> selectRangeTo(ListItemKey target, bool additive = false);
    [[nodiscard]] Result<std::uint64_t> selectAllVisible();
    [[nodiscard]] std::uint64_t clearSelection() noexcept;
    [[nodiscard]] Result<std::uint64_t> setFocused(std::optional<ListItemKey> key) noexcept;

    // 원자적 배치 변경 (expected_revision 불일치 시 stale_handle, 유효하지 않은 키 포함 시 전체 롤백)
    [[nodiscard]] Result<std::uint64_t> applyBatch(
        std::uint64_t expected_revision,
        std::span<const SelectionDelta> deltas);

    // 키보드 탐색·다중 선택 라우팅 (Up/Down/Home/End/PageUp/PageDown + Shift/Ctrl, Ctrl+A, Esc)
    [[nodiscard]] Result<SelectionKeyResult> handleKey(KeyAction action, KeyChord chord);

private:
    struct Impl;
    explicit MultiSelectionModel(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
