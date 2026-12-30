#!/usr/bin/env python3
# PROJECT:     RVW OS tools
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Compare the resources of the languages RVW OS maintains with the English ones
# COPYRIGHT:   Copyright 2026 RVW OS

"""Exit with 1 when a core module lacks a string or a language, or a translation changes a format specifier.

    python3 scripts/rvw/i18n_check.py         core modules in detail, one line for the rest
    python3 scripts/rvw/i18n_check.py --all   list every module that still lacks a language
"""

import os
import re
import subprocess
import sys

LANGUAGES = ("pt-BR", "es-ES")
CORE = ("base/applications/rvwguard", "base/applications/rvwphotos", "base/applications/rvwaccount",
        "base/applications/systemsettings", "base/applications/terminal", "base/applications/winrvw", "base/applications/winver", "base/setup/libernt", "base/shell/explorer",
        "base/system/services", "base/system/werfault", "base/system/winlogon", "dll/win32/msgina", "dll/win32/shell32")
ENTRY = re.compile(r'^\s*(\w+)\s*,?\s*L?"((?:[^"\\]|\\.|"")*)"', re.M)
TABLE = re.compile(r"^\s*STRINGTABLE\b.*?^\s*(?:BEGIN|\{)\s*$(.*?)^\s*(?:END|\})\s*$", re.S | re.M)
TEMPLATE = re.compile(r"^(\w+)\s+(?:DIALOG|DIALOGEX|MENU|MENUEX)\b", re.M)
SPECIFIER = re.compile(r"%(?:%|\d+(?:![^!]*!)?|[-+#0]*\d*(?:\.\d+)?(?:I64|ll|l|h|z)?[A-Za-z])")


def resources(path):
    with open(path, encoding="utf-8-sig") as source:
        text = re.sub(r"/\*.*?\*/", "", source.read(), flags=re.S)
    strings = {}
    for table in TABLE.finditer(text):
        strings.update(ENTRY.findall(table[1]))
    return strings, set(TEMPLATE.findall(text))


def specifiers(text):
    found = [item for item in SPECIFIER.findall(text) if item != "%%"]
    return sorted(found) if any(item[1].isdigit() and item[-1].isdigit() for item in found) else found


def compare(folder, language):
    path = os.path.join(folder, language + ".rc")
    if not os.path.exists(path):
        return ["no %s translation" % language]
    english, english_templates = resources(os.path.join(folder, "en-US.rc"))
    strings, templates = resources(path)
    problems = ["%s lacks %s" % (language, name) for name in sorted(english.keys() - strings.keys())]
    problems += ["%s lacks the template %s" % (language, name) for name in sorted(english_templates - templates)]
    problems += ["%s changes the format of %s" % (language, name) for name in sorted(english.keys() & strings.keys())
                 if specifiers(english[name]) != specifiers(strings[name])]
    return problems


def main():
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    listed = subprocess.run(["git", "-C", root, "ls-files", "--", "*/lang/en-US.rc"], check=True, capture_output=True,
                            text=True).stdout.split()
    modules = [name[:-len("/lang/en-US.rc")] for name in listed if not name.startswith("modules/rostests/")]
    failed, open_modules = 0, []
    for module in modules:
        problems = [item for language in LANGUAGES
                    for item in compare(os.path.join(root, module, "lang"), language)]
        if module in CORE:
            print("%-36s %s" % (module, "ok" if not problems else "%d problem(s)" % len(problems)))
            for item in problems:
                print("    " + item)
            failed += len(problems)
        elif problems:
            open_modules.append((module, problems))
    print("%d of %d other modules are not complete in %s" % (
        len(open_modules), len(modules) - len(CORE), " and ".join(LANGUAGES)))
    if "--all" in sys.argv[1:]:
        for module, problems in open_modules:
            print("    %s: %s" % (module, "; ".join(problems[:3]) + (" ..." if len(problems) > 3 else "")))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
