#pragma once

// Independent, from-scratch construction of a complete ATR anchor set.
//
// UCAP's exchange optimizer assumes that a full-budget incumbent already
// exists.  Historically that incumbent was the PGAS anchor set, which made
// the complete pipeline a post-processing method.  This module removes that
// dependency.  It receives only structural actions discovered on the
// original graph and constructs several full-budget anchor sets from the
// empty set.
//
// An action may contain any number of jointly required anchors.  Four
// deterministic growth policies balance structural revenue, anchor cost,
// follower overlap, component diversity, and source diversity.  Every path
// records all naturally occurring action-union cardinalities; no pair/triple
// cases or fixed destroy-size grid are used.  Missing budget is filled from
// independently scored singleton candidates.  Surrogate scores only schedule
// work: all returned quality fields come from full-graph exact ATR
// decomposition.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <queue>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "AdaptiveActionSelector.h"
#include "TrussGainEvaluator.h"

namespace atr {

struct IndependentConstructionOptions {
    int budget = 100;
    int threads = 8;

    // Expensive-work bound per source-isolated/mixed planning lane.  It does
    // not restrict action arity or the number of actions that a cheap
    // construction path may union.
    std::size_t maximum_exact_trials = 48;

    // Cheap path-planning archive bound per active source.  Sources are
    // sampled separately by density, total revenue, and deterministic tail
    // quantiles.  This bounds repeated surrogate scans without restricting
    // any retained action's cardinality.
    std::size_t maximum_planning_actions = 4096;

    // Each source contributes both high-density and high-total-revenue
    // starting points.  This is a trajectory-diversity work parameter, not a
    // fixed combination size.
    std::size_t seeds_per_source_and_view = 2;

    // Exact construction elites retained for one-step conditioned lookahead.
    // The portfolio includes top objective values and lane-diverse starts.
    std::size_t retained_elite_starts = 4;

    // Build one additional trajectory by repeatedly evaluating a small
    // shortlist of the independently discovered singleton actions against
    // the current partial set.  This is an actual from-scratch greedy lane:
    // it does not use PGAS state, and it is intentionally bounded so that it
    // cannot consume the whole exact portfolio budget.
    bool enable_exact_greedy_lane = false;
    std::size_t exact_greedy_probe_width = 8;
    std::size_t exact_greedy_step_limit = 32;
    std::size_t exact_greedy_trial_limit = 96;

    // Preserve source-isolated construction trajectories in addition to the
    // mixed archive.  This makes proposal-source addition monotone at the
    // exact-trial portfolio level: a noisy source cannot consume every path
    // or exact slot of a strong source.
    bool enable_source_isolated_lanes = true;

    // Cheap path-planning deadline.  Zero means unlimited.
    long long maximum_planning_microseconds = 0;
};

struct IndependentConstructionResult {
    std::vector<int> anchors;
    GainEvaluation evaluation;

    std::size_t usable_actions = 0;
    std::size_t singleton_fill_candidates = 0;
    std::size_t generated_full_sets = 0;
    std::size_t exact_evaluations = 0;
    std::size_t exact_greedy_trials = 0;
    std::size_t exact_greedy_steps = 0;
    std::size_t largest_action_union = 0;
    std::size_t largest_required_anchor_union = 0;
    std::size_t planning_lanes = 0;
    std::size_t exact_lanes = 0;
    int selected_lane_group = 0;
    std::vector<std::vector<int>> elite_anchor_sets;
    std::vector<long long> elite_gains;
    std::vector<int> elite_lane_groups;
    long long planning_microseconds = 0;
    long long exact_microseconds = 0;
    long long elapsed_microseconds = 0;
};

class IndependentPortfolioConstructor {
public:
    explicit IndependentPortfolioConstructor(
        IndependentConstructionOptions options = {})
        : options_(options) {}

