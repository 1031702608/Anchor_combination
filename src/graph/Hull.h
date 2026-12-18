#pragma once
#include "graph/Graph.h"
#include <queue>
#include <unordered_set>
#include <cstdint>
using u32 = std::uint32_t;

struct TriKey {
    u32 a, b, c;
    TriKey() = default;

    TriKey(u32 x, u32 y, u32 z) {
        u32 arr[3] = {x, y, z};
        std::sort(arr, arr + 3);
        a = arr[0];
        b = arr[1];
        c = arr[2];
    }

    bool operator==(const TriKey &o) const { return a == o.a && b == o.b && c == o.c; }
};

struct TriHash {
    std::size_t operator()(const TriKey &k) const noexcept {
        std::size_t h1 = std::hash<u32>()(k.a);
        std::size_t h2 = std::hash<u32>()(k.b);
        std::size_t h3 = std::hash<u32>()(k.c);

        return h1 ^ (h2 << 1) ^ (h3 << 2);
    }
};

class TriangleSet {
  public:
    explicit TriangleSet(std::size_t expected_tris = 0) { triangles_.reserve(expected_tris * 2); }

    void insert(u32 u, u32 v, u32 w) { triangles_.insert(TriKey(u, v, w)); }

    bool exists(u32 u, u32 v, u32 w) const {
        return triangles_.find(TriKey(u, v, w)) != triangles_.end();
    }

    void clear() { triangles_.clear(); }

  private:
    std::unordered_set<TriKey, TriHash> triangles_;
};

constexpr int max_hull_level = 1000000;

// Assign a trussness level and a peeling layer to each edge.
inline std::vector<std::pair<int, int>> get_hull_pair(const Graph &G) {
    std::vector<std::pair<int, int>> res(G.m);

    std::vector<int> sup = G.sup;

    std::vector<bool> del(G.m, false);

    for (int k = 3; k <= int(G.levels.size()); k++) {
        std::unordered_set<int> K_hull;
        K_hull.insert(G.levels[k - 1].begin(), G.levels[k - 1].end());

        int layer = 1;

        while (!K_hull.empty()) {
            std::queue<int> Q;

            for (auto iter = K_hull.begin(); iter != K_hull.end(); iter++) {
                if (sup[*iter] < k - 2) {
                    res[*iter].first = k - 1;
                    res[*iter].second = layer;
                    Q.push(*iter);
                }
            }

            while (!Q.empty()) {
                int a = Q.front();
                K_hull.erase(a);
                del[a] = true;

                Q.pop();

                for (const auto &sides : G.triangles(a)) {
                    const int e1 = sides.first_edge;
                    if (del[e1])
                        continue;
                    {
                        const int e2 = sides.second_edge;
                        if (del[e2] == true)
                            continue;
                        sup[e2]--;

                        sup[e1]--;
                    }
                }
            }

            layer++;
        }
    }

    return res;
}
