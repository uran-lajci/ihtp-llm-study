#!/bin/bash
# Build every committed solver version in solver_versions/ with the study's build command.
#
#   harness/build_versions.sh [jobs]       builds all versions, `jobs` in parallel (default 8)
#   harness/build_versions.sh --one iNN vKK
#
# Binaries go to work/eval/versions/iNN/vKK/ihtp. A version whose binary was built from the
# same source is skipped. Building all versions writes work/builds/builds.csv (instance, version, built, sha256).
# A version that does not build is a result: it is recorded, not fixed.
source "$(dirname "$0")/common.sh"

if [[ "${1:-}" == "--one" ]]; then
  F="$2" V="$3"
  SRC="$STUDY_ROOT/solver_versions/$F/$V.cpp"
  B="$WORK/eval/versions/$F/$V"
  SHA=$(sha256sum "$SRC" | cut -d' ' -f1)
  if [[ -x "$B/ihtp" && "$(cat "$B/source.sha256" 2>/dev/null)" == "$SHA" ]]; then
    echo "$F,$V,yes,$SHA"; exit 0
  fi
  rm -rf "$B"; mkdir -p "$B/src/solver"
  cp "$SRC" "$B/src/solver/main.cpp"
  if build_solver "$B/src" "$B/build.log"; then
    cp "$B/src/solver/ihtp" "$B/ihtp"; echo "$SHA" >"$B/source.sha256"
    echo "$F,$V,yes,$SHA"
  else
    log "$F $V: build failed (see $B/build.log)"
    echo "$F,$V,no,$SHA"
  fi
  exit 0
fi

JOBS="${1:-8}"
check_eval_env
OUT="$WORK/builds"
mkdir -p "$OUT"
log "building $(($(wc -l <"$STUDY_ROOT/solver_versions/versions.csv") - 1)) versions, $JOBS at a time"
python3 -c 'import csv,sys; [print(r["instance"], r["version"]) for r in csv.DictReader(open(sys.argv[1]))]' \
    "$STUDY_ROOT/solver_versions/versions.csv" |
  xargs -P "$JOBS" -n 2 "$0" --one | sort >"$OUT/builds.tmp"
{ echo "instance,version,built,sha256"; cat "$OUT/builds.tmp"; } >"$OUT/builds.csv"
rm -f "$OUT/builds.tmp"
log "built: $(grep -c ',yes,' "$OUT/builds.csv"), failed: $(grep -c ',no,' "$OUT/builds.csv" || true)"
