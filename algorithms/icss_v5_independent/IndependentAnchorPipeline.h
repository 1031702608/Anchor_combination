#pragma once

// End-to-end independent ATR anchor selection.
//
// This pipeline never receives, computes, or compares against a PGAS anchor
// set.  It starts from the empty set and runs three independent proposal
// sources on the original graph:
//
//   0. arbitrary-arity canonical peeling-suffix certificates;
//   1. critical-gate / local residual-closure actions;
//   3. one unconditioned global singleton marginal probe.
//
// IndependentPortfolioConstructor unions these actions into complete
// full-budget solutions and chooses an exact winner.  The ordinary portfolio
// optimizer then improves that self-constructed incumbent through exact,
// budget-neutral adaptive exchanges.  The singleton probe is implemented by
// IndependentMarginalActionMiner: it uses only the generic structural
// follower enumerator and never calls a PGAS selection routine.

#include <algorithm>
#include <chrono>
#include <future>
#include <iomanip>
#include <memory>
#include <ostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "AdaptiveActionSelector.h"
#include "AdaptivePortfolioOptimizer.h"
#include "CanonicalSuffixActionSelector.h"
#include "IncumbentResidualActionGenerator.h"
#include "IndependentPortfolioConstructor.h"
#include "IndependentMarginalActionMiner.h"
#include "TrussGainEvaluator.h"
#include "algorithms.h"

namespace atr {

struct IndependentAnchorOptions {
    int budget = 100;
    int threads = 8;
    int discovery_threads = 8;
    std::string ablation_profile = "full";

    bool enable_canonical_actions = true;
    bool enable_local_actions = false;
    bool enable_initial_singleton_probe = true;
    bool enable_initial_refinement = false;
    bool enable_global_recenter = true;
    bool enable_residual_regeneration = false;

    int original_component_limit = 64;
    int canonical_peeling_orders = 3;
    std::size_t canonical_archive_capacity = 32768;
    std::size_t canonical_follower_sample_size = 64;

    std::size_t singleton_candidate_capacity = 1024;
    std::size_t singleton_follower_sample_size = 64;

    std::size_t construction_exact_work_limit = 48;
    std::size_t construction_seeds_per_source_view = 2;
    std::size_t construction_elite_start_limit = 4;
    // The exact-greedy prefix lane is retained for ablation only.  On the
    // first equal-time probes it consumed measurable construction time
    // without changing the final exact incumbent, so production `full`
    // keeps the cheaper structural singleton lane.
    bool enable_independent_greedy_fill = false;
    bool enable_elite_lookahead = false;

    int refinement_exact_action_limit = 72;
    int refinement_passes = 12;
    int removal_refresh_interval = 2;

    std::size_t recenter_candidate_capacity = 512;
    std::size_t recenter_follower_sample_size = 64;
    int recenter_exact_action_limit = 96;

    int residual_component_work_limit = 16;
    int residual_action_work_limit = 96;
    int residual_exact_action_limit = 96;

    // After the parallel discovery phase, construction and refinement share
    // this fraction of that measured phase.  This is self-timed and does not
    // read PGAS runtime.  Exact OpenMP batches may cross the soft boundary.
    double post_discovery_time_fraction = 24.00;

    // Experimental equal-time ablations may provide a fixed end-to-end
    // selection allowance.  Zero keeps the fully self-timed production
    // policy above.  This is never populated from a PGAS result.
    long long total_selection_budget_microseconds_override = 0;
};

struct IndependentAnchorResult {
    std::vector<AdaptiveAnchorAction> canonical_actions;
    std::vector<AdaptiveAnchorAction> original_actions;
    std::vector<AdaptiveAnchorAction> singleton_actions;
    std::vector<AdaptiveAnchorAction> residual_actions;
    CanonicalSuffixStats canonical_stats;
    IndependentConstructionResult construction;
    AdaptivePortfolioResult refined;

