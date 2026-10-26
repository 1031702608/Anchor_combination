#pragma once

// 前半部维护删除回放状态和合法后缀，后半部选择首组 root 并生成一条完整路径。
// 路径使用共用 root 规则；回放不再自行选择下一条边，也不截断合法后缀。
#include <cstddef>
#include <cstdint>
#include <set>
#include <map>
#include <type_traits>
#include "initialization/ComponentModel.h"
#include "common/AnchorReplacement.h"
#include <stdexcept>
#include <utility>
#include <vector>
#include "initialization/FinalCandidate.h"

namespace atr {
namespace minimum_cascade {

struct Stats {
    std::size_t states_visited = 0;
    std::size_t transitions_applied = 0;
    std::size_t suffixes_examined = 0;
    std::size_t initial_transition_scores = 0;
    std::size_t incremental_transition_recomputations = 0;
};

struct Result {
    std::vector<FinalCandidate> candidates;
    Stats stats;
};

namespace detail {

// alive 为当前后缀，support 只计算完整存活的证书三角形。
// anchor_edges 与 follower_edges 按 edge ID 有序，决定输出候选的固定顺序。
struct State {
    std::vector<unsigned char> alive;
    std::vector<unsigned char> triangle_alive;
    std::vector<int> support;
    std::set<int> anchor_edges;
    std::set<int> follower_edges;
    std::vector<int> triangle_followers;
    std::map<int,int> helper_references;
    int alive_count = 0;
};

// 初始时全部可变边存活，support 不足 target_k-2 的边必须作为 anchor。
template <typename Model>
State initial_state(
    const Model& model, bool original_only=false) {
    State state;
    const std::size_t edge_count =
        model.deletion_edges.size();
    state.alive.assign(edge_count, 1);
    state.triangle_alive.assign(
        model.triangles.size(), 1);

    state.support.assign(edge_count, 0);
    state.alive_count =
        static_cast<int>(edge_count);

    for (const auto& triangle : model.triangles) {
        if(original_only&&!triangle.required_helpers.empty())continue;
        for (int position : triangle.core_positions) {
            ++state.support[
                static_cast<std::size_t>(position)];
        }
    }

    const int threshold = model.target_k - 2;
    for (std::size_t position = 0;
         position < edge_count;
         ++position) {
        const int edge =
            model.deletion_edges[position];
        if (state.support[position] < threshold) {
            state.anchor_edges.insert(edge);
        } else {
            state.follower_edges.insert(edge);
        }
    }
    state.triangle_followers.assign(model.triangles.size(),0);
    for(std::size_t t=0;t<model.triangles.size();++t) {
        const auto& tri=model.triangles[t];
        if(original_only&&!tri.required_helpers.empty()){state.triangle_alive[t]=0;continue;}
        for(int pos:tri.core_positions)
            state.triangle_followers[t]+=state.follower_edges.count(model.deletion_edges[pos]);
        if(state.triangle_followers[t])
            for(int e:tri.required_helpers)
                if(state.helper_references[e]++==0)state.anchor_edges.insert(e);
    }
    return state;
}

// 回放当前存活的 deficient edge；调用者持有完整状态，引用必须有效。
// 唯一调用处先核验位置、存活和缺额条件，此处只执行支持度更新。
template <typename Model>
void apply_transition_reference(
    const Model& model,
    State& state,
    int removed) {
    const std::size_t removed_index = static_cast<std::size_t>(removed);
    const int threshold = model.target_k - 2;
    const int removed_edge =
        model.deletion_edges[removed_index];
    state.anchor_edges.erase(removed_edge);
    state.follower_edges.erase(removed_edge);
    const auto detach_helpers=[&](int t) {
        for(int e:model.triangles[t].required_helpers) {
            auto it=state.helper_references.find(e);
            if(it==state.helper_references.end()||it->second<=0)
                throw std::logic_error("helper reference underflow");
            if(--it->second==0)state.anchor_edges.erase(e);
        }
    };

    state.alive[removed_index] = 0;
    --state.alive_count;
    // 模型保证每个位置的关联三角形 ID 不重复；失效标记只更新当前三角形。
    // 已失效的三角形必须跳过，否则会重复扣减其他边的 support。
    for (int triangle_id : model.incident_triangles[removed_index]) {
        auto& triangle_alive = state.triangle_alive[
            static_cast<std::size_t>(triangle_id)];
        if (triangle_alive == 0) continue;
        triangle_alive = 0;
        if(state.triangle_followers[triangle_id]>0)detach_helpers(triangle_id);
        for (int affected :
             model.triangles[
                 static_cast<std::size_t>(triangle_id)]
                 .core_positions) {
            const std::size_t index =
                static_cast<std::size_t>(affected);
            if (state.alive[index] == 0) {
                continue;
            }
            const int before = state.support[index];
            --state.support[index];
            if (before >= threshold &&
                state.support[index] < threshold) {
                const int edge =
                    model.deletion_edges[index];
                state.follower_edges.erase(edge);
                state.anchor_edges.insert(edge);
                for(int t:model.incident_triangles[index])if(state.triangle_alive[t]) {
                    if(state.triangle_followers[t]<=0)
                        throw std::logic_error("triangle follower underflow");
                    if(--state.triangle_followers[t]==0)detach_helpers(t);
                }
            }
        }
    }
}

// 只保留非空 anchor / follower 且 anchor 数不超过预算的后缀。
// 两个 set 从互斥分类建立，更新时先从 follower 擦除再加入 anchor；输出已规范化。
// output 是调用者当前结果中的候选列表，按回放顺序追加。
inline void emit_suffix(
    const State& state,
    int budget,
    std::vector<FinalCandidate>& output) {
    if (state.anchor_edges.empty() ||
        static_cast<int>(state.anchor_edges.size()) > budget ||
        state.follower_edges.empty()) {
        return;
    }

    FinalCandidate candidate;
    candidate.anchors.assign(
        state.anchor_edges.begin(),
        state.anchor_edges.end());
    candidate.followers.assign(
        state.follower_edges.begin(),
        state.follower_edges.end());
    output.push_back(std::move(candidate));
}

template <typename Model>
std::size_t affected_incidence_count(const Model& model) {
    // 保留报告的逻辑关联数：含 p 个可变位置的三角形贡献 p(p-1) 个有序对。
    // root 不需要物化旧 R123 索引，统计口径仍与原报告一致。
    std::size_t total = 0;
    for (const auto& triangle : model.triangles) {
        const std::size_t positions = triangle.core_positions.size();
        if (positions > 1) total += positions * (positions - 1);
    }
    return total;
}

}  // detail
}  // minimum_cascade
}  // atr

