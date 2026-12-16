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
work=$(mktemp -d "$tmp/gcc-raw72-libc.XXXXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
set --
for name in kcc-libc-memcpy kcc-libc-memmove kcc-libc-memset \
    kcc-libc-memcmp kcc-libc-strlen kcc-libc-strcmp \
    kcc-libc-strncmp kcc-libc-strstr kcc-libc-strpbrk \
    kcc-libc-strspn p10bytes \
    kcc-libc-strcpy kcc-libc-strncpy kcc-libc-strcat kcc-libc-strncat \
    kcc-libc-strchr kcc-libc-strrchr kcc-libc-strcspn kcc-libc-strtok; do
    "$das" -F -C -O "$work/$name.dobj" "$stage/$name.s"
    set -- "$@" "$work/$name.dobj"
done
"$darc" -o "$out/libp10c.a" "$@"
