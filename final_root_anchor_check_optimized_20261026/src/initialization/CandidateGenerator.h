#pragma once

// 初始化三类候选：依次定义 core-only 后缀、EH-minus 后缀和全边 singleton 生成器。
// 两类后缀各按 anchor 集合合并 follower；singleton 保留零 follower 项以补足预算。
// 各生成器的筛选和统计独立，调用顺序由 FinalAlgorithmPipeline.h 决定。

// 第一部分：枚举全部 component，生成 core-only 单路径的全部合法后缀。

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <map>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#include "graph/Graph.h"
#include "graph/GraphAlgorithms.h"
#include "initialization/FinalCandidate.h"
#include "initialization/ComponentModel.h"
#include "initialization/RootDeletionPath.h"

namespace atr {

struct DeletionPathSuffixStats {
    std::size_t components_seen = 0;
    std::size_t components_with_core = 0;
    std::size_t components_completed = 0;
    std::size_t core_edges = 0;
    std::size_t certificate_triangles = 0;
    std::size_t states_visited = 0;
    std::size_t transitions_applied = 0;
    std::size_t suffixes_examined = 0;
    std::size_t affected_triangle_incidences = 0;
    std::size_t initial_transition_scores = 0;
    std::size_t incremental_transition_recomputations = 0;
    std::size_t raw_candidates = 0;
    std::size_t unique_candidates = 0;
    long long elapsed_microseconds = 0;
};

struct DeletionPathSuffixResult {
    std::vector<FinalCandidate> candidates;
    DeletionPathSuffixStats stats;
};

// 枚举所有 hull component，运行每个 component 的一条完整 root path，
// 并合并相同 anchor 集合，同时保留 follower 的并集。
inline DeletionPathSuffixResult generate_deletion_path_suffixes(
    Graph& graph,
    int budget,
    bool log_progress = false) {
    const auto start = atr::diagnostic_now();
    DeletionPathSuffixResult result;

    if (budget <= 0 || graph.m == 0) {
        if constexpr (atr::diagnostics_enabled) result.stats.elapsed_microseconds = 0;
        return result;
    }

    // find_component 使用旧版的线程局部标记数组。最终方法会处理返回的
    // 每一个 component；排序只固定处理顺序，不会删除任何 component。
    if (log_progress) {
        std::cout
            << "[progress][path] component_discovery_start"
            << std::endl;
    }
    Marks::init(graph.m + 10);
    cid = 1;
    std::unordered_map<int, component> components =
        find_component(graph);
    const auto component_ids = sorted_component_ids(components);
    if constexpr (atr::diagnostics_enabled) result.stats.components_seen = component_ids.size();
    if (log_progress) {
        std::cout
            << "[progress][path] component_discovery_done"
            << " components=" << component_ids.size()
            << std::endl;
    }

    std::map<std::vector<int>, FinalCandidate> merged;
    std::size_t processed_components = 0;
    auto last_heartbeat = atr::diagnostic_now();
    for (int component_id : component_ids) {
        const auto& current = components.at(component_id);
        const HullComponentModel model =
            build_hull_component_model(
                graph, component_id, current);
        if constexpr (atr::diagnostics_enabled) result.stats.core_edges += model.core_edges.size();
        if constexpr (atr::diagnostics_enabled) result.stats.certificate_triangles += model.triangles.size();
        if constexpr (atr::diagnostics_enabled) result.stats.affected_triangle_incidences +=
            minimum_cascade::detail::
                affected_incidence_count(model);
        if (model.core_edges.empty()) {
            ++processed_components;
            continue;
        }
        if constexpr (atr::diagnostics_enabled) ++result.stats.components_with_core;

        minimum_cascade::Result path =
            final_path_policy::search(
                model,
                budget,
                log_progress,
                "path");
        if constexpr (atr::diagnostics_enabled) result.stats.states_visited +=
            path.stats.states_visited;
        if constexpr (atr::diagnostics_enabled) result.stats.transitions_applied +=
            path.stats.transitions_applied;
        if constexpr (atr::diagnostics_enabled) result.stats.suffixes_examined +=
            path.stats.suffixes_examined;
        if constexpr (atr::diagnostics_enabled) result.stats.initial_transition_scores +=
            path.stats.initial_transition_scores;
        if constexpr (atr::diagnostics_enabled) result.stats.incremental_transition_recomputations +=
            path.stats.incremental_transition_recomputations;
        if constexpr (atr::diagnostics_enabled) result.stats.raw_candidates +=
            path.candidates.size();
        if constexpr (atr::diagnostics_enabled) ++result.stats.components_completed;

        // search 只在完整回放成功后返回，候选已满足非空、预算和集合规范。
        for (FinalCandidate& candidate : path.candidates) {
            merge_candidate_by_anchors(merged, std::move(candidate));
        }

        ++processed_components;
        if (log_progress) {
            const auto now = atr::diagnostic_now();
            const double since_heartbeat =
                std::chrono::duration_cast<
                    std::chrono::duration<double>>(
                    now - last_heartbeat)
                    .count();
            if (since_heartbeat >= 30.0 ||
                processed_components ==
                    component_ids.size()) {
                const double elapsed =
                    std::chrono::duration_cast<
                        std::chrono::duration<double>>(
                        now - start)
                        .count();
                const double percent =
                    component_ids.empty()
                        ? 100.0
                        : 100.0 *
                              static_cast<double>(
                                  processed_components) /
                              static_cast<double>(
                                  component_ids.size());
                std::cout
                    << "[progress][path] components="
                    << processed_components << "/"
                    << component_ids.size()
                    << " percent=" << percent
                    << " states="
                    << result.stats.states_visited
                    << " transitions="
                    << result.stats.transitions_applied
                    << " candidates="
                    << result.stats.raw_candidates
                    << " elapsed_seconds=" << elapsed
                    << std::endl;
                last_heartbeat = now;
            }
        }
    }

    result.candidates.reserve(merged.size());
    for (auto& entry : merged) {
        result.candidates.push_back(std::move(entry.second));
    }
    if constexpr (atr::diagnostics_enabled) result.stats.unique_candidates = result.candidates.size();
    if constexpr (atr::diagnostics_enabled) result.stats.elapsed_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() - start)
            .count();
    if (log_progress) {
        std::cout
            << "[progress][path] done"
            << " components=" << result.stats.components_seen
            << " states=" << result.stats.states_visited
            << " initial_scores="
            << result.stats.initial_transition_scores
            << " incremental_recomputations="
            << result.stats
                   .incremental_transition_recomputations
            << " unique_candidates="
            << result.stats.unique_candidates
            << " elapsed_seconds="
            << result.stats.elapsed_microseconds / 1e6
            << std::endl;
    }
    return result;
}

}  // atr 命名空间

