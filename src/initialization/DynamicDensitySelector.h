#pragma once

#include <algorithm>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

#include "initialization/Candidate.h"

namespace jas {
namespace dynamic_density_detail {
struct Evaluated {
    const Candidate *candidate = nullptr;
    std::vector<int> new_anchors;
    std::size_t marginal_followers = 0;
};

inline bool lexicographically_better(const Evaluated &lhs, const Evaluated &rhs) {
    if (lhs.marginal_followers != rhs.marginal_followers) {
        return lhs.marginal_followers > rhs.marginal_followers;
    }
    if (lhs.new_anchors.size() != rhs.new_anchors.size()) {
        return lhs.new_anchors.size() < rhs.new_anchors.size();
    }
    return lhs.candidate->anchors < rhs.candidate->anchors;
}

inline bool density_better(const Evaluated &lhs, const Evaluated &rhs) {
    const unsigned long long left_followers =
        static_cast<unsigned long long>(lhs.marginal_followers);
    const unsigned long long right_followers =
        static_cast<unsigned long long>(rhs.marginal_followers);
    const unsigned long long left_cost = static_cast<unsigned long long>(rhs.new_anchors.size());
    const unsigned long long right_cost = static_cast<unsigned long long>(lhs.new_anchors.size());
    const __int128 left = static_cast<__int128>(left_followers) * static_cast<__int128>(left_cost);
    const __int128 right =
        static_cast<__int128>(right_followers) * static_cast<__int128>(right_cost);
    if (left != right) {
        return left > right;
    }
    return lexicographically_better(lhs, rhs);
}

inline void fill_set_difference_sorted(const std::vector<int> &lhs,
                                       const std::vector<unsigned char> &selected,
                                       std::vector<int> &result) {
    result.clear();
    result.reserve(lhs.size());
    for (int value : lhs) {
        if (selected[static_cast<std::size_t>(value)] == 0) {
            result.push_back(value);
        }
    }
}

inline std::size_t count_marginal_followers(const std::vector<int> &followers,
                                            const std::vector<unsigned char> &covered,
                                            const std::vector<unsigned char> &selected,
                                            const std::vector<int> &new_anchors) {
    std::size_t count = 0;
    for (int follower : followers) {
        if (covered[static_cast<std::size_t>(follower)] != 0 ||
            selected[static_cast<std::size_t>(follower)] != 0 ||
            std::binary_search(new_anchors.begin(), new_anchors.end(), follower)) {
            continue;
        }
        ++count;
    }
    return count;
}

// Uncovered follower counts only decrease. Refresh a singleton when it reaches the heap top.
class SingletonIndex {
    struct Head {
        const Candidate *candidate;
        std::size_t upper;
    };

    struct Lower {
        bool operator()(const Head &a, const Head &b) const {
            if (a.upper != b.upper)
                return a.upper < b.upper;
            return a.candidate->anchors.front() > b.candidate->anchors.front();
        }
    };

    const std::vector<Candidate> &all_;
    std::vector<Head> heap_;
    std::vector<const Candidate *> multi_;
    std::size_t filler_ = 0;

  public:
    SingletonIndex(const std::vector<Candidate> &all) : all_(all) {
        for (const auto &c : all) {
            if (c.anchors.size() > 1)
                multi_.push_back(&c);
            else if (!c.followers.empty())
                heap_.push_back({&c, c.followers.size()});
        }
        std::make_heap(heap_.begin(), heap_.end(), Lower{});
    }

    void activate_singletons(const std::vector<int> &newly,
                             const std::vector<unsigned char> &selected,
                             std::vector<unsigned char> &covered) const {
        for (int edge : newly) {
            const auto it =
                std::lower_bound(all_.begin(), all_.end(), edge,
                                 [](const Candidate &c, int id) { return c.anchors.front() < id; });
            for (int f : it->followers)
                if (!selected[f])
                    covered[f] = 1;
        }
    }

