#!/usr/bin/env python3
"""Search the readable text of the 40 development session logs for other methods and for published work.

The text that is searched is what the agent wrote, the commands it ran and the results it saw
(text blocks, tool inputs and tool results of sessions/<id>/transcript.jsonl). Encrypted reasoning
and signatures are left out. The search is descriptive and was added on 28 November 2026
(EXPERIMENTS.md, "Deviations"). Output: results/analysis/log_mentions.txt

Usage: python3 harness/check_log_mentions.py
"""
import json
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent

TERMS = {
    "simulated annealing": r"simulated annealing",
    "local search": r"local search",
    "tabu search": r"\btabu\b",
    "genetic, evolutionary or memetic": r"genetic algorithm|evolutionary|memetic",
    "metaheuristic": r"metaheuristic",
    "MILP or integer programming": r"\bMILP\b|\bILP\b|integer (linear )?program|linear program",
    "constraint programming": r"constraint programming|\bCP-SAT\b",
    "branch and bound": r"branch[- ]and[- ]bound",
    "a commercial or open solver": r"gurobi|cplex|or-tools|minizinc",
    "literature or papers": r"\bliterature\b|\bpapers?\b|\bpublished\b|\barxiv\b",
    "finalists, winner or state of the art": r"\bfinalists?\b|\bwinner\b|winning (team|solution|entry)|state[- ]of[- ]the[- ]art",
}


def strings(node, skip=("signature", "data")):
    """Every string in a log entry, except encrypted or binary fields."""
    if isinstance(node, str):
        yield node
    elif isinstance(node, list):
        for x in node:
            yield from strings(x, skip)
    elif isinstance(node, dict):
        if node.get("type") in ("thinking", "redacted_thinking"):
            return
        for k, v in node.items():
            if k not in skip:
                yield from strings(v, skip)


def session_text(session, drop):
    parts = []
    for line in (ROOT / "sessions" / session / "transcript.jsonl").read_text(errors="replace").splitlines():
        try:
            entry = json.loads(line)
        except ValueError:
            continue
        if entry.get("type") in ("assistant", "user"):
            parts.extend(strings(entry.get("message", {})))
    text = "\n".join(parts)
    for d in drop:               # the prompt, and for the generalists the reference solvers, are input and not the agent's words
        text = text.replace(d, " ")
    return text


def main():
    sessions = [f"i{k:02d}" for k in range(1, 31)] + [f"g{k:02d}" for k in range(1, 11)]
    hits = {t: [] for t in TERMS}
    for s in sessions:
        prompt = (ROOT / "sessions" / s / "prompt.md").read_text()
        text = session_text(s, [prompt])
        for term, pattern in TERMS.items():
            if re.search(pattern, text, re.I):
                hits[term].append(s)
    lines = ["Mentions in the readable text of the 40 development session logs (30 specialist, 10 generalist)", ""]
    for term, found in hits.items():
        spec, gen = [s for s in found if s[0] == "i"], [s for s in found if s[0] == "g"]
        lines.append(f"{term}: {len(spec)} of 30 specialist logs, {len(gen)} of 10 generalist logs"
                     + (f"  ({' '.join(found)})" if 0 < len(found) <= 12 else ""))
    out = "\n".join(lines) + "\n"
    (ROOT / "results" / "analysis" / "log_mentions.txt").write_text(out)
    print(out, end="")


if __name__ == "__main__":
    main()
