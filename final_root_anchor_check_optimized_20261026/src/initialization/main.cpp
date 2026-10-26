
// 初始化入口：读取图与预算，运行候选生成和密度选择，并写出初始 gain 与锚边报告。
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "initialization/FinalAlgorithmPipeline.h"
#include "graph/Graph.h"

namespace {

// 通过原始 Graph 初始化流程加载数据集，同时计算 support 和 trussness。
Graph load_graph(const std::string& path) {
    std::vector<char> mutable_path(path.begin(), path.end());
    mutable_path.push_back('\0');
    Graph graph;
    graph.Init_Graph(mutable_path.data());
    return graph;
}

// 当调用者提供父目录时，创建报告文件所需的父目录。
void ensure_parent(const std::string& path) {
    const std::filesystem::path output(path);
    if (output.has_parent_path()) {
        std::filesystem::create_directories(output.parent_path());
    }
}

// 将一个报告字段和空格分隔的 edge ID 向量写入文件。
void write_vector(
    std::ofstream& output,
    const std::string& key,
    const std::vector<int>& values) {
    output << key;
    for (int value : values) {
        output << " " << value;
    }
    output << "\n";
}

}  // 匿名命名空间

// 解析命令行参数，运行完整 final pipeline，并写出实验汇总使用的可复现
// 机器可读报告。
int main(int argc, char** argv) {
    if (argc != 5) {
        std::cerr
            << "Usage: " << argv[0]
            << " <dataset_path> <budget> <threads> <report_file>\n";
        return 2;
    }
    try {
        const std::string dataset_path = argv[1];
        const int requested_budget = std::stoi(argv[2]);
        const int threads = std::stoi(argv[3]);
        const std::string report_path = argv[4];
        if (requested_budget < 0 || threads <= 0) {
            throw std::invalid_argument(
                "budget must be nonnegative and threads positive");
        }

        const auto process_start =
            std::chrono::steady_clock::now();
        if constexpr (atr::diagnostics_enabled) std::cout
            << "[progress][load] start dataset="
            << dataset_path << std::endl;
        const auto graph_load_start =
            std::chrono::steady_clock::now();
        Graph graph = load_graph(dataset_path);
        const long long graph_load_microseconds =
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() -
                graph_load_start)
                .count();
        if constexpr (atr::diagnostics_enabled) std::cout
            << "[progress][load] done vertices="
            << graph.vertex_number
            << " edges=" << graph.m
            << " max_trussness=" << graph.maxTrussness
            << std::endl;
        const int budget =
            std::min(requested_budget, graph.m);
        atr::FinalAlgorithmOptions options;
        options.budget = budget;
        options.threads = threads;
        options.log_progress = atr::diagnostics_enabled;
        const atr::FinalAlgorithmResult result =
            atr::run_final_algorithm(graph, options);
        const long long pre_report_microseconds =
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() -
                process_start)
                .count();

        ensure_parent(report_path);
        std::ofstream report(report_path);
        if (!report) {
            throw std::runtime_error(
                "cannot open report file: " + report_path);
        }
        report << std::fixed << std::setprecision(6);
        // 每个字段单独一行，保持原字段顺序、数值类型和流格式。
        const auto field = [&](const char* key, const auto& value) {
            report << key << " " << value << "\n";
        };
        report << "# E_H^- aware final anchor-combination algorithm\n"
               << atr::final_path_policy::algorithm_version;
        field("dataset_path", dataset_path);
        field("vertices", graph.vertex_number);
        field("edges", graph.m);
        field("max_trussness", graph.maxTrussness);
        field("max_support", graph.maxsup);
        field("budget", budget);
        field("diagnostics", atr::diagnostics_enabled ? 1 : 0);
        field("threads", threads);
        report << atr::final_path_policy::path_policy
               << atr::final_path_policy::cascade_rules
               << atr::final_path_policy::extra_report
               << "phase_b 0\n"
               << "exchange 0\n"
               << "recenter 0\n"
               << "candidate_truncation 0\n"
               << "candidate_sources core_hull_path_suffix,EHminus_hull_path_suffix,single_anchor\n"
               << "selection_policy dynamic_density\n"
               << "density_numerator remaining_uncovered_followers\n"
               << "density_denominator newly_required_anchor_edges\n";
