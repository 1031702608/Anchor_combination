#pragma once

// 按新增 follower / 新增 anchor 动态选择候选；并列时使用固定整数规则。

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

#include "initialization/FinalCandidate.h"

namespace atr {

struct DynamicDensityStats {
    std::size_t rounds = 0;
    std::size_t candidates_considered = 0;
    std::size_t positive_rounds = 0;
    std::size_t zero_density_rounds = 0;
    long long elapsed_microseconds = 0;
};

struct DynamicDensityResult {
    std::vector<int> anchors;
    DynamicDensityStats stats;
};

namespace dynamic_density_detail {

struct Evaluated {
    const FinalCandidate* candidate = nullptr;
    std::vector<int> new_anchors;
    std::size_t marginal_followers = 0;
};

// 对相同 density 做确定性 tie break：先选 marginal followers 更多的，
// 再选新增 anchor 更少的，最后选字典序更小的 anchor 集合。
inline bool lexicographically_better(
    const Evaluated& lhs,
    const Evaluated& rhs) {
    if (lhs.marginal_followers !=
        rhs.marginal_followers) {
        return lhs.marginal_followers >
               rhs.marginal_followers;
    }
    if (lhs.new_anchors.size() != rhs.new_anchors.size()) {
        return lhs.new_anchors.size() <
               rhs.new_anchors.size();
    }
    return lhs.candidate->anchors <
           rhs.candidate->anchors;
}

// 通过交叉相乘准确比较 marginal_followers / new_anchors，避免 density
// 排序中的浮点舍入误差。
inline bool density_better(
    const Evaluated& lhs,
    const Evaluated& rhs) {
    const unsigned long long left_followers =
        static_cast<unsigned long long>(
            lhs.marginal_followers);
    const unsigned long long right_followers =
        static_cast<unsigned long long>(
            rhs.marginal_followers);
    const unsigned long long left_cost =
        static_cast<unsigned long long>(
            rhs.new_anchors.size());
    const unsigned long long right_cost =
        static_cast<unsigned long long>(
            lhs.new_anchors.size());
    const __int128 left =
        static_cast<__int128>(left_followers) *
        static_cast<__int128>(left_cost);
    const __int128 right =
        static_cast<__int128>(right_followers) *
        static_cast<__int128>(right_cost);
    if (left != right) {
        return left > right;
    }
    return lexicographically_better(lhs, rhs);
}

// 将尚未出现在 selected 集合里的 anchor 写入可复用缓冲。
inline void fill_set_difference_sorted(
    const std::vector<int>& lhs,
    const std::vector<unsigned char>& selected,
    std::vector<int>& result) {
    result.clear();
    result.reserve(lhs.size());
    for (int value : lhs) {
        if (value < 0 ||
            static_cast<std::size_t>(value) >=
                selected.size()) {
            throw std::out_of_range(
                "candidate anchor edge is outside graph");
        }
        if (selected[static_cast<std::size_t>(value)] == 0) {
            result.push_back(value);
        }
    }
}

// 计算本轮选择该候选后会新增覆盖的 follower 数量。
inline std::size_t count_marginal_followers(
    const std::vector<int>& followers,
    const std::vector<unsigned char>& covered,
    const std::vector<unsigned char>& selected,
    const std::vector<int>& new_anchors) {
    std::size_t count = 0;
    for (int follower : followers) {
        if (follower < 0 ||
            static_cast<std::size_t>(follower) >=
                covered.size()) {
            throw std::out_of_range(
                "candidate follower edge is outside graph");
        }
        if (covered[static_cast<std::size_t>(follower)] != 0 ||
            selected[static_cast<std::size_t>(follower)] != 0 ||
            std::binary_search(
                new_anchors.begin(),
                new_anchors.end(),
                follower)) {
            continue;
        }
        ++count;
    }
    return count;
}

// 将所有 prerequisite anchor 集合已经完全选中的候选的 followers 标记为
// 已覆盖。covered 是调用者持有的本轮掩码；边 ID 的值域检查仍保留。
inline void activate_satisfied_candidates(
    const std::vector<FinalCandidate>& candidates,
    const std::vector<unsigned char>& selected,
    std::vector<unsigned char>& covered) {
    for (const FinalCandidate& candidate : candidates) {
        bool satisfied = !candidate.anchors.empty();
        for (int edge : candidate.anchors) {
            if (edge < 0 ||
                static_cast<std::size_t>(edge) >=
                    selected.size()) {
                throw std::out_of_range(
                    "candidate anchor edge is outside graph");
            }
            if (selected[static_cast<std::size_t>(edge)] == 0) {
                satisfied = false;
                break;
            }
        }
        if (!satisfied) {
            continue;
        }
        for (int follower : candidate.followers) {
            if (follower < 0 ||
                static_cast<std::size_t>(follower) >=
                    covered.size()) {
                throw std::out_of_range(
                    "candidate follower edge is outside graph");
            }
            if (selected[static_cast<std::size_t>(follower)] == 0) {
                covered[static_cast<std::size_t>(follower)] = 1;
            }
        }
    }
}

}  // dynamic_density_detail 命名空间

// 每轮重新计算所有可行候选的 marginal density，并持续加入 density 最高的
// 候选，直到填满 anchor budget。
inline DynamicDensityResult select_by_dynamic_density(
    const std::vector<FinalCandidate>& candidates,
    int budget,
    int graph_edges,
    bool log_progress = false) {
    const auto start = atr::diagnostic_now();
    DynamicDensityResult result;
    if (budget < 0 || graph_edges < 0 ||
        budget > graph_edges) {
        throw std::invalid_argument(
            "invalid anchor budget or graph edge count");
    }

    std::vector<unsigned char> selected(
        static_cast<std::size_t>(graph_edges), 0);
    std::vector<unsigned char> covered(
        static_cast<std::size_t>(graph_edges), 0);
    int selected_count = 0;
    if (log_progress) {
        std::cout
            << "[progress][selection] start"
            << " candidates=" << candidates.size()
            << " budget=" << budget
            << std::endl;
    }
    // 两个缓冲贯穿候选扫描和所有轮次；swap 后 best 持有本轮最优候选。
    dynamic_density_detail::Evaluated best;
    dynamic_density_detail::Evaluated evaluated;
    while (selected_count < budget) {
        dynamic_density_detail::activate_satisfied_candidates(
            candidates, selected, covered);
        bool found = false;
        for (const FinalCandidate& candidate : candidates) {
            if (candidate.anchors.empty()) {
                continue;
            }
            evaluated.candidate = &candidate;
            dynamic_density_detail::fill_set_difference_sorted(
                candidate.anchors, selected, evaluated.new_anchors);
            if (evaluated.new_anchors.empty() ||
                static_cast<int>(
                    evaluated.new_anchors.size()) >
                    budget - selected_count) {
                continue;
            }
            evaluated.marginal_followers =
                dynamic_density_detail::count_marginal_followers(
                    candidate.followers,
                    covered,
                    selected,
                    evaluated.new_anchors);
            if constexpr (atr::diagnostics_enabled) ++result.stats.candidates_considered;
            if (!found ||
                dynamic_density_detail::density_better(
                    evaluated, best)) {
                std::swap(best, evaluated);
                found = true;
            }
        }
        if (!found) {
            break;
        }

        for (int edge : best.new_anchors) {
            selected[static_cast<std::size_t>(edge)] = 1;
            ++selected_count;
        }
        for (int follower : best.candidate->followers) {
            if (selected[static_cast<std::size_t>(follower)] == 0) {
                covered[static_cast<std::size_t>(follower)] = 1;
            }
        }
        for (int edge : best.new_anchors) {
            covered[static_cast<std::size_t>(edge)] = 0;
        }
        if constexpr (atr::diagnostics_enabled) ++result.stats.rounds;
        if (best.marginal_followers > 0) {
            if constexpr (atr::diagnostics_enabled) ++result.stats.positive_rounds;
        } else {
            if constexpr (atr::diagnostics_enabled) ++result.stats.zero_density_rounds;
        }
        if (log_progress) {
            const double elapsed =
                std::chrono::duration_cast<
                    std::chrono::duration<double>>(
                    atr::diagnostic_now() - start)
                    .count();
            std::cout
                << "[progress][selection] round="
                << result.stats.rounds
                << " selected_anchors=" << selected_count
                << "/" << budget
                << " marginal_followers="
                << best.marginal_followers
                << " newly_required_anchors="
                << best.new_anchors.size()
                << " elapsed_seconds=" << elapsed
                << std::endl;
        }
    }

    result.anchors.reserve(
        static_cast<std::size_t>(selected_count));
    for (int edge = 0; edge < graph_edges; ++edge) {
        if (selected[static_cast<std::size_t>(edge)] != 0) {
            result.anchors.push_back(edge);
        }
    }
    result.stats.elapsed_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() - start)
            .count();
    if (log_progress) {
        std::cout
            << "[progress][selection] done"
            << " rounds=" << result.stats.rounds
            << " selected_anchors=" << result.anchors.size()
            << " elapsed_seconds="
            << result.stats.elapsed_microseconds / 1e6
            << std::endl;
    }
    return result;
}

}  // atr 命名空间