// 初始化的两类模型各使用第一组初始 frontier 作为 root，仅生成一条完整删除路径。
// root 决定删除顺序；后缀回放仍按当前支持度划分 anchor 与 follower。
#include <chrono>
#include <ctime>
#include <iostream>
#include "common/root/RootedCanonicalCertificate.h"

namespace atr {
namespace final_path_policy {

inline constexpr const char* algorithm_version = "algorithm_version final_algorithm_root_single_path_anchor_replacement\n";
inline constexpr const char* path_policy = "path_policy original_EH_one_first_root_path_optional_cheaper_anchor_replacement\n";
inline constexpr const char* cascade_rules = "cascade_rules root_distance_desc_support_asc_edge_id_asc_position_asc\n";
inline constexpr const char* path_execution = "path_execution root_priority_queue\n";
inline constexpr const char* ehminus_path_execution = "ehminus_path_execution root_priority_queue\n";
inline constexpr const char* extra_report = "root_selection first_initial_frontier_component_in_existing_order\ndeletion_paths_per_nonempty_model 1\nsuffix_truncation 0\n";

struct Work {
    std::uint64_t models = 0, frontier_groups = 0, paths = 0, positions = 0;
};
inline Work work;

// The path sees only EH and its original triangles; helper support is suffix-only.
template <class Model>
canonical_detail::CertificateModel root_view(const Model& model) {
    canonical_detail::CertificateModel out;
    out.component_id = model.component_id;
    out.source_k = model.source_k;
    out.target_k = model.target_k;
    out.core_edges = model.deletion_edges;
    out.incident_triangles.resize(model.deletion_edges.size());
    out.triangles.reserve(model.triangles.size());
    for (const auto& t : model.triangles) {
        if(!t.required_helpers.empty())continue;
        const int id=out.triangles.size();out.triangles.push_back({t.core_positions});
        for(int p:t.core_positions)out.incident_triangles[p].push_back(id);
    }
    return out;
}

// 初始 frontier 分组与顺序沿用交换阶段；只取第一组，不枚举其他 root。
template <class Model>
std::vector<int> deletion_order(const Model& model, std::size_t* groups = nullptr) {
    namespace rd = certificate_portfolio::rooted_detail;
    const auto view = root_view(model);
    const auto adjacency = rd::core_adjacency(view);
    const auto roots = rd::initial_frontier_components(view, adjacency);
    if (groups) *groups = roots.size();
    if (roots.empty()) return {};
    return rd::peeling_order(view, rd::distances_from_roots(adjacency, roots.front()));
}

// 按一条完整顺序依次删除，并检查包括空状态在内的每个后缀；不截断候选。
template <class Model>
minimum_cascade::Result search(
    const Model& model, int budget, bool log_progress = false,
    const char* progress_label = "path") {
    namespace md = minimum_cascade::detail;
    const auto start = atr::diagnostic_now();
    const auto cpu = atr::diagnostic_clock();
    minimum_cascade::Result result;
    if (budget <= 0 || model.deletion_edges.empty()) {
        return result;
    }
    const bool large = log_progress && model.deletion_edges.size() >= 5000;
    auto report = [&](const char* stage, std::size_t done) {
        std::cout << "[progress][" << progress_label << "] root_single_stage=" << stage
            << " component=" << model.component_id << " processed=" << done
            << " total=" << model.deletion_edges.size()
            << " cpu_seconds=" << double(atr::diagnostic_clock() - cpu) / CLOCKS_PER_SEC
            << " elapsed_seconds="
            << std::chrono::duration<double>(atr::diagnostic_now() - start).count()
            << std::endl;
    };
    if (large) report("order_start", 0);
    std::size_t groups = 0;
    const auto order = deletion_order(model, &groups);
    if (order.size() != model.deletion_edges.size())
        throw std::logic_error("root-single model lacks a complete legal deletion path");
    if constexpr (atr::diagnostics_enabled) ++work.models;
    if constexpr (atr::diagnostics_enabled) work.frontier_groups += groups;
    if constexpr (atr::diagnostics_enabled) ++work.paths;
    if constexpr (atr::diagnostics_enabled) work.positions += order.size();
    if (large) report("suffix_scan_start", 0);
    auto state = md::initial_state(model,true);
    std::unique_ptr<anchor_replacement::Index> replacement;
    std::unique_ptr<anchor_replacement::Index::Cursor> checker;
    if constexpr (std::is_same<Model,EHMinusHullComponentModel>::value) {
        if(!model.lower_edges.empty()) {
            std::vector<anchor_replacement::Triangle> triangles;
            for(const auto&t:model.triangles)triangles.push_back({t.core_positions,t.required_helpers,{}});
            replacement=std::make_unique<anchor_replacement::Index>(model.deletion_edges,model.target_k-2,std::move(triangles));
            checker=std::make_unique<anchor_replacement::Index::Cursor>(*replacement);
            for(std::size_t p=0;p<model.deletion_edges.size();++p)checker->set_active(p,true);
        }
    }
    auto heartbeat = atr::diagnostic_now();
    for (std::size_t i = 0; i <= order.size(); ++i) {
        if constexpr (atr::diagnostics_enabled) ++result.stats.states_visited;
        if constexpr (atr::diagnostics_enabled) ++result.stats.suffixes_examined;
        if constexpr (std::is_same<Model,EHMinusHullComponentModel>::value) {
            // Original candidates remain in the core-path source. This source
            // adds only strictly cheaper substitutions, with at most one
            // deterministic improved variant per original suffix.
            if(!model.lower_edges.empty()&&state.anchor_edges.size()>=2&&state.anchor_edges.size()<=std::size_t(budget)) {
                const auto choice=checker->choose(state.anchor_edges,{},
                    [&](int p){return state.support[p];});
                if(choice.improved()) {
                    FinalCandidate candidate;
                    std::set_difference(state.anchor_edges.begin(),state.anchor_edges.end(),
                        choice.promoted.begin(),choice.promoted.end(),std::back_inserter(candidate.anchors));
                    candidate.anchors.insert(candidate.anchors.end(),choice.helpers.begin(),choice.helpers.end());
                    std::sort(candidate.anchors.begin(),candidate.anchors.end());
                    candidate.followers.assign(state.follower_edges.begin(),state.follower_edges.end());
                    candidate.followers.insert(candidate.followers.end(),choice.promoted.begin(),choice.promoted.end());
                    std::sort(candidate.followers.begin(),candidate.followers.end());
                    if(candidate.anchors.size()>=state.anchor_edges.size())
                        throw std::logic_error("initializer replacement did not save anchors");
                    result.candidates.push_back(std::move(candidate));
                }
            }
        } else md::emit_suffix(state, budget, result.candidates);
        if (i == order.size()) break;
        const int pos = order[i];
        // The fixed original EH path may remove a core edge that becomes a
        // follower only under the helper-assisted suffix evaluation.
        if (!state.alive.at(pos))
            throw std::logic_error("illegal root-single deletion");
        md::apply_transition_reference(model, state, pos);
        if(checker)checker->set_active(pos,false);
        if constexpr (atr::diagnostics_enabled) ++result.stats.transitions_applied;
        if (log_progress && (i + 1) % 128 == 0) {
            const auto now = atr::diagnostic_now();
            if (std::chrono::duration<double>(now - heartbeat).count() >= 60) {
                report("suffix_scan", i + 1);
                heartbeat = now;
            }
        }
    }
    // 完整路径必须删空模型；每个非空后缀最多输出一个候选。
    if (state.alive_count != 0 || result.candidates.size() > order.size())
        throw std::logic_error("root-single termination/count mismatch");
    if (large) report("done", order.size());
    return result;
}

}  // final_path_policy
}  // atr
