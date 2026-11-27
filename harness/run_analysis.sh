#!/bin/bash
# Run one analysis session (EXPERIMENTS.md, A1, AG, A2 and L): the study's agent, in the same sandbox
# as the development sessions, codes a development session or a paper with the shared codebook.
#
#   harness/run_analysis.sh a1 i30            one specialist session; writes analysis/a1/i30/
#   harness/run_analysis.sh ag g03            one generalist session; writes analysis/ag/g03/
#   harness/run_analysis.sh lpaper <key>      one paper (keys in literature/papers_index.csv)
#   harness/run_analysis.sh a2 all            all 30 sessions together (needs every A1 output)
#   harness/run_analysis.sh lsynth all        literature vs agent (needs the L outputs and A2)
#   harness/run_analysis.sh --rep 2 a1 i07    repeat for the agreement check; writes analysis/a1/i07.r2/
#   IHTP_CODEBOOK=<file> harness/run_analysis.sh ...   use another codebook file (repeats use the one the originals saw)
#   IHTP_PREPARE_ONLY=1 harness/run_analysis.sh ...    build the workspace under work/analysis/ and stop; no session is started
#
# The workspace holds only the inputs of that kind (below) and the codebook; the agent writes its
# results to output/, which is checked with harness/check_analysis.py. Time and budget limits are
# ANALYSIS_SECONDS and ANALYSIS_BUDGET_USD. Requires ANTHROPIC_API_KEY, as run_session.sh.
source "$(dirname "$0")/common.sh"

REP=""
[[ "${1:-}" == "--rep" ]] && { REP=".r$2"; shift 2; }
KIND="${1:?usage: run_analysis.sh [--rep N] a1|ag|a2|lpaper|lsynth <id>}"
ID="${2:?missing id}"
OUT="$STUDY_ROOT/analysis/$KIND/$ID$REP"
RUN="$WORK/analysis/$KIND/$ID$REP"
[[ -e "$OUT/transcript.jsonl" ]] && die "$OUT already has a session; a rerun is a deviation (move the old one away by hand if intended)"
if [[ -z "${ANTHROPIC_API_KEY:-}" && -f "$STUDY_ROOT/.env" ]]; then
  ANTHROPIC_API_KEY=$(sed -n -E "s/^[[:space:]]*(export[[:space:]]+)?ANTHROPIC_API_KEY=[[:space:]]*[\"']?([^\"'[:space:]]+).*/\2/p" "$STUDY_ROOT/.env" | tail -1)
fi
[[ -n "${ANTHROPIC_API_KEY:-}" ]] || die "ANTHROPIC_API_KEY is not set (environment or $STUDY_ROOT/.env)"
check_versions
command -v pdftotext >/dev/null || die "pdftotext is required (poppler-utils)"

rm -rf "$RUN"; mkdir -p "$RUN/home" "$RUN/secret" "$RUN/workspace/output" "$OUT"
# The proxy socket lives in a short path: a Unix socket path may not exceed 107 characters.
EGRESS=$(mktemp -d "${TMPDIR:-/tmp}/ihtp-egress.XXXXXX")
( umask 077; printf '%s' "$ANTHROPIC_API_KEY" >"$RUN/secret/api_key" )
W="$RUN/workspace"
python3 "$HARNESS/check_analysis.py" codebook >"$W/codebook.md"
cp "$W/codebook.md" "$OUT/codebook.md"     # the codebook this session saw
problem() { mkdir -p "$W/problem"; cp "$TEMPLATE/problem/ihtp_description.pdf" "$W/problem/"; pdftotext -layout "$W/problem/ihtp_description.pdf" "$W/problem/ihtp_description.txt"; }

case "$KIND" in
  a1)
    valid_focus "$ID"
    S="$STUDY_ROOT/sessions/$ID"
    mkdir -p "$W/session" "$W/versions/diffs"
    cp "$S/prompt.md" "$W/session/prompt.md"
    python3 "$HARNESS/transcript_text.py" "$S" --max-result 3000 >"$W/session/log.md"
    cp "$(find "$S/claude_logs" -name '*.jsonl' -printf '%d %p\n' | sort -n | head -1 | cut -d' ' -f2-)" "$W/session/log.jsonl"
    cp "$STUDY_ROOT/solver_versions/$ID"/v*.cpp "$W/versions/"
    python3 - "$STUDY_ROOT/solver_versions/versions.csv" "$S/session.json" "$ID" "$W/versions/versions.csv" <<'EOF'
