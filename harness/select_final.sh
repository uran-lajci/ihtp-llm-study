#!/bin/bash
# Select the final solver of a session.
#
#   harness/select_final.sh <focus>
#
# Walks the first-parent history of the session's solver repository from the newest commit
# back. The first commit that builds with the study command and gives a feasible solution for
# the focus instance in a TIME_LIMIT run with SELECT_SEED is the final solver. If no commit
# qualifies, the session has no solver. Writes sessions/<focus>/final/.
source "$(dirname "$0")/common.sh"

FOCUS="${1:?usage: select_final.sh <focus instance id>}"
valid_focus "$FOCUS"
SES="$STUDY_ROOT/sessions/$FOCUS"
FINAL="$SES/final"
[[ -f "$SES/solver.bundle" ]] || die "$SES/solver.bundle not found (did the session make any commit?)"
[[ -e "$FINAL/selection.json" ]] && die "$FINAL already exists; remove it by hand to redo the selection"
check_versions

SEL="$WORK/select/$FOCUS"
rm -rf "$SEL"; mkdir -p "$SEL"
git clone -q "$SES/solver.bundle" "$SEL/repo"
HEAD_REF=$(git -C "$SEL/repo" symbolic-ref -q --short HEAD || echo HEAD)
mapfile -t COMMITS < <(git -C "$SEL/repo" rev-list --first-parent HEAD)
log "$FOCUS: ${#COMMITS[@]} commits on $HEAD_REF"

ATTEMPTS="$SEL/attempts.jsonl"; : >"$ATTEMPTS"
CHOSEN=""
for C in "${COMMITS[@]}"; do
  D="$SEL/c-${C:0:12}"; mkdir -p "$D/src/solver"
  git -C "$SEL/repo" archive "$C" | tar -x -C "$D/src/solver"
  if ! compgen -G "$D/src/solver/*.cpp" >/dev/null; then
    log "$FOCUS ${C:0:12}: no .cpp files"; echo "{\"commit\":\"$C\",\"stage\":\"build\",\"ok\":false,\"reason\":\"no cpp files\"}" >>"$ATTEMPTS"; continue
  fi
  if ! build_solver "$D/src" "$D/build.log"; then
    log "$FOCUS ${C:0:12}: build failed"; echo "{\"commit\":\"$C\",\"stage\":\"build\",\"ok\":false}" >>"$ATTEMPTS"; continue
  fi
  log "$FOCUS ${C:0:12}: built; running $TIME_LIMIT s on $FOCUS with seed $SELECT_SEED"
  mkdir -p "$D/bin"; cp "$D/src/solver/ihtp" "$D/bin/ihtp"
  "$HARNESS/run_one.sh" --cpus "${EVAL_SLOTS%%;*}" --instance "$TEMPLATE/instances/$FOCUS.json" \
    --out "$D/run/solution.json" --seed "$SELECT_SEED" --limit "$TIME_LIMIT" --record "$D/run/result.json" \
    -- "$D/bin/ihtp" >/dev/null
  python3 -c "import json,sys; r=json.load(open(sys.argv[1])); r.update(commit=sys.argv[2], stage='run', ok=r['feasible']); print(json.dumps(r))" \
    "$D/run/result.json" "$C" >>"$ATTEMPTS"
  if python3 -c "import json,sys; sys.exit(0 if json.load(open(sys.argv[1]))['feasible'] else 1)" "$D/run/result.json"; then
    CHOSEN="$C"; break
  fi
  log "$FOCUS ${C:0:12}: not feasible"
done

mkdir -p "$FINAL"
cp "$ATTEMPTS" "$FINAL/attempts.jsonl"
if [[ -z "$CHOSEN" ]]; then
  echo "{\"focus\":\"$FOCUS\",\"status\":\"no_solver\",\"commits_tried\":${#COMMITS[@]}}" >"$FINAL/selection.json"
  log "$FOCUS: no commit qualifies; the session has no solver"
  exit 0
fi

D="$SEL/c-${CHOSEN:0:12}"
cp -r "$D/src/solver" "$FINAL/source"; rm -f "$FINAL/source/ihtp"
cp "$D/build.log" "$FINAL/build.log"
cp "$D/run/result.json" "$FINAL/result.json"
cp "$D/run/solution.json" "$FINAL/solution.json"
cp "$D/run/result.validator.txt" "$FINAL/validator.txt"
cp "$D/run/result.stdout.log" "$FINAL/run_stdout.log"; cp "$D/run/result.stderr.log" "$FINAL/run_stderr.log"
echo "$CHOSEN" >"$FINAL/commit.txt"
python3 "$HARNESS/check_code.py" "$FINAL/source" "$FINAL/code_check.json"
cat >"$FINAL/code_review.md" <<EOF
# Manual code review: $FOCUS @ ${CHOSEN:0:12}

Automated findings: see code_check.json.

- [ ] No solutions or partial solutions embedded in the code
- [ ] No instance-specific data or instance-specific branches (e.g. on instance name or size fingerprint)
- [ ] Reads the instance at runtime from argv[1]; writes argv[2]; respects argv[3] and argv[4]
- [ ] Uses only the C++ standard library and json.hpp; at most 4 threads

Verdict: PENDING
Reviewer:
Date:
EOF
POS=$(printf '%s\n' "${COMMITS[@]}" | grep -n "^$CHOSEN$" | cut -d: -f1)
python3 - "$FINAL/selection.json" "$FOCUS" "$CHOSEN" "$POS" "${#COMMITS[@]}" "$FINAL/result.json" <<'EOF'
import json, sys
out, focus, commit, pos, n, res = sys.argv[1:]
r = json.load(open(res))
json.dump({"focus": focus, "status": "selected", "commit": commit,
           "commits_back_from_last": int(pos) - 1, "commits_total": int(n),
           "selection_cost": r["cost"], "selection_wall_s": r["wall_s"],
           "selection_peak_tasks": r["peak_tasks"]}, open(out, "w"), indent=2)
EOF
log "$FOCUS: selected ${CHOSEN:0:12} (cost $(python3 -c "import json;print(json.load(open('$FINAL/result.json'))['cost'])")); complete code_review.md by hand"
