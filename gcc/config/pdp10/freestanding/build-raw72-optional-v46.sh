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
work=$(mktemp -d "$tmp/gcc-raw72-optional-v46.XXXXXXXX")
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
for version in 1 2 3; do
    name=p10stdio-format-v$version
    case $version in
        1) compile_member "$name" "$common/p10stdio-format-v2.c" c89 -DP10STDIO_BUFFER_ONLY_V329;;
        2) compile_member "$name" "$common/$name.c" c89;;
        3) compile_member "$name" "$common/$name.c" c99;;
    esac
    "$darc" -o "$out/libp10stdio-v$version.a" "$work/$name.dobj"
    cp "$work/$name.s" "$out/"
done
compile_member p10heap-arena-v1 "$common/p10heap-arena-v1.c" c99
"$darc" -o "$out/libp10heap-arena-v1.a" "$work/p10heap-arena-v1.dobj"
cp "$work/p10heap-arena-v1.s" "$out/"
for name in p10math-floor-v1 p10math-pow-v1 p10math-errno-v1; do
    compile_member "$name" "$common/$name.c" c99
    cp "$work/$name.s" "$out/"
done
"$darc" -o "$out/libp10math-v1.a" "$work/p10math-floor-v1.dobj" \
    "$work/p10math-pow-v1.dobj" "$work/p10math-errno-v1.dobj"
