#!/bin/bash
# The main experiment on one evaluation server (EXPERIMENTS.md; step by step in SETUP.md).
#
# Every server runs the solvers on its own instances (config/assignment.csv: 5 public and 5
# hidden instances per server). The stages are separate commands; none starts the next one.
#
#   harness/run_main.sh speed     fixed-work benchmark on every slot, alone and together (about 5 min)
#   harness/run_main.sh smoke     builds the 40 candidate solvers and runs each for 10 s on two of
#                                 this server's public instances; writes work/main_smoke/ (not a result)
#   harness/run_main.sh select    seed 1 of the candidates (config/solvers.csv) on this server's
#                                 public instances: 200 runs, about 17 h with two slots
#   harness/run_main.sh main      all remaining runs of the final solvers (config/solvers_final.csv):
#                                 seeds 1-10 on this server's public and hidden instances;
#                                 3,800 runs, about 13.5 days with two slots
#   harness/run_main.sh status    progress of select and main on this server
#   harness/run_main.sh pack      puts results/main/<SERVER>/ into work/ihtp-main-<SERVER>.tar.gz
#
# select and main are resumable: after an interruption, run the same command again. A run that
# was cut off has no record and is redone. With --redo-disturbed (select or main), runs in which
# other processes used more than DISTURBED_CPU_SECONDS of CPU time on the run's cores are
# moved to results/main/<SERVER>/disturbed/ and run again.
#
# Results: results/main/<SERVER>/ with run.log, builds_select.csv, builds.csv, select_pairs.csv,
# main_pairs.csv, scores.csv (one row per run, in the order they finished), records/ and solutions/.
source "$(dirname "$0")/common.sh"

STAGE="${1:-}"
REDO=0; [[ "${2:-}" == "--redo-disturbed" ]] && REDO=1
case "$STAGE" in
  speed|smoke|select|main|status|pack) ;;
  *) sed -n '2,24p' "$0" | sed 's/^# \{0,1\}//' >&2; exit 1 ;;
esac

