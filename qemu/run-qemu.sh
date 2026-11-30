#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
#
# Boot a mainline arm64 kernel in QEMU (-M virt) with a BusyBox initramfs.
#
#   ./run-qemu.sh [-g] [-d FILE] [-- EXTRA_KERNEL_ARGS...]
#
#   -g        wait for GDB: QEMU starts halted with a gdbstub on :1234
#             (then: gdb-multiarch $KBUILD/vmlinux -ex 'target remote :1234')
#   -d FILE   dump the device tree QEMU generates to FILE and exit
#             (read it with: dtc -I dtb -O dts FILE)
#
# Environment (or put them in qemu/local.conf, which is git-ignored):
#   KBUILD    kernel build directory, i.e. the O= dir or the source tree
#             (required; must contain arch/arm64/boot/Image)
#   INITRD    initramfs (default: out/initramfs.cpio.gz, built if missing)
#   CPU       QEMU CPU model (default: cortex-a72)
#   SMP, MEM  vCPUs and RAM (default: 2, 1G)
#   ACCEL     QEMU accelerator (default: kvm if /dev/kvm is usable, else tcg)
#
# Exit QEMU with Ctrl-a x.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=/dev/null
[[ -f "$HERE/local.conf" ]] && . "$HERE/local.conf"

KBUILD="${KBUILD:-}"
INITRD="${INITRD:-$HERE/out/initramfs.cpio.gz}"
CPU="${CPU:-cortex-a72}"
SMP="${SMP:-2}"
MEM="${MEM:-1G}"
if [[ -z "${ACCEL:-}" ]]; then
	if [[ -r /dev/kvm && -w /dev/kvm ]]; then ACCEL=kvm; else ACCEL=tcg; fi
fi

die() { echo "run-qemu: $*" >&2; exit 1; }

gdb=0
dumpdtb=""
while getopts "gd:h" opt; do
	case "$opt" in
	g) gdb=1 ;;
	d) dumpdtb="$OPTARG" ;;
	h) sed -n '3,/^set -euo/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 0 ;;
	*) exit 2 ;;
	esac
done
shift $((OPTIND - 1))
[[ "${1:-}" == "--" ]] && shift

[[ -n "$KBUILD" ]] || die "set KBUILD to the kernel build directory (see -h)"
IMAGE="$KBUILD/arch/arm64/boot/Image"
[[ -f "$IMAGE" ]] || die "no kernel image at $IMAGE"
[[ -f "$INITRD" ]] || "$HERE/mk-initramfs.sh" "$INITRD"

# With KVM the guest must use the host CPU model.
[[ "$ACCEL" == kvm ]] && CPU=host

machine="virt"
[[ -n "$dumpdtb" ]] && machine="virt,dumpdtb=$dumpdtb"

args=(
	-M "$machine" -accel "$ACCEL" -cpu "$CPU" -smp "$SMP" -m "$MEM"
	-nographic -no-reboot
	-kernel "$IMAGE"
	-initrd "$INITRD"
	-append "console=ttyAMA0 rdinit=/init panic=-1 $*"
)
((gdb)) && args+=(-s -S) && echo "run-qemu: halted, waiting for GDB on :1234" >&2

exec qemu-system-aarch64 "${args[@]}"
