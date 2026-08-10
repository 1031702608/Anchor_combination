#pragma once

// Global budget allocation for variable-cardinality anchor actions.
//
// Local HG gain is useful for discovering an action but is not additive:
// nested hull groups can promote many of the same edges. This module therefore
// accepts an action only after a full-graph, budget-preserving exact exchange
// against the current solution. The action arity is arbitrary; the same code
// handles single anchors, pairs, and larger residual-closure sets.

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "AdaptiveActionSelector.h"
#include "EndogenousCardinalityPlanner.h"
#include "TrussGainEvaluator.h"

namespace atr {

enum class AdaptiveRankingPolicy {
    // Interleave incumbent-conditioned and static structural views.
    DualView = 0,
    // Follow only the incumbent-conditioned residual view.
    ConditionedOnly = 1,
    // Follow only the original structural/certificate view.
    StructuralOnly = 2
};

struct AdaptivePortfolioOptions {
    // Stop earlier when no exact improving action exists.
    int max_passes = 8;

    // Locally ranked actions tested per pass with the exact global objective.
    int exact_action_limit = 128;

    // A member that has zero singleton gain in the original HG may become
    // useful after earlier exchanges. Expose members as one-edge projections
    // while retaining the complete action that unlocks joint synergy.
    bool include_member_projections = false;

    // Full removal-loss recomputation is affordable with the reusable
    // triangle simulator and avoids the unsafe assumption that late PGAS
    // anchors are always the weakest.
    int threads = 8;

    // Re-rank the complete action archive in every pass against the current
    // incumbent.  The priority deducts trussness gain already carried by a
    // newly anchored edge, because that edge leaves Definition 4's objective
    // after becoming an anchor.  This prevents high original-graph scores
    // that are stale under PGAS from monopolizing the exact trial budget.
    bool condition_on_incumbent = false;

    // Exact one-anchor losses are used only to propose a removal set; the
    // complete budget-neutral trial is still evaluated exactly.  Reusing the
    // loss of unchanged anchors for a few passes removes O(b) full trials per
    // accepted exchange.  A value of 1 preserves the original full refresh.
    int removal_refresh_interval = 1;

    // Optional wall-clock budget for the complete refinement phase.  Zero
    // means unlimited.  The incumbent is exact after every accepted pass, so
    // stopping between passes always returns a valid no-worse-than-PGAS
    // solution.
    long long max_elapsed_microseconds = 0;

    AdaptiveRankingPolicy ranking_policy =
        AdaptiveRankingPolicy::DualView;

    // If the exact one-action neighborhood stalls, solve a budget-driven
    // destroy/repair proposal problem.  The number of actions and anchors is
    // endogenous: there is no pair/triple case, fixed destroy-size list, or
    // maximum bundle depth.  This switch controls whether that neighborhood
    // is used; `endogenous_exact_work_limit` bounds expensive validations
    // only and never makes an action cardinality illegal.
    bool enable_endogenous_neighborhood_search = true;
    std::size_t endogenous_exact_work_limit = 96;

    // Candidate-specific destroy order.  Exact one-anchor removal trials
    // record which certificate probe edges lose trussness; an action may then
    // replace an otherwise strong but structurally redundant incumbent.
    bool overlap_aware_removal = false;
};

// One accepted, budget-neutral variable-order exchange.
struct AdaptivePortfolioExchange {
    int component_id = -1;
    // Structural generator that proposed the accepted action.  The optimizer
    // uses this only for online work allocation; acceptance is always based
    // on the exact global objective.
    int source_group = 0;
    // Zero-based position in this source's conditioned proxy ranking.  This
    // is diagnostic metadata that lets experiments distinguish exploitation
    // hits from exploration hits.
    std::size_t source_rank = 0;
    // 0 = incumbent-conditioned view, 1 = static structural/certificate
    // view.  Both views share the same action archive.
    int ranking_view = 0;
    int action_count = 1;
    std::vector<int> added_anchors;
    std::vector<int> removed_anchors;
    long long gain_before = 0;
    long long gain_after = 0;
};

struct AdaptivePortfolioResult {
    std::vector<int> anchors;
    GainEvaluation evaluation;
    int exact_evaluations = 0;
    long long elapsed_microseconds = 0;
    bool stopped_by_time_budget = false;
    // Backward-compatible bundle counters are retained for old experiment
    // parsers.  They now refer to arbitrary-cardinality endogenous
    // neighborhoods rather than a fixed-depth beam.
    int bundle_exact_evaluations = 0;
    int accepted_bundles = 0;
    std::size_t endogenous_exact_proposals = 0;
    std::size_t largest_proposed_action_count = 0;
    std::size_t largest_proposed_anchor_exchange = 0;
    std::size_t largest_accepted_action_count = 0;
    std::size_t largest_accepted_anchor_exchange = 0;
    std::vector<AdaptivePortfolioExchange> exchanges;
};

class AdaptivePortfolioOptimizer {
public:
    explicit AdaptivePortfolioOptimizer(
        AdaptivePortfolioOptions options = {})
        : options_(options) {}

