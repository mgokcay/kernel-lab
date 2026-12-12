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
| `qemu/run-qemu.sh` | `qemu-system-aarch64 -M virt`, Cortex-A72 (TCG) or the host CPU (KVM), console on `ttyAMA0`. `-g` waits for GDB, `-b` runs QEMU in the background, `-d FILE` dumps the generated device tree. Settings via environment or `qemu/local.conf`; `-h` lists them all. |
| `qemu/lab.config` | Config fragment for a lab kernel (see below) |

### Lab kernel

For module work, debugging and tracing, `qemu/lab.config` adds to the arm64 defconfig: debug info and the GDB helpers, dynamic debug, the function and function_graph tracers, and the runtime checks from `Documentation/process/submit-checklist.rst` (lockdep, sleeping in atomic context, kmemleak). It boots several times slower under TCG than a plain defconfig.

```sh
cd linux
make O=../build/arm64-lab ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- defconfig
scripts/kconfig/merge_config.sh -m -O ../build/arm64-lab ../build/arm64-lab/.config ../kernel-lab/qemu/lab.config
make O=../build/arm64-lab ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- olddefconfig
make O=../build/arm64-lab ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- -j"$(nproc)" Image modules scripts_gdb
```

## Out-of-tree modules

Each module under `modules/` builds against a kernel build directory that was built with modules (it needs `Module.symvers`), using the same compiler as the kernel:

```sh
cd modules/hello
make KDIR=../../../build/arm64          # or export KBUILD, as for run-qemu.sh
make KDIR=../../../build/arm64 install  # modules_install into qemu/out/extra
```

`install` puts the module under `qemu/out/extra/lib/modules/<release>/updates/` and runs `depmod`, so `modprobe` works in the guest. Rebuild the initramfs with that tree and boot it:

```sh
EXTRA_DIR=qemu/out/extra qemu/mk-initramfs.sh     # overwrites qemu/out/initramfs.cpio.gz
KBUILD=../build/arm64 qemu/run-qemu.sh
# in the guest:
modprobe hello name=qemu repeat=2                 # or insmod /lib/modules/$(uname -r)/updates/hello.ko
cat /sys/module/hello/parameters/name
rmmod hello
```

| Module | What it shows |
|---|---|
| `modules/hello` | `module_init`/`module_exit`, `pr_fmt`, module parameters (`name`, `repeat`) visible under `/sys/module/hello/parameters/` |
| `modules/echobuf` | Misc character device `/dev/echobuf`: a 4 KiB buffer with file semantics (`read`/`write`/`llseek`, `O_TRUNC`, `O_APPEND`), three ioctls (`CLEAR`, `SET_LEN`, `GET_STATS`) declared in a header shared with user space, a static test program installed as `echobuf-test`, debugfs files under `/sys/kernel/debug/echobuf/` (`state` with a hex dump, `fail_writes` to force `-EIO`) and `pr_debug` traces for dynamic debug (`modprobe echobuf dyndbg=+p`) |

Loading any out-of-tree module taints the kernel (`O` flag); this is expected.

## Debug the kernel with GDB

Build with debug info and the kernel's GDB helpers, and boot with `nokaslr` so the addresses in `vmlinux` match the running kernel:

```sh
cd linux
make O=../build/arm64-debug ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- defconfig
scripts/config --file ../build/arm64-debug/.config -d DEBUG_INFO_NONE -e DEBUG_INFO_DWARF5 -e GDB_SCRIPTS
make O=../build/arm64-debug ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- olddefconfig
make O=../build/arm64-debug ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- -j"$(nproc)" Image scripts_gdb
```

Two terminals, QEMU halted before its first instruction:

```sh
KBUILD=../build/arm64-debug qemu/run-qemu.sh -g -- nokaslr      # terminal 1
gdb-multiarch ../build/arm64-debug/vmlinux \
    -ex 'target remote :1234' -ex 'hbreak start_kernel' -ex continue   # terminal 2
```

GDB loads the `lx-*` helpers (`lx-dmesg`, `lx-ps`, `lx-lsmod`, ...) from `vmlinux-gdb.py` once the build directory is trusted: `add-auto-load-safe-path <build dir>` in `~/.gdbinit`.

### From an IDE (background mode)

An IDE's pre-launch task has to finish before its debugger attaches, so `-b` starts QEMU in the background and returns once the gdbstub is listening:

```sh
export KBUILD=../build/arm64-debug PIDFILE=/tmp/qemu.pid CONSOLE_SOCK=/tmp/console.sock
qemu/run-qemu.sh -b -g -- nokaslr                      # returns at once
socat -,raw,echo=0,escape=0x1d UNIX-CONNECT:/tmp/console.sock   # serial console, Ctrl-] detaches
kill "$(cat /tmp/qemu.pid)"                            # stop exactly this QEMU
```

Point the IDE's debugger (for example VS Code's C/C++ `cppdbg` with `miDebuggerServerAddress: localhost:1234`) at `vmlinux` and `gdb-multiarch`.

| Variable | Purpose |
|---|---|
| `GDBPORT` | gdbstub port for `-g` (default 1234); use another one to run a second instance |
| `CONSOLE_SOCK` | serial console socket in `-b` mode (default `qemu/out/console.sock`) |
| `CONSOLE_LOG` | copy of everything the guest prints |
| `QMP` | QEMU Machine Protocol socket, to read VM state and registers while a debugger holds the gdbstub |
| `PIDFILE` | QEMU's PID (default `qemu/out/qemu.pid` in `-b` mode) |

## Requirements

- Linux host (tested on Ubuntu 24.04 arm64), a mainline kernel tree, `qemu-system-aarch64`, `gdb-multiarch`, a static aarch64 BusyBox (`busybox-static`), `cpio`; `socat` for the background-mode console.
- On an x86 host: an `aarch64-linux-gnu-` cross toolchain.

## License

GPL-2.0-only, the same as the Linux kernel. See [LICENSE](LICENSE).
