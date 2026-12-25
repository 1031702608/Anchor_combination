#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

#include "JAS/exchange/candidates/RankedTailQueue.h"
#include "JAS/exchange/candidates/CurrentSupportModel.h"

namespace jas {
namespace exchange {
namespace frontier {
struct View {
    std::vector<int> edges, support;
    std::vector<unsigned char> permanent;
    std::vector<std::vector<int>> roles, incident, adjacency, roots;
};
} // namespace frontier
} // namespace exchange
} // namespace jas

// Bound the suffix domain of later root groups using the first full peeling order.
namespace peel_envelope {
inline void require(bool p, const char *message) {
    if (!p)
        throw std::runtime_error(message);
}

struct Result {
    std::vector<int> potential, retained;
};

struct CompactRole {
    std::array<int, 3> positions{};
    int size;

    explicit CompactRole(const std::vector<int> &role) : size(static_cast<int>(role.size())) {
        std::copy(role.begin(), role.end(), positions.begin());
    }

    const int *begin() const { return positions.data(); }

    const int *end() const { return positions.data() + size; }
};

class FlatLinks {
    std::vector<std::size_t> offsets_;
    std::vector<int> values_;

  public:
    using Iterator = std::vector<int>::const_iterator;

    struct Row {
        Iterator first, last;

        Iterator begin() const { return first; }

        Iterator end() const { return last; }
    };

    void assign(const std::vector<std::vector<int>> &rows) {
        offsets_.clear();
        values_.clear();
        offsets_.reserve(rows.size() + 1);
        offsets_.push_back(0);
        for (const auto &row : rows)
            offsets_.push_back(offsets_.back() + row.size());
        values_.reserve(offsets_.back());
        for (const auto &row : rows)
            values_.insert(values_.end(), row.begin(), row.end());
    }

    Row operator[](int p) const {
        return {values_.begin() + offsets_[p], values_.begin() + offsets_[p + 1]};
    }
};

class Index {
    int n_, theta_;
    std::vector<CompactRole> roles_;
    FlatLinks incident_, outgoing_, owned_;
    std::vector<int> base_;
    std::vector<int> paired_heads_;
    std::uint64_t epoch_ = 0;
    std::vector<std::uint64_t> active_, pinned_, count_epoch_, pair_epoch_, role_epoch_;
    std::vector<int> counts_, support_;
    std::vector<unsigned char> alive_;
    std::vector<int> peel_queue_;

  public:
    Index(int n, const std::vector<std::vector<int>> &roles, const std::vector<int> &order,
          int theta)
        : n_(n), theta_(theta), base_(n, 0), active_(n), pinned_(n), count_epoch_(n),
          role_epoch_(roles.size()), counts_(n), support_(n), alive_(n) {
        std::vector<int> rank(n, -1);
        require(n >= 0 && theta > 0 && order.size() == std::size_t(n), "incomplete envelope order");
        for (int i = 0; i < n; ++i) {
            int p = order[i];
            require(p >= 0 && p < n && rank[p] < 0, "invalid permutation");
            rank[p] = i;
        }
        std::vector<std::vector<int>> incident_rows(n), outgoing_rows(n), owned_rows(n);
        roles_.reserve(roles.size());
        for (std::size_t t = 0; t < roles.size(); ++t) {
            auto v = roles[t];
            require(!v.empty() && v.size() <= 3, "role arity");
            roles_.emplace_back(v);
            for (int p : v) {
                require(p >= 0 && p < n, "role vertex");
                incident_rows[p].push_back(t);
            }
            std::sort(v.begin(), v.end(), [&](int a, int b) { return rank[a] < rank[b]; });
            require(std::adjacent_find(v.begin(), v.end()) == v.end(),
                    "duplicate vertex within role");
            const int owner = v.front();
            ++base_[owner];
            owned_rows[owner].push_back(static_cast<int>(t));
            if (v.size() >= 2)
                outgoing_rows[owner].push_back(v[1]);
            if (v.size() == 3) {
                const int gate = static_cast<int>(paired_heads_.size());
                paired_heads_.push_back(v[2]);
                outgoing_rows[owner].push_back(-1 - gate);
                outgoing_rows[v[1]].push_back(-1 - gate);
            }
        }
        incident_.assign(incident_rows);
        outgoing_.assign(outgoing_rows);
        owned_.assign(owned_rows);
        for (int s : base_)
            require(s < theta_, "order not a complete threshold peel");
        pair_epoch_.assign(paired_heads_.size(), 0);
    }

