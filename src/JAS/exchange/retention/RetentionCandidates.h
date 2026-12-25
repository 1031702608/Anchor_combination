#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <utility>
#include <vector>

#include "JAS/exchange/candidates/CurrentSupportModel.h"
#include "JAS/exchange/retention/TreeDP.h"

namespace jas {
namespace exchange {
namespace location {
namespace ca = support;
namespace rv = root_view;

struct Entry {
    long long value = -1;
    std::size_t active_count = 0;
    int root_edge = -1;

    Entry(long long v, int root, std::size_t count)
        : value(v), active_count(count), root_edge(root) {}
};

// Replay only the winning suffix to recover its incoming edges and dependencies.
inline std::vector<int> restore_boundary(const Graph &graph, const std::vector<int> &anchors,
                                         const std::vector<int> &current, const ca::Model &model,
                                         const Entry &entry) {
    ca::require(entry.value > 0, "empty suffix locator");
    const auto view = rv::make(model);
#if defined(JAS_PATH_MODE_MINSUP)
    const auto order = rooted_detail::peeling_order_minsup(view);
    ca::require(order.size() == view.core_edges.size(), "minsup restore incomplete order");
#elif defined(JAS_PATH_MODE_ROOTLAST)
    const auto adjacency = rooted_detail::core_adjacency(view);
    const auto roots = rooted_detail::initial_frontier_components(view, adjacency);
    std::vector<int> selected;
    for (const auto &root : roots)
        if (model.edges.at(root.front()) == entry.root_edge) {
            selected = root;
            break;
        }
    ca::require(!selected.empty(), "suffix root not found");
    const auto order = rooted_detail::peeling_order_rootlast(view, selected);
    ca::require(order.size() == view.core_edges.size(), "rootlast restore incomplete order");
#else
    const auto adjacency = rooted_detail::core_adjacency(view);
    const auto roots = rooted_detail::initial_frontier_components(view, adjacency);
    std::vector<int> selected;
    for (const auto &root : roots)
        if (model.edges.at(root.front()) == entry.root_edge) {
            selected = root;
            break;
        }
    ca::require(!selected.empty(), "suffix root not found");
    const auto distance = rooted_detail::distances_from_roots(adjacency, selected);
    const auto order = rooted_detail::peeling_order(view, distance);
#endif
    std::vector<int> boundary;
    bool found = false;
    ca::Prepared(graph, anchors, current, model).scan_sparse(order, [&](const auto &observation) {
        if (observation.active_count != entry.active_count)
            return;
        ca::require(!found, "duplicate suffix locator");
        found = true;
        const auto required = observation.required();
        std::set_union(observation.incoming.begin(), observation.incoming.end(), required.begin(),
                       required.end(), std::back_inserter(boundary));
    });
    ca::require(found, "suffix not found");
    return boundary;
}
} // namespace location
} // namespace exchange
} // namespace jas

