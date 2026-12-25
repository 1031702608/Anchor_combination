#pragma once
#include "GAS/GraphView.h"
#include <unordered_map>
#include <unordered_set>

namespace gas {
using std::pair;
using std::queue;
using std::size_t;
using std::vector;

struct TreeNode {
    int id;
    int P;
    vector<int> C;
    vector<int> E;
    vector<pair<int, int>> edges;
};
// The first endpoint determines the traversal order inside a component.
struct GasTreeEdge {
    int id, first;
};
struct GasTreeGroup {
    TreeNode node;
    std::vector<GasTreeEdge> higher;
};
class GasTreeFrame {
    using LinkId = std::uint32_t;
    static constexpr LinkId no_link = UINT32_MAX;
    struct Vertex {
        int id;
        LinkId initial = no_link, unseen = no_link;
        int active = 0, unseen_count = 0;
        bool ranked = false;
    };
    struct Link {
        LinkId initial_next, prev, next;
        int rank = -1;
    };
    enum State : unsigned char { unseen, queued, removed };
    struct Hit {
        int x_edge, y_edge, w, order = 0;
    };
    GasGraph &g;
    const std::vector<GasTreeEdge> &input;
    GasGraph::TreeScratch &scratch;
    std::vector<Vertex> vertices;
    std::vector<Link> links;
    std::vector<State> state;
    std::vector<Hit> hits;
    std::vector<std::pair<int, int>> queue;
    int slot(int vertex) {
        int &s = scratch.vertex_slot[vertex];
        if (s < 0 || static_cast<size_t>(s) >= vertices.size() || vertices[s].id != vertex) {
            s = static_cast<int>(vertices.size());
            vertices.push_back({vertex});
        }
        return s;
    }
    Vertex &at(int v) { return vertices[scratch.vertex_slot[v]]; }
    int local(int id) const {
        const int i = scratch.edge_slot[id];
        return i >= 0 && static_cast<size_t>(i) < input.size() && input[i].id == id ? i : -1;
    }
    LinkId link_for(int i, int v) const {
        return 2u * static_cast<LinkId>(i) + (g.edge2[input[i].id].first != v);
    }
    int other(int i, int v) const {
        const auto [a, b] = g.edge2[input[i].id];
        return a == v ? b : a;
    }
    void attach(LinkId link, int v) {
        auto &a = vertices[slot(v)];
        links[link] = {a.initial, no_link, a.unseen, -1};
        if (a.unseen != no_link)
            links[a.unseen].prev = link;
        a.initial = a.unseen = link;
        ++a.active;
        ++a.unseen_count;
    }
    void discover(int i) {
        state[i] = queued;
        const auto [x, y] = g.edge2[input[i].id];
        for (int side = 0; side < 2; ++side) {
            auto &a = at(side == 0 ? x : y);
            const auto &link = links[2u * static_cast<LinkId>(i) + side];
            if (link.prev == no_link)
                a.unseen = link.next;
            else
                links[link.prev].next = link.next;
            if (link.next != no_link)
                links[link.next].prev = link.prev;
            --a.unseen_count;
        }
    }
    void append(int i, int x, int k, GasTreeGroup &group) {
        discover(i);
        queue.emplace_back(i, x);
        const int id = input[i].id;
        if (g.trussness[id] == k) {
            group.node.id = group.node.id < 0 ? id : std::min(group.node.id, id);
            group.node.E.push_back(id);
            group.node.edges.emplace_back(x, other(i, x));
        } else
            group.higher.push_back({id, x});
    }
    void rank(Vertex &a) {
        if (a.ranked)
            return;
        std::vector<int> reversed;
        for (LinkId j = a.initial; j != no_link; j = links[j].initial_next)
            reversed.push_back(other(j / 2, a.id));
        std::unordered_set<int> legacy;
        for (auto it = reversed.rbegin(); it != reversed.rend(); ++it)
            legacy.insert(*it);
        int p = 0;
        for (int w : legacy)
            scratch.neighbor_rank[w] = p++;
        for (LinkId j = a.initial; j != no_link; j = links[j].initial_next)
            links[j].rank = scratch.neighbor_rank[other(j / 2, a.id)];
        a.ranked = true;
    }
    void by_incidence(int i, int x) {
        const int id = input[i].id;
        const bool forward = g.edge2[id].first == x;
        for (const auto &tri : g.triangles(id)) {
            const int a = local(forward ? tri.first_edge : tri.second_edge);
            const int b = local(forward ? tri.second_edge : tri.first_edge);
            if (a < 0 || b < 0 || state[a] == removed || state[b] == removed)
                continue;
            if (state[a] == unseen || state[b] == unseen)
                hits.push_back({a, b, tri.vertex});
        }
    }
    // Visit the shorter of the unseen adjacency and the triangle list.
    void by_unseen(Vertex &a, int opposite, bool first_side) {
        for (LinkId j = a.unseen; j != no_link; j = links[j].next) {
            const int side = j / 2;
            const int w = other(side, a.id);
            int closing = g.edge_ids.find({opposite, w});
            if (closing < 0)
                continue;
            int mate = local(closing);
            if (mate < 0 || state[mate] == removed)
                continue;
            if (!first_side && state[mate] == unseen)
                continue;
            if (first_side)
                hits.push_back({side, mate, w});
            else
                hits.push_back({mate, side, w});
        }
    }
    void visit(int i, int x, int k, GasTreeGroup &group) {
        const int id = input[i].id, y = other(i, x);
        auto &a = at(x), &b = at(y);
        state[i] = removed;
        --a.active;
        --b.active;
        if (!a.unseen_count && !b.unseen_count)
            return;
        hits.clear();
        const size_t cost = static_cast<size_t>(a.unseen_count) + b.unseen_count;
        if (cost < static_cast<size_t>(g.input.sup[id])) {
            by_unseen(a, y, true);
            by_unseen(b, x, false);
        } else
            by_incidence(i, x);
        if (hits.size() > 1) {
            const bool first = a.active <= b.active;
            auto &pivot = first ? a : b;
            rank(pivot);
            for (auto &h : hits)
                h.order = links[link_for(first ? h.x_edge : h.y_edge, pivot.id)].rank;
            std::sort(hits.begin(), hits.end(),
                      [](const Hit &lhs, const Hit &rhs) { return lhs.order < rhs.order; });
        }
        for (const auto &h : hits) {
            if (state[h.x_edge] == unseen)
                append(h.x_edge, x, k, group);
            if (state[h.y_edge] == unseen)
                append(h.y_edge, y, k, group);
        }
    }

