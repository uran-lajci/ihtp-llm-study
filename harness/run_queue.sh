#!/bin/bash
# Run several development sessions one after another, within an account balance.
#
#   harness/run_queue.sh --balance <USD left on the account | unknown> <focus> [<focus> ...]
#
# A focus is a public instance (i01..i30, development session) or a generalisation session
# (g01..g10, run with run_session.sh --general). A G session always gets the full
# GENERAL_BUDGET_USD cap, so that all ten run under the same conditions: it starts only if the
# cap plus the margin is left.
#
# Before each session a one-token API request checks that the key works and the account has
# credit; if it fails, the queue stops. With --balance unknown only this check guards the
# account, and each session keeps the configured MAX_BUDGET_USD cap.
#
# Before each session the remaining balance is the given balance minus the reported cost of
# the sessions this queue has run. A session starts only if at least MIN_START_USD remains, and
# its cap (--max-budget-usd) is set to the remainder minus a margin, so running out of credit
# ends a session cleanly instead of stalling it mid-request. Sessions that already exist are
# skipped. Final-solver selection is a separate step (check_selection.py).
source "$(dirname "$0")/common.sh"

MIN_START_USD=2.50
MARGIN_USD=0.30
[[ "${1:-}" == "--balance" && -n "${2:-}" ]] || die "usage: run_queue.sh --balance <USD> <focus> ..."
BALANCE="$2"; shift 2
[[ $# -ge 1 ]] || die "no focus instances given"
for F in "$@"; do if [[ $F == g* ]]; then valid_general "$F"; else valid_focus "$F"; fi; done
if [[ -z "${ANTHROPIC_API_KEY:-}" && -f "$STUDY_ROOT/.env" ]]; then
  ANTHROPIC_API_KEY=$(sed -n -E "s/^[[:space:]]*(export[[:space:]]+)?ANTHROPIC_API_KEY=[[:space:]]*[\"']?([^\"'[:space:]]+).*/\2/p" "$STUDY_ROOT/.env" | tail -1)
fi
api_ok() {
  curl -sS -m 60 https://api.anthropic.com/v1/messages -H "x-api-key: $ANTHROPIC_API_KEY" \
    -H "anthropic-version: 2023-06-01" -H "content-type: application/json" \
    -d "{\"model\":\"$MODEL\",\"max_tokens\":16,\"output_config\":{\"effort\":\"low\"},\"messages\":[{\"role\":\"user\",\"content\":\"Reply OK.\"}]}" \
    | python3 -c "import json,sys; d=json.load(sys.stdin); sys.exit(0 if d.get('type')=='message' else (print(d.get('error',{}).get('message','?')) or 1))"
}

QLOG="$STUDY_ROOT/sessions/queue.log"
SPENT=0
log "queue: $* | balance \$$BALANCE" | tee -a "$QLOG"
for F in "$@"; do
  if [[ -e "$STUDY_ROOT/sessions/$F/transcript.jsonl" ]]; then
    echo "$(date '+%F %T') $F: exists, skipped" | tee -a "$QLOG"; continue
  fi
  if ! flock -n "$WORK/eval.lock" true; then
    echo "$(date '+%F %T') $F: another session or evaluation is running on this machine; queue stopped" | tee -a "$QLOG"; break
  fi
  if ! MSG=$(api_ok); then
    echo "$(date '+%F %T') $F: API check failed ($MSG); queue stopped" | tee -a "$QLOG"; break
  fi
  if [[ $F == g* ]]; then MODE=(--general); NEED=$(python3 -c "print($GENERAL_BUDGET_USD + $MARGIN_USD)"); BASE_CAP=$GENERAL_BUDGET_USD
  else MODE=(); NEED=$MIN_START_USD; BASE_CAP=$MAX_BUDGET_USD; fi
  if [[ "$BALANCE" == unknown ]]; then
    CAP="$BASE_CAP"
  else
    LEFT=$(python3 -c "print(round($BALANCE - $SPENT, 2))")
    if python3 -c "import sys; sys.exit(0 if $LEFT >= $NEED else 1)"; then :; else
      echo "$(date '+%F %T') $F: not started, only \$$LEFT left (need \$$NEED)" | tee -a "$QLOG"; continue
    fi
    CAP=$(python3 -c "print(round(min($BASE_CAP, $LEFT - $MARGIN_USD), 2))")
  fi
  echo "$(date '+%F %T') $F: start, cap \$$CAP" | tee -a "$QLOG"
  SESSION_BUDGET_USD="$CAP" "$HARNESS/run_session.sh" "${MODE[@]}" "$F" >>"$QLOG" 2>&1 || echo "$(date '+%F %T') $F: run_session failed" | tee -a "$QLOG"
  COST=$(python3 -c "
import json
try:
    d = json.load(open('$STUDY_ROOT/sessions/$F/session.json'))
    print(d.get('cost_usd_reported') or d.get('cost_usd_estimated') or 0)
except Exception:
    print($CAP)   # unknown: assume the cap was spent
")
  SPENT=$(python3 -c "print(round($SPENT + $COST, 4))")
  echo "$(date '+%F %T') $F: done, cost \$$COST, queue total \$$SPENT" | tee -a "$QLOG"
done
log "queue finished, spent \$$SPENT of \$$BALANCE" | tee -a "$QLOG"
