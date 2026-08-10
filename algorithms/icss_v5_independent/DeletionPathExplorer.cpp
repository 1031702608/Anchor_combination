#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "Component.h"
#include "Graph.h"
#include "algorithms.h"
#include "CanonicalSuffixActionSelector.h"
#include "TrussGainEvaluator.h"

namespace {

using atr::CanonicalCertifiedAction;
using atr::ExactTrussSimulator;
using atr::GainEvaluation;
using atr::canonical_detail::ActionArchive;
using atr::canonical_detail::CertificateModel;

struct EvaluatedCandidate {
    CanonicalCertifiedAction action;
    GainEvaluation evaluation;
    int first_order = -1;

    double exact_density() const {
        return action.anchors.empty()
            ? 0.0
            : static_cast<double>(evaluation.total_gain) /
                  static_cast<double>(action.anchors.size());
    }
};

struct DiscoveredAction {
    CanonicalCertifiedAction representative;
    int first_order = -1;
};

Graph load_graph(const std::string& dataset_path) {
    std::vector<char> mutable_path(
        dataset_path.begin(), dataset_path.end());
    mutable_path.push_back('\0');
    Graph graph;
    graph.Init_Graph(mutable_path.data());
    return graph;
}

long long elapsed_microseconds(
    const std::chrono::steady_clock::time_point& start) {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::steady_clock::now() - start)
        .count();
}

bool exact_density_better(
    const EvaluatedCandidate& lhs,
    const EvaluatedCandidate& rhs) {
    const long double left =
        static_cast<long double>(lhs.evaluation.total_gain) *
        static_cast<long double>(rhs.action.anchors.size());
    const long double right =
        static_cast<long double>(rhs.evaluation.total_gain) *
        static_cast<long double>(lhs.action.anchors.size());
    if (left != right) return left > right;
    if (lhs.evaluation.total_gain != rhs.evaluation.total_gain) {
        return lhs.evaluation.total_gain >
               rhs.evaluation.total_gain;
    }
    if (lhs.action.anchors.size() !=
        rhs.action.anchors.size()) {
        return lhs.action.anchors.size() <
               rhs.action.anchors.size();
    }
    return lhs.action.anchors < rhs.action.anchors;
}

bool exact_total_better(
    const EvaluatedCandidate& lhs,
    const EvaluatedCandidate& rhs) {
    if (lhs.evaluation.total_gain != rhs.evaluation.total_gain) {
        return lhs.evaluation.total_gain >
               rhs.evaluation.total_gain;
    }
    return exact_density_better(lhs, rhs);
}

bool same_cost_better(
    const EvaluatedCandidate& lhs,
    const EvaluatedCandidate& rhs) {
    if (lhs.evaluation.total_gain != rhs.evaluation.total_gain) {
        return lhs.evaluation.total_gain >
               rhs.evaluation.total_gain;
    }
    if (lhs.action.certified_gain_lower_bound !=
        rhs.action.certified_gain_lower_bound) {
        return lhs.action.certified_gain_lower_bound >
               rhs.action.certified_gain_lower_bound;
    }
    return lhs.action.anchors < rhs.action.anchors;
}

void update_best_density(
    std::optional<EvaluatedCandidate>* best,
    const EvaluatedCandidate& candidate) {
    if (!best->has_value() ||
        exact_density_better(candidate, best->value())) {
        *best = candidate;
    }
}

void update_best_total(
    std::optional<EvaluatedCandidate>* best,
    const EvaluatedCandidate& candidate) {
    if (!best->has_value() ||
        exact_total_better(candidate, best->value())) {
        *best = candidate;
    }
}

void update_best_cost(
    std::map<int, EvaluatedCandidate>* best_by_cost,
    const EvaluatedCandidate& candidate) {
    const int cost =
        static_cast<int>(candidate.action.anchors.size());
    auto found = best_by_cost->find(cost);
    if (found == best_by_cost->end() ||
        same_cost_better(candidate, found->second)) {
        (*best_by_cost)[cost] = candidate;
    }
}