  public:
    GasTreeFrame(GasGraph &graph, const std::vector<GasTreeEdge> &edges)
        : g(graph), input(edges), scratch(graph.tree_scratch), links(edges.size() * 2),
          state(edges.size(), unseen) {
        for (size_t j = 0; j < input.size(); ++j) {
            int i = static_cast<int>(j);
            scratch.edge_slot[input[i].id] = i;
            const auto [x, y] = g.edge2[input[i].id];
            attach(2u * static_cast<LinkId>(i), x);
            attach(2u * static_cast<LinkId>(i) + 1, y);
        }
    }
    std::vector<GasTreeGroup> partition(int k, int parent) {
        std::vector<GasTreeGroup> groups;
        for (size_t j = 0; j < input.size(); ++j) {
            const int i = static_cast<int>(j);
            if (state[i] != unseen)
                continue;
            if (g.trussness[input[i].id] == 2) {
                discover(i);
                continue;
            }
            groups.emplace_back();
            auto &group = groups.back();
            group.node.id = -1;
            group.node.P = parent;
            queue.clear();
            append(i, input[i].first, k, group);
            for (size_t p = 0; p < queue.size(); ++p) {
                const auto [next, from] = queue[p];
                visit(next, from, k, group);
            }
        }
        return groups;
    }
};
inline void build_gas_tree(GasGraph &g, std::vector<GasTreeEdge> input, int parent,
                           std::unordered_map<int, TreeNode> &tree) {
    if (input.empty())
        return;
    int k = anchored_level;
    for (const auto &e : input)
        k = std::min(k, g.trussness[e.id]);
    if (k == anchored_level)
        return;
    std::vector<GasTreeGroup> groups;
    if (input.size() == 1) {
        if (k == 2)
            return;
        const auto e = input.front();
        const auto [u, v] = g.edge2[e.id];
        groups.push_back(
            {TreeNode{e.id, parent, {}, {e.id}, {{e.first, e.first == u ? v : u}}}, {}});
    } else {
        GasTreeFrame frame(g, input);
        groups = frame.partition(k, parent);
    }
    std::vector<GasTreeEdge>().swap(input);
    for (auto &group : groups) {
        int next = parent;
        if (group.node.id >= 0) {
            next = group.node.id;
            if (parent != -1)
                tree.at(parent).C.push_back(next);
            tree.emplace(next, std::move(group.node));
        }
        if (!group.higher.empty())
            build_gas_tree(g, std::move(group.higher), next, tree);
    }
}
inline void tree_update(GasGraph &g, const std::vector<std::pair<int, int>> &edges, int parent,
                        std::unordered_map<int, TreeNode> *tree) {
    g.tree_scratch.prepare(g.m, g.n + 1);
    std::vector<GasTreeEdge> input;
    input.reserve(edges.size());
    if (&edges == &g.edge2) {
        for (size_t i = 0; i < edges.size(); ++i)
            input.push_back({static_cast<int>(i), edges[i].first});
    } else {
        for (const auto &[x, y] : edges)
            input.push_back({g.edge_ids.at({x, y}), x});
    }
    build_gas_tree(g, std::move(input), parent, *tree);
}

} // namespace gas
