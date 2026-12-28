#!/usr/bin/env python3
# PROJECT:     RVW OS Terminal
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Make BusyBox read and write UTF-8: its manifest gets the activeCodePage setting
# COPYRIGHT:   Copyright 2026 RVW OS

"""python3 submodules/busybox-utf8.py <original busybox.exe> <result>"""

import re
import sys

SETTING = (b'<application xmlns="urn:schemas-microsoft-com:asm.v3"><windowsSettings>'
           b'<activeCodePage xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings">UTF-8</activeCodePage>'
           b'</windowsSettings></application>')


def main():
    with open(sys.argv[1], "rb") as source:
        data = source.read()
    start = data.index(b"<assembly ")
    end = data.index(b"</assembly>", start)
    # The comments make room, so the size of the resource does not change
    text = re.sub(rb"<!--.*?-->\s*", b"", data[start:end], flags=re.S) + SETTING
    if len(text) > end - start:
        raise SystemExit("The manifest of BusyBox has no room for activeCodePage")
    with open(sys.argv[2], "wb") as target:
        target.write(data[:start] + text.ljust(end - start) + data[end:])


if __name__ == "__main__":
    main()
