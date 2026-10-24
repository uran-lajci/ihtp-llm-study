#!/bin/bash
# Experiment E4: each specialist's final solver on the 29 other public instances, seeds
# EVAL_SEEDS, TIME_LIMIT seconds (see EXPERIMENTS.md). The diagonal (a solver on its own
# instance) is not rerun: it is the final version's runs in E3.
#
#   harness/run_e4.sh --smoke   3 pairs, seed 1, 10 s; writes work/e4_smoke/ (not a result)
#   harness/run_e4.sh           the full experiment; writes results/e4/. Needs E3 to be complete.
#
# The final solver of a session is the last committed version that builds and is feasible on
# its focus instance in its E3 seed-1 run (the definition in the session prompt). If the last
# commit fails that test, earlier versions are tried in turn. results/e4/finals.csv records the
# choice. Resumable: rerun the same command after an interruption.
source "$(dirname "$0")/common.sh"
check_eval_env
lock_eval_slots
[[ -s "$WORK/eval_slots.txt" ]] || die "no evaluation slots for this machine; run harness/server_setup.sh first"
SLOTS=$(eval_slots)

"$HARNESS/build_versions.sh" "$(nproc)"

E3="$STUDY_ROOT/results/e3"
if [[ "${1:-}" == "--smoke" ]]; then
  OUT="$WORK/e4_smoke"; rm -rf "$OUT"; SEEDS=(1); LIMIT=10
  PICK='i01,i02 i15,i30 i30,i01'
  FINALS_FROM=versions          # E3 need not be finished for a smoke test
else
  OUT="$STUDY_ROOT/results/e4"; read -r -a SEEDS <<<"$EVAL_SEEDS"; LIMIT=$TIME_LIMIT
  PICK=''
  FINALS_FROM=e3
  [[ -s "$E3/pairs.csv" ]] || die "E3 has not been run on this machine (no $E3/pairs.csv)"
  read -r -a E3SEEDS <<<"$EVAL_SEEDS"
  WANT=$(( ($(wc -l <"$E3/pairs.csv") - 1) * ${#E3SEEDS[@]} ))
  HAVE=$(find "$E3/records" -name '*_s*.json' ! -name '*.partial.json' | wc -l)
  [[ $HAVE -eq $WANT ]] || die "E3 is not complete: $HAVE of $WANT runs recorded; finish it with harness/run_e3.sh"
fi
mkdir -p "$OUT"

python3 - "$STUDY_ROOT/solver_versions/versions.csv" "$E3" "$WORK/eval/versions" "$OUT" "$FINALS_FROM" "$PICK" <<'EOF'
import csv, json, pathlib, sys
versions_csv, e3, bindir, out, finals_from, pick = sys.argv[1:]
e3, out = pathlib.Path(e3), pathlib.Path(out)
built = {(r["instance"], r["version"]) for r in csv.DictReader(open(e3 / "builds.csv")) if r["built"] == "yes"}
by_inst = {}
for r in csv.DictReader(open(versions_csv)):
    by_inst.setdefault(r["instance"], []).append(r)

finals = {}
with open(out / "finals.csv", "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["instance", "version", "is_last_commit", "reason"])
    for inst, rows in sorted(by_inst.items()):
        rows.sort(key=lambda r: r["version"])
        if finals_from == "versions":
            v = next(r["version"] for r in rows if r["is_final"] == "yes")
            finals[inst] = v
            w.writerow([inst, v, v == rows[-1]["version"], "smoke test: final from versions.csv"])
            continue
        for r in reversed(rows):
            v = r["version"]
            if (inst, v) not in built:
                continue
            rec = e3 / "records" / f"{inst}-{v}" / f"{inst}_s1.json"
            if rec.exists() and json.loads(rec.read_text())["feasible"]:
                finals[inst] = v
                w.writerow([inst, v, v == rows[-1]["version"], "builds; feasible in E3 seed 1"])
                break
        else:
            w.writerow([inst, "", False, "no version builds and is feasible in E3 seed 1; infeasible on every instance"])

pick = [tuple(p.split(",")) for p in pick.split()]
with open(out / "pairs.csv", "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["solver", "binary", "instance"])
    for s in sorted(finals):
        for i in sorted(by_inst):
            if i != s and (not pick or (s, i) in pick):
                w.writerow([s, f"{bindir}/{s}/{finals[s]}/ihtp", i])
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
  log "smoke test OK: 3 runs recorded. Start the experiment (after E3) with: harness/run_e4.sh"
fi
