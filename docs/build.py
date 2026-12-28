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
LANGUAGES = (("pt", "", "Português"), ("en", "en", "English"), ("es", "es", "Español"))


def main():
    with open(os.path.join(HERE, "template.html"), encoding="utf-8") as source:
        template = source.read()
    texts = {}
    for code, _, _ in LANGUAGES:
        with open(os.path.join(HERE, "texts", code + ".json"), encoding="utf-8") as source:
            texts[code] = json.load(source)
        missing = set(texts["pt"]) ^ set(texts[code])
        if missing:
            raise SystemExit("%s.json differs from pt.json in: %s" % (code, ", ".join(sorted(missing))))
    for code, folder, _ in LANGUAGES:
        root = "../" if folder else ""
        links = "".join('<a href="%s" hreflang="%s"%s>%s</a>' % (
            root + (other + "/" if other else "") or "./", key, ' aria-current="page"' if key == code else "", label)
            for key, other, label in LANGUAGES)
        values = dict(texts[code], languages=links, root=root, lang=texts[code]["lang"])
        page = re.sub(r"\{\{(\w+)\}\}", lambda found: values[found.group(1)], template)
        os.makedirs(os.path.join(HERE, folder), exist_ok=True)
        with open(os.path.join(HERE, folder, "index.html"), "w", encoding="utf-8", newline="\n") as target:
            target.write(page)
    print("index.html, en/index.html, es/index.html")


if __name__ == "__main__":
    main()
