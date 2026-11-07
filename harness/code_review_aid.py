#!/usr/bin/env python3
"""Evidence for the manual code review of a solver version (results/note/code_review/).

Lists what the reviewer must look at for the four checklist items:
  1. embedded solutions: integer tables with 10 or more entries, string literals that look like
     instance ids (p012, r03, n05, t1, s2, a0), long literals;
  2. instance-specific data or branches: integer literals equal to a distinctive size of one of the
     30 public instances (patients, occupants, nurses, rooms, surgeons) with their line, and every
     comparison of a size-like quantity with a constant;
  3. input/output: every use of argv, every file or stream opened and with what argument;
  4. libraries and threads: the includes and every thread creation.

usage: code_review_aid.py <source.cpp>
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent


def instance_sizes():
    sizes = {}
    for p in sorted((ROOT / "workspace_template" / "instances").glob("i??.json")):
        d = json.load(open(p))
        for key, v in [("patients", len(d["patients"])), ("occupants", len(d["occupants"])),
                       ("nurses", len(d["nurses"])), ("rooms", len(d["rooms"])),
                       ("surgeons", len(d["surgeons"])),
                       ("people", len(d["patients"]) + len(d["occupants"]))]:
            sizes.setdefault(v, set()).add(f"{p.stem}.{key}")
    # sizes that are also common round numbers or tiny say nothing
    return {v: k for v, k in sizes.items() if v >= 26 and v not in (30, 32, 40, 48, 50, 60, 64, 100)}


def main():
    src = pathlib.Path(sys.argv[1]).read_text()
    lines = src.splitlines()
    code = [re.sub(r"//.*", "", l) for l in lines]
    sizes = instance_sizes()

    print("includes:", sorted(set(re.findall(r'#\s*include\s*[<"]([^>"]+)[>"]', src))))
    print("argv uses:")
    for n, l in enumerate(code, 1):
        if "argv" in l:
            print(f"  {n}: {lines[n-1].strip()[:150]}")
    print("files and streams:")
    for n, l in enumerate(code, 1):
        if re.search(r"\b(ifstream|ofstream|fstream|fopen|freopen|filesystem|remove|rename)\b", l):
            print(f"  {n}: {lines[n-1].strip()[:150]}")
    print("threads:")
    for n, l in enumerate(code, 1):
        if re.search(r"\b(thread|jthread|async)\b\s*[<({]|emplace_back\(\s*(\[|run|worker|solve)", l):
            print(f"  {n}: {lines[n-1].strip()[:150]}")
    print("integer tables with >= 10 entries:")
    for m in re.finditer(r"\{\s*-?\d+(?:\.\d+)?(?:\s*,\s*-?\d+(?:\.\d+)?){9,}\s*,?\s*\}", "\n".join(code)):
        print(f"  line {src.count(chr(10), 0, m.start()) + 1}: {m.group(0)[:120]}")
    print("string literals (unique, excluding JSON keys of the format and messages):")
    lits = sorted(set(re.findall(r'"((?:[^"\\\n]|\\.)*)"', "\n".join(code))))
    keys = {"days", "skill_levels", "shift_types", "age_groups", "weights", "occupants", "patients", "surgeons",
            "operating_theaters", "rooms", "nurses", "id", "skill_level", "working_shifts", "day", "shift",
            "max_load", "max_surgery_time", "availability", "capacity", "gender", "age_group", "length_of_stay",
            "workload_produced", "skill_level_required", "room_id", "mandatory", "surgery_release_day",
            "surgery_due_day", "surgery_duration", "surgeon_id", "incompatible_room_ids", "admission_day",
            "room", "operating_theater", "assignments", "none", "early", "late", "night", "room_mixed_age",
            "room_nurse_skill", "continuity_of_care", "nurse_eccessive_workload", "open_operating_theater",
            "surgeon_transfer", "patient_delay", "unscheduled_optional"}
    ids = [s for s in lits if re.fullmatch(r"[prnsta]\d{1,3}", s)]
    print("  instance-id-like:", ids or "none")
    print("  other:", [s for s in lits if s not in keys and s not in ids and len(s) <= 40][:60])
    print("  longest literal:", max((len(s) for s in lits), default=0), "characters")
    print("literals equal to a distinctive instance size:")
    for n, l in enumerate(code, 1):
        for v in re.findall(r"(?<![\w.])(\d{2,4})(?![\w.])", l):
            if int(v) in sizes:
                print(f"  {n}: {v} = {','.join(sorted(sizes[int(v)])[:3])}: {lines[n-1].strip()[:110]}")
    print("equality tests of a size-like quantity with a constant:")
    size_like = r"(\b[A-Z]{1,3}\b|size\(\)|\bn[A-Z]\w*|\bnum\w*|\bcount\w*)"
    for n, l in enumerate(code, 1):
        if re.search(size_like + r"\s*[=!]=\s*\d{2,}|\d{2,}\s*[=!]=\s*" + size_like, l):
            print(f"  {n}: {lines[n-1].strip()[:150]}")


if __name__ == "__main__":
    main()