    AdaptivePortfolioResult optimize(
        const Graph& graph,
        const std::vector<int>& incumbent,
        const std::vector<AdaptiveAnchorAction>& raw_actions,
        const GainEvaluation* known_incumbent = nullptr,
        const ExactTrussSimulator* shared_simulator = nullptr) const {
        const auto start = std::chrono::steady_clock::now();
        std::unique_ptr<ExactTrussSimulator> owned_simulator;
        if (shared_simulator == nullptr) {
            owned_simulator =
                std::make_unique<ExactTrussSimulator>(graph);
            shared_simulator = owned_simulator.get();
        }
        const ExactTrussSimulator& simulator = *shared_simulator;

        AdaptivePortfolioResult result;
        result.anchors = unique_in_order(graph, incumbent);
        if (known_incumbent != nullptr) {
            result.evaluation = *known_incumbent;
        } else {
            result.evaluation = simulator.evaluate(
                result.anchors,
                options_.condition_on_incumbent);
            ++result.exact_evaluations;
        }
        if (options_.condition_on_incumbent &&
            result.evaluation.trussness_after.size() !=
                static_cast<std::size_t>(graph.m)) {
            // Score-only evaluations intentionally omit the O(m) state.
            // Conditioned scheduling needs that state, so materialize it once
            // for the incumbent rather than for every parallel trial.
            result.evaluation =
                simulator.evaluate(result.anchors, true);
            ++result.exact_evaluations;
        }
        const std::size_t budget = result.anchors.size();
        if (budget == 0) return result;
        std::unordered_map<int, long long> removal_loss_cache;
        std::unordered_map<int, std::vector<int>>
            removal_signature_cache;
        int preferred_source = std::numeric_limits<int>::min();

        std::vector<AdaptiveAnchorAction> actions = raw_actions;
        if (options_.include_member_projections) {
            std::unordered_set<int> projected;
            for (const auto& action : raw_actions) {
                for (int edge : action.anchors) {
                    if (!projected.insert(edge).second) continue;
                    AdaptiveAnchorAction singleton;
                    singleton.anchors.push_back(edge);
                    singleton.component_id = action.component_id;
                    singleton.core_trussness =
                        action.core_trussness;
                    // An inherited density is only an ordering prior. The
                    // accept/reject decision remains exact and conditioned.
                    singleton.local_gain = static_cast<long long>(
                        action.gain_per_anchor);
                    singleton.fast_first_level_gain =
                        singleton.local_gain;
                    singleton.gain_per_anchor =
                        action.gain_per_anchor;
                    actions.push_back(std::move(singleton));
                }
            }
        }
        std::sort(actions.begin(), actions.end(),
                  [](const AdaptiveAnchorAction& lhs,
                     const AdaptiveAnchorAction& rhs) {
                      if (lhs.gain_per_anchor != rhs.gain_per_anchor) {
                          return lhs.gain_per_anchor >
                                 rhs.gain_per_anchor;
                      }
                      if (lhs.local_gain != rhs.local_gain) {
                          return lhs.local_gain > rhs.local_gain;
                      }
                      return lhs.anchors < rhs.anchors;
                  });
        if (!options_.condition_on_incumbent &&
            static_cast<int>(actions.size()) >
                options_.exact_action_limit) {
            actions.resize(options_.exact_action_limit);
        }

        // Unique follower sample edges queried while exact removal states are
        // materialized.  This avoids an extra full E-edge scan per anchor.
        std::vector<int> follower_probe_edges;
        if (options_.overlap_aware_removal) {
            for (const auto& action : actions) {
                follower_probe_edges.insert(
                    follower_probe_edges.end(),
                    action.certified_follower_sample.begin(),
                    action.certified_follower_sample.end());
            }
            std::sort(
                follower_probe_edges.begin(),
                follower_probe_edges.end());
            follower_probe_edges.erase(
                std::unique(
                    follower_probe_edges.begin(),
                    follower_probe_edges.end()),
                follower_probe_edges.end());
        }

        for (int pass = 0; pass < options_.max_passes; ++pass) {
            if (options_.max_elapsed_microseconds > 0 &&
                std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - start).count() >=
                    options_.max_elapsed_microseconds) {
                result.stopped_by_time_budget = true;
                break;
            }
            std::unordered_set<int> current_anchor_set(
                result.anchors.begin(), result.anchors.end());
            std::vector<std::size_t> action_order(actions.size());
            std::vector<std::size_t> action_source_rank(
                actions.size(), 0);
            std::vector<std::size_t> action_static_rank(
                actions.size(), 0);
            std::vector<int> action_ranking_view(
                actions.size(), 0);
            std::iota(
                action_order.begin(), action_order.end(), 0);

            // removal_loss[i] is the exact objective drop after deleting the
            // current anchor at i. It may be negative because anchors are
            // excluded from Definition 4's gain sum.
            std::vector<long long> removal_loss(
                result.anchors.size(), 0);
            // Sorted probe edge IDs whose incumbent trussness decreases when
            // the anchor at the corresponding position is removed.
            std::vector<std::vector<int>> removal_signatures(
                result.anchors.size());
            const bool full_removal_refresh =
                pass == 0 ||
                options_.removal_refresh_interval <= 1 ||
                pass % options_.removal_refresh_interval == 0;
            std::vector<std::size_t> removal_work;
            removal_work.reserve(result.anchors.size());
            for (std::size_t index = 0;
                 index < result.anchors.size(); ++index) {
                const auto cached = removal_loss_cache.find(
                    result.anchors[index]);
                if (!full_removal_refresh &&
                    cached != removal_loss_cache.end()) {
                    removal_loss[index] = cached->second;
                    const auto signature =
                        removal_signature_cache.find(
                            result.anchors[index]);
                    if (signature !=
                        removal_signature_cache.end()) {
                        removal_signatures[index] =
                            signature->second;
                    }
                } else {
                    removal_work.push_back(index);
                }
            }
#pragma omp parallel for schedule(dynamic) num_threads(options_.threads)
            for (std::size_t work_index = 0;
                 work_index < removal_work.size(); ++work_index) {
                const std::size_t removed =
                    removal_work[work_index];
                std::vector<int> trial;
                trial.reserve(result.anchors.size() - 1);
                for (std::size_t i = 0;
                     i < result.anchors.size(); ++i) {
                    if (i != removed) trial.push_back(result.anchors[i]);
                }
                const GainEvaluation without =
                    simulator.evaluate(
                        trial,
                        !follower_probe_edges.empty());
                removal_loss[removed] =
                    result.evaluation.total_gain -
                    without.total_gain;
                if (!follower_probe_edges.empty()) {
                    std::vector<int>& signature =
                        removal_signatures[removed];
                    for (int edge : follower_probe_edges) {
                        if (edge < 0 ||
                            edge >= static_cast<int>(
                                result.evaluation
                                    .trussness_after.size()) ||
                            edge >= static_cast<int>(
                                without.trussness_after.size())) {
                            continue;
                        }
                        if (without.trussness_after[edge] <
                            result.evaluation
                                .trussness_after[edge]) {
                            signature.push_back(edge);
                        }
                    }
                }
            }
            for (std::size_t removed : removal_work) {
                removal_loss_cache[result.anchors[removed]] =
                    removal_loss[removed];
                removal_signature_cache[
                    result.anchors[removed]] =
                    removal_signatures[removed];
            }
            result.exact_evaluations +=
                static_cast<int>(removal_work.size());

            if (options_.max_elapsed_microseconds > 0 &&
                std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - start).count() >=
                    options_.max_elapsed_microseconds) {
                result.stopped_by_time_budget = true;
                break;
            }

