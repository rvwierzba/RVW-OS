#!/usr/bin/env python3
# PROJECT:     RVW OS tools
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Download the programs and language packs that RVW-OS.iso carries, and raise their versions
# COPYRIGHT:   Copyright 2026 RVW OS

"""python3 scripts/rvw/bundle.py --out packages        downloads what oobeapps.inf installs without asking
python3 scripts/rvw/bundle.py --raise                moves the pinned versions to the newest releases"""

import argparse
import hashlib
import json
import os
import re
import sys
import urllib.request

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
LIST = os.path.join(ROOT, "base", "setup", "libernt", "oobeapps.inf")
LANGUAGES = os.path.join(ROOT, "base", "setup", "libernt", "lang")
CLAMAV = os.path.join(ROOT, "submodules", "clamav-payload.cmake")
SEVENZIP = os.path.join(ROOT, "submodules", "7zip-payload.cmake")
MOZILLA = "https://releases.mozilla.org/pub/firefox/releases"


def fetch(url):
    request = urllib.request.Request(url, headers={"User-Agent": "RVW-OS"})
    if url.startswith("https://api.github.com/") and os.environ.get("GITHUB_TOKEN"):
        request.add_header("Authorization", "Bearer " + os.environ["GITHUB_TOKEN"])
    with urllib.request.urlopen(request, timeout=600) as answer:
        return answer.read()


def sections():
    found, current = {}, None
    with open(LIST, encoding="utf-8") as source:
        for line in source:
            line = line.strip()
            if line.startswith("["):
                current = found.setdefault(line.strip("[]"), {})
            elif current is not None and "=" in line and not line.startswith(("HK", ";")):
                key, value = (part.strip() for part in line.split("=", 1))
                current[key] = value.strip('"').replace("%%", "%")
    return found


def order():
    with open(LIST, encoding="utf-8") as source:
        block = re.search(r"\[Apps\.amd64\]\n(.*?)\n\[", source.read(), re.S).group(1)
    return block.split()


