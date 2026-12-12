# SPDX-License-Identifier: GPL-2.0-only
#
# Build the echobuf module and its user-space test against a kernel tree.
#
#   make KDIR=<kernel build dir>            build echobuf.ko and the test
#   make KDIR=<...> install                 install both into $(INSTALL_MOD_PATH)
#   make KDIR=<...> clean
#
# KDIR is the O= build directory (or the source tree for in-tree builds); it
# must have been built with modules, so Module.symvers exists. KBUILD, as used
# by qemu/run-qemu.sh, is accepted as a fallback. The test is linked
# statically because the BusyBox initramfs has no C library.

KDIR ?= $(KBUILD)
ARCH ?= arm64
CROSS_COMPILE ?= aarch64-linux-gnu-
INSTALL_MOD_PATH ?= $(CURDIR)/../../qemu/out/extra

ifeq ($(KDIR),)
$(error set KDIR (or KBUILD) to the kernel build directory)
endif

KMAKE = $(MAKE) -C $(KDIR) M=$(CURDIR) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE)
TEST = test/echobuf-test

all: module $(TEST)

module:
	$(KMAKE) modules

$(TEST): $(TEST).c echobuf.h
	$(CROSS_COMPILE)gcc -O2 -Wall -Wextra -static -o $@ $<

install: all
	$(KMAKE) INSTALL_MOD_PATH=$(INSTALL_MOD_PATH) modules_install
	install -D -m 755 $(TEST) $(INSTALL_MOD_PATH)/usr/bin/echobuf-test

clean:
	$(KMAKE) clean
	rm -f $(TEST)

.PHONY: all module install clean
