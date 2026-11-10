# Shared settings and helpers for the harness scripts. Source it; do not run it.
set -euo pipefail

STUDY_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
HARNESS="$STUDY_ROOT/harness"
TEMPLATE="$STUDY_ROOT/workspace_template"
WORK="$STUDY_ROOT/work"              # scratch space, not part of the record (gitignored)
# shellcheck source=../config/versions.txt
source "$STUDY_ROOT/config/versions.txt"

INSTANCE_IDS=$(printf 'i%02d ' $(seq 1 30))
HIDDEN_IDS=$(printf 'm%02d ' $(seq 1 30))
GENERAL_IDS=$(printf 'g%02d ' $(seq 1 10))

log() { printf '[%s] %s\n' "$(date '+%F %T')" "$*" >&2; }
die() { log "ERROR: $*"; exit 1; }

valid_focus() { [[ " $INSTANCE_IDS " == *" $1 "* ]] || die "unknown focus instance '$1' (expected i01..i30)"; }
valid_general() { [[ " $GENERAL_IDS " == *" $1 "* ]] || die "unknown generalisation session '$1' (expected g01..g10)"; }

check_versions() {
  local gxx cc
  gxx=$(g++ -dumpfullversion)
  [[ "$gxx" == "$GXX_VERSION" ]] || die "g++ is $gxx, config expects $GXX_VERSION"
  [[ -x "$CLAUDE_BIN" ]] || die "Claude Code binary not found at $CLAUDE_BIN"
  cc=$("$CLAUDE_BIN" --version | awk '{print $1}')
  [[ "$cc" == "$CLAUDE_CODE_VERSION" ]] || die "Claude Code is $cc, config expects $CLAUDE_CODE_VERSION"
  command -v bwrap >/dev/null || die "bubblewrap (bwrap) is required"
  command -v systemd-run >/dev/null || die "systemd-run is required"
}

# For machines that only build and run solvers (the evaluation server): no Claude Code needed.
# A different g++ is allowed only with IHTP_ALLOW_GXX=1, and is then logged with the results.
check_eval_env() {
  local cmd gxx
  for cmd in g++ python3 bwrap systemd-run taskset; do
    command -v "$cmd" >/dev/null || die "$cmd is required (run harness/server_setup.sh)"
  done
  gxx=$(g++ -dumpfullversion)
  if [[ "$gxx" != "$EVAL_GXX_VERSION" ]]; then
    [[ "${IHTP_ALLOW_GXX:-0}" == 1 ]] || die "g++ is $gxx, config expects $EVAL_GXX_VERSION on evaluation machines (set IHTP_ALLOW_GXX=1 to accept and record it)"
    log "WARNING: g++ is $gxx, config expects $EVAL_GXX_VERSION; recorded as a deviation"
  fi
}

# Name of this evaluation server as used in config/assignment.csv (upper case). The host name
# is used unless IHTP_SERVER is set.
server_name() {
  local n="${IHTP_SERVER:-$(hostname -s)}"
  echo "${n^^}"
}

# Facts about this machine, for the record of an evaluation server.
server_info() {
  local field
  echo "server: $(server_name) (host name $(hostname))"
  echo "hardware: $(cat /sys/class/dmi/id/sys_vendor 2>/dev/null) $(cat /sys/class/dmi/id/product_name 2>/dev/null)"
  echo "cpu: $(lscpu | sed -n 's/^Model name: *//p' | head -1)"
  for field in 'Socket(s)' 'Core(s) per socket' 'Thread(s) per core' 'CPU(s)'; do
    echo "${field,,}: $(lscpu | awk -F: -v f="$field" '$1 == f { gsub(/^ +/, "", $2); print $2; exit }')"
  done
  echo "memory: $(awk '/MemTotal/ { printf "%.1f GiB", $2 / 1048576 }' /proc/meminfo)"
  echo "system: $(. /etc/os-release 2>/dev/null; echo "${PRETTY_NAME:-unknown}")"
  echo "kernel: $(uname -r)"
  echo "g++: $(g++ -dumpfullversion 2>/dev/null || echo missing)"
  echo "python3: $(python3 -c 'import platform; print(platform.python_version())' 2>/dev/null || echo missing)"
  echo "bubblewrap: $(bwrap --version 2>/dev/null || echo missing)"
  echo "systemd: $(systemctl --version 2>/dev/null | head -1 || echo missing)"
  echo "load (1, 5, 15 min): $(cut -d' ' -f1-3 /proc/loadavg)"
  echo "accounts logged in: $(who | awk '{ print $1 }' | sort -u | tr '\n' ' ')"
}

# Evaluation slots of this machine, written by harness/server_setup.sh; falls back to EVAL_SLOTS.
eval_slots() {
  if [[ -s "$WORK/eval_slots.txt" ]]; then cat "$WORK/eval_slots.txt"; else echo "$EVAL_SLOTS"; fi
}

# Only one experiment may use the evaluation slots at a time: two would share the slots and
# halve every run's CPU time. The lock is held until the calling script exits.
lock_eval_slots() {
  mkdir -p "$WORK"
  exec 9>"$WORK/eval.lock"
  flock -n 9 || die "another experiment is already running on this machine (it holds $WORK/eval.lock)"
}

# bwrap arguments for a minimal read-only system: /usr, /etc, fresh /tmp, /proc and /dev.
# No host home directory, no study repository. Callers add their own binds.
# --unshare-all includes the network namespace, so the sandbox only has loopback.
sandbox_base_args() {
  printf '%s\n' \
    --unshare-all --die-with-parent --new-session \
    --ro-bind /usr /usr --ro-bind /etc /etc \
    --symlink usr/bin /bin --symlink usr/sbin /sbin \
    --symlink usr/lib /lib --symlink usr/lib64 /lib64 \
    --proc /proc --dev /dev --tmpfs /tmp \
    --clearenv --setenv PATH /usr/local/bin:/usr/bin:/bin --setenv LANG C.UTF-8
}

# Build the official validator once (trusted code, runs on the host).
validator_bin() {
  local bin="$WORK/bin/validator"
  if [[ ! -x "$bin" ]]; then
    mkdir -p "$WORK/bin"
    g++ -O3 -std=c++20 -I"$TEMPLATE/include" "$TEMPLATE/validator/IHTP_Validator.cc" -o "$bin"
  fi
  echo "$bin"
}

# Compile a solver source tree with the exact study command, inside a network-less sandbox.
# usage: build_solver <src_root containing solver/> <log_file>; produces <src_root>/solver/ihtp
build_solver() {
  local root="$1" logf="$2"
  mkdir -p "$root/include"
  cp "$TEMPLATE/include/json.hpp" "$root/include/json.hpp"
  rm -f "$root/solver/ihtp"
  local -a base; mapfile -t base < <(sandbox_base_args)
  set +e
  timeout 600 bwrap "${base[@]}" --bind "$root" /build --chdir /build \
    bash -c 'echo "$ g++ -O3 -std=c++20 -pthread -Iinclude solver/*.cpp -o solver/ihtp"; g++ -O3 -std=c++20 -pthread -Iinclude solver/*.cpp -o solver/ihtp' \
    >"$logf" 2>&1
  local rc=$?
  set -e
  echo "exit code: $rc" >>"$logf"
  [[ $rc -eq 0 && -x "$root/solver/ihtp" ]]
}