    int singleton_probe_winner = -1;
    int singleton_probe_winner_marginal = 0;
    long long canonical_discovery_microseconds = 0;
    long long original_discovery_microseconds = 0;
    long long singleton_probe_microseconds = 0;
    std::size_t independent_marginal_probe_calls = 0;
    std::size_t independent_marginal_probe_tasks = 0;
    std::size_t independent_marginal_positive_candidates = 0;
    long long parallel_phase_microseconds = 0;
    long long post_discovery_budget_microseconds = 0;
    long long refinement_budget_microseconds = 0;
    long long recenter_mining_microseconds = 0;
    long long recenter_refinement_microseconds = 0;
    int recenter_rounds = 0;
    int accepted_recenter_rounds = 0;
    int elite_lookahead_trials = 0;
    int selected_elite_start = 0;
    long long selected_elite_start_gain = 0;
    long long elite_lookahead_mining_microseconds = 0;
    long long elite_lookahead_refinement_microseconds = 0;
    std::size_t residual_component_count = 0;
    long long residual_generation_microseconds = 0;
    long long residual_refinement_microseconds = 0;
    bool residual_attempted = false;
    bool residual_accepted = false;
    long long total_selection_microseconds = 0;
};

class IndependentAnchorPipeline {
public:
    explicit IndependentAnchorPipeline(
        IndependentAnchorOptions options = {})
        : options_(options) {}

