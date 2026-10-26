#pragma once

// 初始化总流程：两类 root 后缀 + 全边 singleton → 按 anchor 集合合并 →
// 动态密度选择 → 精确 gain；分析构建再用独立实现核验。

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>

#include "initialization/CandidateGenerator.h"
#include "initialization/DynamicDensitySelector.h"
#include "initialization/FinalCandidate.h"
#include "graph/TrussGainEvaluator.h"

namespace atr {

struct FinalAlgorithmOptions {
    int budget = 100;
    int threads = 8;
    bool log_progress = diagnostics_enabled;
};

struct FinalAlgorithmResult {
    std::vector<int> anchors;
    GainEvaluation evaluation;
    GainEvaluation verification_evaluation;
    bool exact_evaluators_agree = false;

    // core path 和 EH-minus path 分开统计，便于结果审计。
    std::size_t path_candidates = 0;
    std::size_t ehminus_path_candidates = 0;
    std::size_t path_candidates_total = 0;
    std::size_t single_candidates = 0;
    std::size_t merged_candidates = 0;
    std::size_t duplicate_anchor_sets_merged = 0;

    DeletionPathSuffixStats path_stats;
    EHMinusDeletionPathSuffixStats ehminus_path_stats;
    SingleAnchorStats single_stats;
    DynamicDensityStats selector_stats;
    long long core_path_microseconds = 0;
    long long ehminus_path_microseconds = 0;
    long long single_generation_microseconds = 0;
    long long candidate_merge_microseconds = 0;
    long long candidate_generation_microseconds = 0;
    long long selection_microseconds = 0;
    long long first_exact_evaluation_microseconds = 0;
    long long verification_evaluation_microseconds = 0;
    long long total_microseconds = 0;
};

// 运行统一后的 final pipeline：core deletion path、EH-minus deletion path
// 和完整 single-anchor candidate 合并后，再执行 dynamic density selection。
// 当前构建由 RootDeletionPath.h 的 final_path_policy 为两类模型各选一条 root 删除路径，并保留其合法后缀。
inline FinalAlgorithmResult run_final_algorithm(
    Graph& graph,
    const FinalAlgorithmOptions& options) {
    if (options.budget < 0 || options.threads <= 0) {
        throw std::invalid_argument(
            "budget must be nonnegative and threads positive");
    }

    const auto total_start = atr::diagnostic_now();
    FinalAlgorithmResult result;
    const int budget = std::min(options.budget, graph.m);

    const auto generation_start =
        atr::diagnostic_now();

    const auto core_path_start =
        atr::diagnostic_now();
    if (options.log_progress) {
        std::cout
            << "[progress][pipeline] stage=core_path_start"
            << " budget=" << budget
            << " truncation=0"
            << std::endl;
    }
    DeletionPathSuffixResult path =
            generate_deletion_path_suffixes(
            graph, budget, options.log_progress);
    result.core_path_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() -
            core_path_start)
            .count();
    if (options.log_progress) {
        std::cout
            << "[progress][pipeline] stage=core_path_done"
            << " candidates=" << path.candidates.size()
            << " components_completed="
            << path.stats.components_completed << "/"
            << path.stats.components_seen
            << std::endl;
        std::cout
            << "[progress][pipeline] stage=ehminus_path_start"
            << " budget=" << budget
            << " truncation=0"
            << std::endl;
    }
    const auto ehminus_path_start =
        atr::diagnostic_now();
    EHMinusDeletionPathSuffixResult ehminus_path =
        generate_ehminus_deletion_path_suffixes(
            graph, budget, options.log_progress);
    result.ehminus_path_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() -
            ehminus_path_start)
            .count();
    if (options.log_progress) {
        std::cout
            << "[progress][pipeline] stage=ehminus_path_done"
            << " candidates=" << ehminus_path.candidates.size()
            << " lower_anchor_candidates="
            << ehminus_path.stats
                   .raw_candidates_with_lower_anchors
            << " components_completed="
            << ehminus_path.stats.components_completed << "/"
            << ehminus_path.stats.components_seen
            << std::endl;
        std::cout
            << "[progress][pipeline] stage=single_generation_start"
            << std::endl;
    }
    const auto single_generation_start =
        atr::diagnostic_now();
    SingleAnchorResult single =
        generate_single_anchor_candidates(
            graph,
            options.threads,
            options.log_progress);
    result.single_generation_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() -
            single_generation_start)
            .count();
    if (options.log_progress) {
        std::cout
            << "[progress][pipeline] stage=single_done"
            << " candidates=" << single.candidates.size()
            << " tasks_with_followers="
            << single.stats.tasks_with_followers
            << std::endl;
    }

    result.path_stats = path.stats;
    result.ehminus_path_stats = ehminus_path.stats;
    result.single_stats = single.stats;
    result.path_candidates = path.candidates.size();
    result.ehminus_path_candidates =
        ehminus_path.candidates.size();
    result.path_candidates_total =
        result.path_candidates +
        result.ehminus_path_candidates;
    result.single_candidates = single.candidates.size();

    const auto candidate_merge_start =
        atr::diagnostic_now();
    std::map<std::vector<int>, FinalCandidate> unique_candidates;

    // 三个生成器均输出规范化候选；按原先的 core、EH-minus、single 顺序合并。
    for (auto* source : {&path.candidates, &ehminus_path.candidates, &single.candidates}) {
        for (FinalCandidate& candidate : *source) {
            result.duplicate_anchor_sets_merged +=
                merge_candidate_by_anchors(unique_candidates, std::move(candidate));
        }
    }

    std::vector<FinalCandidate> candidates;
    candidates.reserve(unique_candidates.size());
    for (auto& entry : unique_candidates) {
        candidates.push_back(std::move(entry.second));
    }
    result.merged_candidates = candidates.size();
    result.candidate_merge_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() -
            candidate_merge_start)
            .count();
    result.candidate_generation_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() - generation_start)
            .count();
    if (options.log_progress) {
        std::cout
            << "[progress][pipeline] stage=candidate_merge_done"
            << " core_candidates=" << result.path_candidates
            << " ehminus_candidates="
            << result.ehminus_path_candidates
            << " single_candidates=" << result.single_candidates
            << " merged_candidates=" << result.merged_candidates
            << " elapsed_seconds="
            << result.candidate_generation_microseconds / 1e6
            << std::endl;
    }

    const auto selection_start =
        atr::diagnostic_now();
    DynamicDensityResult selected =
        select_by_dynamic_density(
            candidates,
            budget,
            graph.m,
            options.log_progress);
    result.anchors = std::move(selected.anchors);
    result.selector_stats = selected.stats;
    result.selection_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() - selection_start)
            .count();

    // single-anchor candidate 保证可以填满 budget；保留断言以避免
    // 结果无声地变短。
    if (static_cast<int>(result.anchors.size()) != budget) {
        throw std::logic_error(
            "dynamic density selector did not fill the requested budget");
    }
    // selector 按 edge ID 从小到大各输出至多一次，因此已保证有序且唯一。

    if (options.log_progress) {
        std::cout
            << "[progress][evaluation] stage=first_exact_start"
            << " anchors=" << result.anchors.size()
            << std::endl;
    }
    // 首次精确评分保留；后面的独立重复分解只在分析构建中执行。
    ExactTrussSimulator simulator(graph);
    const auto first_exact_evaluation_start =
        atr::diagnostic_now();
    result.evaluation = simulator.evaluate(result.anchors);
    result.first_exact_evaluation_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() -
            first_exact_evaluation_start)
            .count();
    if (options.log_progress) {
        std::cout
            << "[progress][evaluation] stage=first_exact_done"
            << " gain=" << result.evaluation.total_gain
            << std::endl;
        std::cout
            << "[progress][evaluation] stage=verification_start"
            << std::endl;
    }
#if ATR_DIAGNOSTICS
    const auto verification_evaluation_start =
        atr::diagnostic_now();
    result.verification_evaluation =
        evaluate_exact(graph, result.anchors);
    result.verification_evaluation_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() -
            verification_evaluation_start)
            .count();
    result.exact_evaluators_agree =
        result.evaluation.total_gain ==
            result.verification_evaluation.total_gain &&
        result.evaluation.promoted_edges ==
            result.verification_evaluation.promoted_edges &&
        result.evaluation.max_edge_gain ==
            result.verification_evaluation.max_edge_gain;
    if (!result.exact_evaluators_agree) {
        throw std::logic_error(
            "independent exact truss evaluators disagree");
    }
    if (options.log_progress) {
        std::cout
            << "[progress][evaluation] stage=verification_done"
            << " gain="
            << result.verification_evaluation.total_gain
            << " agree=1"
            << std::endl;
    }
#endif

    result.total_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(
            atr::diagnostic_now() - total_start)
            .count();
    return result;
}

}  // atr 命名空间
