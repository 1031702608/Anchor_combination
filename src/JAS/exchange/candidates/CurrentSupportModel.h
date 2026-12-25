#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <set>
#include <stdexcept>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "graph/Graph.h"
#include "common/RootOrder.h"

namespace jas {
namespace exchange {
namespace support {
inline void require(bool condition, const char *message) {
    if (!condition)
        throw std::invalid_argument(message);
}

template <class Range> inline bool ordered_unique(const Range &v) {
    return std::is_sorted(v.begin(), v.end()) && std::adjacent_find(v.begin(), v.end()) == v.end();
}

// Variable sides of one supporting triangle, and the old anchors it requires.
class Role {
  public:
    using AnchorList = std::vector<int>;
    using SharedAnchors = std::shared_ptr<const AnchorList>;

    struct Range {
        const int *first;
        const int *last;

        const int *begin() const { return first; }

        const int *end() const { return last; }

        std::size_t size() const { return static_cast<std::size_t>(last - first); }

        std::vector<int> copy() const { return std::vector<int>(first, last); }

        bool operator!=(Range other) const {
            return !std::equal(first, last, other.first, other.last);
        }
    };

  private:
    std::array<int, 3> sides_{};
    std::uint8_t positions_ = 0;
    SharedAnchors incumbents_;

  public:
    Range positions() const { return {sides_.data(), sides_.data() + positions_}; }

    const AnchorList &required_incumbents() const {
        static const AnchorList empty;
        return incumbents_ ? *incumbents_ : empty;
    }

    void set_incumbents(SharedAnchors ids) { incumbents_ = std::move(ids); }

    void add_position(int id) {
        require(positions_ < 3, "triangle has more than three sides");
        sides_[positions_++] = id;
    }

    void sort_sides() {
        if (positions_ >= 2 && sides_[1] < sides_[0])
            std::swap(sides_[0], sides_[1]);
        if (positions_ == 3 && sides_[2] < sides_[1]) {
            std::swap(sides_[1], sides_[2]);
            if (sides_[1] < sides_[0])
                std::swap(sides_[0], sides_[1]);
        }
    }
};

class RoleAnchorLists {
    using List = Role::AnchorList;
    using Ptr = Role::SharedAnchors;

    struct Less {
        using is_transparent = void;

        static const List &value(const List &x) { return x; }

        static const List &value(const Ptr &x) { return *x; }

        template <class L, class R> bool operator()(const L &l, const R &r) const {
            return value(l) < value(r);
        }
    };

    std::set<Ptr, Less> lists_;

  public:
    Ptr intern(List ids) {
        if (ids.empty())
            return {};
        auto it = lists_.lower_bound(ids);
        if (it != lists_.end() && **it == ids)
            return *it;
        return *lists_.emplace_hint(it, std::make_shared<const List>(std::move(ids)));
    }
};

struct Model {
    int source = 0;
    std::vector<int> edges;
    std::vector<Role> roles;
};

class Prepared {
    const Model &model_;
    const std::vector<int> &anchors_;
    std::vector<long long> credit_, uplift_;
    std::vector<std::vector<int>> incident_;
    std::vector<std::vector<std::uint64_t>> incumbent_masks_;
    std::vector<std::size_t> role_mask_ids_;
    std::size_t words_ = 0;

    void merge_required(std::size_t role, std::vector<std::uint64_t> &required,
                        std::size_t &count) const {
        if (role_mask_ids_.empty() || !role_mask_ids_[role])
            return;
        const auto &mask = incumbent_masks_[role_mask_ids_[role] - 1];
        for (std::size_t w = 0; w < words_; ++w) {
            count += __builtin_popcountll(mask[w] & ~required[w]);
            required[w] |= mask[w];
        }
    }

    struct SparseScratch {
        bool initialized = false, busy = false;
        std::uint64_t epoch = 0;
        std::vector<std::uint64_t> role_seen;
        std::vector<int> support, pending;
        std::vector<unsigned char> alive, tagged, follower;
    };

    mutable SparseScratch sparse_;

    class Cardinality {
        std::size_t count_ = 0;

      public:
        void insert(int) { ++count_; }

        void erase(int) {
            require(count_ > 0, "empty incoming cardinality");
            --count_;
        }

        std::size_t size() const { return count_; }

        bool empty() const { return count_ == 0; }
    };

