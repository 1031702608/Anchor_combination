#include <algorithm>
#include <charconv>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "graph/TrussGainEvaluator.h"
#include "initialization/CandidateGenerator.h"
#include "initialization/DynamicDensitySelector.h"
#include "exchange/driver/ExchangeRound.h"

namespace {
Graph read_graph(const char *file) {
    std::ifstream in(file);
    if (!in)
        throw std::runtime_error("cannot open input graph");
    std::vector<std::pair<int, int>> edges;
    std::string line;
    int row = 0;
    while (std::getline(in, line)) {
        ++row;
        auto start = line.find_first_not_of(" \t\r");
        if (start == std::string::npos || line[start] == '#' || line[start] == '%')
            continue;
        std::istringstream record(line);
        int u, v;
        if (!(record >> u >> v) || u < 0 || v < 0 ||
            std::max(u, v) >= std::numeric_limits<int>::max() - 2)
            throw std::runtime_error("invalid edge on line " + std::to_string(row));
        record >> std::ws;
        if (!record.eof() && record.peek() != '#' && record.peek() != '%')
            throw std::runtime_error("extra field on line " + std::to_string(row));
        edges.emplace_back(u, v);
    }
    if (in.bad())
        throw std::runtime_error("graph input error");
    if (edges.size() > static_cast<std::size_t>(std::numeric_limits<int>::max() - 10))
        throw std::runtime_error("edge count exceeds index range");
    return Graph(edges);
}

void write_ids(const std::vector<int> &anchors) {
    std::cout << '[';
    for (std::size_t i = 0; i < anchors.size(); ++i) {
        if (i)
            std::cout << ',';
        std::cout << anchors[i];
    }
    std::cout << ']';
}

// Algorithm 7. Verify the true gain once per chosen exchange. A certificate must lower-bound that
// gain.
void run(Graph &graph, int budget) {
    if (budget > graph.m)
        throw std::invalid_argument("budget exceeds number of distinct non-loop edges");
    auto A =
        jas::select_by_dynamic_density(jas::generate_candidates(graph, budget), budget, graph.m);
    jas::ExactTrussSimulator sim(graph);
    auto state = sim.evaluate(A);
    const auto initial = state.total_gain;
    std::cout << "{\"event\":\"start\",\"vertices\":" << graph.vertex_number
              << ",\"edges\":" << graph.m << ",\"budget\":" << budget << ",\"F\":" << initial
              << ",\"A\":";
    write_ids(A);
    std::cout << "}\n";
    std::size_t rounds = 0;
    jas::exchange::ExchangeRounds rounds_index(graph);
    while (auto selected = rounds_index.next(A, state.trussness_after, state.total_gain)) {
        auto next = sim.evaluate(selected->anchors);
        if (next.total_gain < selected->score)
            throw std::logic_error("gain below certified score");
        std::cout << "{\"event\":\"exchange\",\"round\":" << rounds
                  << ",\"serial\":" << selected->serial << ",\"before\":" << state.total_gain
                  << ",\"H\":" << selected->score << ",\"after\":" << next.total_gain
                  << ",\"Delta\":" << (next.total_gain - state.total_gain) << ",\"A\":";
        write_ids(selected->anchors);
        std::cout << "}\n";
        A = std::move(selected->anchors);
        state = std::move(next);
        ++rounds;
    }
    std::cout << "{\"event\":\"complete\",\"accepted_rounds\":" << rounds
              << ",\"F\":" << state.total_gain << ",\"A\":";
    write_ids(A);
    std::cout << ",\"anchor_edges\":[";
    for (std::size_t i = 0; i < A.size(); ++i) {
        auto [u, v] = graph.edge2[A[i]];
        if (i)
            std::cout << ',';
        std::cout << '[' << std::min(u, v) << ',' << std::max(u, v) << ']';
    }
    std::cout << "]}\n";
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) {
        std::cerr << "Usage: jas GRAPH BUDGET\n";
        return 2;
    }
    try {
        int budget = 0;
        std::string arg = argv[2];
        auto [end, ec] = std::from_chars(arg.data(), arg.data() + arg.size(), budget);
        if (ec != std::errc{} || end != arg.data() + arg.size() || budget < 1)
            throw std::invalid_argument("expected a positive integer budget");
        auto graph = read_graph(argv[1]);
        run(graph, budget);
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "jas: " << e.what() << '\n';
        return 1;
    }
}
