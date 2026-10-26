#!/usr/bin/env python3
"""One root-single Final + frozen root exchange pipeline; budget is a CLI argument."""
from pathlib import Path
from datetime import datetime, timezone, timedelta
import argparse
import fcntl
import hashlib
import importlib
import json
import os
import subprocess
import shutil
import sys
import time
import traceback

ROOT = Path(__file__).resolve().parent
PROJECT = ROOT / "snapshot/home/qhb/projects/anchor_combination/algorithms/trace_causal_separator_exchange"
LIMIT = 48 * 3600
ORDER = ("college", "facebook", "brightkite", "gowalla", "youtube", "google",
         "cit_patents", "email_eu_core", "email_enron", "cit_hepph",
         "com_amazon", "com_dblp", "twitter", "amazon0505", "pokec", "livejournal")
PAPER_ORDER = ORDER[:6] + ("cit_patents", "pokec", "livejournal")
ALIASES = {"patents": "cit_patents", "eu-core": "email_eu_core",
           "enron": "email_enron", "hepph": "cit_hepph",
           "amazon": "com_amazon", "dblp": "com_dblp"}
DATASETS = json.loads((ROOT / "datasets.json").read_text())
HISTORY = json.loads((ROOT / "history.json").read_text())
DIAGNOSTICS = json.loads((ROOT / "build/config.json").read_text())["diagnostics"]
EXCHANGE_BINARY = ROOT / "build/frozen_root"
BASELINE_HISTORY = json.loads((ROOT / "review/baseline_history.json").read_text())

def now():
    return datetime.now(timezone.utc)

def sha(path):
    h = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()

def load(path):
    return json.loads(Path(path).read_text())

def atomic(path, value):
    path = Path(path)
    tmp = path.with_name(path.name + ".tmp." + str(os.getpid()))
    tmp.write_text(json.dumps(value, sort_keys=True, indent=2) + "\n")
    os.replace(tmp, path)

def event(kind, **fields):
    print(json.dumps(dict(event=kind, time=now().isoformat(), **fields)), flush=True)

def verify_map(values):
    for path, expected in values.items():
        if sha(path) != expected:
            raise RuntimeError("Frozen file changed: " + str(path))

# 运行前核对代码与二进制版本，避免把不同版本的结果混在同一实验目录。
def verify_assets():
    verify_map({str(ROOT / p): h for p, h in load(ROOT / "assets.json").items()})

# 本副本允许修改；原始项目始终按创建副本时的哈希保护。
def preserve_original():
    verify_map(load(ROOT / "validation/protected_before.json"))

def family_path(budget, name):
    return ROOT / "experiments" / "anchor_replacement" / ("b" + str(budget)) / "runs" / name

def initialization_command(budget, name, report):
    return [str(ROOT / "build/root_single_final"), DATASETS[name]["graph"],
            str(budget), "1", str(report)]

# 三个进程依次负责初始化、root 交换和独立重算；预算只由命令行传入。
def commands(budget, name):
    folder = family_path(budget, name)
    report = folder / "initialization/initialization.report"
    cell = folder / "root"
    return {
        "initialization": initialization_command(budget, name, report),
        "exchange": [str(ROOT / "build/frozen_root"), DATASETS[name]["graph"],
                     str(report), "0", "eager", str(cell / "trajectory.jsonl")],
        "audit": [str(ROOT / "build/state_audit"), DATASETS[name]["graph"],
                  str(cell / "trajectory.requests"), str(cell / "trajectory.dual.jsonl")],
    }

