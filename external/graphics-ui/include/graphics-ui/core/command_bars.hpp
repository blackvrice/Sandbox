#pragma once

#include <graphics-ui/core/application_host.hpp>
#include <graphics-ui/core/core.hpp>
#include <graphics-ui/core/layout.hpp>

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

using CommandId = std::uint32_t;

struct CommandSpec {
    CommandId id{};
    std::string label;
    std::optional<KeyChord> shortcut;
    bool enabled{true};
    bool checkable{};
    bool checked{};
    bool operator==(const CommandSpec&) const = default;
};

// Toolbar / Ribbon 등이 공유하는 OS 독립 커맨드 상태 저장소.
class CommandRegistry {
public:
    using ActionCallback = std::function<void(CommandId, bool checked)>;

    [[nodiscard]] static Result<std::unique_ptr<CommandRegistry>> create();

    CommandRegistry(const CommandRegistry&) = delete;
    CommandRegistry& operator=(const CommandRegistry&) = delete;
    ~CommandRegistry() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] std::size_t commandCount() const noexcept;
    [[nodiscard]] std::optional<CommandSpec> find(CommandId id) const;

    [[nodiscard]] Result<void> registerCommand(CommandSpec spec, ActionCallback callback = {});
    [[nodiscard]] Result<void> setEnabled(CommandId id, bool enabled) noexcept;
    [[nodiscard]] Result<void> setChecked(CommandId id, bool checked) noexcept;
    [[nodiscard]] Result<void> setLabel(CommandId id, std::string_view label);

    // 비활성 커맨드는 false를 반환하고 콜백을 호출하지 않는다.
    [[nodiscard]] Result<bool> invoke(CommandId id);
    [[nodiscard]] Result<std::optional<CommandId>> dispatchShortcut(KeyAction action, KeyChord chord);

private:
    struct Impl;
    explicit CommandRegistry(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

// ---------- ToolbarModel ----------

struct ToolbarItemSpec {
    CommandId command_id{};
    double preferred_width{72.0};
    bool is_separator{};
    bool operator==(const ToolbarItemSpec&) const = default;
};

struct ToolbarVisibleItem {
    std::size_t item_index{};
    CommandId command_id{};
    bool is_separator{};
    LayoutRect bounds;
    bool enabled{true};
    bool checked{};
    bool focused{};
    std::string label;
    bool operator==(const ToolbarVisibleItem&) const = default;
};

struct ToolbarFrame {
    std::vector<ToolbarVisibleItem> visible_items;
    std::vector<CommandId> overflow_commands;
    std::optional<LayoutRect> overflow_button_bounds;
    bool operator==(const ToolbarFrame&) const = default;
};

struct CommandBarKeyResult {
    bool handled{};
    std::optional<CommandId> focused_command;
    std::optional<CommandId> invoked_command;
    bool operator==(const CommandBarKeyResult&) const = default;
};

class ToolbarModel {
public:
    [[nodiscard]] static Result<std::unique_ptr<ToolbarModel>> create(
        std::span<const ToolbarItemSpec> items,
        double item_gap = 4.0);

    ToolbarModel(const ToolbarModel&) = delete;
    ToolbarModel& operator=(const ToolbarModel&) = delete;
    ~ToolbarModel() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] std::optional<CommandId> focusedCommand() const noexcept;
    [[nodiscard]] Result<ToolbarFrame> arrange(
        LayoutRect bar_bounds,
        const CommandRegistry& registry,
        double overflow_button_width = 32.0) const;
    [[nodiscard]] Result<CommandBarKeyResult> handleKey(
        KeyAction action,
        KeyChord chord,
        CommandRegistry& registry);

private:
    struct Impl;
    explicit ToolbarModel(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

// ---------- StatusBarModel ----------

enum class StatusAlignment : std::uint8_t {
    left = 0,
    right,
};

struct StatusSegmentSpec {
    std::uint32_t id{};
    std::string text;
    StatusAlignment alignment{StatusAlignment::left};
    double min_width{48.0};
    double preferred_width{120.0};
    std::int32_t priority{0}; // 높을수록 좁은 창에서 유지.
    bool operator==(const StatusSegmentSpec&) const = default;
};

struct StatusSegmentLayout {
    std::uint32_t id{};
    std::string text;
    LayoutRect bounds;
    bool truncated{};
    bool operator==(const StatusSegmentLayout&) const = default;
};

struct StatusBarFrame {
    std::vector<StatusSegmentLayout> visible_segments;
    std::vector<std::uint32_t> hidden_segments;
    bool operator==(const StatusBarFrame&) const = default;
};

class StatusBarModel {
public:
    [[nodiscard]] static Result<std::unique_ptr<StatusBarModel>> create(
        std::span<const StatusSegmentSpec> segments,
        double gap = 8.0);

    StatusBarModel(const StatusBarModel&) = delete;
    StatusBarModel& operator=(const StatusBarModel&) = delete;
    ~StatusBarModel() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] Result<void> setSegmentText(std::uint32_t id, std::string_view utf8);
    [[nodiscard]] Result<StatusBarFrame> arrange(LayoutRect bar_bounds) const;

private:
    struct Impl;
    explicit StatusBarModel(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

// ---------- RibbonModel ----------

struct RibbonGroupSpec {
    std::uint32_t group_id{};
    std::string title;
    std::vector<CommandId> commands;
    double item_width{68.0};
    double collapsed_width{76.0};
    bool operator==(const RibbonGroupSpec&) const = default;
};

struct RibbonTabSpec {
    std::uint32_t tab_id{};
    std::string title;
    std::vector<RibbonGroupSpec> groups;
    bool operator==(const RibbonTabSpec&) const = default;
};

struct RibbonGroupLayout {
    std::uint32_t group_id{};
    std::string title;
    LayoutRect bounds;
    bool collapsed{};
    std::vector<CommandId> visible_commands;
    bool operator==(const RibbonGroupLayout&) const = default;
};

struct RibbonFrame {
    std::uint32_t active_tab_id{};
    std::vector<RibbonGroupLayout> groups;
    std::vector<std::uint32_t> overflow_groups;
    bool operator==(const RibbonFrame&) const = default;
};

class RibbonModel {
public:
    [[nodiscard]] static Result<std::unique_ptr<RibbonModel>> create(
        std::span<const RibbonTabSpec> tabs,
        double group_gap = 8.0);

    RibbonModel(const RibbonModel&) = delete;
    RibbonModel& operator=(const RibbonModel&) = delete;
    ~RibbonModel() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] std::uint32_t activeTab() const noexcept;
    [[nodiscard]] Result<void> selectTab(std::uint32_t tab_id) noexcept;
    [[nodiscard]] Result<RibbonFrame> arrange(
        LayoutRect bar_bounds,
        const CommandRegistry& registry) const;
    [[nodiscard]] Result<CommandBarKeyResult> handleKey(
        KeyAction action,
        KeyChord chord,
        CommandRegistry& registry);

private:
    struct Impl;
    explicit RibbonModel(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
