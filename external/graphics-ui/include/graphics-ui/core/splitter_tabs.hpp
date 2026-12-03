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
#include <vector>

namespace graphics_ui::core {

// ---------- SplitterModel ----------

enum class SplitterOrientation : std::uint8_t {
    horizontal = 0, // 좌우 분할.
    vertical,       // 상하 분할.
};

struct SplitterPaneSpec {
    std::uint64_t pane_id{};
    double weight = 1.0;
    double min_size = 40.0;
    std::optional<double> max_size;
    bool collapsible{};
    bool collapsed{};
    bool operator==(const SplitterPaneSpec&) const = default;
};

struct SplitterFrame {
    std::vector<LayoutRect> panes;
    std::vector<LayoutRect> handles;
    bool operator==(const SplitterFrame&) const = default;
};

// 제약(min/max/collapsed), 포인터·키보드 크기 조절 및 버전형 직렬화를 제공하는 OS 독립 Splitter 모델.
class SplitterModel {
public:
    [[nodiscard]] static Result<std::unique_ptr<SplitterModel>> create(
        SplitterOrientation orientation,
        std::span<const SplitterPaneSpec> panes,
        double handle_thickness = 6.0);

    SplitterModel(const SplitterModel&) = delete;
    SplitterModel& operator=(const SplitterModel&) = delete;
    ~SplitterModel() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] SplitterOrientation orientation() const noexcept;
    [[nodiscard]] std::size_t paneCount() const noexcept;
    [[nodiscard]] std::vector<SplitterPaneSpec> panes() const;

    [[nodiscard]] Result<SplitterFrame> arrange(LayoutRect viewport) const;
    [[nodiscard]] Result<void> setCollapsed(std::uint64_t pane_id, bool collapsed) noexcept;
    [[nodiscard]] Result<void> dragHandle(std::size_t handle_index, double delta_px, LayoutRect viewport) noexcept;
    [[nodiscard]] Result<bool> handleKey(
        std::size_t handle_index,
        KeyAction action,
        KeyChord chord,
        LayoutRect viewport,
        double step_px = 16.0) noexcept;

    [[nodiscard]] Result<std::vector<std::byte>> save() const;
    [[nodiscard]] Result<void> restore(std::span<const std::byte> bytes);

private:
    struct Impl;
    explicit SplitterModel(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

// ---------- TabControlModel ----------

using TabId = std::uint64_t;

struct TabItem {
    TabId id{};
    std::string title;
    bool closable{true};
    bool dirty{};
    bool pinned{};
    bool operator==(const TabItem&) const = default;
};

enum class TabCloseOutcome : std::uint8_t {
    closed = 0,
    refused_not_closable,
    refused_by_guard,
};

struct TabCloseResult {
    TabCloseOutcome outcome{TabCloseOutcome::closed};
    std::optional<TabId> active_tab;
    bool operator==(const TabCloseResult&) const = default;
};

struct TabKeyResult {
    bool handled{};
    std::optional<TabId> active_tab;
    std::optional<TabId> close_requested_tab;
    bool operator==(const TabKeyResult&) const = default;
};

// 안정 ID, 순서 재정렬, dirty/닫기 거부(guard), 키보드 탐색 및 버전형 영속화를 제공하는 OS 독립 TabControl 모델.
class TabControlModel {
public:
    using CloseGuard = std::function<bool(const TabItem&)>;

    [[nodiscard]] static Result<std::unique_ptr<TabControlModel>> create();

    TabControlModel(const TabControlModel&) = delete;
    TabControlModel& operator=(const TabControlModel&) = delete;
    ~TabControlModel() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] std::size_t tabCount() const noexcept;
    [[nodiscard]] std::optional<TabId> activeTab() const noexcept;
    [[nodiscard]] std::vector<TabItem> tabs() const;

    [[nodiscard]] Result<void> addTab(TabItem item, bool activate = true);
    [[nodiscard]] Result<void> selectTab(TabId id) noexcept;
    [[nodiscard]] Result<void> setDirty(TabId id, bool dirty) noexcept;
    [[nodiscard]] Result<void> setPinned(TabId id, bool pinned) noexcept;
    [[nodiscard]] Result<void> reorderTab(TabId id, std::size_t target_index) noexcept;
    [[nodiscard]] Result<TabCloseResult> requestCloseTab(TabId id, const CloseGuard& guard = {}) noexcept;

    [[nodiscard]] Result<TabKeyResult> handleKey(KeyAction action, KeyChord chord) noexcept;

    [[nodiscard]] Result<std::vector<std::byte>> save() const;
    [[nodiscard]] Result<void> restore(std::span<const std::byte> bytes);

private:
    struct Impl;
    explicit TabControlModel(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
