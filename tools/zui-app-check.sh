#!/usr/bin/env bash
# M1 smoke: run noctalia on the zui backend in a private headless umbriel session,
# then capture the screen. The bar must show boxes, text and icons.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
bin=${NOCTALIA_BIN:-$root/noctalia/build/ailunia}
if [ ! -x "$bin" ]; then
  bin=$root/noctalia/build/noctalia
fi
run=${AILUNIA_RUN_DIR:-/tmp/opencode/ailunia-zui-app}
seconds=${AILUNIA_SECONDS:-8}
config_home=$run/config
state_home=$run/state

if [ ! -x "$bin" ]; then
  echo "missing $bin; build it first (see docs/09-m0.md)" >&2
  exit 1
fi

fusermount -u "$run/gvfs" 2>/dev/null || true
# Fakes from an earlier headless run can survive and be adopted as an active
# recorder, which would suppress a fresh region overlay.
pkill -f "/tmp/opencode/.*/bin/[g]pu-screen-recorder" 2>/dev/null || true
rm -rf "$run" 2>/dev/null || { sleep 1; rm -rf "$run" 2>/dev/null || true; }
mkdir -p "$run/wallpapers" "$config_home/noctalia" "$state_home"
cp "$root/noctalia/assets/noctalia-wallpaper.png" "$run/wallpapers/ailunia.png"
plugin_src="$HOME/.config/noctalia/local-plugins/liuguang"
if [ -d "$plugin_src" ]; then
  mkdir -p "$config_home/noctalia/local-plugins"
  cp -a "$plugin_src" "$config_home/noctalia/local-plugins/"
fi
cp -a "$root/tests/fixtures/plugins/ailunia-fixture" "$config_home/noctalia/local-plugins/"
if [ -n "${AILUNIA_PLUGIN_PATH:-}" ]; then
  cp -a "$AILUNIA_PLUGIN_PATH" "$config_home/noctalia/local-plugins/"
fi
export XDG_RUNTIME_DIR="$run"
if [ "${AILUNIA_SURFACE:-}" = "screen-recorder-overlay" ]; then
  mkdir -p "$run/bin"
  cat >"$run/bin/slurp" <<'EOF'
#!/bin/sh
printf '640x360+320+180'
EOF
  cat >"$run/bin/gpu-screen-recorder" <<'EOF'
#!/bin/sh
sleep 600
EOF
  chmod +x "$run/bin/slurp" "$run/bin/gpu-screen-recorder"
  export PATH="$run/bin:$PATH"
fi
if [ -n "${AILUNIA_LOCK_TRANSITION_PROGRESS:-}" ]; then
  export NOCTALIA_LOCK_TRANSITION_PROGRESS="$AILUNIA_LOCK_TRANSITION_PROGRESS"
fi
if [ "${AILUNIA_LOCK_DISABLE_SCREENCOPY:-0}" = "1" ]; then
  export NOCTALIA_LOCK_DISABLE_SCREENCOPY=1
fi
printf '[general]\nshow_cheatsheet = false\n\n[output.HEADLESS-1]\nfocus_at_startup = true\n' > "$run/umbriel.toml"
if [ -n "${AILUNIA_SCALE:-}" ]; then
  printf 'scale = %s\n' "$AILUNIA_SCALE" >> "$run/umbriel.toml"
fi
cat > "$config_home/noctalia/config.toml" <<'EOF'
[shell]
setup_wizard_enabled = __SETUP_WIZARD__
telemetry_enabled = false
offline_mode = true
polkit_agent = false
clipboard_enabled = true

[wallpaper]
directory = "__WALLPAPER_DIR__"
enabled = true
fill_mode = "crop"

[wallpaper.default]
path = "__WALLPAPER__"

[lockscreen]
wallpaper = "__LOCK_WALLPAPER__"
blur_intensity = 0.5
tint_intensity = 0.2
transition = ["fade"]
transition_duration = __LOCK_TRANSITION_MS__

[backdrop]
enabled = __BACKDROP__
blur_intensity = 0.5
tint_intensity = 0.1

