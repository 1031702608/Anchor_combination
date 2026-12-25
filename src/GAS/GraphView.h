#pragma once
#include "graph/Hull.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

namespace gas {
using std::find;
using std::size_t;

using GraphTriangle = jas::truss::GraphTriangle;
constexpr int anchored_level = 1000000;

// Open addressing for unordered endpoint pairs. No edge is removed after construction.
class FlatEdgeIndex {
    using key_type = std::pair<int, int>;
    using value_type = std::pair<key_type, int>;
    std::vector<value_type> slots_;
    static value_type empty_slot() noexcept { return {{-1, -1}, -1}; }
    static void normalize(key_type &key) noexcept {
        if (key.first < key.second)
            std::swap(key.first, key.second);
    }
    static std::size_t hash(key_type key) noexcept {
        uint64_t x = (uint64_t(uint32_t(key.first)) << 32) | uint32_t(key.second);
        x += UINT64_C(0x9e3779b97f4a7c15);
        x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
        x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
        return static_cast<std::size_t>(x ^ (x >> 31));
    }
    std::size_t locate(key_type key) const noexcept {
        const std::size_t mask = slots_.size() - 1;
        std::size_t pos = hash(key) & mask;
        while (slots_[pos].first.first >= 0 && slots_[pos].first != key)
            pos = (pos + 1) & mask;
        return pos;
    }

  public:
    explicit FlatEdgeIndex(const std::vector<key_type> &edges) {
        size_t capacity = 4;
        while (capacity - capacity / 4 < edges.size())
            capacity *= 2;
        slots_.assign(capacity, empty_slot());
        for (size_t id = 0; id < edges.size(); ++id) {
            auto uv = edges[id];
            normalize(uv);
            slots_[locate(uv)] = {uv, static_cast<int>(id)};
        }
    }
    int find(key_type key) const {
        normalize(key);
        return slots_[locate(key)].second;
    }
    int at(key_type key) const {
        int e = find(key);
        if (e < 0)
            throw std::logic_error("missing truss component edge");
        return e;
    }
};

// Follower updates change only the working trussness. The original index is
// shared with JAS exchange and the final gain calculation.
struct GasGraph {
    const Graph &input;
    const int m, n;
    const std::vector<std::pair<int, int>> &edge2;
    std::vector<int> trussness;
    FlatEdgeIndex edge_ids;
    struct TreeScratch {
        std::vector<int> edge_slot, vertex_slot, neighbor_rank;
        void prepare(int edges, int vertices) {
            edge_slot.resize(edges, -1);
            vertex_slot.resize(vertices, -1);
            neighbor_rank.resize(vertices);
        }
    } tree_scratch;

    explicit GasGraph(const Graph &graph)
        : input(graph), m(graph.m), n(graph.n), edge2(graph.edge2), trussness(graph.trussness),
          edge_ids(graph.edge2) {}
    auto triangles(int e) const { return input.triangles(e); }
};
} // namespace gas
