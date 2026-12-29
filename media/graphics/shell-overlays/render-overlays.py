#!/usr/bin/env python3
"""
PROJECT:     RVW OS shell
LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
PURPOSE:     Draw the small round arrow that marks a shortcut
COPYRIGHT:   Copyright 2026 Rafa Wierzba
"""

import struct
from pathlib import Path

from PIL import Image, ImageDraw

SCALE = 16
# Icon size: diameter of the badge
SIZES = {16: 8, 20: 9, 24: 11, 32: 13, 40: 15, 48: 17, 56: 19, 64: 21, 96: 28, 128: 34, 256: 56}


def draw(size, badge):
    full = size * SCALE
    d = badge * SCALE
    image = Image.new("RGBA", (full, full), (0, 0, 0, 0))
    pen = ImageDraw.Draw(image)
    top = full - d
    pen.ellipse((0, top, d - 1, full - 1), fill=(255, 255, 255, 255))
    rim = max(SCALE // 2, d // 18)
    pen.ellipse((rim, top + rim, d - 1 - rim, full - 1 - rim), fill=(30, 110, 235, 255))
    u = d / 100.0

    def at(x, y):
        return x * u, top + y * u

    w = max(SCALE, round(11 * u))
    pen.line([at(33, 67), at(65, 35)], fill=(255, 255, 255, 255), width=w)
    pen.line([at(39, 32), at(68, 32), at(68, 61)], fill=(255, 255, 255, 255), width=w, joint="curve")
    return image.resize((size, size), Image.LANCZOS)


def frame(image):
    s = image.width
    px = image.load()
    xor = b"".join(bytes((px[x, y][2], px[x, y][1], px[x, y][0], px[x, y][3])) for y in reversed(range(s)) for x in range(s))
    mask = bytearray()
    for y in reversed(range(s)):
        row = bytearray((s + 31) // 32 * 4)
        for x in range(s):
            if px[x, y][3] == 0:
                row[x // 8] |= 0x80 >> (x % 8)
        mask += row
    return struct.pack("<IiiHHIIiiII", 40, s, 2 * s, 1, 32, 0, len(xor) + len(mask), 0, 0, 0, 0) + xor + mask


def main():
    out = Path(__file__).resolve().parents[3] / "dll/win32/shell32/res/icons/30.ico"
    blobs = [(size, frame(draw(size, badge))) for size, badge in SIZES.items()]
    offset = 6 + 16 * len(blobs)
    head = struct.pack("<HHH", 0, 1, len(blobs))
    for size, blob in blobs:
        head += struct.pack("<BBBBHHII", size & 0xFF, size & 0xFF, 0, 0, 1, 32, len(blob), offset)
        offset += len(blob)
    out.write_bytes(head + b"".join(blob for size, blob in blobs))


if __name__ == "__main__":
    main()
