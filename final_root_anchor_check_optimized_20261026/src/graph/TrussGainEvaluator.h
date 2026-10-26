#pragma once

// 两套独立精确评分：ExactTrussSimulator 使用扁平数组，evaluate_exact 调用 Graph::computetruss。
// 二者仅共用输入规范化；独立计算非 anchor 边的 trussness 增量，供结果交叉核验。

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <queue>
#include <stdexcept>
#include <utility>
#include <vector>

#include "graph/Graph.h"

namespace atr {

// 一个 anchor 集合的准确评估结果。
//
// total_gain：
//   Sum_{e in E \ anchors} (t_anchors(e) - t(e))，对应 Hongbo_Truss.pdf
//   中的定义 4。
// promoted_edges：
//   trussness 有正增量的非 anchor 边数量。
// trussness_after：
//   可选的逐边 anchored trussness，按原始 edge ID 索引。
struct GainEvaluation {
    long long total_gain = 0;
    int promoted_edges = 0;
    int max_edge_gain = 0;
    long long elapsed_microseconds = 0;
    std::vector<int> trussness_after;
};

// 两个评分器共用输入排序、去重和范围检查；各自独立执行 peeling 与 gain 计算。
inline std::vector<int> normalize_anchor_set(const Graph& graph,
                                             std::vector<int> anchors) {
    std::sort(anchors.begin(), anchors.end());
    anchors.erase(std::unique(anchors.begin(), anchors.end()), anchors.end());
    for (int eid : anchors) {
        if (eid < 0 || eid >= graph.m) {
            throw std::out_of_range("anchor edge id is outside the graph");
        }
    }
    return anchors;
}

// 可复用、只读的 ATR 准确模拟器，用于重复的组合测试。
//
// 直接读取图初始化时建立的三角形侧边 ID，不再维护重复的关联表。
// 关联顺序与原公共邻居顺序一致，避免重复端点查找。
// 每次评估只拥有扁平的 support/alive/bin 数组，因此独立调用是线程安全的。
class ExactTrussSimulator {
public:
    explicit ExactTrussSimulator(const Graph& graph) : graph_(graph) {}

    // 运行 anchored truss peeling，返回非 anchor 边的准确 trussness gain。
    // 只有明确请求时才保存逐边 trussness。
    GainEvaluation evaluate(
        const std::vector<int>& raw_anchors,
        bool keep_trussness = false) const {
        const std::vector<int> anchors =
            normalize_anchor_set(graph_, raw_anchors);
        std::vector<char> anchored(graph_.m, 0);
        for (int edge : anchors) anchored[edge] = 1;

        const auto start = std::chrono::steady_clock::now();
        std::vector<int> support = graph_.sup;
        std::vector<int> trussness_after(graph_.m, 0);
        std::vector<char> removed(graph_.m, 0);

        // bins[s] 保存当前 support 变为 s 的非 anchor 边。旧条目没有影响，
        // 会通过 removed/support 检查过滤掉。
        std::vector<std::vector<int>> bins(graph_.maxsup + 1);
        for (int edge = 0; edge < graph_.m; ++edge) {
            if (!anchored[edge]) {
                bins[support[edge]].push_back(edge);
            }
        }

        for (int level = 0; level <= graph_.maxsup; ++level) {
            for (std::size_t position = 0;
                 position < bins[level].size(); ++position) {
                const int edge = bins[level][position];
                if (removed[edge] || anchored[edge] ||
                    support[edge] > level) {
                    continue;
                }
                trussness_after[edge] = level + 2;
                removed[edge] = 1;

                for (const auto& sides : graph_.triangle_sides[edge]) {
                    const int first = sides.first;
                    const int second = sides.second;
                    if (removed[first] || removed[second]) continue;
                    if (support[first] > level) {
                        --support[first];
                        if (!anchored[first]) {
                            bins[support[first]].push_back(first);
                        }
                    }
                    if (support[second] > level) {
                        --support[second];
                        if (!anchored[second]) {
                            bins[support[second]].push_back(second);
                        }
                    }
                }
            }
        }
        const auto finish = std::chrono::steady_clock::now();

        GainEvaluation result;
        result.elapsed_microseconds =
            std::chrono::duration_cast<std::chrono::microseconds>(
                finish - start).count();
        for (int edge = 0; edge < graph_.m; ++edge) {
            if (anchored[edge]) continue;
            const int delta =
                trussness_after[edge] - graph_.trussness[edge];
            if (delta > 0) {
                result.total_gain += delta;
                ++result.promoted_edges;
                result.max_edge_gain =
                    std::max(result.max_edge_gain, delta);
            }
        }
        if (keep_trussness) {
            result.trussness_after = std::move(trussness_after);
        }
        return result;
    }

private:
    const Graph& graph_;


};

// 使用原始 Graph::computetruss() 而不是 ExactTrussSimulator 的独立准确评估器。
inline GainEvaluation evaluate_exact(Graph& graph,
                                     const std::vector<int>& raw_anchors,
                                     bool keep_trussness = false) {
    const std::vector<int> anchors = normalize_anchor_set(graph, raw_anchors);

    const auto start = std::chrono::steady_clock::now();
    std::vector<int> after = graph.computetruss(anchors);
    const auto finish = std::chrono::steady_clock::now();

    GainEvaluation result;
    result.elapsed_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(finish - start).count();
    // anchors 与边 ID 均递增，双指针跳过锚边，省去每条边一次哈希查找。
    std::size_t next_anchor = 0;
    for (int eid = 0; eid < graph.m; ++eid) {
        if (next_anchor < anchors.size() && anchors[next_anchor] == eid) {
            ++next_anchor;
            continue;
        }
        const int delta = after[eid] - graph.trussness[eid];
        if (delta > 0) {
            result.total_gain += delta;
            ++result.promoted_edges;
            result.max_edge_gain = std::max(result.max_edge_gain, delta);
        }
    }
    if (keep_trussness) {
        result.trussness_after = std::move(after);
    }
    return result;
}

}  // atr 命名空间
