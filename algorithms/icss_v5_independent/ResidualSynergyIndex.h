#pragma once

// Residual-support index for finding complementary anchor pairs.
//
// At target level k+1, a k-truss edge needs k-1 effective triangles.
// Existing edges with trussness > k are already active.  Edges in HG.E or
// HG.E- can become permanently active when anchored.  Instead of enumerating
// all O(m^2) edge pairs, this index emits pairs that jointly close residual
// triangle-support deficits inside one hull group (HG).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Component.h"
#include "Graph.h"

namespace atr {

struct ResidualIndexOptions {
    // Maximum candidate seeds retained around one core edge before forming
    // residual-deficit pairs. Bounds dense-HG work by O(fanout^2) per edge.
    int direct_seed_fanout = 12;

    // Number of structurally strongest pairs retained from each hull group.
    int pairs_per_component = 12;

    // Global cap passed to the more expensive local cascade scorer.
    int global_pair_limit = 1024;

    // Deficits above this value do not produce direct cross-product pairs.
    // Triangle-side pairs are still recorded because cascades can close them.
    int max_cross_product_deficit = 3;
};

// Pair of original graph edge ids. `component_ids` records the HGs in which
// the pair received a structural vote; it is used by the local cascade scorer.
struct StructuralPairProposal {
    int first = -1;
    int second = -1;
    double structural_score = 0.0;
    int triangle_pair_votes = 0;
    int residual_closure_votes = 0;
    std::vector<int> component_ids;
};

namespace residual_detail {

inline std::uint64_t pair_key(int lhs, int rhs) {
    if (lhs > rhs) {
        std::swap(lhs, rhs);
    }
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(lhs)) << 32) |
           static_cast<std::uint32_t>(rhs);
}

inline std::pair<int, int> decode_pair(std::uint64_t key) {
    return {
        static_cast<int>(static_cast<std::uint32_t>(key >> 32)),
        static_cast<int>(static_cast<std::uint32_t>(key))
    };
}

struct PairVote {
    double score = 0.0;
    int triangle_votes = 0;
    int residual_votes = 0;
};

inline std::vector<int> component_core_edges(const component& comp) {
    std::vector<int> edges;
    edges.reserve(comp.edge3.size());
    for (const auto& endpoints : comp.edge3) {
        const auto it = comp.edge.find(endpoints);
        if (it != comp.edge.end()) {
            edges.push_back(it->second);
        }
    }
    std::sort(edges.begin(), edges.end());
    edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
    return edges;
}

inline void add_vote(std::unordered_map<std::uint64_t, PairVote>& votes,
                     int lhs,
                     int rhs,
                     double score,
                     bool triangle_vote,
                     bool residual_vote) {
    if (lhs < 0 || rhs < 0 || lhs == rhs) {
        return;
    }
    PairVote& vote = votes[pair_key(lhs, rhs)];
    vote.score += score;
    vote.triangle_votes += triangle_vote ? 1 : 0;
    vote.residual_votes += residual_vote ? 1 : 0;
}

}  // namespace residual_detail

class ResidualSynergyIndex {
public:
    explicit ResidualSynergyIndex(ResidualIndexOptions options = {})
        : options_(options) {}