            std::vector<std::size_t> weak_order(
                result.anchors.size());
            for (std::size_t i = 0; i < weak_order.size(); ++i) {
                weak_order[i] = i;
            }
            std::sort(weak_order.begin(), weak_order.end(),
                      [&](std::size_t lhs, std::size_t rhs) {
                          if (removal_loss[lhs] != removal_loss[rhs]) {
                              return removal_loss[lhs] <
                                     removal_loss[rhs];
                          }
                          return lhs > rhs;
                      });

            auto removal_order_for_action =
                [&](const AdaptiveAnchorAction* action) {
                    std::vector<std::size_t> order = weak_order;
                    if (action == nullptr ||
                        action->certified_gain_lower_bound <= 0 ||
                        action->certified_follower_sample.empty()) {
                        return order;
                    }
                    std::vector<long double> effective_loss(
                        result.anchors.size(), 0.0L);
                    for (std::size_t anchor_index = 0;
                         anchor_index < result.anchors.size();
                         ++anchor_index) {
                        int overlap = 0;
                        const std::vector<int>& signature =
                            removal_signatures[anchor_index];
                        for (int follower :
                             action->certified_follower_sample) {
                            if (std::binary_search(
                                    signature.begin(),
                                    signature.end(),
                                    follower)) {
                                ++overlap;
                            }
                        }
                        const long double restored =
                            static_cast<long double>(
                                action
                                    ->certified_gain_lower_bound) *
                            static_cast<long double>(overlap) /
                            static_cast<long double>(
                                action
                                    ->certified_follower_sample
                                    .size());
                        effective_loss[anchor_index] =
                            static_cast<long double>(
                                removal_loss[anchor_index]) -
                            restored;
                    }
                    std::sort(
                        order.begin(),
                        order.end(),
                        [&](std::size_t lhs,
                            std::size_t rhs) {
                            if (effective_loss[lhs] !=
                                effective_loss[rhs]) {
                                return effective_loss[lhs] <
                                       effective_loss[rhs];
                            }
                            if (removal_loss[lhs] !=
                                removal_loss[rhs]) {
                                return removal_loss[lhs] <
                                       removal_loss[rhs];
                            }
                            return lhs > rhs;
                        });
                    return order;
                };

