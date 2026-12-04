#!/bin/sh
# Build the raw-72 GCC libc from the canonical common assembly outputs.
# The explicit KCC 36+35-bit conversion member is NOT raw-ABI compatible.
# Raw C conversions use the compiler's own multilib libgcc entries.
set -eu
stage=$1
out=$2
: "${PDP10_PREFIX:?set PDP10_PREFIX}"
das=${PDP10_DAS:-$PDP10_PREFIX/bin/das}
darc=${PDP10_DARC:-$PDP10_PREFIX/bin/darc}
tmp=${TMPDIR:-$HOME/tmp}
mkdir -p "$tmp" "$out"
work=$(mktemp -d "$tmp/gcc-raw72-libc-v39.XXXXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
set --
for name in kcc-libc-memcpy-v1 kcc-libc-memmove-v1 kcc-libc-memset-v1 \
    kcc-libc-memcmp-v2 kcc-libc-strlen-v1 kcc-libc-strcmp-v1 \
    kcc-libc-strncmp-v1 kcc-libc-strstr-v1 kcc-libc-strpbrk-v1 \
    kcc-libc-strspn-v1 p10bytes-v2 kcc-libc-string-v1; do
    "$das" -F -C -O "$work/$name.dobj" "$stage/$name.s"
    set -- "$@" "$work/$name.dobj"
done
"$darc" -o "$out/libp10c-v2.a" "$@"
