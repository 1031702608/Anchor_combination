# Joint Anchor Selection (JAS)

This repository provides the C++17 source code, dataset information, and online appendix for **Joint Edge Anchoring to Maximize Trussness Gain**, which studies the Anchor Trussness Reinforcement (ATR) problem: given an unweighted undirected graph *G* = (*V*, *E*) and an anchor budget *b*, select an anchor edge set *A* ⊆ *E* of size *b* (treating anchored edges as having support +∞) to maximize the total trussness gain over non-anchor edges, *TG*(*A*, *G*) = ∑<sub>*e* ∈ *E* \ *A*</sub> (*t*<sup>*A*</sup>(*e*) − *t*(*e*)).

[Paper Appendix (PDF)](Appendix.pdf) · Deferred proofs of Lemmas 1–6 (Appendix A) and additional experiments (Appendix B).

---

## Algorithms and Baselines

All **13** algorithms, baselines, and ablation variants evaluated in the paper are implemented in a unified C++17 codebase sharing the same graph loader, classic *k*-truss hull connectivity (*T*<sub>*k*</sub>-connected triangles), exact trussness evaluator, and `-O3` compilation settings. In particular, **`GAS`** is our refactored and optimized C++17 implementation based on the ICDE 2025 paper [1], preserving its upward-route search and truss component tree acceleration to ensure a fair and consistent comparison.

### Summary

| Category | Algorithm | Executable | Source | Role |
| --- | --- | --- | --- | --- |
| Proposed | **JAS** | `jas` | [src/JAS](src/JAS) | Complete two-stage framework (Algorithms 1–7). |
| Proposed | **JAS-Init** | `jas-init` | [src/JAS-Init](src/JAS-Init) | Stage 1 joint initialization only (Algorithm 1). |
| Baseline | **GAS** | `gas` | [src/GAS](src/GAS) | Refactored C++17 implementation of the ICDE 2025 greedy baseline [1]. |
| Baseline | **Exact** | `exact` | [src/Exact](src/Exact) | Exhaustive enumeration over all size-*b* anchor sets. |
| Pruning ablation | **JAS-NoBnB** | `jas-nobnb` | [src/JAS-NoBnB](src/JAS-NoBnB) | `JAS` disabling Lemma 4 branch-and-bound pruning in Algorithm 6. |
| Pruning ablation | **JAS-NoUB** | `jas-noub` | [src/JAS-NoUB](src/JAS-NoUB) | `JAS` disabling Lemma 6 fast fractional-share upper bound in Algorithm 7. |
| Pruning ablation | **JAS-NoAll** | `jas-noall` | [src/JAS-NoAll](src/JAS-NoAll) | `JAS` disabling both Lemma 4 and Lemma 6. |
| Module ablation | **GAS+Single** | `gas+single` | [src/GAS+Single](src/GAS+Single) | `GAS` initialization followed by single-anchor (`|P_C| = 1`) Stage 2 swaps. |
| Module ablation | **JAS-Single** | `jas-single` | [src/JAS-Single](src/JAS-Single) | `JAS-Init` followed by single-anchor (`|P_C| = 1`) Stage 2 swaps. |
| Module ablation | **JAS-GD** | `jas-gd` | [src/JAS-GD](src/JAS-GD) | `JAS` replacing exact tree DP retention with adaptive greedy deletion. |
| Module ablation | **GAS+Ex** | `gas+ex` | [src/GAS+Ex](src/GAS+Ex) | `GAS` initialization followed by full Stage 2 multi-anchor exchange. |
| Path ablation | **JAS-MinSup** | `jas-minsup` | [src/JAS-MinSup](src/JAS-MinSup) | `JAS` dropping multi-root grouping and BFS distance *d*<sub>*R*</sub>. |
| Path ablation | **JAS-RootLast** | `jas-rootlast` | [src/JAS-RootLast](src/JAS-RootLast) | `JAS` keeping multi-root grouping in Stage 2 while dropping BFS distance *d*<sub>*R*</sub>. |

---

### Detailed Algorithm Descriptions

#### 1. Proposed Framework

