#!/usr/bin/env bash
# M0 gate: shim unit/ABI tests, release build, headless rectangle, noctalia version.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)

cd "$root/zui-shim"
echo "== zui-shim: tests"
zig build test
echo "== zui-shim: release"
zig build --release=fast
echo "== zui-shim: headless smoke"
./examples/headless-smoke.sh

if [ -x "$root/noctalia/build/noctalia" ]; then
  echo "== noctalia: version"
  "$root/noctalia/build/noctalia" --version
else
  echo "== noctalia: build/noctalia missing; run the meson build from docs/09-m0.md"
fi

echo "== M0 gate: ok"
