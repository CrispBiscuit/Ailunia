#!/usr/bin/env bash
# M5 plugin smoke: load each installed plugin panel under the zui backend in a
# headless umbriel session and verify that it renders without script errors.
# Usage: tools/plugin-check.sh [name ...]
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
base=${AILUNIA_PLUGIN_CHECK_DIR:-/tmp/opencode/ailunia-plugins}
materialized=$HOME/.local/state/noctalia/plugins/materialized
mkdir -p "$base"

# name|plugin id|entry full id|source directory
plugins=(
  "lunar-calendar|cwhirly/lunar-calendar|cwhirly/lunar-calendar:panel|$materialized/community/lunar-calendar"
  "file-search|nightwatch75/file-search|nightwatch75/file-search:panel|$materialized/community/file-search"
  "cmd-runner|nocode-96/cmd-runner|nocode-96/cmd-runner:panel|$materialized/community/cmd-runner"
  "umbriel-settings|0rz0rz0rz/umbriel-settings|0rz0rz0rz/umbriel-settings:main|$materialized/community/umbriel-settings"
  "umbriel-companion|noctalia/umbriel-companion|noctalia/umbriel-companion:panel|$materialized/official/umbriel-companion"
  "liuguang|local/liuguang|local/liuguang:panel|$HOME/.config/noctalia/local-plugins/liuguang"
  "fixture|local/ailunia-fixture|local/ailunia-fixture:panel|$root/tests/fixtures/plugins/ailunia-fixture"
)

selected=("$@")
fail=0
for entry in "${plugins[@]}"; do
  IFS='|' read -r name id panel path <<<"$entry"
  if [ "${#selected[@]}" -gt 0 ]; then
    want=0
    for s in "${selected[@]}"; do
      [ "$s" = "$name" ] && want=1
    done
    [ "$want" = "1" ] || continue
  fi
  if [ ! -d "$path" ]; then
    echo "plugin: $name SKIP (missing $path)"
    continue
  fi
  run=$base/run-$name
  log=$base/check-$name.log
  if ! AILUNIA_RUN_DIR="$run" AILUNIA_SURFACE=plugin-custom AILUNIA_PLUGIN_ID="$id" \
    AILUNIA_PLUGIN_PATH="$path" AILUNIA_PLUGIN_PANEL="$panel" \
    "$root/tools/zui-app-check.sh" >"$log" 2>&1; then
    echo "plugin: $name RENDER FAIL"
    tail -20 "$log" >&2
    fail=1
    continue
  fi
  if ! grep -q "zui app check: ok" "$log"; then
    echo "plugin: $name NOT OK"
    tail -20 "$log" >&2
    fail=1
    continue
  fi
  # Ignore host-environment noise; only plugin/Luau/backend failures matter.
  if grep -E "\[ERR\]|script error|luau.*(error|failed)|no source path|renderer: .* failed" "$run/noctalia.log" \
      | grep -vE "secret|community_|pipewire|wireplumber" >/dev/null; then
    echo "plugin: $name LOG ERRORS"
    grep -E "\[ERR\]|script error|luau.*(error|failed)|no source path" "$run/noctalia.log" | tail -10 >&2
    fail=1
    continue
  fi
  cp "$run/shot.png" "$base/$name.png"
  echo "plugin: $name ok"
done

if [ "$fail" != "0" ]; then
  exit 1
fi

# Bar widgets exercise the same ui.* tree but render into the bar surface.
bar_plugins=(
  "ai-usagebar-rotate|local/ai-usagebar-rotate|local/ai-usagebar-rotate:bar|$HOME/.config/noctalia/local-plugins/ai-usagebar-rotate"
)
for entry in "${bar_plugins[@]}"; do
  IFS='|' read -r name id widget path <<<"$entry"
  if [ "${#selected[@]}" -gt 0 ]; then
    want=0
    for s in "${selected[@]}"; do
      [ "$s" = "$name" ] && want=1
    done
    [ "$want" = "1" ] || continue
  fi
  if [ ! -d "$path" ]; then
    echo "plugin: $name SKIP (missing $path)"
    continue
  fi
  run=$base/run-$name
  log=$base/check-$name.log
  if ! AILUNIA_RUN_DIR="$run" AILUNIA_SURFACE=plugin-bar AILUNIA_PLUGIN_ID="$id" \
    AILUNIA_PLUGIN_PATH="$path" AILUNIA_BAR_END="[\"$widget\"]" \
    "$root/tools/zui-app-check.sh" >"$log" 2>&1; then
    echo "plugin: $name (bar) RENDER FAIL"
    tail -20 "$log" >&2
    fail=1
    continue
  fi
  if ! grep -q "zui app check: ok" "$log"; then
    echo "plugin: $name (bar) NOT OK"
    fail=1
    continue
  fi
  cp "$run/shot.png" "$base/$name.png"
  echo "plugin: $name (bar) ok"
done

if [ "$fail" != "0" ]; then
  exit 1
fi
echo "plugin: ok"
