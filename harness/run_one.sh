#!/bin/bash
# Run one solver on one instance under the study rules and validate the result.
#
#   harness/run_one.sh --cpus 0,2,4,6 --instance X.json --out sol.json --seed 1 --limit 600 \
#                      --record rec.json -- <solver binary> [args with {instance} {solution} {limit} {seed}]
#
# Without extra args the solver is called as: <binary> {instance} {solution} {limit} {seed}.
# The solver runs in a network-less sandbox that sees only its own directory (read-only),
# the instance (read-only) and an empty output directory, pinned to the given CPUs, with a
# memory cap. It is killed at limit + GRACE_SECONDS. The record holds the host, exit status, wall
# time, peak tasks (threads) and memory of the run, the CPU time other processes used on the
# run's cores (foreign_cpu_s), the machine's load, and the validator's verdict.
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

# The kernel's peak counters (pids.peak, memory.peak) are missing on older kernels, so the
# scope's task count and memory are also sampled once a second from outside the scope.
( while [[ ! -s "$TMP/cgroup" ]]; do sleep 0.2; done
  cg=$(<"$TMP/cgroup"); mp=0; mm=0
  while [[ -d "$cg" ]]; do
    p=0; m=0
    read -r p <"$cg/pids.current" || true
    read -r m <"$cg/memory.current" || true
    (( p > mp )) && mp=$p
    (( m > mm )) && mm=$m
    echo "$mp $mm" >"$TMP/sampled.tmp" && mv "$TMP/sampled.tmp" "$TMP/sampled"
    sleep 1
  done ) 2>/dev/null &
SAMPLER=$!

# Inside the scope, run_inner.sh times the run and reads the scope's and the CPUs' counters.
set +e
systemd-run --user --scope -q --unit="ihtp-run-$$-$RANDOM" -p MemoryMax="$RUN_MEMORY" -p MemorySwapMax=0 \
  taskset -c "$CPUS" bash "$HARNESS/run_inner.sh" "$((LIMIT + GRACE_SECONDS))" "$TMP" "$CPUS" "${SANDBOX[@]}"
set -e
kill "$SAMPLER" 2>/dev/null || true
wait "$SAMPLER" 2>/dev/null || true

read -r RC T0 T1 PIDS MEM B0 B1 USE L0 L1 <"$TMP/stats" ||
  { RC=-1; T0=0; T1=0; PIDS=-1; MEM=-1; B0=0; B1=0; USE=-1; L0=-1; L1=-1; }
read -r SPIDS SMEM 2>/dev/null <"$TMP/sampled" || { SPIDS=-1; SMEM=-1; }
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

python3 "$HARNESS/run_record.py" "$RECORD" "$VOUT" "$INSTANCE" "$OUTSOL" "$SEED" "$LIMIT" "$RC" "$T0" "$T1" \
  "$PIDS" "$MEM" "$CPUS" "$B0" "$B1" "$USE" "$L0" "$L1" "$SPIDS" "$SMEM" "$(getconf CLK_TCK)" "$(hostname -s)"
