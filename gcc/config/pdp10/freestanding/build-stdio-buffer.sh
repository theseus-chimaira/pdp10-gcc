#!/bin/sh
# Build the compact buffer-only profile of the shared formatter.
# GCC's actual va_list ABI is required; KCC's sprintf entry is not used.
set -eu

src=$1
output=$2
assembly_output=${3:-}
if [ -z "${PDP10_PREFIX:-}" ]; then
    echo 'PDP10_PREFIX is required' >&2
    exit 2
fi

tmpbase=${TMPDIR:-$HOME/tmp}
mkdir -p "$tmpbase"
work=$(mktemp -d "$tmpbase/gcc-p10stdio-buffer.XXXXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM

"${P10_CORE_GCC:-$PDP10_PREFIX/bin/pdp10-dec-none-gcc}" \
    -std=c89 -ffreestanding -fno-builtin -fno-common \
    -march=base -mtune=166 -munextended -mno-string \
    -Os -DP10STDIO_BUFFER_ONLY -S "$src/p10stdio-format-integer.c" -o "$work/p10stdio-format-buffer.s"
"$PDP10_PREFIX/bin/das" -F -C -O \
    "$work/p10stdio-format-buffer.dobj" "$work/p10stdio-format-buffer.s"
"$PDP10_PREFIX/bin/darc" -o "$output" "$work/p10stdio-format-buffer.dobj"
if [ -n "$assembly_output" ]; then
    cp "$work/p10stdio-format-buffer.s" "$assembly_output"
fi
