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

| Algorithm | Executable |
| --- | --- |
| [JAS](src/JAS) | `jas` |
| [JAS-Init](src/JAS-Init) | `jas-init` |
| [GAS](src/GAS) | `gas` |
| [Exact](src/Exact) | `exact` |
| [GAS+Single](src/GAS+Single) | `gas+single` |
| [JAS-Single](src/JAS-Single) | `jas-single` |
| [JAS-GD](src/JAS-GD) | `jas-gd` |
| [GAS+Ex](src/GAS+Ex) | `gas+ex` |

## Datasets

| Included dataset | Subgraphs | Vertices per subgraph |
| --- | ---: | ---: |
| [Facebook](data/exact/facebook) | 10 | 25 |
| [Brightkite](data/exact/brightkite) | 10 | 25 |

For the full-graph experiments, supply the edge lists separately for Eu-core, Facebook, Brightkite, Twitter, Google, WikiTalk, MemeTracker, as-Skitter, Patents, and LiveJournal.
