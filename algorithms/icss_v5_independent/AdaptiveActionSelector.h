#pragma once

// Adaptive, variable-cardinality anchor actions.
//
// A fixed pair/triple search is not appropriate for ATR: the number of
// anchors required to close a support deficit depends on the local hull.
// This module therefore:
//   1. constructs the missing-anchor requirements of every core edge;
//   2. builds actions whose cardinality is determined by the observed deficit;
//   3. ranks thousands of actions with an event-driven k+1 peel;
//   4. validates a small beam with the full multi-level local cascade model;
//   5. keeps adding one- or two-edge residual closures while gain increases.
//
// The structures below are deliberately independent of the global portfolio
// optimizer.  An AdaptiveAnchorAction is a reusable unit with an explicit
// anchor cost and follower set.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <queue>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "CriticalTriangleGateScorer.h"

namespace atr {

struct AdaptiveActionOptions {
    // Components are ranked by core size; small components remain cheap.
    int component_limit = 64;
    double high_level_component_fraction = 0.25;

    // Different first requirements can lead to different reusable anchor
    // unions, so retain a small number of alternatives per core edge.
    int alternatives_per_core = 2;

    // Only the fast-peel leaders receive the full multi-level local model.
    int exact_beam_per_component = 4;

    // Core actions are generated only around the most rescueable failed
    // cores.  This is a runtime bound; it does not constrain action arity.
    int core_seed_limit_per_component = 32;

    // Bound the number of event-driven peels in one component before the
    // exact beam. Gate atoms are considered separately and cannot be crowded
    // out by this bound.
    int fast_candidate_limit_per_component = 96;

    // Strong gate atoms already passed a full local evaluation. Retest a few
    // of them even if a noisy first-level proxy would place them below beam.
    int gate_exact_per_component = 4;

    // Gate discovery bounds. Direct low-low closures and conditioned
    // core-boundary closures keep separate quotas in the gate module.
    int gate_shortlist_per_pattern = 128;
    int gate_spillover_seed_limit = 32;
    int gate_conditional_core_partners = 16;

    // At each expansion step, evaluate only the strongest residual closures.
    int extension_limit = 4;

    // Safety bound for this legacy residual-closure *atom generator* only.
    // It is not the UCAP neighborhood size: canonical actions may have any
    // cost up to the input budget, and EndogenousCardinalityPlanner may union
    // any number of atoms until that budget is reached.
    int max_action_size = 10;

    // Keep a small cost/gain Pareto frontier for each component. For example,
    // a 2-edge/1065-gain action and a 10-edge/1176-gain action are both useful
    // choices under different remaining budgets.
    int pareto_actions_per_component = 4;

    // Final number of actions exposed to the global portfolio.
    int retained_actions = 128;
    int threads = 8;
};

// A variable-size local action.
//
// anchors: edge IDs jointly anchored by the action.
// local_followers: promoted HG core edges (anchors excluded).
// local_gain: exact multi-level promotion sum inside the HG.
// fast_first_level_gain: event-driven k+1 proxy used before exact validation.
struct AdaptiveAnchorAction {
    std::vector<int> anchors;
    std::vector<int> local_followers;
    // Candidate-family identifier used by the stratified exact portfolio.
    // Examples: canonical suffix, original critical gate, residual repair.
    int source_group = 0;
    int component_id = -1;
    int core_trussness = 0;
    long long fast_first_level_gain = 0;
    long long local_gain = 0;
    double gain_per_anchor = 0.0;

