#!/usr/bin/env python3
"""Summarize a session transcript (Claude Code stream-json) into session.json.

Tokens per model come from Claude Code's own session log (the projects/*.jsonl files in the
sandbox home), which holds the final usage of every API response. The stream-json transcript
only carries partial usage. If the session ended with a result event, its per-model usage and
cost (modelUsage) are recorded as reported; the price-based estimate is always computed too.
Refusal fallbacks (the session switching to another model) are listed separately.
"""
import argparse
import collections
import json
import re

# Bash commands worth a manual look: network clients, direct API use, package installs.
SUSPICIOUS = re.compile(r"api\.anthropic|web_search|web_fetch|\bcurl\b|\bwget\b|\bpip3? install|\bapt(-get)? |https?://")


def load_config(path):
    cfg = {}
    for line in open(path):
        m = re.match(r'^([A-Z0-9_]+)=("?)([^"#]*)\2', line.strip())
        if m:
            cfg[m.group(1)] = m.group(3).strip()
    return cfg


def main():
    p = argparse.ArgumentParser()
    for a in ("transcript", "egress", "focus", "config", "out"):
        p.add_argument(f"--{a}", required=True)
    p.add_argument("--session-logs", nargs="*", default=[])
    p.add_argument("--budget-cap", type=float)
    for a in ("start", "stop", "exit_code", "commits"):
        p.add_argument(f"--{a.replace('_', '-')}", dest=a, type=int, required=True)
    args = p.parse_args()
    cfg = load_config(args.config)

    init, result = None, None
    fallbacks = []
    tools = collections.Counter()
    suspicious = []
    api_errors = 0
    bad_lines = 0
    for line in open(args.transcript, errors="replace"):
        line = line.strip()
        if not line:
            continue
        try:
            ev = json.loads(line)
        except json.JSONDecodeError:
            bad_lines += 1
            continue
        t = ev.get("type")
        if t == "system" and ev.get("subtype") == "init" and init is None:
            init = ev
        elif t == "system" and "api_error" in str(ev.get("subtype", "")):
            api_errors += 1
        elif t == "system" and "fallback" in str(ev.get("subtype", "")):
            fallbacks.append({k: ev.get(k) for k in ("subtype", "trigger", "scope", "original_model",
                                                     "fallback_model", "api_refusal_category", "request_id")})
        elif t == "assistant":
            msg = ev.get("message", {})
            for block in msg.get("content", []) or []:
                if isinstance(block, dict) and block.get("type") == "tool_use":
                    tools[block.get("name", "?")] += 1
                    cmd = str((block.get("input") or {}).get("command", ""))
                    if SUSPICIOUS.search(cmd):
                        suspicious.append(cmd[:300])
        elif t == "result":
            result = ev

    # Final usage per API response, by model, from Claude Code's session logs (main + subagents).
    usage_by_msg = {}
    for logf in args.session_logs:
        for line in open(logf, errors="replace"):
            try:
                ev = json.loads(line)
            except json.JSONDecodeError:
                continue
            msg = ev.get("message") if ev.get("type") == "assistant" else None
            # "<synthetic>" messages are errors Claude Code writes itself, not API responses.
            if isinstance(msg, dict) and msg.get("id") and msg.get("usage") and msg.get("model") != "<synthetic>":
                usage_by_msg[msg["id"]] = (msg.get("model", "?"), msg["usage"])
    tok = collections.defaultdict(collections.Counter)
    for model, u in usage_by_msg.values():
        t = tok[model]
        t["input"] += u.get("input_tokens", 0) or 0
        t["output"] += u.get("output_tokens", 0) or 0
        t["cache_read"] += u.get("cache_read_input_tokens", 0) or 0
        cc = u.get("cache_creation") or {}
        w5, w1 = cc.get("ephemeral_5m_input_tokens"), cc.get("ephemeral_1h_input_tokens")
        if w5 is None and w1 is None:
            w5, w1 = u.get("cache_creation_input_tokens", 0) or 0, 0
        t["cache_write_5m"] += w5 or 0
        t["cache_write_1h"] += w1 or 0

    keys = [("input", "INPUT"), ("output", "OUTPUT"), ("cache_read", "CACHE_READ"),
            ("cache_write_5m", "CACHE_WRITE_5M"), ("cache_write_1h", "CACHE_WRITE_1H")]
    prices = {cfg["MODEL"]: {k: float(cfg[f"PRICE_{v}"]) for k, v in keys}}
    if cfg.get("FALLBACK_MODEL"):
        prices[cfg["FALLBACK_MODEL"]] = {k: float(cfg[f"FALLBACK_PRICE_{v}"]) for k, v in keys}
    estimate, unpriced = 0.0, []
    for model, t in tok.items():
        if model in prices:
            estimate += sum(t[k] * prices[model][k] for k in prices[model]) / 1e6
        else:
            unpriced.append(model)
    total = collections.Counter()
    for t in tok.values():
        total.update(t)
    other_models = sorted(m for m in tok if m != cfg["MODEL"])

    egress = collections.Counter()
    try:
        for line in open(args.egress):
            egress[json.loads(line).get("event", "?")] += 1
    except FileNotFoundError:
        pass

    out = {
        "focus": args.focus,
        "session_id": (init or {}).get("session_id") or (result or {}).get("session_id"),
        "model_requested": cfg.get("MODEL"),
        "model_reported": (init or {}).get("model"),
        "effort": cfg.get("EFFORT"),
        "claude_code_version": (init or {}).get("claude_code_version") or cfg.get("CLAUDE_CODE_VERSION"),
        "tools_available": (init or {}).get("tools"),
        "start_unix": args.start,
        "stop_unix": args.stop,
        "wall_clock_s": args.stop - args.start,
        "exit_code": args.exit_code,
        "stopped_by_time_limit": args.exit_code in (124, 137),
        "ended_with_result_event": result is not None,
        "result_subtype": (result or {}).get("subtype"),
        "result_is_error": (result or {}).get("is_error"),
        "terminal_reason": (result or {}).get("terminal_reason"),
        "num_turns": (result or {}).get("num_turns"),
        "duration_api_ms": (result or {}).get("duration_api_ms"),
        "api_responses": len(usage_by_msg),
        "tokens": dict(total),
        "tokens_by_model": {m: dict(t) for m, t in tok.items()},
        "model_usage_reported": (result or {}).get("modelUsage"),
        "cost_usd_reported": (result or {}).get("total_cost_usd"),
        "budget_cap_usd": args.budget_cap,
        "cost_usd_estimated": round(estimate, 4),
        "unpriced_models": unpriced,
        "prices_usd_per_mtok": prices,
        "refusal_fallbacks": fallbacks,
        "ran_on_other_models": other_models,
        "tool_calls": dict(tools.most_common()),
        "api_error_events": api_errors,
        "unparsable_transcript_lines": bad_lines,
        "egress": dict(egress),
        "suspicious_commands": suspicious,
        "solver_commits": args.commits,
    }
    with open(args.out, "w") as f:
        json.dump(out, f, indent=2)
        f.write("\n")


if __name__ == "__main__":
    main()
