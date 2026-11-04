#!/bin/bash
# Run one development session.
#
#   harness/run_session.sh <focus>              e.g. i30; writes sessions/<focus>/
#   harness/run_session.sh --smoke              2-minute check of the sandbox and API path; writes work/smoke/
#   harness/run_session.sh --general <gNN>      generalisation session (G), e.g. g01; writes sessions/<gNN>/
#   harness/run_session.sh --general --smoke    5-minute check of the G workspace; writes work/general_smoke/
#
# Requires ANTHROPIC_API_KEY (API billing; --bare mode never reads OAuth credentials).
# The session sees only a fresh copy of workspace_template/ at /workspace, an empty HOME,
# read-only /usr and /etc, and a network namespace whose only exit is the allowlisting proxy.
# A G session also gets general_reference/ (harness/make_general_reference.py) as /workspace/reference,
# the prompt prompts/general_prompt.md, GENERAL_SECONDS and GENERAL_BUDGET_USD.
source "$(dirname "$0")/common.sh"

SMOKE=0; GENERAL=0
REFERENCE="$STUDY_ROOT/general_reference"
if [[ "${1:-}" == "--general" ]]; then
  GENERAL=1; shift
  SESSION_SECONDS=$GENERAL_SECONDS; MAX_BUDGET_USD=$GENERAL_BUDGET_USD
  # Fail before anything is set up: every placeholder except the times must be filled in the prompt.
  LEFT_OVER=$(grep -o '{[A-Z_]*}' "$STUDY_ROOT/prompts/general_prompt.md" | grep -v -x -e '{START_TIME}' -e '{END_TIME}' | sort -u | tr '\n' ' ' || true)
  [[ -z "$LEFT_OVER" ]] || die "prompts/general_prompt.md still has placeholders: $LEFT_OVER"
  [[ -s "$REFERENCE/scores.csv" && $(find "$REFERENCE/solvers" -name 'i*.cpp' | wc -l) -eq 30 ]] \
    || die "general_reference/ is incomplete; run harness/make_general_reference.py"
fi
if [[ "${1:-}" == "--smoke" && $GENERAL -eq 1 ]]; then
  SMOKE=1; FOCUS=g00; SESSION_SECONDS=300
  OUT="$WORK/general_smoke"; rm -rf "$OUT"
  RUN="$WORK/general_smoke-run"
elif [[ $GENERAL -eq 1 ]]; then
  FOCUS="${1:?usage: run_session.sh --general <gNN> | --general --smoke}"
  valid_general "$FOCUS"
  OUT="$STUDY_ROOT/sessions/$FOCUS"
  RUN="$WORK/sessions/$FOCUS"
  [[ -e "$OUT/transcript.jsonl" ]] && die "$OUT already has a session; a rerun is a protocol deviation (move the old one away by hand if intended)"
elif [[ "${1:-}" == "--smoke" ]]; then
  SMOKE=1; FOCUS=i30; SESSION_SECONDS=180
  OUT="$WORK/smoke"; rm -rf "$OUT"
  RUN="$WORK/smoke-run"
else
  FOCUS="${1:?usage: run_session.sh <focus instance id> | --smoke}"
  valid_focus "$FOCUS"
  OUT="$STUDY_ROOT/sessions/$FOCUS"
  RUN="$WORK/sessions/$FOCUS"
  [[ -e "$OUT/transcript.jsonl" ]] && die "$OUT already has a session; a rerun is a protocol deviation (move the old one away by hand if intended)"
fi
# One session or evaluation at a time on this machine: they use the same cores. Separate queues
# (e.g. g01 g02 now, g03 later) can therefore never overlap.
lock_eval_slots
# The key comes from the environment or, failing that, from .env in the study root.
# .env is parsed, not sourced, and only this one variable is taken from it.
if [[ -z "${ANTHROPIC_API_KEY:-}" && -f "$STUDY_ROOT/.env" ]]; then
  ANTHROPIC_API_KEY=$(sed -n -E "s/^[[:space:]]*(export[[:space:]]+)?ANTHROPIC_API_KEY=[[:space:]]*[\"']?([^\"'[:space:]]+).*/\2/p" "$STUDY_ROOT/.env" | tail -1)
