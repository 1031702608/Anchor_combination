# Joint Anchor Selection (JAS)

Given an undirected graph and an edge budget `b`, the goal is to maximize the total increase in trussness of non-anchor edges. JAS starts from a joint anchor set and replaces anchors while an exchange certifies a larger gain.

This repository contains the algorithms for the comparison with Exact and the module ablation in the appendix. Each method has its own source folder and executable. The executables share the same graph reader, gain evaluator and edge IDs.

## Build and run

Use CMake 3.18 or later, a C++17 compiler with GNU integer built-ins, and the Boost.Multiprecision headers. Tested on Linux with GCC 15.2 and Boost 1.74. The optional experiment runner uses Python 3.8 or later and the standard library.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 1
./build/jas data/exact/brightkite/000272.txt 4
```

For a nonstandard Boost installation, pass `-DBoost_INCLUDE_DIR=/path/to/include` to CMake. This directory should contain `boost/multiprecision/cpp_int.hpp`.

In the example, JAS-Init finds four anchors with gain 11. JAS accepts one exchange, raising the gain to 15. The last line of the output is

```json
{"event":"complete","accepted_rounds":1,"budget":4,"selected":4,"F":15,"A":[61,62,128,146],"anchor_edges":[[4,13],[4,14],[12,14],[14,23]]}
```

## Methods

Use `./build/<executable> GRAPH BUDGET` for any row. The folder links lead to the method entry points. Variants call the same initialization and exchange modules so that a change in one component leaves the others fixed.

| Method and source | Executable | Initial selection | Exchange candidates | Retention |
| --- | --- | --- | --- | --- |
| [Exact](src/Exact) | `exact` | Enumerate all size-`b` sets | — | — |
| [GAS](src/GAS) | `gas` | Greedy single edges | — | — |
| [JAS-Init](src/JAS-Init) | `jas-init` | Joint initialization | — | — |
| [GAS+Single](src/GAS+Single) | `gas+single` | GAS | One incoming edge | Exact release |
| [JAS-Single](src/JAS-Single) | `jas-single` | JAS-Init | One incoming edge | Exact release |
| [JAS-GD](src/JAS-GD) | `jas-gd` | JAS-Init | All feasible suffixes | Adaptive greedy deletion |
| [GAS+Ex](src/GAS+Ex) | `gas+ex` | GAS | All feasible suffixes | Tree DP and branch-and-bound |
| [JAS](src/JAS) | `jas` | JAS-Init | All feasible suffixes | Tree DP and branch-and-bound |

- [Exact](src/Exact/main.cpp) visits every combination in lexicographic order. It runs anchored truss decomposition for each set and keeps the first optimum. Streaming combinations avoids storing the entire search space.
- [GAS](src/GAS/GAS.cpp) uses indexed triangles, upward routes, local hull updates and truss component tree reuse. When no candidate has a positive follower count, GAS stops. Its reported `selected` count can therefore be smaller than `budget`. This occurs on 14 of the 20 bundled graphs at budget 4 and 19 at budget 5. The two GAS-based exchange methods require a full initial set and report an error if GAS stops early.
- [Single swaps](src/JAS/exchange/retention/RetentionQueue.h) restrict incoming candidates to exactly one edge before grouping. They retain the same dependency weights, scoring and stopping condition as JAS.
- [JAS-GD](src/JAS-GD/GreedyDrop.h) removes the eligible old anchor with the smallest immediate loss of surviving label weight. Each broken label is charged once. The next deletion uses updated losses. Ties favor the smaller edge ID.

## Reproduce the comparisons

### Exact comparison

[Facebook](data/exact/facebook) and [Brightkite](data/exact/brightkite) each contain ten connected 25-vertex subgraphs. Filenames preserve the original sample IDs. The first command runs all four methods for budgets 1 and 2. The second runs the three scalable methods through budget 5.

```sh
python3 reproduce.py exact > small.csv
python3 reproduce.py exact --methods GAS JAS-Init JAS --budgets 1 2 3 4 5 > heuristics.csv
```

For a quick check, the mean gains at budget 4 across the ten inputs in each family are

| Family | GAS | JAS-Init | JAS |
| --- | ---: | ---: | ---: |
| Facebook | 56.7 | 60.5 | 65.3 |
| Brightkite | 38.3 | 43.5 | 46.6 |

To add the remaining exhaustive searches, run

```sh
python3 reproduce.py exact --methods Exact --budgets 3 4 5 --timeout 86400 > exhaustive.csv
```

**Plan for long runtimes.** A graph with `m` edges requires `binomial(m, b)` decompositions. The paper reports timeouts at budget 5. The runner applies the timeout separately to each method, graph and budget. For a single graph, add `--graphs data/exact/brightkite/000636.txt`.

### Appendix ablation

Try all five configurations on a small graph where GAS fills its budget.

```sh
python3 reproduce.py appendix --graphs data/exact/brightkite/000272.txt --budgets 4 > example.csv
```

The final gains in table order are 11 for GAS+Single, 12 for JAS-Single, 15 for JAS-GD, 12 for GAS+Ex and 15 for JAS.

The appendix uses the full input graphs at budgets 50, 100, 150, 200, 250 and 300. Supply those edge lists separately. The following example assumes that the input is in the current directory.

```sh
python3 reproduce.py appendix --graphs email-Eu-core.txt > appendix.csv
```

The [runner](reproduce.py) writes one CSV row per run and flushes it immediately. `seconds` is elapsed wall time including process startup and graph input. `early_stop` records the GAS result at its actual anchor count. A timeout or error leaves the gain blank. Exclude missing gains from averages and report how many runs finished. The historical experiment used separate executables for some stages. This release shares the in-memory graph within each run, so timings can differ.

## File formats

Input is a headerless edge list with two nonnegative integer vertex IDs per line. Compact IDs keep memory use low. Blank lines, comments beginning with `#` or `%`, self-loops and duplicate undirected edges are ignored. Each distinct non-loop edge receives a zero-based ID at its first appearance. Preserve the input order to reproduce tie breaking. The budget must lie between 1 and the number of distinct non-loop edges.

