#include "GAS/GAS.h"
#include "GAS/Followers.h"
#include "GAS/GasReuseIndex.h"
#include "GAS/LocalHull.h"

namespace gas {

namespace {
struct Candidate {
    int edge;
    int bound;
};

std::vector<Candidate> upper_bounds(const std::unordered_map<int, TreeNode> &tree,
                                    const std::vector<GasTreeLabels> &labels,
                                    const std::vector<Followers> &followers,
                                    const GasReuseIndex &reuse, const std::vector<bool> &computed) {
    std::vector<Candidate> order;
    order.reserve(labels.size());
    for (int e = 0; e < static_cast<int>(labels.size()); ++e) {
        int sum = 0;
        for (int id : labels[e]) {
            if (computed[e] && reuse.contains(e, id)) {
                const auto it = followers[e].find(id);
                if (it != followers[e].end())
                    sum += static_cast<int>(it->second.size());
            } else {
                sum += static_cast<int>(tree.at(id).edges.size());
            }
        }
        order.push_back({e, sum});
    }
    std::sort(order.begin(), order.end(), [](const Candidate &a, const Candidate &b) {
        return a.bound != b.bound ? a.bound > b.bound : a.edge > b.edge;
    });
    return order;
}
} // namespace

std::vector<int> select(Graph &graph, int budget) {
    GasGraph G(graph);
    GasFollowerScratch scratch(G.m);
    GasLocalHull local_hull;
    std::unordered_map<int, std::vector<int>> linked;
    std::vector<int> chosen, owner;
    std::vector<bool> anchored(G.m, false), computed(G.m, false);
    std::vector<Followers> followers(G.m);
    std::vector<int> count(G.m, 0);
    auto hull = get_hull_pair(graph);
    std::unordered_map<int, TreeNode> tree;
    tree_update(G, G.edge2, -1, &tree);
    owner = owners_of_edges(tree, G);
    std::vector<GasTreeLabels> labels(G.m);
    for (int i = 0; i < G.m; ++i)
        labels[i] = gas_edge_labels(i, owner, G);
    GasReuseIndex reuse(labels);

    while (static_cast<int>(chosen.size()) < budget) {
        int best = 0, selected = -1;
        Marks::init(G.m + 10);
        const auto order = upper_bounds(tree, labels, followers, reuse, computed);
        for (const auto &candidate : order) {
            const int e = candidate.edge;
            if (anchored[e])
                continue;
            if (!computed[e]) {
                if (candidate.bound < best)
                    break;
                std::vector<int> links;
                auto blocks =
                    indexed_route_followers(G, e, owner, hull, reuse.for_edge(e), scratch, links);
                if (!links.empty())
                    linked[e] = std::move(links);
                else
                    linked.erase(e);
                for (auto &[id, block] : blocks) {
                    auto &old = followers[e][id];
                    count[e] += static_cast<int>(block.size()) - static_cast<int>(old.size());
                    old = std::move(block);
                }
                computed[e] = true;
            }
            if (count[e] > best) {
                best = count[e];
                selected = e;
            }
        }
        // GAS stops when no candidate has a positive follower count.
        if (selected < 0)
            break;
        chosen.push_back(selected);
        anchored[selected] = true;
        if (static_cast<int>(chosen.size()) == budget)
            break;

        const auto &promoted = followers[selected];
        follower_reuse_update(selected, &G, &tree, &labels, &owner, promoted, reuse);
        for (auto it = linked.begin(); it != linked.end();) {
            const int e = it->first;
            const auto &nodes = it->second;
            if (std::any_of(nodes.begin(), nodes.end(),
                            [&](int id) { return !reuse.contains(e, id); })) {
                computed[e] = false;
                it = linked.erase(it);
            } else
                ++it;
        }
        local_hull.update(G, selected, promoted, hull);

        // Keep only blocks that survived the tree update and still belong to this edge.
        for (int e = 0; e < G.m; ++e) {
            auto &blocks = followers[e];
            for (auto it = blocks.begin(); it != blocks.end();) {
                if (!tree.count(it->first) || !reuse.contains(e, it->first)) {
                    count[e] -= static_cast<int>(it->second.size());
                    it = blocks.erase(it);
                } else
                    ++it;
            }
            if (!computed[e]) {
                reuse.disable(e);
                blocks.clear();
                count[e] = 0;
            }
            for (int id : labels[e]) {
                if (!reuse.contains(e, id)) {
                    blocks.erase(id);
                    computed[e] = false;
                }
            }
        }
    }
    return chosen;
}
} // namespace gas