// 第二部分：为每个 E_H ∪ E_H^- 模型回放一条 root 路径，保留全部合法后缀。

#include <iomanip>


namespace atr {

// EH-minus root 路径的运行统计；旧 R123 计数保持为零，便于报告对照。
struct EHMinusDeletionPathSuffixStats {
    std::size_t components_seen = 0;
    std::size_t components_with_lower_edges = 0;
    std::size_t components_completed = 0;
    std::size_t core_edges = 0;
    std::size_t lower_edges = 0;
    std::size_t deletion_edges = 0;
    std::size_t certificate_triangles = 0;
    std::size_t triangles_touching_lower = 0;
    std::size_t states_visited = 0;
    std::size_t transitions_applied = 0;
    std::size_t suffixes_examined = 0;
    std::size_t affected_triangle_incidences = 0;
    std::size_t initial_transition_scores = 0;
    std::size_t incremental_transition_recomputations = 0;
    std::size_t raw_candidates = 0;
    std::size_t raw_candidates_with_lower_anchors = 0;
    std::size_t raw_candidates_with_lower_followers = 0;
    std::size_t unique_candidates = 0;
    long long elapsed_microseconds = 0;
};

struct EHMinusDeletionPathSuffixResult {
    std::vector<FinalCandidate> candidates;
    EHMinusDeletionPathSuffixStats stats;
};

// 遍历全部 hull component，运行 E_H ∪ E_H^- 的完整 path，并输出所有
// budget-feasible suffix candidate；不做任何截断。
inline EHMinusDeletionPathSuffixResult
generate_ehminus_deletion_path_suffixes(
    Graph& graph,
    int budget,
    bool log_progress = false) {
    const auto start = atr::diagnostic_now();
    EHMinusDeletionPathSuffixResult result;

    if (budget <= 0 || graph.m == 0) {
        return result;
    }

    Marks::init(graph.m + 10);
    cid = 1;
    std::unordered_map<int, component> components =
        find_component(graph);
    const auto component_ids = sorted_component_ids(components);
    if constexpr (atr::diagnostics_enabled) result.stats.components_seen = component_ids.size();

    const std::size_t report_interval =
        std::max<std::size_t>(
            1, component_ids.size() / 20);
    if (log_progress) {
        std::cout
            << "[progress][ehminus-path] components_total="
            << component_ids.size()
            << " budget=" << budget
            << " truncation=0\n";
    }

    std::map<std::vector<int>, FinalCandidate> merged;
    for (std::size_t component_index = 0;
         component_index < component_ids.size();
         ++component_index) {
        const int component_id =
            component_ids[component_index];
        const auto& current = components.at(component_id);
        const EHMinusHullComponentModel model =
            build_ehminus_hull_component_model(
                graph, component_id, current);
        if constexpr (atr::diagnostics_enabled) result.stats.core_edges += model.core_edges.size();
        if constexpr (atr::diagnostics_enabled) result.stats.lower_edges += model.lower_edges.size();
        if constexpr (atr::diagnostics_enabled) result.stats.deletion_edges +=
            model.deletion_edges.size();
        if constexpr (atr::diagnostics_enabled) result.stats.certificate_triangles +=
            model.triangles.size();
        if constexpr (atr::diagnostics_enabled) result.stats.triangles_touching_lower +=
            model.triangles_touching_lower;
        if constexpr (atr::diagnostics_enabled) result.stats.affected_triangle_incidences +=
            minimum_cascade::detail::
                affected_incidence_count(model);
        if (!model.lower_edges.empty()) {
            if constexpr (atr::diagnostics_enabled) ++result.stats.components_with_lower_edges;
        }
        if (model.core_edges.empty()) {
            continue;
        }

        minimum_cascade::Result path =
            final_path_policy::search(
                model,
                budget,
                log_progress,
                "ehminus-path");
        if constexpr (atr::diagnostics_enabled) result.stats.states_visited +=
            path.stats.states_visited;
        if constexpr (atr::diagnostics_enabled) result.stats.transitions_applied +=
            path.stats.transitions_applied;
        if constexpr (atr::diagnostics_enabled) result.stats.suffixes_examined +=
            path.stats.suffixes_examined;
        if constexpr (atr::diagnostics_enabled) result.stats.initial_transition_scores +=
            path.stats.initial_transition_scores;
        if constexpr (atr::diagnostics_enabled) result.stats.incremental_transition_recomputations +=
            path.stats.incremental_transition_recomputations;
        if constexpr (atr::diagnostics_enabled) result.stats.raw_candidates +=
            path.candidates.size();
        if constexpr (atr::diagnostics_enabled) ++result.stats.components_completed;

        for (FinalCandidate& raw :
             path.candidates) {
            if constexpr (diagnostics_enabled) {
                const auto lower = [&](int e) { return graph.trussness[e] < model.source_k; };
                if constexpr (atr::diagnostics_enabled) result.stats.raw_candidates_with_lower_anchors += std::any_of(raw.anchors.begin(), raw.anchors.end(), lower);
                if constexpr (atr::diagnostics_enabled) result.stats.raw_candidates_with_lower_followers += std::any_of(raw.followers.begin(), raw.followers.end(), lower);
            }
            // 统计开关不参与候选合并。
            merge_candidate_by_anchors(merged, std::move(raw));
        }

        const std::size_t completed = component_index + 1;
        if (log_progress &&
            (completed == component_ids.size() ||
             completed % report_interval == 0)) {
            const double percent =
                component_ids.empty()
                    ? 100.0
                    : 100.0 *
                        static_cast<double>(completed) /
                        static_cast<double>(
                            component_ids.size());
            const double elapsed =
                std::chrono::duration_cast<
                    std::chrono::duration<double>>(
                    atr::diagnostic_now() - start)
                    .count();
            std::cout
                << std::fixed << std::setprecision(1)
                << "[progress][ehminus-path] components="
                << completed << "/" << component_ids.size()
                << " percent=" << percent
                << " elapsed_seconds=" << elapsed
                << " lower_edges="
                << result.stats.lower_edges
                << " raw_candidates="
                << result.stats.raw_candidates
                << " initial_scores="
                << result.stats.initial_transition_scores
                << " incremental_recomputations="
                << result.stats
                       .incremental_transition_recomputations
                << "\n";
        }
    }

    result.candidates.reserve(merged.size());
    for (auto& entry : merged) {
        result.candidates.push_back(
            std::move(entry.second));
    }
    if constexpr (atr::diagnostics_enabled) result.stats.unique_candidates =
        result.candidates.size();
    if constexpr (atr::diagnostics_enabled) result.stats.elapsed_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() - start)
            .count();
    return result;
}

}  // atr 命名空间

