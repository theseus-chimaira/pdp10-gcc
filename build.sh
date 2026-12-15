#!/bin/sh
set -eu

# Build helper for the PDP-10 GCC 3.2 tree.
#
# Preferred out-of-tree build:
#
#   cd /path/to/gcc-3.2-pdp10
#   ./build.sh --regen-only
#   rm -rf ../build-gcc32-pdp10
#   mkdir -p ../build-gcc32-pdp10
#   cd ../build-gcc32-pdp10
#   ../gcc-3.2-pdp10/build.sh --no-regen
#
# Running directly from the source tree selects a new versioned build
# directory beneath TMPDIR (default HOME/tmp).
#
# Regeneration uses the currently installed Autoconf/Automake.  This tree is
# intended to regenerate with current tools such as Autoconf 2.72 and Automake
# 1.17.
#
# The default regeneration scope is the C-only PDP-10 compiler path:
#
#   gcc
#   libiberty
#
# Use --regen-all to regenerate the remaining kept secondary libraries:
#
#   libf2c
#   libf2c/libF77
#   libf2c/libI77
#   libf2c/libU77
#   libobjc
#   libstdc++-v3
#
# The top-level ./configure is old Cygnus configure, not a normal Autoconf
# output.  Keep ./configure and ./configure.in as source.
#
# Some archive/extraction paths can preserve the configure file contents but
# drop execute bits on generated configure scripts below the tree.  A direct
# sub-configure then fails as "Permission denied" or the build appears to
# stall while retrying old configure probes.  This is a checkout/archive-mode
# problem, not a PDP-10 backend problem.  Before a serious build, normalize
# generated script permissions in the extracted source tree, for example:
#
#   find . -name configure -type f -exec chmod a+x {} +
#
# Running a sub-configure through "sh path/to/configure" is also a safe
# diagnostic workaround, but the normal build expects executable configure
# scripts.
#
# Pruned components are intentionally not regenerated here:
#
#   Ada
#   Java/GCJ
#   Boehm GC
#   libffi
#   fastjar
#   bundled zlib
#
# Kept components:
#
#   C
#   Objective-C
#   C++
#   Fortran/libf2c
#   libobjc
#   libstdc++-v3
#   libiberty
#
# Generated files are intentionally not source files.  After applying the
# cleanup patches, remove tracked generated files with:
#
#   git rm --cached -- $(cat generated-files-core.lst)
#   cat .gitignore.generated >> .gitignore
#   git clean -fdX

usage () {
	cat <<'EOF'
usage:
  ./build.sh [--regen-only]
  ./build.sh [--regen-all]
  ./build.sh [--no-regen]
  ./build.sh [--help]

modes:
  default       regenerate core autotools files, then configure/build/install
  --regen-only regenerate core autotools files only
  --regen-all  regenerate all kept autotools files only
  --no-regen   skip autotools regeneration and build only

environment:
  PDP10_PREFIX           required PDP-10 tool/install root
  PDP10_GCC_TARGET       target triplet, default pdp10-dec-none
  PREFIX                 install prefix override, default $PDP10_PREFIX
  PDP10_GCC_AS           assembler override, default $PDP10_PREFIX/bin/$PDP10_GCC_TARGET-as
  CC                     host C compiler, default cc
  MAKE                   GNU make (default gmake on OpenBSD, make elsewhere)
  PDP10_GCC_BUILD_ALIAS  configure --build value
  PDP10_GCC_HOST_ALIAS   configure --host value
                         octeon-unknown-openbsd7.8/7.9 are treated as mips64 OpenBSD
  DOAS                   doas command, default "doas"
  SUDO                   sudo command, default "sudo"
  PDP10_INSTALL_PRIV     installation privilege: auto, always, never
  PDP10_GCC_INSTALL_PRIV legacy alias for PDP10_INSTALL_PRIV
EOF
}

