#pragma once

#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/render.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace graphics_ui::core {

using PropertyTargetId = std::uint64_t;

enum class PropertyValueKind : std::uint8_t {
    boolean = 0,
    integer,
    floating,
    text,
    color,
};

using PropertyValue = std::variant<bool, std::int64_t, double, std::string, RenderColor>;

[[nodiscard]] constexpr PropertyValueKind propertyValueKind(const PropertyValue& value) noexcept {
    return static_cast<PropertyValueKind>(value.index());
}

struct PropertySchema {
    std::string id;
    std::string label;
    std::string category;
    PropertyValueKind kind{PropertyValueKind::text};
    bool read_only{};
    std::optional<double> min_number;
    std::optional<double> max_number;
    std::optional<std::size_t> max_text_bytes;
    std::function<Result<void>(const PropertyValue&)> validator;
};

struct PropertyTargetEntry {
    PropertyTargetId target_id{};
    std::vector<std::pair<std::string, PropertyValue>> values;
};

struct PropertyRowView {
    std::string id;
    std::string label;
    std::string category;
    PropertyValueKind kind{PropertyValueKind::text};
    bool read_only{};
    bool mixed{};
    std::optional<PropertyValue> common_value;
    bool operator==(const PropertyRowView&) const = default;
};

struct PropertyWrite {
    std::string property_id;
    PropertyValue value;
};

struct PropertyGridOptions {
    std::size_t max_undo_entries = 256;
};

// 타입 속성 스키마, 검증기, 다중 객체 혼합 값(mixed value), 원자적 다중 편집 트랜잭션 및.
// Undo/Redo를 제공하는 OS 독립 Core PropertyGrid 모델.
class PropertyGridModel {
public:
    [[nodiscard]] static Result<std::unique_ptr<PropertyGridModel>> create(
        std::span<const PropertySchema> schema,
        PropertyGridOptions options = {});

    PropertyGridModel(const PropertyGridModel&) = delete;
    PropertyGridModel& operator=(const PropertyGridModel&) = delete;
    ~PropertyGridModel() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] bool canUndo() const noexcept;
    [[nodiscard]] bool canRedo() const noexcept;
    [[nodiscard]] std::size_t undoCount() const noexcept;
    [[nodiscard]] std::size_t redoCount() const noexcept;

    // 대상 객체 등록·갱신·선택.
    [[nodiscard]] Result<void> upsertTarget(const PropertyTargetEntry& entry);
    [[nodiscard]] Result<void> removeTarget(PropertyTargetId target_id) noexcept;
    [[nodiscard]] Result<void> setSelectedTargets(std::span<const PropertyTargetId> target_ids);
    [[nodiscard]] std::vector<PropertyTargetId> selectedTargets() const;

    // 조회 (혼합 값 자동 계산 및 필터 지원)
    [[nodiscard]] Result<PropertyValue> readTargetProperty(PropertyTargetId target_id, std::string_view property_id) const;
    [[nodiscard]] Result<std::vector<PropertyRowView>> rows(std::string_view filter_substring = {}) const;

    // 원자적 단일/다중 속성 쓰기 (검증 실패 또는 stale revision 시 이전 상태 완전 보존)
    [[nodiscard]] Result<std::uint64_t> applyWrite(std::uint64_t expected_revision, const PropertyWrite& write);
    [[nodiscard]] Result<std::uint64_t> applyWrites(
        std::uint64_t expected_revision,
        std::span<const PropertyWrite> writes);

    // 원자적 Undo / Redo (다중 객체의 기존 개별 혼합 값까지 정확히 복원)
    [[nodiscard]] Result<std::uint64_t> undo(std::uint64_t expected_revision);
    [[nodiscard]] Result<std::uint64_t> redo(std::uint64_t expected_revision);
    void clearHistory() noexcept;

private:
    struct Impl;
    explicit PropertyGridModel(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
