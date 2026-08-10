#pragma once

// Canonical suffix certificates for variable-cardinality anchor actions.
//
// This module deliberately does not enumerate pairs, triples, or any fixed
// action arity.  For a target (k+1)-layer hull component it:
//
//   1. computes a legal peeling order of the current k-truss edges;
//   2. scans suffixes of that order in reverse;
//   3. for every suffix S, derives its canonical anchor boundary
//
//        P(S) = { e in S : support(e, fixed_boundary union S) < k - 1 };
//
// The remaining U(S) = S \ P(S) edges are certified followers: anchoring
// P(S) forces every edge in U(S) to survive at the next truss layer.
// Consequently |U(S)| is a proven lower bound on the gain of P(S) in the
// unconditioned graph.  The action size |P(S)| is therefore an output of the
// local structure rather than a user-selected pair/triple parameter.
//
// The selector is anytime.  It can receive a cooperative stop flag and stops
// only between components, so a concurrent PGAS run can bound discovery wall
// time without introducing graph-size-specific component limits.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <queue>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "AdaptiveActionSelector.h"

namespace atr {

// A candidate whose gain field is a mathematical lower bound, not a proxy.
struct CanonicalCertifiedAction {
    // Edge IDs that must be anchored jointly.
    std::vector<int> anchors;

    // Hull component and source layer used to construct the certificate.
    int component_id = -1;
    int source_trussness = 0;
    int peeling_order_id = 0;

    // Number of edges in the target suffix and its certified follower block.
    int target_size = 0;
    long long certified_gain_lower_bound = 0;

    // Deterministic bottom-hash sample of U(S).  It estimates how much of a
    // certificate remains uncovered after PGAS without storing every target
    // suffix for every archived action.
    std::vector<int> certified_follower_sample;

    double certified_density() const {
        return anchors.empty()
            ? 0.0
            : static_cast<double>(certified_gain_lower_bound) /
                  static_cast<double>(anchors.size());
    }
};

struct CanonicalSuffixOptions {
    int budget = 100;

    // Different legal tie orders expose different structured suffix families.
    int peeling_orders = 3;

    // Memory bound for the anytime archive.  Half of the archive preserves
    // the strongest certified bounds; the other half is a deterministic
    // reservoir across the tail, avoiding a pure Top-K score bottleneck.
    std::size_t archive_capacity = 32768;

    // Finish at least this many components before honoring a stop request.
    // This prevents very fast PGAS runs from starving discovery completely.
    std::size_t minimum_components = 32;

    std::size_t follower_sample_size = 64;
};

struct CanonicalSuffixStats {
    std::size_t scheduled_components = 0;
    std::size_t processed_components = 0;
    std::size_t invalid_components = 0;
    std::size_t core_edges_processed = 0;
    std::size_t usable_triangles = 0;
    std::size_t suffixes_examined = 0;
    std::size_t raw_certificates = 0;
    std::size_t archived_actions = 0;
    bool stopped_cooperatively = false;
};

struct CanonicalSuffixResult {
    std::vector<CanonicalCertifiedAction> actions;
    CanonicalSuffixStats stats;
};

namespace canonical_detail {

struct TriangleKey {
    std::array<int, 3> edges{{-1, -1, -1}};

    bool operator==(const TriangleKey& other) const {
        return edges == other.edges;
    }
};

struct TriangleKeyHash {
    std::size_t operator()(const TriangleKey& key) const noexcept {
        std::size_t seed = 1469598103934665603ULL;
        for (int edge : key.edges) {
            seed ^= static_cast<std::uint64_t>(
                static_cast<std::uint32_t>(edge));
            seed *= 1099511628211ULL;
        }
        return seed;
    }
};

inline TriangleKey make_triangle_key(int e0, int e1, int e2) {
    TriangleKey key;
    key.edges = {{e0, e1, e2}};
    std::sort(key.edges.begin(), key.edges.end());
    return key;
}

// Only core positions are stored.  All other sides of a usable triangle are
// fixed boundary edges whose trussness already exceeds the target layer.
struct CertificateTriangle {
    std::vector<int> core_positions;
};

struct CertificateModel {
    int component_id = -1;
    int source_k = 0;
    int target_k = 0;

    // Position -> original graph edge ID for current-k core edges.
    std::vector<int> core_edges;