have_command () {
	set -- $1
	[ $# -gt 0 ] && command -v "$1" >/dev/null 2>&1
}

require_command () {
	if ! command -v "$1" >/dev/null 2>&1; then
		echo "error: required command not found: $1" >&2
		exit 1
	fi
}

autoconf_input () {
	if [ -f "$SRC/$1/configure.ac" ]; then
		echo configure.ac
		return 0
	fi

	if [ -f "$SRC/$1/configure.in" ]; then
		echo configure.in
		return 0
	fi

	return 1
}

regen_autoconf_dir () {
	infile=`autoconf_input "$1"` || {
		echo "==> skip autoconf: $1: no configure.ac/configure.in"
		return 0
	}

	require_command autoconf

	echo "==> autoconf: $1 ($infile)"
	(
		cd "$SRC/$1"
		autoconf --output=configure "$infile"
	)
}

regen_automake_dir () {
	if [ ! -f "$SRC/$1/Makefile.am" ]; then
		echo "==> skip automake: $1: no Makefile.am"
		return 0
	fi

	infile=`autoconf_input "$1"` || {
		echo "==> skip automake: $1: no configure.ac/configure.in"
		return 0
	}

	require_command aclocal
	require_command automake

	echo "==> aclocal: $1"
	(
		cd "$SRC/$1"
		aclocal
	)

	if grep 'AC_CONFIG_HEADER\|AC_CONFIG_HEADERS\|AM_CONFIG_HEADER' "$SRC/$1/$infile" >/dev/null 2>&1; then
		require_command autoheader
		echo "==> autoheader: $1 ($infile)"
		(
			cd "$SRC/$1"
			autoheader "$infile"
		)
	fi

	echo "==> automake: $1"
	(
		cd "$SRC/$1"
		automake --add-missing --copy --foreign
	)
}

clean_autom4te_cache () {
	echo "==> clean: autom4te.cache"
	find "$SRC" -type d -name autom4te.cache -prune -exec rm -rf {} +
}

regen_core_autotools () {
	clean_autom4te_cache

	regen_autoconf_dir gcc
	regen_autoconf_dir libiberty
}

regen_all_autotools () {
	clean_autom4te_cache

	for d in \
		libstdc++-v3
	do
		regen_automake_dir "$d"
	done

	for d in \
		gcc \
		libf2c \
		libf2c/libF77 \
		libf2c/libI77 \
		libf2c/libU77 \
		libiberty \
		libobjc \
		libstdc++-v3
	do
		regen_autoconf_dir "$d"
	done
}

REGEN=yes
REGEN_SCOPE=core

case "${1:-}" in
	--help|-h)
		usage
		exit 0
		;;
	--regen-only)
		REGEN=only
		REGEN_SCOPE=core
		shift
		;;
	--regen-all)
		REGEN=only
		REGEN_SCOPE=all
		shift
		;;
	--no-regen)
		REGEN=no
		shift
		;;
	"")
		:
		;;
	*)
		echo "error: unknown option: $1" >&2
		usage >&2
		exit 1
		;;
esac

HOSTCC="${CC:-cc}"
HOSTCFLAGS="-std=gnu89 -g3 -O0 -w \
-fno-strict-aliasing \
-Wno-implicit-int \
-Wno-implicit-function-declaration \
-Wno-int-conversion \
-Wno-incompatible-pointer-types \
-Wno-error \
-Wno-pedantic \
-Wno-traditional \
-Wno-enum-compare \
-Wno-enum-conversion \
-Wno-unused-variable \
-Wno-unused-function \
-Wno-format"

