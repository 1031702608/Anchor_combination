#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

namespace jas {
namespace retention_labels {
using Mask = std::vector<std::uint64_t>;

inline void require(bool test, const char *message) {
    if (!test)
        throw std::invalid_argument(message);
}

struct NumericLess {
    bool operator()(const Mask &a, const Mask &b) const {
        return std::lexicographical_compare(a.rbegin(), a.rend(), b.rbegin(), b.rend());
    }
};

inline int count(const Mask &a) {
    int n = 0;
    for (auto x : a)
        n += __builtin_popcountll(x);
    return n;
}

inline bool subset(const Mask &a, const Mask &b) {
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i] & ~b[i])
            return false;
    return true;
}

inline Mask unite(Mask a, const Mask &b) {
    for (std::size_t i = 0; i < a.size(); ++i)
        a[i] |= b[i];
    return a;
}

inline bool crosses(const Mask &a, const Mask &b) {
    bool meet = false;
    for (std::size_t i = 0; i < a.size(); ++i)
        meet = meet || (a[i] & b[i]);
    return meet && !subset(a, b) && !subset(b, a);
}

struct Value {
    long long score = -1;
    Mask kept;
};

inline bool better(const Value &a, const Value &b) {
    if (a.score != b.score)
        return a.score > b.score;
    if (a.score < 0)
        return false;
    for (std::size_t i = 0; i < a.kept.size(); ++i) {
        const auto diff = a.kept[i] ^ b.kept[i];
        if (diff)
            return (a.kept[i] & (diff & (~diff + 1))) != 0;
    }
    return false;
}

class Tree {
    int b_;
    std::size_t words_;
    Mask full_;
    std::vector<Mask> labels_, nodes_;
    std::vector<int> cover_, node_label_, sizes_;
    std::vector<std::vector<int>> children_;

    struct Leaf {
        int bit;
        int label;
    };

    std::vector<std::vector<Leaf>> siblings_;
    std::vector<bool> grouped_leaf_;
    int root_ = -1;

  public:
    // Algorithm 5. Attach each node to its smallest strict superset.
    Tree(int b, std::vector<Mask> labels, std::vector<int> cover)
        : b_(b), words_((b + 63) / 64), full_(words_, ~std::uint64_t{0}),
          labels_(std::move(labels)), cover_(std::move(cover)) {
        require(b > 0, "empty anchor universe");
        if (b % 64)
            full_.back() = (std::uint64_t{1} << (b % 64)) - 1;
        std::vector<bool> removed(labels_.size(), false);
        for (int j : cover_) {
            require(j >= 0 && std::size_t(j) < labels_.size() && !removed[j], "cover identity");
            removed[j] = true;
        }
        std::map<Mask, int, NumericLess> unique;
        for (std::size_t j = 0; j < labels_.size(); ++j) {
            require(labels_[j].size() == words_ && subset(labels_[j], full_) &&
                        count(labels_[j]) > 0,
                    "label mask");
            require(unique.emplace(labels_[j], int(j)).second, "duplicate label");
            if (!removed[j])
                nodes_.push_back(labels_[j]);
        }
        for (int j = 0; j < b_; ++j) {
            Mask leaf(words_, 0);
            leaf[j / 64] |= std::uint64_t{1} << (j % 64);
            nodes_.push_back(leaf);
        }
        nodes_.push_back(full_);
        std::sort(nodes_.begin(), nodes_.end(), NumericLess{});
        nodes_.erase(std::unique(nodes_.begin(), nodes_.end()), nodes_.end());
        std::sort(nodes_.begin(), nodes_.end(), [](const Mask &a, const Mask &b) {
            const int x = count(a), y = count(b);
            return x != y ? x < y : NumericLess{}(a, b);
        });
        children_.resize(nodes_.size());
        for (std::size_t i = 0; i < nodes_.size(); ++i) {
            sizes_.push_back(count(nodes_[i]));
            auto found = unique.find(nodes_[i]);
            node_label_.push_back(found == unique.end() || removed[found->second] ? -1
                                                                                  : found->second);
            if (nodes_[i] == full_) {
                root_ = i;
                continue;
            }
            int parent = -1;
            for (std::size_t j = i + 1; j < nodes_.size(); ++j)
                if (subset(nodes_[i], nodes_[j])) {
                    parent = j;
                    break;
                }
            require(parent >= 0, "missing parent");
            children_[parent].push_back(i);
        }
        require(root_ >= 0, "missing root");
        siblings_.resize(nodes_.size());
        grouped_leaf_.resize(nodes_.size());
        for (std::size_t n = 0; n < nodes_.size(); ++n) {
            auto &children = children_[n];
            const auto singletons = std::count_if(children.begin(), children.end(),
                                                  [&](int child) { return sizes_[child] == 1; });
            if (singletons < 2)
                continue;
            children.erase(
                std::remove_if(children.begin(), children.end(),
                               [&](int child) {
                                   if (sizes_[child] != 1)
                                       return false;
                                   const auto &mask = nodes_[child];
                                   auto word = std::find_if(mask.begin(), mask.end(),
                                                            [](auto bits) { return bits != 0; });
                                   int bit = 64 * int(word - mask.begin()) + __builtin_ctzll(*word);
                                   siblings_[n].push_back({bit, node_label_[child]});
                                   grouped_leaf_[child] = true;
                                   return true;
                               }),
                children.end());
        }
    }

