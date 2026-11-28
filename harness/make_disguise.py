#!/usr/bin/env python3
"""Build the workspace of the disguised-problem sessions (EXPERIMENTS.md, "Probe: the problem in disguise").

The problem is the one of the study, with every name changed so that nothing in the workspace points to
healthcare, to the IHTP or to the competition: patients become jobs, rooms bays, nurses workers, surgeons
inspectors and operating theatres rigs. The rules, the numbers and the costs are unchanged.

  harness/make_disguise.py            writes workspace_disguised/ from workspace_template/ (which is only read)
  harness/make_disguise.py --check    also checks, on stored solutions of public instances, that the disguised
                                      validator reports the same violations and costs as the official one

workspace_disguised/ holds instances/a01.json ... a30.json, validator/validator.cc, include/json.hpp,
problem/description.pdf (built from prompts/disguise_description.tex) and an empty solver/.
"""
import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "workspace_template"
DST = ROOT / "workspace_disguised"

# --- names -----------------------------------------------------------------------------------------------------
# Keys of an instance file (and of a solution file), old name -> new name.
KEYS = {
    "days": "days", "skill_levels": "levels", "shift_types": "shift_types", "age_groups": "grades", "weights": "weights",
    "room_mixed_age": "bay_mixed_grade", "room_nurse_skill": "bay_worker_level", "continuity_of_care": "worker_continuity",
    "nurse_eccessive_workload": "worker_excess_effort", "open_operating_theater": "open_rig",
    "surgeon_transfer": "inspector_transfer", "patient_delay": "job_delay", "unscheduled_optional": "unscheduled_optional",
    "occupants": "holdovers", "patients": "jobs", "surgeons": "inspectors", "operating_theaters": "rigs",
    "rooms": "bays", "nurses": "workers",
    "id": "id", "gender": "kind", "age_group": "grade", "length_of_stay": "days_in_bay",
    "workload_produced": "effort_required", "skill_level_required": "level_required", "room_id": "bay_id",
    "mandatory": "mandatory", "surgery_release_day": "release_day", "surgery_due_day": "due_day",
    "surgery_duration": "inspection_duration", "surgeon_id": "inspector_id", "incompatible_room_ids": "incompatible_bay_ids",
    "max_surgery_time": "max_inspection_time", "availability": "availability", "capacity": "capacity",
    "skill_level": "level", "working_shifts": "working_shifts", "day": "day", "shift": "shift", "max_load": "max_load",
    # solution files
    "admission_day": "start_day", "room": "bay", "operating_theater": "rig", "assignments": "assignments",
}
# First letter of an identifier, old -> new (p00 -> j00 and so on).
ID_PREFIX = {"p": "j", "a": "h", "s": "q", "t": "g", "r": "b", "n": "w"}
SHIFTS = {"early": "morning", "late": "evening", "night": "night"}
GRADES = ["small", "medium", "large", "xlarge", "xxlarge"]          # by position in the instance's list
INSTANCE = lambda name: "a" + name[1:]                                # i01 -> a01

