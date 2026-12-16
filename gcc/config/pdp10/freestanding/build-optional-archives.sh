#!/bin/sh
# Build the independent GCC freestanding archives with the selected ABI.
# The shared C implementations remain owned by KCC.
set -eu

if [ "$#" -ne 3 ]; then
    echo "usage: $0 common-source output-directory native|raw72" >&2
    exit 2
fi
common=$1
out=$2
abi=$3
case "$abi" in
    native|raw72) ;;
    *) echo "unknown ABI: $abi" >&2; exit 2 ;;
esac
local_src=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
: "${PDP10_PREFIX:?set PDP10_PREFIX}"
cc=${P10_CORE_GCC:-$PDP10_PREFIX/bin/pdp10-dec-none-gcc}
# Preserve the existing raw72 assembler and archiver overrides.
das=$PDP10_PREFIX/bin/das
darc=$PDP10_PREFIX/bin/darc
if [ "$abi" = raw72 ]; then
    das=${PDP10_DAS:-$das}
    darc=${PDP10_DARC:-$darc}
fi
export TMPDIR="${TMPDIR:-$HOME/tmp}"
mkdir -p "$TMPDIR" "$out"
work=$(mktemp -d "$TMPDIR/gcc-optional-archives.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 1' HUP INT TERM
mkdir "$work/include"
cp "$common/../../self/include/math.h" "$work/include/"

# A subshell keeps per-member parameters local without non-POSIX syntax.
compile_member()
(
    name=$1
    source=$2
    standard=$3
    shift 3
    if [ "$abi" = raw72 ]; then
        set -- -mlong-long-72bit -I"$work/include" -I"$local_src/include" "$@"
    fi
    "$cc" -std="$standard" -ffreestanding -fno-builtin -fno-common \
        -march=base -mtune=166 -munextended -mno-string -Os \
        "$@" -S "$source" -o "$work/$name.s"
    "$das" -F -C -O "$work/$name.dobj" "$work/$name.s"
    cp "$work/$name.s" "$out/"
)

single_archive()
(
    archive=$1
    name=$2
    shift 2
    compile_member "$name" "$@"
    "$darc" -o "$out/$archive.a" "$work/$name.dobj"
)

single_archive libp10stdio-buffer p10stdio-format-buffer \
    "$common/p10stdio-format-integer.c" c89 -DP10STDIO_BUFFER_ONLY
single_archive libp10stdio-integer p10stdio-format-integer \
    "$common/p10stdio-format-integer.c" c89
single_archive libp10stdio-float p10stdio-format-float \
    "$common/p10stdio-format-float.c" c99
if [ "$abi" = native ]; then
    single_archive libp10stdio-daimos p10stdio-daimos-console \
        "$local_src/p10stdio-daimos-console.c" c89
else
    single_archive libp10heap-arena p10heap-arena \
        "$common/p10heap-arena.c" c99
fi

set --
for name in p10math-floor p10math-pow p10math-errno; do
    if [ "$abi" = native ]; then
        compile_member "$name" "$common/$name.c" c99 \
            -I"$work/include" -I"$local_src/include"
    else
        compile_member "$name" "$common/$name.c" c99
    fi
    set -- "$@" "$work/$name.dobj"
done
"$darc" -o "$out/libp10math.a" "$@"
