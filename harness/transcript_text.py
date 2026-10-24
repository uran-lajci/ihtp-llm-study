#!/usr/bin/env python3
"""Render a session's Claude Code log (claude_logs/**/*.jsonl) as readable Markdown.

One entry per step, with the minute since the session started: the agent's text and thinking,
each tool call (Bash commands in full, other tools with their input) and a shortened tool result.
Used to read a session (METHOD.md) and as input to the analysis sessions (A1).

usage: transcript_text.py sessions/i01 [--max-result 1500] [--max-command 6000] > i01.md
"""
import argparse
import datetime
import json
import pathlib


def ts(e):
    t = e.get("timestamp")
    return datetime.datetime.fromisoformat(t.replace("Z", "+00:00")) if t else None


def clip(s, n):
    s = s if isinstance(s, str) else json.dumps(s, ensure_ascii=False)
    return s if len(s) <= n else s[:n // 2] + f"\n[... {len(s) - n} characters omitted ...]\n" + s[-n // 2:]


def result_text(content):
    if isinstance(content, str):
        return content
    return "\n".join(b.get("text", "") if b.get("type") == "text" else f"[{b.get('type')}]" for b in content)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("session")
    p.add_argument("--max-result", type=int, default=1500)
    p.add_argument("--max-command", type=int, default=6000)
    a = p.parse_args()
    logs = sorted(pathlib.Path(a.session, "claude_logs").rglob("*.jsonl"))
    # The main agent's log sits directly under the project directory; subagent logs are nested.
    main_log = min(logs, key=lambda f: len(f.parts))
    events = [json.loads(line) for line in open(main_log)]
    t0 = next(ts(e) for e in events if ts(e))
    out = [f"# Session {pathlib.Path(a.session).name}: agent log", "",
           f"Started {t0:%Y-%m-%d %H:%M:%S} UTC. Times are minutes since the start.", ""]
    for e in events:
        if e.get("type") not in ("assistant", "user") or e.get("isMeta"):
            continue
        t = ts(e)
        m = f"[{(t - t0).total_seconds() / 60:5.1f} min]" if t else "[  ?  ]"
        content = e["message"]["content"]
        if isinstance(content, str):
            out += [f"## {m} prompt", "", content, ""]
            continue
        for b in content:
            kind = b.get("type")
            if kind == "text" and b["text"].strip():
                out += [f"## {m} agent", "", b["text"].strip(), ""]
            elif kind == "thinking" and b.get("thinking", "").strip():
                out += [f"### {m} agent thinking", "", clip(b["thinking"].strip(), a.max_command), ""]
            elif kind == "tool_use":
                inp = b["input"]
                body = inp.get("command") if b["name"] == "Bash" else json.dumps(inp, ensure_ascii=False, indent=1)
                head = f"### {m} {b['name']}" + (f" ({inp['description']})" if inp.get("description") else "")
                out += [head, "", "```", clip(body, a.max_command), "```", ""]
            elif kind == "tool_result":
                out += [f"#### {m} result" + (" (error)" if b.get("is_error") else ""), "", "```",
                        clip(result_text(b.get("content", "")), a.max_result), "```", ""]
    print("\n".join(out))


if __name__ == "__main__":
    main()
