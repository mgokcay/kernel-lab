#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
#
# Build a minimal BusyBox initramfs for an arm64 QEMU guest.
#
#   ./mk-initramfs.sh [OUTPUT]          default OUTPUT: out/initramfs.cpio.gz
#
# Environment:
#   BUSYBOX    statically linked aarch64 busybox (default: /bin/busybox,
#              from Ubuntu's busybox-static on an arm64 host)
#   EXTRA_DIR  optional directory copied into the root as-is, e.g. kernel
#              modules installed with `make modules_install INSTALL_MOD_PATH=...`
#              or test programs
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="${1:-$HERE/out/initramfs.cpio.gz}"
BUSYBOX="${BUSYBOX:-/bin/busybox}"
EXTRA_DIR="${EXTRA_DIR:-}"

die() { echo "mk-initramfs: $*" >&2; exit 1; }

[[ -x "$BUSYBOX" ]] || die "no busybox at $BUSYBOX (apt install busybox-static, or set BUSYBOX)"
file -L "$BUSYBOX" | grep -q "aarch64" || die "$BUSYBOX is not an aarch64 binary"
file -L "$BUSYBOX" | grep -q "statically linked" || die "$BUSYBOX is not statically linked"

ROOT="$(mktemp -d)"
trap 'rm -rf "$ROOT"' EXIT

mkdir -p "$ROOT"/{bin,sbin,etc,proc,sys,dev,tmp,root,usr/bin,usr/sbin,lib/modules}
install -m 755 "$BUSYBOX" "$ROOT/bin/busybox"
# One symlink per applet, as `busybox --install -s` would do inside the guest.
for applet in $("$BUSYBOX" --list-full); do
	[[ -e "$ROOT/$applet" ]] || ln -s /bin/busybox "$ROOT/$applet"
done

cat > "$ROOT/init" <<'EOF'
#!/bin/sh
# PID 1: mount the pseudo filesystems, then give a shell on the console.
mount -t proc     proc     /proc
mount -t sysfs    sysfs    /sys
mount -t devtmpfs devtmpfs /dev
mount -t debugfs  debugfs  /sys/kernel/debug 2>/dev/null
mount -t tracefs  tracefs  /sys/kernel/tracing 2>/dev/null
mkdir -p /dev/pts && mount -t devpts devpts /dev/pts
hostname qemu
echo
echo "Booted $(uname -r) on $(uname -m) in $(cut -d' ' -f1 /proc/uptime) s"
echo "Poweroff: 'poweroff -f' (or Ctrl-a x in QEMU)"
echo
# setsid + cttyhack give the shell a controlling terminal, so Ctrl-C works.
exec setsid cttyhack /bin/sh -l
EOF
chmod 755 "$ROOT/init"

cat > "$ROOT/etc/profile" <<'EOF'
export PATH=/bin:/sbin:/usr/bin:/usr/sbin
export PS1='\h:\w# '
EOF

if [[ -n "$EXTRA_DIR" ]]; then
	[[ -d "$EXTRA_DIR" ]] || die "EXTRA_DIR $EXTRA_DIR is not a directory"
	cp -a "$EXTRA_DIR"/. "$ROOT"/
fi

mkdir -p "$(dirname "$OUT")"
(cd "$ROOT" && find . -print0 | cpio --null -o -H newc --owner=0:0 --quiet) | gzip -9 > "$OUT"
echo "mk-initramfs: wrote $OUT ($(du -h "$OUT" | cut -f1))"
