#!/usr/bin/env bash
# Control Center in Solid mode must retain its own background over a translucent bar.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
mkdir -p "${AILUNIA_CALENDAR_DIR:-/tmp/opencode}"
work=$(mktemp -d "${AILUNIA_CALENDAR_DIR:-/tmp/opencode}/calendar-background.XXXXXX")
python3 - "$work/wallpaper.png" <<'PY'
from PIL import Image, ImageDraw
import sys
wall = Image.new("RGB", (1280, 720))
draw = ImageDraw.Draw(wall)
for x in range(0, wall.width, 48):
    draw.rectangle((x, 0, x+47, wall.height-1), fill=(255, 215, 120) if x % 96 else (150, 235, 255))
wall.save(sys.argv[1])
PY
for opacity in 1 0.5; do
  env AILUNIA_RUN_DIR="$work/bar-$opacity" AILUNIA_SURFACE=control-center-calendar \
    AILUNIA_BAR_OPACITY="$opacity" AILUNIA_PANEL_TRANSPARENCY=solid AILUNIA_STATIC_BAR=1 \
    AILUNIA_WALLPAPER="$work/wallpaper.png" AILUNIA_SECONDS=0 "$root/tools/zui-app-check.sh"
done
python3 - "$work" <<'PY'
from pathlib import Path
from PIL import Image, ImageChops, ImageStat
import sys
folder = Path(sys.argv[1])
solid, translucent = [Image.open(folder / f"bar-{n}" / "shot.png").convert("RGB") for n in ("1", "0.5")]
wall = Image.open(folder / "wallpaper.png").convert("RGB")
if solid.size != wall.size or translucent.size != wall.size:
    sys.exit("calendar check requires a 1280x720 headless output")
# These strips are inside the outer panel and outside the cards.
regions = {
    "title": (535, 66, 755, 83),
    "sidebar gutter": (415, 170, 421, 435),
    "agenda gutter": (719, 170, 726, 435),
}
def delta(a, b, region):
    return max(ImageStat.Stat(ImageChops.difference(a.crop(region), b.crop(region))).mean)
def color_distance(a, b):
    return max(abs(x-y) for x, y in zip(a, b))
# Reject the home page or a missing calendar: only the two-column calendar
# has an uninterrupted gutter here with a card on either side.
panel = solid.getpixel((625, 73))
for y in (250, 305, 400):
    if color_distance(panel, solid.getpixel((722, y))) > 3:
        sys.exit("reference does not show the calendar and agenda gutter")
for x in (710, 736):
    if color_distance(panel, solid.getpixel((x, 300))) < 6:
        sys.exit("calendar or agenda card missing from reference")
if delta(wall, translucent, (20, 200, 120, 440)) > 3:
    sys.exit("test wallpaper is not visible outside the panel")
drifts = []
for name, region in regions.items():
    if delta(wall, solid, region) < 60:
        sys.exit(f"reference has no panel background at {name}")
    drift = delta(solid, translucent, region)
    print(f"{name}: mean channel difference {drift:.2f}/255")
    drifts.append(drift)
print(f"calendar captures: {folder}")
if max(drifts) > 3:
    sys.exit("bar transparency changed the solid calendar background")
PY