    IndependentConstructionResult construct(
        const Graph& graph,
        const std::vector<AdaptiveAnchorAction>& raw_actions,
        const ExactTrussSimulator& simulator) const {
        const auto total_start = std::chrono::steady_clock::now();
        IndependentConstructionResult result;

        const std::size_t budget =
            std::min<std::size_t>(
                static_cast<std::size_t>(
                    std::max(0, options_.budget)),
                static_cast<std::size_t>(graph.m));
        if (budget == 0) {
            result.evaluation = simulator.evaluate({});
            result.exact_evaluations = 1;
            result.elapsed_microseconds =
                elapsed_since(total_start);
            return result;
        }

        struct ActionInfo {
            std::size_t raw_index = 0;
            std::vector<int> anchors;
            std::vector<int> coverage;
            long double revenue = 0.0L;
            long double density = 0.0L;
            int component_id = -1;
            int source_group = 0;
        };

        std::vector<ActionInfo> actions;
        actions.reserve(raw_actions.size());
        for (std::size_t raw_index = 0;
             raw_index < raw_actions.size();
             ++raw_index) {
            const AdaptiveAnchorAction& raw =
                raw_actions[raw_index];
            ActionInfo action;
            action.raw_index = raw_index;
            action.anchors = raw.anchors;
            std::sort(
                action.anchors.begin(),
                action.anchors.end());
            action.anchors.erase(
                std::unique(
                    action.anchors.begin(),
                    action.anchors.end()),
                action.anchors.end());
            bool valid = !action.anchors.empty() &&
                action.anchors.size() <= budget;
            for (int edge : action.anchors) {
                if (edge < 0 || edge >= graph.m) {
                    valid = false;
                    break;
                }
            }
            if (!valid) continue;

            action.revenue =
                static_cast<long double>(
                    std::max<long long>(
                        {raw.certified_gain_lower_bound,
                         raw.local_gain,
                         raw.fast_first_level_gain}));
            if (action.revenue <= 0.0L &&
                raw.gain_per_anchor > 0.0) {
                action.revenue =
                    static_cast<long double>(
                        raw.gain_per_anchor) *
                    static_cast<long double>(
                        action.anchors.size());
            }
            if (action.revenue <= 0.0L) continue;

            action.density =
                action.revenue /
                static_cast<long double>(
                    action.anchors.size());
            action.component_id = raw.component_id;
            action.source_group = raw.source_group;
            action.coverage =
                raw.certified_follower_sample.empty()
                    ? raw.local_followers
                    : raw.certified_follower_sample;
            std::sort(
                action.coverage.begin(),
                action.coverage.end());
            action.coverage.erase(
                std::unique(
                    action.coverage.begin(),
                    action.coverage.end()),
                action.coverage.end());
            actions.push_back(std::move(action));
        }
        std::size_t planning_action_capacity =
            options_.maximum_planning_actions;
        if (options_.enable_source_isolated_lanes &&
            planning_action_capacity > 0) {
            std::unordered_set<int> active_sources;
            for (const ActionInfo& action : actions) {
                active_sources.insert(action.source_group);
            }
            const std::size_t source_count =
                std::max<std::size_t>(
                    1, active_sources.size());
            if (planning_action_capacity <=
                std::numeric_limits<std::size_t>::max() /
                    source_count) {
                planning_action_capacity *= source_count;
            }
        }
        if (planning_action_capacity > 0 &&
            actions.size() > planning_action_capacity) {
            actions = stratified_action_workset(
                std::move(actions),
                planning_action_capacity);
        }
        result.usable_actions = actions.size();

        // A full-budget trial always needs a deterministic filler.  True
        // singleton marginal actions receive their full revenue.  Members of
        // a larger dependency bundle are only a low-priority fallback because
        // they may have no value outside the complete action.
        std::unordered_map<int, long double> filler_score;
        std::unordered_map<int, long double>
            singleton_only_filler_score;
        std::map<
            int,
            std::unordered_map<int, long double>>
            lane_filler_score;
        filler_score.reserve(actions.size() * 2 + budget);
        singleton_only_filler_score.reserve(
            actions.size() + budget);
        for (const ActionInfo& action : actions) {
            std::unordered_map<int, long double>&
                source_fillers =
                    lane_filler_score[
                        action.source_group];
            if (action.anchors.size() == 1) {
                long double& score =
                    filler_score[action.anchors.front()];
                score = std::max(score, action.revenue);
                long double& singleton_score =
                    singleton_only_filler_score[
                        action.anchors.front()];
                singleton_score =
                    std::max(
                        singleton_score,
                        action.revenue);
                long double& source_score =
                    source_fillers[
                        action.anchors.front()];
                source_score =
                    std::max(
                        source_score,
                        action.revenue);
            } else {
                const long double fallback =
                    0.05L * action.density;
                for (int edge : action.anchors) {
                    long double& score = filler_score[edge];
                    score = std::max(score, fallback);
                    long double& source_score =
                        source_fillers[edge];
                    source_score =
                        std::max(
                            source_score,
                            fallback);
                }
            }
        }

        // Guarantee a complete feasible solution even on a graph where all
        // structural archives are empty.  Only O(b) graph-wide fallback
        // edges are retained, selected by support and trussness.
        using FallbackEdge =
            std::pair<long double, int>;
        std::priority_queue<
            FallbackEdge,
            std::vector<FallbackEdge>,
            std::greater<FallbackEdge>> fallback_heap;
        const std::size_t fallback_capacity =
            std::min<std::size_t>(
                static_cast<std::size_t>(graph.m),
                std::max<std::size_t>(4 * budget, 256));
        for (int edge = 0; edge < graph.m; ++edge) {
            const long double score =
                static_cast<long double>(graph.sup[edge]) +
                0.001L *
                    static_cast<long double>(
                        graph.trussness[edge]);
            const FallbackEdge item{score, -edge};
            if (fallback_heap.size() < fallback_capacity) {
                fallback_heap.push(item);
            } else if (item > fallback_heap.top()) {
                fallback_heap.pop();
                fallback_heap.push(item);
            }
        }
        std::vector<std::pair<int, long double>>
            support_fallbacks;
        support_fallbacks.reserve(fallback_heap.size());
        while (!fallback_heap.empty()) {
            support_fallbacks.push_back(
                {-fallback_heap.top().second,
                 fallback_heap.top().first});
            fallback_heap.pop();
        }
        for (const auto& fallback : support_fallbacks) {
            const int edge = fallback.first;
            const long double score = fallback.second;
            long double& stored = filler_score[edge];
            // Structural singleton evidence always outranks a support-only
            // fallback, while fallbacks preserve their internal ordering.
            if (stored <= 0.0L) {
                stored = 1e-9L * (1.0L + score);
            }
            long double& singleton_stored =
                singleton_only_filler_score[edge];
            if (singleton_stored <= 0.0L) {
                singleton_stored =
                    1e-9L * (1.0L + score);
            }
            for (auto& lane : lane_filler_score) {
                long double& lane_stored =
                    lane.second[edge];
                if (lane_stored <= 0.0L) {
                    lane_stored =
                        1e-9L * (1.0L + score);
                }
            }
        }

        auto sorted_fillers =
            [](const std::unordered_map<
                   int, long double>& scores) {
                std::vector<std::pair<int, long double>>
                    ordered;
                ordered.reserve(scores.size());
                for (const auto& entry : scores) {
                    ordered.push_back(
                        {entry.first, entry.second});
                }
                std::sort(
                    ordered.begin(),
                    ordered.end(),
                    [](const auto& lhs, const auto& rhs) {
                        if (lhs.second != rhs.second) {
                            return lhs.second > rhs.second;
                        }
                        return lhs.first < rhs.first;
                    });
                return ordered;
            };
        const std::vector<std::pair<int, long double>>
            fillers = sorted_fillers(filler_score);
        const std::vector<std::pair<int, long double>>
            singleton_only_fillers =
                sorted_fillers(
                    singleton_only_filler_score);
        std::map<
            int,
            std::vector<std::pair<int, long double>>>
            lane_fillers;
        for (const auto& lane : lane_filler_score) {
            lane_fillers[lane.first] =
                sorted_fillers(lane.second);
        }
        result.singleton_fill_candidates = fillers.size();

        const int mixed_lane =
            std::numeric_limits<int>::min();
        const int protected_baseline_lane =
            std::numeric_limits<int>::min() + 1;

        auto completion_fillers_for_lane =
            [&](int lane_group)
                -> const std::vector<
                    std::pair<int, long double>>& {
                if (lane_group == mixed_lane) {
                    return fillers;
                }
                const auto found =
                    lane_fillers.find(lane_group);
                if (found == lane_fillers.end()) {
                    return fillers;
                }
                return found->second;
            };

        struct FullSetProposal {
            std::vector<int> anchors;
            long double surrogate = 0.0L;
            int policy = -1;
            int lane_group = 0;
            std::size_t action_count = 0;
            std::size_t required_count = 0;
            bool protected_exact_trial = false;
        };
        std::map<std::vector<int>, FullSetProposal>
            unique_full_sets;

        auto record_full_set =
            [&](const std::vector<int>& required,
                long double surrogate,
                int policy,
                std::size_t action_count,
                const std::vector<
                    std::pair<int, long double>>&
                    completion_fillers,
                int lane_group,
                bool protected_exact_trial = false) {
                if (required.size() > budget) return;
                std::vector<int> complete = required;
                std::unordered_set<int> present(
                    complete.begin(), complete.end());
                for (const auto& filler :
                     completion_fillers) {
                    if (complete.size() == budget) break;
                    if (present.insert(filler.first).second) {
                        complete.push_back(filler.first);
                    }
                }
                // The retained fallback heap is normally sufficient.  This
                // final linear guard handles b close to |E| without storing
                // all graph edges in the filler archive.
                for (int edge = 0;
                     complete.size() < budget &&
                     edge < graph.m;
                     ++edge) {
                    if (present.insert(edge).second) {
                        complete.push_back(edge);
                    }
                }
                if (complete.size() != budget) return;
                std::sort(complete.begin(), complete.end());

                FullSetProposal proposal;
                proposal.anchors = complete;
                proposal.surrogate = surrogate;
                proposal.policy = policy;
                proposal.lane_group = lane_group;
                proposal.action_count = action_count;
                proposal.required_count = required.size();
                proposal.protected_exact_trial =
                    protected_exact_trial;
                auto found = unique_full_sets.find(complete);
                if (found == unique_full_sets.end() ||
                    proposal.surrogate >
                        found->second.surrogate) {
                    if (found != unique_full_sets.end()) {
                        if (found->second
                                .protected_exact_trial &&
                            !proposal
                                 .protected_exact_trial) {
                            proposal.lane_group =
                                found->second.lane_group;
                        }
                        proposal.protected_exact_trial =
                            proposal.protected_exact_trial ||
                            found->second
                                .protected_exact_trial;
                    }
                    unique_full_sets[complete] =
                        std::move(proposal);
                } else if (protected_exact_trial) {
                    found->second.protected_exact_trial =
                        true;
                }
            };

        // Independent exact-greedy trajectory.  This is deliberately built
        // before any mixed/canonical growth path and starts at the empty set.
        // It uses only singleton actions discovered by the independent
        // miner; the exact simulator evaluates a bounded shortlist at each
        // prefix, so a candidate that is weak in isolation can become useful
        // after earlier greedy choices.  The resulting prefixes are
        // completed with the ordinary filler lane and enter the same exact
        // portfolio as every other source.
        if (options_.enable_exact_greedy_lane &&
            options_.exact_greedy_probe_width > 0 &&
            options_.exact_greedy_step_limit > 0 &&
            options_.exact_greedy_trial_limit > 0) {
            std::vector<std::size_t> singleton_indices;
            singleton_indices.reserve(actions.size());
            for (std::size_t index = 0;
                 index < actions.size();
                 ++index) {
                if (actions[index].anchors.size() == 1) {
                    singleton_indices.push_back(index);
                }
            }
            std::sort(
                singleton_indices.begin(),
                singleton_indices.end(),
                [&](std::size_t lhs, std::size_t rhs) {
                    if (actions[lhs].revenue !=
                        actions[rhs].revenue) {
                        return actions[lhs].revenue >
                               actions[rhs].revenue;
                    }
                    return actions[lhs].anchors <
                           actions[rhs].anchors;
                });

            std::vector<int> greedy_required;
            std::unordered_set<int> greedy_used;
            GainEvaluation greedy_evaluation =
                simulator.evaluate(greedy_required);
            std::size_t greedy_trials = 0;
            const std::size_t greedy_step_limit =
                std::min(
                    options_.exact_greedy_step_limit,
                    budget);
            const auto greedy_deadline_reached =
                [&]() {
                    return options_.maximum_planning_microseconds > 0 &&
                        elapsed_since(total_start) >=
                            options_.maximum_planning_microseconds;
                };

            for (std::size_t step = 0;
                 step < greedy_step_limit &&
                 greedy_required.size() < budget &&
                 greedy_trials <
                     options_.exact_greedy_trial_limit;
                 ++step) {
                if (greedy_deadline_reached()) break;

                std::vector<std::size_t> probe_indices;
                probe_indices.reserve(
                    options_.exact_greedy_probe_width);
                for (std::size_t index : singleton_indices) {
                    const int edge =
                        actions[index].anchors.front();
                    if (greedy_used.find(edge) !=
                        greedy_used.end()) {
                        continue;
                    }
                    probe_indices.push_back(index);
                    if (probe_indices.size() >=
                        options_.exact_greedy_probe_width) {
                        break;
                    }
                }
                if (probe_indices.empty()) break;

                long long best_delta =
                    std::numeric_limits<long long>::min();
                long double best_revenue =
                    -std::numeric_limits<long double>::infinity();
                std::size_t best_index = probe_indices.front();
                GainEvaluation best_evaluation;
                for (std::size_t index : probe_indices) {
                    if (greedy_trials >=
                        options_.exact_greedy_trial_limit) {
                        break;
                    }
                    std::vector<int> trial =
                        greedy_required;
                    trial.push_back(
                        actions[index].anchors.front());
                    std::sort(trial.begin(), trial.end());
                    GainEvaluation evaluation =
                        simulator.evaluate(trial);
                    ++greedy_trials;
                    const long long delta =
                        evaluation.total_gain -
                        greedy_evaluation.total_gain;
                    if (delta > best_delta ||
                        (delta == best_delta &&
                         actions[index].revenue > best_revenue) ||
                        (delta == best_delta &&
                         actions[index].revenue == best_revenue &&
                         actions[index].anchors <
                             actions[best_index].anchors)) {
                        best_delta = delta;
                        best_revenue = actions[index].revenue;
                        best_index = index;
                        best_evaluation =
                            std::move(evaluation);
                    }
                }
                if (best_delta ==
                    std::numeric_limits<long long>::min()) {
                    break;
                }

                const int chosen =
                    actions[best_index].anchors.front();
                greedy_used.insert(chosen);
                greedy_required.push_back(chosen);
                std::sort(
                    greedy_required.begin(),
                    greedy_required.end());
                greedy_evaluation =
                    std::move(best_evaluation);
                ++result.exact_greedy_steps;
                result.largest_action_union =
                    std::max(
                        result.largest_action_union,
                        greedy_required.size());
                record_full_set(
                    greedy_required,
                    static_cast<long double>(
                        greedy_evaluation.total_gain),
                    4,
                    greedy_required.size(),
                    completion_fillers_for_lane(3),
                    3);
            }
            result.exact_greedy_trials += greedy_trials;
        }

        // The singleton-only solution is a first-class construction path.
        // Give it its own evidence score so a large structural archive cannot
        // evict it before exact evaluation.
        long double singleton_surrogate = 0.0L;
        for (std::size_t index = 0;
             index < budget &&
             index < singleton_only_fillers.size();
             ++index) {
            singleton_surrogate +=
                singleton_only_fillers[index].second;
        }
        record_full_set(
            {},
            singleton_surrogate,
            -1,
            0,
            singleton_only_fillers,
            protected_baseline_lane,
            true);

        enum class GrowthPolicy {
            Density = 0,
            TotalRevenue = 1,
            ComponentDiverse = 2,
            DistortedDensity = 3
        };

        struct PathState {
            std::vector<char> used;
            std::vector<int> required;
            std::unordered_set<int> covered;
            std::unordered_map<int, int> component_use;
            std::unordered_map<int, int> source_use;
            long double revenue = 0.0L;
            std::size_t action_count = 0;
        };

        struct Extension {
            bool valid = false;
            std::size_t action_index = 0;
            std::vector<int> required;
            long double marginal_revenue = 0.0L;
            long double score = 0.0L;
        };

        auto marginal_revenue =
            [](const ActionInfo& action,
               const std::unordered_set<int>& covered) {
                if (action.coverage.empty()) {
                    return action.revenue;
                }
                std::size_t uncovered = 0;
                for (int follower : action.coverage) {
                    if (covered.find(follower) ==
                        covered.end()) {
                        ++uncovered;
                    }
                }
                return action.revenue *
                    static_cast<long double>(uncovered) /
                    static_cast<long double>(
                        action.coverage.size());
            };

        auto make_extension =
            [&](const PathState& state,
                std::size_t action_index,
                GrowthPolicy policy,
                int lane_group) {
                Extension extension;
                if (action_index >= actions.size() ||
                    state.used[action_index]) {
                    return extension;
                }
                const ActionInfo& action =
                    actions[action_index];
                if (lane_group != mixed_lane &&
                    action.source_group != lane_group) {
                    return extension;
                }
                extension.required.reserve(
                    state.required.size() +
                    action.anchors.size());
                std::set_union(
                    state.required.begin(),
                    state.required.end(),
                    action.anchors.begin(),
                    action.anchors.end(),
                    std::back_inserter(
                        extension.required));
                if (extension.required ==
                        state.required ||
                    extension.required.size() > budget) {
                    return Extension{};
                }
                const std::size_t added =
                    extension.required.size() -
                    state.required.size();
                extension.marginal_revenue =
                    marginal_revenue(
                        action, state.covered);
                if (extension.marginal_revenue <= 0.0L) {
                    return Extension{};
                }

                switch (policy) {
                case GrowthPolicy::Density:
                    extension.score =
                        extension.marginal_revenue /
                        static_cast<long double>(added);
                    break;
                case GrowthPolicy::TotalRevenue:
                    extension.score =
                        extension.marginal_revenue;
                    break;
                case GrowthPolicy::ComponentDiverse: {
                    const int component_repeats =
                        action.component_id < 0
                            ? 0
                            : value_or_zero(
                                  state.component_use,
                                  action.component_id);
                    const int source_repeats =
                        value_or_zero(
                            state.source_use,
                            action.source_group);
                    extension.score =
                        extension.marginal_revenue /
                        static_cast<long double>(added) /
                        static_cast<long double>(
                            1 + component_repeats) /
                        std::sqrt(
                            static_cast<long double>(
                                1 + source_repeats));
                    break;
                }
                case GrowthPolicy::DistortedDensity: {
                    const long double progress =
                        static_cast<long double>(
                            extension.required.size()) /
                        static_cast<long double>(budget);
                    extension.score =
                        std::exp(progress - 1.0L) *
                        extension.marginal_revenue /
                        static_cast<long double>(added);
                    break;
                }
                }
                extension.action_index = action_index;
                extension.valid = true;
                return extension;
            };

        auto extension_better =
            [&](const Extension& lhs,
                const Extension& rhs) {
                if (!lhs.valid) return false;
                if (!rhs.valid) return true;
                if (lhs.score != rhs.score) {
                    return lhs.score > rhs.score;
                }
                if (lhs.marginal_revenue !=
                    rhs.marginal_revenue) {
                    return lhs.marginal_revenue >
                           rhs.marginal_revenue;
                }
                const ActionInfo& left =
                    actions[lhs.action_index];
                const ActionInfo& right =
                    actions[rhs.action_index];
                if (left.anchors.size() !=
                    right.anchors.size()) {
                    return left.anchors.size() <
                           right.anchors.size();
                }
                if (left.source_group != right.source_group) {
                    return left.source_group <
                           right.source_group;
                }
                return left.anchors < right.anchors;
            };

        auto apply_extension =
            [&](PathState* state,
                Extension extension) {
                const ActionInfo& action =
                    actions[extension.action_index];
                state->used[extension.action_index] = 1;
                state->required =
                    std::move(extension.required);
                state->revenue +=
                    extension.marginal_revenue;
                ++state->action_count;
                state->covered.insert(
                    action.coverage.begin(),
                    action.coverage.end());
                if (action.component_id >= 0) {
                    ++state->component_use[
                        action.component_id];
                }
                ++state->source_use[action.source_group];
            };

        auto planning_deadline_reached =
            [&]() {
                return
                    options_.maximum_planning_microseconds > 0 &&
                    elapsed_since(total_start) >=
                        options_
                            .maximum_planning_microseconds;
            };

        std::vector<std::size_t> seeds;
        seeds.push_back(actions.size());  // Unseeded trajectory.
        std::map<int, std::vector<std::size_t>> by_source;
        for (std::size_t index = 0;
             index < actions.size();
             ++index) {
            by_source[actions[index].source_group]
                .push_back(index);
        }
        std::unordered_set<std::size_t> seen_seed;
        for (auto& source : by_source) {
            std::vector<std::size_t> density_order =
                source.second;
            std::sort(
                density_order.begin(),
                density_order.end(),
                [&](std::size_t lhs, std::size_t rhs) {
                    if (actions[lhs].density !=
                        actions[rhs].density) {
                        return actions[lhs].density >
                               actions[rhs].density;
                    }
                    return actions[lhs].anchors <
                           actions[rhs].anchors;
                });
            std::vector<std::size_t> revenue_order =
                source.second;
            std::sort(
                revenue_order.begin(),
                revenue_order.end(),
                [&](std::size_t lhs, std::size_t rhs) {
                    if (actions[lhs].revenue !=
                        actions[rhs].revenue) {
                        return actions[lhs].revenue >
                               actions[rhs].revenue;
                    }
                    return actions[lhs].anchors <
                           actions[rhs].anchors;
                });
            const std::size_t take =
                options_.seeds_per_source_and_view;
            for (std::size_t rank = 0;
                 rank < take &&
                 rank < density_order.size();
                 ++rank) {
                if (seen_seed.insert(
                        density_order[rank]).second) {
                    seeds.push_back(density_order[rank]);
                }
            }
            for (std::size_t rank = 0;
                 rank < take &&
                 rank < revenue_order.size();
                 ++rank) {
                if (seen_seed.insert(
                        revenue_order[rank]).second) {
                    seeds.push_back(revenue_order[rank]);
                }
            }
        }

        auto grow_path =
            [&](GrowthPolicy policy,
                std::size_t seed,
                int lane_group,
                bool enforce_deadline) {
                PathState state;
                state.used.assign(actions.size(), 0);
                if (seed < actions.size()) {
                    Extension seeded =
                        make_extension(
                            state,
                            seed,
                            policy,
                            lane_group);
                    if (!seeded.valid) return;
                    apply_extension(
                        &state, std::move(seeded));
                    record_full_set(
                        state.required,
                        state.revenue,
                        static_cast<int>(policy),
                        state.action_count,
                        completion_fillers_for_lane(
                            lane_group),
                        lane_group);
                }
                while (state.required.size() < budget &&
                       (!enforce_deadline ||
                        !planning_deadline_reached())) {
                    Extension best;
                    for (std::size_t index = 0;
                         index < actions.size();
                         ++index) {
                        Extension candidate =
                            make_extension(
                                state,
                                index,
                                policy,
                                lane_group);
                        if (extension_better(
                                candidate, best)) {
                            best = std::move(candidate);
                        }
                    }
                    if (!best.valid) break;
                    apply_extension(
                        &state, std::move(best));
                    record_full_set(
                        state.required,
                        state.revenue,
                        static_cast<int>(policy),
                        state.action_count,
                        completion_fillers_for_lane(
                            lane_group),
                        lane_group);
                    result.largest_action_union =
                        std::max(
                            result.largest_action_union,
                            state.action_count);
                    result.largest_required_anchor_union =
                        std::max(
                            result
                                .largest_required_anchor_union,
                            state.required.size());
                }
            };

        const GrowthPolicy policies[] = {
            GrowthPolicy::Density,
            GrowthPolicy::TotalRevenue,
            GrowthPolicy::ComponentDiverse,
            GrowthPolicy::DistortedDensity};

        std::vector<int> planning_lanes;
        if (!options_.enable_source_isolated_lanes ||
            by_source.size() > 1) {
            // The mixed lane is evaluated first because it is the production
            // portfolio, but every isolated lane receives an unseeded path
            // before any lane receives extra seeded trajectories.
            planning_lanes.push_back(mixed_lane);
        }
        if (options_.enable_source_isolated_lanes) {
            for (const auto& source : by_source) {
                planning_lanes.push_back(source.first);
            }
        }
        result.planning_lanes = planning_lanes.size();

        // Coverage phase: every lane receives one unseeded trajectory under
        // every policy before expensive multistart work can consume the
        // deadline.  This bounded coverage pass is mandatory; the deadline
        // only limits additional seeded trajectories.
        for (GrowthPolicy policy : policies) {
            for (int lane_group : planning_lanes) {
                grow_path(
                    policy,
                    actions.size(),
                    lane_group,
                    false);
            }
        }

        // Multistart phase: rotate policy/lane/seed so the remaining budget
        // is shared instead of being monopolized by the first source.
        for (GrowthPolicy policy : policies) {
            for (int lane_group : planning_lanes) {
                for (std::size_t seed : seeds) {
                    if (planning_deadline_reached()) break;
                    if (seed >= actions.size()) continue;
                    if (seed < actions.size() &&
                        lane_group != mixed_lane &&
                        actions[seed].source_group !=
                            lane_group) {
                        continue;
                    }
                    grow_path(
                        policy,
                        seed,
                        lane_group,
                        true);
                }
                if (planning_deadline_reached()) break;
            }
            if (planning_deadline_reached()) break;
        }
        result.planning_microseconds =
            elapsed_since(total_start);

        std::vector<FullSetProposal> proposals;
        proposals.reserve(unique_full_sets.size());
        for (auto& entry : unique_full_sets) {
            proposals.push_back(
                std::move(entry.second));
        }
        std::sort(
            proposals.begin(),
            proposals.end(),
            [](const FullSetProposal& lhs,
               const FullSetProposal& rhs) {
                if (lhs.protected_exact_trial !=
                    rhs.protected_exact_trial) {
                    return lhs.protected_exact_trial >
                           rhs.protected_exact_trial;
                }
                if (lhs.surrogate != rhs.surrogate) {
                    return lhs.surrogate > rhs.surrogate;
                }
                if (lhs.required_count !=
                    rhs.required_count) {
                    return lhs.required_count >
                           rhs.required_count;
                }
                return lhs.anchors < rhs.anchors;
            });
        result.generated_full_sets = proposals.size();
        std::map<int, std::vector<std::size_t>>
            proposals_by_lane;
        for (std::size_t index = 0;
             index < proposals.size();
             ++index) {
            if (!proposals[index].protected_exact_trial) {
                proposals_by_lane[
                    proposals[index].lane_group]
                    .push_back(index);
            }
        }
        result.exact_lanes = proposals_by_lane.size();
        std::size_t protected_trial_count = 0;
        for (const FullSetProposal& proposal : proposals) {
            if (proposal.protected_exact_trial) {
                ++protected_trial_count;
            }
        }
        std::size_t effective_exact_trial_limit =
            options_.maximum_exact_trials;
        if (options_.enable_source_isolated_lanes &&
            effective_exact_trial_limit > 0 &&
            !proposals_by_lane.empty()) {
            const std::size_t lane_count =
                proposals_by_lane.size();
            if (effective_exact_trial_limit <=
                (std::numeric_limits<std::size_t>::max() -
                 protected_trial_count) /
                    lane_count) {
                effective_exact_trial_limit =
                    protected_trial_count +
                    effective_exact_trial_limit *
                        lane_count;
            }
        }
        if (effective_exact_trial_limit > 0 &&
            proposals.size() >
                effective_exact_trial_limit) {
            std::vector<FullSetProposal> retained;
            retained.reserve(
                effective_exact_trial_limit);
            std::vector<char> selected(
                proposals.size(), 0);
            for (std::size_t index = 0;
                 index < proposals.size() &&
                 retained.size() <
                     effective_exact_trial_limit;
                 ++index) {
                if (!proposals[index]
                         .protected_exact_trial) {
                    continue;
                }
                retained.push_back(
                    proposals[index]);
                selected[index] = 1;
            }

            std::map<int, std::size_t> lane_cursor;
            bool made_progress = true;
            while (retained.size() <
                       effective_exact_trial_limit &&
                   made_progress) {
                made_progress = false;
                for (const auto& lane :
                     proposals_by_lane) {
                    std::size_t& cursor =
                        lane_cursor[lane.first];
                    while (cursor < lane.second.size() &&
                           selected[
                               lane.second[cursor]]) {
                        ++cursor;
                    }
                    if (cursor >= lane.second.size()) {
                        continue;
                    }
                    const std::size_t proposal_index =
                        lane.second[cursor++];
                    retained.push_back(
                        proposals[proposal_index]);
                    selected[proposal_index] = 1;
                    made_progress = true;
                    if (retained.size() >=
                        effective_exact_trial_limit) {
                        break;
                    }
                }
            }

            // Empty or exhausted lanes may leave a few slots.  Fill those
            // globally without disturbing the protected/lane allocations.
            for (std::size_t index = 0;
                 index < proposals.size() &&
                 retained.size() <
                     effective_exact_trial_limit;
                 ++index) {
                if (selected[index]) continue;
                retained.push_back(proposals[index]);
            }
            proposals = std::move(retained);
        }
        if (proposals.empty()) {
            throw std::runtime_error(
                "independent constructor produced no feasible "
                "full-budget anchor set");
        }

        const auto exact_start =
            std::chrono::steady_clock::now();
        std::vector<GainEvaluation> evaluations(
            proposals.size());
#pragma omp parallel for schedule(dynamic) num_threads(options_.threads)
        for (std::size_t index = 0;
             index < proposals.size();
             ++index) {
            evaluations[index] =
                simulator.evaluate(
                    proposals[index].anchors);
        }
        result.exact_evaluations = proposals.size();
        result.exact_microseconds =
            elapsed_since(exact_start);

        std::vector<std::size_t> exact_order(
            proposals.size());
        for (std::size_t index = 0;
             index < exact_order.size();
             ++index) {
            exact_order[index] = index;
        }
        std::sort(
            exact_order.begin(),
            exact_order.end(),
            [&](std::size_t lhs, std::size_t rhs) {
                if (evaluations[lhs].total_gain !=
                    evaluations[rhs].total_gain) {
                    return evaluations[lhs].total_gain >
                           evaluations[rhs].total_gain;
                }
                return proposals[lhs].anchors <
                       proposals[rhs].anchors;
            });
        const std::size_t best = exact_order.front();
        result.selected_lane_group =
            proposals[best].lane_group;

        const std::size_t elite_capacity =
            std::min(
                options_.retained_elite_starts,
                exact_order.size());
        std::vector<char> elite_selected(
            proposals.size(), 0);
        std::vector<std::size_t> elite_indices;
        elite_indices.reserve(elite_capacity);
        auto retain_elite =
            [&](std::size_t index) {
                if (elite_indices.size() >=
                        elite_capacity ||
                    elite_selected[index]) {
                    return;
                }
                elite_selected[index] = 1;
                elite_indices.push_back(index);
            };

        // Preserve the two strongest exact starts before adding lane
        // diversity.  This catches near-tied objectives that lead to
        // different non-submodular recenter basins.
        for (std::size_t rank = 0;
             rank < exact_order.size() &&
             rank < 2;
             ++rank) {
            retain_elite(exact_order[rank]);
        }
        std::unordered_set<int> represented_lanes;
        for (std::size_t index : elite_indices) {
            represented_lanes.insert(
                proposals[index].lane_group);
        }
        for (std::size_t index : exact_order) {
            if (elite_indices.size() >=
                elite_capacity) {
                break;
            }
            if (represented_lanes.insert(
                    proposals[index].lane_group)
                    .second) {
                retain_elite(index);
            }
        }
        for (std::size_t index : exact_order) {
            if (elite_indices.size() >=
                elite_capacity) {
                break;
            }
            retain_elite(index);
        }
        for (std::size_t index : elite_indices) {
            result.elite_anchor_sets.push_back(
                proposals[index].anchors);
            result.elite_gains.push_back(
                evaluations[index].total_gain);
            result.elite_lane_groups.push_back(
                proposals[index].lane_group);
        }

        result.anchors =
            std::move(proposals[best].anchors);
        // Construction trials retain scalar scores.  Downstream conditioned
        // refinement requires the complete exact trussness state.
        result.evaluation =
            simulator.evaluate(result.anchors, true);
        ++result.exact_evaluations;
        result.elapsed_microseconds =
            elapsed_since(total_start);
        return result;
    }

private:
    IndependentConstructionOptions options_;

