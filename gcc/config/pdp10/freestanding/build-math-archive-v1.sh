#!/bin/sh
# Independently linkable finite D-format math functions and errno.
set -eu
src=$1
dest=$2
: "${PDP10_PREFIX:?PDP10_PREFIX must be set}"
export TMPDIR="${TMPDIR:-$HOME/tmp}"
mkdir -p "$TMPDIR" "$dest"
work=$(mktemp -d "$TMPDIR/gcc-p10math-v1.XXXXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
for member in p10math-floor-v1 p10math-pow-v1 p10math-errno-v1; do
    "$PDP10_PREFIX/bin/pdp10-dec-none-gcc" -std=c99 -ffreestanding \
        -fno-builtin -fno-common -march=base -mtune=166 -munextended \
        -mno-string -Os -S "$src/$member.c" -o "$work/$member.s"
    "$PDP10_PREFIX/bin/das" -F -C -O "$work/$member.dobj" "$work/$member.s"
    cp "$work/$member.s" "$dest/$member.s"
done
"$PDP10_PREFIX/bin/darc" -o "$dest/libp10math-v1.a" \
    "$work/p10math-floor-v1.dobj" "$work/p10math-pow-v1.dobj" \
    "$work/p10math-errno-v1.dobj"
