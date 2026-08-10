#pragma once

// Synergy-aware anchor selection.
//
// Technique 1: residual-support pair generation (ResidualSynergyIndex.h).
// Technique 2: exact local cascade simulation inside the relevant HGs.
// Technique 3: budget-preserving exact exchange refinement seeded by PGAS.
//
// The final exchange decision is always made with the exact global ATR
// objective. Therefore the returned solution is never worse than the supplied
// PGAS incumbent, even when a local proxy misranks a pair.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "HGCombinationEffectTest.h"
#include "ResidualSynergyIndex.h"
#include "TrussGainEvaluator.h"

namespace atr {

struct LocalCascadeOptions {
    // Only this many structurally ranked pairs receive local peeling.
    int local_pair_limit = 384;

    // Prevent one dense HG from consuming the whole local-scoring budget.
    int local_pairs_per_component = 24;

    // Keep this many locally ranked pairs for exact global exchange tests.
    int exact_candidate_limit = 128;

    // Positive pair synergy receives extra ranking weight because the paper's
    // one-edge greedy rule cannot expose it.
    double synergy_bonus = 1.5;

    // Near-miss miner bounds. It runs singleton local propagation only on the
    // largest HGs, then looks for a second anchor that closes the remaining
    // support deficit. This recovers cascades invisible to static triangles.
    int near_miss_component_limit = 12;
    int near_miss_primary_limit = 32;
    int near_miss_partners_per_primary = 8;
    int preferred_component_limit = 64;
    int heuristic_primaries_with_incumbent = 4;
};

// Pair score after HG-local cascade simulation.
//
// local_pair_gain is the summed promotion inside the HGs that nominated this
// pair. local_synergy = pair gain - gains of both singleton seeds.
struct ScoredPairProposal {
    int first = -1;
    int second = -1;
    double structural_score = 0.0;
    long long local_pair_gain = 0;
    long long local_single_gain_sum = 0;
    long long local_synergy = 0;
    int local_follower_count = 0;
    double ranking_score = 0.0;
    std::vector<int> component_ids;
};

class LocalCascadeScorer {
public:
    explicit LocalCascadeScorer(LocalCascadeOptions options = {})
        : options_(options) {}

