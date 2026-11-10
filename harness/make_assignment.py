#!/usr/bin/env python3
"""Assign the 60 instances to the six evaluation servers (EXPERIMENTS.md, "Servers").

Every instance runs on one server only, so that all solvers meet an instance on the same
machine. The public instances are sorted by their number of patients and dealt out six at a
time, in server order for the first six, in reverse order for the next six, and so on, so each
server gets 5 public instances of mixed sizes. The hidden instances are dealt the same way.

usage: make_assignment.py          writes config/assignment.csv (server, instance, set, patients)
The file is committed before the first run and not changed afterwards.
"""
import csv
import json
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
SERVERS = ["PARTINA", "DASTILA", "DIRISTA", "MANDETA", "LYDRA", "MIRGETA"]
SETS = [("public", ROOT / "workspace_template" / "instances", "i"), ("hidden", ROOT / "hidden", "m")]


def main():
    rows = []
    for name, folder, prefix in SETS:
        sizes = []
        for k in range(1, 31):
            inst = f"{prefix}{k:02d}"
            sizes.append((len(json.loads((folder / f"{inst}.json").read_text())["patients"]), inst))
        sizes.sort()
        for start in range(0, len(sizes), len(SERVERS)):
            group = sizes[start:start + len(SERVERS)]
            order = SERVERS if (start // len(SERVERS)) % 2 == 0 else SERVERS[::-1]
            rows += [(server, inst, name, patients) for server, (patients, inst) in zip(order, group)]
    rows.sort(key=lambda r: (SERVERS.index(r[0]), r[2] != "public", r[1]))
    with open(ROOT / "config" / "assignment.csv", "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["server", "instance", "set", "patients"])
        w.writerows(rows)
    for server in SERVERS:
        mine = [r for r in rows if r[0] == server]
        print(server, " ".join(r[1] for r in mine), "| patients:", sum(r[3] for r in mine))


if __name__ == "__main__":
    main()
