#pragma once

// 单边释放后端：返回实际使用的降层单元数、降层边和更新后的 trussness。
// 逐层传播支持度不足；其他旧 anchor 固定，释放边的新层级写入状态向量。
#include <cstddef>
#include <vector>

namespace atr { namespace dcer {
struct ReleaseCascadeResult {
    std::size_t demoted_level_units = 0;
    std::vector<int> demoted_edges;
    std::vector<int> new_trussness;
};
}}

// 反向 follower 删除代价：其他锚边固定，只在受影响层级和三角形传播支持度不足，返回精确损失。

#include <algorithm>
#include <limits>
#include <queue>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "graph/Graph.h"

namespace atr {
namespace dcer {

class ReverseFollowerLoss {
public:
    ReverseFollowerLoss(
        const Graph& graph,
        std::vector<int> anchors,
        std::vector<int> current_trussness)
        : graph_(graph),
          current_trussness_(std::move(current_trussness)),
          is_anchor_(
              static_cast<std::size_t>(graph.m), 0) {
        std::sort(anchors.begin(), anchors.end());
        anchors.erase(
            std::unique(anchors.begin(), anchors.end()),
            anchors.end());
        if (current_trussness_.size() !=
            static_cast<std::size_t>(graph_.m)) {
            throw std::invalid_argument(
                "reverse follower state has wrong size");
        }
        for (int edge : anchors) {
            if (edge < 0 || edge >= graph_.m) {
                throw std::out_of_range(
                    "reverse follower anchor is outside graph");
            }
            is_anchor_[
                static_cast<std::size_t>(edge)] = 1;
        }
        maximum_level_ =
            std::max(2, graph_.maxsup + 2);
    }

    // 仅计算释放一个当前锚边的条件损失，其他锚边保持固定。
    ReleaseCascadeResult release_one(int released_anchor) const {
        if (!is_incumbent_anchor(released_anchor)) {
            throw std::invalid_argument(
                "reverse follower target is not an incumbent anchor");
        }

        ReleaseCascadeResult result;
        result.new_trussness = current_trussness_;

        const int maximum_effective_level =
            effective_level_bound(released_anchor);
        const int original_anchor_level =
            std::max(
                2,
                graph_.trussness[
                    static_cast<std::size_t>(
                        released_anchor)]);
        int highest_surviving_level =
            original_anchor_level;

        // 原始 trussness 以下已由原图保证，只检查到有效三角形层级上界。
        for (int level = original_anchor_level + 1;
             level <= maximum_effective_level;
             ++level) {
            const int threshold = level - 2;

            std::unordered_set<int> removed;
            removed.reserve(32);
            const int released_support =
                count_active_support(
                    released_anchor,
                    level,
                    released_anchor,
                    removed);
            if (released_support >= threshold) {
                highest_surviving_level = level;
                continue;
            }

            removed.insert(released_anchor);
            std::queue<int> pending;
            std::unordered_set<int> scheduled;
            scheduled.reserve(64);
            std::unordered_map<int, int> support_cache;
            support_cache.reserve(64);

            // 固定、删除或本层不活跃边不入队；scheduled 只防止重复排队。
            const auto schedule =
                [&](int edge) {
                    if (!is_active(
                            edge,
                            level,
                            released_anchor,
                            removed) ||
                        is_incumbent_anchor(edge)) {
                        return;
                    }
                    if (scheduled.insert(edge).second) {
                        pending.push(edge);
                    }
                };

            for_each_triangle(
                released_anchor,
                [&](int first, int second) {
                    schedule(first);
                    schedule(second);
                });

            while (!pending.empty()) {
                const int edge = pending.front();
                pending.pop();
                scheduled.erase(edge);
                if (!is_active(
                        edge,
                        level,
                        released_anchor,
                        removed) ||
                    is_incumbent_anchor(edge)) {
                    continue;
                }

                const int support =
                    support_for(
                        edge,
                        level,
                        released_anchor,
                        removed,
                        support_cache);
                if (support >= threshold) {
                    continue;
                }

                removed.insert(edge);
                result.demoted_edges.push_back(edge);
                if (level >
                    graph_.trussness[
                        static_cast<std::size_t>(edge)]) {
                    ++result.demoted_level_units;
                }
                result.new_trussness[
                    static_cast<std::size_t>(edge)] =
                    std::min(
                        result.new_trussness[
                            static_cast<std::size_t>(edge)],
                        level - 1);

                // 仅破坏另两边仍活跃的三角形；缓存即时减一，未缓存支持度稍后重算。
                for_each_triangle(
                    edge,
                    [&](int first, int second) {
                        const bool first_active =
                            is_active(
                                first,
                                level,
                                released_anchor,
                                removed);
                        const bool second_active =
                            is_active(
                                second,
                                level,
                                released_anchor,
                                removed);
                        if (!first_active ||
                            !second_active) {
                            return;
                        }
                        decrement_cached_support(
                            first,
                            support_cache);
                        decrement_cached_support(
                            second,
                            support_cache);
                        schedule(first);
                        schedule(second);
                    });
            }
        }

        result.new_trussness[
            static_cast<std::size_t>(released_anchor)] =
            highest_surviving_level;
        std::sort(
            result.demoted_edges.begin(),
            result.demoted_edges.end());
        result.demoted_edges.erase(
            std::unique(
                result.demoted_edges.begin(),
                result.demoted_edges.end()),
            result.demoted_edges.end());
        return result;
    }

private:
    const Graph& graph_;
    std::vector<int> current_trussness_;
    std::vector<unsigned char> is_anchor_;
    int maximum_level_ = 2;

