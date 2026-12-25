#include "common/Run.h"
#include "graph/TrussGainEvaluator.h"
#include <numeric>
#include <vector>

namespace {
// Enumerate the b-subsets in lexicographic order. Only the current subset
// and the best one need to survive between decompositions.
std::vector<int> exhaustive_search(Graph &graph, int b) {
    jas::ExactTrussSimulator evaluator(graph);
    std::vector<int> current(b), best;
    std::iota(current.begin(), current.end(), 0);
    long long best_gain = -1;
    for (;;) {
        const auto gain = evaluator.evaluate(current).total_gain;
        if (gain > best_gain) {
            best = current;
            best_gain = gain;
        }
        int i = b - 1;
        while (i >= 0 && current[i] == graph.m - b + i)
            --i;
        if (i < 0)
            break;
        ++current[i];
        for (int j = i + 1; j < b; ++j)
            current[j] = current[j - 1] + 1;
    }
    return best;
}
} // namespace
int main(int argc, char **argv) {
    return cli::run(argc, argv, exhaustive_search);
}
