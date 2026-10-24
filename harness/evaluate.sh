#!/bin/bash
# Run all final solvers on the hidden instances.
#
#   harness/evaluate.sh                    main evaluation; refuses to start until all 30 sessions
#                                          have a final selection and a completed code review
#   harness/evaluate.sh --pilot i30 [...]  pilot on the named solvers only; writes results/pilot/,
#                                          never results/scores.csv. Running it is a protocol
#                                          deviation and must be reported as such.
#
# Every solver x hidden instance x seed in EVAL_SEEDS runs for TIME_LIMIT seconds on its own
# EVAL_SLOTS cpuset. Resumable: rerun the same command to continue after an interruption.
source "$(dirname "$0")/common.sh"

PILOT=0
if [[ "${1:-}" == "--pilot" ]]; then
  PILOT=1; shift
  [[ $# -ge 1 ]] || die "usage: evaluate.sh --pilot <focus> [...]"
  FOCI=("$@")
  OUT="$STUDY_ROOT/results/pilot"
else
  read -r -a FOCI <<<"$INSTANCE_IDS"
  OUT="$STUDY_ROOT/results"
fi
check_eval_env

SPECS=()
for F in "${FOCI[@]}"; do
  valid_focus "$F"
  FINAL="$STUDY_ROOT/sessions/$F/final"
  [[ -f "$FINAL/selection.json" ]] || die "$F has no final selection yet"
  if grep -q '"no_solver"' "$FINAL/selection.json"; then
    log "$F: no solver; counts as infeasible on every hidden instance"; continue
  fi
  if [[ $PILOT -eq 0 ]]; then
    grep -qE '^Verdict: (PASS|FAIL)' "$FINAL/code_review.md" || die "$F: code review not completed"
    grep -q '^Verdict: FAIL' "$FINAL/code_review.md" && { log "$F: excluded by code review"; continue; }
  fi
  B="$WORK/eval/bin/$F"; rm -rf "$B"; mkdir -p "$B/src"
  cp -r "$FINAL/source" "$B/src/solver"
  build_solver "$B/src" "$B/build.log" || die "$F: final solver no longer builds (see $B/build.log)"
  cp "$B/src/solver/ihtp" "$B/ihtp"
  SPECS+=("$F=$B/ihtp")
done
[[ ${#SPECS[@]} -gt 0 ]] || die "nothing to evaluate"

read -r -a IDS <<<"$HIDDEN_IDS"
read -r -a SEEDS <<<"$EVAL_SEEDS"
mkdir -p "$OUT"
{ date -Is; echo "solvers: ${SPECS[*]}"; echo "slots: $(eval_slots)"; echo "limit: $TIME_LIMIT"; } >>"$OUT/evaluation_runs.log"
python3 "$HARNESS/evaluate.py" --solvers "${SPECS[@]}" --instances "$STUDY_ROOT/hidden" --ids "${IDS[@]}" \
  --seeds "${SEEDS[@]}" --slots "$(eval_slots)" --limit "$TIME_LIMIT" --out "$OUT" --scores "$OUT/scores.csv"
