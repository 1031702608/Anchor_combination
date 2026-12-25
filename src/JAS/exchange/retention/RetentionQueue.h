#pragma once
#include "JAS/Exchange.h"
#include "JAS-GD/GreedyDrop.h"

#include <algorithm>
#include <boost/multiprecision/cpp_int.hpp>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <queue>
#include <unordered_map>
#include <utility>
#include <vector>

#include "JAS/exchange/retention/TreeDP.h"
#include "JAS/exchange/retention/RetentionCandidates.h"

namespace jas {
namespace retention_budget_upper {
namespace rl = retention_labels;
using Big = boost::multiprecision::cpp_int;

inline long long add(long long a, long long b) {
    rl::require(b >= 0 && a <= std::numeric_limits<long long>::max() - b,
                "upper sum overflow/negative weight");
    return a + b;
}

// Use exact integer arithmetic for the fractional upper bound on retained gain.
class Bounds {
    int b_;
    std::size_t words_;
    rl::Mask full_;
    const std::vector<rl::Mask> &labels_;
    using Fixed128 = boost::multiprecision::uint128_t;
    using Fixed256 = boost::multiprecision::uint256_t;
    using Fixed512 = boost::multiprecision::uint512_t;
    static_assert(std::numeric_limits<Fixed256>::digits == 256 &&
                      std::numeric_limits<Fixed512>::digits == 512,
                  "unexpected fixed upper integer width");
    Big scale_ = 1;
    std::vector<Big> ratios_;
    Fixed128 scale128_ = 1;
    std::vector<Fixed128> ratios128_;
    Fixed256 scale256_ = 1;
    std::vector<Fixed256> ratios256_;
    Fixed512 scale512_ = 1;
    std::vector<Fixed512> ratios512_;
    int storage_bits_ = 0;

  public:
    struct Validated {
        int remaining;
        long long total;
    };

  private:
    int remaining(const rl::Mask &label, const rl::Mask &forced) const {
        int d = 0;
        for (std::size_t j = 0; j < words_; ++j)
            d += __builtin_popcountll(label[j] & ~forced[j]);
        return d;
    }

    template <class Number>
    long long shared_storage(const std::vector<long long> &weights, const rl::Mask &forced,
                             Validated checked, const Number &scale,
                             const std::vector<Number> &ratios) const {
        const int t = checked.remaining;
        rl::require(!ratios.empty(), "missing upper-bound coefficients");
        long long constant = weights.back();
        std::vector<Number> coefficients(b_);
        for (std::size_t j = 0; j < labels_.size(); ++j) {
            if (weights[j] == 0)
                continue;
            const auto &s = labels_[j];
            const int d = remaining(s, forced);
            if (!d) {
                constant += weights[j];
                continue;
            }

            const Number value = ratios[d] * weights[j];
            for (std::size_t word = 0; word < words_; ++word) {
                auto bits = s[word] & ~forced[word];
                while (bits) {
                    const auto bit = __builtin_ctzll(bits);
                    coefficients[word * 64 + bit] += value;
                    bits &= bits - 1;
                }
            }
        }
        std::size_t free_count = 0;
        for (int a = 0; a < b_; ++a)
            if (!(forced[a / 64] >> (a % 64) & 1)) {
                if (free_count != static_cast<std::size_t>(a))
                    coefficients[free_count] = std::move(coefficients[a]);
                ++free_count;
            }
        if (t > 0 && std::size_t(t) < free_count)
            std::nth_element(coefficients.begin(), coefficients.begin() + t,
                             coefficients.begin() + free_count,
                             [](const Number &a, const Number &b) { return a > b; });
        Number value = 0;
        for (int j = 0; j < t; ++j)
            value += coefficients[j];
        value = value / scale + constant;
        if (value > checked.total)
            return checked.total;
        rl::require(value >= 0, "negative shared upper");
        return value.template convert_to<long long>();
    }