- **`JAS`** (`jas`, [src/JAS](src/JAS)) — **Complete two-stage Joint Anchor Selection algorithm (Algorithm 7).**
  - **Stage 1 (`src/JAS-Init`)**: Decomposes *G* into maximal triangle-connected *k*-hull components *E*<sub>*k*</sub> (`src/graph/GraphAlgorithms.h`, propagating connectivity strictly across triangles whose three edges all have trussness ≥ *k*) and builds each component's local subgraph *H* = *E*<sub>*k*</sub> ∪ *E*<sub>*k*</sub><sup>+</sup> (`ComponentModel.h`). For each component, it locates an initial deficient root group *R*, computes BFS edge distances *d*<sub>*R*</sub> over triangle adjacency (`src/common/RootOrder.h`), and peels edges in non-decreasing order of support (breaking ties by larger *d*<sub>*R*</sub> so distant edges peel before edges near *R*) to form a root-guided deletion path *π* = (*e*<sub>1</sub>, ..., *e*<sub>*h*</sub>) (`RootDeletionPath.h`). Scanning each suffix *S*<sub>*i*</sub> = {*e*<sub>*i*</sub>, ..., *e*<sub>*h*</sub>} partitions *S*<sub>*i*</sub> into deficient edges *P*(*S*<sub>*i*</sub>) (support < *k* − 1 in *H*<sub>*i*</sub>) and guaranteed followers *U*(*S*<sub>*i*</sub>) = *S*<sub>*i*</sub> \ *P*(*S*<sub>*i*</sub>) (Lemma 2). Multi-anchor suffix certificates with 1 ≤ |*P*(*S*<sub>*i*</sub>)| ≤ *b* are pooled with single-edge upward-route candidates ({*x*}, *F*({*x*}, *G*)), and a budget-*b* initial anchor set *A* is greedily composed by maximizing marginal density |*U* \ (*Q* ∪ *A*)| / |*P* \ *A*| (`DynamicDensitySelector.h`).
  - **Stage 2 (`src/JAS/exchange/`)**: Iteratively refines *A* round by round until no exchange candidate achieves a gain lower bound above the current gain *g* = *TG*(*A*, *G*). Each round performs four steps:
    1. *Gain dependency table* (Algorithm 2): Groups promoted non-anchor edges into level buckets *F*<sub>*k*</sub> = {*e* ∈ *E* \ *A* | *t*(*e*) < *k* ≤ *t*<sup>*A*</sup>(*e*)} and decomposes each *F*<sub>*k*</sub> into triangle-connected components *W* in *T*<sub>*k*</sub>(*G*<sub>*A*</sub>), recording each entry ((*W*, *k*), *λ*) where *λ* ⊆ *A* collects all anchors (direct and inherited from lower levels) sufficient to keep *W* at trussness ≥ *k* (Lemma 3).
    2. *Multi-anchor suffix candidates* (Algorithm 3, `candidates/CurrentSupportModel.h`, `candidates/PrefixOrder.h`): Finds current non-anchor *k*-hull components in *G*<sub>*A*</sub>, identifies all root groups *R*<sub>1</sub>, ..., *R*<sub>*n*</sub>, and builds one root-guided deletion path per root group *R*<sub>*i*</sub>. Every feasible suffix *S*<sub>*j*</sub> produces a candidate *C* = (*P*<sub>*C*</sub>, *U*<sub>*C*</sub>, *D*<sub>*C*</sub>, *k*<sub>*C*</sub>) with incoming anchors *P*<sub>*C*</sub>, promoted followers *U*<sub>*C*</sub> (new gain *B*<sub>*C*</sub> = ∑<sub>*e* ∈ *U*<sub>*C*</sub></sub> (*k*<sub>*C*</sub> + 1 − *t*(*e*))), and required retained anchors *D*<sub>*C*</sub> ⊆ *A* (direct supporting anchors with *t*(*a*) < *k*<sub>*C*</sub> + 1 plus inherited labels *λ* of *F*<sub>*k*<sub>*C*</sub>+1</sub> followers sharing a triangle with *U*<sub>*C*</sub>).
    3. *Dependency tree, tree DP, and branch-and-bound* (Algorithms 4–6, `retention/TreeDP.h`): Scores retained label weights *w*<sub>*C*</sub>(*λ*) excluding *P*<sub>*C*</sub> ∪ *U*<sub>*C*</sub>, splits labels into a laminar dependency tree *T* and crossing labels *X*<sup>*T*</sup> (Algorithm 4), runs bottom-up tree dynamic programming on *T* for any required anchor subset *D*\* (Algorithm 5), and resolves crossing labels via branch-and-bound pruned by Lemma 4's upper bound *f*<sub>*A*</sub><sup>*T*</sup>(*m*) + ∑<sub>*λ* ∈ *X*\*</sub> *w*<sub>*C*</sub>(*λ*) (Algorithm 6). The optimal retained set *A*\* of size *m* = *b* − |*P*<sub>*C*</sub>| and retained gain *v*\* satisfy the exchange gain lower bound *B*<sub>*C*</sub> + *v*\* ≤ *TG*(*A*\* ∪ *P*<sub>*C*</sub>, *G*) (Lemma 5).
    4. *Fast upper-bound pruning and group deduplication* (Algorithm 7, `retention/RetentionQueue.h`, `driver/ExchangeRound.h`): Deduplicates candidates sharing the same retention instance (|*P*<sub>*C*</sub>|, *D*<sub>*C*</sub>, *w*<sub>*C*</sub>), computes Lemma 6's exact-arithmetic fractional-share upper bound ∑<sub>*λ* ⊆ *D*<sub>*C*</sub></sub> *w*<sub>*C*</sub>(*λ*) + ⌊∑<sub>*j*=1..*r*</sub> *α*(*a*<sub>*j*</sub>)⌋ (where *r* = *m* − |*D*<sub>*C*</sub>| and *α*(*a*) = ∑<sub>*λ* : *a* ∈ *λ*</sub> *w*<sub>*C*</sub>(*λ*) / |*λ* \ *D*<sub>*C*</sub>|), and maintains a max-heap ordered by *B*<sub>*C*</sub> + *v̂*<sub>*C*</sub> so unpromising groups are pruned without invoking tree DP.