    std::vector<ScoredPairProposal> score(
        const Graph& graph,
        const std::unordered_map<int, component>& components,
        const std::vector<StructuralPairProposal>& structural_pairs,
        const std::vector<int>& preferred_primaries = {}) const {
        struct ModelCache {
            hg_combo_test::LocalHGModel model;
            hg_combo_test::PromotionResult baseline;

            // edge id -> its singleton gain within this HG.
            std::unordered_map<int, long long> singleton_gain;
        };

        std::unordered_map<int, std::unique_ptr<ModelCache>> model_cache;
        hg_combo_test::Options local_options;
        local_options.max_candidates_per_hg = 0;

        auto get_model = [&](int component_id) -> ModelCache* {
            auto cached = model_cache.find(component_id);
            if (cached != model_cache.end()) {
                return cached->second.get();
            }
            const auto component_it = components.find(component_id);
            if (component_it == components.end()) {
                return nullptr;
            }
            auto context = std::make_unique<ModelCache>();
            context->model = hg_combo_test::build_local_model(
                graph, component_id, component_it->second, local_options);
            context->baseline =
                hg_combo_test::compute_local_promotion(graph, context->model, {});
            ModelCache* raw = context.get();
            model_cache.emplace(component_id, std::move(context));
            return raw;
        };

        // Work on a mutable copy so propagation near-misses can nominate
        // additional pairs beyond the static residual index.
        std::vector<StructuralPairProposal> working_pairs = structural_pairs;
        std::unordered_map<std::uint64_t, std::size_t> working_position;
        working_position.reserve(working_pairs.size() * 2 + 1);
        for (std::size_t i = 0; i < working_pairs.size(); ++i) {
            working_position[residual_detail::pair_key(
                working_pairs[i].first, working_pairs[i].second)] = i;
        }

        auto merge_near_miss = [&](int first,
                                   int second,
                                   int component_id,
                                   double score) {
            if (first == second || first < 0 || second < 0) {
                return;
            }
            if (first > second) {
                std::swap(first, second);
            }
            const std::uint64_t key =
                residual_detail::pair_key(first, second);
            const auto existing = working_position.find(key);
            if (existing == working_position.end()) {
                StructuralPairProposal proposal;
                proposal.first = first;
                proposal.second = second;
                proposal.structural_score = score;
                proposal.residual_closure_votes = 1;
                proposal.component_ids.push_back(component_id);
                working_position[key] = working_pairs.size();
                working_pairs.push_back(std::move(proposal));
            } else {
                StructuralPairProposal& proposal =
                    working_pairs[existing->second];
                proposal.structural_score += score;
                ++proposal.residual_closure_votes;
                proposal.component_ids.push_back(component_id);
            }
        };

        // Rank HGs by their number of core edges. Large cascades contribute
        // most to the global objective and are where pair lookahead matters.
        std::vector<std::pair<int, std::size_t>> component_order;
        component_order.reserve(components.size());
        for (const auto& entry : components) {
            component_order.push_back({entry.first, entry.second.edge3.size()});
        }
        std::sort(component_order.begin(), component_order.end(),
                  [](const auto& lhs, const auto& rhs) {
                      if (lhs.second != rhs.second) {
                          return lhs.second > rhs.second;
                      }
                      return lhs.first < rhs.first;
                  });
        if (static_cast<int>(component_order.size()) >
            options_.near_miss_component_limit) {
            component_order.resize(options_.near_miss_component_limit);
        }

        // The most useful lookahead starts from anchors already chosen by
        // PGAS: only a partner must be exchanged into the budget. Add the
        // largest HGs containing those incumbent anchors, even when the HG is
        // not globally among the largest.
        const std::unordered_set<int> preferred_set(
            preferred_primaries.begin(), preferred_primaries.end());
        if (!preferred_set.empty()) {
            std::unordered_set<int> selected_components;
            for (const auto& entry : component_order) {
                selected_components.insert(entry.first);
            }
            std::vector<std::pair<int, std::size_t>> preferred_components;
            for (const auto& entry : components) {
                bool contains_preferred = false;
                for (int edge : entry.second.edge2) {
                    if (preferred_set.find(edge) != preferred_set.end()) {
                        contains_preferred = true;
                        break;
                    }
                }
                if (contains_preferred &&
                    selected_components.find(entry.first) ==
                        selected_components.end()) {
                    preferred_components.push_back(
                        {entry.first, entry.second.edge3.size()});
                }
            }
            std::sort(preferred_components.begin(),
                      preferred_components.end(),
                      [](const auto& lhs, const auto& rhs) {
                          if (lhs.second != rhs.second) {
                              return lhs.second > rhs.second;
                          }
                          return lhs.first < rhs.first;
                      });
            if (static_cast<int>(preferred_components.size()) >
                options_.preferred_component_limit) {
                preferred_components.resize(
                    options_.preferred_component_limit);
            }
            component_order.insert(component_order.end(),
                                   preferred_components.begin(),
                                   preferred_components.end());
        }

        for (const auto& component_rank : component_order) {
            const int component_id = component_rank.first;
            ModelCache* context = get_model(component_id);
            if (context == nullptr || context->model.core_edges.empty()) {
                continue;
            }
            const auto& model = context->model;
            const int target_k = model.k + 1;

            // candidate edge id -> cheap likelihood of starting a cascade.
            std::unordered_map<int, double> primary_score;
            for (std::size_t core_pos = 0;
                 core_pos < model.core_triangles.size(); ++core_pos) {
                for (const auto& tri : model.core_triangles[core_pos]) {
                    const bool e1_candidate =
                        model.sub_pos.find(tri.e1) != model.sub_pos.end() &&
                        graph.trussness[tri.e1] <= model.k;
                    const bool e2_candidate =
                        model.sub_pos.find(tri.e2) != model.sub_pos.end() &&
                        graph.trussness[tri.e2] <= model.k;
                    const bool e1_high = graph.trussness[tri.e1] >= target_k;
                    const bool e2_high = graph.trussness[tri.e2] >= target_k;
                    if (e1_candidate) {
                        primary_score[tri.e1] += e2_high ? 3.0 : 0.25;
                    }
                    if (e2_candidate) {
                        primary_score[tri.e2] += e1_high ? 3.0 : 0.25;
                    }
                }
                // A core edge can itself be anchored as the initial seed.
                primary_score[model.core_edges[core_pos]] += 1.0;
            }

            std::vector<std::pair<int, double>> primaries(
                primary_score.begin(), primary_score.end());
            std::sort(primaries.begin(), primaries.end(),
                      [&](const auto& lhs, const auto& rhs) {
                          if (lhs.second != rhs.second) {
                              return lhs.second > rhs.second;
                          }
                          if (graph.trussness[lhs.first] !=
                              graph.trussness[rhs.first]) {
                              return graph.trussness[lhs.first] >
                                     graph.trussness[rhs.first];
                          }
                          return lhs.first < rhs.first;
                      });
            if (!preferred_set.empty()) {
                std::vector<std::pair<int, double>> prioritized;
                std::unordered_set<int> inserted;
                for (int edge : preferred_primaries) {
                    if (model.sub_pos.find(edge) != model.sub_pos.end() &&
                        inserted.insert(edge).second) {
                        prioritized.push_back(
                            {edge, primary_score[edge]});
                    }
                }
                int heuristic_count = 0;
                for (const auto& primary : primaries) {
                    if (inserted.insert(primary.first).second) {
                        prioritized.push_back(primary);
                        ++heuristic_count;
                        if (heuristic_count >=
                            options_.heuristic_primaries_with_incumbent) {
                            break;
                        }
                    }
                }
                primaries = std::move(prioritized);
            } else if (static_cast<int>(primaries.size()) >
                       options_.near_miss_primary_limit) {
                primaries.resize(options_.near_miss_primary_limit);
            }

            for (const auto& primary_entry : primaries) {
                const int primary = primary_entry.first;
                const std::vector<int> singleton{primary};
                const auto promotion =
                    hg_combo_test::compute_local_promotion(
                        graph, model, singleton);
                const auto single_summary =
                    hg_combo_test::summarize_followers(
                        model, context->baseline, promotion, singleton);
                context->singleton_gain[primary] =
                    single_summary.total_gain;

                auto side_active = [&](int eid,
                                       int core_pos) -> bool {
                    if (eid == primary) {
                        return true;
                    }
                    if (core_pos >= 0) {
                        return promotion.level[core_pos] >= target_k;
                    }
                    return graph.trussness[eid] >= target_k;
                };

                // partner edge id -> weighted number of residual deficits it
                // can close after the primary's singleton cascade stops.
                std::unordered_map<int, double> partner_score;
                for (std::size_t core_pos = 0;
                     core_pos < model.core_edges.size(); ++core_pos) {
                    if (promotion.level[core_pos] >= target_k ||
                        model.core_edges[core_pos] == primary) {
                        continue;
                    }

                    int active_support = 0;
                    std::unordered_map<int, int> partner_coverage;
                    for (const auto& tri :
                         model.core_triangles[core_pos]) {
                        const bool e1_active =
                            side_active(tri.e1, tri.e1_core_pos);
                        const bool e2_active =
                            side_active(tri.e2, tri.e2_core_pos);
                        if (e1_active && e2_active) {
                            ++active_support;
                        } else if (e1_active != e2_active) {
                            const int missing =
                                e1_active ? tri.e2 : tri.e1;
                            if (missing != primary &&
                                model.sub_pos.find(missing) !=
                                    model.sub_pos.end() &&
                                graph.trussness[missing] <= model.k) {
                                ++partner_coverage[missing];
                            }
                        }
                    }

                    const int deficit =
                        (target_k - 2) - active_support;
                    if (deficit <= 0 || deficit > 3) {
                        continue;
                    }
                    for (const auto& coverage : partner_coverage) {
                        const double closed_fraction =
                            std::min(1.0,
                                     static_cast<double>(coverage.second) /
                                         static_cast<double>(deficit));
                        // Edges with deficit one are immediate cascade gates.
                        const double gate_weight =
                            deficit == 1 ? 4.0 : (deficit == 2 ? 2.0 : 1.0);
                        partner_score[coverage.first] +=
                            gate_weight * closed_fraction;
                    }
                }

                std::vector<std::pair<int, double>> partners(
                    partner_score.begin(), partner_score.end());
                std::sort(partners.begin(), partners.end(),
                          [&](const auto& lhs, const auto& rhs) {
                              if (lhs.second != rhs.second) {
                                  return lhs.second > rhs.second;
                              }
                              if (graph.trussness[lhs.first] !=
                                  graph.trussness[rhs.first]) {
                                  return graph.trussness[lhs.first] >
                                         graph.trussness[rhs.first];
                              }
                              return lhs.first < rhs.first;
                          });
                if (static_cast<int>(partners.size()) >
                    options_.near_miss_partners_per_primary) {
                    partners.resize(
                        options_.near_miss_partners_per_primary);
                }
                for (const auto& partner : partners) {
                    // Singleton gain lightly boosts a primary but residual
                    // gate evidence remains the dominant signal.
                    merge_near_miss(
                        primary, partner.first, component_id,
                        4.0 * partner.second +
                            std::log1p(
                                static_cast<double>(
                                    single_summary.total_gain)));
                }
            }
        }

        for (auto& proposal : working_pairs) {
            auto& ids = proposal.component_ids;
            std::sort(ids.begin(), ids.end());
            ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
        }
        std::sort(working_pairs.begin(), working_pairs.end(),
                  [](const StructuralPairProposal& lhs,
                     const StructuralPairProposal& rhs) {
                      if (lhs.structural_score != rhs.structural_score) {
                          return lhs.structural_score >
                                 rhs.structural_score;
                      }
                      if (lhs.first != rhs.first) {
                          return lhs.first < rhs.first;
                      }
                      return lhs.second < rhs.second;
                  });

        std::vector<const StructuralPairProposal*> scan_pairs;
        scan_pairs.reserve(std::min<int>(
            options_.local_pair_limit,
            static_cast<int>(working_pairs.size())));
        std::unordered_map<int, int> component_pair_count;
        std::unordered_set<std::uint64_t> selected_pair_keys;
        for (const auto& proposal : working_pairs) {
            if (static_cast<int>(scan_pairs.size()) >=
                options_.local_pair_limit) {
                break;
            }
            bool has_component_capacity = proposal.component_ids.empty();
            for (int component_id : proposal.component_ids) {
                if (component_pair_count[component_id] <
                    options_.local_pairs_per_component) {
                    has_component_capacity = true;
                    break;
                }
            }
            if (!has_component_capacity) {
                continue;
            }
            scan_pairs.push_back(&proposal);
            selected_pair_keys.insert(residual_detail::pair_key(
                proposal.first, proposal.second));
            for (int component_id : proposal.component_ids) {
                ++component_pair_count[component_id];
            }
        }
        // Fill unused capacity globally after the diversity pass.
        for (const auto& proposal : working_pairs) {
            if (static_cast<int>(scan_pairs.size()) >=
                options_.local_pair_limit) {
                break;
            }
            const std::uint64_t key = residual_detail::pair_key(
                proposal.first, proposal.second);
            if (selected_pair_keys.insert(key).second) {
                scan_pairs.push_back(&proposal);
            }
        }

        const int scan_limit = static_cast<int>(scan_pairs.size());
        std::vector<ScoredPairProposal> scored;
        scored.reserve(scan_limit);

        for (int pair_index = 0; pair_index < scan_limit; ++pair_index) {
            const StructuralPairProposal& proposal =
                *scan_pairs[pair_index];
            ScoredPairProposal item;
            item.first = proposal.first;
            item.second = proposal.second;
            item.structural_score = proposal.structural_score;
            item.component_ids = proposal.component_ids;

            for (int component_id : proposal.component_ids) {
                ModelCache* context = get_model(component_id);
                if (context == nullptr || context->model.core_edges.empty()) {
                    continue;
                }
                if (context->model.sub_pos.find(item.first) ==
                        context->model.sub_pos.end() ||
                    context->model.sub_pos.find(item.second) ==
                        context->model.sub_pos.end()) {
                    continue;
                }

                const std::vector<int> pair{item.first, item.second};
                const auto pair_promotion =
                    hg_combo_test::compute_local_promotion(
                        graph, context->model, pair);
                const auto pair_summary = hg_combo_test::summarize_followers(
                    context->model, context->baseline, pair_promotion, pair);
                item.local_pair_gain += pair_summary.total_gain;
                item.local_follower_count +=
                    static_cast<int>(pair_summary.followers.size());

                for (int anchor : pair) {
                    auto single = context->singleton_gain.find(anchor);
                    if (single == context->singleton_gain.end()) {
                        const std::vector<int> singleton{anchor};
                        const auto single_promotion =
                            hg_combo_test::compute_local_promotion(
                                graph, context->model, singleton);
                        const auto single_summary =
                            hg_combo_test::summarize_followers(
                                context->model, context->baseline,
                                single_promotion, singleton);
                        single = context->singleton_gain
                                     .emplace(anchor, single_summary.total_gain)
                                     .first;
                    }
                    item.local_single_gain_sum += single->second;
                }
            }

            item.local_synergy =
                item.local_pair_gain - item.local_single_gain_sum;
            item.ranking_score =
                static_cast<double>(item.local_pair_gain) +
                options_.synergy_bonus *
                    static_cast<double>(std::max<long long>(0, item.local_synergy)) +
                std::log1p(std::max(0.0, item.structural_score));
            scored.push_back(std::move(item));
        }

        std::sort(scored.begin(), scored.end(),
                  [](const ScoredPairProposal& lhs,
                     const ScoredPairProposal& rhs) {
                      if (lhs.ranking_score != rhs.ranking_score) {
                          return lhs.ranking_score > rhs.ranking_score;
                      }
                      if (lhs.local_synergy != rhs.local_synergy) {
                          return lhs.local_synergy > rhs.local_synergy;
                      }
                      if (lhs.first != rhs.first) {
                          return lhs.first < rhs.first;
                      }
                      return lhs.second < rhs.second;
                  });
        if (static_cast<int>(scored.size()) >
            options_.exact_candidate_limit) {
            scored.resize(options_.exact_candidate_limit);
        }
        return scored;
    }

private:
    LocalCascadeOptions options_;
};

struct ExchangeRefinementOptions {
    int passes = 2;
    int exact_action_limit = 128;

