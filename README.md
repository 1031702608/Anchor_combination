# Joint Anchor Selection (JAS)

JAS selects `b` edges in an undirected graph to maximize the total increase in trussness of the remaining edges. It first builds an anchor set with JAS-Init, then exchanges anchors while it can certify a gain improvement. Both stages run in one process and share the graph index.

## Build and run

Use CMake 3.18 or later, a C++17 compiler with GNU integer built-ins, and the Boost.Multiprecision headers. The example was tested on Linux with GCC 15.2 and Boost 1.74.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 1
./build/jas data/exact/brightkite/000272.txt 4
```

If Boost is installed outside the compiler's search path, add `-DBoost_INCLUDE_DIR=/path/to/include` to the first command. This directory should contain `boost/multiprecision/cpp_int.hpp`.

The example starts with a gain of 11 and accepts one exchange. The last line gives the final gain and the four selected edges.

```json
{"event":"complete","accepted_rounds":1,"F":15,"A":[61,62,128,146],"anchor_edges":[[4,13],[4,14],[12,14],[14,23]]}
```

### Input and output

Run `./build/jas GRAPH BUDGET` with a headerless edge list. Each line contains two nonnegative integer vertex IDs separated by whitespace. Compact vertex IDs keep memory use low. Blank lines, comments starting with `#` or `%`, self-loops and duplicate undirected edges are ignored. The budget must be between 1 and the number of distinct non-loop edges.

The program writes one JSON object per line. In every record, `A` contains zero-based edge IDs in the order assigned to distinct non-loop edges on first appearance in the input. Preserve input order to reproduce tie breaking.

| Event | Meaning |
| --- | --- |
| `start` | Initial anchors and their measured trussness gain `F` after JAS-Init. |
| `exchange` | Updated anchors, certified lower bound `H`, measured gains `before` and `after`, and their difference `Delta`. |
| `complete` | Final gain `F`, accepted exchange count and endpoint pairs `anchor_edges` in the same order as `A`. |

## Graphs for the Exact comparison

[Facebook](data/exact/facebook) and [Brightkite](data/exact/brightkite) each contain ten connected 25-vertex subgraphs. The filenames preserve the original sample IDs. These are the inputs used for the paper's comparison with exhaustive search. The executable runs JAS. The exhaustive Exact solver is outside the scope of this release.

Run the following from the repository root with Python 3 to compute the mean final gain over each set of ten graphs for budgets 1 through 5.

```sh
python3 - <<'PY'
import json
import subprocess
from pathlib import Path

for family in ("facebook", "brightkite"):
    graphs = sorted((Path("data/exact") / family).glob("*.txt"))
    assert len(graphs) == 10
    for b in range(1, 6):
        gains = []
        for graph in graphs:
            out = subprocess.check_output(["./build/jas", str(graph), str(b)], text=True)
            gains.append(json.loads(out.splitlines()[-1])["F"])
        print(f"{family}  b={b}  mean={sum(gains) / len(gains):.1f}")
PY
```

With `b = 4`, the mean JAS gains are **65.3** on Facebook and **46.6** on Brightkite.

## Source guide

| Paper algorithm | Implementation |
| --- | --- |
| 1. JAS-Init | [Generate candidates](src/initialization/CandidateGenerator.h), [peel components](src/initialization/RootDeletionPath.h) and [select by marginal density](src/initialization/DynamicDensitySelector.h) |
| 2. BuildLabels | [Build the level index](src/exchange/candidates/CurrentSupportModel.h) and [collect dependency labels](src/exchange/retention/RetentionCandidates.h) |
| 3. SuffixCandidates | [Order the edges](src/exchange/candidates/PrefixOrder.h) and [scan and reuse suffix candidates](src/exchange/driver/CandidateCache.h) |
| 4. BuildDependencyTree | [Identify crossing labels](src/exchange/retention/RetentionCandidates.h) and [construct the tree](src/exchange/retention/TreeDP.h) |
| 5. TreeDP | [Merge subtree tables](src/exchange/retention/TreeDP.h) |
| 6. RetainAnchors | [Search over crossing labels and recover the retained anchors](src/exchange/retention/TreeDP.h) |
| 7. JAS | [Run the algorithm](src/main.cpp), [update each round](src/exchange/driver/ExchangeRound.h) and [rank exchanges](src/exchange/retention/RetentionQueue.h) |

The [truss index](src/graph/TrussIndex.h) stores triangle incidences. The [gain evaluator](src/graph/TrussGainEvaluator.h) computes trussness for the initial anchor set and each selected exchange. It excludes anchors from the gain sum.
