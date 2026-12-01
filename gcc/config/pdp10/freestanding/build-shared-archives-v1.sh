#!/bin/sh
# Compatibility entry point; retain the three independent conversion archives.
set -eu
root=${P10_FREESTANDING_KCC_ROOT:-$HOME/git/kcc}
out=$2
tmp=${TMPDIR:-$HOME/tmp}
mkdir -p "$tmp" "$out"
work=$(mktemp -d "$tmp/p10-common-conversions-compat-v3.XXXXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
sh "$root/runtime/libc/build-core-v3.sh" "$work" core
for name in libp10ctype-c-locale-v1 libp10fp36-pdp6-v1 libp10fp36-signed-df-pdp6-v1; do
    cp "$work/$name.a" "$out/"
done
