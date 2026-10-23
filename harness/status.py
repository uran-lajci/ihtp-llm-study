#!/usr/bin/env python3
"""Overview of all development sessions: finished sessions with the agent's final 600 s result,
and the live state of a running session.

usage: status.py

The final result is the cost the agent reports in its closing message (its own run), matched to
the instance's reference scores; the independent 600 s runs come later (Experiment 1).
"""
import csv
import json
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent


def final_cost(text, ref):
    nums = [int(x.replace(",", "")) for x in re.findall(r"\b\d{1,3}(?:,\d{3})+\b|\b\d{3,6}\b", text)]
    near = [n for n in nums if 0.8 * ref < n < 1.25 * ref]
    return near[0] if near else None


def main():
    rules = {r["instance"]: int(r["cost"]) for r in csv.DictReader(open(ROOT / "baselines/best_under_rules.csv"))}
    ub = {r["instance"]: int(r["cost"]) for r in csv.DictReader(open(ROOT / "baselines/upper_bounds.csv"))}
    done = sorted(p.parent.name for p in (ROOT / "sessions").glob("i*/session.json"))
    print(f"{len(done)} of 30 sessions finished\n")
    print(f"{'inst':5} {'min':>4} {'commits':>7} {'calls':>5} {'cost':>6}  {'final':>7}  {'rules':>7} {'gap':>7}  {'UB':>7} {'gap':>7}  flags")
    total = 0.0
    for s in done:
        d = json.load(open(ROOT / "sessions" / s / "session.json"))
        res = ""
        for line in open(ROOT / "sessions" / s / "transcript.jsonl"):
            e = json.loads(line)
            if e.get("type") == "result":
                res = e.get("result") or ""
        fin = final_cost(res, rules[s])
        cost = d["cost_usd_reported"] or d["cost_usd_estimated"]
        total += cost
        g = lambda r: f"{100 * (fin - r) / r:+.2f}%" if fin else "?"
        flags = [f for f, on in [("refusal", d["refusal_fallbacks"]), ("suspicious", d["suspicious_commands"]),
                                 ("time-limit", d["stopped_by_time_limit"]), ("other-model", d["ran_on_other_models"])] if on]
        print(f"{s:5} {d['wall_clock_s'] / 60:4.0f} {d['solver_commits']:7} {d['api_responses']:5} {cost:6.2f}  "
              f"{fin if fin else '?':>7}  {rules[s]:7} {g(rules[s]):>7}  {ub[s]:7} {g(ub[s]):>7}  {' '.join(flags) or '-'}")
    print(f"\nTotal API cost of finished sessions: ${total:.2f}")

    running = [p.name for p in (ROOT / "work/sessions").iterdir()
               if p.is_dir() and not (ROOT / "sessions" / p.name / "session.json").exists()
               and (ROOT / "sessions" / p.name / "transcript.jsonl").exists()]
    for s in running:
        print(f"\nRunning: {s}")
        out = subprocess.run([sys.executable, str(ROOT / "harness/progress.py"), s], capture_output=True, text=True).stdout
        keep = out[out.find("Commits"):]
        print("\n".join(l for l in keep.splitlines() if l.strip() and "INFEASIBLE" not in l and "not shown" not in l))


if __name__ == "__main__":
    main()
