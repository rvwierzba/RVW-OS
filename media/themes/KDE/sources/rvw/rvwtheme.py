#!/usr/bin/env python3
# PROJECT:     RVW OS themes
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Generate the RVW Dark and RVW Light global themes and their round caption buttons
# COPYRIGHT:   Copyright 2026 RVW OS

import json
import os
import re
import sys

CELL = 28
DISC = 20
STEP = 32
STATES = ("active", "hover", "pressed", "inactive", "hover-inactive", "pressed-inactive", "deactivated")

GLYPHS = {
    "close": ("ic_fluent_dismiss_12_regular.svg", 12),
    "maximize": ("ic_fluent_square_12_regular.svg", 12),
    "minimize": ("ic_fluent_subtract_12_regular.svg", 12),
    "restore": ("ic_fluent_square_multiple_16_regular.svg", 16),
}

DISCS = {
    "close": ("#f2605a", "#ff7d77", "#c9413b"),
    "minimize": ("#f0b43c", "#ffc95e", "#c98f1f"),
    "maximize": ("#3dbf55", "#5fd975", "#2a9640"),
    "restore": ("#3dbf55", "#5fd975", "#2a9640"),
}

THEMES = {
    "dark": {
        "id": "org.rvwos.dark",
        "name": "RVW Dark",
        "decoration": "rvw-dark",
        "base": "earzu-dark",
        "look": "org.libernt.earzudark",
        "dark_captions": True,
        "idle": ("#8a9099", 0.45),
        "idle_glyph": ("#ffffff", 0.75),
        "glyph": ("#141416", 0.85),
    },
    "light": {
        "id": "org.rvwos.light",
        "name": "RVW Light",
        "decoration": "rvw-light",
        "base": "earzu",
        "look": "org.libernt.earzu",
        "dark_captions": False,
        "idle": ("#000000", 0.12),
        "idle_glyph": ("#000000", 0.5),
        "glyph": ("#141416", 0.85),
    },
}

LAYOUT = """var dock = new Panel
dock.location = "bottom"
dock.alignment = "center"
dock.lengthMode = "fit"
dock.height = 72
dock.floating = "always"
dock.hiding = "none"
dock.addWidget("org.libernt.earzu.start")
dock.addWidget("org.kde.plasma.icontasks")

var tray = new Panel
tray.location = "bottom"
tray.alignment = "right"
tray.lengthMode = "fit"
tray.height = 72
tray.addWidget("org.kde.plasma.systemtray")
tray.addWidget("org.kde.plasma.digitalclock")
"""


def read(path):
    with open(path, encoding="utf-8", newline="") as source:
        return source.read()


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as target:
        target.write(text)


def replace_once(text, old, new):
    if text.count(old) != 1:
        sys.exit("expected one %r, found %d" % (old, text.count(old)))
    return text.replace(old, new)


def glyph_path(folder, name):
    paths = re.findall(r'<path d="([^"]+)"', read(os.path.join(folder, name)))
    if len(paths) != 1:
        sys.exit("%s: expected one path" % name)
    return paths[0]


def button(folder, kind, theme):
    name, size = GLYPHS[kind]
    path = glyph_path(folder, name)
    normal, hover, pressed = DISCS[kind]
    fills = {
        "active": ((normal, 1), theme["glyph"]),
        "hover": ((hover, 1), theme["glyph"]),
        "pressed": ((pressed, 1), theme["glyph"]),
        "inactive": (theme["idle"], theme["idle_glyph"]),
        "hover-inactive": ((hover, 1), theme["glyph"]),
        "pressed-inactive": ((pressed, 1), theme["glyph"]),
        "deactivated": ((theme["idle"][0], theme["idle"][1] / 2), (theme["idle_glyph"][0], theme["idle_glyph"][1] / 2)),
    }
    lines = ['<svg xmlns="http://www.w3.org/2000/svg" width="48" height="%d">' % (STEP * len(STATES) + 2)]
    for index, state in enumerate(STATES):
        left, top = 10, 2 + STEP * index
        (disc, disc_alpha), (ink, ink_alpha) = fills[state]
        lines.append(
            '<g id="%s-center"><rect x="%d" y="%d" width="%d" height="%d" fill="none"/>'
            '<circle cx="%d" cy="%d" r="%d" fill="%s" fill-opacity="%g"/>'
            '<g transform="translate(%d %d)" fill="%s" fill-opacity="%g"><path d="%s"/></g></g>'
            % (state, left, top, CELL, CELL, left + CELL // 2, top + CELL // 2, DISC // 2, disc, disc_alpha,
               left + (CELL - size) // 2, top + (CELL - size) // 2, ink, ink_alpha, path))
    lines.append("</svg>")
    return "\n".join(lines) + "\n"


def metadata(structure, identifier, name, description):
    data = {
        "KPackageStructure": structure,
        "KPlugin": {
            "Authors": [{"Name": "RVW OS"}],
            "Category": "",
            "Description": description,
            "Id": identifier,
            "License": "GPL-2.0-or-later",
            "Name": name,
            "Version": "1.0",
        },
    }
    if structure == "Plasma/LookAndFeel":
        data["X-Plasma-APIVersion"] = "2"
    return json.dumps(data, indent=4) + "\n"


def generate(root, folder):
    for theme in THEMES.values():
        base = os.path.join(root, "aurorae", "themes", theme["base"])
        target = os.path.join(root, "aurorae", "themes", theme["decoration"])
        rc = read(os.path.join(base, theme["base"] + "rc"))
        for old, new in (
            ("TitleEdgeRight=6\n", "TitleEdgeRight=10\n"),
            ("ButtonWidth=40\n", "ButtonWidth=%d\n" % CELL),
            ("[LiberNT:ChromeBar]\nBarHeight=48\nButtonHeight=32\n",
             "[LiberNT:ChromeBar]\nBarHeight=48\nButtonHeight=%d\n" % CELL),
            ("ButtonSpacing=2\n", "ButtonSpacing=0\n"),
        ):
            rc = replace_once(rc, old, new)
        if theme["dark_captions"]:
            rc = replace_once(rc, "[LiberNT:ChromeBar]\n", "[LiberNT:Caption]\nDark=true\n\n[LiberNT:ChromeBar]\n")
        write(os.path.join(target, theme["decoration"] + "rc"), rc)
        write(os.path.join(target, "decoration.svg"), read(os.path.join(base, "decoration.svg")))
        write(os.path.join(target, "metadata.json"),
              metadata("KWin/Decoration", theme["decoration"], theme["name"], "RVW OS window decoration"))
        for kind in GLYPHS:
            write(os.path.join(target, kind + ".svg"), button(folder, kind, theme))

        look = os.path.join(root, "plasma", "look-and-feel", theme["id"])
        defaults = read(os.path.join(root, "plasma", "look-and-feel", theme["look"], "contents", "defaults"))
        defaults = replace_once(defaults, "theme=__aurorae__svg__%s\n" % theme["base"],
                                "theme=__aurorae__svg__%s\n" % theme["decoration"])
        defaults = defaults.rstrip("\n") + "\n\n[LiberNT:Mode]\nLight=%s\nDark=%s\n" % (
            THEMES["light"]["id"], THEMES["dark"]["id"])
        write(os.path.join(look, "contents", "defaults"), defaults)
        write(os.path.join(look, "contents", "layouts", "org.kde.plasma.desktop-layout.js"), LAYOUT)
        write(os.path.join(look, "metadata.json"),
              metadata("Plasma/LookAndFeel", theme["id"], theme["name"], "RVW OS dock, glass and round caption buttons"))


if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    generate(sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(here)), here)