  public:
    Prepared(const Graph &graph, const std::vector<int> &anchors, const std::vector<int> &current,
             const Model &model)
        : model_(model), anchors_(anchors), credit_(model.edges.size()),
          uplift_(model.edges.size()), incident_(model.edges.size()),
          words_((anchors.size() + 63) / 64) {
        require(graph.m >= 0 && graph.trussness.size() == static_cast<std::size_t>(graph.m) &&
                    current.size() == static_cast<std::size_t>(graph.m),
                "height dimensions");
        require(model.source >= 2 && model.source < std::numeric_limits<int>::max(),
                "source range");
        for (std::size_t p = 0; p < model.edges.size(); ++p) {
            int e = model.edges[p];
            uplift_[p] = static_cast<long long>(model.source) + 1 - current[e];
            credit_[p] = static_cast<long long>(current[e]) - graph.trussness[e];
        }
        std::unordered_map<const Role::AnchorList *, std::size_t> mask_by_list;
        for (std::size_t t = 0; t < model.roles.size(); ++t) {
            const auto &role = model.roles[t];
            for (int p : role.positions()) {
                incident_[p].push_back(static_cast<int>(t));
            }
            const auto &ids = role.required_incumbents();
            if (!ids.empty()) {
                if (role_mask_ids_.empty())
                    role_mask_ids_.resize(model.roles.size(), 0);
                auto [it, first] = mask_by_list.try_emplace(&ids, incumbent_masks_.size() + 1);
                if (first) {
                    std::vector<std::uint64_t> mask(words_, 0);
                    for (int a : ids) {
                        const auto pos = std::lower_bound(anchors_.begin(), anchors_.end(), a);
                        require(pos != anchors_.end() && *pos == a,
                                "required edge is not incumbent");
                        const auto j = static_cast<std::size_t>(pos - anchors_.begin());
                        mask[j / 64] |= std::uint64_t{1} << (j % 64);
                    }
                    incumbent_masks_.push_back(std::move(mask));
                }
                role_mask_ids_[t] = it->second;
            }
        }
    }

    template <class Membership, class FollowerMembership = Membership> struct ObservationView {
        const Prepared &owner;
        const Membership &incoming;
        const FollowerMembership &followers;
        const std::vector<std::uint64_t> &required_mask;
        std::size_t active_count, required_count;
        long long addition_credit, follower_uplift;

        bool budget_feasible() const {
            return !followers.empty() && !incoming.empty() &&
                   incoming.size() + required_count <= owner.anchors_.size();
        }

        std::vector<int> required() const {
            std::vector<int> result;
            result.reserve(required_count);
            for (std::size_t w = 0; w < required_mask.size(); ++w) {
                auto bits = required_mask[w];
                while (bits) {
                    const unsigned j = __builtin_ctzll(bits);
                    result.push_back(owner.anchors_.at(w * 64 + j));
                    bits &= bits - 1;
                }
            }
            return result;
        }
    };

    template <class Observe>
    void scan_sparse(const std::vector<int> &order, Observe observe) const {
        scan_sparse_impl<std::set<int>>(order, observe);
    }

    template <class Observe>
    void scan_sparse_counts(const std::vector<int> &order, Observe observe) const {
        scan_sparse_impl<Cardinality>(order, observe);
    }

  private:
    // Grow each suffix in reverse. Activate a triangle once all its variable sides are present.
    template <class Membership, class Observe, class FollowerMembership = Membership>
    void scan_sparse_impl(const std::vector<int> &order, Observe &observe) const {
        const std::size_t n = model_.edges.size(), r = model_.roles.size();
        auto &s = sparse_;
        require(!s.busy, "reentrant sparse scan");
        require(s.epoch < std::numeric_limits<std::uint64_t>::max(), "sparse scan epoch overflow");

        struct Guard {
            bool &flag;

            explicit Guard(bool &f) : flag(f) { flag = true; }

            ~Guard() { flag = false; }
        };

        Guard guard(s.busy);
        if (!s.initialized) {
            s.role_seen.assign(r, 0);
            s.support.resize(n);
            s.pending.resize(r);
            s.alive.resize(r);
            s.tagged.resize(r);
            s.follower.resize(n);
            s.initialized = true;
        }
        ++s.epoch;
        auto &support = s.support;
        auto &pending = s.pending;
        auto &alive = s.alive;
        auto &tagged = s.tagged;
        auto &follower = s.follower;
        for (int p : order) {
            support[p] = 0;
            follower[p] = 0;
        }
        const int theta = model_.source - 1;
        std::vector<std::uint64_t> required_mask(words_, 0);
        Membership incoming;
        FollowerMembership followers;
        std::size_t required_count = 0, active_count = 0;
        long long credit = 0, uplift = 0;
        auto attach = [&](int t) {
            if (tagged[t])
                return;
            tagged[t] = 1;
            merge_required(t, required_mask, required_count);
        };
        auto report = [&]() {
            observe(ObservationView<Membership, FollowerMembership>{
                *this, incoming, followers, required_mask, active_count, required_count, credit,
                uplift});
        };
        report();
        for (auto it = order.rbegin(); it != order.rend(); ++it) {
            ++active_count;
            const int p = *it;
            incoming.insert(model_.edges[p]);
            credit += credit_[p];
            for (int t : incident_[p]) {
                if (s.role_seen[t] == s.epoch)
                    continue;
                s.role_seen[t] = s.epoch;
                pending[t] = model_.roles[t].positions().size();
                alive[t] = 0;
                tagged[t] = 0;
            }
            for (int t : incident_[p]) {
                if (--pending[t] != 0)
                    continue;
                alive[t] = 1;
                for (int v : model_.roles[t].positions()) {
                    if (follower[v])
                        attach(t);
                    if (++support[v] != theta)
                        continue;
                    follower[v] = 1;
                    incoming.erase(model_.edges[v]);
                    followers.insert(model_.edges[v]);
                    credit -= credit_[v];
                    uplift += uplift_[v];
                    for (int u : incident_[v]) {
                        if (alive[u])
                            attach(u);
                    }
                }
            }
            report();
        }
    }
};
} // namespace support
} // namespace exchange
} // namespace jas

