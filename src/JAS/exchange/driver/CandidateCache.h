#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <utility>
#include <vector>

#include "JAS/exchange/candidates/PrefixOrder.h"
#include "JAS/exchange/retention/RetentionCandidates.h"

namespace jas {
namespace exchange {
namespace reuse {
namespace rr = retention;
namespace ca = support;
namespace cn = hulls;

inline bool same_model(const ca::Model &a, const ca::Model &b) {
    if (a.source != b.source || a.edges != b.edges || a.roles.size() != b.roles.size())
        return false;
    for (std::size_t i = 0; i < a.roles.size(); ++i)
        if (a.roles[i].positions() != b.roles[i].positions() ||
            a.roles[i].required_incumbents() != b.roles[i].required_incumbents())
            return false;
    return true;
}

// A reused dependency is valid only if all its old anchors and label memberships still match.
struct Remapping {
    std::vector<std::vector<int>> names;
    std::vector<int> label_map, anchor_map;
    std::size_t words;

    Remapping(const std::vector<int> &A, const rr::Labels &labels,
              const std::vector<int> &old_anchors, const std::vector<std::vector<int>> &old_labels)
        : label_map(old_labels.size(), -1), anchor_map(old_anchors.size(), -1),
          words((A.size() + 63) / 64) {
        std::map<std::vector<int>, int> ids;
        for (const auto &mask : labels.masks) {
            auto v = cn::decode(mask, A);
            ids.emplace(v, names.size());
            names.push_back(std::move(v));
        }
        ids.emplace(std::vector<int>{}, names.size());
        names.emplace_back();
        ca::require(labels.weights.size() == names.size(), "cache label dimensions");
        for (std::size_t i = 0; i < old_labels.size(); ++i) {
            auto p = ids.find(old_labels[i]);
            if (p != ids.end())
                label_map[i] = p->second;
        }
        for (std::size_t i = 0; i < old_anchors.size(); ++i) {
            auto p = std::lower_bound(A.begin(), A.end(), old_anchors[i]);
            if (p != A.end() && *p == old_anchors[i])
                anchor_map[i] = p - A.begin();
        }
    }

    void write_mask(const rr::Mask &old, rr::Mask &result) const {
        result.assign(words, 0);
        for (std::size_t i = 0; i < old.size(); ++i) {
            auto bits = old[i];
            while (bits) {
                const int j = anchor_map.at(64 * i + __builtin_ctzll(bits));
                ca::require(j >= 0, "clean template lost required anchor");
                result[j / 64] |= std::uint64_t{1} << (j % 64);
                bits &= bits - 1;
            }
        }
    }

    rr::Mask mask(const rr::Mask &old) const {
        rr::Mask result;
        write_mask(old, result);
        return result;
    }

    bool same_edge_labels(const ca::Model &model,
                          const std::vector<std::vector<std::pair<int, long long>>> &old,
                          const rr::Labels &labels) const {
        std::vector<std::pair<int, long long>> mapped;
        for (int e : model.edges) {
            mapped.clear();
            for (auto part : old.at(e)) {
                const int id = label_map.at(part.first);
                if (id < 0)
                    return false;
                mapped.emplace_back(id, part.second);
            }
            std::sort(mapped.begin(), mapped.end());
            if (mapped != labels.by_edge.at(e))
                return false;
        }
        return true;
    }
};
} // namespace reuse
} // namespace exchange
} // namespace jas

namespace jas {
namespace exchange {
namespace candidate_cache {
namespace rr = retention;
namespace cr = reuse;
namespace po = path_order;

struct BudgetTailEnd {};
namespace ca = support;
namespace sk = sparse_keys;

struct CachedCandidate {
    long long B;
    std::size_t key_id;
    unsigned active_count;
    int root;

    location::Entry locator() const { return {B, root, active_count}; }
};

struct ModelEntry {
    std::vector<CachedCandidate> items;
    std::size_t serial_end = 0;
};

struct CandidateStore {
    std::vector<ModelEntry> models;

