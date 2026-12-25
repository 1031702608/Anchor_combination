#pragma once
#include "GAS/GraphView.h"
#include <map>
#include <queue>
#include <unordered_map>
#include <unordered_set>

namespace gas {
using std::pair;
using std::remove;
using std::size_t;
using std::vector;

// Epochs avoid clearing every edge mark after each follower search.
class Marks {
  public:
    using Epoch = std::uint16_t;
    inline static std::vector<Epoch> ifexist;

    inline static std::vector<int> s;

    inline static std::vector<Epoch> discard;
    inline static std::vector<Epoch> visited;
    inline static std::vector<Epoch> used_to_suv;
    inline static std::vector<Epoch> processed;
    inline static Epoch ifexist_mark;
    inline static Epoch discard_mark;
    inline static Epoch visited_mark;
    inline static Epoch used_to_suv_mark;
    inline static Epoch processed_mark;
    static void advance(std::vector<Epoch> &marks, Epoch &epoch) {
        if (++epoch == 0) {
            std::fill(marks.begin(), marks.end(), Epoch{0});
            epoch = 1;
        }
    }
    static void init(int size) {
        ifexist.assign(size, 0);
        discard.assign(size, 0);
        visited.assign(size, 0);
        used_to_suv.assign(size, 0);
        processed.assign(size, 0);
        s.assign(size, 0);

        ifexist_mark = 1;
        discard_mark = 1;
        visited_mark = 1;
        used_to_suv_mark = 1;
        processed_mark = 1;
    }
};

class SurvivorBits {
    std::vector<std::uint64_t> words;

  public:
    explicit SurvivorBits(std::size_t edges) : words((edges + 63) / 64, 0) {}
    bool contains(int edge) const {
        return (words[edge / 64] & (std::uint64_t{1} << (edge % 64))) != 0;
    }
    void insert(int edge) { words[edge / 64] |= std::uint64_t{1} << (edge % 64); }
    void erase(int edge) { words[edge / 64] &= ~(std::uint64_t{1} << (edge % 64)); }
};
class FollowerSurvivors {
    SurvivorBits &bits;
    std::unordered_set<int> live;

