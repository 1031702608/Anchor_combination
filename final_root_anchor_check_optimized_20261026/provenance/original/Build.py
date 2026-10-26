#!/usr/bin/env python3
"""Build the readable algorithm copy, or its frozen control/audit variant."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import subprocess
import time

ROOT = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--variant', choices=['control', 'optimized', 'audit'], default='optimized')
parser.add_argument('--cpu', type=int, default=2)
parser.add_argument('--diagnostics', action='store_true', help='enable analysis logs and extra checks; default off')
args = parser.parse_args()
diagnostics = args.diagnostics or args.variant == 'audit'
os.sched_setaffinity(0, {args.cpu})
os.nice(10)
out = ROOT / ('build' if args.variant == 'optimized' else 'review/' + args.variant + '_binaries')
out.mkdir(exist_ok=True)

# control 使用冻结原件；正常版和 audit 版都使用当前 src/。
if args.variant == 'control':
    snapshot = ROOT / 'review/baseline_snapshot'
    base = snapshot / 'home/qhb/projects/anchor_combination/algorithms'
    boost = snapshot / 'tmp/RetentionBudgetDeps_20261011_ddUQ2Jp8/usr/include'
    initial = ['g++', '-std=c++17', '-O2', '-fopenmp', '-I', str(base / 'finial algorithm'),
               '-I', str(boost), '-DFINAL_PATH_ROOT_SINGLE=1', str(base / 'finial algorithm/main.cpp')]
    raw = json.loads((snapshot / 'tmp/RetentionKeysBoundsSparseGate_20261011_al4tqmzf/trajectory.compile.command.json').read_text())['command']
    exchange = [str(snapshot / x.lstrip('/')) if x.startswith(('/tmp/', '/home/qhb/projects/anchor_combination/')) else x for x in raw[:-2]]
else:
    boost = ROOT / 'snapshot/tmp/RetentionBudgetDeps_20261011_ddUQ2Jp8/usr/include'
    common = ['g++', '-std=c++17', '-O2', '-fopenmp', '-I', str(ROOT / 'src'), '-I', str(boost),
              '-I', str(ROOT / 'review'), '-DATR_DIAGNOSTICS=' + str(int(diagnostics)),
              '-DATR_HELPER_REFERENCE_CHECK=' + str(int(args.variant == 'audit'))]
    initial = common + ['-DFINAL_PATH_ROOT_SINGLE=1', str(ROOT / 'src/initialization/main.cpp')]
    exchange = common + ['-DRAW_RETENTION_SHARE=1', '-DRAW_RETENTION_LAZY=1', str(ROOT / 'src/exchange/main.cpp')]
    if args.variant == 'audit':
        exchange += ['-DATR_CLEANUP_AUDIT=1']

# 两个入口共用相同编译配置；保留编译命令、依赖和二进制哈希以便复查。
for name, command in [('root_single_final', initial), ('frozen_root', exchange)]:
    command += ['-MMD', '-MF', str(out / (name + '.d')), '-o', str(out / name)]
    (out / (name + '.compile.command.json')).write_text(json.dumps(command, indent=2) + '\n')
    started = time.monotonic()
    with (out / (name + '.compile.stdout')).open('w') as stdout, (out / (name + '.compile.stderr')).open('w') as stderr:
        status = subprocess.run(command, stdout=stdout, stderr=stderr).returncode
    result = dict(exit=status, wall_seconds=time.monotonic() - started, cpu=args.cpu, variant=args.variant)
    if status == 0:
        result['sha256'] = hashlib.sha256((out / name).read_bytes()).hexdigest()
    (out / (name + '.compile.result.json')).write_text(json.dumps(result, indent=2) + '\n')
    print(name, json.dumps(result), flush=True)
    if status:
        raise SystemExit(status)

(out / 'config.json').write_text(json.dumps(dict(diagnostics=diagnostics, variant=args.variant)) + '\n')

# 只有正常版构建成功才更新运行资产清单，审计构建不会替换正常运行版本。
if args.variant == 'optimized':
    files = [ROOT / p for p in ['Build.py', 'Run.py', 'datasets.json', 'history.json',
                                'build/root_single_final', 'build/frozen_root', 'build/state_audit', 'build/config.json',
                                'review/baseline_history.json']]
    files += [p for p in (ROOT / 'src').rglob('*') if p.suffix in {'.h', '.cpp'}]
    files += list((ROOT / 'snapshot').rglob('*.py'))
    assets = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in files}
    (ROOT / 'assets.json').write_text(json.dumps(assets, indent=2, sort_keys=True) + '\n')
    print('Refreshed current source, runtime and binary hashes', flush=True)
