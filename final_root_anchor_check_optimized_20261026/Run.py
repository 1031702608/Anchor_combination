#!/usr/bin/env python3
"""Run initialization then root exchange. No independent offline audit is performed."""

import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

try:
    import resource
except ImportError:
    resource = None


ROOT = Path(__file__).resolve().parent
INTEGER = re.compile(rb"[+-]?[0-9]+")
EXCHANGE_ENV = {
    "RAW_REUSE_CANDIDATES": "1", "RAW_REUSE_TRIANGLES": "1",
    "ATR_CONSTRUCTION_MODE": "2", "ATR_SPARSE_DOMAIN": "1",
    "ATR_SPARSE_SCAN": "1", "ATR_SPARSE_KEYS": "1", "ATR_RETENTION_BOUNDS": "3",
}
THREAD_ENV = {"OMP_NUM_THREADS": "1", "OPENBLAS_NUM_THREADS": "1", "MKL_NUM_THREADS": "1"}


def write_json(path, value):
    temporary = path.with_name(path.name + ".tmp")
    temporary.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    temporary.replace(path)


def set_cpu(cpu):
    if cpu is None:
        return
    if not hasattr(os, "sched_setaffinity"):
        raise RuntimeError("--cpu requires Linux CPU-affinity support")
    if cpu not in os.sched_getaffinity(0):
        raise ValueError("Requested CPU is outside the process's allowed CPU set")
    os.sched_setaffinity(0, {cpu})


def validate_graph(path):
    """Stream the original bytes; never reorder, deduplicate, or rewrite edges."""
    digest = hashlib.sha256()
    rows = 0
    non_loop_rows = 0
    maximum = 0
    with path.open("rb") as stream:
        for rows, line in enumerate(stream, 1):
            digest.update(line)
            fields = line.split()
            if len(fields) != 2 or any(INTEGER.fullmatch(field) is None for field in fields):
                raise ValueError("Graph line " + str(rows) +
                                 " must contain exactly two integers; headers, comments and blank lines are unsupported")
            u, v = map(int, fields)
            if min(u, v) < 0 or max(u, v) >= 2147483647:
                raise ValueError("Graph line " + str(rows) +
                                 " has a vertex outside the supported nonnegative signed-int range")
            maximum = max(maximum, u, v)
            non_loop_rows += int(u != v)
    if not rows or not non_loop_rows:
        raise ValueError("Graph must contain at least one non-loop edge")
    return {"sha256": digest.hexdigest(), "input_rows": rows, "maximum_vertex_id": maximum}


def child_cpu_seconds():
    if resource is None:
        return None
    usage = resource.getrusage(resource.RUSAGE_CHILDREN)
    return usage.ru_utime + usage.ru_stime


def execute(output, name, command, environment, explicit_environment):
    write_json(output / (name + ".command.json"), {
        "command": command, "cwd": str(ROOT), "environment": explicit_environment,
        "started_utc": datetime.now(timezone.utc).isoformat(),
    })
    cpu_before = child_cpu_seconds()
    started = time.perf_counter()
    with (output / (name + ".stdout")).open("w", encoding="utf-8") as stdout, \
            (output / (name + ".stderr")).open("w", encoding="utf-8") as stderr:
        process = subprocess.run(command, cwd=ROOT, env=environment,
                                 stdout=stdout, stderr=stderr, check=False)
    wall = time.perf_counter() - started
    cpu_after = child_cpu_seconds()
    result = {"returncode": process.returncode, "wall_seconds": wall,
              "cpu_seconds": None if cpu_before is None else cpu_after - cpu_before}
    write_json(output / (name + ".result.json"), result)
    if process.returncode:
        raise RuntimeError(name + " failed with return code " + str(process.returncode) +
                           "; inspect " + str(output / (name + ".stderr")))
    return result


def read_report(path):
    fields = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        values = line.split()
        if values and not values[0].startswith("#"):
            if values[0] in fields:
                raise ValueError("Repeated initialization report field: " + values[0])
            fields[values[0]] = values[1:]
    return fields