namespace jas {
namespace exchange {
namespace hulls {
using Mask = std::vector<std::uint64_t>;
using Query = std::pair<int, int>;
using Triangle = std::array<int, 3>;
using support::require;

struct Event {
    int kind, e, f, lo, hi;
};

struct Label {
    Mask mask;
};

class QueryLabels {
    std::vector<std::pair<Query, Label>> rows_;

  public:
    void prepare(const std::vector<Query> &keys) {
        rows_.reserve(keys.size());
        for (auto q : keys)
            rows_.emplace_back(q, Label{});
    }

    auto begin() const { return rows_.begin(); }

    auto end() const { return rows_.end(); }

    Label &by_id(std::size_t id) { return rows_[id].second; }

    const Label &at(const Query &key) const {
        const auto it =
            std::lower_bound(rows_.begin(), rows_.end(), key,
                             [](const auto &row, const Query &q) { return row.first < q; });
        if (it == rows_.end() || it->first != key)
            throw std::out_of_range("unknown support query");
        return it->second;
    }
};

struct IndexResult {
    QueryLabels labels;
};

inline std::vector<int> decode(const Mask &mask, const std::vector<int> &A) {
    std::vector<int> result;
    for (std::size_t w = 0; w < mask.size(); ++w) {
        auto bits = mask[w];
        while (bits) {
            unsigned j = __builtin_ctzll(bits);
            result.push_back(A.at(w * 64 + j));
            bits &= bits - 1;
        }
    }
    return result;
}

// Algorithm 3. Place triangle events over level intervals and roll back the component masks after
// each interval.
inline IndexResult index(int m, const std::vector<int> &A, const std::vector<Event> &events,
                         std::vector<Query> queries) {
    require(m >= 0 && support::ordered_unique(A), "invalid index dimensions/anchors");

    std::vector<int> slot(m, -1);
    int slots = 0;
    for (std::size_t j = 0; j < A.size(); ++j) {
        require(A[j] >= 0 && A[j] < m, "anchor outside index");
        slot[A[j]] = -2 - static_cast<int>(j);
    }
    const auto touch = [&](int edge) {
        if (slot[edge] == -1) {
            slot[edge] = slots++;
        }
    };
    std::sort(queries.begin(), queries.end());
    queries.erase(std::unique(queries.begin(), queries.end()), queries.end());
    IndexResult out;
    if (queries.empty())
        return out;
    std::vector<int> levels;
    for (const auto &q : queries)
        levels.push_back(q.second);
    std::sort(levels.begin(), levels.end());
    levels.erase(std::unique(levels.begin(), levels.end()), levels.end());
    const int L = levels.size();
    const std::size_t W = (A.size() + 63) / 64;
    std::vector<std::vector<int>> tree(4 * L);
    std::vector<std::vector<std::size_t>> buckets(L);
    out.labels.prepare(queries);
    for (std::size_t id = 0; id < queries.size(); ++id) {
        auto level =
            std::lower_bound(levels.begin(), levels.end(), queries[id].second) - levels.begin();
        touch(queries[id].first);
        buckets[level].push_back(id);
    }
    std::function<void(int, int, int, int, int, int)> insert = [&](int node, int lo, int hi,
                                                                   int left, int right, int e) {
        if (left <= lo && hi <= right) {
            tree[node].push_back(e);
            return;
        }
        const int mid = lo + (hi - lo) / 2;
        if (left < mid)
            insert(node * 2, lo, mid, left, right, e);
        if (mid < right)
            insert(node * 2 + 1, mid, hi, left, right, e);
    };
    for (std::size_t j = 0; j < events.size(); ++j) {
        int left = std::lower_bound(levels.begin(), levels.end(), events[j].lo) - levels.begin();
        int right = std::upper_bound(levels.begin(), levels.end(), events[j].hi) - levels.begin();
        if (left < right) {
            touch(events[j].e);
            if (!events[j].kind)
                touch(events[j].f);
            insert(1, 0, L, left, right, j);
        }
    }
    std::vector<int> parent(slots), size(slots, 1);
    std::iota(parent.begin(), parent.end(), 0);
    std::vector<std::uint64_t> masks(slots * W);

    struct Undo {
        int root, child, old_size;
        std::size_t words;
    };

    struct WordChange {
        std::size_t slot;
        std::uint64_t before;
    };

    std::vector<Undo> history;
    std::vector<WordChange> changes;
    const auto add_bits = [&](std::size_t slot, std::uint64_t bits) {
        const auto old = masks[slot];
        if ((old | bits) != old) {
            changes.push_back({slot, old});
            masks[slot] = old | bits;
        }
    };

    auto find = [&](int e) {
        while (parent[e] != e)
            e = parent[e];
        return e;
    };
    auto apply = [&](const Event &e) {
        int root = find(slot[e.e]);
        if (e.kind) {
            const int j = -(slot[e.f] + 2);
            auto bit = std::uint64_t{1} << (j % 64);
            const auto offset = static_cast<std::size_t>(root) * W + j / 64;
            if (masks[offset] & bit)
                return;
            history.push_back({root, -1, 0, changes.size()});
            add_bits(offset, bit);
        } else {
            int other = find(slot[e.f]);
            if (root == other)
                return;
            if (size[root] < size[other])
                std::swap(root, other);
            history.push_back({root, other, size[root], changes.size()});
            parent[other] = root;
            size[root] += size[other];
            const auto dest = static_cast<std::size_t>(root) * W,
                       src = static_cast<std::size_t>(other) * W;
            for (std::size_t w = 0; w < W; ++w)
                add_bits(dest + w, masks[src + w]);
        }
    };
    std::function<void(int, int, int)> visit = [&](int node, int lo, int hi) {
        const auto mark = history.size();
        for (int j : tree[node])
            apply(events[j]);
        if (hi - lo == 1)
            for (auto id : buckets[lo]) {
                const int root = find(slot[queries[id].first]);
                auto &label = out.labels.by_id(id);

                if (W) {
                    auto start = masks.begin() + static_cast<std::size_t>(root) * W;
                    label.mask.assign(start, start + W);
                }
            }
        else {
            const int mid = lo + (hi - lo) / 2;
            visit(node * 2, lo, mid);
            visit(node * 2 + 1, mid, hi);
        }
        while (history.size() > mark) {
            const auto u = history.back();
            history.pop_back();
            while (changes.size() > u.words) {
                const auto word = changes.back();
                changes.pop_back();
                masks[word.slot] = word.before;
            }
            if (u.child >= 0) {
                parent[u.child] = u.child;
                size[u.root] = u.old_size;
            }
        }
    };
    visit(1, 0, L);
    return out;
}

// Algorithm 4. Group edges tied for minimum current trussness in each triangle. Use the level index
// for dependencies above the hull.
inline std::vector<support::Model> build(const Graph &g, const std::vector<int> &A,
                                         const std::vector<int> &h,
                                         const std::vector<Triangle> &triangles,
                                         const IndexResult &dependencies) {
    const int m = g.m;
    require(h.size() == std::size_t(m) && g.trussness.size() == std::size_t(m),
            "expanded dimensions");
    require(support::ordered_unique(A), "expanded anchor order");
    std::vector<int> apos(m, -1), parent(m), sizes(m, 1);
    std::iota(parent.begin(), parent.end(), 0);
    for (std::size_t j = 0; j < A.size(); ++j) {
        require(A[j] >= 0 && A[j] < m, "expanded anchor range");
        apos[A[j]] = j;
    }
    for (int e = 0; e < m; ++e)
        if (apos[e] < 0)
            require(g.trussness[e] >= 2 && h[e] >= g.trussness[e] &&
                        h[e] < std::numeric_limits<int>::max(),
                    "expanded heights");
    const auto find = [&](int e) {
        while (parent[e] != e) {
            parent[e] = parent[parent[e]];
            e = parent[e];
        }
        return e;
    };
    const auto join = [&](int e, int f) {
        e = find(e);
        f = find(f);
        if (e != f) {
            if (sizes[e] < sizes[f])
                std::swap(e, f);
            parent[f] = e;
            sizes[e] += sizes[f];
        }
    };
    std::vector<int> ordinary;
    ordinary.reserve(3);
    for (const auto &t : triangles) {
        ordinary.clear();
        int low = std::numeric_limits<int>::max();
        for (int e : t)
            if (apos[e] < 0) {
                ordinary.push_back(e);
                low = std::min(low, h[e]);
            }
        int first_minimum = -1;
        for (int e : ordinary)
            if (h[e] == low) {
                if (first_minimum < 0)
                    first_minimum = e;
                else
                    join(first_minimum, e);
            }
    }
    std::map<int, std::vector<int>> grouped;
    for (int e = 0; e < m; ++e)
        if (apos[e] < 0)
            grouped[find(e)].push_back(e);
    std::vector<std::vector<int>> cores;
    for (auto &item : grouped)
        cores.push_back(std::move(item.second));
    std::sort(cores.begin(), cores.end(), [&](const auto &a, const auto &b) {
        return std::make_pair(h[a.front()], a.front()) < std::make_pair(h[b.front()], b.front());
    });

    std::vector<support::Model> models;
    std::vector<int> position(m, -1);
    support::RoleAnchorLists anchor_lists;
    const std::size_t words = (A.size() + 63) / 64;
    Mask direct_required(words, 0);
    for (const auto &core : cores) {
        const int source = h[core.front()], target = source + 1;
        support::Model model;
        model.source = source;

        model.edges = core;
        for (std::size_t i = 0; i < core.size(); ++i)
            position[core[i]] = i;
        for (int e : model.edges)
            for (const auto &sides : g.triangles(e)) {
                const Triangle t{e, sides.first_edge, sides.second_edge};
                bool usable = true;
                int first = e;
                for (int x : t) {
                    if (position[x] >= 0)
                        first = std::min(first, x);
                    else if (apos[x] < 0 && h[x] < target) {
                        usable = false;
                        break;
                    }
                }
                if (!usable || e != first)
                    continue;
                support::Role role;
                auto &required = direct_required;
                std::fill(required.begin(), required.end(), 0);
                for (int x : t) {
                    if (position[x] >= 0)
                        role.add_position(position[x]);
                    else if (apos[x] >= 0) {
                        if (g.trussness[x] < target)
                            required[apos[x] / 64] |= std::uint64_t{1} << (apos[x] % 64);
                    } else if (g.trussness[x] < target) {
                        const auto &mask = dependencies.labels.at({x, target}).mask;
                        for (std::size_t w = 0; w < words; ++w)
                            required[w] |= mask[w];
                    }
                }
                role.sort_sides();
                role.set_incumbents(anchor_lists.intern(decode(required, A)));
                model.roles.push_back(std::move(role));
            }
        for (int edge : core)
            position[edge] = -1;
        models.push_back(std::move(model));
    }
    return models;
}

inline std::vector<Triangle> graph_triangles(const Graph &g) {
    std::vector<Triangle> triangles;

    for (int e = 0; e < g.m; ++e)
        for (const auto &sides : g.triangles(e)) {
            const int f = sides.first_edge, d = sides.second_edge;
            if (e < f && e < d) {
                Triangle t{e, f, d};
                std::sort(t.begin(), t.end());
                triangles.push_back(t);
            }
        }
    return triangles;
}
} // namespace hulls
} // namespace exchange
} // namespace jas

namespace jas {
namespace exchange {
namespace root_view {
inline canonical_detail::CertificateModel make(const support::Model &model) {
    canonical_detail::CertificateModel out;

    out.source_k = model.source;
    out.target_k = model.source + 1;
    out.core_edges = model.edges;
    out.incident_triangles.resize(model.edges.size());

    for (const auto &role : model.roles) {
        const int id = out.triangles.size();
        out.triangles.push_back({role.positions().copy()});
        for (int p : role.positions())
            out.incident_triangles.at(p).push_back(id);
    }
    return out;
}
} // namespace root_view
} // namespace exchange
} // namespace jas
