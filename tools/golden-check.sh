#!/usr/bin/env bash
# First golden-image gate: deterministic static bar on the zui backend.
# Usage: tools/golden-check.sh [--update]
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
run=${AILUNIA_GOLDEN_DIR:-/tmp/opencode/ailunia-golden}
baseline=$root/tests/golden/bar.png
update=0
if [ "${1:-}" = "--update" ]; then
  update=1
fi

bin=${NOCTALIA_BIN:-$root/noctalia/build-rel/noctalia}
if [ ! -x "$bin" ]; then
  bin=$root/noctalia/build/noctalia
fi

log=/tmp/opencode/ailunia-golden-check.log
mkdir -p /tmp/opencode
AILUNIA_RUN_DIR="$run" AILUNIA_STATIC_BAR=1 NOCTALIA_BIN="$bin" \
  "$root/tools/zui-app-check.sh" >"$log" 2>&1 || {
    echo "zui-app-check failed" >&2
    tail -30 "$log" >&2
    exit 1
  }
if ! grep -q "zui app check: ok" "$log"; then
  echo "zui-app-check did not report ok" >&2
  tail -30 "$log" >&2
  exit 1
fi

python3 - "$run/shot.png" "$baseline" "$update" <<'PY'
import sys
import warnings
from pathlib import Path
try:
    from PIL import Image, ImageChops
except Exception as exc:
    print(f"golden: Pillow is required: {exc}", file=sys.stderr)
    sys.exit(2)
warnings.filterwarnings("ignore", category=DeprecationWarning)

shot_path, baseline_path, update = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3] == "1"
shot = Image.open(shot_path).convert("RGB").crop((0, 0, 1280, 60))

if update or not baseline_path.exists():
    baseline_path.parent.mkdir(parents=True, exist_ok=True)
    shot.save(baseline_path)
    print(f"golden: baseline written to {baseline_path}")
    sys.exit(0)

baseline = Image.open(baseline_path).convert("RGB")
if baseline.size != shot.size:
    print(f"golden: size mismatch shot={shot.size} baseline={baseline.size}", file=sys.stderr)
    sys.exit(1)

diff = ImageChops.difference(shot, baseline)
pixels = list(diff.getdata())
changed = sum(1 for r, g, b in pixels if max(r, g, b) > 8)
mean = sum((r + g + b) / 3 for r, g, b in pixels) / (len(pixels) * 255.0) * 100.0
changed_pct = changed / len(pixels) * 100.0
print(f"golden: bar {shot.size[0]}x{shot.size[1]} changed={changed_pct:.2f}% mean={mean:.3f}%")
if changed_pct > 3.0 or mean > 1.0:
    print("golden: FAIL (threshold changed<=3.00% mean<=1.000%)", file=sys.stderr)
    sys.exit(1)
print("golden: ok")
PY
