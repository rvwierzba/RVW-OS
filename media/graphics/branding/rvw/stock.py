#!/usr/bin/env python3
# PROJECT:     RVW OS artwork
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Render the message box icons, the icon of programs without one and the arrows of the file dialogs
# COPYRIGHT:   Copyright 2026 RVW OS

# Needs cairosvg and Pillow. Normal builds use the checked-in images.

import io
import struct

import cairosvg
from PIL import Image

from render import path

BADGE = """<defs><linearGradient id="g" x2="0" y2="1"><stop stop-color="{0}"/><stop offset="1" stop-color="{1}"/>
</linearGradient></defs>"""
DOT = '<circle cx="24" cy="24" r="21" fill="url(#g)"/>'
LINE = '<path d="{}" fill="none" stroke="{}" stroke-width="{}" stroke-linecap="round" stroke-linejoin="round"/>'

ICONS = {
    "oic_hand": BADGE.format("#ff6b63", "#d9303a") + DOT + LINE.format("M17 17l14 14M31 17L17 31", "#fff", 4.4),
    "oic_note": BADGE.format("#4f9bff", "#2467e6") + DOT + LINE.format("M24 22.500v12", "#fff", 4.6)
    + '<circle cx="24" cy="14.500" r="2.900" fill="#fff"/>',
    "oic_ques": BADGE.format("#4f9bff", "#2467e6") + DOT
    + LINE.format("M17.500 18.500a6.500 6.500 0 1 1 9.600 5.700c-2.100 1.200-3.100 2.300-3.100 4.600", "#fff", 4.4)
    + '<circle cx="24" cy="35.200" r="2.700" fill="#fff"/>',
    "oic_bang": BADGE.format("#ffc83d", "#f59e0b")
    + '<path d="M24 7L43 40H5Z" fill="url(#g)" stroke="url(#g)" stroke-width="5" stroke-linejoin="round"/>'
    + LINE.format("M24 18v10.500", "#2a1c00", 4.6) + '<circle cx="24" cy="35.500" r="2.700" fill="#2a1c00"/>',
    "oic_sample": BADGE.format("#4f9bff", "#1fb59a")
    + '<rect x="4" y="7" width="40" height="34" rx="7" fill="#cfd9ea"/>'
    + '<path d="M4 17v-3a7 7 0 0 1 7-7h26a7 7 0 0 1 7 7v3z" fill="url(#g)"/>'
    + LINE.format("M12 25h15M12 32h22", "#5f7192", 3.2),
}
ARROWS = {
    "back": LINE.format("M40 24H9M21 11L8 24l13 13", "#3d8bfd", 5),
    "forward": LINE.format("M8 24h31M27 11l13 13-13 13", "#3d8bfd", 5),
    "up": LINE.format("M24 40V9M11 21L24 8l13 13", "#3d8bfd", 5),
}
STRIPS = {"hist": {0: "back", 1: "forward"}, "view": {8: "up"}}


def draw(body, size):
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 48 48">{body}</svg>'
    return Image.open(io.BytesIO(cairosvg.svg2png(svg.encode(), output_width=size, output_height=size))).convert("RGBA")


def icon(name):
    sizes = [16, 20, 24, 32, 40, 48, 64, 256] if name == "oic_sample" else [16, 20, 24, 32, 40, 48, 64]
    images = [draw(ICONS[name], size) for size in sizes]
    images[-1].save(path("subsystems", "win", "win32k", "user", "user32", "resources", name + ".ico"),
                    sizes=[(size, size) for size in sizes], append_images=images[:-1], bitmap_format="bmp")


def strip(name, kind, size):
    """Replaces some images of a 32-bit bitmap strip and keeps the others."""
    file = path("dll", "win32", "comctl32", f"idb_{name}_{kind}.bmp")
    with open(file, "rb") as stream:
        data = bytearray(stream.read())
    offset, = struct.unpack_from("<I", data, 10)
    width, height = struct.unpack_from("<ii", data, 18)
    assert struct.unpack_from("<H", data, 28)[0] == 32 and abs(height) == size
    for index, arrow in STRIPS[name].items():
        image = draw(ARROWS[arrow], size)
        for y in range(size):
            row = y if height < 0 else size - 1 - y
            for x in range(size):
                r, g, b, a = image.getpixel((x, y))
                struct.pack_into("4B", data, offset + 4 * (row * width + index * size + x), b, g, r, a)
    with open(file, "wb") as stream:
        stream.write(data)


if __name__ == "__main__":
    for entry in ICONS:
        icon(entry)
    for entry in STRIPS:
        strip(entry, "large", 24)
        strip(entry, "small", 16)
