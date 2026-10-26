#!/usr/bin/env python3
"""Compile the unchanged initialization and exchange sources, sequentially."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time


ROOT = Path(__file__).resolve().parent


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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--boost-include", type=Path,
                        help="Directory containing boost/multiprecision/cpp_int.hpp; otherwise use system headers")
    parser.add_argument("--cpu", type=int, help="Optional single Linux CPU number")
    parser.add_argument("--diagnostics", action="store_true",
                        help="Enable diagnostic output; does not enable the historical reference checker")
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"),
                        help="C++ compiler executable (default: CXX or g++)")
    args = parser.parse_args()
    set_cpu(args.cpu)
    boost = args.boost_include.expanduser().resolve() if args.boost_include else None
    if boost is not None and not (boost / "boost/multiprecision/cpp_int.hpp").is_file():
        raise ValueError("--boost-include must contain boost/multiprecision/cpp_int.hpp")

    out = ROOT / "build"
    out.mkdir(parents=True, exist_ok=True)
    configuration = {
        "status": "building", "diagnostics": args.diagnostics,
        "helper_reference_check": False, "cpu": args.cpu,
        "boost_include": str(boost) if boost is not None else None,
        "compiler": args.cxx, "binaries": {},
    }
    write_json(out / "config.json", configuration)
    common = [args.cxx, "-std=c++17", "-O2", "-fopenmp", "-I", str(ROOT / "src")]
    if boost is not None:
        common += ["-I", str(boost)]
    common += ["-DATR_DIAGNOSTICS=" + str(int(args.diagnostics)),
               "-DATR_HELPER_REFERENCE_CHECK=0"]
    jobs = [
        ("root_single_final", ["-DFINAL_PATH_ROOT_SINGLE=1"], "src/initialization/main.cpp"),
        ("frozen_root", ["-DRAW_RETENTION_SHARE=1", "-DRAW_RETENTION_LAZY=1"], "src/exchange/main.cpp"),
    ]
    try:
        for name, definitions, source in jobs:
            executable = out / name
            command = common + definitions + [str(ROOT / source), "-MMD", "-MF",
                                               str(out / (name + ".d")), "-o", str(executable)]
            write_json(out / (name + ".compile.command.json"), {
                "command": command, "cwd": str(ROOT),
            })
            started = time.perf_counter()
            with (out / (name + ".compile.stdout")).open("w", encoding="utf-8") as stdout, \
                    (out / (name + ".compile.stderr")).open("w", encoding="utf-8") as stderr:
                process = subprocess.run(command, cwd=ROOT, stdout=stdout, stderr=stderr, check=False)
            result = {"returncode": process.returncode,
                      "wall_seconds": time.perf_counter() - started}
            if process.returncode == 0:
                result["sha256"] = hashlib.sha256(executable.read_bytes()).hexdigest()
                configuration["binaries"][name] = result["sha256"]
            write_json(out / (name + ".compile.result.json"), result)
            print(name + ": " + json.dumps(result), flush=True)
            if process.returncode != 0:
                raise RuntimeError("Compilation failed; inspect build/" + name + ".compile.stderr")
        configuration["status"] = "complete"
        write_json(out / "config.json", configuration)
        print("Both programs compiled. No dataset experiment was started.")
        return 0
    except BaseException as error:
        configuration["status"] = "failed"
        configuration["error"] = str(error) or type(error).__name__
        write_json(out / "config.json", configuration)
        raise


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        print("Build interrupted.", file=sys.stderr)
        raise SystemExit(130)
    except Exception as error:
        print("Build error: " + str(error), file=sys.stderr)
        raise SystemExit(1)
