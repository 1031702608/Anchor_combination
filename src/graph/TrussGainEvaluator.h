#pragma once

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

#include "graph/Graph.h"

namespace jas {
struct GainEvaluation {
    long long total_gain = 0;
    std::vector<int> trussness_after;
};

inline std::vector<int> normalize_anchor_set(const Graph &graph, std::vector<int> anchors) {
    std::sort(anchors.begin(), anchors.end());
    anchors.erase(std::unique(anchors.begin(), anchors.end()), anchors.end());
    for (int eid : anchors) {
        if (eid < 0 || eid >= graph.m) {
            throw std::out_of_range("anchor edge id is outside the graph");
        }
    }
    return anchors;
}

// Anchors never leave the graph during peeling. Only ordinary edges contribute to TG.
class ExactTrussSimulator {
  public:
    explicit ExactTrussSimulator(const Graph &graph) : graph_(graph) {}

    GainEvaluation evaluate(const std::vector<int> &raw_anchors) const {
        const std::vector<int> anchors = normalize_anchor_set(graph_, raw_anchors);
        std::vector<char> anchored(graph_.m, 0);
        for (int edge : anchors)
            anchored[edge] = 1;

        std::vector<int> support = graph_.sup;
        std::vector<int> trussness_after(graph_.m, 0);
        std::vector<char> removed(graph_.m, 0);

        std::vector<std::vector<int>> bins(graph_.maxsup + 1);
        for (int edge = 0; edge < graph_.m; ++edge) {
            if (!anchored[edge]) {
                bins[support[edge]].push_back(edge);
            }
        }

        for (int level = 0; level <= graph_.maxsup; ++level) {
            for (std::size_t position = 0; position < bins[level].size(); ++position) {
                const int edge = bins[level][position];
                if (removed[edge] || anchored[edge] || support[edge] > level) {
                    continue;
                }
                trussness_after[edge] = level + 2;
                removed[edge] = 1;

                for (const auto &sides : graph_.triangles(edge)) {
                    const int first = sides.first_edge;
                    const int second = sides.second_edge;
                    if (removed[first] || removed[second])
                        continue;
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
        GainEvaluation result;
        for (int edge = 0; edge < graph_.m; ++edge) {
            if (anchored[edge])
                continue;
            const int delta = trussness_after[edge] - graph_.trussness[edge];
            if (delta > 0) {
                result.total_gain += delta;
            }
        }
        result.trussness_after = std::move(trussness_after);
        return result;
    }

  private:
    const Graph &graph_;
};
} // namespace jas
