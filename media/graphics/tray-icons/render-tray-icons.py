#!/usr/bin/env python3
"""
PROJECT:     LiberNT shell
LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
PURPOSE:     Render the notification area status icons from Fluent glyphs
COPYRIGHT:   Copyright 2026 Ahmed ARIF <arif.ing@outlook.com>
"""

import math
import re
import struct
import sys
import zlib
from pathlib import Path

SIZES = (16, 18, 20, 22, 24, 26, 28, 31, 32, 35, 40, 44, 48)
WHITE = (0xFF, 0xFF, 0xFF, 0xFF)
RED = (0xE8, 0x11, 0x23, 0xFF)
YELLOW = (0xFF, 0xC8, 0x00, 0xFF)
INK = (0x10, 0x10, 0x10, 0xFF)
LIGHT_GLYPH = (0x19, 0x19, 0x19, 0xFF)


FLUENT = Path(__file__).resolve().parent / "fluent"
SHELL = Path(__file__).resolve().parents[3] / "base/shell/shellframe/res/icons"


def svg_contours(name, s):
    files = {}
    for folder in (SHELL, FLUENT):
        for f in folder.glob("ic_fluent_%s_*.svg" % name):
            parts = f.stem[len("ic_fluent_%s_" % name):].split("_")
            if len(parts) == 2 and (parts[1] == "regular" or folder == FLUENT):
                files[int(parts[0])] = f
    text = files[min(files, key=lambda n: (abs(n - s), -n))].read_text()
    box = float(re.search(r'viewBox="0 0 ([\d.]+)', text).group(1))
    toks = re.findall(r"[MLHVCZ]|-?(?:\d+\.?\d*|\.\d+)(?:e-?\d+)?", re.search(r' d="([^"]+)"', text).group(1))
    contours, cur = [], []
    x = y = 0.0
    i = 0
    cmd = None

    def num():
        nonlocal i
        i += 1
        return float(toks[i - 1])

    while i < len(toks):
        if toks[i] in "MLHVCZ":
            cmd = toks[i]
            i += 1
            if cmd == "Z":
                if cur:
                    contours.append(cur)
                    x, y = cur[0]
                cur = []
                continue
        if cmd == "M":
            if cur:
                contours.append(cur)
            x, y = num(), num()
            cur = [(x, y)]
            cmd = "L"
        elif cmd == "L":
            x, y = num(), num()
            cur.append((x, y))
        elif cmd == "H":
            x = num()
            cur.append((x, y))
        elif cmd == "V":
            y = num()
            cur.append((x, y))
        elif cmd == "C":
            p = [num() for _ in range(6)]
            for k in range(1, 17):
                t = k / 16.0
                u = 1.0 - t
                cur.append((u * u * u * x + 3 * u * u * t * p[0] + 3 * u * t * t * p[2] + t * t * t * p[4],
                            u * u * u * y + 3 * u * u * t * p[1] + 3 * u * t * t * p[3] + t * t * t * p[5]))
            x, y = p[4], p[5]
    if cur:
        contours.append(cur)
    return box, contours


def coverage(contours, scale, ox, oy, s, sub=16):
    edges = []
    for c in contours:
        pts = [(px * scale + ox, py * scale + oy) for px, py in c]
        for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
            if y0 != y1:
                edges.append((x0, y0, x1, y1))
    cov = [0.0] * (s * s)
    for j in range(s * sub):
        yc = (j + 0.5) / sub
        xs = sorted((x0 + (yc - y0) * (x1 - x0) / (y1 - y0), 1 if y1 > y0 else -1)
                    for x0, y0, x1, y1 in edges if min(y0, y1) <= yc < max(y0, y1))
        row = (j // sub) * s
        wind = 0
        for k in range(len(xs) - 1):
            wind += xs[k][1]
            if not wind:
                continue
            a, b = max(xs[k][0], 0.0), min(xs[k + 1][0], float(s))
            for px in range(int(math.floor(a)), int(math.ceil(b))):
                cov[row + px] += (min(b, px + 1) - max(a, px)) / sub
    return [min(1.0, v) for v in cov]


def over(dst, cov, rgba):
    for p, a in enumerate(cov):
        a *= rgba[3] / 255.0
        if a <= 0.0:
            continue
        r, g, b, da = dst[p]
        oa = a + da * (1.0 - a)
        dst[p] = tuple((rgba[q] * a + (r, g, b)[q] * da * (1.0 - a)) / oa for q in range(3)) + (oa,)


class Fluent:
    def __init__(self, glyph):
        self.glyph = glyph

    def pixels(self, s, light):
        box, contours = svg_contours(self.glyph, s)
        out = [(0.0, 0.0, 0.0, 0.0)] * (s * s)
        over(out, coverage(contours, s / box, 0.0, 0.0, s), LIGHT_GLYPH if light else WHITE)
        return [tuple(int(round(v)) for v in px[:3]) + (int(round(px[3] * 255)),) for px in out]


def rounded(x0, y0, x1, y1, r, hole=False):
    pts = []
    for cx, cy, a in ((x1 - r, y0 + r, -90), (x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180)):
        for k in range(9):
            t = math.radians(a + k * 11.25)
            pts.append((cx + r * math.cos(t), cy + r * math.sin(t)))
    return pts[::-1] if hole else pts


def outline(x0, y0, x1, y1, r, w):
    return [rounded(x0, y0, x1, y1, r), rounded(x0 + w, y0 + w, x1 - w, y1 - w, max(r - w, 0.1), True)]


USB_STICK = (outline(5, 7, 15, 18, 2, 1) + outline(6.5, 2, 13.5, 8, 1, 1) + [rounded(8.4, 4, 9.4, 5.6, 0.2)] +
             [rounded(10.6, 4, 11.6, 5.6, 0.2)])


def battery(level):
    shape = outline(1, 5.5, 17.2, 14.5, 2.6, 1) + [rounded(17.9, 8.2, 19.2, 11.8, 0.6)]
    if level:
        shape.append(rounded(3, 7.5, 3 + 12.2 * level, 12.5, 0.9))
    return shape


def ring(cx, cy, r):
    return [(cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a))) for a in range(0, 360, 6)]


