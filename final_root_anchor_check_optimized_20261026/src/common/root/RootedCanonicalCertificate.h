#pragma once

// 共用 root 模块：局部三角形视图 → 缺额边分组 → BFS 距离 → 确定性删除顺序。
// 初始化调用方只取首组 root；交换调用方保留原有的多 root 枚举范围。
#include <vector>
#include <tuple>

namespace atr {
namespace canonical_detail {

struct CertificateTriangle {
    std::vector<int> core_positions;
};

// core_edges contains EH deletion variables only; EH-minus anchors are excluded.
struct CertificateModel {
    int component_id = -1;
    int source_k = 0;
    int target_k = 0;
    std::vector<int> core_edges;
    std::vector<CertificateTriangle> triangles;
    std::vector<std::vector<int>> incident_triangles;
};

}  // namespace canonical_detail
}  // namespace atr

// 初始化与交换共用的确定性 root 路径规则；枚举范围由各自调用方决定。
#include <algorithm>
#include <cstddef>
#include <limits>
#include <queue>
#include <set>
#include <stdexcept>
#include <utility>

namespace atr {
namespace certificate_portfolio {
namespace rooted_detail {

// 必须在标记变量删除前识别仍完整的三角形，保证支持度只扣减一次。
inline bool triangle_alive(
    const canonical_detail::CertificateTriangle& triangle,
    const std::vector<unsigned char>& alive) {
    for (int position : triangle.core_positions) {
        if (alive[static_cast<std::size_t>(position)] == 0) {
            return false;
        }
    }
    return true;
}

// 三角形内的变量两两相邻；排序去重使后续遍历顺序稳定。
inline std::vector<std::vector<int>> core_adjacency(
    const canonical_detail::CertificateModel& model) {
    std::vector<std::vector<int>> adjacency(
        model.core_edges.size());
    for (const auto& triangle : model.triangles) {
        for (std::size_t left = 0;
             left < triangle.core_positions.size();
             ++left) {
            for (std::size_t right = left + 1;
                 right < triangle.core_positions.size();
                 ++right) {
                const int first =
                    triangle.core_positions[left];
                const int second =
                    triangle.core_positions[right];
                adjacency[static_cast<std::size_t>(first)]
                    .push_back(second);
                adjacency[static_cast<std::size_t>(second)]
                    .push_back(first);
            }
        }
    }
    for (auto& neighbors : adjacency) {
        std::sort(neighbors.begin(), neighbors.end());
        neighbors.erase(
            std::unique(neighbors.begin(), neighbors.end()),
            neighbors.end());
    }
    return adjacency;
}

// 多源 BFS 计算局部模型完整变量邻接图的距离；不可达变量使用统一的大距离。
inline std::vector<int> distances_from_roots(
    const std::vector<std::vector<int>>& adjacency,
    const std::vector<int>& root_positions) {
    if (root_positions.empty()) {
        throw std::invalid_argument(
            "rooted certificate has no roots");
    }
    const int unreachable =
        std::numeric_limits<int>::max() / 4;
    std::vector<int> distance(adjacency.size(), unreachable);
    std::queue<int> pending;
    for (int root_position : root_positions) {
        if (root_position < 0 ||
            static_cast<std::size_t>(root_position) >=
                adjacency.size()) {
            throw std::out_of_range(
                "rooted certificate root is outside component");
        }
        if (distance[static_cast<std::size_t>(root_position)] == 0) {
            continue;
        }
        distance[static_cast<std::size_t>(root_position)] = 0;
        pending.push(root_position);
    }
    while (!pending.empty()) {
        const int current = pending.front();
        pending.pop();
        const int next_distance =
            distance[static_cast<std::size_t>(current)] + 1;
        for (int neighbor :
             adjacency[static_cast<std::size_t>(current)]) {
            if (distance[static_cast<std::size_t>(neighbor)] <=
                next_distance) {
                continue;
            }
            distance[static_cast<std::size_t>(neighbor)] =
                next_distance;
            pending.push(neighbor);
        }
    }
    return distance;
}

// 只在初始可剥离变量中取连通分量，按位置扫描顺序输出 root 组。
inline std::vector<std::vector<int>>
initial_frontier_components(
    const canonical_detail::CertificateModel& model,
    const std::vector<std::vector<int>>& adjacency) {
    const int threshold = model.target_k - 2;
    std::vector<int> support(model.core_edges.size(), 0);
    for (const auto& triangle : model.triangles) {
        for (int position : triangle.core_positions) {
            ++support[static_cast<std::size_t>(position)];
        }
    }
    std::vector<unsigned char> is_frontier(
        model.core_edges.size(), 0);
    for (std::size_t position = 0;
         position < model.core_edges.size();
         ++position) {
        if (support[position] < threshold) {
            is_frontier[position] = 1;
        }
    }

    std::vector<unsigned char> visited(
        model.core_edges.size(), 0);
    std::vector<std::vector<int>> components;
    for (std::size_t start = 0;
         start < model.core_edges.size();
         ++start) {
        if (is_frontier[start] == 0 ||
            visited[start] != 0) {
            continue;
        }
        std::vector<int> component;
        std::queue<int> pending;
        visited[start] = 1;
        pending.push(static_cast<int>(start));
        while (!pending.empty()) {
            const int current = pending.front();
            pending.pop();
            component.push_back(current);
            for (int neighbor :
                 adjacency[static_cast<std::size_t>(current)]) {
                if (is_frontier[
                        static_cast<std::size_t>(neighbor)] == 0 ||
                    visited[
                        static_cast<std::size_t>(neighbor)] != 0) {
                    continue;
                }
                visited[static_cast<std::size_t>(neighbor)] = 1;
                pending.push(neighbor);
            }
        }
        std::sort(component.begin(), component.end());
        components.push_back(std::move(component));
    }
    return components;
}

// 优先剥离距离远的变量，再按支持度、边 ID、位置打破平局。
// 队列中的旧支持度条目必须跳过，避免状态更新改变确定性顺序。
inline std::vector<int> peeling_order(
    const canonical_detail::CertificateModel& model,
    const std::vector<int>& distance) {
    const int core_count =
        static_cast<int>(model.core_edges.size());
    if (distance.size() != model.core_edges.size()) {
        throw std::invalid_argument(
            "rooted certificate distance has wrong size");
    }
    const int threshold = model.target_k - 2;
    std::vector<int> support(
        static_cast<std::size_t>(core_count), 0);
    std::vector<unsigned char> alive(
        static_cast<std::size_t>(core_count), 1);
    for (const auto& triangle : model.triangles) {
        for (int position : triangle.core_positions) {
            ++support[static_cast<std::size_t>(position)];
        }
    }

    struct QueueEntry {
        int negative_distance = 0;
        int support = 0;
        int edge = -1;
        int position = -1;
    };
    struct QueueGreater {
        bool operator()(
            const QueueEntry& lhs,
            const QueueEntry& rhs) const {
            // 字典序依次比较：负距离、当前支持度、图边 ID、局部位置。
            return std::tie(lhs.negative_distance, lhs.support, lhs.edge, lhs.position) >
                   std::tie(rhs.negative_distance, rhs.support, rhs.edge, rhs.position);
        }
    };
    std::priority_queue<
        QueueEntry,
        std::vector<QueueEntry>,
        QueueGreater> deficient;
    auto schedule_if_deficient = [&](int position) {
        if (alive[static_cast<std::size_t>(position)] == 0 ||
            support[static_cast<std::size_t>(position)] >=
                threshold) {
            return;
        }
        deficient.push(
            {-distance[static_cast<std::size_t>(position)],
             support[static_cast<std::size_t>(position)],
             model.core_edges[
                 static_cast<std::size_t>(position)],
             position});
    };
    for (int position = 0; position < core_count; ++position) {
        schedule_if_deficient(position);
    }

    // 破坏列表每步消费完即清空，只复用容量，不保留上一步三角形。
    std::vector<int> order, broken_triangles;
    order.reserve(static_cast<std::size_t>(core_count));
    while (static_cast<int>(order.size()) < core_count) {
        QueueEntry entry;
        bool found = false;
        while (!deficient.empty()) {
            entry = deficient.top();
            deficient.pop();
            const std::size_t index =
                static_cast<std::size_t>(entry.position);
            if (alive[index] == 0 ||
                entry.support != support[index] ||
                support[index] >= threshold) {
                continue;
            }
            found = true;
            break;
        }
        if (!found) {
            return {};
        }

        const int removed = entry.position;
        broken_triangles.clear();
        for (int triangle_id :
             model.incident_triangles[
                 static_cast<std::size_t>(removed)]) {
            if (triangle_alive(
                    model.triangles[
                        static_cast<std::size_t>(triangle_id)],
                    alive)) {
                broken_triangles.push_back(triangle_id);
            }
        }
        alive[static_cast<std::size_t>(removed)] = 0;
        order.push_back(removed);
        for (int triangle_id : broken_triangles) {
            for (int affected :
                 model.triangles[
                     static_cast<std::size_t>(triangle_id)]
                     .core_positions) {
                if (alive[static_cast<std::size_t>(affected)] == 0) {
                    continue;
                }
                --support[static_cast<std::size_t>(affected)];
                schedule_if_deficient(affected);
            }
        }
    }
    return order;
}

}  // namespace rooted_detail

// 交换的普通枚举路径保留所有 root 组，并按原规则去重完整删除序列。
// 初始化在 RootDeletionPath.h 的 final_path_policy 中直接取首组，不调用这个全组枚举接口。
template <typename EmitOrder>
void enumerate_frontier_component_orders(
    const canonical_detail::CertificateModel& model,
    EmitOrder emit_order) {
    const auto adjacency =
        rooted_detail::core_adjacency(model);
    const auto root_components =
        rooted_detail::initial_frontier_components(
            model, adjacency);
    std::set<std::vector<int>> seen;
    for (const std::vector<int>& roots : root_components) {
        const std::vector<int> distance =
            rooted_detail::distances_from_roots(
                adjacency, roots);
        std::vector<int> order =
            rooted_detail::peeling_order(model, distance);
        if (order.size() != model.core_edges.size() ||
            !seen.insert(order).second) {
            continue;
        }
        std::vector<int> root_edges;
        root_edges.reserve(roots.size());
        for (int position : roots) {
            root_edges.push_back(
                model.core_edges[
                    static_cast<std::size_t>(position)]);
        }
        std::sort(root_edges.begin(), root_edges.end());
        emit_order(root_edges, order);
    }
}

}  // namespace certificate_portfolio
}  // namespace atr