SRC="$(cd "$(dirname "$0")" && pwd)"
BUILD="$(pwd -P)"
if [ -n "${PDP10_PREFIX:-}" ]; then
    case "$PDP10_PREFIX" in /*) ;; *) PDP10_PREFIX="$BUILD/$PDP10_PREFIX" ;; esac
    export PDP10_PREFIX
fi
if [ -n "${PREFIX:-}" ]; then
    case "$PREFIX" in /*) ;; *) PREFIX="$BUILD/$PREFIX" ;; esac
    export PREFIX
fi
# Invoking ./build.sh from the checkout must not populate it with
# generated object files and configured Makefiles. Explicit out-of-tree
# builds and regeneration-only modes retain their existing semantics.
if [ "$BUILD" = "$SRC" ] && [ "$REGEN" != only ]; then
    : "${TMPDIR:=$HOME/tmp}"
    export TMPDIR
    mkdir -p "$TMPDIR"
    work=$(mktemp -d "$TMPDIR/pdp10-gcc-build.XXXXXXXX")
    printf 'Build directory: %s\n' "$work"
    cd "$work"
    if [ "$REGEN" = no ]; then
        exec "$SRC/build.sh" --no-regen
    fi
    exec "$SRC/build.sh"
fi
TARGET="${PDP10_GCC_TARGET:-pdp10-dec-none}"
UNAME_S="$(uname -s 2>/dev/null || echo unknown)"
UNAME_M="$(uname -m 2>/dev/null || echo unknown)"
UNAME_R="$(uname -r 2>/dev/null || echo unknown)"
if [ -z "${MAKE:-}" ]; then
    case "$UNAME_S" in
        OpenBSD) MAKE=gmake ;;
        *) MAKE=make ;;
    esac
fi
export MAKE

if [ -z "${PDP10_PREFIX:-}" ]; then
	echo "error: PDP10_PREFIX must be set" >&2
	exit 2
fi

case "$PDP10_PREFIX" in /*) ;; *) PDP10_PREFIX="$PWD/$PDP10_PREFIX" ;; esac
: "${PREFIX:=$PDP10_PREFIX}"
case "$PREFIX" in /*) ;; *) PREFIX="$PWD/$PREFIX" ;; esac
. "$SRC/install-priv.sh"
PDP10_INSTALL_PRIV=${PDP10_INSTALL_PRIV:-${PDP10_GCC_INSTALL_PRIV:-auto}}
IS_ANDROID=no
if [ -d /system ] || [ "$(uname -o 2>/dev/null || true)" = Android ]; then
	IS_ANDROID=yes
fi

AS="${PDP10_GCC_AS:-$PDP10_PREFIX/bin/$TARGET-as}"
case "$AS" in /*) ;; *) AS="$PWD/$AS" ;; esac
ASDIR=`dirname "$AS"`
# Keep freshly installed target binutils visible to the old GCC makefiles.
# They invoke tools such as pdp10-dec-none-ar by name when building libgcc.
# Also include the assembler directory, since PREFIX may be overridden while
# the bootstrap tools remain under PDP10_PREFIX.
PATH="$ASDIR:$PDP10_PREFIX/bin:$PREFIX/bin:$PATH"
export PATH
export PDP10_PREFIX
CONFIGURE_HOST=""

canonical_host_alias () {
	case "$1" in
		octeon-unknown-openbsd7.8)
			echo mips64-unknown-openbsd7.8
			;;
		octeon-unknown-openbsd7.9)
			echo mips64-unknown-openbsd7.9
			;;
		octeon-unknown-openbsd*)
			echo "mips64-unknown-openbsd${1#octeon-unknown-openbsd}"
			;;
		*)
			echo "$1"
			;;
	esac
}

if [ -n "${PDP10_GCC_BUILD_ALIAS:-}" ] || [ -n "${PDP10_GCC_HOST_ALIAS:-}" ]; then
	BUILD_ALIAS=`canonical_host_alias "${PDP10_GCC_BUILD_ALIAS:-x86_64-unknown-linux-gnu}"`
	HOST_ALIAS=`canonical_host_alias "${PDP10_GCC_HOST_ALIAS:-${PDP10_GCC_BUILD_ALIAS:-x86_64-unknown-linux-gnu}}"`
	CONFIGURE_HOST="--build=$BUILD_ALIAS --host=$HOST_ALIAS"
elif [ "$UNAME_S" = OpenBSD ] && [ "$UNAME_M" = octeon ]; then
	HOST_ALIAS=`canonical_host_alias "octeon-unknown-openbsd$UNAME_R"`
	CONFIGURE_HOST="--build=$HOST_ALIAS --host=$HOST_ALIAS"
fi

if [ "$IS_ANDROID" = yes ]; then
	if [ -z "$CONFIGURE_HOST" ]; then
		BUILD_ALIAS=`canonical_host_alias "${PDP10_GCC_BUILD_ALIAS:-x86_64-unknown-linux-gnu}"`
		HOST_ALIAS=`canonical_host_alias "${PDP10_GCC_HOST_ALIAS:-x86_64-unknown-linux-gnu}"`
		CONFIGURE_HOST="--build=$BUILD_ALIAS --host=$HOST_ALIAS"
	fi
fi

if [ "$REGEN" != only ]; then
    require_command "$MAKE"
    case "$("$MAKE" --version 2>/dev/null | sed -n '1p')" in
        "GNU Make "*) ;;
        *) echo "error: GCC requires GNU make: $MAKE" >&2; exit 1 ;;
    esac
fi

if [ "$REGEN" != no ]; then
	echo "==> source: $SRC"
	echo "==> build:  $BUILD"
	echo "==> regen:  $REGEN_SCOPE"

	if [ "$REGEN_SCOPE" = all ]; then
		regen_all_autotools
	else
		regen_core_autotools
	fi

	if [ "$REGEN" = only ]; then
		exit 0
	fi
fi

echo "==> target: $TARGET"
echo "==> prefix: $PREFIX"
echo "==> as:     $AS"
echo "==> cc:     $HOSTCC"
if [ -n "$CONFIGURE_HOST" ]; then
	echo "==> host:   $CONFIGURE_HOST"
fi

if [ ! -x "$AS" ]; then
	echo "error: target assembler is not executable: $AS" >&2
	echo "       set PDP10_PREFIX=/path/to/prefix or PDP10_GCC_AS=/path/to/$TARGET-as" >&2
	exit 1
fi

if [ -f Makefile ] && [ -f config.status ] && \
   [ -f gcc/Makefile ] && [ -f libiberty/Makefile ]; then
	# Existing single-ABI bare build trees need a fresh configuration.
	if [ "$TARGET" = pdp10-dec-none ] &&
	   sed -n '/^s-mlib:/,/^$/p' gcc/Makefile | grep -q 'if test no = yes'; then
	    echo 'error: existing GCC build disables multilib; use a fresh build directory' >&2
	    exit 1
	fi
	echo "==> configure: existing complete build tree; skipping top-level configure"
else
	echo "==> configure"
	MULTILIB_CONFIG=--disable-multilib
	if [ "$TARGET" = pdp10-dec-none ]; then MULTILIB_CONFIG=--enable-multilib; fi
	CC="$HOSTCC" CFLAGS="$HOSTCFLAGS" "$SRC/configure" $CONFIGURE_HOST \
		--target="$TARGET" \
		--prefix="$PREFIX" \
		--enable-languages=c \
		--with-as="$AS" \
		--disable-nls \
		--without-headers \
		--disable-shared \
		"$MULTILIB_CONFIG"
fi

make_gcc_args () {
	"$MAKE" \
		CC="$HOSTCC" \
		CC_FOR_BUILD="$HOSTCC" \
		CFLAGS="$HOSTCFLAGS" \
		HOST_CFLAGS="$HOSTCFLAGS" \
		BOOT_CFLAGS="$HOSTCFLAGS" \
		WARN_CFLAGS= "$@"
}

make_libiberty_args () {
	"$MAKE" \
		CC="$HOSTCC" \
		CFLAGS="$HOSTCFLAGS" "$@"
}

top_make_has_target () {
	[ -f Makefile ] && grep "^$1:" Makefile >/dev/null 2>&1
}

echo "==> make all-gcc"
if top_make_has_target all-gcc; then
	make_gcc_args all-gcc
else
	echo "==> top-level all-gcc target missing; using direct gcc/libiberty fallback"
	make_libiberty_args -C libiberty all
	make_gcc_args -C gcc all.cross
fi

# Old GCC install targets can build additional prerequisites. Stage the
# whole installation as the invoking user, never run make under doas.
echo "==> stage compiler installation"
: "${TMPDIR:=$HOME/tmp}"
export TMPDIR
mkdir -p "$TMPDIR"
GCC_STAGE=$(mktemp -d "$TMPDIR/gcc-install.XXXXXXXX")
trap 'rm -rf "$GCC_STAGE"' EXIT HUP INT TERM
mkdir -p "$GCC_STAGE/bin" "$GCC_STAGE/$TARGET/bin" \
    "$GCC_STAGE/$TARGET/lib" "$GCC_STAGE/lib/gcc-lib/$TARGET/3.2" \
    "$GCC_STAGE/info" "$GCC_STAGE/man/man1" "$GCC_STAGE/man/man7" \
    "$GCC_STAGE/share/info" "$GCC_STAGE/share/man/man1" "$GCC_STAGE/share/man/man7"
if top_make_has_target install; then
    "$MAKE" install prefix="$GCC_STAGE" exec_prefix="$GCC_STAGE"
else
    "$MAKE" -C gcc install prefix="$GCC_STAGE" exec_prefix="$GCC_STAGE"
fi

# During staging use the selected bootstrap assembler. Before publishing
# select relative links for a same-prefix install and explicit absolute
# links for a distinct bootstrap prefix. Never fall through to host as.
GCC_EXEC_DIR="$GCC_STAGE/lib/gcc-lib/$TARGET/3.2"
ln -sf "$AS" "$GCC_EXEC_DIR/as"
ln -sf "$AS" "$GCC_STAGE/$TARGET/bin/as"
# The bare driver uses DLINK rather than GNU ld.  Install its lookup
# link alongside as so an unrelated PATH cannot select a stale linker.
if [ "$TARGET" = pdp10-dec-none ]; then
    DLINK="$PDP10_PREFIX/bin/dlink"
    test -x "$DLINK"
    ln -sf "$DLINK" "$GCC_EXEC_DIR/dlink"
    ln -sf "$DLINK" "$GCC_STAGE/$TARGET/bin/dlink"
fi
mkdir -p "$GCC_STAGE/share/gcc-pdp10/config/pdp10"
install -m 644 "$SRC/gcc/config/pdp10/libgcc1.s" \
    "$SRC/gcc/config/pdp10/"pdp10-raw72-*.s \
    "$SRC/gcc/config/pdp10/"pdp10-166-df-*.s "$GCC_STAGE/share/gcc-pdp10/config/pdp10/"
test -x "$GCC_STAGE/bin/$TARGET-gcc"
test -x "$GCC_EXEC_DIR/cc1"

# Freestanding PDP-6-compatible C library primitives, independent of any
# operating system. Keep these outside libgcc.a: compiler-generated helper
# symbols and public C library functions have different ownership.
# Each installed assembly module is independently selectable by the linker.
FREESTANDING_SRC="$SRC/gcc/config/pdp10/freestanding"
# Common sources have one owner, KCC's runtime/libc. The GCC-only
# legacy formatter, console adapter and ABI headers remain local.
KCC_SHARED_ROOT=${P10_FREESTANDING_KCC_ROOT:-"$SRC/../kcc"}
KCC_SHARED_ROOT=$(CDPATH= cd -- "$KCC_SHARED_ROOT" && pwd)
FREESTANDING_COMMON="$KCC_SHARED_ROOT/runtime/libc"
test -f "$FREESTANDING_COMMON/build-core.sh" || {
    echo 'error: canonical KCC freestanding source checkout required' >&2
    exit 1
}
FREESTANDING_DST="$GCC_STAGE/lib/gcc-lib/$TARGET/3.2/freestanding"
FREESTANDING_INCLUDE="$GCC_STAGE/$TARGET/include"
P10C_TMPBASE=${TMPDIR:-$HOME/tmp}
mkdir -p "$P10C_TMPBASE"
P10C_INSTALL_STAGE=$(mktemp -d "$P10C_TMPBASE/gcc-p10c-install.XXXXXXXX")
P10_CORE_GCC="$GCC_STAGE/bin/$TARGET-gcc"
export P10_CORE_GCC
sh "$FREESTANDING_COMMON/build-core.sh" "$P10C_INSTALL_STAGE"
sh "$FREESTANDING_SRC/build-stdio-buffer.sh" "$FREESTANDING_COMMON" \
    "$P10C_INSTALL_STAGE/libp10stdio-buffer.a" \
    "$P10C_INSTALL_STAGE/p10stdio-format-buffer.s"
sh "$FREESTANDING_SRC/build-stdio-integer.sh" "$FREESTANDING_COMMON" \
    "$P10C_INSTALL_STAGE/libp10stdio-integer.a" \
    "$P10C_INSTALL_STAGE/libp10stdio-daimos.a" \
    "$P10C_INSTALL_STAGE"
sh "$FREESTANDING_SRC/build-stdio-float.sh" "$FREESTANDING_COMMON" \
    "$P10C_INSTALL_STAGE/libp10stdio-float.a" \
    "$P10C_INSTALL_STAGE/p10stdio-format-float.s"
sh "$FREESTANDING_SRC/build-math-archive.sh" "$FREESTANDING_COMMON" \
    "$P10C_INSTALL_STAGE"
# Stage both common views only when the KCC view already exists.
set -- "$FREESTANDING_DST"
if [ -d "$PREFIX/lib/kcc/freestanding" ]; then
    set -- "$@" "$GCC_STAGE/lib/kcc/freestanding"
fi
sh "$FREESTANDING_COMMON/install-core.sh" "$P10C_INSTALL_STAGE" "$@"
if [ "$TARGET" = pdp10-dec-none ]; then
    for multilib in . raw72 pdp6 pdp6/raw72; do
        test -s "$GCC_EXEC_DIR/$multilib/libgcc.a" || {
            echo "error: missing staged libgcc multilib $multilib" >&2
            exit 1
        }
    done
    sh "$FREESTANDING_SRC/build-raw72-libc.sh" "$P10C_INSTALL_STAGE" \
        "$GCC_EXEC_DIR/raw72/freestanding"
    sh "$FREESTANDING_SRC/build-raw72-optional.sh" "$FREESTANDING_COMMON" \
        "$GCC_EXEC_DIR/raw72/freestanding"
fi
install -d "$FREESTANDING_INCLUDE"
install -m 644 "$P10C_INSTALL_STAGE"/libp10stdio*.a \
    "$P10C_INSTALL_STAGE"/p10stdio-*.s \
    "$P10C_INSTALL_STAGE/libp10math.a" "$P10C_INSTALL_STAGE"/p10math-*.s "$FREESTANDING_DST/"
install -m 644 "$FREESTANDING_SRC"/include/*.h \
    "$KCC_SHARED_ROOT/self/include/p10bytes.h" \
    "$KCC_SHARED_ROOT/self/include/p10heap-arena.h" \
    "$KCC_SHARED_ROOT/self/include/math.h" "$FREESTANDING_INCLUDE/"
rm -r "$P10C_INSTALL_STAGE"

# Use a prefix-relative assembler link when that assembler will exist
# in the final tree. For a separate PREFIX retain the explicit external
# bootstrap path, rather than installing a dangling relative symlink.
if [ "$AS" = "$PREFIX/bin/$TARGET-as" ]; then
    ln -sf "../../../../bin/$TARGET-as" "$GCC_EXEC_DIR/as"
    ln -sf "../../bin/$TARGET-as" "$GCC_STAGE/$TARGET/bin/as"
fi
if [ "$TARGET" = pdp10-dec-none ] && [ "$PDP10_PREFIX" = "$PREFIX" ]; then
    ln -sf "../../../../bin/dlink" "$GCC_EXEC_DIR/dlink"
    ln -sf "../../bin/dlink" "$GCC_STAGE/$TARGET/bin/dlink"
fi
# Check only the actual directories in the staged installation manifest.
blocked=$(python3 "$SRC/install-tree.py" check "$GCC_STAGE" "$PREFIX")
p10_install_select "$PREFIX" "${blocked:-$PREFIX}"
p10_install_run python3 "$SRC/install-tree.py" install "$GCC_STAGE" "$PREFIX"

INSTALLED_AS=$("$PREFIX/bin/$TARGET-gcc" -print-prog-name=as)
# Compare identity rather than spelling: a separate bootstrap prefix is
# a valid installation, but resolving an unrelated host as is not.
if [ ! -x "$INSTALLED_AS" ] || ! python3 - "$AS" "$INSTALLED_AS" <<'PYAS'
import os, sys
sys.exit(not os.path.samefile(*sys.argv[1:]))
PYAS
then
    echo "error: installed GCC resolved unexpected assembler: $INSTALLED_AS" >&2
    exit 1
fi

if [ "$TARGET" = pdp10-dec-none ]; then
    INSTALLED_DLINK=$("$PREFIX/bin/$TARGET-gcc" -print-prog-name=dlink)
    if [ ! -x "$INSTALLED_DLINK" ] || ! python3 - "$DLINK" "$INSTALLED_DLINK" <<'PYLD'
import os, sys
sys.exit(not os.path.samefile(*sys.argv[1:]))
PYLD
    then
        echo "error: installed GCC resolved unexpected linker: $INSTALLED_DLINK" >&2
        exit 1
    fi
fi

echo "==> installed cc1"
ls -l "$PREFIX/lib/gcc-lib/$TARGET/3.2/cc1"
