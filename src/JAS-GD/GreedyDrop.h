#pragma once
#include "JAS/exchange/retention/TreeDP.h"
#include <algorithm>
#include <limits>
#include <utility>
#include <vector>

namespace jas {
namespace retention_labels {

// Greedy deletion on the exact same dependency-table objective W_C(S):
// at each step remove the eligible old anchor outside `required` with minimum immediate loss in
// W_C(kept) (tie-break: smaller anchor index, i.e., smaller graph edge ID).
class GreedyDrop {
    int b_;
    const std::vector<Mask> &masks_;
    std::vector<std::vector<std::size_t>> anchor_to_labels_;
    std::vector<std::vector<int>> label_anchors_;
    std::vector<long long> loss_;
    std::vector<unsigned char> alive_;

  public:
    GreedyDrop(int b, const std::vector<Mask> &masks)
        : b_(b), masks_(masks), anchor_to_labels_(static_cast<std::size_t>(b_)),
          label_anchors_(masks.size()), loss_(static_cast<std::size_t>(b_), 0),
          alive_(masks.size(), 0) {

        const std::size_t words = (static_cast<std::size_t>(b_) + 63) / 64;
        for (std::size_t j = 0; j < masks_.size(); ++j) {
            require(masks_[j].size() == words, "label mask dimension mismatch");
            for (std::size_t w = 0; w < words; ++w) {
                std::uint64_t bits = masks_[j][w];
                while (bits) {
                    const int bit = __builtin_ctzll(bits);
                    const int idx = static_cast<int>(w * 64 + bit);
                    label_anchors_[j].push_back(idx);
                    anchor_to_labels_[idx].push_back(j);
                    bits &= bits - 1;
                }
            }
        }
    }

    std::pair<Mask, long long> retain(const Mask &required, int deletions,
                                      const std::vector<long long> &weights) {
        const std::size_t words = (static_cast<std::size_t>(b_) + 63) / 64;
        Mask kept(words, ~std::uint64_t{0});
        if (b_ % 64)
            kept.back() = (std::uint64_t{1} << (b_ % 64)) - 1;
        require(required.size() == words && subset(required, kept) && deletions >= 0 &&
                    deletions <= b_ - count(required) && weights.size() == masks_.size() + 1,
                "infeasible greedy deletion");

        std::fill(loss_.begin(), loss_.end(), 0);
        std::fill(alive_.begin(), alive_.end(), 0);
        long long retained = weights.back();
        for (std::size_t j = 0; j < masks_.size(); ++j) {
            const long long w = weights[j];
            if (w == 0)
                continue;
            retained += w;
            if (!subset(masks_[j], required)) {
                alive_[j] = 1;
                for (int idx : label_anchors_[j])
                    loss_[idx] += w;
            }
        }

        for (int step = 0; step < deletions; ++step) {
            long long best_loss = std::numeric_limits<long long>::max();
            int best = b_;
            for (int i = 0; i < b_; ++i) {
                const auto bit = std::uint64_t{1} << (i % 64);
                if (!(kept[i / 64] & bit) || (required[i / 64] & bit))
                    continue;
                if (loss_[i] < best_loss) {
                    best_loss = loss_[i];
                    best = i;
                }
            }
            require(best < b_, "no removable old anchor");
            kept[best / 64] ^= std::uint64_t{1} << (best % 64);
            retained -= best_loss;
            for (std::size_t j : anchor_to_labels_[best]) {
                if (!alive_[j])
                    continue;
                alive_[j] = 0;
                const long long w = weights[j];
                for (int idx : label_anchors_[j])
                    loss_[idx] -= w;
            }
        }
        return {kept, retained};
    }
};

} // namespace retention_labels
} // namespace jas
