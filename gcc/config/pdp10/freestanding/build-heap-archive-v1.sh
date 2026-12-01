#!/bin/sh
# Compatibility entry point; shared heap is built by the canonical core.
set -eu
root=${P10_FREESTANDING_KCC_ROOT:-$HOME/git/kcc}
archive=$2
assembly=$3
tmp=${TMPDIR:-$HOME/tmp}
mkdir -p "$tmp"
work=$(mktemp -d "$tmp/p10-common-heap-compat-v3.XXXXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
sh "$root/runtime/libc/build-core-v3.sh" "$work" heap
cp "$work/libp10heap-arena-v1.a" "$archive"
cp "$work/p10heap-arena-v1.s" "$assembly"