def store(folder, name, url, digest=None):
    target = os.path.join(folder, name)
    if os.path.exists(target) and (not digest or hashlib.sha256(open(target, "rb").read()).hexdigest() == digest):
        return
    data = fetch(url)
    if digest and hashlib.sha256(data).hexdigest() != digest:
        sys.exit("%s does not have the expected SHA-256" % url)
    with open(target, "wb") as output:
        output.write(data)
    print("%s (%d MB)" % (name, len(data) // 1000000))


def firefox(folder):
    version = json.loads(fetch("https://product-details.mozilla.org/1.0/firefox_versions.json"))["LATEST_FIREFOX_VERSION"]
    base = "%s/%s" % (MOZILLA, version)
    sums = dict(reversed(line.split("  ", 1)) for line in fetch(base + "/SHA256SUMS").decode().splitlines() if "  " in line)
    name = "win64/en-US/Firefox Setup %s.exe" % version
    store(folder, "FirefoxSetup.exe", "%s/%s" % (base, name.replace(" ", "%20")), sums[name])
    for entry in sorted(os.listdir(LANGUAGES)):
        locale = os.path.splitext(entry)[0]
        for choice in (locale, locale.split("-")[0]):
            pack = "win64/xpi/%s.xpi" % choice
            if choice != "en-US" and pack in sums:
                store(folder, "langpack-%s.xpi" % choice, "%s/%s" % (base, pack), sums[pack])
                break


def bundle(folder):
    os.makedirs(folder, exist_ok=True)
    apps = sections()
    for name in order():
        app = apps[name]
        if app.get("Automatic") != "yes":
            continue
        if name.startswith("Firefox"):
            firefox(folder)
        elif "Sha256" in app:
            store(folder, app["File"], app["Url"], app["Sha256"])


def newest(repository, pattern):
    """The newest final release that has a file named like pattern: its version groups, its URL and its SHA-256."""
    for release in json.loads(fetch("https://api.github.com/repos/%s/releases?per_page=20" % repository)):
        if release["draft"] or release["prerelease"]:
            continue
        for asset in release["assets"]:
            match = re.fullmatch(pattern, asset["name"])
            if match:
                url = asset["browser_download_url"]
                digest = (asset.get("digest") or "").partition("sha256:")[2] or hashlib.sha256(fetch(url)).hexdigest()
                return release["tag_name"], match, url, digest
    sys.exit("%s has no release with %s" % (repository, pattern))


def numbers(text):
    return tuple(int(part) for part in re.findall(r"\d+", text))


def raise_versions():
    with open(LIST, encoding="utf-8") as source:
        text = source.read()
    apps = sections()

    def renew(section, repository, pattern, name, file):
        nonlocal text
        tag, match, url, digest = newest(repository, pattern)
        old = apps[section]
        if digest == old["Sha256"] or numbers(tag) <= numbers(old["Url"].split("/download/")[1].split("/")[0]):
            return
        version = tag.lstrip("v")
        start = text.index("[%s]\nAutomatic" % section)
        end = text.index("\n[", start)
        block = text[start:end]
        for key, value in (("Name", name % version), ("Url", url), ("File", file % version), ("Sha256", digest)):
            block = re.sub(r'(?m)^%s = ".*"$' % key, lambda _: '%s = "%s"' % (key, value), block)
        text = text[:start] + block + text[end:]
        print("%s %s" % (section, version))

    renew("OnlyOffice.x64", "ONLYOFFICE/DesktopEditors", r"DesktopEditors_x64\.msi", "ONLYOFFICE Desktop Editors %s",
          "DesktopEditors_x64-%s.msi")
    renew("MPCHC.x64", "clsid2/mpc-hc", r"MPC-HC\.[\d.]+\.x64\.exe", "Media Player Classic - Home Cinema %s",
          "MPC-HC.%s.x64.exe")
    renew("Logseq.x64", "logseq/logseq", r"Logseq-win-x64-[\d.]+-nsis\.exe", "Logseq Note %s", "Logseq-win-x64-%s-nsis.exe")
    for arch in ("x64", "arm64"):
        renew("AntigravityCLI." + arch, "google-antigravity/antigravity-cli", r"agy_cli_windows_%s\.zip" % arch,
              "Google Antigravity CLI %s" + ("" if arch == "x64" else " (ARM64)"), "agy_cli_windows_" + arch + "-%s.zip")
    with open(LIST, "w", encoding="utf-8", newline="") as target:
        target.write(text)

    for path, repository, pattern, prefix in (
            (CLAMAV, "Cisco-Talos/clamav", r"clamav-[\d.]+\.win\.x64\.msi", "CLAMAV"),
            (SEVENZIP, "ip7z/7zip", r"7z\d+-x64\.msi", "SEVENZIP")):
        tag, _, _, digest = newest(repository, pattern)
        version = re.search(r"[\d.]+$", tag).group(0)
        with open(path, encoding="utf-8") as source:
            cmake = source.read()
        old = re.search(r"set\(%s_VERSION ([\d.]+)\)" % prefix, cmake).group(1)
        if numbers(version) <= numbers(old):
            continue
        cmake = cmake.replace("%s_VERSION %s)" % (prefix, old), "%s_VERSION %s)" % (prefix, version))
        cmake = re.sub(r"%s_SHA256 [0-9a-f]{64}" % prefix, "%s_SHA256 %s" % (prefix, digest), cmake)
        with open(path, "w", encoding="utf-8", newline="") as target:
            target.write(cmake)
        print("%s %s" % (prefix, version))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out")
    parser.add_argument("--raise", dest="newer", action="store_true")
    options = parser.parse_args()
    if options.newer:
        raise_versions()
    if options.out:
        bundle(options.out)


if __name__ == "__main__":
    main()