    std::pair<std::size_t, location::Entry> locate(std::size_t serial) const {
        const auto it = std::upper_bound(
            models.begin(), models.end(), serial,
            [](std::size_t value, const ModelEntry &model) { return value < model.serial_end; });
        ca::require(it != models.end(), "cached candidate serial outside round");
        const std::size_t id = it - models.begin();
        const std::size_t first = id ? models[id - 1].serial_end : 0;
        return {id, it->items.at(serial - first).locator()};
    }
};

// Subtract old units on incoming anchors and newly certified followers to avoid double counting.
class SuffixDebits {
    std::size_t slots_;
    std::vector<long long> values_;
    std::vector<int> touched_;
    sk::Debit sorted_;
    bool ordered_ = true, dirty_ = false;

  public:
    std::uint64_t hash = 0, revision = 0;

    explicit SuffixDebits(std::size_t slots) : slots_(slots) {}

    void reset() {
        for (int label : touched_)
            values_[label] = 0;
        touched_.clear();
        sorted_.clear();
        ordered_ = true;
        dirty_ = false;
        hash = 0;
        ++revision;
    }

    void add(int label, long long credit) {
        if (values_.empty())
            values_.resize(slots_);
        auto &value = values_[label];
        if (value)
            hash ^= sk::KeyHash::part(label, value);
        else {
            if (!touched_.empty() && touched_.back() > label)
                ordered_ = false;
            touched_.push_back(label);
        }
        value += credit;
        hash ^= sk::KeyHash::part(label, value);
        dirty_ = true;
        ++revision;
    }

    const sk::Debit &items() {
        if (dirty_) {
            if (!ordered_)
                std::sort(touched_.begin(), touched_.end());
            ordered_ = true;
            sorted_.clear();
            sorted_.reserve(touched_.size());
            for (int label : touched_)
                sorted_.emplace_back(label, values_[label]);
            dirty_ = false;
        }
        return sorted_;
    }
};

// Algorithm 3. Accumulate a suffix and stop when its unavoidable cost exceeds the budget.
template <class Emit>
inline void visit_cold_hashed(const Graph &g, const std::vector<int> &A, const std::vector<int> &h,
                              const ca::Model &m, const rr::Labels &labels, Emit emit) {
    ca::require(m.edges.size() <= std::size_t(g.m), "model edge count outside graph");
    const rr::Mask no_required;
    SuffixDebits excluded(labels.weights.size());
    std::vector<int> degree(m.edges.size(), 0);
    for (const auto &role : m.roles)
        for (int p : role.positions())
            ++degree.at(p);
    const ca::Prepared prepared(g, A, h, m);
    po::enumerate(
        root_view::make(m),
        [&](const auto &roots, const auto &order) {
            excluded.reset();
            long long active_credit = 0;
            std::size_t permanent = 0;
            try {
                const auto observe = [&](const auto &o) {
                    if (!o.active_count)
                        return;
                    const int p = order.at(order.size() - o.active_count), e = m.edges.at(p);
                    permanent += degree.at(p) < m.source - 1;

                    if (permanent + o.required_count > A.size()) {
                        throw BudgetTailEnd{};
                    }
                    active_credit += static_cast<long long>(h[e]) - g.trussness[e];
                    for (auto part : labels.by_edge.at(e)) {
                        excluded.add(part.first, part.second);
                    }
                    const long long B = o.follower_uplift + active_credit - o.addition_credit;
                    if (o.budget_feasible()) {
                        emit(int(o.incoming.size()),
                             o.required_count ? o.required_mask : no_required, B, roots.front(),
                             o.active_count, excluded.items(), excluded.hash, excluded.revision);
                    }
                };
                prepared.scan_sparse_counts(order, observe);
            } catch (const BudgetTailEnd &) {
                // No larger suffix of this order can fit. Continue with the next root.
            }
        },
        A.size());
}

struct RoundInputs {
    std::vector<ca::Model> models;
    rr::Labels labels;
};

class Cache {
    bool ready_ = false;
    std::vector<int> anchors_;
    std::map<std::pair<int, int>, std::size_t> owner_;
    std::shared_ptr<const RoundInputs> previous_;
    std::vector<std::vector<int>> label_ids_;
    std::shared_ptr<CandidateStore> entries_;
    std::vector<sk::Key> keys_;

