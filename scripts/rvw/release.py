#!/usr/bin/env python3
# PROJECT:     RVW OS tools
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Write the files of a GitHub release: the ISO, the update package and the manifest installed systems read
# COPYRIGHT:   Copyright 2026 RVW OS

"""python3 scripts/rvw/release.py --iso RVW-OS.iso --update LiberNT.iso --version 1.0.0 --build 12 --out release

--iso is what people download, with the programs in it. --update is the same system without them, for installed copies."""

import argparse
import hashlib
import json
import os
import shutil
import sys
import zipfile

REPOSITORY = "rvwierzba/RVW-OS"
LIMIT = 2 * 1024 ** 3


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as source:
        for block in iter(lambda: source.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def main():
    parser = argparse.ArgumentParser()
    for name in ("--iso", "--update", "--version", "--out"):
        parser.add_argument(name, required=True)
    parser.add_argument("--build", required=True, type=int)
    parser.add_argument("--repository", default=os.environ.get("GITHUB_REPOSITORY", REPOSITORY))
    options = parser.parse_args()
    version = options.version.lstrip("v")
    os.makedirs(options.out, exist_ok=True)

    iso = os.path.join(options.out, "RVW-OS.iso")
    package = os.path.join(options.out, "RVW-OS-update.zip")
    shutil.copyfile(options.iso, iso)
    with zipfile.ZipFile(package, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        archive.write(options.update, "LiberNT.iso")
    for path in (iso, package):
        if os.path.getsize(path) >= LIMIT:
            sys.exit("%s is larger than the 2 GB that GitHub accepts" % path)

    manifest = {
        "available": True, "tag_id": options.build, "build": options.build, "tag_name": "RVW OS " + version,
        "url": "https://github.com/%s/releases/download/v%s/RVW-OS-update.zip" % (options.repository, version),
        "size": os.path.getsize(package), "sha256": sha256(package), "notes": "RVW OS " + version,
    }
    with open(os.path.join(options.out, "lntupdate.json"), "w", encoding="utf-8") as target:
        json.dump(manifest, target, indent=2)
    checksum = sha256(iso)
    with open(os.path.join(options.out, "RVW-OS.iso.sha256"), "w", encoding="utf-8") as target:
        target.write("%s  RVW-OS.iso\n" % checksum)
    with open("release-notes.md", "w", encoding="utf-8") as target:
        target.write("**[Baixar RVW-OS.iso](https://github.com/%s/releases/download/v%s/RVW-OS.iso)** (%d MB)\n\n"
                     "Quem já tem o RVW OS recebe esta versão em Configurações → Atualização.\n\nSHA-256: `%s`\n" % (
                         options.repository, version, os.path.getsize(iso) // 1000000, checksum))
    print(json.dumps(manifest, indent=2))


if __name__ == "__main__":
    main()
