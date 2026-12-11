"""Recognize the fully revealed login panel in the default headless lock fixture."""
import sys

from PIL import Image, ImageChops


def max_channel(image):
    red, green, blue = image.split()
    return ImageChops.lighter(ImageChops.lighter(red, green), blue)


def login_frame(desktop, shot):
    if desktop.size != shot.size:
        return False
    width, height = shot.size
    if width < 4 or height < 4:
        return False
    diff = max_channel(ImageChops.difference(desktop, shot))
    if sum(diff.histogram()[9:]) <= width * height * 0.05:
        return False

    # The login panel has long horizontal control borders across the center.
    # A solid lock curtain or just the blurred wallpaper can pass the delta alone.
    left, right = width * 3 // 8, width * 5 // 8
    top = height // 2
    edges = max_channel(ImageChops.difference(
        shot.crop((left, top, right, height - 1)),
        shot.crop((left, top + 1, right, height)),
    ))
    first = None
    for y in range(edges.height):
        row = edges.crop((0, y, edges.width, y + 1))
        if sum(row.histogram()[13:]) >= edges.width * 0.85:
            if first is None:
                first = y
            elif y - first >= height // 30:
                return True
    return False


if __name__ == "__main__":
    with Image.open(sys.argv[1]) as desktop, Image.open(sys.argv[2]) as shot:
        sys.exit(0 if login_frame(desktop.convert("RGB"), shot.convert("RGB")) else 1)