            if (options_.condition_on_incumbent) {
                std::vector<double> conditioned_priorities(
                    actions.size(),
                    -std::numeric_limits<double>::infinity());
                std::vector<double> optimistic_priorities(
                    actions.size(),
                    -std::numeric_limits<double>::infinity());
                for (std::size_t action_index = 0;
                     action_index < actions.size();
                     ++action_index) {
                    const AdaptiveAnchorAction& action =
                        actions[action_index];
                        double residual_score =
                            static_cast<double>(action.local_gain);
                        // Optimistic certificate view: preserve the action's
                        // original structural gain but charge the exact
                        // current cost of making room for its anchors.
                        double optimistic_score =
                            static_cast<double>(action.local_gain);
                        if (action.certified_gain_lower_bound > 0 &&
                            action.certificate_target_trussness > 0 &&
                            !action.certified_follower_sample.empty()) {
                            int uncovered_sample = 0;
                            for (int follower :
                                 action.certified_follower_sample) {
                                if (follower < 0 ||
                                    follower >= static_cast<int>(
                                        result.evaluation
                                            .trussness_after.size()) ||
                                    result.evaluation
                                        .trussness_after[follower] <
                                    action
                                        .certificate_target_trussness) {
                                    ++uncovered_sample;
                                }
                            }
                            residual_score =
                                static_cast<double>(
                                    action
                                        .certified_gain_lower_bound) *
                                static_cast<double>(
                                    uncovered_sample) /
                                static_cast<double>(
                                    action
                                        .certified_follower_sample
                                        .size());
                        }

                        int addition_count = 0;
                        for (int edge : action.anchors) {
                            if (current_anchor_set.find(edge) !=
                                current_anchor_set.end()) {
                                continue;
                            }
                            ++addition_count;
                            if (edge >= 0 &&
                                edge < graph.m &&
                                edge < static_cast<int>(
                                    result.evaluation
                                        .trussness_after.size())) {
                                residual_score -=
                                    static_cast<double>(std::max(
                                        0,
                                        result.evaluation
                                            .trussness_after[edge] -
                                        graph.trussness[edge]));
                            }
                        }
                        if (addition_count == 0) {
                            continue;
                        }

                        // Estimate the budget-neutral exchange cost with the
                        // exact one-anchor removal losses already computed in
                        // this pass.  Required incumbent members are skipped.
                        int removals = 0;
                        const std::vector<std::size_t>
                            conditional_removal_order =
                                removal_order_for_action(
                                    &action);
                        for (std::size_t weak_index :
                             conditional_removal_order) {
                            const int edge =
                                result.anchors[weak_index];
                            // Every action generator stores a normalized
                            // (sorted, unique) anchor vector.
                            if (std::binary_search(
                                    action.anchors.begin(),
                                    action.anchors.end(),
                                    edge)) {
                                continue;
                            }
                            residual_score -= static_cast<double>(
                                removal_loss[weak_index]);
                            optimistic_score -= static_cast<double>(
                                removal_loss[weak_index]);
                            if (++removals == addition_count) break;
                        }
                        if (removals != addition_count) {
                            continue;
                        }
                        conditioned_priorities[action_index] =
                            residual_score /
                            static_cast<double>(addition_count);
                        optimistic_priorities[action_index] =
                            optimistic_score /
                            static_cast<double>(addition_count);
                }
                auto priority_better =
                    [&](std::size_t lhs, std::size_t rhs) {
                        const double lhs_priority =
                            conditioned_priorities[lhs];
                        const double rhs_priority =
                            conditioned_priorities[rhs];
                        if (lhs_priority != rhs_priority) {
                            return lhs_priority > rhs_priority;
                        }
                        if (actions[lhs].local_gain !=
                            actions[rhs].local_gain) {
                            return actions[lhs].local_gain >
                                   actions[rhs].local_gain;
                        }
                        return actions[lhs].anchors <
                               actions[rhs].anchors;
                    };

                std::map<int, std::vector<std::size_t>>
                    source_rankings;
                std::map<int, std::vector<std::size_t>>
                    static_source_rankings;
                for (std::size_t index : action_order) {
                    source_rankings[
                        actions[index].source_group]
                        .push_back(index);
                    static_source_rankings[
                        actions[index].source_group]
                        .push_back(index);
                }
                for (auto& source : source_rankings) {
                    std::sort(
                        source.second.begin(),
                        source.second.end(),
                        priority_better);
                    for (std::size_t rank = 0;
                         rank < source.second.size();
                         ++rank) {
                        action_source_rank[source.second[rank]] = rank;
                    }
                }
                auto static_better =
                    [&](std::size_t lhs, std::size_t rhs) {
                        if (optimistic_priorities[lhs] !=
                            optimistic_priorities[rhs]) {
                            return optimistic_priorities[lhs] >
                                   optimistic_priorities[rhs];
                        }
                        if (actions[lhs].local_gain !=
                            actions[rhs].local_gain) {
                            return actions[lhs].local_gain >
                                   actions[rhs].local_gain;
                        }
                        return actions[lhs].anchors <
                               actions[rhs].anchors;
                    };
                for (auto& source : static_source_rankings) {
                    std::sort(
                        source.second.begin(),
                        source.second.end(),
                        static_better);
                    for (std::size_t rank = 0;
                         rank < source.second.size();
                         ++rank) {
                        action_static_rank[source.second[rank]] = rank;
                    }
                }

                // Exploit the best conditioned priorities while reserving
                // half of the exact pool for logarithmic and quantile probes
                // over the complete ranking.  This makes a low proxy rank a
                // scheduling disadvantage, not a hard prune.
                if (static_cast<int>(action_order.size()) >
                    options_.exact_action_limit) {
                    const std::size_t limit =
                        static_cast<std::size_t>(
                            options_.exact_action_limit);

                    // The first pass is a fair pilot.  Afterwards, the source
                    // that produced the last exact global improvement gets
                    // 75% of the work budget.  All other sources retain a
                    // deterministic exploration floor, so a stale winner
                    // cannot permanently suppress a newly useful family.
                    // This is an online scheduling policy, not a candidate
                    // prune: every archive remains available in every pass.
                    std::map<int, std::size_t> source_quota;
                    const std::size_t source_count =
                        source_rankings.size();
                    std::size_t assigned = 0;
                    const bool preferred_is_available =
                        source_rankings.find(preferred_source) !=
                        source_rankings.end();
                    if (!preferred_is_available) {
                        const std::size_t base =
                            limit / std::max<std::size_t>(
                                1, source_count);
                        for (const auto& source : source_rankings) {
                            const std::size_t quota = std::min(
                                base, source.second.size());
                            source_quota[source.first] = quota;
                            assigned += quota;
                        }
                    } else {
                        const std::size_t preferred_target =
                            std::max<std::size_t>(
                                1, 3 * limit / 4);
                        const std::size_t exploration_budget =
                            limit - preferred_target;
                        const std::size_t other_count =
                            source_count > 1 ? source_count - 1 : 0;
                        for (const auto& source : source_rankings) {
                            std::size_t target = preferred_target;
                            if (source.first != preferred_source) {
                                target = other_count == 0 ? 0 :
                                    exploration_budget / other_count;
                            }
                            const std::size_t quota = std::min(
                                target, source.second.size());
                            source_quota[source.first] = quota;
                            assigned += quota;
                        }
                    }
                    // Rounding and exhausted small sources leave spare work.
                    // Redistribute it without changing the exploration rule.
                    while (assigned < limit) {
                        bool expanded = false;
                        for (const auto& source :
                             source_rankings) {
                            std::size_t& quota =
                                source_quota[source.first];
                            if (quota >= source.second.size()) {
                                continue;
                            }
                            ++quota;
                            ++assigned;
                            expanded = true;
                            if (assigned == limit) break;
                        }
                        if (!expanded) break;
                    }

                    auto diversified_prefix =
                        [](const std::vector<std::size_t>& ranking,
                           std::size_t quota) {
                            if (ranking.size() <= quota) {
                                return ranking;
                            }
                            std::vector<std::size_t> selected;
                            selected.reserve(quota);
                            std::unordered_set<std::size_t>
                                selected_ranks;
                            auto select_rank =
                                [&](std::size_t rank) {
                                    if (rank >= ranking.size() ||
                                        selected.size() >= quota ||
                                        !selected_ranks
                                             .insert(rank).second) {
                                        return false;
                                    }
                                    selected.push_back(
                                        ranking[rank]);
                                    return true;
                                };

                            // A fixed infinite schedule makes exact pools
                            // nested: increasing quota can only add trials.
                            // Equal lanes exploit the ranking head, probe
                            // logarithmic depths, and follow a base-2
                            // low-discrepancy sequence over the whole archive.
                            // Deep proxy ranks have repeatedly contained
                            // exact winners, so exploration is not treated as
                            // a small afterthought.
                            std::size_t head_rank = 0;
                            std::size_t logarithmic_rank = 16;
                            std::size_t van_der_corput_index = 1;
                            auto select_head = [&]() {
                                while (head_rank < ranking.size()) {
                                    if (select_rank(head_rank++)) {
                                        return true;
                                    }
                                }
                                return false;
                            };
                            auto select_logarithmic = [&]() {
                                while (logarithmic_rank <
                                       ranking.size()) {
                                    const std::size_t current =
                                        logarithmic_rank;
                                    logarithmic_rank =
                                        current +
                                        std::max<std::size_t>(
                                            1, current / 2);
                                    if (select_rank(current)) {
                                        return true;
                                    }
                                }
                                return false;
                            };
                            auto radical_inverse_base_two =
                                [](std::size_t index) {
                                    double value = 0.0;
                                    double place = 0.5;
                                    while (index != 0) {
                                        if (index & 1U) value += place;
                                        index >>= 1U;
                                        place *= 0.5;
                                    }
                                    return value;
                                };
                            auto select_global = [&]() {
                                for (std::size_t attempts = 0;
                                     attempts < ranking.size();
                                     ++attempts) {
                                    const double quantile =
                                        radical_inverse_base_two(
                                            van_der_corput_index++);
                                    const std::size_t rank =
                                        std::min(
                                            ranking.size() - 1,
                                            static_cast<std::size_t>(
                                                quantile *
                                                ranking.size()));
                                    if (select_rank(rank)) return true;
                                }
                                return false;
                            };

                            for (std::size_t slot = 0;
                                 selected.size() < quota;
                                 ++slot) {
                                bool inserted = false;
                                if (slot % 3 == 1) {
                                    inserted = select_logarithmic();
                                } else if (slot % 3 == 2) {
                                    inserted = select_global();
                                } else {
                                    inserted = select_head();
                                }
                                if (!inserted && !select_head()) break;
                            }
                            return selected;
                        };

                    action_order.clear();
                    action_order.reserve(limit);
                    for (const auto& source : source_rankings) {
                        const std::size_t quota =
                            source_quota[source.first];
                        std::vector<std::size_t> conditioned =
                            diversified_prefix(
                                source.second,
                                quota);
                        std::vector<std::size_t> structural =
                            diversified_prefix(
                                static_source_rankings[
                                    source.first],
                                quota);

                        // Asking each view for `quota` candidates lets the
                        // dual policy skip duplicates without reducing this
                        // source's work allocation.
                        std::unordered_set<std::size_t> selected;
                        std::size_t conditioned_position = 0;
                        std::size_t structural_position = 0;
                        while (selected.size() < quota &&
                               (conditioned_position <
                                    conditioned.size() ||
                                structural_position <
                                    structural.size())) {
                            const bool use_conditioned =
                                options_.ranking_policy !=
                                    AdaptiveRankingPolicy::
                                        StructuralOnly;
                            const bool use_structural =
                                options_.ranking_policy !=
                                    AdaptiveRankingPolicy::
                                        ConditionedOnly;
                            if (use_conditioned &&
                                conditioned_position <
                                    conditioned.size()) {
                                const std::size_t index =
                                    conditioned[
                                        conditioned_position++];
                                if (selected.insert(index).second) {
                                    action_ranking_view[index] = 0;
                                    action_order.push_back(index);
                                }
                            }
                            if (selected.size() == quota) break;
                            if (use_structural &&
                                structural_position <
                                    structural.size()) {
                                const std::size_t index =
                                    structural[
                                        structural_position++];
                                if (selected.insert(index).second) {
                                    action_ranking_view[index] = 1;
                                    action_order.push_back(index);
                                }
                            }
                        }
                    }
                } else {
                    action_order.clear();
                    for (const auto& source : source_rankings) {
                        action_order.insert(
                            action_order.end(),
                            source.second.begin(),
                            source.second.end());
                    }
                }
            } else if (
                static_cast<int>(action_order.size()) >
                options_.exact_action_limit) {
                action_order.resize(options_.exact_action_limit);
            }