SERVER=$(server_name)
ASSIGN="$STUDY_ROOT/config/assignment.csv"
[[ -s "$ASSIGN" ]] || die "$ASSIGN not found"
mapfile -t PUBLIC < <(awk -F, -v s="$SERVER" '$1 == s && $3 == "public" { print $2 }' "$ASSIGN")
mapfile -t HIDDEN < <(awk -F, -v s="$SERVER" '$1 == s && $3 == "hidden" { print $2 }' "$ASSIGN")
[[ ${#PUBLIC[@]} -gt 0 ]] ||
  die "server '$SERVER' is not in config/assignment.csv (servers: $(awk -F, 'NR > 1 { print $1 }' "$ASSIGN" | sort -u | tr '\n' ' ')). If the host name differs, put IHTP_SERVER=<NAME> in front of the command"
OUT="$STUDY_ROOT/results/main/$SERVER"
INST="$WORK/main_instances"
read -r -a SEEDS <<<"$EVAL_SEEDS"

# status <pairs.csv> <seeds...>: counts the records of a stage
stage_status() {
  python3 - "$OUT" "$DISTURBED_CPU_SECONDS" "$TIME_LIMIT" "$(tr ';' '\n' <<<"$(eval_slots)" | grep -c .)" "$@" <<'EOF'
import csv, json, pathlib, sys
out, limit_s, tlimit, nslots, name, pairs = pathlib.Path(sys.argv[1]), float(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), sys.argv[5], sys.argv[6]
seeds = sys.argv[7:]
if not pathlib.Path(pairs).exists():
    print(f"{name}: not started"); sys.exit()
want = [(r["solver"], r["instance"], s) for r in csv.DictReader(open(pairs, newline="")) for s in seeds]
done = infeasible = disturbed = over = 0
for solver, inst, seed in want:
    p = out / "records" / solver / f"{inst}_s{seed}.json"
    if p.exists():
        r = json.loads(p.read_text()); done += 1
        infeasible += not r["feasible"]; over += bool(r["over_time_limit"])
        disturbed += (r.get("foreign_cpu_s") or 0) > limit_s
left = len(want) - done
print(f"{name}: {done} of {len(want)} runs recorded, {left} to go (about {left * (tlimit + 10) / nslots / 3600:.1f} h on {nslots} slot(s)); "
      f"infeasible {infeasible}, over the time limit {over}, disturbed {disturbed}")
EOF
}

if [[ "$STAGE" == status ]]; then
  echo "server $SERVER: public ${PUBLIC[*]}; hidden ${HIDDEN[*]}"
  stage_status select "$OUT/select_pairs.csv" "$SELECT_SEED"
  stage_status main "$OUT/main_pairs.csv" "${SEEDS[@]}"
  if [[ -s "$OUT/run.log" ]]; then echo "last lines of run.log:"; tail -n 3 "$OUT/run.log"; fi
  mkdir -p "$WORK"; flock -n "$WORK/eval.lock" true 2>/dev/null && echo "no experiment is running now" || echo "an experiment is running now"
  exit 0
fi

if [[ "$STAGE" == pack ]]; then
  [[ -d "$OUT" ]] || die "no results in $OUT yet"
  TAR="$WORK/ihtp-main-$SERVER.tar.gz"
  tar -czf "$TAR" -C "$STUDY_ROOT" "results/main/$SERVER"
  log "packed $(du -h "$TAR" | cut -f1): $TAR"
  log "copy it to the laptop and unpack it in the study folder: tar -xzf ihtp-main-$SERVER.tar.gz"
  exit 0
fi

check_eval_env
lock_eval_slots
[[ -s "$WORK/eval_slots.txt" ]] || die "no evaluation slots for this machine; run harness/server_setup.sh first"
SLOTS=$(eval_slots)
mapfile -t SLOT < <(tr ';' '\n' <<<"$SLOTS")

run_header() {   # run_header <stage> <limit> <seeds...>
  { echo "=== $(date -Is) $1"; echo "server: $SERVER (host $(hostname))"
    echo "repo commit: $(git -C "$STUDY_ROOT" rev-parse HEAD)$([[ -n "$(git -C "$STUDY_ROOT" status --porcelain --untracked-files=no)" ]] && echo " (with local changes)")"
    echo "cpu: $(lscpu | sed -n 's/^Model name: *//p'), $(nproc) hardware threads"; echo "g++: $(g++ -dumpfullversion)"
    echo "kernel: $(uname -r)"; echo "slots: $SLOTS"; echo "limit: $2"; echo "seeds: ${*:3}"
    echo "instances: ${PUBLIC[*]} ${HIDDEN[*]}"
  } >>"$OUT/run.log"
}

# make_pairs <builds.csv> <pairs.csv> <instances...>: the built solvers x the instances
make_pairs() {
  python3 - "$@" <<'EOF'
import csv, sys
builds, out, insts = sys.argv[1], sys.argv[2], sys.argv[3:]
with open(out, "w", newline="") as f:
    w = csv.writer(f, lineterminator="\n")
    w.writerow(["solver", "binary", "instance"])
    for r in csv.DictReader(open(builds, newline="")):
        if r["built"] == "yes":
            w.writerows([r["solver"], r["binary"], i] for i in insts)
EOF
}

link_instances() {   # link_instances <instance ids...>: one folder with this server's instances
  mkdir -p "$INST"
  local i src
  for i in "$@"; do
    if [[ "$i" == m* ]]; then src="$STUDY_ROOT/hidden/$i.json"; else src="$TEMPLATE/instances/$i.json"; fi
    [[ -f "$src" ]] || die "$src not found"
    ln -sfn "$src" "$INST/$i.json"
  done
}

evaluate() {   # evaluate <pairs.csv> <limit> <seeds...>
  python3 "$HARNESS/evaluate.py" --pairs "$1" --instances "$INST" --seeds "${@:3}" --slots "$SLOTS" \
    --limit "$2" --out "$OUT" --scores "$OUT/scores.csv" --shuffle "$ORDER_SEED" 2>&1 | tee -a "$OUT/run.log"
}

# Move the records of disturbed runs aside, so that the resume runs them again.
redo_disturbed() {
  python3 - "$OUT" "$DISTURBED_CPU_SECONDS" <<'EOF' | tee -a "$OUT/run.log"
import json, pathlib, shutil, sys
out, limit_s = pathlib.Path(sys.argv[1]), float(sys.argv[2])
n = 0
for p in sorted((out / "records").glob("*/*_s*.json")):
    if p.name.endswith(".partial.json"):
        continue
    r = json.loads(p.read_text())
    if (r.get("foreign_cpu_s") or 0) <= limit_s:
        continue
    k = 1
    while (dest := out / "disturbed" / p.parent.name / f"{p.stem}.{k}").exists():
        k += 1
    dest.mkdir(parents=True)
    for f in p.parent.glob(p.stem + ".*"):
        shutil.move(str(f), dest / f.name)
    sol = out / "solutions" / p.parent.name / p.name
    if sol.exists():
        shutil.move(str(sol), dest / "solution.json")
    print(f"disturbed, to be redone: {p.parent.name} {p.stem} (other processes used {r['foreign_cpu_s']} s of CPU on its cores)")
    n += 1
print(f"{n} disturbed run(s) moved to {out / 'disturbed'}")
EOF
}

case "$STAGE" in
speed)
  mkdir -p "$OUT" "$WORK/bin"
  server_info >"$OUT/server_info.txt"
  BIN="$WORK/bin/speedcheck"
  g++ -O3 -std=c++20 -pthread "$HARNESS/speedcheck.cpp" -o "$BIN"
  CSV="$OUT/speed_check.csv"
  echo "host,mode,cpus,rep,seconds,checksum,gxx,kernel" >"$CSV"
  STEPS=1500
  one() {   # one <mode> <cpus> <rep>
    read -r SEC SUM < <(taskset -c "$2" "$BIN" 4 "$STEPS")
    echo "$SERVER,$1,\"$2\",$3,$SEC,$SUM,$(g++ -dumpfullversion),$(uname -r)" >>"$CSV"
    log "$1 cpus $2 rep $3: $SEC s"
  }
  log "each slot alone (${#SLOT[@]} slot(s), 3 repetitions)"
  for REP in 1 2 3; do for S in "${SLOT[@]}"; do one alone "$S" "$REP"; done; done
  if [[ ${#SLOT[@]} -gt 1 ]]; then
    log "all slots together (3 repetitions)"
    for REP in 1 2 3; do
      for S in "${SLOT[@]}"; do one together "$S" "$REP" & done
      wait
    done
  fi
  python3 - "$CSV" <<'EOF'
import csv, statistics as st, sys
rows = list(csv.DictReader(open(sys.argv[1], newline="")))
alone = [float(r["seconds"]) for r in rows if r["mode"] == "alone"]
tog = [float(r["seconds"]) for r in rows if r["mode"] == "together"]
print(f"alone:    mean {st.mean(alone):.2f} s (min {min(alone):.2f}, max {max(alone):.2f})")
if tog:
    print(f"together: mean {st.mean(tog):.2f} s (min {min(tog):.2f}, max {max(tog):.2f}); {100 * (st.mean(tog) / st.mean(alone) - 1):+.1f} % against alone")
print("checksums equal:", len({r["checksum"] for r in rows}) == 1)
EOF
  log "written: $CSV. Send this file's numbers back before the next stage (SETUP.md)."
  ;;

smoke)
  OUT="$WORK/main_smoke"; rm -rf "$OUT"; mkdir -p "$OUT"
  [[ -s "$STUDY_ROOT/config/solvers.csv" ]] || die "config/solvers.csv not found"
  "$HARNESS/build_main.sh" "$STUDY_ROOT/config/solvers.csv" "$OUT/builds.csv" 4
  PICK=("${PUBLIC[0]}" "${PUBLIC[-1]}")
  link_instances "${PICK[@]}"
  make_pairs "$OUT/builds.csv" "$OUT/pairs.csv" "${PICK[@]}"
  run_header smoke 10 1
  evaluate "$OUT/pairs.csv" 10 1 || true
  WANT=$(($(wc -l <"$OUT/pairs.csv") - 1)); HAVE=$(($(wc -l <"$OUT/scores.csv") - 1))
  NOT_BUILT=$(grep -c ',no,' "$OUT/builds.csv" || true)
  log "solvers built: $(grep -c ',yes,' "$OUT/builds.csv" || true) of $(($(wc -l <"$OUT/builds.csv") - 1)); runs recorded: $HAVE of $WANT; feasible after 10 s: $(grep -c ',True,' "$OUT/scores.csv" || true)"
  [[ "$NOT_BUILT" -eq 0 ]] || log "NOT BUILT: $(awk -F, '$6 == "no" { print $1 }' "$OUT/builds.csv" | tr '\n' ' ') (build logs under $WORK/eval/)"
  [[ $HAVE -eq $WANT && $WANT -gt 0 ]] || die "smoke test: $HAVE of $WANT runs recorded; see $OUT/run.log"
  log "smoke test OK on $SERVER. An infeasible result after 10 s is not a problem. Results in $OUT (not part of the study)."
  ;;

select)
  mkdir -p "$OUT"
  [[ -s "$STUDY_ROOT/config/solvers.csv" ]] || die "config/solvers.csv not found"
  "$HARNESS/build_main.sh" "$STUDY_ROOT/config/solvers.csv" "$OUT/builds_select.csv" 4
  link_instances "${PUBLIC[@]}"
  make_pairs "$OUT/builds_select.csv" "$OUT/select_pairs.csv" "${PUBLIC[@]}"
  run_header select "$TIME_LIMIT" "$SELECT_SEED"
  [[ $REDO -eq 1 ]] && redo_disturbed
  if evaluate "$OUT/select_pairs.csv" "$TIME_LIMIT" "$SELECT_SEED"; then
    log "select finished on $SERVER. Next: harness/run_main.sh status, then harness/run_main.sh pack"
  else
    die "select is not complete on $SERVER; run the same command again"
  fi
  ;;

main)
  mkdir -p "$OUT"
  FINAL="$STUDY_ROOT/config/solvers_final.csv"
  [[ -s "$FINAL" ]] || die "config/solvers_final.csv not found: the main stage starts only after the selection is confirmed on the laptop (harness/check_selection.py) and pulled here with git pull"
  [[ "${SEEDS[0]}" == "$SELECT_SEED" ]] || die "the selection uses seed $SELECT_SEED, which must be the first of EVAL_SEEDS"
  "$HARNESS/build_main.sh" "$FINAL" "$OUT/builds.csv" 4
  if grep -q ',no,' "$OUT/builds.csv"; then die "a final solver does not build on $SERVER: $(awk -F, '$6 == "no" { print $1 }' "$OUT/builds.csv" | tr '\n' ' ')"; fi
  link_instances "${PUBLIC[@]}" "${HIDDEN[@]}"
  make_pairs "$OUT/builds.csv" "$OUT/main_pairs.csv" "${PUBLIC[@]}" "${HIDDEN[@]}"
  run_header main "$TIME_LIMIT" "${SEEDS[@]}"
  [[ $REDO -eq 1 ]] && redo_disturbed
  if evaluate "$OUT/main_pairs.csv" "$TIME_LIMIT" "${SEEDS[@]}"; then
    log "main finished on $SERVER. Next: harness/run_main.sh status, then harness/run_main.sh pack"
  else
    die "main is not complete on $SERVER; run the same command again"
  fi
  ;;
esac