    std::vector<StructuralPairProposal> build(
        const Graph& graph,
        const std::unordered_map<int, component>& components,
        const std::vector<std::pair<int, int>>* hull_layers = nullptr) const {
        using residual_detail::PairVote;
        using residual_detail::add_vote;
        using residual_detail::component_core_edges;
        using residual_detail::decode_pair;
        using residual_detail::pair_key;

        // Global map: graph-edge pair -> accumulated structural evidence.
        std::unordered_map<std::uint64_t, StructuralPairProposal> global;

        for (const auto& component_entry : components) {
            const int component_id = component_entry.first;
            const component& comp = component_entry.second;
            if (comp.edge2.size() < 2 || comp.edge3.empty()) {
                continue;
            }

            std::unordered_set<int> candidates(comp.edge2.begin(), comp.edge2.end());
            std::unordered_map<std::uint64_t, PairVote> local_votes;
            const std::vector<int> core_edges = component_core_edges(comp);

            for (int core_eid : core_edges) {
                const int k = comp.k;
                const int u = graph.edge2[core_eid].first;
                const int v = graph.edge2[core_eid].second;
                const auto common_it = graph.common_neighbor.find({u, v});
                if (common_it == graph.common_neighbor.end()) {
                    continue;
                }

                // Support at the beginning of the (k+1)-peeling round.
                // Both k-core edges and >k boundary edges are initially
                // alive; using only >k edges severely underestimates how
                // close a k-edge is to the promotion threshold.
                int initial_support = 0;
                std::vector<int> direct_seeds;
                direct_seeds.reserve(common_it->second.size());
                std::vector<std::pair<int, int>> triangle_seed_pairs;

                for (int w : common_it->second) {
                    const auto e1_it = graph.edge.find({u, w});
                    const auto e2_it = graph.edge.find({v, w});
                    if (e1_it == graph.edge.end() || e2_it == graph.edge.end()) {
                        continue;
                    }
                    const int e1 = e1_it->second;
                    const int e2 = e2_it->second;
                    const bool e1_initial = graph.trussness[e1] >= k;
                    const bool e2_initial = graph.trussness[e2] >= k;
                    const bool e1_candidate = candidates.find(e1) != candidates.end();
                    const bool e2_candidate = candidates.find(e2) != candidates.end();

                    if (e1_initial && e2_initial) {
                        ++initial_support;
                    } else if (e1_initial && e2_candidate &&
                               graph.trussness[e2] < k) {
                        direct_seeds.push_back(e2);
                    } else if (e2_initial && e1_candidate &&
                               graph.trussness[e1] < k) {
                        direct_seeds.push_back(e1);
                    } else if (e1_candidate && e2_candidate &&
                               graph.trussness[e1] < k &&
                               graph.trussness[e2] < k && e1 != e2) {
                        triangle_seed_pairs.push_back({e1, e2});
                    }
                }

                std::sort(direct_seeds.begin(), direct_seeds.end());
                direct_seeds.erase(
                    std::unique(direct_seeds.begin(), direct_seeds.end()),
                    direct_seeds.end());
                const int residual = std::max(0, (k - 1) - initial_support);
                double triangle_weight =
                    residual <= 1 ? 8.0
                                  : (residual == 2
                                         ? 4.0
                                         : 1.0 /
                                               static_cast<double>(residual));
                if (hull_layers != nullptr &&
                    core_eid < static_cast<int>(hull_layers->size())) {
                    // Late-layer core edges are cascade gates: preventing
                    // their deletion can retain a large inner region.
                    triangle_weight *=
                        1.0 + static_cast<double>(
                                  std::max(0, (*hull_layers)[core_eid].second));
                }
                for (const auto& seed_pair : triangle_seed_pairs) {
                    // Two anchored lower-boundary sides add one support to a
                    // near-threshold core edge and can stop an entire peeling
                    // cascade (the main non-submodular pattern in Facebook).
                    add_vote(local_votes, seed_pair.first, seed_pair.second,
                             triangle_weight, true, false);
                }
                if (residual < 2 ||
                    residual > options_.max_cross_product_deficit ||
                    direct_seeds.size() < 2) {
                    continue;
                }

                // Prefer seeds already close to the current HG level and with
                // high raw support. These are more likely to trigger a cascade.
                std::sort(direct_seeds.begin(), direct_seeds.end(),
                          [&](int lhs, int rhs) {
                              if (graph.trussness[lhs] != graph.trussness[rhs]) {
                                  return graph.trussness[lhs] > graph.trussness[rhs];
                              }
                              if (graph.sup[lhs] != graph.sup[rhs]) {
                                  return graph.sup[lhs] > graph.sup[rhs];
                              }
                              return lhs < rhs;
                          });
                if (static_cast<int>(direct_seeds.size()) >
                    options_.direct_seed_fanout) {
                    direct_seeds.resize(options_.direct_seed_fanout);
                }

                const double closure_weight =
                    2.0 / static_cast<double>(residual);
                for (std::size_t i = 0; i < direct_seeds.size(); ++i) {
                    for (std::size_t j = i + 1; j < direct_seeds.size(); ++j) {
                        add_vote(local_votes, direct_seeds[i], direct_seeds[j],
                                 closure_weight, false, true);
                    }
                }
            }

            std::vector<std::pair<std::uint64_t, PairVote>> ranked(
                local_votes.begin(), local_votes.end());
            std::sort(ranked.begin(), ranked.end(),
                      [](const auto& lhs, const auto& rhs) {
                          if (lhs.second.score != rhs.second.score) {
                              return lhs.second.score > rhs.second.score;
                          }
                          return lhs.first < rhs.first;
                      });
            if (static_cast<int>(ranked.size()) >
                options_.pairs_per_component) {
                ranked.resize(options_.pairs_per_component);
            }

            for (const auto& entry : ranked) {
                const auto [first, second] = decode_pair(entry.first);
                StructuralPairProposal& proposal = global[entry.first];
                proposal.first = first;
                proposal.second = second;
                proposal.structural_score += entry.second.score;
                proposal.triangle_pair_votes += entry.second.triangle_votes;
                proposal.residual_closure_votes += entry.second.residual_votes;
                proposal.component_ids.push_back(component_id);
            }
        }

        std::vector<StructuralPairProposal> result;
        result.reserve(global.size());
        for (auto& entry : global) {
            auto& ids = entry.second.component_ids;
            std::sort(ids.begin(), ids.end());
            ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
            result.push_back(std::move(entry.second));
        }
        std::sort(result.begin(), result.end(),
                  [](const StructuralPairProposal& lhs,
                     const StructuralPairProposal& rhs) {
                      if (lhs.structural_score != rhs.structural_score) {
                          return lhs.structural_score > rhs.structural_score;
                      }
                      if (lhs.first != rhs.first) {
                          return lhs.first < rhs.first;
                      }
                      return lhs.second < rhs.second;
                  });
        if (static_cast<int>(result.size()) > options_.global_pair_limit) {
            result.resize(options_.global_pair_limit);
        }
        return result;
    }

private:
    ResidualIndexOptions options_;
};

}  // namespace atr