            // Indices preserve the full archive while exposing only the
            // current pass's conditioned, work-bounded exact trial family.
            std::vector<const AdaptiveAnchorAction*> pass_actions;
            pass_actions.reserve(action_order.size());
            for (std::size_t index : action_order) {
                pass_actions.push_back(&actions[index]);
            }

            struct Trial {
                bool valid = false;
                std::vector<int> anchors;
                std::vector<int> additions;
                std::vector<int> removals;
                GainEvaluation evaluation;
            };
            std::vector<Trial> trials(pass_actions.size());

            auto build_budget_neutral_trial =
                [&](const std::vector<int>& required,
                    const AdaptiveAnchorAction* action) {
                    Trial trial;
                    for (int edge : required) {
                        if (current_anchor_set.find(edge) ==
                            current_anchor_set.end()) {
                            trial.additions.push_back(edge);
                        }
                    }
                    if (trial.additions.empty() ||
                        trial.additions.size() > budget) {
                        return trial;
                    }

                    const std::vector<std::size_t> removal_order =
                        removal_order_for_action(action);
                    for (std::size_t weak_index : removal_order) {
                        const int edge = result.anchors[weak_index];
                        if (std::binary_search(
                                required.begin(),
                                required.end(),
                                edge)) {
                            continue;
                        }
                        trial.removals.push_back(edge);
                        if (trial.removals.size() ==
                            trial.additions.size()) {
                            break;
                        }
                    }
                    if (trial.removals.size() !=
                        trial.additions.size()) {
                        return Trial{};
                    }

                    std::unordered_set<int> removed(
                        trial.removals.begin(),
                        trial.removals.end());
                    trial.anchors.reserve(budget);
                    for (int edge : result.anchors) {
                        if (removed.find(edge) == removed.end()) {
                            trial.anchors.push_back(edge);
                        }
                    }
                    trial.anchors.insert(
                        trial.anchors.end(),
                        trial.additions.begin(),
                        trial.additions.end());
                    if (trial.anchors.size() != budget) {
                        return Trial{};
                    }
                    trial.valid = true;
                    return trial;
                };