    bool is_incumbent_anchor(int edge) const {
        return edge >= 0 &&
               edge < graph_.m &&
               is_anchor_[
                   static_cast<std::size_t>(edge)] != 0;
    }

    bool is_active(
        int edge,
        int level,
        int released_anchor,
        const std::unordered_set<int>& removed) const {
        if (edge == released_anchor ||
            removed.find(edge) != removed.end()) {
            return false;
        }
        if (is_incumbent_anchor(edge)) {
            return true;
        }
        return current_trussness_[
                   static_cast<std::size_t>(edge)] >=
               level;
    }

    int edge_level_cap(int edge) const {
        if (is_incumbent_anchor(edge)) {
            return maximum_level_;
        }
        return std::max(
            2,
            current_trussness_[
                static_cast<std::size_t>(edge)]);
    }

    int effective_level_bound(int released_anchor) const {
        int bound = std::max(
            2,
            graph_.trussness[
                static_cast<std::size_t>(
                    released_anchor)]);
        for_each_triangle(
            released_anchor,
            [&](int first, int second) {
                bound = std::max(
                    bound,
                    std::min(
                        edge_level_cap(first),
                        edge_level_cap(second)));
            });
        return bound;
    }

    // 图初始化时已按原公共邻居顺序解析侧边，释放时直接读取边 ID。
    template <typename Function>
    void for_each_triangle(int edge, Function&& function) const {
        for (const auto& sides : graph_.triangle_sides[edge]) {
            function(sides.first, sides.second);
        }
    }

    // 两个调用均持有本层 removed 集合，按同一引用读取，无空集合替代。
    int count_active_support(
        int edge,
        int level,
        int released_anchor,
        const std::unordered_set<int>& removed) const {
        int support = 0;
        for_each_triangle(
            edge,
            [&](int first, int second) {
                if (is_active(
                        first,
                        level,
                        released_anchor,
                        removed) &&
                    is_active(
                        second,
                        level,
                        released_anchor,
                        removed)) {
                    ++support;
                }
            });
        return support;
    }

    // 同层首次访问计算支持度，后续靠三角形删除传播维护缓存。
    int support_for(
        int edge,
        int level,
        int released_anchor,
        const std::unordered_set<int>& removed,
        std::unordered_map<int, int>& cache) const {
        auto found = cache.find(edge);
        if (found != cache.end()) {
            return found->second;
        }
        const int support =
            count_active_support(
                edge,
                level,
                released_anchor,
                removed);
        cache.emplace(edge, support);
        return support;
    }

    // 只更新已缓存普通边的支持度，活跃邻边由调用处统一 schedule。
    void decrement_cached_support(
        int edge,
        std::unordered_map<int, int>& cache) const {
        if (is_incumbent_anchor(edge)) {
            return;
        }
        auto found = cache.find(edge);
        if (found != cache.end()) {
            if (found->second > 0) {
                --found->second;
            }
        }
    }
};

}  
}
