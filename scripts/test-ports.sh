#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
# Build, stage, check-plist, and package the repository's FreeBSD ports from
# the current working tree.
set -eu

SCRIPT_DIR=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
REPO=$(CDPATH='' cd -- "$SCRIPT_DIR/.." && pwd)

ONLY=all
PORTSDIR=${PORTSDIR:-/usr/ports}
SRC_BASE=${SRC_BASE:-/usr/src}
PKG_DBDIR_ARG=
OUT_DIR=
EXTRA_ARGS_FILE=

usage() {
	cat >&2 <<'EOF'
Usage: test-ports.sh [--all | --only kmod|userland|all] [--portsdir PATH]
                     [--src-base PATH] [--pkg-dbdir PATH] [--out-dir PATH]
                     [--extra-make-arg ARG]...
EOF
	exit 2
}

TMP_ROOT=$(mktemp -d "${TMPDIR:-/tmp}/drm-ports-test.XXXXXX")
cleanup() {
	rm -rf "$TMP_ROOT"
}
trap cleanup EXIT HUP INT TERM

EXTRA_ARGS_FILE="$TMP_ROOT/extra_args"
: > "$EXTRA_ARGS_FILE"

while [ "$#" -gt 0 ]; do
	case "$1" in
	--all)
		ONLY=all
		shift
		;;
	--only)
		[ "$#" -ge 2 ] || usage
		ONLY=$2
		shift 2
		;;
	--portsdir)
		[ "$#" -ge 2 ] || usage
		PORTSDIR=$2
		shift 2
		;;
	--src-base)
		[ "$#" -ge 2 ] || usage
		SRC_BASE=$2
		shift 2
		;;
	--pkg-dbdir)
		[ "$#" -ge 2 ] || usage
		PKG_DBDIR_ARG=$2
		shift 2
		;;
	--out-dir)
		[ "$#" -ge 2 ] || usage
		OUT_DIR=$2
		shift 2
		;;
	--extra-make-arg)
		[ "$#" -ge 2 ] || usage
		printf '%s\n' "$2" >> "$EXTRA_ARGS_FILE"
		shift 2
		;;
	-h|--help)
		usage
		;;
	*)
		usage
		;;
	esac
done

case "$ONLY" in
kmod|userland|all) ;;
*) usage ;;
esac

test -f "$PORTSDIR/Mk/bsd.port.mk" || {
	echo "Missing ports framework at $PORTSDIR/Mk/bsd.port.mk" >&2
	exit 1
}

if [ -n "$PKG_DBDIR_ARG" ]; then
	mkdir -p "$PKG_DBDIR_ARG"
	export PKG_DBDIR="$PKG_DBDIR_ARG"
fi

DIST_DIR="$TMP_ROOT/distfiles"
WORK_DIR="$TMP_ROOT/work"
PKG_DIR="$TMP_ROOT/packages"
PORTDB_DIR="$TMP_ROOT/portdb"
SRC_STAGE="$TMP_ROOT/src"
mkdir -p "$DIST_DIR" "$WORK_DIR" "$PKG_DIR" "$PORTDB_DIR" "$SRC_STAGE"

port_var() {
	port_dir=$1
	var_name=$2
	make -C "$port_dir" \
		PORTSDIR="$PORTSDIR" \
		SRC_BASE="$SRC_BASE" \
		WRKDIRPREFIX="$WORK_DIR" \
		-V "$var_name"
}

pack_distfile() {
	port_dir=$1
	distfiles_raw=$(port_var "$port_dir" DISTFILES)
	first_distfile=${distfiles_raw%% *}
	first_distfile=${first_distfile%%:*}
	wrksrc_name=$(port_var "$port_dir" 'WRKSRC:T')

	rm -rf "${SRC_STAGE:?}/$wrksrc_name"
	mkdir -p "$SRC_STAGE/$wrksrc_name"
	tar -C "$REPO" \
		--exclude='.git' \
		--exclude='.qemu' \
		--exclude='.clice' \
		--exclude='scripts/qemu/results' \
		--exclude='ports' \
		--exclude='*.ko' \
		--exclude='*.o' \
		--exclude='*.kld' \
		-cf - . | tar -C "$SRC_STAGE/$wrksrc_name" -xf -

	mkdir -p "$DIST_DIR/$(dirname -- "$first_distfile")"
	tar -C "$SRC_STAGE" -czf "$DIST_DIR/$first_distfile" "$wrksrc_name"
}