    Value solve(const std::vector<long long> &weights, const Mask &forced, int k) const {
        require(weights.size() == labels_.size() && forced.size() == words_ &&
                    subset(forced, full_) && k >= 0 && k <= b_,
                "solve dimensions");
        Value out;

        // Use the smaller of the retained and removed budgets to index the same DP states.
        const bool count_removed = b_ - k < k;
        const int limit = count_removed ? b_ - k : k;

        std::vector<std::vector<Value>> tables(nodes_.size());
        std::vector<Value> next;
        const auto reset = [](std::vector<Value> &tab, std::size_t size) {
            tab.resize(size);
            for (auto &value : tab)
                value.score = -1;
        };

        struct RankedLeaf {
            int bit;
            long long reward;
        };

        std::vector<std::vector<RankedLeaf>> ranked(nodes_.size());
        for (std::size_t n = 0; n < nodes_.size(); ++n) {
            for (const auto leaf : siblings_[n])
                ranked[n].push_back({leaf.bit, leaf.label < 0 ? 0 : weights[leaf.label]});
            std::sort(ranked[n].begin(), ranked[n].end(), [](auto a, auto b) {
                return a.reward != b.reward ? a.reward > b.reward : a.bit < b.bit;
            });
        }
        Mask previous, changed(words_);

        // Algorithm 6. Merge disjoint subtrees, reusing tables whose forced leaves did not change.
        auto laminar = [&](const Mask &must) -> Value {
            if (!previous.empty())
                for (std::size_t w = 0; w < words_; ++w)
                    changed[w] = previous[w] ^ must[w];
            for (std::size_t n = 0; n < nodes_.size(); ++n) {
                if (grouped_leaf_[n])
                    continue;
                if (!previous.empty()) {
                    std::size_t w = 0;
                    while (w < words_ && !(nodes_[n][w] & changed[w]))
                        ++w;
                    if (w == words_)
                        continue;
                }
                auto &tab = tables[n];
                if (sizes_[n] == 1) {
                    reset(tab, std::min(1, limit) + 1);
                    const int kept_slot = count_removed ? 0 : 1;
                    const int removed_slot = 1 - kept_slot;
                    if (kept_slot <= limit)
                        tab[kept_slot] = {0, nodes_[n]};
                    if (removed_slot <= limit && !subset(nodes_[n], must))
                        tab[removed_slot] = {0, Mask(words_, 0)};
                } else {
                    const auto &leaves = ranked[n];
                    reset(tab, std::min<int>(limit, leaves.size()) + 1);
                    Value start{0, Mask(words_, 0)};
                    int slot = 0;
                    for (auto leaf : leaves) {
                        const auto bit = std::uint64_t{1} << (leaf.bit % 64);
                        if (count_removed || (must[leaf.bit / 64] & bit)) {
                            start.score += leaf.reward;
                            start.kept[leaf.bit / 64] |= bit;
                            if (!count_removed)
                                ++slot;
                        }
                    }
                    if (slot <= limit) {
                        tab[slot] = std::move(start);
                        for (std::size_t i = 0; i < leaves.size() && slot < limit; ++i) {
                            const auto leaf = leaves[count_removed ? leaves.size() - 1 - i : i];
                            const auto bit = std::uint64_t{1} << (leaf.bit % 64);
                            if (must[leaf.bit / 64] & bit)
                                continue;
                            tab[slot + 1] = tab[slot];
                            auto &value = tab[++slot];
                            value.score += count_removed ? -leaf.reward : leaf.reward;
                            value.kept[leaf.bit / 64] ^= bit;
                        }
                    }
                    for (int child : children_[n]) {
                        const auto &sub = tables[child];
                        reset(next, std::min<std::size_t>(limit, tab.size() + sub.size() - 2) + 1);
                        for (std::size_t a = 0; a < tab.size(); ++a)
                            if (tab[a].score >= 0)
                                for (std::size_t c = 0; c < sub.size(); ++c)
                                    if (sub[c].score >= 0) {
                                        if (a + c > std::size_t(limit))
                                            continue;
                                        const auto &left = tab[a].kept;
                                        const auto &right = sub[c].kept;
                                        const long long score = tab[a].score + sub[c].score;
                                        auto &target = next[a + c];
                                        if (score < target.score)
                                            continue;

                                        // Resolve ties by the first differing anchor bit. Form the
                                        // full union only for a winning split.
                                        if (score == target.score) {
                                            bool wins = false;
                                            for (std::size_t w = 0; w < left.size(); ++w) {
                                                const auto word = left[w] | right[w];
                                                const auto diff = word ^ target.kept[w];
                                                if (diff) {
                                                    wins = (word & (diff & (~diff + 1))) != 0;
                                                    break;
                                                }
                                            }
                                            if (!wins)
                                                continue;
                                        }
                                        target.score = score;
                                        target.kept.resize(words_);
                                        for (std::size_t w = 0; w < words_; ++w)
                                            target.kept[w] = left[w] | right[w];
                                    }
                        tab.swap(next);
                    }
                }
                const std::size_t full_slot = count_removed ? 0 : sizes_[n];
                if (node_label_[n] >= 0 && full_slot < tab.size() && tab[full_slot].score >= 0)
                    tab[full_slot].score += weights[node_label_[n]];
            }
            previous = must;
            return tables[root_][limit];
        };

        if (count(forced) > k)
            return out;

        // Algorithm 7. Bound each crossing-label branch with the optimal tree score and remaining
        // bonuses.
        Value root_best = laminar(forced);
        std::vector<int> active;
        Mask all_required = forced;
        long long total = 0;
        for (int label : cover_) {
            if (weights[label] == 0)
                continue;
            active.push_back(label);
            total += weights[label];
            all_required = unite(std::move(all_required), labels_[label]);
        }
        if (subset(all_required, root_best.kept)) {
            root_best.score += total;
            out = std::move(root_best);
        } else {
            std::map<Mask, Value, NumericLess> memo;
            const std::size_t entry_bytes = sizeof(Mask) + sizeof(Value) + 4 * sizeof(void *) +
                                            2 * words_ * sizeof(std::uint64_t);
            const std::size_t memo_limit = (16u * 1024u * 1024u) / entry_bytes;
            auto completion = [&](const Mask &must) {
                auto found = memo.find(must);
                if (found != memo.end())
                    return found->second;
                Value value = laminar(must);
                if (memo.size() < memo_limit)
                    memo.emplace(must, value);
                return value;
            };

            if (count(all_required) <= k) {
                out = completion(all_required);
                out.score += total;
            }
            std::stable_sort(active.begin(), active.end(),
                             [&](int a, int b) { return weights[a] > weights[b]; });
            std::vector<bool> skipped(labels_.size(), false);
            auto can_improve = [&](const Value &base, long long score) {
                if (score != out.score)
                    return score > out.score;

                return better(Value{score, base.kept}, out);
            };
            std::function<void(const Mask &, const Value &, long long)> search =
                [&](const Mask &must, const Value &base, long long available) {
#if !defined(JAS_DISABLE_BNB)
                    const long long upper = base.score + available;
                    if (!can_improve(base, upper))
                        return;
#else
                    (void)available;
#endif
                    long long realized = base.score;
                    int split = -1;
                    for (int label : active) {
                        if (subset(labels_[label], base.kept))
                            realized += weights[label];
                        else if (split < 0 && !skipped[label])
                            split = label;
                    }
                    if (can_improve(base, realized))
                        out = {realized, base.kept};
#if !defined(JAS_DISABLE_BNB)
                    if (split < 0 || !can_improve(base, upper))
                        return;
#else
                    if (split < 0)
                        return;
#endif

                    auto next = unite(must, labels_[split]);
                    if (count(next) <= k) {
                        const Value with = completion(next);
                        search(next, with, available);
                    }
#if !defined(JAS_DISABLE_BNB)
                    if (can_improve(base, upper - weights[split])) {
                        skipped[split] = true;
                        search(must, base, available - weights[split]);
                        skipped[split] = false;
                    }
#else
                    skipped[split] = true;
                    search(must, base, available - weights[split]);
                    skipped[split] = false;
#endif
                };
            search(forced, root_best, total);
        }
        return out;
    }
};
} // namespace retention_labels
} // namespace jas
