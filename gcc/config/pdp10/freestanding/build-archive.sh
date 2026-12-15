#!/bin/sh
# Compatibility entry point; the common core is owned by KCC.
set -eu
root=${P10_FREESTANDING_KCC_ROOT:-$HOME/git/kcc}
out=$2
tmp=${TMPDIR:-$HOME/tmp}
mkdir -p "$tmp"
work=$(mktemp -d "$tmp/p10-common-core.XXXXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
sh "$root/runtime/libc/build-core.sh" "$work" core
cp "$work/libp10c.a" "$out"
