#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "graph/GraphAlgorithms.h"
#include "common/RootOrder.h"

namespace jas {
using HullComponentModel = canonical_detail::CertificateModel;
namespace hull_component_detail {
struct TriangleKey {
    std::array<int, 3> edges{{-1, -1, -1}};

    bool operator==(const TriangleKey &other) const { return edges == other.edges; }
};

struct TriangleKeyHash {
    std::size_t operator()(const TriangleKey &key) const noexcept {
        std::size_t seed = 1469598103934665603ULL;
        for (int edge : key.edges) {
            seed ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(edge));
            seed *= 1099511628211ULL;
        }
        return seed;
    }
};

inline std::vector<int> component_core_edges(const component &current) {
    std::vector<int> core_edges = current.core_edge_ids;
    std::sort(core_edges.begin(), core_edges.end());
    core_edges.erase(std::unique(core_edges.begin(), core_edges.end()), core_edges.end());
    return core_edges;
}
} // namespace hull_component_detail

inline HullComponentModel build_hull_component_model(const Graph &graph, const component &current) {
    HullComponentModel model;

    model.source_k = current.k;
    model.target_k = current.k + 1;
    model.core_edges = hull_component_detail::component_core_edges(current);

    model.incident_triangles.resize(model.core_edges.size());

    std::unordered_map<int, int> core_position;
    core_position.reserve(model.core_edges.size() * 2 + 1);
    for (std::size_t position = 0; position < model.core_edges.size(); ++position) {
        core_position.emplace(model.core_edges[position], static_cast<int>(position));
    }

    std::unordered_set<hull_component_detail::TriangleKey, hull_component_detail::TriangleKeyHash>
        seen;
    seen.reserve(model.core_edges.size() * 2 + 1);

    for (int center : model.core_edges) {
        const int first_vertex = graph.edge2[center].first;
        const int second_vertex = graph.edge2[center].second;
        for (const auto &sides : graph.triangles(center)) {
            const int third_vertex = sides.vertex;
            const auto first_side = current.edge.find({first_vertex, third_vertex});
            const auto second_side = current.edge.find({second_vertex, third_vertex});
            if (first_side == current.edge.end() || second_side == current.edge.end()) {
                continue;
            }

            hull_component_detail::TriangleKey key;
            key.edges = {{center, first_side->second, second_side->second}};
            std::sort(key.edges.begin(), key.edges.end());
            if (!seen.insert(key).second) {
                continue;
            }

            canonical_detail::CertificateTriangle triangle;
            bool usable = true;
            for (int edge : key.edges) {
                const auto core = core_position.find(edge);
                if (core != core_position.end()) {
                    triangle.core_positions.push_back(core->second);
                } else if (edge < 0 || edge >= graph.m || graph.trussness[edge] < model.target_k) {
                    usable = false;
                    break;
                }
            }
            if (!usable || triangle.core_positions.empty()) {
                continue;
            }
            std::sort(triangle.core_positions.begin(), triangle.core_positions.end());
            triangle.core_positions.erase(
                std::unique(triangle.core_positions.begin(), triangle.core_positions.end()),
                triangle.core_positions.end());

            const int triangle_id = static_cast<int>(model.triangles.size());
            model.triangles.push_back(std::move(triangle));
            for (int position : model.triangles.back().core_positions) {
                model.incident_triangles[static_cast<std::size_t>(position)].push_back(triangle_id);
            }
        }
    }

    return model;
}
} // namespace jas
