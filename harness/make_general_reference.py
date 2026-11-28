#!/usr/bin/env python3
"""Reference files for the generalisation sessions (G), from the final solvers and E3/E4.

Record of how general_reference/ was built. Its inputs, the runs on the earlier server (results/e3/ and
results/e4/), were taken out of the repository on 28 November 2026 and are in the git history up to commit
f35f6bef9, so this script cannot be run again from a fresh clone. general_reference/ itself is kept.

run_session.sh --general copies general_reference/ into the session workspace as reference/:
  solvers/iNN.cpp   the final solver of specialist session iNN (solvers/iNN.cpp, the version run in E4)
  scores.csv        one row per run of every reference solver on every public instance, seeds 1-10,
                    600 s, 4 threads. The 870 off-diagonal pairs come from E4; a solver on its own
                    instance comes from the final version's E3 runs (the E4 diagonal). Columns:
                      solver, instance, seed: reference solver iNN, public instance, seed
                      feasible: True/False as reported by the official validator
                      cost: total cost of a feasible run; empty for an infeasible run

usage: make_general_reference.py   (rewrites general_reference/)
"""
import csv
import pathlib
import shutil

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "general_reference"
SEEDS = range(1, 11)


def main():
    finals = {r["instance"]: r["version"] for r in csv.DictReader(open(ROOT / "results/e4/finals.csv"))}
    versions = {(r["instance"], r["version"]): r for r in csv.DictReader(open(ROOT / "solver_versions/versions.csv"))}
    instances = sorted(finals)

    runs = {}
    for r in csv.DictReader(open(ROOT / "results/e4/scores.csv")):
        runs[r["solver"], r["instance"], int(r["seed"])] = r
    for r in csv.DictReader(open(ROOT / "results/e3/scores.csv")):
        inst, version = r["solver"].split("-")
        if finals[inst] == version:
            runs[inst, r["instance"], int(r["seed"])] = r
    missing = [(s, i, k) for s in instances for i in instances for k in SEEDS if (s, i, k) not in runs]
    assert not missing, f"{len(missing)} runs missing, e.g. {missing[:3]}"

    def feasible(r):
        return r["feasible"] == "True" and r["violations"] == "0"

    if OUT.exists():
        shutil.rmtree(OUT)
    (OUT / "solvers").mkdir(parents=True)
    for i in instances:
        src = ROOT / "solvers" / f"{i}.cpp"
        assert src.read_bytes() == (ROOT / "solver_versions" / versions[i, finals[i]]["file"]).read_bytes(), \
            f"solvers/{i}.cpp is not the final version {finals[i]}"
        shutil.copyfile(src, OUT / "solvers" / f"{i}.cpp")

    with open(OUT / "scores.csv", "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["solver", "instance", "seed", "feasible", "cost"])
        for s in instances:
            for i in instances:
                for k in SEEDS:
                    r = runs[s, i, k]
                    ok = feasible(r)
                    w.writerow([s, i, k, ok, r["cost"] if ok else ""])

    n = len(instances) ** 2 * len(SEEDS)
    infeasible = sum(not feasible(r) for r in runs.values())
    print(f"general_reference/: {len(instances)} solvers, scores.csv with {n} runs ({infeasible} infeasible)")


if __name__ == "__main__":
    main()