import csv, datetime, json, sys
vcsv, sjson, inst, out = sys.argv[1:]
start = json.load(open(sjson))["start_unix"]
with open(out, "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["version", "commit", "minute", "message"])
    for r in csv.DictReader(open(vcsv)):
        if r["instance"] == inst:
            t = datetime.datetime.strptime(r["commit_time"], "%Y-%m-%d %H:%M:%S").timestamp()   # local time, as recorded
            w.writerow([r["version"], r["commit"], f"{(t - start) / 60:.1f}", r["message"]])
EOF
    mapfile -t VS < <(ls "$W/versions"/v*.cpp | sort)
    for ((k = 1; k < ${#VS[@]}; k++)); do
      a=$(basename "${VS[k-1]}" .cpp); b=$(basename "${VS[k]}" .cpp)
      diff -u "${VS[k-1]}" "${VS[k]}" --label "$a.cpp" --label "$b.cpp" >"$W/versions/diffs/$a-$b.diff" || true
    done
    problem ;;
  ag)
    valid_general "$ID"
    S="$STUDY_ROOT/sessions/$ID"
    mkdir -p "$W/session" "$W/versions/diffs" "$W/reference"
    cp "$S/prompt.md" "$W/session/prompt.md"
    python3 "$HARNESS/transcript_text.py" "$S" --max-result 3000 >"$W/session/log.md"
    cp "$(find "$S/claude_logs" -name '*.jsonl' -printf '%d %p\n' | sort -n | head -1 | cut -d' ' -f2-)" "$W/session/log.jsonl"
    # The reference solvers are the files the generalist session received (checked against its record).
    ( cd "$STUDY_ROOT/general_reference" && grep ' solvers/' "$S/reference.sha256" | sha256sum -c --quiet - ) \
      || die "general_reference/solvers differs from what session $ID received (sessions/$ID/reference.sha256)"
    cp -r "$STUDY_ROOT/general_reference/solvers" "$W/reference/solvers"
    # Every committed version, from the session's repository, numbered as in config/solver_versions.csv.
    git clone -q "$S/solver.bundle" "$RUN/repo"
    python3 - "$STUDY_ROOT/config/solver_versions.csv" "$S/session.json" "$ID" "$RUN/repo" "$W/versions" <<'EOF'
import csv, json, pathlib, subprocess, sys
vcsv, sjson, ses, repo, out = sys.argv[1:]
git = lambda *a: subprocess.run(["git", "-C", repo, *a], capture_output=True, text=True, check=True).stdout
start = json.load(open(sjson))["start_unix"]
rows = [r for r in csv.DictReader(open(vcsv)) if r["session"] == ses]
assert rows, f"no versions of {ses} in {vcsv}"
with open(pathlib.Path(out) / "versions.csv", "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["version", "commit", "minute", "message"])
    for r in rows:
        cpp = [n for n in git("ls-tree", "-r", "--name-only", r["commit"]).split("\n") if n.endswith(".cpp")]
        assert len(cpp) == 1, f"{ses} {r['version']}: expected one .cpp file, found {cpp}"
        (pathlib.Path(out) / f"{r['version']}.cpp").write_text(git("show", f"{r['commit']}:{cpp[0]}"))
        t, msg = git("log", "-1", "--format=%ct%x09%s", r["commit"]).rstrip("\n").split("\t", 1)
        w.writerow([r["version"], r["commit"], f"{(int(t) - start) / 60:.1f}", msg])
EOF
    rm -rf "$RUN/repo"
    mapfile -t VS < <(ls "$W/versions"/v*.cpp | sort)
    for ((k = 1; k < ${#VS[@]}; k++)); do
      a=$(basename "${VS[k-1]}" .cpp); b=$(basename "${VS[k]}" .cpp)
      diff -u "${VS[k-1]}" "${VS[k]}" --label "$a.cpp" --label "$b.cpp" >"$W/versions/diffs/$a-$b.diff" || true
    done
    problem ;;
  lpaper)
    FILE=$(python3 -c 'import csv,sys; print(next((r["file"] for r in csv.DictReader(open(sys.argv[1])) if r["key"] == sys.argv[2]), ""))' \
      "$STUDY_ROOT/literature/papers_index.csv" "$ID")
    [[ -n "$FILE" ]] || die "unknown paper key $ID (see literature/papers_index.csv)"
    mkdir -p "$W/paper"
    cp "$PAPERS_DIR/$FILE" "$W/paper/paper.pdf"
    pdftotext -layout "$W/paper/paper.pdf" "$W/paper/paper.txt"
    problem ;;
  a2)
    mkdir -p "$W/sessions" "$W/solvers" "$W/instances"
    for F in $INSTANCE_IDS; do
      [[ -d "$STUDY_ROOT/analysis/a1/$F/output" ]] || die "A1 output missing for $F"
      cp -r "$STUDY_ROOT/analysis/a1/$F/output" "$W/sessions/$F"
      cp "$STUDY_ROOT/solvers/$F.cpp" "$W/solvers/"
    done
    cp "$TEMPLATE/instances"/*.json "$W/instances/" ;;
  lsynth)
    mkdir -p "$W/literature" "$W/llm/solvers"
    while IFS=$'\t' read -r KEY FILE; do
      [[ -d "$STUDY_ROOT/analysis/lpaper/$KEY/output" ]] || die "L output missing for $KEY"
      cp -r "$STUDY_ROOT/analysis/lpaper/$KEY/output" "$W/literature/$KEY"
      pdftotext -layout "$PAPERS_DIR/$FILE" "$W/literature/$KEY/paper.txt"
    done < <(python3 -c 'import csv,sys; [print(r["key"], r["file"], sep="\t") for r in csv.DictReader(open(sys.argv[1]))]' \
               "$STUDY_ROOT/literature/papers_index.csv")
    [[ -d "$STUDY_ROOT/analysis/a2/all/output" ]] || die "A2 output missing"
    cp "$STUDY_ROOT/analysis/a2/all/output"/* "$W/llm/"
    cp "$STUDY_ROOT/results/analysis/version_features.csv" "$W/llm/"
    cp "$STUDY_ROOT/solvers"/i??.cpp "$W/llm/solvers/" ;;
  *) die "unknown kind $KIND" ;;
esac
if [[ "${IHTP_PREPARE_ONLY:-0}" == 1 ]]; then
  rm -f "$RUN/secret/api_key" "$OUT/codebook.md"; rmdir "$EGRESS"; rmdir "$OUT" 2>/dev/null || true
  log "workspace prepared in $W; no session started"
  exit 0
fi

START=$(date +%s)
END=$((START + ANALYSIS_SECONDS))
fmt() { date -d "@$1" '+%Y-%m-%d %H:%M:%S %Z'; }
sed -e "s/{ID}/$ID/g" -e "s/{MINUTES}/$((ANALYSIS_SECONDS / 60))/" -e "s/{END_TIME}/$(fmt "$END")/" \
  "$STUDY_ROOT/prompts/analysis_$KIND.md" >"$RUN/prompt.md"
cp "$RUN/prompt.md" "$OUT/prompt.md"
MAX_BUDGET_USD=$ANALYSIS_BUDGET_USD

read -r -a ALLOW <<<"$API_ALLOWED_HOSTS"
python3 "$HARNESS/api_proxy.py" serve --socket "$EGRESS/proxy.sock" --allow "${ALLOW[@]}" --log "$OUT/egress.log" &
PROXY_PID=$!
UNIT="ihtp-analysis-$KIND-$$"
cleanup() { kill "$PROXY_PID" 2>/dev/null || true; systemctl --user stop "$UNIT.scope" 2>/dev/null || true; rm -f "$RUN/secret/api_key"; rm -rf "$EGRESS"; }
trap cleanup EXIT
for _ in $(seq 50); do [[ -S "$EGRESS/proxy.sock" ]] && break; sleep 0.1; done
[[ -S "$EGRESS/proxy.sock" ]] || die "the egress proxy did not start (see $OUT/egress.log)"

mapfile -t BASE < <(sandbox_base_args)
SANDBOX=(bwrap "${BASE[@]}"
  --bind "$W" /workspace
  --bind "$RUN/home" /home/agent
  --bind "$EGRESS" /run/egress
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

log "analysis $KIND $ID$REP: start $(fmt "$START"), hard stop $(fmt "$END"), budget \$$MAX_BUDGET_USD"
set +e
timeout --signal=TERM --kill-after=30 "$ANALYSIS_SECONDS" \
  systemd-run --user --scope -q --unit="$UNIT" --description="ihtp analysis $KIND $ID" -p MemoryMax="$SESSION_MEMORY" -p MemorySwapMax=0 \
  taskset -c "$SESSION_CPUS" "${SANDBOX[@]}" \
  >"$OUT/transcript.jsonl" 2>"$OUT/claude_stderr.log"
RC=$?
set -e
STOP=$(date +%s)
cleanup; trap - EXIT
log "analysis $KIND $ID$REP: ended after $((STOP - START)) s, exit code $RC"

mapfile -t SLOGS < <(find "$RUN/home/.claude/projects" -name '*.jsonl' 2>/dev/null | sort)
rm -rf "$OUT/claude_logs" "$OUT/output"; mkdir -p "$OUT/claude_logs"
for f in "${SLOGS[@]}"; do
  rel=${f#"$RUN/home/.claude/projects/"}; mkdir -p "$OUT/claude_logs/$(dirname -- "$rel")"; cp "$f" "$OUT/claude_logs/$rel"
done
cp -r "$W/output" "$OUT/output"
find "$OUT" -type f -exec sed -i "s|$ANTHROPIC_API_KEY|[REDACTED]|g" {} +

python3 "$HARNESS/session_stats.py" --transcript "$OUT/transcript.jsonl" --egress "$OUT/egress.log" \
  --focus "$KIND/$ID$REP" --start "$START" --stop "$STOP" --exit-code "$RC" --commits 0 \
  --config "$STUDY_ROOT/config/versions.txt" --out "$OUT/session.json" --budget-cap "$MAX_BUDGET_USD" \
  --session-logs $(find "$OUT/claude_logs" -name '*.jsonl' | sort)
if [[ "$KIND" == a1 || "$KIND" == ag || "$KIND" == lpaper ]]; then
  python3 "$HARNESS/check_analysis.py" check "$KIND" "$OUT" || log "output does not pass the codebook check (see above)"
fi
log "analysis $KIND $ID$REP: record in $OUT"