# 只复用已完成且已核验的同图、同预算、同版本结果；不把未完成任务当成成功。
def existing_result(budget, name):
    historical = HISTORY.get(str(budget), {}).get("entries", {}).get(name)
    folder = family_path(budget, name)
    if historical is not None:
        if folder.resolve() != Path(historical["path"]).resolve():
            raise RuntimeError("Historical result link changed")
        verify_map({str(folder / p): h for p, h in historical["files"].items()})
        if historical["graph_sha256"] != DATASETS[name]["graph_sha256"]:
            raise RuntimeError("Historical graph differs from selected input")
    elif not (folder / "result.json").exists():
        # 本版本已通过回归的正式运行直接复用，避免重复跑前六图。
        checked = ROOT / 'review' / f'switch_optimized_{name}_b{budget}'
        if not (checked / 'complete.json').exists():
            return None
        row = load(checked / 'result.json')
        verify_map({str(checked / p): h for p, h in load(checked / 'complete.json')['files'].items()})
        verify_map(row['binaries'])
        assert row['status'] == 'PASS' and row['diagnostics'] == DIAGNOSTICS
        assert load(checked / 'input.json')['graph_sha256'] == DATASETS[name]['graph_sha256']
        return dict(dataset=name, budget=budget, status='complete_audited',
                    initial_gain=row['initial_gain'], final_gain=row['final_gain'],
                    exchange_increment=row['final_gain']-row['initial_gain'],
                    algorithm_cpu_seconds=row['algorithm_cpu_seconds'],
                    algorithm_wall_seconds=row['algorithm_wall_seconds'],
                    offline_audit_cpu_seconds=row['offline_audit_cpu_seconds'],
                    historical=False, path=str(checked), validation_scope=row['validation_scope'])
    result = load(folder / "result.json")
    initial = load(folder / "initial.json")
    root = load(folder / "root/result.json")
    if result["status"] != "complete_audited" or root["status"] != "audited":
        raise RuntimeError("Existing result is incomplete: " + str(folder))
    if initial["spec"]["budget"] != budget:
        raise RuntimeError("Budget mismatch: " + str(folder))
    if historical is None:
        input_record = load(folder / "root/input.json")
        if input_record["graph_sha256"] != DATASETS[name]["graph_sha256"]:
            raise RuntimeError("Existing result has a different graph")
        if load(folder / "unified_input.json")["assets_sha256"] != sha(ROOT / "assets.json"):
            raise RuntimeError("Existing result was produced by different assets")
    return dict(dataset=name, budget=budget, status="complete_audited",
                initial_gain=initial["spec"]["F"], final_gain=root["F"],
                exchange_increment=root["Delta"],
                algorithm_cpu_seconds=root["algorithm_cpu_seconds"],
                algorithm_wall_seconds=root["algorithm_wall_seconds"],
                offline_audit_cpu_seconds=root["offline_audit_cpu_seconds"],
                historical=historical is not None, path=str(folder.resolve()))

# 汇总已落盘的状态，读取报告不会启动实验。
def summary_rows(budget, names):
    rows = []
    for name in names:
        row = existing_result(budget, name)
        if row is None:
            folder = family_path(budget, name)
            phase = "pending"
            if (folder / "failure.json").exists():
                phase = "failed_incomplete"
            elif (folder / "state.json").exists():
                phase = load(folder / "state.json").get("phase", "incomplete")
            row = dict(dataset=name, budget=budget, status=phase)
        rows.append(row)
    return rows

def format_report(budget, rows):
    lines = ["# Root single-path Final + root exchange; b=" + str(budget), "",
             "| Dataset | Initial gain | Final gain | CPU(s) | Status |",
             "|---|---:|---:|---:|---|"]
    for row in rows:
        cpu = row.get("algorithm_cpu_seconds")
        lines.append("| " + " | ".join(str(v) for v in (
            row["dataset"], row.get("initial_gain", "-"), row.get("final_gain", "-"),
            round(cpu, 3) if cpu is not None else "-", row["status"])) + " |")
    return "\n".join(lines) + "\n"

def write_report(budget):
    rows = summary_rows(budget, ORDER)
    atomic(ROOT / "reports" / "anchor_replacement" / ("b" + str(budget) + ".json"), rows)
    path = ROOT / "reports" / "anchor_replacement" / ("b" + str(budget) + ".md")
    temp = path.with_name(path.name + ".tmp." + str(os.getpid()))
    temp.write_text(format_report(budget, rows))
    os.replace(temp, path)

# 复用冻结的日志解析和独立核验工具；算法本体由 src/ 中的两个入口编译。
def load_runtime():
    global impl, progress_audit, save, verify
    sys.path.insert(0, str(PROJECT))
    impl = importlib.import_module("RunImplementationFirst8_20261008")
    sys.path.insert(0, str(PROJECT / "diagnostics/raw_retention_sparse_consumer_trajectory_20261011"))
    progress_audit = importlib.import_module("Entry")
    save, verify = impl.save, impl.verify