- **`JAS-Init`** (`jas-init`, [src/JAS-Init](src/JAS-Init)) — **Stage 1 initialization only (Algorithm 1).**
  Runs the exact Stage 1 pipeline of `JAS` (classic *k*-hull decomposition, root-guided deletion-path suffix certificates, single-edge upward-route candidates, and marginal-density greedy composition) and terminates once *b* anchors are selected without executing Stage 2 anchor exchange.

#### 2. State-of-the-Art and Exact Baselines

- **`GAS`** (`gas`, [src/GAS](src/GAS)) — **Greedy Anchor Selection baseline (ICDE 2025 [1]).**
  Refactored and optimized C++17 implementation of the state-of-the-art greedy algorithm [1]. In each iteration, `GAS` evaluates the marginal follower set of every unselected edge in the current anchored graph *G*<sub>*A*</sub> using upward-route search (`Followers.h`, `LocalHull.h`) accelerated by a truss component tree and follower-reuse index (`GasTree.h`, `GasReuseIndex.h`), then permanently adds the single edge with the highest marginal follower gain to *A* until *b* anchors are selected or no edge yields positive gain. Because edges are scored individually and never replaced, `GAS` misses synergistic multi-anchor combinations with zero individual gain and cannot revise suboptimal early selections.

- **`Exact`** (`exact`, [src/Exact](src/Exact)) — **Exhaustive optimal baseline.**
  Enumerates all C(|*E*|, *b*) edge subsets of size *b*, evaluates the exact trussness gain *TG*(*A*, *G*) of each subset via `ExactTrussSimulator` (`src/graph/TrussGainEvaluator.h`), and returns a globally optimal anchor set. Used on small benchmark subgraphs (25 vertices, *b* ∈ {1, ..., 5}) to measure solution quality relative to the optimum.

#### 3. Pruning-Bound Ablation Variants

All three variants preserve the exact Stage 1 and Stage 2 optimization semantics of `JAS` and therefore return the **exact same trussness gain and anchor set** whenever they finish within the time limit; they isolate the runtime acceleration of Lemmas 4 and 6:

