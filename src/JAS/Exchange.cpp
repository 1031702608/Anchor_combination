#include "JAS/Exchange.h"
#include "JAS/exchange/driver/ExchangeRound.h"
#include "graph/TrussGainEvaluator.h"
#include <iostream>
#include <utility>

namespace jas::exchange {
// Algorithm 7. The certified score must lower-bound the measured gain.
std::size_t improve(const Graph &graph, std::vector<int> &A, GainEvaluation &state, Mode mode) {
    ExactTrussSimulator sim(graph);
    std::size_t rounds = 0;
    jas::exchange::ExchangeRounds rounds_index(graph, mode);
    while (auto selected = rounds_index.next(A, state.trussness_after, state.total_gain)) {
        auto next = sim.evaluate(selected->anchors);
        if (next.total_gain < selected->score)
            throw std::logic_error("gain below certified score");
        std::cout << "{\"event\":\"exchange\",\"round\":" << rounds
                  << ",\"serial\":" << selected->serial << ",\"before\":" << state.total_gain
                  << ",\"H\":" << selected->score << ",\"after\":" << next.total_gain
                  << ",\"Delta\":" << (next.total_gain - state.total_gain) << ",\"A\":";
        cli::write_ids(selected->anchors);
        std::cout << "}\n";
        A = std::move(selected->anchors);
        state = std::move(next);
        ++rounds;
    }
    return rounds;
}
} // namespace jas::exchange
