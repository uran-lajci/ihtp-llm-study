#!/usr/bin/env python3
"""Codebook and output checks for the analysis sessions (A1, AG, A2, L).

  check_analysis.py codebook                       print prompts/codebook.md from prompts/codebook.json
  check_analysis.py check a1 analysis/a1/i30       check one session's output/ against the codebook
  check_analysis.py check ag analysis/ag/g03       the same for a generalist session, with provenance.csv
  check_analysis.py check lpaper analysis/lpaper/<key>
  check_analysis.py merge                          merge all checked A1 and L outputs into results/analysis/
  check_analysis.py merge ag                       merge the checked AG outputs into results/analysis/generalist_*.csv

A check prints every problem and exits with status 1 if there is one. A session whose output
fails the check is not merged; it is reported and rerun or corrected by hand (and recorded).
"""
import csv
import json
import os
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
# IHTP_CODEBOOK selects another codebook file, e.g. the version an earlier session saw (for repeats).
CB = json.loads(pathlib.Path(os.environ.get("IHTP_CODEBOOK", ROOT / "prompts" / "codebook.json")).read_text())
FIELDS = CB["method_fields"]
# provenance.csv exists only for the generalist sessions (AG); its columns are given in prompts/analysis_ag.md
# and are kept out of the codebook, so that the codebook the earlier sessions saw is unchanged.
PROVENANCE = ["instance", "component", "source", "basis", "evidence", "description"]
COLUMNS = {**CB["files"], "provenance.csv": PROVENANCE}
SPECIALISTS = [f"i{k:02d}" for k in range(1, 31)]


def render():
    out = ["# Codebook", "",
           "Use exactly these codes. Fields marked *several* take one or more codes separated by `;` "
           "(for example `patient_day;patient_swap`). Use `other` only when no code fits, and then say what it is "
           "in the `notes` column.", "", "## Method features", ""]
    for name, f in FIELDS.items():
        out += [f"### `{name}`{' (several)' if f['multi'] else ''}", "", f["about"], "", "| Code | Meaning |", "|---|---|"]
        out += [f"| `{c}` | {m} |" for c, m in f["codes"].items()] + [""]
    for key, title in (("change_labels", "Change labels (several)"), ("agent_assessment", "Agent assessment"),
                       ("paper_types", "Paper types")):
        out += [f"## {title}", "", CB[key]["about"], "", "| Code | Meaning |", "|---|---|"]
        out += [f"| `{c}` | {m} |" for c, m in CB[key]["codes"].items()] + [""]
    out += ["## Output files", "", "CSV files with a header row, comma-separated, fields with commas or line breaks in double quotes.", ""]
    out += [f"- `{f}`: " + ", ".join(f"`{c}`" for c in cols) for f, cols in CB["files"].items()]
    return "\n".join(out) + "\n"


def read_csv(path, problems):
    if not path.exists():
        problems.append(f"{path.name}: missing")
        return []
    with open(path, newline="") as f:
        r = csv.DictReader(f)
        want = COLUMNS[path.name]
        if r.fieldnames != want:
            problems.append(f"{path.name}: columns are {r.fieldnames}, expected {want}")
            return []
        return list(r)


def check_codes(rows, fname, problems):
    for i, row in enumerate(rows, 2):
        for name, f in FIELDS.items():
            if name not in row:
                continue
            codes = [c.strip() for c in row[name].split(";")] if f["multi"] else [row[name].strip()]
            for c in codes:
                if c not in f["codes"]:
                    problems.append(f"{fname} line {i}: {name} has '{c}', not in the codebook")
            if "other" in codes and not row.get("notes", "").strip():
                problems.append(f"{fname} line {i}: {name} uses 'other' but notes is empty")


def check_a1(d, problems):
    inst = d.name.split(".")[0]
    versions = [r["version"] for r in csv.DictReader(open(ROOT / "solver_versions" / "versions.csv")) if r["instance"] == inst]
    check_coding(d, problems, inst, versions)


def check_ag(d, problems):
    ses = d.name.split(".")[0]
    versions = [r["version"] for r in csv.DictReader(open(ROOT / "config" / "solver_versions.csv")) if r["session"] == ses]
    if not versions:
        problems.append(f"{ses} has no versions in config/solver_versions.csv")
        return
    check_coding(d, problems, ses, versions)
    rows = read_csv(d / "output" / "provenance.csv", problems)
    if not rows:
        return
    special = {"new", "unclear", "not_applicable"}
    seen = [r["component"] for r in rows]
    if seen.count("base") != 1:
        problems.append(f"provenance.csv: needs exactly one 'base' row, has {seen.count('base')}")
    for name in FIELDS:
        if name not in seen:
            problems.append(f"provenance.csv: no row for component '{name}'")
    for i, r in enumerate(rows, 2):
        if r["instance"] != ses:
            problems.append(f"provenance.csv line {i}: instance column must be {ses}")
        if r["component"] != "base" and r["component"] not in FIELDS:
            problems.append(f"provenance.csv line {i}: component '{r['component']}' is not 'base' or a method feature")
        src = [c.strip() for c in r["source"].split(";")]
        if any(c not in SPECIALISTS and c not in special for c in src):
            problems.append(f"provenance.csv line {i}: source '{r['source']}' must be i01..i30, new, unclear or not_applicable")
        elif len(src) > 1 and special & set(src):
            problems.append(f"provenance.csv line {i}: source '{r['source']}' mixes a reference solver with new, unclear or not_applicable")
        elif r["component"] == "base" and (len(src) > 1 or src[0] == "not_applicable"):
            problems.append(f"provenance.csv line {i}: base must be one reference solver, new or unclear")
        from_reference = src[0] in SPECIALISTS
        if r["basis"] not in (("code", "stated", "both") if from_reference else ("none",)):
            problems.append(f"provenance.csv line {i}: basis '{r['basis']}' does not fit source '{r['source']}'")
        if src != ["not_applicable"] and not r["evidence"].strip():
            problems.append(f"provenance.csv line {i}: evidence is empty")
        if not r["description"].strip():
            problems.append(f"provenance.csv line {i}: description is empty")


