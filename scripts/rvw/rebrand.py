#!/usr/bin/env python3
# PROJECT:     RVW OS tools
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Show the RVW OS name in the translated resources, and leave the internal NT and LiberNT names alone
# COPYRIGHT:   Copyright 2026 RVW OS

"""Run after merging from upstream: it is idempotent and only edits text that the user reads.

    python3 scripts/rvw/rebrand.py           rewrite the files
    python3 scripts/rvw/rebrand.py --check   exit with 1 when a file still needs it
"""

import os
import re
import subprocess
import sys

BRAND = "RVW OS"
LITERAL = re.compile(r'"(?:[^"\\\n]|\\.|"")*(?:"|\\$)')
NAME = re.compile(r"(?:(?<=\\n)|(?<![\w./\\-]))LiberNT(?![A-Za-z0-9_/]|\\(?!n)|\.[a-z])")

# Attribution, links to the upstream project and names of its own components
KEEP = re.compile(r"libernt\.com|github\.com|LiberNT Team|LiberNT Project|©|\(C\)", re.IGNORECASE)
KEEP_IDS = ("IDS_THEME_LIBERNT", "IDC_ROSHOMEPAGE_LINK", "IDC_ABOUT_AUTHORS")
KEEP_LINES = re.compile(r"^\s*(#|\*|//|/\*)")

SKIP_DIRS = ("modules/rostests/", "submodules/", "media/themes/")
EXTRA = ("base/system/logonui/logonui.rc",)


def rebrand(text):
    lines = text.split("\n")
    for index, line in enumerate(lines):
        if "LiberNT" not in line or KEEP_LINES.match(line) or any(name in line for name in KEEP_IDS):
            continue
        if index and lines[index - 1].rstrip("\r").endswith("\\") and not line.lstrip().startswith('"'):
            if not KEEP.search(line):
                lines[index] = NAME.sub(BRAND, line)
            continue
        lines[index] = LITERAL.sub(
            lambda found: found[0] if KEEP.search(found[0]) else NAME.sub(BRAND, found[0]), line)
    return "\n".join(lines)


def files(root):
    listed = subprocess.run(["git", "-C", root, "ls-files", "--cached", "--others", "--exclude-standard", "--",
                             "*/lang/*.rc"], check=True, capture_output=True, text=True).stdout.split("\n")
    for name in listed + [name for name in EXTRA if os.path.exists(os.path.join(root, name))]:
        if name and not name.startswith(SKIP_DIRS):
            yield name


def main():
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    check = "--check" in sys.argv[1:]
    pending = 0
    for name in files(root):
        path = os.path.join(root, name)
        with open(path, encoding="utf-8", newline="") as source:
            old = source.read()
        new = rebrand(old)
        if new == old:
            continue
        pending += 1
        if check:
            print(name)
        else:
            with open(path, "w", encoding="utf-8", newline="") as target:
                target.write(new)
    print("%d file(s) %s" % (pending, "need the RVW OS name" if check else "changed"))
    return 1 if check and pending else 0


if __name__ == "__main__":
    sys.exit(main())
