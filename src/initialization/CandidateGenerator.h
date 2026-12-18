#pragma once

#include <algorithm>
#include <cstddef>
#include <queue>
#include <unordered_map>
#include <utility>
#include <vector>

#include "graph/Graph.h"
#include "graph/GraphAlgorithms.h"
#include "initialization/Candidate.h"
#include "initialization/ComponentModel.h"
#include "initialization/RootDeletionPath.h"

namespace jas {
struct InitializationPartition {
    std::unordered_map<int, component> by_id;
    std::vector<int> ids;

    explicit InitializationPartition(Graph &graph) {
        Marks::init(graph.m + 10);

        by_id = find_component(graph);
        ids = sorted_component_ids(by_id);
    }
};

// Generate suffix candidates from the first frontier group of each initial component.
inline std::vector<Candidate>
path_candidates(Graph &graph, const InitializationPartition &partition, int budget) {
    FollowersByAnchors merged;
    for (int id : partition.ids) {
        auto model = build_hull_component_model(graph, partition.by_id.at(id));
        if (model.core_edges.empty())
            continue;
        auto order = init_path::deletion_order(model);
        init_path::replay(model, order, budget, [&](Candidate &&c) { merged.add(std::move(c)); });
    }
    return merged.take_sorted();
}

// Compute single-edge followers in the same hull and layer order as the graph index.
inline std::vector<Candidate> single_candidates(Graph &graph, InitializationPartition &partition,
                                                std::size_t multi_anchor_paths) {
    std::vector<Candidate> candidates;
    std::vector<std::pair<int, int>> hull_pair = get_hull_pair(graph);
    auto &components = partition.by_id;
    const auto &component_ids = partition.ids;
    std::vector<int> owner(graph.m, -1);
    for (int id : component_ids) {
        const auto &comp = components.at(id);
        for (int e : comp.edge2) {
            if (graph.trussness[e] == comp.k)
                owner[e] = id;
        }
    }

    struct Seed {
        int component_id, neighbor, first, second;
    };

    candidates.reserve(static_cast<std::size_t>(graph.m) + multi_anchor_paths);
    candidates.resize(graph.m);
    Marks::init(graph.m + 10);
    std::vector<Seed> seeds;
    std::vector<int> neighbor_order;
    for (int anchor = 0; anchor < graph.m; ++anchor) {
        auto &candidate = candidates[anchor];
        candidate.anchors = {anchor};
        seeds.clear();
        const int x = graph.edge2[anchor].first;
        for (const auto &sides : graph.triangles(anchor)) {
            const auto [first, second] =
                single_triangle_seeds(anchor, sides.first_edge, sides.second_edge, hull_pair);
            if (first < 0)
                continue;
            const int w = sides.vertex;
            seeds.push_back({owner[first], w, first, second});
        }
        std::sort(seeds.begin(), seeds.end(),
                  [](const Seed &a, const Seed &b) { return a.component_id < b.component_id; });
        for (auto group = seeds.begin(); group != seeds.end();) {
            auto end = group + 1;
            while (end != seeds.end() && end->component_id == group->component_id)
                ++end;
            auto &comp = components.at(group->component_id);
            if (end - group > 1) {
                if (neighbor_order.empty())
                    neighbor_order.resize(std::size_t(graph.n) + 1);
                int order = 0;
                for (int w : comp.neighbors(x))
                    neighbor_order[w] = order++;
                std::sort(group, end, [&](const Seed &a, const Seed &b) {
                    return neighbor_order[a.neighbor] < neighbor_order[b.neighbor];
                });
            }
            std::priority_queue<Edge> frontier;
            for (auto it = group; it != end; ++it) {
                push_single_seed(frontier, it->first, hull_pair);
                if (it->second >= 0)
                    push_single_seed(frontier, it->second, hull_pair);
            }
            append_seeded_followers(graph, anchor, hull_pair, comp, frontier, candidate.followers);
            group = end;
        }
        sort_unique(candidate.followers);
    }

    return candidates;
}

inline std::vector<Candidate> generate_candidates(Graph &graph, int budget) {
    InitializationPartition partition(graph);
    auto paths = path_candidates(graph, partition, budget);
    const std::size_t multi = std::count_if(paths.begin(), paths.end(),
                                            [](const auto &c) { return c.anchors.size() != 1; });
    auto candidates = single_candidates(graph, partition, multi);
    merge_paths_into_singletons(candidates, std::move(paths), multi);
    return candidates;
}
} // namespace jas
