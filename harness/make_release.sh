#!/usr/bin/env bash
# Build the data deposit of the upper-bound note (paper/ub_note) for Zenodo.
#
# Contents: the improved solutions with SHA-256 digests, validator and independent-check outputs;
# the scripts that select and check them; all solver versions and the final solvers; the session
# prompt; the 30 session records (prompt, transcript, Claude Code logs, egress log, session.json,
# git bundle) and the interrupted attempts; the E3 run records and solutions; the baselines.
# Not included: the competition's own files (instances, problem description, validator source:
# referenced by SHA-256 in README), the hidden instances, the papers, .env and the API key file.
#
# Stops if any file contains an Anthropic API key pattern or the key in .env.
#
# usage: harness/make_release.sh     (after harness/note_ub.py)
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
NAME=ihtp-llm-ub-note
OUT="$ROOT/work/release/$NAME"
rm -rf "$OUT" && mkdir -p "$OUT"
cd "$ROOT"

# Solutions and their checks
mkdir -p "$OUT/solutions"
python3 - "$OUT/solutions" <<'EOF'
import csv, shutil, sys, pathlib
out = pathlib.Path(sys.argv[1])
for r in csv.DictReader(open("results/note/ub_table.csv")):
    if r["improved"] == "True":
        for ext in (".json", ".validator.txt", ".check.txt"):
            shutil.copyfile(f"results/note/selected/{r['instance']}{ext}", out / f"{r['instance']}{ext}")
EOF
(cd "$OUT/solutions" && sha256sum i??.json > SHA256SUMS)
cp results/note/ub_table.csv "$OUT/solutions/"
mkdir -p "$OUT/solutions/code_review" && cp results/note/code_review/* "$OUT/solutions/code_review/"

# Scripts, configuration and baselines
mkdir -p "$OUT/harness" "$OUT/config" "$OUT/prompts" "$OUT/baselines"
cp harness/*.py harness/*.sh harness/agent_settings.json "$OUT/harness/"
cp config/versions.txt "$OUT/config/"
cp prompts/session_prompt.md "$OUT/prompts/"
mkdir -p "$OUT/literature" && cp literature/published_sa_moves.csv "$OUT/literature/"
cp baselines/upper_bounds.csv baselines/upper_bounds_20261029.csv baselines/best_under_rules.csv \
   baselines/lower_bounds.csv "$OUT/baselines/"

# Solvers
cp -r solver_versions "$OUT/solver_versions"
cp -r solvers "$OUT/solvers"

# Development sessions (including the interrupted attempts)
mkdir -p "$OUT/sessions"
for d in sessions/i[0-3][0-9]; do
  mkdir -p "$OUT/$d"
  cp -r "$d"/{prompt.md,transcript.jsonl,claude_logs,claude_stderr.log,egress.log,session.json,solver.bundle} "$OUT/$d/"
done
cp -r sessions/_aborted "$OUT/sessions/_aborted"

# E3 runs
mkdir -p "$OUT/e3"
cp results/e3/{scores.csv,builds.csv,pairs.csv,run.log} "$OUT/e3/"
cp -r results/e3/records results/e3/solutions "$OUT/e3/"
# The server's build paths name the account they ran under; the deposit shows them relative to the study.
sed -i -E 's#/home/[^/]+/Downloads/ihtp-llm-study#<study>#g' "$OUT/e3/pairs.csv"

cp paper/ub_note/release_README.md "$OUT/README.md"
cp paper/ub_note/release_LICENSE-MIT.txt "$OUT/LICENSE-MIT"
# The competition files the study used, by digest (not redistributed)
(cd workspace_template && sha256sum problem/ihtp_description.pdf validator/IHTP_Validator.cc include/json.hpp \
   instances/i??.json) > "$OUT/competition_files.sha256"

# Secret scan
if grep -rlE 'sk-ant-[A-Za-z0-9_-]{10,}' "$OUT" >/dev/null; then
  echo "STOP: API key pattern found in:"; grep -rlE 'sk-ant-[A-Za-z0-9_-]{10,}' "$OUT"; exit 1
fi
if [ -f .env ]; then
  KEY=$(sed -n 's/^ANTHROPIC_API_KEY=//p' .env | tr -d '"'"'"' ')
  if [ -n "$KEY" ] && grep -rlF -- "$KEY" "$OUT" >/dev/null; then
    echo "STOP: the key in .env was found in:"; grep -rlF -- "$KEY" "$OUT"; exit 1
  fi
fi
echo "secret scan: clean"

(cd "$OUT/solutions" && sha256sum -c --quiet SHA256SUMS) && echo "SHA256SUMS: ok"
(cd "$ROOT/work/release" && rm -f "$NAME.zip" && zip -qr "$NAME.zip" "$NAME")
# The solutions alone, for readers who only want to check the bounds
(cd "$OUT" && rm -f "../$NAME-solutions.zip" && zip -qr "../$NAME-solutions.zip" solutions README.md LICENSE-MIT)
du -sh "$OUT" "$ROOT/work/release/$NAME.zip" "$ROOT/work/release/$NAME-solutions.zip"
