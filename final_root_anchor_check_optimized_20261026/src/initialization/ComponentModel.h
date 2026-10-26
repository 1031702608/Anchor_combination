#pragma once

// 初始化局部模型：前半部构造 core-only，后半部构造含 lower 边的 EH-minus 模型。
// 各自保留三角形纳入条件、删除变量和固定支持语义，供同一 root 路径接口使用。

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "graph/Graph.h"

namespace atr {

struct CertificateTriangle {
    std::vector<int> core_positions;
    std::vector<int> required_helpers;
};

struct HullComponentModel {
    int component_id = -1;
    int source_k = 0;
    int target_k = 0;
    std::vector<int> core_edges;
    // root 路径实际删除的边集合。
    // core-only model 中它与 core_edges 完全相同。
    std::vector<int> deletion_edges;
    std::vector<CertificateTriangle> triangles;
    // 每个位置的关联三角形 ID 不重复，保证删除时每个支持只扣一次。
    std::vector<std::vector<int>> incident_triangles;
};

namespace hull_component_detail {

struct TriangleKey {
    std::array<int, 3> edges{{-1, -1, -1}};

    // 三条边的 ID 已排序后，用这个操作比较两个三角形键。
    bool operator==(const TriangleKey& other) const {
        return edges == other.edges;
    }
};

struct TriangleKeyHash {
    // 对规范化后的三元边 ID 计算哈希，用于 component 内去重。
    std::size_t operator()(
        const TriangleKey& key) const noexcept {
        std::size_t seed = 1469598103934665603ULL;
        for (int edge : key.edges) {
            seed ^= static_cast<std::uint64_t>(
                static_cast<std::uint32_t>(edge));
            seed *= 1099511628211ULL;
        }
        return seed;
    }
};

// 提取构成 component core 的、trussness 等于 k 的唯一边 ID。
inline std::vector<int> component_core_edges(
    const component& current) {
    std::vector<int> core_edges;
    core_edges.reserve(current.edge3.size());
    for (const auto& endpoints : current.edge3) {
        const auto found = current.edge.find(endpoints);
        if (found != current.edge.end()) {
            core_edges.push_back(found->second);
        }
    }
    std::sort(core_edges.begin(), core_edges.end());
    core_edges.erase(
        std::unique(core_edges.begin(), core_edges.end()),
        core_edges.end());
    return core_edges;
}

}  // hull_component_detail 命名空间

// 构造 deletion path 使用的固定证书模型。trussness >= target_k 的边作为
// 隐式固定支持，只有 core 位置是可变的路径变量。
inline HullComponentModel build_hull_component_model(
    const Graph& graph,
    int component_id,
    const component& current) {
    HullComponentModel model;
    model.component_id = component_id;
    model.source_k = current.k;
    model.target_k = current.k + 1;
    model.core_edges =
        hull_component_detail::component_core_edges(current);
    model.deletion_edges = model.core_edges;
    model.incident_triangles.resize(model.core_edges.size());

    std::unordered_map<int, int> core_position;
    core_position.reserve(model.core_edges.size() * 2 + 1);
    for (std::size_t position = 0;
         position < model.core_edges.size();
         ++position) {
        core_position.emplace(
            model.core_edges[position],
            static_cast<int>(position));
    }

    std::unordered_set<
        hull_component_detail::TriangleKey,
        hull_component_detail::TriangleKeyHash> seen;
    seen.reserve(model.core_edges.size() * 2 + 1);

    for (int center : model.core_edges) {
        const int first_vertex = graph.edge2[center].first;
        const int second_vertex = graph.edge2[center].second;
        const auto common = graph.common_neighbor.find(
            {first_vertex, second_vertex});
        if (common == graph.common_neighbor.end()) {
            continue;
        }
        for (int third_vertex : common->second) {
            const auto first_side = current.edge.find(
                {first_vertex, third_vertex});
            const auto second_side = current.edge.find(
                {second_vertex, third_vertex});
            if (first_side == current.edge.end() ||
                second_side == current.edge.end()) {
                continue;
            }

            hull_component_detail::TriangleKey key;
            key.edges = {{
                center,
                first_side->second,
                second_side->second}};
            std::sort(key.edges.begin(), key.edges.end());
            if (!seen.insert(key).second) {
                continue;
            }

            CertificateTriangle triangle;
            bool usable = true;
            for (int edge : key.edges) {
                const auto core = core_position.find(edge);
                if (core != core_position.end()) {
                    triangle.core_positions.push_back(
                        core->second);
                } else if (
                    edge < 0 || edge >= graph.m ||
                    graph.trussness[edge] < model.target_k) {
                    usable = false;
                    break;
                }
            }
            if (!usable ||
                triangle.core_positions.empty()) {
                continue;
            }
            std::sort(
                triangle.core_positions.begin(),
                triangle.core_positions.end());
            triangle.core_positions.erase(
                std::unique(
                    triangle.core_positions.begin(),
                    triangle.core_positions.end()),
                triangle.core_positions.end());

            const int triangle_id =
                static_cast<int>(model.triangles.size());
            model.triangles.push_back(std::move(triangle));
            for (int position :
                 model.triangles.back().core_positions) {
                model.incident_triangles[
                    static_cast<std::size_t>(position)]
                    .push_back(triangle_id);
            }
        }
    }

    return model;
}

}  // atr 命名空间

