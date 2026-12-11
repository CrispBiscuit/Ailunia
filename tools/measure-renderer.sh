#!/usr/bin/env bash
# Sample one noctalia renderer (zui or gles) in a private headless umbriel session.
# Usage: tools/measure-renderer.sh zui|gles [seconds] [binary]
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
renderer=${1:?usage: measure-renderer.sh zui|gles [seconds] [binary]}
seconds=${2:-60}
bin=${3:-$root/noctalia/build-rel/ailunia}
if [ ! -x "$bin" ]; then
  bin=$root/noctalia/build-rel/noctalia
fi
if [ ! -x "$bin" ]; then
  bin=$root/noctalia/build/ailunia
fi
if [ ! -x "$bin" ]; then
  bin=$root/noctalia/build/noctalia
fi
if [ ! -x "$bin" ]; then
  echo "missing noctalia binary" >&2
  exit 1
fi

run=${AILUNIA_RUN_DIR:-/tmp/opencode/ailunia-measure-$renderer}
config_home=$run/config
state_home=$run/state
fusermount -u "$run/gvfs" 2>/dev/null || true
rm -rf "$run"
mkdir -p "$run" "$config_home/noctalia" "$state_home"
export XDG_RUNTIME_DIR="$run"
: > "$run/umbriel.toml"
cat > "$config_home/noctalia/config.toml" <<'EOF'
[shell]
setup_wizard_enabled = false
telemetry_enabled = false
polkit_agent = false
clipboard_enabled = false
offline_mode = true

[bar.main]
layer = "top"
position = "top"
thickness = 34
background_opacity = 1.0
compositor_blur = false
radius = 12
margin_ends = 180
margin_edge = 10
padding = 14
widget_spacing = 6
shadow = false
auto_hide = false
reserve_space = true
start = ["launcher", "wallpaper"]
center = ["clock"]
end = ["volume", "battery"]
EOF

WLR_BACKENDS=headless WLR_HEADLESS_OUTPUTS=1 WLR_RENDERER=gles2 WLR_LIBINPUT_NO_DEVICES=1 LIBSEAT_BACKEND=noop \
  umbriel -c "$run/umbriel.toml" >"$run/umbriel.log" 2>&1 &
umbriel_pid=$!
disown "$umbriel_pid" 2>/dev/null || true
display=""
for _ in $(seq 100); do
  display=$(find "$run" -maxdepth 1 -type s -name 'wayland-*' | head -1 || true)
  [ -n "$display" ] && break
  sleep 0.1
done
if [ -z "$display" ]; then
  echo "umbriel did not start" >&2
  tail -20 "$run/umbriel.log" >&2
  exit 1
fi

XDG_CONFIG_HOME="$config_home" XDG_STATE_HOME="$state_home" XDG_CACHE_HOME="$run/cache" \
  XDG_DATA_HOME="$run/data" WAYLAND_DISPLAY="$(basename "$display")" XDG_RUNTIME_DIR="$run" \
  NOCTALIA_RENDERER="$renderer" dbus-run-session -- "$bin" >"$run/noctalia.log" 2>&1 &
session_pid=$!

app_pid=""
for _ in $(seq 150); do
  app_pid=$(pgrep -f "^$bin$" 2>/dev/null | while read -r p; do
    if tr '\0' '\n' <"/proc/$p/environ" 2>/dev/null | grep -qx "XDG_RUNTIME_DIR=$run"; then
      echo "$p"
      break
    fi
  done | head -1 || true)
  [ -n "$app_pid" ] && break
  sleep 0.1
done
if [ -z "$app_pid" ]; then
  echo "noctalia did not start" >&2
  tail -30 "$run/noctalia.log" >&2
  kill -9 "$umbriel_pid" 2>/dev/null || true
  exit 1
fi
echo "renderer=$renderer pid=$app_pid bin=$bin" >&2

sleep 5
: > "$run/samples.txt"
for _ in $(seq "$seconds"); do
  if [ ! -d "/proc/$app_pid" ]; then
    break
  fi
  awk '/^Rss:/{r=$2}/^Pss:/{p=$2}/^Pss_File:/{f=$2}/^Pss_Anon:/{a=$2}
       END{printf "%d %d %d %d\n", r+0, p+0, f+0, a+0}' "/proc/$app_pid/smaps_rollup" >>"$run/samples.txt" 2>/dev/null || true
  sleep 1
done

read -r rss_max pss_max file_max anon_max < <(
  awk '{if($1>r)r=$1; if($2>p)p=$2; if($3>f)f=$3; if($4>a)a=$4} END{printf "%d %d %d %d\n",r,p,f,a}' "$run/samples.txt"
)
read -r rss_end pss_end file_end anon_end < <(tail -1 "$run/samples.txt")
samples=$(wc -l <"$run/samples.txt")
pss_median=$(awk '{print $2}' "$run/samples.txt" | sort -n | awk '{a[NR]=$1} END{print (NR%2)?a[(NR+1)/2]:(a[NR/2]+a[NR/2+1])/2}')

printf 'renderer=%s samples=%s\n' "$renderer" "$samples"
printf 'RSS  max=%.1f end=%.1f MB\n' "$(awk -v v="$rss_max" 'BEGIN{print v/1024}')" "$(awk -v v="$rss_end" 'BEGIN{print v/1024}')"
printf 'PSS  max=%.1f median=%.1f end=%.1f MB\n' "$(awk -v v="$pss_max" 'BEGIN{print v/1024}')" "$(awk -v v="$pss_median" 'BEGIN{print v/1024}')" "$(awk -v v="$pss_end" 'BEGIN{print v/1024}')"
printf 'File max=%.1f end=%.1f MB\n' "$(awk -v v="$file_max" 'BEGIN{print v/1024}')" "$(awk -v v="$file_end" 'BEGIN{print v/1024}')"
printf 'Anon max=%.1f end=%.1f MB\n' "$(awk -v v="$anon_max" 'BEGIN{print v/1024}')" "$(awk -v v="$anon_end" 'BEGIN{print v/1024}')"
echo "log: $run/noctalia.log"

kill "$session_pid" 2>/dev/null || true
pkill -TERM -f "$bin" 2>/dev/null || true
sleep 1
pkill -KILL -f "$bin" 2>/dev/null || true
kill -9 "$umbriel_pid" 2>/dev/null || true
fusermount -u "$run/gvfs" 2>/dev/null || true
