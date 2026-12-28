#!/usr/bin/env python3
# PROJECT:     RVW OS site
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Write the GitHub Pages site in Portuguese, English and Spanish
# COPYRIGHT:   Copyright 2026 RVW OS

"""python3 docs/build.py

The texts of each language are in docs/texts/<language>.json; the page is docs/template.html.
"""

import json
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
LANGUAGES = (("pt", "", "PT", "Português"), ("en", "en/", "EN", "English"), ("es", "es/", "ES", "Español"))


def write(template, texts, code, target, root):
    """root is the way from the page to the docs folder."""
    links = "".join('<a href="%s" hreflang="%s" title="%s"%s>%s</a>' % (
        root + folder or "./", key, label, ' aria-current="page"' if key == code else "", short)
        for key, folder, short, label in LANGUAGES)
    values = dict(texts[code], languages=links, root=root)
    page = re.sub(r"\{\{(\w+)\}\}", lambda found: values[found.group(1)], template)
    os.makedirs(os.path.dirname(target), exist_ok=True)
    with open(target, "w", encoding="utf-8", newline="\n") as output:
        output.write(page)
    print(os.path.relpath(target, ROOT))


def main():
    with open(os.path.join(HERE, "template.html"), encoding="utf-8") as source:
        template = source.read()
    texts = {}
    for code, _, _, _ in LANGUAGES:
        with open(os.path.join(HERE, "texts", code + ".json"), encoding="utf-8") as source:
            texts[code] = json.load(source)
        missing = set(texts["pt"]) ^ set(texts[code])
        if missing:
            raise SystemExit("%s.json differs from pt.json in: %s" % (code, ", ".join(sorted(missing))))
    for code, folder, _, _ in LANGUAGES:
        write(template, texts, code, os.path.join(HERE, folder, "index.html"), "../" if folder else "")
    # GitHub Pages may publish the root of the repository instead of docs: the same page is there too
    write(template, texts, "pt", os.path.join(ROOT, "index.html"), "docs/")


if __name__ == "__main__":
    main()
