#pragma once

// Critical-triangle pair scanner.
//
// For a hull group with core trussness k, this module enumerates only pairs
// of lower-boundary edges (trussness < k) that form a triangle with a core
// edge. Anchoring both sides supplies support jointly, which is the dominant
// non-submodular pattern observed on Facebook. The candidate space is orders
// of magnitude smaller than all edge pairs and is evaluated in parallel.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "SynergyAwareSelector.h"

namespace atr {

struct GateCascadeOptions {
    int component_limit = 64;
    // Fraction of HG slots reserved for high-(k * core-size) components.
    // Remaining slots are assigned by core size.
    double high_level_component_fraction = 0.25;
    // Only this proxy-ranked shortlist receives exact local pair peeling.
    int shortlist_pairs_per_component = 128;
    // Core-boundary synergy is a second atomic pattern: protecting one core
    // edge can combine with a lower edge that spills support elsewhere.
    int spillover_seed_limit = 32;
    int conditional_core_partners = 16;
    int retained_pairs = 128;
    int threads = 8;
    // Optional diagnostics; disabled in production.
    int debug_first = -1;
    int debug_second = -1;
};

class CriticalTriangleGateScorer {
public:
    explicit CriticalTriangleGateScorer(GateCascadeOptions options = {})
        : options_(options) {}

