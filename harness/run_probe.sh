#!/bin/bash
# Run one probe session (EXPERIMENTS.md, "Probes"). The probes ask why the agent chose its method; their
# solvers are not evaluated and are not part of the 40 solvers of the study.
#
#   harness/run_probe.sh disguise <aNN>   e.g. a03; a specialist session on the problem in disguise.
#                                         Workspace: workspace_disguised/ (harness/make_disguise.py), prompt
#                                         prompts/disguise_prompt.md, agent and sandbox exactly as in run_session.sh.
#                                         Writes probes/disguise/<aNN>/.
#   harness/run_probe.sh recall <rNN>     e.g. r01; the recall test: the model answers prompts/recall_prompt.md
#                                         from memory, without tools and with an empty workspace.
#                                         Writes probes/recall/<rNN>/.
#   IHTP_PREPARE_ONLY=1 harness/run_probe.sh ...   build the workspace under work/probes/ and stop; no session is started
#
# A disguise session is told that it has one hour, as the specialist sessions were, and is stopped after
# PROBE_SECONDS: only the method of its first committed versions is of interest, and in the 30 specialist
# sessions the first complete solver was committed within seven minutes.
# Requires ANTHROPIC_API_KEY (environment or .env), as run_session.sh.
source "$(dirname "$0")/common.sh"

KIND="${1:?usage: run_probe.sh disguise <aNN> | recall <rNN>}"
ID="${2:?usage: run_probe.sh disguise <aNN> | recall <rNN>}"
DISGUISED="$STUDY_ROOT/workspace_disguised"
case "$KIND" in
  disguise)
    [[ "$ID" =~ ^a(0[1-9]|[12][0-9]|30)$ ]] || die "unknown focus instance '$ID' (expected a01..a30)"
    [[ -s "$DISGUISED/instances/$ID.json" && -s "$DISGUISED/validator/validator.cc" && -s "$DISGUISED/problem/description.pdf" ]] \
      || die "workspace_disguised/ is incomplete; run harness/make_disguise.py --check"
    STOP_AFTER=$PROBE_SECONDS; BUDGET=$PROBE_BUDGET_USD; INIT="$HARNESS/session_init.sh"
    PROMPT_SRC="$STUDY_ROOT/prompts/disguise_prompt.md" ;;
  recall)
    [[ "$ID" =~ ^r[0-9][0-9]$ ]] || die "unknown recall session '$ID' (expected r01, r02, ...)"
    STOP_AFTER=$RECALL_SECONDS; BUDGET=$RECALL_BUDGET_USD; INIT="$HARNESS/probe_recall_init.sh"
    PROMPT_SRC="$STUDY_ROOT/prompts/recall_prompt.md" ;;
  *) die "unknown kind '$KIND' (expected disguise or recall)" ;;
esac
OUT="$STUDY_ROOT/probes/$KIND/$ID"
RUN="$WORK/probes/$KIND/$ID"
[[ -e "$OUT/transcript.jsonl" ]] && die "$OUT already has a session; a rerun is a deviation (move the old one away by hand if intended)"

lock_eval_slots
if [[ -z "${ANTHROPIC_API_KEY:-}" && -f "$STUDY_ROOT/.env" ]]; then
  ANTHROPIC_API_KEY=$(sed -n -E "s/^[[:space:]]*(export[[:space:]]+)?ANTHROPIC_API_KEY=[[:space:]]*[\"']?([^\"'[:space:]]+).*/\2/p" "$STUDY_ROOT/.env" | tail -1)
fi
if [[ "${IHTP_PREPARE_ONLY:-0}" != 1 ]]; then
  [[ -n "${ANTHROPIC_API_KEY:-}" ]] || die "ANTHROPIC_API_KEY is not set (environment or $STUDY_ROOT/.env)"
  check_versions
fi

# Fresh workspace, home and runtime directories.
rm -rf "$RUN"; mkdir -p "$RUN/home" "$RUN/egress" "$RUN/secret"
if [[ "$KIND" == disguise ]]; then
  cp -a "$DISGUISED" "$RUN/workspace"
  rm -f "$RUN/workspace/solver/.gitkeep"
else
  mkdir -p "$RUN/workspace"
fi
cat >"$RUN/home/.gitconfig" <<'EOF'
[user]
	name = agent
	email = agent@probe.invalid
[init]
	defaultBranch = main
[safe]
	directory = *
EOF
[[ "$KIND" == disguise ]] && HOME="$RUN/home" git -C "$RUN/workspace/solver" init -q