            const auto singleton_batch_start =
                std::chrono::steady_clock::now();
#pragma omp parallel for schedule(dynamic) num_threads(options_.threads)
            for (std::size_t action_index = 0;
                 action_index < pass_actions.size(); ++action_index) {
                const AdaptiveAnchorAction& action =
                    *pass_actions[action_index];
                Trial trial =
                    build_budget_neutral_trial(
                        action.anchors, &action);
                if (!trial.valid) continue;
                trial.evaluation =
                    simulator.evaluate(trial.anchors);
                trials[action_index] = std::move(trial);
            }
            const long long singleton_batch_microseconds =
                std::max<long long>(
                    1,
                    std::chrono::duration_cast<
                        std::chrono::microseconds>(
                        std::chrono::steady_clock::now() -
                        singleton_batch_start).count());
            result.exact_evaluations +=
                static_cast<int>(pass_actions.size());

            int best_index = -1;
            long long best_gain = result.evaluation.total_gain;
            std::size_t valid_singleton_trials = 0;
            for (std::size_t i = 0; i < trials.size(); ++i) {
                if (!trials[i].valid) continue;
                ++valid_singleton_trials;
                if (trials[i].evaluation.total_gain > best_gain) {
                    best_gain = trials[i].evaluation.total_gain;
                    best_index = static_cast<int>(i);
                }
            }

            Trial accepted;
            bool has_accepted_trial = false;
            int accepted_component = -1;
            int accepted_source = 0;
            std::size_t accepted_source_rank = 0;
            int accepted_view = 0;
            int accepted_action_count = 1;

            auto record_action_metadata =
                [&](std::size_t pass_index) {
                    const AdaptiveAnchorAction* action =
                        pass_actions[pass_index];
                    accepted_component = action->component_id;
                    accepted_source = action->source_group;
                    const std::size_t archive_index =
                        static_cast<std::size_t>(
                            action - actions.data());
                    accepted_view =
                        action_ranking_view[archive_index];
                    accepted_source_rank =
                        accepted_view == 1
                            ? action_static_rank[archive_index]
                            : action_source_rank[archive_index];
                };

