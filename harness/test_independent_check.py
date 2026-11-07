#!/usr/bin/env python3
"""Tests of harness/independent_check.py against the official validator.

1. The infeasible runs of E3: both must report violations.
2. Corrupted copies of one feasible solution (i22, the selected run of the note), one corruption per
   hard constraint that can be broken by editing the file: both must report violations, or the
   validator must reject the file.
The validator is the fresh build of note_ub.py (work/note/validator).

usage: test_independent_check.py
"""
import collections
import copy
import csv
import json
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "harness"))
import independent_check  # noqa: E402

VALIDATOR = ROOT / "work" / "note" / "validator"
INSTANCES = ROOT / "workspace_template" / "instances"


def both(inst_path, sol):
    """(validator violations or 'rejected', violations found here)."""
    with tempfile.NamedTemporaryFile("w", suffix=".json") as f:
        json.dump(sol, f)
        f.flush()
        p = subprocess.run([str(VALIDATOR), str(inst_path), f.name], capture_output=True, text=True)
    v = "rejected" if p.returncode != 0 else independent_check.parse_validator(p.stdout)[0]
    hard, _, _, errors = independent_check.evaluate(json.load(open(inst_path)), sol)
    return v, sum(hard.values()) + len(errors)


def corruptions(inst, sol):
    patients = {p["id"]: p for p in inst["patients"]}
    admitted = [p for p in sol["patients"] if p["admission_day"] != "none"]

    def uncovered(s):
        a = next(a for n in s["nurses"] for a in n["assignments"] if a["rooms"])
        a["rooms"] = []

    def off_roster(s):
        n = inst["nurses"][0]
        work = {(w["day"], w["shift"]) for w in n["working_shifts"]}
        d, sh = next((d, sh) for d in range(inst["days"]) for sh in inst["shift_types"] if (d, sh) not in work)
        s["nurses"][0]["assignments"].append({"day": d, "shift": sh, "rooms": [inst["rooms"][0]["id"]]})

    def early(s):
        p = next(p for p in s["patients"] if p["admission_day"] != "none"
                 and patients[p["id"]]["surgery_release_day"] > 0)
        p["admission_day"] = patients[p["id"]]["surgery_release_day"] - 1

    def one_theater(s):
        day = collections.Counter(p["admission_day"] for p in admitted).most_common(1)[0][0]
        for p in s["patients"]:
            if p["admission_day"] == day:
                p["operating_theater"] = inst["operating_theaters"][0]["id"]

    def one_room(s):
        for p in s["patients"]:
            if p["admission_day"] != "none":
                p["room"] = inst["rooms"][0]["id"]

    def drop_mandatory(s):
        p = next(p for p in s["patients"] if patients[p["id"]]["mandatory"])
        p["admission_day"] = "none"

    def duplicate(s):
        s["patients"].append(dict(s["patients"][0]))

    return [("room without a nurse", uncovered), ("nurse outside the roster", off_roster),
            ("admission before release", early), ("all surgeries of a day in one theater", one_theater),
            ("all patients in one room", one_room), ("mandatory patient not admitted", drop_mandatory),
            ("patient listed twice", duplicate)]


def main():
    fails = 0
    print("infeasible E3 runs (validator violations / found here):")
    for r in csv.DictReader(open(ROOT / "results/e3/scores.csv")):
        if r["feasible"] == "True" or not r["solution"]:
            continue
        v, h = both(INSTANCES / f"{r['instance']}.json", json.load(open(ROOT / "results/e3" / r["solution"])))
        ok = v != 0 and h > 0
        fails += not ok
        print(f"  {r['solver']} seed {r['seed']}: {v} / {h} {'ok' if ok else 'FAIL'}")
    inst_path = INSTANCES / "i22.json"
    inst = json.load(open(inst_path))
    base = json.load(open(ROOT / "results/note/selected/i22.json"))
    print("corrupted copies of the selected i22 solution (validator / found here):")
    print(f"  unchanged: {both(inst_path, base)}")
    for name, corrupt in corruptions(inst, base):
        sol = copy.deepcopy(base)
        corrupt(sol)
        v, h = both(inst_path, sol)
        ok = v != 0 and h > 0
        fails += not ok
        print(f"  {name}: {v} / {h} {'ok' if ok else 'FAIL'}")
    print("all tests passed" if not fails else f"{fails} FAILED")
    sys.exit(1 if fails else 0)


if __name__ == "__main__":
    main()