    IndependentAnchorResult run(
        const Graph& original) const {
        if (options_.budget < 0) {
            throw std::invalid_argument(
                "independent anchor budget must be nonnegative");
        }
        if (options_.threads <= 0 ||
            options_.discovery_threads <= 0) {
            throw std::invalid_argument(
                "independent thread counts must be positive");
        }

        const auto total_start =
            std::chrono::steady_clock::now();
        IndependentAnchorResult result;

        Graph discovery_work = original;
        const auto parallel_start =
            std::chrono::steady_clock::now();

        auto simulator_future = std::async(
            std::launch::async,
            [&original]() {
                return std::make_unique<
                    ExactTrussSimulator>(original);
            });

        struct DiscoveryOutput {
            std::vector<AdaptiveAnchorAction> canonical;
            std::vector<AdaptiveAnchorAction> original;
            CanonicalSuffixStats canonical_stats;
            long long canonical_microseconds = 0;
            long long original_microseconds = 0;
        };
        auto discovery_future = std::async(
            std::launch::async,
            [&, discovery_work =
                    std::move(discovery_work)]() mutable {
                DiscoveryOutput output;
                if (!options_.enable_canonical_actions &&
                    !options_.enable_local_actions) {
                    return output;
                }
                Marks::init(discovery_work.m + 10);
                cid = 1;
                const auto components =
                    find_component(discovery_work);

                if (options_.enable_canonical_actions) {
                    CanonicalSuffixOptions canonical_options;
                    canonical_options.budget = options_.budget;
                    canonical_options.peeling_orders =
                        options_.canonical_peeling_orders;
                    canonical_options.archive_capacity =
                        options_.canonical_archive_capacity;
                    canonical_options.follower_sample_size =
                        options_.canonical_follower_sample_size;
                    canonical_options.minimum_components = 0;
                    const auto canonical_start =
                        std::chrono::steady_clock::now();
                    CanonicalSuffixResult certified =
                        CanonicalSuffixActionSelector(
                            canonical_options).select(
                                discovery_work, components);
                    output.canonical_microseconds =
                        elapsed_since(canonical_start);
                    output.canonical_stats = certified.stats;
                    output.canonical.reserve(
                        certified.actions.size());
                    for (const auto& certificate :
                         certified.actions) {
                        AdaptiveAnchorAction action =
                            to_adaptive_action(certificate);
                        action.source_group = 0;
                        output.canonical.push_back(
                            std::move(action));
                    }
                }

                if (options_.enable_local_actions) {
                    AdaptiveActionOptions original_options;
                    original_options.threads =
                        options_.discovery_threads;
                    original_options.component_limit =
                        options_.original_component_limit;
                    const auto original_start =
                        std::chrono::steady_clock::now();
                    output.original =
                        AdaptiveActionSelector(
                            original_options).select(
                                discovery_work, components);
                    output.original_microseconds =
                        elapsed_since(original_start);
                    for (auto& action : output.original) {
                        action.source_group = 1;
                    }
                }
                return output;
            });

        auto singleton_future = std::async(
            std::launch::async,
            [&]() {
                if (!options_
                         .enable_initial_singleton_probe) {
                    return IndependentMarginalMinerResult{};
                }
                IndependentMarginalMinerOptions options;
                options.threads = options_.threads;
                options.candidate_capacity =
                    options_.singleton_candidate_capacity;
                options.follower_sample_capacity =
                    options_.singleton_follower_sample_size;
                options.source_group = 3;
                // The independent miner owns its isolated graph copy.
                return IndependentMarginalActionMiner(options).mine(
                    original, {});
            });

        DiscoveryOutput discovery =
            discovery_future.get();
        IndependentMarginalMinerResult singleton =
            singleton_future.get();
        std::unique_ptr<ExactTrussSimulator> simulator =
            simulator_future.get();
        result.parallel_phase_microseconds =
            elapsed_since(parallel_start);

        result.canonical_actions =
            std::move(discovery.canonical);
        result.original_actions =
            std::move(discovery.original);
        result.canonical_stats =
            discovery.canonical_stats;
        result.canonical_discovery_microseconds =
            discovery.canonical_microseconds;
        result.original_discovery_microseconds =
            discovery.original_microseconds;
        result.singleton_actions =
            std::move(singleton.actions);
        result.singleton_probe_winner =
            singleton.greedy_winner;
        result.singleton_probe_winner_marginal =
            singleton.greedy_winner_marginal;
        result.singleton_probe_microseconds =
            singleton.elapsed_microseconds;
        if (options_.enable_initial_singleton_probe) {
            ++result.independent_marginal_probe_calls;
        }
        result.independent_marginal_probe_tasks +=
            singleton.scanned_component_edge_tasks;
        result.independent_marginal_positive_candidates +=
            singleton.positive_candidate_count;

        std::vector<AdaptiveAnchorAction> all_actions;
        all_actions.reserve(
            result.canonical_actions.size() +
            result.original_actions.size() +
            result.singleton_actions.size());
        all_actions.insert(
            all_actions.end(),
            result.canonical_actions.begin(),
            result.canonical_actions.end());
        all_actions.insert(
            all_actions.end(),
            result.original_actions.begin(),
            result.original_actions.end());
        all_actions.insert(
            all_actions.end(),
            result.singleton_actions.begin(),
            result.singleton_actions.end());

        if (options_
                .total_selection_budget_microseconds_override >
            0) {
            result.post_discovery_budget_microseconds =
                std::max<long long>(
                    100000,
                    options_
                            .total_selection_budget_microseconds_override -
                        elapsed_since(total_start));
        } else {
            result.post_discovery_budget_microseconds =
                std::max<long long>(
                    100000,
                    static_cast<long long>(
                        options_.post_discovery_time_fraction *
                        static_cast<double>(
                            result.parallel_phase_microseconds)));
        }

        IndependentConstructionOptions construction_options;
        construction_options.budget = options_.budget;
        construction_options.threads = options_.threads;
        construction_options.maximum_exact_trials =
            options_.construction_exact_work_limit;
        construction_options.seeds_per_source_and_view =
            options_.construction_seeds_per_source_view;
        construction_options.retained_elite_starts =
            options_.construction_elite_start_limit;
        construction_options.enable_exact_greedy_lane =
            options_.enable_independent_greedy_fill;
        construction_options.maximum_planning_microseconds =
            std::max<long long>(
                10000,
                result.post_discovery_budget_microseconds / 4);
        result.construction =
            IndependentPortfolioConstructor(
                construction_options).construct(
                    original,
                    all_actions,
                    *simulator);

        const long long remaining_after_construction =
            std::max<long long>(
                0,
                result.post_discovery_budget_microseconds -
                    result.construction.elapsed_microseconds);
        result.refinement_budget_microseconds =
            std::min(
                remaining_after_construction,
                std::max<long long>(
                    1,
                    result.post_discovery_budget_microseconds /
                        4));

        if (options_.enable_initial_refinement &&
            result.refinement_budget_microseconds > 0 &&
            !result.construction.anchors.empty()) {
            AdaptivePortfolioOptions refinement_options;
            refinement_options.threads = options_.threads;
            refinement_options.max_passes =
                options_.refinement_passes;
            refinement_options.exact_action_limit =
                options_.refinement_exact_action_limit;
            refinement_options.condition_on_incumbent = true;
            refinement_options.removal_refresh_interval =
                options_.removal_refresh_interval;
            refinement_options.max_elapsed_microseconds =
                result.refinement_budget_microseconds;
            refinement_options.ranking_policy =
                AdaptiveRankingPolicy::DualView;
            refinement_options
                .enable_endogenous_neighborhood_search = true;
            result.refined =
                AdaptivePortfolioOptimizer(
                    refinement_options).optimize(
                        original,
                        result.construction.anchors,
                        all_actions,
                        &result.construction.evaluation,
                        simulator.get());
        } else {
            result.refined.anchors =
                result.construction.anchors;
            result.refined.evaluation =
                result.construction.evaluation;
            result.refined.stopped_by_time_budget =
                result.refinement_budget_microseconds == 0;
        }

        auto remaining_post_discovery_time =
            [&]() {
                const long long post_elapsed =
                    elapsed_since(parallel_start) -
                    result.parallel_phase_microseconds;
                return std::max<long long>(
                    0,
                    result.post_discovery_budget_microseconds -
                        post_elapsed);
            };

        auto absorb_stage =
            [&](AdaptivePortfolioResult stage) {
                result.refined.exact_evaluations +=
                    stage.exact_evaluations;
                result.refined.bundle_exact_evaluations +=
                    stage.bundle_exact_evaluations;
                result.refined.endogenous_exact_proposals +=
                    stage.endogenous_exact_proposals;
                result.refined.elapsed_microseconds +=
                    stage.elapsed_microseconds;
                result.refined.stopped_by_time_budget =
                    result.refined.stopped_by_time_budget ||
                    stage.stopped_by_time_budget;
                result.refined.largest_proposed_action_count =
                    std::max(
                        result.refined
                            .largest_proposed_action_count,
                        stage
                            .largest_proposed_action_count);
                result.refined
                    .largest_proposed_anchor_exchange =
                    std::max(
                        result.refined
                            .largest_proposed_anchor_exchange,
                        stage
                            .largest_proposed_anchor_exchange);
                if (stage.evaluation.total_gain <=
                    result.refined.evaluation.total_gain) {
                    return false;
                }
                result.refined.anchors =
                    std::move(stage.anchors);
                result.refined.evaluation =
                    std::move(stage.evaluation);
                for (auto& exchange : stage.exchanges) {
                    result.refined.exchanges.push_back(
                        std::move(exchange));
                }
                return true;
            };

        // Recenter the global singleton archive around the independently
        // constructed incumbent.  Each accepted round changes the graph
        // state, so stale candidates are discarded and mined again.  The
        // number of rounds is determined by exact improvement and the
        // self-measured time budget, not by a fixed iteration count.
        // The empty-incumbent scan is not a reliable upper bound for a
        // conditioned recenter scan.  Using it verbatim can suppress all
        // but one recenter round on large graphs, even though the first
        // conditioned scan would provide a much better estimate.  Treat the
        // initial cost only as a capped pilot hint; after the first
        // conditioned scan, the measured cost replaces it.
        long long scan_estimate = 50000;
        if (result.singleton_probe_microseconds > 0) {
            scan_estimate = std::max<long long>(
                50000,
                std::min<long long>(
                    2000000,
                    result.singleton_probe_microseconds / 4));
        }

        result.selected_elite_start_gain =
            result.construction.evaluation.total_gain;
        if (options_.enable_global_recenter &&
            options_.enable_elite_lookahead &&
            !options_.enable_initial_refinement &&
            result.construction.elite_anchor_sets.size() >
                1) {
            const std::size_t elite_limit =
                std::min(
                    options_.construction_elite_start_limit,
                    result
                        .construction
                        .elite_anchor_sets.size());
            for (std::size_t elite_index = 0;
                 elite_index < elite_limit;
                 ++elite_index) {
                if (remaining_post_discovery_time() <=
                    3 * scan_estimate) {
                    break;
                }
                const std::vector<int>& elite_anchors =
                    result
                        .construction
                        .elite_anchor_sets[elite_index];
                GainEvaluation elite_evaluation;
                if (elite_anchors ==
                    result.construction.anchors) {
                    elite_evaluation =
                        result.construction.evaluation;
                } else {
                    elite_evaluation =
                        simulator->evaluate(
                            elite_anchors, true);
                    ++result.refined.exact_evaluations;
                }

                IndependentMarginalMinerOptions miner_options;
                miner_options.threads = options_.threads;
                miner_options.candidate_capacity =
                    options_.recenter_candidate_capacity;
                miner_options.follower_sample_capacity =
                    options_.recenter_follower_sample_size;
                miner_options.source_group = 3;
                IndependentMarginalMinerResult mined =
                    IndependentMarginalActionMiner(
                        miner_options).mine(
                            original, elite_anchors);
                ++result.independent_marginal_probe_calls;
                result.independent_marginal_probe_tasks +=
                    mined.scanned_component_edge_tasks;
                result.independent_marginal_positive_candidates +=
                    mined.positive_candidate_count;
                ++result.elite_lookahead_trials;
                result
                    .elite_lookahead_mining_microseconds +=
                    mined.elapsed_microseconds;
                scan_estimate =
                    std::max<long long>(
                        50000,
                        mined.elapsed_microseconds);
                if (mined.actions.empty()) continue;

                const long long remaining =
                    remaining_post_discovery_time();
                if (remaining <= 0) break;
                AdaptivePortfolioOptions lookahead_options;
                lookahead_options.threads =
                    options_.threads;
                lookahead_options.max_passes = 1;
                lookahead_options.exact_action_limit =
                    options_.recenter_exact_action_limit;
                lookahead_options.condition_on_incumbent =
                    true;
                lookahead_options.removal_refresh_interval =
                    1;
                lookahead_options.max_elapsed_microseconds =
                    std::max<long long>(
                        1,
                        std::min(
                            remaining,
                            2 * scan_estimate));
                lookahead_options.ranking_policy =
                    AdaptiveRankingPolicy::DualView;
                lookahead_options
                    .enable_endogenous_neighborhood_search =
                    true;

                const auto lookahead_start =
                    std::chrono::steady_clock::now();
                AdaptivePortfolioResult stage =
                    AdaptivePortfolioOptimizer(
                        lookahead_options).optimize(
                            original,
                            elite_anchors,
                            mined.actions,
                            &elite_evaluation,
                            simulator.get());
                result
                    .elite_lookahead_refinement_microseconds +=
                    elapsed_since(lookahead_start);
                if (absorb_stage(std::move(stage))) {
                    result.selected_elite_start =
                        static_cast<int>(elite_index);
                    result.selected_elite_start_gain =
                        elite_evaluation.total_gain;
                }
            }
        }

        while (options_.enable_global_recenter &&
               !result.refined.anchors.empty() &&
               remaining_post_discovery_time() >
                   3 * scan_estimate) {
            IndependentMarginalMinerOptions miner_options;
            miner_options.threads = options_.threads;
            miner_options.candidate_capacity =
                options_.recenter_candidate_capacity;
            miner_options.follower_sample_capacity =
                options_.recenter_follower_sample_size;
            miner_options.source_group = 3;
            IndependentMarginalMinerResult mined =
                IndependentMarginalActionMiner(
                    miner_options).mine(
                        original,
                        result.refined.anchors);
            ++result.independent_marginal_probe_calls;
            result.independent_marginal_probe_tasks +=
                mined.scanned_component_edge_tasks;
            result.independent_marginal_positive_candidates +=
                mined.positive_candidate_count;
            ++result.recenter_rounds;
            result.recenter_mining_microseconds +=
                mined.elapsed_microseconds;
            scan_estimate =
                std::max<long long>(
                    50000,
                    mined.elapsed_microseconds);
            if (mined.actions.empty()) break;

            const long long remaining =
                remaining_post_discovery_time();
            if (remaining <= 0) break;
            AdaptivePortfolioOptions options;
            options.threads = options_.threads;
            options.max_passes = 1;
            options.exact_action_limit =
                options_.recenter_exact_action_limit;
            options.condition_on_incumbent = true;
            options.removal_refresh_interval = 1;
            options.max_elapsed_microseconds =
                std::max<long long>(
                    1,
                    std::min(
                        remaining,
                        2 * scan_estimate));
            options.ranking_policy =
                AdaptiveRankingPolicy::DualView;
            options.enable_endogenous_neighborhood_search =
                true;

            const auto stage_start =
                std::chrono::steady_clock::now();
            AdaptivePortfolioResult stage =
                AdaptivePortfolioOptimizer(
                    options).optimize(
                        original,
                        result.refined.anchors,
                        mined.actions,
                        &result.refined.evaluation,
                        simulator.get());
            result.recenter_refinement_microseconds +=
                elapsed_since(stage_start);
            if (!absorb_stage(
                    std::move(stage))) {
                break;
            }
            ++result.accepted_recenter_rounds;
        }

        // Use otherwise-idle self-timed budget for one structural
        // regeneration around the algorithm's own incumbent.  This stage is
        // independent of PGAS: the conditioned trussness state comes from
        // the exact winner constructed above.  The conservative guard is
        // learned from this run's original structural discovery and global
        // probe costs.  It prevents a residual scan on tightly paced small
        // graphs while allowing it when a larger graph still has measured
        // slack after global recentering.
        const long long residual_guard_microseconds =
            3 * result.original_discovery_microseconds / 4 +
            std::max<long long>(
                100000,
                result.singleton_probe_microseconds / 5);
        if (options_.enable_residual_regeneration &&
            !result.refined.anchors.empty() &&
            remaining_post_discovery_time() >
                residual_guard_microseconds) {
            result.residual_attempted = true;
            IncumbentResidualOptions residual_options;
            residual_options.threads =
                options_.discovery_threads;
            residual_options.component_work_limit =
                options_.residual_component_work_limit;
            residual_options.retained_action_work_limit =
                options_.residual_action_work_limit;
            IncumbentResidualResult residual =
                IncumbentResidualActionGenerator(
                    residual_options).generate(
                        original,
                        result.refined.anchors,
                        result.refined.evaluation);
            result.residual_component_count =
                residual.component_count;
            result.residual_generation_microseconds =
                residual.elapsed_microseconds;
            result.residual_actions =
                std::move(residual.actions);

            const long long remaining =
                remaining_post_discovery_time();
            if (!result.residual_actions.empty() &&
                remaining > 0) {
                AdaptivePortfolioOptions options;
                options.threads = options_.threads;
                options.max_passes = 1;
                options.exact_action_limit =
                    options_.residual_exact_action_limit;
                options.condition_on_incumbent = true;
                options.removal_refresh_interval = 1;
                options.max_elapsed_microseconds =
                    std::max<long long>(
                        1,
                        std::min(
                            remaining,
                            std::max<long long>(
                                100000,
                                2 *
                                    result
                                        .residual_generation_microseconds)));
                options.ranking_policy =
                    AdaptiveRankingPolicy::DualView;
                options
                    .enable_endogenous_neighborhood_search = true;

                const auto stage_start =
                    std::chrono::steady_clock::now();
                AdaptivePortfolioResult stage =
                    AdaptivePortfolioOptimizer(
                        options).optimize(
                            original,
                            result.refined.anchors,
                            result.residual_actions,
                            &result.refined.evaluation,
                            simulator.get());
                result.residual_refinement_microseconds =
                    elapsed_since(stage_start);
                result.residual_accepted =
                    absorb_stage(std::move(stage));
            }
        }

        if (result.refined.anchors.size() !=
            std::min<std::size_t>(
                static_cast<std::size_t>(
                    options_.budget),
                static_cast<std::size_t>(original.m))) {
            throw std::runtime_error(
                "independent pipeline returned a non-full-budget "
                "anchor set");
        }
        result.total_selection_microseconds =
            elapsed_since(total_start);
        return result;
    }

private:
    IndependentAnchorOptions options_;

