#pragma once

// HG combination-effect tester.
// Written by Codex / ChatGPT for Hongbo Qiu's anchor_combination project.
//
// This file is intentionally self-contained and is meant to be included by
// main.cpp after algorithms.h. It uses the existing Graph/component data
// structures and find_component(G) implementation, and it does not change the
// existing GAS/PGAS code paths.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <sstream>
#include <string>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace hg_combo_test {

struct Options {
    int combo_size = 2;
    std::size_t max_hg = 0;                 // 0 means all HGs
    std::size_t max_candidates_per_hg = 0;  // 0 means exact full candidate set
    std::uint64_t progress_interval = 1000;
    bool stop_after_first = false;
    std::string output_file = "hg_combination_effects.txt";
};

struct LocalTriangle {
    int e1 = -1;
    int e2 = -1;
    int e1_sub_pos = -1;
    int e2_sub_pos = -1;
    int e1_core_pos = -1;
    int e2_core_pos = -1;
};

struct LocalHGModel {
    int hg_id = -1;
    int k = 0;
    std::vector<int> core_edges;       // HG.E, i.e., trussness == k edges
    std::vector<int> candidate_edges;  // HG.E union HG.E-
    std::vector<int> subgraph_edges;   // HG.E union HG.E+ union HG.E-
    std::unordered_set<int> core_set;
    std::unordered_set<int> subgraph_set;
    std::unordered_map<int, int> core_pos;
    std::unordered_map<int, int> sub_pos;
    std::vector<int> sub_trussness;
    std::vector<std::vector<LocalTriangle>> core_triangles;
};

struct PromotionResult {
    std::vector<int> level;  // same order as LocalHGModel::core_edges
};

struct FollowerSummary {
    std::vector<int> followers;
    std::vector<int> follower_core_pos;
    std::vector<int> gains;
    long long total_gain = 0;
    int max_edge_gain = 0;
};

inline void sort_unique(std::vector<int>& values) {
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
}

inline std::uint64_t choose_saturated(std::uint64_t n, std::uint64_t r) {
    if (r > n) return 0;
    r = std::min(r, n - r);
    long double ans = 1.0L;
    for (std::uint64_t i = 1; i <= r; ++i) {
        ans = ans * static_cast<long double>(n - r + i) / static_cast<long double>(i);
        if (ans > static_cast<long double>(std::numeric_limits<std::uint64_t>::max() / 2)) {
            return std::numeric_limits<std::uint64_t>::max();
        }
    }
    return static_cast<std::uint64_t>(ans + 0.5L);
}

inline std::string edge_to_string(const Graph& G, int eid) {
    std::ostringstream out;
    if (eid < 0 || eid >= G.m) {
        out << eid;
        return out.str();
    }
    out << eid << "(" << G.edge2[eid].first << "," << G.edge2[eid].second
        << ",t=" << G.trussness[eid] << ")";
    return out.str();
}

inline std::string edge_vector_to_string(const Graph& G,
                                         const std::vector<int>& edges,
                                         std::size_t limit = 0) {
    std::ostringstream out;
    std::size_t n = edges.size();
    if (limit != 0) n = std::min(n, limit);
    for (std::size_t i = 0; i < n; ++i) {
        if (i) out << " ";
        out << edge_to_string(G, edges[i]);
    }
    if (limit != 0 && edges.size() > limit) {
        out << " ... +" << (edges.size() - limit) << " more";
    }
    return out.str();
}

inline std::vector<int> unique_component_edges(const component& comp) {
    std::unordered_set<int> seen;
    std::vector<int> result;
    result.reserve(comp.edge.size() / 2);
    for (const auto& item : comp.edge) {
        int eid = item.second;
        if (seen.insert(eid).second) {
            result.push_back(eid);
        }
    }
    sort_unique(result);
    return result;
}

inline std::vector<int> core_edges_from_component(const component& comp) {
    std::vector<int> result;
    result.reserve(comp.edge3.size());
    for (const auto& uv : comp.edge3) {
        auto it = comp.edge.find(uv);
        if (it != comp.edge.end()) {
            result.push_back(it->second);
        }
    }
    sort_unique(result);
    return result;
}

