#pragma once

#include <algorithm>
#include <vector>

#include "TrussIndex.h"

class Graph : public jas::truss::IndexedGraph {
  public:
    explicit Graph(const std::vector<std::pair<int, int>> &edges) {
        for (const auto &[u, v] : edges)
            n = std::max({n, u, v});
        neighbor_hash.resize(std::size_t(n) + 1);
        edge2.reserve(edges.size());
        std::vector<bool> exist(std::size_t(n) + 1, false);
        for (auto [u, v] : edges) {
            if (u == v)
                continue;
            if (u < v)
                std::swap(u, v);
            if (!edge.emplace(std::make_pair(u, v), m).second)
                continue;
            edge.emplace(std::make_pair(v, u), m++);
            edge2.emplace_back(u, v);
            neighbor_hash[u].insert(v);
            neighbor_hash[v].insert(u);
            if (!exist[u]) {
                exist[u] = true;
                ++vertex_number;
            }
            if (!exist[v]) {
                exist[v] = true;
                ++vertex_number;
            }
        }
        sup.resize(m);
        trussness.resize(m);
        prepare_indexed_truss();
    }
};
