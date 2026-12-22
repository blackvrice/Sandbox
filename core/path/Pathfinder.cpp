#include "core/path/Pathfinder.hpp"

#include <algorithm>
#include <cstdlib>
#include <vector>

#include <navoryta/pathfinding/Search.hpp>

namespace sbx::path {
namespace {

u32 octile(Vec2i a, Vec2i b, u32 minCost) noexcept {
    const u32 dx = static_cast<u32>(std::abs(a.x - b.x));
    const u32 dy = static_cast<u32>(std::abs(a.y - b.y));
    return minCost * (10u * std::max(dx, dy) + 4u * std::min(dx, dy));
}

Vec2i clampTile(const PathGridSnapshot& grid, Vec2i t) noexcept {
    const Vec2i lo = grid.tileMin();
    return Vec2i{std::clamp(t.x, lo.x, lo.x + grid.width() - 1), std::clamp(t.y, lo.y, lo.y + grid.height() - 1)};
}

// 고정 순서: 직교 4 → 대각 4 (열린 집합에 넣는 순서 = 동점 순서)
constexpr Vec2i kDirs[8] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};

// PathGridSnapshot 위의 Navoryta 탐색 도메인 (ADR-0300). 탐색 루프 · 열린 집합 · 부분 경로 후보는 Navoryta 의
// searchPath 가, 지형 규칙은 여기가 정한다:
//   간선 비용 = 도착 타일 moveCost × 10 (직교) · × 14 (대각), 코너 컷 금지, 휴리스틱 = 옥타일 × 최소 비용.
// 비용은 정수지만 Navoryta 는 f32 로 더한다 — g · f 가 2^24 미만이면 정수 계산과 똑같다 (moveCost 255 대각으로
// 약 4 700 걸음). TieBreak::InsertionOrder = (f, h, 넣은 순번) 순서 · 부분 경로 후보는 먼저 확장한 쪽 — 옛 A* 와 같다.
class SnapshotDomain {
public:
    SnapshotDomain(const PathGridSnapshot& grid, Vec2i goal) noexcept
        : m_grid(&grid), m_goal(goal), m_minCost(grid.minCost()) {}

    [[nodiscard]] u32 nodeCount() const noexcept { return static_cast<u32>(m_grid->tileCount()); }
    [[nodiscard]] f32 heuristic(navoryta::NodeId n) const noexcept {
        return static_cast<f32>(octile(m_grid->tileAt(n), m_goal, m_minCost));
    }
    template <class Fn>
    void forEachNeighbor(navoryta::NodeId n, Fn&& fn) const {
        const Vec2i at = m_grid->tileAt(n);
        for (const Vec2i d : kDirs) {
            const Vec2i t{at.x + d.x, at.y + d.y};
            const u8 c = m_grid->cost(t);
            if (c == 0) {
                continue;
            }
            const bool diagonal = d.x != 0 && d.y != 0;
            if (diagonal && (m_grid->cost(Vec2i{at.x + d.x, at.y}) == 0 || m_grid->cost(Vec2i{at.x, at.y + d.y}) == 0)) {
                continue; // 코너 컷 금지
            }
            fn(m_grid->indexOf(t), static_cast<f32>(static_cast<u32>(c) * (diagonal ? 14u : 10u)));
        }
    }

private:
    const PathGridSnapshot* m_grid;
    Vec2i m_goal;
    u32 m_minCost;
};

thread_local std::vector<navoryta::NodeId> t_nodes; // NOLINT(cppcoreguidelines-avoid-non-const-global-variables) — 스레드별 작업 버퍼

} // namespace

PathResult findPath(const PathGridSnapshot& grid, const PathQuery& query) {
    PathResult r;
    if (grid.tileCount() == 0) {
        return r;
    }
    const Vec2i start = clampTile(grid, tileOf(query.start));
    const Vec2i goal = clampTile(grid, tileOf(query.goal));
    if (start == goal) {
        r.found = true;
        r.waypoints.push_back(query.goal);
        return r;
    }

    const SnapshotDomain domain(grid, goal);
    navoryta::SearchLimits limits;
    // 확장 수가 maxExpansions 에 닿으면 멈춘다 (0 이면 첫 확장 뒤 — 옛 규칙). Navoryta 의 0 은 "제한 없음" 이라 1 로 준다.
    limits.maxExpansions = std::max(query.maxExpansions, 1u);
    std::vector<navoryta::NodeId>& nodes = t_nodes;
    const navoryta::SearchOutcome out =
        navoryta::searchPath(domain, grid.indexOf(start), grid.indexOf(goal), 1.f, true, limits,
                             navoryta::threadScratch(), nodes, navoryta::TieBreak::InsertionOrder);
    const bool found = out.status == navoryta::PathStatus::Success;
    // Navoryta 는 목표 노드를 확장 수에 넣지 않는다 — 진단 값은 목표를 꺼낸 것도 세는 옛 규칙 그대로
    r.expanded = out.expanded + (found ? 1u : 0u);
    if (!found && out.status != navoryta::PathStatus::Partial) {
        return r; // 한 걸음도 다가갈 수 없다 → 실패
    }
    std::vector<Vec2i> tiles;
    tiles.reserve(nodes.size());
    for (const navoryta::NodeId i : nodes) {
        tiles.push_back(grid.tileAt(i));
    }

    // 직선 검사로 줄이기: 기준점에서 다음 타일 중심이 안 보이면 직전 타일 중심을 경유점으로
    const auto passable = [&](Vec2i t) { return grid.cost(t) != 0; };
    SmallVector<Vec2, 64> points;
    Vec2 anchor = query.start;
    for (usize i = 1; i < tiles.size(); ++i) {
        if (!tileLineClear(anchor, tileCenter(tiles[i]), passable)) {
            anchor = tileCenter(tiles[i - 1]);
            points.push_back(anchor);
        }
    }
    points.push_back(found ? query.goal : tileCenter(tiles.back()));

    r.found = found;
    r.partial = !found;
    const usize n = std::min<usize>(points.size(), comp::kMaxWaypoints);
    for (usize i = 0; i < n; ++i) {
        r.waypoints.push_back(points[i]);
    }
    if (points.size() > comp::kMaxWaypoints) {
        r.partial = true;
    }
    return r;
}

} // namespace sbx::path
