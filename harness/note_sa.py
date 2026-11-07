#!/usr/bin/env python3
"""Upper-bound note, Section 6: the agent's moves next to those of the published SA methods.

Agent side: the A1 codings of the 30 final solvers (results/analysis/version_features.csv), with one
correction from reading the code: the replace moves of i05, i08, i14, i16 and i21 (an unscheduled
optional patient takes the place of a scheduled one) were coded as patient_swap, while the same move
was coded as ejection_chain elsewhere; they are counted in the "replace" row here. The SA signature
(Metropolis test exp(-delta/T), temperature T0*(T1/T0)^fraction) is checked in every final solver.
Published side: literature/published_sa_moves.csv (y = a move of its own, p = part of a more general
move, n = absent), read from the papers, with the section of each in its `source` column.

Writes paper/ub_note/generated/table_moves.tex and numbers_sa.tex.

usage: note_sa.py
"""
import csv
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent
GEN = ROOT / "paper" / "ub_note" / "generated"
REPLACE_CODED_AS_SWAP = {"i05", "i08", "i14", "i16", "i21"}   # checked in solvers/iNN.cpp
MARK = {"y": "\\ding{51}", "p": "(\\ding{51})", "n": "--"}


def main():
    final = {r["instance"]: r["final_version"] for r in csv.DictReader(open(ROOT / "results/summary/e3_sessions.csv"))}
    coded = {(r["instance"], r["version"]): r for r in csv.DictReader(open(ROOT / "results/analysis/version_features.csv"))}
    moves = {i: set(coded[i, v]["moves"].split(";")) for i, v in final.items()}
    first = {i: set(coded[i, "v01"]["moves"].split(";")) for i in final}

    sa_code = 0
    for i in final:
        src = (ROOT / "solvers" / f"{i}.cpp").read_text()
        sa_code += bool(re.search(r"exp\s*\(\s*-", src) and re.search(r"pow\s*\(", src))
    sa_coded = sum(coded[i, v]["search"] == "sa" and coded[i, v]["acceptance"] == "metropolis" for i, v in final.items())

    lines = []
    for m in csv.DictReader(open(ROOT / "literature/published_sa_moves.csv")):
        n = sum(m["agent_codes"] in moves[i] or (m["move"] == "replace" and i in REPLACE_CODED_AS_SWAP) for i in final)
        cells = [MARK[m[k]] for k in ("MNSA", "SDU", "CPSA", "HH", "Twente")]
        lines.append(f"{m['label']} & " + " & ".join(cells) + f" & {n} \\\\")
    (GEN / "table_moves.tex").write_text("\n".join(lines) + "\n")

    agree = {r["item"]: r for r in csv.DictReader(open(ROOT / "results/analysis/agreement.csv"))}
    n = {
        "nSAcode": sa_code, "nSAcoded": sa_coded,
        "nBlockFirst": sum("nurse_block" in first[i] for i in final),
        "nEjectFirst": sum("ejection_chain" in first[i] for i in final),
        "nEjectFinal": sum("ejection_chain" in moves[i] for i in final),
        "movesAgree": f"{100 * float(agree['feature:moves']['agreement']):.0f}",
        "movesJaccard": f"{float(agree['feature:moves']['jaccard']):.2f}",
        "movesN": agree["feature:moves"]["n"],
    }
    (GEN / "numbers_sa.tex").write_text("".join(f"\\newcommand{{\\{k}}}{{{v}}}\n" for k, v in n.items()))
    print(n)
    print((GEN / "table_moves.tex").read_text())


if __name__ == "__main__":
    main()
