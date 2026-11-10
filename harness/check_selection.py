#!/usr/bin/env python3
"""Check the candidate solvers against the selection rule (EXPERIMENTS.md, "Final solvers").

Run on the laptop after the `select` stage has finished on all six servers and their packed
results have been unpacked into results/main/<SERVER>/.

The rule is the one the agent was given in its prompt. A session's final solver is its last
commit that builds and produces a feasible solution in a 600-second run with seed 1
  - on its focus instance              (specialist sessions i01..i30),
  - on all 30 public instances         (generalist sessions g01..g10).
A candidate that fails is replaced by the commit before it, which is then tested the same way.

usage: check_selection.py            report only
       check_selection.py --apply    also write the outcome:
         all candidates pass   -> config/solvers_final.csv (the main stage needs this file)
         some candidates fail  -> config/solvers.csv with the failed ones replaced by the
                                  previous version; commit, push, `git pull` on the servers
                                  and run `harness/run_main.sh select` there again
"""
import csv
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
MAIN = ROOT / "results" / "main"


def read(path):
    with open(path, newline="") as f:
        return list(csv.DictReader(f))


def main():
    apply = "--apply" in sys.argv[1:]
    cands = read(ROOT / "config" / "solvers.csv")
    server_of = {r["instance"]: r["server"] for r in read(ROOT / "config" / "assignment.csv") if r["set"] == "public"}
    public = sorted(server_of)
    built = {}                                             # (server, solver) -> yes/no
    for server in sorted(set(server_of.values())):
        f = MAIN / server / "builds_select.csv"
        if f.exists():
            built.update({(server, r["solver"]): r["built"] for r in read(f)})

    passed, failed, waiting = [], [], []
    for c in cands:
        need = [c["session"]] if c["kind"] == "specialist" else public
        missing, bad = [], []
        for inst in need:
            server = server_of[inst]
            state = built.get((server, c["solver"]))
            rec = MAIN / server / "records" / c["solver"] / f"{inst}_s1.json"
            if state == "no":
                bad.append(f"does not build on {server}")
            elif state is None or not rec.exists():
                missing.append(f"{inst} ({server})")
            elif not json.loads(rec.read_text())["feasible"]:
                bad.append(f"infeasible on {inst}")
        if bad:
            failed.append((c, "; ".join(sorted(set(bad)))))
        elif missing:
            waiting.append((c, missing))
        else:
            passed.append(c)

    print(f"{len(cands)} candidates: {len(passed)} pass, {len(failed)} fail, {len(waiting)} without all their seed-1 runs")
    for c, why in failed:
        print(f"  FAIL  {c['solver']}: {why}")
    for c, missing in waiting:
        print(f"  WAIT  {c['solver']}: no record for {', '.join(missing[:6])}{' ...' if len(missing) > 6 else ''}")
    if waiting and not failed:
        print("Not complete: finish `harness/run_main.sh select` on the servers named above and unpack their results here.")
        sys.exit(2)

    if failed:
        versions = {}
        for r in read(ROOT / "config" / "solver_versions.csv"):
            versions.setdefault(r["session"], []).append(r)
        fail_of = {c["solver"]: why for c, why in failed}
        new = []
        for c in cands:
            if c["solver"] not in fail_of:
                new.append(c)
                continue
            vs = sorted(versions[c["session"]], key=lambda r: r["version"])
            k = [r["version"] for r in vs].index(c["version"])
            if k == 0:
                sys.exit(f"{c['session']}: the first version failed too, so the session has no solver. "
                         "Record this in EXPERIMENTS.md and remove the session from config/solvers.csv by hand.")
            prev = vs[k - 1]
            note = "; ".join(x for x in (c["passed_over"], f"{c['version']}: {fail_of[c['solver']]}") if x)
            new.append({"solver": f"{c['session']}-{prev['version']}", "session": c["session"], "kind": c["kind"],
                        "version": prev["version"], "commit": prev["commit"], "passed_over": note})
            print(f"  {c['session']}: {c['version']} -> {prev['version']}")
        if not apply:
            print("Run again with --apply to put the previous versions into config/solvers.csv.")
            sys.exit(1)
        with open(ROOT / "config" / "solvers.csv", "w", newline="") as f:
            w = csv.DictWriter(f, list(cands[0]), lineterminator="\n")
            w.writeheader()
            w.writerows(new)
        print("config/solvers.csv updated. Commit and push it, `git pull` on every server, and run "
              "`harness/run_main.sh select` there again (only the new candidates run). Then repeat this check.")
        sys.exit(1)

    last = {r["session"]: r["version"] for r in read(ROOT / "config" / "solver_versions.csv") if r["is_last"] == "yes"}
    print("All candidates pass the selection rule.")
    if not apply:
        print("Run again with --apply to write config/solvers_final.csv.")
        return
    with open(ROOT / "config" / "solvers_final.csv", "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["solver", "session", "kind", "version", "commit", "is_last_commit", "passed_over"])
        for c in cands:
            w.writerow([c["solver"], c["session"], c["kind"], c["version"], c["commit"],
                        "yes" if last[c["session"]] == c["version"] else "no", c["passed_over"]])
    print("config/solvers_final.csv written. Commit and push it, `git pull` on every server, "
          "then start `harness/run_main.sh main` there.")


if __name__ == "__main__":
    main()