# 正式输出只有起点、终点；完整候选轨迹的核验只适用于分析构建。
def inspect_output(trace, aux, spec, diagnostics):
    if diagnostics:
        return impl.inspect_records(trace, aux, spec)
    assert len(trace) == 2 and not aux
    first, last = trace
    assert first['event'] == 'start' and last['event'] == 'complete'
    assert first['diagnostics'] == 0 and not first['cover'] and not first['u1']
    assert all(first[key] == spec[key] for key in ('A', 'F', 'budget', 'edges'))
    assert last['A'] == sorted(set(last['A'])) and len(last['A']) == spec['budget']
    assert all(type(e) is int and 0 <= e < spec['edges'] for e in last['A'])
    assert last['F'] >= first['F'] and last['total_gain_over_initial'] == last['F'] - first['F']
    assert last['evaluated_rounds'] == last['accepted_rounds'] + 1
    requests = [' '.join(map(str, [label, row['F'], len(row['A']), *row['A']]))
                for label, row in [('initial', first), ('terminal', last)]]
    return dict(status='endpoints_checked', F=last['F'], initial_F=first['F'],
                Delta=last['F']-first['F'], accepted=last['accepted_rounds'],
                rounds=last['evaluated_rounds'], new_dual_states=len(requests)), requests

# 一个数据集的完整流程：初始解 → 交换轨迹 → 独立重算 → 写入完成标记。
def run_family(budget, name, cpu):
 folder=family_path(budget,name)
 folder.parent.mkdir(parents=True,exist_ok=True);folder.mkdir()
 plan=dict(DATASETS[name],topology=impl.topology(cpu),order=['root'])
 p=dict(final=str(ROOT/'build/root_single_final'),audit=str(ROOT/'build/state_audit'),
        binaries={'root':str(EXCHANGE_BINARY)},
        frozen={str(ROOT/rel):h for rel,h in load(ROOT/'assets.json').items()})
 started=now()
 atomic(folder/'unified_input.json',dict(budget=budget,dataset=name,graph=plan['graph'],
        graph_sha256=plan['graph_sha256'],assets_sha256=sha(ROOT/'assets.json')))
 assert list(os.sched_getaffinity(0))==[plan['topology']['cpu']]
 assert os.getpriority(os.PRIO_PROCESS,0)==10
 save(folder/'run.json',dict(start=started.isoformat(),first_checkpoint=None,deadline=(started+timedelta(seconds=LIMIT)).isoformat(),external_wall_limit_seconds=LIMIT))
 def state(phase,**kw):atomic(folder/'state.json',dict(phase=phase,at=now().isoformat(),**kw));event(phase,dataset=name,**kw)
 try:
  # 图、源文件和旧项目只在阶段边界核验，不参与候选评分或交换决策。
  state('verify_inputs');verify(p['frozen']);preserve_original();verify({plan['graph']:plan['graph_sha256']})
  common=folder/'initialization';common.mkdir()
  report=common/'initialization.report'
  prior=None  # Anchor-only initialization changed; never reuse the old initializer.
  if prior is not None:
   state('initialization_reuse')
   assert prior['graph_sha256']==plan['graph_sha256']
   prior_folder=Path(prior['path'])
   verify_map({str(prior_folder/rel):digest for rel,digest in prior['files'].items()})
   old_initial=load(prior_folder/'initial.json')
   source=prior_folder/'initialization/initialization.report'
   assert sha(source)==old_initial['report_sha256']
   shutil.copyfile(source,report)
   spec=impl.report_spec(plan['graph'],report)
   assert spec==old_initial['spec'] and spec['budget']==budget
   fields={l.split()[0]:l.split()[1:] for l in report.read_text().splitlines() if l and not l.startswith('#')}
   assert fields['algorithm_version']==['final_algorithm_root_single_path_anchor_replacement']
   initial_cost=old_initial['cost']
   provenance=dict(reused=True,source_report=str(source),source_report_sha256=sha(source),
                   source_initial_json=str(prior_folder/'initial.json'),
                   cost_note='historical initialization CPU; not rerun in this experiment')
   save(common/'reuse.json',provenance)
  else:
   state('initialization_start')
   impl.execute(common,'initialization',initialization_command(budget,name,report))
   spec=impl.report_spec(plan['graph'],report);assert spec['budget']==budget
   fields={l.split()[0]:l.split()[1:] for l in report.read_text().splitlines() if l and not l.startswith('#')}
   assert fields['algorithm_version']==['final_algorithm_root_single_path_anchor_replacement']
   assert fields['diagnostics']==[str(int(DIAGNOSTICS))]
   if DIAGNOSTICS:
    assert fields['exact_gain_verified']==['1'] and fields['verification_exact_gain']==[str(spec['F'])]
    assert fields['root_single_models']==fields['root_single_paths']
    assert int(fields['root_single_paths'][0])==int(fields['path_components_completed'][0])+int(fields['ehminus_path_components_completed'][0])
   else: assert fields['exact_gain_verified']==['skipped']
   initial_cost=impl.cpu_cost(common/'initialization.time')
   provenance=dict(reused=False)
  report_hash=sha(report)
  save(folder/'initial.json',dict(spec=spec,cost=initial_cost,fields=fields,report=str(report),
       report_sha256=report_hash,provenance=provenance))
  write_report(budget);state('initialization_verified',gain=spec['F'],report_sha256=report_hash)
  results={}
  for arm in plan['order']:
   cell=folder/arm;cell.mkdir();assert sha(report)==report_hash
   save(cell/'input.json',dict(graph=plan['graph'],graph_sha256=plan['graph_sha256'],initial_report=str(report),initial_report_sha256=report_hash,initial_spec=spec,arm=arm))
   env=dict(RAW_REUSE_CANDIDATES='1',RAW_REUSE_TRIANGLES='1',ATR_CONSTRUCTION_MODE='2',ATR_SPARSE_DOMAIN='1',ATR_SPARSE_SCAN='1',
    ATR_SPARSE_KEYS='1',ATR_RETENTION_BOUNDS='3',ATR_DATASET=name,ATR_REUSE_PROGRESS=str(cell/'progress.jsonl'),
    ATR_SPARSE_CONSUMER_WORK=str(cell/'sparse_consumer_work.jsonl'),ATR_KEY_WORK=str(cell/'key_work.jsonl'),ATR_BUDGET_BOUND_WORK=str(cell/'bound_work.jsonl'))
   if not DIAGNOSTICS:
    for key in ('ATR_REUSE_PROGRESS','ATR_SPARSE_CONSUMER_WORK','ATR_KEY_WORK','ATR_BUDGET_BOUND_WORK'):
     env.pop(key)
   state('exchange_start',arm=arm)
   impl.execute(cell,'trajectory',[p['binaries'][arm],plan['graph'],report,'0','eager',cell/'trajectory.jsonl'],extra=env)
   trace,aux=impl.decode(cell);result,requests=inspect_output(trace,aux,spec,DIAGNOSTICS);save(cell/'structure.json',result)
   with (cell/'trajectory.requests').open('x') as out:out.write('\n'.join(requests)+'\n')
   # 独立核验每个记录状态；其耗时与算法耗时分开统计。
   state('independent_dual_audit_start',arm=arm,states=len(requests))
   impl.execute(cell,'trajectory.dual',[p['audit'],plan['graph'],cell/'trajectory.requests',cell/'trajectory.dual.jsonl'])
   assert impl.validate_dual(cell,'trajectory',requests)==result['new_dual_states']
   progress=progress_audit.check_progress(cell,None,False) if DIAGNOSTICS else dict(rounds=[])
   work=progress_audit.check_work(cell,1,1,True,progress) if DIAGNOSTICS else None
   raw=[x for x in aux if x['event']=='raw_build'];assert not DIAGNOSTICS or len(raw)==trace[-1]['evaluated_rounds'];save(cell/'candidate_rounds.json',raw)
   costs=dict(initialization=initial_cost,exchange=impl.cpu_cost(cell/'trajectory.time'),independent_audit=impl.cpu_cost(cell/'trajectory.dual.time'))
   rounds=progress['rounds']
   result.update(status='audited',arm=arm,initial_gain=spec['F'],initial_report_sha256=report_hash,costs=costs,
    raw_candidates_first_round=raw[0]['raw'] if raw else 0,raw_candidates_total=sum(x['raw'] for x in raw),
    groups_first_round=raw[0]['groups'] if raw else 0,groups_total=sum(x['groups'] for x in raw),
    orders_first_round=raw[0]['orders'] if raw else 0,orders_total=sum(x['orders'] for x in raw),
    logical_suffixes_total=sum(x['suffixes'] for x in raw),visited_suffixes_total=sum(x['visited'] for x in rounds),
    rebuilt_items_total=sum(x['rebuilt_items'] for x in rounds),
    algorithm_cpu_seconds=costs['initialization']['cpu_seconds']+costs['exchange']['cpu_seconds'],
    algorithm_wall_seconds=costs['initialization']['wall_seconds']+costs['exchange']['wall_seconds'],
    peak_rss_kib=max(costs[k]['peak_rss_kib'] for k in ('initialization','exchange')),offline_audit_cpu_seconds=costs['independent_audit']['cpu_seconds'],
    topology=plan['topology'],progress=progress if DIAGNOSTICS else None,sparse_work=work,diagnostics=DIAGNOSTICS,
    validation_scope='full_trajectory' if DIAGNOSTICS else 'initial_and_final_states')
   if not DIAGNOSTICS:
    for key in list(result):
     if key.startswith(('raw_candidates_', 'groups_', 'orders_')) or key in ('logical_suffixes_total', 'visited_suffixes_total', 'rebuilt_items_total'):
      result[key]=None
   assert sha(report)==report_hash
   save(cell/'result.json',result);save(cell/'complete.json',dict(status='complete_audited',finished=now().isoformat(),files=impl.files(cell)))
   results[arm]=result;write_report(budget);state('arm_complete',arm=arm,gain=result['F'])
  preserve_original();verify(p['frozen']);verify({plan['graph']:plan['graph_sha256']})
  result=dict(dataset=name,budget=budget,status='complete_audited',initial_gain=spec['F'],
    root_final_gain=results['root']['F'],root_exchange_increment=results['root']['Delta'],
    initial_report_sha256=report_hash,finished=now().isoformat(),original_preserved=True,
    family_wall_seconds=(now()-started).total_seconds())
  save(folder/'result.json',result);write_report(budget);state('family_complete',result_summary=result)
 except BaseException:
  save(folder/'failure.json',dict(at=now().isoformat(),traceback=traceback.format_exc()));write_report(budget);raise