[shell.screen_corners]
enabled = __SCREEN_CORNERS__
size = 24

[plugins]
enabled = __PLUGINS_ENABLED__

[[plugins.source]]
kind = "path"
location = "__PLUGIN_SOURCE__"
name = "local"
enabled = true

[desktop_widgets]
enabled = __DESKTOP_WIDGETS_ENABLED__

[desktop_widgets.widget.fixture]
type = "__DESKTOP_WIDGET_TYPE__"
output = "HEADLESS-1"
cx = 640.0
cy = 360.0

[bar.main]
layer = "top"
position = "top"
thickness = 34
background_opacity = __BAR_OPACITY__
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
center = __BAR_CENTER__
end = __BAR_END__
EOF
if [ -n "${AILUNIA_BAR_END:-}" ]; then
  bar_center='[]'
  bar_end=$AILUNIA_BAR_END
elif [ "${AILUNIA_STATIC_BAR:-0}" = "1" ]; then
  bar_center='[]'
  bar_end='[]'
else
  bar_center='["clock"]'
  bar_end='["volume", "battery"]'
fi
plugins_enabled='["local/liuguang"]'
desktop_widgets_enabled=false
case "${AILUNIA_SURFACE:-}" in
  plugin-panel)
    plugins_enabled='["local/liuguang", "local/ailunia-fixture"]'
    ;;
  plugin-layer)
    if [ -n "${AILUNIA_PLUGIN_ID:-}" ]; then
      plugins_enabled="[\"$AILUNIA_PLUGIN_ID\"]"
    else
      plugins_enabled='["local/liuguang", "local/ailunia-fixture"]'
    fi
    ;;
  plugin-custom)
    if [ -n "${AILUNIA_PLUGIN_ID:-}" ]; then
      plugins_enabled="[\"$AILUNIA_PLUGIN_ID\"]"
    fi
    ;;
  screen-recorder-overlay)
    plugins_enabled='["noctalia/screen_recorder"]'
    ;;
  plugin-bar)
    if [ -n "${AILUNIA_PLUGIN_ID:-}" ]; then
      plugins_enabled="[\"$AILUNIA_PLUGIN_ID\"]"
    fi
    ;;
  plugin-desktop-widget)
    if [ -n "${AILUNIA_PLUGIN_ID:-}" ]; then
      plugins_enabled="[\"$AILUNIA_PLUGIN_ID\"]"
    else
      plugins_enabled='["local/liuguang", "local/ailunia-fixture"]'
    fi
    desktop_widgets_enabled=true
    ;;
  plugin-wallpaper-mask)
    plugins_enabled='["local/liuguang", "local/ailunia-fixture"]'
    desktop_widgets_enabled=true
    ;;
esac
sed -i -e "s/__SETUP_WIZARD__/${AILUNIA_SETUP_WIZARD:-false}/" \
  -e "s|__BAR_CENTER__|$bar_center|" -e "s|__BAR_END__|$bar_end|" \
  -e "s|__WALLPAPER__|${AILUNIA_WALLPAPER:-$root/noctalia/assets/noctalia-wallpaper.png}|" \
  -e "s|__WALLPAPER_DIR__|$run/wallpapers|" \
  -e "s|__LOCK_WALLPAPER__|${AILUNIA_LOCK_WALLPAPER:-${AILUNIA_WALLPAPER:-$root/noctalia/assets/noctalia-wallpaper.png}}|" \
  -e "s/__LOCK_TRANSITION_MS__/${AILUNIA_LOCK_TRANSITION_MS:-400}/" \
  -e "s/__BACKDROP__/${AILUNIA_BACKDROP:-false}/" \
  -e "s/__SCREEN_CORNERS__/${AILUNIA_SCREEN_CORNERS:-false}/" \
  -e "s/__DESKTOP_WIDGETS_ENABLED__/$desktop_widgets_enabled/" \
  -e "s|__DESKTOP_WIDGET_TYPE__|${AILUNIA_DESKTOP_WIDGET_TYPE:-local/ailunia-fixture:widget}|" \
  -e "s|__BAR_OPACITY__|${AILUNIA_BAR_OPACITY:-1.0}|" \
  -e "s|__PLUGIN_SOURCE__|$config_home/noctalia/local-plugins|" \
  -e "s|__PLUGINS_ENABLED__|$plugins_enabled|" \
  "$config_home/noctalia/config.toml"