    std::vector<ScoredPairProposal> score(
        const Graph& graph,
        const std::unordered_map<int, component>& components) const {
        std::vector<std::pair<int, std::size_t>> component_order;
        component_order.reserve(components.size());
        for (const auto& entry : components) {
            component_order.push_back({entry.first, entry.second.edge3.size()});
        }
        std::sort(component_order.begin(), component_order.end(),
                  [](const auto& lhs, const auto& rhs) {
                      if (lhs.second != rhs.second) return lhs.second > rhs.second;
                      return lhs.first < rhs.first;
                  });
        if (static_cast<int>(component_order.size()) >
            options_.component_limit) {
            const int high_level_quota = std::max(
                1, static_cast<int>(std::llround(
                    options_.component_limit *
                    options_.high_level_component_fraction)));
            const int size_quota = std::max(
                1, options_.component_limit - high_level_quota);
            std::vector<std::pair<int, std::size_t>> diversified;
            diversified.reserve(options_.component_limit);
            std::unordered_set<int> selected_components;
            for (int i = 0; i < size_quota; ++i) {
                diversified.push_back(component_order[i]);
                selected_components.insert(component_order[i].first);
            }
            std::vector<std::pair<int, std::size_t>> high_level =
                component_order;
            std::sort(high_level.begin(), high_level.end(),
                      [&](const auto& lhs, const auto& rhs) {
                          const long long lhs_score =
                              static_cast<long long>(
                                  components.at(lhs.first).k) *
                              static_cast<long long>(lhs.second);
                          const long long rhs_score =
                              static_cast<long long>(
                                  components.at(rhs.first).k) *
                              static_cast<long long>(rhs.second);
                          if (lhs_score != rhs_score) {
                              return lhs_score > rhs_score;
                          }
                          if (lhs.second != rhs.second) {
                              return lhs.second > rhs.second;
                          }
                          return lhs.first < rhs.first;
                      });
            for (const auto& item : high_level) {
                if (selected_components.insert(item.first).second) {
                    diversified.push_back(item);
                }
                if (static_cast<int>(diversified.size()) >=
                    options_.component_limit) {
                    break;
                }
            }
            component_order = std::move(diversified);
        }

        std::vector<ScoredPairProposal> all_scored;
        hg_combo_test::Options model_options;
        for (const auto& ranked_component : component_order) {
            const int component_id = ranked_component.first;
            const auto component_it = components.find(component_id);
            if (component_it == components.end()) continue;

            const hg_combo_test::LocalHGModel model =
                hg_combo_test::build_local_model(
                    graph, component_id, component_it->second, model_options);
            if (model.core_edges.empty()) continue;
            const auto baseline = hg_combo_test::compute_local_promotion(
                graph, model, {});
            const std::unordered_set<int> candidate_set(
                model.candidate_edges.begin(), model.candidate_edges.end());

            // Stage 1: one event-driven peel at level k+1 records which
            // removal makes each later edge deficient. The reverse dependency
            // subtree is a linear-time proxy for the cascade saved by one
            // extra unit of support on a nominated core edge.
            auto is_gate = [&](const hg_combo_test::LocalTriangle& tri) {
                return tri.e1 != tri.e2 &&
                    graph.trussness[tri.e1] < model.k &&
                    graph.trussness[tri.e2] < model.k &&
                    candidate_set.find(tri.e1) != candidate_set.end() &&
                    candidate_set.find(tri.e2) != candidate_set.end();
            };

            struct Incidence {
                int target_core = -1;
                int other_core = -1;
                int other_edge = -1;
                bool other_static_active = false;
            };
            const int target_k = model.k + 1;
            const int support_threshold = target_k - 2;
            const std::size_t core_count = model.core_edges.size();
            std::vector<int> support(core_count, 0);
            std::vector<std::vector<Incidence>> incidences(core_count);
            for (std::size_t core_pos = 0; core_pos < core_count; ++core_pos) {
                for (const auto& tri : model.core_triangles[core_pos]) {
                    const bool first_active = tri.e1_core_pos >= 0 ||
                        graph.trussness[tri.e1] >= target_k;
                    const bool second_active = tri.e2_core_pos >= 0 ||
                        graph.trussness[tri.e2] >= target_k;
                    if (first_active && second_active) ++support[core_pos];
                    if (tri.e1_core_pos >= 0) {
                        incidences[tri.e1_core_pos].push_back(
                            {static_cast<int>(core_pos), tri.e2_core_pos,
                             tri.e2,
                             tri.e2_core_pos < 0 && second_active});
                    }
                    if (tri.e2_core_pos >= 0) {
                        incidences[tri.e2_core_pos].push_back(
                            {static_cast<int>(core_pos), tri.e1_core_pos,
                             tri.e1,
                             tri.e1_core_pos < 0 && first_active});
                    }
                }
            }

            std::vector<char> alive(core_count, 1);
            std::vector<int> parent(core_count, -1);
            std::vector<int> deficit_at_removal(core_count, 0);
            std::vector<int> removal_order;
            removal_order.reserve(core_count);
            std::queue<int> peel_queue;
            for (std::size_t i = 0; i < core_count; ++i) {
                if (support[i] < support_threshold) {
                    peel_queue.push(static_cast<int>(i));
                }
            }
            while (!peel_queue.empty()) {
                const int removed = peel_queue.front();
                peel_queue.pop();
                if (!alive[removed] ||
                    support[removed] >= support_threshold) {
                    continue;
                }
                deficit_at_removal[removed] =
                    support_threshold - support[removed];
                alive[removed] = 0;
                removal_order.push_back(removed);
                for (const Incidence& incidence : incidences[removed]) {
                    const int affected = incidence.target_core;
                    if (!alive[affected]) continue;
                    const bool other_active = incidence.other_core >= 0
                        ? alive[incidence.other_core] != 0
                        : incidence.other_static_active;
                    if (!other_active) continue;
                    const int before = support[affected];
                    --support[affected];
                    if (before >= support_threshold &&
                        support[affected] < support_threshold) {
                        parent[affected] = removed;
                        peel_queue.push(affected);
                    }
                }
            }

            // Influence is the size of the reverse peeling-dependency subtree.
            // Dividing by the observed deficit discounts cores that are hard
            // to rescue, without incorrectly assigning zero to actions whose
            // endpoints jointly add support to many such cores.
            std::vector<double> core_trigger_gain(core_count, 1.0);
            for (auto it = removal_order.rbegin();
                 it != removal_order.rend(); ++it) {
                const int child = *it;
                const int trigger = parent[child];
                if (trigger >= 0) {
                    core_trigger_gain[trigger] += core_trigger_gain[child];
                }
            }
            for (std::size_t core_pos = 0;
                 core_pos < core_count; ++core_pos) {
                core_trigger_gain[core_pos] /=
                    static_cast<double>(std::max(
                        1, deficit_at_removal[core_pos]));
            }

            struct PairEvidence {
                int votes = 0;
                double trigger_gain = 0.0;
                double conditional_gain = 0.0;
                bool direct_gate = false;
                std::vector<int> nominated_cores;
            };
            std::unordered_map<std::uint64_t, PairEvidence> pair_evidence;
            // A single endpoint can also activate triangles whose other side
            // is already active.  These spillover supports are essential:
            // the strongest Facebook pair affects many cores even though its
            // explicitly nominated core has a large deficit.
            std::unordered_map<int, std::vector<int>> endpoint_coverage;
            for (std::size_t core_pos = 0;
                 core_pos < model.core_triangles.size(); ++core_pos) {
                for (const auto& tri : model.core_triangles[core_pos]) {
                    const bool first_active =
                        tri.e1_core_pos >= 0 ||
                        graph.trussness[tri.e1] >= target_k;
                    const bool second_active =
                        tri.e2_core_pos >= 0 ||
                        graph.trussness[tri.e2] >= target_k;
                    if (!first_active && second_active &&
                        candidate_set.find(tri.e1) != candidate_set.end()) {
                        endpoint_coverage[tri.e1].push_back(
                            static_cast<int>(core_pos));
                    }
                    if (!second_active && first_active &&
                        candidate_set.find(tri.e2) != candidate_set.end()) {
                        endpoint_coverage[tri.e2].push_back(
                            static_cast<int>(core_pos));
                    }
                    if (is_gate(tri)) {
                        PairEvidence& evidence = pair_evidence[
                            residual_detail::pair_key(tri.e1, tri.e2)];
                        ++evidence.votes;
                        evidence.direct_gate = true;
                        evidence.nominated_cores.push_back(
                            static_cast<int>(core_pos));
                    }
                }
            }
            for (auto& entry : endpoint_coverage) {
                auto& cores = entry.second;
                std::sort(cores.begin(), cores.end());
                cores.erase(std::unique(cores.begin(), cores.end()),
                            cores.end());
            }

            // Rank boundary primaries by the influence of cores receiving
            // their singleton spillover support.
            std::vector<std::pair<int, double>> ranked_spillovers;
            ranked_spillovers.reserve(endpoint_coverage.size());
            for (const auto& entry : endpoint_coverage) {
                double influence = 0.0;
                for (int core_pos : entry.second) {
                    influence += core_trigger_gain[core_pos];
                }
                // Coverage count is deliberately dominant: a boundary edge
                // can stabilize several moderate-influence cores jointly.
                ranked_spillovers.push_back(
                    {entry.first,
                     1e6 * static_cast<double>(entry.second.size()) +
                         influence});
            }
            std::sort(ranked_spillovers.begin(), ranked_spillovers.end(),
                      [](const auto& lhs, const auto& rhs) {
                          if (lhs.second != rhs.second) {
                              return lhs.second > rhs.second;
                          }
                          return lhs.first < rhs.first;
                      });
            if (static_cast<int>(ranked_spillovers.size()) >
                options_.spillover_seed_limit) {
                ranked_spillovers.resize(options_.spillover_seed_limit);
            }

            // Re-peel once per boundary primary. In that conditioned state,
            // reverse-subtree influence identifies a few core partners. This
            // is O(primary_count * HG_size), not a core x boundary product.
            struct ConditionedTrace {
                std::vector<double> influence;
                std::vector<int> initial_support;
            };
            auto conditioned_influence =
                [&](int boundary_edge) {
                    std::vector<int> conditioned_support(core_count, 0);
                    for (std::size_t core_pos = 0;
                         core_pos < core_count; ++core_pos) {
                        for (const auto& tri :
                             model.core_triangles[core_pos]) {
                            const bool first_active =
                                tri.e1_core_pos >= 0 ||
                                graph.trussness[tri.e1] >= target_k ||
                                tri.e1 == boundary_edge;
                            const bool second_active =
                                tri.e2_core_pos >= 0 ||
                                graph.trussness[tri.e2] >= target_k ||
                                tri.e2 == boundary_edge;
                            if (first_active && second_active) {
                                ++conditioned_support[core_pos];
                            }
                        }
                    }
                    const std::vector<int> initial_support =
                        conditioned_support;
                    std::vector<char> conditioned_alive(core_count, 1);
                    std::vector<int> conditioned_parent(core_count, -1);
                    std::vector<int> conditioned_deficit(core_count, 0);
                    std::vector<int> conditioned_order;
                    conditioned_order.reserve(core_count);
                    std::queue<int> conditioned_queue;
                    for (std::size_t i = 0; i < core_count; ++i) {
                        if (conditioned_support[i] < support_threshold) {
                            conditioned_queue.push(static_cast<int>(i));
                        }
                    }
                    while (!conditioned_queue.empty()) {
                        const int removed = conditioned_queue.front();
                        conditioned_queue.pop();
                        if (!conditioned_alive[removed] ||
                            conditioned_support[removed] >=
                                support_threshold) {
                            continue;
                        }
                        conditioned_deficit[removed] =
                            support_threshold -
                            conditioned_support[removed];
                        conditioned_alive[removed] = 0;
                        conditioned_order.push_back(removed);
                        for (const Incidence& incidence :
                             incidences[removed]) {
                            const int affected = incidence.target_core;
                            if (!conditioned_alive[affected]) continue;
                            const bool other_active =
                                incidence.other_core >= 0
                                    ? conditioned_alive[
                                          incidence.other_core] != 0
                                    : (incidence.other_static_active ||
                                       incidence.other_edge ==
                                           boundary_edge);
                            if (!other_active) continue;
                            const int before =
                                conditioned_support[affected];
                            --conditioned_support[affected];
                            if (before >= support_threshold &&
                                conditioned_support[affected] <
                                    support_threshold) {
                                conditioned_parent[affected] = removed;
                                conditioned_queue.push(affected);
                            }
                        }
                    }
                    std::vector<double> influence(core_count, 1.0);
                    for (auto it = conditioned_order.rbegin();
                         it != conditioned_order.rend(); ++it) {
                        const int child = *it;
                        const int trigger = conditioned_parent[child];
                        if (trigger >= 0) {
                            influence[trigger] += influence[child];
                        }
                    }
                    for (std::size_t i = 0; i < core_count; ++i) {
                        influence[i] /= static_cast<double>(
                            std::max(1, conditioned_deficit[i]));
                    }
                    return ConditionedTrace{
                        std::move(influence),
                        initial_support};
                };

            for (const auto& spillover : ranked_spillovers) {
                const ConditionedTrace trace =
                    conditioned_influence(spillover.first);
                const std::vector<double>& influence = trace.influence;
                std::vector<int> core_order(core_count);
                for (std::size_t i = 0; i < core_count; ++i) {
                    core_order[i] = static_cast<int>(i);
                }
                std::sort(core_order.begin(), core_order.end(),
                          [&](int lhs, int rhs) {
                              if (influence[lhs] != influence[rhs]) {
                                  return influence[lhs] > influence[rhs];
                              }
                              return model.core_edges[lhs] <
                                     model.core_edges[rhs];
                          });
                if (static_cast<int>(core_order.size()) >
                    options_.conditional_core_partners) {
                    core_order.resize(
                        options_.conditional_core_partners);
                }
                for (int core_pos : core_order) {
                    const int core_edge = model.core_edges[core_pos];
                    if (core_edge == spillover.first) continue;
                    PairEvidence& evidence = pair_evidence[
                        residual_detail::pair_key(
                            core_edge, spillover.first)];
                    evidence.nominated_cores.push_back(core_pos);

                    // Exact event-driven k+1 gain for this conditioned core
                    // protection. The expensive triangle scan was already
                    // shared by all partners of this boundary primary.
                    std::vector<int> trial_support =
                        trace.initial_support;
                    std::vector<char> trial_alive(core_count, 1);
                    std::queue<int> trial_queue;
                    for (std::size_t i = 0; i < core_count; ++i) {
                        if (static_cast<int>(i) != core_pos &&
                            trial_support[i] < support_threshold) {
                            trial_queue.push(static_cast<int>(i));
                        }
                    }
                    while (!trial_queue.empty()) {
                        const int removed = trial_queue.front();
                        trial_queue.pop();
                        if (!trial_alive[removed] ||
                            removed == core_pos ||
                            trial_support[removed] >=
                                support_threshold) {
                            continue;
                        }
                        trial_alive[removed] = 0;
                        for (const Incidence& incidence :
                             incidences[removed]) {
                            const int affected = incidence.target_core;
                            if (!trial_alive[affected] ||
                                affected == core_pos) {
                                continue;
                            }
                            const bool other_active =
                                incidence.other_core >= 0
                                    ? trial_alive[
                                          incidence.other_core] != 0
                                    : (incidence.other_static_active ||
                                       incidence.other_edge ==
                                           spillover.first);
                            if (!other_active) continue;
                            const int before = trial_support[affected];
                            --trial_support[affected];
                            if (before >= support_threshold &&
                                trial_support[affected] <
                                    support_threshold) {
                                trial_queue.push(affected);
                            }
                        }
                    }
                    long long protected_gain = 0;
                    for (std::size_t i = 0; i < core_count; ++i) {
                        if (trial_alive[i] && !alive[i] &&
                            static_cast<int>(i) != core_pos) {
                            ++protected_gain;
                        }
                    }
                    evidence.conditional_gain = std::max(
                        evidence.conditional_gain,
                        static_cast<double>(protected_gain));
                }
            }

            for (auto& entry : pair_evidence) {
                const auto endpoints =
                    residual_detail::decode_pair(entry.first);
                auto& affected = entry.second.nominated_cores;
                const auto first = endpoint_coverage.find(endpoints.first);
                if (first != endpoint_coverage.end()) {
                    affected.insert(affected.end(),
                                    first->second.begin(), first->second.end());
                }
                const auto second = endpoint_coverage.find(endpoints.second);
                if (second != endpoint_coverage.end()) {
                    affected.insert(affected.end(),
                                    second->second.begin(),
                                    second->second.end());
                }
                std::sort(affected.begin(), affected.end());
                affected.erase(
                    std::unique(affected.begin(), affected.end()),
                    affected.end());
                entry.second.trigger_gain =
                    entry.second.conditional_gain;
                for (int core_pos : affected) {
                    entry.second.trigger_gain +=
                        core_trigger_gain[core_pos];
                }
                // Joint low-low closures are stronger evidence than two
                // unrelated singleton spillovers with the same coverage.
                entry.second.trigger_gain +=
                    2.0 * static_cast<double>(entry.second.votes);
            }

            // Stage 2: only proxy-leading pairs receive exact local peeling.
            std::vector<std::pair<std::uint64_t, PairEvidence>> candidates(
                pair_evidence.begin(), pair_evidence.end());
            std::sort(candidates.begin(), candidates.end(),
                      [](const auto& lhs, const auto& rhs) {
                          if (lhs.second.trigger_gain !=
                              rhs.second.trigger_gain) {
                              return lhs.second.trigger_gain >
                                     rhs.second.trigger_gain;
                          }
                          if (lhs.second.votes != rhs.second.votes) {
                              return lhs.second.votes > rhs.second.votes;
                          }
                          return lhs.first < rhs.first;
                      });
            if (options_.debug_first >= 0 &&
                options_.debug_second >= 0) {
                const std::uint64_t debug_key =
                    residual_detail::pair_key(
                        options_.debug_first, options_.debug_second);
                int debug_rank = -1;
                int endpoint_rank = 0;
                for (std::size_t i = 0; i < candidates.size(); ++i) {
                    const auto endpoints =
                        residual_detail::decode_pair(candidates[i].first);
                    if (endpoints.first == options_.debug_second ||
                        endpoints.second == options_.debug_second) {
                        ++endpoint_rank;
                    }
                    if (candidates[i].first == debug_key) {
                        debug_rank = static_cast<int>(i + 1);
                        std::cout << "[gate-proxy-debug] component="
                                  << component_id
                                  << " rank=" << debug_rank
                                  << " proxy="
                                  << candidates[i].second.trigger_gain
                                  << " direct="
                                  << candidates[i].second.direct_gate
                                  << " endpoint_rank=" << endpoint_rank
                                  << " candidate_count="
                                  << candidates.size() << "\n";
                        break;
                    }
                }
                if (debug_rank < 0) {
                    std::cout << "[gate-proxy-debug] component="
                              << component_id
                              << " rank=-1 candidate_count="
                              << candidates.size() << "\n";
                }
            }
            if (static_cast<int>(candidates.size()) >
                2 * options_.shortlist_pairs_per_component) {
                // Reserve equal capacity for direct low-low gates and
                // core-boundary candidates; otherwise the much larger
                // Cartesian family can crowd out a proven direct cascade.
                std::vector<
                    std::pair<std::uint64_t, PairEvidence>> diversified;
                diversified.reserve(
                    2 * options_.shortlist_pairs_per_component);
                int direct_count = 0;
                int boundary_count = 0;
                for (const auto& candidate : candidates) {
                    if (candidate.second.direct_gate &&
                        direct_count <
                            options_.shortlist_pairs_per_component) {
                        diversified.push_back(candidate);
                        ++direct_count;
                    } else if (!candidate.second.direct_gate &&
                               boundary_count <
                                   options_.shortlist_pairs_per_component) {
                        diversified.push_back(candidate);
                        ++boundary_count;
                    }
                    if (direct_count >=
                            options_.shortlist_pairs_per_component &&
                        boundary_count >=
                            options_.shortlist_pairs_per_component) {
                        break;
                    }
                }
                candidates = std::move(diversified);
            }

            std::vector<ScoredPairProposal> component_scored(candidates.size());
#pragma omp parallel for schedule(dynamic) num_threads(options_.threads)
            for (std::size_t i = 0; i < candidates.size(); ++i) {
                const auto endpoints =
                    residual_detail::decode_pair(candidates[i].first);
                const std::vector<int> anchors{
                    endpoints.first, endpoints.second};
                const auto promotion =
                    hg_combo_test::compute_local_promotion(
                        graph, model, anchors);
                const auto summary = hg_combo_test::summarize_followers(
                    model, baseline, promotion, anchors);

                ScoredPairProposal item;
                item.first = endpoints.first;
                item.second = endpoints.second;
                item.structural_score =
                    static_cast<double>(candidates[i].second.trigger_gain) +
                    std::log1p(static_cast<double>(
                        candidates[i].second.votes));
                item.local_pair_gain = summary.total_gain;
                item.local_follower_count =
                    static_cast<int>(summary.followers.size());
                item.ranking_score =
                    static_cast<double>(summary.total_gain) +
                    std::log1p(item.structural_score);
                item.component_ids.push_back(component_id);
                component_scored[i] = std::move(item);
            }
            for (auto& item : component_scored) {
                if (item.local_pair_gain > 0) {
                    all_scored.push_back(std::move(item));
                }
            }
        }

        std::sort(all_scored.begin(), all_scored.end(),
                  [](const ScoredPairProposal& lhs,
                     const ScoredPairProposal& rhs) {
                      if (lhs.local_pair_gain != rhs.local_pair_gain) {
                          return lhs.local_pair_gain > rhs.local_pair_gain;
                      }
                      if (lhs.structural_score != rhs.structural_score) {
                          return lhs.structural_score > rhs.structural_score;
                      }
                      if (lhs.first != rhs.first) return lhs.first < rhs.first;
                      return lhs.second < rhs.second;
                  });
        if (static_cast<int>(all_scored.size()) > options_.retained_pairs) {
            all_scored.resize(options_.retained_pairs);
        }

        // Singleton gains are needed only for retained pairs.
        std::unordered_map<int, hg_combo_test::LocalHGModel> retained_models;
        std::unordered_map<int, hg_combo_test::PromotionResult> baselines;
        std::unordered_map<std::uint64_t, long long> singleton_cache;
        for (auto& item : all_scored) {
            const int component_id = item.component_ids.front();
            if (retained_models.find(component_id) == retained_models.end()) {
                const auto& comp = components.at(component_id);
                retained_models.emplace(
                    component_id,
                    hg_combo_test::build_local_model(
                        graph, component_id, comp, model_options));
                baselines.emplace(
                    component_id,
                    hg_combo_test::compute_local_promotion(
                        graph, retained_models.at(component_id), {}));
            }
            long long single_sum = 0;
            for (int anchor : {item.first, item.second}) {
                const std::uint64_t cache_key =
                    (static_cast<std::uint64_t>(
                         static_cast<std::uint32_t>(component_id)) << 32) ^
                    static_cast<std::uint32_t>(anchor);
                auto cached = singleton_cache.find(cache_key);
                if (cached == singleton_cache.end()) {
                    const std::vector<int> singleton{anchor};
                    const auto promotion =
                        hg_combo_test::compute_local_promotion(
                            graph, retained_models.at(component_id), singleton);
                    const auto summary =
                        hg_combo_test::summarize_followers(
                            retained_models.at(component_id),
                            baselines.at(component_id), promotion, singleton);
                    cached = singleton_cache.emplace(
                        cache_key, summary.total_gain).first;
                }
                single_sum += cached->second;
            }
            item.local_single_gain_sum = single_sum;
            item.local_synergy = item.local_pair_gain - single_sum;
            item.ranking_score =
                static_cast<double>(item.local_pair_gain) +
                1.5 * static_cast<double>(
                    std::max<long long>(0, item.local_synergy));
        }
        std::sort(all_scored.begin(), all_scored.end(),
                  [](const ScoredPairProposal& lhs,
                     const ScoredPairProposal& rhs) {
                      if (lhs.ranking_score != rhs.ranking_score) {
                          return lhs.ranking_score > rhs.ranking_score;
                      }
                      return lhs.local_pair_gain > rhs.local_pair_gain;
                  });
        return all_scored;
    }

private:
    GateCascadeOptions options_;
};

}  // namespace atr
