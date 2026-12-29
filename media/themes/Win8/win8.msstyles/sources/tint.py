"""
PROJECT:     RVW OS themes
LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
PURPOSE:     Give the neutral greys of the visual style the blue tone of the Dark and Light themes, flat tabs and thin arrows
COPYRIGHT:   Copyright 2026 RVW OS

python3 sources/tint.py    run once over the bitmaps and the INI files, a second run changes nothing
"""

import re
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parents[1]
DARK = ((16, (9, 12, 17)), (25, (15, 20, 27)), (28, (17, 22, 30)), (32, (17, 22, 30)), (38, (22, 28, 38)), (43, (24, 31, 42)),
        (48, (28, 36, 48)), (56, (34, 43, 56)), (64, (41, 51, 66)), (90, (62, 73, 92)), (110, (84, 96, 116)))
LIGHT = ((225, (220, 227, 237)), (235, (230, 237, 247)), (240, (238, 244, 252)), (249, (244, 247, 252)))
# The text of an unselected tab, lost against its background in the original
TAB_TEXT = "112 112 112"
TABS = {"NORMAL": ((17, 22, 30), (28, 36, 48), (121, 186, 255)), "LIGHT": ((238, 244, 252), (226, 235, 247), (0, 96, 190))}


def tint(grey, table):
    if not table[0][0] <= grey <= table[-1][0]:
        return None
    for (low, a), (high, b) in zip(table, table[1:]):
        if low <= grey <= high:
            t = (grey - low) / (high - low)
            return tuple(round(x + (y - x) * t) for x, y in zip(a, b))
    return None


def bitmaps():
    for path in sorted((HERE / "bitmaps").glob("*.bmp")):
        table = DARK if path.name.startswith("NORMAL_") else LIGHT if path.name.startswith("LIGHT_") else None
        with Image.open(path) as source:
            if not table or source.mode != "RGB":
                continue
            image = source.copy()
        px, changed = image.load(), False
        for y in range(image.height):
            for x in range(image.width):
                r, g, b = px[x, y]
                color = tint(r, table) if r == g == b else None
                if color:
                    px[x, y] = color
                    changed = True
        if changed:
            image.save(path)


def tabs():
    """Normal, hot, selected, disabled and focused: flat, with a line in the accent color under the selected one"""
    for scheme, (page, hot, accent) in TABS.items():
        for path in sorted((HERE / "bitmaps").glob(scheme + "_TABITEM*.bmp")):
            with Image.open(path) as source:
                size = source.size
            image, cell = Image.new("RGB", size, page), size[1] // 5
            for state in (1, 2, 4):
                top = state * cell
                if state == 1:
                    image.paste(hot, (1, top + 2, size[0] - 1, top + cell - 2))
                else:
                    image.paste(accent, (3, top + cell - 2, size[0] - 3, top + cell))
            image.save(path)
        page_image = HERE / "bitmaps" / (scheme + "_TABPANEEDGE.bmp")
        with Image.open(page_image) as source:
            size = source.size
        Image.new("RGB", size, page).save(page_image)
        body = HERE / "bitmaps" / (scheme + "_TABBACKGROUND.bmp")
        with Image.open(body) as source:
            size = source.size
        Image.new("RGB", size, page).save(body)


def chevrons():
    """The arrow of a drop-down list: a thin chevron instead of a small triangle, in the color of each state"""
    key = (255, 0, 255)
    for path in sorted((HERE / "bitmaps").glob("*_COMBOBUTTONGLYPH.bmp")):
        with Image.open(path) as source:
            image = source.convert("RGB")
        cell = image.height // 4
        for state in range(4):
            top = state * cell
            box = [(x, y) for y in range(top, top + cell) for x in range(image.width)]
            ink = next(image.getpixel(at) for at in box if image.getpixel(at) != key)
            for at in box:
                image.putpixel(at, key)
            for x in range(1, 8):
                image.putpixel((x, top + 5 - abs(x - 4)), ink)
        image.save(path)


def texts():
    for path in sorted((HERE / "textfiles").glob("*.INI")):
        raw = path.read_bytes()
        out, table, tab = [], DARK, False
        for line in raw.decode("utf-8-sig").split("\n"):
            section = re.match(r"\[(.+)\]", line)
            if section:
                name = section[1]
                table = LIGHT if re.match(r"\w*Light::", name) else DARK
                tab = bool(re.search(r"(?:^|::)Tab\b", name))
            entry = re.match(r"(\w+)(\s*=\s*)(\d+) (\d+) (\d+)(\s*)$", line)
            if entry:
                key, grey = entry[1].lower(), int(entry[3])
                if tab and table is DARK and key == "textcolor" and line.split("=")[1].strip() == TAB_TEXT:
                    line = "%s%s%s%s" % (entry[1], entry[2], "176 186 201", entry[6])
                elif entry[3] == entry[4] == entry[5] and "text" not in key:
                    color = tint(grey, table)
                    if color:
                        line = "%s%s%d %d %d%s" % (entry[1], entry[2], *color, entry[6])
            out.append(line)
        head = b"\xef\xbb\xbf" if raw.startswith(b"\xef\xbb\xbf") else b""
        path.write_bytes(head + "\n".join(out).encode())


if __name__ == "__main__":
    bitmaps()
    tabs()
    chevrons()
    texts()