            if (best_index >= 0) {
                // Keep the scalar-only trial available as a seed for the
                // first-pass lookahead below.
                accepted = trials[best_index];
                has_accepted_trial = true;
                record_action_metadata(
                    static_cast<std::size_t>(best_index));
            }
            if (options_.enable_endogenous_neighborhood_search &&
                !pass_actions.empty() &&
                valid_singleton_trials > 0) {
                const long long elapsed_before_planning =
                    std::chrono::duration_cast<
                        std::chrono::microseconds>(
                        std::chrono::steady_clock::now() -
                        start).count();
                long long remaining_microseconds =
                    std::numeric_limits<long long>::max();
                if (options_.max_elapsed_microseconds > 0) {
                    remaining_microseconds =
                        options_.max_elapsed_microseconds -
                        elapsed_before_planning;
                    if (remaining_microseconds <= 0) {
                        result.stopped_by_time_budget = true;
                    }
                }

                if (remaining_microseconds > 0) {
                    // The proposal count is a time/work decision, not a
                    // cardinality decision.  Throughput of the immediately
                    // preceding exact singleton batch predicts how many
                    // arbitrary-size exchanges fit safely before the
                    // deadline.  A productive singleton reserves more time
                    // for later incumbent-conditioned passes; a stalled pass
                    // spends more of the remaining time crossing the valley.
                    std::size_t exact_work_limit =
                        options_.endogenous_exact_work_limit;
                    if (options_.max_elapsed_microseconds > 0) {
                        const long double usable_fraction =
                            best_index < 0 ? 0.80L : 0.45L;
                        const long double predicted =
                            usable_fraction *
                            static_cast<long double>(
                                remaining_microseconds) *
                            static_cast<long double>(
                                valid_singleton_trials) /
                            static_cast<long double>(
                                singleton_batch_microseconds);
                        const std::size_t time_safe_work =
                            std::max<std::size_t>(
                                1,
                                static_cast<std::size_t>(
                                    std::floor(
                                        std::max<long double>(
                                            0.0L,
                                            predicted))));
                        if (exact_work_limit == 0) {
                            exact_work_limit =
                                time_safe_work;
                        } else {
                            exact_work_limit =
                                std::min(
                                    exact_work_limit,
                                    time_safe_work);
                        }
                    }

                    std::vector<EndogenousActionView> action_views;
                    action_views.reserve(pass_actions.size());
                    for (std::size_t pass_index = 0;
                         pass_index < pass_actions.size();
                         ++pass_index) {
                        const AdaptiveAnchorAction& action =
                            *pass_actions[pass_index];
                        long double residual_revenue =
                            static_cast<long double>(
                                std::max<long long>(
                                    0, action.local_gain));
                        const std::vector<int>* coverage_features =
                            action.certified_follower_sample.empty()
                                ? &action.local_followers
                                : &action
                                      .certified_follower_sample;

                        if (action.certified_gain_lower_bound > 0 &&
                            action.certificate_target_trussness > 0 &&
                            !action.certified_follower_sample.empty()) {
                            std::size_t uncovered = 0;
                            for (int follower :
                                 action.certified_follower_sample) {
                                if (follower < 0 ||
                                    follower >=
                                        static_cast<int>(
                                            result.evaluation
                                                .trussness_after
                                                .size()) ||
                                    result.evaluation
                                            .trussness_after[follower] <
                                        action
                                            .certificate_target_trussness) {
                                    ++uncovered;
                                }
                            }
                            residual_revenue =
                                static_cast<long double>(
                                    action
                                        .certified_gain_lower_bound) *
                                static_cast<long double>(uncovered) /
                                static_cast<long double>(
                                    action
                                        .certified_follower_sample
                                        .size());
                            coverage_features =
                                &action.certified_follower_sample;
                        } else if (
                            action.core_trussness > 0 &&
                            !action.local_followers.empty() &&
                            result.evaluation
                                    .trussness_after.size() ==
                                static_cast<std::size_t>(graph.m)) {
                            // Original HG actions do not carry a formal
                            // suffix certificate.  Condition their measured
                            // local revenue by the fraction of followers not
                            // already promoted to the action's next level.
                            std::size_t uncovered = 0;
                            const int target =
                                action.core_trussness + 1;
                            for (int follower :
                                 action.local_followers) {
                                if (follower < 0 ||
                                    follower >= graph.m ||
                                    result.evaluation
                                            .trussness_after[follower] <
                                        target) {
                                    ++uncovered;
                                }
                            }
                            residual_revenue *=
                                static_cast<long double>(uncovered) /
                                static_cast<long double>(
                                    action.local_followers.size());
                        }

                        // Definition 4 excludes selected anchors from the
                        // gain sum.  Charge promotion already carried by a
                        // newly selected edge before the destroy cost is
                        // considered.
                        for (int edge : action.anchors) {
                            if (current_anchor_set.find(edge) !=
                                    current_anchor_set.end() ||
                                edge < 0 || edge >= graph.m ||
                                edge >= static_cast<int>(
                                    result.evaluation
                                        .trussness_after.size())) {
                                continue;
                            }
                            residual_revenue -=
                                static_cast<long double>(
                                    std::max(
                                        0,
                                        result.evaluation
                                                .trussness_after[edge] -
                                            graph.trussness[edge]));
                        }

                        // Reconstruct a second, incumbent-conditioned
                        // revenue estimate from the exact singleton trial:
                        // exact net change + the same exact one-anchor
                        // destroy-cost proxy used by the planner.  This lets
                        // an exact near miss seed a joint cascade even when
                        // its original follower sample is already covered.
                        // It changes proposal order only; the complete union
                        // must still pass exact validation.
                        if (trials[pass_index].valid) {
                            const std::size_t additions =
                                trials[pass_index]
                                    .additions.size();
                            std::size_t removed = 0;
                            long double destroy_cost = 0.0L;
                            for (std::size_t weak_index :
                                 weak_order) {
                                if (std::binary_search(
                                        action.anchors.begin(),
                                        action.anchors.end(),
                                        result.anchors[
                                            weak_index])) {
                                    continue;
                                }
                                destroy_cost +=
                                    static_cast<long double>(
                                        removal_loss[
                                            weak_index]);
                                if (++removed == additions) {
                                    break;
                                }
                            }
                            if (removed == additions) {
                                const long double exact_revenue =
                                    static_cast<long double>(
                                        trials[pass_index]
                                                .evaluation
                                                .total_gain -
                                            result.evaluation
                                                .total_gain) +
                                    destroy_cost;
                                residual_revenue =
                                    std::max(
                                        residual_revenue,
                                        exact_revenue);
                            }
                        }

                        EndogenousActionView view;
                        view.action_index = pass_index;
                        view.anchors = &action.anchors;
                        view.coverage_features =
                            coverage_features;
                        view.residual_revenue =
                            std::max<long double>(
                                0.0L, residual_revenue);
                        view.source_group =
                            action.source_group;
                        action_views.push_back(view);
                    }

                    // Every valid exact singleton is a possible starting
                    // state.  Ordering only affects deterministic proposal
                    // generation; unlike the previous beam, no fixed number
                    // of seeds can exclude a combination family.
                    std::vector<std::size_t> seed_order;
                    seed_order.reserve(valid_singleton_trials);
                    for (std::size_t index = 0;
                         index < trials.size();
                         ++index) {
                        if (trials[index].valid) {
                            seed_order.push_back(index);
                        }
                    }
                    std::sort(
                        seed_order.begin(),
                        seed_order.end(),
                        [&](std::size_t lhs,
                            std::size_t rhs) {
                            if (trials[lhs]
                                    .evaluation.total_gain !=
                                trials[rhs]
                                    .evaluation.total_gain) {
                                return trials[lhs]
                                           .evaluation.total_gain >
                                       trials[rhs]
                                           .evaluation.total_gain;
                            }
                            return pass_actions[lhs]->anchors <
                                   pass_actions[rhs]->anchors;
                        });

                    EndogenousCardinalityOptions planner_options;
                    planner_options.maximum_exact_proposals =
                        exact_work_limit;
                    if (options_.max_elapsed_microseconds > 0) {
                        planner_options
                            .maximum_planning_microseconds =
                            std::max<long long>(
                                1000,
                                static_cast<long long>(
                                    0.18 *
                                    remaining_microseconds));
                    }
                    const std::vector<
                        EndogenousNeighborhoodProposal> proposals =
                        EndogenousCardinalityPlanner(
                            planner_options).plan(
                                result.anchors,
                                action_views,
                                removal_loss,
                                weak_order,
                                budget,
                                seed_order);
                    result.endogenous_exact_proposals +=
                        proposals.size();
                    for (const auto& proposal : proposals) {
                        result.largest_proposed_action_count =
                            std::max(
                                result
                                    .largest_proposed_action_count,
                                proposal.action_indices.size());
                        result.largest_proposed_anchor_exchange =
                            std::max(
                                result
                                    .largest_proposed_anchor_exchange,
                                proposal.addition_count);
                    }

                    std::vector<Trial> neighborhood_trials(
                        proposals.size());
                    for (std::size_t index = 0;
                         index < proposals.size();
                         ++index) {
                        neighborhood_trials[index] =
                            build_budget_neutral_trial(
                                proposals[index]
                                    .required_anchors,
                                nullptr);
                    }
#pragma omp parallel for schedule(dynamic) num_threads(options_.threads)
                    for (std::size_t index = 0;
                         index < neighborhood_trials.size();
                         ++index) {
                        if (!neighborhood_trials[index].valid) {
                            continue;
                        }
                        neighborhood_trials[index].evaluation =
                            simulator.evaluate(
                                neighborhood_trials[index]
                                    .anchors);
                    }
                    result.exact_evaluations +=
                        static_cast<int>(
                            neighborhood_trials.size());
                    result.bundle_exact_evaluations +=
                        static_cast<int>(
                            neighborhood_trials.size());

                    int best_neighborhood = -1;
                    long long best_neighborhood_gain =
                        has_accepted_trial
                            ? accepted.evaluation.total_gain
                            : result.evaluation.total_gain;
                    for (std::size_t index = 0;
                         index < neighborhood_trials.size();
                         ++index) {
                        if (!neighborhood_trials[index].valid) {
                            continue;
                        }
                        if (neighborhood_trials[index]
                                .evaluation.total_gain >
                            best_neighborhood_gain) {
                            best_neighborhood_gain =
                                neighborhood_trials[index]
                                    .evaluation.total_gain;
                            best_neighborhood =
                                static_cast<int>(index);
                        }
                    }

                    if (best_neighborhood >= 0) {
                        const std::size_t winner_index =
                            static_cast<std::size_t>(
                                best_neighborhood);
                        const EndogenousNeighborhoodProposal&
                            winner =
                                proposals[winner_index];
                        accepted = std::move(
                            neighborhood_trials[
                                winner_index]);
                        has_accepted_trial = true;
                        accepted_action_count =
                            static_cast<int>(
                                winner.action_indices.size());

                        // Attribute the exchange to its strongest exact
                        // singleton constituent for online source
                        // scheduling; the accepted object is still the
                        // complete arbitrary-cardinality union.
                        std::size_t metadata_action =
                            winner.action_indices.front();
                        for (std::size_t action_index :
                             winner.action_indices) {
                            if (trials[action_index]
                                    .evaluation.total_gain >
                                trials[metadata_action]
                                    .evaluation.total_gain) {
                                metadata_action = action_index;
                            }
                        }
                        record_action_metadata(metadata_action);
                        ++result.accepted_bundles;
                        result.largest_accepted_action_count =
                            std::max(
                                result
                                    .largest_accepted_action_count,
                                winner.action_indices.size());
                        result.largest_accepted_anchor_exchange =
                            std::max(
                                result
                                    .largest_accepted_anchor_exchange,
                                accepted.additions.size());
                    }
                }
            }

