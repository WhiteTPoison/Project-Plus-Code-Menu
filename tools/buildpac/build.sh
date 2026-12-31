#!/bin/bash
# buildpac/build.sh <folder with BrawlLib.dll> <mu_menumain.pac> <output pac>
# BrawlLib.dll comes with BrawlCrate.
set -e
here="$(cd "$(dirname "$0")" && pwd)"
out="$here/bin"
mkdir -p "$out"
cp "$1"/*.dll "$out"
"${WINDIR//\\//}/Microsoft.NET/Framework64/v4.0.30319/csc.exe" -nologo -platform:x86 -r:"$(cygpath -w "$out/BrawlLib.dll")" \
    -out:"$(cygpath -w "$out/buildpac.exe")" "$(cygpath -w "$here/buildpac.cs")"
"$out/buildpac.exe" "$(cygpath -w "$2")" "$(cygpath -w "$here/../../assets/help.txt")" "$(cygpath -w "$3")"
