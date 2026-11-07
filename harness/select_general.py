#!/usr/bin/env python3
"""Choose the final generalist of each G session from its seed-1 runs (E5, see EXPERIMENTS.md).

The final generalist is the last commit that builds and is feasible on all 30 public instances
in its seed-1 run. For each session the versions are tried from the last one back: a version
that does not build is passed over; a version with a missing seed-1 run is the session's
current candidate, and its missing runs are listed for the next round; a version infeasible on
any instance is rejected and the one before it is tried.

usage: select_general.py <builds.csv> <out dir> <binary dir> <instance ids...>
  writes <out>/round.csv      the seed-1 runs still needed (solver,binary,instance); empty if none
  and, once no run is needed:
         <out>/finals.csv     session, version, commit, is_last_commit, versions_back, reason
         <out>/pairs.csv      the final generalists x the instances (solver,binary,instance)
  prints the number of runs still needed.
Records are read from <out>/records/gNN-vKK/<instance>_s1.json (written by evaluate.py).
"""
import csv
import json
import pathlib
import sys


def main():
    builds, out, bindir, insts = sys.argv[1], pathlib.Path(sys.argv[2]), sys.argv[3], sys.argv[4:]
    assert insts, "no instances given"
    by_session = {}
    for r in csv.DictReader(open(builds, newline="")):
        by_session.setdefault(r["session"], []).append(r)

    pending, finals = [], []
    for g, versions in sorted(by_session.items()):
        versions.sort(key=lambda r: r["version"])
        rejected, chosen, waiting = [], None, False
        for back, r in enumerate(reversed(versions)):
            v, name = r["version"], f'{g}-{r["version"]}'
            if r["built"] != "yes":
                rejected.append(f"{v} does not build")
                continue
            recs = {i: out / "records" / name / f"{i}_s1.json" for i in insts}
            missing = [i for i, p in recs.items() if not p.exists()]
            if missing:
                pending += [(name, f"{bindir}/{g}/{v}/ihtp", i) for i in missing]
                waiting = True
                break
            infeasible = [i for i, p in recs.items() if not json.loads(p.read_text())["feasible"]]
            if infeasible:
                rejected.append(f"{v} infeasible in seed 1 on {' '.join(infeasible)}")
                continue
            chosen = (r, back)
            break
        if waiting:
            continue
        if chosen:
            r, back = chosen
            reason = "builds; feasible on all instances in seed 1" + ("; passed over: " + "; ".join(rejected) if rejected else "")
            finals.append([g, r["version"], r["commit"], r["is_last_commit"], back, reason])
        else:
            finals.append([g, "", "", "no", "", "no version qualifies: " + "; ".join(rejected)])

    with open(out / "round.csv", "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["solver", "binary", "instance"])
        w.writerows(pending)
    if not pending:
        with open(out / "finals.csv", "w", newline="") as f:
            w = csv.writer(f, lineterminator="\n")
            w.writerow(["session", "version", "commit", "is_last_commit", "versions_back", "reason"])
            w.writerows(finals)
        with open(out / "pairs.csv", "w", newline="") as f:
            w = csv.writer(f, lineterminator="\n")
            w.writerow(["solver", "binary", "instance"])
            for g, v, *_ in finals:
                if v:
                    w.writerows([f"{g}-{v}", f"{bindir}/{g}/{v}/ihtp", i] for i in insts)
    print(len(pending))


if __name__ == "__main__":
    main()
