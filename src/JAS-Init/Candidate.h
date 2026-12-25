#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace jas {
struct Candidate {
    std::vector<int> anchors;
    std::vector<int> followers;
};

inline void sort_unique(std::vector<int> &values) {
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
}

inline void merge_followers(std::vector<int> &destination, const std::vector<int> &source) {
    if (source.empty() ||
        (destination.size() >= source.size() &&
         std::includes(destination.begin(), destination.end(), source.begin(), source.end())))
        return;
    std::vector<int> merged;
    merged.reserve(destination.size() + source.size());
    std::set_union(destination.begin(), destination.end(), source.begin(), source.end(),
                   std::back_inserter(merged));
    destination = std::move(merged);
}

inline void merge_followers(std::vector<int> &destination, std::vector<int> &&source) {
    if (destination.empty() ||
        (source.size() > destination.size() &&
         std::includes(source.begin(), source.end(), destination.begin(), destination.end())))
        destination = std::move(source);
    else
        merge_followers(destination, source);
}

// Union the followers of suffixes with identical anchor sets.
class FollowersByAnchors {
    static constexpr std::size_t empty = std::numeric_limits<std::size_t>::max();
    std::vector<Candidate> groups_;
    std::vector<std::size_t> slots_;

    static std::size_t hash(const std::vector<int> &anchors) {
        std::size_t value = 0;
        for (int e : anchors)
            value ^= static_cast<unsigned>(e) + 0x9e3779b97f4a7c15ULL + (value << 6) + (value >> 2);
        return value;
    }

    void grow() {
        std::vector<std::size_t> slots(slots_.empty() ? 16 : 2 * slots_.size(), empty);
        for (std::size_t i = 0; i < groups_.size(); ++i) {
            auto pos = hash(groups_[i].anchors) & (slots.size() - 1);
            while (slots[pos] != empty)
                pos = (pos + 1) & (slots.size() - 1);
            slots[pos] = i;
        }
        slots_.swap(slots);
    }

  public:
    void add(Candidate &&c) {
        if (slots_.empty() || groups_.size() + 1 > slots_.size() * 3 / 4)
            grow();
        auto pos = hash(c.anchors) & (slots_.size() - 1);
        while (slots_[pos] != empty) {
            auto &group = groups_[slots_[pos]];
            if (group.anchors == c.anchors) {
                merge_followers(group.followers, std::move(c.followers));
                return;
            }
            pos = (pos + 1) & (slots_.size() - 1);
        }
        groups_.push_back(std::move(c));
        slots_[pos] = groups_.size() - 1;
    }

    std::vector<Candidate> take_sorted() {
        std::sort(groups_.begin(), groups_.end(),
                  [](const Candidate &a, const Candidate &b) { return a.anchors < b.anchors; });
        slots_.clear();
        return std::exchange(groups_, {});
    }
};

// Merge two sorted lists in place. A singleton may also occur as a path candidate.
inline void merge_paths_into_singletons(std::vector<Candidate> &candidates,
                                        std::vector<Candidate> paths,
                                        std::size_t multi_anchor_paths) {
    std::size_t singles_left = candidates.size();
    for (auto &path : paths) {
        if (path.anchors.size() == 1)
            merge_followers(candidates.at(path.anchors.front()).followers,
                            std::move(path.followers));
    }
    if (multi_anchor_paths == 0)
        return;
    candidates.resize(singles_left + multi_anchor_paths);
    std::size_t write = candidates.size();
    for (auto it = paths.rbegin(); it != paths.rend(); ++it) {
        if (it->anchors.size() == 1)
            continue;
        while (singles_left && it->anchors < candidates[singles_left - 1].anchors) {
            candidates[--write] = std::move(candidates[--singles_left]);
        }
        candidates[--write] = std::move(*it);
    }
}
} // namespace jas
