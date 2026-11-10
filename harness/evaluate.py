#!/usr/bin/env python3
"""Run a set of solvers on a set of instances and seeds, one run per evaluation slot.

Each slot is a fixed cpuset (EVAL_SLOTS); runs never share CPUs. The run order is seed-major,
so partial results cover all solvers and instances evenly; with --shuffle N the runs of each
seed are put in a random order that depends only on N and the seed. Resumable: a run whose
record already exists is skipped. Appends one row per run to the scores CSV. Exits with
status 1 if any run is left without a record.

usage: evaluate.py --solvers name=/path/to/bin[::arg template] ... --instances DIR --ids m01 m02 ...
                   --seeds 1 2 ... --slots "0,2,4,6;1,3,5,7" --out DIR --scores FILE
       evaluate.py --pairs pairs.csv --instances DIR --seeds ... --slots ... --out DIR --scores FILE
With --pairs, only the listed (solver, instance) pairs run; the CSV has columns solver,binary,instance.
"""
import argparse
import concurrent.futures as cf
import csv
import json
import os
import pathlib
import queue
import random
import shlex
import subprocess
import sys
import threading
import time

HARNESS = pathlib.Path(__file__).resolve().parent
FIELDS = ["solver", "instance", "seed", "feasible", "violations", "cost", "wall_s", "over_time_limit",
          "killed_at_hard_limit", "exit_code", "peak_solver_tasks", "peak_memory_bytes", "cpus", "solution",
          "host", "foreign_cpu_s", "load1_start", "load1_end"]


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--solvers", nargs="+")
    p.add_argument("--pairs")
    p.add_argument("--instances", required=True)
    p.add_argument("--ids", nargs="+")
    p.add_argument("--seeds", nargs="+", type=int, required=True)
    p.add_argument("--slots", required=True)
    p.add_argument("--limit", type=int, required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--scores", required=True)
    p.add_argument("--shuffle", type=int, help="shuffle the runs within each seed with this random seed")
    a = p.parse_args()

    solvers = {}
    if a.pairs:
        pairs = []
        with open(a.pairs, newline="") as f:
            for r in csv.DictReader(f):
                solvers[r["solver"]] = (r["binary"], [])
                pairs.append((r["solver"], r["instance"]))
        jobs = []
        for seed in a.seeds:
            block = [(s, i, seed) for s, i in pairs]
            if a.shuffle is not None:
                random.Random(f"{a.shuffle}-{seed}").shuffle(block)
            jobs += block
    else:
        if not (a.solvers and a.ids):
            p.error("either --pairs or both --solvers and --ids are required")
        for spec in a.solvers:
            name, rest = spec.split("=", 1)
            binpath, _, tmpl = rest.partition("::")
            solvers[name] = (binpath, shlex.split(tmpl) if tmpl else [])
        jobs = [(s, i, seed) for seed in a.seeds for i in a.ids for s in solvers]
    out = pathlib.Path(a.out)
    todo = [j for j in jobs if not (out / "records" / j[0] / f"{j[1]}_s{j[2]}.json").exists()]
    slots = queue.Queue()
    for cs in a.slots.split(";"):
        slots.put(cs.strip())
    nslots = slots.qsize()
    print(f"{len(jobs)} runs, {len(jobs) - len(todo)} done, {len(todo)} to go on {nslots} slot(s); "
          f"about {len(todo) * (a.limit + 10) / nslots / 3600:.1f} h", flush=True)

    lock = threading.Lock()
    scores = pathlib.Path(a.scores)
    scores.parent.mkdir(parents=True, exist_ok=True)
    if not scores.exists():
        with open(scores, "w", newline="") as f:
            csv.writer(f).writerow(FIELDS)

    def run(job):
        name, inst, seed = job
        binpath, tmpl = solvers[name]
        cpus = slots.get()
        try:
            rec = out / "records" / name / f"{inst}_s{seed}.json"
            sol = out / "solutions" / name / f"{inst}_s{seed}.json"
            tmp = rec.with_suffix(".partial.json")
            cmd = [str(HARNESS / "run_one.sh"), "--cpus", cpus, "--instance", os.path.join(a.instances, f"{inst}.json"),
                   "--out", str(sol), "--seed", str(seed), "--limit", str(a.limit), "--record", str(tmp),
                   "--", binpath, *tmpl]
            subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
            r = json.loads(tmp.read_text())
            for ext in (".validator.txt", ".stdout.log", ".stderr.log"):
                src = tmp.with_name(tmp.name.removesuffix(".json") + ext)
                if src.exists():
                    src.rename(rec.with_name(rec.name.removesuffix(".json") + ext))
            tmp.rename(rec)
            row = {**r, "solver": name, "solution": str(sol.relative_to(out)) if sol.exists() else ""}
            with lock:
                with open(scores, "a", newline="") as f:
                    csv.DictWriter(f, FIELDS, extrasaction="ignore").writerow(row)
                print(f"{time.strftime('%F %T')} {name} {inst} s{seed}: "
                      f"{'feasible' if r['feasible'] else 'INFEASIBLE'} cost={r['cost']} wall={r['wall_s']}s", flush=True)
        finally:
            slots.put(cpus)

    with cf.ThreadPoolExecutor(nslots) as ex:
        for f in cf.as_completed([ex.submit(run, j) for j in todo]):
            if f.exception():
                print(f"run failed: {f.exception()}", file=sys.stderr, flush=True)
    left = [j for j in jobs if not (out / "records" / j[0] / f"{j[1]}_s{j[2]}.json").exists()]
    print(f"{len(jobs) - len(left)} of {len(jobs)} runs recorded" + (f"; {len(left)} missing, rerun the same command" if left else ""), flush=True)
    sys.exit(1 if left else 0)


if __name__ == "__main__":
    main()