    std::vector<int> &tail_support() { return support_; }

    const CompactRole &positions(int role) const { return roles_[role]; }

    bool consume_retained_role(int role) {
        if (role_epoch_[role] != epoch_)
            return false;
        role_epoch_[role] = 0;
        return true;
    }

    void query(const std::vector<int> &pins, Result &r) {
        require(epoch_ != std::numeric_limits<std::uint64_t>::max(), "envelope epoch overflow");
        ++epoch_;
        r.potential.clear();
        r.retained.clear();
        auto activate = [&](int p) {
            if (active_[p] == epoch_)
                return;
            active_[p] = epoch_;
            alive_[p] = 1;
            support_[p] = 0;
            r.potential.push_back(p);
        };
        for (int p : pins) {
            require(p >= 0 && p < n_, "invalid pin");
            pinned_[p] = epoch_;
            activate(p);
        }
        const auto pinned_count = r.potential.size();
        for (std::size_t j = 0; j < r.potential.size(); ++j) {
            int p = r.potential[j];
            for (int step : outgoing_[p]) {
                const int q = step >= 0 ? step : paired_heads_[-1 - step];

                if (active_[q] == epoch_)
                    continue;
                if (step < 0) {
                    const int gate = -1 - step;
                    if (pair_epoch_[gate] != epoch_) {
                        pair_epoch_[gate] = epoch_;
                        continue;
                    }
                }
                if (count_epoch_[q] != epoch_) {
                    count_epoch_[q] = epoch_;
                    counts_[q] = 0;
                }
                if (base_[q] + (++counts_[q]) >= theta_)
                    activate(q);
            }
        }

        for (int p : r.potential)
            for (int t : owned_[p]) {
                bool inside = true;
                for (int q : roles_[t])
                    if (active_[q] != epoch_) {
                        inside = false;
                        break;
                    }
                if (!inside)
                    continue;
                role_epoch_[t] = epoch_;
                for (int q : roles_[t])
                    ++support_[q];
            }
        auto eligible = [&](int p) {
            return alive_[p] && pinned_[p] != epoch_ && support_[p] < theta_;
        };
        auto &queue = peel_queue_;
        queue.clear();
        for (std::size_t j = pinned_count; j < r.potential.size(); ++j) {
            const int p = r.potential[j];
            if (eligible(p))
                queue.push_back(p);
        }
        for (std::size_t j = 0; j < queue.size(); ++j) {
            int p = queue[j];
            if (!eligible(p))
                continue;
            alive_[p] = 0;
            for (int t : incident_[p]) {
                if (!consume_retained_role(t))
                    continue;
                for (int q : roles_[t])
                    if (alive_[q]) {
                        --support_[q];
                        if (eligible(q))
                            queue.push_back(q);
                    }
            }
        }
        if (queue.empty()) {
            r.retained.assign(r.potential.begin(), r.potential.end());
        } else {
            r.retained.assign(r.potential.begin(), r.potential.begin() + pinned_count);
            for (std::size_t j = pinned_count; j < r.potential.size(); ++j) {
                const int p = r.potential[j];
                if (alive_[p])
                    r.retained.push_back(p);
            }
        }
    }
};
} // namespace peel_envelope

namespace jas {
namespace exchange {
namespace suffix_domain {
namespace hf = frontier;
namespace ca = support;

struct Result {
    std::vector<int> tail, retained;
};

class Index {
    const hf::View &v_;
    int theta_;
    peel_envelope::Index envelope_;
    peel_envelope::Result domain_;
    using TailEntry = std::tuple<int, int, int, int>;
    std::vector<TailEntry> heap_;
    RankedTailQueue ranked_;
    std::vector<int> bfs_, all_positions_;
    std::size_t permanent_count_ = 0;
    std::uint64_t epoch_ = 0;
    std::vector<std::uint64_t> seen_, target_;
    std::vector<int> distance_;

  public:
    Index(const hf::View &v, const std::vector<int> &first, int source)
        : v_(v), theta_(source - 1), envelope_(v.edges.size(), v.roles, first, source - 1),
          ranked_(v.edges, std::accumulate(v.support.begin(), v.support.end(), std::size_t{0})),
          seen_(v.edges.size()), target_(v.edges.size()), distance_(v.edges.size()) {
        for (std::size_t p = 0; p < v.edges.size(); ++p) {
            permanent_count_ += bool(v.permanent[p]);
        }
    }