# 依据两次 /proc/stat 差值选当前较空闲的允许核心；每个子进程仍只绑定一个核。
def select_cpu():
    allowed = sorted(os.sched_getaffinity(0))
    def sample():
        values = {}
        for line in Path("/proc/stat").read_text().splitlines():
            parts = line.split()
            if parts[0].startswith("cpu") and parts[0][3:].isdigit():
                v = list(map(int, parts[1:]))
                values[int(parts[0][3:])] = (sum(v[:8]), v[3] + v[4])
        return values
    first = sample()
    time.sleep(0.2)
    second = sample()
    return max(allowed, key=lambda cpu:
               (second[cpu][1] - first[cpu][1]) /
               max(1, second[cpu][0] - first[cpu][0]))

# 用一次性受限进程运行当前数据集；不设置定时任务或自动重启。
def launch_family(budget, name, cpu=None):
    folder = family_path(budget, name)
    if folder.exists():
        raise RuntimeError("Existing incomplete run will not be restarted: " + str(folder))
    cpu = select_cpu() if cpu is None else cpu
    unit = "final-root-fixed-ehminus-b{}-{}-{}".format(budget, name.replace("_", "-"), os.getpid())
    command = [
        "systemd-run", "--user", "--wait", "--pipe", "--collect", "--quiet",
        "--unit=" + unit, "--property=Type=exec", "--property=Restart=no",
        "--property=RuntimeMaxSec=" + str(LIMIT), "--property=CPUQuota=100%",
        "--property=MemoryMax=" + ("288G" if name == "livejournal" else "96G"), "--property=MemorySwapMax=0",
        "--property=TimeoutStopSec=5", "--property=KillMode=control-group",
        "--property=Nice=10", "--property=CPUAffinity=" + str(cpu),
        "--property=WorkingDirectory=" + str(ROOT),
        "--setenv=OMP_NUM_THREADS=1", "--setenv=OMP_DYNAMIC=FALSE",
        "--setenv=OPENBLAS_NUM_THREADS=1", "--setenv=MKL_NUM_THREADS=1",
        "--setenv=LC_ALL=C", "--setenv=PYTHONDONTWRITEBYTECODE=1",
        sys.executable, "-B", str(ROOT / "Run.py"), "--budget", str(budget),
        "--dataset", name, "--worker", "--cpu", str(cpu),
    ]
    event("launch", dataset=name, budget=budget, cpu=cpu, unit=unit)
    subprocess.run(command, check=True)

