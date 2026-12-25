#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

#include "JAS-Init/ComponentModel.h"
#include "JAS-Init/Candidate.h"
#include "common/RootOrder.h"

namespace jas {
namespace suffix_scan {
namespace detail {
// Maintain deficient positions in increasing edge order using a hierarchy of nonempty words.
class PathAnchors {
    const std::vector<int> *edges_ = nullptr;
    std::vector<std::vector<std::uint64_t>> levels_;
    std::size_t count_ = 0;
    std::vector<int> ordered_;
    bool dirty_ = true;

    void change(std::size_t p, bool add) {
        for (auto &level : levels_) {
            auto &word = level[p / 64];
            const auto bit = std::uint64_t{1} << (p % 64);
            const auto before = word;
            if (add)
                word |= bit;
            else
                word &= ~bit;
            if (word == before)
                return;
            if (&level == &levels_.front()) {
                if (add)
                    ++count_;
                else
                    --count_;
                dirty_ = true;
            }
            if (bool(before) == bool(word))
                break;
            p /= 64;
        }
    }

    void collect(std::size_t level, std::size_t index) {
        auto word = levels_[level][index];
        while (word) {
            const auto pos = index * 64 + __builtin_ctzll(word);
            word &= word - 1;
            if (level)
                collect(level - 1, pos);
            else
                ordered_.push_back((*edges_)[pos]);
        }
    }

  public:
    void use_positions(const std::vector<int> &edges) {
        edges_ = &edges;
        for (std::size_t n = edges.size(); n; n = (n + 63) / 64) {
            levels_.emplace_back((n + 63) / 64, 0);
            if (n <= 64)
                break;
        }
    }

    void add_core(int pos) { change(pos, true); }

    void remove_core(int pos) { change(pos, false); }

    std::size_t size() const { return count_; }

    bool empty() const { return size() == 0; }

    const std::vector<int> &ordered() {
        if (dirty_) {
            ordered_.clear();
            ordered_.reserve(size());
            if (count_)
                collect(levels_.size() - 1, 0);
            dirty_ = false;
        }
        return ordered_;
    }
};

struct State {
    std::vector<unsigned char> alive;
    std::vector<unsigned char> triangle_alive;
    std::vector<int> support;
    PathAnchors anchor_edges;

    std::vector<int> next_follower, previous_follower;
    int first_follower = -1, last_follower = -1;
    std::size_t follower_count = 0;

    void append_follower(int p) {
        previous_follower[p] = last_follower;
        if (last_follower < 0)
            first_follower = p;
        else
            next_follower[last_follower] = p;
        last_follower = p;
        ++follower_count;
    }

    void remove_follower(int p) {
        const int before = previous_follower[p], after = next_follower[p];
        if (before < 0)
            first_follower = after;
        else
            next_follower[before] = after;
        if (after < 0)
            last_follower = before;
        else
            previous_follower[after] = before;
        --follower_count;
    }

    void write_followers(const std::vector<int> &edges, std::vector<int> &out) const {
        out.clear();
        out.reserve(follower_count);
        for (int p = first_follower; p >= 0; p = next_follower[p])
            out.push_back(edges[p]);
    }
};

template <typename Model> State initial_state(const Model &model) {
    State state;
    const std::size_t edge_count = model.core_edges.size();
    state.anchor_edges.use_positions(model.core_edges);
    state.alive.assign(edge_count, 1);
    state.next_follower.assign(edge_count, -1);
    state.previous_follower.assign(edge_count, -1);
    state.triangle_alive.assign(model.triangles.size(), 1);

    state.support.assign(edge_count, 0);
    for (std::size_t t = 0; t < model.triangles.size(); ++t) {
        const auto &triangle = model.triangles[t];
        for (int position : triangle.core_positions) {
            ++state.support[static_cast<std::size_t>(position)];
        }
    }

    const int threshold = model.target_k - 2;
    for (std::size_t position = 0; position < edge_count; ++position) {
        if (state.support[position] < threshold) {
            state.anchor_edges.add_core(static_cast<int>(position));
        } else {
            state.append_follower(static_cast<int>(position));
        }
    }
    return state;
}

template <typename Model>

// When a triangle breaks, a follower can become a required anchor only once.
void remove_core_edge(const Model &model, State &state, int removed) {
    const std::size_t removed_index = static_cast<std::size_t>(removed);
    const int threshold = model.target_k - 2;
    state.anchor_edges.remove_core(removed);
    if (state.support[removed_index] >= threshold)
        state.remove_follower(removed);
    state.alive[removed_index] = 0;
    for (int triangle_id : model.incident_triangles[removed_index]) {
        auto &triangle_alive = state.triangle_alive[static_cast<std::size_t>(triangle_id)];
        if (triangle_alive == 0)
            continue;
        triangle_alive = 0;
        for (int affected : model.triangles[static_cast<std::size_t>(triangle_id)].core_positions) {
            const std::size_t index = static_cast<std::size_t>(affected);
            if (state.alive[index] == 0) {
                continue;
            }
            const int before = state.support[index];
            --state.support[index];
            if (before >= threshold && state.support[index] < threshold) {
                state.remove_follower(affected);
                state.anchor_edges.add_core(affected);
            }
        }
    }
}

template <class Emit>
inline void emit_suffix(State &state, const std::vector<int> &edges, int budget, Emit &output) {
    if (state.anchor_edges.empty() || static_cast<int>(state.anchor_edges.size()) > budget ||
        state.follower_count == 0) {
        return;
    }

    Candidate candidate;
    candidate.anchors = state.anchor_edges.ordered();
    state.write_followers(edges, candidate.followers);
    output(std::move(candidate));
}
} // namespace detail
} // namespace suffix_scan
} // namespace jas

namespace jas {
namespace init_path {
inline std::vector<int> deletion_order(const HullComponentModel &view) {
    namespace rd = exchange::rooted_detail;
#if defined(JAS_PATH_MODE_MINSUP)
    return rd::peeling_order_minsup(view);
#elif defined(JAS_PATH_MODE_ROOTLAST)
    const auto adjacency = rd::core_adjacency(view);
    const auto roots = rd::initial_frontier_components(view, adjacency);
    if (roots.empty())
        return {};
    return rd::peeling_order_rootlast(view, roots.front());
#else
    const auto adjacency = rd::core_adjacency(view);
    const auto roots = rd::initial_frontier_components(view, adjacency);
    if (roots.empty())
        return {};
    return rd::peeling_order(view, rd::distances_from_roots(adjacency, roots.front()));
#endif
}

template <class Emit>
void replay(const HullComponentModel &model, const std::vector<int> &order, int budget,
            Emit &&emit) {
    namespace md = suffix_scan::detail;
    if (order.size() != model.core_edges.size())
        throw std::logic_error("incomplete root order");
    auto state = md::initial_state(model);
    for (int pos : order) {
        md::emit_suffix(state, model.core_edges, budget, emit);
        if (!state.alive.at(pos))
            throw std::logic_error("repeated deletion");
        md::remove_core_edge(model, state, pos);
    }
}
} // namespace init_path
} // namespace jas
