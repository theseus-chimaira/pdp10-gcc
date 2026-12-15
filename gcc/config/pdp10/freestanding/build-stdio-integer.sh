#!/bin/sh
# Build shared GCC-native PDP-10 formatter and optional DAIMOS console.
# The former never references an OS syscall; the latter requires one.
set -eu
src=$1
local_src=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
buffer_archive=$2
daimos_archive=$3
assembly_directory=$4
: "${PDP10_PREFIX:?PDP10_PREFIX must be set}"

tmpbase=${TMPDIR:-$HOME/tmp}
mkdir -p "$tmpbase"
work=$(mktemp -d "$tmpbase/gcc-p10stdio-integer.XXXXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
for name in p10stdio-format-integer p10stdio-daimos-console; do
    input="$src/$name.c"
    if [ "$name" = p10stdio-daimos-console ]; then input="$local_src/$name.c"; fi
    "${P10_CORE_GCC:-$PDP10_PREFIX/bin/pdp10-dec-none-gcc}" \
        -std=c89 -ffreestanding -fno-builtin -fno-common \
        -march=base -mtune=166 -munextended -mno-string \
        -Os -S "$input" -o "$work/$name.s"
    "$PDP10_PREFIX/bin/das" -F -C -O \
        "$work/$name.dobj" "$work/$name.s"
done
"$PDP10_PREFIX/bin/darc" -o "$buffer_archive" \
    "$work/p10stdio-format-integer.dobj"
"$PDP10_PREFIX/bin/darc" -o "$daimos_archive" \
    "$work/p10stdio-daimos-console.dobj"
cp "$work/p10stdio-format-integer.s" \
   "$work/p10stdio-daimos-console.s" "$assembly_directory/"