    template <typename ClockPoint>
    static long long elapsed_since(
        const ClockPoint& start) {
        return std::chrono::duration_cast<
            std::chrono::microseconds>(
            std::chrono::steady_clock::now() -
            start).count();
    }

    static int value_or_zero(
        const std::unordered_map<int, int>& values,
        int key) {
        const auto found = values.find(key);
        return found == values.end()
            ? 0
            : found->second;
    }

    template <typename ActionInfo>
    static std::vector<ActionInfo>
    stratified_action_workset(
        std::vector<ActionInfo> actions,
        std::size_t capacity) {
        std::map<int, std::vector<std::size_t>> by_source;
        for (std::size_t index = 0;
             index < actions.size();
             ++index) {
            by_source[actions[index].source_group]
                .push_back(index);
        }

        std::unordered_set<std::size_t> selected;
        const std::size_t source_count =
            std::max<std::size_t>(1, by_source.size());
        const std::size_t base_quota =
            std::max<std::size_t>(
                1, capacity / source_count);

        auto add_index =
            [&](std::size_t index) {
                if (selected.size() < capacity) {
                    selected.insert(index);
                }
            };

        for (auto& source : by_source) {
            const std::size_t selected_before_source =
                selected.size();
            std::vector<std::size_t> density =
                source.second;
            std::sort(
                density.begin(),
                density.end(),
                [&](std::size_t lhs, std::size_t rhs) {
                    if (actions[lhs].density !=
                        actions[rhs].density) {
                        return actions[lhs].density >
                               actions[rhs].density;
                    }
                    return actions[lhs].anchors <
                           actions[rhs].anchors;
                });
            std::vector<std::size_t> revenue =
                source.second;
            std::sort(
                revenue.begin(),
                revenue.end(),
                [&](std::size_t lhs, std::size_t rhs) {
                    if (actions[lhs].revenue !=
                        actions[rhs].revenue) {
                        return actions[lhs].revenue >
                               actions[rhs].revenue;
                    }
                    return actions[lhs].anchors <
                           actions[rhs].anchors;
                });

            const std::size_t source_quota =
                std::min(
                    base_quota,
                    source.second.size());
            const std::size_t head =
                std::max<std::size_t>(
                    1, source_quota / 3);
            for (std::size_t rank = 0;
                 rank < head &&
                 rank < density.size();
                 ++rank) {
                add_index(density[rank]);
            }
            for (std::size_t rank = 0;
                 rank < head &&
                 rank < revenue.size();
                 ++rank) {
                add_index(revenue[rank]);
            }
            const std::size_t tail_slots =
                source_quota > 2 * head
                    ? source_quota - 2 * head
                    : 0;
            for (std::size_t slot = 0;
                 slot < tail_slots &&
                 !density.empty();
                 ++slot) {
                const std::size_t position =
                    std::min(
                        density.size() - 1,
                        ((2 * slot + 1) *
                         density.size()) /
                            (2 * tail_slots));
                add_index(density[position]);
            }
            // Duplicate head/revenue selections can leave part of this
            // source's quota unused.  Fill it from the same source so adding
            // another source cannot change the retained workset of this one.
            for (std::size_t index : density) {
                if (selected.size() -
                        selected_before_source >=
                    source_quota) {
                    break;
                }
                add_index(index);
            }
        }

        std::vector<std::size_t> order(
            selected.begin(), selected.end());
        std::sort(order.begin(), order.end());
        std::vector<ActionInfo> retained;
        retained.reserve(order.size());
        for (std::size_t index : order) {
            retained.push_back(
                std::move(actions[index]));
        }
        return retained;
    }
};

}  // namespace atr
