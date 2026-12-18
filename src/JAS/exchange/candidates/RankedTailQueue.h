#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <vector>

namespace jas {
namespace exchange {
namespace suffix_domain {
// Bucketed peel queue for suffixes. Equal priorities are ordered by original edge ID.
class RankedTailQueue {
    using Word = std::uint64_t;
    std::vector<std::size_t> level_offsets_;
    std::size_t stride_ = 0, positions_;
    std::vector<Word> bits_;
    std::array<Word, 2> occupied_{};

    std::vector<std::size_t> directory_offsets_;
    std::vector<Word> directory_;
    std::size_t directory_capacity_ = 0, incidence_entries_ = 0;
    int first_wide_bucket_ = -1;
    bool wide_ = false;
    std::vector<int> rank_, position_, base_;
    int cached_bucket_ = -1;
    std::size_t cached_leaf_ = 0;

    static int first(Word word) { return __builtin_ctzll(word); }

    int rank_of(int p) const { return rank_.empty() ? p : rank_[p]; }

    int position_of(int r) const { return position_.empty() ? r : position_[r]; }

    static std::size_t directory_words(std::size_t buckets) {
        std::size_t total = 0;
        for (std::size_t words = (buckets + 63) / 64; words; words = (words + 63) / 64) {
            total += words;
            if (words == 1)
                break;
        }
        return total;
    }

    void prepare_directory(std::size_t buckets) {
        if (directory_capacity_ >= buckets)
            return;
        directory_offsets_.clear();
        std::size_t total = 0;
        for (std::size_t words = (buckets + 63) / 64; words; words = (words + 63) / 64) {
            directory_offsets_.push_back(total);
            total += words;
            if (words == 1)
                break;
        }
        directory_.assign(total, 0);
        directory_capacity_ = buckets;
    }

    void occupy(int bucket) {
        if (!wide_) {
            occupied_[bucket >> 6] |= Word{1} << (bucket & 63);
            return;
        }
        if (first_wide_bucket_ < 0 || bucket < first_wide_bucket_)
            first_wide_bucket_ = bucket;
        std::size_t index = static_cast<std::size_t>(bucket);
        for (std::size_t offset : directory_offsets_) {
            Word &word = directory_[offset + (index >> 6)];
            const Word old = word;
            word |= Word{1} << (index & 63);
            if (old)
                return;
            index >>= 6;
        }
    }

    void vacate(int bucket) {
        if (!wide_) {
            occupied_[bucket >> 6] &= ~(Word{1} << (bucket & 63));
            return;
        }
        std::size_t index = static_cast<std::size_t>(bucket);
        for (std::size_t offset : directory_offsets_) {
            Word &word = directory_[offset + (index >> 6)];
            word &= ~(Word{1} << (index & 63));
            if (word)
                break;
            index >>= 6;
        }
        if (first_wide_bucket_ != bucket)
            return;
        if (directory_[directory_offsets_.back()] == 0) {
            first_wide_bucket_ = -1;
            return;
        }
        index = 0;
        for (auto it = directory_offsets_.rbegin(); it != directory_offsets_.rend(); ++it)
            index = index * 64 + first(directory_[*it + index]);
        first_wide_bucket_ = static_cast<int>(index);
    }

    void insert_bit(int bucket, int rank) {
        const std::size_t row = static_cast<std::size_t>(bucket) * stride_;
        std::size_t index = static_cast<std::size_t>(rank);
        const std::size_t leaf = index >> 6;
        if (cached_bucket_ == bucket && leaf < cached_leaf_)
            cached_leaf_ = leaf;
        for (std::size_t offset : level_offsets_) {
            auto &word = bits_[row + offset + (index >> 6)];
            const Word old = word;
            word |= Word{1} << (index & 63);
            if (old)
                return;
            index >>= 6;
        }
        occupy(bucket);
    }

    void unlink_empty_leaf(int bucket, std::size_t row, std::size_t leaf) {
        if (cached_bucket_ == bucket && cached_leaf_ == leaf)
            cached_bucket_ = -1;
        std::size_t index = leaf;
        for (std::size_t level = 1; level < level_offsets_.size(); ++level) {
            auto &word = bits_[row + level_offsets_[level] + (index >> 6)];
            word &= ~(Word{1} << (index & 63));
            if (word)
                return;
            index >>= 6;
        }
        vacate(bucket);
    }

