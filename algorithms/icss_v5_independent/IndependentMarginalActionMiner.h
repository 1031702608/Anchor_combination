#pragma once

// Independent one-edge marginal discovery for ICSS.
//
// This file intentionally does not call PGAS_right and does not consume a
// PGAS anchor set or cache.  It performs one structural scan on either the
// original graph (empty incumbent) or the exact state induced by ICSS's own
// incumbent.  The lower-level triangle-path routine is used only as a
// generic follower enumerator; selection, ranking, and all acceptance
// decisions remain in the independent pipeline.

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <queue>
#include <stdexcept>
#include <unordered_set>
#include <utility>
#include <vector>

#include "AdaptiveActionSelector.h"
#include "Graph.h"
#include "algorithms.h"

namespace atr {

struct IndependentMarginalMinerOptions {
    int threads = 8;
    std::size_t candidate_capacity = 512;
    std::size_t follower_sample_capacity = 64;
    int source_group = 3;
};

struct IndependentMarginalMinerResult {
    std::vector<AdaptiveAnchorAction> actions;
    int greedy_winner = -1;
    int greedy_winner_marginal = 0;
    std::size_t scanned_component_edge_tasks = 0;
    std::size_t positive_candidate_count = 0;
    long long elapsed_microseconds = 0;
};

namespace independent_marginal_detail {

inline std::uint64_t deterministic_mix(std::uint64_t value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

inline std::vector<int> bottom_hash_sample(
    const std::unordered_map<int, std::vector<int>>& partitions,
    std::size_t capacity) {
    if (capacity == 0) return {};

    std::priority_queue<std::pair<std::uint64_t, int>> sample;
    for (const auto& partition : partitions) {
        for (int follower : partition.second) {
            const std::pair<std::uint64_t, int> item{
                deterministic_mix(
                    static_cast<std::uint32_t>(follower)),
                follower};
            if (sample.size() < capacity) {
                sample.push(item);
            } else if (item < sample.top()) {
                sample.pop();
                sample.push(item);
            }
        }
    }

    std::vector<int> result;
    result.reserve(sample.size());
    while (!sample.empty()) {
        result.push_back(sample.top().second);
        sample.pop();
    }
    std::sort(result.begin(), result.end());
    result.erase(
        std::unique(result.begin(), result.end()),
        result.end());
    return result;
}

inline void condition_graph(
    Graph* graph,
    const std::vector<int>& anchors) {
    if (graph == nullptr || anchors.empty()) return;

    std::vector<char> anchor_mask(graph->m, 0);
    for (int edge : anchors) {
        if (edge < 0 || edge >= graph->m) {
            throw std::out_of_range(
                "independent marginal incumbent edge is outside graph");
        }
        anchor_mask[edge] = 1;
    }

    // This is the exact anchored state produced by the graph's ordinary
    // peeling routine.  It is conditioned on ICSS's own incumbent only; no
    // baseline or externally supplied anchor set enters this function.
    const std::vector<int> conditioned_trussness =
        graph->computetruss(anchors);

    int conditioned_max = 2;
    for (int edge = 0; edge < graph->m; ++edge) {
        if (!anchor_mask[edge]) {
            conditioned_max = std::max(
                conditioned_max,
                conditioned_trussness[edge]);
        }
    }

    graph->Truss_Table.assign(
        std::max<std::size_t>(
            graph->Truss_Table.size(),
            static_cast<std::size_t>(conditioned_max + 3)),
        {});
    for (int edge = 0; edge < graph->m; ++edge) {
        if (anchor_mask[edge]) {
            graph->trussness[edge] = INF;
            graph->sup[edge] = INF;
        } else {
            graph->trussness[edge] = conditioned_trussness[edge];
            const int truss = graph->trussness[edge];
            if (truss >= 0 &&
                static_cast<std::size_t>(truss) <
                    graph->Truss_Table.size()) {
                graph->Truss_Table[truss].push_back(edge);
            }
        }
    }
    graph->maxTrussness = conditioned_max;
}

}  // namespace independent_marginal_detail

class IndependentMarginalActionMiner {
public:
    explicit IndependentMarginalActionMiner(
        IndependentMarginalMinerOptions options = {})
        : options_(options) {}

