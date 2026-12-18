# Joint Anchor Selection (JAS)

## Build and run

Requires CMake 3.18+, GCC with C++17 support, and Boost.Multiprecision headers.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 1
./build/jas data/exact/brightkite/000272.txt 4
```

Run `./build/<executable> <graph> <budget>`. The graph is a headerless edge list with one pair of nonnegative vertex IDs per line. The last JSON line reports the gain (`F`) and selected edges (`anchor_edges`).

For batch runs with Python 3.8+, use [reproduce.py](reproduce.py).

```sh
python3 reproduce.py exact > exact.csv
python3 reproduce.py appendix --graphs data/exact/brightkite/000272.txt --budgets 4 > appendix.csv
```

## Algorithms

| Algorithm | Executable | Description |
| --- | --- | --- |
| [JAS](src/JAS) | `jas` | Starts with JAS-Init and uses tree dynamic programming to choose which anchors to keep during multi-edge exchanges. |
| [JAS-Init](src/JAS-Init) | `jas-init` | Selects individual edges or groups of edges that yield the most new followers per additional anchor. |
| [GAS](src/GAS) | `gas` | Greedily selects the edge with the most followers at each step. |
| [Exact](src/Exact) | `exact` | Enumerates all sets of `b` edges and returns a set with maximum trussness gain. |
| [GAS+Single](src/GAS+Single) | `gas+single` | Starts with GAS and restricts each exchange to a one-for-one swap. |
| [JAS-Single](src/JAS-Single) | `jas-single` | Starts with JAS-Init and restricts each exchange to a one-for-one swap. |
| [JAS-GD](src/JAS-GD) | `jas-gd` | Replaces the JAS tree DP by greedily dropping the eligible anchor whose removal reduces the total dependency weight least. |
| [GAS+Ex](src/GAS+Ex) | `gas+ex` | Starts with GAS and applies the full JAS multi-edge exchange procedure. |

## Datasets

The paper uses the following ten datasets. Supply the full edge lists separately.

| Dataset | Vertices | Edges |
| --- | ---: | ---: |
| Eu-core | 986 | 16,064 |
| Facebook | 4,039 | 88,234 |
| Brightkite | 58,228 | 214,078 |
| Twitter | 81,306 | 1,342,296 |
| Google | 875,713 | 4,322,051 |
| WikiTalk | 2,394,385 | 4,659,565 |
| MemeTracker | 3,769,056 | 6,371,787 |
| as-Skitter | 1,696,415 | 11,095,298 |
| Patents | 3,774,768 | 16,518,947 |
| LiveJournal | 4,846,609 | 42,851,237 |