  public:
    explicit FollowerSurvivors(SurvivorBits &workspace) : bits(workspace) {}
    FollowerSurvivors(const FollowerSurvivors &) = delete;
    FollowerSurvivors &operator=(const FollowerSurvivors &) = delete;
    ~FollowerSurvivors() { clear(); }
    void clear() {
        for (int edge : live)
            bits.erase(edge);
        live.clear();
    }
    bool contains(int edge) const { return bits.contains(edge); }
    void insert(int edge) {
        live.insert(edge);
        bits.insert(edge);
    }
    void erase(int edge) {
        live.erase(edge);
        bits.erase(edge);
    }
    std::size_t size() const { return live.size(); }
    auto begin() const { return live.begin(); }
    auto end() const { return live.end(); }
};

struct RouteEdge {
    int id;
    int layer;
    bool operator<(const RouteEdge &other) const { return layer > other.layer; }
};
struct GasFollowerScratch {
    explicit GasFollowerScratch(size_t edges) : membership(edges) {}
    std::vector<GraphTriangle> ordered_triangles;
    SurvivorBits membership;
    std::priority_queue<RouteEdge> pending;
};
inline int get_support_upper_bound(const GasGraph &graph, int edge,
                                   const vector<pair<int, int>> &hull,
                                   const FollowerSurvivors &live) {
    const auto target = hull[edge];
    auto counts = [&](int other) {
        const auto rank = hull[other];
        return rank.first > target.first ||
               (rank.first == target.first && rank.second >= target.second &&
                Marks::discard[other] != Marks::discard_mark) ||
               live.contains(other);
    };
    int support = 0;
    for (const auto &triangle : graph.triangles(edge))
        if (counts(triangle.first_edge) && counts(triangle.second_edge))
            ++support;
    return support;
}
inline void shrink(GasGraph &G, int discard_edge, FollowerSurvivors *suv, int *sup,
                   vector<pair<int, int>> &hull_pair, int K, int anchor_edge, TriangleSet *Tri) {
    if (suv->size() == 1 && suv->contains(anchor_edge)) {
        Marks::processed[discard_edge] = Marks::processed_mark;
        return;
    }
    pair<int, int> edge = G.edge2[discard_edge];
    int x = edge.first;
    int y = edge.second;
    for (const auto &triangle : G.triangles(discard_edge)) {
        int w = triangle.vertex;
        auto decrease = [&](int id) {
            --sup[id];
            if (!Tri->exists(x, y, w))
                Tri->insert(x, y, w);
            if (sup[id] < K - 1) {
                Marks::used_to_suv[id] = Marks::used_to_suv_mark;
                Marks::discard[id] = Marks::discard_mark;
                suv->erase(id);
                shrink(G, id, suv, sup, hull_pair, K, anchor_edge, Tri);
            }
        };
        {
            int e1 = triangle.first_edge;
            int e2 = triangle.second_edge;
            if (!suv->contains(e1) && !suv->contains(e2))
                continue;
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
                            if (suv->contains(e1) && e1 != anchor_edge &&
                                Marks::discard[e2] != Marks::discard_mark) {
                                decrease(e1);
                                if (suv->contains(e2) && e2 != anchor_edge) {
                                    decrease(e2);
                                    continue;
                                }
                            }
                            if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark &&
                                Marks::discard[e1] == Marks::discard_mark && suv->contains(e2)) {
                                decrease(e2);
                            }
                            if (Marks::used_to_suv[e2] == Marks::used_to_suv_mark &&
                                Marks::discard[e2] == Marks::discard_mark && suv->contains(e1)) {
                                decrease(e1);
                            }
                        }
                        if (hull_pair[e1].second > hull_pair[e2].second) {
                            if (suv->contains(e2) && e2 != anchor_edge &&
                                Marks::discard[e1] != Marks::discard_mark) {
                                decrease(e2);
                                if (suv->contains(e1) && e1 != anchor_edge) {
                                    decrease(e1);
                                    continue;
                                }
                            }
                            if (Marks::used_to_suv[e2] == Marks::used_to_suv_mark &&
                                Marks::discard[e2] == Marks::discard_mark && suv->contains(e1)) {
                                decrease(e1);
                            }
                            if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark &&
                                Marks::discard[e1] == Marks::discard_mark && suv->contains(e2)) {
                                decrease(e2);
                            }
                        }
                        if (hull_pair[e1].second == hull_pair[e2].second &&
                            Marks::discard[e1] != Marks::discard_mark &&
                            Marks::discard[e2] != Marks::discard_mark) {
                            if (suv->contains(e1) && e1 != anchor_edge) {
                                decrease(e1);
                            }
                            if (suv->contains(e2) && e2 != anchor_edge) {
                                decrease(e2);
                                continue;
                            }
                        }
                        if (hull_pair[e1].second == hull_pair[e2].second &&
                            Marks::used_to_suv[e1] == Marks::used_to_suv_mark) {
                            if (suv->contains(e2) && e2 != anchor_edge) {
                                decrease(e2);
                                continue;
                            }
                        }
                        if (hull_pair[e1].second == hull_pair[e2].second &&
                            Marks::used_to_suv[e2] == Marks::used_to_suv_mark) {
                            if (suv->contains(e1) && e1 != anchor_edge) {
                                decrease(e1);
                                continue;
                            }
                        }
                    }
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second &&
                        hull_pair[e2].second > hull_pair[discard_edge].second) {
                        if (suv->contains(e1) && e1 != anchor_edge &&
                            Marks::discard[e2] != Marks::discard_mark) {
                            decrease(e1);
                        }
                        if (suv->contains(e2) &&
                            Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark &&
                            (suv->contains(e1) ||
                             Marks::used_to_suv[e1] == Marks::used_to_suv_mark)) {
                            if (suv->contains(e2) && e2 != anchor_edge) {
                                decrease(e2);
                                continue;
                            }
                        }
                        if (!suv->contains(e2) &&
                            Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark &&
                            Marks::used_to_suv[e2] == Marks::used_to_suv_mark &&
                            suv->contains(e1)) {
                            decrease(e1);
                        }
                    }
                    if (hull_pair[e2].second <= hull_pair[discard_edge].second &&
                        hull_pair[e1].second > hull_pair[discard_edge].second) {
                        if (suv->contains(e2) && e2 != anchor_edge &&
                            Marks::discard[e1] != Marks::discard_mark) {
                            decrease(e2);
                        }
                        if (suv->contains(e1) &&
                            Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark &&
                            (suv->contains(e2) ||
                             Marks::used_to_suv[e2] == Marks::used_to_suv_mark)) {
                            if (suv->contains(e1)) {
                                decrease(e1);
                                continue;
                            }
                        }
                        if (!suv->contains(e1) &&
                            Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark &&
                            Marks::used_to_suv[e1] == Marks::used_to_suv_mark &&
                            suv->contains(e2)) {
                            decrease(e2);
                        }
                    }
                    if (hull_pair[e1].second > hull_pair[discard_edge].second &&
                        hull_pair[e2].second > hull_pair[discard_edge].second &&
                        Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark &&
                        Marks::discard[e1] != Marks::discard_mark &&
                        Marks::discard[e2] != Marks::discard_mark) {
                        if (suv->contains(e1)) {
                            decrease(e1);
                        }
                        if (suv->contains(e2)) {
                            decrease(e2);
                            continue;
                        }
                    }
                    if (hull_pair[e1].second > hull_pair[discard_edge].second &&
                        hull_pair[e2].second > hull_pair[discard_edge].second) {
                        if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark &&
                            suv->contains(e2)) {
                            decrease(e2);
                        }
                        if (Marks::used_to_suv[e2] == Marks::used_to_suv_mark &&
                            suv->contains(e1)) {
                            decrease(e1);
                        }
                    }
                }
                if (hull_pair[e1].first < hull_pair[e2].first &&
                    hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge &&
                    e2 != anchor_edge) {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second) {
                        if (suv->contains(e1) && e1 != anchor_edge) {
                            decrease(e1);
                        }
                    }
                    if (hull_pair[e1].second > hull_pair[discard_edge].second) {
                        if (suv->contains(e1) &&
                            Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark &&
                            e1 != anchor_edge) {
                            decrease(e1);
                        }
                    }
                }
                if (anchor_edge == e1 && hull_pair[e2].first == hull_pair[discard_edge].first) {
                    if (hull_pair[e2].second <= hull_pair[discard_edge].second) {
                        if (suv->contains(e2) && e2 != anchor_edge) {
                            decrease(e2);
                        }
                    }
                    if (hull_pair[e2].second > hull_pair[discard_edge].second &&
                        Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark) {
                        if (suv->contains(e2) && e2 != anchor_edge) {
                            decrease(e2);
                        }
                    }
                }
                if (anchor_edge == e2 && hull_pair[e1].first == hull_pair[discard_edge].first) {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second) {
                        if (suv->contains(e1) && e1 != anchor_edge) {
                            decrease(e1);
                        }
                    }
                    if (hull_pair[e1].second > hull_pair[discard_edge].second &&
                        Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark) {
                        if (suv->contains(e1) && e1 != anchor_edge) {
                            decrease(e1);
                        }
                    }
                }
            }
        }
    }
    Marks::processed[discard_edge] = Marks::processed_mark;
}
// Resolve coupled components at the same level with one frontier.
inline void find_linked_followers(const GasGraph &graph, int anchor, int k,
                                  const std::vector<int> &trees,
                                  const std::map<int, std::vector<RouteEdge>> &seeds,
                                  const std::vector<int> &containing,
                                  const std::vector<std::pair<int, int>> &hull,
                                  std::unordered_map<int, std::vector<int>> &result) {
    std::priority_queue<RouteEdge> pending;
    std::unordered_map<int, int> support;
    std::vector<int> candidates;
    auto discover = [&](int edge) {
        if (support.emplace(edge, -1).second)
            pending.push({edge, hull[edge].second});
    };
    for (int tree : trees) {
        result.try_emplace(tree);
        for (const RouteEdge &seed : seeds.at(tree))
            discover(seed.id);
    }
    auto survives = [&](int edge) {
        if (edge == anchor || graph.trussness[edge] > k)
            return true;
        auto it = support.find(edge);
        return it != support.end() && it->second >= 0;
    };
    const int required = k - 1;
    while (!pending.empty()) {
        const int edge = pending.top().id, layer = pending.top().layer;
        pending.pop();
        auto possible = [&](int other) {
            return (graph.trussness[other] == k && hull[other].second >= layer) || survives(other);
        };
        int upper = 0;
        for (const auto &tri : graph.triangles(edge))
            upper += possible(tri.first_edge) && possible(tri.second_edge);
        if (upper < required)
            continue;
        support.at(edge) = upper;
        candidates.push_back(edge);
        for (const auto &tri : graph.triangles(edge)) {
            const int a = tri.first_edge, b = tri.second_edge;
            if (!possible(a) || !possible(b))
                continue;
            if (graph.trussness[a] == k && hull[a].second > layer)
                discover(a);
            if (graph.trussness[b] == k && hull[b].second > layer)
                discover(b);
        }
    }
    std::vector<int> remove;
    for (int edge : candidates) {
        int actual = 0;
        for (const auto &tri : graph.triangles(edge))
            actual += survives(tri.first_edge) && survives(tri.second_edge);
        support.at(edge) = actual;
        if (actual < required)
            remove.push_back(edge);
    }
    auto lose_triangle = [&](int other) {
        if (other != anchor && graph.trussness[other] == k && --support.at(other) == required - 1)
            remove.push_back(other);
    };
    while (!remove.empty()) {
        const int edge = remove.back();
        remove.pop_back();
        support.at(edge) = -1;
        for (const auto &tri : graph.triangles(edge)) {
            const int a = tri.first_edge, b = tri.second_edge;
            if (!survives(a) || !survives(b))
                continue;
            lose_triangle(a);
            lose_triangle(b);
        }
    }
    for (int edge : candidates)
        if (survives(edge))
            result.at(containing[edge]).push_back(edge);
}
// Seed the upward routes in the input edge order, then peel unsupported edges.
template <class ReusableNodes>
inline std::unordered_map<int, vector<int>>
indexed_route_followers(GasGraph &G, int anchor_edge, const vector<int> &group_of,
                        vector<pair<int, int>> &hull_pair, const ReusableNodes &reusable_node,
                        GasFollowerScratch &scratch, std::vector<int> &linked_trees) {
    TriangleSet Tri;
    std::unordered_map<int, vector<int>> res;
    std::map<int, std::vector<RouteEdge>> seeds_by_tree;
    std::map<int, std::vector<int>> linked_by_level;
    std::unordered_set<int> linked_nodes;
    auto seed = [&](int tree_id, int edge) {
        Marks::ifexist[edge] = Marks::ifexist_mark;
        seeds_by_tree[tree_id].push_back({edge, hull_pair[edge].second});
    };
    const auto [anchor_k, anchor_layer] = hull_pair[anchor_edge];
    auto triangles = G.triangles(anchor_edge);
    const auto by_first_edge = [](const GraphTriangle &a, const GraphTriangle &b) {
        return a.first_edge < b.first_edge;
    };
    if (triangles.begin() != triangles.end() &&
        !std::is_sorted(triangles.begin(), triangles.end(), by_first_edge)) {
        auto &ordered = scratch.ordered_triangles;
        ordered.assign(triangles.begin(), triangles.end());
        std::sort(ordered.begin(), ordered.end(), by_first_edge);
        triangles = {ordered.data(), ordered.data() + ordered.size()};
    }
    for (const auto &triangle : triangles) {
        int first = triangle.first_edge;
        int second = triangle.second_edge;
        if (hull_pair[first].first > hull_pair[second].first)
            std::swap(first, second);
        const auto [k1, l1] = hull_pair[first];
        const auto [k2, l2] = hull_pair[second];
        if (k1 == anchor_k && k2 == anchor_k) {
            if (l1 > anchor_layer && l2 > anchor_layer) {
                seed(group_of[anchor_edge], first);
                seed(group_of[anchor_edge], second);
            }
        } else if (k1 == anchor_k && k1 < k2) {
            if (l1 > anchor_layer)
                seed(group_of[anchor_edge], first);
        } else if (anchor_k < k1) {
            if (k1 == k2 && k2 != anchored_level) {
                seed(group_of[first], first);
                seed(group_of[second], second);
                if (group_of[first] != group_of[second]) {
                    for (int tree : {group_of[first], group_of[second]})
                        if (linked_nodes.insert(tree).second)
                            linked_by_level[k1].push_back(tree);
                }
            } else if (k1 < k2) {
                seed(group_of[first], first);
            }
        }
    }
    FollowerSurvivors suv(scratch.membership);
    auto &pending = scratch.pending;
    for (const auto &[k, trees] : linked_by_level)
        find_linked_followers(G, anchor_edge, k, trees, seeds_by_tree, group_of, hull_pair, res);
    linked_trees.assign(linked_nodes.begin(), linked_nodes.end());
    for (const auto &[treeid, seeds] : seeds_by_tree) {
        if (reusable_node.count(treeid) || linked_nodes.count(treeid))
            continue;
        for (const RouteEdge &edge : seeds)
            pending.push(edge);
        Marks::visited[anchor_edge] = Marks::visited_mark;
        suv.insert(anchor_edge);
        int K;
        K = G.trussness[pending.top().id];
        while (!pending.empty()) {
            int e = pending.top().id;
            pending.pop();
            int sup = get_support_upper_bound(G, e, hull_pair, suv);
            if (sup >= K - 1) {
                if (Marks::visited[e] != Marks::visited_mark) {
                    suv.insert(e);
                    Marks::s[e] = sup;
                    for (const auto &triangle : G.triangles(e)) {
                        {
                            int e_1 = triangle.first_edge;
                            int e_2 = triangle.second_edge;
                            if (hull_pair[e_1].first > hull_pair[e_2].first) {
                                int temp = e_1;
                                e_1 = e_2;
                                e_2 = temp;
                            }
                            RouteEdge e1, e2;
                            e1.id = e_1;
                            e1.layer = hull_pair[e_1].second;
                            e2.id = e_2;
                            e2.layer = hull_pair[e_2].second;
                            if (hull_pair[e_1].first == hull_pair[e_2].first &&
                                hull_pair[e_1].first == hull_pair[e].first) {
                                if (hull_pair[e_1].second > hull_pair[e].second &&
                                    hull_pair[e_2].second > hull_pair[e].second) {
                                    if (Marks::visited[e_1] != Marks::visited_mark &&
                                        Marks::ifexist[e_1] != Marks::ifexist_mark) {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        pending.push(e1);
                                    }
                                    if (Marks::visited[e_2] != Marks::visited_mark &&
                                        Marks::ifexist[e_2] != Marks::ifexist_mark) {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        pending.push(e2);
                                    }
                                }
                                if (hull_pair[e_1].second == hull_pair[e].second &&
                                    hull_pair[e_2].second > hull_pair[e].second &&
                                    Marks::discard[e_1] != Marks::discard_mark) {
                                    if (Marks::visited[e_2] != Marks::visited_mark &&
                                        Marks::ifexist[e_2] != Marks::ifexist_mark) {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        pending.push(e2);
                                    }
                                    if (Marks::visited[e_1] != Marks::visited_mark &&
                                        Marks::ifexist[e_1] != Marks::ifexist_mark) {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        pending.push(e1);
                                    }
                                }
                                if (hull_pair[e_2].second == hull_pair[e].second &&
                                    hull_pair[e_1].second > hull_pair[e].second &&
                                    Marks::discard[e_2] != Marks::discard_mark) {
                                    if (Marks::visited[e_1] != Marks::visited_mark &&
                                        Marks::ifexist[e_1] != Marks::ifexist_mark) {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        pending.push(e1);
                                    }
                                    if (Marks::visited[e_2] != Marks::visited_mark &&
                                        Marks::ifexist[e_2] != Marks::ifexist_mark) {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        pending.push(e2);
                                    }
                                }
                                if (hull_pair[e_2].second == hull_pair[e].second &&
                                    hull_pair[e_1].second == hull_pair[e].second &&
                                    Marks::discard[e_1] != Marks::discard_mark) {
                                    if (Marks::visited[e_1] != Marks::visited_mark &&
                                        Marks::ifexist[e_1] != Marks::ifexist_mark) {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        pending.push(e1);
                                    }
                                    if (Marks::visited[e_2] != Marks::visited_mark &&
                                        Marks::ifexist[e_2] != Marks::ifexist_mark) {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        pending.push(e2);
                                    }
                                }
                            }
                            if (hull_pair[e].first == hull_pair[e_1].first &&
                                hull_pair[e].first < hull_pair[e_2].first) {
                                if (hull_pair[e].second < hull_pair[e_1].second) {
                                    if (Marks::visited[e_1] != Marks::visited_mark &&
                                        Marks::ifexist[e_1] != Marks::ifexist_mark) {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        pending.push(e1);
                                    }
                                }
                                if (hull_pair[e].second == hull_pair[e_1].second) {
                                    if (Marks::visited[e_1] != Marks::visited_mark &&
                                        Marks::ifexist[e_1] != Marks::ifexist_mark) {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        pending.push(e1);
                                    }
                                }
                            }
                        }
                    }
                    Marks::visited[e] = Marks::visited_mark;
                }
            } else {
                Marks::discard[e] = Marks::discard_mark;
                Marks::s[e] = -1;
                shrink(G, e, &suv, Marks::s.data(), hull_pair, K, anchor_edge, &Tri);
                Tri.clear();
                Marks::advance(Marks::processed, Marks::processed_mark);
                Marks::advance(Marks::used_to_suv, Marks::used_to_suv_mark);
            }
        }
        for (auto it = suv.begin(); it != suv.end(); it++) {
            if ((*it) != anchor_edge)
                res[treeid].push_back(*it);
        }
        suv.clear();
        Marks::advance(Marks::discard, Marks::discard_mark);
        Marks::advance(Marks::visited, Marks::visited_mark);
    }
    Marks::advance(Marks::ifexist, Marks::ifexist_mark);
    return res;
}

} // namespace gas