    // Optional canonical-certificate metadata.  Existing gate/proxy actions
    // leave these fields empty.  The sample is a deterministic bottom-hash
    // sample of certified followers and is used only to rank actions against
    // a conditioned incumbent; exact full-graph evaluation still decides
    // every accepted exchange.
    long long certified_gain_lower_bound = 0;
    int certificate_target_trussness = 0;
    std::vector<int> certified_follower_sample;
};

namespace adaptive_detail {

inline std::vector<int> normalized_action(std::vector<int> anchors) {
    std::sort(anchors.begin(), anchors.end());
    anchors.erase(std::unique(anchors.begin(), anchors.end()), anchors.end());
    return anchors;
}

// One incidence says that removing one core-side edge can invalidate a
// triangle supporting target_core. other_* identifies the triangle's other
// side so support is decremented only while that side is active.
struct CoreIncidence {
    int target_core = -1;
    int other_core = -1;
    int other_sub = -1;
};

struct FastCascadeState {
    std::vector<char> alive_core;
    std::vector<int> deficit_at_removal;
};

class FastOneLevelCascade {
public:
    FastOneLevelCascade(
        const Graph& graph,
        const hg_combo_test::LocalHGModel& model)
        : graph_(graph),
          model_(model),
          target_k_(model.k + 1),
          support_threshold_(model.k - 1),
          incidences_(model.core_edges.size()) {
        build_incidences();
        baseline_ = peel({});
    }

    const FastCascadeState& baseline() const { return baseline_; }

    // Returns newly surviving non-anchor core edges at level k+1.
    long long gain(
        const std::vector<int>& anchors,
        std::vector<int>* followers = nullptr) const {
        const FastCascadeState promoted = peel(anchors);
        std::unordered_set<int> anchor_set(anchors.begin(), anchors.end());
        long long result = 0;
        if (followers != nullptr) followers->clear();
        for (std::size_t i = 0; i < promoted.alive_core.size(); ++i) {
            if (promoted.alive_core[i] && !baseline_.alive_core[i] &&
                anchor_set.find(model_.core_edges[i]) == anchor_set.end()) {
                ++result;
                if (followers != nullptr) {
                    followers->push_back(model_.core_edges[i]);
                }
            }
        }
        return result;
    }

private:
    const Graph& graph_;
    const hg_combo_test::LocalHGModel& model_;
    int target_k_;
    int support_threshold_;
    std::vector<std::vector<CoreIncidence>> incidences_;
    FastCascadeState baseline_;

    void build_incidences() {
        for (std::size_t target = 0;
             target < model_.core_triangles.size(); ++target) {
            for (const auto& tri : model_.core_triangles[target]) {
                if (tri.e1_core_pos >= 0) {
                    incidences_[tri.e1_core_pos].push_back(
                        {static_cast<int>(target),
                         tri.e2_core_pos,
                         tri.e2_sub_pos});
                }
                if (tri.e2_core_pos >= 0) {
                    incidences_[tri.e2_core_pos].push_back(
                        {static_cast<int>(target),
                         tri.e1_core_pos,
                         tri.e1_sub_pos});
                }
            }
        }
    }

