#!/bin/sh
# Generate under canonical basenames so Bison's line directives and
# header guards do not depend on the build process ID.
set -eu
grammar=$1
output=$2
header=$3
shift 3
src=$(pwd)
: "${TMPDIR:=$HOME/tmp}"
export TMPDIR
mkdir -p "$TMPDIR"
stage=$(mktemp -d "$TMPDIR/gcc-parser.XXXXXXXX")
trap 'rm -rf "$stage"' 0
trap 'exit 1' 1 2 3 15
cp "$grammar" "$stage/$grammar"
(
    cd "$stage"
    "$@" -o "$output" "$grammar"
    if test "$header" != -; then
        grep '^#define[[:space:]]*YYEMPTY' "$output" >> "$header" || :
    fi
)
# Publish only after successful generation.
if test "$header" != -; then
    mv -f "$stage/$header" "$src/$header"
fi
report=${output%.c}.output
if test -f "$stage/$report"; then
    mv -f "$stage/$report" "$src/$report"
fi
mv -f "$stage/$output" "$src/$output"
