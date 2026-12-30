#!/usr/bin/env python3
# PROJECT:     RVW OS artwork
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Render the icon of the Control Panel
# COPYRIGHT:   Copyright 2026 RVW OS

# Needs cairosvg and Pillow. Normal builds use the checked-in images.

from render import path
from stock import draw

ICON = ('<defs><linearGradient id="a" x2="0" y2="1"><stop stop-color="#5cc3ff"/><stop offset="1" stop-color="#1b6fe0"/>'
        '</linearGradient><linearGradient id="b" x2="0" y2="1"><stop stop-color="#fdfeff"/><stop offset="1" stop-color="#dbe8f7"/>'
        '</linearGradient></defs>'
        '<rect x="2.500" y="6" width="43" height="36" rx="6.500" fill="url(#a)"/>'
        '<rect x="6" y="9.500" width="36" height="29" rx="3.800" fill="url(#b)"/>'
        '<path d="M16.500 15.200a6.800 6.800 0 1 0 6.800 6.800h-6.800z" fill="#2f86ee"/>'
        '<path d="M18.700 13a6.800 6.800 0 0 1 6.800 6.800h-6.800z" fill="#ffb020"/>'
        '<rect x="28.500" y="14.500" width="10" height="5.400" rx="2.700" fill="#2fbf8f"/><circle cx="35.700" cy="17.200" r="1.900" fill="#fff"/>'
        '<rect x="28.500" y="23.100" width="10" height="5.400" rx="2.700" fill="#9db2ca"/><circle cx="31.300" cy="25.800" r="1.900" fill="#fff"/>'
        '<rect x="9.700" y="32.400" width="28.800" height="2.200" rx="1.100" fill="#b4c7dd"/>'
        '<rect x="9.700" y="32.400" width="16" height="2.200" rx="1.100" fill="#2f86ee"/><circle cx="25.700" cy="33.500" r="2.900" fill="#1b6fe0"/>')

# Every place of the shell that shows the Control Panel
FILES = (22, 36, 137, 321, 330)


def main():
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    images = [draw(ICON, size) for size in sizes]
    for number in FILES:
        images[-1].save(path("dll", "win32", "shell32", "res", "icons", f"{number}.ico"),
                        sizes=[(size, size) for size in sizes], append_images=images[:-1])


if __name__ == "__main__":
    main()
