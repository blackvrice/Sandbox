#include "uihost/DisplayListComposer.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>

#include <graphics-ui/core/component_tree.hpp>
#include <graphics-ui/core/layout.hpp>

namespace sbx::uihost {

namespace {

gui::LayoutRect intersect(const gui::LayoutRect& a, const gui::LayoutRect& b) {
    const double x0 = std::max(a.x, b.x);
    const double y0 = std::max(a.y, b.y);
    const double x1 = std::min(a.x + a.width, b.x + b.width);
    const double y1 = std::min(a.y + a.height, b.y + b.height);
    return {x0, y0, std::max(0.0, x1 - x0), std::max(0.0, y1 - y0)};
}

bool empty(const gui::LayoutRect& r) {
    return !(r.width > 0.0) || !(r.height > 0.0);
}

// RenderCommand 의 그리기 (PushClip · PopClip 이 아닌 것) → DrawCommand. 모든 그리기 명령은 bounds 로 자리를 갖는다
std::optional<gui::DrawCommand> asDraw(const gui::RenderCommand& command) {
    return std::visit(
        [](const auto& c) -> std::optional<gui::DrawCommand> {
            using T = std::decay_t<decltype(c)>;
            if constexpr (std::is_same_v<T, gui::PushClip> || std::is_same_v<T, gui::PopClip>) {
                return std::nullopt;
            } else {
                return gui::DrawCommand{c};
            }
        },
        command);
}

void shift(gui::DrawCommand& draw, double dx, double dy) {
    std::visit(
        [dx, dy](auto& d) {
            d.bounds.x += dx;
            d.bounds.y += dy;
        },
        draw);
}

} // namespace

struct DisplayListComposer::Tree {
    std::unique_ptr<gui::ComponentTree> tree;
};

DisplayListComposer::DisplayListComposer() : m_tree(std::make_unique<Tree>()) {}
DisplayListComposer::~DisplayListComposer() = default;

void DisplayListComposer::begin(gui::LayoutSize viewport) {
    m_viewport = {std::max(0.0, viewport.width), std::max(0.0, viewport.height)};
    m_segments.clear();
    m_clips.assign(1, gui::LayoutRect{0.0, 0.0, m_viewport.width, m_viewport.height});
    m_open = false;
    m_stats = {};
}

void DisplayListComposer::setTextEmScale(double scale) noexcept {
    m_textEmScale = std::isfinite(scale) && scale > 0.0 ? scale : 1.0;
}

gui::LayoutRect DisplayListComposer::currentClip() const {
    return m_clips.empty() ? gui::LayoutRect{0.0, 0.0, m_viewport.width, m_viewport.height} : m_clips.back();
}

void DisplayListComposer::add(std::span<const gui::RenderCommand> commands, gui::LayoutPoint origin) {
    if (m_clips.empty()) {
        begin(m_viewport); // begin 없이 부른 첫 묶음 — 뷰포트 0 으로 시작한 것과 같다
    }
    ++m_stats.layers;
    const usize base = m_clips.size();
    for (const gui::RenderCommand& command : commands) {
        if (const auto* push = std::get_if<gui::PushClip>(&command)) {
            const gui::LayoutRect moved{push->bounds.x + origin.x, push->bounds.y + origin.y, push->bounds.width, push->bounds.height};
            m_clips.push_back(intersect(currentClip(), moved));
            m_open = false;
            continue;
        }
        if (std::holds_alternative<gui::PopClip>(command)) {
            if (m_clips.size() > base) {
                m_clips.pop_back();
                m_open = false;
            } else {
                ++m_stats.unbalancedClips; // 이 묶음이 열지 않은 자르기를 닫으려 한다 — 버린다
            }
            continue;
        }
        const gui::LayoutRect clip = currentClip();
        if (empty(clip)) {
            continue; // 보이지 않는다
        }
        std::optional<gui::DrawCommand> draw = asDraw(command);
        if (!draw) {
            continue;
        }
        if (auto* image = std::get_if<gui::DrawImage>(&*draw); image != nullptr && m_imageMap) {
            const std::optional<gui::ImageHandle> mapped = m_imageMap(image->image);
            if (!mapped || !*mapped) {
                ++m_stats.droppedImages;
                continue;
            }
            image->image = *mapped;
        }
        if (!m_open) {
            m_segments.push_back({clip, {}});
            m_open = true;
        }
        // 묶음 원점만큼 옮기고, 조각의 그림 원점 (clip 의 왼쪽 위) 을 뺀다 — buildDisplayList 가 다시 더한다
        shift(*draw, origin.x - clip.x, origin.y - clip.y);
        if (auto* text = std::get_if<gui::DrawText>(&*draw); text != nullptr) {
            if (m_textEmScale != 1.0) {
                text->em_size *= m_textEmScale;
            }
            if (text->font == gui::FontId{1}) {
                text->font = m_textFont;
            }
        }
        m_segments.back().draws.push_back(std::move(*draw));
        ++m_stats.draws;
    }
    while (m_clips.size() > base) {
        m_clips.pop_back();
        ++m_stats.unbalancedClips; // 묶음 끝까지 열린 자르기 — 닫아 준다 (다음 묶음에 새지 않게)
    }
    m_open = false;
}

Expected<gui::DisplayList> DisplayListComposer::finish() {
    m_stats.segments = m_segments.size();
    if (!m_tree->tree) {
        auto made = gui::ComponentTree::create();
        if (!made) {
            return makeError(ErrorCode::Unknown, std::format("DisplayListComposer: ComponentTree::create 실패 ({})", static_cast<int>(made.error())));
        }
        m_tree->tree = std::move(*made);
    }
    gui::ComponentTree& tree = *m_tree->tree;

    // 뿌리 (뷰포트) + 조각마다 자식 하나 — 부모가 늘 앞, 키는 자리 번호
    std::vector<gui::ComponentSpec> specs;
    specs.reserve(m_segments.size() + 1);
    specs.push_back({std::nullopt, 1, 1, true});
    for (usize i = 0; i < m_segments.size(); ++i) {
        specs.push_back({usize{0}, 1, static_cast<gui::ComponentKey>(i + 2), true});
    }
    if (auto committed = tree.commit(specs); !committed) {
        return makeError(ErrorCode::Unknown, std::format("DisplayListComposer: 트리 커밋 실패 ({})", static_cast<int>(committed.error())));
    }
    auto snapshot = tree.snapshot();
    if (!snapshot || snapshot->components.size() != specs.size()) {
        return makeError(ErrorCode::Unknown, "DisplayListComposer: 트리 스냅숏이 커밋과 다르다");
    }

    // 배치: 뿌리 = 뷰포트 크기 세로 묶음, 조각 = 자기 clip 크기 (늘 뷰포트 안 — 줄어들지 않는다). 자리는 아래에서 이동으로 맞춘다
    std::vector<gui::LayoutNode> nodes;
    nodes.reserve(specs.size());
    {
        gui::LayoutNode root;
        root.component = snapshot->components[0].handle;
        root.style.kind = gui::LayoutKind::column;
        root.style.preferred_width = m_viewport.width;
        root.style.preferred_height = m_viewport.height;
        nodes.push_back(std::move(root));
    }
    for (usize i = 0; i < m_segments.size(); ++i) {
        gui::LayoutNode leaf;
        leaf.component = snapshot->components[i + 1].handle;
        leaf.style.preferred_width = m_segments[i].clip.width;
        leaf.style.preferred_height = m_segments[i].clip.height;
        nodes.push_back(std::move(leaf));
    }
    auto measured = gui::measureLayout(*snapshot, nodes);
    if (!measured) {
        return makeError(ErrorCode::Unknown, std::format("DisplayListComposer: 배치 측정 실패 ({})", static_cast<int>(measured.error())));
    }
    auto frame = gui::arrangeLayout(*measured);
    if (!frame) {
        return makeError(ErrorCode::Unknown, std::format("DisplayListComposer: 배치 실패 ({})", static_cast<int>(frame.error())));
    }
    std::unordered_map<u64, gui::LayoutRect> placed;
    placed.reserve(frame->boxes().size());
    for (const gui::LayoutBox& box : frame->boxes()) {
        placed.emplace(box.component.generation(), box.bounds);
    }

    std::vector<gui::RenderNode> paint;
    paint.reserve(m_segments.size());
    for (usize i = 0; i < m_segments.size(); ++i) {
        const gui::ComponentHandle handle = snapshot->components[i + 1].handle;
        const auto at = placed.find(handle.generation());
        if (at == placed.end()) {
            return makeError(ErrorCode::Unknown, "DisplayListComposer: 조각의 배치가 없다");
        }
        const gui::LayoutRect& clip = m_segments[i].clip;
        gui::RenderNode node;
        node.component = handle;
        node.clip_to_bounds = true;
        node.draws = m_segments[i].draws;
        // 뿌리의 그림 원점 = 배치 원점 (이동 없음) 이라 자식의 그림 원점 = 배치 자리 + 이동 — clip 의 왼쪽 위가 되게
        node.visual.transform.translation = {clip.x - at->second.x, clip.y - at->second.y};
        paint.push_back(node);
    }
    auto list = gui::buildDisplayList(*frame, paint);
    if (!list) {
        return makeError(ErrorCode::Unknown, std::format("DisplayListComposer: buildDisplayList 실패 ({})", static_cast<int>(list.error())));
    }
    return std::move(*list);
}

} // namespace sbx::uihost