    bool best(const std::vector<unsigned char> &selected, std::vector<unsigned char> &covered,
              int slots, Evaluated &winner, Evaluated &work) {
        multi_.erase(std::remove_if(multi_.begin(), multi_.end(),
                                    [&](const Candidate *c) {
                                        for (int a : c->anchors)
                                            if (!selected[a])
                                                return false;
                                        for (int f : c->followers)
                                            if (!selected[f])
                                                covered[f] = 1;
                                        return true;
                                    }),
                     multi_.end());
        while (filler_ < all_.size() &&
               (all_[filler_].anchors.size() != 1 || selected[all_[filler_].anchors.front()]))
            ++filler_;
        if (filler_ == all_.size())
            return false;
        winner.candidate = &all_[filler_];
        winner.new_anchors = winner.candidate->anchors;
        winner.marginal_followers = 0;
        for (const auto *c : multi_) {
            work.candidate = c;
            fill_set_difference_sorted(c->anchors, selected, work.new_anchors);
            if (work.new_anchors.empty() ||
                work.new_anchors.size() > static_cast<std::size_t>(slots))
                continue;
            work.marginal_followers =
                count_marginal_followers(c->followers, covered, selected, work.new_anchors);
            if (density_better(work, winner))
                std::swap(work, winner);
        }
        while (!heap_.empty()) {
            const auto top = heap_.front();
            const int id = top.candidate->anchors.front();
            if (!selected[id]) {
                work.candidate = top.candidate;
                work.new_anchors.assign(1, id);
                work.marginal_followers = top.upper;
                if (!density_better(work, winner))
                    break;
            }
            std::pop_heap(heap_.begin(), heap_.end(), Lower{});
            heap_.pop_back();
            if (selected[id])
                continue;
            const auto gain = count_marginal_followers(top.candidate->followers, covered, selected,
                                                       work.new_anchors);
            if (gain == top.upper) {
                std::swap(work, winner);
                break;
            }
            if (gain) {
                heap_.push_back({top.candidate, gain});
                std::push_heap(heap_.begin(), heap_.end(), Lower{});
            }
        }
        return true;
    }
};
} // namespace dynamic_density_detail

// Algorithm 1. Recompute marginal densities for the remaining budget.
inline std::vector<int> select_by_dynamic_density(const std::vector<Candidate> &candidates,
                                                  int budget, int graph_edges) {
    std::vector<int> anchors;
    if (budget < 0 || graph_edges < 0 || budget > graph_edges) {
        throw std::invalid_argument("invalid anchor budget or graph edge count");
    }

    if (budget > 0) {
        for (const auto &candidate : candidates) {
            for (int edge : candidate.anchors)
                if (edge < 0 || edge >= graph_edges)
                    throw std::out_of_range("candidate anchor edge is outside graph");
            for (int edge : candidate.followers)
                if (edge < 0 || edge >= graph_edges)
                    throw std::out_of_range("candidate follower edge is outside graph");
        }
    }

    std::vector<unsigned char> selected(static_cast<std::size_t>(graph_edges), 0);
    std::vector<unsigned char> covered(static_cast<std::size_t>(graph_edges), 0);
    int selected_count = 0;
    dynamic_density_detail::Evaluated best;
    dynamic_density_detail::Evaluated evaluated;
    dynamic_density_detail::SingletonIndex index(candidates);
    while (selected_count < budget) {
        const bool found = index.best(selected, covered, budget - selected_count, best, evaluated);
        if (!found) {
            break;
        }

        for (int edge : best.new_anchors) {
            selected[static_cast<std::size_t>(edge)] = 1;
            ++selected_count;
        }
        index.activate_singletons(best.new_anchors, selected, covered);
        for (int follower : best.candidate->followers) {
            if (selected[static_cast<std::size_t>(follower)] == 0) {
                covered[static_cast<std::size_t>(follower)] = 1;
            }
        }
        for (int edge : best.new_anchors) {
            covered[static_cast<std::size_t>(edge)] = 0;
        }
    }
    anchors.reserve(static_cast<std::size_t>(selected_count));
    for (int edge = 0; edge < graph_edges; ++edge) {
        if (selected[static_cast<std::size_t>(edge)] != 0) {
            anchors.push_back(edge);
        }
    }

    if (int(anchors.size()) != budget)
        throw std::logic_error("unfilled budget");
    return anchors;
}
} // namespace jas
