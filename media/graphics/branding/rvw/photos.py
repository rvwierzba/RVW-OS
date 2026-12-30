#!/usr/bin/env python3
# PROJECT:     RVW OS artwork
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Render the icon of the picture viewer
# COPYRIGHT:   Copyright 2026 RVW OS

# Needs cairosvg and Pillow. Normal builds use the checked-in image.

from render import path
from stock import draw

ICON = ('<defs><linearGradient id="a" x2="1" y2="1"><stop stop-color="#7a5cff"/><stop offset="1" stop-color="#1f9bff"/>'
        '</linearGradient><clipPath id="c"><rect x="9" y="12" width="30" height="24" rx="4"/></clipPath></defs>'
        '<rect x="3" y="3" width="42" height="42" rx="10" fill="url(#a)"/>'
        '<g clip-path="url(#c)"><path d="M9 12h30v24H9z" fill="#eaf3ff"/><circle cx="31" cy="19" r="3.600" fill="#ffb020"/>'
        '<path d="M5 38l13-15 9 10 5-5 11 12z" fill="#2fbf8f"/><path d="M5 38l13-15 6.500 7.200L17 40z" fill="#1f9e78"/></g>')


def main():
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    images = [draw(ICON, size) for size in sizes]
    images[-1].save(path("base", "applications", "rvwphotos", "res", "rvwphotos.ico"), sizes=[(size, size) for size in sizes],
                    append_images=images[:-1])


if __name__ == "__main__":
    main()