    IndependentMarginalMinerResult mine(
        const Graph& original,
        const std::vector<int>& incumbent) const {
        IndependentMarginalMinerResult result;
        if (options_.candidate_capacity == 0) {
            return result;
        }
        if (options_.threads <= 0) {
            throw std::invalid_argument(
                "independent marginal miner thread count must be positive");
        }

        const auto start = std::chrono::steady_clock::now();
        Graph conditioned = original;

        std::vector<int> normalized_incumbent = incumbent;
        std::sort(
            normalized_incumbent.begin(),
            normalized_incumbent.end());
        normalized_incumbent.erase(
            std::unique(
                normalized_incumbent.begin(),
                normalized_incumbent.end()),
            normalized_incumbent.end());
        for (int edge : normalized_incumbent) {
            if (edge < 0 || edge >= conditioned.m) {
                throw std::out_of_range(
                    "independent marginal incumbent edge is outside graph");
            }
        }
        independent_marginal_detail::condition_graph(
            &conditioned,
            normalized_incumbent);

        // The legacy helper uses thread-local mark buffers.  Initialize the
        // caller thread for the graph-wide structural preprocessing; worker
        // threads initialize their own buffers immediately before scanning.
        Marks::init(conditioned.m + 10);
        int max_layer = 0;
        std::vector<std::pair<int, int>> hull_pair =
            get_hull_pair(conditioned, &max_layer);
        for (int edge : normalized_incumbent) {
            hull_pair[edge].first = INF;
            hull_pair[edge].second = INF;
        }
        std::unordered_map<int, component> components =
            find_component(conditioned);

        struct Task {
            int edge = -1;
            int component_id = -1;
        };
        std::vector<Task> tasks;
        for (auto& entry : components) {
            component& current = entry.second;
            for (int edge : current.edge2) {
                if (edge < 0 || edge >= conditioned.m) continue;
                if (conditioned.trussness[edge] == 2) continue;
                if (!normalized_incumbent.empty() &&
                    std::binary_search(
                        normalized_incumbent.begin(),
                        normalized_incumbent.end(),
                        edge)) {
                    continue;
                }
                // Keep one task per (component, edge), just as the
                // structural decomposition defines it.  An edge can occur
                // in multiple hull components; all of those partitions are
                // needed to recover its total marginal follower count.
                tasks.push_back({edge, entry.first});
            }
        }
        result.scanned_component_edge_tasks = tasks.size();

        // Store the partitioned follower sets only once per candidate.  This
        // mirrors the decomposition's component partition and lets us rank
        // candidates globally without invoking any greedy selection loop.
        std::vector<
            std::unordered_map<int, std::vector<int>>>
            collected_followers(conditioned.m);

#pragma omp parallel num_threads(options_.threads)
        {
            Marks::init(conditioned.m + 10);
#pragma omp for schedule(dynamic)
            for (std::size_t index = 0;
                 index < tasks.size();
                 ++index) {
                const Task& task = tasks[index];
                int edge = task.edge;
                auto component_it = components.find(
                    task.component_id);
                if (component_it == components.end()) continue;

                std::unordered_map<int, std::vector<int>> followers =
                    Get_Followers_With_Triangle_Path_para(
                        conditioned,
                        edge,
                        hull_pair,
                        max_layer,
                        component_it->second);
                if (followers.empty()) continue;

                // Distinct component IDs are independent buckets, but
                // multiple tasks may target the same edge.  Keep the merge
                // in a short critical section because std::unordered_map
                // itself is not concurrently writable.
#pragma omp critical(independent_marginal_merge)
                {
                    auto& destination =
                        collected_followers[edge];
                    for (auto& partition : followers) {
                        auto found = destination.find(
                            partition.first);
                        if (found == destination.end()) {
                            destination.emplace(
                                partition.first,
                                std::move(partition.second));
                        } else {
                            found->second.insert(
                                found->second.end(),
                                partition.second.begin(),
                                partition.second.end());
                        }
                    }
                }
            }
        }

        std::priority_queue<
            std::pair<int, int>,
            std::vector<std::pair<int, int>>,
            std::greater<std::pair<int, int>>>
            top;
        for (int edge = 0; edge < conditioned.m; ++edge) {
            int marginal = 0;
            for (const auto& partition :
                 collected_followers[edge]) {
                marginal += static_cast<int>(
                    partition.second.size());
            }
            if (marginal <= 0) continue;
            ++result.positive_candidate_count;
            const std::pair<int, int> candidate{
                marginal, -edge};
            if (top.size() < options_.candidate_capacity) {
                top.push(candidate);
            } else if (candidate > top.top()) {
                top.pop();
                top.push(candidate);
            }
        }

        std::vector<std::pair<int, int>> ranked;
        ranked.reserve(top.size());
        while (!top.empty()) {
            ranked.push_back(top.top());
            top.pop();
        }
        std::sort(
            ranked.begin(),
            ranked.end(),
            [](const auto& lhs, const auto& rhs) {
                if (lhs.first != rhs.first) {
                    return lhs.first > rhs.first;
                }
                return lhs.second > rhs.second;
            });

        if (!ranked.empty()) {
            result.greedy_winner = -ranked.front().second;
            result.greedy_winner_marginal =
                ranked.front().first;
        }
        result.actions.reserve(ranked.size());
        for (const auto& candidate : ranked) {
            const int edge = -candidate.second;
            AdaptiveAnchorAction action;
            action.anchors.push_back(edge);
            action.local_followers =
                independent_marginal_detail::bottom_hash_sample(
                    collected_followers[edge],
                    options_.follower_sample_capacity);
            action.source_group = options_.source_group;
            action.component_id = -1;
            action.core_trussness =
                edge >= 0 && edge < conditioned.m
                    ? conditioned.trussness[edge]
                    : 0;
            action.fast_first_level_gain = candidate.first;
            action.local_gain = candidate.first;
            action.gain_per_anchor =
                static_cast<double>(candidate.first);
            result.actions.push_back(std::move(action));
        }

        result.elapsed_microseconds =
            std::chrono::duration_cast<
                std::chrono::microseconds>(
                std::chrono::steady_clock::now() - start)
                .count();
        return result;
    }

private:
    IndependentMarginalMinerOptions options_;
};

}  // namespace atr

