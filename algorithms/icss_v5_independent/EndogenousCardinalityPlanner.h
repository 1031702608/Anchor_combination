#pragma once

// Budget-driven, endogenous-cardinality large-neighborhood planner.
//
// This module does not choose from a fixed list of destroy sizes and it does
// not cap the number of actions in a bundle.  Starting from the current
// incumbent, it grows several deterministic profit paths.  At every step the
// action union determines its own number of newly required anchors, and the
// exact singleton-removal profile supplies the corresponding destroy cost.
// Growth stops only because:
//   * no remaining action changes the union;
//   * the input anchor budget would be exceeded; or
//   * the selected marginal policy proves unprofitable.
//
// A revenue-only path deliberately continues across negative proxy valleys.
// This is important for truss cascades, whose joint exact gain need not be
// submodular.  The planner is only a proposal mechanism: the caller must
// evaluate every returned budget-neutral exchange with the exact objective.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <set>
#include <unordered_set>
#include <utility>
#include <vector>

namespace atr {

// Read-only view of one variable-arity structural action.
struct EndogenousActionView {
    // Index in the caller's pass-local action array.
    std::size_t action_index = 0;

    // Sorted, unique edge IDs jointly required by this action.
    const std::vector<int>* anchors = nullptr;

    // Optional follower features used to discount overlap between actions.
    // Canonical actions expose certificate samples; original actions expose
    // their locally promoted followers.  An empty feature set leaves revenue
    // additive because no reliable overlap evidence is available.
    const std::vector<int>* coverage_features = nullptr;

    // Incumbent-conditioned structural revenue before making room for the
    // action.  Removal cost is charged separately from the exact loss curve.
    long double residual_revenue = 0.0L;
    int source_group = 0;
};

// One arbitrary-cardinality bundle proposed for exact evaluation.
struct EndogenousNeighborhoodProposal {
    std::vector<std::size_t> action_indices;
    std::vector<int> required_anchors;
    std::size_t addition_count = 0;
    long double surrogate_revenue = 0.0L;
    long double estimated_removal_cost = 0.0L;
    long double surrogate_net_gain = 0.0L;
};

struct EndogenousCardinalityOptions {
    // Work bound only: this limits how many complete bundles are handed to
    // the expensive exact simulator.  It never limits bundle arity or the
    // number of added/removed anchors.
    std::size_t maximum_exact_proposals = 64;

    // Cheap surrogate-planning wall time. Zero means unlimited. This is an
    // anytime work deadline, not an admissible-cardinality rule: no action
    // count or anchor count is declared illegal, and any path may grow to the
    // input budget while time remains.
    long long maximum_planning_microseconds = 0;
};

class EndogenousCardinalityPlanner {
public:
    explicit EndogenousCardinalityPlanner(
        EndogenousCardinalityOptions options = {})
        : options_(options) {}

