#pragma once

// 按单边释放导致的普通边收益单元降层签名分组，逐前缀计算证书调整后的 residual_cost。
// 接受一个块后重建签名；不以相似度、固定块长或候选截断替代枚举。

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

#include "exchange/certificates/CertificatePortfolioBound.h"

namespace atr {
namespace certificate_portfolio {

struct ReleaseEquivalenceBlockStats {
    std::size_t exact_prefixes_evaluated = 0;
    std::size_t reverse_release_calls = 0;
};

struct ReleaseEquivalenceBlockPlan {
    PortfolioReleasePlan release;
    ReleaseEquivalenceBlockStats stats;
};

namespace release_block_detail {

using UnitCode = std::uint64_t;

inline UnitCode encode_unit(int edge, int level) {
    return
        (static_cast<UnitCode>(
             static_cast<std::uint32_t>(edge))
         << 32U) |
        static_cast<std::uint32_t>(level);
}

inline std::vector<UnitCode> objective_loss_signature(
    const Graph& graph,
    const std::vector<int>& before,
    const dcer::ReleaseCascadeResult& release) {
    std::vector<UnitCode> signature;
    signature.reserve(
        static_cast<std::size_t>(
            release.demoted_level_units));
    for (int edge : release.demoted_edges) {
        const int low =
            std::max(
                graph.trussness[
                    static_cast<std::size_t>(edge)],
                release.new_trussness[
                    static_cast<std::size_t>(edge)]);
        const int high =
            std::max(
                graph.trussness[
                    static_cast<std::size_t>(edge)],
                before[
                    static_cast<std::size_t>(edge)]);
        for (int level = low + 1; level <= high; ++level) {
            signature.push_back(
                encode_unit(edge, level));
        }
    }
    std::sort(signature.begin(), signature.end());
    signature.erase(
        std::unique(signature.begin(), signature.end()),
        signature.end());
    return signature;
}

struct Prefix {
    bool found = false;
    long long residual_cost = 0;
    std::vector<int> removals;
    std::vector<int> active;
    std::vector<int> state;
    std::vector<unsigned char> is_active_anchor;
};

// 用宽整数交叉相乘比较单位损失，避免浮点误差改变平局处理。
inline bool lower_mean_cost(
    long long lhs_cost,
    std::size_t lhs_count,
    long long rhs_cost,
    std::size_t rhs_count) {
    const __int128 lhs =
        static_cast<__int128>(lhs_cost) *
        static_cast<__int128>(rhs_count);
    const __int128 rhs =
        static_cast<__int128>(rhs_cost) *
        static_cast<__int128>(lhs_count);
    return lhs < rhs;
}

// 平均损失相同后依次比较总损失和删除序列；顺序属于算法规则。
inline bool prefix_better(
    const Prefix& candidate,
    const Prefix& incumbent) {
    if (!incumbent.found) {
        return true;
    }
    if (lower_mean_cost(
            candidate.residual_cost,
            candidate.removals.size(),
            incumbent.residual_cost,
            incumbent.removals.size())) {
        return true;
    }
    if (lower_mean_cost(
            incumbent.residual_cost,
            incumbent.removals.size(),
            candidate.residual_cost,
            candidate.removals.size())) {
        return false;
    }
    if (candidate.residual_cost !=
        incumbent.residual_cost) {
        return candidate.residual_cost <
               incumbent.residual_cost;
    }
    return candidate.removals < incumbent.removals;
}

// 合并边界后区分新旧 anchor，并分别计入新证书收益和换入边已有收益。
inline void initialize_plan_metadata(
    const Graph& graph,
    const std::vector<int>& incumbent,
    const std::vector<int>& incumbent_trussness,
    const std::vector<CertificateAction>& actions,
    PortfolioReleasePlan& plan,
    std::map<int, std::vector<int>>& certified_units) {
    using namespace portfolio_bound_detail;
    std::vector<int> boundary;
    for (const CertificateAction& action : actions) {
        boundary.insert(
            boundary.end(),
            action.boundary_anchors.begin(),
            action.boundary_anchors.end());
    }
    boundary = normalize_edges(std::move(boundary));
    std::set_difference(
        boundary.begin(), boundary.end(),
        incumbent.begin(), incumbent.end(),
        std::back_inserter(plan.additions));
    std::set_intersection(
        boundary.begin(), boundary.end(),
        incumbent.begin(), incumbent.end(),
        std::back_inserter(plan.required_incumbents));
    certified_units =
        merge_certified_units(actions, boundary);
    for (const auto& entry : certified_units) {
        if (contains(incumbent, entry.first)) {
            continue;
        }
        for (int target : entry.second) {
            if (incumbent_trussness[
                    static_cast<std::size_t>(entry.first)] <
                target) {
                ++plan.initially_new_certified_units;
            }
        }
    }
    for (int addition : plan.additions) {
        plan.addition_credit +=
            std::max(
                0,
                incumbent_trussness[
                    static_cast<std::size_t>(addition)] -
                    graph.trussness[
                        static_cast<std::size_t>(addition)]);
    }
}

}  // namespace release_block_detail

inline ReleaseEquivalenceBlockPlan
plan_release_equivalence_blocks(
    const Graph& graph,
    std::vector<int> incumbent,
    const std::vector<int>& incumbent_trussness,
    const std::vector<CertificateAction>& actions) {
    using namespace portfolio_bound_detail;
    using namespace release_block_detail;
    if (incumbent_trussness.size() !=
        static_cast<std::size_t>(graph.m)) {
        throw std::invalid_argument(
            "release block state has wrong size");
    }
    incumbent = normalize_edges(std::move(incumbent));

    ReleaseEquivalenceBlockPlan result;
    std::map<int, std::vector<int>> certified_units;
    initialize_plan_metadata(
        graph,
        incumbent,
        incumbent_trussness,
        actions,
        result.release,
        certified_units);
    if (result.release.additions.empty()) {
        return result;
    }

    std::vector<int> active = incumbent;
    std::vector<int> state = incumbent_trussness;
    std::vector<unsigned char> is_active_anchor(
        static_cast<std::size_t>(graph.m), 0);
    for (int edge : active) {
        is_active_anchor[static_cast<std::size_t>(edge)] = 1;
    }

    // 每次提交后按最新状态重新分组，旧的单边损失签名不能跨块复用。
    while (result.release.removals.size() <
           result.release.additions.size()) {
        const std::size_t remaining =
            result.release.additions.size() -
            result.release.removals.size();
        dcer::ReverseFollowerLoss reverse(
            graph, active, state);
        std::map<std::vector<UnitCode>, std::vector<int>>
            equivalence_classes;
        for (int anchor : active) {
            if (contains(
                    result.release.required_incumbents,
                    anchor)) {
                continue;
            }
            const auto release = reverse.release_one(anchor);
            if constexpr (atr::diagnostics_enabled) ++result.stats.reverse_release_calls;
            equivalence_classes[
                objective_loss_signature(
                    graph, state, release)]
                .push_back(anchor);
        }
        if (equivalence_classes.empty()) {
            return result;
        }

        Prefix best_prefix;
        for (const auto& entry : equivalence_classes) {
            std::vector<int> members = entry.second;
            std::vector<int> branch_active = active;
            std::vector<int> branch_state = state;
            std::vector<unsigned char>
                branch_is_active_anchor =
                    is_active_anchor;
            Prefix branch_prefix;
            branch_prefix.found = true;

            const std::size_t capacity =
                std::min(remaining, members.size());
            for (std::size_t depth = 0;
                 depth < capacity;
                 ++depth) {
                dcer::ReverseFollowerLoss branch_reverse(
                    graph,
                    branch_active,
                    branch_state);
                bool found = false;
                std::size_t selected_position = 0;
                EvaluatedRelease selected;
                for (std::size_t position = 0;
                     position < members.size();
                     ++position) {
                    EvaluatedRelease evaluated =
                        evaluate_release(
                            graph,
                            members[position],
                            branch_is_active_anchor,
                            branch_state,
                            result.release.additions,
                            certified_units,
                            branch_reverse);
                    if constexpr (atr::diagnostics_enabled) ++result.stats.reverse_release_calls;
                    if (!found ||
                        evaluated.step.residual_cost <
                            selected.step.residual_cost ||
                        (evaluated.step.residual_cost ==
                             selected.step.residual_cost &&
                         evaluated.step.gross_demoted_units <
                             selected.step.gross_demoted_units) ||
                        (evaluated.step.residual_cost ==
                             selected.step.residual_cost &&
                         evaluated.step.gross_demoted_units ==
                             selected.step.gross_demoted_units &&
                         evaluated.step.released_anchor <
                             selected.step.released_anchor)) {
                        found = true;
                        selected_position = position;
                        selected = std::move(evaluated);
                    }
                }
                if (!found) {
                    break;
                }

                const int released =
                    selected.step.released_anchor;
                branch_prefix.residual_cost +=
                    selected.step.residual_cost;
                branch_prefix.removals.push_back(released);
                branch_is_active_anchor[
                    static_cast<std::size_t>(released)] = 0;
                branch_active.erase(
                    std::lower_bound(
                        branch_active.begin(),
                        branch_active.end(),
                        released));
                branch_state =
                    std::move(selected.release.new_trussness);
                members.erase(
                    members.begin() +
                    static_cast<std::ptrdiff_t>(
                        selected_position));

                if constexpr (atr::diagnostics_enabled) ++result.stats.exact_prefixes_evaluated;
                // 比较只读损失与删除序列，胜出后才保存可提交的完整状态。
                if (prefix_better(branch_prefix, best_prefix)) {
                    best_prefix = branch_prefix;
                    best_prefix.active = branch_active;
                    best_prefix.state = branch_state;
                    best_prefix.is_active_anchor = branch_is_active_anchor;
                }
            }
        }
        if (!best_prefix.found ||
            best_prefix.removals.empty()) {
            return result;
        }

        result.release.removals.insert(
            result.release.removals.end(),
            best_prefix.removals.begin(),
            best_prefix.removals.end());
        result.release.residual_release_cost +=
            best_prefix.residual_cost;
        active = std::move(best_prefix.active);
        state = std::move(best_prefix.state);
        is_active_anchor =
            std::move(best_prefix.is_active_anchor);
    }

    result.release.certified_lower_bound =
        result.release.initially_new_certified_units -
        result.release.addition_credit -
        result.release.residual_release_cost;
    result.release.feasible =
        result.release.removals.size() ==
        result.release.additions.size();
    return result;
}

}  // namespace certificate_portfolio
}  // namespace atr
