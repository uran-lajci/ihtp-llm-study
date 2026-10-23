#!/bin/bash
# Run one solver on one instance under the study rules and validate the result.
#
#   harness/run_one.sh --cpus 0,2,4,6 --instance X.json --out sol.json --seed 1 --limit 600 \
#                      --record rec.json -- <solver binary> [args with {instance} {solution} {limit} {seed}]
#
# Without extra args the solver is called as: <binary> {instance} {solution} {limit} {seed}.
# The solver runs in a network-less sandbox that sees only its own directory (read-only),
# the instance (read-only) and an empty output directory, pinned to the given CPUs, with a
# memory cap. It is killed at limit + GRACE_SECONDS. The record holds exit status, wall time,
# peak tasks (threads) and memory of the run, and the validator's verdict.
source "$(dirname "$0")/common.sh"

CPUS="" INSTANCE="" OUTSOL="" SEED="" LIMIT="$TIME_LIMIT" RECORD=""
while [[ $# -gt 0 ]]; do
  case "$1" in
    --cpus) CPUS="$2"; shift 2 ;;
    --instance) INSTANCE="$2"; shift 2 ;;
    --out) OUTSOL="$2"; shift 2 ;;
    --seed) SEED="$2"; shift 2 ;;
    --limit) LIMIT="$2"; shift 2 ;;
    --record) RECORD="$2"; shift 2 ;;
    --) shift; break ;;
    *) die "unknown option $1" ;;
  esac
done
[[ -n "$CPUS" && -n "$INSTANCE" && -n "$OUTSOL" && -n "$SEED" && -n "$RECORD" && $# -ge 1 ]] || die "missing arguments"
BIN=$(readlink -f "$1"); shift
ARGS=("$@"); [[ ${#ARGS[@]} -eq 0 ]] && ARGS=("{instance}" "{solution}" "{limit}" "{seed}")
for i in "${!ARGS[@]}"; do
  a="${ARGS[$i]}"
  a="${a//\{instance\}//data/instance.json}"; a="${a//\{solution\}//out/solution.json}"
  a="${a//\{limit\}/$LIMIT}"; a="${a//\{seed\}/$SEED}"
  ARGS[$i]="$a"
done

TMP=$(mktemp -d "${TMPDIR:-/tmp}/ihtp-run.XXXXXX")
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$TMP/out"
mkdir -p "$(dirname "$OUTSOL")" "$(dirname "$RECORD")"
rm -f "$OUTSOL"

mapfile -t BASE < <(sandbox_base_args)
SANDBOX=(bwrap "${BASE[@]}"
  --ro-bind "$(dirname "$BIN")" /solver
  --ro-bind "$(readlink -f "$INSTANCE")" /data/instance.json
  --bind "$TMP/out" /out
  --chdir /out
  "/solver/$(basename "$BIN")" "${ARGS[@]}")

# Inside the scope: time the run, then read the scope's own peak task and memory counters.
INNER='start=$(date +%s.%N)
timeout --signal=TERM --kill-after=2 "$1" "${@:3}" >"$2/stdout.log" 2>"$2/stderr.log"
rc=$?
end=$(date +%s.%N)
cg=/sys/fs/cgroup$(cut -d: -f3 /proc/self/cgroup)
echo "$rc $start $end $(cat $cg/pids.peak 2>/dev/null || echo -1) $(cat $cg/memory.peak 2>/dev/null || echo -1)" >"$2/stats"'

set +e
systemd-run --user --scope -q --unit="ihtp-run-$$-$RANDOM" -p MemoryMax="$RUN_MEMORY" -p MemorySwapMax=0 \
  taskset -c "$CPUS" bash -c "$INNER" inner "$((LIMIT + GRACE_SECONDS))" "$TMP" "${SANDBOX[@]}"
set -e

read -r RC T0 T1 PIDS MEM <"$TMP/stats" || { RC=-1; T0=0; T1=0; PIDS=-1; MEM=-1; }
VALIDATOR=$(validator_bin)
VOUT="$TMP/validator.txt"
if [[ -s "$TMP/out/solution.json" ]]; then
  cp "$TMP/out/solution.json" "$OUTSOL"
  # The validator can abort on malformed solutions; that is recorded as infeasible.
  { timeout 120 "$VALIDATOR" "$INSTANCE" "$OUTSOL" >"$VOUT" 2>&1; } 2>/dev/null || true
else
  echo "no solution file" >"$VOUT"
fi
cp "$VOUT" "${RECORD%.json}.validator.txt"
tail -c 20000 "$TMP/stdout.log" >"${RECORD%.json}.stdout.log" 2>/dev/null || true
tail -c 20000 "$TMP/stderr.log" >"${RECORD%.json}.stderr.log" 2>/dev/null || true

python3 - "$RECORD" "$VOUT" "$INSTANCE" "$OUTSOL" "$SEED" "$LIMIT" "$RC" "$T0" "$T1" "$PIDS" "$MEM" "$CPUS" <<'EOF'
import json, os, re, sys
rec, vout, inst, sol, seed, limit, rc, t0, t1, pids, mem, cpus = sys.argv[1:]
text = open(vout, errors="replace").read()
viol = re.search(r"Total violations = (\d+)", text)
cost = re.search(r"Total cost = (\d+)", text)
wall = float(t1) - float(t0)
out = {
    "instance": os.path.basename(inst).removesuffix(".json"),
    "seed": int(seed), "time_limit_s": int(limit), "cpus": cpus,
    "exit_code": int(rc), "killed_at_hard_limit": int(rc) in (124, 137),
    "wall_s": round(wall, 2), "over_time_limit": wall > int(limit) + 0.5,
    # The scope also holds bash, timeout and two bwrap processes (4 tasks), measured with a
    # 4-thread dummy solver that peaked at 9 tasks.
    "peak_tasks": int(pids), "peak_solver_tasks": int(pids) - 4 if int(pids) >= 0 else None,
    "peak_memory_bytes": int(mem),
    "has_solution": os.path.exists(sol),
    "violations": int(viol.group(1)) if viol else None,
    "cost": int(cost.group(1)) if cost else None,
}
out["feasible"] = out["has_solution"] and out["violations"] == 0 and out["cost"] is not None
json.dump(out, open(rec, "w"), indent=2)
print(json.dumps(out))
EOF