    template <typename ClockPoint>
    static long long elapsed_since(
        const ClockPoint& start) {
        return std::chrono::duration_cast<
            std::chrono::microseconds>(
            std::chrono::steady_clock::now() -
            start).count();
    }
};

inline void write_independent_anchor_report(
    std::ostream& output,
    const IndependentAnchorOptions& options,
    const IndependentAnchorResult& result) {
    output << "# Independent Certified Synergy Search\n";
    output << "algorithm ICSS_v5\n";
    output << "ablation_profile "
           << options.ablation_profile << "\n";
    output << "uses_pgas_anchor_set 0\n";
    output << "reads_pgas_cache 0\n";
    output << "full_pgas_runs 0\n";
    output << "calls_pgas_right 0\n";
    output << "starts_from_empty 1\n";
    output << "enable_canonical_actions "
           << (options.enable_canonical_actions ? 1 : 0)
           << "\n";
    output << "enable_local_actions "
           << (options.enable_local_actions ? 1 : 0)
           << "\n";
    output << "enable_initial_singleton_probe "
           << (options.enable_initial_singleton_probe ? 1 : 0)
           << "\n";
    output << "enable_independent_greedy_fill "
           << (options.enable_independent_greedy_fill ? 1 : 0)
           << "\n";
    output << "enable_initial_refinement "
           << (options.enable_initial_refinement ? 1 : 0)
           << "\n";
    output << "enable_global_recenter "
           << (options.enable_global_recenter ? 1 : 0)
           << "\n";
    output << "enable_elite_lookahead "
           << (options.enable_elite_lookahead ? 1 : 0)
           << "\n";
    output << "enable_residual_regeneration "
           << (options.enable_residual_regeneration ? 1 : 0)
           << "\n";
    output << "initial_global_marginal_probes "
           << (options.enable_initial_singleton_probe ? 1 : 0)
           << "\n";
    output << "budget " << options.budget << "\n";
    output << "threads " << options.threads << "\n";
    output << "discovery_threads "
           << options.discovery_threads << "\n";
    output << "total_selection_budget_override_seconds "
           << options
                  .total_selection_budget_microseconds_override /
                  1e6
           << "\n";
    output << "post_discovery_budget_seconds "
           << result.post_discovery_budget_microseconds / 1e6
           << "\n";
    output << "independent_gain "
           << result.refined.evaluation.total_gain << "\n";
    output << "independent_promoted_edges "
           << result.refined.evaluation.promoted_edges << "\n";
    output << "independent_max_edge_gain "
           << result.refined.evaluation.max_edge_gain << "\n";
    output << "constructed_gain "
           << result.construction.evaluation.total_gain << "\n";
    output << "canonical_actions "
           << result.canonical_actions.size() << "\n";
    output << "original_actions "
           << result.original_actions.size() << "\n";
    output << "singleton_actions "
           << result.singleton_actions.size() << "\n";
    output << "singleton_probe_winner "
           << result.singleton_probe_winner << "\n";
    output << "singleton_probe_winner_marginal "
           << result.singleton_probe_winner_marginal << "\n";
    output << "parallel_phase_seconds " << std::fixed
           << std::setprecision(6)
           << result.parallel_phase_microseconds / 1e6
           << "\n";
    output << "canonical_discovery_seconds "
           << result.canonical_discovery_microseconds / 1e6
           << "\n";
    output << "original_discovery_seconds "
           << result.original_discovery_microseconds / 1e6
           << "\n";
    output << "singleton_probe_seconds "
           << result.singleton_probe_microseconds / 1e6
           << "\n";
    output << "independent_marginal_probe_calls "
           << result.independent_marginal_probe_calls << "\n";
    output << "independent_marginal_probe_tasks "
           << result.independent_marginal_probe_tasks << "\n";
    output << "independent_marginal_positive_candidates "
           << result.independent_marginal_positive_candidates << "\n";
    output << "construction_seconds "
           << result.construction.elapsed_microseconds / 1e6
           << "\n";
    output << "construction_planning_seconds "
           << result.construction.planning_microseconds / 1e6
           << "\n";
    output << "construction_exact_seconds "
           << result.construction.exact_microseconds / 1e6
           << "\n";
    output << "construction_exact_evaluations "
           << result.construction.exact_evaluations << "\n";
    output << "construction_exact_greedy_trials "
           << result.construction.exact_greedy_trials << "\n";
    output << "construction_exact_greedy_steps "
           << result.construction.exact_greedy_steps << "\n";
    output << "construction_full_sets "
           << result.construction.generated_full_sets << "\n";
    output << "construction_largest_action_union "
           << result.construction.largest_action_union << "\n";
    output << "construction_largest_required_anchor_union "
           << result
                  .construction
                  .largest_required_anchor_union
           << "\n";
    output << "construction_planning_lanes "
           << result.construction.planning_lanes << "\n";
    output << "construction_exact_lanes "
           << result.construction.exact_lanes << "\n";
    output << "construction_selected_lane "
           << result.construction.selected_lane_group << "\n";
    output << "construction_elite_starts "
           << result.construction.elite_anchor_sets.size()
           << "\n";
    for (std::size_t index = 0;
         index < result.construction.elite_gains.size();
         ++index) {
        output << "construction_elite_" << index
               << "_gain "
               << result.construction.elite_gains[index]
               << "\n";
        if (index <
            result.construction.elite_lane_groups.size()) {
            output << "construction_elite_" << index
                   << "_lane "
                   << result
                          .construction
                          .elite_lane_groups[index]
                   << "\n";
        }
    }
    output << "refinement_budget_seconds "
           << result.refinement_budget_microseconds / 1e6
           << "\n";
    output << "refinement_seconds "
           << result.refined.elapsed_microseconds / 1e6
           << "\n";
    output << "refinement_exact_evaluations "
           << result.refined.exact_evaluations << "\n";
    output << "refinement_exchanges "
           << result.refined.exchanges.size() << "\n";
    output << "recenter_rounds "
           << result.recenter_rounds << "\n";
    output << "accepted_recenter_rounds "
           << result.accepted_recenter_rounds << "\n";
    output << "recenter_mining_seconds "
           << result.recenter_mining_microseconds / 1e6
           << "\n";
    output << "recenter_refinement_seconds "
           << result.recenter_refinement_microseconds / 1e6
           << "\n";
    output << "elite_lookahead_trials "
           << result.elite_lookahead_trials << "\n";
    output << "selected_elite_start "
           << result.selected_elite_start << "\n";
    output << "selected_elite_start_gain "
           << result.selected_elite_start_gain << "\n";
    output << "elite_lookahead_mining_seconds "
           << result.elite_lookahead_mining_microseconds /
                  1e6
           << "\n";
    output << "elite_lookahead_refinement_seconds "
           << result
                  .elite_lookahead_refinement_microseconds /
                  1e6
           << "\n";
    output << "residual_attempted "
           << (result.residual_attempted ? 1 : 0) << "\n";
    output << "residual_accepted "
           << (result.residual_accepted ? 1 : 0) << "\n";
    output << "residual_components "
           << result.residual_component_count << "\n";
    output << "residual_actions "
           << result.residual_actions.size() << "\n";
    output << "residual_generation_seconds "
           << result.residual_generation_microseconds / 1e6
           << "\n";
    output << "residual_refinement_seconds "
           << result.residual_refinement_microseconds / 1e6
           << "\n";
    output << "total_selection_seconds "
           << result.total_selection_microseconds / 1e6
           << "\n";
    for (std::size_t index = 0;
         index < result.refined.exchanges.size();
         ++index) {
        const AdaptivePortfolioExchange& exchange =
            result.refined.exchanges[index];
        output << "exchange_" << index + 1
               << " source=" << exchange.source_group
               << " actions=" << exchange.action_count
               << " before=" << exchange.gain_before
               << " after=" << exchange.gain_after
               << " add";
        for (int edge : exchange.added_anchors) {
            output << " " << edge;
        }
        output << " remove";
        for (int edge : exchange.removed_anchors) {
            output << " " << edge;
        }
        output << "\n";
    }
    output << "independent_anchors";
    for (int edge : result.refined.anchors) {
        output << " " << edge;
    }
    output << "\n";
}

}  // namespace atr