    FastCascadeState peel(const std::vector<int>& anchors) const {
        std::vector<char> anchor_sub(model_.subgraph_edges.size(), 0);
        std::vector<char> anchor_core(model_.core_edges.size(), 0);
        for (int edge : anchors) {
            const auto sub = model_.sub_pos.find(edge);
            if (sub != model_.sub_pos.end()) anchor_sub[sub->second] = 1;
            const auto core = model_.core_pos.find(edge);
            if (core != model_.core_pos.end()) anchor_core[core->second] = 1;
        }

        const std::size_t core_count = model_.core_edges.size();
        std::vector<char> alive(core_count, 1);
        std::vector<int> support(core_count, 0);
        auto side_active = [&](int edge, int sub_pos, int core_pos) {
            if (sub_pos >= 0 && anchor_sub[sub_pos]) return true;
            if (core_pos >= 0) return alive[core_pos] != 0;
            return graph_.trussness[edge] >= target_k_;
        };

        for (std::size_t target = 0; target < core_count; ++target) {
            for (const auto& tri : model_.core_triangles[target]) {
                if (side_active(tri.e1, tri.e1_sub_pos, tri.e1_core_pos) &&
                    side_active(tri.e2, tri.e2_sub_pos, tri.e2_core_pos)) {
                    ++support[target];
                }
            }
        }

        std::queue<int> pending;
        for (std::size_t i = 0; i < core_count; ++i) {
            if (!anchor_core[i] && support[i] < support_threshold_) {
                pending.push(static_cast<int>(i));
            }
        }

        FastCascadeState state;
        state.deficit_at_removal.assign(core_count, 0);
        while (!pending.empty()) {
            const int removed = pending.front();
            pending.pop();
            if (!alive[removed] || anchor_core[removed] ||
                support[removed] >= support_threshold_) {
                continue;
            }
            state.deficit_at_removal[removed] =
                support_threshold_ - support[removed];
            alive[removed] = 0;

            for (const CoreIncidence& incidence : incidences_[removed]) {
                const int affected = incidence.target_core;
                if (!alive[affected] || anchor_core[affected]) continue;
                const bool other_active = incidence.other_core >= 0
                    ? alive[incidence.other_core] != 0
                    : (incidence.other_sub >= 0 &&
                       (anchor_sub[incidence.other_sub] ||
                        model_.sub_trussness[incidence.other_sub] >=
                            target_k_));
                if (!other_active) continue;
                const int before = support[affected];
                --support[affected];
                if (before >= support_threshold_ &&
                    support[affected] < support_threshold_) {
                    pending.push(affected);
                }
            }
        }
        state.alive_core = std::move(alive);
        return state;
    }
};

// Missing anchors required to activate one currently inactive triangle.
using SupportRequirement = std::vector<int>;

inline std::vector<SupportRequirement> support_requirements(
    const Graph& graph,
    const hg_combo_test::LocalHGModel& model,
    int core_pos) {
    const int target_k = model.k + 1;
    std::vector<SupportRequirement> requirements;
    for (const auto& tri : model.core_triangles[core_pos]) {
        SupportRequirement missing;
        if (tri.e1_core_pos < 0 && graph.trussness[tri.e1] < target_k &&
            model.sub_pos.find(tri.e1) != model.sub_pos.end()) {
            missing.push_back(tri.e1);
        }
        if (tri.e2_core_pos < 0 && graph.trussness[tri.e2] < target_k &&
            model.sub_pos.find(tri.e2) != model.sub_pos.end()) {
            missing.push_back(tri.e2);
        }
        missing = normalized_action(std::move(missing));
        if (!missing.empty() && missing.size() <= 2) {
            requirements.push_back(std::move(missing));
        }
    }
    std::sort(requirements.begin(), requirements.end());
    requirements.erase(
        std::unique(requirements.begin(), requirements.end()),
        requirements.end());
    return requirements;
}

inline std::vector<std::vector<int>> build_core_actions(
    const Graph& graph,
    const hg_combo_test::LocalHGModel& model,
    const FastCascadeState& baseline,
    int core_pos,
    const AdaptiveActionOptions& options) {
    std::vector<SupportRequirement> requirements =
        support_requirements(graph, model, core_pos);
    if (requirements.empty()) return {};

    std::unordered_map<int, int> frequency;
    for (const auto& requirement : requirements) {
        for (int edge : requirement) ++frequency[edge];
    }
    std::sort(requirements.begin(), requirements.end(),
              [&](const auto& lhs, const auto& rhs) {
                  if (lhs.size() != rhs.size()) return lhs.size() < rhs.size();
                  int lhs_frequency = 0;
                  int rhs_frequency = 0;
                  int lhs_trussness = 0;
                  int rhs_trussness = 0;
                  for (int edge : lhs) {
                      lhs_frequency += frequency[edge];
                      lhs_trussness += graph.trussness[edge];
                  }
                  for (int edge : rhs) {
                      rhs_frequency += frequency[edge];
                      rhs_trussness += graph.trussness[edge];
                  }
                  if (lhs_frequency != rhs_frequency) {
                      return lhs_frequency > rhs_frequency;
                  }
                  if (lhs_trussness != rhs_trussness) {
                      return lhs_trussness > rhs_trussness;
                  }
                  return lhs < rhs;
              });

    const int observed_deficit =
        baseline.deficit_at_removal[core_pos] > 0
            ? baseline.deficit_at_removal[core_pos]
            : 1;
    const int required_supports =
        std::min<int>(observed_deficit, requirements.size());
    const int alternative_count = std::min<int>(
        options.alternatives_per_core, requirements.size());

    std::set<std::vector<int>> unique_actions;
    for (int alternative = 0;
         alternative < alternative_count; ++alternative) {
        std::vector<int> anchors = requirements[alternative];
        std::vector<char> used(requirements.size(), 0);
        used[alternative] = 1;
        int activated_supports = 1;

        while (activated_supports < required_supports) {
            int best = -1;
            int best_new_edges = 3;
            int best_reuse = -1;
            for (std::size_t i = 0; i < requirements.size(); ++i) {
                if (used[i]) continue;
                int new_edges = 0;
                int reuse = 0;
                for (int edge : requirements[i]) {
                    if (std::find(anchors.begin(), anchors.end(), edge) ==
                        anchors.end()) {
                        ++new_edges;
                    } else {
                        ++reuse;
                    }
                }
                if (new_edges < best_new_edges ||
                    (new_edges == best_new_edges && reuse > best_reuse)) {
                    best = static_cast<int>(i);
                    best_new_edges = new_edges;
                    best_reuse = reuse;
                }
            }
            if (best < 0) break;
            used[best] = 1;
            anchors.insert(
                anchors.end(),
                requirements[best].begin(),
                requirements[best].end());
            anchors = normalized_action(std::move(anchors));
            ++activated_supports;
        }
        if (!anchors.empty() &&
            static_cast<int>(anchors.size()) <= options.max_action_size) {
            unique_actions.insert(std::move(anchors));
        }
    }
    return {unique_actions.begin(), unique_actions.end()};
}

inline hg_combo_test::FollowerSummary exact_local_summary(
    const Graph& graph,
    const hg_combo_test::LocalHGModel& model,
    const hg_combo_test::PromotionResult& baseline,
    const std::vector<int>& anchors) {
    const auto promotion =
        hg_combo_test::compute_local_promotion(graph, model, anchors);
    return hg_combo_test::summarize_followers(
        model, baseline, promotion, anchors);
}

}  // namespace adaptive_detail

class AdaptiveActionSelector {
public:
    explicit AdaptiveActionSelector(AdaptiveActionOptions options = {})
        : options_(options) {}