# Replacements in the source of the validator, applied in this order. Specific names come before general ones.
SOURCE = [
    (r"nurse_eccessive_workload", "worker_excess_effort"),
    (r"continuity_of_care", "worker_continuity"), (r"ContinuityOfCare", "WorkerContinuity"),
    (r"room_mixed_age", "bay_mixed_grade"), (r"room_nurse_skill", "bay_worker_level"),
    (r"open_operating_theater", "open_rig"),
    (r"surgery_release_day", "release_day"), (r"surgery_due_day", "due_day"), (r"surgery_duration", "inspection_duration"),
    (r"max_surgery_time", "max_inspection_time"),
    (r"SurgeryReleaseDay", "ReleaseDay"), (r"SurgeryDueDay", "DueDay"), (r"SurgeryDuration", "InspectionDuration"),
    (r"MaxSurgeryTime", "MaxInspectionTime"),
    (r"\boperating_room\b", "assigned_rig"),
    (r"operating_theaters", "rigs"), (r"operating_theater", "rig"), (r"OperatingTheaters", "Rigs"), (r"OperatingTheater", "Rig"),
    (r"operatingtheater", "rig"), (r"Operating theaters", "Rig"), (r"Operating theater", "Rig"),
    (r"operating theaters", "rigs"), (r"operating theater", "rig"),
    (r"theaters", "rigs"), (r"theater", "rig"), (r"Theater", "Rig"),
    (r"\bj_ot\b", "j_rig"), (r"\bot_id\b", "rig_id"), (r"\bot_name\b", "rig_name"), (r"\bot\b", "rg"),
    (r"operates in", "works on"),
    (r"surgeons", "inspectors"), (r"Surgeons", "Inspectors"), (r"surgeon", "inspector"), (r"Surgeon", "Inspector"),
    (r"surgery", "inspection"), (r"Surgery", "Inspection"),
    (r"patients", "jobs"), (r"Patients", "Jobs"), (r"patient", "job"), (r"Patient", "Job"),
    (r"occupants", "holdovers"), (r"Occupants", "Holdovers"), (r"occupant", "holdover"), (r"Occupant", "Holdover"),
    (r"nurses", "workers"), (r"Nurses", "Workers"), (r"nurse", "worker"), (r"Nurse", "Worker"),
    (r"rooms", "bays"), (r"Rooms", "Bays"), (r"room", "bay"), (r"Room", "Bay"),
    (r"Gender", "Kind"), (r"gender", "kind"),
    (r"age_group", "grade"), (r"AgeGroup", "Grade"), (r"AgeMix", "GradeMix"), (r"age-mixed", "grade-mixed"), (r"\bage\b", "grade"),
    (r"admission_day", "start_day"), (r"AdmissionDay", "StartDay"), (r"admission", "start"), (r"admitted", "started"),
    (r"length_of_stay", "days_in_bay"), (r"LengthOfStay", "DaysInBay"),
    (r"skill_level", "level"), (r"SkillLevel", "Level"), (r"skill", "level"), (r"Skill", "Level"),
    (r"workload_produced", "effort_required"), (r"WorkloadProduced", "EffortRequired"), (r"workload", "effort"), (r"Workload", "Effort"),
    (r"Elective", "Optional"),
    (r"IHTP_", "SP_"),
]
HEADER = """// Solution validator for the scheduling problem described in problem/description.pdf
// Compile with: g++ -O2 -std=c++20 -Iinclude validator/validator.cc -o validator_bin
// Run with:     ./validator_bin <instance_file> <solution_file> [verbose]
"""
# Words that must not be left anywhere in the disguised workspace.
FORBIDDEN = re.compile(r"patient|nurse|surg|theat|room|gender|occupant|admi[st]|hospital|clinic|health|medic|"
                       r"\bcare\b|ihtp|ihtc|\bward\b|\bage\b|age_group|elective|infant|elderly|adult", re.I)


def rename_id(value):
    return ID_PREFIX[value[0]] + value[1:]


def disguise_instance(data):
    grades = {name: GRADES[k] for k, name in enumerate(data["age_groups"])}

    def walk(node, key=None):
        if isinstance(node, dict):
            return {KEYS[k]: walk(v, k) for k, v in node.items()}
        if isinstance(node, list):
            return [walk(v, key) for v in node]
        if key in ("id", "room_id", "surgeon_id", "incompatible_room_ids"):
            return rename_id(node)
        if key == "age_groups" or key == "age_group":
            return grades[node]
        if key == "shift_types" or key == "shift":
            return SHIFTS[node]
        return node
    return walk(data)


def disguise_solution(data):
    """A solution of the original problem in the names of the disguised one (used by the check only)."""
    jobs = []
    for p in data["patients"]:
        row = {"id": rename_id(p["id"]), "start_day": p["admission_day"]}
        if p["admission_day"] != "none":
            row["bay"], row["rig"] = rename_id(p["room"]), rename_id(p["operating_theater"])
        jobs.append(row)
    workers = [{"id": rename_id(n["id"]),
                "assignments": [{"day": a["day"], "shift": SHIFTS[a["shift"]], "bays": [rename_id(r) for r in a["rooms"]]}
                                for a in n["assignments"]]} for n in data["nurses"]]
    return {"jobs": jobs, "workers": workers}


def disguise_source(text):
    lines = text.splitlines()
    body = "\n".join(lines[next(k for k, l in enumerate(lines) if not l.startswith("//")):])      # drop the header comment
    for pattern, new in SOURCE:
        body = re.sub(pattern, new, body)
    return HEADER + "\n" + body + "\n"


def build_description(out_pdf):
    tex = ROOT / "prompts" / "disguise_description.tex"
    with tempfile.TemporaryDirectory() as tmp:
        for _ in range(2):
            subprocess.run(["pdflatex", "-interaction=nonstopmode", "-halt-on-error", "-output-directory", tmp, str(tex)],
                           check=True, stdout=subprocess.DEVNULL)
        shutil.copy(pathlib.Path(tmp) / "disguise_description.pdf", out_pdf)