# C++ 入口使用 int 表示预算，因此在启动前检查正数和表示范围。
def positive_budget(value):
    try:
        result = int(value)
    except ValueError as error:
        raise argparse.ArgumentTypeError("budget must be an integer") from error
    if not 1 <= result <= 2147483647:
        raise argparse.ArgumentTypeError("budget must be in 1..2147483647")
    return result

def parse_args(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-b", "--budget", type=positive_budget,
                        help="anchor budget; any positive C++ int, e.g. 100 or 200")
    parser.add_argument("--dataset", nargs="+", default=["all"],
                        help="dataset name(s), paper (Hongbo Table 3), or all (default)")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--report", action="store_true", help="read existing results only")
    mode.add_argument("--dry-run", action="store_true", help="show parameterized commands; never execute")
    parser.add_argument("--list-datasets", action="store_true")
    parser.add_argument("--worker", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--cpu", type=int, help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    if args.list_datasets:
        if args.worker:
            parser.error("--worker cannot be combined with --list-datasets")
        return args, []
    if args.budget is None:
        parser.error("--budget is required")
    names = [ALIASES.get(n.lower(), n.lower()) for n in args.dataset]
    if names == ["paper"]:
        names = list(PAPER_ORDER)
    if names == ["all"]:
        names = list(ORDER)
    if any(n not in DATASETS for n in names):
        parser.error("unknown dataset; use --list-datasets")
    names = list(dict.fromkeys(names))
    if args.worker and (len(names) != 1 or args.cpu is None or args.report or args.dry_run):
        parser.error("--worker needs one dataset and --cpu")
    return args, names

# 先处理只读模式，再运行单个 worker 或按数据集顺序启动；已有完成结果直接复用。
def main(argv=None):
    args, names = parse_args(argv)
    if args.list_datasets:
        print("\n".join(ORDER))
        return
    verify_assets()
    if args.dry_run:
        print(json.dumps([
            dict(dataset=name, budget=args.budget,
                 action="reuse" if existing_result(args.budget, name) else "run",
                 commands=commands(args.budget, name), threads=1)
            for name in names], indent=2))
        return
    if args.report:
        print(format_report(args.budget, summary_rows(args.budget, names)), end="")
        return
    if args.worker:
        if list(os.sched_getaffinity(0)) != [args.cpu] or os.getpriority(os.PRIO_PROCESS, 0) != 10:
            raise RuntimeError("Worker must be started by the resource-limited launcher")
        previous = existing_result(args.budget, names[0])
        if previous is not None:
            event("reused", **previous)
            return
        load_runtime()
        run_family(args.budget, names[0], args.cpu)
        return
    with (ROOT / "locks/run.lock").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError as error:
            raise RuntimeError("Another unified run is active; use --report") from error
        for name in names:
            previous = existing_result(args.budget, name)
            if previous is not None:
                event("reused", **previous)
                continue
            launch_family(args.budget, name)
        write_report(args.budget)
        print(format_report(args.budget, summary_rows(args.budget, names)), end="")

if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, OSError, subprocess.CalledProcessError) as error:
        print("ERROR: " + str(error), file=sys.stderr)
        raise SystemExit(1)