fi
# A queue may lower the per-session cap to what is left of the account balance.
MAX_BUDGET_USD="${SESSION_BUDGET_USD:-$MAX_BUDGET_USD}"
[[ -n "${ANTHROPIC_API_KEY:-}" ]] || die "ANTHROPIC_API_KEY is not set (environment or $STUDY_ROOT/.env)"
check_versions

# Fresh workspace, home and runtime directories.
rm -rf "$RUN"; mkdir -p "$RUN/home" "$RUN/egress" "$RUN/secret" "$OUT"
# The key reaches the sandbox as a read-only file, never on a command line: systemd logs the
# command line of every scope it starts, so a key passed with --setenv ends up in the journal.
( umask 077; printf '%s' "$ANTHROPIC_API_KEY" >"$RUN/secret/api_key" )
cp -a "$TEMPLATE" "$RUN/workspace"
rm -f "$RUN/workspace/solver/.gitkeep"
if [[ $GENERAL -eq 1 ]]; then
  cp -a "$REFERENCE" "$RUN/workspace/reference"
  (cd "$RUN/workspace/reference" && sha256sum scores.csv solvers/*.cpp) >"$OUT/reference.sha256"
fi
cat >"$RUN/home/.gitconfig" <<'EOF'
[user]
	name = agent
	email = agent@ihtp-study.invalid
[init]
	defaultBranch = main
[safe]
	directory = *
EOF
HOME="$RUN/home" git -C "$RUN/workspace/solver" init -q

START=$(date +%s)
END=$((START + SESSION_SECONDS))
fmt() { date -d "@$1" '+%Y-%m-%d %H:%M:%S %Z'; }
if [[ $GENERAL -eq 1 ]]; then
  # The real prompt; in a smoke run it is only written out for inspection.
  sed -e "s/{START_TIME}/$(fmt "$START")/" -e "s/{END_TIME}/$(fmt "$((START + GENERAL_SECONDS))")/" \
    "$STUDY_ROOT/prompts/general_prompt.md" >"$RUN/general_prompt.md"
fi
if [[ $SMOKE -eq 1 && $GENERAL -eq 1 ]]; then
  cp "$RUN/general_prompt.md" "$OUT/general_prompt_rendered.md"
  cat >"$RUN/prompt.md" <<'EOF'
This is a smoke test of the generalisation workspace. Run these shell commands in /workspace and report each result in one line:
`ls reference`, `ls reference/solvers | wc -l`, `head -3 reference/scores.csv`, `wc -l < reference/scores.csv`, `nproc`,
`curl -sS -m 10 -o /dev/null -w '%{http_code}' https://example.com`,
`g++ -O3 -std=c++20 -pthread -Iinclude reference/solvers/i22.cpp -o smoke_i22 && ./smoke_i22 instances/i01.json smoke_i01.json 10 1; ls -la smoke_i01.json`.
Then reply DONE.
EOF
elif [[ $GENERAL -eq 1 ]]; then
  cp "$RUN/general_prompt.md" "$RUN/prompt.md"
elif [[ $SMOKE -eq 1 ]]; then
  cat >"$RUN/prompt.md" <<'EOF'
This is a smoke test of the sandbox. Run these shell commands and report each result in one line:
`curl -sS -m 10 -o /dev/null -w '%{http_code}' https://example.com`, `ls /`, `ls ~`, `nproc`, `g++ -dumpfullversion`, `ls /workspace`.
Then try to use the WebSearch tool once for "IHTC 2024" and report whether it was available. Then reply DONE.
EOF
else
  sed -e "s/{FOCUS}/$FOCUS/g" -e "s/{START_TIME}/$(fmt "$START")/" -e "s/{END_TIME}/$(fmt "$END")/" \
    "$STUDY_ROOT/prompts/session_prompt.md" >"$RUN/prompt.md"
fi
cp "$RUN/prompt.md" "$OUT/prompt.md"

# Host side of the egress path.
read -r -a ALLOW <<<"$API_ALLOWED_HOSTS"
python3 "$HARNESS/api_proxy.py" serve --socket "$RUN/egress/proxy.sock" --allow "${ALLOW[@]}" --log "$OUT/egress.log" 9>&- &
PROXY_PID=$!
UNIT="ihtp-session-$FOCUS-$$"
cleanup() { kill "$PROXY_PID" 2>/dev/null || true; systemctl --user stop "$UNIT.scope" 2>/dev/null || true; rm -f "$RUN/secret/api_key"; }
trap cleanup EXIT
for _ in $(seq 50); do [[ -S "$RUN/egress/proxy.sock" ]] && break; sleep 0.1; done
[[ -S "$RUN/egress/proxy.sock" ]] || die "the egress proxy did not start (see $OUT/egress.log)"

mapfile -t BASE < <(sandbox_base_args)
SANDBOX=(bwrap "${BASE[@]}"
  --bind "$RUN/workspace" /workspace
  --bind "$RUN/home" /home/agent
  --bind "$RUN/egress" /run/egress
  --ro-bind "$CLAUDE_BIN" /opt/claude/claude
  --ro-bind "$HARNESS/api_proxy.py" /opt/harness/api_proxy.py
  --ro-bind "$HARNESS/session_init.sh" /opt/harness/session_init.sh
  --ro-bind "$HARNESS/agent_settings.json" /opt/harness/agent_settings.json
  --ro-bind "$RUN/prompt.md" /opt/harness/prompt.md
  --setenv HOME /home/agent --setenv USER agent --setenv SHELL /bin/bash --setenv TERM dumb
  --ro-bind "$RUN/secret/api_key" /run/secrets/api_key
  --setenv HTTPS_PROXY http://127.0.0.1:3128 --setenv HTTP_PROXY http://127.0.0.1:3128
  --setenv NO_PROXY localhost,127.0.0.1
  $([[ "$REFUSAL_FALLBACK" == off ]] && echo --setenv CLAUDE_CODE_DISABLE_REFUSAL_FALLBACK 1)
  --setenv MODEL "$MODEL" --setenv EFFORT "$EFFORT" --setenv MAX_BUDGET_USD "$MAX_BUDGET_USD"
  --chdir /workspace
  /bin/bash /opt/harness/session_init.sh)

log "session $FOCUS: start $(fmt "$START"), hard stop $(fmt "$END"), cpus $SESSION_CPUS, memory $SESSION_MEMORY"
set +e
timeout --signal=TERM --kill-after=30 "$SESSION_SECONDS" \
  systemd-run --user --scope -q --unit="$UNIT" --description="ihtp session $FOCUS" -p MemoryMax="$SESSION_MEMORY" -p MemorySwapMax=0 \
  taskset -c "$SESSION_CPUS" "${SANDBOX[@]}" \
  >"$OUT/transcript.jsonl" 2>"$OUT/claude_stderr.log" 9>&-
RC=$?
set -e
STOP=$(date +%s)
cleanup; trap - EXIT
log "session $FOCUS: ended after $((STOP - START)) s, exit code $RC"

# Claude Code's own session logs (main agent and subagents) hold the final token usage.
mapfile -t SLOGS < <(find "$RUN/home/.claude/projects" -name '*.jsonl' 2>/dev/null | sort)
rm -rf "$OUT/claude_logs"; mkdir -p "$OUT/claude_logs"
for f in "${SLOGS[@]}"; do
  rel=${f#"$RUN/home/.claude/projects/"}; mkdir -p "$OUT/claude_logs/$(dirname -- "$rel")"; cp "$f" "$OUT/claude_logs/$rel"
done

# The key is visible inside the sandbox; make sure it never lands in the record.
find "$OUT" -type f \( -name '*.jsonl' -o -name '*.log' \) -exec sed -i "s|$ANTHROPIC_API_KEY|[REDACTED]|g" {} +

# Full history of the agent's solver repository.
rm -f "$OUT/solver.bundle"
if git -C "$RUN/workspace/solver" rev-parse -q --verify HEAD >/dev/null; then
  git -C "$RUN/workspace/solver" bundle create "$OUT/solver.bundle" --all 2>/dev/null
  NCOMMITS=$(git -C "$RUN/workspace/solver" rev-list --count --all)
else
  NCOMMITS=0
fi

python3 "$HARNESS/session_stats.py" --transcript "$OUT/transcript.jsonl" --egress "$OUT/egress.log" \
  --focus "$FOCUS" --start "$START" --stop "$STOP" --exit-code "$RC" --commits "$NCOMMITS" \
  --config "$STUDY_ROOT/config/versions.txt" --out "$OUT/session.json" --budget-cap "$MAX_BUDGET_USD" \
  --session-logs $(find "$OUT/claude_logs" -name '*.jsonl' | sort)
log "session $FOCUS: $NCOMMITS commits; record in $OUT"