inline LocalHGModel build_local_model(const Graph& G,
                                      int hg_id,
                                      const component& comp,
                                      const Options& options) {
    LocalHGModel model;
    model.hg_id = hg_id;
    model.k = comp.k;
    model.core_edges = core_edges_from_component(comp);
    model.candidate_edges = comp.edge2;
    sort_unique(model.candidate_edges);
    model.subgraph_edges = unique_component_edges(comp);
    model.core_set.insert(model.core_edges.begin(), model.core_edges.end());
    model.subgraph_set.insert(model.subgraph_edges.begin(), model.subgraph_edges.end());
    model.core_pos.reserve(model.core_edges.size() * 2 + 1);
    for (std::size_t i = 0; i < model.core_edges.size(); ++i) {
        model.core_pos[model.core_edges[i]] = static_cast<int>(i);
    }
    model.sub_pos.reserve(model.subgraph_edges.size() * 2 + 1);
    model.sub_trussness.reserve(model.subgraph_edges.size());
    for (std::size_t i = 0; i < model.subgraph_edges.size(); ++i) {
        int eid = model.subgraph_edges[i];
        model.sub_pos[eid] = static_cast<int>(i);
        model.sub_trussness.push_back(G.trussness[eid]);
    }

    if (options.max_candidates_per_hg != 0 &&
        model.candidate_edges.size() > options.max_candidates_per_hg) {
        std::sort(model.candidate_edges.begin(), model.candidate_edges.end(),
                  [&](int lhs, int rhs) {
                      if (G.trussness[lhs] != G.trussness[rhs]) {
                          return G.trussness[lhs] < G.trussness[rhs];
                      }
                      if (G.sup[lhs] != G.sup[rhs]) {
                          return G.sup[lhs] > G.sup[rhs];
                      }
                      return lhs < rhs;
                  });
        model.candidate_edges.resize(options.max_candidates_per_hg);
        sort_unique(model.candidate_edges);
    }

    model.core_triangles.assign(model.core_edges.size(), {});
    for (std::size_t core_idx = 0; core_idx < model.core_edges.size(); ++core_idx) {
        int eid = model.core_edges[core_idx];
        int u = G.edge2[eid].first;
        int v = G.edge2[eid].second;
        auto common_it = G.common_neighbor.find({u, v});
        if (common_it == G.common_neighbor.end()) {
            continue;
        }
        auto& tris = model.core_triangles[core_idx];
        for (int w : common_it->second) {
            auto e1_it = comp.edge.find({u, w});
            auto e2_it = comp.edge.find({v, w});
            if (e1_it == comp.edge.end() || e2_it == comp.edge.end()) {
                continue;
            }
            int e1 = e1_it->second;
            int e2 = e2_it->second;
            auto e1_sub = model.sub_pos.find(e1);
            auto e2_sub = model.sub_pos.find(e2);
            if (e1_sub == model.sub_pos.end() || e2_sub == model.sub_pos.end()) {
                continue;
            }
            auto e1_core = model.core_pos.find(e1);
            auto e2_core = model.core_pos.find(e2);
            LocalTriangle tri;
            tri.e1 = e1;
            tri.e2 = e2;
            tri.e1_sub_pos = e1_sub->second;
            tri.e2_sub_pos = e2_sub->second;
            tri.e1_core_pos = (e1_core == model.core_pos.end()) ? -1 : e1_core->second;
            tri.e2_core_pos = (e2_core == model.core_pos.end()) ? -1 : e2_core->second;
            tris.push_back(tri);
        }
    }
    return model;
}