    std::vector<AdaptiveAnchorAction> select(
        const Graph& graph,
        const std::unordered_map<int, component>& components) const {
        // The spillover-aware gate proxy provides a compact set of atomic
        // one-/two-edge closures. These are starting points, not a fixed
        // action arity: the residual expansion below may grow any of them.
        GateCascadeOptions gate_options;
        gate_options.component_limit = options_.component_limit;
        gate_options.high_level_component_fraction =
            options_.high_level_component_fraction;
        gate_options.threads = options_.threads;
        gate_options.shortlist_pairs_per_component =
            options_.gate_shortlist_per_pattern;
        gate_options.spillover_seed_limit =
            options_.gate_spillover_seed_limit;
        gate_options.conditional_core_partners =
            options_.gate_conditional_core_partners;
        gate_options.retained_pairs =
            std::max(options_.retained_actions, 64);
        const std::vector<ScoredPairProposal> gate_atoms =
            CriticalTriangleGateScorer(gate_options).score(
                graph, components);
        std::unordered_map<int, std::vector<ScoredPairProposal>>
            gate_atoms_by_component;
        for (const auto& atom : gate_atoms) {
            if (atom.component_ids.empty()) continue;
            gate_atoms_by_component[atom.component_ids.front()].push_back(
                atom);
        }

        std::vector<std::pair<int, std::size_t>> component_order;
        component_order.reserve(components.size());
        for (const auto& entry : components) {
            component_order.push_back(
                {entry.first, entry.second.edge3.size()});
        }
        std::sort(component_order.begin(), component_order.end(),
                  [](const auto& lhs, const auto& rhs) {
                      if (lhs.second != rhs.second) {
                          return lhs.second > rhs.second;
                      }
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

        std::vector<AdaptiveAnchorAction> all_actions;
        hg_combo_test::Options model_options;
        for (const auto& ranked_component : component_order) {
            const int component_id = ranked_component.first;
            const auto component_it = components.find(component_id);
            if (component_it == components.end()) continue;
            const auto model = hg_combo_test::build_local_model(
                graph, component_id, component_it->second, model_options);
            if (model.core_edges.empty()) continue;

            const adaptive_detail::FastOneLevelCascade fast(graph, model);
            std::set<std::vector<int>> unique_candidates;
            const auto component_atoms =
                gate_atoms_by_component.find(component_id);
            std::map<std::vector<int>, long long> gate_gain;
            if (component_atoms != gate_atoms_by_component.end()) {
                for (const auto& atom : component_atoms->second) {
                    const std::vector<int> pair =
                        adaptive_detail::normalized_action(
                            {atom.first, atom.second});
                    unique_candidates.insert(pair);
                    gate_gain[pair] = std::max(
                        gate_gain[pair], atom.local_pair_gain);
                }
            }

            // A core is promising when it failed with a small deficit and
            // participates in many triangles. This cheap ordering replaces
            // an all-core candidate expansion.
            std::vector<int> ranked_cores(model.core_edges.size());
            for (std::size_t i = 0; i < ranked_cores.size(); ++i) {
                ranked_cores[i] = static_cast<int>(i);
            }
            std::sort(ranked_cores.begin(), ranked_cores.end(),
                      [&](int lhs, int rhs) {
                          const int lhs_deficit = std::max(
                              1, fast.baseline().deficit_at_removal[lhs]);
                          const int rhs_deficit = std::max(
                              1, fast.baseline().deficit_at_removal[rhs]);
                          const double lhs_score =
                              static_cast<double>(
                                  model.core_triangles[lhs].size()) /
                              lhs_deficit;
                          const double rhs_score =
                              static_cast<double>(
                                  model.core_triangles[rhs].size()) /
                              rhs_deficit;
                          if (lhs_score != rhs_score) {
                              return lhs_score > rhs_score;
                          }
                          return model.core_edges[lhs] <
                                 model.core_edges[rhs];
                      });
            if (static_cast<int>(ranked_cores.size()) >
                options_.core_seed_limit_per_component) {
                ranked_cores.resize(
                    options_.core_seed_limit_per_component);
            }
            for (int core_pos : ranked_cores) {
                const auto actions = adaptive_detail::build_core_actions(
                    graph, model, fast.baseline(),
                    core_pos, options_);
                unique_candidates.insert(actions.begin(), actions.end());
            }
            std::vector<std::vector<int>> candidates(
                unique_candidates.begin(), unique_candidates.end());
            std::vector<long long> fast_gain(candidates.size(), 0);
#pragma omp parallel for schedule(dynamic) num_threads(options_.threads)
            for (std::size_t i = 0; i < candidates.size(); ++i) {
                fast_gain[i] = fast.gain(candidates[i]);
            }

            std::vector<std::size_t> fast_order(candidates.size());
            for (std::size_t i = 0; i < candidates.size(); ++i) {
                fast_order[i] = i;
            }
            std::sort(fast_order.begin(), fast_order.end(),
                      [&](std::size_t lhs, std::size_t rhs) {
                          const double lhs_density =
                              candidates[lhs].empty() ? 0.0 :
                              static_cast<double>(fast_gain[lhs]) /
                                  candidates[lhs].size();
                          const double rhs_density =
                              candidates[rhs].empty() ? 0.0 :
                              static_cast<double>(fast_gain[rhs]) /
                                  candidates[rhs].size();
                          if (lhs_density != rhs_density) {
                              return lhs_density > rhs_density;
                          }
                          if (fast_gain[lhs] != fast_gain[rhs]) {
                              return fast_gain[lhs] > fast_gain[rhs];
                          }
                          return candidates[lhs] < candidates[rhs];
                      });

            // First bound proxy work exposed to the exact stage.
            if (static_cast<int>(fast_order.size()) >
                options_.fast_candidate_limit_per_component) {
                fast_order.resize(
                    options_.fast_candidate_limit_per_component);
            }

            std::vector<std::size_t> exact_order;
            for (int i = 0;
                 i < std::min<int>(
                     options_.exact_beam_per_component,
                     fast_order.size());
                 ++i) {
                exact_order.push_back(fast_order[i]);
            }

            // Gate atoms have an already verified multi-level score. Add the
            // strongest few explicitly so proxy noise cannot discard a large
            // non-submodular cascade.
            std::vector<std::pair<long long, std::size_t>> ranked_gate;
            for (std::size_t i = 0; i < candidates.size(); ++i) {
                const auto found = gate_gain.find(candidates[i]);
                if (found != gate_gain.end()) {
                    ranked_gate.push_back({found->second, i});
                }
            }
            std::sort(ranked_gate.begin(), ranked_gate.end(),
                      [](const auto& lhs, const auto& rhs) {
                          if (lhs.first != rhs.first) {
                              return lhs.first > rhs.first;
                          }
                          return lhs.second < rhs.second;
                      });
            if (static_cast<int>(ranked_gate.size()) >
                options_.gate_exact_per_component) {
                ranked_gate.resize(options_.gate_exact_per_component);
            }
            for (const auto& item : ranked_gate) {
                if (std::find(
                        exact_order.begin(), exact_order.end(),
                        item.second) == exact_order.end()) {
                    exact_order.push_back(item.second);
                }
            }

            const auto exact_baseline =
                hg_combo_test::compute_local_promotion(graph, model, {});
            std::vector<AdaptiveAnchorAction> component_actions;
            for (std::size_t candidate_index : exact_order) {
                AdaptiveAnchorAction action;
                action.anchors = candidates[candidate_index];
                action.component_id = component_id;
                action.core_trussness = model.k;
                action.fast_first_level_gain = fast_gain[candidate_index];
                auto summary = adaptive_detail::exact_local_summary(
                    graph, model, exact_baseline, action.anchors);
                action.local_gain = summary.total_gain;
                action.local_followers = std::move(summary.followers);
                action.gain_per_anchor = action.anchors.empty() ? 0.0 :
                    static_cast<double>(action.local_gain) /
                        action.anchors.size();
                if (action.local_gain > 0) {
                    component_actions.push_back(action);
                }

                // Residual-closure expansion. Candidate extensions may contain
                // one or two edges, so action cardinality adapts naturally.
                const bool allow_expansion =
                    !fast_order.empty() &&
                    candidate_index == fast_order.front();
                while (allow_expansion &&
                       static_cast<int>(action.anchors.size()) <
                       options_.max_action_size) {
                    const auto current_promotion =
                        hg_combo_test::compute_local_promotion(
                            graph, model, action.anchors);
                    const int target_k = model.k + 1;
                    std::unordered_set<int> anchored(
                        action.anchors.begin(), action.anchors.end());
                    std::map<std::vector<int>, double> extension_score;
                    auto side_active = [&](int edge, int core_pos) {
                        if (anchored.find(edge) != anchored.end()) return true;
                        if (core_pos >= 0) {
                            return current_promotion.level[core_pos] >=
                                   target_k;
                        }
                        return graph.trussness[edge] >= target_k;
                    };

                    for (std::size_t core_pos = 0;
                         core_pos < model.core_edges.size(); ++core_pos) {
                        if (current_promotion.level[core_pos] >= target_k) {
                            continue;
                        }
                        int active_support = 0;
                        std::vector<std::vector<int>> residual;
                        for (const auto& tri :
                             model.core_triangles[core_pos]) {
                            const bool first = side_active(
                                tri.e1, tri.e1_core_pos);
                            const bool second = side_active(
                                tri.e2, tri.e2_core_pos);
                            if (first && second) {
                                ++active_support;
                                continue;
                            }
                            std::vector<int> missing;
                            if (!first &&
                                model.sub_pos.find(tri.e1) !=
                                    model.sub_pos.end()) {
                                missing.push_back(tri.e1);
                            }
                            if (!second &&
                                model.sub_pos.find(tri.e2) !=
                                    model.sub_pos.end()) {
                                missing.push_back(tri.e2);
                            }
                            missing = adaptive_detail::normalized_action(
                                std::move(missing));
                            if (!missing.empty() && missing.size() <= 2) {
                                residual.push_back(std::move(missing));
                            }
                        }
                        const int deficit =
                            (target_k - 2) - active_support;
                        if (deficit <= 0) continue;
                        for (const auto& extension : residual) {
                            extension_score[extension] +=
                                1.0 / static_cast<double>(deficit);
                        }
                    }
                    if (extension_score.empty()) break;

                    std::vector<std::pair<std::vector<int>, double>>
                        extensions(
                            extension_score.begin(), extension_score.end());
                    std::sort(extensions.begin(), extensions.end(),
                              [](const auto& lhs, const auto& rhs) {
                                  if (lhs.second != rhs.second) {
                                      return lhs.second > rhs.second;
                                  }
                                  if (lhs.first.size() != rhs.first.size()) {
                                      return lhs.first.size() <
                                             rhs.first.size();
                                  }
                                  return lhs.first < rhs.first;
                              });
                    if (static_cast<int>(extensions.size()) >
                        options_.extension_limit) {
                        extensions.resize(options_.extension_limit);
                    }

                    long long best_gain = action.local_gain;
                    std::vector<int> best_anchors;
                    hg_combo_test::FollowerSummary best_summary;
                    for (const auto& extension : extensions) {
                        std::vector<int> trial = action.anchors;
                        trial.insert(
                            trial.end(),
                            extension.first.begin(),
                            extension.first.end());
                        trial = adaptive_detail::normalized_action(
                            std::move(trial));
                        if (trial.size() == action.anchors.size() ||
                            static_cast<int>(trial.size()) >
                                options_.max_action_size) {
                            continue;
                        }
                        auto trial_summary =
                            adaptive_detail::exact_local_summary(
                                graph, model, exact_baseline, trial);
                        if (trial_summary.total_gain > best_gain) {
                            best_gain = trial_summary.total_gain;
                            best_anchors = std::move(trial);
                            best_summary = std::move(trial_summary);
                        }
                    }
                    if (best_anchors.empty()) break;
                    action.anchors = std::move(best_anchors);
                    action.local_gain = best_gain;
                    action.local_followers =
                        std::move(best_summary.followers);
                    action.gain_per_anchor =
                        static_cast<double>(action.local_gain) /
                        action.anchors.size();
                    action.fast_first_level_gain =
                        fast.gain(action.anchors);
                    component_actions.push_back(action);
                }
            }

            // Deduplicate anchor sets, then retain the cost/gain Pareto
            // frontier. A dominates B only when it costs no more anchors and
            // has at least as much exact local gain.
            std::map<std::vector<int>, AdaptiveAnchorAction> deduplicated;
            for (auto& action : component_actions) {
                auto found = deduplicated.find(action.anchors);
                if (found == deduplicated.end() ||
                    action.local_gain > found->second.local_gain) {
                    deduplicated[action.anchors] = std::move(action);
                }
            }
            std::vector<AdaptiveAnchorAction> frontier;
            for (auto& entry : deduplicated) {
                const AdaptiveAnchorAction& candidate = entry.second;
                bool dominated = false;
                for (const auto& other_entry : deduplicated) {
                    const AdaptiveAnchorAction& other = other_entry.second;
                    const bool no_more_cost =
                        other.anchors.size() <= candidate.anchors.size();
                    const bool no_less_gain =
                        other.local_gain >= candidate.local_gain;
                    const bool strict =
                        other.anchors.size() < candidate.anchors.size() ||
                        other.local_gain > candidate.local_gain;
                    if (no_more_cost && no_less_gain && strict) {
                        dominated = true;
                        break;
                    }
                }
                if (!dominated && candidate.local_gain > 0) {
                    frontier.push_back(candidate);
                }
            }
            std::sort(frontier.begin(), frontier.end(),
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
            if (static_cast<int>(frontier.size()) >
                options_.pareto_actions_per_component) {
                frontier.resize(
                    options_.pareto_actions_per_component);
            }
            for (auto& action : frontier) {
                all_actions.push_back(std::move(action));
            }
        }

        std::sort(all_actions.begin(), all_actions.end(),
                  [](const AdaptiveAnchorAction& lhs,
                     const AdaptiveAnchorAction& rhs) {
                      if (lhs.gain_per_anchor != rhs.gain_per_anchor) {
                          return lhs.gain_per_anchor >
                                 rhs.gain_per_anchor;
                      }
                      if (lhs.local_gain != rhs.local_gain) {
                          return lhs.local_gain > rhs.local_gain;
                      }
                      return lhs.component_id < rhs.component_id;
                  });
        if (static_cast<int>(all_actions.size()) >
            options_.retained_actions) {
            all_actions.resize(options_.retained_actions);
        }
        return all_actions;
    }

private:
    AdaptiveActionOptions options_;
};

}  // namespace atr
