"""Check the visible parts of the recorder fixture's 640x360+320+180 selection."""
import sys
from math import isfinite
from statistics import median

from PIL import Image, ImageChops, ImageStat


def check(before, after, scale):
    if before.size != after.size or not isfinite(scale) or scale <= 0:
        raise ValueError("invalid output size or scale")
    width, height = before.size
    left, top, right, bottom = (round(v * scale) for v in (320, 180, 960, 540))
    distance = max(4, round(8 * scale))
    border = max(1, round(scale))
    checked = 0
    for name, vertical, start, stop, edge, sign in (
        ("left", True, top, bottom, left, -1),
        ("right", True, top, bottom, right - 1, 1),
        ("top", False, left, right, top, -1),
        ("bottom", False, left, right, bottom - 1, 1),
    ):
        span = height if vertical else width
        depth = width if vertical else height
        if not distance <= edge < depth - distance:
            continue  # This edge falls outside the output at this scale.
        samples = range(max(start + distance, 0), min(stop - distance, span), max(1, round(3 * scale)))
        contrast, inside_change, dim = [], [], []
        for v in samples:
            def point(offset):
                axis = edge + sign * offset
                return (axis, v) if vertical else (v, axis)

            ring = after.getpixel(point(border))
            inside = after.getpixel(point(-distance))
            outside = after.getpixel(point(distance))
            original = before.getpixel(point(distance))
            contrast.append(min(max(abs(a - b) for a, b in zip(ring, adjacent)) for adjacent in (inside, outside)))
            inside_change.append(max(abs(a - b) for a, b in zip(inside, before.getpixel(point(-distance)))))
            if max(original) >= 16:
                dim.append(sum(outside) / sum(original))
        if not contrast:
            continue
        checked += 1
        # Allow raster/rounding noise; the fixture uses an accent ring, a clear
        # inside and approximately 40% black outside all four visible sides.
        if median(contrast) < 16:
            raise ValueError(f"{name}: no frame around the selected region")
        if median(inside_change) > 8:
            raise ValueError(f"{name}: overlay changed pixels inside the selection")
        if dim and not 0.2 < median(dim) < 0.9:
            raise ValueError(f"{name}: outside brightness is {median(dim):.2f} of its pre-recording value")
    if not checked:
        raise ValueError("no selection edge visible")
    interior = (left + distance, top + distance, min(right, width) - distance, min(bottom, height) - distance)
    if interior[2] <= interior[0] or interior[3] <= interior[1]:
        raise ValueError("no selection interior visible")
    difference = ImageChops.difference(before.crop(interior), after.crop(interior))
    if max(ImageStat.Stat(difference).mean) > 8:
        raise ValueError("overlay changed the capture interior")


if __name__ == "__main__":
    try:
        with Image.open(sys.argv[1]) as before, Image.open(sys.argv[2]) as after:
            check(before.convert("RGB"), after.convert("RGB"), float(sys.argv[3]))
    except ValueError as error:
        sys.exit(f"recorder overlay: {error}")