if [ "${AILUNIA_SURFACE:-}" = "session-countdown" ]; then
  cat >>"$config_home/noctalia/config.toml" <<'EOF'

[shell.session]
actions = [{ action = "command", command = "true", label = "Countdown", countdown_seconds = 60 }]
EOF
fi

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
  tail -30 "$run/umbriel.log" >&2
  exit 1
fi
echo "display: $display"

mkdir -p "$run/share/dbus-1/services"
cat > "$run/share/dbus-1/services/org.freedesktop.secrets.service" <<'EOF'
[D-BUS Service]
Name=org.freedesktop.secrets
Exec=/bin/false
EOF

XDG_CONFIG_HOME="$config_home" XDG_STATE_HOME="$state_home" XDG_CACHE_HOME="$run/cache" \
  XDG_DATA_HOME="$run/data" XDG_DATA_DIRS="$run/share:/usr/share:/run/current-system/sw/share" \
  WAYLAND_DISPLAY="$(basename "$display")" XDG_RUNTIME_DIR="$run" \
  NOCTALIA_RENDERER="${AILUNIA_RENDERER:-zui}" \
  AILUNIA_MASK_WALLPAPER="${AILUNIA_MASK_WALLPAPER:-$root/noctalia/assets/noctalia-wallpaper.png}" \
  dbus-run-session -- "$bin" \
  >"$run/noctalia.log" 2>&1 &
app_pid=$!

sleep 4
if ! kill -0 "$app_pid" 2>/dev/null; then
  echo "noctalia exited before the screenshot" >&2
  tail -40 "$run/noctalia.log" >&2
  kill -9 "$umbriel_pid" 2>/dev/null || true
  exit 1
fi

ipc() {
  XDG_CONFIG_HOME="$config_home" XDG_STATE_HOME="$state_home" XDG_CACHE_HOME="$run/cache" \
    XDG_DATA_HOME="$run/data" WAYLAND_DISPLAY="$(basename "$display")" XDG_RUNTIME_DIR="$run" \
    "$bin" msg "$@" >>"$run/ipc.log" 2>&1 || true
}

grab() {
  WAYLAND_DISPLAY="$(basename "$display")" XDG_RUNTIME_DIR="$run" grim "$1" 2>/dev/null || true
}

if [ "${AILUNIA_LOCK:-0}" = "1" ]; then
  grab "$run/pre-lock.png"
  XDG_CONFIG_HOME="$config_home" XDG_STATE_HOME="$state_home" XDG_CACHE_HOME="$run/cache" \
    XDG_DATA_HOME="$run/data" WAYLAND_DISPLAY="$(basename "$display")" XDG_RUNTIME_DIR="$run" \
    "$bin" msg session lock >/dev/null 2>&1 || true
  sleep "${AILUNIA_LOCK_WAIT:-8}"
  if [ -z "${AILUNIA_SURFACE:-}" ] && [ -z "${AILUNIA_LOCK_TRANSITION_PROGRESS:-}" ] \
      && [ -s "$run/pre-lock.png" ]; then
    # The first lock frame can be delayed under headless (D-Bus/MPRIS, font atlas
    # or GPU warm-up). Probe until the screen changes so a slow start is not
    # mistaken for "no lock screen".
    probes=${AILUNIA_LOCK_READY_TIMEOUT:-20}
    while [ "$probes" -gt 0 ]; do
      grab "$run/lock-probe.png"
      if python3 - "$run/pre-lock.png" "$run/lock-probe.png" <<'PY'
import sys
import warnings

warnings.filterwarnings("ignore", category=DeprecationWarning)
try:
    from PIL import Image, ImageChops
    before = Image.open(sys.argv[1]).convert("RGB")
    after = Image.open(sys.argv[2]).convert("RGB")
except Exception:
    raise SystemExit(1)
