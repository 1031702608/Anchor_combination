#pragma once

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "JAS/exchange/retention/RetentionQueue.h"
#include "JAS/exchange/driver/CandidateCache.h"

namespace jas::exchange {
// Algorithm 7. The graph is immutable. Recompute labels and refresh affected candidates after each
// accepted exchange.
class ExchangeRounds {
    const Graph &graph;
    Mode mode_;
    std::vector<hulls::Triangle> triangles;
    candidate_cache::Cache cache;

  public:
    struct Proposal {
        long long score;
        std::size_t serial;
        std::vector<int> anchors;
    };

    explicit ExchangeRounds(const Graph &g, Mode mode)
        : graph(g), mode_(mode), triangles(hulls::graph_triangles(g)) {}

    std::optional<Proposal> next(const std::vector<int> &anchors, const std::vector<int> &heights,
                                 long long gain) {
        auto inputs = std::make_shared<candidate_cache::RoundInputs>();
        inputs->labels = retention::build_labels(graph, anchors, heights, triangles);
        support::require(inputs->labels.units == gain, "inconsistent dependency table");
        inputs->models = hulls::build(graph, anchors, heights, triangles, inputs->labels.index);
        inputs->labels.index = {};
        ranking::Queue queue(inputs->labels, anchors.size(), mode_);
        auto store = std::make_shared<candidate_cache::CandidateStore>();
        queue.use_cached_locations([store](std::size_t serial) { return store->locate(serial); });
        cache.construct(
            graph, anchors, heights, inputs, [&](auto item) { queue.insert(std::move(item)); },
            std::move(store));
        queue.prepare();
        auto selected = queue.next();
        if (!selected)
            return std::nullopt;
        support::require(selected->H > gain, "non-improving exchange");
        return Proposal{
            selected->H, selected->item.serial,
            retention::restore_anchors(graph, anchors, heights, inputs->models, *selected)};
    }
};
} // namespace jas::exchange
