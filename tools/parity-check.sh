#!/usr/bin/env bash
# M4 parity gate: render the same surface with the zui backend and the GLES
# reference backend in identical headless sessions, then report the pixel diff.
# Usage: tools/parity-check.sh [--gate]
#   --gate  exit 1 when any surface exceeds changed>3% or mean>1%
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
base=${AILUNIA_PARITY_DIR:-/tmp/opencode/ailunia-parity}
gate=0
if [ "${1:-}" = "--gate" ]; then
  gate=1
fi
mkdir -p "$base"

lock_wallpaper=/tmp/opencode/ailunia-lock-wallpaper.png
if [ ! -f "$lock_wallpaper" ]; then
  cp "$root/noctalia/assets/noctalia-wallpaper.png" "$lock_wallpaper"
fi

check() {
  local name=$1 crop=$2 surface=${3:-} scale=${4:-}
  local -a results=()
  for renderer in zui gles; do
    local run=$base/run-$name-$renderer
    local -a args=(
      "AILUNIA_RUN_DIR=$run"
      "AILUNIA_STATIC_BAR=1"
      "AILUNIA_RENDERER=$renderer"
      "AILUNIA_LOCK_WALLPAPER=$lock_wallpaper"
    )
    if [ -n "$surface" ]; then
      args+=("AILUNIA_SURFACE=$surface")
    fi
    if [ "$surface" = "plugin-wallpaper-mask" ]; then
      args+=("AILUNIA_DESKTOP_WIDGET_TYPE=local/ailunia-fixture:mask")
    fi
    if [ "$surface" = "lockscreen-transition" ]; then
      args+=(
        "AILUNIA_LOCK=1"
        "AILUNIA_LOCK_WAIT=3"
        "AILUNIA_LOCK_TRANSITION_MS=4000"
        "AILUNIA_LOCK_TRANSITION_PROGRESS=0.0"
        "AILUNIA_LOCK_DISABLE_SCREENCOPY=1"
      )
    fi
    if [ "$surface" = "screen-recorder-overlay" ]; then
      args+=(
        "AILUNIA_PLUGIN_ID=noctalia/screen_recorder"
        "AILUNIA_PLUGIN_PATH=$HOME/.local/state/noctalia/plugins/materialized/official/screen_recorder"
      )
    fi
    if [ -n "$scale" ]; then
      args+=("AILUNIA_SCALE=$scale")
    fi
    if ! env "${args[@]}" "$root/tools/zui-app-check.sh" >"$base/check-$name-$renderer.log" 2>&1; then
      echo "parity: $name $renderer render failed" >&2
      tail -20 "$base/check-$name-$renderer.log" >&2
      exit 1
    fi
    results+=("$run/shot.png")
  done

  python3 - "$name" "$crop" "${results[0]}" "${results[1]}" "$gate" <<'PY'
import sys
import warnings
from PIL import Image, ImageChops
warnings.filterwarnings("ignore", category=DeprecationWarning)

name, crop, zui_path, gles_path, gate = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5] == "1"
left, top, right, bottom = (int(v) for v in crop.split(","))
a = Image.open(zui_path).convert("RGB").crop((left, top, right, bottom))
b = Image.open(gles_path).convert("RGB").crop((left, top, right, bottom))
if a.size != b.size:
    print(f"parity: {name} size mismatch zui={a.size} gles={b.size}", file=sys.stderr)
    sys.exit(1)
diff = ImageChops.difference(a, b)
pixels = list(diff.getdata())
changed = sum(1 for r, g, bl in pixels if max(r, g, bl) > 8)
mean = sum((r + g + bl) / 3 for r, g, bl in pixels) / (len(pixels) * 255.0) * 100.0
changed_pct = 100.0 * changed / len(pixels)
print(f"parity: {name} {a.size[0]}x{a.size[1]} changed={changed_pct:.2f}% mean={mean:.3f}%")
if gate and (changed_pct > 3.0 or mean > 1.0):
    sys.exit(1)
PY
}

check bar "0,0,1280,60"
check bar-1.5x "0,0,1280,60" "" 1.5
check launcher "260,50,1020,300" launcher
check settings "0,50,1280,720" settings
check plugin-panel "360,50,920,450" plugin-panel
check plugin-wallpaper-mask "360,150,920,570" plugin-wallpaper-mask
check lockscreen-transition "280,120,1000,620" lockscreen-transition
check screen-recorder-overlay "260,100,1020,640" screen-recorder-overlay

echo "parity: ok"