namespace jas {
namespace exchange {
namespace retention {
namespace ca = support;
namespace cn = hulls;
namespace ap = location;
namespace rl = jas::retention_labels;
using Mask = rl::Mask;

struct Labels {
    std::vector<Mask> masks;
    std::vector<long long> weights;
    std::vector<std::vector<std::pair<int, long long>>> by_edge;
    std::vector<int> cover;
    cn::IndexResult index;
    long long units = 0;
};

// Algorithm 5. Remove the label in the largest number of remaining crossing pairs.
inline std::vector<int> crossing_cover(const std::vector<Mask> &labels) {
    std::vector<std::pair<int, int>> pairs;
    for (std::size_t i = 0; i < labels.size(); ++i)
        for (std::size_t j = i + 1; j < labels.size(); ++j)
            if (rl::crosses(labels[i], labels[j]))
                pairs.emplace_back(i, j);
    std::vector<int> cover;
    while (!pairs.empty()) {
        std::vector<std::size_t> degree(labels.size(), 0);
        for (auto p : pairs) {
            ++degree[p.first];
            ++degree[p.second];
        }
        int chosen = 0;
        for (std::size_t j = 1; j < degree.size(); ++j)
            if (degree[j] > degree[chosen])
                chosen = j;
        ca::require(degree[chosen] > 0, "cover without crossing");
        cover.push_back(chosen);
        pairs.erase(std::remove_if(pairs.begin(), pairs.end(),
                                   [&](auto p) { return p.first == chosen || p.second == chosen; }),
                    pairs.end());
    }
    return cover;
}

// Algorithm 3. Each promoted edge contributes a unit at each level gained.
inline Labels build_labels(const Graph &g, const std::vector<int> &A, const std::vector<int> &h,
                           const std::vector<cn::Triangle> &triangles) {
    ca::require(h.size() == std::size_t(g.m) && g.trussness.size() == h.size(), "label dimensions");
    ca::require(ca::ordered_unique(A), "label anchor order");
    std::vector<bool> pinned(g.m, false);
    for (int a : A)
        pinned.at(a) = true;
    std::vector<cn::Event> events;

    std::vector<int> ordinary;
    ordinary.reserve(3);
    for (const auto &t : triangles) {
        ordinary.clear();
        int k = std::numeric_limits<int>::max();
        for (int e : t)
            if (!pinned.at(e)) {
                ordinary.push_back(e);
                k = std::min(k, h[e]);
            }
        if (ordinary.empty())
            continue;
        for (std::size_t i = 0; i < ordinary.size(); ++i)
            for (std::size_t j = i + 1; j < ordinary.size(); ++j) {
                int e = ordinary[i], f = ordinary[j],
                    lo = std::max(g.trussness[e], g.trussness[f]) + 1;
                if (lo <= k)
                    events.push_back({0, e, f, lo, k});
            }
        for (int e : ordinary)
            for (int a : t)
                if (pinned[a]) {
                    int lo = std::max(g.trussness[e], g.trussness[a]) + 1;
                    if (lo <= k)
                        events.push_back({1, e, a, lo, k});
                }
    }
    std::vector<cn::Query> queries;
    for (int e = 0; e < g.m; ++e)
        if (!pinned[e]) {
            ca::require(h[e] >= g.trussness[e] && h[e] < std::numeric_limits<int>::max(),
                        "label height range");
            for (int k = g.trussness[e] + 1; k <= h[e]; ++k)
                queries.emplace_back(e, k);
        }
    Labels out;
    out.index = cn::index(g.m, A, events, std::move(queries));
    std::map<Mask, int, rl::NumericLess> ids;
    for (const auto &item : out.index.labels)
        if (rl::count(item.second.mask))
            ids.emplace(item.second.mask, 0);
    for (auto &item : ids) {
        item.second = out.masks.size();
        out.masks.push_back(item.first);
    }
    out.weights.assign(out.masks.size() + 1, 0);
    out.by_edge.resize(g.m);

    std::map<int, long long> edge_counts;
    int current_edge = -1;
    for (const auto &item : out.index.labels) {
        const int edge = item.first.first;
        if (edge != current_edge) {
            if (current_edge >= 0)
                out.by_edge[current_edge].assign(edge_counts.begin(), edge_counts.end());
            edge_counts.clear();
            current_edge = edge;
        }
        const int j = rl::count(item.second.mask) ? ids.at(item.second.mask) : out.masks.size();
        ++out.weights[j];
        ++edge_counts[j];
        ++out.units;
    }
    if (current_edge >= 0)
        out.by_edge[current_edge].assign(edge_counts.begin(), edge_counts.end());
    out.cover = crossing_cover(out.masks);
    return out;
}

struct Key {
    int q = 0;
    Mask required;
    std::vector<long long> weights;
};

struct Item {
    Key key;

    std::size_t model = 0, serial = 0;
    ap::Entry locator;
};

struct Selection {
    long long H = 0;
    Item item;
    Mask kept;
};

inline std::vector<int> restore_anchors(const Graph &g, const std::vector<int> &A,
                                        const std::vector<int> &h,
                                        const std::vector<ca::Model> &models,
                                        const Selection &selected) {
    const auto boundary =
        ap::restore_boundary(g, A, h, models.at(selected.item.model), selected.item.locator);
    std::vector<int> incoming, required;
    for (int edge : boundary) {
        ca::require(edge >= 0 && edge < g.m, "suffix edge outside graph");
        (std::binary_search(A.begin(), A.end(), edge) ? required : incoming).push_back(edge);
    }
    const auto kept = cn::decode(selected.kept, A);
    ca::require(incoming.size() == std::size_t(selected.item.key.q) &&
                    required == cn::decode(selected.item.key.required, A),
                "restored q/D");
    ca::require(std::includes(kept.begin(), kept.end(), required.begin(), required.end()),
                "required old anchor missing");
    std::vector<int> next;
    next.reserve(A.size());
    std::merge(kept.begin(), kept.end(), incoming.begin(), incoming.end(),
               std::back_inserter(next));
    ca::require(next.size() == A.size() && ca::ordered_unique(next), "restored budget/identity");
    return next;
}
} // namespace retention
} // namespace exchange
} // namespace jas

namespace jas {
namespace exchange {
namespace sparse_keys {
namespace rr = retention;
using Debit = std::vector<std::pair<int, long long>>;

struct Key {
    int q;
    rr::Mask required;
    Debit excluded;
};

struct KeyHash {
    static std::uint64_t mix(std::uint64_t x) {
        x ^= x >> 30;
        x *= 0xbf58476d1ce4e5b9ULL;
        x ^= x >> 27;
        x *= 0x94d049bb133111ebULL;
        return x ^ (x >> 31);
    }

