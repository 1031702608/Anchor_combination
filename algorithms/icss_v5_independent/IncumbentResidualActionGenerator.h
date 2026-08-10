#pragma once

// Incumbent-conditioned residual structural action generation.
//
// The exact trussness state under the current anchor set becomes the new
// local baseline. Existing anchors are represented as permanent high-level
// boundary edges, and the ordinary variable-arity HG action generator is run
// on the remaining support deficits. If a generated requirement contains an
// incumbent anchor, that already-free requirement is removed rather than
// discarding the complete action.

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "AdaptiveActionSelector.h"
#include "TrussGainEvaluator.h"
#include "algorithms.h"

namespace atr {

struct IncumbentResidualOptions {
    int threads = 8;

    // Work controls only. AdaptiveAnchorAction::anchors remains
    // variable-cardinality and is bounded by the input budget downstream.
    int component_work_limit = 16;
    int retained_action_work_limit = 96;
    int source_group = 2;
};

struct IncumbentResidualResult {
    std::vector<AdaptiveAnchorAction> actions;
    std::size_t component_count = 0;
    long long elapsed_microseconds = 0;
};

class IncumbentResidualActionGenerator {
public:
    explicit IncumbentResidualActionGenerator(
        IncumbentResidualOptions options = {})
        : options_(options) {}

    IncumbentResidualResult generate(
        const Graph& original,
        const std::vector<int>& incumbent,
        const GainEvaluation& incumbent_evaluation) const {
        IncumbentResidualResult result;
        if (incumbent.empty() ||
            incumbent_evaluation.trussness_after.size() !=
                static_cast<std::size_t>(original.m)) {
            return result;
        }

        const auto start =
            std::chrono::steady_clock::now();
        Graph residual = original;
        residual.trussness =
            incumbent_evaluation.trussness_after;
        int residual_max = 2;
        const std::unordered_set<int> incumbent_set(
            incumbent.begin(), incumbent.end());
        for (int edge = 0; edge < residual.m; ++edge) {
            if (incumbent_set.find(edge) ==
                incumbent_set.end()) {
                residual_max =
                    std::max(
                        residual_max,
                        residual.trussness[edge]);
            }
        }
        for (int edge : incumbent) {
            residual.trussness[edge] =
                residual_max + 1;
        }
        residual.maxTrussness = residual_max + 1;
        residual.Truss_Table.assign(
            residual.maxTrussness + 3, {});
        for (int edge = 0; edge < residual.m; ++edge) {
            residual.Truss_Table[
                residual.trussness[edge]]
                .push_back(edge);
        }

        Marks::init(residual.m + 10);
        cid = 1;
        const auto components =
            find_component(residual);
        result.component_count = components.size();

        AdaptiveActionOptions action_options;
        action_options.threads = options_.threads;
        action_options.component_limit =
            options_.component_work_limit;
        action_options.high_level_component_fraction = 0.5;
        action_options.core_seed_limit_per_component = 32;
        action_options.exact_beam_per_component = 4;
        action_options.extension_limit = 2;
        action_options.retained_actions =
            options_.retained_action_work_limit;
        action_options.gate_shortlist_per_pattern = 32;
        action_options.gate_spillover_seed_limit = 16;
        action_options.gate_conditional_core_partners = 8;
        std::vector<AdaptiveAnchorAction> generated =
            AdaptiveActionSelector(action_options).select(
                residual, components);

        std::map<
            std::vector<int>,
            AdaptiveAnchorAction> unique;
        for (AdaptiveAnchorAction& action : generated) {
            action.anchors.erase(
                std::remove_if(
                    action.anchors.begin(),
                    action.anchors.end(),
                    [&](int edge) {
                        return incumbent_set.find(edge) !=
                               incumbent_set.end();
                    }),
                action.anchors.end());
            std::sort(
                action.anchors.begin(),
                action.anchors.end());
            action.anchors.erase(
                std::unique(
                    action.anchors.begin(),
                    action.anchors.end()),
                action.anchors.end());
            if (action.anchors.empty()) continue;

            action.source_group =
                options_.source_group;
            action.gain_per_anchor =
                static_cast<double>(action.local_gain) /
                static_cast<double>(
                    action.anchors.size());
            auto found = unique.find(action.anchors);
            if (found == unique.end() ||
                action.local_gain >
                    found->second.local_gain) {
                unique[action.anchors] =
                    std::move(action);
            }
        }
        result.actions.reserve(unique.size());
        for (auto& entry : unique) {
            result.actions.push_back(
                std::move(entry.second));
        }
        std::sort(
            result.actions.begin(),
            result.actions.end(),
            [](const AdaptiveAnchorAction& lhs,
               const AdaptiveAnchorAction& rhs) {
                if (lhs.gain_per_anchor !=
                    rhs.gain_per_anchor) {
                    return lhs.gain_per_anchor >
                           rhs.gain_per_anchor;
                }
                if (lhs.local_gain != rhs.local_gain) {
                    return lhs.local_gain >
                           rhs.local_gain;
                }
                return lhs.anchors < rhs.anchors;
            });
        result.elapsed_microseconds =
            std::chrono::duration_cast<
                std::chrono::microseconds>(
                std::chrono::steady_clock::now() -
                start).count();
        return result;
    }

private:
    IncumbentResidualOptions options_;
};

}  // namespace atr
