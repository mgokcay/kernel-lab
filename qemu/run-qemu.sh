#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
#
# Boot a mainline arm64 kernel in QEMU (-M virt) with a BusyBox initramfs.
#
#   ./run-qemu.sh [-g] [-b] [-d FILE] [-- EXTRA_KERNEL_ARGS...]
#
#   -g        wait for GDB: QEMU starts halted with a gdbstub on :$GDBPORT
#             (then: gdb-multiarch $KBUILD/vmlinux -ex 'target remote :1234')
#   -b        run in the background: QEMU daemonizes and the script returns
#             once it is ready (for IDE pre-launch tasks). The serial console
#             goes to the unix socket CONSOLE_SOCK; attach with
#             socat -,raw,echo=0,escape=0x1d UNIX-CONNECT:$CONSOLE_SOCK
#             (Ctrl-] detaches). Stop it with kill "$(cat "$PIDFILE")".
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
#   CONSOLE_LOG  also copy the serial console to this file (optional)
#   QMP       expose the QEMU Machine Protocol on this unix socket (optional),
#             e.g. to read registers while a debugger holds the gdbstub
#   PIDFILE   write QEMU's PID here (optional; default out/qemu.pid with -b),
#             so a script can stop exactly this instance
#   CONSOLE_SOCK  serial console socket with -b (default: out/console.sock)
#   GDBPORT   gdbstub TCP port with -g (default: 1234)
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
GDBPORT="${GDBPORT:-1234}"
if [[ -z "${ACCEL:-}" ]]; then
	if [[ -r /dev/kvm && -w /dev/kvm ]]; then ACCEL=kvm; else ACCEL=tcg; fi
fi

die() { echo "run-qemu: $*" >&2; exit 1; }

gdb=0
bg=0
dumpdtb=""
while getopts "gbd:h" opt; do
	case "$opt" in
	g) gdb=1 ;;
	b) bg=1 ;;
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
	-no-reboot
	-kernel "$IMAGE"
	-initrd "$INITRD"
	-append "console=ttyAMA0 rdinit=/init panic=-1 $*"
)
if ((bg)); then
	# No terminal: the console goes to a socket (plus CONSOLE_LOG if set).
	CONSOLE_SOCK="${CONSOLE_SOCK:-$HERE/out/console.sock}"
	PIDFILE="${PIDFILE:-$HERE/out/qemu.pid}"
	mkdir -p "$(dirname "$CONSOLE_SOCK")"
	if [[ -f "$PIDFILE" ]] && kill -0 "$(cat "$PIDFILE")" 2>/dev/null; then
		die "already running (pid $(cat "$PIDFILE")); stop it first"
	fi
	rm -f "$CONSOLE_SOCK"
	con="socket,id=con0,path=$CONSOLE_SOCK,server=on,wait=off"
	[[ -n "${CONSOLE_LOG:-}" ]] && mkdir -p "$(dirname "$CONSOLE_LOG")" &&
		con+=",logfile=$CONSOLE_LOG"
	args+=(-display none -monitor none -chardev "$con" -serial chardev:con0
	       -daemonize)
elif [[ -n "${CONSOLE_LOG:-}" ]]; then
	# Serial console and monitor multiplexed on stdio (Ctrl-a x still quits),
	# with a copy of everything written to CONSOLE_LOG.
	mkdir -p "$(dirname "$CONSOLE_LOG")"
	args+=(-nographic
	       -chardev "stdio,id=con0,mux=on,signal=off,logfile=$CONSOLE_LOG"
	       -serial chardev:con0 -mon chardev=con0)
else
	args+=(-nographic)
fi
if [[ -n "${QMP:-}" ]]; then
	mkdir -p "$(dirname "$QMP")"
	args+=(-qmp "unix:$QMP,server=on,wait=off")
fi
if [[ -n "${PIDFILE:-}" ]]; then
	mkdir -p "$(dirname "$PIDFILE")"
	args+=(-pidfile "$PIDFILE")
fi
((gdb)) && args+=(-gdb "tcp::$GDBPORT" -S)

if ((bg)); then
	# -daemonize returns only after QEMU is initialized (gdbstub listening).
	qemu-system-aarch64 "${args[@]}"
	echo "run-qemu: running in the background, pid $(cat "$PIDFILE")"
	((gdb)) && echo "run-qemu: halted, waiting for GDB on :$GDBPORT"
	echo "run-qemu: console: socat -,raw,echo=0,escape=0x1d UNIX-CONNECT:$CONSOLE_SOCK"
	exit 0
fi
((gdb)) && echo "run-qemu: halted, waiting for GDB on :$GDBPORT" >&2
exec qemu-system-aarch64 "${args[@]}"
