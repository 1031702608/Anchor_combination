#pragma once
#include "GAS/GraphView.h"
#include <unordered_map>

namespace gas {
using std::size_t;

// Recompute peeling layers in the equal-trussness region affected by the last promotion.
class GasLocalHull {
    static constexpr int unseen = -1, removed = -2;
    std::vector<int> support, region, wave, next;
    void include(int edge) {
        if (support[edge] == unseen) {
            support[edge] = 0;
            region.push_back(edge);
        }
    }

  public:
    void update(const GasGraph &graph, int anchor,
                const std::unordered_map<int, std::vector<int>> &promoted,
                std::vector<std::pair<int, int>> &hull) {
        if (support.empty())
            support.assign(graph.m, unseen);
        const auto &level = graph.trussness;
        auto seed = [&](int changed) {
            const int before = hull[changed].first, after = level[changed];
            if (before == after)
                return;
            if (after != anchored_level)
                include(changed);
            auto adjacent = [&](int edge, int third) {
                const int k = level[edge];
                if (k != anchored_level && before <= k && k <= after && level[third] >= k)
                    include(edge);
            };
            for (const auto &t : graph.triangles(changed)) {
                adjacent(t.first_edge, t.second_edge);
                adjacent(t.second_edge, t.first_edge);
            }
        };
        seed(anchor);
        for (const auto &group : promoted)
            for (int edge : group.second)
                seed(edge);
        hull[anchor] = {anchored_level, anchored_level};
        for (size_t i = 0; i < region.size(); ++i) {
            const int edge = region[i], k = level[edge];
            int count = 0;
            for (const auto &t : graph.triangles(edge)) {
                const int a = t.first_edge, b = t.second_edge;
                if (level[a] < k || level[b] < k)
                    continue;
                ++count;
                if (level[a] == k)
                    include(a);
                if (level[b] == k)
                    include(b);
            }
            support[edge] = count;
            if (count < k - 1)
                wave.push_back(edge);
        }
        int layer = 1;
        for (; !wave.empty(); ++layer) {
            for (int edge : wave) {
                const int k = level[edge];
                support[edge] = removed;
                hull[edge] = {k, layer};
                for (const auto &t : graph.triangles(edge)) {
                    const int a = t.first_edge, b = t.second_edge;
                    if (level[a] < k || level[b] < k)
                        continue;
                    if ((level[a] == k && support[a] == removed) ||
                        (level[b] == k && support[b] == removed))
                        continue;
                    if (level[a] == k && --support[a] == k - 2)
                        next.push_back(a);
                    if (level[b] == k && --support[b] == k - 2)
                        next.push_back(b);
                }
            }
            wave.clear();
            wave.swap(next);
        }
        for (int edge : region)
            support[edge] = unseen;
        region.clear();
    }
};

} // namespace gas