- **`JAS-NoBnB`** (`jas-nobnb`, [src/JAS-NoBnB](src/JAS-NoBnB), `-DJAS_DISABLE_BNB`) — Disables Lemma 4's branch-and-bound upper-bound pruning inside Algorithm 6 (`src/JAS/exchange/retention/TreeDP.h`), forcing the crossing-label search to explore all feasible crossing-label subsets while keeping Lemma 6 active in Algorithm 7's candidate priority queue.
- **`JAS-NoUB`** (`jas-noub`, [src/JAS-NoUB](src/JAS-NoUB), `-DJAS_DISABLE_UB`) — Disables Lemma 6's top-*r* fractional-share upper bound (`Bounds::shared` in `src/JAS/exchange/retention/RetentionQueue.h`) in Algorithm 7, retaining only the coarse individual feasibility bound (`Bounds::individual`, summing labels with |*λ* \ *D*<sub>*C*</sub>| ≤ *r*) and total label weight sum while keeping Lemma 4 active inside Algorithm 6.
- **`JAS-NoAll`** (`jas-noall`, [src/JAS-NoAll](src/JAS-NoAll), `-DJAS_DISABLE_BNB -DJAS_DISABLE_UB`) — Disables both Lemma 4 and Lemma 6 simultaneously to measure their combined speedup.

#### 4. Module-Level Ablation Variants

All four variants share the exact same gain dependency table *Λ*, Lemma 6 upper-bound pruning, and stopping rule as `JAS`, isolating initialization (`JAS-Init` vs. `GAS`), multi-anchor suffix candidates (|*P*<sub>*C*</sub>| ≥ 1 vs. |*P*<sub>*C*</sub>| = 1), and retention optimization (exact tree DP vs. greedy deletion):

- **`GAS+Single`** (`gas+single`, [src/GAS+Single](src/GAS+Single)) — Starts from `GAS` initialization and restricts Stage 2 (`Mode::Single` in `RetentionQueue.h`) to single-anchor incoming candidates (|*P*<sub>*C*</sub>| = 1) mined by Algorithm 3. For each candidate, it releases the one anchor in *A* \ *D*<sub>*C*</sub> maximizing retained gain under *Λ* and accepts the best swap whose gain lower bound exceeds *g*.
- **`JAS-Single`** (`jas-single`, [src/JAS-Single](src/JAS-Single)) — Applies the identical single-anchor Stage 2 swap procedure (`Mode::Single`, |*P*<sub>*C*</sub>| = 1) starting from `JAS-Init` rather than `GAS`.
- **`JAS-GD`** (`jas-gd`, [src/JAS-GD](src/JAS-GD)) — Keeps `JAS-Init` and full multi-anchor suffix candidates from Algorithm 3, but replaces exact dependency-tree DP and branch-and-bound with adaptive greedy deletion (`Mode::GreedyDrop`, `src/JAS-GD/GreedyDrop.h`), iteratively dropping the non-required anchor in *A* \ *D*<sub>*C*</sub> whose removal incurs the smallest immediate retained-gain loss under *Λ* until *b* − |*P*<sub>*C*</sub>| anchors remain.
- **`GAS+Ex`** (`gas+ex`, [src/GAS+Ex](src/GAS+Ex)) — Pairs `GAS` initialization with our complete Stage 2 multi-anchor exchange framework (`Mode::Full`, Algorithms 2–7), evaluating how well Stage 2 improves a non-`JAS` initial anchor set.

#### 5. Peeling-Path Ablation Variants

Both variants keep Stage 1 marginal-density composition and Stage 2 multi-anchor exchange identical to `JAS`, changing only the deletion-path ordering inside *k*-hull components (`src/common/RootOrder.h`, `src/JAS-Init/RootDeletionPath.h`, `src/JAS/exchange/candidates/PrefixOrder.h`, `src/JAS/exchange/retention/RetentionCandidates.h`):

- **`JAS-MinSup`** (`jas-minsup`, [src/JAS-MinSup](src/JAS-MinSup), `-DJAS_PATH_MODE_MINSUP`) — Drops both multi-root grouping and BFS distance *d*<sub>*R*</sub>, constructing a single minimum-support deletion path (`peeling_order_minsup`) per *k*-hull component in both Stage 1 and Stage 2.
- **`JAS-RootLast`** (`jas-rootlast`, [src/JAS-RootLast](src/JAS-RootLast), `-DJAS_PATH_MODE_ROOTLAST`) — Retains multi-root grouping in Stage 2 (building one deletion path per root group *R*<sub>*i*</sub>) while dropping BFS distance *d*<sub>*R*</sub>, peeling edges outside *R*<sub>*i*</sub> by minimum support first and removing edges in *R*<sub>*i*</sub> last (`peeling_order_rootlast`).

