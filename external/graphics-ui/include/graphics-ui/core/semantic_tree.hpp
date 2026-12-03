#pragma once

#include <graphics-ui/core/component_tree.hpp>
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

using SemanticNodeId = std::uint64_t;

enum class SemanticRole : std::uint8_t {
    window = 0,
    menu_bar,
    menu,
    menu_item,
    toolbar,
    status_bar,
    ribbon,
    dialog,
    tooltip,
    tab_list,
    tab,
    splitter,
    property_grid,
    property_row,
    tree,
    tree_item,
    list,
    list_item,
    node_graph,
    graph_node,
    canvas,
    code_editor,
    button,
    text_input,
    group,
};

enum class SemanticAction : std::uint32_t {
    none = 0,
    invoke = 1u << 0,
    focus = 1u << 1,
    select = 1u << 2,
    toggle = 1u << 3,
    expand = 1u << 4,
    collapse = 1u << 5,
    close = 1u << 6,
    increment = 1u << 7,
    decrement = 1u << 8,
    scroll_into_view = 1u << 9,
};

[[nodiscard]] constexpr SemanticAction operator|(SemanticAction a, SemanticAction b) noexcept {
    return static_cast<SemanticAction>(static_cast<std::uint32_t>(a) | static_cast<std::uint32_t>(b));
}

[[nodiscard]] constexpr bool hasSemanticAction(SemanticAction set, SemanticAction flag) noexcept {
    return (static_cast<std::uint32_t>(set) & static_cast<std::uint32_t>(flag)) != 0u;
}

enum class SemanticState : std::uint32_t {
    none = 0,
    enabled = 1u << 0,
    focused = 1u << 1,
    selected = 1u << 2,
    checked = 1u << 3,
    expanded = 1u << 4,
    collapsed = 1u << 5,
    modal = 1u << 6,
    read_only = 1u << 7,
    dirty = 1u << 8,
    hidden = 1u << 9,
};

[[nodiscard]] constexpr SemanticState operator|(SemanticState a, SemanticState b) noexcept {
    return static_cast<SemanticState>(static_cast<std::uint32_t>(a) | static_cast<std::uint32_t>(b));
}

[[nodiscard]] constexpr bool hasSemanticState(SemanticState set, SemanticState flag) noexcept {
    return (static_cast<std::uint32_t>(set) & static_cast<std::uint32_t>(flag)) != 0u;
}

struct SemanticNodeSpec {
    SemanticNodeId id{};
    std::optional<SemanticNodeId> parent_id;
    std::optional<ComponentHandle> component;
    SemanticRole role{SemanticRole::group};
    std::string name;
    std::string value;
    std::string description;
    LayoutRect bounds{};
    SemanticState state{SemanticState::enabled};
    SemanticAction actions{SemanticAction::none};
    bool operator==(const SemanticNodeSpec&) const = default;
};

struct SemanticSnapshotNode {
    SemanticNodeSpec spec;
    std::size_t depth{};
    bool operator==(const SemanticSnapshotNode&) const = default;
};

struct SemanticSnapshot {
    std::uint64_t revision{};
    std::optional<SemanticNodeId> focused_id;
    std::optional<SemanticNodeId> active_modal_id;
    std::vector<SemanticSnapshotNode> nodes;
    bool operator==(const SemanticSnapshot&) const = default;
};

[[nodiscard]] std::string_view semanticRoleName(SemanticRole role) noexcept;

// P12 전체 공개 컨트롤의 역할·이름·상태·액션·포커스 트랩 및 접근성 트리를 통합 관리하는 OS 독립 모델.
class SemanticTree {
public:
    using ActionHandler = std::function<Result<void>(SemanticNodeId, SemanticAction)>;

    [[nodiscard]] static Result<std::unique_ptr<SemanticTree>> create();

    SemanticTree(const SemanticTree&) = delete;
    SemanticTree& operator=(const SemanticTree&) = delete;
    ~SemanticTree() noexcept;

    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] std::size_t nodeCount() const noexcept;
    [[nodiscard]] std::optional<SemanticNodeId> focusedNode() const noexcept;
    [[nodiscard]] std::optional<SemanticNodeSpec> find(SemanticNodeId id) const;

    [[nodiscard]] Result<void> upsertNode(SemanticNodeSpec spec, ActionHandler handler = {});
    [[nodiscard]] Result<void> removeNode(SemanticNodeId id) noexcept;
    [[nodiscard]] Result<void> setFocus(SemanticNodeId id) noexcept;
    void clearFocus() noexcept;

    // 깊이 우선 순서로 포커스 가능한 노드를 순환 탐색한다(활성 모달이 있으면 모달 서브트리로 트랩).
    [[nodiscard]] Result<std::optional<SemanticNodeId>> navigateFocus(bool forward = true) noexcept;
    [[nodiscard]] Result<void> performAction(SemanticNodeId id, SemanticAction action);

    [[nodiscard]] SemanticSnapshot snapshot() const;
    [[nodiscard]] std::string formatSnapshotText() const;

private:
    struct Impl;
    explicit SemanticTree(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace graphics_ui::core