inline PromotionResult compute_local_promotion(const Graph& G,
                                               const LocalHGModel& model,
                                               const std::vector<int>& anchors) {
    PromotionResult result;
    result.level.reserve(model.core_edges.size());
    for (int eid : model.core_edges) {
        result.level.push_back(G.trussness[eid]);
    }

    std::vector<char> anchor_sub(model.subgraph_edges.size(), 0);
    std::vector<char> anchor_core(model.core_edges.size(), 0);
    for (int anchor : anchors) {
        auto sub_it = model.sub_pos.find(anchor);
        if (sub_it != model.sub_pos.end()) {
            anchor_sub[sub_it->second] = 1;
        }
        auto core_it = model.core_pos.find(anchor);
        if (core_it != model.core_pos.end()) {
            anchor_core[core_it->second] = 1;
        }
    }

    int max_k = model.k;
    for (std::size_t i = 0; i < model.core_edges.size(); ++i) {
        int local_upper = static_cast<int>(model.core_triangles[i].size()) + 2;
        if (anchor_core[i]) {
            local_upper += static_cast<int>(anchors.size());
        }
        max_k = std::max(max_k, local_upper);
    }

    auto is_active_side = [&](int sub_pos, int core_pos, int target_k,
                              const std::vector<char>& alive_core) -> bool {
        if (sub_pos >= 0 && anchor_sub[sub_pos]) {
            return true;
        }
        if (core_pos >= 0) {
            return alive_core[core_pos] != 0;
        }
        return sub_pos >= 0 && model.sub_trussness[sub_pos] >= target_k;
    };

    for (int target_k = model.k + 1; target_k <= max_k; ++target_k) {
        std::vector<char> alive_core(model.core_edges.size(), 0);
        int alive_count = 0;
        for (std::size_t i = 0; i < model.core_edges.size(); ++i) {
            if (anchor_core[i] || result.level[i] >= target_k - 1) {
                alive_core[i] = 1;
                ++alive_count;
            }
        }
        if (alive_count == 0) {
            break;
        }

        bool changed = true;
        while (changed) {
            changed = false;
            std::vector<int> to_remove;
            for (std::size_t core_idx = 0; core_idx < model.core_edges.size(); ++core_idx) {
                if (!alive_core[core_idx] || anchor_core[core_idx]) {
                    continue;
                }
                int support = 0;
                for (const LocalTriangle& tri : model.core_triangles[core_idx]) {
                    if (is_active_side(tri.e1_sub_pos, tri.e1_core_pos, target_k, alive_core) &&
                        is_active_side(tri.e2_sub_pos, tri.e2_core_pos, target_k, alive_core)) {
                        ++support;
                    }
                }
                if (support < target_k - 2) {
                    to_remove.push_back(static_cast<int>(core_idx));
                }
            }
            if (!to_remove.empty()) {
                changed = true;
                for (int core_idx : to_remove) {
                    alive_core[core_idx] = 0;
                    --alive_count;
                }
            }
        }

        int promoted_this_level = 0;
        for (std::size_t core_idx = 0; core_idx < model.core_edges.size(); ++core_idx) {
            if (!alive_core[core_idx] || anchor_core[core_idx]) {
                continue;
            }
            if (result.level[core_idx] < target_k) {
                result.level[core_idx] = target_k;
                ++promoted_this_level;
            }
        }
        if (promoted_this_level == 0) {
            break;
        }
    }
    return result;
}

inline FollowerSummary summarize_followers(const LocalHGModel& model,
                                           const PromotionResult& baseline,
                                           const PromotionResult& promoted,
                                           const std::vector<int>& anchors) {
    std::vector<char> anchor_core(model.core_edges.size(), 0);
    for (int anchor : anchors) {
        auto it = model.core_pos.find(anchor);
        if (it != model.core_pos.end()) {
            anchor_core[it->second] = 1;
        }
    }

    FollowerSummary summary;
    for (std::size_t core_idx = 0; core_idx < model.core_edges.size(); ++core_idx) {
        if (anchor_core[core_idx]) {
            continue;
        }
        int base_level = baseline.level[core_idx];
        int promoted_level = promoted.level[core_idx];
        if (promoted_level > base_level) {
            int gain = promoted_level - base_level;
            int eid = model.core_edges[core_idx];
            summary.followers.push_back(eid);
            summary.follower_core_pos.push_back(static_cast<int>(core_idx));
            summary.gains.push_back(gain);
            summary.total_gain += gain;
            summary.max_edge_gain = std::max(summary.max_edge_gain, gain);
        }
    }
    return summary;
}

inline void print_progress(const std::string& prefix,
                           std::uint64_t done,
                           std::uint64_t total,
                           long long found) {
    const int width = 30;
    double ratio = total == 0 ? 1.0 : static_cast<double>(done) / static_cast<double>(total);
    ratio = std::max(0.0, std::min(1.0, ratio));
    int filled = static_cast<int>(ratio * width);
    std::cout << "\r" << prefix << " [";
    for (int i = 0; i < width; ++i) {
        std::cout << (i < filled ? '#' : '.');
    }
    std::cout << "] " << done << "/" << total << " "
              << std::fixed << std::setprecision(2) << (ratio * 100.0)
              << "% effects=" << found << std::flush;
}

template <typename Callback>
inline void enumerate_combinations(const std::vector<int>& values,
                                   int choose,
                                   Callback callback) {
    std::vector<int> current;
    current.reserve(choose);
    std::function<void(std::size_t, int)> dfs = [&](std::size_t start, int need) {
        if (need == 0) {
            callback(current);
            return;
        }
        if (values.size() - start < static_cast<std::size_t>(need)) {
            return;
        }
        for (std::size_t i = start; i + static_cast<std::size_t>(need) <= values.size(); ++i) {
            current.push_back(values[i]);
            dfs(i + 1, need - 1);
            current.pop_back();
        }
    };
    dfs(0, choose);
}