def build():
    if DST.exists():
        shutil.rmtree(DST)
    for sub in ("instances", "validator", "include", "problem", "solver"):
        (DST / sub).mkdir(parents=True)
    (DST / "solver" / ".gitkeep").write_text("")
    shutil.copy(SRC / "include" / "json.hpp", DST / "include" / "json.hpp")
    names = sorted(p.stem for p in (SRC / "instances").glob("i*.json"))
    for name in names:
        data = disguise_instance(json.loads((SRC / "instances" / f"{name}.json").read_text()))
        (DST / "instances" / f"{INSTANCE(name)}.json").write_text(json.dumps(data, indent=2) + "\n")
    (DST / "validator" / "validator.cc").write_text(disguise_source((SRC / "validator" / "IHTP_Validator.cc").read_text()))
    build_description(DST / "problem" / "description.pdf")
    # nothing of the old names may be left
    left = []
    for f in sorted(DST.rglob("*")):
        if f.is_file() and f.suffix in (".json", ".cc") and f.name != "json.hpp":
            for n, line in enumerate(f.read_text().splitlines(), 1):
                m = FORBIDDEN.search(line)
                if m:
                    left.append(f"{f.relative_to(ROOT)}:{n}: {m.group(0)!r} in {line.strip()[:80]}")
    text = subprocess.run(["pdftotext", str(DST / "problem" / "description.pdf"), "-"], capture_output=True, text=True).stdout
    left += [f"problem/description.pdf: {m.group(0)!r}" for m in FORBIDDEN.finditer(text)]
    if left:
        sys.exit("names of the original problem are left:\n  " + "\n  ".join(left[:40]))
    print(f"{DST.relative_to(ROOT)}: {len(names)} instances, validator, description; no name of the original problem is left")
    return names


def totals(binary, instance, solution):
    out = subprocess.run([str(binary), str(instance), str(solution)], capture_output=True, text=True).stdout
    return [int(x) for x in re.findall(r"\.(\d+)(?: \(|$)", out, re.M)], re.findall(r"Total \w+ = (\d+)", out)


def check(names):
    """The disguised validator must report what the official validator reports, number by number."""
    stored = sorted((ROOT / "results" / "main").glob("*/solutions/*/i??_s1.json"))       # public instances only
    picked, seen = [], set()
    for f in stored:                                    # one stored solution per public instance, from different solvers
        inst = f.name[:3]
        if inst not in seen:
            seen.add(inst)
            picked.append(f)
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        subprocess.run(["g++", "-O2", "-std=c++20", f"-I{SRC / 'include'}", str(SRC / "validator" / "IHTP_Validator.cc"), "-o", str(tmp / "old")], check=True)
        subprocess.run(["g++", "-O2", "-std=c++20", f"-I{DST / 'include'}", str(DST / "validator" / "validator.cc"), "-o", str(tmp / "new")], check=True)
        bad = 0
        for f in picked:
            inst = f.name[:3]
            (tmp / "sol.json").write_text(json.dumps(disguise_solution(json.loads(f.read_text()))))
            a = totals(tmp / "old", SRC / "instances" / f"{inst}.json", f)
            b = totals(tmp / "new", DST / "instances" / f"{INSTANCE(inst)}.json", tmp / "sol.json")
            if a != b or len(a[1]) != 2:
                bad += 1
                print(f"  DIFFERENT on {inst} ({f.parent.name}): {a} against {b}")
        # An empty solution exercises the hard constraints. Only the nine violation counts are compared: with an
        # uncovered bay the official validator reads the level of worker -1, so its cost terms are undefined there.
        (tmp / "empty_old.json").write_text(json.dumps({"patients": [], "nurses": []}))
        (tmp / "empty_new.json").write_text(json.dumps({"jobs": [], "workers": []}))
        for inst in names[:5]:
            a = totals(tmp / "old", SRC / "instances" / f"{inst}.json", tmp / "empty_old.json")[0][:9]
            b = totals(tmp / "new", DST / "instances" / f"{INSTANCE(inst)}.json", tmp / "empty_new.json")[0][:9]
            if a != b:
                bad += 1
                print(f"  DIFFERENT on {inst} with an empty solution: {a} against {b}")
    print(f"check: {len(picked)} stored solutions of public instances and 5 empty solutions, {bad} differences")
    if bad:
        sys.exit(1)


if __name__ == "__main__":
    built = build()
    if "--check" in sys.argv:
        check(built)
