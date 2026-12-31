#!/bin/bash
# Builds with devkitPro's make. Any arguments go to make.
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro} DEVKITPPC=${DEVKITPPC:-/opt/devkitpro/devkitPPC}
cd "$(dirname "$0")" || exit 1
set -o pipefail
make "$@" 2>&1 | tee build.log || exit 1
# elf2rel doesn't fail on these, but the plugin crashes when it calls one.
if grep -q "Unresolved external symbol" build.log; then
    rm -f CodeMenu.rel
    echo "Add the symbols above to EXTRA.lst"
    exit 1
fi