if before.size != after.size:
    raise SystemExit(0)
pixels = list(ImageChops.difference(before, after).getdata())
changed = sum(1 for r, g, b in pixels if max(r, g, b) > 8)
raise SystemExit(0 if changed / len(pixels) > 0.05 else 1)
PY
      then
        break
      fi
      probes=$((probes - 1))
      sleep 1
    done
  fi
fi

WAYLAND_DISPLAY="$(basename "$display")" XDG_RUNTIME_DIR="$run" umbriel msg cheatsheet-close >/dev/null 2>&1 || true
sleep 0.5
WAYLAND_DISPLAY="$(basename "$display")" XDG_RUNTIME_DIR="$run" umbriel msg cheatsheet-close >/dev/null 2>&1 || true
sleep 0.5

case "${AILUNIA_SURFACE:-}" in
  launcher)
    ipc panel-open launcher
    sleep 1
    ;;
  control-center)
    ipc panel-open control-center
    sleep 3
    ;;
  control-center-audio)
    ipc panel-open control-center audio
    sleep 1
    ;;
  settings)
    ipc settings-open
    sleep 1
    ;;
  notification)
    ipc notification-show Ailunia "M3 notification"
    sleep 0.5
    ;;
  osd)
    WAYLAND_DISPLAY="$(basename "$display")" XDG_RUNTIME_DIR="$run" umbriel msg output-focus-next >/dev/null 2>&1 || true
    ipc osd-show volume 50
    sleep 1
    ;;
  clipboard)
    ipc clipboard-copy "Ailunia M3 clipboard"
    ipc panel-open clipboard
    sleep 1
    ;;
  wallpaper)
    ipc panel-open wallpaper
    sleep 1
    ;;
  session)
    ipc panel-open session
    sleep 1
    ;;
  session-countdown)
    ipc panel-open session command
    sleep 1
    ;;
  desktop-editor)
    ipc desktop-widgets-edit
    sleep 1
    ;;
  screen-corners)
    sleep 0.2
    ;;
  plugin-panel)
    sleep 5
    ipc panel-open local/ailunia-fixture:panel
    sleep 2
    ;;
  plugin-custom)
    sleep 5
    ipc panel-open "${AILUNIA_PLUGIN_PANEL:?AILUNIA_PLUGIN_PANEL is required}"
    sleep 2
    ;;
  plugin-bar)
    sleep 5
    ;;
  plugin-layer)
    sleep 5
    ;;
  screen-recorder-overlay)
    sleep 3
    ipc plugin noctalia/screen_recorder:service all start region
    sleep 3
    ;;
  plugin-desktop-widget)
    sleep 5
    ;;
  plugin-wallpaper-mask)
    sleep 8
    ;;
esac

WAYLAND_DISPLAY="$(basename "$display")" XDG_RUNTIME_DIR="$run" grim "$run/shot.png" 2>"$run/grim.log" || true

sleep "$seconds"
kill "$app_pid" 2>/dev/null || true
pkill -TERM -f "$bin" 2>/dev/null || true
sleep 1
pkill -KILL -f "$bin" 2>/dev/null || true
kill -9 "$umbriel_pid" 2>/dev/null || true
pkill -f "/tmp/opencode/.*/bin/[g]pu-screen-recorder" 2>/dev/null || true

if [ "${AILUNIA_RENDERER:-zui}" = "zui" ] && ! grep -q "renderer: zui" "$run/noctalia.log"; then
  echo "zui backend was not selected" >&2
  tail -40 "$run/noctalia.log" >&2
  exit 1
fi
if grep -q "zui: submit failed" "$run/noctalia.log"; then
  echo "zui submit failed" >&2
  grep "zui:" "$run/noctalia.log" >&2
  exit 1
fi
if [ ! -s "$run/shot.png" ]; then
  echo "no screenshot at $run/shot.png" >&2
  cat "$run/grim.log" >&2 || true
  exit 1
fi

fusermount -u "$run/gvfs" 2>/dev/null || true
echo "screenshot: $run/shot.png"
echo "log: $run/noctalia.log"
echo "zui app check: ok"
