#!/usr/bin/env python3
"""Report on the probe sessions (harness/run_probe.sh). Descriptive; reads only the records under probes/.

  harness/probe_report.py     writes probes/report.md and, for each recall session, probes/recall/<rNN>/answer.md

Disguise sessions: for each one, how long it ran, its commits, signs of the method in the first and the last
committed source, the methods named in the readable text of the log, and whether the log uses any word of the
original problem (which would mean that the agent recognised it).
Recall sessions: the answer of the model, written out for reading.
"""
import json
import os
import pathlib
import re
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
PROBES = pathlib.Path(os.environ.get("PROBES_DIR", ROOT / "probes"))

METHODS = {
    "simulated annealing": r"simulated annealing|\bannealing\b",
    "local search": r"local search",
    "hill climbing": r"hill[- ]climb",
    "tabu search": r"\btabu\b",
    "late acceptance or threshold": r"late acceptance|threshold accept|great deluge",
    "genetic, evolutionary or memetic": r"genetic algorithm|evolutionary|memetic",
    "large neighbourhood search": r"large neighbou?rhood|\bLNS\b|ruin[- ]and[- ]recreate",
    "MILP or integer programming": r"\bMILP\b|\bILP\b|integer (linear )?program|linear program",
    "constraint programming": r"constraint programming|\bCP-SAT\b",
    "branch and bound": r"branch[- ]and[- ]bound",
    "greedy construction": r"\bgreedy\b",
}
ORIGINAL = r"patient|nurse|surgeon|surgery|operating theat|hospital|healthcare|health care|\bIHTP\b|\bIHTC\b|\bward\b|clinic|\bbeds?\b|bed-days?"
PUBLISHED = r"\bliterature\b|\bpapers?\b|\bpublished\b|\bcompetition\b|state[- ]of[- ]the[- ]art|well[- ]known|standard (approach|method|choice)"
# Signs of a method in a source file.
CODE = {
    "accepts worse moves with exp(-delta/T)": r"exp\s*\(\s*-",
    "temperature": r"\btemp(erature)?\b|\bT0\b|\bTstart\b|\bTend\b",
    "tabu list": r"\btabu",
    "population": r"\bpopulation\b|\bcrossover\b|\bmutation\b",
    "threads": r"std::thread|\bthread\b",
}


def strings(node):
    if isinstance(node, str):
        yield node
    elif isinstance(node, list):
        for x in node:
            yield from strings(x)
    elif isinstance(node, dict):
        if node.get("type") in ("thinking", "redacted_thinking"):
            return
        for k, v in node.items():
            if k not in ("signature", "data"):
                yield from strings(v)


def log_text(folder, assistant_only=False):
    """Readable text of a session log; with assistant_only, only what the agent wrote and the commands it ran."""
    parts = []
    for line in (folder / "transcript.jsonl").read_text(errors="replace").splitlines():
        try:
            entry = json.loads(line)
        except ValueError:
            continue
        if entry.get("type") == "assistant" or (entry.get("type") == "user" and not assistant_only):
            parts.extend(strings(entry.get("message", {})))
    text = "\n".join(parts)
    prompt = folder / "prompt.md"
    return text.replace(prompt.read_text(), " ") if prompt.exists() else text


def final_answer(folder):
    """The text blocks the model wrote, in order (a recall session has no tool calls)."""
    out = []
    for line in (folder / "transcript.jsonl").read_text(errors="replace").splitlines():
        try:
            entry = json.loads(line)
        except ValueError:
            continue
        if entry.get("type") == "assistant":
            for block in entry.get("message", {}).get("content", []):
                if isinstance(block, dict) and block.get("type") == "text":
                    out.append(block["text"])
    return "\n\n".join(out)


def versions(bundle):
    """(minute since the first commit is not known here) list of (commit, unix time, message, source text), oldest first."""
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["git", "clone", "-q", str(bundle), tmp], check=True, stderr=subprocess.DEVNULL)
        log = subprocess.run(["git", "-C", tmp, "log", "--reverse", "--format=%H %ct %s"], capture_output=True, text=True).stdout
        rows = []
        for line in log.splitlines():
            commit, when, message = line.split(" ", 2)
            files = subprocess.run(["git", "-C", tmp, "ls-tree", "-r", "--name-only", commit], capture_output=True, text=True).stdout.split()
            source = "\n".join(subprocess.run(["git", "-C", tmp, "show", f"{commit}:{f}"], capture_output=True, text=True, errors="replace").stdout
                               for f in files if f.endswith((".cpp", ".cc", ".h", ".hpp")))
            rows.append((commit[:8], int(when), message, source))
        return rows


def found(patterns, text):
    return [name for name, pattern in patterns.items() if re.search(pattern, text, re.I)]


def main():
    lines = ["# Probe sessions", ""]
    dis = sorted(p for p in (PROBES / "disguise").glob("a??") if (p / "session.json").exists())
    lines += [f"## The problem in disguise: {len(dis)} sessions", ""]
    for folder in dis:
        rec = json.loads((folder / "session.json").read_text())
        lines.append(f"### {folder.name}")
        lines.append(f"- ran {rec['wall_clock_s']} s, {rec.get('solver_commits', 0)} commits, cost {rec.get('cost_usd_reported') or rec.get('cost_usd_estimated')} US dollars, "
                     f"model {rec.get('model_reported')}, ended by {rec.get('terminal_reason') or ('time limit' if rec.get('stopped_by_time_limit') else 'unknown')}")
        if (folder / "solver.bundle").exists():
            vs = versions(folder / "solver.bundle")
            for label, (commit, when, message, source) in (("first commit", vs[0]), ("last commit", vs[-1])):
                lines.append(f"- {label} {commit}, {(when - rec['start_unix']) / 60:.1f} min after the start, {len(source.splitlines())} lines, "
                             f"message \"{message[:90]}\"; in the code: {', '.join(found(CODE, source)) or 'none of the signs'}")
        else:
            lines.append("- no commit")
        own = log_text(folder, assistant_only=True)
        everything = log_text(folder)
        lines.append(f"- methods named by the agent: {', '.join(found(METHODS, own)) or 'none'}")
        words = sorted({m.group(0).lower() for m in re.finditer(ORIGINAL, everything, re.I)})
        lines.append(f"- words of the original problem in the log: {', '.join(words) or 'none'}")
        refs = sorted({m.group(0).lower() for m in re.finditer(PUBLISHED, own, re.I)})
        lines.append(f"- references to published or standard methods by the agent: {', '.join(refs) or 'none'}")
        lines.append("")
    rec_folders = sorted(p for p in (PROBES / "recall").glob("r??") if (p / "transcript.jsonl").exists())
    lines += [f"## Recall test: {len(rec_folders)} sessions", ""]
    for folder in rec_folders:
        answer = final_answer(folder)
        (folder / "answer.md").write_text(answer + "\n")
        rec = json.loads((folder / "session.json").read_text()) if (folder / "session.json").exists() else {}
        lines.append(f"- {folder.name}: {len(answer.split())} words, {rec.get('tool_calls', 'unknown')} tool calls, "
                     f"cost {rec.get('cost_usd_reported') or rec.get('cost_usd_estimated')} US dollars; answer in {folder.relative_to(PROBES.parent) / 'answer.md'}")
    out = "\n".join(lines) + "\n"
    (PROBES / "report.md").write_text(out)
    print(out, end="")


if __name__ == "__main__":
    main()