    int distance(int p) const {
        return seen_.at(p) == epoch_ ? distance_.at(p) : std::numeric_limits<int>::max() / 4;
    }

    void query(const std::vector<int> &root, std::size_t budget, Result &out) {
        ca::require(epoch_ < std::numeric_limits<std::uint64_t>::max(),
                    "sparse checkpoint epoch overflow");
        ++epoch_;
        out.tail.clear();
        const int n = v_.edges.size();
        auto &bfs = bfs_;
        bfs.clear();
        std::size_t head = 0, nz = 0, missing = 0;
        for (int p : root) {
            ca::require(p >= 0 && p < n && v_.permanent[p] && seen_[p] != epoch_,
                        "sparse checkpoint root");
            seen_[p] = epoch_;
            distance_[p] = 0;
            bfs.push_back(p);
            ++nz;
        }
        ca::require(!bfs.empty(), "sparse empty root");

        auto expand = [&](bool count_targets) {
            const std::size_t end = bfs.size();
            for (; head < end; ++head)
                for (int q : v_.adjacency[bfs[head]]) {
                    if (seen_[q] == epoch_)
                        continue;
                    seen_[q] = epoch_;
                    distance_[q] = distance_[bfs[head]] + 1;
                    bfs.push_back(q);
                    nz += bool(v_.permanent[q]);
                    if (count_targets && target_[q] == epoch_) {
                        ca::require(missing > 0, "sparse target underflow");
                        --missing;
                    }
                }
        };
        bool full = permanent_count_ <= budget;
        if (!full) {
            while (nz <= budget && head < bfs.size())
                expand(false);
            if (nz <= budget)
                full = true;
        }
        if (full && all_positions_.empty()) {
            all_positions_.resize(n);
            std::iota(all_positions_.begin(), all_positions_.end(), 0);
        }
        const auto &pins = full ? all_positions_ : bfs;

        domain_.retained.swap(out.retained);
        envelope_.query(pins, domain_);
        out.retained.swap(domain_.retained);
        int max_finite = 0;

        if (!full && out.retained.size() == pins.size()) {
            max_finite = distance_[pins.back()];
        } else {
            for (int p : out.retained)
                if (seen_[p] != epoch_) {
                    target_[p] = epoch_;
                    ++missing;
                }
            while (missing && head < bfs.size())
                expand(true);
            ca::require(!missing || head == bfs.size(), "unfinished original distances");
            for (int p : out.retained)
                if (seen_[p] == epoch_)
                    max_finite = std::max(max_finite, distance_[p]);
        }
        auto &support = envelope_.tail_support();

        auto remove_position = [&](int p, auto &&decreased) {
            int remaining = support[p];
            support[p] = -1;
            out.tail.push_back(p);
            if (remaining == 0)
                return;
            for (int t : v_.incident[p]) {
                if (!envelope_.consume_retained_role(t))
                    continue;

                for (int q : envelope_.positions(t))
                    if (q != p) {
                        const int old = support[q]--;
                        if (support[q] < theta_)
                            decreased(q, old);
                    }
                if (--remaining == 0)
                    break;
            }
        };
        if (ranked_.prepare(max_finite, theta_)) {
            for (int p : out.retained)
                ranked_.initialize(p, distance(p), max_finite, support[p], theta_);
            while (!ranked_.empty()) {
                const int p = ranked_.pop();
                remove_position(
                    p, [&](int q, int old) { ranked_.decrease(q, old, support[q], theta_); });
            }
        } else {
            heap_.clear();
            const auto compare = std::greater<TailEntry>{};
            auto entry = [&](int p) { return TailEntry{-distance(p), support[p], v_.edges[p], p}; };
            for (int p : out.retained)
                if (support[p] < theta_)
                    heap_.push_back(entry(p));
            std::make_heap(heap_.begin(), heap_.end(), compare);
            while (!heap_.empty()) {
                std::pop_heap(heap_.begin(), heap_.end(), compare);
                const auto next = heap_.back();
                heap_.pop_back();
                const int p = std::get<3>(next);
                if (support[p] != std::get<1>(next))
                    continue;
                remove_position(p, [&](int q, int) {
                    heap_.push_back(entry(q));
                    std::push_heap(heap_.begin(), heap_.end(), compare);
                });
            }
        }
        ca::require(out.tail.size() == out.retained.size(), "sparse original tail stuck");
    }
};
} // namespace suffix_domain
} // namespace exchange
} // namespace jas

