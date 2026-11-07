#!/bin/bash
# Experiment E5: the final generalist of each G session on all 30 public instances, seeds
# EVAL_SEEDS, TIME_LIMIT seconds (see EXPERIMENTS.md).
#
#   harness/run_e5.sh --smoke   the last commit of every G session on i01, i20 and i28, seed 1,
#                               10 s; writes work/e5_smoke/ (not a result)
#   harness/run_e5.sh           the full experiment; writes results/e5/
#
# Every commit of every G session is built first (build_general.sh -> builds.csv). The final
# generalist of a session is the last commit that builds and is feasible on all 30 public
# instances in its seed-1 run (select_general.py). Round 1 runs seed 1 of each session's last
# commit on all 30 instances. A session whose candidate is infeasible somewhere goes back one
# version, which runs seed 1 on all 30 in the next round, until a version qualifies. finals.csv
# records the choice and the final sources are copied to finals/gNN/. Then the remaining seeds
# of the final generalists run. All runs, including those of rejected candidates, are in
# scores.csv under the solver name gNN-vKK. Resumable: rerun the same command after an
# interruption.
source "$(dirname "$0")/common.sh"
check_eval_env
lock_eval_slots
[[ -s "$WORK/eval_slots.txt" ]] || die "no evaluation slots for this machine; run harness/server_setup.sh first"
SLOTS=$(eval_slots)
BINDIR="$WORK/eval/general"
INSTANCES=($INSTANCE_IDS)

if [[ "${1:-}" == "--smoke" ]]; then
  OUT="$WORK/e5_smoke"; rm -rf "$OUT"; SEEDS=(1); LIMIT=10
else
  OUT="$STUDY_ROOT/results/e5"; read -r -a SEEDS <<<"$EVAL_SEEDS"; LIMIT=$TIME_LIMIT
  [[ "${SEEDS[0]}" == "$SELECT_SEED" ]] || die "the selection uses seed $SELECT_SEED, which must be the first of EVAL_SEEDS"
fi
mkdir -p "$OUT"

"$HARNESS/build_general.sh" "$OUT/builds.csv" "$(nproc)"

{ echo "=== $(date -Is) ${1:-full}"; echo "host: $(hostname)"; echo "repo commit: $(git -C "$STUDY_ROOT" rev-parse HEAD)"
  echo "cpu: $(lscpu | sed -n 's/^Model name: *//p')"; echo "g++: $(g++ -dumpfullversion)"; echo "kernel: $(uname -r)"
  echo "slots: $SLOTS"; echo "limit: $LIMIT"; echo "seeds: ${SEEDS[*]}"
  echo "G versions: $(($(wc -l <"$OUT/builds.csv") - 1)), built: $(grep -c ',yes,[0-9a-f]*$' "$OUT/builds.csv")"
} >>"$OUT/run.log"

evaluate() {   # evaluate <pairs.csv> <seed>...
  python3 "$HARNESS/evaluate.py" --pairs "$1" --instances "$TEMPLATE/instances" --seeds "${@:2}" \
    --slots "$SLOTS" --limit "$LIMIT" --out "$OUT" --scores "$OUT/scores.csv" 2>&1 | tee -a "$OUT/run.log"
}

if [[ "${1:-}" == "--smoke" ]]; then
  python3 - "$OUT/builds.csv" "$BINDIR" "$OUT/pairs.csv" <<'EOF'
import csv, sys
builds, bindir, out = sys.argv[1:]
with open(out, "w", newline="") as f:
    w = csv.writer(f, lineterminator="\n")
    w.writerow(["solver", "binary", "instance"])
    for r in csv.DictReader(open(builds, newline="")):
        if r["is_last_commit"] == "yes" and r["built"] == "yes":
            for i in ("i01", "i20", "i28"):
                w.writerow([f'{r["session"]}-{r["version"]}', f'{bindir}/{r["session"]}/{r["version"]}/ihtp', i])
EOF
  echo "pairs: $(($(wc -l <"$OUT/pairs.csv") - 1))" >>"$OUT/run.log"
  evaluate "$OUT/pairs.csv" 1
  echo; cat "$OUT/scores.csv"
  n=$(($(wc -l <"$OUT/scores.csv") - 1))
  [[ $n -eq 30 ]] || die "smoke test: expected 30 runs, got $n"
  log "smoke test OK: 30 runs recorded. Start the experiment with: harness/run_e5.sh"
  exit 0
fi

# Selection rounds: seed-1 runs of the current candidates until every session has a final generalist
# (or none qualifies). A round that records nothing new stops the script instead of looping.
ROUND=0; PREV=""
while :; do
  N=$(python3 "$HARNESS/select_general.py" "$OUT/builds.csv" "$OUT" "$BINDIR" "${INSTANCES[@]}")
  [[ $N -eq 0 ]] && break
  CUR=$(sha256sum <"$OUT/round.csv")
  [[ "$CUR" != "$PREV" ]] || die "selection round $ROUND recorded no new run; see $OUT/run.log"
  PREV="$CUR"; ROUND=$((ROUND + 1))
  echo "selection round $ROUND: $N seed-1 runs ($(tail -n +2 "$OUT/round.csv" | cut -d, -f1 | sort -u | tr '\n' ' '))" | tee -a "$OUT/run.log"
  evaluate "$OUT/round.csv" "$SELECT_SEED"
done
echo "final generalists:" | tee -a "$OUT/run.log"; tee -a "$OUT/run.log" <"$OUT/finals.csv"
rm -rf "$OUT/finals"
tail -n +2 "$OUT/finals.csv" | while IFS=, read -r G V _; do
  [[ -n "$V" ]] || continue
  mkdir -p "$OUT/finals/$G"; cp -r "$BINDIR/$G/$V/src/solver/." "$OUT/finals/$G/"; rm -f "$OUT/finals/$G/ihtp"
done

echo "pairs: $(($(wc -l <"$OUT/pairs.csv") - 1)) final generalist x instance pairs" | tee -a "$OUT/run.log"
evaluate "$OUT/pairs.csv" "${SEEDS[@]}"
log "E5 finished: $(($(wc -l <"$OUT/scores.csv") - 1)) runs in $OUT/scores.csv"
