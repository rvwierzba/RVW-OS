#!/usr/bin/env python3
# PROJECT:     RVW OS build
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Check the Google client that the release workflow gets from its secret
# COPYRIGHT:   Copyright 2026 RVW OS

"""GOOGLE_CLIENT=<JSON> python3 scripts/rvw/google_client.py <file to write>

Ends with 1, and says why without showing the value, when the build has to go on without the Google sign-in.
"""

import json
import os
import sys

KEYS = ("client_id", "client_secret", "auth_uri", "token_uri")


def main():
    text = os.environ.get("GOOGLE_CLIENT", "").strip().lstrip("\ufeff").strip()
    if not text:
        print("::notice::RVW_GOOGLE_CLIENT is not set: this version comes without the Google sign-in")
        return 1
    try:
        client = json.loads(text)["installed"]
        missing = [key for key in KEYS if not client.get(key)]
    except (ValueError, KeyError, TypeError, AttributeError):
        missing = KEYS
    if missing:
        print("::warning::RVW_GOOGLE_CLIENT does not hold the whole JSON file of a desktop OAuth client: "
              "this version comes without the Google sign-in. Paste all the text of the file, from { to }")
        return 1
    with open(sys.argv[1], "w", encoding="utf-8") as output:
        json.dump({"installed": {key: client[key] for key in KEYS}}, output)
    return 0


if __name__ == "__main__":
    sys.exit(main())