#if ATR_DIAGNOSTICS
        field("path_candidates", result.path_candidates);
        field("ehminus_path_candidates", result.ehminus_path_candidates);
        field("path_candidates_total", result.path_candidates_total);
        field("single_candidates", result.single_candidates);
        field("merged_candidates", result.merged_candidates);
        field("duplicate_anchor_sets_merged", result.duplicate_anchor_sets_merged);
        field("path_components_seen", result.path_stats.components_seen);
        field("path_components_completed", result.path_stats.components_completed);
        field("path_core_edges", result.path_stats.core_edges);
        field("path_certificate_triangles", result.path_stats.certificate_triangles);
        field("path_states_visited", result.path_stats.states_visited);
        field("path_transitions_applied", result.path_stats.transitions_applied);
        field("path_suffixes_examined", result.path_stats.suffixes_examined);
        field("path_affected_triangle_incidences", result.path_stats.affected_triangle_incidences);
        field("path_initial_transition_scores", result.path_stats.initial_transition_scores);
        field("path_incremental_transition_recomputations", result.path_stats.incremental_transition_recomputations);
        report << atr::final_path_policy::path_execution;
        field("path_raw_candidates", result.path_stats.raw_candidates);
        field("path_unique_candidates", result.path_stats.unique_candidates);
        field("ehminus_path_components_seen", result.ehminus_path_stats.components_seen);
        field("ehminus_path_components_with_lower_edges", result.ehminus_path_stats.components_with_lower_edges);
        field("ehminus_path_components_completed", result.ehminus_path_stats.components_completed);
        field("ehminus_path_core_edges", result.ehminus_path_stats.core_edges);
        field("ehminus_path_lower_edges", result.ehminus_path_stats.lower_edges);
        field("ehminus_path_deletion_edges", result.ehminus_path_stats.deletion_edges);
        field("ehminus_path_certificate_triangles", result.ehminus_path_stats.certificate_triangles);
        field("ehminus_path_triangles_touching_lower", result.ehminus_path_stats.triangles_touching_lower);
        field("ehminus_path_states_visited", result.ehminus_path_stats.states_visited);
        field("ehminus_path_transitions_applied", result.ehminus_path_stats.transitions_applied);
        field("ehminus_path_suffixes_examined", result.ehminus_path_stats.suffixes_examined);
        field("ehminus_path_affected_triangle_incidences", result.ehminus_path_stats.affected_triangle_incidences);
        field("ehminus_path_initial_transition_scores", result.ehminus_path_stats.initial_transition_scores);
        field("ehminus_path_incremental_transition_recomputations", result.ehminus_path_stats.incremental_transition_recomputations);
        report << atr::final_path_policy::ehminus_path_execution;
        field("ehminus_path_raw_candidates", result.ehminus_path_stats.raw_candidates);
        field("ehminus_path_raw_candidates_with_lower_anchors", result.ehminus_path_stats.raw_candidates_with_lower_anchors);
        field("ehminus_path_raw_candidates_with_lower_followers", result.ehminus_path_stats.raw_candidates_with_lower_followers);
        field("ehminus_path_unique_candidates", result.ehminus_path_stats.unique_candidates);
        field("single_components_seen", result.single_stats.components_seen);
        field("single_component_edge_tasks", result.single_stats.component_edge_tasks);
        field("single_tasks_with_followers", result.single_stats.tasks_with_followers);
        field("single_positive_candidates", result.single_stats.positive_candidates);
        field("single_zero_follower_fillers", result.single_stats.zero_follower_fillers);
        field("selector_rounds", result.selector_stats.rounds);
        field("selector_candidates_considered", result.selector_stats.candidates_considered);
        field("selector_positive_rounds", result.selector_stats.positive_rounds);
        field("selector_zero_density_rounds", result.selector_stats.zero_density_rounds);
        field("graph_load_seconds", graph_load_microseconds / 1e6);
        field("core_path_seconds", result.core_path_microseconds / 1e6);
        field("ehminus_path_seconds", result.ehminus_path_microseconds / 1e6);
        field("single_generation_seconds", result.single_generation_microseconds / 1e6);
        field("candidate_merge_seconds", result.candidate_merge_microseconds / 1e6);
        field("candidate_generation_seconds", result.candidate_generation_microseconds / 1e6);
        field("selection_seconds", result.selection_microseconds / 1e6);
        field("first_exact_evaluation_seconds", result.first_exact_evaluation_microseconds / 1e6);
        field("verification_evaluation_seconds", result.verification_evaluation_microseconds / 1e6);
        field("pipeline_total_seconds", result.total_microseconds / 1e6);
        field("pre_report_seconds", pre_report_microseconds / 1e6);
#endif

        field("total_seconds", pre_report_microseconds / 1e6);
        field("exact_gain", result.evaluation.total_gain);
#if ATR_DIAGNOSTICS
        field("verification_exact_gain", result.verification_evaluation.total_gain);
        field("exact_gain_verified", (result.exact_evaluators_agree ? 1 : 0));
#endif

        if constexpr (!atr::diagnostics_enabled) field("exact_gain_verified", "skipped");
        field("promoted_edges", result.evaluation.promoted_edges);
        field("max_edge_gain", result.evaluation.max_edge_gain);
#if ATR_DIAGNOSTICS
        field("root_single_models", atr::final_path_policy::work.models);
        field("root_single_paths", atr::final_path_policy::work.paths);
        field("root_single_frontier_groups", atr::final_path_policy::work.frontier_groups);
        field("root_single_positions", atr::final_path_policy::work.positions);
#endif

        write_vector(report, "anchors", result.anchors);

        std::cout << "[final-ehminus] gain=" << result.evaluation.total_gain
                  << " anchors=" << result.anchors.size()
                  << " total_seconds=" << pre_report_microseconds / 1e6
                  << " diagnostics=" << atr::diagnostics_enabled
                  << " report=" << report_path << "\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "[final-ehminus] failed: " << error.what() << "\n";
        return 1;
    }
}
