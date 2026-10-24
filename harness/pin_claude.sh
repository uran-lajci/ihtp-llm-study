#!/bin/bash
# Install the study's pinned Claude Code release (CLAUDE_CODE_VERSION) at CLAUDE_BIN, outside
# the auto-updater's own folder so that updates of the user's `claude` cannot replace or delete it.
# Downloads the official release binary and checks it against the release manifest's SHA-256.
#
#   harness/pin_claude.sh
source "$(dirname "$0")/common.sh"

BASE=https://downloads.claude.ai/claude-code-releases
case "$(uname -m)" in
  x86_64|amd64) PLATFORM=linux-x64 ;;
  arm64|aarch64) PLATFORM=linux-arm64 ;;
  *) die "unsupported architecture $(uname -m)" ;;
esac
[[ -f /lib/libc.musl-x86_64.so.1 || -f /lib/libc.musl-aarch64.so.1 ]] && PLATFORM="$PLATFORM-musl"

if [[ -x "$CLAUDE_BIN" && "$("$CLAUDE_BIN" --version | awk '{print $1}')" == "$CLAUDE_CODE_VERSION" ]]; then
  log "Claude Code $CLAUDE_CODE_VERSION already at $CLAUDE_BIN"; exit 0
fi
SUM=$(curl -fsSL "$BASE/$CLAUDE_CODE_VERSION/manifest.json" |
  python3 -c 'import json,sys; print(json.load(sys.stdin)["platforms"][sys.argv[1]]["checksum"])' "$PLATFORM")
[[ "$SUM" =~ ^[a-f0-9]{64}$ ]] || die "no checksum for $PLATFORM in the $CLAUDE_CODE_VERSION manifest"
mkdir -p "$(dirname "$CLAUDE_BIN")"
TMP="$CLAUDE_BIN.download"
curl -fsSL "$BASE/$CLAUDE_CODE_VERSION/$PLATFORM/claude" -o "$TMP"
[[ "$(sha256sum "$TMP" | cut -d' ' -f1)" == "$SUM" ]] || { rm -f "$TMP"; die "checksum mismatch for the downloaded binary"; }
chmod 755 "$TMP"; mv "$TMP" "$CLAUDE_BIN"
log "installed Claude Code $("$CLAUDE_BIN" --version | awk '{print $1}') at $CLAUDE_BIN (sha256 $SUM)"