    // Unique usable triangle gates and incident triangle IDs per core edge.
    std::vector<CertificateTriangle> triangles;
    std::vector<std::vector<int>> incident_triangles;
};

inline CertificateModel build_certificate_model(
    const Graph& graph,
    int component_id,
    const component& comp) {
    const hg_combo_test::Options model_options;
    const hg_combo_test::LocalHGModel local =
        hg_combo_test::build_local_model(
            graph, component_id, comp, model_options);

    CertificateModel model;
    model.component_id = component_id;
    model.source_k = local.k;
    model.target_k = local.k + 1;
    model.core_edges = local.core_edges;
    model.incident_triangles.resize(model.core_edges.size());

    std::unordered_set<TriangleKey, TriangleKeyHash> seen;
    seen.reserve(model.core_edges.size() * 2 + 1);

    for (std::size_t core_pos = 0;
         core_pos < local.core_edges.size(); ++core_pos) {
        const int center = local.core_edges[core_pos];
        for (const auto& triangle : local.core_triangles[core_pos]) {
            const TriangleKey key =
                make_triangle_key(center, triangle.e1, triangle.e2);
            if (!seen.insert(key).second) continue;

            CertificateTriangle certificate_triangle;
            bool usable = true;
            for (int edge : key.edges) {
                const auto found = local.core_pos.find(edge);
                if (found != local.core_pos.end()) {
                    certificate_triangle.core_positions.push_back(
                        found->second);
                } else if (
                    edge < 0 || edge >= graph.m ||
                    graph.trussness[edge] < model.target_k) {
                    // A lower-layer side not represented in this residual
                    // component is not a fixed boundary edge.  Ignoring this
                    // triangle is conservative for certificate soundness.
                    usable = false;
                    break;
                }
            }
            if (!usable ||
                certificate_triangle.core_positions.empty()) {
                continue;
            }
            std::sort(
                certificate_triangle.core_positions.begin(),
                certificate_triangle.core_positions.end());
            certificate_triangle.core_positions.erase(
                std::unique(
                    certificate_triangle.core_positions.begin(),
                    certificate_triangle.core_positions.end()),
                certificate_triangle.core_positions.end());

            const int triangle_id =
                static_cast<int>(model.triangles.size());
            model.triangles.push_back(
                std::move(certificate_triangle));
            for (int position :
                 model.triangles.back().core_positions) {
                model.incident_triangles[position].push_back(
                    triangle_id);
            }
        }
    }
    return model;
}

inline std::uint64_t deterministic_mix(std::uint64_t value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

inline bool triangle_alive(
    const CertificateTriangle& triangle,
    const std::vector<char>& alive) {
    for (int position : triangle.core_positions) {
        if (!alive[position]) return false;
    }
    return true;
}

// Returns an empty vector if the local model is not closed enough to yield a
// legal full peeling order.  Such a model is skipped rather than forcing an
// invalid heuristic order and falsely calling it a certificate.
inline std::vector<int> peeling_order(
    const CertificateModel& model,
    int order_id) {
    const int core_count =
        static_cast<int>(model.core_edges.size());
    const int threshold = model.target_k - 2;
    std::vector<int> support(core_count, 0);
    std::vector<char> alive(core_count, 1);

    for (const auto& triangle : model.triangles) {
        for (int position : triangle.core_positions) {
            ++support[position];
        }
    }

    struct QueueEntry {
        int support = 0;
        std::uint64_t tie = 0;
        int position = -1;
    };
    struct QueueGreater {
        bool operator()(
            const QueueEntry& lhs,
            const QueueEntry& rhs) const {
            if (lhs.support != rhs.support) {
                return lhs.support > rhs.support;
            }
            if (lhs.tie != rhs.tie) return lhs.tie > rhs.tie;
            return lhs.position > rhs.position;
        }
    };

    auto tie_key = [&](int position) {
        const std::uint64_t edge =
            static_cast<std::uint32_t>(model.core_edges[position]);
        if (order_id == 0) return edge;
        if (order_id == 1) {
            // Prefer a gate-rich deficient edge while retaining legality.
            return std::numeric_limits<std::uint64_t>::max() -
                static_cast<std::uint64_t>(
                    model.incident_triangles[position].size());
        }
        return deterministic_mix(
            edge ^ (static_cast<std::uint64_t>(order_id) << 32));
    };

    std::priority_queue<
        QueueEntry,
        std::vector<QueueEntry>,
        QueueGreater> deficient;
    for (int position = 0; position < core_count; ++position) {
        if (support[position] < threshold) {
            deficient.push(
                {support[position], tie_key(position), position});
        }
    }

    std::vector<int> order;
    order.reserve(core_count);
    while (static_cast<int>(order.size()) < core_count) {
        QueueEntry entry;
        bool found = false;
        while (!deficient.empty()) {
            entry = deficient.top();
            deficient.pop();
            if (!alive[entry.position]) continue;
            if (entry.support != support[entry.position]) continue;
            if (support[entry.position] >= threshold) continue;
            found = true;
            break;
        }
        if (!found) return {};

        const int removed = entry.position;
        // Identify gates that are complete immediately before deletion.
        std::vector<int> broken_triangles;
        for (int triangle_id :
             model.incident_triangles[removed]) {
            if (triangle_alive(
                    model.triangles[triangle_id], alive)) {
                broken_triangles.push_back(triangle_id);
            }
        }
        alive[removed] = 0;
        order.push_back(removed);

        for (int triangle_id : broken_triangles) {
            for (int affected :
                 model.triangles[triangle_id].core_positions) {
                if (!alive[affected]) continue;
                --support[affected];
                if (support[affected] < threshold) {
                    deficient.push(
                        {support[affected],
                         tie_key(affected),
                         affected});
                }
            }
        }
    }
    return order;
}

inline bool density_better(
    const CanonicalCertifiedAction& lhs,
    const CanonicalCertifiedAction& rhs) {
    const long double left =
        static_cast<long double>(
            lhs.certified_gain_lower_bound) *
        static_cast<long double>(rhs.anchors.size());
    const long double right =
        static_cast<long double>(
            rhs.certified_gain_lower_bound) *
        static_cast<long double>(lhs.anchors.size());
    if (left != right) return left > right;
    if (lhs.certified_gain_lower_bound !=
        rhs.certified_gain_lower_bound) {
        return lhs.certified_gain_lower_bound >
               rhs.certified_gain_lower_bound;
    }
    if (lhs.anchors.size() != rhs.anchors.size()) {
        return lhs.anchors.size() < rhs.anchors.size();
    }
    if (lhs.source_trussness != rhs.source_trussness) {
        return lhs.source_trussness >
               rhs.source_trussness;
    }
    return lhs.anchors < rhs.anchors;
}

inline std::uint64_t action_hash(
    const CanonicalCertifiedAction& action) {
    std::uint64_t hash = 1469598103934665603ULL;
    for (int edge : action.anchors) {
        hash ^= static_cast<std::uint32_t>(edge);
        hash *= 1099511628211ULL;
    }
    hash ^= static_cast<std::uint32_t>(
        action.source_trussness);
    return deterministic_mix(hash);
}

// Streaming archive used only as an explicit memory-control layer.  It is not
// called safe pruning: candidate-family completeness is measured separately.
// Keeping both certified leaders and a deterministic tail reservoir prevents
// the old failure mode where every non-Top-K structure vanished.
class ActionArchive {
public:
    explicit ActionArchive(std::size_t capacity)
        : capacity_(std::max<std::size_t>(1, capacity)) {}

    void offer(CanonicalCertifiedAction action) {
        std::sort(action.anchors.begin(), action.anchors.end());
        action.anchors.erase(
            std::unique(
                action.anchors.begin(), action.anchors.end()),
            action.anchors.end());
        if (action.anchors.empty() ||
            action.certified_gain_lower_bound <= 0) {
            return;
        }
        auto found = actions_.find(action.anchors);
        if (found == actions_.end() ||
            density_better(action, found->second)) {
            actions_[action.anchors] = std::move(action);
        }
        if (actions_.size() > capacity_ * 2) compact();
    }

    std::vector<CanonicalCertifiedAction> finish() {
        compact();
        std::vector<CanonicalCertifiedAction> result;
        result.reserve(actions_.size());
        for (auto& item : actions_) {
            result.push_back(std::move(item.second));
        }
        std::sort(
            result.begin(), result.end(), density_better);
        return result;
    }

private:
    std::size_t capacity_;
    std::map<
        std::vector<int>,
        CanonicalCertifiedAction> actions_;

    void compact() {
        if (actions_.size() <= capacity_) return;
        std::vector<CanonicalCertifiedAction> candidates;
        candidates.reserve(actions_.size());
        for (auto& item : actions_) {
            candidates.push_back(std::move(item.second));
        }
        actions_.clear();

        std::sort(
            candidates.begin(),
            candidates.end(),
            density_better);
        const std::size_t certified_quota =
            (capacity_ + 1) / 2;
        for (std::size_t i = 0;
             i < std::min(certified_quota, candidates.size());
             ++i) {
            actions_.emplace(
                candidates[i].anchors,
                std::move(candidates[i]));
        }

        std::vector<std::pair<
            std::uint64_t,
            std::size_t>> tail;
        for (std::size_t i = certified_quota;
             i < candidates.size(); ++i) {
            tail.push_back({action_hash(candidates[i]), i});
        }
        std::sort(
            tail.begin(), tail.end(),
            [](const auto& lhs, const auto& rhs) {
                if (lhs.first != rhs.first) {
                    return lhs.first < rhs.first;
                }
                return lhs.second < rhs.second;
            });
        const std::size_t reservoir_quota =
            capacity_ - actions_.size();
        for (std::size_t i = 0;
             i < std::min(reservoir_quota, tail.size());
             ++i) {
            CanonicalCertifiedAction& action =
                candidates[tail[i].second];
            actions_.emplace(
                action.anchors, std::move(action));
        }
    }
};

// Interleave logarithmic component-size buckets.  This is a fair anytime
// schedule: neither only tiny components nor only giant dense components
// monopolize the prefix processed before a cooperative stop.
inline std::vector<int> fair_component_schedule(
    const std::unordered_map<int, component>& components) {
    std::map<int, std::vector<std::pair<int, int>>> buckets;
    for (const auto& item : components) {
        const int core_size =
            static_cast<int>(item.second.edge3.size());
        if (core_size <= 0) continue;
        int bucket = 0;
        for (int value = core_size; value > 1; value >>= 1) {
            ++bucket;
        }
        buckets[bucket].push_back({item.second.k, item.first});
    }
    for (auto& bucket : buckets) {
        std::sort(
            bucket.second.begin(), bucket.second.end(),
            [](const auto& lhs, const auto& rhs) {
                if (lhs.first != rhs.first) {
                    return lhs.first > rhs.first;
                }
                return lhs.second < rhs.second;
            });
    }

    std::vector<int> schedule;
    std::size_t round = 0;
    while (true) {
        bool appended = false;
        bool reverse = (round & 1U) != 0;
        if (!reverse) {
            for (auto& bucket : buckets) {
                if (round < bucket.second.size()) {
                    schedule.push_back(
                        bucket.second[round].second);
                    appended = true;
                }
            }
        } else {
            for (auto iterator = buckets.rbegin();
                 iterator != buckets.rend(); ++iterator) {
                if (round < iterator->second.size()) {
                    schedule.push_back(
                        iterator->second[round].second);
                    appended = true;
                }
            }
        }
        if (!appended) break;
        ++round;
    }
    return schedule;
}

inline void enumerate_reverse_suffixes(
    const CertificateModel& model,
    const std::vector<int>& order,
    int order_id,
    int budget,
    std::size_t follower_sample_size,
    ActionArchive& archive,
    CanonicalSuffixStats& stats) {
    const int core_count =
        static_cast<int>(model.core_edges.size());
    const int threshold = model.target_k - 2;
    std::vector<char> active(core_count, 0);
    std::vector<char> triangle_complete(
        model.triangles.size(), 0);
    std::vector<int> support(core_count, 0);
    std::set<int> boundary;
    std::vector<char> is_certified_follower(core_count, 0);
    // Max-heap: the largest retained hash is replaced when a smaller hash
    // arrives, yielding a deterministic uniform bottom-hash sample.
    std::priority_queue<std::pair<std::uint64_t, int>>
        follower_sample;
    auto add_follower = [&](int position) {
        if (is_certified_follower[position]) return;
        is_certified_follower[position] = 1;
        if (follower_sample_size == 0) return;
        const int edge = model.core_edges[position];
        const std::uint64_t hash =
            deterministic_mix(
                static_cast<std::uint32_t>(edge));
        const std::pair<std::uint64_t, int> item{hash, edge};
        if (follower_sample.size() < follower_sample_size) {
            follower_sample.push(item);
        } else if (item < follower_sample.top()) {
            follower_sample.pop();
            follower_sample.push(item);
        }
    };
    int active_count = 0;

    for (int order_index = core_count - 1;
         order_index >= 0; --order_index) {
        const int inserted = order[order_index];
        active[inserted] = 1;
        ++active_count;
        if (support[inserted] < threshold) {
            boundary.insert(inserted);
        }

        for (int triangle_id :
             model.incident_triangles[inserted]) {
            if (triangle_complete[triangle_id]) continue;
            const auto& triangle =
                model.triangles[triangle_id];
            bool complete = true;
            for (int position : triangle.core_positions) {
                if (!active[position]) {
                    complete = false;
                    break;
                }
            }
            if (!complete) continue;
            triangle_complete[triangle_id] = 1;
            for (int position : triangle.core_positions) {
                ++support[position];
                if (support[position] >= threshold) {
                    const std::size_t erased =
                        boundary.erase(position);
                    if (erased != 0 && active[position]) {
                        add_follower(position);
                    }
                }
            }
        }
        if (boundary.find(inserted) == boundary.end()) {
            add_follower(inserted);
        }

        ++stats.suffixes_examined;
        const int cost = static_cast<int>(boundary.size());
        const int followers = active_count - cost;
        if (cost <= 0 || cost > budget || followers <= 0) {
            continue;
        }

        CanonicalCertifiedAction action;
        action.anchors.reserve(boundary.size());
        for (int position : boundary) {
            action.anchors.push_back(
                model.core_edges[position]);
        }
        std::sort(action.anchors.begin(), action.anchors.end());
        action.component_id = model.component_id;
        action.source_trussness = model.source_k;
        action.peeling_order_id = order_id;
        action.target_size = active_count;
        action.certified_gain_lower_bound = followers;
        auto sample_copy = follower_sample;
        action.certified_follower_sample.reserve(
            sample_copy.size());
        while (!sample_copy.empty()) {
            action.certified_follower_sample.push_back(
                sample_copy.top().second);
            sample_copy.pop();
        }
        std::sort(
            action.certified_follower_sample.begin(),
            action.certified_follower_sample.end());
        archive.offer(std::move(action));
        ++stats.raw_certificates;
    }
}

}  // namespace canonical_detail

class CanonicalSuffixActionSelector {
public:
    explicit CanonicalSuffixActionSelector(
        CanonicalSuffixOptions options = {})
        : options_(options) {}