// 第三部分：为每条图边生成 singleton 候选，跨 component 合并其 follower；
// 保留零 follower 候选，使选择阶段可以补足预算。

#include <atomic>
#include <unordered_set>
#include <utility>


namespace atr {

struct SingleAnchorStats {
    std::size_t components_seen = 0;
    std::size_t component_edge_tasks = 0;
    std::size_t tasks_with_followers = 0;
    std::size_t positive_candidates = 0;
    std::size_t zero_follower_fillers = 0;
    std::size_t unique_candidates = 0;
    long long elapsed_microseconds = 0;
};

struct SingleAnchorResult {
    std::vector<FinalCandidate> candidates;
    SingleAnchorStats stats;
};

// 构造完整的 singleton 候选族：图中的每条边都作为 anchor，其 followers
// 是该边在所有 component 局部路径扫描中的并集。
inline SingleAnchorResult generate_single_anchor_candidates(
    Graph& graph,
    int threads,
    bool log_progress = false) {
    const auto start = atr::diagnostic_now();
    SingleAnchorResult result;
    if (threads <= 0) {
        throw std::invalid_argument(
            "single-anchor thread count must be positive");
    }

    if (log_progress) {
        std::cout
            << "[progress][single] component_discovery_start"
            << std::endl;
    }
    Marks::init(graph.m + 10);
    cid = 1;
    std::vector<std::pair<int, int>> hull_pair =
        get_hull_pair(graph);
    std::unordered_map<int, component> components =
        find_component(graph);

    const auto component_ids = sorted_component_ids(components);
    if constexpr (atr::diagnostics_enabled) result.stats.components_seen = component_ids.size();
    if (log_progress) {
        std::cout
            << "[progress][single] component_discovery_done"
            << " components=" << component_ids.size()
            << std::endl;
    }

    struct Task {
        int component_id = -1;
        int edge = -1;
    };
    std::vector<Task> tasks;
    for (int component_id : component_ids) {
        const component& current = components.at(component_id);
        std::vector<int> component_edges;
        component_edges.reserve(current.edge2.size());
        for (int edge : current.edge2) {
            if (edge < 0 || edge >= graph.m ||
                graph.trussness[edge] == 2) {
                continue;
            }
            component_edges.push_back(edge);
        }
        std::sort(
            component_edges.begin(),
            component_edges.end());
        component_edges.erase(
            std::unique(
                component_edges.begin(),
                component_edges.end()),
            component_edges.end());
        for (int edge : component_edges) {
            tasks.push_back({component_id, edge});
        }
    }
    if constexpr (atr::diagnostics_enabled) result.stats.component_edge_tasks = tasks.size();
    if (log_progress) {
        std::cout
            << "[progress][single] tasks_ready"
            << " tasks=" << tasks.size()
            << " threads=" << threads
            << std::endl;
    }

    // 按 edge ID 收集结果。一条图边可能属于多个 hull component，所有分区
    // 都必须纳入它的完整 follower 集合。
    std::vector<std::vector<int>> followers_by_edge(
        static_cast<std::size_t>(graph.m));
    unsigned long long tasks_with_followers = 0;
    const std::size_t worker_count =
        static_cast<std::size_t>(threads);
    std::atomic<std::size_t> tasks_completed{0};
    std::atomic<long long> next_heartbeat_milliseconds{30000};

#pragma omp parallel num_threads(worker_count) \
    reduction(+:tasks_with_followers)
    {
        Marks::init(graph.m + 10);
#pragma omp for schedule(dynamic)
        for (std::size_t task_index = 0;
             task_index < tasks.size();
             ++task_index) {
            const Task& task = tasks[task_index];
            // tasks 的 component_id 在上方由同一容器产生，期间不增删分量。
            int mutable_edge = task.edge;
            std::unordered_map<int, std::vector<int>> partitions =
                Get_Followers_With_Triangle_Path_para(
                    graph,
                    mutable_edge,
                    hull_pair,
                    components.at(task.component_id));
            std::vector<int> task_followers;
            for (auto& partition : partitions) {
                task_followers.insert(
                    task_followers.end(),
                    partition.second.begin(),
                    partition.second.end());
            }
            sort_unique(task_followers);
            task_followers.erase(
                std::remove(
                    task_followers.begin(),
                    task_followers.end(),
                    task.edge),
                task_followers.end());
            if (!task_followers.empty()) {
                if constexpr (atr::diagnostics_enabled) ++tasks_with_followers;
#pragma omp critical(final_single_followers_merge)
                {
                    std::vector<int>& destination =
                        followers_by_edge[
                            static_cast<std::size_t>(
                                task.edge)];
                    destination.insert(
                        destination.end(),
                        task_followers.begin(),
                        task_followers.end());
                }
            }

            if constexpr (diagnostics_enabled) {
            const std::size_t completed =
                tasks_completed.fetch_add(
                    1, std::memory_order_relaxed) +
                1;
            if (log_progress && completed % 128 == 0) {
                const long long elapsed_milliseconds =
                    std::chrono::duration_cast<
                        std::chrono::milliseconds>(
                        atr::diagnostic_now() -
                        start)
                        .count();
                long long expected =
                    next_heartbeat_milliseconds.load(
                        std::memory_order_relaxed);
                if (elapsed_milliseconds >= expected &&
                    next_heartbeat_milliseconds
                        .compare_exchange_strong(
                            expected,
                            elapsed_milliseconds + 30000,
                            std::memory_order_relaxed)) {
#pragma omp critical(final_single_progress)
                    {
                        std::cout
                            << "[progress][single] tasks="
                            << completed << "/"
                            << tasks.size()
                            << " percent="
                            << (100.0 * static_cast<double>(completed) /
                                static_cast<double>(tasks.size()))
                            << " elapsed_seconds="
                            << elapsed_milliseconds / 1000.0
                            << std::endl;
                    }
                }
            }
            }
        }
    }
    if constexpr (atr::diagnostics_enabled) result.stats.tasks_with_followers =
        static_cast<std::size_t>(tasks_with_followers);
    for (std::vector<int>& followers : followers_by_edge) {
        sort_unique(followers);
    }

    // 每条图边都是合法的 singleton source。这里有意保留空 follower 集合，
    // 使 dynamic selector 能填满精确 budget，而不引入第三种候选族。
    for (int edge = 0; edge < graph.m; ++edge) {
        FinalCandidate candidate;
        candidate.anchors = {edge};
        candidate.followers =
            std::move(
                followers_by_edge[
                    static_cast<std::size_t>(edge)]);
        // followers 已跨分量排序去重，且每项任务先排除了本 anchor。
        if (candidate.followers.empty()) {
            if constexpr (atr::diagnostics_enabled) ++result.stats.zero_follower_fillers;
        } else {
            if constexpr (atr::diagnostics_enabled) ++result.stats.positive_candidates;
        }
        result.candidates.push_back(std::move(candidate));
    }
    if constexpr (atr::diagnostics_enabled) result.stats.unique_candidates = result.candidates.size();
    if constexpr (atr::diagnostics_enabled) result.stats.elapsed_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() - start)
            .count();
    if (log_progress) {
        std::cout
            << "[progress][single] done"
            << " tasks=" << tasks.size()
            << " positive_candidates="
            << result.stats.positive_candidates
            << " zero_follower_fillers="
            << result.stats.zero_follower_fillers
            << " elapsed_seconds="
            << result.stats.elapsed_microseconds / 1e6
            << std::endl;
    }
    return result;
}

}  // atr 命名空间
