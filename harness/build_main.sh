#!/bin/bash
# Build the solvers listed in a solvers CSV (config/solvers.csv or config/solvers_final.csv)
# with the study's build command.
#
#   harness/build_main.sh <solvers.csv> <builds.csv> [jobs]      `jobs` builds in parallel (default 4)
#   harness/build_main.sh --one <kind> <session> <version> <commit>
#
# A specialist version is built from solver_versions/<session>/<version>.cpp
# (build_versions.sh --one), a generalist version from the commit in
# sessions/<session>/solver.bundle (build_general.sh --one). A version that is already built
# from the same source is skipped. Writes <builds.csv> with the columns
#   solver, session, kind, version, commit, built, binary, binary_sha256, gxx, host
# A version that does not build is a result: it is recorded, not fixed.
source "$(dirname "$0")/common.sh"
GEN="$WORK/eval/general"

if [[ "${1:-}" == "--one" ]]; then
  KIND="$2" S="$3" V="$4" C="$5"
  if [[ "$KIND" == specialist ]]; then
    RES=$("$HARNESS/build_versions.sh" --one "$S" "$V")
  else
    RES=$("$HARNESS/build_general.sh" --one "$S" "$V" "$C")
  fi
  echo "$S-$V,$(cut -d, -f3 <<<"$RES")"
  exit 0
fi

CSV="${1:?usage: build_main.sh <solvers.csv> <builds.csv> [jobs]}"
OUT="${2:?usage: build_main.sh <solvers.csv> <builds.csv> [jobs]}"
JOBS="${3:-4}"
check_eval_env
[[ -s "$CSV" ]] || die "$CSV not found"
mkdir -p "$GEN" "$(dirname "$OUT")"

for G in $(awk -F, 'NR > 1 && $3 == "generalist" { print $2 }' "$CSV" | sort -u); do
  BUNDLE="$STUDY_ROOT/sessions/$G/solver.bundle"
  [[ -f "$BUNDLE" ]] || die "$BUNDLE not found"
  if [[ ! -d "$GEN/$G/repo/.git" ]]; then
    rm -rf "$GEN/$G/repo"; mkdir -p "$GEN/$G"
    git clone -q "$BUNDLE" "$GEN/$G/repo"
  fi
done

N=$(($(wc -l <"$CSV") - 1))
log "building $N solvers, $JOBS at a time (versions already built are skipped)"
awk -F, 'NR > 1 { print $3, $2, $4, $5 }' "$CSV" | xargs -P "$JOBS" -n 4 "$0" --one | sort >"$OUT.tmp"

python3 - "$CSV" "$OUT.tmp" "$OUT" "$WORK/eval" "$(g++ -dumpfullversion)" "$(server_name)" <<'EOF'
import csv, hashlib, pathlib, sys
solvers, built_file, out, evaldir, gxx, host = sys.argv[1:]
built = dict(l.strip().split(",") for l in open(built_file) if l.strip())
with open(out, "w", newline="") as f:
    w = csv.writer(f, lineterminator="\n")
    w.writerow(["solver", "session", "kind", "version", "commit", "built", "binary", "binary_sha256", "gxx", "host"])
    for r in csv.DictReader(open(solvers, newline="")):
        sub = "versions" if r["kind"] == "specialist" else "general"
        binary = pathlib.Path(evaldir) / sub / r["session"] / r["version"] / "ihtp"
        ok = built.get(r["solver"]) == "yes" and binary.exists()
        sha = hashlib.sha256(binary.read_bytes()).hexdigest() if ok else ""
        w.writerow([r["solver"], r["session"], r["kind"], r["version"], r["commit"],
                    "yes" if ok else "no", str(binary) if ok else "", sha, gxx, host])
EOF
rm -f "$OUT.tmp"
log "built: $(grep -c ',yes,' "$OUT" || true) of $N; list in $OUT"
