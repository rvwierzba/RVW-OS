#!/bin/bash
# PROJECT:     RVW OS file manager
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Compile RvwFiles.dll against the libraries that Orbit carries, and make Orbit.dll call it
# COPYRIGHT:   Copyright 2026 RVW OS
#
# usage: build.sh Orbit-win-x64.zip          needs the .NET SDK 10 and Mono.Cecil (apt install dotnet-sdk-10.0 libmono-cecil-cil),
#                                            and CROSSGEN: the program of the package Microsoft.NETCore.App.Crossgen2 (Ubuntu
#                                            has it in dotnet-sdk-10.0-source-built-artifacts)

set -e
: "${CROSSGEN:?set it to the path of crossgen2}"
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
    "${references[@]}" "$here"/hook.cs "$here"/buttons.cs "$here"/language.cs "$here"/menu.cs "$here"/editor.cs "$here"/places.cs "$here"/warm.cs
cecil=/usr/lib/mono-cecil
framework="$(dirname "$(find "$(dirname "$(readlink -f "$(command -v dotnet)")")" -path '*Microsoft.NETCore.App/10.*' -name mscorlib.dll | tail -1)")"
mkdir "$work/weave"
cp "$cecil/Mono.Cecil.dll" "$cecil/Mono.Cecil.Rocks.dll" "$work/weave"
references=()
for library in "$framework"/System*.dll "$framework/mscorlib.dll" "$framework/netstandard.dll" "$work/weave"/*.dll; do
    references+=("-r:$library")
done
dotnet "$compiler" -nologo -noconfig -nostdlib -out:"$work/weave/weave.dll" "${references[@]}" "$here/weave.cs" 2>&1 | grep -v warning || true
version="$(basename "$framework")"
echo "{\"runtimeOptions\":{\"framework\":{\"name\":\"Microsoft.NETCore.App\",\"version\":\"$version\"}}}" > "$work/weave/weave.runtimeconfig.json"
dotnet "$work/weave/weave.dll" "$work/Orbit.dll" "$here/RvwFiles.dll" "$here/Orbit.dll"
# Compiled ahead, the window does not wait for the runtime to compile it at each start
mkdir "$work/plain"
mv "$here/Orbit.dll" "$here/RvwFiles.dll" "$work/plain"
rm "$work/Orbit.dll"
for file in Orbit.dll RvwFiles.dll; do
    "$CROSSGEN" "$work/plain/$file" -o "$here/$file" -r "$work/*.dll" -r "$work/plain/*.dll" --targetos windows --targetarch x64 -O > /dev/null
done
for file in hook.cs buttons.cs language.cs menu.cs editor.cs places.cs warm.cs weave.cs texts.txt; do
    sha256sum < <(tr -d '\r' < "$here/$file") | cut -d' ' -f1
done | sha256sum | cut -d' ' -f1 > "$here/RvwFiles.source"
