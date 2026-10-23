#!/bin/bash
# Hardware calibration: rerun the open-source SDU-IMADA finalist on this machine under the
# same conditions as the evaluation (hidden instances, EVAL_SEEDS, TIME_LIMIT, EVAL_SLOTS),
# so its results here can be set against its published final-round results.
#
#   harness/calibrate.sh            writes results/calibration/
#
# The solver is built with its own Makefile at the pinned commit. Its time limit is set in
# src/config.h; the value found there is recorded in results/calibration/sdu_build.txt.
source "$(dirname "$0")/common.sh"
check_versions

SRC="$WORK/sdu-imada"
if [[ ! -d "$SRC/.git" ]]; then
  git clone -q "$SDU_REPO" "$SRC"
fi
git -C "$SRC" checkout -q "$SDU_COMMIT"
make -C "$SRC" -s clean >/dev/null 2>&1 || true
make -C "$SRC" -s -j4 >"$WORK/sdu-build.log" 2>&1 || die "SDU-IMADA build failed (see $WORK/sdu-build.log)"
mkdir -p "$WORK/eval/bin/sdu-imada"
cp "$SRC/build/main" "$WORK/eval/bin/sdu-imada/main"

OUT="$STUDY_ROOT/results/calibration"
mkdir -p "$OUT"
{ echo "repo: $SDU_REPO"; echo "commit: $SDU_COMMIT"; echo "built: $(date -Is) with g++ $(g++ -dumpfullversion)";
  echo "time/thread settings in src/config.h:"; grep -niE 'time|thread' "$SRC/src/config.h" || true; } >"$OUT/sdu_build.txt"

read -r -a IDS <<<"$HIDDEN_IDS"
read -r -a SEEDS <<<"$EVAL_SEEDS"
# SDU-IMADA's command line: main <instance> <seed> <output> [debug_level]; it stops on its own clock.
python3 "$HARNESS/evaluate.py" --solvers "sdu-imada=$WORK/eval/bin/sdu-imada/main::{instance} {seed} {solution}" \
  --instances "$STUDY_ROOT/hidden" --ids "${IDS[@]}" --seeds "${SEEDS[@]}" --slots "$EVAL_SLOTS" \
  --limit "$TIME_LIMIT" --out "$OUT" --scores "$OUT/scores.csv"
