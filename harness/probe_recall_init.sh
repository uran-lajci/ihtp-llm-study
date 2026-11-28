#!/bin/bash
# First process inside the sandbox of a recall session (harness/run_probe.sh recall): as session_init.sh,
# but Claude Code is started without any tool, so the model can only answer from memory.
set -euo pipefail
ANTHROPIC_API_KEY=$(cat /run/secrets/api_key); export ANTHROPIC_API_KEY
python3 /opt/harness/api_proxy.py forward --socket /run/egress/proxy.sock --listen 127.0.0.1:3128 &
for _ in $(seq 50); do (exec 3<>/dev/tcp/127.0.0.1/3128) 2>/dev/null && break; sleep 0.1; done
cd /workspace
exec /opt/claude/claude --bare -p "$(cat /opt/harness/prompt.md)" \
  --model "$MODEL" --effort "$EFFORT" \
  --output-format stream-json --verbose \
  --permission-mode bypassPermissions \
  --tools "" \
  --settings /opt/harness/agent_settings.json --strict-mcp-config \
  --max-budget-usd "$MAX_BUDGET_USD"