    std::vector<EndogenousNeighborhoodProposal> plan(
        const std::vector<int>& current_anchors,
        const std::vector<EndogenousActionView>& actions,
        const std::vector<long long>& removal_loss,
        const std::vector<std::size_t>& weak_removal_order,
        std::size_t budget,
        const std::vector<std::size_t>& preferred_seeds = {}) const {
        if (budget == 0 ||
            current_anchors.size() != removal_loss.size() ||
            current_anchors.size() != weak_removal_order.size()) {
            return {};
        }
        const auto planning_start =
            std::chrono::steady_clock::now();
        auto planning_deadline_reached = [&]() {
            return options_.maximum_planning_microseconds > 0 &&
                std::chrono::duration_cast<
                    std::chrono::microseconds>(
                    std::chrono::steady_clock::now() -
                    planning_start).count() >=
                    options_
                        .maximum_planning_microseconds;
        };

        std::unordered_set<int> incumbent(
            current_anchors.begin(), current_anchors.end());

        enum class PathPolicy {
            NetProfit,
            ProfitDensity,
            DistortedProfit,
            RevenueDensity
        };

        struct PathState {
            std::vector<char> used;
            std::vector<std::size_t> selected_actions;
            std::vector<int> required_anchors;
            std::unordered_set<int> covered_features;
            std::size_t additions = 0;
            long double revenue = 0.0L;
            long double removal_cost = 0.0L;
        };

        struct Extension {
            bool valid = false;
            std::size_t action = 0;
            std::vector<int> required_anchors;
            std::size_t additions = 0;
            long double marginal_revenue = 0.0L;
            long double removal_cost = 0.0L;
            long double score = 0.0L;
        };

        auto count_additions =
            [&](const std::vector<int>& required) {
                std::size_t count = 0;
                for (int edge : required) {
                    if (incumbent.find(edge) == incumbent.end()) {
                        ++count;
                    }
                }
                return count;
            };

        auto destroy_cost =
            [&](const std::vector<int>& required,
                std::size_t additions) {
                long double cost = 0.0L;
                std::size_t removed = 0;
                for (std::size_t position :
                     weak_removal_order) {
                    const int incumbent_edge =
                        current_anchors[position];
                    if (std::binary_search(
                            required.begin(),
                            required.end(),
                            incumbent_edge)) {
                        continue;
                    }
                    cost += static_cast<long double>(
                        removal_loss[position]);
                    if (++removed == additions) break;
                }
                if (removed != additions) {
                    return std::numeric_limits<
                        long double>::infinity();
                }
                return cost;
            };

        auto marginal_revenue =
            [](const EndogenousActionView& action,
               const std::unordered_set<int>& covered) {
                if (action.residual_revenue <= 0.0L) {
                    return 0.0L;
                }
                if (action.coverage_features == nullptr ||
                    action.coverage_features->empty()) {
                    return action.residual_revenue;
                }
                std::size_t uncovered = 0;
                for (int feature :
                     *action.coverage_features) {
                    if (covered.find(feature) == covered.end()) {
                        ++uncovered;
                    }
                }
                return action.residual_revenue *
                    static_cast<long double>(uncovered) /
                    static_cast<long double>(
                        action.coverage_features->size());
            };

        auto make_extension =
            [&](const PathState& state,
                std::size_t action_index,
                PathPolicy policy) {
                Extension extension;
                if (action_index >= actions.size() ||
                    state.used[action_index]) {
                    return extension;
                }
                const EndogenousActionView& action =
                    actions[action_index];
                if (action.anchors == nullptr ||
                    action.anchors->empty()) {
                    return extension;
                }

                extension.required_anchors.reserve(
                    state.required_anchors.size() +
                    action.anchors->size());
                std::set_union(
                    state.required_anchors.begin(),
                    state.required_anchors.end(),
                    action.anchors->begin(),
                    action.anchors->end(),
                    std::back_inserter(
                        extension.required_anchors));
                if (extension.required_anchors ==
                    state.required_anchors) {
                    return Extension{};
                }
                extension.additions =
                    count_additions(
                        extension.required_anchors);
                if (extension.additions == 0 ||
                    extension.additions > budget) {
                    return Extension{};
                }

                extension.removal_cost =
                    destroy_cost(
                        extension.required_anchors,
                        extension.additions);
                if (!std::isfinite(
                        static_cast<double>(
                            extension.removal_cost))) {
                    return Extension{};
                }
                extension.marginal_revenue =
                    marginal_revenue(
                        action,
                        state.covered_features);
                const long double incremental_cost =
                    extension.removal_cost -
                    state.removal_cost;
                const std::size_t incremental_anchors =
                    std::max<std::size_t>(
                        1,
                        extension.additions -
                            state.additions);
                const long double profit =
                    extension.marginal_revenue -
                    incremental_cost;

                switch (policy) {
                case PathPolicy::NetProfit:
                    extension.score = profit;
                    break;
                case PathPolicy::ProfitDensity:
                    extension.score =
                        profit /
                        static_cast<long double>(
                            incremental_anchors);
                    break;
                case PathPolicy::DistortedProfit: {
                    // Distorted greedy gradually raises the weight of
                    // structural revenue as the endogenous action union
                    // consumes budget.  No target cardinality is supplied.
                    const long double progress =
                        static_cast<long double>(
                            extension.additions) /
                        static_cast<long double>(budget);
                    const long double distortion =
                        std::exp(progress - 1.0L);
                    extension.score =
                        distortion *
                            extension.marginal_revenue -
                        incremental_cost;
                    break;
                }
                case PathPolicy::RevenueDensity:
                    extension.score =
                        extension.marginal_revenue /
                        static_cast<long double>(
                            incremental_anchors);
                    break;
                }
                extension.action = action_index;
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
                if (lhs.additions != rhs.additions) {
                    return lhs.additions < rhs.additions;
                }
                const EndogenousActionView& left =
                    actions[lhs.action];
                const EndogenousActionView& right =
                    actions[rhs.action];
                if (left.source_group != right.source_group) {
                    return left.source_group <
                           right.source_group;
                }
                return *left.anchors < *right.anchors;
            };

        std::map<
            std::vector<int>,
            EndogenousNeighborhoodProposal> unique_proposals;

        auto record_state =
            [&](const PathState& state) {
                // Single actions were already tested exactly by the caller.
                if (state.selected_actions.size() < 2 ||
                    state.additions == 0) {
                    return;
                }
                EndogenousNeighborhoodProposal proposal;
                proposal.action_indices =
                    state.selected_actions;
                proposal.required_anchors =
                    state.required_anchors;
                proposal.addition_count =
                    state.additions;
                proposal.surrogate_revenue =
                    state.revenue;
                proposal.estimated_removal_cost =
                    state.removal_cost;
                proposal.surrogate_net_gain =
                    state.revenue -
                    state.removal_cost;
                auto existing = unique_proposals.find(
                    proposal.required_anchors);
                if (existing == unique_proposals.end() ||
                    proposal.surrogate_net_gain >
                        existing->second
                            .surrogate_net_gain) {
                    unique_proposals[
                        proposal.required_anchors] =
                        std::move(proposal);
                }
            };

        auto apply_extension =
            [&](PathState* state,
                Extension extension) {
                const EndogenousActionView& action =
                    actions[extension.action];
                state->used[extension.action] = 1;
                state->selected_actions.push_back(
                    extension.action);
                state->required_anchors =
                    std::move(
                        extension.required_anchors);
                state->additions =
                    extension.additions;
                state->revenue +=
                    extension.marginal_revenue;
                state->removal_cost =
                    extension.removal_cost;
                if (action.coverage_features != nullptr) {
                    state->covered_features.insert(
                        action.coverage_features->begin(),
                        action.coverage_features->end());
                }
            };

        auto grow_path =
            [&](PathPolicy policy,
                std::size_t seed) {
                PathState state;
                state.used.assign(actions.size(), 0);

                if (seed < actions.size()) {
                    Extension seeded =
                        make_extension(
                            state, seed, policy);
                    if (!seeded.valid) return;
                    // A preferred seed is an exact singleton near miss.
                    // Keep it even when the current proxy is negative so a
                    // larger union can cross the valley.
                    apply_extension(
                        &state, std::move(seeded));
                }

                while (state.additions < budget) {
                    if (planning_deadline_reached()) break;
                    Extension best;
                    for (std::size_t index = 0;
                         index < actions.size();
                         ++index) {
                        Extension candidate =
                            make_extension(
                                state, index, policy);
                        if (extension_better(
                                candidate, best)) {
                            best = std::move(candidate);
                        }
                    }
                    if (!best.valid) break;

                    // Profit paths terminate from their own marginal
                    // evidence.  The revenue path is the deliberate
                    // non-submodular escape route and may cross negative
                    // removal-cost valleys until budget/exhaustion.
                    if (policy !=
                            PathPolicy::RevenueDensity &&
                        best.score <= 0.0L) {
                        break;
                    }
                    if (policy ==
                            PathPolicy::RevenueDensity &&
                        best.marginal_revenue <= 0.0L) {
                        break;
                    }
                    apply_extension(
                        &state, std::move(best));
                    record_state(state);
                }
            };

        std::vector<std::size_t> seeds;
        seeds.push_back(actions.size());  // Unseeded path.
        std::unordered_set<std::size_t> seen_seeds;
        for (std::size_t seed : preferred_seeds) {
            if (seed < actions.size() &&
                seen_seeds.insert(seed).second) {
                seeds.push_back(seed);
            }
        }

        const PathPolicy policies[] = {
            PathPolicy::NetProfit,
            PathPolicy::ProfitDensity,
            PathPolicy::DistortedProfit,
            PathPolicy::RevenueDensity};
        for (PathPolicy policy : policies) {
            for (std::size_t seed : seeds) {
                if (planning_deadline_reached()) break;
                grow_path(policy, seed);
            }
            if (planning_deadline_reached()) break;
        }

        std::vector<EndogenousNeighborhoodProposal> proposals;
        proposals.reserve(unique_proposals.size());
        for (auto& entry : unique_proposals) {
            proposals.push_back(std::move(entry.second));
        }
        auto proposal_better =
            [](const EndogenousNeighborhoodProposal& lhs,
               const EndogenousNeighborhoodProposal& rhs) {
                if (lhs.surrogate_net_gain !=
                    rhs.surrogate_net_gain) {
                    return lhs.surrogate_net_gain >
                           rhs.surrogate_net_gain;
                }
                if (lhs.surrogate_revenue !=
                    rhs.surrogate_revenue) {
                    return lhs.surrogate_revenue >
                           rhs.surrogate_revenue;
                }
                if (lhs.addition_count !=
                    rhs.addition_count) {
                    return lhs.addition_count <
                           rhs.addition_count;
                }
                return lhs.required_anchors <
                       rhs.required_anchors;
            };
        std::sort(
            proposals.begin(),
            proposals.end(),
            proposal_better);

        if (options_.maximum_exact_proposals == 0 ||
            proposals.size() <=
                options_.maximum_exact_proposals) {
            return proposals;
        }

        // Preserve both high-net proposals and cardinality diversity.  The
        // work cap controls exact calls only; it never declares any destroy
        // size illegal.  A base-2 low-discrepancy lane samples the observed
        // cardinality frontier without a fixed list such as {1,2,4,...}.
        std::map<
            std::size_t,
            std::size_t> best_by_cardinality;
        for (std::size_t index = 0;
             index < proposals.size();
             ++index) {
            best_by_cardinality.emplace(
                proposals[index].addition_count,
                index);
        }
        std::vector<std::size_t> cardinality_frontier;
        cardinality_frontier.reserve(
            best_by_cardinality.size());
        for (const auto& entry : best_by_cardinality) {
            cardinality_frontier.push_back(entry.second);
        }

        auto radical_inverse_base_two =
            [](std::size_t index) {
                long double value = 0.0L;
                long double place = 0.5L;
                while (index != 0) {
                    if (index & 1U) value += place;
                    index >>= 1U;
                    place *= 0.5L;
                }
                return value;
            };

        std::vector<EndogenousNeighborhoodProposal> selected;
        selected.reserve(options_.maximum_exact_proposals);
        std::unordered_set<std::size_t> chosen;
        std::size_t net_rank = 0;
        std::size_t low_discrepancy_index = 1;
        while (selected.size() <
               options_.maximum_exact_proposals) {
            std::size_t index = proposals.size();
            if (selected.size() % 2 == 0) {
                while (net_rank < proposals.size() &&
                       !chosen.insert(net_rank).second) {
                    ++net_rank;
                }
                if (net_rank < proposals.size()) {
                    index = net_rank++;
                }
            } else if (!cardinality_frontier.empty()) {
                for (std::size_t attempts = 0;
                     attempts <
                         cardinality_frontier.size();
                     ++attempts) {
                    const long double quantile =
                        radical_inverse_base_two(
                            low_discrepancy_index++);
                    const std::size_t position =
                        std::min(
                            cardinality_frontier.size() - 1,
                            static_cast<std::size_t>(
                                quantile *
                                cardinality_frontier.size()));
                    const std::size_t candidate =
                        cardinality_frontier[position];
                    if (chosen.insert(candidate).second) {
                        index = candidate;
                        break;
                    }
                }
            }
            if (index == proposals.size()) {
                while (net_rank < proposals.size() &&
                       !chosen.insert(net_rank).second) {
                    ++net_rank;
                }
                if (net_rank == proposals.size()) break;
                index = net_rank++;
            }
            selected.push_back(
                std::move(proposals[index]));
        }
        std::sort(
            selected.begin(),
            selected.end(),
            proposal_better);
        return selected;
    }

private:
    EndogenousCardinalityOptions options_;
};

}  // namespace atr
