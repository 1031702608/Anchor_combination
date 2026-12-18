# Joint Anchor Selection (JAS)

This repository contains the source code, reproduction scripts, and online appendix for **Joint Edge Anchoring to Maximize Trussness Gain**, which addresses the Anchor Trussness Reinforcement (ATR) problem of selecting *b* anchor edges to maximize the total trussness increase of non-anchor edges in a graph. Unlike greedy one-by-one methods that miss synergistic edge combinations, our two-stage **Joint Anchor Selection (`JAS`)** framework first constructs an initial anchor set by mining multi-anchor suffix candidates on *k*-hull components (`JAS-Init`), and then iteratively refines it through budget-preserving multi-anchor exchanges powered by a gain dependency table, dependency-tree dynamic programming with branch-and-bound, and fast upper-bound pruning.

[Paper appendix (PDF)](Appendix.pdf) · Proofs of Lemmas 1–6 and additional baseline and ablation results (Figure 10).

## Build and run

Requires CMake 3.18+, GCC with C++17 support, and Boost.Multiprecision headers.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 1
./build/jas <graph_file> <budget>
```

The input `<graph_file>` is a headerless edge list with one pair of nonnegative vertex IDs per line. The last JSON line reports the total trussness gain (`F`) and selected anchor edges (`anchor_edges`).

For batch runs with Python 3.8+, use [reproduce.py](reproduce.py) with one or more graph files:

```sh
python3 reproduce.py appendix --graphs path/to/email-Eu-core.txt --budgets 50 100 > appendix.csv
python3 reproduce.py exact --graphs path/to/subgraph.txt --budgets 1 2 3 4 > exact.csv
```

## Algorithms

All eight executables below share the same C++17 graph representation and `-O3` compilation settings. In particular, **`GAS`** is our refactored and optimized C++17 implementation based on the ICDE 2025 paper [1], preserving its upward-route search and truss component tree acceleration to ensure a fair and consistent comparison.

| Algorithm | Executable | Description |
| --- | --- | --- |
| [JAS](src/JAS) | `jas` | Starts with JAS-Init and uses tree dynamic programming to choose which anchors to keep during multi-edge exchanges. |
| [JAS-Init](src/JAS-Init) | `jas-init` | Selects individual edges or groups of edges that yield the most new followers per additional anchor. |
| [GAS](src/GAS) | `gas` | Refactored and optimized C++17 implementation of the ICDE 2025 greedy baseline [1] that selects the single edge with the most followers at each step. |
| [Exact](src/Exact) | `exact` | Enumerates all sets of `b` edges and returns a set with maximum trussness gain. |
| [GAS+Single](src/GAS+Single) | `gas+single` | Starts with GAS and restricts each exchange to a one-for-one swap. |
| [JAS-Single](src/JAS-Single) | `jas-single` | Starts with JAS-Init and restricts each exchange to a one-for-one swap. |
| [JAS-GD](src/JAS-GD) | `jas-gd` | Replaces the JAS tree DP by greedily dropping the eligible anchor whose removal reduces the total dependency weight least. |
| [GAS+Ex](src/GAS+Ex) | `gas+ex` | Starts with GAS and applies the full JAS multi-edge exchange procedure. |

## Datasets

Click a dataset name to download the original `.gz` file from [Stanford SNAP](https://snap.stanford.edu/data/). The statistics below describe the graphs used in the paper.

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

## Reference

[1] Hongbo Qiu, Renjie Sun, Chen Chen, and Xiaoyang Wang. "Enhance Stability of Network by Edge Anchor." In *Proceedings of the IEEE International Conference on Data Engineering (ICDE)*, pp. 3384–3396, 2025. DOI: [10.1109/ICDE65448.2025.00253](https://doi.org/10.1109/ICDE65448.2025.00253).