            if (!has_accepted_trial) break;

            AdaptivePortfolioExchange exchange;
            exchange.component_id = accepted_component;
            exchange.source_group = accepted_source;
            exchange.source_rank = accepted_source_rank;
            exchange.ranking_view = accepted_view;
            exchange.action_count = accepted_action_count;
            exchange.added_anchors =
                std::move(accepted.additions);
            exchange.removed_anchors =
                std::move(accepted.removals);
            exchange.gain_before = result.evaluation.total_gain;
            exchange.gain_after =
                accepted.evaluation.total_gain;
            result.anchors = std::move(accepted.anchors);
            // Parallel trials retain only scalar scores.  Preserve the full
            // per-edge trussness state for the single accepted incumbent so
            // the next pass can rank certificate coverage correctly.
            result.evaluation =
                simulator.evaluate(result.anchors, true);
            ++result.exact_evaluations;
            preferred_source = exchange.source_group;
            result.exchanges.push_back(std::move(exchange));
        }

        const auto finish = std::chrono::steady_clock::now();
        result.elapsed_microseconds =
            std::chrono::duration_cast<std::chrono::microseconds>(
                finish - start).count();
        return result;
    }

private:
    AdaptivePortfolioOptions options_;

    static std::vector<int> unique_in_order(
        const Graph& graph,
        const std::vector<int>& anchors) {
        std::vector<int> result;
        std::unordered_set<int> seen;
        result.reserve(anchors.size());
        for (int edge : anchors) {
            if (edge < 0 || edge >= graph.m) {
                throw std::out_of_range(
                    "anchor edge id is outside the graph");
            }
            if (seen.insert(edge).second) result.push_back(edge);
        }
        return result;
    }
};

}  // namespace atr