def read_endpoints(path):
    first = last = None
    with path.open(encoding="utf-8") as stream:
        for line in stream:
            row = json.loads(line)
            if row.get("event") == "start":
                if first is not None:
                    raise ValueError("Repeated exchange start record")
                first = row
            elif row.get("event") == "complete":
                if last is not None:
                    raise ValueError("Repeated exchange complete record")
                last = row
    if first is None or last is None:
        raise ValueError("Exchange output lacks start or complete record")
    return first, last


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--graph", type=Path, required=True, help="Headerless, two-integer-column edge list")
    parser.add_argument("--budget", type=int, required=True, help="Positive anchor budget, e.g. 100 or 200")
    parser.add_argument("--output", type=Path, required=True, help="New output directory; existing paths are refused")
    parser.add_argument("--cpu", type=int, help="Optional single Linux CPU number")
    args = parser.parse_args()
    if not 0 < args.budget <= 2147483647:
        raise ValueError("--budget must be a positive signed-int value")
    set_cpu(args.cpu)
    graph = args.graph.expanduser().resolve()
    output = args.output.expanduser().resolve()
    if not graph.is_file():
        raise ValueError("Graph file does not exist: " + str(graph))
    if output.exists():
        raise ValueError("Output path already exists; choose a new directory: " + str(output))
    config = json.loads((ROOT / "build/config.json").read_text(encoding="utf-8"))
    if config.get("status") != "complete":
        raise ValueError("Build is incomplete; run Build.py successfully first")
    for name in ("root_single_final", "frozen_root"):
        executable = ROOT / "build" / name
        if hashlib.sha256(executable.read_bytes()).hexdigest() != config["binaries"][name]:
            raise ValueError("Built executable differs from build/config.json: " + name)
    print("Checking graph input without changing its bytes or edge order...", flush=True)
    input_info = validate_graph(graph)
    output.mkdir(parents=True, exist_ok=False)
    write_json(output / "input.json", {
        "graph": str(graph), "requested_budget": args.budget, "cpu": args.cpu,
        "graph_validation": input_info, "build": config,
        "independent_audit_performed": False,
    })
    environment = {key: value for key, value in os.environ.items()
                   if not key.startswith(("ATR_", "RAW_"))}
    environment.update(THREAD_ENV)
    report = output / "initialization.report"
    trajectory = output / "trajectory.jsonl"
    try:
        print("Running initialization...", flush=True)
        initial_cost = execute(output, "initialization", [str(ROOT / "build/root_single_final"),
            str(graph), str(args.budget), "1", str(report)], environment, dict(THREAD_ENV))
        fields = read_report(report)
        effective_budget = int(fields["budget"][0])
        anchors = list(map(int, fields["anchors"]))
        if effective_budget <= 0 or len(anchors) != effective_budget:
            raise ValueError("Initialization report has an invalid effective budget or anchor count")
        exchange_environment = dict(environment)
        exchange_environment.update(EXCHANGE_ENV)
        print("Running root exchange...", flush=True)
        exchange_cost = execute(output, "exchange", [str(ROOT / "build/frozen_root"),
            str(graph), str(report), "0", "eager", str(trajectory)],
            exchange_environment, {**THREAD_ENV, **EXCHANGE_ENV})
        first, last = read_endpoints(trajectory)
        if first["A"] != sorted(anchors) or first["budget"] != effective_budget:
            raise ValueError("Exchange start does not match initialization anchors or budget")
        if first["F"] != int(fields["exact_gain"][0]):
            raise ValueError("Initialization gain differs from exchange's exact initial evaluation")
        if last["F"] < first["F"] or len(last["A"]) != effective_budget:
            raise ValueError("Exchange terminal record violates gain or budget consistency")
        total_cpu = None if initial_cost["cpu_seconds"] is None else (
            initial_cost["cpu_seconds"] + exchange_cost["cpu_seconds"])
        result = {
            "status": "complete", "requested_budget": args.budget, "effective_budget": effective_budget,
            "initial_gain": first["F"], "final_gain": last["F"],
            "gain_source": "Existing exact gain fields in exchange start and complete records",
            "independent_audit_performed": False,
            "costs": {"initialization": initial_cost, "exchange": exchange_cost},
            "algorithm_process_wall_seconds": initial_cost["wall_seconds"] + exchange_cost["wall_seconds"],
            "algorithm_process_cpu_seconds": total_cpu,
            "timing_note": "Process times exclude input preflight and report parsing; no independent audit was run",
            "exchange_start": first, "exchange_complete": last,
            "finished_utc": datetime.now(timezone.utc).isoformat(),
        }
        write_json(output / "result.json", result)
        print("Initial gain: " + str(first["F"]) + "; final gain: " + str(last["F"]))
        print("Saved result: " + str(output / "result.json"))
        print("Independent offline audit: not performed.")
        return 0
    except BaseException as error:
        write_json(output / "failure.json", {
            "status": "failed", "error": str(error) or type(error).__name__,
            "finished_utc": datetime.now(timezone.utc).isoformat(),
        })
        raise


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        print("Run interrupted.", file=sys.stderr)
        raise SystemExit(130)
    except Exception as error:
        print("Run error: " + str(error), file=sys.stderr)
        raise SystemExit(1)
