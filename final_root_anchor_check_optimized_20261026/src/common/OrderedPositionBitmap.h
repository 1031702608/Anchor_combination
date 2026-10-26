#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>

namespace atr { namespace anchor_replacement {

// Bounded ordered set of local core positions. Mutations invalidate iterators.
// Iteration visits only nonempty words and returns positions in ascending order.
class OrderedPositionBitmap {
public:
    static constexpr int capacity = 4096;
    using size_type = std::size_t;

private:
    std::array<std::uint64_t, 64> words_{};
    std::uint64_t summary_ = 0;
    size_type size_ = 0;

    static void check_position(int position) {
        if (position < 0 || position >= capacity)
            throw std::out_of_range("OrderedPositionBitmap position outside [0,4096)");
    }

public:
    OrderedPositionBitmap() noexcept = default;

    // Returns whether a new position was inserted; duplicates have no effect.
    bool insert(int position) {
        check_position(position);
        const auto block = static_cast<unsigned>(position) / 64;
        const auto bit = std::uint64_t{1} << (static_cast<unsigned>(position) % 64);
        auto& word = words_[block];
        if (word & bit) return false;
        word |= bit;
        summary_ |= std::uint64_t{1} << block;
        ++size_;
        return true;
    }

    // Matches set::erase(key): returns one if present, otherwise zero.
    size_type erase(int position) {
        check_position(position);
        const auto block = static_cast<unsigned>(position) / 64;
        const auto bit = std::uint64_t{1} << (static_cast<unsigned>(position) % 64);
        auto& word = words_[block];
        if (!(word & bit)) return 0;
        word &= ~bit;
        if (!word) summary_ &= ~(std::uint64_t{1} << block);
        --size_;
        return 1;
    }

    size_type size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }

    class const_iterator {
        friend class OrderedPositionBitmap;
        const OrderedPositionBitmap* owner_ = nullptr;
        std::uint64_t remaining_words_ = 0;
        std::uint64_t remaining_bits_ = 0;
        unsigned block_ = 0;
        int position_ = capacity;

        // No count-trailing-zero operation is evaluated on a zero word.
        void next_word() noexcept {
            while (remaining_words_) {
                block_ = static_cast<unsigned>(__builtin_ctzll(remaining_words_));
                remaining_words_ &= remaining_words_ - 1;
                remaining_bits_ = owner_->words_[block_];
                if (remaining_bits_) {
                    position_ = static_cast<int>(
                        block_ * 64 + __builtin_ctzll(remaining_bits_));
                    return;
                }
            }
            remaining_bits_ = 0;
            position_ = capacity;
        }

        explicit const_iterator(const OrderedPositionBitmap* owner, bool at_end) noexcept
            : owner_(owner), remaining_words_(at_end ? 0 : owner->summary_) {
            if (!at_end) next_word();
        }

    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = int;
        using difference_type = std::ptrdiff_t;
        using pointer = void;
        using reference = int;

        const_iterator() noexcept = default;
        int operator*() const noexcept { return position_; }

        const_iterator& operator++() noexcept {
            if (position_ == capacity) return *this;
            // remaining_bits_ contains the currently returned set bit.
            remaining_bits_ &= remaining_bits_ - 1;
            if (remaining_bits_) {
                position_ = static_cast<int>(
                    block_ * 64 + __builtin_ctzll(remaining_bits_));
            } else {
                next_word();
            }
            return *this;
        }

        const_iterator operator++(int) noexcept {
            auto previous = *this;
            ++*this;
            return previous;
        }

        friend bool operator==(const const_iterator& left,
                               const const_iterator& right) noexcept {
            return left.owner_ == right.owner_ && left.position_ == right.position_;
        }
        friend bool operator!=(const const_iterator& left,
                               const const_iterator& right) noexcept {
            return !(left == right);
        }
    };

    const_iterator begin() const noexcept { return const_iterator(this, false); }
    const_iterator end() const noexcept { return const_iterator(this, true); }
};

}} // namespace atr::anchor_replacement