test_port() {
	port_dir=$1
	kind=$2
	portname=$(port_var "$port_dir" PORTNAME)

	echo "==> Packaging $portname ($kind) from $port_dir"
	pack_distfile "$port_dir"

	set -- \
		PORTSDIR="$PORTSDIR" \
		SRC_BASE="$SRC_BASE" \
		DISTDIR="$DIST_DIR" \
		WRKDIRPREFIX="$WORK_DIR" \
		PACKAGES="$PKG_DIR" \
		PORT_DBDIR="$PORTDB_DIR" \
		BATCH=yes \
		NO_CHECKSUM=yes \
		DEVELOPER=yes

	while IFS= read -r extra_arg; do
		[ -n "$extra_arg" ] || continue
		set -- "$@" "$extra_arg"
	done < "$EXTRA_ARGS_FILE"

	make -C "$port_dir" "$@" clean stage check-plist package

	pkg_file=''
	pkg_count=0
	for candidate in "$PKG_DIR/All/$portname-"*.pkg; do
		if [ -f "$candidate" ]; then
			pkg_file=$candidate
			pkg_count=$((pkg_count + 1))
		fi
	done
	if [ "$pkg_count" -ne 1 ]; then
		echo "Expected 1 package for $portname, found $pkg_count" >&2
		exit 1
	fi

	pkg_files="$TMP_ROOT/${portname}.files"
	manifest_file="$TMP_ROOT/${portname}.manifest"
	tar -tf "$pkg_file" > "$pkg_files"
	tar -xOf "$pkg_file" +MANIFEST > "$manifest_file"

	case "$kind" in
	kmod)
		grep -Eq '^/?boot/modules/dmabuf\.ko$' "$pkg_files"
		grep -Eq '^/?boot/modules/drm\.ko$' "$pkg_files"
		grep -Eq '^/?boot/modules/virtio_gpu_drm\.ko$' "$pkg_files"
		grep -q 'hint.vtgpu.0.disabled' "$manifest_file"
		grep -q 'virtio_gpu_drm' "$manifest_file"
		grep -q 'kldxref' "$manifest_file"
		port_var "$port_dir" CONFLICTS_INSTALL | grep -q 'drm-612-kmod'
		;;
	userland)
		grep -Eq '^/?usr/local/libexec/spice-hypr-resize$' "$pkg_files"
		grep -q 'com.redhat.spice.0' "$manifest_file"
		staged_bin=$(port_var "$port_dir" STAGEDIR)$(port_var "$port_dir" PREFIX)/libexec/spice-hypr-resize
		test -x "$staged_bin"
		if "$staged_bin" > "$TMP_ROOT/bin.out" 2> "$TMP_ROOT/bin.err"; then
			echo "Expected $staged_bin with no args to exit non-zero" >&2
			exit 1
		fi
		grep -q 'usage:' "$TMP_ROOT/bin.err"
		;;
	esac

	if [ -n "$OUT_DIR" ]; then
		mkdir -p "$OUT_DIR"
		cp -f "$pkg_file" "$OUT_DIR/"
	fi

	echo "PASS: $portname ($pkg_file)"
}

if [ "$ONLY" = kmod ] || [ "$ONLY" = all ]; then
	test -f "$SRC_BASE/sys/conf/kmod.mk" || {
		echo "Missing FreeBSD kernel sources at $SRC_BASE/sys" >&2
		exit 1
	}
	test_port "$REPO/ports/graphics/virtio-gpu-drm-kmod" kmod
fi

if [ "$ONLY" = userland ] || [ "$ONLY" = all ]; then
	test_port "$REPO/ports/x11/spice-hypr-resize" userland
fi
