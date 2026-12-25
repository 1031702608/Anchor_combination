#pragma once
#include "common/Run.h"
namespace jas::exchange {
enum class Mode { Full, Single, GreedyDrop };
std::size_t improve(const Graph &graph, std::vector<int> &anchors, GainEvaluation &state,
                    Mode mode);
template <Mode mode>
std::size_t exchange(const Graph &graph, std::vector<int> &anchors, GainEvaluation &state) {
    return improve(graph, anchors, state, mode);
}
} // namespace jas::exchange