    CanonicalSuffixResult select(
        const Graph& graph,
        const std::unordered_map<int, component>& components,
        const std::atomic<bool>* stop_requested = nullptr) const {
        CanonicalSuffixResult result;
        canonical_detail::ActionArchive archive(
            options_.archive_capacity);
        const std::vector<int> schedule =
            canonical_detail::fair_component_schedule(components);
        result.stats.scheduled_components = schedule.size();

        for (int component_id : schedule) {
            if (stop_requested != nullptr &&
                stop_requested->load(std::memory_order_relaxed) &&
                result.stats.processed_components >=
                    options_.minimum_components) {
                result.stats.stopped_cooperatively = true;
                break;
            }
            const auto found = components.find(component_id);
            if (found == components.end()) continue;

            const canonical_detail::CertificateModel model =
                canonical_detail::build_certificate_model(
                    graph, component_id, found->second);
            ++result.stats.processed_components;
            result.stats.core_edges_processed +=
                model.core_edges.size();
            result.stats.usable_triangles +=
                model.triangles.size();
            if (model.core_edges.empty()) continue;

            bool valid_component = false;
            for (int order_id = 0;
                 order_id < options_.peeling_orders;
                 ++order_id) {
                const std::vector<int> order =
                    canonical_detail::peeling_order(
                        model, order_id);
                if (order.size() != model.core_edges.size()) {
                    continue;
                }
                valid_component = true;
                canonical_detail::enumerate_reverse_suffixes(
                    model, order, order_id,
                    options_.budget,
                    options_.follower_sample_size,
                    archive, result.stats);
            }
            if (!valid_component) {
                ++result.stats.invalid_components;
            }
        }

        result.actions = archive.finish();
        result.stats.archived_actions = result.actions.size();
        return result;
    }

private:
    CanonicalSuffixOptions options_;
};

inline AdaptiveAnchorAction to_adaptive_action(
    const CanonicalCertifiedAction& certified) {
    AdaptiveAnchorAction action;
    action.anchors = certified.anchors;
    action.component_id = certified.component_id;
    action.core_trussness = certified.source_trussness;
    action.fast_first_level_gain =
        certified.certified_gain_lower_bound;
    action.local_gain =
        certified.certified_gain_lower_bound;
    action.gain_per_anchor = certified.certified_density();
    action.certified_gain_lower_bound =
        certified.certified_gain_lower_bound;
    action.certificate_target_trussness =
        certified.source_trussness + 1;
    action.certified_follower_sample =
        certified.certified_follower_sample;
    return action;
}

}  // namespace atr
