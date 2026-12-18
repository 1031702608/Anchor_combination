#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <queue>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "graph/Graph.h"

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

class Marks {
  public:
    inline static std::vector<long int> ifexist;
    inline static std::vector<int> s;
    inline static std::vector<long int> discard;
    inline static std::vector<long int> visited;

    inline static std::vector<long int> suv_membership;

    static bool in_suv(int edge) { return suv_membership[edge] == visited_mark; }

    inline static std::vector<long int> used_to_suv;
    inline static std::vector<long int> processed;

    inline static long int ifexist_mark;

    inline static long int discard_mark;
    inline static long int visited_mark;
    inline static long int used_to_suv_mark;
    inline static long int processed_mark;

    static void init(int size) {
        ifexist.assign(size, 0);

        discard.assign(size, 0);
        visited.assign(size, 0);
        suv_membership.assign(size, 0);
        used_to_suv.assign(size, 0);
        processed.assign(size, 0);
        s.resize(size);
        ifexist_mark = 1;

        discard_mark = 1;
        visited_mark = 1;
        used_to_suv_mark = 1;
        processed_mark = 1;
    }
};

struct ComponentPairHash {
    std::size_t operator()(std::pair<int, int> edge) const {
        if (edge.first > edge.second)
            std::swap(edge.first, edge.second);
        return PairHash{}(edge);
    }
};

struct ComponentPairEqual {
    bool operator()(const std::pair<int, int> &a, const std::pair<int, int> &b) const {
        return a == b || (a.first == b.second && a.second == b.first);
    }
};

class component {
  private:
    int n = 0;

  public:
    int k = 0;

    std::unordered_map<int, std::vector<int>> neighbors_map;

    std::unordered_map<std::pair<int, int>, int, ComponentPairHash, ComponentPairEqual> edge;
    std::vector<int> edge2;
    std::vector<int> core_edge_ids;

  public:
    component(int max_node_id = 0, int k_ = 0) : n(max_node_id + 1), k(k_) {}

    void resize(int max_node_id, int k_) {
        n = max_node_id + 1;
        k = k_;

        edge.clear();
        core_edge_ids.clear();
    }

    void add_edge(int u, int v, int edge_id) {
        if (u < 0 || v < 0 || u >= n || v >= n)
            return;

        edge[{u, v}] = edge_id;
        neighbors_map[u].push_back(v);
        neighbors_map[v].push_back(u);
    }

    inline const std::vector<int> &neighbors(int u) const {
        auto it = neighbors_map.find(u);
        static const std::vector<int> empty_neighbors;
        if (it == neighbors_map.end())
            return empty_neighbors;

        return it->second;
    }
};

constexpr int max_hull_level = 1000000;

