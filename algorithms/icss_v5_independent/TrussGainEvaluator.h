#pragma once

// Exact objective evaluator for the Anchor Trussness Reinforcement (ATR)
// problem.  This module deliberately uses Graph::computetruss(), i.e. the
// same anchored peeling semantics as the paper code, so proxy scores never
// become the reported experimental result.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <queue>
#include <stdexcept>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Graph.h"

namespace atr {

// Exact result for one anchor set.
//
// total_gain:
//   Sum_{e in E \ anchors} (t_anchors(e) - t(e)); this is Definition 4
//   in Hongbo_Truss.pdf.
// promoted_edges:
//   Number of non-anchor edges with a positive trussness increment.
// trussness_after:
//   Optional per-edge anchored trussness, indexed by the original edge id.
struct GainEvaluation {
    long long total_gain = 0;
    int promoted_edges = 0;
    int max_edge_gain = 0;
    long long elapsed_microseconds = 0;
    std::vector<int> trussness_after;
};

// Reusable, read-only exact ATR simulator for repeated portfolio tests.
//
// triangle_sides_[e] stores the other two edge IDs of every triangle
// containing edge e. Building this incidence table once avoids copying the
// graph's hash-neighbor sets in every evaluation. Every evaluation then owns
// only flat support/alive/bin arrays, so independent calls are thread-safe.
class ExactTrussSimulator {
public:
    explicit ExactTrussSimulator(const Graph& graph)
        : graph_(graph), triangle_sides_(graph.m) {
        build_triangle_incidence();
    }

    GainEvaluation evaluate(
        const std::vector<int>& raw_anchors,
        bool keep_trussness = false) const {
        const std::vector<int> anchors =
            normalize_anchors(raw_anchors);
        std::vector<char> anchored(graph_.m, 0);
        for (int edge : anchors) anchored[edge] = 1;

        const auto start = std::chrono::steady_clock::now();
        std::vector<int> support = graph_.sup;
        std::vector<int> trussness_after(graph_.m, 0);
        std::vector<char> removed(graph_.m, 0);

        // bins[s] contains non-anchor edges whose current support became s.
        // Stale entries are harmless and filtered by removed/support checks.
        std::vector<std::vector<int>> bins(graph_.maxsup + 1);
        for (int edge = 0; edge < graph_.m; ++edge) {
            if (!anchored[edge]) {
                bins[support[edge]].push_back(edge);
            }
        }

        for (int level = 0; level <= graph_.maxsup; ++level) {
            for (std::size_t position = 0;
                 position < bins[level].size(); ++position) {
                const int edge = bins[level][position];
                if (removed[edge] || anchored[edge] ||
                    support[edge] > level) {
                    continue;
                }
                trussness_after[edge] = level + 2;
                removed[edge] = 1;

                for (const auto& sides : triangle_sides_[edge]) {
                    const int first = sides.first;
                    const int second = sides.second;
                    if (removed[first] || removed[second]) continue;
                    if (support[first] > level) {
                        --support[first];
                        if (!anchored[first]) {
                            bins[support[first]].push_back(first);
                        }
                    }
                    if (support[second] > level) {
                        --support[second];
                        if (!anchored[second]) {
                            bins[support[second]].push_back(second);
                        }
                    }
                }
            }
        }
        const auto finish = std::chrono::steady_clock::now();

        GainEvaluation result;
        result.elapsed_microseconds =
            std::chrono::duration_cast<std::chrono::microseconds>(
                finish - start).count();
        for (int edge = 0; edge < graph_.m; ++edge) {
            if (anchored[edge]) continue;
            const int delta =
                trussness_after[edge] - graph_.trussness[edge];
            if (delta > 0) {
                result.total_gain += delta;
                ++result.promoted_edges;
                result.max_edge_gain =
                    std::max(result.max_edge_gain, delta);
            }
        }
        if (keep_trussness) {
            result.trussness_after = std::move(trussness_after);
        }
        return result;
    }

private:
    const Graph& graph_;

    // edge ID -> pairs of the other two edge IDs in incident triangles.
    std::vector<std::vector<std::pair<int, int>>> triangle_sides_;

    std::vector<int> normalize_anchors(
        std::vector<int> anchors) const {
        std::sort(anchors.begin(), anchors.end());
        anchors.erase(
            std::unique(anchors.begin(), anchors.end()), anchors.end());
        for (int edge : anchors) {
            if (edge < 0 || edge >= graph_.m) {
                throw std::out_of_range(
                    "anchor edge id is outside the graph");
            }
        }
        return anchors;
    }

    void build_triangle_incidence() {
        for (int edge = 0; edge < graph_.m; ++edge) {
            const int first_vertex = graph_.edge2[edge].first;
            const int second_vertex = graph_.edge2[edge].second;
            const auto common = graph_.common_neighbor.find(
                {first_vertex, second_vertex});
            if (common == graph_.common_neighbor.end()) continue;
            auto& incidence = triangle_sides_[edge];
            incidence.reserve(common->second.size());
            for (int third_vertex : common->second) {
                const int first_side = graph_.edge.at(
                    {first_vertex, third_vertex});
                const int second_side = graph_.edge.at(
                    {second_vertex, third_vertex});
                incidence.push_back({first_side, second_side});
            }
        }
    }
};

inline std::vector<int> normalize_anchor_set(const Graph& graph,
                                             std::vector<int> anchors) {
    std::sort(anchors.begin(), anchors.end());
    anchors.erase(std::unique(anchors.begin(), anchors.end()), anchors.end());
    for (int eid : anchors) {
        if (eid < 0 || eid >= graph.m) {
            throw std::out_of_range("anchor edge id is outside the graph");
        }
    }
    return anchors;
}

inline GainEvaluation evaluate_exact(Graph& graph,
                                     const std::vector<int>& raw_anchors,
                                     bool keep_trussness = false) {
    const std::vector<int> anchors = normalize_anchor_set(graph, raw_anchors);
    const std::unordered_set<int> anchor_set(anchors.begin(), anchors.end());

    const auto start = std::chrono::steady_clock::now();
    std::vector<int> after = graph.computetruss(anchors);
    const auto finish = std::chrono::steady_clock::now();

    GainEvaluation result;
    result.elapsed_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(finish - start).count();
    for (int eid = 0; eid < graph.m; ++eid) {
        if (anchor_set.find(eid) != anchor_set.end()) {
            continue;
        }
        const int delta = after[eid] - graph.trussness[eid];
        if (delta > 0) {
            result.total_gain += delta;
            ++result.promoted_edges;
            result.max_edge_gain = std::max(result.max_edge_gain, delta);
        }
    }
    if (keep_trussness) {
        result.trussness_after = std::move(after);
    }
    return result;
}

// Measures the exact loss caused by removing each selected anchor.
// Returned values use the same order as `anchors`.
inline std::vector<long long> exact_removal_losses(
    Graph& graph,
    const std::vector<int>& anchors,
    long long full_gain) {
    std::vector<long long> losses(anchors.size(), 0);
    std::vector<int> trial;
    trial.reserve(anchors.size());
    for (std::size_t removed = 0; removed < anchors.size(); ++removed) {
        trial.clear();
        for (std::size_t i = 0; i < anchors.size(); ++i) {
            if (i != removed) {
                trial.push_back(anchors[i]);
            }
        }
        const GainEvaluation without = evaluate_exact(graph, trial);
        losses[removed] = full_gain - without.total_gain;
    }
    return losses;
}

}  // namespace atr