def check_coding(d, problems, inst, versions):
    feats = read_csv(d / "output" / "version_features.csv", problems)
    if feats:
        got = [r["version"] for r in feats]
        if sorted(got) != versions:
            problems.append(f"version_features.csv: versions {got}, expected {versions}")
        if any(r["instance"] != inst for r in feats):
            problems.append(f"version_features.csv: instance column must be {inst}")
        for r in feats:
            if not r["lines"].strip().isdigit():
                problems.append(f"version_features.csv: lines '{r['lines']}' for {r['version']} is not a number")
        check_codes(feats, "version_features.csv", problems)
    changes = read_csv(d / "output" / "changes.csv", problems)
    if changes:
        commits = {(r["from_version"], r["to_version"]) for r in changes if r["kind"] == "commit"}
        for a, b in zip(versions, versions[1:]):
            if (a, b) not in commits:
                problems.append(f"changes.csv: no 'commit' row for {a} -> {b}")
        labels = CB["change_labels"]["codes"]
        for i, r in enumerate(changes, 2):
            if r["kind"] not in ("commit", "attempt"):
                problems.append(f"changes.csv line {i}: kind '{r['kind']}' must be commit or attempt")
            for c in r["labels"].split(";"):
                if c.strip() not in labels:
                    problems.append(f"changes.csv line {i}: label '{c.strip()}' not in the codebook")
            if r["agent_assessment"] not in CB["agent_assessment"]["codes"]:
                problems.append(f"changes.csv line {i}: agent_assessment '{r['agent_assessment']}' not in the codebook")
            try:
                float(r["minute"])
            except ValueError:
                problems.append(f"changes.csv line {i}: minute '{r['minute']}' is not a number")
            if not r["description"].strip():
                problems.append(f"changes.csv line {i}: description is empty")
    if not (d / "output" / "summary.md").is_file() or not (d / "output" / "summary.md").read_text().strip():
        problems.append("summary.md: missing or empty")


def check_lpaper(d, problems):
    key = d.name.split(".")[0]
    paper = read_csv(d / "output" / "paper.csv", problems)
    if paper:
        if len(paper) != 1 or paper[0]["key"] != key:
            problems.append(f"paper.csv: expected one row with key {key}")
        elif paper[0]["type"] not in CB["paper_types"]["codes"]:
            problems.append(f"paper.csv: type '{paper[0]['type']}' not in the codebook")
    method = read_csv(d / "output" / "method.csv", problems)
    if paper and len(paper) == 1:
        need = paper[0]["type"] in ("solution_method", "bounds")
        if need and len(method) != 1:
            problems.append("method.csv: a solution_method or bounds paper needs exactly one row")
        if not need and method:
            problems.append("method.csv: only solution_method and bounds papers are coded; leave it with the header only")
    check_codes(method, "method.csv", problems)
    if not (d / "output" / "notes.md").is_file() or not (d / "output" / "notes.md").read_text().strip():
        problems.append("notes.md: missing or empty")


def check(kind, d):
    d = pathlib.Path(d)
    problems = []
    {"a1": check_a1, "ag": check_ag, "lpaper": check_lpaper}.get(kind, lambda d, p: p.append(f"no checks for kind {kind}"))(d, problems)
    for p in problems:
        print(f"{d}: {p}")
    if not problems:
        print(f"{d}: OK")
    return not problems


def merge(only_ag=False):
    out = ROOT / "results" / "analysis"
    out.mkdir(parents=True, exist_ok=True)
    if only_ag:      # the generalists get files of their own; the merged files of the specialists are not touched
        jobs = [("ag", f, "generalist_" + f) for f in ("version_features.csv", "changes.csv", "provenance.csv")]
    else:
        jobs = [(k, f, f) for k, f in (("a1", "version_features.csv"), ("a1", "changes.csv"), ("lpaper", "paper.csv"), ("lpaper", "method.csv"))]
    for kind, fname, target in jobs:
        rows = []
        for d in sorted((ROOT / "analysis" / kind).glob("*")):
            if "." in d.name:          # repeats (iNN.r2) are kept apart for the agreement check
                continue
            if check(kind, d):
                rows += list(csv.DictReader(open(d / "output" / fname, newline="")))
        with open(out / target, "w", newline="") as f:
            w = csv.DictWriter(f, COLUMNS[fname])
            w.writeheader()
            w.writerows(rows)
        print(f"{out / target}: {len(rows)} rows")


if __name__ == "__main__":
    if sys.argv[1:2] == ["codebook"]:
        sys.stdout.write(render())
    elif sys.argv[1:2] == ["check"] and len(sys.argv) == 4:
        sys.exit(0 if check(sys.argv[2], sys.argv[3]) else 1)
    elif sys.argv[1:] == ["merge"]:
        merge()
    elif sys.argv[1:] == ["merge", "ag"]:
        merge(only_ag=True)
    else:
        sys.exit(__doc__)
