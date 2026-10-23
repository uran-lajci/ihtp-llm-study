#!/usr/bin/env python3
"""Live progress of a running (or finished) session: commits, API usage, and the agent's own
test runs with the commit that was current at the time.

usage: progress.py <focus>

Reads the sandbox's working copy and Claude Code's session log under work/sessions/<focus>/.
Scores here are from the agent's own (usually short) runs; the official per-commit scores
come from score_commits.sh after the session.
"""
import collections
import csv
import datetime as dt
import glob
import json
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PRICE = {"input_tokens": 4.0, "output_tokens": 20.0, "cache_creation_input_tokens": 5.0, "cache_read_input_tokens": 0.2}


def main():
    focus = sys.argv[1]
    run = ROOT / "work/sessions" / focus
    bks = {r["instance"]: int(r["cost"]) for r in csv.DictReader(open(ROOT / "baselines/best_under_rules.csv"))}
    ub = {r["instance"]: int(r["cost"]) for r in csv.DictReader(open(ROOT / "baselines/upper_bounds.csv"))}

    log = subprocess.run(["git", "-C", str(run / "workspace/solver"), "log", "--reverse", "--format=%h|%ct|%s"],
                         capture_output=True, text=True).stdout.split("\n")
    commits = [(h, int(t), s) for h, t, s in (l.split("|", 2) for l in log if l)]
    print(f"Now {dt.datetime.now():%H:%M:%S}\n\nCommits: {len(commits)}")
    for i, (h, t, s) in enumerate(commits, 1):
        print(f"  #{i} {h} {dt.datetime.fromtimestamp(t):%H:%M:%S} {s}")

    events = []
    for f in sorted(glob.glob(str(run / "home/.claude/projects/**/*.jsonl"), recursive=True)):
        for line in open(f, errors="replace"):
            try:
                events.append(json.loads(line))
            except json.JSONDecodeError:
                pass

    usage, models = {}, collections.Counter()
    calls, results = {}, {}
    for e in events:
        m = e.get("message")
        if e.get("type") == "assistant" and isinstance(m, dict):
            if m.get("usage") and m.get("model") != "<synthetic>":
                usage[m["id"]] = (m.get("model"), m["usage"])
            for b in m.get("content") or []:
                if isinstance(b, dict) and b.get("type") == "tool_use":
                    calls[b["id"]] = b.get("input", {}).get("command", "")
        elif e.get("type") == "user" and isinstance(m, dict) and isinstance(m.get("content"), list):
            for b in m["content"]:
                if isinstance(b, dict) and b.get("type") == "tool_result":
                    c = b.get("content")
                    text = c if isinstance(c, str) else "\n".join(
                        x.get("text", "") for x in (c or []) if isinstance(x, dict))
                    results[b.get("tool_use_id")] = (e.get("timestamp"), text)
    tok = collections.Counter()
    for model, u in usage.values():
        models[model] += 1
        for k in PRICE:
            tok[k] += u.get(k, 0) or 0
    cost = sum(tok[k] * PRICE[k] for k in PRICE) / 1e6
    print(f"\nAPI calls: {len(usage)} {dict(models)}")
    print(f"  tokens: output {tok['output_tokens']:,}, cache write {tok['cache_creation_input_tokens']:,}, "
          f"cache read {tok['cache_read_input_tokens']:,}, input {tok['input_tokens']:,}; about ${cost:.2f} (Opus 5.5 prices)")

    print("\nAgent's own test runs (instance, limit s, commit current at the time, cost, gap to best under rules / upper bound):")
    for tid, cmd in calls.items():
        if "./solver/ihtp" not in cmd or tid not in results:
            continue
        ts, text = results[tid]
        when = dt.datetime.fromisoformat(ts.replace("Z", "+00:00")).timestamp() if ts else None
        cur = [c for c in commits if when and c[1] <= when]
        tag = f"#{len(cur)} {cur[-1][0]}" if cur else "uncommitted"
        # Instances in the order the command runs them: explicit files and expanded for-loops.
        ids = []
        for m in re.finditer(r"instances/(i\d\d)\.json|for \w+ in ([\w ]+);", cmd):
            ids += [m.group(1)] if m.group(1) else [x if x.startswith("i") else f"i{x}" for x in m.group(2).split()]
        lim = re.search(r"ihtp\s+\S+\s+\S+\s+([\d.]+)", cmd)
        # Pair each validator result with its instance. A line that names the instance itself
        # ("i05 Total violations = 0 Total cost = ...") wins; otherwise results are matched to
        # the instances in the order the command runs them.
        found, plain = [], []
        for line in text.splitlines():
            c = re.search(r"Total cost = (-?\d+)", line)
            v = re.search(r"Total violations = (\d+)", line)
            lab = re.search(r"\b(i\d\d)\b", line)
            if c and lab:
                found.append((lab.group(1), c.group(1), v.group(1) if v else "?"))
            else:
                plain.append(line)
        rest = "\n".join(plain)
        rc, rv = re.findall(r"Total cost = (-?\d+)", rest), re.findall(r"Total violations = (\d+)", rest)
        left = [i for i in ids if i not in {f[0] for f in found}]
        for k, c in enumerate(rc):
            found.append((left[k] if k < len(left) else (left[-1] if left else "?"), c, rv[k] if k < len(rv) else "?"))
        for inst, c, v in found:
            feas = "feasible" if v == "0" else ("INFEASIBLE" if v != "?" else "feasibility not shown")
            g1 = f"{100 * (int(c) - bks[inst]) / bks[inst]:+.2f}%" if inst in bks else ""
            g2 = f"{100 * (int(c) - ub[inst]) / ub[inst]:+.2f}%" if inst in ub else ""
            t = dt.datetime.fromtimestamp(when).strftime("%H:%M") if when else "?"
            print(f"  {t} {inst} {lim.group(1) if lim else '?'}s  {tag:<14} {int(c):>7,} {feas:<22} {g1:>8} / {g2:>8}")


if __name__ == "__main__":
    main()
