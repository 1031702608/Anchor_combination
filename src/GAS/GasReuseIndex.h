#pragma once
#include "GAS/GasTree.h"
#include <queue>

namespace gas {
using std::pair;
using std::queue;
using std::remove;
using std::size_t;
using std::vector;

using GasTreeLabels = std::vector<int>;
// A cached follower set can be reused if its component has not expired
// and was among this candidate's component labels in the previous round.
class GasReuseIndex {
    const std::vector<GasTreeLabels> &labels;
    std::unordered_map<int, std::vector<int>> previous;
    std::vector<bool> disabled;
    bool initialized = false;

  public:
    std::unordered_set<int> expired;
    explicit GasReuseIndex(const std::vector<GasTreeLabels> &lists)
        : labels(lists), disabled(lists.size(), true) {}
    void begin() {
        initialized = true;
        expired.clear();
        previous.clear();
        std::fill(disabled.begin(), disabled.end(), false);
    }
    void remember(int edge, std::vector<int> &old) { previous.emplace(edge, std::move(old)); }
    void disable(int edge) { disabled[edge] = true; }
    bool contains(int edge, int node) const {
        if (!initialized || disabled[edge] || expired.count(node))
            return false;
        const auto it = previous.find(edge);
        const auto &nodes = it == previous.end() ? labels[edge] : it->second;
        return std::find(nodes.begin(), nodes.end(), node) != nodes.end();
    }
    struct View {
        const GasReuseIndex &index;
        int edge;
        bool count(int node) const { return index.contains(edge, node); }
    };
    View for_edge(int edge) const { return {*this, edge}; }
};

inline vector<int> owners_of_edges(std::unordered_map<int, TreeNode> &Tree, GasGraph &G) {
    vector<int> res(G.m + 1);
    for (const auto &pair : Tree) {
        for (size_t j = 0; j < pair.second.E.size(); j++) {
            res[pair.second.E[j]] = pair.first;
        }
    }
    return res;
}
static GasTreeLabels gas_edge_labels(int edge, const std::vector<int> &owner,
                                     const GasGraph &graph) {
    GasTreeLabels labels;
    const int level = graph.trussness[edge];
    if (level == anchored_level)
        return labels;
    auto append = [&](std::vector<int> &list, int neighbor) {
        const int id = owner[neighbor];
        if (std::find(list.begin(), list.end(), id) == list.end())
            list.push_back(id);
    };
    for (const auto &t : graph.triangles(edge)) {
        const int a = t.first_edge, b = t.second_edge;
        const int ka = graph.trussness[a], kb = graph.trussness[b];
        if (ka >= level && kb >= level) {
            if (ka != anchored_level)
                append(labels, a);
            if (kb != anchored_level)
                append(labels, b);
        }
    }
    return labels;
}
static void gas_refresh_labels(GasGraph &graph, std::vector<int> &owners,
                               std::vector<int> new_owners, int anchor,
                               const std::unordered_map<int, std::vector<int>> &followers,
                               std::vector<GasTreeLabels> &labels, GasReuseIndex &reuse) {
    std::vector<bool> dirty(graph.m, false);
    std::vector<int> work;
    auto mark = [&](int edge) {
        if (!dirty[edge]) {
            dirty[edge] = true;
            work.push_back(edge);
        }
    };
    std::vector<bool> expanded(graph.m, false);
    auto changed = [&](int edge) {
        if (expanded[edge])
            return;
        expanded[edge] = true;
        mark(edge);
        for (const auto &t : graph.triangles(edge)) {
            mark(t.first_edge);
            mark(t.second_edge);
        }
    };
    changed(anchor);
    for (const auto &group : followers)
        for (int edge : group.second)
            changed(edge);
    for (int edge = 0; edge < graph.m; ++edge)
        if (owners[edge] != new_owners[edge])
            changed(edge);
    owners.swap(new_owners);
    for (int edge : work) {
        auto next = gas_edge_labels(edge, owners, graph);
        if (next != labels[edge]) {
            reuse.remember(edge, labels[edge]);
            labels[edge] = std::move(next);
        }
    }
}

// Rebuild the affected subtree and invalidate followers that depend on it.
using Followers = std::unordered_map<int, std::vector<int>>;
inline void promote(GasGraph &graph, int anchor, const Followers &followers) {
    graph.trussness[anchor] = anchored_level;
    for (const auto &group : followers)
        for (int e : group.second)
            ++graph.trussness[e];
}
inline void follower_reuse_update(int anchor_edge, GasGraph *G,
                                  std::unordered_map<int, TreeNode> *TCT,
                                  vector<GasTreeLabels> *labels, vector<int> *containing_e,
                                  const std::unordered_map<int, vector<int>> &followers,
                                  GasReuseIndex &reuse) {
    reuse.begin();
    auto &expired_nodes = reuse.expired;
    vector<int> E_ex;
    bool a = false;
    for (size_t i = 0; i < (*labels)[anchor_edge].size(); i++) {
        if ((*labels)[anchor_edge][i] == (*containing_e)[anchor_edge]) {
            a = true;
        }
        const TreeNode &node = TCT->at((*labels)[anchor_edge][i]);
        E_ex.insert(E_ex.end(), node.E.begin(), node.E.end());
        if (expired_nodes.find(node.id) == expired_nodes.end()) {
            expired_nodes.insert(node.id);
        }
    }
    if (a == false) {
        const TreeNode &node = TCT->at((*containing_e)[anchor_edge]);
        E_ex.insert(E_ex.end(), node.E.begin(), node.E.end());
        expired_nodes.insert(node.id);
    }
    promote(*G, anchor_edge, followers);
    vector<pair<int, int>> edges;
    int rootid = TCT->at((*containing_e)[anchor_edge]).P;
    if (rootid != -1) {
        TCT->at(rootid).C.erase(remove(TCT->at(rootid).C.begin(), TCT->at(rootid).C.end(),
                                       (*containing_e)[anchor_edge]),
                                TCT->at(rootid).C.end());
    }
    queue<int> Q;
    Q.push((*containing_e)[anchor_edge]);
    while (Q.size() != 0) {
        int id = Q.front();
        Q.pop();
        const TreeNode &node = TCT->at(id);
        edges.insert(edges.end(), node.edges.begin(), node.edges.end());
        for (size_t i = 0; i < node.C.size(); i++) {
            Q.push(node.C[i]);
        }
        (*TCT).erase(id);
    }
    tree_update((*G), edges, rootid, TCT);
    gas_refresh_labels(*G, *containing_e, owners_of_edges(*TCT, *G), anchor_edge, followers,
                       *labels, reuse);
    vector<bool> if_insert((*G).m, false);
    for (size_t i = 0; i < E_ex.size(); i++) {
        if (E_ex[i] != anchor_edge && if_insert[(*containing_e)[E_ex[i]]] == false) {
            const TreeNode &node = TCT->at((*containing_e)[E_ex[i]]);
            if_insert[(*containing_e)[E_ex[i]]] = true;
            if (expired_nodes.find(node.id) == expired_nodes.end()) {
                expired_nodes.insert(node.id);
            }
        }
    }
}

} // namespace gas