  public:
    template <class Emit>
    void construct(const Graph &g, const std::vector<int> &A, const std::vector<int> &h,
                   std::shared_ptr<const RoundInputs> inputs, Emit emit,
                   std::shared_ptr<CandidateStore> next) {
        const auto &models = inputs->models;
        const auto &labels = inputs->labels;
        std::size_t serial = 0;
        const rr::Mask empty_required((A.size() + 63) / 64, 0);
        const bool reuse = ready_ && anchors_.size() == A.size();

        ready_ = false;
        cr::Remapping remap(A, labels, anchors_, label_ids_);

        ca::require(next.get() != entries_.get() && next->models.empty(),
                    "candidate store must be fresh");
        next->models.resize(models.size());
        std::map<std::pair<int, int>, std::size_t> owner;
        sk::Interner interner(labels);
        constexpr auto no_id = std::numeric_limits<std::size_t>::max();
        std::vector<std::size_t> translated(reuse ? keys_.size() : 0, no_id);
        auto rebase_key = [&](std::size_t old_id) {
            auto &id = translated.at(old_id);
            if (id != no_id)
                return id;
            const auto &key = keys_.at(old_id);
            auto mask = remap.mask(key.required);
            auto debit = key.excluded;
            for (auto &d : debit) {
                d.first = remap.label_map.at(d.first);
                ca::require(d.first >= 0, "clean template lost local unit label");
            }
            if (!std::is_sorted(debit.begin(), debit.end()))
                std::sort(debit.begin(), debit.end());
            id = interner.identify(key.q, mask, debit);
            return id;
        };
        for (std::size_t j = 0; j < models.size(); ++j) {
            const auto &model = models[j];
            ca::require(!model.edges.empty(), "empty model");
            const auto identity = std::make_pair(model.source, model.edges.front());
            ca::require(owner.emplace(identity, j).second, "duplicate cache model identity");
            auto prior = reuse ? owner_.find(identity) : owner_.end();
            const bool exists = prior != owner_.end();
            const bool clean = exists &&
                               cr::same_model(previous_->models.at(prior->second), model) &&
                               remap.same_edge_labels(model, previous_->labels.by_edge, labels);
            auto &entry = next->models[j];
            if (clean) {
                auto &old = entries_->models.at(prior->second);
                entry = std::move(old);
                for (auto &item : entry.items)
                    item.key_id = rebase_key(item.key_id);
            } else {
                if (exists)
                    entries_->models.at(prior->second) = ModelEntry{};

                struct LastKey {
                    std::uint64_t revision = 0;
                    int q = -1;
                    rr::Mask required;
                    std::size_t id = 0;
                };

                LastKey last;
                visit_cold_hashed(
                    g, A, h, model, labels,
                    [&](int q, const rr::Mask &required, long long B, int root, std::size_t count,
                        const sk::Debit &debit, std::uint64_t hash, std::uint64_t revision) {
                        const auto &mask = required.empty() ? empty_required : required;

                        std::size_t id;
                        if (revision && last.revision == revision && last.q == q &&
                            last.required == mask)
                            id = last.id;
                        else {
                            id = interner.identify_hashed(q, mask, debit, hash);
                            if (revision) {
                                last.revision = revision;
                                last.q = q;
                                last.required = mask;
                                last.id = id;
                            }
                        }
                        entry.items.push_back({B, id, static_cast<unsigned>(count), root});
                    });
            }
            for (const auto &item : entry.items) {
                const auto &key = interner.record(item.key_id);
                emit(sk::Item{key, item.B, serial++});
            }
            entry.serial_end = serial;
        }
        anchors_ = A;
        previous_ = std::move(inputs);
        label_ids_ = std::move(remap.names);
        keys_ = std::move(interner).take_sparse_keys();
        entries_ = std::move(next);
        owner_ = std::move(owner);
        ready_ = true;
    }
};
} // namespace candidate_cache
} // namespace exchange
} // namespace jas
