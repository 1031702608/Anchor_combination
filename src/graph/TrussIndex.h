#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

struct PairHash {
    template <class T1, class T2> std::size_t operator()(const std::pair<T1, T2> &p) const {
        const std::size_t prime1 = 2654435761u;
        const std::size_t prime2 = 2246822519u;
        std::size_t h1 = std::hash<T1>{}(p.first);
        std::size_t h2 = std::hash<T2>{}(p.second);
        return h1 * prime1 ^ h2 * prime2;
    }
};

struct PairEqual {
    template <class T1, class T2>
    bool operator()(const std::pair<T1, T2> &lhs, const std::pair<T1, T2> &rhs) const {
        return lhs.first == rhs.first && lhs.second == rhs.second;
    }
};

namespace jas::truss {
using std::size_t;
using std::vector;

struct GraphTriangle {
    int vertex;
    int first_edge;
    int second_edge;
};

struct GraphTriangleRange {
    const GraphTriangle *first;
    const GraphTriangle *last;

    const GraphTriangle *begin() const { return first; }

    const GraphTriangle *end() const { return last; }
};

// Constant-time removal and insertion preserve the peeling order inside a support bucket.
class SupportBuckets {
    vector<int> head_, tail_, previous_, next_;

  public:
    SupportBuckets(int edges, int max_support)
        : head_(std::size_t(max_support) + 1, -1), tail_(head_.size(), -1), previous_(edges),
          next_(edges) {}

    int first(int level) const { return head_[level]; }

    void append(int edge, int level) {
        previous_[edge] = tail_[level];
        next_[edge] = -1;
        if (tail_[level] < 0)
            head_[level] = edge;
        else
            next_[tail_[level]] = edge;
        tail_[level] = edge;
    }

    void erase(int edge, int level) {
        if (previous_[edge] < 0)
            head_[level] = next_[edge];
        else
            next_[previous_[edge]] = next_[edge];
        if (next_[edge] < 0)
            tail_[level] = previous_[edge];
        else
            previous_[next_[edge]] = previous_[edge];
    }
};

class IndexedGraph {
  public:
    int n = 0, m = 0, maxsup = 0, vertex_number = 0;
    vector<int> sup, trussness;
    vector<vector<int>> levels;
    vector<std::pair<int, int>> edge2;
    vector<std::unordered_set<int>> neighbor_hash;
    std::unordered_map<std::pair<int, int>, int, PairHash, PairEqual> edge;

    GraphTriangleRange triangles(int eid) const {
        const size_t first = triangle_offsets[eid], last = triangle_offsets[eid + 1];
        if (first == last)
            return {nullptr, nullptr};
        return {triangle_entries.data() + first, triangle_entries.data() + last};
    }

  protected:
    // Build the triangle index once, then peel to obtain the original trussness.
    void prepare_indexed_truss() {
        vector<size_t> offsets(static_cast<size_t>(n) + 2, 0);
        for (int v = 0; v <= n; ++v)
            offsets[v + 1] = offsets[v] + neighbor_hash[v].size();
        {
            vector<NeighborEdge> adjacency(offsets.back());
            const auto &by_endpoint = std::as_const(edge);
            for (int v = 0; v <= n; ++v) {
                size_t pos = offsets[v];

                for (int w : std::as_const(neighbor_hash)[v])
                    adjacency[pos++] = {w, by_endpoint.at({v, w})};
            }
            release_build_indexes();
            index_triangles(offsets, adjacency);
        }
        peel_indexed_triangles(offsets);
    }

  private:
    vector<size_t> triangle_offsets;
    vector<GraphTriangle> triangle_entries;

    void release_build_indexes() {
        decltype(neighbor_hash){}.swap(neighbor_hash);
        decltype(edge){}.swap(edge);
    }

    struct NeighborEdge {
        int vertex;
        int eid;
    };

    void index_triangles(const vector<size_t> &offsets, const vector<NeighborEdge> &adjacency) {
        // Count before filling so that triangle lists occupy one contiguous array.
        auto visit = [&](bool fill) {
            {
                vector<int> edge_from_pivot(offsets.size() - 1, -1);
                for (int pivot = 0; pivot <= n; ++pivot) {
                    const size_t begin = offsets[pivot], end = offsets[pivot + 1];
                    for (size_t i = begin; i < end; ++i)
                        edge_from_pivot[adjacency[i].vertex] = adjacency[i].eid;

                    for (size_t i = begin; i < end; ++i) {
                        const auto [small, eid] = adjacency[i];
                        const size_t small_begin = offsets[small], small_end = offsets[small + 1];
                        const size_t degree = end - begin, small_degree = small_end - small_begin;
                        const bool pivot_is_first = edge2[eid].first == pivot;
                        if (degree < small_degree || (degree == small_degree && !pivot_is_first))
                            continue;

                        size_t pos = fill ? triangle_offsets[eid] : 0;
                        for (size_t j = small_begin; j < small_end; ++j) {
                            const auto [w, small_edge] = adjacency[j];
                            const int large_edge = edge_from_pivot[w];
                            if (large_edge < 0)
                                continue;
                            if (fill) {
                                triangle_entries[pos] =
                                    pivot_is_first ? GraphTriangle{w, large_edge, small_edge}
                                                   : GraphTriangle{w, small_edge, large_edge};
                            }
                            ++pos;
                        }
                        if (!fill)
                            sup[eid] = static_cast<int>(pos);
                    }

                    for (size_t i = begin; i < end; ++i)
                        edge_from_pivot[adjacency[i].vertex] = -1;
                }
            }
        };
        visit(false);
        triangle_offsets.resize(static_cast<size_t>(m) + 1);
        triangle_offsets[0] = 0;
        maxsup = 0;
        for (int eid = 0; eid < m; ++eid) {
            triangle_offsets[eid + 1] = triangle_offsets[eid] + static_cast<size_t>(sup[eid]);
            maxsup = std::max(maxsup, sup[eid]);
        }
        triangle_entries.resize(triangle_offsets.back());
        visit(true);
    }

    void peel_indexed_triangles(const vector<size_t> &offsets) {
        vector<int> support = sup;
        SupportBuckets buckets(m, maxsup);
        trussness.assign(m, 0);
        levels.assign(maxsup + 3, {});

        for (int eid = 0; eid < m; ++eid)
            buckets.append(eid, support[eid]);

        for (int level = 0; level <= maxsup; ++level) {
            auto decrease = [&](int eid) {
                if (support[eid] <= level)
                    return;
                buckets.erase(eid, support[eid]);
                --support[eid];
                buckets.append(eid, support[eid]);
            };
            while (buckets.first(level) >= 0) {
                const int eid = buckets.first(level);
                buckets.erase(eid, level);
                trussness[eid] = level + 2;
                levels[level + 2].push_back(eid);

                const auto [x, y] = edge2[eid];
                const bool first_is_larger =
                    offsets[x + 1] - offsets[x] >= offsets[y + 1] - offsets[y];
                for (const auto &triangle : triangles(eid)) {
                    const int first = triangle.first_edge, second = triangle.second_edge;
                    if (trussness[first] || trussness[second])
                        continue;

                    decrease(first_is_larger ? first : second);
                    decrease(first_is_larger ? second : first);
                }
            }
        }
    }
};
} // namespace jas::truss
