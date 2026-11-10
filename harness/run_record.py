#!/usr/bin/env python3
"""Write the record of one solver run (called by run_one.sh; see there for the fields)."""
import json
import os
import re
import sys


def main():
    (rec, vout, inst, sol, seed, limit, rc, t0, t1, pids, mem, cpus,
     b0, b1, use, l0, l1, spids, smem, tck, host) = sys.argv[1:]
    text = open(vout, errors="replace").read()
    viol = re.search(r"Total violations = (\d+)", text)
    cost = re.search(r"Total cost = (\d+)", text)
    wall = float(t1) - float(t0)
    # Peak tasks and memory: the kernel's peak counter where it exists, otherwise the 1 s samples.
    pids, mem, spids, smem = int(pids), int(mem), int(spids), int(smem)
    tasks, tasks_src = (pids, "pids.peak") if pids >= 0 else (spids, "sampled")
    memory, memory_src = (mem, "memory.peak") if mem >= 0 else (smem, "sampled")
    # CPU time on the run's own cores: all busy time minus the run's own. What is left was used
    # by other processes on these cores while the solver ran.
    busy_s = (float(b1) - float(b0)) / float(tck)
    run_cpu_s = int(use) / 1e6 if int(use) >= 0 else None
    out = {
        "instance": os.path.basename(inst).removesuffix(".json"),
        "seed": int(seed), "time_limit_s": int(limit), "cpus": cpus, "host": host.upper(),
        "exit_code": int(rc), "killed_at_hard_limit": int(rc) in (124, 137),
        "wall_s": round(wall, 2), "over_time_limit": wall > int(limit) + 0.5,
        # The scope also holds bash, timeout and two bwrap processes (4 tasks), measured with a
        # 4-thread dummy solver that peaked at 9 tasks.
        "peak_tasks": tasks, "peak_solver_tasks": tasks - 4 if tasks >= 0 else None,
        "peak_tasks_source": tasks_src,
        "peak_memory_bytes": memory, "peak_memory_source": memory_src,
        "run_cpu_s": round(run_cpu_s, 2) if run_cpu_s is not None else None,
        "foreign_cpu_s": round(busy_s - run_cpu_s, 2) if run_cpu_s is not None else None,
        "load1_start": float(l0), "load1_end": float(l1),
        "has_solution": os.path.exists(sol),
        "violations": int(viol.group(1)) if viol else None,
        "cost": int(cost.group(1)) if cost else None,
    }
    out["feasible"] = out["has_solution"] and out["violations"] == 0 and out["cost"] is not None
    with open(rec, "w") as f:
        json.dump(out, f, indent=2)
    print(json.dumps(out))


if __name__ == "__main__":
    main()
