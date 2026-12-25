#include "common/Run.h"
#include "JAS-Init/CandidateGenerator.h"
#include "JAS-Init/DynamicDensitySelector.h"
#include "JAS/exchange/candidates/PrefixOrder.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace {
using namespace jas;

struct TailWorkspace {
    std::vector<std::uint32_t> in_tail, tri_seen;
    std::vector<int> local_id;
    std::uint32_t epoch = 0;

    void prepare(std::size_t n_edges, std::size_t n_tris) {
        if (in_tail.size() < n_edges) {
            in_tail.assign(n_edges, 0);
            local_id.assign(n_edges, -1);
        }
        if (tri_seen.size() < n_tris) {
            tri_seen.assign(n_tris, 0);
        }
    }

    template <class Emit>
    void replay_tail(const HullComponentModel &model, const std::vector<int> &order, int budget,
                     Emit &&emit) {
        if (order.empty())
            return;
        if (order.size() == model.core_edges.size()) {
            init_path::replay(model, order, budget, std::forward<Emit>(emit));
            return;
        }
        prepare(model.core_edges.size(), model.triangles.size());
        const std::uint32_t ep = ++epoch;

        std::vector<int> tail_sorted = order;
        std::sort(tail_sorted.begin(), tail_sorted.end());
        const std::size_t L = tail_sorted.size();
        for (std::size_t i = 0; i < L; ++i) {
            in_tail[tail_sorted[i]] = ep;
            local_id[tail_sorted[i]] = static_cast<int>(i);
        }

        HullComponentModel sub;
        sub.source_k = model.source_k;
        sub.target_k = model.target_k;
        sub.core_edges.resize(L);
        sub.incident_triangles.resize(L);
        for (std::size_t i = 0; i < L; ++i) {
            sub.core_edges[i] = model.core_edges[tail_sorted[i]];
        }

        for (int p : tail_sorted) {
            for (int tid : model.incident_triangles[p]) {
                if (tri_seen[tid] == ep)
                    continue;
                tri_seen[tid] = ep;
                const auto &tri = model.triangles[tid];
                bool ok = true;
                for (int q : tri.core_positions) {
                    if (in_tail[q] != ep) {
                        ok = false;
                        break;
                    }
                }
                if (!ok)
                    continue;
                canonical_detail::CertificateTriangle st;
                st.core_positions.reserve(tri.core_positions.size());
                for (int q : tri.core_positions)
                    st.core_positions.push_back(local_id[q]);
                const int new_tid = static_cast<int>(sub.triangles.size());
                sub.triangles.push_back(std::move(st));
                for (int lq : sub.triangles.back().core_positions) {
                    sub.incident_triangles[lq].push_back(new_tid);
                }
            }
        }

        std::vector<int> local_order(L);
        for (std::size_t j = 0; j < L; ++j)
            local_order[j] = local_id[order[j]];
        init_path::replay(sub, local_order, budget, std::forward<Emit>(emit));
    }
};

std::vector<int> initialize_all_roots(Graph &graph, int budget) {
    InitializationPartition partition(graph);
    FollowersByAnchors merged;
    TailWorkspace ws;
    for (int id : partition.ids) {
        auto model = build_hull_component_model(graph, partition.by_id.at(id));
        if (model.core_edges.empty())
            continue;
        exchange::path_order::enumerate(
            model,
            [&](const std::vector<int> &, const std::vector<int> &order) {
                ws.replay_tail(model, order, budget,
                               [&](Candidate &&c) { merged.add(std::move(c)); });
            },
            static_cast<std::size_t>(budget));
    }
    auto paths = merged.take_sorted();
    const std::size_t multi = std::count_if(paths.begin(), paths.end(),
                                            [](const auto &c) { return c.anchors.size() != 1; });
    auto candidates = single_candidates(graph, partition, multi);
    merge_paths_into_singletons(candidates, std::move(paths), multi);
    return select_by_dynamic_density(candidates, budget, graph.m);
}
} // namespace

int main(int argc, char **argv) {
    return cli::run(argc, argv, initialize_all_roots);
}