class Glyph:
    """A Fluent glyph, its unlit part drawn faint under it, with an optional small badge at the bottom right"""

    def __init__(self, glyph, faint=None, badge=None):
        self.glyph = glyph
        self.faint = faint
        self.badge = badge

    def cover(self, glyph, s):
        if not isinstance(glyph, str):
            return coverage(glyph, s / 20.0, 0.0, 0.0, s)
        box, contours = svg_contours(glyph, s)
        return coverage(contours, s / box, 0.0, 0.0, s)

    def pixels(self, s, light):
        ink = LIGHT_GLYPH if light else WHITE
        lit = self.cover(self.glyph, s)
        faint = self.cover(self.faint, s) if self.faint else [0.0] * (s * s)
        out = [(0.0, 0.0, 0.0, 0.0)] * (s * s)
        if self.badge:
            r = s * 0.23
            cx, cy = s - r, s - r
            keep = [1.0 - v for v in coverage([ring(cx, cy, r + max(1.0, s / 16.0))], 1.0, 0.0, 0.0, s)]
            lit = [a * b for a, b in zip(lit, keep)]
            faint = [a * b for a, b in zip(faint, keep)]
        over(out, faint, ink[:3] + (0x59,))
        over(out, lit, ink)
        if self.badge == "lock":
            box, contours = svg_contours("lock_closed", s)
            k = 2.3 * r / box
            over(out, coverage(contours, k, cx - box * k / 2, cy - box * k / 2, s), ink)
        elif self.badge:
            over(out, coverage([ring(cx, cy, r)], 1.0, 0.0, 0.0, s), YELLOW if self.badge == "warn" else RED)
            t = r * 0.17
            if self.badge == "warn":
                mark = [rounded(cx - t, cy - r * 0.62, cx + t, cy + r * 0.12, t * 0.9), ring(cx, cy + r * 0.48, t * 1.25)]
                over(out, coverage(mark, 1.0, 0.0, 0.0, s), INK)
            else:
                d = r * 0.42
                for q in (1, -1):
                    bar = [(cx - d - t * 0.7, cy - q * (d - t * 0.7)), (cx - d + t * 0.7, cy - q * (d + t * 0.7)),
                           (cx + d + t * 0.7, cy + q * (d - t * 0.7)), (cx + d - t * 0.7, cy + q * (d + t * 0.7))]
                    over(out, coverage([bar], 1.0, 0.0, 0.0, s), WHITE)
        return [tuple(int(round(v)) for v in px[:3]) + (int(round(px[3] * 255)),) for px in out]


NETSHELL = "dll/shellext/netshell/res/tray/"
STOBJECT = "dll/shellext/stobject/resources/tray/"
GUARD = "base/applications/rvwguard/tray/"

