#!/usr/bin/env python3
"""Agreement between the A1 analysis sessions and their repeats (analysis/a1/iNN vs analysis/a1/iNN.r2).

Method features: for each version and field, whether both codings give the same set of codes,
and the mean Jaccard similarity of the code sets. Changes: committed changes are matched by
(from_version, to_version); Cohen's kappa is computed per change label (present or absent) and
pooled over all commit x label cells, and for the agent assessment. Attempts are compared by
count and by minute (matched when within 1.5 minutes).

usage: agreement.py            writes results/analysis/agreement.csv and prints a summary
"""
import collections
import csv
import json
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
CB = json.loads((ROOT / "prompts" / "codebook.json").read_text())


def kappa(pairs):
    pairs = list(pairs)
    n = len(pairs)
    if n == 0:
        return None
    po = sum(a == b for a, b in pairs) / n
    ca, cb = collections.Counter(a for a, _ in pairs), collections.Counter(b for _, b in pairs)
    pe = sum(ca[k] * cb[k] for k in set(ca) | set(cb)) / n / n
    return 1.0 if pe == 1 else (po - pe) / (1 - pe)


def codes(s):
    return frozenset(c.strip() for c in s.split(";") if c.strip())


def load(d, name):
    return list(csv.DictReader(open(d / "output" / name, newline="")))


def main():
    rows = []
    field_same = collections.defaultdict(list)
    field_jac = collections.defaultdict(list)
    label_pairs = collections.defaultdict(list)
    assess_pairs, attempts = [], []
    for rep in sorted((ROOT / "analysis" / "a1").glob("*.r2")):
        orig = rep.with_name(rep.name.split(".")[0])
        a = {r["version"]: r for r in load(orig, "version_features.csv")}
        b = {r["version"]: r for r in load(rep, "version_features.csv")}
        for v in sorted(set(a) & set(b)):
            for f in CB["method_fields"]:
                x, y = codes(a[v][f]), codes(b[v][f])
                field_same[f].append(x == y)
                field_jac[f].append(len(x & y) / len(x | y) if x | y else 1.0)
        ca = {(r["from_version"], r["to_version"]): r for r in load(orig, "changes.csv") if r["kind"] == "commit"}
        cb_ = {(r["from_version"], r["to_version"]): r for r in load(rep, "changes.csv") if r["kind"] == "commit"}
        for k in sorted(set(ca) & set(cb_)):
            la, lb = codes(ca[k]["labels"]), codes(cb_[k]["labels"])
            for lab in CB["change_labels"]["codes"]:
                label_pairs[lab].append((lab in la, lab in lb))
            assess_pairs.append((ca[k]["agent_assessment"], cb_[k]["agent_assessment"]))
        ta = [float(r["minute"]) for r in load(orig, "changes.csv") if r["kind"] == "attempt"]
        tb = [float(r["minute"]) for r in load(rep, "changes.csv") if r["kind"] == "attempt"]
        left, matched = list(tb), 0
        for t in ta:
            m = min(left, key=lambda u: abs(u - t), default=None)
            if m is not None and abs(m - t) <= 1.5:
                left.remove(m); matched += 1
        attempts.append((orig.name, len(ta), len(tb), matched))

    for f in CB["method_fields"]:
        rows.append({"item": f"feature:{f}", "n": len(field_same[f]),
                     "agreement": round(sum(field_same[f]) / len(field_same[f]), 3),
                     "jaccard": round(sum(field_jac[f]) / len(field_jac[f]), 3), "kappa": ""})
    pooled = [p for lab in label_pairs for p in label_pairs[lab]]
    for lab, pairs in sorted(label_pairs.items()):
        if any(a or b for a, b in pairs):
            k = kappa(pairs)
            rows.append({"item": f"label:{lab}", "n": len(pairs), "agreement": round(sum(a == b for a, b in pairs) / len(pairs), 3),
                         "jaccard": "", "kappa": "" if k is None else round(k, 3)})
    rows.append({"item": "labels:pooled", "n": len(pooled), "agreement": round(sum(a == b for a, b in pooled) / len(pooled), 3),
                 "jaccard": "", "kappa": round(kappa(pooled), 3)})
    rows.append({"item": "agent_assessment", "n": len(assess_pairs),
                 "agreement": round(sum(a == b for a, b in assess_pairs) / len(assess_pairs), 3),
                 "jaccard": "", "kappa": round(kappa(assess_pairs), 3)})
    for inst, na, nb, m in attempts:
        rows.append({"item": f"attempts:{inst}", "n": f"{na} vs {nb}", "agreement": m, "jaccard": "", "kappa": ""})
    out = ROOT / "results" / "analysis" / "agreement.csv"
    with open(out, "w", newline="") as f:
        w = csv.DictWriter(f, ["item", "n", "agreement", "jaccard", "kappa"])
        w.writeheader(); w.writerows(rows)
    for r in rows:
        print(f'{r["item"]:28s} n={r["n"]!s:8s} agree={r["agreement"]!s:6s} jaccard={r["jaccard"]!s:6s} kappa={r["kappa"]}')
    print(f"written to {out}")


if __name__ == "__main__":
    main()