  public:
    Bounds(int b, const std::vector<rl::Mask> &labels)
        : b_(b), words_(b >= 0 ? (std::size_t(b) + 63) / 64 : 0), full_(words_, ~std::uint64_t{0}),
          labels_(labels) {
        rl::require(b >= 0, "negative upper budget");
        if (b % 64)
            full_.back() = (std::uint64_t{1} << (b % 64)) - 1;
        for (const auto &s : labels_)
            rl::require(s.size() == words_ && rl::subset(s, full_) && rl::count(s) > 0,
                        "upper label mask");
        int maximum_denominator = 0;
        for (const auto &label : labels_)
            maximum_denominator = std::max(maximum_denominator, rl::count(label));

        for (int d = 1; d <= maximum_denominator; ++d) {
            const unsigned rem = (scale_ % d).convert_to<unsigned>();
            scale_ *= unsigned(d) / std::gcd(rem, unsigned(d));
        }

        const std::size_t weighted_bits = std::size_t(boost::multiprecision::msb(scale_)) + 1 + 63;
        if (weighted_bits <= 128) {
            storage_bits_ = 128;
            scale128_ = Fixed128(scale_);
            rl::require(Big(scale128_) == scale_, "fixed upper scale truncation");
            ratios128_.resize(std::size_t(maximum_denominator) + 1);
            for (int d = 1; d <= maximum_denominator; ++d)
                ratios128_[d] = scale128_ / d;
        } else if (weighted_bits <= 256) {
            storage_bits_ = 256;
            scale256_ = Fixed256(scale_);
            rl::require(Big(scale256_) == scale_, "fixed upper scale truncation");
            ratios256_.resize(std::size_t(maximum_denominator) + 1);
            for (int d = 1; d <= maximum_denominator; ++d)
                ratios256_[d] = scale256_ / d;
        } else if (weighted_bits <= 512) {
            storage_bits_ = 512;
            scale512_ = Fixed512(scale_);
            rl::require(Big(scale512_) == scale_, "fixed upper scale truncation");
            ratios512_.resize(std::size_t(maximum_denominator) + 1);
            for (int d = 1; d <= maximum_denominator; ++d)
                ratios512_[d] = scale512_ / d;
        } else {
            ratios_.resize(std::size_t(maximum_denominator) + 1);
            for (int d = 1; d <= maximum_denominator; ++d)
                ratios_[d] = scale_ / d;
        }
    }

    long long individual(const std::vector<long long> &weights, const rl::Mask &forced,
                         Validated checked) const {
        const int t = checked.remaining;
        long long value = weights.back();
        for (std::size_t j = 0; j < labels_.size(); ++j)
            if (remaining(labels_[j], forced) <= t)
                value += weights[j];
        return value;
    }

    long long shared(const std::vector<long long> &weights, const rl::Mask &forced,
                     Validated checked) const {
        if (storage_bits_ == 128)
            return shared_storage(weights, forced, checked, scale128_, ratios128_);
        if (storage_bits_ == 256)
            return shared_storage(weights, forced, checked, scale256_, ratios256_);
        if (storage_bits_ == 512)
            return shared_storage(weights, forced, checked, scale512_, ratios512_);
        return shared_storage(weights, forced, checked, scale_, ratios_);
    }
};
} // namespace retention_budget_upper
} // namespace jas

namespace jas {
namespace exchange {
namespace ranking {
namespace rr = retention;
namespace rl = jas::retention_labels;
namespace bu = jas::retention_budget_upper;

// Algorithm 8. Rank by certified upper bounds, solving a retention problem only when its group
// reaches the top.
class Queue {
    struct Member {
        long long B;
        std::size_t serial;
    };

    using Location = std::pair<std::size_t, location::Entry>;
    std::function<Location(std::size_t)> cached_location_;

    struct Group {
        std::shared_ptr<const sparse_keys::Record> record;

        const rr::Key &key() const { return record->key(); }

        long long weight_sum = 0;
        Member best{};
        bool known = false, bounded = false;
        long long retained = 0, upper = 0;
        rl::Mask kept;
    };

    struct Head {
        long long bound;
        std::size_t serial, group;
    };

    struct Lower {
        bool operator()(const Head &a, const Head &b) const {
            return a.bound != b.bound ? a.bound < b.bound : a.serial > b.serial;
        }
    };

    const rr::Labels &labels_;
    int b_;
    bool ready_ = false;
    Mode mode_;
    std::unique_ptr<rl::GreedyDrop> greedy_;
    std::unique_ptr<rl::Tree> tree_;
    std::unique_ptr<bu::Bounds> bounds_;
    std::unordered_map<const sparse_keys::Record *, std::size_t> shared_ids_;
    std::shared_ptr<const sparse_keys::Context> shared_context_;
    std::vector<Group> groups_;
    std::priority_queue<Head, std::vector<Head>, Lower> heap_;

    template <class Item> void offer(std::size_t id, const Item &item, bool first) {
        auto &g = groups_[id];
        if (!first && (item.B < g.best.B || (item.B == g.best.B && item.serial >= g.best.serial)))
            return;
        g.best = {item.B, item.serial};
    }

    void validate_group(const rr::Key &key) const {
        const auto words = (static_cast<std::size_t>(b_) + 63) / 64;
        rr::ca::require(key.q > 0 && key.q <= b_ && key.required.size() == words &&
                            (b_ % 64 == 0 || !(key.required.back() >> (b_ % 64))) &&
                            rl::count(key.required) <= b_ - key.q,
                        "queue q/D feasibility");
        rr::ca::require(key.weights.size() == labels_.masks.size() + 1, "queue label dimensions");
    }

