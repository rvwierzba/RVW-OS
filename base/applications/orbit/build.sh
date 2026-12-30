#!/bin/bash
# PROJECT:     RVW OS file manager
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Compile RvwFiles.dll against the libraries that Orbit carries
# COPYRIGHT:   Copyright 2026 RVW OS
#
# usage: build.sh Orbit-win-x64.zip          needs the .NET SDK 10 (apt install dotnet-sdk-10.0)

set -e
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
python3 "$here/bundle.py" --extract "$1" "$work"
compiler="$(ls -d "$(dirname "$(readlink -f "$(command -v dotnet)")")"/sdk/10.*/Roslyn/bincore/csc.dll | tail -1)"
references=()
for library in "$work"/*.dll; do
    references+=("-r:$library")
done
dotnet "$compiler" -nologo -noconfig -nostdlib -deterministic -pathmap:"$here"=/orbit -target:library -optimize \
    -langversion:latest -out:"$here/RvwFiles.dll" -resource:"$here/texts.txt",texts.txt \
    -resource:"$here/orbit.ico",orbit.ico -resource:"$here/note.ico",note.ico \
    "${references[@]}" "$here"/hook.cs "$here"/buttons.cs "$here"/language.cs "$here"/menu.cs "$here"/editor.cs
for file in hook.cs buttons.cs language.cs menu.cs editor.cs texts.txt; do
    sha256sum < <(tr -d '\r' < "$here/$file") | cut -d' ' -f1
done | sha256sum | cut -d' ' -f1 > "$here/RvwFiles.source"