    // PGAS emits anchors in greedy order. Exact removal losses are computed
    // only for this suffix, where marginal gains are normally smallest.
    // This changes ranking cost from O(b) decompositions to O(pool_size).
    int removal_pool_size = 12;

    // If false, structurally plausible zero-local-gain pairs can still be
    // tested. Keeping it true is faster on large graphs.
    bool require_positive_local_gain = true;
};

struct AcceptedExchange {
    int first = -1;
    int second = -1;
    std::vector<int> removed_edges;
    long long gain_before = 0;
    long long gain_after = 0;
};

struct RefinementResult {
    std::vector<int> anchors;
    GainEvaluation evaluation;
    int exact_evaluations = 0;
    long long elapsed_microseconds = 0;
    std::vector<AcceptedExchange> accepted_exchanges;
};

class ExactExchangeRefiner {
public:
    explicit ExactExchangeRefiner(ExchangeRefinementOptions options = {})
        : options_(options) {}

    RefinementResult refine(
        Graph& graph,
        const std::vector<int>& incumbent_anchors,
        const std::vector<ScoredPairProposal>& actions,
        const GainEvaluation* known_incumbent = nullptr) const {
        const auto start = std::chrono::steady_clock::now();
        RefinementResult result;
        result.anchors = normalize_anchor_set(graph, incumbent_anchors);
        if (known_incumbent != nullptr) {
            result.evaluation = *known_incumbent;
        } else {
            result.evaluation = evaluate_exact(graph, result.anchors);
            ++result.exact_evaluations;
        }
        const std::size_t budget = result.anchors.size();

        for (int pass = 0; pass < options_.passes; ++pass) {
            if (result.anchors.empty()) {
                break;
            }

            const std::size_t pool_size = std::min<std::size_t>(
                result.anchors.size(),
                std::max(1, options_.removal_pool_size));
            const std::size_t pool_begin =
                result.anchors.size() - pool_size;
            std::vector<std::size_t> weak_order;
            std::vector<long long> losses(result.anchors.size(), 0);
            weak_order.reserve(pool_size);
            std::vector<int> without;
            without.reserve(result.anchors.size() - 1);
            for (std::size_t removed = pool_begin;
                 removed < result.anchors.size(); ++removed) {
                without.clear();
                for (std::size_t i = 0; i < result.anchors.size(); ++i) {
                    if (i != removed) {
                        without.push_back(result.anchors[i]);
                    }
                }
                const GainEvaluation removal_evaluation =
                    evaluate_exact(graph, without);
                ++result.exact_evaluations;
                losses[removed] =
                    result.evaluation.total_gain -
                    removal_evaluation.total_gain;
                weak_order.push_back(removed);
            }
            std::sort(weak_order.begin(), weak_order.end(),
                      [&](std::size_t lhs, std::size_t rhs) {
                          if (losses[lhs] != losses[rhs]) {
                              return losses[lhs] < losses[rhs];
                          }
                          return lhs > rhs;
                      });

            long long best_gain = result.evaluation.total_gain;
            GainEvaluation best_evaluation;
            std::vector<int> best_anchors;
            AcceptedExchange best_exchange;

            const int action_limit = std::min<int>(
                options_.exact_action_limit,
                static_cast<int>(actions.size()));
            for (int action_index = 0; action_index < action_limit;
                 ++action_index) {
                const ScoredPairProposal& action = actions[action_index];
                if (options_.require_positive_local_gain &&
                    action.local_pair_gain <= 0) {
                    continue;
                }

                std::unordered_set<int> current(
                    result.anchors.begin(), result.anchors.end());
                std::vector<int> additions;
                if (current.find(action.first) == current.end()) {
                    additions.push_back(action.first);
                }
                if (current.find(action.second) == current.end()) {
                    additions.push_back(action.second);
                }
                if (additions.empty()) {
                    continue;
                }

                std::vector<int> removals;
                const std::size_t overflow =
                    result.anchors.size() + additions.size() > budget
                        ? result.anchors.size() + additions.size() - budget
                        : 0;
                for (std::size_t weak_index : weak_order) {
                    const int edge = result.anchors[weak_index];
                    if (edge == action.first || edge == action.second) {
                        continue;
                    }
                    removals.push_back(edge);
                    if (removals.size() == overflow) {
                        break;
                    }
                }
                if (removals.size() != overflow) {
                    continue;
                }

                std::unordered_set<int> removed(
                    removals.begin(), removals.end());
                std::vector<int> trial;
                trial.reserve(budget);
                for (int edge : result.anchors) {
                    if (removed.find(edge) == removed.end()) {
                        trial.push_back(edge);
                    }
                }
                trial.insert(trial.end(), additions.begin(), additions.end());
                trial = normalize_anchor_set(graph, std::move(trial));
                if (trial.size() != budget) {
                    continue;
                }

                GainEvaluation evaluation = evaluate_exact(graph, trial);
                ++result.exact_evaluations;
                if (evaluation.total_gain > best_gain) {
                    best_gain = evaluation.total_gain;
                    best_evaluation = std::move(evaluation);
                    best_anchors = std::move(trial);
                    best_exchange.first = action.first;
                    best_exchange.second = action.second;
                    best_exchange.removed_edges = std::move(removals);
                    best_exchange.gain_before = result.evaluation.total_gain;
                    best_exchange.gain_after = best_gain;
                }
            }

            if (best_anchors.empty()) {
                break;
            }
            result.anchors = std::move(best_anchors);
            result.evaluation = std::move(best_evaluation);
            result.accepted_exchanges.push_back(std::move(best_exchange));
        }

        const auto finish = std::chrono::steady_clock::now();
        result.elapsed_microseconds =
            std::chrono::duration_cast<std::chrono::microseconds>(
                finish - start).count();
        return result;
    }

private:
    ExchangeRefinementOptions options_;
};

}  // namespace atr
