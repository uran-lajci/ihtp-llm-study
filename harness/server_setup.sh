#!/bin/bash
# One-time setup and checks for a machine that runs the solver experiments.
# It needs no Claude Code. Safe to rerun.
#
#   harness/server_setup.sh [--slots N] [--reserve N]
#
# 1. checks the tools: g++, python3, bubblewrap, systemd-run, taskset
# 2. checks that runs can be sandboxed (bwrap) and capped (systemd user scopes with memory limits)
# 3. checks that the user's systemd instance survives logout (lingering), so long runs keep going
# 4. picks the evaluation slots: 4 physical cores each, one hardware thread per core, within one
#    socket. --reserve N leaves the first N physical cores to the system (default
#    EVAL_RESERVED_CORES in config/versions.txt); --slots N uses at most N slots.
#    The slots are written to work/eval_slots.txt.
# 5. builds the validator
source "$(dirname "$0")/common.sh"

MAX_SLOTS=999 RESERVE="$EVAL_RESERVED_CORES"
while [[ $# -gt 0 ]]; do
  case "$1" in
    --slots) MAX_SLOTS="$2"; shift 2 ;;
    --reserve) RESERVE="$2"; shift 2 ;;
    *) die "unknown option $1" ;;
  esac
done
FAIL=0
bad() { log "PROBLEM: $*"; FAIL=1; }

log "server facts"
server_info >&2

log "1/5 tools"
for cmd in g++ python3 bwrap systemd-run taskset lscpu git; do
  command -v "$cmd" >/dev/null || bad "$cmd is missing"
done
if [[ $FAIL -eq 1 ]]; then
  log "install with: sudo apt install g++ python3 bubblewrap util-linux git   (then rerun this script)"
  exit 1
fi
GXX=$(g++ -dumpfullversion)
if [[ "$GXX" != "$EVAL_GXX_VERSION" ]]; then
  bad "g++ is $GXX; config/versions.txt expects $EVAL_GXX_VERSION on every evaluation server. Report the version (see SETUP.md) before running anything."
fi

log "2/5 sandbox and resource limits"
mapfile -t BASE < <(sandbox_base_args)
bwrap "${BASE[@]}" true 2>/dev/null ||
  bad "bwrap cannot create a sandbox. On Ubuntu 24.04 check that the bubblewrap package (with its AppArmor profile) is installed: sudo apt install bubblewrap"
OUT=$(systemd-run --user --scope -q -p MemoryMax=1G -p MemorySwapMax=0 bash -c \
  'cg=/sys/fs/cgroup$(cut -d: -f3 /proc/self/cgroup); cat $cg/memory.max; cat $cg/pids.peak 2>/dev/null || echo nopeak' 2>&1) ||
  bad "systemd-run --user --scope failed: $OUT. Log in through ssh (not su/sudo) so that a user systemd instance runs."
if [[ $FAIL -eq 0 ]]; then
  [[ "$(head -1 <<<"$OUT")" == 1073741824 ]] || bad "memory limits are not applied in user scopes (got: $(head -1 <<<"$OUT")); the memory controller must be delegated to user sessions"
  [[ "$(tail -1 <<<"$OUT")" == nopeak ]] && log "NOTE: kernel has no pids.peak; thread counts will be recorded as unknown (needs Linux 6.1+)"
fi

log "3/5 lingering"
if [[ "$(loginctl show-user "$USER" -p Linger --value 2>/dev/null)" != yes ]]; then
  log "NOTE: lingering is off: the runs would be killed when you log out. Enable it with:"
  log "      loginctl enable-linger $USER     (or: sudo loginctl enable-linger $USER)"
  FAIL=1
fi

log "4/5 evaluation slots"
SLOTS=$(lscpu -p=CPU,CORE,SOCKET | python3 -c '
import sys
max_slots, reserve = int(sys.argv[1]), int(sys.argv[2])
first = {}
for line in sys.stdin:
    if line.startswith("#"):
        continue
    cpu, core, sock = map(int, line.strip().split(","))
    first.setdefault((sock, core), cpu)
cores = sorted(first)[reserve:]               # leave the first `reserve` physical cores to the system
by_sock = {}
for sc in cores:
    by_sock.setdefault(sc[0], []).append(first[sc])
slots = []
for cpus in by_sock.values():
    for i in range(0, len(cpus) - 3, 4):
        slots.append(",".join(map(str, cpus[i:i + 4])))
print(";".join(slots[:max_slots]))
' "$MAX_SLOTS" "$RESERVE")
NCORES=$(lscpu -p=CORE,SOCKET | grep -v '^#' | sort -u | wc -l)
NSLOTS=$(tr ';' '\n' <<<"$SLOTS" | grep -c . || true)
log "$(nproc) hardware threads, $NCORES physical cores -> $NSLOTS slots of 4 cores"
[[ $NSLOTS -ge 1 ]] || bad "no slot fits on this machine"
MEM_GB=$(awk '/MemTotal/ {print int($2 / 1048576)}' /proc/meminfo)
NEED_GB=$((NSLOTS * ${RUN_MEMORY%G} + 8))
# RUN_MEMORY is a cap per run; the solvers measured so far use a few MB, so this is only a note.
[[ $MEM_GB -ge $NEED_GB ]] || log "NOTE: $MEM_GB GB of memory is less than $NSLOTS slots x $RUN_MEMORY caps; fine unless solvers use far more memory than measured"
mkdir -p "$WORK"
echo "$SLOTS" >"$WORK/eval_slots.txt"
tr ';' '\n' <<<"$SLOTS" | nl -w2 -s': cpus ' >&2

log "5/5 validator"
validator_bin >/dev/null && log "validator built: $WORK/bin/validator"

if [[ $FAIL -eq 0 ]]; then
  log "kernel $(uname -r): pids.peak $([[ -e /sys/fs/cgroup/user.slice/pids.peak ]] && echo yes || echo "no (threads are sampled)"), memory.peak $([[ -e /sys/fs/cgroup/user.slice/memory.peak ]] && echo yes || echo "no (memory is sampled)")"
  log "setup OK on $(server_name). Next: harness/run_main.sh speed"
else
  log "setup found problems (see above); fix them and rerun harness/server_setup.sh"
  exit 1
fi