// Assign a trussness level and a peeling layer to each edge.
inline std::vector<std::pair<int, int>> get_hull_pair(Graph &G) {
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

struct Edge {
    int id;
    int layer;

    bool operator<(const Edge &other) const { return layer > other.layer; }
};

// Build each k-hull component and keep its supporting edges for single-anchor expansion.
inline std::unordered_map<int, component> find_component(Graph &G) {
    int cid = 1;
    std::unordered_map<int, component> res;

    std::vector<bool> assigned(G.m + 1, false);

    std::queue<int> Q;

    for (int k = 3; k < int(G.levels.size()); k++) {
        for (std::size_t i = 0; i < G.levels[k].size(); i++) {
            int id = G.levels[k][i];

            if (!assigned[id]) {
                component comp;

                comp.resize(G.n + 1, k);

                assigned[id] = true;
                Q.push(id);

                while (!Q.empty()) {
                    int eid = Q.front();
                    Q.pop();

                    int x = G.edge2[eid].first;
                    int y = G.edge2[eid].second;

                    if (Marks::visited[eid] != Marks::visited_mark) {
                        comp.add_edge(x, y, eid);

                        Marks::visited[eid] = Marks::visited_mark;
                        comp.core_edge_ids.push_back(eid);
                        comp.edge2.push_back(eid);
                    }

                    for (const auto &sides : G.triangles(eid)) {
                        const int eid1 = sides.first_edge;
                        const int eid2 = sides.second_edge;
                        const int w = sides.vertex;

                        if (G.trussness[eid1] > k && Marks::visited[eid1] != Marks::visited_mark) {
                            Marks::visited[eid1] = Marks::visited_mark;

                            comp.add_edge(x, w, eid1);
                        }

                        if (G.trussness[eid2] > k && Marks::visited[eid2] != Marks::visited_mark) {
                            Marks::visited[eid2] = Marks::visited_mark;
                            comp.add_edge(y, w, eid2);
                        }

                        if (G.trussness[eid1] < k && Marks::visited[eid1] != Marks::visited_mark) {
                            Marks::visited[eid1] = Marks::visited_mark;
                            comp.add_edge(x, w, eid1);
                            comp.edge2.push_back(eid1);
                        }

                        if (G.trussness[eid2] < k && Marks::visited[eid2] != Marks::visited_mark) {
                            Marks::visited[eid2] = Marks::visited_mark;
                            comp.add_edge(y, w, eid2);
                            comp.edge2.push_back(eid2);
                        }

                        if (G.trussness[eid1] == k && assigned[eid1] == false) {
                            Q.push(eid1);
                            assigned[eid1] = true;
                        }

                        if (G.trussness[eid2] == k && assigned[eid2] == false) {
                            Q.push(eid2);

                            assigned[eid2] = true;
                        }
                    }
                }

                res[cid] = std::move(comp);

                cid++;
            }

            Marks::visited_mark++;
        }
    }

    return res;
}

inline std::vector<int> sorted_component_ids(const std::unordered_map<int, component> &components) {
    std::vector<int> ids;
    ids.reserve(components.size());
    for (const auto &entry : components)
        ids.push_back(entry.first);
    std::sort(ids.begin(), ids.end());
    return ids;
}

// Remove a failed edge and propagate support losses among provisional followers.
inline void shrink(Graph &G, int discard_edge, std::unordered_set<int> *suv, int *sup,
                   std::vector<std::pair<int, int>> &hull_pair, int K, int anchor_edge,
                   TriangleSet *Tri) {
    if (suv->size() == 1 && *suv->begin() == anchor_edge) {
        Marks::processed[discard_edge] = Marks::processed_mark;
        return;
    }

    std::pair<int, int> edge = G.edge2[discard_edge];
    int x = edge.first;
    int y = edge.second;

    auto decrease_support_and_shrink = [&](int affected_edge, int third_vertex) {
        sup[affected_edge]--;

        Tri->insert(x, y, third_vertex);
        if (sup[affected_edge] < K - 1) {
            Marks::used_to_suv[affected_edge] = Marks::used_to_suv_mark;
            Marks::discard[affected_edge] = Marks::discard_mark;
            suv->erase(affected_edge);
            Marks::suv_membership[affected_edge] = 0;
            shrink(G, affected_edge, suv, sup, hull_pair, K, anchor_edge, Tri);
        }
    };

    for (const auto &sides : G.triangles(discard_edge)) {
        const int w = sides.vertex;
        {
            int e1 = sides.first_edge;
            int e2 = sides.second_edge;

            if (Tri->exists(x, y, w))
                continue;

            if (!((Marks::discard[e2] == Marks::discard_mark &&
                   Marks::processed[e2] != Marks::processed_mark) ||
                  (Marks::discard[e1] == Marks::discard_mark &&
                   Marks::processed[e1] != Marks::processed_mark))) {
                if (hull_pair[e1].first > hull_pair[e2].first) {
                    int temp = e1;
                    e1 = e2;
                    e2 = temp;
                }

                if (hull_pair[e1].first == hull_pair[e2].first &&
                    hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge &&
                    e2 != anchor_edge) {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second &&
                        hull_pair[e2].second <= hull_pair[discard_edge].second) {
                        if (hull_pair[e1].second < hull_pair[e2].second) {
                            if (Marks::in_suv(e1) && e1 != anchor_edge &&
                                Marks::discard[e2] != Marks::discard_mark) {
                                decrease_support_and_shrink(e1, w);
                                if (Marks::in_suv(e2) && e2 != anchor_edge) {
                                    decrease_support_and_shrink(e2, w);
                                    continue;
                                }
                            }

                            if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark &&
                                Marks::discard[e1] == Marks::discard_mark && Marks::in_suv(e2)) {
                                decrease_support_and_shrink(e2, w);
                            }

                            if (Marks::used_to_suv[e2] == Marks::used_to_suv_mark &&
                                Marks::discard[e2] == Marks::discard_mark && Marks::in_suv(e1)) {
                                decrease_support_and_shrink(e1, w);
                            }
                        }

                        if (hull_pair[e1].second > hull_pair[e2].second) {
                            if (Marks::in_suv(e2) && e2 != anchor_edge &&
                                Marks::discard[e1] != Marks::discard_mark) {
                                decrease_support_and_shrink(e2, w);
                                if (Marks::in_suv(e1) && e1 != anchor_edge) {
                                    decrease_support_and_shrink(e1, w);
                                    continue;
                                }
                            }

                            if (Marks::used_to_suv[e2] == Marks::used_to_suv_mark &&
                                Marks::discard[e2] == Marks::discard_mark && Marks::in_suv(e1)) {
                                decrease_support_and_shrink(e1, w);
                            }

                            if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark &&
                                Marks::discard[e1] == Marks::discard_mark && Marks::in_suv(e2)) {
                                decrease_support_and_shrink(e2, w);
                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second &&
                            Marks::discard[e1] != Marks::discard_mark &&
                            Marks::discard[e2] != Marks::discard_mark) {
                            if (Marks::in_suv(e1) && e1 != anchor_edge) {
                                decrease_support_and_shrink(e1, w);
                            }
                            if (Marks::in_suv(e2) && e2 != anchor_edge) {
                                decrease_support_and_shrink(e2, w);
                                continue;
                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second &&
                            Marks::used_to_suv[e1] == Marks::used_to_suv_mark) {
                            if (Marks::in_suv(e2) && e2 != anchor_edge) {
                                decrease_support_and_shrink(e2, w);
                                continue;
                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second &&
                            Marks::used_to_suv[e2] == Marks::used_to_suv_mark) {
                            if (Marks::in_suv(e1) && e1 != anchor_edge) {
                                decrease_support_and_shrink(e1, w);
                                continue;
                            }
                        }
                    }

                    if (hull_pair[e1].second <= hull_pair[discard_edge].second &&
                        hull_pair[e2].second > hull_pair[discard_edge].second) {
                        if (Marks::in_suv(e1) && e1 != anchor_edge &&
                            Marks::discard[e2] != Marks::discard_mark) {
                            decrease_support_and_shrink(e1, w);
                        }

                        if (Marks::in_suv(e2) &&
                            Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark &&
                            (Marks::in_suv(e1) ||
                             Marks::used_to_suv[e1] == Marks::used_to_suv_mark)) {
                            if (Marks::in_suv(e2) && e2 != anchor_edge) {
                                decrease_support_and_shrink(e2, w);
                                continue;
                            }
                        }

                        if (!Marks::in_suv(e2) &&
                            Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark &&
                            Marks::used_to_suv[e2] == Marks::used_to_suv_mark &&
                            Marks::in_suv(e1)) {
                            decrease_support_and_shrink(e1, w);
                        }
                    }

                    if (hull_pair[e2].second <= hull_pair[discard_edge].second &&
                        hull_pair[e1].second > hull_pair[discard_edge].second) {
                        if (Marks::in_suv(e2) && e2 != anchor_edge &&
                            Marks::discard[e1] != Marks::discard_mark) {
                            decrease_support_and_shrink(e2, w);
                        }

                        if (Marks::in_suv(e1) &&
                            Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark &&
                            (Marks::in_suv(e2) ||
                             Marks::used_to_suv[e2] == Marks::used_to_suv_mark)) {
                            if (Marks::in_suv(e1)) {
                                decrease_support_and_shrink(e1, w);
                                continue;
                            }
                        }

                        if (!Marks::in_suv(e1) &&
                            Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark &&
                            Marks::used_to_suv[e1] == Marks::used_to_suv_mark &&
                            Marks::in_suv(e2)) {
                            decrease_support_and_shrink(e2, w);
                        }
                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second &&
                        hull_pair[e2].second > hull_pair[discard_edge].second &&
                        Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark &&
                        Marks::discard[e1] != Marks::discard_mark &&
                        Marks::discard[e2] != Marks::discard_mark) {
                        if (Marks::in_suv(e1)) {
                            decrease_support_and_shrink(e1, w);
                        }
                        if (Marks::in_suv(e2)) {
                            decrease_support_and_shrink(e2, w);
                            continue;
                        }
                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second &&
                        hull_pair[e2].second > hull_pair[discard_edge].second) {
                        if ((Marks::used_to_suv)[e1] == Marks::used_to_suv_mark &&
                            Marks::in_suv(e2)) {
                            decrease_support_and_shrink(e2, w);
                        }
                        if ((Marks::used_to_suv)[e2] == Marks::used_to_suv_mark &&
                            Marks::in_suv(e1)) {
                            decrease_support_and_shrink(e1, w);
                        }
                    }
                }

                if (hull_pair[e1].first < hull_pair[e2].first &&
                    hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge &&
                    e2 != anchor_edge) {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second) {
                        if (Marks::in_suv(e1) && e1 != anchor_edge) {
                            decrease_support_and_shrink(e1, w);
                        }
                    }
                    if (hull_pair[e1].second > hull_pair[discard_edge].second) {
                        if (Marks::in_suv(e1) &&
                            Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark &&
                            e1 != anchor_edge) {
                            decrease_support_and_shrink(e1, w);
                        }
                    }
                }

                if (anchor_edge == e1 && hull_pair[e2].first == hull_pair[discard_edge].first) {
                    if (hull_pair[e2].second <= hull_pair[discard_edge].second) {
                        if (Marks::in_suv(e2) && e2 != anchor_edge) {
                            decrease_support_and_shrink(e2, w);
                        }
                    }

                    if (hull_pair[e2].second > hull_pair[discard_edge].second &&
                        Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark) {
                        if (Marks::in_suv(e2) && e2 != anchor_edge) {
                            decrease_support_and_shrink(e2, w);
                        }
                    }
                }

                if (anchor_edge == e2 && hull_pair[e1].first == hull_pair[discard_edge].first) {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second) {
                        if (Marks::in_suv(e1) && e1 != anchor_edge) {
                            decrease_support_and_shrink(e1, w);
                        }
                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second &&
                        Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark) {
                        if (Marks::in_suv(e1) && e1 != anchor_edge) {
                            decrease_support_and_shrink(e1, w);
                        }
                    }
                }
            }
        }
    }

    Marks::processed[discard_edge] = Marks::processed_mark;
}

