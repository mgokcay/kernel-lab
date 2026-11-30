# kernel-lab

Scripts, out-of-tree modules and experiments for learning the Linux kernel on Arm64, without hardware: QEMU (`virt`, TCG), GDB, the TF-A / U-Boot / OP-TEE boot chain, and small drivers.

## Layout

| Path | Contents |
|---|---|
| `qemu/` | Scripts to boot a mainline arm64 kernel in QEMU (`run-qemu.sh`) |
| `modules/` | Out-of-tree kernel modules (hello world, misc char device, ...) |
| `boot-chain/` | TF-A + U-Boot + OP-TEE + Linux build scripts for QEMU |

Folders appear as the work reaches them.

## Requirements

- Linux host (tested on Ubuntu 24.04 arm64), a mainline kernel tree, `qemu-system-aarch64`, `gdb-multiarch`.
- On an x86 host: an `aarch64-linux-gnu-` cross toolchain.

## License

GPL-2.0-only, the same as the Linux kernel. See [LICENSE](LICENSE).
