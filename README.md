# Joint Anchor Selection (JAS)

C++17 implementation and online appendix ([Appendix.pdf](Appendix.pdf)) for **Joint Edge Anchoring to Maximize Trussness Gain**.

## Build and Run

Requirements: CMake (>= 3.18), GCC with C++17 support, and Boost headers (`libboost-dev` on Ubuntu).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 4
./build/jas <graph_file> <budget>
```

All experiments in the paper were conducted on Ubuntu 26.04.1 LTS with two Intel Xeon Gold 6248R CPUs and compiled using GCC 15.2.0 (`-O3`). Each target under `src/` builds a lowercase executable in `build/` (e.g., `jas`, `jas-init`, `gas`). The input `<graph_file>` is an unweighted undirected edge list with two nonnegative integer vertex IDs per line; lines starting with `#` or `%`, self-loops, and duplicate edges are ignored. Since `GAS` [1] is the only existing algorithm for the Anchor Trussness Reinforcement (ATR) problem, we design a series of variant algorithms as additional baselines to evaluate the effectiveness of the techniques proposed in the paper.

## Algorithms

| Method | Directory | Description |
| --- | --- | --- |
| `JAS` | [src/JAS](src/JAS) | Two-stage joint anchor selection algorithm |
| `JAS‑Init` | [src/JAS‑Init](src/JAS-Init) | Stage 1 initialization only |
| `JAS‑Init‑All` | [src/JAS‑Init‑All](src/JAS-Init-All) | Stage 1 initialization enumerating all root groups |
| `GAS` | [src/GAS](src/GAS) | Greedy single-edge baseline [1] |
| `Exact` | [src/Exact](src/Exact) | Exhaustive search over all size-`b` anchor sets |
| `JAS‑NoBnB` | [src/JAS‑NoBnB](src/JAS-NoBnB) | `JAS` without the branch-and-bound upper bound |
| `JAS‑NoUB` | [src/JAS‑NoUB](src/JAS-NoUB) | `JAS` without the fast retention upper bound |
| `JAS‑NoAll` | [src/JAS‑NoAll](src/JAS-NoAll) | `JAS` without both pruning bounds |
| `GAS+Single` | [src/GAS+Single](src/GAS+Single) | `GAS` initialization with single-anchor Stage 2 swaps |
| `JAS‑Single` | [src/JAS‑Single](src/JAS-Single) | `JAS-Init` with single-anchor Stage 2 swaps |
| `JAS‑GD` | [src/JAS‑GD](src/JAS-GD) | `JAS` replacing tree DP retention with greedy deletion |
| `GAS+Ex` | [src/GAS+Ex](src/GAS+Ex) | `GAS` initialization with Stage 2 multi-anchor exchange |
| `JAS‑MinSup` | [src/JAS‑MinSup](src/JAS-MinSup) | `JAS` without root grouping or BFS distance |
| `JAS‑RootLast` | [src/JAS‑RootLast](src/JAS-RootLast) | `JAS` keeping Stage 2 root grouping without BFS distance |
| `JAS‑RootEdge` | [src/JAS‑RootEdge](src/JAS-RootEdge) | `JAS` treating each deficient edge as an individual root |

## Datasets

Experiments use ten public graphs from [SNAP](https://snap.stanford.edu/data/):

| Dataset | Network | Vertices | Edges | Avg. degree | Triangles | Max. trussness | Max. support |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [Eu-core](https://snap.stanford.edu/data/email-Eu-core.txt.gz) | Email | 986 | 16,064 | 32.58 | 105.46K | 23 | 173 |
| [Facebook](https://snap.stanford.edu/data/facebook_combined.txt.gz) | Friendship | 4,039 | 88,234 | 43.69 | 1.61M | 97 | 293 |
| [Brightkite](https://snap.stanford.edu/data/loc-brightkite_edges.txt.gz) | Friendship | 58,228 | 214,078 | 7.35 | 494.73K | 43 | 272 |
| [Twitter](https://snap.stanford.edu/data/twitter_combined.txt.gz) | Followers | 81,306 | 1,342,296 | 33.02 | 13.08M | 82 | 2,648 |
| [Google](https://snap.stanford.edu/data/web-Google.txt.gz) | Web links | 875,713 | 4,322,051 | 9.87 | 13.39M | 44 | 3,086 |
| [WikiTalk](https://snap.stanford.edu/data/wiki-Talk.txt.gz) | Talk pages | 2,394,385 | 4,659,565 | 3.89 | 9.20M | 53 | 1,631 |
| [MemeTracker](https://snap.stanford.edu/data/bigdata/memetracker9/quotes_2008-08.txt.gz) | Post links | 3,769,056 | 6,371,787 | 3.38 | 9.62M | 112 | 1,336 |
| [Skitter](https://snap.stanford.edu/data/as-skitter.txt.gz) | Internet | 1,696,415 | 11,095,298 | 13.08 | 28.77M | 68 | 28,654 |
| [Patents](https://snap.stanford.edu/data/cit-Patents.txt.gz) | Citations | 3,774,768 | 16,518,947 | 8.75 | 7.52M | 36 | 591 |
| [LiveJournal](https://snap.stanford.edu/data/soc-LiveJournal1.txt.gz) | Friendship | 4,846,609 | 42,851,237 | 17.68 | 285.73M | 362 | 4,445 |

## Reference

[1] Hongbo Qiu, Renjie Sun, Chen Chen, and Xiaoyang Wang. Enhance Stability of Network by Edge Anchor. In *ICDE*, pages 3384-3396, 2025.