inline int support_bound(Graph &G, int eid, std::vector<std::pair<int, int>> &hull_pair) {
    const auto [trussness_eid, layer_eid] = hull_pair[eid];
    int sup_upper = 0;
    for (const auto &sides : G.triangles(eid)) {
        {
            const int eid1 = sides.first_edge;
            const int eid2 = sides.second_edge;

            bool inner_1 = false;
            bool suv_1 = false;
            int trussness_eid1 = hull_pair[eid1].first;

            int layer_eid1 = hull_pair[eid1].second;
            bool inner_2 = false;
            bool suv_2 = false;
            int trussness_eid2 = hull_pair[eid2].first;

            int layer_eid2 = hull_pair[eid2].second;

            if ((trussness_eid1 > trussness_eid) ||
                (((trussness_eid1 == trussness_eid) && layer_eid1 >= layer_eid) &&
                 Marks::discard[eid1] != Marks::discard_mark))
                inner_1 = true;
            if (Marks::in_suv(eid1))
                suv_1 = true;

            if ((trussness_eid2 > trussness_eid) ||
                (((trussness_eid2 == trussness_eid) && layer_eid2 >= layer_eid) &&
                 Marks::discard[eid2] != Marks::discard_mark))
                inner_2 = true;
            if (Marks::in_suv(eid2))
                suv_2 = true;

            if ((inner_1 || suv_1) && (inner_2 || suv_2)) {
                sup_upper++;
            }
        }
    }

    return sup_upper;
}

