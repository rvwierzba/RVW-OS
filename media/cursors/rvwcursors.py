#!/usr/bin/env python3
# PROJECT:     RVW OS artwork
# LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
# PURPOSE:     Draw the black RVW OS pointers from the shapes of the user32 cursors
# COPYRIGHT:   Copyright 2026 RVW OS

# Run from anywhere: python3 media/cursors/rvwcursors.py

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(HERE, "..", "..", "subsystems", "win", "win32k", "user", "user32", "resources"))

import curgen  # noqa: E402

GLOW = (0x18 / 255.0, 0xB4 / 255.0, 0xDC / 255.0)
GLOW_OPACITY = 0.42
TOP = (0x3C / 255.0, 0x46 / 255.0, 0x58 / 255.0)
RING = (0x24 / 255.0, 0x9C / 255.0, 0xFF / 255.0, 1.0)

# The file names are the ones Settings uses for the pointers it writes
FILES = {
    "ocr_normal.cur": "arrow", "ocr_help.cur": "helpsel", "ocr_appstarting.ani": "busy", "ocr_wait.ani": "wait",
    "ocr_cross.cur": "cross", "ocr_ibeam.cur": "ibeam", "ocr_no.cur": "unavail", "ocr_sizens.cur": "ns",
    "ocr_sizewe.cur": "ew", "ocr_sizenwse.cur": "nwse", "ocr_sizenesw.cur": "nesw", "ocr_sizeall.cur": "move",
    "ocr_up.cur": "up", "ocr_hand.cur": "link", "ocr_pen.cur": "pen",
}


def swap(color):
    return {curgen.WHITE: curgen.BLACK, curgen.BLACK: curgen.WHITE, curgen.BLUE: RING}.get(color, color)


def black(layers):
    first = layers[0]
    if first[1] == curgen.BLACK:
        return layers
    return [(shape, swap(fill), swap(line)) for shape, fill, line in layers]


def render_rows(layers, size):
    scale = size / float(curgen.CANVAS)
    pixels = [[0.0, 0.0, 0.0, 0.0] for _ in range(size * size)]
    halo = [0.0] * (size * size)
    for shape, _, line in layers:
        for index, amount in curgen.coverage(shape, size, curgen.OUTLINE if line else 0.0).items():
            halo[index] = max(halo[index], amount)
    radius = max(1, int(round(1.1 * scale)))
    for index, amount in enumerate(curgen.box_blur(curgen.box_blur(halo, size, radius), size, radius)):
        alpha = min(1.0, amount * 1.3) * GLOW_OPACITY
        pixels[index] = [GLOW[0] * alpha, GLOW[1] * alpha, GLOW[2] * alpha, alpha]
    for shape, fill, line in layers:
        if line:
            curgen.composite(pixels, curgen.coverage(shape, size, curgen.OUTLINE), line)
        inner = curgen.coverage(shape, size, 0.0)
        if fill != curgen.BLACK or not line:
            curgen.composite(pixels, inner, fill)
            continue
        top, bottom = shape.box[1] * scale, shape.box[3] * scale
        for index, amount in inner.items():
            fade = max(0.0, 1.0 - 1.6 * (index // size - top) / max(1.0, bottom - top))
            curgen.composite(pixels, {index: amount}, tuple(channel * fade for channel in TOP) + (1.0,))
    rows = []
    for j in range(size):
        row = bytearray()
        for r, g, b, a in pixels[j * size:(j + 1) * size]:
            row += bytes(min(255, int(round(v / a * 255))) for v in (r, g, b)) if a > 0 else b"\0\0\0"
            row.append(min(255, int(round(a * 255))))
        rows.append(bytes(row))
    return rows


def main():
    curgen.render_rows = render_rows
    for name, layers, hotspot in curgen.CURSORS:
        if name not in FILES:
            continue
        if callable(layers):
            data = curgen.animated_file(lambda frame, source=layers: black(source(frame)), hotspot)
        else:
            data = curgen.cursor_file(black(layers), hotspot)
        extension = os.path.splitext(name)[1]
        with open(os.path.join(HERE, "rvw_" + FILES[name] + extension), "wb") as target:
            target.write(data)


if __name__ == "__main__":
    main()