GainEvaluation evaluate_cached(
    const CanonicalCertifiedAction& action,
    const ExactTrussSimulator& simulator,
    std::map<std::vector<int>, GainEvaluation>* cache) {
    auto found = cache->find(action.anchors);
    if (found != cache->end()) return found->second;
    GainEvaluation evaluation =
        simulator.evaluate(action.anchors);
    cache->emplace(action.anchors, evaluation);
    return evaluation;
}

std::vector<CanonicalCertifiedAction> enumerate_one_order(
    const CertificateModel& model,
    int order_id,
    int budget,
    bool* valid,
    std::size_t* suffixes_examined,
    std::size_t* raw_certificates) {
    const std::vector<int> order =
        atr::canonical_detail::peeling_order(
            model, order_id);
    if (order.size() != model.core_edges.size()) {
        *valid = false;
        *suffixes_examined = 0;
        *raw_certificates = 0;
        return {};
    }

    *valid = true;
    atr::CanonicalSuffixStats stats;
    const std::size_t archive_capacity =
        std::max<std::size_t>(
            1, model.core_edges.size() + 1);
    ActionArchive archive(archive_capacity);
    atr::canonical_detail::enumerate_reverse_suffixes(
        model, order, order_id, budget,
        64, archive, stats);
    *suffixes_examined = stats.suffixes_examined;
    *raw_certificates = stats.raw_certificates;
    return archive.finish();
}

void write_candidate(
    std::ostream& output,
    const std::string& label,
    const std::optional<EvaluatedCandidate>& candidate) {
    output << label;
    if (!candidate.has_value()) {
        output << " none\n";
        return;
    }
    const EvaluatedCandidate& item = candidate.value();
    output << " first_order=" << item.first_order
           << " source_k=" << item.action.source_trussness
           << " anchor_count=" << item.action.anchors.size()
           << " target_size=" << item.action.target_size
           << " certified_lb="
           << item.action.certified_gain_lower_bound
           << " exact_gain=" << item.evaluation.total_gain
           << " promoted_edges="
           << item.evaluation.promoted_edges
           << " max_edge_gain="
           << item.evaluation.max_edge_gain
           << " exact_density=" << std::fixed
           << std::setprecision(6)
           << item.exact_density()
           << " anchors";
    for (int edge : item.action.anchors) {
        output << " " << edge;
    }
    output << "\n";
}