    void solve(Group &g) {
        rr::ca::require(!g.known, "group already solved");
        const auto &key = g.key();
        if (greedy_) {
            auto [kept, retained] = greedy_->retain(key.required, key.q, key.weights);
            g.kept = std::move(kept);
            g.retained = retained;
        } else {
            auto w = key.weights;
            const auto constant = w.back();
            w.pop_back();
            auto result = tree_->solve(w, key.required, b_ - key.q);
            rr::ca::require(result.score >= 0, "infeasible retention problem");
            g.retained = bu::add(constant, result.score);
            g.kept = std::move(result.kept);
        }
        g.known = true;
        rr::ca::require(g.retained <= g.upper, "unsafe budget upper");
    }

    void refine(Group &g) {
        rr::ca::require(!g.known && !g.bounded && bool(bounds_), "bound lifecycle");
        const auto &key = g.key();
        const bu::Bounds::Validated checked{b_ - key.q - rl::count(key.required), g.weight_sum};
        long long upper = bounds_->individual(key.weights, key.required, checked);
#if !defined(JAS_DISABLE_UB)
        if (bu::add(g.best.B, upper) > labels_.units) {
            upper = std::min(upper, bounds_->shared(key.weights, key.required, checked));
        }
#endif
        g.bounded = true;
        g.upper = upper;
    }

    void push(std::size_t id) {
        const auto &g = groups_.at(id);
        const auto &m = g.best;
        const auto bound = g.known
                               ? bu::add(m.B, g.retained)
                               : (g.bounded ? bu::add(m.B, g.upper) : bu::add(m.B, g.weight_sum));
        rr::ca::require(bound <= bu::add(m.B, g.weight_sum),
                        "queue exact/bounded value above upper");
        if (bound > labels_.units)
            heap_.push({bound, m.serial, id});
    }

  public:
    Queue(const rr::Labels &labels, int b, Mode mode) : labels_(labels), b_(b), mode_(mode) {
        bounds_ = std::make_unique<bu::Bounds>(b, labels.masks);
        if (mode_ == Mode::GreedyDrop)
            greedy_ = std::make_unique<rl::GreedyDrop>(b, labels.masks);
        else
            tree_ = std::make_unique<rl::Tree>(b, labels.masks, labels.cover);
    }

    void use_cached_locations(std::function<Location(std::size_t)> lookup) {
        rr::ca::require(!ready_ && groups_.empty() && !cached_location_ && bool(lookup),
                        "cached locator must be attached before insertion");
        cached_location_ = std::move(lookup);
    }

    void insert(sparse_keys::Item item) {
        rr::ca::require(!ready_ && b_ > 0 && bool(item.key), "shared queue insert lifecycle");
        // Single-swap variants filter on the incoming cost, before grouping.
        if (mode_ == Mode::Single && item.key->key().q != 1)
            return;
        const auto found = shared_ids_.find(item.key.get());
        std::size_t id = groups_.size();
        const bool first = found == shared_ids_.end();
        if (!first) {
            id = found->second;
        } else {
            const auto &record = *item.key;
            rr::ca::require(record.context()->labels == &labels_,
                            "shared key belongs to different labels");
            rr::ca::require(!shared_context_ || shared_context_ == record.context(),
                            "multiple key interning contexts");
            validate_group(record.key());
            shared_context_ = record.context();
            Group g;
            g.weight_sum = record.sum();
            g.record = item.key;
            groups_.push_back(std::move(g));
            shared_ids_.emplace(item.key.get(), id);
        }
        offer(id, item, first);
    }

    void prepare() {
        rr::ca::require(!ready_, "queue prepared twice");
        ready_ = true;
        for (std::size_t j = 0; j < groups_.size(); ++j) {
            push(j);
        }
    }

    std::optional<rr::Selection> next() {
        rr::ca::require(ready_, "queue not prepared");
        while (!heap_.empty()) {
            const auto head = heap_.top();
            heap_.pop();
            auto &g = groups_.at(head.group);
            if (!g.known) {
                if (!g.bounded)
                    refine(g);
                else
                    solve(g);
                push(head.group);
                continue;
            }
            const auto m = g.best;
            const auto serial = m.serial;
            rr::ca::require(head.serial == serial && head.bound == bu::add(m.B, g.retained),
                            "stale queue head");
            const auto location = cached_location_(serial);
            rr::Item item{g.key(), location.first, serial, location.second};
            rr::Selection result{head.bound, std::move(item), g.kept};
            return result;
        }
        return std::nullopt;
    }
};
} // namespace ranking
} // namespace exchange
} // namespace jas
