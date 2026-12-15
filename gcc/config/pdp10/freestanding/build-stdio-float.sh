#!/bin/sh
# Build the optional full finite D-format formatter, independently of v2.
set -eu
src=$1
archive=$2
assembly=$3
: "${PDP10_PREFIX:?PDP10_PREFIX must be set}"
tmpbase=${TMPDIR:-$HOME/tmp}
mkdir -p "$tmpbase"
work=$(mktemp -d "$tmpbase/gcc-p10stdio-float.XXXXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
"${P10_CORE_GCC:-$PDP10_PREFIX/bin/pdp10-dec-none-gcc}" \
    -std=c99 -ffreestanding -fno-builtin -fno-common \
    -march=base -mtune=166 -munextended -mno-string \
    -Os -S "$src/p10stdio-format-float.c" -o "$work/p10stdio-format-float.s"
"$PDP10_PREFIX/bin/das" -F -C -O "$work/p10stdio-format-float.dobj" "$work/p10stdio-format-float.s"
"$PDP10_PREFIX/bin/darc" -o "$archive" "$work/p10stdio-format-float.dobj"
cp "$work/p10stdio-format-float.s" "$assembly"