namespace jas {
namespace exchange {
namespace path_order {
namespace hf = frontier;

inline hf::View view(const canonical_detail::CertificateModel &m,
                     std::vector<std::vector<int>> adjacency, std::vector<std::vector<int>> roots) {
    hf::View v;
    v.edges = m.core_edges;
    v.adjacency = std::move(adjacency);
    v.roots = std::move(roots);
    v.incident = m.incident_triangles;
    v.support.assign(v.edges.size(), 0);
    v.permanent.assign(v.edges.size(), 0);
    for (const auto &t : m.triangles) {
        v.roles.push_back(t.core_positions);
        for (int p : t.core_positions)
            ++v.support.at(p);
    }
    for (std::size_t p = 0; p < v.edges.size(); ++p)
        v.permanent[p] = v.support[p] < m.target_k - 2;
    return v;
}

// Process root groups in deterministic order. Skip only prefixes that cannot fit the budget.
template <class EmitOrder>
void enumerate(const canonical_detail::CertificateModel &model, EmitOrder emit,
               std::size_t budget) {
#if defined(JAS_PATH_MODE_MINSUP)
    if (model.core_edges.empty())
        return;
    auto order = rooted_detail::peeling_order_minsup(model);
    if (order.size() != model.core_edges.size())
        return;
    std::vector<int> root_edges{model.core_edges.front()};
    emit(root_edges, order);
    return;
#elif defined(JAS_PATH_MODE_ROOTLAST)
    if (model.core_edges.empty())
        return;
    auto adjacency = rooted_detail::core_adjacency(model);
    auto roots = rooted_detail::initial_frontier_components(model, adjacency);
    if (roots.empty())
        return;
    std::vector<int> root_edges;
    for (std::size_t j = 0; j < roots.size(); ++j) {
        const auto &root = roots[j];
        auto order = rooted_detail::peeling_order_rootlast(model, root);
        if (order.size() != model.core_edges.size()) {
            if (j == 0) return;
            continue;
        }
        root_edges.clear();
        for (int p : root)
            root_edges.push_back(model.core_edges.at(p));
        std::sort(root_edges.begin(), root_edges.end());
        emit(root_edges, order);
    }
    return;
#else
    auto adjacency = rooted_detail::core_adjacency(model);
    auto roots = rooted_detail::initial_frontier_components(model, adjacency);
    if (roots.empty())
        return;

    auto first = rooted_detail::peeling_order(
        model, rooted_detail::distances_from_roots(adjacency, roots.front()));
    if (first.size() != model.core_edges.size())
        return;
    std::vector<int> root_edges;
    auto emit_root = [&](const auto &root, auto &order) {
        root_edges.clear();
        for (int p : root)
            root_edges.push_back(model.core_edges.at(p));
        std::sort(root_edges.begin(), root_edges.end());
        emit(root_edges, order);
    };
    if (roots.size() == 1) {
        emit_root(roots.front(), first);
        return;
    }
    auto v = view(model, std::move(adjacency), std::move(roots));
    const auto nz = std::count(v.permanent.begin(), v.permanent.end(), 1);
    std::unique_ptr<suffix_domain::Index> index;
    if (std::size_t(nz) > budget) {
        index = std::make_unique<suffix_domain::Index>(v, first, model.source_k);
    }
    suffix_domain::Result checkpoint;
    std::vector<int> order;
    for (std::size_t j = 0; j < v.roots.size(); ++j) {
        const auto &root = v.roots[j];
        order.clear();
        auto *emitted_order = &order;
        if (j == 0) {
            order = std::move(first);
        } else if (std::size_t(nz) <= budget) {
            order = rooted_detail::peeling_order(
                model, rooted_detail::distances_from_roots(v.adjacency, root));
        } else {
            index->query(root, budget, checkpoint);
            emitted_order = &checkpoint.tail;
        }
        emit_root(root, *emitted_order);
    }
#endif
}
} // namespace path_order
} // namespace exchange
} // namespace jas