inline int run(Graph& G, const Options& options) {
    if (options.combo_size <= 0) {
        std::cerr << "combo_size must be positive." << std::endl;
        return 1;
    }

    Marks::init(G.m + 10);
    std::cout << "[combo-test] building HG/components by existing find_component(G)..." << std::endl;
    std::unordered_map<int, component> comp_map = find_component(G);

    std::vector<int> hg_ids;
    hg_ids.reserve(comp_map.size());
    for (const auto& item : comp_map) {
        hg_ids.push_back(item.first);
    }
    std::sort(hg_ids.begin(), hg_ids.end());
    if (options.max_hg != 0 && hg_ids.size() > options.max_hg) {
        hg_ids.resize(options.max_hg);
    }

    std::ofstream fout(options.output_file);
    if (!fout) {
        std::cerr << "cannot open output file: " << options.output_file << std::endl;
        return 1;
    }

    fout << "# HG combination-effect test\n";
    fout << "# combo_size " << options.combo_size << "\n";
    fout << "# columns are printed in labeled blocks\n\n";

    std::cout << "[combo-test] HG count to scan: " << hg_ids.size()
              << ", combo size: " << options.combo_size
              << ", output: " << options.output_file << std::endl;

    long long total_effects = 0;
    std::uint64_t global_processed = 0;
    auto all_start = std::chrono::steady_clock::now();

    for (std::size_t pos = 0; pos < hg_ids.size(); ++pos) {
        int hg_id = hg_ids[pos];
        const component& comp = comp_map[hg_id];
        LocalHGModel model = build_local_model(G, hg_id, comp, options);
        std::uint64_t total_combos =
            choose_saturated(model.candidate_edges.size(), options.combo_size);

        std::cout << "\n\n\n[combo-test] HG " << (pos + 1) << "/" << hg_ids.size()
                  << " id=" << hg_id
                  << " k=" << model.k
                  << " |HG.E|=" << model.core_edges.size()
                  << " candidates(HG.E union HG.E-)=" << model.candidate_edges.size()
                  << " subgraph_edges=" << model.subgraph_edges.size()
                  << " combinations=" << total_combos << std::endl;

        fout << "HG_BEGIN id=" << hg_id
             << " index=" << (pos + 1) << "/" << hg_ids.size()
             << " k=" << model.k
             << " core_edges=" << model.core_edges.size()
             << " candidates=" << model.candidate_edges.size()
             << " subgraph_edges=" << model.subgraph_edges.size()
             << " combinations=" << total_combos << "\n";

        if (total_combos == 0 || model.core_edges.empty()) {
            fout << "HG_END id=" << hg_id << " effects=0 skipped=1\n\n";
            continue;
        }

        PromotionResult baseline = compute_local_promotion(G, model, {});
        std::unordered_map<int, FollowerSummary> single_cache;
        std::vector<int> single_union_mark(model.core_edges.size(), 0);
        int single_union_token = 1;
        long long effects_in_hg = 0;
        std::uint64_t processed_in_hg = 0;
        auto hg_start = std::chrono::steady_clock::now();

        try {
        enumerate_combinations(model.candidate_edges, options.combo_size,
            [&](const std::vector<int>& anchors) {
                ++processed_in_hg;
                ++global_processed;

                PromotionResult combo_promotion = compute_local_promotion(G, model, anchors);
                FollowerSummary combo_summary =
                    summarize_followers(model, baseline, combo_promotion, anchors);

                if (combo_summary.total_gain > 0) {
                    ++single_union_token;
                    if (single_union_token == std::numeric_limits<int>::max()) {
                        std::fill(single_union_mark.begin(), single_union_mark.end(), 0);
                        single_union_token = 1;
                    }
                    std::size_t single_union_count = 0;
                    long long single_gain_sum = 0;
                    for (int anchor : anchors) {
                        auto it = single_cache.find(anchor);
                        if (it == single_cache.end()) {
                            PromotionResult single_promotion =
                                compute_local_promotion(G, model, std::vector<int>{anchor});
                            FollowerSummary single_summary =
                                summarize_followers(model, baseline, single_promotion,
                                                    std::vector<int>{anchor});
                            it = single_cache.emplace(anchor, std::move(single_summary)).first;
                        }
                        single_gain_sum += it->second.total_gain;
                        for (int follower_core_pos : it->second.follower_core_pos) {
                            if (single_union_mark[follower_core_pos] != single_union_token) {
                                single_union_mark[follower_core_pos] = single_union_token;
                                ++single_union_count;
                            }
                        }
                    }

                    std::vector<int> joint_only;
                    for (std::size_t i = 0; i < combo_summary.followers.size(); ++i) {
                        int follower_core_pos = combo_summary.follower_core_pos[i];
                        if (single_union_mark[follower_core_pos] != single_union_token) {
                            joint_only.push_back(combo_summary.followers[i]);
                        }
                    }

                    long long synergy_gain = combo_summary.total_gain - single_gain_sum;
                    bool has_combination_effect =
                        !joint_only.empty() || synergy_gain > 0 || combo_summary.max_edge_gain > 1;

                    if (has_combination_effect) {
                        ++effects_in_hg;
                        ++total_effects;
                        fout << "\n\n\nCOMBINATION_EFFECT hg=" << hg_id
                             << " combo_index=" << processed_in_hg
                             << " combo_size=" << anchors.size()
                             << " total_gain=" << combo_summary.total_gain
                             << " follower_count=" << combo_summary.followers.size()
                             << " max_edge_gain=" << combo_summary.max_edge_gain
                             << " single_gain_sum=" << single_gain_sum
                             << " synergy_gain=" << synergy_gain
                             << " single_union_followers=" << single_union_count
                             << " joint_only_followers=" << joint_only.size()
                             << "\n";
                        fout << "  anchors: " << edge_vector_to_string(G, anchors) << "\n";
                        fout << "  followers: " << edge_vector_to_string(G, combo_summary.followers) << "\n";
                        fout << "  follower_gains:";
                        for (std::size_t i = 0; i < combo_summary.followers.size(); ++i) {
                            fout << " " << combo_summary.followers[i] << ":" << combo_summary.gains[i];
                        }
                        fout << "\n";
                        fout << "  joint_only: " << edge_vector_to_string(G, joint_only) << "\n\n\n";

                        std::cout << "\n\n\n[FOUND] HG=" << hg_id
                                  << " anchors={" << edge_vector_to_string(G, anchors) << "}"
                                  << " followers=" << combo_summary.followers.size()
                                  << " total_gain=" << combo_summary.total_gain
                                  << " synergy_gain=" << synergy_gain
                                  << " joint_only=" << joint_only.size()
                                  << " max_edge_gain=" << combo_summary.max_edge_gain
                                  << "\n\n" << std::endl;

                        if (options.stop_after_first) {
                            throw std::runtime_error("HG_COMBO_TEST_STOP_AFTER_FIRST");
                        }
                    }
                }

                if (processed_in_hg == total_combos ||
                    processed_in_hg % options.progress_interval == 0) {
                    std::ostringstream prefix;
                    prefix << "[combo-test] HG " << (pos + 1) << "/" << hg_ids.size()
                           << " id=" << hg_id;
                    print_progress(prefix.str(), processed_in_hg, total_combos, effects_in_hg);
                }
            });
        } catch (const std::runtime_error& ex) {
            if (std::string(ex.what()) != "HG_COMBO_TEST_STOP_AFTER_FIRST") {
                throw;
            }
        }

        print_progress("[combo-test] HG done id=" + std::to_string(hg_id),
                       processed_in_hg, total_combos, effects_in_hg);
        std::cout << "\n\n" << std::endl;

        auto hg_end = std::chrono::steady_clock::now();
        long long hg_ms = std::chrono::duration_cast<std::chrono::milliseconds>(hg_end - hg_start).count();
        fout << "\nHG_END id=" << hg_id
             << " processed=" << processed_in_hg
             << " effects=" << effects_in_hg
             << " ms=" << hg_ms << "\n\n\n";
        fout.flush();
    }

    auto all_end = std::chrono::steady_clock::now();
    long long total_ms = std::chrono::duration_cast<std::chrono::milliseconds>(all_end - all_start).count();
    fout << "\n\nSUMMARY processed_combinations=" << global_processed
         << " combination_effects=" << total_effects
         << " ms=" << total_ms << "\n";

    std::cout << "\n\n\n[combo-test] finished. processed_combinations=" << global_processed
              << ", combination_effects=" << total_effects
              << ", time_ms=" << total_ms
              << ", output=" << options.output_file << "\n\n" << std::endl;
    return 0;
}

}  // namespace hg_combo_test