inline std::pair<int, int> single_triangle_seeds(int anchor, int first, int second,
                                                 const std::vector<std::pair<int, int>> &hull) {
    if (hull[first].first > hull[second].first)
        std::swap(first, second);
    const auto [k, layer] = hull[anchor];
    const auto [ka, la] = hull[first];
    const auto [kb, lb] = hull[second];
    if (k == ka && la <= layer)
        return {-1, -1};
    if (k == ka && ka == kb && lb > layer)
        return {first, second};
    if (k == ka && ka < kb)
        return {first, -1};
    if (k < ka && (ka < kb || (ka == kb && kb != max_hull_level)))
        return {first, ka == kb ? second : -1};
    return {-1, -1};
}

inline void push_single_seed(std::priority_queue<Edge> &frontier, int edge,
                             const std::vector<std::pair<int, int>> &hull) {
    Marks::ifexist[edge] = Marks::ifexist_mark;
    frontier.push({edge, hull[edge].second});
}

// Expand a singleton anchor through triangles of the current hull component.
inline void append_seeded_followers(Graph &G, int anchor_edge,
                                    std::vector<std::pair<int, int>> &hull_pair, component &comp,
                                    std::priority_queue<Edge> &frontier,
                                    std::vector<int> &followers) {
    TriangleSet Tri;
    std::unordered_set<int> suv;
    const int K = comp.k;
    Marks::visited[anchor_edge] = Marks::visited_mark;
    suv.insert(anchor_edge);
    Marks::suv_membership[anchor_edge] = Marks::visited_mark;

    const auto schedule_if_unseen = [&](const Edge &next) {
        if (Marks::visited[next.id] != Marks::visited_mark &&
            Marks::ifexist[next.id] != Marks::ifexist_mark) {
            Marks::ifexist[next.id] = Marks::ifexist_mark;
            frontier.push(next);
        }
    };
    while (frontier.size() != 0) {
        int e = frontier.top().id;
        frontier.pop();

        int sup = support_bound(G, e, hull_pair);

        if (sup >= K - 1) {
            if (Marks::visited[e] != Marks::visited_mark) {
                suv.insert(e);
                Marks::suv_membership[e] = Marks::visited_mark;

                Marks::s[e] = sup;
                for (const auto &sides : G.triangles(e)) {
                    {
                        int e_1 = sides.first_edge;
                        int e_2 = sides.second_edge;

                        if (hull_pair[e_1].first > hull_pair[e_2].first) {
                            int temp = e_1;
                            e_1 = e_2;
                            e_2 = temp;
                        }
                        Edge e1, e2;
                        e1.id = e_1;
                        e1.layer = hull_pair[e_1].second;
                        e2.id = e_2;
                        e2.layer = hull_pair[e_2].second;

                        if (hull_pair[e_1].first == hull_pair[e_2].first &&
                            hull_pair[e_1].first == hull_pair[e].first) {
                            if (hull_pair[e_1].second > hull_pair[e].second &&
                                hull_pair[e_2].second > hull_pair[e].second) {
                                schedule_if_unseen(e1);

                                schedule_if_unseen(e2);
                            }

                            if (hull_pair[e_1].second == hull_pair[e].second &&
                                hull_pair[e_2].second > hull_pair[e].second &&
                                Marks::discard[e_1] != Marks::discard_mark) {
                                schedule_if_unseen(e2);

                                schedule_if_unseen(e1);
                            }

                            if (hull_pair[e_2].second == hull_pair[e].second &&
                                hull_pair[e_1].second > hull_pair[e].second &&
                                Marks::discard[e_2] != Marks::discard_mark) {
                                schedule_if_unseen(e1);
                                schedule_if_unseen(e2);
                            }

                            if (hull_pair[e_2].second == hull_pair[e].second &&
                                hull_pair[e_1].second == hull_pair[e].second &&
                                Marks::discard[e_1] != Marks::discard_mark) {
                                schedule_if_unseen(e1);

                                schedule_if_unseen(e2);
                            }
                        }

                        if (hull_pair[e].first == hull_pair[e_1].first &&
                            hull_pair[e].first < hull_pair[e_2].first) {
                            if (hull_pair[e].second < hull_pair[e_1].second) {
                                schedule_if_unseen(e1);
                            }

                            if (hull_pair[e].second == hull_pair[e_1].second) {
                                schedule_if_unseen(e1);
                            }
                        }
                    }
                }

                Marks::visited[e] = Marks::visited_mark;
            }
        }

        else {
            Marks::discard[e] = Marks::discard_mark;
            Marks::s[e] = -1;

            shrink(G, e, &suv, Marks::s.data(), hull_pair, K, anchor_edge, &Tri);

            Tri.clear();

            Marks::processed_mark++;
            Marks::used_to_suv_mark++;
        }
    }

    for (auto it = suv.begin(); it != suv.end(); it++) {
        if ((*it) != anchor_edge)
            followers.push_back(*it);
    }

    Marks::discard_mark++;

    Marks::visited_mark++;

    ++Marks::ifexist_mark;
}
