#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "Graph.h"
#include "algorithms.h"
#include "IndependentAnchorPipeline.h"

namespace {

Graph load_graph(const std::string& dataset_path) {
    std::vector<char> mutable_path(
        dataset_path.begin(), dataset_path.end());
    mutable_path.push_back('\0');
    Graph graph;
    graph.Init_Graph(mutable_path.data());
    return graph;
}

void ensure_parent_directory(const std::string& path) {
    const std::filesystem::path output(path);
    if (output.has_parent_path()) {
        std::filesystem::create_directories(
            output.parent_path());
    }
}

bool configure_profile(
    const std::string& profile,
    atr::IndependentAnchorOptions* options) {
    if (options == nullptr) {
        return false;
    }
    options->ablation_profile = profile;
    if (profile == "full") {
        return true;
    }
    if (profile == "full-with-local") {
        options->enable_local_actions = true;
        return true;
    }
    if (profile == "full-with-initial-refinement") {
        options->enable_initial_refinement = true;
        return true;
    }
    if (profile == "full-with-elite-lookahead") {
        options->enable_elite_lookahead = true;
        return true;
    }
    if (profile == "full-residual") {
        options->enable_residual_regeneration = true;
        return true;
    }
    if (profile == "construct-only") {
        options->enable_initial_refinement = false;
        options->enable_global_recenter = false;
        return true;
    }
    if (profile == "singleton-static" ||
        profile == "singleton-refine" ||
        profile == "singleton") {
        options->enable_canonical_actions = false;
        options->enable_local_actions = false;
        if (profile == "singleton-static") {
            options->enable_initial_refinement = false;
            options->enable_global_recenter = false;
        } else if (profile == "singleton-refine") {
            options->enable_initial_refinement = true;
            options->enable_global_recenter = false;
        }
        return true;
    }
    if (profile == "singleton-canonical") {
        options->enable_local_actions = false;
        return true;
    }
    if (profile == "singleton-local") {
        options->enable_canonical_actions = false;
        options->enable_local_actions = true;
        return true;
    }
    if (profile == "full-no-canonical") {
        options->enable_canonical_actions = false;
        return true;
    }
    if (profile == "full-no-local") {
        options->enable_local_actions = false;
        return true;
    }
    if (profile == "full-no-initial-singleton") {
        options->enable_initial_singleton_probe = false;
        return true;
    }
    if (profile == "full-no-independent-greedy") {
        options->enable_independent_greedy_fill = false;
        return true;
    }
    if (profile == "full-with-independent-greedy") {
        options->enable_independent_greedy_fill = true;
        return true;
    }
    if (profile == "full-structural") {
        options->enable_initial_singleton_probe = false;
        options->enable_global_recenter = false;
        return true;
    }
    if (profile == "full-no-refinement") {
        options->enable_initial_refinement = false;
        return true;
    }
    if (profile == "full-no-recenter") {
        options->enable_global_recenter = false;
        return true;
    }
    if (profile == "full-no-elite-lookahead") {
        options->enable_elite_lookahead = false;
        return true;
    }
    return false;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 6 || argc > 8) {
        std::cerr
            << "Usage: " << argv[0]
            << " <dataset_path> <budget> <threads>"
               " <discovery_threads> <report_file>"
               " [profile] [total_selection_seconds]\n";
        return 2;
    }

    try {
        const std::string dataset_path = argv[1];
        atr::IndependentAnchorOptions options;
        options.budget = std::stoi(argv[2]);
        options.threads = std::stoi(argv[3]);
        options.discovery_threads = std::stoi(argv[4]);
        const std::string report_path = argv[5];
        const std::string profile =
            argc >= 7 ? argv[6] : "full";
        if (!configure_profile(profile, &options)) {
            throw std::invalid_argument(
                "unknown ablation profile: " + profile);
        }
        if (argc == 8) {
            const double total_seconds = std::stod(argv[7]);
            if (total_seconds < 0.0) {
                throw std::invalid_argument(
                    "total selection seconds must be nonnegative");
            }
            options.total_selection_budget_microseconds_override =
                static_cast<long long>(total_seconds * 1e6);
        }
        if (options.budget < 0 ||
            options.threads <= 0 ||
            options.discovery_threads <= 0) {
            throw std::invalid_argument(
                "budget must be nonnegative and thread counts positive");
        }

        Graph graph = load_graph(dataset_path);
        options.budget = std::min(options.budget, graph.m);
        const atr::IndependentAnchorResult result =
            atr::IndependentAnchorPipeline(options).run(graph);

        ensure_parent_directory(report_path);
        std::ofstream report(report_path);
        if (!report) {
            throw std::runtime_error(
                "cannot open report file: " + report_path);
        }
        report << "# Dataset\n"
               << "dataset_path " << dataset_path << "\n"
               << "vertices " << graph.vertex_number << "\n"
               << "edges " << graph.m << "\n"
               << "max_trussness " << graph.maxTrussness << "\n"
               << "max_support " << graph.maxsup << "\n";
        atr::write_independent_anchor_report(
            report, options, result);

        std::cout
            << "[icss] gain="
            << result.refined.evaluation.total_gain
            << " construction_gain="
            << result.construction.evaluation.total_gain
            << " anchors=" << result.refined.anchors.size()
            << " selection_seconds="
            << result.total_selection_microseconds / 1e6
            << " profile=" << profile
            << " report=" << report_path << "\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "[icss] failed: " << error.what() << "\n";
        return 1;
    }
}
