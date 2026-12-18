#include "common/Run.h"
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

namespace cli {
static Graph read_graph(const char *file) {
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

static void report(Graph &graph, int budget, Initialize &initialize, Improve *improve) {
    auto A = initialize(graph, budget);
    if (A.size() > std::size_t(budget) || jas::normalize_anchor_set(graph, A).size() != A.size())
        throw std::logic_error("invalid anchor set");
    if (improve && A.size() != std::size_t(budget))
        throw std::runtime_error("GAS stopped at " + std::to_string(A.size()) +
                                 " anchors. Exchange requires a full initial budget of " +
                                 std::to_string(budget));
    if (improve)
        std::sort(A.begin(), A.end());
    jas::ExactTrussSimulator sim(graph);
    auto state = sim.evaluate(A);
    const auto initial = state.total_gain;
    std::cout << "{\"event\":\"start\",\"vertices\":" << graph.vertex_number
              << ",\"edges\":" << graph.m << ",\"budget\":" << budget
              << ",\"selected\":" << A.size() << ",\"F\":" << initial << ",\"A\":";
    write_ids(A);
    std::cout << "}\n";

    const std::size_t rounds = improve ? improve(graph, A, state) : 0;
    std::cout << "{\"event\":\"complete\",\"accepted_rounds\":" << rounds
              << ",\"budget\":" << budget << ",\"selected\":" << A.size()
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
int run(int argc, char **argv, Initialize &initialize, Improve *improve) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " GRAPH BUDGET\n";
        return 2;
    }
    try {
        int budget = 0;
        std::string arg = argv[2];
        auto [end, ec] = std::from_chars(arg.data(), arg.data() + arg.size(), budget);
        if (ec != std::errc{} || end != arg.data() + arg.size() || budget < 1)
            throw std::invalid_argument("expected a positive integer budget");
        auto graph = read_graph(argv[1]);
        if (budget > graph.m)
            throw std::invalid_argument("budget exceeds number of distinct non-loop edges");
        report(graph, budget, initialize, improve);
        return 0;
    } catch (const std::exception &e) {
        std::cerr << argv[0] << ": " << e.what() << '\n';
        return 1;
    }
}

} // namespace cli
