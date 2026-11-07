#!/bin/bash
# Build every commit of the generalisation sessions (G) with the study's build command.
#
#   harness/build_general.sh <builds.csv> [jobs]     all sessions g01..g10, `jobs` in parallel (default 8)
#   harness/build_general.sh --one gNN vKK <commit>
#
# Each session's solver.bundle is cloned to work/eval/general/gNN/repo. The first-parent commits
# of its HEAD, oldest first, are versions v01, v02, ... (as in solver_versions/ for the
# specialists). Version gNN-vKK is the commit's tree, extracted into solver/ and built as in
# the session; the binary goes to work/eval/general/gNN/vKK/ihtp. A version whose binary was
# built from the same tree is skipped. Writes <builds.csv> with columns
#   session, version, commit, commit_time, message, is_last_commit, built, tree
# A version that does not build is a result: it is recorded, not fixed.
source "$(dirname "$0")/common.sh"
GEN="$WORK/eval/general"

if [[ "${1:-}" == "--one" ]]; then
  G="$2" V="$3" C="$4"
  REPO="$GEN/$G/repo" B="$GEN/$G/$V"
  TREE=$(git -C "$REPO" rev-parse "$C^{tree}")
  if [[ -x "$B/ihtp" && "$(cat "$B/tree.txt" 2>/dev/null)" == "$TREE" ]]; then
    echo "$G,$V,yes"; exit 0
  fi
  rm -rf "$B"; mkdir -p "$B/src/solver"
  git -C "$REPO" archive "$C" | tar -x -C "$B/src/solver"
  if compgen -G "$B/src/solver/*.cpp" >/dev/null && build_solver "$B/src" "$B/build.log"; then
    cp "$B/src/solver/ihtp" "$B/ihtp"; echo "$TREE" >"$B/tree.txt"
    echo "$G,$V,yes"
  else
    log "$G $V: build failed (see $B/build.log)"
    echo "$G,$V,no"
  fi
  exit 0
fi

OUT="${1:?usage: build_general.sh <builds.csv> [jobs]}"
JOBS="${2:-8}"
check_eval_env
mkdir -p "$GEN" "$(dirname "$OUT")"
LIST="$GEN/versions.tmp"; : >"$LIST"
for G in $GENERAL_IDS; do
  BUNDLE="$STUDY_ROOT/sessions/$G/solver.bundle"
  [[ -f "$BUNDLE" ]] || die "$BUNDLE not found"
  rm -rf "$GEN/$G/repo"; mkdir -p "$GEN/$G"
  git clone -q "$BUNDLE" "$GEN/$G/repo"
  mapfile -t COMMITS < <(git -C "$GEN/$G/repo" rev-list --first-parent --reverse HEAD)
  for k in "${!COMMITS[@]}"; do
    printf '%s %s %s\n' "$G" "$(printf 'v%02d' $((k + 1)))" "${COMMITS[$k]}" >>"$LIST"
  done
done
log "building $(wc -l <"$LIST") G versions, $JOBS at a time"
xargs -P "$JOBS" -n 3 "$0" --one <"$LIST" | sort >"$GEN/built.tmp"

python3 - "$LIST" "$GEN/built.tmp" "$GEN" "$OUT" <<'EOF'
import csv, subprocess, sys
lst, built, gen, out = sys.argv[1:]
ok = dict(((g, v), b) for g, v, b in (l.strip().split(",") for l in open(built) if l.strip()))
rows = [l.split() for l in open(lst) if l.strip()]
last = {}
for g, v, c in rows:
    last[g] = v
with open(out, "w", newline="") as f:
    w = csv.writer(f, lineterminator="\n")
    w.writerow(["session", "version", "commit", "commit_time", "message", "is_last_commit", "built", "tree"])
    for g, v, c in rows:
        repo = f"{gen}/{g}/repo"
        t, msg, tree = subprocess.run(["git", "-C", repo, "log", "-1", "--format=%ad%x00%s%x00%T", "--date=format:%Y-%m-%d %H:%M:%S", c],
                                      capture_output=True, text=True, check=True).stdout.rstrip("\n").split("\x00")
        w.writerow([g, v, c, t, msg, "yes" if last[g] == v else "no", ok.get((g, v), "no"), tree])
EOF
rm -f "$LIST" "$GEN/built.tmp"
log "G versions built: $(grep -c ',yes,[0-9a-f]*$' "$OUT"), failed: $(grep -c ',no,[0-9a-f]*$' "$OUT" || true); list in $OUT"
