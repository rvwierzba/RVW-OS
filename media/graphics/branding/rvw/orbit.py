#!/usr/bin/env python3
# PROJECT:     RVW OS artwork
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Render the icons of Orbit Explorer, a folder with the planet of Orbit, and of Logseq Note, a notepad
# COPYRIGHT:   Copyright 2026 RVW OS

# Needs cairosvg and Pillow. Normal builds use the checked-in images.

from render import path
from stock import draw

SIZES = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]

FOLDER = (
    '<defs><linearGradient id="b" x2="0" y2="1"><stop stop-color="#9a7bf0"/><stop offset="1" stop-color="#5d7be0"/></linearGradient>'
    '<linearGradient id="f" x2="1" y2="1"><stop stop-color="#cba6f7"/><stop offset="1" stop-color="#6fa8fb"/></linearGradient>'
    '<radialGradient id="p" cx=".38" cy=".34" r=".8"><stop stop-color="#34344a"/><stop offset="1" stop-color="#15151f"/></radialGradient></defs>'
    '<path d="M3 11.500A3.500 3.500 0 0 1 6.500 8h10.200c1 0 1.900.4 2.500 1.100L21.800 12H41.500A3.500 3.500 0 0 1 45 15.500V36a4 4 0 0 1-4 4H7a4 4 0 0 1-4-4z" fill="url(#b)"/>'
    '<path d="M3 19a3 3 0 0 1 3-3h36a3 3 0 0 1 3 3v17.500a4.500 4.500 0 0 1-4.500 4.500h-33A4.500 4.500 0 0 1 3 36.500z" fill="url(#f)"/>'
    '<path d="M6 16h36a3 3 0 0 1 3 3v1.100a3 3 0 0 0-3-3H6a3 3 0 0 0-3 3V19a3 3 0 0 1 3-3z" fill="#fff" opacity=".45"/>'
)

# The far half of the ring goes behind the planet
PLANET = (
    '<g transform="translate(24 28.500) rotate(-20)">'
    '<path d="M-13.500 0A13.500 4.700 0 0 1 13.500 0" fill="none" stroke="#fff" stroke-width="{ring}" opacity=".75"/>'
    '<circle r="{planet}" fill="url(#p)"/>'
    '<path d="M-13.500 0A13.500 4.700 0 0 0 13.500 0" fill="none" stroke="#fff" stroke-width="{ring}"/>'
    '<circle cx="-9.800" cy="3.300" r="{moon}" fill="#fab387" stroke="#15151f" stroke-width="1"/></g>'
)

NOTEPAD = (
    '<defs><linearGradient id="t" x2="1" y2="0"><stop stop-color="#0b4a56"/><stop offset="1" stop-color="#1d7f86"/></linearGradient></defs>'
    '<path d="M8 9a3 3 0 0 1 3-3h26a3 3 0 0 1 3 3v32a3 3 0 0 1-3 3H11a3 3 0 0 1-3-3z" fill="#c9d6e2"/>'
    '<path d="M8 9a3 3 0 0 1 3-3h26a3 3 0 0 1 3 3v29a3 3 0 0 1-3 3H11a3 3 0 0 1-3-3z" fill="#fbfdff"/>'
    '<path d="M8 9a3 3 0 0 1 3-3h26a3 3 0 0 1 3 3v6H8z" fill="url(#t)"/>'
    '{rings}<g stroke="#7fbfc0" stroke-width="{line}" stroke-linecap="round"><path d="M13.500 21.500h21"/><path d="M13.500 27.500h21"/><path d="M13.500 33.500h10"/></g>'
    '<g transform="translate(43.500 23.500) rotate(45)"><path d="M-3 0a1.500 1.500 0 0 1 1.500-1.500h3A1.500 1.500 0 0 1 3 0v2.500h-6z" fill="#ef7d6b"/>'
    '<path d="M-3 2.500h6v2h-6z" fill="#d5dbe2"/><path d="M-3 4.500h6V20h-6z" fill="#ffc23d"/><path d="M1 4.500h2V20H1z" fill="#f0a31c"/>'
    '<path d="M-3 20h6L0 26z" fill="#f6dcb8"/><path d="M-1.200 23.600h2.400L0 26z" fill="#2b3440"/></g>'
)
RINGS = "".join('<path d="M%s 3.500v6" stroke="#8fd0d0" stroke-width="2" stroke-linecap="round"/>' % x for x in (14, 20.6, 27.3, 34))


def folder(size):
    small = size <= 24
    return FOLDER + PLANET.format(ring=2.6 if small else 1.7, planet=7.6 if small else 6.8, moon=2.9 if small else 2.3)


def notepad(size):
    return NOTEPAD.format(rings=RINGS if size > 20 else "", line=3 if size <= 24 else 2)


def save(target, icon):
    images = [draw(icon(size), size) for size in SIZES]
    images[-1].save(target, sizes=[(size, size) for size in SIZES], append_images=images[:-1])
    return images


def main():
    save(path("base", "applications", "orbit", "orbit.ico"), folder)
    save(path("base", "applications", "notepad", "res", "note.ico"), notepad)
    save(path("base", "applications", "orbit", "note.ico"), notepad)


if __name__ == "__main__":
    main()