// EH-minus edges are paid boundary anchors only. The path variables and
// root support remain the original EH; augmented triangles are used only
// while evaluating each suffix. Helpers never become followers.
#include <iterator>


namespace atr {

// 同时记录 core edge 和 E_H^- lower edge 的 component 证书模型。
struct EHMinusHullComponentModel {
    int component_id = -1;
    int source_k = 0;
    int target_k = 0;

    std::vector<int> core_edges;
    std::vector<int> lower_edges;
    std::vector<int> deletion_edges;
    std::vector<unsigned char> is_lower_position;

    std::vector<CertificateTriangle> triangles;
    // 每个位置的关联三角形 ID 不重复，保证删除时每个支持只扣一次。
    std::vector<std::vector<int>> incident_triangles;
    std::size_t triangles_touching_lower = 0;
};

namespace ehminus_component_detail {

// 从当前 component 中提取 trussness 小于 source k 的 lower edge。
inline std::vector<int> component_lower_edges(
    const Graph& graph,
    const component& current) {
    std::vector<int> lower;
    lower.reserve(current.edge2.size());
    for (int edge : current.edge2) {
        if (edge >= 0 && edge < graph.m &&
            graph.trussness[edge] < current.k) {
            lower.push_back(edge);
        }
    }
    std::sort(lower.begin(), lower.end());
    lower.erase(
        std::unique(lower.begin(), lower.end()),
        lower.end());
    return lower;
}

}  // ehminus_component_detail 命名空间

// 构造 E_H 与 E_H^- 的完整 deletion path 证书模型。
inline EHMinusHullComponentModel build_ehminus_hull_component_model(
    const Graph& graph,
    int component_id,
    const component& current) {
    EHMinusHullComponentModel model;
    model.component_id = component_id;
    model.source_k = current.k;
    model.target_k = current.k + 1;
    model.core_edges =
        hull_component_detail::component_core_edges(current);
    model.lower_edges =
        ehminus_component_detail::component_lower_edges(
            graph, current);

    model.deletion_edges = model.core_edges;
    model.incident_triangles.resize(
        model.deletion_edges.size());

    model.is_lower_position.assign(
        model.deletion_edges.size(), 0);

    std::unordered_map<int, int> deletion_position;
    deletion_position.reserve(
        model.deletion_edges.size() * 2 + 1);
    for (std::size_t position = 0;
         position < model.deletion_edges.size();
         ++position) {
        const int edge = model.deletion_edges[position];
        deletion_position.emplace(
            edge, static_cast<int>(position));
        if (graph.trussness[edge] < model.source_k) {
            model.is_lower_position[position] = 1;
        }
    }

    std::unordered_set<
        hull_component_detail::TriangleKey,
        hull_component_detail::TriangleKeyHash> seen;
    seen.reserve(model.deletion_edges.size() * 2 + 1);

    // Only original EH edges occur in the path and triangle projections.
    for (int center : model.deletion_edges) {
        const int first_vertex = graph.edge2[center].first;
        const int second_vertex = graph.edge2[center].second;
        const auto common = graph.common_neighbor.find(
            {first_vertex, second_vertex});
        if (common == graph.common_neighbor.end()) {
            continue;
        }
        for (int third_vertex : common->second) {
            const auto first_side = current.edge.find(
                {first_vertex, third_vertex});
            const auto second_side = current.edge.find(
                {second_vertex, third_vertex});
            if (first_side == current.edge.end() ||
                second_side == current.edge.end()) {
                continue;
            }

            hull_component_detail::TriangleKey key;
            key.edges = {{
                center,
                first_side->second,
                second_side->second}};
            std::sort(key.edges.begin(), key.edges.end());
            if (!seen.insert(key).second) {
                continue;
            }

            CertificateTriangle triangle;
            bool usable = true;
            bool touches_lower = false;
            for (int edge : key.edges) {
                const auto variable =
                    deletion_position.find(edge);
                if (variable != deletion_position.end()) {
                    triangle.core_positions.push_back(
                        variable->second);
                    if (model.is_lower_position[
                            static_cast<std::size_t>(
                                variable->second)] != 0) {
                        touches_lower = true;
                    }
                } else if (std::binary_search(model.lower_edges.begin(),model.lower_edges.end(),edge)) {
                    triangle.required_helpers.push_back(edge);
                    touches_lower = true;
                } else if (
                    edge < 0 || edge >= graph.m ||
                    graph.trussness[edge] < model.target_k) {
                    // An unrepresented same-layer edge is not free support.
                    usable = false;
                    break;
                }
            }
            if (!usable ||
                triangle.core_positions.empty()) {
                continue;
            }
            std::sort(
                triangle.core_positions.begin(),
                triangle.core_positions.end());
            triangle.core_positions.erase(
                std::unique(
                    triangle.core_positions.begin(),
                    triangle.core_positions.end()),
                triangle.core_positions.end());

            const int triangle_id =
                static_cast<int>(model.triangles.size());
            model.triangles.push_back(std::move(triangle));
            if (touches_lower) {
                ++model.triangles_touching_lower;
            }
            for (int position :
                 model.triangles.back().core_positions) {
                model.incident_triangles[
                    static_cast<std::size_t>(position)]
                    .push_back(triangle_id);
            }
        }
    }

    return model;
}

}  // atr 命名空间