    void erase_bit(int bucket, int rank) {
        const std::size_t row = static_cast<std::size_t>(bucket) * stride_;
        const std::size_t leaf = static_cast<std::size_t>(rank) >> 6;
        auto &word = bits_[row + leaf];
        word &= ~(Word{1} << (rank & 63));
        if (!word)
            unlink_empty_leaf(bucket, row, leaf);
    }

  public:
    explicit RankedTailQueue(const std::vector<int> &edges, std::size_t incidence_entries = 0)
        : positions_(edges.size()), incidence_entries_(incidence_entries) {
        for (std::size_t words = (positions_ + 63) / 64; words; words = (words + 63) / 64) {
            level_offsets_.push_back(stride_);
            stride_ += words;
            if (words == 1)
                break;
        }
        if (!std::is_sorted(edges.begin(), edges.end())) {
            position_.resize(positions_);
            std::iota(position_.begin(), position_.end(), 0);
            std::sort(position_.begin(), position_.end(), [&](int a, int b) {
                return edges[a] != edges[b] ? edges[a] < edges[b] : a < b;
            });
            rank_.resize(positions_);
            for (std::size_t r = 0; r < position_.size(); ++r)
                rank_[position_[r]] = static_cast<int>(r);
        }
    }

    bool prepare(int max_finite, int threshold) {
        constexpr int unreachable = std::numeric_limits<int>::max() / 4;
        if (!stride_ || max_finite >= unreachable || threshold <= 0)
            return false;
        const auto buckets =
            (static_cast<std::uint64_t>(max_finite) + 2) * static_cast<unsigned>(threshold);
        if (buckets > static_cast<std::uint64_t>(std::numeric_limits<int>::max()))
            return false;
        const auto count = static_cast<std::size_t>(buckets);
        const bool use_wide = count > 128;
        const auto one_entry_words = positions_ * (4 * sizeof(int)) / sizeof(Word);
        const auto limit =
            use_wide ? std::max(one_entry_words, incidence_entries_ / (sizeof(Word) / sizeof(int)))
                     : one_entry_words;
        const std::size_t overhead = use_wide ? directory_words(count) : 0;
        if (overhead > limit || count > (limit - overhead) / stride_)
            return false;
        cached_bucket_ = -1;
        if (!empty()) {
            std::fill(bits_.begin(), bits_.end(), Word{0});
            occupied_ = {};
            std::fill(directory_.begin(), directory_.end(), Word{0});
        }
        first_wide_bucket_ = -1;
        wide_ = use_wide;
        if (wide_)
            prepare_directory(count);
        const auto wanted = count * stride_;
        if (bits_.size() < wanted)
            bits_.resize(wanted, 0);
        if (base_.empty())
            base_.resize(positions_);
        return true;
    }

    void initialize(int p, int distance, int max_finite, int support, int threshold) {
        constexpr int unreachable = std::numeric_limits<int>::max() / 4;
        base_[p] = (distance == unreachable ? 0 : max_finite - distance + 1) * threshold;
        if (support < threshold)
            insert_bit(base_[p] + support, rank_of(p));
    }

    void decrease(int p, int old_support, int new_support, int threshold) {
        const int rank = rank_of(p);
        if (old_support < threshold)
            erase_bit(base_[p] + old_support, rank);
        insert_bit(base_[p] + new_support, rank);
    }

    bool empty() const {
        return wide_ ? first_wide_bucket_ < 0 : (occupied_[0] | occupied_[1]) == 0;
    }

    int pop() {
        const int bucket = wide_ ? first_wide_bucket_
                                 : (occupied_[0] ? first(occupied_[0]) : 64 + first(occupied_[1]));
        const std::size_t row = static_cast<std::size_t>(bucket) * stride_;

        if (bucket != cached_bucket_) {
            std::size_t index = 0;
            for (std::size_t level = level_offsets_.size() - 1; level > 0; --level)
                index = index * 64 + first(bits_[row + level_offsets_[level] + index]);
            cached_leaf_ = index;
            cached_bucket_ = bucket;
        }
        const std::size_t leaf = cached_leaf_;
        Word &word = bits_[row + leaf];
        const Word old = word;
        const int rank = static_cast<int>(64 * leaf + first(old));
        word = old & (old - 1);
        if (!word)
            unlink_empty_leaf(bucket, row, leaf);
        return position_of(rank);
    }
};
} // namespace suffix_domain
} // namespace exchange
} // namespace jas
