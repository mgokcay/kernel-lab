# SPDX-License-Identifier: GPL-2.0-only
#
# Build this out-of-tree module against a configured and built kernel tree.
#
#   make KDIR=<kernel build dir>            build hello.ko
#   make KDIR=<...> install                 install into $(INSTALL_MOD_PATH)
#   make KDIR=<...> clean
#
# KDIR is the O= build directory (or the source tree for in-tree builds); it
# must have been built with modules, so Module.symvers exists. KBUILD, as used
# by qemu/run-qemu.sh, is accepted as a fallback.

KDIR ?= $(KBUILD)
ARCH ?= arm64
CROSS_COMPILE ?= aarch64-linux-gnu-
INSTALL_MOD_PATH ?= $(CURDIR)/../../qemu/out/extra

ifeq ($(KDIR),)
$(error set KDIR (or KBUILD) to the kernel build directory)
endif

KMAKE = $(MAKE) -C $(KDIR) M=$(CURDIR) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE)

all:
	$(KMAKE) modules

install: all
	$(KMAKE) INSTALL_MOD_PATH=$(INSTALL_MOD_PATH) modules_install

clean:
	$(KMAKE) clean

.PHONY: all install clean
