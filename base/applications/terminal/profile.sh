# PROJECT:     RVW OS Terminal
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Set up the Linux tab of the Terminal, a BusyBox shell
# COPYRIGHT:   Copyright 2026 RVW OS

chcp.com 65001 >/dev/null 2>&1

# This BusyBox does not find the root folder when it is the root of a drive, so a lone / is given its drive
rvw_run() {
    rvw_command=$1
    shift
    rvw_left=$#
    while [ "$rvw_left" -gt 0 ]; do
        rvw_argument=$1
        shift
        [ "$rvw_argument" = / ] && rvw_argument=$SystemDrive/
        set -- "$@" "$rvw_argument"
        rvw_left=$((rvw_left - 1))
    done
    command $rvw_command "$@"
}
cd() { rvw_run cd "$@"; }
ls() { rvw_run "ls --color=auto" "$@"; }
du() { rvw_run du "$@"; }
find() { rvw_run find "$@"; }

alias ll='ls -la'
alias cls='clear'
alias grep='grep --color=auto'
