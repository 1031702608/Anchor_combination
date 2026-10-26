#pragma once

// 证书与释放损失的公共表示。当前交换由等价块规划器调用 evaluate_release。
// 净损失扣除可恢复证书单位、已计入换入成本的单位和释放边的新增单位。

#include <algorithm>
#include <cstddef>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

#include "exchange/backend/ReverseFollowerLoss.h"

namespace atr {
namespace certificate_portfolio {

struct CertificateAction {
    std::vector<int> boundary_anchors;
    std::vector<int> followers;
    int component_id = -1;
    int source_trussness = 0;
};

struct PortfolioReleaseStep {
    int released_anchor = -1;
    long long gross_demoted_units = 0;
    long long certified_restored_units = 0;
    long long addition_units_already_charged = 0;
    long long released_anchor_certified_units = 0;
    long long residual_cost = 0;
};

struct PortfolioReleasePlan {
    bool feasible = false;
    std::vector<int> additions;
    std::vector<int> required_incumbents;
    std::vector<int> removals;
    long long initially_new_certified_units = 0;
    long long addition_credit = 0;
    long long residual_release_cost = 0;
    long long certified_lower_bound = 0;
};

namespace portfolio_bound_detail {

inline std::vector<int> normalize_edges(
    std::vector<int> edges) {
    std::sort(edges.begin(), edges.end());
    edges.erase(
        std::unique(edges.begin(), edges.end()),
        edges.end());
    return edges;
}

inline bool contains(
    const std::vector<int>& sorted,
    int edge) {
    return std::binary_search(
        sorted.begin(), sorted.end(), edge);
}

inline long long demoted_gain_units(
    const Graph& graph,
    int edge,
    const std::vector<int>& before,
    const std::vector<int>& after) {
    const int original =
        graph.trussness[static_cast<std::size_t>(edge)];
    const int high =
        std::max(
            original,
            before[static_cast<std::size_t>(edge)]);
    const int low =
        std::max(
            original,
            after[static_cast<std::size_t>(edge)]);
    return std::max(0, high - low);
}

// 按边与目标层合并证书，排除最终 anchor，避免把同一收益单位重复计数。
inline std::map<int, std::vector<int>>
merge_certified_units(
    const std::vector<CertificateAction>& actions,
    const std::vector<int>& final_boundary) {
    std::map<int, std::vector<int>> units;
    for (const CertificateAction& action : actions) {
        const int target = action.source_trussness + 1;
        for (int edge : action.followers) {
            if (contains(final_boundary, edge)) {
                continue;
            }
            units[edge].push_back(target);
        }
    }
    for (auto& entry : units) {
        entry.second =
            normalize_edges(std::move(entry.second));
    }
    return units;
}

inline long long count_demoted_certified_units(
    const std::map<int, std::vector<int>>& units,
    const std::vector<unsigned char>& is_active_anchor,
    const std::vector<int>& before,
    const std::vector<int>& after) {
    long long count = 0;
    for (const auto& entry : units) {
        const int edge = entry.first;
        if (is_active_anchor[
                static_cast<std::size_t>(edge)] != 0) {
            continue;
        }
        const int old_level =
            before[static_cast<std::size_t>(edge)];
        const int new_level =
            after[static_cast<std::size_t>(edge)];
        for (int target : entry.second) {
            if (old_level >= target &&
                new_level < target) {
                ++count;
            }
        }
    }
    return count;
}

inline long long released_anchor_units(
    const Graph& graph,
    int anchor,
    const std::map<int, std::vector<int>>& units) {
    const auto found = units.find(anchor);
    if (found == units.end()) {
        return 0;
    }
    const int original =
        graph.trussness[static_cast<std::size_t>(anchor)];
    long long count = 0;
    for (int target : found->second) {
        if (target > original) {
            ++count;
        }
    }
    return count;
}

struct EvaluatedRelease {
    PortfolioReleaseStep step;
    dcer::ReleaseCascadeResult release;
};

// 反向级联给出真实降层；四项分解用于下界，不能用总降层量直接代替。
inline EvaluatedRelease evaluate_release(
    const Graph& graph,
    int anchor,
    const std::vector<unsigned char>& is_active_anchor,
    const std::vector<int>& before,
    const std::vector<int>& additions,
    const std::map<int, std::vector<int>>& certified_units,
    const dcer::ReverseFollowerLoss& reverse) {
    EvaluatedRelease result;
    result.release = reverse.release_one(anchor);
    result.step.released_anchor = anchor;
    result.step.gross_demoted_units =
        static_cast<long long>(
            result.release.demoted_level_units);
    result.step.certified_restored_units =
        count_demoted_certified_units(
            certified_units,
            is_active_anchor,
            before,
            result.release.new_trussness);
    for (int addition : additions) {
        result.step.addition_units_already_charged +=
            demoted_gain_units(
                graph,
                addition,
                before,
                result.release.new_trussness);
    }
    result.step.released_anchor_certified_units =
        released_anchor_units(
            graph, anchor, certified_units);
    result.step.residual_cost =
        result.step.gross_demoted_units -
        result.step.certified_restored_units -
        result.step.addition_units_already_charged -
        result.step.released_anchor_certified_units;
    return result;
}

}  // namespace portfolio_bound_detail

inline std::vector<int> apply_portfolio_release_plan(
    std::vector<int> incumbent,
    const PortfolioReleasePlan& plan) {
    using portfolio_bound_detail::normalize_edges;
    incumbent = normalize_edges(std::move(incumbent));
    for (int removed : plan.removals) {
        const auto found =
            std::lower_bound(
                incumbent.begin(), incumbent.end(), removed);
        if (found == incumbent.end() || *found != removed) {
            throw std::logic_error(
                "portfolio removal is not incumbent");
        }
        incumbent.erase(found);
    }
    incumbent.insert(
        incumbent.end(),
        plan.additions.begin(),
        plan.additions.end());
    return normalize_edges(std::move(incumbent));
}

}  // namespace certificate_portfolio
}  // namespace atr
