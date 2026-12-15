#!/bin/sh
# Build optional standalone GCC libraries with the raw integer ABI.
# Retain the canonical common C sources and separate archive boundaries.
# Do not retag native objects or change the shared KCC library view.
set -eu
common=$1
out=$2
local_src=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
: "${PDP10_PREFIX:?set PDP10_PREFIX}"
cc=${P10_CORE_GCC:-$PDP10_PREFIX/bin/pdp10-dec-none-gcc}
das=${PDP10_DAS:-$PDP10_PREFIX/bin/das}
darc=${PDP10_DARC:-$PDP10_PREFIX/bin/darc}
tmp=${TMPDIR:-$HOME/tmp}
mkdir -p "$tmp" "$out"
work=$(mktemp -d "$tmp/gcc-raw72-optional.XXXXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
mkdir "$work/include"
cp "$common/../../self/include/math.h" "$work/include/"
compile_member()
{
    name=$1
    source=$2
    standard=$3
    shift 3
    "$cc" -std="$standard" -ffreestanding -fno-builtin -fno-common \
        -march=base -mtune=166 -munextended -mno-string \
        -mlong-long-72bit -Os -I"$work/include" -I"$local_src/include" \
        "$@" -S "$source" -o "$work/$name.s"
    "$das" -F -C -O "$work/$name.dobj" "$work/$name.s"
}
for profile in buffer integer float; do
    name=p10stdio-format-$profile
    case $profile in
        buffer) compile_member "$name" "$common/p10stdio-format-integer.c" c89 -DP10STDIO_BUFFER_ONLY;;
        integer) compile_member "$name" "$common/$name.c" c89;;
        float) compile_member "$name" "$common/$name.c" c99;;
    esac
    "$darc" -o "$out/libp10stdio-$profile.a" "$work/$name.dobj"
    cp "$work/$name.s" "$out/"
done
compile_member p10heap-arena "$common/p10heap-arena.c" c99
"$darc" -o "$out/libp10heap-arena.a" "$work/p10heap-arena.dobj"
cp "$work/p10heap-arena.s" "$out/"
for name in p10math-floor p10math-pow p10math-errno; do
    compile_member "$name" "$common/$name.c" c99
    cp "$work/$name.s" "$out/"
done
"$darc" -o "$out/libp10math.a" "$work/p10math-floor.dobj" \
    "$work/p10math-pow.dobj" "$work/p10math-errno.dobj"
