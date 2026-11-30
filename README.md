# kernel-lab

Scripts, out-of-tree modules and experiments for learning the Linux kernel on Arm64, without hardware: QEMU (`virt`, TCG), GDB, the TF-A / U-Boot / OP-TEE boot chain, and small drivers.

## Layout

| Path | Contents |
|---|---|
| `qemu/` | Scripts to boot a mainline arm64 kernel in QEMU (`run-qemu.sh`) |
| `modules/` | Out-of-tree kernel modules (hello world, misc char device, ...) |
| `boot-chain/` | TF-A + U-Boot + OP-TEE + Linux build scripts for QEMU |

Folders appear as the work reaches them.

## Boot a kernel in QEMU

```sh
# 1. Build an arm64 kernel out of tree
cd linux
make O=../build/arm64 ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- defconfig
make O=../build/arm64 ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- -j"$(nproc)" Image

# 2. Boot it (the BusyBox initramfs is built on first use)
cd kernel-lab
KBUILD=../build/arm64 qemu/run-qemu.sh          # Ctrl-a x to quit
```

| Script | What it does |
|---|---|
| `qemu/mk-initramfs.sh` | Minimal initramfs from a static aarch64 BusyBox: mounts proc, sys, devtmpfs, debugfs, tracefs, then a shell on the console. `EXTRA_DIR` adds files (modules, test programs). |
| `qemu/run-qemu.sh` | `qemu-system-aarch64 -M virt`, Cortex-A72 (TCG) or the host CPU (KVM), console on `ttyAMA0`. `-g` waits for GDB on `:1234`, `-d FILE` dumps the generated device tree. Settings via environment or `qemu/local.conf`. |

Debug from the first instruction:

```sh
KBUILD=../build/arm64 qemu/run-qemu.sh -g &
gdb-multiarch ../build/arm64/vmlinux -ex 'target remote :1234' -ex 'hbreak start_kernel' -ex continue
```

## Requirements

- Linux host (tested on Ubuntu 24.04 arm64), a mainline kernel tree, `qemu-system-aarch64`, `gdb-multiarch`.
- On an x86 host: an `aarch64-linux-gnu-` cross toolchain.

## License

GPL-2.0-only, the same as the Linux kernel. See [LICENSE](LICENSE).
