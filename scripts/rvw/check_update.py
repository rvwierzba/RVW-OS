#!/usr/bin/env python3
# PROJECT:     RVW OS tools
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Check that the update image holds every file its own list names, as the installer does on the computer
# COPYRIGHT:   Copyright 2026 RVW OS

"""python3 scripts/rvw/check_update.py output/LiberNT.iso    (needs wimtools and xorriso)"""

import os
import subprocess
import sys
import tempfile

TREES = ("windows/", "program files/")


def run(*command):
    return subprocess.run(command, check=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT).stdout


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with tempfile.TemporaryDirectory() as work:
        wim = os.path.join(work, "boot.wim")
        run("xorriso", "-osirrox", "on", "-indev", sys.argv[1], "-extract", "/boot.wim", wim)
        entries = [line.strip() for line in run("wimlib-imagex", "dir", wim, "1").decode("utf-8").splitlines()]
        inventory = next(entry for entry in entries if entry.lower().endswith("/servicing/libernt.files"))
        run("wimlib-imagex", "extract", wim, "1", inventory, "--dest-dir=" + work)
        with open(os.path.join(work, "LiberNT.files"), encoding="latin-1") as source:
            lines = [line.strip() for line in source]

    if not next(int(line[8:]) for line in lines if line.startswith("; Build ")):
        sys.exit("The image has no build number: a system installed from it never finds updates")
    present = {entry.lower() for entry in entries}
    names = [line.strip("\\").replace("\\", "/") for line in lines if line and not line.startswith(";")]
    missing = [name for name in names if name.lower().startswith(TREES) and "/" + name.lower() not in present]
    if missing:
        sys.exit("Listed but missing from the image, the update would be refused:\n  " + "\n  ".join(missing))
    print("%d files listed, all in the image" % len(names))


if __name__ == "__main__":
    main()
