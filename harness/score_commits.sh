#!/bin/bash
# Score every commit of a session's solver repository on its focus instance.
#
#   harness/score_commits.sh <focus>      writes sessions/<focus>/commit_scores.csv
#
# Same conditions as the selection run: build with the study command, one TIME_LIMIT run with
# SELECT_SEED on the focus instance, official validator. Results of commits that select_final.sh
# already ran are reused. Run it after the session has ended, so it does not share CPUs with
# the agent. This is a descriptive measure of the development trajectory, not part of the
# evaluation on hidden instances.
source "$(dirname "$0")/common.sh"

FOCUS="${1:?usage: score_commits.sh <focus instance id>}"
valid_focus "$FOCUS"
SES="$STUDY_ROOT/sessions/$FOCUS"
[[ -f "$SES/solver.bundle" ]] || die "$SES/solver.bundle not found"
check_versions

BKS_RULES=$(awk -F, -v i="$FOCUS" '$1==i{print $2}' "$STUDY_ROOT/baselines/best_under_rules.csv")
BKS_UB=$(awk -F, -v i="$FOCUS" '$1==i{print $2}' "$STUDY_ROOT/baselines/upper_bounds.csv")

SC="$WORK/score/$FOCUS"
rm -rf "$SC/repo"; mkdir -p "$SC"
git clone -q "$SES/solver.bundle" "$SC/repo"
mapfile -t COMMITS < <(git -C "$SC/repo" rev-list --first-parent --reverse HEAD)
log "$FOCUS: scoring ${#COMMITS[@]} commits, about $(( ${#COMMITS[@]} * (TIME_LIMIT + 15) / 60 )) min"

OUT="$SES/commit_scores.csv"
echo "n,commit,commit_time,message,builds,feasible,cost,wall_s,best_under_rules,gap_rules_pct,upper_bound,gap_ub_pct" >"$OUT"
N=0
for C in "${COMMITS[@]}"; do
  N=$((N + 1))
  D="$SC/c-${C:0:12}"
  PREV="$WORK/select/$FOCUS/c-${C:0:12}"
  if [[ -f "$PREV/run/result.json" ]]; then
    mkdir -p "$D/run"; cp "$PREV/run/result.json" "$D/run/result.json"; BUILT=1
  elif [[ ! -f "$D/run/result.json" ]]; then
    rm -rf "$D"; mkdir -p "$D/src/solver"
    git -C "$SC/repo" archive "$C" | tar -x -C "$D/src/solver"
    if compgen -G "$D/src/solver/*.cpp" >/dev/null && build_solver "$D/src" "$D/build.log"; then
      BUILT=1; mkdir -p "$D/bin"; cp "$D/src/solver/ihtp" "$D/bin/ihtp"
      "$HARNESS/run_one.sh" --cpus "${EVAL_SLOTS%%;*}" --instance "$TEMPLATE/instances/$FOCUS.json" \
        --out "$D/run/solution.json" --seed "$SELECT_SEED" --limit "$TIME_LIMIT" --record "$D/run/result.json" \
        -- "$D/bin/ihtp" >/dev/null
    else
      BUILT=0
    fi
  else
    BUILT=1
  fi
  TIME=$(git -C "$SC/repo" show -s --format=%cd --date=format:'%H:%M:%S' "$C")
  MSG=$(git -C "$SC/repo" show -s --format=%s "$C" | tr ',"' ';'"'" | cut -c1-80)
  python3 - "$OUT" "$N" "$C" "$TIME" "$MSG" "$BUILT" "$D/run/result.json" "$BKS_RULES" "$BKS_UB" <<'EOF'
import csv, json, os, sys
out, n, c, t, msg, built, res, rules, ub = sys.argv[1:]
r = json.load(open(res)) if built == "1" and os.path.exists(res) else {}
cost = r.get("cost") if r.get("feasible") else None
gap = lambda b: round(100 * (cost - int(b)) / int(b), 2) if cost is not None else ""
row = [n, c[:12], t, msg, built == "1", bool(r.get("feasible")), cost if cost is not None else "",
       r.get("wall_s", ""), rules, gap(rules), ub, gap(ub)]
csv.writer(open(out, "a", newline="")).writerow(row)
print(f"#{n} {c[:12]} {t} builds={built == '1'} feasible={bool(r.get('feasible'))} cost={cost} "
      f"(best under rules {rules}, gap {gap(rules)}%; upper bound {ub}, gap {gap(ub)}%)  {msg}")
EOF
done
log "$FOCUS: written $OUT"
