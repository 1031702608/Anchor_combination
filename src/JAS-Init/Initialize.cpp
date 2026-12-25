#include "JAS-Init/Initialize.h"
#include "JAS-Init/CandidateGenerator.h"
#include "JAS-Init/DynamicDensitySelector.h"

std::vector<int> jas::initialize(Graph &graph, int budget) {
    return select_by_dynamic_density(generate_candidates(graph, budget), budget, graph.m);
}
