#!/usr/bin/env python3
# PROJECT:     RVW OS tools
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Apply the security fixes of LiberNT on top of RVW OS, one commit at a time
# COPYRIGHT:   Copyright 2026 RVW OS

"""Cherry-picks the upstream commits whose message reads like a security fix. A commit that conflicts with RVW OS is
left out and listed in upstream-fixes.md, so no change of RVW OS is overwritten. An applied commit records its origin
(cherry-pick -x), which keeps it out of the next run."""

import re
import subprocess

UPSTREAM = "https://github.com/LiberNT/LiberNT.git"
SECURITY = re.compile(
    r"\bCVE-\d|\bsecurity\b(?! descriptor| tab| page)|vulnerab|exploit|overflow|out[- ]of[- ]bounds|use[- ]after[- ]free|"
    r"double[- ]free|privilege escalation|bounds check|info(rmation)? leak|uninitiali[sz]ed|sandbox escape|"
    r"\bprobe\b.*\buser\b|validate .*(length|size|buffer)", re.IGNORECASE)


def git(*arguments, check=True):
    return subprocess.run(["git", *arguments], check=check, capture_output=True, text=True, errors="replace")


def main():
    git("fetch", "--no-tags", UPSTREAM, "master:refs/remotes/upstream/master")
    base = git("merge-base", "HEAD", "refs/remotes/upstream/master").stdout.strip()
    applied = set(re.findall(r"cherry picked from commit ([0-9a-f]{40})",
                             git("log", "--format=%B", base + "..HEAD").stdout))
    listed = git("log", "--reverse", "--no-merges", "--format=%H%x00%s%x00%b%x01",
                 base + "..refs/remotes/upstream/master").stdout.split("\x01")
    done, skipped = [], []
    for entry in listed:
        if "\0" not in entry:
            continue
        commit, subject, body = entry.strip("\n").split("\0", 2)
        if commit in applied or not SECURITY.search(subject + "\n" + body):
            continue
        line = "- [%s](https://github.com/LiberNT/LiberNT/commit/%s) %s" % (commit[:10], commit, subject)
        if git("cherry-pick", "-x", commit, check=False).returncode == 0:
            done.append(line)
        else:
            git("cherry-pick", "--abort", check=False)
            skipped.append(line)
    if done or skipped:
        with open("upstream-fixes.md", "w", encoding="utf-8") as target:
            if done:
                target.write("Applied, review before merging:\n\n%s\n\n" % "\n".join(done))
            if skipped:
                target.write("Conflict with RVW OS, to apply by hand:\n\n%s\n" % "\n".join(skipped))
    print("%d applied, %d in conflict" % (len(done), len(skipped)))


if __name__ == "__main__":
    main()
