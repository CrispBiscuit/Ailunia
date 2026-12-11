#!/usr/bin/env bash
# Headless check for the M0 smoke test: umbriel on the wlroots headless backend -> zui smoke.
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
RUN=${RUN:-/tmp/opencode/ailunia-run}
BIN=${BIN:-$here/../zig-out/bin/ailunia-zui-smoke}
SHOT=${SHOT:-$RUN/smoke.png}
rm -rf "$RUN"
mkdir -p "$RUN"
export XDG_RUNTIME_DIR="$RUN"
: >"$RUN/umbriel.toml"

UMBRIEL_PID=""
cleanup() {
  if [ -n "$UMBRIEL_PID" ]; then
    kill "$UMBRIEL_PID" 2>/dev/null || true
  fi
  wait 2>/dev/null || true
}
trap cleanup EXIT

WLR_BACKENDS=headless WLR_HEADLESS_OUTPUTS=1 WLR_RENDERER=gles2 WLR_LIBINPUT_NO_DEVICES=1 LIBSEAT_BACKEND=noop \
  umbriel -c "$RUN/umbriel.toml" >"$RUN/umbriel.log" 2>&1 &
UMBRIEL_PID=$!
disown "$UMBRIEL_PID" 2>/dev/null || true

DISPLAY_SOCKET=""
for _ in $(seq 100); do
  DISPLAY_SOCKET=$(find "$RUN" -maxdepth 1 -type s -name 'wayland-*' | head -1 || true)
  [ -n "${DISPLAY_SOCKET:-}" ] && break
  sleep 0.1
done
if [ -z "${DISPLAY_SOCKET:-}" ]; then
  echo "umbriel did not start" >&2
  tail -40 "$RUN/umbriel.log" >&2
  exit 1
fi
echo "display: $DISPLAY_SOCKET"

WAYLAND_DISPLAY=$(basename "$DISPLAY_SOCKET") XDG_RUNTIME_DIR="$RUN" "$BIN" --seconds 8 --width 480 --height 320 >"$RUN/smoke.log" 2>&1 &
SMOKE_PID=$!
sleep 2

if ! kill -0 "$SMOKE_PID" 2>/dev/null; then
  echo "smoke exited before screenshot" >&2
  cat "$RUN/smoke.log" >&2
  exit 1
fi

if WAYLAND_DISPLAY=$(basename "$DISPLAY_SOCKET") XDG_RUNTIME_DIR="$RUN" grim "$SHOT" 2>"$RUN/grim.log"; then
  echo "screenshot: $SHOT"
  file "$SHOT"
else
  echo "screenshot failed" >&2
  cat "$RUN/grim.log" >&2
fi

wait "$SMOKE_PID"
STATUS=$?
cat "$RUN/smoke.log"
echo "smoke exit: $STATUS"
exit "$STATUS"
