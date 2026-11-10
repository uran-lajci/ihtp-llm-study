#!/usr/bin/env python3
"""List the solvers of the main experiment (EXPERIMENTS.md, "Solvers").

The study has 40 development sessions: 30 specialist sessions (i01..i30) and 10 generalist
sessions (g01..g10). Each session's candidate solver is its last commit.

usage: make_solvers.py [--force]
  writes config/solver_versions.csv   every committed version of the 40 sessions
                                      (session, kind, version, commit, commit_time, is_last)
         config/solvers.csv           the 40 candidates
                                      (solver, session, kind, version, commit, passed_over)
A solver is named <session>-<version>, e.g. i01-v08 or g01-v16. Specialist versions come from
solver_versions/versions.csv, generalist versions from the first-parent history of
sessions/gNN/solver.bundle, oldest first. config/solvers.csv is not overwritten without
--force, because check_selection.py changes it when a candidate fails the selection rule.
"""
import csv
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent


def git(*args):
    return subprocess.run(["git", *args], capture_output=True, text=True, check=True).stdout


def main():
    force = "--force" in sys.argv[1:]
    versions = []                                        # (session, kind, version, commit, time)
    for r in csv.DictReader(open(ROOT / "solver_versions" / "versions.csv", newline="")):
        versions.append((r["instance"], "specialist", r["version"], r["commit"], r["commit_time"]))
    for k in range(1, 11):
        g = f"g{k:02d}"
        with tempfile.TemporaryDirectory() as tmp:
            git("clone", "-q", str(ROOT / "sessions" / g / "solver.bundle"), tmp)
            commits = git("-C", tmp, "rev-list", "--first-parent", "--reverse", "HEAD").split()
            for n, c in enumerate(commits, 1):
                t = git("-C", tmp, "log", "-1", "--format=%ad", "--date=format:%Y-%m-%d %H:%M:%S", c).strip()
                versions.append((g, "generalist", f"v{n:02d}", c, t))
    versions.sort(key=lambda v: (v[1] != "specialist", v[0], v[2]))
    last = {}
    for s, _, v, _, _ in versions:
        last[s] = max(v, last.get(s, ""))

    with open(ROOT / "config" / "solver_versions.csv", "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["session", "kind", "version", "commit", "commit_time", "is_last"])
        w.writerows([*v, "yes" if last[v[0]] == v[2] else "no"] for v in versions)
    print(f"config/solver_versions.csv: {len(versions)} versions of {len(last)} sessions")

    out = ROOT / "config" / "solvers.csv"
    if out.exists() and not force:
        print("config/solvers.csv exists and is kept (use --force to rewrite it)")
        return
    with open(out, "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["solver", "session", "kind", "version", "commit", "passed_over"])
        for s, kind, v, c, _ in versions:
            if last[s] == v:
                w.writerow([f"{s}-{v}", s, kind, v, c, ""])
    print(f"config/solvers.csv: {len(last)} candidates (the last commit of each session)")


if __name__ == "__main__":
    main()
