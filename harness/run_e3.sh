#!/bin/bash
# Experiment E3: every committed solver version on its own focus instance, seeds EVAL_SEEDS,
# TIME_LIMIT seconds, one run per evaluation slot (see EXPERIMENTS.md).
#
#   harness/run_e3.sh --smoke   3 versions, seed 1, 10 s; writes work/e3_smoke/ (not a result)
#   harness/run_e3.sh           the full experiment; writes results/e3/
#
# Resumable: rerun the same command after an interruption and finished runs are skipped.
# Run harness/server_setup.sh once on a new machine first.
source "$(dirname "$0")/common.sh"
check_eval_env
# Two copies would share the slots and halve every run's CPU time.
exec 9>"$WORK/e3.lock"
flock -n 9 || die "E3 is already running on this machine (another run_e3.sh holds $WORK/e3.lock)"
[[ -s "$WORK/eval_slots.txt" ]] || die "no evaluation slots for this machine; run harness/server_setup.sh first"
SLOTS=$(eval_slots)

"$HARNESS/build_versions.sh" "$(nproc)"

if [[ "${1:-}" == "--smoke" ]]; then
  OUT="$WORK/e3_smoke"; rm -rf "$OUT"; SEEDS=(1); LIMIT=10
  PICK='i01,v01 i15,v01 i30,v01'
else
  OUT="$STUDY_ROOT/results/e3"; read -r -a SEEDS <<<"$EVAL_SEEDS"; LIMIT=$TIME_LIMIT
  PICK=''
fi
mkdir -p "$OUT"

# One pair per built version: solver iNN-vKK on instance iNN.
python3 - "$STUDY_ROOT/results/e3/builds.csv" "$WORK/eval/versions" "$OUT/pairs.csv" "$PICK" <<'EOF'
import csv, sys
builds, bindir, out, pick = sys.argv[1:]
pick = {tuple(p.split(",")) for p in pick.split()}
with open(out, "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["solver", "binary", "instance"])
    for r in csv.DictReader(open(builds)):
        if r["built"] == "yes" and (not pick or (r["instance"], r["version"]) in pick):
            w.writerow([f'{r["instance"]}-{r["version"]}', f'{bindir}/{r["instance"]}/{r["version"]}/ihtp', r["instance"]])
EOF

{ echo "=== $(date -Is) ${1:-full}"; echo "host: $(hostname)"; echo "repo commit: $(git -C "$STUDY_ROOT" rev-parse HEAD)"
  echo "cpu: $(lscpu | sed -n 's/^Model name: *//p')"; echo "g++: $(g++ -dumpfullversion)"; echo "kernel: $(uname -r)"
  echo "slots: $SLOTS"; echo "limit: $LIMIT"; echo "seeds: ${SEEDS[*]}"; echo "pairs: $(($(wc -l <"$OUT/pairs.csv") - 1))"
} >>"$OUT/run.log"

python3 "$HARNESS/evaluate.py" --pairs "$OUT/pairs.csv" --instances "$TEMPLATE/instances" --seeds "${SEEDS[@]}" \
  --slots "$SLOTS" --limit "$LIMIT" --out "$OUT" --scores "$OUT/scores.csv" 2>&1 | tee -a "$OUT/run.log"

if [[ "${1:-}" == "--smoke" ]]; then
  echo; cat "$OUT/scores.csv"
  n=$(($(wc -l <"$OUT/scores.csv") - 1))
  [[ $n -eq 3 ]] || die "smoke test: expected 3 runs, got $n"
  log "smoke test OK: 3 runs recorded. Start the experiment with: harness/run_e3.sh"
fi
