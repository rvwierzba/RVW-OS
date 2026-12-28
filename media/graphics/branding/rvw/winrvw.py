#!/usr/bin/env python3
# PROJECT:     RVW OS artwork
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Render the icons of WinRVW and of the account, and the tool bar images
# COPYRIGHT:   Copyright 2026 RVW OS

# Needs cairosvg and Pillow. Normal builds use the checked-in images.

import struct

from PIL import Image

from render import path
from stock import LINE, draw

BLUE, GREEN, RED, AMBER = "#3d8bfd", "#2fbf8f", "#ef5350", "#f5a623"
BOX = ('<path d="M8 17l16-8 16 8v17l-16 8-16-8z" fill="{0}"/><path d="M8 17l16 8 16-8-16-8z" fill="#fff" opacity=".35"/>'
       '<path d="M24 25v17l16-8V17z" fill="#000" opacity=".18"/>')
BADGE = '<circle cx="35" cy="35" r="10" fill="{}"/>'

ICON = ('<defs><linearGradient id="a" x2="1" y2="1"><stop stop-color="#2f6bff"/><stop offset="1" stop-color="#2fbf8f"/>'
        '</linearGradient></defs><rect x="3" y="3" width="42" height="42" rx="10" fill="url(#a)"/>'
        '<path d="M12 18l12-6 12 6v13l-12 6-12-6z" fill="#fff"/><path d="M24 24v13l12-6V18z" fill="#b9d3f5"/>'
        '<path d="M12 18l12 6 12-6-12-6z" fill="#dfeafc"/><path d="M18 15l12 6v6" fill="none" stroke="#2f6bff" stroke-width="2.600"/>')
ACCOUNT = (ICON[:ICON.index('<path')] + '<circle cx="24" cy="19" r="7" fill="#fff"/>'
           '<path d="M10.500 38c1.500-7.500 7-11 13.500-11s12 3.500 13.500 11z" fill="#fff"/>')
TOOLS = (
    BOX.format(BLUE) + BADGE.format(GREEN) + LINE.format("M35 30v10M30 35h10", "#fff", 3),
    BOX.format(BLUE) + BADGE.format(AMBER) + LINE.format("M35 30v9M31 36l4 4 4-4", "#fff", 3),
    BOX.format(BLUE) + BADGE.format(GREEN) + LINE.format("M30 35l4 4 6-7", "#fff", 3),
    '<rect x="10" y="6" width="28" height="36" rx="4" fill="#dfe8f6"/>' + LINE.format("M16 15h16M16 22h16M16 29h10", "#6b85ab", 3),
    LINE.format("M10 14h28M19 14V9h10v5", RED, 4) + '<path d="M13 18h22l-2 24H15z" fill="' + RED + '"/>'
    + LINE.format("M20 24v12M28 24v12", "#fff", 2.6),
    '<circle cx="21" cy="21" r="12" fill="' + BLUE + '" fill-opacity=".25" stroke="' + BLUE + '" stroke-width="4"/>'
    + LINE.format("M30 30l10 10", BLUE, 5),
    '<circle cx="24" cy="24" r="17" fill="' + BLUE + '"/>' + LINE.format("M24 23v10", "#fff", 4)
    + '<circle cx="24" cy="15.500" r="2.600" fill="#fff"/>',
)


def main():
    folder = ("base", "applications", "winrvw", "res")
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    for body, target in ((ICON, path(*folder, "winrvw.ico")),
                         (ACCOUNT, path("base", "applications", "rvwaccount", "rvwaccount.ico"))):
        images = [draw(body, size) for size in sizes]
        images[-1].save(target, sizes=[(size, size) for size in sizes], append_images=images[:-1])
    strip = Image.new("RGBA", (32 * len(TOOLS), 32))
    for index, tool in enumerate(TOOLS):
        strip.paste(draw(tool, 32), (32 * index, 0))
    rows = strip.transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes("raw", "BGRA")
    header = struct.pack("<IiiHHIIiiII", 40, strip.width, strip.height, 1, 32, 0, len(rows), 2835, 2835, 0, 0)
    with open(path(*folder, "toolbar.bmp"), "wb") as target:
        target.write(b"BM" + struct.pack("<IHHI", 54 + len(rows), 0, 0, 54) + header + rows)


if __name__ == "__main__":
    main()