---

## Build and Run

Requires CMake 3.18+, GCC with C++17 support, and Boost.Multiprecision headers.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
./build/jas <graph_file> <budget>
```

If Boost headers are located in a custom directory, pass `-DBoost_INCLUDE_DIR=/path/to/include` to `cmake`. All 13 executables are generated under `build/` (matching the executable names in the summary table above).

The input `<graph_file>` is a headerless edge list with one pair of nonnegative integer vertex IDs per line (lines starting with `#` or `%` are ignored; self-loops and duplicate/reversed edges are removed automatically). Each executable emits JSON lines to stdout reporting the initial anchor set and gain (`"event":"start"`), any accepted exchange rounds (`"event":"exchange"`), and the final total trussness gain `F` and selected edges `anchor_edges` (`"event":"complete"`).

---

## Datasets

Click a dataset name to download the original `.gz` file from [Stanford SNAP](https://snap.stanford.edu/data/). The statistics below describe the ten real-world graphs used in the paper.

| Dataset | Network | Vertices | Edges | Avg. degree | Triangles | Max. trussness | Max. support |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [Eu-core](https://snap.stanford.edu/data/email-Eu-core.txt.gz) | Email | 986 | 16,064 | 32.6 | 105K | 23 | 173 |
| [Facebook](https://snap.stanford.edu/data/facebook_combined.txt.gz) | Friendship | 4,039 | 88,234 | 43.7 | 1.61M | 97 | 293 |
| [Brightkite](https://snap.stanford.edu/data/loc-brightkite_edges.txt.gz) | Friendship | 58,228 | 214,078 | 7.4 | 495K | 43 | 272 |
| [Twitter](https://snap.stanford.edu/data/twitter_combined.txt.gz) | Followers | 81,306 | 1,342,296 | 33.0 | 13.1M | 82 | 2,648 |
| [Google](https://snap.stanford.edu/data/web-Google.txt.gz) | Web links | 875,713 | 4,322,051 | 9.9 | 13.4M | 44 | 3,086 |
| [WikiTalk](https://snap.stanford.edu/data/wiki-Talk.txt.gz) | Talk pages | 2,394,385 | 4,659,565 | 3.9 | 9.20M | 53 | 1,631 |
| [MemeTracker](https://snap.stanford.edu/data/bigdata/memetracker9/quotes_2008-08.txt.gz) | Post links | 3,769,056 | 6,371,787 | 3.4 | 9.62M | 112 | 1,336 |
| [as-Skitter](https://snap.stanford.edu/data/as-skitter.txt.gz) | Internet | 1,696,415 | 11,095,298 | 13.1 | 28.8M | 68 | 28,654 |
| [Patents](https://snap.stanford.edu/data/cit-Patents.txt.gz) | Citations | 3,774,768 | 16,518,947 | 8.8 | 7.52M | 36 | 591 |
| [LiveJournal](https://snap.stanford.edu/data/soc-LiveJournal1.txt.gz) | Friendship | 4,846,609 | 42,851,237 | 17.7 | 285.7M | 362 | 4,445 |

Average degree is twice the edge count divided by the vertex count. Max. trussness is the largest *k* for which the graph contains a *k*-truss. Max. support is the largest number of triangles containing any one edge.

**Preparing the input**

Decompress each file before use. The graph loader treats edges as undirected and unweighted, skips self-loops, and merges duplicate and reversed edges. The counts include all components and only vertices incident to a remaining edge.

- **Twitter** uses sparse account IDs. Map them to consecutive integers starting at 0 before loading the graph to avoid allocating memory up to the largest ID.
- **MemeTracker** links to the August 2008 archive. Keep posts dated August 1–10, 2008, inclusive (`T`). For each post, add an edge from its URL (`P`) to every linked URL (`L`). Ignore quotes (`Q`) and map URLs to integer IDs.

---

## Reference

[1] Hongbo Qiu, Renjie Sun, Chen Chen, and Xiaoyang Wang. "Enhance Stability of Network by Edge Anchor." In *Proceedings of the IEEE International Conference on Data Engineering (ICDE)*, pp. 3384–3396, 2025. DOI: [10.1109/ICDE65448.2025.00253](https://doi.org/10.1109/ICDE65448.2025.00253).
