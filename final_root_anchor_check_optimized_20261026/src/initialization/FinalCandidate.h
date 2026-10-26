#pragma once

// 初始化候选只保存选择器实际读取的 anchors/followers。
// 生成器保证两组边有序、唯一且互斥；合并相同 anchor 集合只需做 follower 并集。

#include <algorithm>
#include <cstddef>
#include <map>
#include <utility>
#include <stdexcept>
#include <vector>

namespace atr {

struct FinalCandidate {
    std::vector<int> anchors;
    std::vector<int> followers;
};

// 所有调用都传入已存在的候选容器；引用明确表达必须就地修改。
// 将边 ID 排序去重，使后续集合操作可以使用标准的有序区间算法。
inline void sort_unique(std::vector<int>& values) {
    std::sort(values.begin(), values.end());
    values.erase(
        std::unique(values.begin(), values.end()),
        values.end());
}

// 合并两个已经规范化的 follower 列表，并保持结果有序。
inline void merge_followers(
    std::vector<int>& destination,
    const std::vector<int>& source) {
    std::vector<int> merged;
    merged.reserve(destination.size() + source.size());
    std::set_union(
        destination.begin(),
        destination.end(),
        source.begin(),
        source.end(),
        std::back_inserter(merged));
    destination = std::move(merged);
}

// 按 anchor 集合合并已规范化的候选，不再携带未被消费的来源元数据。
// 返回 true 表示合并了重复项，调用方据此统计；各阶段的候选筛选仍由调用方决定。
inline bool merge_candidate_by_anchors(
    std::map<std::vector<int>, FinalCandidate>& merged, FinalCandidate&& candidate) {
    // try_emplace 只在新键时移动候选；重复键继续合并，map 的遍历顺序不变。
    auto [found, inserted] = merged.try_emplace(candidate.anchors, std::move(candidate));
    if (!inserted) merge_followers(found->second.followers, candidate.followers);
    return !inserted;
}

}  // atr 命名空间
