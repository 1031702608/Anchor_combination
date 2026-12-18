#!/usr/bin/env python3
"""Run the Exact comparison or the appendix ablations. CSV goes to stdout."""

import argparse
import csv
import json
import math
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent
METHODS = {
    "exact": ("Exact", "GAS", "JAS-Init", "JAS"),
    "appendix": ("GAS+Single", "JAS-Single", "JAS-GD", "GAS+Ex", "JAS"),
}
FIELDS = ("dataset", "graph", "budget", "method", "status", "selected",
          "initial_gain", "gain", "rounds", "seconds", "anchor_ids")


def arguments():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("suite", choices=METHODS)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build")
    parser.add_argument("--graphs", type=Path, nargs="+", help="Input edge lists")
    parser.add_argument("--budgets", type=int, nargs="+", help="Positive anchor budgets")
    parser.add_argument("--methods", nargs="+", help="Method names as printed in the paper")
    parser.add_argument("--timeout", type=float, default=86400, help="Wall seconds per run")
    args = parser.parse_args()
    if not math.isfinite(args.timeout) or args.timeout <= 0:
        parser.error("the timeout must be finite and positive")
    if args.suite == "appendix" and not args.graphs:
        parser.error("supply one or more full graph files with --graphs")
    args.methods = args.methods or METHODS[args.suite]
    if set(args.methods) - set(METHODS[args.suite]):
        parser.error("available methods are " + ", ".join(METHODS[args.suite]))
    args.budgets = args.budgets or ([1, 2] if args.suite == "exact" else list(range(50, 301, 50)))
    if min(args.budgets) < 1:
        parser.error("budgets must be positive")
    if not args.graphs:
        args.graphs = []
        for family in ("facebook", "brightkite"):
            inputs = sorted((ROOT / "data" / "exact" / family).glob("*.txt"))
            if len(inputs) != 10:
                parser.error("expected 10 graphs for " + family)
            args.graphs.extend(inputs)
    for path in args.graphs + [args.build_dir / m.lower() for m in args.methods]:
        if not path.is_file():
            parser.error(f"missing file {path}")
    return args


def measure(args, graph, budget, method):
    dataset = graph.parent.name if args.suite == "exact" else graph.stem
    row = dict(dataset=dataset, graph=graph.name, budget=budget, method=method)
    command = [str((args.build_dir / method.lower()).resolve()), str(graph), str(budget)]
    start = time.perf_counter()
    try:
        result = subprocess.run(command, text=True, capture_output=True, timeout=args.timeout)
        if result.returncode:
            raise RuntimeError(result.stderr.strip() or f"exit code {result.returncode}")
        lines = result.stdout.splitlines()
        first, last = json.loads(lines[0]), json.loads(lines[-1])
        if first["event"] != "start" or last["event"] != "complete":
            raise ValueError("incomplete output")
        n = last["selected"]
        if n != len(set(last["A"])) or n > budget or (n < budget and method != "GAS"):
            raise ValueError("inconsistent anchor count")
        row.update(status="ok" if n == budget else "early_stop", selected=n,
                   initial_gain=first["F"], gain=last["F"], rounds=last["accepted_rounds"],
                   anchor_ids=" ".join(map(str, last["A"])))
    except subprocess.TimeoutExpired:
        row["status"] = "timeout"
    except (OSError, RuntimeError, ValueError, IndexError, KeyError) as error:
        print(f"{graph} b={budget} {method} failed with {error}", file=sys.stderr)
        row["status"] = "error"
    row["seconds"] = f"{time.perf_counter() - start:.6f}"
    return row


def main():
    args = arguments()
    writer = csv.DictWriter(sys.stdout, fieldnames=FIELDS, lineterminator="\n")
    writer.writeheader()
    failed = False
    for budget in args.budgets:
        for graph in args.graphs:
            for method in args.methods:
                row = measure(args, graph, budget, method)
                writer.writerow(row)
                sys.stdout.flush()
                failed |= row["status"] == "error"
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
