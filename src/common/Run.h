#pragma once
#include <cstddef>
#include <vector>
class Graph;
namespace jas {
struct GainEvaluation;
}
namespace cli {
using Initialize = std::vector<int>(Graph &, int);
using Improve = std::size_t(const Graph &, std::vector<int> &, jas::GainEvaluation &);
int run(int argc, char **argv, Initialize &initialize, Improve *improve = nullptr);
void write_ids(const std::vector<int> &ids);
} // namespace cli