START=$(date +%s)
fmt() { date -d "@$1" '+%Y-%m-%d %H:%M:%S %Z'; }
# The prompt of a disguise session states the hour of a specialist session (SESSION_SECONDS).
sed -e "s/{FOCUS}/$ID/g" -e "s/{START_TIME}/$(fmt "$START")/" -e "s/{END_TIME}/$(fmt "$((START + SESSION_SECONDS))")/" \
  "$PROMPT_SRC" >"$RUN/prompt.md"
if [[ "${IHTP_PREPARE_ONLY:-0}" == 1 ]]; then
  log "probe $KIND $ID: workspace prepared in $RUN; no session started"
  exit 0
fi
mkdir -p "$OUT"
cp "$RUN/prompt.md" "$OUT/prompt.md"
( umask 077; printf '%s' "$ANTHROPIC_API_KEY" >"$RUN/secret/api_key" )

# Host side of the egress path.
read -r -a ALLOW <<<"$API_ALLOWED_HOSTS"
python3 "$HARNESS/api_proxy.py" serve --socket "$RUN/egress/proxy.sock" --allow "${ALLOW[@]}" --log "$OUT/egress.log" 9>&- &
PROXY_PID=$!
UNIT="probe-$KIND-$ID-$$"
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
  --ro-bind "$INIT" /opt/harness/session_init.sh
  --ro-bind "$HARNESS/agent_settings.json" /opt/harness/agent_settings.json
  --ro-bind "$RUN/prompt.md" /opt/harness/prompt.md
  --setenv HOME /home/agent --setenv USER agent --setenv SHELL /bin/bash --setenv TERM dumb
  --ro-bind "$RUN/secret/api_key" /run/secrets/api_key
  --setenv HTTPS_PROXY http://127.0.0.1:3128 --setenv HTTP_PROXY http://127.0.0.1:3128
  --setenv NO_PROXY localhost,127.0.0.1
  $([[ "$REFUSAL_FALLBACK" == off ]] && echo --setenv CLAUDE_CODE_DISABLE_REFUSAL_FALLBACK 1)
  --setenv MODEL "$MODEL" --setenv EFFORT "$EFFORT" --setenv MAX_BUDGET_USD "$BUDGET"
  --chdir /workspace
  /bin/bash /opt/harness/session_init.sh)

log "probe $KIND $ID: start $(fmt "$START"), hard stop $(fmt "$((START + STOP_AFTER))"), budget \$$BUDGET"
set +e
timeout --signal=TERM --kill-after=30 "$STOP_AFTER" \
  systemd-run --user --scope -q --unit="$UNIT" --description="probe $KIND $ID" -p MemoryMax="$SESSION_MEMORY" -p MemorySwapMax=0 \
  taskset -c "$SESSION_CPUS" "${SANDBOX[@]}" \
  >"$OUT/transcript.jsonl" 2>"$OUT/claude_stderr.log" 9>&-
RC=$?
set -e
STOP=$(date +%s)
cleanup; trap - EXIT
log "probe $KIND $ID: ended after $((STOP - START)) s, exit code $RC"

mapfile -t SLOGS < <(find "$RUN/home/.claude/projects" -name '*.jsonl' 2>/dev/null | sort)
rm -rf "$OUT/claude_logs"; mkdir -p "$OUT/claude_logs"
for f in "${SLOGS[@]}"; do
  rel=${f#"$RUN/home/.claude/projects/"}; mkdir -p "$OUT/claude_logs/$(dirname -- "$rel")"; cp "$f" "$OUT/claude_logs/$rel"
done
# The key is visible inside the sandbox; make sure it never lands in the record.
find "$OUT" -type f \( -name '*.jsonl' -o -name '*.log' \) -exec sed -i "s|$ANTHROPIC_API_KEY|[REDACTED]|g" {} +

NCOMMITS=0
rm -f "$OUT/solver.bundle"
if [[ "$KIND" == disguise ]] && git -C "$RUN/workspace/solver" rev-parse -q --verify HEAD >/dev/null; then
  git -C "$RUN/workspace/solver" bundle create "$OUT/solver.bundle" --all 2>/dev/null
  NCOMMITS=$(git -C "$RUN/workspace/solver" rev-list --count --all)
fi
python3 "$HARNESS/session_stats.py" --transcript "$OUT/transcript.jsonl" --egress "$OUT/egress.log" \
  --focus "$KIND/$ID" --start "$START" --stop "$STOP" --exit-code "$RC" --commits "$NCOMMITS" \
  --config "$STUDY_ROOT/config/versions.txt" --out "$OUT/session.json" --budget-cap "$BUDGET" \
  --session-logs $(find "$OUT/claude_logs" -name '*.jsonl' | sort)
log "probe $KIND $ID: $NCOMMITS commits; record in $OUT"