void print_usage(const char* program) {
    std::cerr
        << "Usage: " << program
        << " <dataset_path> <budget> <order_count>"
           " <report_file> <component_id> [component_id ...]\n";
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 6) {
        print_usage(argv[0]);
        return 2;
    }

    try {
        const std::string dataset_path = argv[1];
        const int budget = std::stoi(argv[2]);
        const int order_count = std::stoi(argv[3]);
        const std::filesystem::path report_path = argv[4];
        if (budget <= 0 || order_count <= 0) {
            throw std::invalid_argument(
                "budget and order_count must be positive");
        }

        std::vector<int> requested_components;
        for (int index = 5; index < argc; ++index) {
            requested_components.push_back(
                std::stoi(argv[index]));
        }
        std::sort(
            requested_components.begin(),
            requested_components.end());
        requested_components.erase(
            std::unique(
                requested_components.begin(),
                requested_components.end()),
            requested_components.end());

        const auto total_start =
            std::chrono::steady_clock::now();
        Graph original = load_graph(dataset_path);
        Graph discovery = original;
        Marks::init(discovery.m + 10);
        cid = 1;
        const auto components = find_component(discovery);
        const ExactTrussSimulator simulator(original);

        if (report_path.has_parent_path()) {
            std::filesystem::create_directories(
                report_path.parent_path());
        }
        std::ofstream report(report_path);
        if (!report) {
            throw std::runtime_error(
                "cannot open report file: " +
                report_path.string());
        }

        report
            << "# ICSS V5 Deletion Path Explorer\n"
            << "dataset_path " << dataset_path << "\n"
            << "vertices " << original.vertex_number << "\n"
            << "edges " << original.m << "\n"
            << "budget " << budget << "\n"
            << "order_count " << order_count << "\n"
            << "requested_components "
            << requested_components.size() << "\n";

        std::map<std::vector<int>, GainEvaluation>
            exact_cache;
        std::size_t analyzed_components = 0;

        for (int component_id : requested_components) {
            const auto component_found =
                components.find(component_id);
            if (component_found == components.end()) {
                report << "\nCOMPONENT_MISSING id="
                       << component_id << "\n";
                continue;
            }

            const CertificateModel model =
                atr::canonical_detail::build_certificate_model(
                    discovery, component_id,
                    component_found->second);
            report
                << "\nCOMPONENT id=" << component_id
                << " source_k=" << model.source_k
                << " target_k=" << model.target_k
                << " core_edges=" << model.core_edges.size()
                << " usable_triangles="
                << model.triangles.size() << "\n";
            if (model.core_edges.empty()) {
                report << "COMPONENT_EMPTY\n";
                continue;
            }
            ++analyzed_components;

            std::map<
                std::vector<int>,
                DiscoveredAction> cumulative_actions;
            std::optional<EvaluatedCandidate>
                cumulative_best_density;
            std::optional<EvaluatedCandidate>
                cumulative_best_total;
            std::map<int, EvaluatedCandidate>
                cumulative_best_by_cost;

            std::optional<EvaluatedCandidate>
                first_three_best_density;
            std::optional<EvaluatedCandidate>
                first_three_best_total;
            std::map<int, EvaluatedCandidate>
                first_three_best_by_cost;
            std::size_t first_three_unique = 0;

            std::optional<EvaluatedCandidate>
                best_new_path_density;
            std::optional<EvaluatedCandidate>
                first_density_improvement;
            int first_density_improving_order = -1;

            int valid_orders = 0;
            std::size_t total_raw_certificates = 0;
            for (int order_id = 0;
                 order_id < order_count; ++order_id) {
                const auto order_start =
                    std::chrono::steady_clock::now();
                bool valid = false;
                std::size_t suffixes_examined = 0;
                std::size_t raw_certificates = 0;
                std::vector<CanonicalCertifiedAction> actions =
                    enumerate_one_order(
                        model, order_id, budget, &valid,
                        &suffixes_examined,
                        &raw_certificates);
                total_raw_certificates += raw_certificates;
                if (valid) ++valid_orders;

                std::optional<EvaluatedCandidate>
                    path_best_density;
                std::optional<EvaluatedCandidate>
                    path_best_total;
                std::size_t new_unique = 0;

                for (const auto& action : actions) {
                    EvaluatedCandidate evaluated;
                    evaluated.action = action;
                    evaluated.evaluation =
                        evaluate_cached(
                            action, simulator, &exact_cache);
                    evaluated.first_order = order_id;
                    update_best_density(
                        &path_best_density, evaluated);
                    update_best_total(
                        &path_best_total, evaluated);

                    auto insertion =
                        cumulative_actions.emplace(
                            action.anchors,
                            DiscoveredAction{
                                action, order_id});
                    if (insertion.second) {
                        ++new_unique;
                        update_best_density(
                            &cumulative_best_density,
                            evaluated);
                        update_best_total(
                            &cumulative_best_total,
                            evaluated);
                        update_best_cost(
                            &cumulative_best_by_cost,
                            evaluated);
                        if (order_id >= 3) {
                            update_best_density(
                                &best_new_path_density,
                                evaluated);
                        }
                    } else if (
                        atr::canonical_detail::density_better(
                            action,
                            insertion.first->second
                                .representative)) {
                        insertion.first->second
                            .representative = action;
                    }
                }

                report
                    << "PATH order=" << order_id
                    << " valid=" << (valid ? 1 : 0)
                    << " suffixes=" << suffixes_examined
                    << " raw_certificates="
                    << raw_certificates
                    << " unique_actions="
                    << actions.size()
                    << " new_cumulative_actions="
                    << new_unique
                    << " cumulative_actions="
                    << cumulative_actions.size()
                    << " elapsed_seconds=" << std::fixed
                    << std::setprecision(6)
                    << elapsed_microseconds(order_start) /
                           1e6
                    << "\n";
                write_candidate(
                    report, "PATH_BEST_DENSITY",
                    path_best_density);
                write_candidate(
                    report, "PATH_BEST_TOTAL",
                    path_best_total);
                write_candidate(
                    report, "CUMULATIVE_BEST_DENSITY",
                    cumulative_best_density);

                if (order_id == 2 ||
                    (order_count < 3 &&
                     order_id == order_count - 1)) {
                    first_three_best_density =
                        cumulative_best_density;
                    first_three_best_total =
                        cumulative_best_total;
                    first_three_best_by_cost =
                        cumulative_best_by_cost;
                    first_three_unique =
                        cumulative_actions.size();
                } else if (
                    order_id >= 3 &&
                    first_density_improving_order < 0 &&
                    first_three_best_density.has_value() &&
                    cumulative_best_density.has_value() &&
                    exact_density_better(
                        cumulative_best_density.value(),
                        first_three_best_density.value())) {
                    first_density_improving_order =
                        order_id;
                    first_density_improvement =
                        cumulative_best_density;
                }
            }

            report
                << "COMPONENT_SUMMARY id=" << component_id
                << " valid_orders=" << valid_orders
                << " total_raw_certificates="
                << total_raw_certificates
                << " first_three_unique_actions="
                << first_three_unique
                << " all_unique_actions="
                << cumulative_actions.size()
                << " new_unique_after_first_three="
                << (cumulative_actions.size() >=
                            first_three_unique
                        ? cumulative_actions.size() -
                              first_three_unique
                        : 0)
                << " first_density_improving_order="
                << first_density_improving_order
                << "\n";
            write_candidate(
                report, "FIRST_THREE_BEST_DENSITY",
                first_three_best_density);
            write_candidate(
                report, "ALL_PATHS_BEST_DENSITY",
                cumulative_best_density);
            write_candidate(
                report, "FIRST_THREE_BEST_TOTAL",
                first_three_best_total);
            write_candidate(
                report, "ALL_PATHS_BEST_TOTAL",
                cumulative_best_total);
            write_candidate(
                report, "BEST_NEW_PATH_DENSITY",
                best_new_path_density);
            write_candidate(
                report, "FIRST_DENSITY_IMPROVEMENT",
                first_density_improvement);

            int best_improvement_cost = -1;
            long long best_improvement = 0;
            std::optional<EvaluatedCandidate>
                best_improvement_baseline;
            std::optional<EvaluatedCandidate>
                best_improvement_all;
            for (const auto& baseline :
                 first_three_best_by_cost) {
                const auto all =
                    cumulative_best_by_cost.find(
                        baseline.first);
                if (all ==
                    cumulative_best_by_cost.end()) {
                    continue;
                }
                const long long improvement =
                    all->second.evaluation.total_gain -
                    baseline.second.evaluation.total_gain;
                if (improvement > best_improvement) {
                    best_improvement = improvement;
                    best_improvement_cost =
                        baseline.first;
                    best_improvement_baseline =
                        baseline.second;
                    best_improvement_all =
                        all->second;
                }
            }
            report
                << "BEST_SAME_COST_IMPROVEMENT"
                << " cost=" << best_improvement_cost
                << " exact_gain_delta="
                << best_improvement << "\n";
            write_candidate(
                report,
                "SAME_COST_FIRST_THREE",
                best_improvement_baseline);
            write_candidate(
                report,
                "SAME_COST_ALL_PATHS",
                best_improvement_all);
        }

        report
            << "\nRUN_SUMMARY analyzed_components="
            << analyzed_components
            << " exact_unique_anchor_sets="
            << exact_cache.size()
            << " elapsed_seconds=" << std::fixed
            << std::setprecision(6)
            << elapsed_microseconds(total_start) / 1e6
            << "\n";
        report.close();

        std::cout
            << "[deletion-path-explorer]"
            << " components=" << analyzed_components
            << " exact_unique_anchor_sets="
            << exact_cache.size()
            << " elapsed_seconds=" << std::fixed
            << std::setprecision(6)
            << elapsed_microseconds(total_start) / 1e6
            << " report=" << report_path.string()
            << "\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr
            << "[deletion-path-explorer] failed: "
            << error.what() << "\n";
        return 1;
    }
}