    static std::uint64_t part(int label, long long count) {
        return mix(mix(static_cast<unsigned>(label)) ^ static_cast<std::uint64_t>(count));
    }

    static std::uint64_t debit_hash(const Debit &excluded) {
        std::uint64_t h = 0;
        for (const auto &d : excluded)
            h ^= part(d.first, d.second);
        return h;
    }

    static std::size_t borrowed(int q, const rr::Mask &required, std::size_t size,
                                std::uint64_t debit) {
        auto h = mix(static_cast<unsigned>(q)) ^ mix(size);
        for (auto word : required)
            h = mix(h ^ word);
        return mix(h ^ debit);
    }
};

struct Context {
    const rr::Labels *labels;
};
class Interner;

class Record {
    friend class Interner;

    Record(rr::Key k, long long s, std::shared_ptr<const Context> c)
        : key_(std::move(k)), sum_(s), context_(std::move(c)) {}

    const rr::Key key_;
    const long long sum_;
    const std::shared_ptr<const Context> context_;

  public:
    const rr::Key &key() const { return key_; }

    long long sum() const { return sum_; }

    const std::shared_ptr<const Context> &context() const { return context_; }
};

// Candidates with equal incoming size, required anchors and weight adjustments share a retention
// problem.
class Interner {
    const rr::Labels &labels_;
    std::shared_ptr<const Context> context_;

    struct Interned {
        std::shared_ptr<const Record> record;
        std::size_t hash;
    };

    std::vector<Key> keys_;
    std::vector<Interned> entries_;
    static constexpr auto no_id = std::numeric_limits<std::size_t>::max();
    std::vector<std::size_t> slots_;

    void grow_slots() {
        std::vector<std::size_t> next(slots_.empty() ? 256 : slots_.size() * 2, no_id);
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            std::size_t slot = entries_[i].hash & (next.size() - 1);
            while (next[slot] != no_id)
                slot = (slot + 1) & (next.size() - 1);
            next[slot] = i;
        }
        slots_ = std::move(next);
    }

  public:
    explicit Interner(const rr::Labels &l)
        : labels_(l), context_(std::make_shared<Context>(Context{&l})) {
        rr::ca::require(l.weights.size() == l.masks.size() + 1, "sparse key dimensions");
        long long sum = 0;
        for (long long weight : l.weights) {
            rr::ca::require(weight >= 0 && weight <= std::numeric_limits<long long>::max() - sum,
                            "invalid label weight total");
            sum += weight;
        }
        rr::ca::require(sum == l.units, "sparse key total");
    }

    std::size_t identify(int q, const rr::Mask &required, const Debit &excluded) {
        return identify_hashed(q, required, excluded, KeyHash::debit_hash(excluded));
    }

    std::size_t identify_hashed(int q, const rr::Mask &required, const Debit &excluded,
                                std::uint64_t debit_hash) {
        if (slots_.empty())
            grow_slots();
        const auto hash = KeyHash::borrowed(q, required, excluded.size(), debit_hash);
        std::size_t slot = hash & (slots_.size() - 1);
        while (slots_[slot] != no_id) {
            const auto id = slots_[slot];
            const auto &key = keys_[id];
            if (entries_[id].hash == hash && key.q == q && key.required == required &&
                key.excluded == excluded)
                return id;
            slot = (slot + 1) & (slots_.size() - 1);
        }
        if (2 * (entries_.size() + 1) > slots_.size()) {
            grow_slots();
            slot = hash & (slots_.size() - 1);
            while (slots_[slot] != no_id)
                slot = (slot + 1) & (slots_.size() - 1);
        }

        auto weights = labels_.weights;
        int previous = -1;
        long long debit = 0;
        for (auto d : excluded) {
            rr::ca::require(d.first > previous &&
                                static_cast<std::size_t>(d.first) < weights.size(),
                            "noncanonical debit indices");
            rr::ca::require(d.second > 0 && d.second <= weights[d.first], "invalid debit count");
            previous = d.first;
            debit += d.second;
            weights[d.first] -= d.second;
        }
        auto record = std::shared_ptr<const Record>(
            new Record(rr::Key{q, required, std::move(weights)}, labels_.units - debit, context_));
        const std::size_t id = entries_.size();
        keys_.push_back({q, required, excluded});
        entries_.push_back({std::move(record), hash});
        slots_[slot] = id;
        return id;
    }

    const std::shared_ptr<const Record> &record(std::size_t id) const {
        return entries_.at(id).record;
    }

    std::vector<Key> take_sparse_keys() && { return std::move(keys_); }
};

struct Item {
    std::shared_ptr<const Record> key;
    long long B = 0;
    std::size_t serial = 0;
};
} // namespace sparse_keys
} // namespace exchange
} // namespace jas