ICONS = (
    (NETSHELL + "wired.ico", Glyph("desktop")),
    (NETSHELL + "wired_warn.ico", Glyph("desktop", badge="warn")),
    (NETSHELL + "wired_x.ico", Glyph("desktop", badge="x")),
    (NETSHELL + "wifi_1.ico", Glyph("wifi_1")),
    (NETSHELL + "wifi_2.ico", Glyph("wifi_2", "wifi_1")),
    (NETSHELL + "wifi_3.ico", Glyph("wifi_3", "wifi_1")),
    (NETSHELL + "wifi_4.ico", Glyph("wifi_4", "wifi_1")),
    (NETSHELL + "wifi_warn.ico", Glyph("wifi_1", badge="warn")),
    (NETSHELL + "wifi_1_lock.ico", Glyph("wifi_1", badge="lock")),
    (NETSHELL + "wifi_2_lock.ico", Glyph("wifi_2", "wifi_1", badge="lock")),
    (NETSHELL + "wifi_3_lock.ico", Glyph("wifi_3", "wifi_1", badge="lock")),
    (NETSHELL + "wifi_4_lock.ico", Glyph("wifi_4", "wifi_1", badge="lock")),
    (NETSHELL + "wifi_x.ico", Glyph("wifi_off")),
    (STOBJECT + "battery_0.ico", Glyph(battery(0))),
    (STOBJECT + "battery_1.ico", Glyph(battery(0.3))),
    (STOBJECT + "battery_2.ico", Glyph(battery(0.5))),
    (STOBJECT + "battery_3.ico", Glyph(battery(0.8))),
    (STOBJECT + "battery_4.ico", Glyph(battery(1))),
    (STOBJECT + "battery_charge_0.ico", Glyph("battery_charge")),
    (STOBJECT + "battery_charge_1.ico", Glyph("battery_charge")),
    (STOBJECT + "battery_charge_2.ico", Glyph("battery_charge")),
    (STOBJECT + "battery_charge_3.ico", Glyph("battery_charge")),
    (STOBJECT + "battery_charge_4.ico", Glyph("battery_charge")),
    (STOBJECT + "battery_error.ico", Glyph(battery(0), badge="x")),
    (STOBJECT + "power_ac.ico", Glyph("plug_connected")),
    (STOBJECT + "speaker_0.ico", Fluent("speaker_0")),
    (STOBJECT + "speaker_1.ico", Fluent("speaker_1")),
    (STOBJECT + "speaker_2.ico", Fluent("speaker_2")),
    (STOBJECT + "speaker_3.ico", Fluent("speaker_2")),
    (STOBJECT + "speaker_mute.ico", Fluent("speaker_mute")),
    (STOBJECT + "usb.ico", Glyph(USB_STICK)),
    (STOBJECT + "bluetooth.ico", Fluent("bluetooth")),
    (GUARD + "protected.ico", Glyph("shield_checkmark")),
    (GUARD + "preparing.ico", Glyph("shield")),
    (GUARD + "off.ico", Glyph("shield", badge="warn")),
)


def render(draw, s, light=False):
    return draw.pixels(s, light)


def ico(frames):
    head = struct.pack("<HHH", 0, 1, len(frames))
    dirs = b""
    blobs = b""
    off = 6 + 16 * len(frames)
    for s, px in frames:
        xor = b"".join(bytes((px[j * s + i][2], px[j * s + i][1], px[j * s + i][0], px[j * s + i][3]))
                       for j in reversed(range(s)) for i in range(s))
        stride = ((s + 31) // 32) * 4
        mask = b""
        for j in reversed(range(s)):
            row = bytearray(stride)
            for i in range(s):
                if px[j * s + i][3] == 0:
                    row[i // 8] |= 0x80 >> (i % 8)
            mask += bytes(row)
        bih = struct.pack("<IiiHHIIiiII", 40, s, 2 * s, 1, 32, 0, len(xor) + len(mask), 0, 0, 0, 0)
        blob = bih + xor + mask
        dirs += struct.pack("<BBBBHHII", s, s, 0, 0, 1, 32, len(blob), off + len(blobs))
        blobs += blob
    return head + dirs + blobs


def png(w, h, rows):
    raw = b"".join(b"\x00" + bytes(r) for r in rows)

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def preview(path, sizes, zoom, only):
    bgs = ((0x20, 0x20, 0x20), (0xF3, 0xF3, 0xF3), (0x1F, 0x4E, 0x8C))
    icons = [e for e in ICONS if not only or any(o in e[0] for o in only.split(","))]
    cell = max(sizes) * zoom + 8
    w = len(sizes) * len(bgs) * cell
    h = len(icons) * cell
    img = [[0x30, 0x30, 0x30] * w for _ in range(h)]
    for r, (name, draw) in enumerate(icons):
        for si, s in enumerate(sizes):
            px = render(draw, s)
            for bi, bg in enumerate(bgs):
                ox = (si * len(bgs) + bi) * cell + 4
                oy = r * cell + 4
                for j in range(s * zoom):
                    row = img[oy + j]
                    for i in range(s * zoom):
                        p = px[(j // zoom) * s + i // zoom]
                        a = p[3] / 255.0
                        for q in range(3):
                            row[(ox + i) * 3 + q] = int(round(p[q] * a + bg[q] * (1 - a)))
    Path(path).write_bytes(png(w, h, img))


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "--preview":
        sizes = tuple(int(v) for v in sys.argv[3].split(","))
        preview(sys.argv[2], sizes, int(sys.argv[4]), sys.argv[5] if len(sys.argv) > 5 else None)
        return
    root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[3]
    for name, draw in ICONS:
        out = root / name
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(ico([(s, render(draw, s)) for s in SIZES]))
        out.with_name(out.stem + "_light.ico").write_bytes(ico([(s, render(draw, s, True)) for s in SIZES]))


if __name__ == "__main__":
    main()
