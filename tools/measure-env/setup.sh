#!/usr/bin/env bash
# Create an isolated Ailunia measurement environment for one buildvariant.
# Usage: setup.sh <variant> <source-tree> <build-dir>
#
#   variant    name of the env dir (e.g. base, new). Stored under
#              ${AILUNIA_MEASURE_ROOT:-$HOME/.local/state/ailunia-measure}/<variant>
#   source-tree  repository checkout whose noctalia/lib/assets is used
#   build-dir    meson build directory containing `ailunia`
#
# The environment starts with the daily shell config, the full plugin registry
# and materialized plugin code, but no per-plugin runtime data. Enabled plugins
# are the 12 public ones (the local ai-usagebar plugin is removed and stdout is
# added back), bars keep the daily layout. Runs headless at 2560x1600, scale 1.25.
#
# Note: this mirrors the current machine's daily config. On another machine,
# adjust the HOME config paths below to your own daily shell first.
set -euo pipefail

variant=$1
src=$2
build=$3
root=${AILUNIA_MEASURE_ROOT:-$HOME/.local/state/ailunia-measure}/$variant

if [[ -d $root ]]; then
  # Leftover gvfs and document-portal FUSE mounts inside the isolated runtime
  # dir cannot be removed with rm -rf, so unmount them and clear the rest.
  for mount in gvfs doc; do
    fusermount -u "$root/runtime/$mount" 2>/dev/null || true
  done
  find "$root" -mindepth 1 -maxdepth 1 ! -name runtime -exec rm -rf {} +
  find "$root/runtime" -mindepth 1 -maxdepth 1 ! -name gvfs ! -name doc -exec rm -rf {} +
fi
mkdir -p "$root"/{config/noctalia,config/umbriel,state/noctalia/plugins,data,cache,runtime}
chmod 700 "$root/runtime"

# Plugin registry and materialized plugin code, but no per-plugin runtime data,
# so every run starts from the same cold state.
cp -a "$HOME/.config/noctalia/local-plugins" "$root/config/noctalia/local-plugins"
cp -a "$HOME/.config/noctalia/config.toml" "$root/config/noctalia/config.toml"
cp -a "$HOME/.local/state/noctalia/plugins/materialized" "$root/state/noctalia/plugins/materialized"
cp -a "$HOME/.local/state/noctalia/plugins/sources" "$root/state/noctalia/plugins/sources"
cp -a "$HOME/.local/state/noctalia/plugin-cache" "$root/state/noctalia/plugin-cache"

# Settings: daily bars and widgets, with the local ai-usagebar plugin removed so
# the enabled set is exactly the 12 public plugins, plus the stdout widget that
# starts the remaining one.
cp "$HOME/.local/state/noctalia/settings.toml" "$root/state/noctalia/settings.toml"
python3 - "$root/state/noctalia/settings.toml" <<'PY'
import re
import sys

path = sys.argv[1]
lines = open(path).read().splitlines(keepends=True)
out = []
skipping = False
for line in lines:
    if line.startswith('['):
        skipping = line.startswith('[widget.bar_rot]') or line.startswith('[widget.local_ai_usagebar]')
    if skipping:
        continue
    if re.fullmatch(r'\s*"local/ai-usagebar-rotate",\s*\n', line):
        continue
    out.append(line.replace('"bar_rot", ', '').replace(', "bar_rot"', ''))
text = ''.join(out)
text = text.replace(
    'center = [ "super-caffeine", "date", "clock", "media", "bar_5", "audio_visualizer", "notifications" ]',
    'center = [ "stdout", "super-caffeine", "date", "clock", "media", "bar_5", "audio_visualizer", "notifications" ]',
)
text += '\n[widget.stdout]\ntype = "tordex/stdout:bar"\n'
open(path, 'w').write(text)
PY

# One deterministic 2560x1600 test wallpaper for both variants.
mkdir -p "$root/wallpaper"
python3 - "$root/wallpaper/test.png" <<'PY'
import sys
from PIL import Image

width, height = 2560, 1600
image = Image.new("RGB", (width, height))
pixels = image.load()
for y in range(height):
    for x in range(width):
        pixels[x, y] = ((x * 7 + y * 3) % 256, (x * 2 + y * 5) % 256, (x * 3 + y * 11) % 256)
image.save(sys.argv[1])
PY

cat > "$root/config/umbriel/config.toml" <<'EOF'
[output.HEADLESS-1]
mode = "2560x1600@60"
scale = 1.25
EOF

cat > "$root/run.sh" <<EOF
#!/usr/bin/env bash
set -euo pipefail
export XDG_RUNTIME_DIR=$root/runtime
export XDG_CONFIG_HOME=$root/config
export XDG_STATE_HOME=$root/state
export XDG_DATA_HOME=$root/data
export XDG_CACHE_HOME=$root/cache
export NOCTALIA_LIBRARY_ASSETS_DIR=$src/noctalia/lib/assets
export NOCTALIA_APP_ASSETS_DIR=$src/noctalia/assets
unset WAYLAND_DISPLAY
export WLR_BACKENDS=headless
export WLR_HEADLESS_OUTPUTS=1
cd $root
exec dbus-run-session -- umbriel -c $root/config/umbriel/config.toml -s $build/ailunia
EOF
chmod +x "$root/run.sh"

echo "ready: $root/run.sh -> $build/ailunia"