Each executable writes one JSON object per line. `start` reports the initial anchor IDs `A` and measured gain `F`. Each accepted `exchange` reports the certified lower bound `H`, gains `before` and `after`, the improvement `Delta` and the updated IDs. The `complete` record gives the final gain and the endpoint pairs in the same order as `A`. For methods without exchange, the initial and final values coincide.

## JAS source guide

| Paper algorithm | Implementation |
| --- | --- |
| 1. JAS-Init | [Generate candidates](src/JAS-Init/CandidateGenerator.h), [peel components](src/JAS-Init/RootDeletionPath.h) and [select by marginal density](src/JAS-Init/DynamicDensitySelector.h) |
| 2. BuildLabels | [Build the level index](src/JAS/exchange/candidates/CurrentSupportModel.h) and [collect dependency labels](src/JAS/exchange/retention/RetentionCandidates.h) |
| 3. SuffixCandidates | [Order the edges](src/JAS/exchange/candidates/PrefixOrder.h) and [scan and reuse suffix candidates](src/JAS/exchange/driver/CandidateCache.h) |
| 4. BuildDependencyTree | [Identify crossing labels](src/JAS/exchange/retention/RetentionCandidates.h) and [construct the tree](src/JAS/exchange/retention/TreeDP.h) |
| 5. TreeDP | [Merge subtree tables](src/JAS/exchange/retention/TreeDP.h) |
| 6. RetainAnchors | [Search over crossing labels and recover the retained anchors](src/JAS/exchange/retention/TreeDP.h) |
| 7. JAS | [Run the algorithm](src/JAS/Exchange.cpp), [update each round](src/JAS/exchange/driver/ExchangeRound.h) and [rank exchanges](src/JAS/exchange/retention/RetentionQueue.h) |

The [truss index](src/graph/TrussIndex.h) stores triangle incidences. The [gain evaluator](src/graph/TrussGainEvaluator.h) computes trussness for the initial anchor set and each selected exchange. It excludes anchors from the gain sum.
