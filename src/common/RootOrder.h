#pragma once

#include <algorithm>
#include <cstddef>
#include <limits>
#include <queue>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace jas {
namespace canonical_detail {
struct CertificateTriangle {
    std::vector<int> core_positions;
};

struct CertificateModel {
    int source_k = 0;
    int target_k = 0;
    std::vector<int> core_edges;
    std::vector<CertificateTriangle> triangles;
    std::vector<std::vector<int>> incident_triangles;
};
} // namespace canonical_detail
} // namespace jas

namespace jas {
namespace exchange {
namespace rooted_detail {
inline bool triangle_alive(const canonical_detail::CertificateTriangle &triangle,
                           const std::vector<unsigned char> &alive) {
    for (int position : triangle.core_positions) {
        if (alive[static_cast<std::size_t>(position)] == 0) {
            return false;
        }
    }
    return true;
}

inline std::vector<std::vector<int>>
core_adjacency(const canonical_detail::CertificateModel &model) {
    std::vector<std::vector<int>> adjacency(model.core_edges.size());
    for (const auto &triangle : model.triangles) {
        for (std::size_t left = 0; left < triangle.core_positions.size(); ++left) {
            for (std::size_t right = left + 1; right < triangle.core_positions.size(); ++right) {
                const int first = triangle.core_positions[left];
                const int second = triangle.core_positions[right];
                adjacency[static_cast<std::size_t>(first)].push_back(second);
                adjacency[static_cast<std::size_t>(second)].push_back(first);
            }
        }
    }
    for (auto &neighbors : adjacency) {
        std::sort(neighbors.begin(), neighbors.end());
        neighbors.erase(std::unique(neighbors.begin(), neighbors.end()), neighbors.end());
    }
    return adjacency;
}

inline std::vector<int> distances_from_roots(const std::vector<std::vector<int>> &adjacency,
                                             const std::vector<int> &root_positions) {
    if (root_positions.empty()) {
        throw std::invalid_argument("rooted certificate has no roots");
    }
    const int unreachable = std::numeric_limits<int>::max() / 4;
    std::vector<int> distance(adjacency.size(), unreachable);
    std::queue<int> pending;
    for (int root_position : root_positions) {
        if (root_position < 0 || static_cast<std::size_t>(root_position) >= adjacency.size()) {
            throw std::out_of_range("rooted certificate root is outside component");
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
        const int next_distance = distance[static_cast<std::size_t>(current)] + 1;
        for (int neighbor : adjacency[static_cast<std::size_t>(current)]) {
            if (distance[static_cast<std::size_t>(neighbor)] <= next_distance) {
                continue;
            }
            distance[static_cast<std::size_t>(neighbor)] = next_distance;
            pending.push(neighbor);
        }
    }
    return distance;
}

inline std::vector<std::vector<int>>
initial_frontier_components(const canonical_detail::CertificateModel &model,
                            const std::vector<std::vector<int>> &adjacency) {
    const int threshold = model.target_k - 2;
    std::vector<int> support(model.core_edges.size(), 0);
    for (const auto &triangle : model.triangles) {
        for (int position : triangle.core_positions) {
            ++support[static_cast<std::size_t>(position)];
        }
    }
    std::vector<unsigned char> is_frontier(model.core_edges.size(), 0);
    for (std::size_t position = 0; position < model.core_edges.size(); ++position) {
        if (support[position] < threshold) {
            is_frontier[position] = 1;
        }
    }

#if defined(JAS_ROOT_SINGLETON)
    (void)adjacency;
    std::vector<std::vector<int>> components;
    for (std::size_t start = 0; start < model.core_edges.size(); ++start) {
        if (is_frontier[start] != 0) {
            components.push_back({static_cast<int>(start)});
        }
    }
    return components;
#else
    std::vector<unsigned char> visited(model.core_edges.size(), 0);
    std::vector<std::vector<int>> components;
    for (std::size_t start = 0; start < model.core_edges.size(); ++start) {
        if (is_frontier[start] == 0 || visited[start] != 0) {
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
            for (int neighbor : adjacency[static_cast<std::size_t>(current)]) {
                if (is_frontier[static_cast<std::size_t>(neighbor)] == 0 ||
                    visited[static_cast<std::size_t>(neighbor)] != 0) {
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
#endif
}

// Select a deficient edge by root distance, support and edge ID.
inline std::vector<int> peeling_order(const canonical_detail::CertificateModel &model,
                                      const std::vector<int> &distance) {
    const int core_count = static_cast<int>(model.core_edges.size());
    if (distance.size() != model.core_edges.size()) {
        throw std::invalid_argument("rooted certificate distance has wrong size");
    }
    const int threshold = model.target_k - 2;
    std::vector<int> support(static_cast<std::size_t>(core_count), 0);
    std::vector<unsigned char> alive(static_cast<std::size_t>(core_count), 1);
    for (const auto &triangle : model.triangles) {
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
        bool operator()(const QueueEntry &lhs, const QueueEntry &rhs) const {
            return std::tie(lhs.negative_distance, lhs.support, lhs.edge, lhs.position) >
                   std::tie(rhs.negative_distance, rhs.support, rhs.edge, rhs.position);
        }
    };

    std::priority_queue<QueueEntry, std::vector<QueueEntry>, QueueGreater> deficient;
    auto schedule_if_deficient = [&](int position) {
        if (alive[static_cast<std::size_t>(position)] == 0 ||
            support[static_cast<std::size_t>(position)] >= threshold) {
            return;
        }
        deficient.push({-distance[static_cast<std::size_t>(position)],
                        support[static_cast<std::size_t>(position)],
                        model.core_edges[static_cast<std::size_t>(position)], position});
    };
    for (int position = 0; position < core_count; ++position) {
        schedule_if_deficient(position);
    }

    std::vector<int> order, broken_triangles;
    order.reserve(static_cast<std::size_t>(core_count));
    while (static_cast<int>(order.size()) < core_count) {
        QueueEntry entry;
        bool found = false;
        while (!deficient.empty()) {
            entry = deficient.top();
            deficient.pop();
            const std::size_t index = static_cast<std::size_t>(entry.position);
            if (alive[index] == 0 || entry.support != support[index] ||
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
        for (int triangle_id : model.incident_triangles[static_cast<std::size_t>(removed)]) {
            if (triangle_alive(model.triangles[static_cast<std::size_t>(triangle_id)], alive)) {
                broken_triangles.push_back(triangle_id);
            }
        }
        alive[static_cast<std::size_t>(removed)] = 0;
        order.push_back(removed);
        for (int triangle_id : broken_triangles) {
            for (int affected :
                 model.triangles[static_cast<std::size_t>(triangle_id)].core_positions) {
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

inline std::vector<int> peeling_order_minsup(const canonical_detail::CertificateModel &model) {
    const int core_count = static_cast<int>(model.core_edges.size());
    if (core_count == 0) return {};
    const int threshold = model.target_k - 2;
    std::vector<int> support(static_cast<std::size_t>(core_count), 0);
    std::vector<unsigned char> alive(static_cast<std::size_t>(core_count), 1);
    for (const auto &triangle : model.triangles)
        for (int position : triangle.core_positions)
            ++support[static_cast<std::size_t>(position)];
    struct QueueEntry { int support = 0; int edge = -1; int position = -1; };
    struct QueueGreater {
        bool operator()(const QueueEntry &lhs, const QueueEntry &rhs) const {
            return std::tie(lhs.support, lhs.edge, lhs.position) >
                   std::tie(rhs.support, rhs.edge, rhs.position);
        }
    };
    std::priority_queue<QueueEntry, std::vector<QueueEntry>, QueueGreater> deficient;
    auto schedule_if_deficient = [&](int position) {
        if (alive[static_cast<std::size_t>(position)] == 0 ||
            support[static_cast<std::size_t>(position)] >= threshold) return;
        deficient.push({support[static_cast<std::size_t>(position)],
                        model.core_edges[static_cast<std::size_t>(position)], position});
    };
    for (int position = 0; position < core_count; ++position) schedule_if_deficient(position);
    std::vector<int> order, broken_triangles;
    order.reserve(static_cast<std::size_t>(core_count));
    while (static_cast<int>(order.size()) < core_count) {
        QueueEntry entry;
        bool found = false;
        while (!deficient.empty()) {
            entry = deficient.top();
            deficient.pop();
            const std::size_t index = static_cast<std::size_t>(entry.position);
            if (alive[index] == 0 || entry.support != support[index] || support[index] >= threshold)
                continue;
            found = true;
            break;
        }
        if (!found) return {};
        const int removed = entry.position;
        broken_triangles.clear();
        for (int triangle_id : model.incident_triangles[static_cast<std::size_t>(removed)])
            if (triangle_alive(model.triangles[static_cast<std::size_t>(triangle_id)], alive))
                broken_triangles.push_back(triangle_id);
        alive[static_cast<std::size_t>(removed)] = 0;
        order.push_back(removed);
        for (int triangle_id : broken_triangles)
            for (int affected : model.triangles[static_cast<std::size_t>(triangle_id)].core_positions) {
                if (alive[static_cast<std::size_t>(affected)] == 0) continue;
                --support[static_cast<std::size_t>(affected)];
                schedule_if_deficient(affected);
            }
    }
    return order;
}

inline std::vector<int> peeling_order_rootlast(const canonical_detail::CertificateModel &model,
                                               const std::vector<int> &root_positions) {
    const int core_count = static_cast<int>(model.core_edges.size());
    if (core_count == 0) return {};
    std::vector<unsigned char> in_root(static_cast<std::size_t>(core_count), 0);
    for (int root_position : root_positions) {
        if (root_position < 0 || root_position >= core_count)
            throw std::out_of_range("rootlast root is outside component");
        in_root[static_cast<std::size_t>(root_position)] = 1;
    }
    const int threshold = model.target_k - 2;
    std::vector<int> support(static_cast<std::size_t>(core_count), 0);
    std::vector<unsigned char> alive(static_cast<std::size_t>(core_count), 1);
    for (const auto &triangle : model.triangles)
        for (int position : triangle.core_positions)
            ++support[static_cast<std::size_t>(position)];
    struct QueueEntry { int in_root = 0; int support = 0; int edge = -1; int position = -1; };
    struct QueueGreater {
        bool operator()(const QueueEntry &lhs, const QueueEntry &rhs) const {
            return std::tie(lhs.in_root, lhs.support, lhs.edge, lhs.position) >
                   std::tie(rhs.in_root, rhs.support, rhs.edge, rhs.position);
        }
    };
    std::priority_queue<QueueEntry, std::vector<QueueEntry>, QueueGreater> deficient;
    auto schedule_if_deficient = [&](int position) {
        if (alive[static_cast<std::size_t>(position)] == 0 ||
            support[static_cast<std::size_t>(position)] >= threshold) return;
        deficient.push({static_cast<int>(in_root[static_cast<std::size_t>(position)]),
                        support[static_cast<std::size_t>(position)],
                        model.core_edges[static_cast<std::size_t>(position)], position});
    };
    for (int position = 0; position < core_count; ++position) schedule_if_deficient(position);
    std::vector<int> order, broken_triangles;
    order.reserve(static_cast<std::size_t>(core_count));
    while (static_cast<int>(order.size()) < core_count) {
        QueueEntry entry;
        bool found = false;
        while (!deficient.empty()) {
            entry = deficient.top();
            deficient.pop();
            const std::size_t index = static_cast<std::size_t>(entry.position);
            if (alive[index] == 0 || entry.support != support[index] || support[index] >= threshold)
                continue;
            found = true;
            break;
        }
        if (!found) return {};
        const int removed = entry.position;
        broken_triangles.clear();
        for (int triangle_id : model.incident_triangles[static_cast<std::size_t>(removed)])
            if (triangle_alive(model.triangles[static_cast<std::size_t>(triangle_id)], alive))
                broken_triangles.push_back(triangle_id);
        alive[static_cast<std::size_t>(removed)] = 0;
        order.push_back(removed);
        for (int triangle_id : broken_triangles)
            for (int affected : model.triangles[static_cast<std::size_t>(triangle_id)].core_positions) {
                if (alive[static_cast<std::size_t>(affected)] == 0) continue;
                --support[static_cast<std::size_t>(affected)];
                schedule_if_deficient(affected);
            }
    }
    return order;
}

} // namespace rooted_detail
} // namespace exchange
} // namespace jas
